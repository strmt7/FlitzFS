#pragma once

// Original bounded generation/claim bridge shared by a future Windows
// callback and synthetic controls. No Windows, file, driver, auth or IO.
// The native caller independently establishes the immutable authority,
// callback record, deadline, synchronous direct result and disconnect quiet.
#include "clean_cfapi_emit.hpp"
#include "clean_cfapi_request_ledger.hpp"
#include <array>
#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>

namespace flitz::clean_cfapi {

inline constexpr std::size_t native_claim_fixture_cap = 64;
inline constexpr std::uint32_t native_cancel_fixture_cap = 256;
inline constexpr std::size_t native_payload_fixture_cap =
    native_claim_fixture_cap * static_cast<std::size_t>(transfer_extent_cap);

enum class DirectClaimResult : std::uint8_t { positive, unknown };
enum class ClaimNextKind : std::uint8_t { ready, terminal, hold };
enum class ClaimEmitKind : std::uint8_t { positive, stale_discarded, hold };

struct ClaimNext {
    ClaimNextKind kind{ClaimNextKind::hold};
    LedgerClaim claim{};
};
struct ClaimEmit {
    ClaimEmitKind kind{ClaimEmitKind::hold};
    std::uint32_t credited_bytes{};
};
struct ClaimBridgeObservation {
    LedgerObservation ledger{};
    std::size_t retained{};
    std::size_t known_positive{};
    std::size_t uncertain{};
    std::size_t retained_bytes{};
    bool fatal{};
    bool disconnect_fenced{};
    bool released{};
};

// A direct-positive ledger retirement is the application claim's known
// synchronous result. Every submitted immutable payload independently stays
// owned by this epoch until an externally proved disconnect and quiet. No
// platform pointer lifetime, physical durability or security authority is
// inferred. An unknown direct or state transition keeps its owner indefinitely
// until the outer disposable process's separately controlled lifetime ends.
class EmitClaimBridge final {
    using Ledger = BoundedRequestLedger<static_cast<std::uint32_t>(native_claim_fixture_cap),
                                        native_cancel_fixture_cap>;
    enum class SlotState : std::uint8_t { empty, reserved, submitting, positive, unknown };
    struct Slot {
        SlotState state{SlotState::empty};
        LedgerRequestKey key{};
        LedgerClaim claim{};
        TransferPayload payload{};
    };
    enum class SinkState : std::uint8_t { none, positive, stale, refused, unknown };

public:
    EmitClaimBridge(LedgerAuthority authority, BoundGeneration::Owner generation)
        : authority_(authority), generation_(std::move(generation)),
          ledger_(authority_, LedgerRecovery::ordinary_only) {
        if (!generation_ || !ledger_.observe().valid ||
            generation_->authority() != generation_authority()) {
            throw std::invalid_argument("CFAPI_CLAIM_BRIDGE_AUTHORITY");
        }
    }
    EmitClaimBridge(const EmitClaimBridge&) = delete;
    EmitClaimBridge& operator=(const EmitClaimBridge&) = delete;
    EmitClaimBridge(EmitClaimBridge&&) = delete;
    EmitClaimBridge& operator=(EmitClaimBridge&&) = delete;

    [[nodiscard]] bool fatal() const noexcept {
        return fatal_.load(std::memory_order_acquire);
    }

    // Malformed input in an independently known callback context fences this
    // bridge; callers must not use a foreign event to grant native authority.
    void fence_bad() noexcept {
        fatal_.store(true, std::memory_order_release);
        try {
            const std::lock_guard lock(mutex_);
            latch_locked();
        } catch (...) {
            // The atomic fatal latch still prevents every future grant.
        }
    }

    [[nodiscard]] bool admit(const LedgerAuthority& authority, const LedgerRequestKey& key,
                             const Request& required, LedgerFetch fetch) noexcept {
        try {
            const std::lock_guard lock(mutex_);
            if (disconnect_fenced_ || released_ || !linearize_locked()) return false;
            if (ledger_.admit(authority, key, required, fetch) != LedgerStatus::accepted) {
                latch_locked();
                return false;
            }
            return true;
        } catch (...) {
            fatal_.store(true, std::memory_order_release);
            return false;
        }
    }

    [[nodiscard]] bool cancel(const LedgerAuthority& authority, const LedgerRequestKey& key,
                              std::int64_t offset, std::int64_t length,
                              LedgerCancel reason) noexcept {
        try {
            const std::lock_guard lock(mutex_);
            if (disconnect_fenced_ || released_ || !linearize_locked()) return false;
            const auto outcome = ledger_.cancel(authority, key, offset, length, reason);
            if (outcome != LedgerStatus::accepted && outcome != LedgerStatus::idempotent) {
                latch_locked();
                return false;
            }
            return true;
        } catch (...) {
            fatal_.store(true, std::memory_order_release);
            return false;
        }
    }

    // Only one bounded claim from the exact request's current live need.
    // The total cap includes every issued stale/unsubmitted claim, not just
    // submitted payloads. A refused or unknown claim is never replayed.
    [[nodiscard]] ClaimNext next(const LedgerAuthority& authority,
                                  const LedgerRequestKey& key) noexcept {
        try {
            const std::lock_guard lock(mutex_);
            if (disconnect_fenced_ || released_ || !linearize_locked()) return {};
            LedgerRequestObservation observation{};
            if (ledger_.observe_request(authority, key, observation) != LedgerStatus::accepted) {
                latch_locked();
                return {};
            }
            if (observation.state == LedgerState::terminal_done ||
                observation.state == LedgerState::terminal_cancelled) {
                return {ClaimNextKind::terminal, {}};
            }
            LedgerClaim claim{};
            if (ledger_.claim(authority, key, claim) != LedgerStatus::accepted ||
                claim.token == 0 || claim.token > native_claim_fixture_cap ||
                !valid_transfer(authority_.logical_extent, claim.range.offset, claim.range.length)) {
                latch_locked();
                return {};
            }
            return {ClaimNextKind::ready, claim};
        } catch (...) {
            fatal_.store(true, std::memory_order_release);
            return {};
        }
    }

    // Direct is the caller's exact platform seam. Live is a bounded external
    // deadline predicate. Neither is called with the state mutex held.
    template<class Direct, class Live>
    requires requires(Direct& direct, Live& live, TransferRange range, TransferPayload payload) {
        { direct(range, payload) } -> std::same_as<DirectClaimResult>;
        { live() } -> std::same_as<bool>;
    }
    [[nodiscard]] ClaimEmit emit(const LedgerAuthority& authority, const LedgerRequestKey& key,
                                 const LedgerClaim& claim, Direct& direct, Live& live) noexcept {
        if (!call_live(live)) {
            fail_unsubmitted(authority, key, claim);
            return {};
        }
        try {
            const std::lock_guard lock(mutex_);
            const auto state = exact_prepared_locked(authority, key, claim);
            if (state == LedgerState::prepared_stale && !disconnect_fenced_ && !released_ &&
                linearize_locked()) {
                if (ledger_.discard(authority_, key, claim, true) == LedgerStatus::accepted) {
                    return {ClaimEmitKind::stale_discarded, 0};
                }
                latch_locked();
                return {};
            }
            if (state != LedgerState::prepared || fatal() || disconnect_fenced_ || released_) {
                discard_fenced_locked(authority, key, claim);
                return {};
            }
        } catch (...) {
            fatal_.store(true, std::memory_order_release);
            return {};
        }

        // Decode and allocation are entirely outside the lock. The exact
        // claim already has aligned geometry and must produce one range.
        EmitSession session(generation_);
        SinkState state = SinkState::none;
        auto sink = [&](TransferRange range, TransferPayload payload) noexcept {
            if (state != SinkState::none || range != claim.range || !payload ||
                payload->size() != range.length || !call_live(live)) {
                fail_unsubmitted(authority, key, claim);
                state = SinkState::refused;
                return SinkDecision::refused;
            }
            try {
                const std::lock_guard lock(mutex_);
                const auto prepared = exact_prepared_locked(authority, key, claim);
                if (prepared == LedgerState::prepared_stale && !disconnect_fenced_ && !released_ &&
                    linearize_locked()) {
                    if (ledger_.discard(authority_, key, claim, true) == LedgerStatus::accepted) {
                        state = SinkState::stale;
                        return SinkDecision::refused;
                    }
                    latch_locked();
                    state = SinkState::refused;
                    return SinkDecision::refused;
                }
                if (prepared != LedgerState::prepared || fatal() || disconnect_fenced_ || released_) {
                    discard_fenced_locked(authority, key, claim);
                    state = SinkState::refused;
                    return SinkDecision::refused;
                }
                auto& slot = slots_[static_cast<std::size_t>(claim.token - 1u)];
                if (slot.state != SlotState::empty || slot.payload) {
                    discard_fenced_locked(authority, key, claim);
                    state = SinkState::refused;
                    return SinkDecision::refused;
                }
                // Independent owning copy exists before a possible platform
                // action. A reserved/incomplete owner is never overwritten.
                slot = {SlotState::reserved, key, claim, payload};
                // This RMW is the arm point, after reservation. A fatal
                // store ordered before it denies the call; a store after it
                // cannot revoke an already armed exact synchronous action.
                // Keep the reserved owner on a denied arm, even though no
                // platform call occurred; discard only the application claim.
                if (!linearize_locked()) {
                    discard_fenced_locked(authority, key, claim);
                    state = SinkState::refused;
                    return SinkDecision::refused;
                }
                if (ledger_.begin_submit(authority_, key, claim) != LedgerStatus::accepted) {
                    latch_locked();
                    state = SinkState::unknown;
                    return SinkDecision::unknown;
                }
                slot.state = SlotState::submitting;
            } catch (...) {
                fatal_.store(true, std::memory_order_release);
                state = SinkState::unknown;
                return SinkDecision::unknown;
            }

            // No lock here, including when authenticated partial cancellation
            // races an in-flight call. There is intentionally no retry.
            DirectClaimResult direct_result = DirectClaimResult::unknown;
            try {
                direct_result = direct(range, payload);
            } catch (...) {
                direct_result = DirectClaimResult::unknown;
            }
            const bool positive = direct_result == DirectClaimResult::positive && call_live(live);
            if (!positive) fatal_.store(true, std::memory_order_release);
            try {
                const std::lock_guard lock(mutex_);
                auto& slot = slots_[static_cast<std::size_t>(claim.token - 1u)];
                if (slot.state != SlotState::submitting || slot.key != key ||
                    slot.claim != claim || slot.payload != payload) {
                    latch_locked();
                    state = SinkState::unknown;
                    return SinkDecision::unknown;
                }
                if (!positive) {
                    slot.state = SlotState::unknown;
                    const auto outcome = ledger_.complete(authority_, key, claim, LedgerCompletion::unknown);
                    if (outcome != LedgerStatus::owner_unknown) latch_locked();
                    state = SinkState::unknown;
                    return SinkDecision::unknown;
                }
                // Before a prior fatal, positive completion may change
                // live need. After it, fence first so the same exact known
                // owner only retires (without granting new work). Keep the
                // independent payload in either case.
                static_cast<void>(linearize_locked());
                if (ledger_.complete(authority_, key, claim, LedgerCompletion::known_positive) !=
                    LedgerStatus::accepted) {
                    latch_locked();
                    slot.state = SlotState::unknown;
                    state = SinkState::unknown;
                    return SinkDecision::unknown;
                }
                slot.state = SlotState::positive;
                state = SinkState::positive;
                return SinkDecision::accepted;
            } catch (...) {
                fatal_.store(true, std::memory_order_release);
                state = SinkState::unknown;
                return SinkDecision::unknown;
            }
        };
        const Request request{static_cast<std::int64_t>(authority_.logical_extent),
                              static_cast<std::int64_t>(claim.range.offset),
                              static_cast<std::int64_t>(claim.range.length)};
        const auto attempt = session.run(request, generation_authority(), sink);
        const auto result = attempt.progress;
        if (state == SinkState::positive && attempt.first_attempt &&
            result.state == EmitState::complete && result.planned_ranges == 1 &&
            result.sink_calls == 1 && result.accepted_ranges == 1 &&
            result.accepted_bytes == claim.range.length &&
            result.planned_bytes == claim.range.length && !result.unknown_range) {
            return {fatal() ? ClaimEmitKind::hold : ClaimEmitKind::positive, claim.range.length};
        }
        if (state == SinkState::stale && attempt.first_attempt &&
            result.state == EmitState::sink_refused && result.sink_calls == 1 &&
            result.accepted_bytes == 0 && !fatal()) {
            return {ClaimEmitKind::stale_discarded, 0};
        }
        if (state == SinkState::none) fail_unsubmitted(authority, key, claim);
        else if (state != SinkState::refused) fence_bad();
        return {};
    }

    // The external owner sets this fence before actual CfDisconnectSyncRoot.
    // A race may complete a previously submitting known direct; no new
    // request/claim is allowed. No ownership is freed by this method.
    [[nodiscard]] bool fence_disconnect() noexcept {
        try {
            const std::lock_guard lock(mutex_);
            if (disconnect_fenced_ || released_ || !linearize_locked()) return false;
            if (ledger_.fence(authority_, LedgerFence::disconnecting) != LedgerStatus::accepted) {
                latch_locked();
                return false;
            }
            disconnect_fenced_ = true;
            return true;
        } catch (...) {
            fatal_.store(true, std::memory_order_release);
            return false;
        }
    }

    // The external native owner must prove both exact successful disconnect
    // and no active callbacks. This portable method checks only the internal
    // ownership relation. On refusal it never frees any retained payload.
    [[nodiscard]] bool retire_payloads(bool disconnect_known, bool quiet_known) noexcept {
        try {
            const std::lock_guard lock(mutex_);
            if (!disconnect_known || !quiet_known || fatal() || !disconnect_fenced_ || released_) return false;
            const auto observation = ledger_.observe();
            if (observation.active != 0 || observation.outstanding_owners != 0 ||
                !observation.fenced) return false;
            std::size_t retained_bytes = 0;
            for (std::size_t i = 0; i < slots_.size(); ++i) {
                const auto& slot = slots_[i];
                if (slot.state == SlotState::empty) {
                    if (slot.payload || slot.claim != LedgerClaim{}) return false;
                    continue;
                }
                if (slot.state != SlotState::positive || !slot.payload ||
                    slot.claim.token != i + 1u ||
                    !valid_transfer(authority_.logical_extent, slot.claim.range.offset, slot.claim.range.length) ||
                    slot.payload->size() != slot.claim.range.length ||
                    slot.payload->size() > native_payload_fixture_cap - retained_bytes) return false;
                retained_bytes += slot.payload->size();
            }
            // Last release point, after the complete roster. No payload
            // may be freed when fatal was already ordered before it.
            if (!linearize_locked()) return false;
            for (auto& slot : slots_) slot = {};
            released_ = true;
            return true;
        } catch (...) {
            fatal_.store(true, std::memory_order_release);
            return false;
        }
    }

    [[nodiscard]] ClaimBridgeObservation observe() noexcept {
        ClaimBridgeObservation result{};
        try {
            const std::lock_guard lock(mutex_);
            result.ledger = ledger_.observe();
            result.disconnect_fenced = disconnect_fenced_;
            result.released = released_;
            for (const auto& slot : slots_) {
                if (slot.state == SlotState::empty) continue;
                ++result.retained;
                if (slot.state == SlotState::positive) ++result.known_positive;
                else ++result.uncertain;
                if (slot.payload) result.retained_bytes += slot.payload->size();
            }
        } catch (...) {
            fatal_.store(true, std::memory_order_release);
        }
        result.fatal = fatal();
        return result;
    }

private:
    [[nodiscard]] GenerationAuthority generation_authority() const noexcept {
        return {authority_.generation, authority_.manifest_sha, authority_.logical_extent};
    }
    // A successful false-to-false strong RMW is a modification in the
    // same atomic order as every fatal store. Called only under mutex_,
    // immediately before granting mutable state, arming a reserved owner,
    // completing known receipt, or releasing a proved final roster.
    [[nodiscard]] bool linearize_locked() noexcept {
        bool expected = false;
        if (fatal_.compare_exchange_strong(expected, false, std::memory_order_acq_rel,
                                           std::memory_order_acquire)) return true;
        latch_locked();
        return false;
    }
    void latch_locked() noexcept {
        fatal_.store(true, std::memory_order_release);
        static_cast<void>(ledger_.fence(authority_, LedgerFence::uncertain_adapter));
    }
    [[nodiscard]] LedgerState exact_prepared_locked(const LedgerAuthority& authority,
                                                     const LedgerRequestKey& key,
                                                     const LedgerClaim& claim) noexcept {
        LedgerRequestObservation observation{};
        if (claim.token == 0 || claim.token > native_claim_fixture_cap ||
            ledger_.observe_request(authority, key, observation) != LedgerStatus::accepted ||
            observation.owner != claim) return LedgerState::unknown;
        return observation.state;
    }
    void discard_fenced_locked(const LedgerAuthority& authority, const LedgerRequestKey& key,
                               const LedgerClaim& claim) noexcept {
        const auto state = exact_prepared_locked(authority, key, claim);
        latch_locked();
        if (state == LedgerState::prepared || state == LedgerState::prepared_stale) {
            static_cast<void>(ledger_.discard(authority_, key, claim, true));
        }
    }
    void fail_unsubmitted(const LedgerAuthority& authority, const LedgerRequestKey& key,
                          const LedgerClaim& claim) noexcept {
        fatal_.store(true, std::memory_order_release);
        try {
            const std::lock_guard lock(mutex_);
            discard_fenced_locked(authority, key, claim);
        } catch (...) {
            // A lock failure cannot grant or retire an uncertain owner.
        }
    }
    template<class Live>
    [[nodiscard]] static bool call_live(Live& live) noexcept {
        try {
            return live();
        } catch (...) {
            return false;
        }
    }

    const LedgerAuthority authority_;
    const BoundGeneration::Owner generation_;
    Ledger ledger_;
    std::mutex mutex_;
    std::atomic<bool> fatal_{false};
    bool disconnect_fenced_{};
    bool released_{};
    std::array<Slot, native_claim_fixture_cap> slots_{};
};

static_assert(native_payload_fixture_cap == 4u * 1024u * 1024u);

} // namespace flitz::clean_cfapi
