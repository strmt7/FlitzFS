// Original private synthetic tests for Cloud Files request ledger geometry.
// No Windows, callbacks, files, decoder, provider, driver or native rights.
#include "../src/clean_cfapi_request_ledger.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>

namespace {
using namespace flitz::clean_cfapi;

void need(bool good, const char* phase) {
    if (!good) {
        throw std::runtime_error(phase);
    }
}

struct Counts {
    std::uint32_t single{};
    std::uint32_t dual{};
    std::uint32_t refused{};
    std::uint32_t known_failure{};
    std::uint32_t unknown{};
    std::uint32_t cap_fences{};
    std::uint32_t max_ranges{};
};

void denied(LedgerStatus actual, LedgerStatus expected, Counts& counts) {
    need(actual == expected && actual != LedgerStatus::accepted &&
         actual != LedgerStatus::idempotent, "REFUSAL");
    ++counts.refused;
}

LedgerAuthority authority(std::uint32_t logical, std::uint64_t epoch = 1) {
    LedgerAuthority a{};
    a.epoch = epoch;
    a.connection[0] = 0x31;
    a.volume_serial = 0xa191u;
    a.root_file_id = 0x1135u;
    a.placeholder_file_id = 0x8372u;
    a.placeholder_identity_sha[0] = 0xa5;
    a.manifest_sha[0] = 0x6d;
    a.manifest_sha[31] = 0x7f;
    a.logical_extent = logical;
    return a;
}

LedgerRequestKey key(std::uint32_t ordinal) {
    LedgerRequestKey k{};
    k.transfer[0] = 0xa2;
    k.request[0] = static_cast<std::uint8_t>(ordinal & 255u);
    k.request[1] = static_cast<std::uint8_t>((ordinal >> 8u) & 255u);
    k.request[7] = 0x92;
    return k;
}

template<class Ledger>
LedgerRequestObservation observed(const Ledger& ledger, const LedgerAuthority& a,
                                  const LedgerRequestKey& k) {
    LedgerRequestObservation result{};
    need(ledger.observe_request(a, k, result) == LedgerStatus::accepted, "OBSERVE_REQUEST");
    return result;
}

template<class Ledger>
LedgerClaim claim_ok(Ledger& ledger, const LedgerAuthority& a, const LedgerRequestKey& k) {
    LedgerClaim result{};
    need(ledger.claim(a, k, result) == LedgerStatus::accepted &&
         result.token != 0 && result.range.length != 0, "CLAIM");
    return result;
}

template<class Ledger>
void submit_ok(Ledger& ledger, const LedgerAuthority& a, const LedgerRequestKey& k,
               const LedgerClaim& owner) {
    need(ledger.begin_submit(a, k, owner) == LedgerStatus::accepted, "SUBMIT");
}

template<class Ledger>
void complete_ok(Ledger& ledger, const LedgerAuthority& a, const LedgerRequestKey& k,
                 const LedgerClaim& owner) {
    need(ledger.complete(a, k, owner, LedgerCompletion::known_positive) ==
         LedgerStatus::accepted, "COMPLETE");
}

template<std::size_t Extent>
void bit_oracle(const LedgerRequestObservation& row, const std::array<bool, Extent>& expected) {
    need(row.need_authoritative && row.live.count <= row.live.intervals.size(), "ORACLE_SCOPE");
    std::array<bool, Extent> actual{};
    for (std::size_t i = 0; i < row.live.count; ++i) {
        const auto interval = row.live.intervals[i];
        need(interval.begin < interval.end && interval.end <= Extent &&
             (i == 0 || row.live.intervals[i - 1].end < interval.begin), "ORACLE_GEOMETRY");
        for (auto p = interval.begin; p < interval.end; ++p) {
            need(!actual[static_cast<std::size_t>(p)], "ORACLE_ALIAS");
            actual[static_cast<std::size_t>(p)] = true;
        }
    }
    for (std::size_t i = row.live.count; i < row.live.intervals.size(); ++i) {
        need(row.live.intervals[i] == LedgerInterval{}, "ORACLE_TRAILING");
    }
    need(actual == expected, "ORACLE_BYTES");
}

template<std::size_t Extent>
std::array<bool, Extent> direct_bits(std::uint32_t lo, std::uint32_t hi) {
    std::array<bool, Extent> bits{};
    for (auto p = lo; p < hi; ++p) {
        bits[static_cast<std::size_t>(p)] = true;
    }
    return bits;
}

template<std::size_t Extent>
bool direct_cancel(std::array<bool, Extent>& bits, std::uint32_t lo, std::uint32_t hi) {
    bool changed = false;
    for (auto p = lo; p < hi; ++p) {
        auto& bit = bits[static_cast<std::size_t>(p)];
        changed = changed || bit;
        bit = false;
    }
    return changed;
}

void exhaustive(Counts& counts) {
    constexpr std::uint32_t first_extent = 17;
    constexpr std::uint32_t second_extent = 9;
    const auto k = key(1);
    const auto a = authority(first_extent);
    for (std::uint32_t lo = 0; lo < first_extent; ++lo) {
        for (auto hi = lo + 1u; hi <= first_extent; ++hi) {
            for (auto c = lo; c < hi; ++c) {
                for (auto d = c + 1u; d <= hi; ++d) {
                    RequestLedger ledger(a, LedgerRecovery::ordinary_only);
                    need(ledger.admit(a, k, {first_extent, lo, hi - lo}, LedgerFetch::normal) ==
                         LedgerStatus::accepted, "SINGLE_ADMIT");
                    auto bits = direct_bits<first_extent>(lo, hi);
                    need(direct_cancel(bits, c, d), "SINGLE_ORACLE_CHANGE");
                    need(ledger.cancel(a, k, c, d - c, LedgerCancel::io_aborted) ==
                         LedgerStatus::accepted, "SINGLE_CANCEL");
                    const auto row = observed(ledger, a, k);
                    bit_oracle(row, bits);
                    need((c == lo && d == hi) == (row.state == LedgerState::terminal_cancelled),
                         "SINGLE_TERMINAL");
                    ++counts.single;
                }
            }
        }
    }
    const auto b = authority(second_extent);
    for (std::uint32_t lo = 0; lo < second_extent; ++lo) {
        for (auto hi = lo + 1u; hi <= second_extent; ++hi) {
            for (auto c = lo; c < hi; ++c) {
                for (auto d = c + 1u; d <= hi; ++d) {
                    for (auto e = lo; e < hi; ++e) {
                        for (auto f = e + 1u; f <= hi; ++f) {
                            RequestLedger ledger(b, LedgerRecovery::ordinary_only);
                            need(ledger.admit(b, k, {second_extent, lo, hi - lo}, LedgerFetch::normal) ==
                                 LedgerStatus::accepted, "DUAL_ADMIT");
                            auto bits = direct_bits<second_extent>(lo, hi);
                            need(direct_cancel(bits, c, d), "DUAL_FIRST_CHANGE");
                            need(ledger.cancel(b, k, c, d - c, LedgerCancel::io_timeout) ==
                                 LedgerStatus::accepted, "DUAL_FIRST");
                            const bool changed = direct_cancel(bits, e, f);
                            need(ledger.cancel(b, k, e, f - e, LedgerCancel::io_aborted) ==
                                 (changed ? LedgerStatus::accepted : LedgerStatus::idempotent),
                                 "DUAL_SECOND");
                            bit_oracle(observed(ledger, b, k), bits);
                            ++counts.dual;
                        }
                    }
                }
            }
        }
    }
    need(counts.single == 4845 && counts.dual == 10791, "EXHAUSTIVE_TOTAL");
}

void scope_controls(Counts& counts) {
    const auto a = authority(17);
    const auto k = key(1);
    auto invalid = a;
    invalid.epoch = 0;
    RequestLedger zero_epoch(invalid, LedgerRecovery::ordinary_only);
    denied(zero_epoch.admit(invalid, k, {17, 0, 1}, LedgerFetch::normal),
           LedgerStatus::invalid_authority, counts);
    invalid = a;
    invalid.root_file_id = 0;
    RequestLedger zero_root(invalid, LedgerRecovery::ordinary_only);
    denied(zero_root.admit(invalid, k, {17, 0, 1}, LedgerFetch::normal),
           LedgerStatus::invalid_authority, counts);
    invalid = a;
    invalid.placeholder_file_id = invalid.root_file_id;
    RequestLedger aliased(invalid, LedgerRecovery::ordinary_only);
    denied(aliased.admit(invalid, k, {17, 0, 1}, LedgerFetch::normal),
           LedgerStatus::invalid_authority, counts);
    invalid = a;
    invalid.logical_extent = logical_extent_cap + 1u;
    RequestLedger oversize(invalid, LedgerRecovery::ordinary_only);
    denied(oversize.admit(invalid, k, {17, 0, 1}, LedgerFetch::normal),
           LedgerStatus::invalid_authority, counts);
    RequestLedger invalid_recovery(a, static_cast<LedgerRecovery>(255));
    denied(invalid_recovery.admit(a, k, {17, 0, 1}, LedgerFetch::normal),
           LedgerStatus::invalid_authority, counts);
    const auto empty_authority = authority(0);
    RequestLedger empty(empty_authority, LedgerRecovery::exact_cold_external);
    need(empty.observe().valid && empty.observe().births == 0, "EMPTY_ANCHOR");
    denied(empty.admit(empty_authority, k, {0, 0, -1}, LedgerFetch::recover),
           LedgerStatus::invalid_geometry, counts);

    RequestLedger ledger(a, LedgerRecovery::ordinary_only);
    std::array<LedgerAuthority, 9> changed{};
    changed.fill(a);
    ++changed[0].epoch;
    changed[1].connection[0] = static_cast<std::uint8_t>(changed[1].connection[0] ^ 1u);
    ++changed[2].volume_serial;
    ++changed[3].root_file_id;
    ++changed[4].placeholder_file_id;
    changed[5].placeholder_identity_sha[0] = static_cast<std::uint8_t>(changed[5].placeholder_identity_sha[0] ^ 1u);
    ++changed[6].generation;
    changed[7].manifest_sha[31] = static_cast<std::uint8_t>(changed[7].manifest_sha[31] ^ 1u);
    ++changed[8].logical_extent;
    LedgerClaim sentinel{919, {7, 9}};
    LedgerRequestObservation observation{};
    observation.state = LedgerState::unknown;
    const auto prior_observation = observation;
    const auto initial = ledger.observe();
    for (const auto& wrong : changed) {
        denied(ledger.admit(wrong, k, {17, 0, 1}, LedgerFetch::normal),
               LedgerStatus::invalid_authority, counts);
        denied(ledger.observe_request(wrong, k, observation), LedgerStatus::invalid_authority, counts);
        denied(ledger.claim(wrong, k, sentinel), LedgerStatus::invalid_authority, counts);
        need(observation == prior_observation && sentinel == LedgerClaim{919, {7, 9}} &&
             ledger.observe() == initial, "AUTHORITY_UNCHANGED");
    }
    constexpr std::array<Request, 9> invalid_requests{{
        {16, 0, 1}, {-1, 0, 1}, {17, -1, 1}, {17, 17, 1}, {17, 0, 0}, {17, 0, -2},
        {17, 16, 2}, {17, 1, (std::numeric_limits<std::int64_t>::max)()},
        {17, (std::numeric_limits<std::int64_t>::max)(), 1}
    }};
    for (const auto& r : invalid_requests) {
        denied(ledger.admit(a, k, r, LedgerFetch::normal), LedgerStatus::invalid_geometry, counts);
        need(ledger.observe() == initial, "GEOMETRY_UNCHANGED");
    }
    denied(ledger.admit(a, k, {17, 0, 1}, static_cast<LedgerFetch>(255)),
           LedgerStatus::invalid_kind, counts);
    denied(ledger.admit(a, k, {17, 0, 1}, LedgerFetch::recover),
           LedgerStatus::recover_not_authorized, counts);
    need(ledger.admit(a, k, {17, 4, 8}, LedgerFetch::explicit_hydration) ==
         LedgerStatus::accepted, "EXPLICIT_ADMIT");
    const auto prior = observed(ledger, a, k);
    denied(ledger.admit(a, k, {17, 4, 8}, LedgerFetch::normal), LedgerStatus::duplicate_key, counts);
    auto wrong_transfer = k;
    auto wrong_request = k;
    wrong_transfer.transfer[0] = static_cast<std::uint8_t>(wrong_transfer.transfer[0] ^ 1u);
    wrong_request.request[0] = static_cast<std::uint8_t>(wrong_request.request[0] ^ 1u);
    for (const auto& wrong : {wrong_transfer, wrong_request}) {
        denied(ledger.observe_request(a, wrong, observation), LedgerStatus::invalid_key, counts);
        denied(ledger.cancel(a, wrong, 4, 1, LedgerCancel::io_aborted),
               LedgerStatus::invalid_key, counts);
        denied(ledger.claim(a, wrong, sentinel), LedgerStatus::invalid_key, counts);
        denied(ledger.begin_submit(a, wrong, sentinel), LedgerStatus::invalid_key, counts);
        denied(ledger.discard(a, wrong, sentinel, true), LedgerStatus::invalid_key, counts);
        denied(ledger.complete(a, wrong, sentinel, LedgerCompletion::known_positive),
               LedgerStatus::invalid_key, counts);
        need(observation == prior_observation && sentinel == LedgerClaim{919, {7, 9}} &&
             observed(ledger, a, k) == prior, "KEY_UNCHANGED");
    }
    constexpr std::array<std::array<std::int64_t, 2>, 8> invalid_cancels{{
        {-1, 1}, {4, 0}, {4, -1}, {3, 1}, {12, 1}, {11, 2},
        {4, (std::numeric_limits<std::int64_t>::max)()},
        {(std::numeric_limits<std::int64_t>::max)(), 1}
    }};
    for (const auto& r : invalid_cancels) {
        denied(ledger.cancel(a, k, r[0], r[1], LedgerCancel::io_timeout),
               LedgerStatus::invalid_geometry, counts);
        need(observed(ledger, a, k) == prior, "CANCEL_INVALID_UNCHANGED");
    }
    denied(ledger.cancel(a, k, 4, 1, static_cast<LedgerCancel>(255)),
           LedgerStatus::invalid_kind, counts);
    denied(ledger.begin_submit(a, k, sentinel), LedgerStatus::invalid_state, counts);
    denied(ledger.discard(a, k, sentinel, true), LedgerStatus::invalid_state, counts);
    denied(ledger.complete(a, k, sentinel, LedgerCompletion::known_positive),
           LedgerStatus::invalid_state, counts);
    auto owner = claim_ok(ledger, a, k);
    denied(ledger.claim(a, k, sentinel), LedgerStatus::invalid_state, counts);
    auto wrong_owner = owner;
    ++wrong_owner.token;
    denied(ledger.begin_submit(a, k, wrong_owner), LedgerStatus::invalid_claim, counts);
    wrong_owner = owner;
    ++wrong_owner.range.length;
    denied(ledger.begin_submit(a, k, wrong_owner), LedgerStatus::invalid_claim, counts);
    denied(ledger.discard(a, k, owner, true), LedgerStatus::invalid_state, counts);
    denied(ledger.complete(a, k, owner, LedgerCompletion::known_positive),
           LedgerStatus::invalid_state, counts);
    denied(ledger.complete(a, k, owner, static_cast<LedgerCompletion>(255)),
           LedgerStatus::invalid_kind, counts);
    need(ledger.cancel(a, k, 4, 1, LedgerCancel::io_aborted) == LedgerStatus::accepted,
         "SCOPE_STALE");
    denied(ledger.begin_submit(a, k, owner), LedgerStatus::invalid_state, counts);
    denied(ledger.discard(a, k, wrong_owner, true), LedgerStatus::invalid_claim, counts);
    need(ledger.discard(a, k, owner, true) == LedgerStatus::accepted, "SCOPE_DISCARD");
    owner = claim_ok(ledger, a, k);
    submit_ok(ledger, a, k, owner);
    wrong_owner = owner;
    ++wrong_owner.token;
    denied(ledger.complete(a, k, wrong_owner, LedgerCompletion::known_positive),
           LedgerStatus::invalid_claim, counts);
    complete_ok(ledger, a, k, owner);
    need(observed(ledger, a, k).state == LedgerState::terminal_done &&
         ledger.observe().outstanding_owners == 0, "SCOPE_DONE");
    denied(ledger.complete(a, k, owner, LedgerCompletion::known_positive),
           LedgerStatus::invalid_state, counts);
    denied(ledger.claim(a, k, sentinel), LedgerStatus::invalid_state, counts);
    need(ledger.cancel(a, k, 4, 8, LedgerCancel::io_timeout) == LedgerStatus::idempotent,
         "SCOPE_LATE_CANCEL");
}

void eof_cancel_sentinel_controls() {
    // An exact raw CF_EOF echo means the original requested extent, not
    // an inferred sentinel permission from a finite range ending at EOF.
    constexpr std::uint32_t logical = 8193;
    constexpr std::int64_t start = 4096;
    constexpr std::int64_t finite = 4097;
    const auto a = authority(logical);
    const auto k = key(1);
    const auto other_key = key(2);
    constexpr auto none = LedgerCancel::unspecified;
    std::uint32_t controls = 0;
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k, {logical, start, -1}, LedgerFetch::normal) == LedgerStatus::accepted &&
             ledger.admit(a, other_key, {logical, start, finite}, LedgerFetch::normal) ==
                 LedgerStatus::accepted, "EOF_CANCEL_READY_ADMIT");
        const auto other = observed(ledger, a, other_key);
        const auto initial = observed(ledger, a, k);
        const auto aggregate = ledger.observe();
        // Same normalized interval, different original raw request:
        // ordinary positive range admission must not grant a -1 echo.
        need(ledger.cancel(a, other_key, start, -1, none) == LedgerStatus::invalid_geometry &&
             observed(ledger, a, other_key) == other && ledger.observe() == aggregate,
             "EOF_CANCEL_FINITE_REFUSAL");
        constexpr std::array<std::array<std::int64_t, 2>, 6> bad{{
            {start + 1, -1}, {start, -2}, {start, 0}, {logical, -1},
            {-1, -1}, {(std::numeric_limits<std::int64_t>::min)(), -1}
        }};
        for (const auto& range : bad) {
            need(ledger.cancel(a, k, range[0], range[1], none) == LedgerStatus::invalid_geometry &&
                 observed(ledger, a, k) == initial && ledger.observe() == aggregate,
                 "EOF_CANCEL_NONEXACT_REFUSAL");
        }
        need(ledger.cancel(a, k, 6144, 1024, LedgerCancel::io_aborted) == LedgerStatus::accepted &&
             observed(ledger, a, k).live.count == 2, "EOF_CANCEL_PARTIAL_BEFORE_ECHO");
        need(ledger.cancel(a, k, start, -1, none) == LedgerStatus::accepted,
             "EOF_CANCEL_EXACT_READY");
        const auto ended = observed(ledger, a, k);
        const auto final_aggregate = ledger.observe();
        need(ended.state == LedgerState::terminal_cancelled && ended.live.count == 0 &&
             observed(ledger, a, other_key) == other && final_aggregate.cancel_changes == 2 &&
             final_aggregate.outstanding_owners == 0 && !final_aggregate.fenced &&
             ledger.cancel(a, k, start, -1, none) == LedgerStatus::idempotent &&
             observed(ledger, a, k) == ended && ledger.observe() == final_aggregate,
             "EOF_CANCEL_READY_TOMBSTONE");
        LedgerClaim untouched{919, {1, 2}};
        need(ledger.claim(a, k, untouched) == LedgerStatus::invalid_state &&
             untouched == LedgerClaim{919, {1, 2}}, "EOF_CANCEL_READY_NO_SUCCESSOR");
        ++controls;
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k, {logical, start, -1}, LedgerFetch::normal) == LedgerStatus::accepted,
             "EOF_CANCEL_PREPARED_ADMIT");
        const auto owner = claim_ok(ledger, a, k);
        need(owner.range == TransferRange{4096, 4097} &&
             ledger.cancel(a, k, start, -1, LedgerCancel::io_timeout) == LedgerStatus::accepted,
             "EOF_CANCEL_PREPARED_ECHO");
        const auto stale = observed(ledger, a, k);
        need(stale.state == LedgerState::prepared_stale && stale.live.count == 0 &&
             stale.owner == owner && ledger.observe().outstanding_owners == 1 &&
             ledger.cancel(a, k, start, -1, none) == LedgerStatus::idempotent &&
             observed(ledger, a, k) == stale &&
             ledger.begin_submit(a, k, owner) == LedgerStatus::invalid_state,
             "EOF_CANCEL_PREPARED_STALE");
        need(ledger.discard(a, k, owner, true) == LedgerStatus::accepted &&
             observed(ledger, a, k).state == LedgerState::terminal_cancelled &&
             ledger.observe().outstanding_owners == 0 && !ledger.observe().fenced,
             "EOF_CANCEL_PREPARED_KNOWN_RETIRE");
        LedgerClaim untouched{919, {1, 2}};
        need(ledger.claim(a, k, untouched) == LedgerStatus::invalid_state &&
             untouched == LedgerClaim{919, {1, 2}}, "EOF_CANCEL_PREPARED_NO_SUCCESSOR");
        ++controls;
    }
    for (const auto outcome : {LedgerCompletion::known_positive, LedgerCompletion::unknown}) {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k, {logical, start, -1}, LedgerFetch::normal) == LedgerStatus::accepted,
             "EOF_CANCEL_SUBMIT_ADMIT");
        const auto owner = claim_ok(ledger, a, k);
        submit_ok(ledger, a, k, owner);
        need(ledger.cancel(a, k, start, -1, none) == LedgerStatus::accepted,
             "EOF_CANCEL_SUBMIT_ECHO");
        const auto pending = observed(ledger, a, k);
        need(pending.state == LedgerState::submitting && pending.owner == owner &&
             pending.cancel_during_submit && pending.live.count == 0 &&
             ledger.observe().outstanding_owners == 1 &&
             ledger.cancel(a, k, start, -1, none) == LedgerStatus::idempotent &&
             observed(ledger, a, k) == pending, "EOF_CANCEL_SUBMIT_STILL_OWNED");
        const auto completion = ledger.complete(a, k, owner, outcome);
        const auto ended = observed(ledger, a, k);
        if (outcome == LedgerCompletion::known_positive) {
            need(completion == LedgerStatus::accepted && ended.state == LedgerState::terminal_done &&
                 ended.owner == LedgerClaim{} && ledger.observe().outstanding_owners == 0 &&
                 !ledger.observe().fenced, "EOF_CANCEL_SUBMIT_KNOWN_POSITIVE");
        } else {
            need(completion == LedgerStatus::owner_unknown && ended.state == LedgerState::unknown &&
                 ended.owner == owner && ledger.observe().outstanding_owners == 1 &&
                 ledger.observe().fenced, "EOF_CANCEL_SUBMIT_UNKNOWN_RETAIN");
        }
        LedgerClaim untouched{919, {1, 2}};
        need(ledger.claim(a, k, untouched) != LedgerStatus::accepted &&
             untouched == LedgerClaim{919, {1, 2}}, "EOF_CANCEL_SUBMIT_NO_SUCCESSOR");
        ++controls;
    }
    need(controls == 4, "EOF_CANCEL_CONTROL_COUNT");
}

void unspecified_cancel_controls() {
    // CF_CALLBACK_CANCEL_FLAG_NONE is a documented no-special-reason cancellation,
    // not a missing request. Its range/key/authority/owner semantics are identical.
    constexpr std::uint32_t logical = 8192;
    const auto a = authority(logical);
    const auto k1 = key(1);
    const auto k2 = key(2);
    constexpr auto none = LedgerCancel::unspecified;
    static_assert(static_cast<std::uint8_t>(LedgerCancel::io_timeout) == 0);
    static_assert(static_cast<std::uint8_t>(LedgerCancel::io_aborted) == 1);
    static_assert(static_cast<std::uint8_t>(none) == 2);
    std::uint32_t controls = 0;
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {logical, 0, -1}, LedgerFetch::normal) == LedgerStatus::accepted &&
             ledger.admit(a, k2, {logical, 4096, 4096}, LedgerFetch::normal) == LedgerStatus::accepted,
             "NONE_PARTIAL_ADMIT");
        const auto other = observed(ledger, a, k2);
        need(ledger.cancel(a, k1, 4096, 4096, none) == LedgerStatus::accepted,
             "NONE_PARTIAL_CANCEL");
        const auto after = observed(ledger, a, k1);
        const auto changes = ledger.observe().cancel_changes;
        need(after.state == LedgerState::ready && after.live.count == 1 &&
             after.live.intervals[0] == LedgerInterval{0, 4096} &&
             observed(ledger, a, k2) == other && changes == 1, "NONE_PARTIAL_EXACT_OTHER");
        need(ledger.cancel(a, k1, 4096, 4096, none) == LedgerStatus::idempotent &&
             observed(ledger, a, k1) == after && observed(ledger, a, k2) == other &&
             ledger.observe().cancel_changes == changes, "NONE_PARTIAL_DUPLICATE");
        const auto owner = claim_ok(ledger, a, k1);
        need(owner.range == TransferRange{0, 4096}, "NONE_PARTIAL_LIVE_CLAIM");
        submit_ok(ledger, a, k1, owner);
        complete_ok(ledger, a, k1, owner);
        need(observed(ledger, a, k1).state == LedgerState::terminal_done &&
             observed(ledger, a, k2) == other && ledger.observe().outstanding_owners == 0,
             "NONE_PARTIAL_KNOWN_RETURN");
        ++controls;
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {logical, 0, -1}, LedgerFetch::normal) == LedgerStatus::accepted,
             "NONE_PREPARED_ADMIT");
        const auto owner = claim_ok(ledger, a, k1);
        need(owner.range == TransferRange{0, 8192} &&
             ledger.cancel(a, k1, 0, 4096, none) == LedgerStatus::accepted &&
             observed(ledger, a, k1).state == LedgerState::prepared_stale &&
             observed(ledger, a, k1).owner == owner &&
             ledger.begin_submit(a, k1, owner) == LedgerStatus::invalid_state,
             "NONE_PREPARED_STALE_OWNER");
        need(ledger.discard(a, k1, owner, true) == LedgerStatus::accepted, "NONE_PREPARED_DISCARD");
        const auto next = claim_ok(ledger, a, k1);
        need(next.token > owner.token && next.range == TransferRange{4096, 4096},
             "NONE_PREPARED_NEW_EXACT_CLAIM");
        submit_ok(ledger, a, k1, next);
        complete_ok(ledger, a, k1, next);
        need(observed(ledger, a, k1).state == LedgerState::terminal_done &&
             ledger.observe().outstanding_owners == 0, "NONE_PREPARED_TERMINAL");
        ++controls;
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {logical, 0, -1}, LedgerFetch::normal) == LedgerStatus::accepted,
             "NONE_SUBMIT_ADMIT");
        const auto owner = claim_ok(ledger, a, k1);
        need(owner.range == TransferRange{0, 8192}, "NONE_SUBMIT_ORIGINAL");
        submit_ok(ledger, a, k1, owner);
        need(ledger.cancel(a, k1, 0, 4096, none) == LedgerStatus::accepted,
             "NONE_SUBMIT_CANCEL");
        auto during = observed(ledger, a, k1);
        need(during.cancel_during_submit && during.owner == owner && during.live.count == 1 &&
             during.live.intervals[0] == LedgerInterval{4096, 8192} &&
             ledger.observe().outstanding_owners == 1, "NONE_SUBMIT_RACE");
        need(ledger.cancel(a, k1, 0, 4096, none) == LedgerStatus::idempotent &&
             observed(ledger, a, k1) == during, "NONE_SUBMIT_DUPLICATE");
        complete_ok(ledger, a, k1, owner);
        need(observed(ledger, a, k1).state == LedgerState::terminal_done &&
             ledger.observe().outstanding_owners == 0 && !ledger.observe().fenced,
             "NONE_SUBMIT_EXACT_RETURN");
        LedgerClaim untouched{919, {1, 2}};
        need(ledger.claim(a, k1, untouched) == LedgerStatus::invalid_state &&
             untouched == LedgerClaim{919, {1, 2}}, "NONE_SUBMIT_NO_SUCCESSOR");
        ++controls;
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {logical, 0, -1}, LedgerFetch::normal) == LedgerStatus::accepted,
             "NONE_COMPLETE_ADMIT");
        const auto before = observed(ledger, a, k1);
        need(ledger.cancel(a, k1, -1, 1, none) == LedgerStatus::invalid_geometry &&
             ledger.cancel(a, k1, 0, 1, static_cast<LedgerCancel>(3)) ==
                 LedgerStatus::invalid_kind &&
             ledger.cancel(a, k1, 0, 1, static_cast<LedgerCancel>(255)) ==
                 LedgerStatus::invalid_kind && observed(ledger, a, k1) == before,
             "NONE_INVALID_OR_COMBINED_UNCHANGED");
        need(ledger.cancel(a, k1, 0, logical, none) == LedgerStatus::accepted,
             "NONE_COMPLETE_CANCEL");
        const auto ended = observed(ledger, a, k1);
        need(ended.state == LedgerState::terminal_cancelled && ended.live.count == 0 &&
             ledger.observe().outstanding_owners == 0 &&
             ledger.cancel(a, k1, 0, logical, none) == LedgerStatus::idempotent &&
             observed(ledger, a, k1) == ended, "NONE_COMPLETE_TOMBSTONE");
        LedgerClaim untouched{919, {1, 2}};
        need(ledger.claim(a, k1, untouched) == LedgerStatus::invalid_state &&
             untouched == LedgerClaim{919, {1, 2}}, "NONE_COMPLETE_NO_SUCCESSOR");
        ++controls;
    }
    need(controls == 4, "NONE_CONTROL_COUNT");
}

void overlap_and_recover(Counts& counts) {
    constexpr std::uint32_t logical = 135173;
    const auto a = authority(logical);
    const auto k1 = key(1);
    const auto k2 = key(2);
    RequestLedger ledger(a, LedgerRecovery::ordinary_only);
    need(ledger.admit(a, k1, {logical, 0, -1}, LedgerFetch::normal) == LedgerStatus::accepted &&
         ledger.admit(a, k2, {logical, 8192, 8192}, LedgerFetch::normal) == LedgerStatus::accepted,
         "OVERLAP_ADMIT");
    const auto other = observed(ledger, a, k2);
    need(ledger.cancel(a, k1, 4096, 4096, LedgerCancel::io_aborted) == LedgerStatus::accepted &&
         observed(ledger, a, k2) == other, "OVERLAP_PARTIAL");
    auto owner = claim_ok(ledger, a, k1);
    need(owner.range == TransferRange{0, 4096}, "OVERLAP_FIRST");
    need(ledger.cancel(a, k1, 0, 1, LedgerCancel::io_timeout) == LedgerStatus::accepted &&
         observed(ledger, a, k1).state == LedgerState::prepared_stale, "OVERLAP_PREPARED_STALE");
    denied(ledger.begin_submit(a, k1, owner), LedgerStatus::invalid_state, counts);
    const auto old_token = owner.token;
    need(ledger.discard(a, k1, owner, true) == LedgerStatus::accepted, "OVERLAP_DISCARD");
    owner = claim_ok(ledger, a, k1);
    need(owner.token > old_token && owner.range == TransferRange{0, 4096}, "OVERLAP_EDGE_ALIGNMENT");
    submit_ok(ledger, a, k1, owner);
    need(ledger.cancel(a, k1, 1, 4095, LedgerCancel::io_aborted) == LedgerStatus::accepted &&
         observed(ledger, a, k1).cancel_during_submit, "OVERLAP_SUBMIT_RACE");
    complete_ok(ledger, a, k1, owner);
    constexpr std::array<TransferRange, 2> remaining{{{8192, 65536}, {73728, 61445}}};
    for (const auto& r : remaining) {
        owner = claim_ok(ledger, a, k1);
        need(owner.range == r && valid_transfer(logical, r.offset, r.length), "OVERLAP_REMAINING");
        submit_ok(ledger, a, k1, owner);
        complete_ok(ledger, a, k1, owner);
    }
    need(observed(ledger, a, k1).state == LedgerState::terminal_done &&
         ledger.cancel(a, k1, 4096, 4096, LedgerCancel::io_aborted) == LedgerStatus::idempotent &&
         observed(ledger, a, k2) == other, "OVERLAP_TOMBSTONE");
    owner = claim_ok(ledger, a, k2);
    need(owner.range == TransferRange{8192, 8192}, "OVERLAP_OTHER");
    submit_ok(ledger, a, k2, owner);
    denied(ledger.complete(a, k2, owner, LedgerCompletion::unknown),
           LedgerStatus::owner_unknown, counts);
    ++counts.unknown;
    const auto unknown = observed(ledger, a, k2);
    need(ledger.observe().fenced && ledger.observe().outstanding_owners == 1 &&
         unknown.state == LedgerState::unknown && unknown.owner == owner &&
         !unknown.need_authoritative, "OVERLAP_UNKNOWN_RETAIN");
    LedgerClaim untouched{919, {1, 2}};
    denied(ledger.claim(a, k2, untouched), LedgerStatus::fenced, counts);
    denied(ledger.admit(a, key(3), {logical, 0, 1}, LedgerFetch::normal),
           LedgerStatus::fenced, counts);
    denied(ledger.complete(a, k2, owner, LedgerCompletion::known_positive),
           LedgerStatus::invalid_state, counts);
    denied(ledger.cancel(a, k1, 4096, 4096, LedgerCancel::io_aborted),
           LedgerStatus::fenced, counts);
    need(untouched == LedgerClaim{919, {1, 2}} && observed(ledger, a, k2) == unknown,
         "OVERLAP_NO_REPLAY");
    {
        RequestLedger completed(a, LedgerRecovery::ordinary_only);
        need(completed.admit(a, k1, {logical, 0, -1}, LedgerFetch::normal) ==
             LedgerStatus::accepted, "COMPLETED_OVERLAP_ADMIT");
        const auto first = claim_ok(completed, a, k1);
        need(first.range == TransferRange{0, 65536}, "COMPLETED_OVERLAP_FIRST");
        submit_ok(completed, a, k1, first);
        complete_ok(completed, a, k1, first);
        need(completed.cancel(a, k1, 4096, 4096, LedgerCancel::io_aborted) == LedgerStatus::idempotent &&
             completed.cancel(a, k1, 61440, 8192, LedgerCancel::io_timeout) == LedgerStatus::accepted,
             "COMPLETED_OVERLAP_CANCEL");
        const auto row = observed(completed, a, k1);
        need(row.live.count == 1 && row.live.intervals[0] == LedgerInterval{69632, logical},
             "COMPLETED_OVERLAP_LIVE");
        const auto next = claim_ok(completed, a, k1);
        need(next.range == TransferRange{69632, 65536}, "COMPLETED_OVERLAP_NEXT");
        submit_ok(completed, a, k1, next);
        complete_ok(completed, a, k1, next);
        const auto last = claim_ok(completed, a, k1);
        need(last.range == TransferRange{135168, 5}, "COMPLETED_OVERLAP_SHORT_EOF");
        submit_ok(completed, a, k1, last);
        complete_ok(completed, a, k1, last);
        need(observed(completed, a, k1).state == LedgerState::terminal_done &&
             completed.observe().outstanding_owners == 0, "COMPLETED_OVERLAP_TERMINAL");
    }
    // Synthetic new external cold authority only, not a native reconnect result.
    auto b = a;
    ++b.epoch;
    b.connection[0] = static_cast<std::uint8_t>(b.connection[0] ^ 1u);
    RequestLedger recovery(b, LedgerRecovery::exact_cold_external);
    denied(recovery.admit(a, k1, {logical, 3, -1}, LedgerFetch::recover),
           LedgerStatus::invalid_authority, counts);
    need(recovery.admit(b, k1, {logical, 3, -1}, LedgerFetch::recover) ==
         LedgerStatus::accepted, "RECOVER_FRESH");
    constexpr std::array<TransferRange, 3> wanted{{{0, 65536}, {65536, 65536}, {131072, 4101}}};
    for (const auto& r : wanted) {
        const auto next = claim_ok(recovery, b, k1);
        need(next.range == r && valid_transfer(logical, r.offset, r.length), "RECOVER_RANGE");
        submit_ok(recovery, b, k1, next);
        complete_ok(recovery, b, k1, next);
    }
    need(observed(recovery, b, k1).state == LedgerState::terminal_done &&
         recovery.observe().outstanding_owners == 0 && recovery.observe().claims_issued == 3 &&
         observed(ledger, a, k2) == unknown, "RECOVER_NO_OLD_LEDGER_MUTATION");
}

void owner_controls(Counts& counts) {
    const auto a = authority(135173);
    const auto k1 = key(1);
    const auto k2 = key(2);
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {135173, 0, -1}, LedgerFetch::normal) == LedgerStatus::accepted &&
             ledger.admit(a, k2, {135173, 8192, 8192}, LedgerFetch::normal) == LedgerStatus::accepted,
             "OTHER_OWNER_ADMIT");
        auto x = claim_ok(ledger, a, k1);
        const auto y = claim_ok(ledger, a, k2);
        submit_ok(ledger, a, k1, x);
        submit_ok(ledger, a, k2, y);
        denied(ledger.complete(a, k2, y, LedgerCompletion::unknown),
               LedgerStatus::owner_unknown, counts);
        ++counts.unknown;
        const auto before = observed(ledger, a, k1);
        complete_ok(ledger, a, k1, x);
        const auto after = observed(ledger, a, k1);
        need(after.state == LedgerState::fenced && after.owner == LedgerClaim{} &&
             after.live == before.live && !after.need_authoritative &&
             observed(ledger, a, k2).owner == y && ledger.observe().outstanding_owners == 1,
             "OTHER_KNOWN_RETIRES_WITHOUT_SUCCESSOR");
        denied(ledger.claim(a, k1, x), LedgerStatus::fenced, counts);
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {135173, 0, 4096}, LedgerFetch::normal) == LedgerStatus::accepted,
             "OWNER_DISCARD_ADMIT");
        const auto x = claim_ok(ledger, a, k1);
        need(ledger.cancel(a, k1, 0, 4096, LedgerCancel::io_timeout) == LedgerStatus::accepted &&
             observed(ledger, a, k1).state == LedgerState::prepared_stale, "OWNER_FULL_PREPARED");
        denied(ledger.discard(a, k1, x, false), LedgerStatus::owner_unknown, counts);
        ++counts.unknown;
        need(observed(ledger, a, k1).owner == x && ledger.observe().outstanding_owners == 1 &&
             ledger.observe().fenced, "OWNER_DISCARD_UNKNOWN");
        denied(ledger.discard(a, k1, x, true), LedgerStatus::invalid_state, counts);
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {135173, 0, 4096}, LedgerFetch::normal) == LedgerStatus::accepted,
             "OWNER_FULL_DISCARD_ADMIT");
        const auto x = claim_ok(ledger, a, k1);
        need(ledger.cancel(a, k1, 0, 4096, LedgerCancel::io_timeout) == LedgerStatus::accepted &&
             ledger.discard(a, k1, x, true) == LedgerStatus::accepted &&
             observed(ledger, a, k1).state == LedgerState::terminal_cancelled &&
             ledger.observe().outstanding_owners == 0, "OWNER_FULL_PREPARED_RETIRE");
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {135173, 0, 4096}, LedgerFetch::normal) == LedgerStatus::accepted,
             "OWNER_FULL_SUBMIT_ADMIT");
        const auto x = claim_ok(ledger, a, k1);
        submit_ok(ledger, a, k1, x);
        need(ledger.cancel(a, k1, 0, 4096, LedgerCancel::io_timeout) == LedgerStatus::accepted &&
             observed(ledger, a, k1).cancel_during_submit, "OWNER_FULL_SUBMIT_CANCEL");
        complete_ok(ledger, a, k1, x);
        need(observed(ledger, a, k1).state == LedgerState::terminal_done &&
             ledger.observe().outstanding_owners == 0, "OWNER_FULL_SUBMIT_KNOWN_RETURN");
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {135173, 0, 4096}, LedgerFetch::normal) == LedgerStatus::accepted &&
             ledger.admit(a, k2, {135173, 4096, 4096}, LedgerFetch::normal) == LedgerStatus::accepted,
             "KNOWN_FAILURE_ADMIT");
        auto x = claim_ok(ledger, a, k1);
        const auto y = claim_ok(ledger, a, k2);
        submit_ok(ledger, a, k1, x);
        denied(ledger.complete(a, k1, x, LedgerCompletion::known_failure),
               LedgerStatus::known_failure, counts);
        ++counts.known_failure;
        need(ledger.observe().fenced && ledger.observe().outstanding_owners == 1 &&
             observed(ledger, a, k1).state == LedgerState::terminal_failed &&
             observed(ledger, a, k2).owner == y, "KNOWN_FAILURE_DISTINCT");
        need(ledger.discard(a, k2, y, true) == LedgerStatus::accepted &&
             observed(ledger, a, k2).state == LedgerState::fenced &&
             ledger.observe().outstanding_owners == 0, "KNOWN_FAILURE_OTHER_DISCARD");
        denied(ledger.claim(a, k1, x), LedgerStatus::fenced, counts);
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k1, {135173, 0, 4096}, LedgerFetch::normal) == LedgerStatus::accepted &&
             ledger.admit(a, k2, {135173, 4096, 4096}, LedgerFetch::normal) == LedgerStatus::accepted,
             "FENCE_ADMIT");
        auto x = claim_ok(ledger, a, k1);
        const auto y = claim_ok(ledger, a, k2);
        submit_ok(ledger, a, k2, y);
        auto foreign = a;
        ++foreign.epoch;
        denied(ledger.fence(foreign, LedgerFence::invalid_native_relation),
               LedgerStatus::invalid_authority, counts);
        denied(ledger.fence(a, static_cast<LedgerFence>(255)), LedgerStatus::invalid_kind, counts);
        need(!ledger.observe().fenced &&
             ledger.fence(a, LedgerFence::invalid_native_relation) == LedgerStatus::accepted &&
             ledger.fence(a, LedgerFence::disconnecting) == LedgerStatus::idempotent,
             "FENCE_EXACT");
        denied(ledger.begin_submit(a, k1, x), LedgerStatus::fenced, counts);
        need(ledger.discard(a, k1, x, true) == LedgerStatus::accepted, "FENCE_DISCARD_PREPARED");
        complete_ok(ledger, a, k2, y);
        need(ledger.observe().outstanding_owners == 0 &&
             observed(ledger, a, k1).state == LedgerState::fenced &&
             observed(ledger, a, k2).state == LedgerState::fenced, "FENCE_OWNER_RETIRE");
        denied(ledger.claim(a, k2, x), LedgerStatus::fenced, counts);
    }
}

void caps_and_geometry(Counts& counts) {
    const auto a = authority(135173);
    const auto k = key(1);
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        for (std::uint32_t n = 0; n < ledger_active_cap; ++n) {
            need(ledger.admit(a, key(n), {135173, 0, 1}, LedgerFetch::normal) ==
                 LedgerStatus::accepted, "ACTIVE_ADMIT");
        }
        denied(ledger.admit(a, key(8), {135173, 0, 1}, LedgerFetch::normal),
               LedgerStatus::active_cap, counts);
        for (std::uint32_t n = 0; n < ledger_birth_cap; ++n) {
            if (n >= ledger_active_cap) {
                need(ledger.admit(a, key(n), {135173, 0, 1}, LedgerFetch::normal) ==
                     LedgerStatus::accepted, "BIRTH_ADMIT");
            }
            need(ledger.cancel(a, key(n), 0, 1, LedgerCancel::io_aborted) ==
                 LedgerStatus::accepted, "BIRTH_CANCEL");
        }
        need(ledger.observe().births == ledger_birth_cap && ledger.observe().active == 0 &&
             ledger.observe().outstanding_owners == 0, "BIRTH_TERMINAL_ROSTER");
        denied(ledger.admit(a, key(64), {135173, 0, 1}, LedgerFetch::normal),
               LedgerStatus::birth_cap, counts);
        denied(ledger.admit(a, key(0), {135173, 0, 1}, LedgerFetch::normal),
               LedgerStatus::duplicate_key, counts);
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k, {135173, 0, -1}, LedgerFetch::normal) ==
             LedgerStatus::accepted, "INTERVAL_ADMIT");
        for (std::uint32_t i = 0; i < 31; ++i) {
            need(ledger.cancel(a, k, 2u * i + 1u, 1, LedgerCancel::io_aborted) ==
                 LedgerStatus::accepted, "INTERVAL_CANCEL");
        }
        const auto prior = observed(ledger, a, k);
        need(prior.live.count == ledger_interval_cap, "INTERVAL_CAP_BEFORE");
        denied(ledger.cancel(a, k, 63, 1, LedgerCancel::io_aborted),
               LedgerStatus::interval_cap, counts);
        ++counts.cap_fences;
        const auto after = observed(ledger, a, k);
        need(after.live == prior.live && !after.need_authoritative && ledger.observe().fenced &&
             after.state == LedgerState::fenced, "INTERVAL_CAP_FENCE");
        LedgerClaim untouched{919, {1, 2}};
        denied(ledger.claim(a, k, untouched), LedgerStatus::fenced, counts);
        need(untouched == LedgerClaim{919, {1, 2}}, "INTERVAL_CAP_NO_GRANT");
    }
    {
        RequestLedger ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k, {135173, 0, -1}, LedgerFetch::normal) ==
             LedgerStatus::accepted, "CANCEL_CAP_ADMIT");
        for (std::uint32_t i = 0; i < ledger_cancel_change_cap; ++i) {
            need(ledger.cancel(a, k, i, 1, LedgerCancel::io_timeout) ==
                 LedgerStatus::accepted, "CANCEL_CAP_PRIOR");
        }
        need(ledger.cancel(a, k, 0, 1, LedgerCancel::io_timeout) == LedgerStatus::idempotent &&
             ledger.observe().cancel_changes == ledger_cancel_change_cap,
             "CANCEL_CAP_IDEMPOTENT");
        denied(ledger.cancel(a, k, ledger_cancel_change_cap, 1, LedgerCancel::io_timeout),
               LedgerStatus::cancel_cap, counts);
        ++counts.cap_fences;
        need(ledger.observe().fenced &&
             observed(ledger, a, k).state == LedgerState::fenced, "CANCEL_CAP_FENCE");
    }
    {
        BoundedRequestLedger<2, ledger_cancel_change_cap> ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k, {135173, 0, -1}, LedgerFetch::normal) ==
             LedgerStatus::accepted, "CLAIM_CAP_ADMIT");
        for (std::uint32_t i = 0; i < 2; ++i) {
            const auto x = claim_ok(ledger, a, k);
            submit_ok(ledger, a, k, x);
            complete_ok(ledger, a, k, x);
        }
        LedgerClaim untouched{919, {1, 2}};
        denied(ledger.claim(a, k, untouched), LedgerStatus::claim_cap, counts);
        ++counts.cap_fences;
        need(ledger.observe().fenced && ledger.observe().claims_issued == 2 &&
             untouched == LedgerClaim{919, {1, 2}}, "CLAIM_CAP_FENCE");
    }
    {
        BoundedRequestLedger<ledger_claim_cap, 1> ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k, {135173, 0, -1}, LedgerFetch::normal) == LedgerStatus::accepted &&
             ledger.cancel(a, k, 1, 1, LedgerCancel::io_aborted) == LedgerStatus::accepted,
             "PENDING_CAP_ADMIT");
        const auto x = claim_ok(ledger, a, k);
        submit_ok(ledger, a, k, x);
        denied(ledger.cancel(a, k, 3, 1, LedgerCancel::io_aborted), LedgerStatus::cancel_cap, counts);
        ++counts.cap_fences;
        const auto before = observed(ledger, a, k);
        need(before.cancel_during_submit && before.owner == x &&
             before.state == LedgerState::submitting, "PENDING_CAP_RETAIN");
        complete_ok(ledger, a, k, x);
        const auto after = observed(ledger, a, k);
        need(after.owner == LedgerClaim{} && after.state == LedgerState::fenced &&
             after.live == before.live && !after.need_authoritative, "PENDING_CAP_RETIRE");
    }
    {
        BoundedRequestLedger<ledger_claim_cap, 1> ledger(a, LedgerRecovery::ordinary_only);
        need(ledger.admit(a, k, {135173, 0, -1}, LedgerFetch::normal) == LedgerStatus::accepted &&
             ledger.cancel(a, k, 1, 1, LedgerCancel::io_aborted) == LedgerStatus::accepted,
             "PREPARED_CAP_ADMIT");
        const auto x = claim_ok(ledger, a, k);
        denied(ledger.cancel(a, k, 3, 1, LedgerCancel::io_aborted), LedgerStatus::cancel_cap, counts);
        ++counts.cap_fences;
        need(observed(ledger, a, k).state == LedgerState::prepared_stale &&
             ledger.discard(a, k, x, true) == LedgerStatus::accepted &&
             observed(ledger, a, k).state == LedgerState::fenced &&
             ledger.observe().outstanding_owners == 0, "PREPARED_CAP_DISCARD");
    }
    {
        const auto max_authority = authority(logical_extent_cap);
        RequestLedger ledger(max_authority, LedgerRecovery::ordinary_only);
        need(ledger.admit(max_authority, k, {logical_extent_cap, 0, -1}, LedgerFetch::normal) ==
             LedgerStatus::accepted, "MAX_ADMIT");
        for (std::uint32_t i = 0; i < max_transfer_count; ++i) {
            const auto x = claim_ok(ledger, max_authority, k);
            need(x.token == i + 1u &&
                 x.range == TransferRange{i * transfer_extent_cap, transfer_extent_cap},
                 "MAX_PARTITION");
            submit_ok(ledger, max_authority, k, x);
            complete_ok(ledger, max_authority, k, x);
            ++counts.max_ranges;
        }
        need(counts.max_ranges == 256 && observed(ledger, max_authority, k).state ==
             LedgerState::terminal_done && ledger.observe().outstanding_owners == 0, "MAX_TERMINAL");
        LedgerClaim untouched{919, {1, 2}};
        denied(ledger.claim(max_authority, k, untouched), LedgerStatus::invalid_state, counts);
    }
}

} // namespace

int main() {
    static_assert(!std::is_copy_constructible_v<RequestLedger>);
    static_assert(!std::is_move_constructible_v<RequestLedger>);
    static_assert(ledger_interval_cap * ledger_birth_cap * sizeof(LedgerInterval) == 16384);
    static_assert(ledger_active_cap * transfer_extent_cap == 524288);
    Counts counts{};
    try {
        exhaustive(counts);
        scope_controls(counts);
        unspecified_cancel_controls();
        eof_cancel_sentinel_controls();
        overlap_and_recover(counts);
        owner_controls(counts);
        caps_and_geometry(counts);
        need(counts.single == 4845 && counts.dual == 10791 && counts.known_failure == 1 &&
             counts.unknown == 3 && counts.cap_fences == 5 && counts.max_ranges == 256 &&
             counts.refused == 107,
             "FINAL_COUNTS");
        std::printf("FLITZFS_CLEAN_CFAPI_REQUEST_LEDGER_R1 PASS single=%u dual=%u refused=%u "
                    "known_failure=%u unknown=%u cap_fences=%u max_ranges=%u "
                    "active=8 births=64 intervals=32 claim_cap=32768 cancel_cap=4096 "
                    "overlap=2 recover=3 eof=4101 native=0 io=0\n",
                    counts.single, counts.dual, counts.refused, counts.known_failure,
                    counts.unknown, counts.cap_fences, counts.max_ranges);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FLITZFS_CLEAN_CFAPI_REQUEST_LEDGER_R1 HOLD %s\n", e.what());
        return 2;
    }
}
