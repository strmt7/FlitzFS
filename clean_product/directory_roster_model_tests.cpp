#include "directory_roster_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <span>
#include <string_view>
#include <type_traits>

namespace {

using flitz::clean::native_fixture::DirectoryBuffer;
using flitz::clean::native_fixture::DirectoryRosterPass;
using flitz::clean::native_fixture::ExpectedMember;
using flitz::clean::native_fixture::MemberKind;
using flitz::clean::native_fixture::RosterEvidence;
using flitz::clean::native_fixture::RosterReason;
using flitz::clean::native_fixture::RosterState;
using flitz::clean::native_fixture::directory_attributes_offset;
using flitz::clean::native_fixture::directory_buffer_bytes;
using flitz::clean::native_fixture::directory_name_bytes_offset;
using flitz::clean::native_fixture::directory_name_offset;
using flitz::clean::native_fixture::same_closed_roster;

static_assert(!std::is_copy_constructible_v<DirectoryRosterPass>);
static_assert(!std::is_move_constructible_v<DirectoryRosterPass>);
static_assert(sizeof(DirectoryBuffer) == directory_buffer_bytes);
static_assert(alignof(DirectoryBuffer) >= 8);

constexpr std::uint32_t no_override = 0xffffffffU;
struct WireRow {
    std::u16string_view name;
    std::uint32_t attributes;
    std::uint32_t next_override{no_override};
    std::uint32_t length_override{no_override};
};

constexpr WireRow first{u"alpha.bin", 0x20U};
constexpr WireRow second{u"beta.bin", 0x20U};
constexpr WireRow third{u"first", 0x10U};
constexpr WireRow fourth{u"second", 0x10U};
constexpr WireRow dot{u".", 0x10U};
constexpr WireRow dotdot{u"..", 0x10U};
constexpr std::array expected{
    ExpectedMember{"alpha.bin", MemberKind::file},
    ExpectedMember{"beta.bin", MemberKind::file},
    ExpectedMember{"first", MemberKind::directory},
    ExpectedMember{"second", MemberKind::directory},
};
constexpr std::array ordinary{first, second, third, fourth};
constexpr std::array full{dot, first, third, dotdot, second, fourth};

constexpr std::size_t align8(std::size_t n) noexcept {
    return (n + 7U) & ~std::size_t{7U};
}

constexpr void put32(DirectoryBuffer& wire, std::size_t pos, std::uint32_t value) noexcept {
    for (std::size_t i = 0; i < 4; ++i) {
        wire.bytes[pos + i] = static_cast<std::uint8_t>(value >> (8U * i));
    }
}

template <std::size_t N>
constexpr DirectoryBuffer make_wire(const std::array<WireRow, N>& rows, std::uint8_t fill = 0) noexcept {
    DirectoryBuffer wire{};
    wire.bytes.fill(fill);
    std::size_t pos = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto row = rows[i];
        const auto count = static_cast<std::uint32_t>(row.name.size() * 2U);
        const auto next = i + 1 == rows.size() ? std::size_t{0} : align8(directory_name_offset + count);
        put32(wire, pos, row.next_override == no_override ? static_cast<std::uint32_t>(next) : row.next_override);
        put32(wire, pos + directory_attributes_offset, row.attributes);
        put32(wire, pos + directory_name_bytes_offset,
              row.length_override == no_override ? count : row.length_override);
        for (std::size_t k = 0; k < row.name.size(); ++k) {
            const auto code = static_cast<std::uint16_t>(row.name[k]);
            wire.bytes[pos + directory_name_offset + 2U * k] = static_cast<std::uint8_t>(code & 0xffU);
            wire.bytes[pos + directory_name_offset + 2U * k + 1] = static_cast<std::uint8_t>(code >> 8U);
        }
        pos += next;
    }
    return wire;
}

struct Counts {
    int passed{};
    int failed{};
    void check(bool result) {
        if (result) {
            ++passed;
        } else {
            ++failed;
        }
    }
};

template <std::size_t N> RosterEvidence pass_one(const std::array<WireRow, N>& rows, std::uint8_t fill = 0) {
    DirectoryRosterPass pass;
    if (!pass.begin(expected) || !pass.accept_success_buffer(make_wire(rows, fill)) || !pass.accept_known_no_more()) {
        return {};
    }
    return pass.evidence();
}

bool refused_wire(const DirectoryBuffer& wire, RosterReason reason) {
    DirectoryRosterPass pass;
    if (!pass.begin(expected) || pass.accept_success_buffer(wire) || pass.state() != RosterState::known_hold ||
        pass.reason() != reason || pass.evidence().is_complete()) {
        return false;
    }
    // Known HOLD is sticky, cannot be recovered by a correct next batch.
    return !pass.accept_success_buffer(make_wire(ordinary)) && !pass.accept_known_no_more() && pass.reason() == reason;
}

template <std::size_t N> bool refused_expected(const std::array<ExpectedMember, N>& roster) {
    DirectoryRosterPass pass;
    return !pass.begin(roster) && pass.state() == RosterState::known_hold &&
           pass.reason() == RosterReason::expected_shape && !pass.evidence().is_complete();
}

}  // namespace

int main() {
    Counts geometry;
    Counts roster;
    Counts lifecycle;

    const auto one = pass_one(ordinary);
    geometry.check(one.is_complete() && one.member_count() == 4 && one.call_count() == 1 && one.record_count() == 4);
    const auto with_dots = pass_one(full);
    geometry.check(with_dots.is_complete() && with_dots.record_count() == 6);

    DirectoryRosterPass split_six;
    bool six_ok = split_six.begin(expected);
    for (const auto row : full) {
        six_ok = six_ok && split_six.accept_success_buffer(make_wire(std::array{row}));
    }
    six_ok = six_ok && split_six.accept_known_no_more();
    const auto six = split_six.evidence();
    geometry.check(six_ok && six.call_count() == 6 && six.record_count() == 6 && same_closed_roster(with_dots, six));

    DirectoryRosterPass split_two;
    const bool two_ok =
        split_two.begin(expected) && split_two.accept_success_buffer(make_wire(std::array{fourth, first})) &&
        split_two.accept_success_buffer(make_wire(std::array{third, dot, second})) && split_two.accept_known_no_more();
    geometry.check(two_ok && split_two.evidence().call_count() == 2 && split_two.evidence().record_count() == 5);
    const auto trailing = pass_one(ordinary, 0xfeU);
    geometry.check(trailing.is_complete() && same_closed_roster(one, trailing));

    geometry.check(refused_wire(make_wire(std::array<WireRow, 0>{}), RosterReason::name_extent));
    geometry.check(refused_wire(
        make_wire(std::array{WireRow{first.name, first.attributes, no_override, 1U}, second, third, fourth}),
        RosterReason::name_extent));
    geometry.check(refused_wire(
        make_wire(std::array{WireRow{first.name, first.attributes, no_override, 0U}, second, third, fourth}),
        RosterReason::name_extent));
    geometry.check(refused_wire(
        make_wire(std::array{WireRow{first.name, first.attributes, no_override, 66U}, second, third, fourth}),
        RosterReason::name_extent));
    auto huge_name = make_wire(ordinary);
    put32(huge_name, directory_name_bytes_offset, 0xffffffffU);
    geometry.check(refused_wire(huge_name, RosterReason::name_extent));
    geometry.check(refused_wire(make_wire(std::array{WireRow{first.name, first.attributes, 8U}, second, third, fourth}),
                                RosterReason::next_extent));
    geometry.check(
        refused_wire(make_wire(std::array{WireRow{first.name, first.attributes, 129U}, second, third, fourth}),
                     RosterReason::next_extent));
    geometry.check(
        refused_wire(make_wire(std::array{WireRow{first.name, first.attributes, 16'384U}, second, third, fourth}),
                     RosterReason::next_extent));
    geometry.check(
        refused_wire(make_wire(std::array{WireRow{first.name, first.attributes, 104U}, second, third, fourth}),
                     RosterReason::next_extent));
    geometry.check(refused_wire(make_wire(std::array{first, second, third, fourth, WireRow{u"extra", 0x20U}}),
                                RosterReason::unknown_name));
    geometry.check(refused_wire(make_wire(std::array{first, second, third, fourth, first}), RosterReason::duplicate));
    DirectoryRosterPass cross;
    geometry.check(cross.begin(expected) && cross.accept_success_buffer(make_wire(std::array{first, second})) &&
                   !cross.accept_success_buffer(make_wire(std::array{first, third, fourth})) &&
                   cross.reason() == RosterReason::duplicate);
    geometry.check(refused_wire(make_wire(std::array{WireRow{u"Alpha.bin", 0x20U}, second, third, fourth}),
                                RosterReason::unknown_name));
    geometry.check(refused_wire(make_wire(std::array{WireRow{u"\u03b1lpha.bin", 0x20U}, second, third, fourth}),
                                RosterReason::name_encoding));
    constexpr std::array<char16_t, 9> embedded_nul{u'a', u'l', u'p', u'h', u'a', 0, u'b', u'i', u'n'};
    geometry.check(
        refused_wire(make_wire(std::array{WireRow{std::u16string_view{embedded_nul.data(), embedded_nul.size()}, 0x20U},
                                          second, third, fourth}),
                     RosterReason::name_encoding));
    geometry.check(refused_wire(make_wire(std::array{WireRow{first.name, 0x10U}, second, third, fourth}),
                                RosterReason::attributes));
    geometry.check(refused_wire(make_wire(std::array{WireRow{first.name, 0x420U}, second, third, fourth}),
                                RosterReason::attributes));
    geometry.check(refused_wire(make_wire(std::array{WireRow{dot.name, 0x410U}, first, second, third, fourth}),
                                RosterReason::attributes));
    geometry.check(
        refused_wire(make_wire(std::array{dot, dot, first, second, third, fourth}), RosterReason::duplicate));
    DirectoryRosterPass missing;
    geometry.check(missing.begin(expected) &&
                   missing.accept_success_buffer(make_wire(std::array{first, second, third})) &&
                   !missing.accept_known_no_more() && missing.reason() == RosterReason::missing_member);
    DirectoryRosterPass premature;
    geometry.check(premature.begin(expected) &&
                   premature.accept_success_buffer(
                       make_wire(std::array{WireRow{first.name, first.attributes, 0U}, second, third, fourth})) &&
                   !premature.accept_known_no_more() && premature.reason() == RosterReason::missing_member);
    geometry.check(
        refused_wire(make_wire(std::array{dot, first, third, dotdot, second, fourth, WireRow{u"extra", 0x20U}}),
                     RosterReason::record_cap));
    DirectoryRosterPass call_cap;
    bool call_ok = call_cap.begin(expected);
    for (const auto row : full) {
        call_ok = call_ok && call_cap.accept_success_buffer(make_wire(std::array{row}));
    }
    geometry.check(call_ok && !call_cap.accept_success_buffer(make_wire(std::array{first})) &&
                   call_cap.reason() == RosterReason::call_cap);
    DirectoryRosterPass separate_extra;
    geometry.check(separate_extra.begin(expected) && separate_extra.accept_success_buffer(make_wire(ordinary)) &&
                   !separate_extra.accept_success_buffer(make_wire(std::array{WireRow{u"extra", 0x20U}})) &&
                   separate_extra.reason() == RosterReason::unknown_name);

    const std::array<ExpectedMember, 0> no_members{};
    DirectoryRosterPass empty;
    roster.check(empty.begin(no_members) && empty.accept_known_no_more() && empty.evidence().is_complete() &&
                 empty.evidence().member_count() == 0);
    DirectoryRosterPass empty_dots;
    roster.check(empty_dots.begin(no_members) && empty_dots.accept_success_buffer(make_wire(std::array{dotdot, dot})) &&
                 empty_dots.accept_known_no_more() && empty_dots.evidence().record_count() == 2);
    roster.check(!same_closed_roster(empty.evidence(), empty_dots.evidence()));
    roster.check(!same_closed_roster(one, with_dots));
    roster.check(!same_closed_roster(one, RosterEvidence{}));

    roster.check(refused_expected(
        std::array{expected[0], expected[1], expected[2], expected[3], ExpectedMember{"extra", MemberKind::file}}));
    roster.check(refused_expected(std::array{ExpectedMember{"", MemberKind::file}}));
    roster.check(refused_expected(std::array{ExpectedMember{"abcdefghijklmnopqrstuvwxyzabcdefg", MemberKind::file}}));
    roster.check(refused_expected(std::array{ExpectedMember{".", MemberKind::directory}}));
    roster.check(refused_expected(std::array{ExpectedMember{"..", MemberKind::directory}}));
    roster.check(refused_expected(std::array{ExpectedMember{"end.", MemberKind::file}}));
    roster.check(refused_expected(std::array{ExpectedMember{"a/b", MemberKind::file}}));
    roster.check(refused_expected(std::array{ExpectedMember{"a\\b", MemberKind::file}}));
    roster.check(refused_expected(std::array{ExpectedMember{"x:y", MemberKind::file}}));
    roster.check(refused_expected(std::array{ExpectedMember{"a b", MemberKind::file}}));
    roster.check(refused_expected(std::array{ExpectedMember{"alpha", static_cast<MemberKind>(9)}}));
    roster.check(refused_expected(std::array{expected[0], expected[0]}));
    roster.check(refused_expected(std::array{expected[0], ExpectedMember{"Alpha.bin", MemberKind::file}}));
    DirectoryRosterPass different;
    roster.check(different.begin(std::array{ExpectedMember{"other", MemberKind::file}}) &&
                 different.accept_success_buffer(make_wire(std::array{WireRow{u"other", 0x20U}})) &&
                 different.accept_known_no_more() && !same_closed_roster(one, different.evidence()));

    DirectoryRosterPass before_begin;
    lifecycle.check(!before_begin.accept_success_buffer(make_wire(ordinary)) &&
                    before_begin.reason() == RosterReason::wrong_state);
    DirectoryRosterPass no_more_before_begin;
    lifecycle.check(!no_more_before_begin.accept_known_no_more() &&
                    no_more_before_begin.reason() == RosterReason::wrong_state);
    DirectoryRosterPass repeated_begin;
    lifecycle.check(repeated_begin.begin(expected) && !repeated_begin.begin(expected) &&
                    repeated_begin.reason() == RosterReason::wrong_state);
    DirectoryRosterPass after_complete;
    lifecycle.check(after_complete.begin(expected) && after_complete.accept_success_buffer(make_wire(ordinary)) &&
                    after_complete.accept_known_no_more() &&
                    !after_complete.accept_success_buffer(make_wire(ordinary)) &&
                    !after_complete.evidence().is_complete());
    DirectoryRosterPass unknown;
    lifecycle.check(unknown.begin(expected) && unknown.accept_success_buffer(make_wire(std::array{first, second})));
    unknown.retain_unknown();
    lifecycle.check(
        unknown.state() == RosterState::unknown_hold && unknown.reason() == RosterReason::native_unknown &&
        !unknown.evidence().is_complete() && !unknown.accept_success_buffer(make_wire(std::array{third, fourth})) &&
        !unknown.accept_known_no_more() && !unknown.begin(expected) && unknown.state() == RosterState::unknown_hold);
    DirectoryRosterPass unknown_after_refusal;
    lifecycle.check(unknown_after_refusal.begin(expected) &&
                    !unknown_after_refusal.accept_success_buffer(make_wire(std::array<WireRow, 0>{})));
    unknown_after_refusal.retain_unknown();
    lifecycle.check(unknown_after_refusal.state() == RosterState::unknown_hold &&
                    unknown_after_refusal.reason() == RosterReason::native_unknown);

    const auto total = geometry.passed + roster.passed + lifecycle.passed;
    if (geometry.failed != 0 || roster.failed != 0 || lifecycle.failed != 0 || geometry.passed != 29 ||
        roster.passed != 19 || lifecycle.passed != 8 || total != 56) {
        std::cerr << "FLITZ_P1_DIRECTORY_ROSTER_MODEL HOLD geometry=" << geometry.passed << " roster=" << roster.passed
                  << " lifecycle=" << lifecycle.passed
                  << " failed=" << geometry.failed + roster.failed + lifecycle.failed << '\n';
        return 1;
    }
    std::cout << "FLITZ_P1_DIRECTORY_ROSTER_MODEL PASS geometry=29 roster=19 lifecycle=8"
                 " controls=56 buffer=16384 record_cap=6 ordinary_cap=4 native=NO raw=NO"
                 " identity=UNASSESSED\n";
    return 0;
}
