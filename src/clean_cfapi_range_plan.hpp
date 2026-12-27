#pragma once

// Original bounded Cloud Files transfer geometry. No Windows headers, IO,
// callback authorization, generation mutation, memory allocation or dispatch.
// The caller must independently verify a current immutable generation and the
// exact callback identity, cancellation, deadline and transport lifecycle.
#include <array>
#include <cstddef>
#include <cstdint>

namespace flitz::clean_cfapi {

inline constexpr std::uint32_t logical_extent_cap = 16u * 1024u * 1024u;
inline constexpr std::uint32_t transfer_alignment = 4096u;
inline constexpr std::uint32_t transfer_extent_cap = 65536u;
inline constexpr std::size_t max_transfer_count =
    static_cast<std::size_t>(logical_extent_cap / transfer_extent_cap);
static_assert(logical_extent_cap % transfer_extent_cap == 0);
static_assert(transfer_extent_cap % transfer_alignment == 0);

enum class PlanStatus : std::uint8_t {
    ok,
    invalid_logical_extent,
    invalid_required_offset,
    invalid_required_length,
    required_overrun,
    internal_geometry,
};

struct Request {
    std::int64_t logical_extent{};
    std::int64_t required_offset{};
    std::int64_t required_length{};
};

struct TransferRange {
    std::uint32_t offset{};
    std::uint32_t length{};
    constexpr bool operator==(const TransferRange&) const noexcept = default;
};

struct TransferPlan {
    std::uint32_t logical_extent{};
    std::uint32_t required_offset{};
    std::uint32_t required_length{}; // normalized positive extent
    bool required_to_eof{};
    std::uint32_t aligned_offset{};
    std::uint32_t aligned_length{};
    std::uint32_t count{};
    std::array<TransferRange, max_transfer_count> ranges{};
    constexpr bool operator==(const TransferPlan&) const noexcept = default;
};

// Offset always page aligned; length page aligned except when its exact end
// equals logical EOF. This deliberately does not admit a transfer beyond EOF.
[[nodiscard]] constexpr bool valid_transfer(std::int64_t logical,
                                             std::int64_t offset,
                                             std::int64_t length) noexcept {
    if (logical <= 0 || logical > logical_extent_cap ||
        offset < 0 || offset >= logical ||
        length <= 0 || length > transfer_extent_cap ||
        length > logical - offset) {
        return false;
    }
    return offset % transfer_alignment == 0 &&
           (length % transfer_alignment == 0 || length == logical - offset);
}

// Produces the unique aligned covering partition into successive 64 KiB
// transfers, with only the final segment allowed shorter. Required length -1
// denotes the remaining logical extent; all other accepted lengths are >0.
// On any refusal, destination remains byte-for-field unchanged.
[[nodiscard]] constexpr PlanStatus plan_transfers(const Request& request,
                                                   TransferPlan& destination) noexcept {
    const auto logical = request.logical_extent;
    const auto offset = request.required_offset;
    const auto input_length = request.required_length;
    if (logical <= 0 || logical > logical_extent_cap) {
        return PlanStatus::invalid_logical_extent;
    }
    if (offset < 0 || offset >= logical) {
        return PlanStatus::invalid_required_offset;
    }
    if (input_length != -1 && input_length <= 0) {
        return PlanStatus::invalid_required_length;
    }
    const auto remaining = logical - offset;
    const auto requested = input_length == -1 ? remaining : input_length;
    if (requested > remaining) {
        return PlanStatus::required_overrun;
    }
    // All signed inputs and additions are now bounded by logical_extent_cap.
    const auto size = static_cast<std::uint32_t>(logical);
    const auto begin = static_cast<std::uint32_t>(offset);
    const auto length = static_cast<std::uint32_t>(requested);
    const auto requested_end = begin + length;
    const auto aligned_begin = begin - begin % transfer_alignment;
    const auto remainder = requested_end % transfer_alignment;
    const auto rounded_end = remainder == 0 ? requested_end :
        requested_end + (transfer_alignment - remainder);
    const auto aligned_end = rounded_end < size ? rounded_end : size;
    const auto extent = aligned_end - aligned_begin;
    const auto count = (extent + transfer_extent_cap - 1u) / transfer_extent_cap;
    if (aligned_begin > begin || aligned_end < requested_end || extent == 0 ||
        count == 0 || count > max_transfer_count) {
        return PlanStatus::internal_geometry;
    }

    TransferPlan candidate{};
    candidate.logical_extent = size;
    candidate.required_offset = begin;
    candidate.required_length = length;
    candidate.required_to_eof = input_length == -1;
    candidate.aligned_offset = aligned_begin;
    candidate.aligned_length = extent;
    candidate.count = count;
    auto cursor = aligned_begin;
    for (std::uint32_t ordinal = 0; ordinal < count; ++ordinal) {
        const auto left = aligned_end - cursor;
        const auto take = left < transfer_extent_cap ? left : transfer_extent_cap;
        if (!valid_transfer(size, cursor, take) ||
            (ordinal + 1u < count && take != transfer_extent_cap)) {
            return PlanStatus::internal_geometry;
        }
        candidate.ranges[static_cast<std::size_t>(ordinal)] = {cursor, take};
        cursor += take;
    }
    if (cursor != aligned_end) {
        return PlanStatus::internal_geometry;
    }
    destination = candidate;
    return PlanStatus::ok;
}

// Re-derive from the exact externally supplied request. This is a geometric
// equality check only; it confers no callback/identity or transfer authority.
[[nodiscard]] constexpr bool validate_plan(const Request& request,
                                            const TransferPlan& observed) noexcept {
    TransferPlan expected{};
    return plan_transfers(request, expected) == PlanStatus::ok && expected == observed;
}

} // namespace flitz::clean_cfapi
