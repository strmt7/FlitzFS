#pragma once

// Original bounded, opt-in portable failed-completion *model*. This header has
// no Windows, file, provider, callback, decoder, payload or native transport.
// Every admitted input is invented or separately validated by the caller of a
// future integration. The future native gate must prove the policy is not
// ALWAYS_FULL and not VALIDATION_REQUIRED; no general CfExecute semantics
// outside that separate gate are claimed here.
//
// A shared immutable generation failure can affect every observed overlapping
// live request, not just the initiating opaque key. This model never aborts a
// generation for a per-caller cancellation/deadline. An accepted failed
// completion is never data credit. The previous request ledger and bridge are
// not changed, used as an actual owner, or made to adopt this model.
#include "clean_cfapi_request_ledger.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace flitz::clean_cfapi::failed_completion_r0 {

inline constexpr std::uint32_t cloud_unsuccessful = 0xc000cf12u;

enum class Cause : std::uint8_t {
    generation_unavailable_all_overlaps,
    verified_generation_corrupt_all_overlaps,
    caller_cancel,
    caller_deadline,
};

enum class Direct : std::uint8_t { known_accepted_failure, unknown };
enum class Phase : std::uint8_t { open, pending, known_failed, sticky_unknown, owner_fenced, capacity_fenced };

enum class Code : std::uint8_t {
    accepted,
    idempotent,
    invalid_authority,
    invalid_context,
    invalid_key,
    duplicate_key,
    invalid_geometry,
    failure_cause_refused,
    failure_proof_refused,
    status_refused,
    range_refused,
    residual_refused,
    owner_fence_hold,
    birth_cap,
    active_cap,
    interval_cap,
    cancel_cap,
    claim_cap,
    invalid_positive_owner,
    pending_refused,
    no_successor,
    known_failed_completion_no_positive_credit,
    direct_unknown_sticky,
    roster_changed_unknown_sticky,
};

struct Evidence {
    LedgerAuthority authority{};
    LedgerRequestKey key{};
    std::int64_t offset{};
    std::int64_t length{};
    LedgerInterval proof{};
    Cause cause{};
    std::uint32_t completion_status{};
    bool context_known{};
    bool shared_proof_known{};
    bool buffer_absent{};
    constexpr bool operator==(const Evidence&) const noexcept = default;
};

struct PositiveOwner {
    LedgerClaim claim{};
    LedgerDigest payload_identity{}; // typed fake identity; never a payload or native owner
    constexpr bool operator==(const PositiveOwner&) const noexcept = default;
};

struct Slot {
    LedgerRequestKey key{};
    LedgerState state{};
    LedgerInterval original{};
    LedgerNeed live{};
    PositiveOwner positive{};
    std::uint32_t prior_positive_bytes{};
    bool cancel_during_submit{};
    constexpr bool operator==(const Slot&) const noexcept = default;
};

// Ordinals are one-based model births, not SDK slot identities or native
// request counts. The roster is fixed before a single synchronous fake call.
struct Owner {
    Evidence evidence{};
    std::uint32_t target_ordinal{};
    std::uint32_t roster_version{};
    std::array<std::uint32_t, ledger_active_cap> affected{};
    std::size_t count{};
    constexpr bool operator==(const Owner&) const noexcept = default;
};

struct Result {
    Code code{};
    std::uint32_t attempted{};
    bool direct_known{};
    bool owner_retained{};
    std::array<std::uint32_t, ledger_active_cap> affected{};
    std::size_t affected_count{};
    std::uint32_t positive_increment{}; // always zero for failure
    constexpr bool operator==(const Result&) const noexcept = default;
};

struct Snapshot {
    std::array<Slot, ledger_birth_cap> slots{};
    Owner owner{};
    Phase phase{Phase::open};
    std::size_t births{};
    std::uint32_t roster_version{};
    std::uint32_t cancel_changes{};
    std::uint32_t positive_tokens{};
    std::uint32_t failure_attempts{};
    std::uint64_t prior_positive_bytes{};
    bool valid{};
    bool dirty{};
    bool direct_known{};
    // A fake model cannot prove native quiet, even if its observed rows are
    // all terminal. Pending/unknown owners never allow a successor.
    [[nodiscard]] constexpr bool successor_allowed() const noexcept {
        return valid && phase == Phase::open;
    }
    [[nodiscard]] constexpr bool quiet() const noexcept { return false; }
    [[nodiscard]] constexpr std::size_t active() const noexcept {
        std::size_t n = 0;
        for (std::size_t i = 0; i < births; ++i) {
            if (ledger_detail::active(slots[i].state)) {
                ++n;
            }
        }
        return n;
    }
    [[nodiscard]] constexpr std::size_t positive_owners() const noexcept {
        std::size_t n = 0;
        for (std::size_t i = 0; i < births; ++i) {
            if (slots[i].positive.claim.token != 0u) {
                ++n;
            }
        }
        return n;
    }
    constexpr bool operator==(const Snapshot&) const noexcept = default;
};

[[nodiscard]] constexpr bool overlap(LedgerInterval a, LedgerInterval b) noexcept {
    return a.begin < b.end && b.begin < a.end;
}

[[nodiscard]] constexpr bool contained(LedgerInterval whole, LedgerInterval part) noexcept {
    return whole.begin <= part.begin && part.begin < part.end && part.end <= whole.end;
}

[[nodiscard]] constexpr bool live_contains(const LedgerNeed& live, LedgerInterval part) noexcept {
    for (std::size_t i = 0; i < live.count; ++i) {
        if (contained(live.intervals[i], part)) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] constexpr bool live_overlaps(const LedgerNeed& live, LedgerInterval part) noexcept {
    for (std::size_t i = 0; i < live.count; ++i) {
        if (overlap(live.intervals[i], part)) {
            return true;
        }
    }
    return false;
}

class Model {
public:
    explicit Model(LedgerAuthority authority) noexcept : authority_(authority) {
        state_.valid = ledger_detail::valid_authority(authority_) && authority_.logical_extent > 0u;
    }
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;
    Model(Model&&) = delete;
    Model& operator=(Model&&) = delete;

    [[nodiscard]] Snapshot observe() const {
        const std::lock_guard<std::mutex> lock{mutex_};
        return state_;
    }

    // Only normal invented births in this model. RECOVER/explicit
    // hydration or actual native representations are not admitted here.
    [[nodiscard]] Code admit(const LedgerAuthority& authority, LedgerRequestKey key,
                             LedgerInterval required, LedgerFetch fetch = LedgerFetch::normal) {
        const std::lock_guard<std::mutex> lock{mutex_};
        if (!matches(authority)) {
            return Code::invalid_authority;
        }
        if (!roster_mutations_allowed()) {
            return Code::no_successor;
        }
        if (fetch != LedgerFetch::normal) {
            return Code::invalid_context;
        }
        if (find(key) != ledger_birth_cap) {
            return Code::duplicate_key;
        }
        if (required.begin >= required.end || required.end > authority_.logical_extent) {
            return Code::invalid_geometry;
        }
        TransferPlan plan{};
        const Request request{static_cast<std::int64_t>(authority_.logical_extent),
                              static_cast<std::int64_t>(required.begin),
                              static_cast<std::int64_t>(required.end - required.begin)};
        if (plan_transfers(request, plan) != PlanStatus::ok) {
            return Code::invalid_geometry;
        }
        if (state_.births == ledger_birth_cap) {
            pending_unrepresented_roster();
            return Code::birth_cap;
        }
        if (state_.active() == ledger_active_cap) {
            pending_unrepresented_roster();
            return Code::active_cap;
        }
        Slot candidate{};
        candidate.key = key;
        candidate.state = LedgerState::ready;
        candidate.original = required;
        if (!ledger_detail::append(candidate.live, required)) {
            capacity_fence();
            return Code::invalid_geometry;
        }
        state_.slots[state_.births] = candidate;
        ++state_.births;
        changed_roster();
        return Code::accepted;
    }

    [[nodiscard]] Code cancel(const LedgerAuthority& authority, const LedgerRequestKey& key,
                              std::int64_t offset, std::int64_t length, LedgerCancel reason) {
        const std::lock_guard<std::mutex> lock{mutex_};
        if (!matches(authority)) {
            return Code::invalid_authority;
        }
        if (!roster_mutations_allowed()) {
            return Code::no_successor;
        }
        if (reason != LedgerCancel::io_timeout && reason != LedgerCancel::io_aborted &&
            reason != LedgerCancel::unspecified) {
            return Code::invalid_context;
        }
        const auto i = find(key);
        if (i == ledger_birth_cap) {
            return Code::invalid_key;
        }
        auto& slot = state_.slots[i];
        if (offset < static_cast<std::int64_t>(slot.original.begin) ||
            offset >= static_cast<std::int64_t>(slot.original.end) || length <= 0 ||
            length > static_cast<std::int64_t>(slot.original.end) - offset) {
            return Code::invalid_geometry;
        }
        const LedgerInterval cut{static_cast<std::uint32_t>(offset),
                                 static_cast<std::uint32_t>(offset + length)};
        LedgerNeed residual{};
        const auto difference = ledger_detail::subtract(slot.live, authority_.logical_extent, cut, residual);
        if (difference == ledger_detail::Difference::unchanged) {
            return Code::idempotent;
        }
        if (difference == ledger_detail::Difference::overflow) {
            capacity_fence();
            return Code::interval_cap;
        }
        if (difference != ledger_detail::Difference::changed || !ledger_detail::active(slot.state)) {
            capacity_fence();
            return Code::invalid_geometry;
        }
        if (state_.cancel_changes == ledger_cancel_change_cap) {
            capacity_fence();
            return Code::cancel_cap;
        }
        slot.live = residual;
        ++state_.cancel_changes;
        if (slot.state == LedgerState::prepared) {
            slot.state = LedgerState::prepared_stale;
        } else if (slot.state == LedgerState::submitting) {
            slot.cancel_during_submit = true;
        } else if (slot.state == LedgerState::ready && slot.live.count == 0u) {
            slot.state = LedgerState::terminal_cancelled;
        }
        changed_roster();
        return Code::accepted;
    }

    // Only a fixture seed of independently already-known positive evidence.
    // It does not claim the old ledger's first claim reaches this prefix.
    // Once a failure reservation exists (even PENDING) no new positive
    // evidence/prepare/submit may become an owner or credit.
    [[nodiscard]] Code seed_observed_positive_prefix_for_fixture(
        const LedgerAuthority& authority, const LedgerRequestKey& key, TransferRange range) {
        const std::lock_guard<std::mutex> lock{mutex_};
        if (!matches(authority)) {
            return Code::invalid_authority;
        }
        if (state_.phase != Phase::open) {
            return Code::no_successor;
        }
        const auto i = find(key);
        if (i == ledger_birth_cap) {
            return Code::invalid_key;
        }
        auto& slot = state_.slots[i];
        if (slot.state != LedgerState::ready || slot.positive.claim.token != 0u ||
            !valid_transfer(authority_.logical_extent, range.offset, range.length) ||
            slot.live.count == 0u || slot.live.intervals[0].begin != range.offset) {
            return Code::invalid_positive_owner;
        }
        const LedgerInterval interval{range.offset, range.offset + range.length};
        LedgerNeed residual{};
        if (!live_contains(slot.live, interval) ||
            ledger_detail::subtract(slot.live, authority_.logical_extent, interval, residual) !=
                ledger_detail::Difference::changed) {
            return Code::residual_refused;
        }
        slot.live = residual;
        slot.prior_positive_bytes += range.length;
        state_.prior_positive_bytes += range.length;
        if (slot.live.count == 0u) {
            slot.state = LedgerState::terminal_done;
        }
        return Code::accepted;
    }

    // Fake typed positive-owner shape only. Never performs a positive direct
    // call; no payload is allocated or borrowed. The first covering plan
    // is the maintained public geometry, not an arbitrary supplied claim.
    [[nodiscard]] Code prepare_positive_for_fixture(const LedgerAuthority& authority,
                                  const LedgerRequestKey& key, LedgerDigest payload_identity,
                                  PositiveOwner& destination) {
        const std::lock_guard<std::mutex> lock{mutex_};
        if (!matches(authority)) {
            return Code::invalid_authority;
        }
        if (state_.phase != Phase::open) {
            return Code::no_successor;
        }
        const auto i = find(key);
        if (i == ledger_birth_cap) {
            return Code::invalid_key;
        }
        auto& slot = state_.slots[i];
        if (slot.state != LedgerState::ready || slot.positive.claim.token != 0u ||
            slot.live.count == 0u) {
            return Code::invalid_positive_owner;
        }
        if (state_.positive_tokens == ledger_claim_cap) {
            capacity_fence();
            return Code::claim_cap;
        }
        const auto first = slot.live.intervals[0];
        TransferPlan plan{};
        const Request request{static_cast<std::int64_t>(authority_.logical_extent),
                              static_cast<std::int64_t>(first.begin),
                              static_cast<std::int64_t>(first.end - first.begin)};
        if (plan_transfers(request, plan) != PlanStatus::ok || plan.count == 0u ||
            !valid_transfer(authority_.logical_extent, plan.ranges[0].offset, plan.ranges[0].length)) {
            capacity_fence();
            return Code::invalid_geometry;
        }
        const PositiveOwner owner{LedgerClaim{state_.positive_tokens + 1u, plan.ranges[0]},
                                  payload_identity};
        ++state_.positive_tokens;
        slot.positive = owner;
        slot.state = LedgerState::prepared;
        destination = owner;
        return Code::accepted;
    }

    [[nodiscard]] Code begin_positive_submit_for_fixture(const LedgerAuthority& authority,
                 const LedgerRequestKey& key, const PositiveOwner& owner) {
        const std::lock_guard<std::mutex> lock{mutex_};
        if (!matches(authority)) {
            return Code::invalid_authority;
        }
        if (state_.phase != Phase::open) {
            return Code::no_successor;
        }
        const auto i = find(key);
        if (i == ledger_birth_cap) {
            return Code::invalid_key;
        }
        auto& slot = state_.slots[i];
        if (slot.state != LedgerState::prepared || owner.claim.token == 0u ||
            slot.positive != owner) {
            return Code::invalid_positive_owner;
        }
        slot.state = LedgerState::submitting;
        return Code::accepted;
    }

    // One bounded synchronous *fake* sink invocation. The sink must neither
    // retain the local receipt reference nor perform native work. No mutex is
    // held across it. The exact owner is reserved under lock before call; a
    // competing positive operation is fenced already in PENDING.
    template<class Sink>
    [[nodiscard]] Result fail(const Evidence& evidence, Sink& sink) {
        Owner admitted{};
        {
            const std::lock_guard<std::mutex> lock{mutex_};
            const auto code = reserve(evidence, admitted);
            if (code != Code::accepted) {
                return {code, 0u, false, state_.phase == Phase::owner_fenced ||
                    state_.phase == Phase::sticky_unknown || state_.phase == Phase::pending ||
                    state_.positive_owners() != 0u, {}, 0u, 0u};
            }
        }
        Direct direct = Direct::unknown;
        try {
            direct = sink(static_cast<const Owner&>(admitted));
        } catch (...) {
            direct = Direct::unknown;
        }
        const std::lock_guard<std::mutex> lock{mutex_};
        const bool known = direct == Direct::known_accepted_failure;
        state_.direct_known = known;
        if (!known || state_.phase != Phase::pending || state_.owner != admitted) {
            state_.phase = Phase::sticky_unknown;
            return {Code::direct_unknown_sticky, 1u, known, true, {}, 0u, 0u};
        }
        if (state_.dirty || state_.roster_version != admitted.roster_version) {
            state_.phase = Phase::sticky_unknown;
            return {Code::roster_changed_unknown_sticky, 1u, true, true, {}, 0u, 0u};
        }
        // Complete validation of the whole reserved observed set before any
        // row changes. Even an unexpected positive owner retains its custody.
        for (std::size_t j = 0; j < admitted.count; ++j) {
            const auto ordinal = admitted.affected[j];
            if (ordinal == 0u || ordinal > state_.births ||
                state_.slots[ordinal - 1u].state != LedgerState::ready ||
                state_.slots[ordinal - 1u].positive.claim.token != 0u) {
                state_.phase = Phase::sticky_unknown;
                return {Code::roster_changed_unknown_sticky, 1u, true, true, {}, 0u, 0u};
            }
        }
        for (std::size_t j = 0; j < admitted.count; ++j) {
            state_.slots[admitted.affected[j] - 1u].state = LedgerState::terminal_failed;
        }
        state_.phase = Phase::known_failed;
        // The owner record is retained as known evidence, no outstanding
        // failure custody. No residual bytes are credited, no other row is
        // claimed failed, and native unseen IO remains unassessed.
        return {Code::known_failed_completion_no_positive_credit, 1u, true, false,
                admitted.affected, admitted.count, 0u};
    }

private:
    [[nodiscard]] bool matches(const LedgerAuthority& authority) const noexcept {
        return state_.valid && authority == authority_;
    }
    [[nodiscard]] std::size_t find(const LedgerRequestKey& key) const noexcept {
        for (std::size_t i = 0; i < state_.births; ++i) {
            if (state_.slots[i].key == key) {
                return i;
            }
        }
        return ledger_birth_cap;
    }
    [[nodiscard]] bool roster_mutations_allowed() const noexcept {
        return state_.phase == Phase::open || state_.phase == Phase::pending;
    }
    void changed_roster() noexcept {
        // At most 64 births and 4096 admitted cancellation changes.
        ++state_.roster_version;
        pending_unrepresented_roster();
    }
    void pending_unrepresented_roster() noexcept {
        if (state_.phase == Phase::pending) {
            state_.dirty = true;
        }
    }
    void capacity_fence() noexcept {
        if (state_.phase == Phase::pending) {
            state_.dirty = true;
        } else {
            state_.phase = Phase::capacity_fenced;
        }
    }

    [[nodiscard]] Code reserve(const Evidence& evidence, Owner& destination) noexcept {
        if (!matches(evidence.authority)) {
            return Code::invalid_authority;
        }
        if (!evidence.context_known) {
            return Code::invalid_context;
        }
        const auto target = find(evidence.key);
        if (target == ledger_birth_cap) {
            return Code::invalid_key;
        }
        if (state_.phase == Phase::pending) {
            return Code::pending_refused;
        }
        if (state_.phase != Phase::open || state_.failure_attempts != 0u) {
            return Code::no_successor;
        }
        if (evidence.cause != Cause::generation_unavailable_all_overlaps &&
            evidence.cause != Cause::verified_generation_corrupt_all_overlaps) {
            return Code::failure_cause_refused;
        }
        if (evidence.completion_status != cloud_unsuccessful || !evidence.buffer_absent) {
            return Code::status_refused;
        }
        if (!valid_transfer(authority_.logical_extent, evidence.offset, evidence.length)) {
            return Code::range_refused;
        }
        const LedgerInterval range{static_cast<std::uint32_t>(evidence.offset),
                                   static_cast<std::uint32_t>(evidence.offset + evidence.length)};
        const auto& initiator = state_.slots[target];
        if (!ledger_detail::active(initiator.state) || !live_contains(initiator.live, range)) {
            return Code::residual_refused;
        }
        if (!evidence.shared_proof_known || evidence.proof.end > authority_.logical_extent ||
            !contained(evidence.proof, range)) {
            return Code::failure_proof_refused;
        }
        // Conservative global positive owner fence even if that owner's claim
        // range is disjoint or its request is outside the overlap set.
        if (state_.positive_owners() != 0u) {
            state_.phase = Phase::owner_fenced;
            return Code::owner_fence_hold;
        }
        Owner candidate{};
        candidate.evidence = evidence;
        candidate.target_ordinal = static_cast<std::uint32_t>(target + 1u);
        candidate.roster_version = state_.roster_version;
        for (std::size_t i = 0; i < state_.births; ++i) {
            const auto& s = state_.slots[i];
            if (ledger_detail::active(s.state) && live_overlaps(s.live, range)) {
                if (candidate.count >= candidate.affected.size() ||
                    s.state != LedgerState::ready || s.positive.claim.token != 0u) {
                    state_.phase = Phase::owner_fenced;
                    return Code::owner_fence_hold;
                }
                candidate.affected[candidate.count] = static_cast<std::uint32_t>(i + 1u);
                ++candidate.count;
            }
        }
        if (candidate.count == 0u) {
            return Code::residual_refused;
        }
        state_.owner = candidate;
        state_.phase = Phase::pending;
        state_.dirty = false;
        ++state_.failure_attempts;
        destination = candidate;
        return Code::accepted;
    }

    const LedgerAuthority authority_;
    mutable std::mutex mutex_;
    Snapshot state_{};
};

} // namespace flitz::clean_cfapi::failed_completion_r0
