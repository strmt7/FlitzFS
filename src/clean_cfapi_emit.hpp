#pragma once

// Original portable generation-to-transfer adapter. The caller supplies an
// independently expected immutable generation identity. No callback identity,
// Windows API, filesystem, mount, registration, driver or durable publication.
#include "clean_cfapi_range_plan.hpp"
#include "clean_generation.hpp"
#include <concepts>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

namespace flitz::clean_cfapi {
namespace cg = flitzfs::clean_generation;
static_assert(logical_extent_cap == cg::max_logical);
static_assert(transfer_extent_cap == cg::chunk_bytes);

struct GenerationAuthority {
    std::uint64_t generation{};
    cg::Digest manifest_sha{};
    std::uint32_t logical_extent{};
    bool operator==(const GenerationAuthority&) const noexcept = default;
};

class EmitSession;

// A new immutable object owns the moved Reader, with no mutable Reader alias
// exposed by this type. Reader::open separately proves the expected previous
// manifest and full stored/decoded digest closure before this can be bound.
class BoundGeneration final {
public:
    using Owner = std::shared_ptr<const BoundGeneration>;
    ~BoundGeneration() = default;
    BoundGeneration(const BoundGeneration&) = delete;
    BoundGeneration& operator=(const BoundGeneration&) = delete;
    BoundGeneration(BoundGeneration&&) = delete;
    BoundGeneration& operator=(BoundGeneration&&) = delete;

    [[nodiscard]] static Owner bind(cg::Reader&& reader, const GenerationAuthority& expected) {
        if (expected.generation == 0 || expected.logical_extent > logical_extent_cap ||
            reader.generation() != expected.generation || reader.manifest_sha() != expected.manifest_sha ||
            reader.size() != expected.logical_extent) {
            throw std::invalid_argument("CFAPI_EMIT_BIND_AUTHORITY");
        }
        // Check before moving: a rejected identity never consumes the Reader.
        // On success the allocated object and contained Reader are both const.
        return Owner(new const BoundGeneration(expected, std::move(reader)));
    }

    [[nodiscard]] const GenerationAuthority& authority() const noexcept { return authority_; }

private:
    friend class EmitSession;
    BoundGeneration(const GenerationAuthority& authority, cg::Reader&& reader) noexcept
        : authority_(authority), reader_(std::move(reader)) {}
    const GenerationAuthority authority_;
    const cg::Reader reader_;
};

// An owning immutable byte object, not a borrowed span. A sink which retains
// any data beyond the call MUST retain an owning copy. Known acceptance means
// the whole range was accepted with known retirement; known refusal means no
// part was accepted and retirement is known. Every ambiguous result is
// unknown. No sink may signal known completion while claiming unknown use.
using TransferPayload = std::shared_ptr<const cg::Bytes>;
enum class SinkDecision : std::uint8_t { accepted, refused, unknown };

enum class EmitState : std::uint8_t {
    not_started,
    complete,
    authority_refused,
    request_refused,
    read_failed,
    sink_refused,
    sink_unknown,
};

struct EmitProgress {
    EmitState state{EmitState::not_started};
    std::optional<PlanStatus> plan_status{};
    std::uint32_t aligned_offset{};
    std::uint32_t planned_ranges{};
    std::uint32_t planned_bytes{};
    std::uint32_t sink_calls{};
    std::uint32_t accepted_ranges{};
    std::uint32_t accepted_bytes{};
    std::optional<TransferRange> unknown_range{};
    bool operator==(const EmitProgress&) const noexcept = default;
};

struct EmitAttempt {
    bool first_attempt{};
    EmitProgress progress{};
};

// One-shot, single-caller state for one exact request. No lock is held through
// decoding or the sink call; the native owner must separately serialize use
// of a session and retain the authority/callback context until retirement.
// Partial known acceptance is irreversible here; there is no rollback or
// automatic successor/retry. If the current sink is unknown, the session
// retains its exact owning payload and range until an external retirement
// protocol takes custody. Destroying a session is not a retirement receipt.
class EmitSession final {
public:
    explicit EmitSession(BoundGeneration::Owner generation) noexcept
        : generation_(std::move(generation)) {}
    EmitSession(const EmitSession&) = delete;
    EmitSession& operator=(const EmitSession&) = delete;
    EmitSession(EmitSession&&) = delete;
    EmitSession& operator=(EmitSession&&) = delete;

    [[nodiscard]] EmitProgress progress() const noexcept { return progress_; }
    [[nodiscard]] TransferPayload retained_unknown() const noexcept {
        return progress_.state == EmitState::sink_unknown ? pending_ : TransferPayload{};
    }

    template<class Sink>
    requires requires(Sink& sink, TransferRange range, TransferPayload payload) {
        { sink(range, payload) } -> std::same_as<SinkDecision>;
    }
    [[nodiscard]] EmitAttempt run(const Request& request,
                                  const GenerationAuthority& expected,
                                  Sink& sink) noexcept {
        if (started_) {
            return {false, progress_};
        }
        started_ = true;
        if (!generation_ || generation_->authority_ != expected ||
            request.logical_extent != static_cast<std::int64_t>(expected.logical_extent)) {
            return finish(EmitState::authority_refused);
        }
        TransferPlan plan{};
        const auto status = plan_transfers(request, plan);
        progress_.plan_status = status;
        if (status != PlanStatus::ok || !validate_plan(request, plan)) {
            return finish(EmitState::request_refused);
        }
        progress_.aligned_offset = plan.aligned_offset;
        progress_.planned_ranges = plan.count;
        progress_.planned_bytes = plan.aligned_length;
        for (std::uint32_t ordinal = 0; ordinal < plan.count; ++ordinal) {
            const auto range = plan.ranges[static_cast<std::size_t>(ordinal)];
            if (!valid_transfer(expected.logical_extent, range.offset, range.length) ||
                range.length > progress_.planned_bytes - progress_.accepted_bytes) {
                return finish(EmitState::read_failed);
            }
            // No sink call until this entire subrange has decoded and verified.
            // Reader uses private immutable stored bytes, including any touched
            // adjacent record, and returns no partial plaintext on failure.
            try {
                auto bytes = generation_->reader_.read(range.offset, range.length);
                if (bytes.size() != range.length) {
                    return finish(EmitState::read_failed);
                }
                pending_ = std::make_shared<const cg::Bytes>(std::move(bytes));
            } catch (...) {
                return finish(EmitState::read_failed);
            }
            ++progress_.sink_calls;
            SinkDecision decision = SinkDecision::unknown;
            try {
                decision = sink(range, pending_);
            } catch (...) {
                progress_.unknown_range = range;
                return finish(EmitState::sink_unknown);
            }
            if (decision == SinkDecision::accepted) {
                ++progress_.accepted_ranges;
                progress_.accepted_bytes += range.length;
                pending_.reset();
            } else if (decision == SinkDecision::refused) {
                pending_.reset();
                return finish(EmitState::sink_refused);
            } else {
                // Includes unknown enum representations; no accepted bytes
                // credited to this attempted range and no further sink call.
                progress_.unknown_range = range;
                return finish(EmitState::sink_unknown);
            }
        }
        return finish(EmitState::complete);
    }

private:
    [[nodiscard]] EmitAttempt finish(EmitState state) noexcept {
        progress_.state = state;
        return {true, progress_};
    }
    const BoundGeneration::Owner generation_;
    TransferPayload pending_{};
    EmitProgress progress_{};
    bool started_{};
};

} // namespace flitz::clean_cfapi
