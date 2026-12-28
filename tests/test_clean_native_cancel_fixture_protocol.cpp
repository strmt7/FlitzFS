// Original directed inert fixture contract tests. No native calls or file IO.
#include "clean_native_cancel_fixture_protocol.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace f = flitzfs::clean_product::native_cancel_fixture;
namespace m = flitzfs::clean_product::native_cancel_model;

namespace {
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("native cancellation fixture contract mismatch");
}

f::Expected fixture() {
    f::Expected e{};
    e.authentication = 0x1234U;
    e.volume = 0x1122334455667788ULL;
    for (std::size_t i = 0; i < e.root.size(); ++i) {
        e.root[i] = static_cast<unsigned char>(i + 1U);
        e.file[i] = static_cast<unsigned char>(i + 17U);
    }
    e.root_mark = {1U, 2U, 3U, 0x10U};
    e.file_mark = {4U, 5U, 6U, 0x20U};
    for (std::size_t i = 0; i < e.body_digest.size(); ++i) {
        const auto hi = f::nibble(f::expected_body_sha[i * 2U]);
        const auto lo = f::nibble(f::expected_body_sha[i * 2U + 1U]);
        require(hi >= 0 && lo >= 0);
        e.body_digest[i] = static_cast<unsigned char>(hi * 16 + lo);
    }
    return e;
}

void source_and_token() {
    std::vector<unsigned char> data(f::fixture_extent, 0U);
    require(f::generate(data));
    // Independent uint64 masked recurrence, not a call to the candidate.
    std::uint64_t reference = 0x712ac4f1ULL;
    for (const auto actual : data) {
        reference = (reference ^ (reference * 8192ULL)) & 0xffffffffULL;
        reference ^= reference / 131072ULL;
        reference = (reference ^ (reference * 32ULL)) & 0xffffffffULL;
        require(actual == static_cast<unsigned char>(reference % 256ULL));
    }
    require(!f::generate(std::span<unsigned char>(data).first(data.size() - 1U)));
    require(!f::generate(std::span<unsigned char>{}));
    require(f::phases.size() == 5U);
    constexpr std::array<std::uint32_t, 5> offsets{17U, 131073U, 0U, 8193U, 65536U};
    constexpr std::array<std::uint32_t, 5> counts{4097U, 1U, 1U, 4097U, 65536U};
    for (std::size_t i = 0; i < f::phases.size(); ++i) {
        const auto& p = f::phases[i];
        require(static_cast<std::size_t>(p.phase) == i && p.offset == offsets[i] && p.requested == counts[i] &&
                m::valid_plan(f::plan(p, 100U)));
        require(p.pre_cancel == (i == 2U) && p.late_cancel == (i == 3U || i == 4U) && p.pending_cancel == (i == 4U));
        require((p.expected_sha.size() == 64U) == (i != 2U));
    }
    const auto expected = fixture();
    const auto wire = f::encode(expected);
    require(wire.has_value());
    constexpr std::string_view exact =
        "FZCANCEL1|0000000000001234|1122334455667788|0102030405060708090a0b0c0d0e0f10|1112131415161718191a1b1c1d1e1f20|"
        "0000000000000001|0000000000000002|0000000000000003|00000010|0000000000000004|0000000000000005|"
        "0000000000000006|00000020|cfb904f350bdc887a3e91a0b5e5ab704cea70e4a0b4d0e25bb96e71a5ac37320";
    static_assert(exact.size() == f::token_extent);
    require(std::string_view(wire->data(), f::token_extent) == exact && wire->back() == '\0');
    require(f::decode(exact) == expected && f::valid(expected));

    unsigned refuses = 0U;
    auto reject = [&](std::string value) {
        require(!f::decode(value).has_value());
        ++refuses;
    };
    reject("");
    reject(std::string(exact.substr(0U, exact.size() - 1U)));
    reject(std::string(exact) + "|");
    auto change = [&](std::size_t offset, std::size_t n, std::string_view value) {
        std::string copy(exact);
        copy.replace(offset, n, value);
        reject(std::move(copy));
    };
    change(0U, 1U, "X");
    change(9U, 1U, ":");
    change(28U, 1U, "A");
    change(28U, 1U, "g");
    change(28U, 1U, std::string_view("\0", 1U));
    change(28U, 1U, " ");
    change(10U, 16U, std::string(16U, '0'));
    change(27U, 16U, std::string(16U, '0'));
    change(44U, 32U, std::string(32U, '0'));
    change(77U, 32U, std::string(32U, '0'));
    change(77U, 32U, exact.substr(44U, 32U));
    change(110U, 16U, std::string(16U, '0'));
    change(127U, 16U, "8000000000000000");
    change(161U, 8U, "00000020");
    change(221U, 8U, "00000010");
    change(161U, 8U, "00000410");
    change(221U, 8U, "00000820");
    change(221U, 8U, "00000220");
    change(230U, 1U, "0");
    require(refuses == 22U);

    unsigned encode_refused = 0U;
    auto reject_expected = [&](f::Expected value) {
        require(!f::valid(value) && !f::encode(value).has_value());
        ++encode_refused;
    };
    auto bad = expected;
    bad.authentication = 0U;
    reject_expected(bad);
    bad = expected;
    bad.volume = 0U;
    reject_expected(bad);
    bad = expected;
    bad.root.fill(0U);
    reject_expected(bad);
    bad = expected;
    bad.file = bad.root;
    reject_expected(bad);
    bad = expected;
    bad.root_mark.attributes = 0x20U;
    reject_expected(bad);
    bad = expected;
    bad.file_mark.attributes = 0x4020U;
    reject_expected(bad);
    bad = expected;
    bad.file_mark.change = 0U;
    reject_expected(bad);
    bad = expected;
    bad.file_mark.creation = 0x8000000000000000ULL;
    reject_expected(bad);
    bad = expected;
    bad.body_digest[0] = static_cast<unsigned char>(bad.body_digest[0] ^ 1U);
    reject_expected(bad);
    require(encode_refused == 9U);
}

void raw_status_matrix() {
    using Kind = f::SubmitKind;
    require(f::submit(true, 0U, m::Mode::body) == Kind::immediate);
    require(f::submit(true, f::err_pending, m::Mode::body) == Kind::unknown);
    require(f::submit(false, f::err_pending, m::Mode::body) == Kind::pending);
    require(f::submit(false, f::err_eof, m::Mode::eof_probe) == Kind::eof_terminal);
    require(f::submit(false, f::err_eof, m::Mode::body) == Kind::unknown);
    require(f::submit(false, f::err_aborted, m::Mode::body) == Kind::unknown);
    require(f::submit(false, 0U, m::Mode::eof_probe) == Kind::unknown);
    require(f::signal(0U) == m::Signal::signaled);
    require(f::signal(258U) == m::Signal::not_signaled);
    require(f::signal(0xffffffffU) == m::Signal::unknown);
    require(f::signal(0x80U) == m::Signal::unknown);
    require(f::cancel_result(true, 0U) == m::CancelReturn::accepted);
    require(f::cancel_result(false, f::err_not_found) == m::CancelReturn::not_found);
    require(f::cancel_result(false, 5U) == m::CancelReturn::other_error);
    require(f::cancel_result(true, f::err_not_found) == m::CancelReturn::other_error);
    using R = m::Result;
    using S = m::Signal;
    auto check = [](const m::ReadObservation& value, R result, std::uint32_t bytes, S signal) {
        require(value.result == result && value.transferred == bytes && value.signal == signal);
    };
    check(f::result(true, 0U, 4097U, m::Mode::body, S::signaled), R::body, 4097U, S::signaled);
    check(f::result(true, 0U, 4096U, m::Mode::body, S::signaled), R::body, 4096U, S::signaled);
    check(f::result(true, 0U, 0U, m::Mode::eof_probe, S::signaled), R::body, 0U, S::signaled);
    check(f::result(false, f::err_incomplete, 0xffffffffU, m::Mode::body, S::not_signaled), R::pending, 0U,
          S::not_signaled);
    check(f::result(false, f::err_incomplete, 55U, m::Mode::body, S::signaled), R::pending, 0U, S::signaled);
    check(f::result(false, f::err_aborted, 0xffffffffU, m::Mode::body, S::signaled), R::aborted, 0U, S::signaled);
    check(f::result(false, f::err_eof, 0xffffffffU, m::Mode::eof_probe, S::signaled), R::eof, 0U, S::signaled);
    check(f::result(false, f::err_eof, 1U, m::Mode::body, S::signaled), R::unknown, 0U, S::signaled);
    check(f::result(false, 5U, 9U, m::Mode::body, S::signaled), R::unknown, 0U, S::signaled);
    check(f::result(true, 0U, 4097U, m::Mode::body, S::unknown), R::unknown, 0U, S::unknown);
    check(f::result(true, f::err_incomplete, 9U, m::Mode::body, S::signaled), R::unknown, 0U, S::signaled);
}

constexpr m::Owners owned{1U, 2U, 3U, 4U, 5U};
constexpr m::Tag stage_owner = 6U;
void start(m::Machine& machine, const f::PhaseSpec& phase) {
    require(machine.prepare(f::plan(phase, 100U)) && machine.authorize_acquire(101U) &&
            machine.attach(owned, true, 102U) && machine.begin(103U));
}
void retire(m::Machine& machine, m::Tick begin) {
    for (unsigned i = 0U; i < 4U; ++i)
        require(machine.retire(owned, static_cast<m::Resource>(i), true, begin + i));
}
void composed_inert_phases() {
    using R = m::Result;
    using S = m::Signal;
    using T = m::Terminal;
    using State = m::State;
    for (const auto i : {0U, 1U, 3U, 4U}) {
        m::Machine machine;
        const auto& p = f::phases[i];
        start(machine, p);
        const auto observation = i == 1U ? m::ReadObservation{R::eof, 0U, S::not_observed}
                                         : f::result(true, 0U, p.requested, p.mode, S::not_observed);
        require(machine.submit_return(owned, 104U, observation));
        if (i != 4U)
            require(machine.stage(owned, stage_owner, i == 1U ? 0U : p.requested, true, 105U));
        if (p.late_cancel)
            require(machine.cancel(106U));
        retire(machine, 107U);
        const bool eligible = machine.finish(112U, p.late_cancel ? 0U : stage_owner, true, true);
        const auto receipt = machine.receipt();
        require(eligible == !p.late_cancel && receipt.publication_eligible == !p.late_cancel);
        require(receipt.cancel_calls == 0U && receipt.retire_known == m::all_retired);
        require(receipt.terminal == (i == 1U ? T::exact_eof : T::exact_body));
        require(receipt.stage_invalidated == (i == 3U));
    }
    {
        m::Machine machine;
        require(machine.prepare(f::plan(f::phases[2], 100U)));
        require(!machine.cancel(101U));
        const auto r = machine.receipt();
        require(r.state == State::refused && r.cancel_sticky && r.acquisitions == 0U && r.submissions == 0U &&
                r.cancel_calls == 0U && r.retire_attempts == 0U);
    }
    for (const auto cancel : {m::CancelReturn::accepted, m::CancelReturn::not_found, m::CancelReturn::other_error}) {
        for (const bool abort : {false, true}) {
            m::Machine machine;
            const auto& p = f::phases[4];
            start(machine, p);
            require(machine.submit_return(owned, 104U, {R::pending, 0U, S::not_observed}));
            require(machine.cancel(105U) && machine.issue_cancel(owned, 106U) &&
                    machine.cancel_return(owned, 107U, cancel));
            require(machine.poll(owned, 108U, f::result(false, f::err_incomplete, 91U, p.mode, S::not_signaled)));
            const auto terminal = abort ? f::result(false, f::err_aborted, 92U, p.mode, S::signaled)
                                        : f::result(true, 0U, p.requested, p.mode, S::signaled);
            require(machine.poll(owned, 109U, terminal));
            retire(machine, 110U);
            require(!machine.finish(115U, 0U, true, true));
            const auto r = machine.receipt();
            require(r.state == State::refused && r.cancel_calls == 1U && r.cancel_returns == 1U &&
                    r.cancel_result == cancel && r.retire_known == m::all_retired && r.late_terminal &&
                    r.terminal == (abort ? T::aborted : T::exact_body) && !r.publication_eligible);
        }
    }
    {
        m::Machine machine;
        const auto& p = f::phases[4];
        start(machine, p);
        require(machine.submit_return(owned, 104U, {R::pending, 0U, S::not_observed}));
        require(machine.cancel(105U) && machine.issue_cancel(owned, 106U) &&
                machine.cancel_return(owned, 107U, m::CancelReturn::not_found));
        // A terminal result with no exact event corroboration remains unknown.
        require(!machine.poll(owned, 108U, f::result(true, 0U, p.requested, p.mode, S::not_signaled)));
        require(machine.receipt().state == State::unknown && machine.receipt().retire_attempts == 0U);
    }
}
}  // namespace

int main() {
    source_and_token();
    raw_status_matrix();
    composed_inert_phases();
    std::cout << "FLITZ_NATIVE_CANCEL_FIXTURE_PROTOCOL_PURE state=PASS body=131073 phases=5 token=294 "
                 "parse_refused=22 encode_refused=9 raw_classes=26 composed=12 process=NO native=NO publication=NO\n";
}
