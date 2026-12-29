#include "p1_ready_go_capture_lifecycle.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <stdexcept>

namespace c = flitzfs::p1_capture;
constexpr c::Binding binding{40U, 41U};
constexpr std::array<c::Held, 2> held{{{42U, 43U, 44U, 45U}, {46U, 47U, 48U, 49U}}};
constexpr auto out = c::Lane::out, err = c::Lane::err;
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("capture lifecycle fixture");
}
c::Controller started() {
    c::Controller model;
    require(model.start(binding, held));
    return model;
}
c::Request issue(c::Controller& model, c::Lane lane) {
    const auto request = model.reserve(lane, held[c::index(lane)], true);
    require(request.has_value() && request->requested == c::requested_for(lane, model.observe(lane).bytes));
    return *request;
}
void data(c::Controller& m, c::Lane lane, std::size_t n, bool pending = false) {
    const auto r = issue(m, lane);
    if (pending)
        require(m.result(r, c::Read::pending, 0U));
    require(m.result(r, c::Read::data, n) && m.copy_allowed(r, n) && m.consume(r, n, true));
}
void eof(c::Controller& m, c::Lane lane) {
    const auto r = issue(m, lane);
    require(m.result(r, c::Read::broken_pipe, 0U));
}
void retire(c::Controller& m, c::Lane lane) {
    const auto h = held[c::index(lane)];
    require(m.begin_event_close(lane, h) && m.finish_event_close(lane, h, true) &&
            m.begin_pipe_close(lane, h) && m.finish_pipe_close(lane, h, true) &&
            m.storage_ready(lane, h) && m.retire_storage(lane, h, true));
}
void both(c::Controller& m, bool good) {
    retire(m, err);
    retire(m, out);
    const auto r = m.receipt();
    require(r.all_retired && r.capture_known == good && !r.stream_digest_assessed &&
            !r.native && !r.go &&
            r.verdict == (good ? c::Verdict::capture_known : c::Verdict::hold_known));
}
int main() {
    std::size_t normal = 0U, holds = 0U, sticky = 0U, refused = 0U, maximum = 0U;
    {
        auto m = started();
        const auto a = issue(m, out);
        require(!m.reserve(err, held[1U], true));
        ++refused;
        require(m.result(a, c::Read::pending, 0U));
        const auto b = issue(m, err);
        require(m.result(b, c::Read::pending, 0U));
        require(m.result(b, c::Read::incomplete, 0U));
        require(m.result(a, c::Read::data, 103U) && m.consume(a, 103U, true));
        require(m.child_outcome(binding, c::Child::natural_terminal));
        require(!m.receipt().capture_known && !m.begin_event_close(err, held[1U]));
        require(m.result(b, c::Read::data, 63U) && m.consume(b, 63U, true));
        eof(m, out);
        require(!m.begin_event_close(out, held[0U]));
        ++refused;
        eof(m, err);
        require(!m.begin_event_close(out, held[0U]));
        ++refused;
        both(m, true);
        require(m.receipt().bytes == std::array<std::size_t, 2>{{103U, 63U}});
        ++normal;
    }
    {
        auto m = started();
        eof(m, out); eof(m, err);
        require(!m.begin_event_close(out, held[0U]));
        require(m.child_outcome(binding, c::Child::natural_terminal));
        both(m, true);
        ++normal;
    }
    for (bool bytewise : {false, true}) {
        auto m = started();
        for (const auto lane : {out, err}) {
            const auto cap = c::caps[c::index(lane)];
            for (std::size_t n = 0U; n < cap;) {
                const auto count = bytewise ? 1U : c::chunk;
                data(m, lane, count, bytewise && n % 2U == 0U);
                n += count;
            }
            const auto last = issue(m, lane);
            require(last.requested == 1U && m.result(last, c::Read::broken_pipe, 0U));
            require(m.observe(lane).bytes == cap);
            if (bytewise)
                require(m.observe(lane).operation == cap + 1U);
        }
        require(m.child_outcome(binding, c::Child::natural_terminal));
        both(m, true);
        require(m.receipt().bytes == c::caps);
        if (bytewise) {
            maximum = m.receipt().operations[0] + m.receipt().operations[1];
            require(maximum == 770U);
        }
        ++normal;
    }
    // Completion/cancel races: the call result never retires the request.
    for (const auto cancel : {c::Cancel::requested, c::Cancel::not_found}) {
        for (const auto completion : {c::Read::aborted, c::Read::broken_pipe, c::Read::data}) {
            auto m = started();
            const auto a = issue(m, out);
            require(m.result(a, c::Read::pending, 0U));
            m.halt_known();
            require(!m.reserve(err, held[1U], true) && m.begin_cancel(a) && m.cancel_result(a, cancel));
            require(!m.begin_event_close(out, held[0U]) && m.observe(out).state == c::State::cancel_wait);
            require(m.result(a, c::Read::incomplete, 0U));
            require(m.result(a, completion, completion == c::Read::data ? 1U : 0U));
            if (completion == c::Read::data)
                require(m.consume(a, 1U, true));
            require(m.child_outcome(binding, c::Child::natural_terminal));
            require(m.stop_idle(err));
            both(m, false);
            ++holds;
        }
    }
    {
        auto m = started();
        for (std::size_t n = 0U; n < c::caps[0]; n += c::chunk)
            data(m, out, c::chunk);
        const auto excess = issue(m, out);
        require(excess.requested == 1U && m.result(excess, c::Read::data, 1U));
        require(m.observe(out).overflow && m.observe(out).bytes == c::caps[0] &&
                !m.observe(out).eof && !m.reserve(err, held[1U], true));
        require(m.child_outcome(binding, c::Child::natural_terminal) && m.stop_idle(err));
        both(m, false);
        ++holds;
    }
    {
        auto m = started();
        const auto r = issue(m, out);
        require(m.result(r, c::Read::data, 0U) && m.observe(out).zero_success && !m.observe(out).eof);
        require(m.child_outcome(binding, c::Child::natural_terminal) && m.stop_idle(err));
        both(m, false);
        ++holds;
    }
    {
        auto m = started();
        const auto r = issue(m, out);
        require(m.result(r, c::Read::pending, 0U));
        for (std::size_t i = 0U; i < c::max_incomplete; ++i)
            require(m.result(r, c::Read::incomplete, 0U));
        require(!m.result(r, c::Read::incomplete, 0U) && m.halted() && !m.unknown());
        require(m.begin_cancel(r) && m.cancel_result(r, c::Cancel::not_found) &&
                m.result(r, c::Read::aborted, 0U));
        require(m.child_outcome(binding, c::Child::no_child) && m.stop_idle(err));
        both(m, false);
        ++holds;
    }
    // Contradictory actual operation observations retain the complete graph.
    for (unsigned variant = 0U; variant < 7U; ++variant) {
        auto m = started();
        auto r = issue(m, out);
        if (variant == 0U) {
            require(!m.result(r, c::Read::data, r.requested + 1U));
        } else if (variant == 1U) {
            ++r.operation;
            require(!m.result(r, c::Read::data, 1U));
        } else if (variant == 2U) {
            ++r.held.overlapped;
            require(!m.result(r, c::Read::pending, 0U));
        } else if (variant == 3U) {
            require(!m.result(r, c::Read::pending, 1U));
        } else if (variant == 4U) {
            require(!m.result(r, c::Read::incomplete, 0U));
        } else if (variant == 5U) {
            require(m.result(r, c::Read::data, 3U));
            require(!m.consume(r, 3U, false));
        } else {
            require(m.result(r, c::Read::pending, 0U));
            m.halt_known();
            require(m.begin_cancel(r) && !m.cancel_result(r, c::Cancel::unknown));
        }
        require(m.unknown() && m.halted() && m.observe(out).held == held[0U] &&
                m.observe(err).held == held[1U] && !m.reserve(err, held[1U], true) &&
                !m.begin_event_close(err, held[1U]) && m.receipt().verdict == c::Verdict::hold_unknown);
        ++sticky;
    }
    for (const auto lane : {err, out}) {
        const auto h = held[c::index(lane)];
        const auto other = lane == err ? out : err;
        for (unsigned cut = 0U; cut < 3U; ++cut) {
            auto m = started();
            eof(m, out); eof(m, err);
            require(m.child_outcome(binding, c::Child::natural_terminal));
            if (lane == out)
                retire(m, err);
            require(m.begin_event_close(lane, h));
            if (cut == 0U) {
                require(!m.finish_event_close(lane, h, false));
            } else {
                require(m.finish_event_close(lane, h, true) && m.begin_pipe_close(lane, h));
                if (cut == 1U) {
                    require(!m.finish_pipe_close(lane, h, false));
                } else {
                    require(m.finish_pipe_close(lane, h, true));
                    require(!m.retire_storage(lane, h, false));
                }
            }
            require(m.unknown() && !m.begin_event_close(other, held[c::index(other)]) &&
                    m.observe(lane).held == h && !m.receipt().all_retired);
            if (lane == out)
                require(m.observe(err).state == c::State::retired);
            ++sticky;
        }
    }
    {
        auto m = started();
        require(!m.reserve(out, held[0U], false) && m.unknown());
        ++sticky;
    }
    {
        auto m = started();
        require(!m.child_outcome({40U, 99U}, c::Child::natural_terminal) && m.unknown());
        ++sticky;
    }
    // Actual observer cannot bind a stale/foreign operation or skip the
    // immediate returned result of a pre-reserved native owner.
    for (unsigned variant = 0U; variant < 5U; ++variant) {
        auto m = started();
        auto a = issue(m, out);
        if (variant == 0U) {
            a.lane = static_cast<c::Lane>(9U);
            require(!m.result(a, c::Read::pending, 0U));
        } else if (variant == 1U) {
            require(m.result(a, c::Read::data, 1U) && m.consume(a, 1U, true));
            require(!m.result(a, c::Read::data, 1U));
        } else if (variant == 2U) {
            require(m.result(a, c::Read::pending, 0U));
            const auto b = issue(m, err);
            require(m.result(b, c::Read::pending, 0U));
            a.lane = err;
            require(!m.result(a, c::Read::data, 1U));
        } else if (variant == 3U) {
            require(!m.child_outcome(binding, c::Child::natural_terminal));
        } else {
            require(m.result(a, c::Read::pending, 0U));
            require(!m.cancel_result(a, c::Cancel::requested));
        }
        require(m.unknown() && m.observe(out).held == held[0U] &&
                m.observe(err).held == held[1U] && !m.reserve(err, held[1U], true));
        ++sticky;
    }
    // Before actual I/O, invalid admission is a read-only refusal.
    for (unsigned mutation = 0U; mutation < 9U; ++mutation) {
        auto h = held;
        auto b = binding;
        switch (mutation) {
        case 0U: b.event_generation = 0U; break;
        case 1U: b.process_owner = 0U; break;
        case 2U: h[0U].pipe = 0U; break;
        case 3U: h[0U].event = h[0U].pipe; break;
        case 4U: h[0U].overlapped = h[1U].overlapped; break;
        case 5U: h[1U].buffer = h[0U].buffer; break;
        case 6U: h[1U].pipe = b.process_owner; break;
        case 7U: h[1U].event = 0U; break;
        default: h[1U].buffer = 0U; break;
        }
        c::Controller m;
        require(!m.start(b, h) && !m.unknown());
        ++refused;
    }
    {
        auto m = started();
        require(!m.start(binding, held) && !m.reserve(static_cast<c::Lane>(2U), {}, true) &&
                !m.reserve(out, held[1U], true) && !m.stop_idle(out) &&
                !m.begin_event_close(out, held[0U]));
        refused += 5U;
        const auto r = issue(m, out);
        require(!m.reserve(out, held[0U], true) && !m.begin_cancel(r) && !m.copy_allowed(r, 1U));
        refused += 3U;
        require(m.result(r, c::Read::pending, 0U));
        require(!m.begin_event_close(out, held[0U]) && !m.storage_ready(out, held[0U]));
        refused += 2U;
    }
    require(normal == 4U && holds == 9U && sticky == 20U && refused == 22U && maximum == 770U);
    std::cout << "FLITZ_P1_CAPTURE_LIFECYCLE_PURE state=PASS normal=" << normal << " hold_known=" << holds
              << " hold_unknown=" << sticky << " refused=" << refused
              << " max_ops=" << maximum << " out_cap=512 err_cap=256 chunk=128"
              << " native=NO pipe=NO cancel_api=NO go=NO digest=UNASSESSED\n";
}
