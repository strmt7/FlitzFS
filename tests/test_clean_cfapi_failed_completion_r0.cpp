// Original standalone, invented-only portable failed-completion model KAT.
// No existing callback/ledger behavior is changed. No OS, file or provider.
#include "clean_cfapi_failed_completion_r0.hpp"

#include <array>
#include <barrier>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace cf = flitz::clean_cfapi;
namespace fc = flitz::clean_cfapi::failed_completion_r0;

namespace {
void require(bool ok) {
    if (!ok) {
        std::fputs("FLITZ_FS_CFAPI_FAILED_COMPLETION_R0_PURE HOLD\n", stderr);
        std::abort();
    }
}

constexpr cf::LedgerOpaqueKey bytes8(std::uint8_t start) noexcept {
    cf::LedgerOpaqueKey result{};
    for (std::size_t i = 0; i < result.size(); ++i) {
        result[i] = static_cast<std::uint8_t>(static_cast<unsigned>(start) + i);
    }
    return result;
}

constexpr cf::LedgerDigest digest(std::uint8_t value) noexcept {
    cf::LedgerDigest result{};
    result.fill(value);
    return result;
}

constexpr cf::LedgerRequestKey key_a{bytes8(0x00u), bytes8(0x10u)};
constexpr cf::LedgerRequestKey key_b{bytes8(0x08u), bytes8(0x18u)};
constexpr cf::LedgerRequestKey key_c{bytes8(0x20u), bytes8(0x30u)};
constexpr cf::LedgerRequestKey key_d{bytes8(0x40u), bytes8(0x50u)};

constexpr cf::LedgerAuthority authority(std::uint32_t extent = 12305u) noexcept {
    return {7u, bytes8(0x01u), 123u, 100u, 200u, digest(0x11u), 3u, digest(0x22u), extent};
}
constexpr auto base = authority();

constexpr fc::Evidence evidence(cf::LedgerRequestKey key = key_a,
                                 cf::LedgerAuthority auth = base) noexcept {
    return {auth, key, 4096, 4096, {4096u, 8192u},
            fc::Cause::generation_unavailable_all_overlaps, fc::cloud_unsuccessful,
            true, true, true};
}

struct Birth {
    cf::LedgerRequestKey key;
    cf::LedgerInterval original;
};
constexpr Birth a{key_a, {0u, 8192u}};
constexpr Birth b{key_b, {4096u, 12288u}};
constexpr Birth c{key_c, {12288u, 12305u}};
constexpr Birth d{key_d, {4096u, 8192u}};

void births(fc::Model& model, std::initializer_list<Birth> rows,
            cf::LedgerAuthority auth = base) {
    for (const auto& row : rows) {
        require(model.admit(auth, row.key, row.original) == fc::Code::accepted);
    }
}

void live(const fc::Snapshot& snapshot, std::size_t index,
          std::initializer_list<cf::LedgerInterval> expected) {
    require(index < snapshot.births);
    cf::LedgerNeed want{};
    for (const auto& interval : expected) {
        require(want.count < want.intervals.size());
        want.intervals[want.count++] = interval;
    }
    require(snapshot.slots[index].live == want);
}

using Ordinals = std::array<std::uint32_t, cf::ledger_active_cap>;

Ordinals ordinals(std::initializer_list<std::uint32_t> list) {
    Ordinals values{};
    require(list.size() <= values.size());
    std::size_t index = 0;
    for (const auto ordinal : list) {
        require(ordinal != 0u);
        values[index++] = ordinal;
    }
    return values;
}

struct Sink {
    fc::Direct result{fc::Direct::known_accepted_failure};
    bool throws{};
    unsigned calls{};
    fc::Owner seen{};
    fc::Direct operator()(const fc::Owner& owner) {
        ++calls;
        seen = owner;
        if (throws) {
            throw std::runtime_error("invented direct unknown");
        }
        return result;
    }
};

void zero(const fc::Result& result) {
    require(result.attempted == 0u && !result.direct_known && result.affected_count == 0u &&
            result.affected == Ordinals{} && result.positive_increment == 0u);
}

void no_positive_successor(fc::Model& model, const cf::LedgerAuthority& auth,
                           const cf::LedgerRequestKey& key) {
    const auto before = model.observe();
    const fc::PositiveOwner sentinel{cf::LedgerClaim{999u, {4096u, 4096u}}, digest(0x99u)};
    auto output = sentinel;
    require(model.prepare_positive_for_fixture(auth, key, digest(0x77u), output) ==
            fc::Code::no_successor);
    require(output == sentinel);
    require(model.begin_positive_submit_for_fixture(auth, key, sentinel) == fc::Code::no_successor);
    require(model.seed_observed_positive_prefix_for_fixture(auth, key, {4096u, 4096u}) ==
            fc::Code::no_successor);
    require(model.observe() == before);
}

void known_result(fc::Model& model, const fc::Evidence& input, const fc::Snapshot& before,
                  const fc::Owner& seen, const fc::Result& result,
                  std::initializer_list<std::uint32_t> affected) {
    const auto expected = ordinals(affected);
    const auto after = model.observe();
    require(result.code == fc::Code::known_failed_completion_no_positive_credit &&
            result.attempted == 1u && result.direct_known && !result.owner_retained &&
            result.affected == expected && result.affected_count == affected.size() &&
            result.positive_increment == 0u);
    require(seen.evidence == input && seen.affected == expected &&
            seen.count == affected.size() && seen.roster_version == before.roster_version &&
            seen.target_ordinal > 0u && seen.target_ordinal <= before.births &&
            before.slots[seen.target_ordinal - 1u].key == input.key);
    require(after.owner == seen && after.phase == fc::Phase::known_failed &&
            after.failure_attempts == 1u && after.direct_known && !after.dirty &&
            after.roster_version == before.roster_version && after.births == before.births &&
            after.prior_positive_bytes == before.prior_positive_bytes &&
            after.positive_owners() == 0u && !after.successor_allowed() && !after.quiet());
    for (std::size_t i = 0; i < before.births; ++i) {
        auto slot = before.slots[i];
        bool hit = false;
        for (const auto ordinal : affected) {
            if (static_cast<std::size_t>(ordinal) == i + 1u) {
                hit = true;
            }
        }
        if (hit) {
            slot.state = cf::LedgerState::terminal_failed;
        }
        // Whole observed affected row is terminal failed, but its prior live
        // geometry and already-known positive credit are not rewritten.
        require(after.slots[i] == slot);
    }
    no_positive_successor(model, input.authority, input.key);
}

void direct_known(fc::Model& model, const fc::Evidence& input,
                  std::initializer_list<std::uint32_t> affected) {
    const auto before = model.observe();
    Sink sink{};
    const auto result = model.fail(input, sink);
    require(sink.calls == 1u);
    known_result(model, input, before, sink.seen, result, affected);
}

// Six exact frozen known accepted failure cases; nothing counts as data.
void known_cases() {
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto snapshot = model.observe();
        live(snapshot, 0u, {{0u, 8192u}});
        live(snapshot, 1u, {{4096u, 12288u}});
        live(snapshot, 2u, {{12288u, 12305u}});
        direct_known(model, evidence(), {1u, 2u});
    }
    {
        fc::Model model(base);
        births(model, {a, {key_b, {4096u, 8192u}}});
        require(model.cancel(base, key_a, 0, 4096, cf::LedgerCancel::io_aborted) == fc::Code::accepted);
        const auto snapshot = model.observe();
        live(snapshot, 0u, {{4096u, 8192u}});
        live(snapshot, 1u, {{4096u, 8192u}});
        direct_known(model, evidence(), {1u, 2u});
    }
    {
        fc::Model model(base);
        births(model, {{key_a, {12288u, 12305u}}});
        live(model.observe(), 0u, {{12288u, 12305u}});
        auto input = evidence();
        input.offset = 12288;
        input.length = 17;
        input.proof = {12288u, 12305u};
        input.cause = fc::Cause::verified_generation_corrupt_all_overlaps;
        direct_known(model, input, {1u});
    }
    {
        fc::Model model(base);
        births(model, {a});
        // Invented typed already-known positive prefix, not old first-claim reachability.
        require(model.seed_observed_positive_prefix_for_fixture(base, key_a, {0u, 4096u}) ==
                fc::Code::accepted);
        const auto snapshot = model.observe();
        live(snapshot, 0u, {{4096u, 8192u}});
        require(snapshot.prior_positive_bytes == 4096u && snapshot.slots[0].prior_positive_bytes == 4096u);
        direct_known(model, evidence(), {1u});
    }
    {
        fc::Model model(base);
        births(model, {a, {key_b, {6144u, 10240u}}});
        const auto snapshot = model.observe();
        live(snapshot, 0u, {{0u, 8192u}});
        live(snapshot, 1u, {{6144u, 10240u}});
        auto input = evidence();
        input.cause = fc::Cause::verified_generation_corrupt_all_overlaps;
        direct_known(model, input, {1u, 2u});
    }
    {
        fc::Model model(base);
        births(model, {a, {key_b, {8192u, 12288u}}});
        const auto snapshot = model.observe();
        live(snapshot, 0u, {{0u, 8192u}});
        live(snapshot, 1u, {{8192u, 12288u}});
        direct_known(model, evidence(), {1u});
    }
}

void refuse_exact(fc::Model& model, const fc::Evidence& input, fc::Code code) {
    const auto before = model.observe();
    Sink sink{};
    const auto result = model.fail(input, sink);
    zero(result);
    require(result.code == code && sink.calls == 0u && model.observe() == before);
}

template<class Mutate>
void refusal(Mutate mutate, fc::Code code) {
    fc::Model model(base);
    births(model, {a, b, c});
    auto input = evidence();
    mutate(input);
    refuse_exact(model, input, code);
}

constexpr cf::LedgerRequestKey generated(std::uint32_t ordinal) noexcept {
    cf::LedgerRequestKey key{};
    key.transfer.fill(0xaau);
    key.request.fill(0xbbu);
    const std::uint32_t number = ordinal + 1u;
    for (std::size_t i = 0; i < 4u; ++i) {
        const auto value = static_cast<std::uint8_t>(number >> (8u * i));
        key.transfer[i] = value;
        key.request[i] = value;
    }
    return key;
}

void owner_refusal(fc::Model& model, std::size_t slot_index, cf::LedgerState expected_state,
                  const fc::PositiveOwner& positive) {
    const auto before = model.observe();
    require(before.slots[slot_index].positive == positive &&
            before.slots[slot_index].state == expected_state && before.positive_owners() == 1u);
    Sink sink{};
    const auto result = model.fail(evidence(), sink);
    zero(result);
    require(result.code == fc::Code::owner_fence_hold && result.owner_retained && sink.calls == 0u);
    auto expected = before;
    expected.phase = fc::Phase::owner_fenced;
    const auto after = model.observe();
    require(after == expected && !after.successor_allowed() && !after.quiet() &&
            after.slots[slot_index].positive == positive && after.failure_attempts == 0u);
    no_positive_successor(model, base, key_a);
}

fc::PositiveOwner prepare(fc::Model& model, const cf::LedgerRequestKey& key,
                          cf::TransferRange expected) {
    fc::PositiveOwner positive{};
    require(model.prepare_positive_for_fixture(base, key, digest(0x77u), positive) ==
            fc::Code::accepted);
    require(positive.claim == cf::LedgerClaim{1u, expected} &&
            positive.payload_identity == digest(0x77u));
    return positive;
}

// Thirty prior frozen refusals; each first-party directed case is distinct.
void prior_refusals() {
    refusal([](auto& e) { e.authority.epoch = 8u; }, fc::Code::invalid_authority);
    refusal([](auto& e) { e.authority.connection = {8u, 7u, 6u, 5u, 4u, 3u, 2u, 1u}; },
            fc::Code::invalid_authority);
    refusal([](auto& e) { e.authority.root_file_id = 101u; }, fc::Code::invalid_authority);
    refusal([](auto& e) { e.authority.placeholder_file_id = 201u; }, fc::Code::invalid_authority);
    refusal([](auto& e) { e.authority.placeholder_identity_sha = digest(0x33u); }, fc::Code::invalid_authority);
    refusal([](auto& e) { e.authority.generation = 4u; }, fc::Code::invalid_authority);
    refusal([](auto& e) { e.authority.manifest_sha = digest(0x44u); }, fc::Code::invalid_authority);
    refusal([](auto& e) { e.key = key_d; }, fc::Code::invalid_key);
    refusal([](auto& e) { e.context_known = false; }, fc::Code::invalid_context);
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto before = model.observe();
        require(model.admit(base, key_a, a.original) == fc::Code::duplicate_key);
        require(model.observe() == before);
    }
    refusal([](auto& e) { e.cause = fc::Cause::caller_cancel; }, fc::Code::failure_cause_refused);
    refusal([](auto& e) { e.cause = fc::Cause::caller_deadline; }, fc::Code::failure_cause_refused);
    refusal([](auto& e) { e.shared_proof_known = false; }, fc::Code::failure_proof_refused);
    refusal([](auto& e) { e.completion_status = 0u; }, fc::Code::status_refused);
    refusal([](auto& e) { e.completion_status = 0x80004005u; }, fc::Code::status_refused);
    refusal([](auto& e) { e.completion_status = 0xc0000001u; }, fc::Code::status_refused);
    refusal([](auto& e) { e.length = 0; }, fc::Code::range_refused);
    refusal([](auto& e) { e.offset = -4096; }, fc::Code::range_refused);
    refusal([](auto& e) { e.offset = 4097; }, fc::Code::range_refused);
    refusal([](auto& e) { e.length = 17; }, fc::Code::range_refused);
    refusal([](auto& e) { e.offset = 12288; e.length = 18; }, fc::Code::range_refused);
    {
        fc::Model model(base);
        births(model, {a, b, c});
        require(model.cancel(base, key_a, 5000, 1000, cf::LedgerCancel::io_aborted) == fc::Code::accepted);
        live(model.observe(), 0u, {{0u, 5000u}, {6000u, 8192u}});
        refuse_exact(model, evidence(), fc::Code::residual_refused);
    }
    refusal([](auto& e) { e.proof = {8192u, 12288u}; }, fc::Code::failure_proof_refused);
    refusal([](auto& e) { e.offset = 8192; }, fc::Code::residual_refused);
    {
        fc::Model model(base);
        births(model, {a, b, c});
        require(model.cancel(base, key_a, 0, 8192, cf::LedgerCancel::io_aborted) == fc::Code::accepted);
        live(model.observe(), 0u, {});
        refuse_exact(model, evidence(), fc::Code::residual_refused);
    }
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto positive = prepare(model, key_b, {4096u, 8192u});
        require(model.begin_positive_submit_for_fixture(base, key_b, positive) == fc::Code::accepted);
        owner_refusal(model, 1u, cf::LedgerState::submitting, positive);
    }
    {
        fc::Model model(base);
        for (std::uint32_t i = 0; i < cf::ledger_birth_cap; ++i) {
            const auto key = generated(i);
            require(model.admit(base, key, {0u, 4096u}) == fc::Code::accepted);
            require(model.cancel(base, key, 0, 4096, cf::LedgerCancel::io_aborted) == fc::Code::accepted);
        }
        const auto before = model.observe();
        require(before.births == cf::ledger_birth_cap && before.active() == 0u &&
                before.failure_attempts == 0u);
        require(model.admit(base, generated(64u), {0u, 4096u}) == fc::Code::birth_cap);
        require(model.observe() == before);
    }
    {
        fc::Model model(base);
        for (std::uint32_t i = 0; i < cf::ledger_active_cap; ++i) {
            require(model.admit(base, generated(i), {0u, 4096u}) == fc::Code::accepted);
        }
        const auto before = model.observe();
        require(before.active() == cf::ledger_active_cap && before.failure_attempts == 0u);
        require(model.admit(base, generated(8u), {0u, 4096u}) == fc::Code::active_cap);
        require(model.observe() == before);
    }
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto initial = model.observe();
        direct_known(model, evidence(), {1u, 2u});
        const auto known = model.observe();
        require(known != initial && known.failure_attempts == 1u);
        refuse_exact(model, evidence(), fc::Code::no_successor);
    }
    {
        constexpr auto large = authority(cf::logical_extent_cap);
        fc::Model model(large);
        births(model, {{key_a, {0u, 69632u}}}, large);
        auto input = evidence(key_a, large);
        input.offset = 0;
        input.length = 69632;
        input.proof = {0u, 69632u};
        refuse_exact(model, input, fc::Code::range_refused);
    }
}

// Five supplemental positive owner fences. B's first real shape [0,4096)
// does not intersect the failed [4096,8192), while B's second residual does.
// C's EOF claim is entirely outside both affected requests.
void additional_owner_refusals() {
    for (const auto state : {cf::LedgerState::prepared, cf::LedgerState::prepared_stale,
                             cf::LedgerState::submitting}) {
        fc::Model model(base);
        births(model, {a, {key_b, {0u, 12288u}}, c});
        require(model.cancel(base, key_b, 4096, 2048, cf::LedgerCancel::io_aborted) == fc::Code::accepted);
        live(model.observe(), 1u, {{0u, 4096u}, {6144u, 12288u}});
        const auto positive = prepare(model, key_b, {0u, 4096u});
        if (state == cf::LedgerState::prepared_stale) {
            require(model.cancel(base, key_b, 0, 4096, cf::LedgerCancel::io_timeout) == fc::Code::accepted);
            live(model.observe(), 1u, {{6144u, 12288u}});
        } else if (state == cf::LedgerState::submitting) {
            require(model.begin_positive_submit_for_fixture(base, key_b, positive) == fc::Code::accepted);
        }
        owner_refusal(model, 1u, state, positive);
    }
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto positive = prepare(model, key_c, {12288u, 17u});
        owner_refusal(model, 2u, cf::LedgerState::prepared, positive);
    }
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto positive = prepare(model, key_b, {4096u, 8192u});
        require(model.cancel(base, key_b, 4096, 4096, cf::LedgerCancel::io_aborted) == fc::Code::accepted);
        const auto stale = model.observe();
        live(stale, 1u, {{8192u, 12288u}});
        require(stale.slots[1].state == cf::LedgerState::prepared_stale &&
                stale.slots[1].positive == positive && stale.active() == 3u &&
                stale.positive_owners() == 1u && stale.roster_version == 4u);
        require(model.cancel(base, key_b, 8192, 4096, cf::LedgerCancel::io_timeout) == fc::Code::accepted);
        const auto empty = model.observe();
        live(empty, 1u, {});
        require(empty.slots[1].state == cf::LedgerState::prepared_stale &&
                empty.slots[1].positive == positive && empty.active() == 3u &&
                empty.positive_owners() == 1u && empty.roster_version == 5u &&
                empty.cancel_changes == 2u && empty.failure_attempts == 0u);
        owner_refusal(model, 1u, cf::LedgerState::prepared_stale, positive);
    }
}

void unknown_result(fc::Model& model, const fc::Owner& seen, const fc::Result& result,
                    const fc::Snapshot& after_roster, bool direct_known,
                    fc::Code code) {
    const auto after = model.observe();
    require(result.code == code && result.attempted == 1u &&
            result.direct_known == direct_known && result.owner_retained &&
            result.affected_count == 0u && result.affected == Ordinals{} &&
            result.positive_increment == 0u);
    auto expected = after_roster;
    expected.phase = fc::Phase::sticky_unknown;
    expected.owner = seen;
    expected.failure_attempts = 1u;
    expected.direct_known = direct_known;
    require(after == expected && !after.successor_allowed() && !after.quiet());
    // Roster changes remain observed, but no exact failed affected set is
    // published; the reserved owner remains intact and no successor runs.
    no_positive_successor(model, base, key_a);
    refuse_exact(model, evidence(), fc::Code::no_successor);
}

void unspecified_cancel_cases() {
    // The documented no-special-reason cancel obeys the same exact range,
    // positive owner and reserved failure owner continuity rules.
    constexpr auto none = cf::LedgerCancel::unspecified;
    unsigned controls = 0u;
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto before = model.observe();
        require(model.cancel(base, key_a, 0, 4096, none) == fc::Code::accepted);
        const auto after = model.observe();
        live(after, 0u, {{4096u, 8192u}});
        require(after.slots[0].state == cf::LedgerState::ready &&
                after.slots[1] == before.slots[1] && after.slots[2] == before.slots[2] &&
                after.roster_version == before.roster_version + 1u &&
                after.cancel_changes == before.cancel_changes + 1u &&
                model.cancel(base, key_a, 0, 4096, none) == fc::Code::idempotent &&
                model.observe() == after);
        direct_known(model, evidence(), {1u, 2u});
        ++controls;
    }
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto before = model.observe();
        require(model.cancel(base, key_a, -1, 1, none) == fc::Code::invalid_geometry &&
                model.cancel(base, key_a, 0, 1, static_cast<cf::LedgerCancel>(3)) ==
                    fc::Code::invalid_context &&
                model.cancel(base, key_a, 0, 1, static_cast<cf::LedgerCancel>(255)) ==
                    fc::Code::invalid_context &&
                model.observe() == before);
        require(model.cancel(base, key_a, 0, 8192, none) == fc::Code::accepted);
        const auto after = model.observe();
        live(after, 0u, {});
        require(after.slots[0].state == cf::LedgerState::terminal_cancelled &&
                after.slots[1] == before.slots[1] && after.slots[2] == before.slots[2] &&
                after.cancel_changes == before.cancel_changes + 1u &&
                after.roster_version == before.roster_version + 1u &&
                model.cancel(base, key_a, 0, 8192, none) == fc::Code::idempotent &&
                model.observe() == after);
        refuse_exact(model, evidence(), fc::Code::residual_refused);
        ++controls;
    }
    {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto positive = prepare(model, key_b, {4096u, 8192u});
        const auto before = model.observe();
        require(model.cancel(base, key_b, 4096, 4096, none) == fc::Code::accepted);
        const auto after = model.observe();
        live(after, 1u, {{8192u, 12288u}});
        require(after.slots[1].state == cf::LedgerState::prepared_stale &&
                after.slots[1].positive == positive &&
                after.slots[0] == before.slots[0] && after.slots[2] == before.slots[2] &&
                after.positive_owners() == 1u &&
                after.roster_version == before.roster_version + 1u &&
                model.cancel(base, key_b, 4096, 4096, none) == fc::Code::idempotent &&
                model.observe() == after);
        owner_refusal(model, 1u, cf::LedgerState::prepared_stale, positive);
        ++controls;
    }
    {
        fc::Model model(base);
        births(model, {a, b, c});
        fc::Owner seen{};
        fc::Snapshot after{};
        unsigned calls = 0u;
        // fail reserves its exact owner and releases the mutex before calling
        // this bounded fake sink. No extra thread or scheduling assumption.
        auto sink = [&](const fc::Owner& reserved) {
            ++calls;
            seen = reserved;
            const auto before = model.observe();
            require(before.phase == fc::Phase::pending && before.owner == reserved &&
                    before.failure_attempts == 1u && !before.dirty &&
                    before.roster_version == reserved.roster_version &&
                    !before.successor_allowed() && !before.quiet());
            require(model.cancel(base, key_b, 6144, 2048, none) == fc::Code::accepted);
            after = model.observe();
            live(after, 1u, {{4096u, 6144u}, {8192u, 12288u}});
            require(after.phase == fc::Phase::pending && after.owner == reserved &&
                    after.dirty && after.roster_version == reserved.roster_version + 1u &&
                    after.cancel_changes == before.cancel_changes + 1u &&
                    after.slots[0] == before.slots[0] && after.slots[2] == before.slots[2] &&
                    model.cancel(base, key_b, 6144, 2048, none) == fc::Code::idempotent &&
                    model.observe() == after);
            return fc::Direct::known_accepted_failure;
        };
        const auto result = model.fail(evidence(), sink);
        require(calls == 1u);
        unknown_result(model, seen, result, after, true, fc::Code::roster_changed_unknown_sticky);
        ++controls;
    }
    require(controls == 4u);
}

struct GateSink {
    std::mutex mutex;
    std::condition_variable cv;
    bool entered{};
    bool release{};
    unsigned calls{};
    fc::Owner seen{};
    fc::Direct operator()(const fc::Owner& owner) {
        std::unique_lock<std::mutex> lock{mutex};
        ++calls;
        seen = owner;
        entered = true;
        cv.notify_all();
        cv.wait(lock, [this] { return release; });
        return fc::Direct::known_accepted_failure;
    }
    void wait_entered() {
        std::unique_lock<std::mutex> lock{mutex};
        cv.wait(lock, [this] { return entered; });
    }
    void finish() {
        const std::lock_guard<std::mutex> lock{mutex};
        release = true;
        cv.notify_all();
    }
};

void dirty_cancel(fc::Model& model) {
    require(model.cancel(base, key_b, 6144, 2048, cf::LedgerCancel::io_aborted) == fc::Code::accepted);
    const auto snapshot = model.observe();
    live(snapshot, 1u, {{4096u, 6144u}, {8192u, 12288u}});
    require(snapshot.dirty);
}

void dirty_birth(fc::Model& model) {
    require(model.admit(base, d.key, d.original) == fc::Code::accepted);
    const auto snapshot = model.observe();
    require(snapshot.births == 4u);
    live(snapshot, 3u, {{4096u, 8192u}});
    require(snapshot.dirty);
}

void dirty_trace(bool admission) {
    fc::Model model(base);
    births(model, {a, b, c});
    GateSink sink{};
    fc::Result result{};
    std::thread first([&] { result = model.fail(evidence(), sink); });
    sink.wait_entered();
    auto pending = model.observe();
    require(pending.phase == fc::Phase::pending && pending.failure_attempts == 1u &&
            !pending.successor_allowed() && !pending.quiet());
    // Existing frozen thread case includes this invariant under the same lock:
    // no new positive prepare/submit/seed while the failure owner is PENDING.
    no_positive_successor(model, base, key_a);
    std::thread roster([&] {
        if (admission) {
            dirty_birth(model);
        } else {
            dirty_cancel(model);
        }
    });
    roster.join();
    pending = model.observe();
    require(pending.dirty && pending.phase == fc::Phase::pending &&
            pending.roster_version == sink.seen.roster_version + 1u &&
            pending.owner == sink.seen);
    sink.finish();
    first.join();
    require(sink.calls == 1u);
    unknown_result(model, sink.seen, result, pending, true, fc::Code::roster_changed_unknown_sticky);
}

// Four strict sticky unknown cases from the original frozen set. The same
// exact cancel/birth geometry is also tested in two separately counted
// deterministic concurrent cases below, not counted as new invented shapes.
void unknown_cases() {
    for (bool throws : {false, true}) {
        fc::Model model(base);
        births(model, {a, b, c});
        const auto before = model.observe();
        Sink sink{fc::Direct::unknown, throws};
        const auto result = model.fail(evidence(), sink);
        require(sink.calls == 1u);
        unknown_result(model, sink.seen, result, before, false, fc::Code::direct_unknown_sticky);
    }
    dirty_trace(false);
    dirty_trace(true);
}

void simultaneous_births() {
    fc::Model model(base);
    std::barrier<> entered(3);
    std::mutex order;
    std::condition_variable cv;
    bool first_done = false;
    std::thread t1([&] {
        entered.arrive_and_wait();
        require(model.admit(base, a.key, a.original) == fc::Code::accepted);
        const std::lock_guard<std::mutex> lock{order};
        first_done = true;
        cv.notify_all();
    });
    std::thread t2([&] {
        entered.arrive_and_wait();
        {
            std::unique_lock<std::mutex> lock{order};
            cv.wait(lock, [&] { return first_done; });
        }
        require(model.admit(base, b.key, b.original) == fc::Code::accepted);
    });
    entered.arrive_and_wait();
    t1.join();
    t2.join();
    const auto before = model.observe();
    require(before.births == 2u && before.slots[0].key == key_a && before.slots[1].key == key_b);
    direct_known(model, evidence(), {1u, 2u});
}

void dual_failure_claim() {
    fc::Model model(base);
    births(model, {a, b});
    const auto before = model.observe();
    GateSink sink{};
    fc::Result first_result{};
    std::thread first([&] { first_result = model.fail(evidence(), sink); });
    sink.wait_entered();
    const auto pending = model.observe();
    require(pending.phase == fc::Phase::pending && pending.owner == sink.seen);
    no_positive_successor(model, base, key_b);
    Sink second_sink{};
    fc::Result second_result{};
    std::thread second([&] { second_result = model.fail(evidence(key_b), second_sink); });
    second.join();
    zero(second_result);
    require(second_result.code == fc::Code::pending_refused && second_sink.calls == 0u &&
            model.observe() == pending);
    sink.finish();
    first.join();
    require(sink.calls == 1u);
    known_result(model, evidence(), before, sink.seen, first_result, {1u, 2u});
}

void thread_cases() {
    simultaneous_births();
    dual_failure_claim();
    dirty_trace(false);
    dirty_trace(true);
}
} // namespace

int main() {
    static_assert(cf::ledger_birth_cap == 64u && cf::ledger_active_cap == 8u &&
                  cf::ledger_interval_cap == 32u && cf::ledger_cancel_change_cap == 4096u &&
                  cf::transfer_extent_cap == 65536u && cf::logical_extent_cap == 16777216u);
    known_cases();
    prior_refusals();
    additional_owner_refusals();
    unknown_cases();
    unspecified_cancel_cases();
    thread_cases();
    std::puts("FLITZ_FS_CFAPI_FAILED_COMPLETION_R0_PURE PASS known=6 refused=35 unknown=4 threads=4 "
              "prior_refused=30 owner_refused=5 positive_increment=0 pending_positive=BLOCKED "
              "status=0xC000CF12 native=NO provider=NO link=NO current_default=UNCHANGED");
}
