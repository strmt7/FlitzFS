// Original portable directed cancellation/owner state tests.
// No Win32 APIs, process calls, files, buffers or real handle ownership.
#include "clean_native_cancel_model.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <source_location>
#include <type_traits>

namespace m = flitzfs::clean_product::native_cancel_model;
namespace {
constexpr m::Owners own{11, 12, 13, 14, 15};
constexpr m::Owners foreign{21, 22, 23, 24, 25};
constexpr m::Tag result_tag = 31;
constexpr m::Plan body{m::Mode::body, 65536, 0, 65536, 1000, 100, 50};
constexpr m::Plan empty_eof{m::Mode::eof_probe, 0, 0, 1, 1000, 100, 50};
constexpr auto at_end = m::Plan{m::Mode::eof_probe, 123, 123, 1, 1000, 100, 50};
constexpr m::ReadObservation submit_pending{m::Result::pending, 0, m::Signal::not_observed};
constexpr m::ReadObservation poll_pending{m::Result::pending, 0, m::Signal::not_signaled};
constexpr m::ReadObservation incomplete{m::Result::pending, 0, m::Signal::signaled};
constexpr m::ReadObservation immediate_body{m::Result::body, 65536, m::Signal::not_observed};
constexpr m::ReadObservation completed_body{m::Result::body, 65536, m::Signal::signaled};
constexpr m::ReadObservation immediate_eof{m::Result::eof, 0, m::Signal::not_observed};
constexpr m::ReadObservation completed_eof{m::Result::eof, 0, m::Signal::signaled};
constexpr m::ReadObservation completed_abort{m::Result::aborted, 0, m::Signal::signaled};
constexpr m::ReadObservation completed_error{m::Result::error, 0, m::Signal::signaled};

struct Failure {
    std::uint_least32_t line{};
    unsigned case_id{};
};
unsigned case_id = 0;
void check(bool good, std::source_location loc = std::source_location::current()) {
    if (!good)
        throw Failure{loc.line(), case_id};
}
struct Counts {
    unsigned positive{}, plan_refused{}, early{}, known_hold{}, unknown{}, retire_fault{};
};
void next() {
    ++case_id;
}

void ready(m::Machine& x, const m::Plan& p = body) {
    check(x.prepare(p));
    check(x.receipt().state == m::State::ready && x.receipt().acquisitions == 0U && x.receipt().submissions == 0U &&
          !x.receipt().acquired);
}
void acquire(m::Machine& x, const m::Plan& p = body) {
    ready(x, p);
    check(x.authorize_acquire(p.start + 1U));
    check(x.receipt().state == m::State::acquiring && x.receipt().acquisitions == 1U);
    check(x.attach(own, true, p.start + 2U));
    check(x.receipt().state == m::State::owned && x.receipt().acquired);
}
void begin(m::Machine& x, const m::Plan& p = body) {
    acquire(x, p);
    check(x.begin(p.start + 3U));
    check(x.receipt().state == m::State::submitting && x.receipt().submissions == 1U);
}
void hold_pending(m::Machine& x, const m::Plan& p = body) {
    begin(x, p);
    check(x.submit_return(own, p.start + 4U, submit_pending));
    check(x.receipt().state == m::State::pending && x.receipt().terminal == m::Terminal::none);
}
void close_all(m::Machine& x, m::Tick tick, std::uint8_t known = m::all_retired) {
    check(x.receipt().state == m::State::terminal);
    for (unsigned i = 0; i < 4U; ++i) {
        const auto which = static_cast<m::Resource>(i);
        check(x.retire(own, which, (known & (1U << i)) != 0U, tick + i));
        check(x.receipt().retire_attempts == i + 1U);
    }
    check(x.receipt().state == m::State::retired && x.receipt().retire_known == known);
}
void positive(m::Machine& x, Counts& c, std::uint32_t bytes, m::Tick t, m::Terminal terminal, unsigned observed_polls) {
    check(x.receipt().terminal == terminal && x.receipt().polls == observed_polls);
    check(x.stage(own, result_tag, bytes, true, t));
    close_all(x, t + 1U);
    check(x.finish(t + 5U, result_tag, true, true));
    const auto r = x.receipt();
    check(r.state == m::State::complete && r.reason == m::Reason::none && r.unknown_cause == m::Reason::none &&
          r.acquisitions == 1U && r.submissions == 1U && r.cancel_calls == 0U && r.cancel_returns == 0U &&
          r.cancel_result == m::CancelReturn::none && r.retire_attempts == 4U && r.retire_known == m::all_retired &&
          r.acquired && r.staged && r.publication_eligible && !r.cancel_sticky && !r.deadline_sticky &&
          !r.late_terminal && !r.stage_invalidated);
    // Post-final calls cannot turn a previously published finite receipt into
    // a second owner/action or retroactively cancel already-admitted data.
    check(!x.cancel(t + 6U) && !x.advance(t + 7U) && !x.retire(own, m::Resource::event, true, t + 8U) &&
          x.receipt() == r);
    ++c.positive;
}
void known_hold(m::Machine& x, Counts& c, m::Tick t, m::Reason why, m::Terminal terminal, unsigned submitted,
                m::Tag final_token = 0U, bool final_repeat = true, bool external = true) {
    check(x.receipt().terminal == terminal);
    close_all(x, t);
    check(!x.finish(t + 4U, final_token, final_repeat, external));
    const auto r = x.receipt();
    check(r.state == m::State::refused && r.reason == why && r.unknown_cause == m::Reason::none &&
          r.acquisitions == 1U && r.submissions == submitted && r.retire_attempts == 4U &&
          r.retire_known == m::all_retired && !r.staged && !r.publication_eligible);
    check(!x.cancel(t + 5U) && !x.begin(t + 6U) && x.receipt() == r);
    ++c.known_hold;
}
void unknown(m::Machine& x, Counts& c, m::Reason why, m::Tick t, unsigned retire_attempts = 0U) {
    const auto r = x.receipt();
    check(r.state == m::State::unknown && r.unknown_cause == why && !r.publication_eligible && !r.staged &&
          r.retire_attempts == retire_attempts);
    // No operation, cancellation retry, known-cleanup guess or successor.
    check(!x.advance(t) && !x.cancel(t) && !x.begin(t) && !x.poll(own, t, completed_body) &&
          !x.retire(own, m::Resource::event, true, t) && !x.finish(t, 0U, true, true) && x.receipt() == r);
    ++c.unknown;
}

void plans(Counts& c) {
    constexpr auto top = (std::numeric_limits<m::Tick>::max)();
    constexpr std::array<m::Plan, 13> bad{{
        {static_cast<m::Mode>(2), 1, 0, 1, 1000, 100, 50},
        {m::Mode::body, 1, 0, 0, 1000, 100, 50},
        {m::Mode::body, 65537, 0, 65537, 1000, 100, 50},
        {m::Mode::body, 10, 11, 1, 1000, 100, 50},
        {m::Mode::body, 10, 9, 2, 1000, 100, 50},
        {m::Mode::body, 1048577, 0, 1, 1000, 100, 50},
        {m::Mode::eof_probe, 10, 9, 1, 1000, 100, 50},
        {m::Mode::eof_probe, 10, 10, 0, 1000, 100, 50},
        {m::Mode::eof_probe, 10, 10, 2, 1000, 100, 50},
        {m::Mode::body, 1, 0, 1, 1000, 0, 50},
        {m::Mode::body, 1, 0, 1, 1000, 180001, 50},
        {m::Mode::body, 1, 0, 1, 1000, 100, 5001},
        {m::Mode::body, 1, 0, 1, top - 49U, 1, 50},
    }};
    for (const auto& p : bad) {
        next();
        m::Machine x;
        check(!m::valid_plan(p) && !x.prepare(p));
        const auto r = x.receipt();
        check(r.state == m::State::refused && r.reason == m::Reason::plan && !r.acquired && r.acquisitions == 0U &&
              r.submissions == 0U && r.retire_attempts == 0U && !r.publication_eligible);
        check(!x.authorize_acquire(1001) && x.receipt() == r);
        ++c.plan_refused;
    }
    // Zero grace is not an implicit unbounded/uncancelable route.
    next();
    m::Machine x;
    const m::Plan no_grace{m::Mode::body, 1, 0, 1, 1000, 100, 0};
    check(!x.prepare(no_grace) && x.receipt().reason == m::Reason::plan && x.receipt().state == m::State::refused);
    ++c.plan_refused;
    check(m::valid_plan({m::Mode::body, m::max_fixture_extent, m::max_fixture_extent - m::max_request, m::max_request,
                         top - m::max_window - m::max_grace, m::max_window, m::max_grace}));
}

void good_paths(Counts& c) {
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body));
        positive(x, c, 65536, 1005, m::Terminal::exact_body, 0);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.poll(own, 1005, poll_pending) && x.poll(own, 1006, incomplete));
        check(x.receipt().state == m::State::pending && x.receipt().terminal == m::Terminal::none);
        check(x.poll(own, 1007, completed_body));
        positive(x, c, 65536, 1008, m::Terminal::exact_body, 3);
    }
    {
        next();
        m::Machine x;
        begin(x, empty_eof);
        check(x.submit_return(own, 1004, immediate_eof));
        positive(x, c, 0, 1005, m::Terminal::exact_eof, 0);
    }
    {
        next();
        m::Machine x;
        hold_pending(x, at_end);
        check(x.poll(own, 1005, completed_eof));
        positive(x, c, 0, 1006, m::Terminal::exact_eof, 1);
    }
    {
        next();
        m::Machine x;
        const m::Plan p{
            m::Mode::body, m::max_fixture_extent, m::max_fixture_extent - m::max_request, m::max_request, 1000,
            m::max_window, m::max_grace};
        begin(x, p);
        check(x.submit_return(own, 1004, immediate_body));
        positive(x, c, m::max_request, 1005, m::Terminal::exact_body, 0);
    }
}

void early_paths(Counts& c) {
    {
        next();
        m::Machine x;
        ready(x);
        check(!x.cancel(1001));
        const auto r = x.receipt();
        check(r.state == m::State::refused && r.reason == m::Reason::user_cancel && r.cancel_sticky &&
              r.acquisitions == 0U && r.submissions == 0U && !r.acquired);
        check(!x.authorize_acquire(1002) && x.receipt() == r);
        ++c.early;
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(!x.authorize_acquire(1100));
        const auto r = x.receipt();
        check(r.state == m::State::refused && r.reason == m::Reason::deadline && r.deadline_sticky &&
              r.acquisitions == 0U && r.submissions == 0U && !r.acquired);
        ++c.early;
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(!x.advance(1100));
        check(x.receipt().state == m::State::refused && x.receipt().reason == m::Reason::deadline &&
              x.receipt().acquisitions == 0U);
        ++c.early;
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(!x.authorize_acquire(999));
        check(x.receipt().state == m::State::refused && x.receipt().reason == m::Reason::time &&
              x.receipt().unknown_cause == m::Reason::none);
        ++c.early;
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(!x.prepare(body));
        check(x.receipt().state == m::State::refused && x.receipt().reason == m::Reason::state &&
              x.receipt().acquisitions == 0U && !x.receipt().acquired);
        ++c.early;
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(x.authorize_acquire(1001));
        check(x.cancel(1002));
        check(!x.attach(own, true, 1003));
        known_hold(x, c, 1004, m::Reason::user_cancel, m::Terminal::no_request, 0);
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(x.authorize_acquire(1001));
        check(x.advance(1100));
        check(!x.attach(own, true, 1101));
        known_hold(x, c, 1102, m::Reason::deadline, m::Terminal::no_request, 0);
    }
    {
        next();
        m::Machine x;
        acquire(x);
        check(!x.cancel(1003));
        known_hold(x, c, 1004, m::Reason::user_cancel, m::Terminal::no_request, 0);
    }
    {
        next();
        m::Machine x;
        acquire(x);
        check(!x.begin(1100));
        known_hold(x, c, 1101, m::Reason::deadline, m::Terminal::no_request, 0);
    }
    {
        next();
        m::Machine x;
        acquire(x);
        check(!x.advance(1100));
        known_hold(x, c, 1101, m::Reason::deadline, m::Terminal::no_request, 0);
    }
}

void terminal_faults(Counts& c) {
    struct Row {
        m::ReadObservation o;
        m::Reason reason;
        m::Terminal terminal;
    };
    constexpr std::array<Row, 7> bad{{
        {{m::Result::body, 65535, m::Signal::not_observed}, m::Reason::read_shape, m::Terminal::bad_shape},
        {{m::Result::body, 65537, m::Signal::not_observed}, m::Reason::read_shape, m::Terminal::bad_shape},
        {{m::Result::body, 0, m::Signal::not_observed}, m::Reason::read_shape, m::Terminal::bad_shape},
        {immediate_eof, m::Reason::read_shape, m::Terminal::bad_shape},
        {{m::Result::error, 0, m::Signal::not_observed}, m::Reason::io_error, m::Terminal::error},
        {{m::Result::aborted, 0, m::Signal::not_observed}, m::Reason::aborted, m::Terminal::aborted},
        {{m::Result::error, 1, m::Signal::not_observed}, m::Reason::read_shape, m::Terminal::bad_shape},
    }};
    for (const auto& row : bad) {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, row.o));
        check(!x.stage(own, result_tag, 65536, true, 1005));
        known_hold(x, c, 1006, row.reason, row.terminal, 1);
    }
    {
        next();
        m::Machine x;
        begin(x, at_end);
        check(x.submit_return(own, 1004, {m::Result::body, 0, m::Signal::not_observed}));
        known_hold(x, c, 1005, m::Reason::read_shape, m::Terminal::bad_shape, 1);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.poll(own, 1005, completed_error));
        known_hold(x, c, 1006, m::Reason::io_error, m::Terminal::error, 1);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.poll(own, 1005, incomplete) && x.poll(own, 1006, completed_abort));
        known_hold(x, c, 1007, m::Reason::aborted, m::Terminal::aborted, 1);
    }
}

void cancellation(Counts& c) {
    struct Row {
        m::CancelReturn returned;
        m::ReadObservation terminal;
        m::Terminal typed;
    };
    constexpr std::array<Row, 5> rows{{
        {m::CancelReturn::accepted, completed_abort, m::Terminal::aborted},
        {m::CancelReturn::accepted, completed_body, m::Terminal::exact_body},
        {m::CancelReturn::not_found, completed_body, m::Terminal::exact_body},
        {m::CancelReturn::not_found, completed_abort, m::Terminal::aborted},
        {m::CancelReturn::other_error, completed_error, m::Terminal::error},
    }};
    for (const auto& row : rows) {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005));
        check(!x.cancel(1006) && x.receipt().cancel_sticky && x.receipt().state == m::State::pending);
        check(x.issue_cancel(own, 1007));
        check(x.cancel_return(own, 1008, row.returned));
        check(x.receipt().cancel_calls == 1U && x.receipt().cancel_returns == 1U &&
              x.receipt().cancel_result == row.returned && x.receipt().terminal == m::Terminal::none);
        check(x.poll(own, 1009, incomplete));
        check(x.receipt().terminal == m::Terminal::none && x.receipt().retire_attempts == 0U);
        check(x.poll(own, 1010, row.terminal));
        check(x.receipt().late_terminal && !x.stage(own, result_tag, 65536, true, 1011));
        known_hold(x, c, 1012, m::Reason::user_cancel, row.typed, 1);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.advance(1100));
        check(x.issue_cancel(own, 1101) && x.cancel_return(own, 1102, m::CancelReturn::accepted));
        check(x.poll(own, 1103, completed_abort) && x.receipt().late_terminal);
        known_hold(x, c, 1104, m::Reason::deadline, m::Terminal::aborted, 1);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.advance(1100));
        check(x.poll(own, 1101, completed_body) && x.receipt().late_terminal && x.receipt().cancel_calls == 0U);
        known_hold(x, c, 1102, m::Reason::deadline, m::Terminal::exact_body, 1);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.cancel(1004));
        check(x.submit_return(own, 1005, immediate_body) && x.receipt().late_terminal &&
              x.receipt().cancel_calls == 0U);
        known_hold(x, c, 1006, m::Reason::user_cancel, m::Terminal::exact_body, 1);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body) && x.cancel(1005));
        check(!x.receipt().late_terminal && !x.stage(own, result_tag, 65536, true, 1006));
        known_hold(x, c, 1007, m::Reason::user_cancel, m::Terminal::exact_body, 1);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body) && x.stage(own, result_tag, 65536, true, 1005));
        check(x.cancel(1006) && x.receipt().stage_invalidated && !x.receipt().staged);
        known_hold(x, c, 1007, m::Reason::user_cancel, m::Terminal::exact_body, 1);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body) && x.stage(own, result_tag, 65536, true, 1005));
        close_all(x, 1006);
        check(x.cancel(1010));
        check(!x.finish(1011, 0U, true, true));
        const auto r = x.receipt();
        check(r.state == m::State::refused && r.reason == m::Reason::user_cancel && r.retire_known == m::all_retired &&
              r.stage_invalidated && !r.publication_eligible);
        ++c.known_hold;
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body) && x.stage(own, result_tag, 65536, true, 1005));
        known_hold(x, c, 1100, m::Reason::deadline, m::Terminal::exact_body, 1);
    }
}

void final_faults(Counts& c) {
    for (unsigned variant = 0; variant < 5U; ++variant) {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body));
        const auto tag = variant == 0U ? 0U : variant == 1U ? own.buffer : result_tag;
        const auto extent = variant == 2U ? 65535U : 65536U;
        const bool same = variant != 3U;
        if (variant == 4U) {
            check(x.stage(own, result_tag, 65536, true, 1005));
            check(!x.stage(own, result_tag, 65536, true, 1006) && x.receipt().stage_invalidated);
        } else
            check(!x.stage(own, tag, extent, same, 1005));
        known_hold(x, c, 1007, m::Reason::stage, m::Terminal::exact_body, 1);
    }
    for (unsigned variant = 0; variant < 3U; ++variant) {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body) && x.stage(own, result_tag, 65536, true, 1005));
        known_hold(x, c, 1006, m::Reason::final_repeat, m::Terminal::exact_body, 1,
                   variant == 2U ? result_tag + 1U : result_tag, variant != 0U, variant != 1U);
        check(x.receipt().stage_invalidated);
    }
    for (unsigned i = 0; i < 4U; ++i) {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body) && x.stage(own, result_tag, 65536, true, 1005));
        const auto mask = static_cast<std::uint8_t>(m::all_retired ^ (1U << i));
        close_all(x, 1006, mask);
        check(!x.finish(1010, 0U, true, true));
        const auto r = x.receipt();
        check(r.state == m::State::unknown && r.reason == m::Reason::retirement &&
              r.unknown_cause == m::Reason::retirement && r.retire_attempts == 4U && r.retire_known == mask &&
              r.stage_invalidated && !r.publication_eligible);
        check(!x.retire(own, static_cast<m::Resource>(i), true, 1011) && x.receipt() == r);
        ++c.retire_fault;
    }
}

void owner_faults(Counts& c) {
    constexpr std::array<m::Owners, 3> bad{{{0, 12, 13, 14, 15}, {11, 11, 13, 14, 15}, {11, 12, 13, 14, 0}}};
    for (const auto& o : bad) {
        next();
        m::Machine x;
        ready(x);
        check(x.authorize_acquire(1001));
        check(!x.attach(o, true, 1002));
        unknown(x, c, m::Reason::identity, 1003);
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(x.authorize_acquire(1001));
        check(!x.attach(own, false, 1002));
        unknown(x, c, m::Reason::identity, 1003);
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(!x.attach(own, true, 1001));
        unknown(x, c, m::Reason::state, 1002);
    }
    {
        next();
        m::Machine x;
        ready(x);
        check(x.authorize_acquire(1001));
        check(!x.authorize_acquire(1002) && x.receipt().acquisitions == 1U);
        unknown(x, c, m::Reason::state, 1003);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(!x.begin(1004) && x.receipt().submissions == 1U);
        unknown(x, c, m::Reason::state, 1005);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(!x.submit_return(foreign, 1004, immediate_body));
        unknown(x, c, m::Reason::identity, 1005);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(!x.poll(foreign, 1005, completed_body));
        unknown(x, c, m::Reason::identity, 1006);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005));
        check(!x.issue_cancel(foreign, 1006));
        unknown(x, c, m::Reason::identity, 1007);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005) && x.issue_cancel(own, 1006));
        check(!x.cancel_return(foreign, 1007, m::CancelReturn::accepted));
        unknown(x, c, m::Reason::identity, 1008);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body));
        check(!x.stage(foreign, result_tag, 65536, true, 1005));
        unknown(x, c, m::Reason::identity, 1006);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body));
        check(!x.retire(foreign, m::Resource::event, true, 1005));
        unknown(x, c, m::Reason::identity, 1006);
    }
}

void time_faults(Counts& c) {
    {
        next();
        m::Machine x;
        ready(x);
        check(x.authorize_acquire(1001));
        check(!x.advance(1150));
        unknown(x, c, m::Reason::grace, 1151);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(!x.advance(1150));
        unknown(x, c, m::Reason::grace, 1151);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(!x.advance(1150));
        unknown(x, c, m::Reason::grace, 1151);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005) && x.issue_cancel(own, 1006));
        check(!x.advance(1055));
        unknown(x, c, m::Reason::grace, 1056);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005));
        check(!x.poll(own, 1055, completed_body));
        unknown(x, c, m::Reason::grace, 1056);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.cancel(1004));
        check(!x.submit_return(own, 1054, immediate_body));
        unknown(x, c, m::Reason::grace, 1055);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005) && x.issue_cancel(own, 1006));
        check(!x.cancel_return(own, 1055, m::CancelReturn::accepted));
        unknown(x, c, m::Reason::grace, 1056);
    }
    {
        next();
        m::Machine x;
        acquire(x);
        check(!x.begin(1001));
        unknown(x, c, m::Reason::time, 1003);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(!x.advance((std::numeric_limits<m::Tick>::max)()));
        unknown(x, c, m::Reason::time, 1005);
    }
}

void observation_faults(Counts& c) {
    constexpr std::array<m::ReadObservation, 4> bad_submit{{
        {m::Result::pending, 1, m::Signal::not_observed},
        {m::Result::body, 65536, m::Signal::signaled},
        {m::Result::unknown, 0, m::Signal::not_observed},
        {static_cast<m::Result>(6), 0, m::Signal::not_observed},
    }};
    for (const auto& o : bad_submit) {
        next();
        m::Machine x;
        begin(x);
        check(!x.submit_return(own, 1004, o));
        unknown(x, c, m::Reason::bad_observation, 1005);
    }
    constexpr std::array<m::ReadObservation, 6> bad_poll{{
        {m::Result::pending, 1, m::Signal::not_signaled},
        {m::Result::pending, 0, m::Signal::unknown},
        {m::Result::pending, 0, m::Signal::not_observed},
        {m::Result::body, 65536, m::Signal::not_signaled},
        {m::Result::unknown, 0, m::Signal::signaled},
        {static_cast<m::Result>(6), 0, m::Signal::signaled},
    }};
    for (const auto& o : bad_poll) {
        next();
        m::Machine x;
        hold_pending(x);
        check(!x.poll(own, 1005, o));
        unknown(x, c, m::Reason::bad_observation, 1006);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        for (unsigned i = 0; i < 32U; ++i)
            check(x.poll(own, 1005U + i, incomplete));
        check(x.receipt().polls == 32U && !x.poll(own, 1037, incomplete));
        unknown(x, c, m::Reason::bad_observation, 1038);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(!x.issue_cancel(own, 1005));
        unknown(x, c, m::Reason::cancel_unrequested, 1006);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005) && x.issue_cancel(own, 1006) && x.cancel_return(own, 1007, m::CancelReturn::not_found));
        check(!x.issue_cancel(own, 1008) && x.receipt().cancel_calls == 1U);
        unknown(x, c, m::Reason::cancel_duplicate, 1009);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005) && x.issue_cancel(own, 1006));
        check(!x.cancel_return(own, 1007, m::CancelReturn::none));
        unknown(x, c, m::Reason::bad_observation, 1008);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(x.cancel(1005) && x.issue_cancel(own, 1006));
        check(!x.poll(own, 1007, completed_body));
        unknown(x, c, m::Reason::state, 1008);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(!x.retire(own, m::Resource::event, true, 1005));
        unknown(x, c, m::Reason::state, 1006);
    }
    {
        next();
        m::Machine x;
        hold_pending(x);
        check(!x.stage(own, result_tag, 65536, true, 1005));
        unknown(x, c, m::Reason::state, 1006);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body));
        check(!x.retire(own, m::Resource::buffer, true, 1005));
        unknown(x, c, m::Reason::retirement, 1006);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body));
        check(x.retire(own, m::Resource::event, true, 1005) && !x.retire(own, m::Resource::event, true, 1006));
        unknown(x, c, m::Reason::retirement, 1007, 1);
    }
    {
        next();
        m::Machine x;
        begin(x);
        check(x.submit_return(own, 1004, immediate_body));
        check(!x.finish(1005, 0U, true, true));
        unknown(x, c, m::Reason::state, 1006);
    }
}

static_assert(!std::is_copy_constructible_v<m::Machine>);
static_assert(!std::is_move_constructible_v<m::Machine>);
static_assert(m::valid_plan(body) && m::valid_plan(at_end) && m::valid_plan(empty_eof));
static_assert(m::valid_owners(own) && !m::valid_owners({1, 1, 2, 3, 4}));
}  // namespace

int main() {
    try {
        Counts c{};
        plans(c);
        good_paths(c);
        early_paths(c);
        terminal_faults(c);
        cancellation(c);
        final_faults(c);
        owner_faults(c);
        time_faults(c);
        observation_faults(c);
        check(c.positive == 5U && c.plan_refused == 14U && c.early == 5U && c.known_hold == 35U && c.unknown == 42U &&
              c.retire_fault == 4U && case_id == 105U);
        std::printf("FLITZ_NATIVE_CANCEL_MODEL_R1 PASS positive=%u plan_refused=%u early=%u "
                    "known_hold=%u unknown=%u retire_fault=%u cases=%u "
                    "max_request=%u extent_cap=%u poll_cap=32 native=NO authority=UNASSESSED "
                    "buffer_release_observed=NO product=NO\n",
                    c.positive, c.plan_refused, c.early, c.known_hold, c.unknown, c.retire_fault, case_id,
                    m::max_request, m::max_fixture_extent);
        return 0;
    } catch (const Failure& fault) {
        std::fprintf(stderr, "FLITZ_NATIVE_CANCEL_MODEL_R1 HOLD case=%u line=%lu\n", fault.case_id,
                     static_cast<unsigned long>(fault.line));
        return 78;
    } catch (...) {
        std::fputs("FLITZ_NATIVE_CANCEL_MODEL_R1 HOLD unexpected\n", stderr);
        return 78;
    }
}
