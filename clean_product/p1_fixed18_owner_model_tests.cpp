// Original directed inert owner/controller fixture. No Windows, files,
// processes, token, native operation or external data.
#include "p1_fixed18_owner_model.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>

namespace {
namespace p = flitzfs::p1_fixture;
using p::DirectEvidence;
using p::Snapshot;
using p::State;
constexpr p::Authority good_authority() noexcept {
    return p::Authority{true, true, true, true, true, true, true, true, true, true, true, true};
}
void must(bool ok) {
    if (!ok)
        throw std::runtime_error("P1_FIXED18_KAT");
}
p::Entry absent() noexcept {
    p::Entry e{};
    e.presence = p::Presence::absent;
    return e;
}
Snapshot snapshot(std::size_t completed) noexcept {
    Snapshot s{};
    s.observation_known = true;
    s.auth_context_known = true;
    s.auth_context_same = true;
    s.forbidden_known = p::forbidden_mask;
    s.forbidden_absent = p::forbidden_mask;
    const auto mask = p::expected_mask(completed);
    for (std::size_t i = 0; i < p::role_count; ++i) {
        auto& e = s.entries[i];
        if ((mask & p::bit(i)) == 0U) {
            e = absent();
            continue;
        }
        const auto& spec = p::roles[i];
        e.presence = p::Presence::present;
        e.identity = p::Identity{19U, static_cast<std::uint64_t>(i) + 1U, 0U};
        e.extent = spec.extent;
        e.first_body = spec.body;
        e.second_body = spec.body;
        e.acquisition_known = true;
        e.close_known = true;
        e.named_repeat_known = true;
        e.name_exact = true;
        e.marks_equal = true;
        e.private_acl = true;
        e.ordinary_attrs = true;
        if (spec.directory) {
            e.directory_children = p::children(mask, i);
            e.directory_roster_known = true;
        } else {
            e.single_link = true;
            e.default_stream = true;
            e.first_read_known = true;
            e.first_eof = true;
            e.second_read_known = true;
            e.second_eof = true;
            e.reads_equal = true;
        }
    }
    return s;
}
DirectEvidence direct(std::size_t ordinal) noexcept {
    const auto& spec = p::steps[ordinal];
    DirectEvidence e{};
    e.ordinal = ordinal;
    e.arguments = spec.arguments;
    e.code = spec.code;
    e.out = spec.out;
    e.err = spec.err;
    e.process_observed = true;
    e.natural_terminal = true;
    e.stdout_eof = true;
    e.stderr_eof = true;
    e.direct_close_known = true;
    e.capture_retired = true;
    e.source_and_executable_repeat_known = true;
    e.source_and_executable_repeat = true;
    return e;
}
void ready(p::Controller& c) {
    must(c.authorize(good_authority()));
    must(c.state() == State::authorized && !c.next().has_value());
    must(c.start(snapshot(0)));
    must(c.state() == State::ready && c.next().has_value());
}
void pending(p::Controller& c) {
    ready(c);
    must(c.begin(snapshot(0)));
    must(c.state() == State::direct_pending && !c.next().has_value());
}
void awaiting(p::Controller& c) {
    pending(c);
    must(c.accept_direct(direct(0)));
    must(c.state() == State::awaiting_post && !c.next().has_value());
}
void terminal(const p::Controller& c, State expected) {
    must(c.state() == expected && !c.next().has_value());
}
void complete_schedule(p::Controller& c) {
    ready(c);
    for (std::size_t i = 0; i < p::direct_count; ++i) {
        const auto next = c.next();
        must(next.has_value() && next->arguments == p::steps[i].arguments && next->code == p::steps[i].code &&
             next->out == p::steps[i].out && next->err == p::steps[i].err);
        must(c.begin(snapshot(i)) && c.state() == State::direct_pending);
        must(c.accept_direct(direct(i)) && c.state() == State::awaiting_post);
        must(c.post(snapshot(i + 1U)));
        must(c.count().directs == i + 1U);
    }
    terminal(c, State::complete);
    must(c.count() == p::final_count);
}
std::size_t authority_controls() {
    constexpr std::array<bool p::Authority::*, 12> fields{
        &p::Authority::source_pins,         &p::Authority::link_qualified,
        &p::Authority::standard_provenance, &p::Authority::non_elevated_default_no_linked,
        &p::Authority::no_admin_group,      &p::Authority::no_restrictions_or_appcontainer,
        &p::Authority::no_impersonation,    &p::Authority::backup_restore_disabled,
        &p::Authority::same_auth_context,   &p::Authority::local_ntfs,
        &p::Authority::own_private_path,    &p::Authority::known_preflight};
    std::size_t count = 0;
    for (const auto field : fields) {
        auto a = good_authority();
        a.*field = false;
        p::Controller c;
        must(!c.authorize(a));
        const auto expected = field == &p::Authority::known_preflight ? State::unknown_hold : State::known_hold;
        terminal(c, expected);
        must(!c.start(snapshot(0)) && c.count() == p::Count{});
        ++count;
    }
    return count;
}
struct SnapshotFault {
    void (*mutate)(Snapshot&);
    State expected;
};
struct DirectFault {
    void (*mutate)(DirectEvidence&);
    State expected;
};
std::size_t initial_controls() {
    const std::array<SnapshotFault, 21> faults{{
        {[](Snapshot& s) { s.observation_known = false; }, State::unknown_hold},
        {[](Snapshot& s) { s.forbidden_known &= ~p::Mask{1}; }, State::unknown_hold},
        {[](Snapshot& s) { s.forbidden_absent &= ~p::Mask{1}; }, State::known_hold},
        {[](Snapshot& s) { s.entries[10] = absent(); }, State::known_hold},
        {[](Snapshot& s) { s.entries[6] = snapshot(1).entries[6]; }, State::known_hold},
        {[](Snapshot& s) { s.entries[11].identity.volume = 0; }, State::known_hold},
        {[](Snapshot& s) { s.entries[11].identity = s.entries[10].identity; }, State::known_hold},
        {[](Snapshot& s) { ++s.entries[11].extent; }, State::known_hold},
        {[](Snapshot& s) { s.entries[11].second_body[0] ^= p::Byte{1}; }, State::known_hold},
        {[](Snapshot& s) { s.entries[1].directory_children &= ~p::bit(10); }, State::known_hold},
        {[](Snapshot& s) { s.entries[1].directory_children |= p::bit(30); }, State::known_hold},
        {[](Snapshot& s) { s.entries[1].first_read_known = true; }, State::known_hold},
        {[](Snapshot& s) { s.entries[11].named_repeat_known = false; }, State::unknown_hold},
        {[](Snapshot& s) { s.entries[11].first_eof = false; }, State::unknown_hold},
        {[](Snapshot& s) { s.entries[11].second_read_known = false; }, State::unknown_hold},
        {[](Snapshot& s) { s.entries[11].single_link = false; }, State::known_hold},
        {[](Snapshot& s) { s.entries[30].identity = p::Identity{19U, 100U, 0U}; }, State::known_hold},
        {[](Snapshot& s) { s.entries[11].close_known = false; }, State::unknown_hold},
        {[](Snapshot& s) {
             ++s.entries[11].extent;
             s.entries[17].close_known = false;
         },
         State::unknown_hold},
        {[](Snapshot& s) { s.auth_context_known = false; }, State::unknown_hold},
        {[](Snapshot& s) { s.auth_context_same = false; }, State::known_hold},
    }};
    std::size_t count = 0;
    for (const auto& fault : faults) {
        p::Controller c;
        must(c.authorize(good_authority()));
        auto s = snapshot(0);
        fault.mutate(s);
        must(!c.start(s));
        terminal(c, fault.expected);
        must(c.count() == p::Count{});
        ++count;
    }
    return count;
}
std::size_t pre_controls() {
    const std::array<SnapshotFault, 5> faults{{
        {[](Snapshot& s) { s.entries[10].identity.low = 100U; }, State::known_hold},
        {[](Snapshot& s) { s.entries[10].name_exact = false; }, State::known_hold},
        {[](Snapshot& s) { s.entries[1].unexpected_entries = 1U; }, State::known_hold},
        {[](Snapshot& s) { s.entries[10].close_known = false; }, State::unknown_hold},
        {[](Snapshot& s) { s.auth_context_same = false; }, State::known_hold},
    }};
    std::size_t count = 0;
    for (const auto& fault : faults) {
        p::Controller c;
        ready(c);
        auto s = snapshot(0);
        fault.mutate(s);
        must(!c.begin(s));
        terminal(c, fault.expected);
        must(c.count().observations == 1U && c.count().directs == 0U);
        ++count;
    }
    return count;
}
std::size_t direct_controls() {
    const std::array<DirectFault, 19> faults{{
        {[](DirectEvidence& e) { ++e.ordinal; }, State::known_hold},
        {[](DirectEvidence& e) { e.arguments.op = p::Op::inspect; }, State::known_hold},
        {[](DirectEvidence& e) { ++e.arguments.argc; }, State::known_hold},
        {[](DirectEvidence& e) { e.arguments.expected = p::text64("x"); }, State::known_hold},
        {[](DirectEvidence& e) { e.code = 78; }, State::known_hold},
        {[](DirectEvidence& e) { ++e.out.extent; }, State::known_hold},
        {[](DirectEvidence& e) { e.out.body[0] ^= p::Byte{1}; }, State::known_hold},
        {[](DirectEvidence& e) { e.err.extent = 1U; }, State::known_hold},
        {[](DirectEvidence& e) { e.out.extent = p::stdout_cap + 1U; }, State::known_hold},
        {[](DirectEvidence& e) { e.err.extent = p::stderr_cap + 1U; }, State::known_hold},
        {[](DirectEvidence& e) { e.process_observed = false; }, State::unknown_hold},
        {[](DirectEvidence& e) { e.stdout_eof = false; }, State::unknown_hold},
        {[](DirectEvidence& e) { e.stderr_eof = false; }, State::unknown_hold},
        {[](DirectEvidence& e) { e.direct_close_known = false; }, State::unknown_hold},
        {[](DirectEvidence& e) { e.natural_terminal = false; }, State::unknown_hold},
        {[](DirectEvidence& e) { e.capture_retired = false; }, State::unknown_hold},
        {[](DirectEvidence& e) { e.source_and_executable_repeat = false; }, State::known_hold},
        {[](DirectEvidence& e) {
             e.arguments.op = p::Op::restore;
             e.direct_close_known = false;
         },
         State::unknown_hold},
        {[](DirectEvidence& e) { e.source_and_executable_repeat_known = false; }, State::unknown_hold},
    }};
    std::size_t count = 0;
    for (const auto& fault : faults) {
        p::Controller c;
        pending(c);
        auto d = direct(0);
        fault.mutate(d);
        must(!c.accept_direct(d));
        terminal(c, fault.expected);
        must(c.count().observations == 2U && c.count().directs == 0U);
        ++count;
    }
    return count;
}
std::size_t post_controls() {
    const std::array<SnapshotFault, 10> faults{{
        {[](Snapshot& s) { s.entries[6] = absent(); }, State::known_hold},
        {[](Snapshot& s) { s.entries[18] = absent(); }, State::known_hold},
        {[](Snapshot& s) { s.entries[19].first_body[0] ^= p::Byte{1}; }, State::known_hold},
        {[](Snapshot& s) { s.entries[19].identity = s.entries[10].identity; }, State::known_hold},
        {[](Snapshot& s) { s.entries[10].identity.low = 100U; }, State::known_hold},
        {[](Snapshot& s) { s.entries[6].directory_children &= ~p::bit(20); }, State::known_hold},
        {[](Snapshot& s) { s.forbidden_absent &= ~p::Mask{1}; }, State::known_hold},
        {[](Snapshot& s) { s.entries[19].close_known = false; }, State::unknown_hold},
        {[](Snapshot& s) { s.entries[19].named_repeat_known = false; }, State::unknown_hold},
        {[](Snapshot& s) { s.auth_context_known = false; }, State::unknown_hold},
    }};
    std::size_t count = 0;
    for (const auto& fault : faults) {
        p::Controller c;
        awaiting(c);
        auto s = snapshot(1);
        fault.mutate(s);
        must(!c.post(s));
        terminal(c, fault.expected);
        must(c.count().observations == 2U && c.count().directs == 1U);
        ++count;
    }
    return count;
}
std::size_t order_controls(p::Controller& completed) {
    std::size_t count = 0;
    {
        p::Controller c;
        ready(c);
        must(!c.accept_direct(direct(0)));
        terminal(c, State::known_hold);
        ++count;
    }
    {
        p::Controller c;
        pending(c);
        must(!c.post(snapshot(1)));
        terminal(c, State::unknown_hold);
        ++count;
    }
    {
        p::Controller c;
        pending(c);
        must(!c.begin(snapshot(0)));
        terminal(c, State::unknown_hold);
        ++count;
    }
    {
        p::Controller c;
        awaiting(c);
        must(!c.accept_direct(direct(0)));
        terminal(c, State::known_hold);
        ++count;
    }
    {
        p::Controller c;
        auto a = good_authority();
        a.link_qualified = false;
        must(!c.authorize(a));
        const auto prior = c.count();
        must(!c.authorize(good_authority()) && !c.start(snapshot(0)) && !c.begin(snapshot(0)) &&
             !c.accept_direct(direct(0)) && !c.post(snapshot(1)));
        terminal(c, State::known_hold);
        must(c.count() == prior);
        ++count;
    }
    {
        p::Controller c;
        pending(c);
        auto d = direct(0);
        d.direct_close_known = false;
        must(!c.accept_direct(d));
        const auto prior = c.count();
        must(!c.begin(snapshot(0)) && !c.accept_direct(direct(0)) && !c.post(snapshot(1)));
        terminal(c, State::unknown_hold);
        must(c.count() == prior);
        ++count;
    }
    {
        const auto prior = completed.count();
        must(!completed.begin(snapshot(p::direct_count)) && !completed.accept_direct(direct(0)) &&
             !completed.post(snapshot(p::direct_count)));
        terminal(completed, State::complete);
        must(completed.count() == prior);
        ++count;
    }
    {
        p::Controller c;
        must(!c.start(snapshot(0)));
        terminal(c, State::known_hold);
        must(c.count() == p::Count{});
        ++count;
    }
    return count;
}
std::size_t api_bounds_controls() {
    std::size_t count = 0;
    const auto s = snapshot(0);
    const auto mask = p::initial_mask();
    constexpr auto high = p::Mask{1} << p::role_count;
    must(p::entry_verdict(absent(), p::role_count, mask) == p::Verdict::known_hold);
    ++count;
    must(p::entry_verdict(p::Entry{}, p::role_count, mask) == p::Verdict::unknown_hold);
    ++count;
    auto unresolved = s.entries[10];
    unresolved.close_known = false;
    must(p::entry_verdict(unresolved, p::role_count + 100U, mask) == p::Verdict::unknown_hold);
    ++count;
    must(p::snapshot_verdict(s, mask | high, nullptr, 0U) == p::Verdict::known_hold);
    ++count;
    p::Ids retained{};
    for (std::size_t i = 0; i < p::role_count; ++i)
        retained[i] = s.entries[i].identity;
    must(p::snapshot_verdict(s, mask, &retained, mask | high) == p::Verdict::known_hold);
    ++count;
    auto mixed = s;
    mixed.entries[17].close_known = false;
    must(p::snapshot_verdict(mixed, mask | high, nullptr, 0U) == p::Verdict::unknown_hold);
    ++count;
    must(p::snapshot_verdict(s, mask, nullptr, mask) == p::Verdict::known_hold);
    ++count;
    must(p::direct_verdict(direct(0), p::direct_count) == p::Verdict::known_hold);
    ++count;
    must(p::entry_verdict(s.entries[10], 10U, mask | high) == p::Verdict::known_hold);
    ++count;
    return count;
}
struct RawCounts {
    std::size_t positives{};
    std::size_t cuts{};
    std::size_t preexisting{};
    std::size_t shape{};
    std::size_t explicit_close{};
};
RawCounts raw_retirement_controls() {
    using Slot = p::RawSlotState;
    using Verdict = p::Verdict;
    RawCounts count{};
    p::RawLedger full{};
    full.used = p::raw_owner_cap;
    full.slots.fill(Slot::live);
    auto good = p::raw_retire_all(full, std::nullopt);
    must(good.verdict == Verdict::clear && !good.retained.unknown && good.attempted == p::raw_owner_cap);
    for (std::size_t j = 0; j < p::raw_owner_cap; ++j) {
        must(good.attempts[j] == p::raw_owner_cap - 1U - j);
        must(good.retained.slots[j] == Slot::retired);
    }
    ++count.positives;
    for (std::size_t fail = 0; fail < p::raw_owner_cap; ++fail) {
        const auto cut = p::raw_retire_all(full, fail);
        must(cut.verdict == Verdict::unknown_hold && cut.retained.unknown && cut.attempted == p::raw_owner_cap - fail);
        for (std::size_t j = 0; j < cut.attempted; ++j)
            must(cut.attempts[j] == p::raw_owner_cap - 1U - j);
        for (std::size_t j = 0; j < p::raw_owner_cap; ++j)
            must(cut.retained.slots[j] == (j > fail ? Slot::retired : j == fail ? Slot::unknown : Slot::live));
        const auto repeat = p::raw_retire_all(cut.retained, std::nullopt);
        const auto one = p::raw_retire_one(cut.retained, 0U, true);
        must(repeat.verdict == Verdict::unknown_hold && repeat.attempted == 0U &&
             repeat.retained.slots == cut.retained.slots && one.verdict == Verdict::unknown_hold &&
             one.attempted == 0U && one.retained.slots == cut.retained.slots);
        ++count.cuts;
    }
    p::RawLedger mixed{};
    mixed.used = 5U;
    mixed.slots[0] = Slot::live;
    mixed.slots[1] = Slot::reserved;
    mixed.slots[2] = Slot::retired;
    mixed.slots[3] = Slot::live;
    mixed.slots[4] = Slot::reserved;
    good = p::raw_retire_all(mixed, std::nullopt);
    must(good.verdict == Verdict::clear && good.attempted == 2U && good.attempts[0] == 3U && good.attempts[1] == 0U &&
         good.retained.slots[1] == Slot::reserved && good.retained.slots[2] == Slot::retired &&
         good.retained.slots[4] == Slot::reserved);
    ++count.positives;
    good = p::raw_retire_all(p::RawLedger{}, std::nullopt);
    must(good.verdict == Verdict::clear && good.attempted == 0U);
    ++count.positives;
    auto bad = full;
    bad.unknown = true;
    auto hold = p::raw_retire_all(bad, std::nullopt);
    must(hold.verdict == Verdict::unknown_hold && hold.attempted == 0U && hold.retained.slots == bad.slots);
    ++count.preexisting;
    bad = full;
    bad.slots[17] = Slot::unknown;
    hold = p::raw_retire_all(bad, std::nullopt);
    must(hold.verdict == Verdict::unknown_hold && hold.retained.unknown && hold.attempted == 0U &&
         hold.retained.slots == bad.slots);
    ++count.preexisting;
    bad.used = p::raw_owner_cap + 1U;
    hold = p::raw_retire_all(bad, std::nullopt);
    must(hold.verdict == Verdict::unknown_hold && hold.attempted == 0U);
    ++count.preexisting;
    const auto known_hold = [&](const p::RawRetirement& r) {
        must(r.verdict == Verdict::known_hold && !r.retained.unknown && r.attempted == 0U);
    };
    bad = full;
    bad.used = p::raw_owner_cap + 1U;
    known_hold(p::raw_retire_all(bad, std::nullopt));
    ++count.shape;
    bad = mixed;
    bad.slots[5] = Slot::live;
    known_hold(p::raw_retire_all(bad, std::nullopt));
    ++count.shape;
    bad = full;
    bad.slots[7] = static_cast<Slot>(255U);
    known_hold(p::raw_retire_all(bad, std::nullopt));
    ++count.shape;
    known_hold(p::raw_retire_all(full, p::raw_owner_cap));
    ++count.shape;
    known_hold(p::raw_retire_all(mixed, 1U));
    ++count.shape;
    good = p::raw_retire_one(full, 32U, true);
    must(good.verdict == Verdict::clear && good.attempted == 1U && good.attempts[0] == 32U &&
         good.retained.slots[32] == Slot::retired);
    ++count.explicit_close;
    hold = p::raw_retire_one(full, 32U, false);
    must(hold.verdict == Verdict::unknown_hold && hold.retained.unknown && hold.attempted == 1U &&
         hold.attempts[0] == 32U && hold.retained.slots[32] == Slot::unknown &&
         p::raw_retire_all(hold.retained, std::nullopt).attempted == 0U);
    ++count.explicit_close;
    known_hold(p::raw_retire_one(full, p::raw_owner_cap, true));
    ++count.explicit_close;
    known_hold(p::raw_retire_one(mixed, 1U, true));
    ++count.explicit_close;
    known_hold(p::raw_retire_one(mixed, 2U, true));
    ++count.explicit_close;
    return count;
}
}  // namespace
int main() {
    try {
        p::Controller completed;
        complete_schedule(completed);
        const auto a = authority_controls(), i = initial_controls(), p0 = pre_controls();
        const auto d = direct_controls(), p1 = post_controls(), o = order_controls(completed),
                   b = api_bounds_controls();
        must(a == 12U && i == 21U && p0 == 5U && d == 19U && p1 == 10U && o == 8U && b == 9U);
        must(1U + a + i + p0 + d + p1 + o + b == 85U);
        const auto raw = raw_retirement_controls();
        must(raw.positives == 3U && raw.cuts == 64U && raw.preexisting == 3U && raw.shape == 5U &&
             raw.explicit_close == 5U);
        must(85U + raw.positives + raw.cuts + raw.preexisting + raw.shape + raw.explicit_close == 165U);
        std::puts(
            "FLITZ_P1_FIXED18_PORTABLE_MODEL PASS positives=1 auth=12 initial=21 pre=5 direct=19 post=10 order=8 "
            "api_bounds=9 raw_retire_positive=3 raw_retire_cuts=64 raw_retire_preexisting=3 raw_retire_shape=5 "
            "raw_retire_explicit=5 total_directed=165 "
            "operations=18 known_refusals=6 observations=37 files=696 dirs=326 body_reads=1392 body_bytes=7134162 "
            "native=NO process=NO files=INERT authority=EXTERNAL");
        return 0;
    } catch (const std::exception&) {
        std::fputs("FLITZ_P1_FIXED18_PORTABLE_MODEL HOLD\n", stderr);
        return 1;
    }
}
