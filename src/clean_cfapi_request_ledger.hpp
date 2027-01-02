#pragma once

// Original bounded Cloud Files per-request cancellation and claim custody.
// No Windows types, IO, decoder, callback authority, locks or allocation.
// Caller serializes these short transitions, keeps exact native/Reader owners,
// then unlocks before decode or CfExecute. A result is not hydrated-file proof.
#include "clean_cfapi_range_plan.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace flitz::clean_cfapi {

inline constexpr std::size_t ledger_active_cap = 8;
inline constexpr std::size_t ledger_birth_cap = 64;
inline constexpr std::size_t ledger_interval_cap = 32;
inline constexpr std::uint32_t ledger_claim_cap = 32768;
inline constexpr std::uint32_t ledger_cancel_change_cap = 4096;

using LedgerOpaqueKey = std::array<std::uint8_t, 8>;
using LedgerDigest = std::array<std::uint8_t, 32>;

// Opaque byte equality only. The native adapter separately checks the exact
// SDK representation and original keys, identity, root and generation.
struct LedgerAuthority {
    std::uint64_t epoch{};
    LedgerOpaqueKey connection{};
    std::uint32_t volume_serial{};
    std::uint64_t root_file_id{};
    std::uint64_t placeholder_file_id{};
    LedgerDigest placeholder_identity_sha{};
    std::uint64_t generation{};
    LedgerDigest manifest_sha{};
    std::uint32_t logical_extent{};
    constexpr bool operator==(const LedgerAuthority&) const noexcept = default;
};

struct LedgerRequestKey {
    LedgerOpaqueKey transfer{};
    LedgerOpaqueKey request{};
    constexpr bool operator==(const LedgerRequestKey&) const noexcept = default;
};

enum class LedgerFetch : std::uint8_t { normal, explicit_hydration, recover };
enum class LedgerCancel : std::uint8_t { io_timeout, io_aborted, unspecified };
enum class LedgerRecovery : std::uint8_t { ordinary_only, exact_cold_external };
enum class LedgerCompletion : std::uint8_t { known_positive, known_failure, unknown };
enum class LedgerFence : std::uint8_t { invalid_native_relation, uncertain_adapter, disconnecting };

enum class LedgerStatus : std::uint8_t {
    accepted,
    idempotent,
    invalid_authority,
    invalid_key,
    duplicate_key,
    invalid_geometry,
    invalid_kind,
    recover_not_authorized,
    active_cap,
    birth_cap,
    fenced,
    claim_cap,
    cancel_cap,
    interval_cap,
    invalid_state,
    invalid_claim,
    owner_unknown,
    known_failure,
    internal_geometry,
};

enum class LedgerState : std::uint8_t {
    empty,
    ready,
    prepared,
    prepared_stale,
    submitting,
    terminal_done,
    terminal_cancelled,
    terminal_failed,
    fenced,
    unknown,
};

struct LedgerInterval {
    std::uint32_t begin{};
    std::uint32_t end{}; // exclusive
    constexpr bool operator==(const LedgerInterval&) const noexcept = default;
};

struct LedgerClaim {
    std::uint32_t token{}; // nonzero, never reused in this epoch
    TransferRange range{};
    constexpr bool operator==(const LedgerClaim&) const noexcept = default;
};

struct LedgerNeed {
    std::size_t count{};
    std::array<LedgerInterval, ledger_interval_cap> intervals{};
    constexpr bool operator==(const LedgerNeed&) const noexcept = default;
};

struct LedgerRequestObservation {
    LedgerState state{};
    LedgerInterval original{};
    LedgerNeed live{};
    LedgerClaim owner{};
    bool cancel_during_submit{};
    bool need_authoritative{}; // geometric observation only; not native authority
    constexpr bool operator==(const LedgerRequestObservation&) const noexcept = default;
};

struct LedgerObservation {
    std::size_t births{};
    std::size_t active{};
    std::size_t outstanding_owners{};
    std::uint32_t claims_issued{};
    std::uint32_t cancel_changes{};
    bool valid{};
    bool fenced{};
    constexpr bool operator==(const LedgerObservation&) const noexcept = default;
};

namespace ledger_detail {

enum class Difference : std::uint8_t { unchanged, changed, overflow, invalid };

[[nodiscard]] constexpr bool valid_need(const LedgerNeed& need,
                                        std::uint32_t logical) noexcept {
    if (need.count > need.intervals.size()) {
        return false;
    }
    for (std::size_t i = 0; i < need.count; ++i) {
        const auto row = need.intervals[i];
        if (row.begin >= row.end || row.end > logical ||
            (i != 0 && need.intervals[i - 1].end >= row.begin)) {
            return false;
        }
    }
    for (std::size_t i = need.count; i < need.intervals.size(); ++i) {
        if (need.intervals[i] != LedgerInterval{}) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] constexpr bool append(LedgerNeed& out, LedgerInterval row) noexcept {
    if (row.begin >= row.end || out.count >= out.intervals.size() ||
        (out.count != 0 && out.intervals[out.count - 1].end >= row.begin)) {
        return false;
    }
    out.intervals[out.count] = row;
    ++out.count;
    return true;
}

// The destination remains unchanged unless the complete candidate is valid.
[[nodiscard]] constexpr Difference subtract(const LedgerNeed& source,
                                             std::uint32_t logical,
                                             LedgerInterval cut,
                                             LedgerNeed& destination) noexcept {
    if (!valid_need(source, logical) || cut.begin >= cut.end || cut.end > logical) {
        return Difference::invalid;
    }
    LedgerNeed candidate{};
    bool changed = false;
    for (std::size_t i = 0; i < source.count; ++i) {
        const auto row = source.intervals[i];
        if (cut.end <= row.begin || cut.begin >= row.end) {
            if (!append(candidate, row)) {
                return Difference::overflow;
            }
        } else {
            changed = true;
            if (row.begin < cut.begin && !append(candidate, {row.begin, cut.begin})) {
                return Difference::overflow;
            }
            if (cut.end < row.end && !append(candidate, {cut.end, row.end})) {
                return Difference::overflow;
            }
        }
    }
    if (!valid_need(candidate, logical)) {
        return Difference::invalid;
    }
    destination = candidate;
    return changed ? Difference::changed : Difference::unchanged;
}

[[nodiscard]] constexpr bool valid_authority(const LedgerAuthority& authority) noexcept {
    return authority.epoch != 0 && authority.root_file_id != 0 &&
           authority.placeholder_file_id != 0 &&
           authority.root_file_id != authority.placeholder_file_id &&
           authority.logical_extent <= logical_extent_cap;
}

[[nodiscard]] constexpr bool active(LedgerState state) noexcept {
    return state == LedgerState::ready || state == LedgerState::prepared ||
           state == LedgerState::prepared_stale || state == LedgerState::submitting;
}

} // namespace ledger_detail

// Compile-time narrower profiles only for scaled directed controls; no caller
// can widen production bounds. Production alias below fixes both maxima.
template<std::uint32_t ClaimCap, std::uint32_t CancelChangeCap>
class BoundedRequestLedger {
    static_assert(ClaimCap > 0 && ClaimCap <= ledger_claim_cap);
    static_assert(CancelChangeCap > 0 && CancelChangeCap <= ledger_cancel_change_cap);

    struct Slot {
        LedgerRequestKey key{};
        LedgerState state{};
        LedgerInterval original{};
        LedgerNeed live{};
        LedgerClaim owner{};
        bool original_required_to_eof{};
        bool cancel_during_submit{};
    };

public:
    explicit constexpr BoundedRequestLedger(LedgerAuthority authority,
                                            LedgerRecovery recovery) noexcept
        : authority_(authority), recovery_(recovery), valid_(
            ledger_detail::valid_authority(authority) &&
            (recovery == LedgerRecovery::ordinary_only ||
             recovery == LedgerRecovery::exact_cold_external)) {}

    BoundedRequestLedger(const BoundedRequestLedger&) = delete;
    BoundedRequestLedger& operator=(const BoundedRequestLedger&) = delete;
    BoundedRequestLedger(BoundedRequestLedger&&) = delete;
    BoundedRequestLedger& operator=(BoundedRequestLedger&&) = delete;

    [[nodiscard]] constexpr LedgerObservation observe() const noexcept {
        std::size_t active = 0;
        std::size_t owners = 0;
        for (std::size_t i = 0; i < births_; ++i) {
            if (ledger_detail::active(slots_[i].state)) {
                ++active;
            }
            if (slots_[i].owner.token != 0) {
                ++owners;
            }
        }
        return {births_, active, owners, claims_, cancel_changes_, valid_, fenced_};
    }

    [[nodiscard]] constexpr LedgerStatus observe_request(
        const LedgerAuthority& authority, const LedgerRequestKey& key,
        LedgerRequestObservation& destination) const noexcept {
        if (!matches(authority)) {
            return LedgerStatus::invalid_authority;
        }
        const auto* slot = find(key);
        if (slot == nullptr) {
            return LedgerStatus::invalid_key;
        }
        destination = {slot->state, slot->original, slot->live, slot->owner,
                       slot->cancel_during_submit, !fenced_};
        return LedgerStatus::accepted;
    }

    [[nodiscard]] constexpr LedgerStatus admit(
        const LedgerAuthority& authority, const LedgerRequestKey& key,
        const Request& required, LedgerFetch fetch) noexcept {
        if (!matches(authority)) {
            return LedgerStatus::invalid_authority;
        }
        if (fenced_) {
            return LedgerStatus::fenced;
        }
        if (fetch != LedgerFetch::normal && fetch != LedgerFetch::explicit_hydration &&
            fetch != LedgerFetch::recover) {
            return LedgerStatus::invalid_kind;
        }
        if (fetch == LedgerFetch::recover && recovery_ != LedgerRecovery::exact_cold_external) {
            return LedgerStatus::recover_not_authorized;
        }
        if (find(key) != nullptr) {
            return LedgerStatus::duplicate_key;
        }
        if (births_ >= slots_.size()) {
            return LedgerStatus::birth_cap;
        }
        if (observe().active >= ledger_active_cap) {
            return LedgerStatus::active_cap;
        }
        TransferPlan plan{};
        if (required.logical_extent != static_cast<std::int64_t>(authority_.logical_extent) ||
            plan_transfers(required, plan) != PlanStatus::ok) {
            return LedgerStatus::invalid_geometry;
        }
        Slot candidate{};
        candidate.key = key;
        candidate.state = LedgerState::ready;
        candidate.original = {plan.required_offset, plan.required_offset + plan.required_length};
        candidate.original_required_to_eof = plan.required_to_eof;
        if (!ledger_detail::append(candidate.live, candidate.original) ||
            !ledger_detail::valid_need(candidate.live, authority_.logical_extent)) {
            return LedgerStatus::internal_geometry;
        }
        slots_[births_] = candidate;
        ++births_;
        return LedgerStatus::accepted;
    }

    // Malformed external input is refused without modifying any request. An
    // independently authenticated malformed native cancel must be fenced by the
    // adapter using fence(), not treated as an accepted cancellation.
    [[nodiscard]] constexpr LedgerStatus cancel(
        const LedgerAuthority& authority, const LedgerRequestKey& key,
        std::int64_t offset, std::int64_t length, LedgerCancel reason) noexcept {
        if (!matches(authority)) {
            return LedgerStatus::invalid_authority;
        }
        if (fenced_) {
            return LedgerStatus::fenced;
        }
        if (reason != LedgerCancel::io_timeout && reason != LedgerCancel::io_aborted &&
            reason != LedgerCancel::unspecified) {
            return LedgerStatus::invalid_kind;
        }
        auto* slot = find(key);
        if (slot == nullptr) {
            return LedgerStatus::invalid_key;
        }
        if (offset < 0 || offset < static_cast<std::int64_t>(slot->original.begin) ||
            offset >= static_cast<std::int64_t>(slot->original.end)) {
            return LedgerStatus::invalid_geometry;
        }
        // CF_EOF is admitted only as an exact echo of the original raw
        // to-EOF fetch's entire request. A finite fetch ending at EOF or
        // a subset offset does not authorize a sentinel cancellation.
        const auto remaining = static_cast<std::int64_t>(slot->original.end) - offset;
        const bool exact_original_eof = length == -1 && slot->original_required_to_eof &&
            offset == static_cast<std::int64_t>(slot->original.begin);
        const auto cancel_length = exact_original_eof ? remaining : length;
        if (cancel_length <= 0 || cancel_length > remaining) {
            return LedgerStatus::invalid_geometry;
        }
        const LedgerInterval cut{static_cast<std::uint32_t>(offset),
                                 static_cast<std::uint32_t>(offset + cancel_length)};
        LedgerNeed candidate{};
        const auto difference = ledger_detail::subtract(slot->live, authority_.logical_extent,
                                                         cut, candidate);
        if (difference == ledger_detail::Difference::unchanged) {
            return LedgerStatus::idempotent;
        }
        if (difference == ledger_detail::Difference::overflow) {
            fence_cancel(*slot);
            return LedgerStatus::interval_cap;
        }
        if (difference == ledger_detail::Difference::invalid) {
            fence_cancel(*slot);
            return LedgerStatus::internal_geometry;
        }
        if (cancel_changes_ >= CancelChangeCap) {
            fence_cancel(*slot);
            return LedgerStatus::cancel_cap;
        }
        if (!ledger_detail::active(slot->state)) {
            fence_slot(*slot);
            return LedgerStatus::invalid_state;
        }
        slot->live = candidate;
        ++cancel_changes_;
        if (slot->state == LedgerState::prepared) {
            slot->state = LedgerState::prepared_stale;
        } else if (slot->state == LedgerState::submitting) {
            slot->cancel_during_submit = true;
        } else if (slot->state == LedgerState::ready && slot->live.count == 0) {
            slot->state = LedgerState::terminal_cancelled;
        }
        return LedgerStatus::accepted;
    }

    [[nodiscard]] constexpr LedgerStatus claim(
        const LedgerAuthority& authority, const LedgerRequestKey& key,
        LedgerClaim& destination) noexcept {
        if (!matches(authority)) {
            return LedgerStatus::invalid_authority;
        }
        if (fenced_) {
            return LedgerStatus::fenced;
        }
        auto* slot = find(key);
        if (slot == nullptr) {
            return LedgerStatus::invalid_key;
        }
        if (slot->state != LedgerState::ready || slot->owner.token != 0 || slot->live.count == 0) {
            return LedgerStatus::invalid_state;
        }
        if (claims_ >= ClaimCap) {
            fence_slot(*slot);
            return LedgerStatus::claim_cap;
        }
        if (!ledger_detail::valid_need(slot->live, authority_.logical_extent)) {
            fence_slot(*slot);
            return LedgerStatus::internal_geometry;
        }
        const auto first = slot->live.intervals[0];
        TransferPlan plan{};
        const Request required{static_cast<std::int64_t>(authority_.logical_extent),
                               static_cast<std::int64_t>(first.begin),
                               static_cast<std::int64_t>(first.end - first.begin)};
        if (plan_transfers(required, plan) != PlanStatus::ok || plan.count == 0 ||
            !valid_transfer(required.logical_extent, plan.ranges[0].offset, plan.ranges[0].length)) {
            fence_slot(*slot);
            return LedgerStatus::internal_geometry;
        }
        const LedgerClaim candidate{claims_ + 1u, plan.ranges[0]};
        ++claims_;
        slot->owner = candidate;
        slot->state = LedgerState::prepared;
        slot->cancel_during_submit = false;
        destination = candidate;
        return LedgerStatus::accepted;
    }

    // Exact claim is marked SUBMITTING under caller's short state lock before
    // unlocking to enter CfExecute. A cancel after this point can race it.
    [[nodiscard]] constexpr LedgerStatus begin_submit(
        const LedgerAuthority& authority, const LedgerRequestKey& key,
        const LedgerClaim& owner) noexcept {
        if (!matches(authority)) {
            return LedgerStatus::invalid_authority;
        }
        if (fenced_) {
            return LedgerStatus::fenced;
        }
        auto* slot = find(key);
        if (slot == nullptr) {
            return LedgerStatus::invalid_key;
        }
        if (slot->state != LedgerState::prepared) {
            return LedgerStatus::invalid_state;
        }
        if (!owns(*slot, owner)) {
            return LedgerStatus::invalid_claim;
        }
        slot->state = LedgerState::submitting;
        return LedgerStatus::accepted;
    }

    // PREPARED_STALE never reached a platform call. A fenced PREPARED owner
    // also may discard once; unknown buffer retirement retains the claim.
    [[nodiscard]] constexpr LedgerStatus discard(
        const LedgerAuthority& authority, const LedgerRequestKey& key,
        const LedgerClaim& owner, bool known_buffer_retired) noexcept {
        if (!matches(authority)) {
            return LedgerStatus::invalid_authority;
        }
        auto* slot = find(key);
        if (slot == nullptr) {
            return LedgerStatus::invalid_key;
        }
        if (slot->state != LedgerState::prepared_stale &&
            !(fenced_ && slot->state == LedgerState::prepared)) {
            return LedgerStatus::invalid_state;
        }
        if (!owns(*slot, owner)) {
            return LedgerStatus::invalid_claim;
        }
        if (!known_buffer_retired) {
            slot->state = LedgerState::unknown;
            fenced_ = true;
            return LedgerStatus::owner_unknown;
        }
        slot->owner = {};
        slot->state = fenced_ ? LedgerState::fenced :
            (slot->live.count != 0 ? LedgerState::ready : LedgerState::terminal_cancelled);
        return LedgerStatus::accepted;
    }

    // Completion describes a positive data operation, not a negative ack.
    // Known outcomes mean actual synchronous return AND known buffer retirement.
    // Unknown retains the exact owner, fences epoch, and is never replayed.
    [[nodiscard]] constexpr LedgerStatus complete(
        const LedgerAuthority& authority, const LedgerRequestKey& key,
        const LedgerClaim& owner, LedgerCompletion outcome) noexcept {
        if (!matches(authority)) {
            return LedgerStatus::invalid_authority;
        }
        if (outcome != LedgerCompletion::known_positive &&
            outcome != LedgerCompletion::known_failure &&
            outcome != LedgerCompletion::unknown) {
            return LedgerStatus::invalid_kind;
        }
        auto* slot = find(key);
        if (slot == nullptr) {
            return LedgerStatus::invalid_key;
        }
        if (slot->state != LedgerState::submitting) {
            return LedgerStatus::invalid_state;
        }
        if (!owns(*slot, owner)) {
            return LedgerStatus::invalid_claim;
        }
        if (outcome == LedgerCompletion::unknown) {
            slot->state = LedgerState::unknown;
            fenced_ = true;
            return LedgerStatus::owner_unknown;
        }
        slot->owner = {}; // known retirement only
        if (outcome == LedgerCompletion::known_failure) {
            slot->state = LedgerState::terminal_failed;
            fenced_ = true;
            return LedgerStatus::known_failure;
        }
        if (fenced_) {
            slot->state = LedgerState::fenced;
            return LedgerStatus::accepted; // owner retired, no stale need update
        }
        if (!valid_transfer(authority_.logical_extent, owner.range.offset, owner.range.length)) {
            fence_slot(*slot);
            return LedgerStatus::internal_geometry;
        }
        const LedgerInterval cut{owner.range.offset, owner.range.offset + owner.range.length};
        LedgerNeed candidate{};
        const auto difference = ledger_detail::subtract(slot->live, authority_.logical_extent,
                                                         cut, candidate);
        if (difference == ledger_detail::Difference::invalid ||
            difference == ledger_detail::Difference::overflow) {
            fence_slot(*slot);
            return LedgerStatus::internal_geometry;
        }
        slot->live = candidate;
        slot->state = slot->live.count != 0 ? LedgerState::ready : LedgerState::terminal_done;
        return LedgerStatus::accepted;
    }

    // The independently authorized adapter can stop new grants, yet exact
    // already-issued owner return/discard remains possible. No native disconnect
    // or quiet claim follows from this portable latch.
    [[nodiscard]] constexpr LedgerStatus fence(
        const LedgerAuthority& authority, LedgerFence reason) noexcept {
        if (!matches(authority)) {
            return LedgerStatus::invalid_authority;
        }
        if (reason != LedgerFence::invalid_native_relation &&
            reason != LedgerFence::uncertain_adapter &&
            reason != LedgerFence::disconnecting) {
            return LedgerStatus::invalid_kind;
        }
        if (fenced_) {
            return LedgerStatus::idempotent;
        }
        fenced_ = true;
        return LedgerStatus::accepted;
    }

private:
    [[nodiscard]] constexpr bool matches(const LedgerAuthority& authority) const noexcept {
        return valid_ && authority == authority_;
    }

    [[nodiscard]] constexpr Slot* find(const LedgerRequestKey& key) noexcept {
        for (std::size_t i = 0; i < births_; ++i) {
            if (slots_[i].key == key) {
                return &slots_[i];
            }
        }
        return nullptr;
    }

    [[nodiscard]] constexpr const Slot* find(const LedgerRequestKey& key) const noexcept {
        for (std::size_t i = 0; i < births_; ++i) {
            if (slots_[i].key == key) {
                return &slots_[i];
            }
        }
        return nullptr;
    }

    [[nodiscard]] static constexpr bool owns(const Slot& slot, const LedgerClaim& owner) noexcept {
        return owner.token != 0 && slot.owner == owner;
    }

    constexpr void fence_cancel(Slot& slot) noexcept {
        if (slot.state == LedgerState::submitting && slot.owner.token != 0) {
            slot.cancel_during_submit = true;
        }
        fence_slot(slot);
    }

    constexpr void fence_slot(Slot& slot) noexcept {
        fenced_ = true;
        if (slot.owner.token == 0) {
            slot.state = LedgerState::fenced;
        } else if (slot.state == LedgerState::prepared) {
            slot.state = LedgerState::prepared_stale;
        }
        // Never overwrite SUBMITTING/PREPARED_STALE/UNKNOWN owned states.
    }

    const LedgerAuthority authority_;
    const LedgerRecovery recovery_;
    const bool valid_{};
    bool fenced_{};
    std::size_t births_{};
    std::uint32_t claims_{};
    std::uint32_t cancel_changes_{};
    std::array<Slot, ledger_birth_cap> slots_{};
};

using RequestLedger = BoundedRequestLedger<ledger_claim_cap, ledger_cancel_change_cap>;
static_assert(sizeof(RequestLedger) < 65536);

} // namespace flitz::clean_cfapi
