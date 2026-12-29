#include "p1_ready_go_capture_owner_join.hpp"
#include <iostream>
#include <stdexcept>
namespace p = flitzfs::p1_capture_join;
using p::Lane;
using p::SlotState;
using p::ChildState;
using p::Verdict;
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("capture writer borrow handoff");
}
constexpr p::Preallocated fixed{{1U,100U},
    {{{{10U,11U,12U,13U},14U,15U},{{20U,21U,22U,23U},24U,25U}}},
    100U,101U,102U,103U};
static_assert(p::shape(fixed));
p::Controller started() {
    p::Controller c;
    require(c.start(fixed));
    require(c.writer(Lane::out).raw == 14U && c.writer(Lane::err).raw == 24U);
    return c;
}
void duplicate(p::Controller& c, Lane lane) {
    const auto i = flitzfs::p1_capture::index(lane);
    require(c.reserve_duplicate(lane, fixed.output[i]));
    require(c.bind_duplicate(lane, 30U + i, true, true));
}
p::Controller both() {
    auto c = started();
    duplicate(c, Lane::out);
    duplicate(c, Lane::err);
    require(c.pre_spawn(fixed));
    return c;
}
p::Controller spawned(bool child) {
    auto c = both();
    require(c.reserve_child(fixed));
    require(c.bind_child(child ? p::DirectPair{40U,41U} : p::DirectPair{}, child));
    require(c.child_state() == (child ? ChildState::created : ChildState::no_child));
    return c;
}
void close_duplicate(p::Controller& c, Lane lane) {
    const auto i = flitzfs::p1_capture::index(lane);
    require(c.begin_duplicate_close(lane, 30U + i));
    require(c.finish_duplicate_close(lane, true));
}
void close_writer(p::Controller& c, Lane lane) {
    const auto i = flitzfs::p1_capture::index(lane);
    require(c.begin_writer_close(lane, fixed.output[i]));
    require(c.finish_writer_close(lane, true));
}
void stop_unknown(p::Controller& c) {
    require(c.unknown() && c.verdict() == Verdict::hold_unknown);
    require(!c.start(fixed) && !c.reserve_duplicate(Lane::out, fixed.output[0]) &&
            !c.reserve_child(fixed) && !c.abandon_before_spawn(fixed) &&
            !c.begin_duplicate_close(Lane::err, 31U) &&
            !c.begin_writer_close(Lane::err, fixed.output[1]));
}
int main() {
    std::size_t positive = 0U, refused = 0U, unknown = 0U;
    for (const bool child : {false,true}) {
        auto c = spawned(child);
        require(c.verdict() == Verdict::incomplete);
        require(!c.begin_duplicate_close(Lane::out, 30U));
        require(!c.begin_writer_close(Lane::err, fixed.output[1]));
        close_duplicate(c, Lane::err);
        close_duplicate(c, Lane::out);
        require(!c.begin_writer_close(Lane::out, fixed.output[0]));
        close_writer(c, Lane::err);
        close_writer(c, Lane::out);
        require(c.verdict() == (child ? Verdict::process_read_shape : Verdict::no_child_shape));
        require(c.duplicate(Lane::out).state == SlotState::closed &&
                c.writer(Lane::err).state == SlotState::closed);
        ++positive;
    }
    for (std::size_t i = 0U; i < 3U; ++i) {
        auto c = started();
        if (i == 1U) {
            require(c.reserve_duplicate(Lane::out, fixed.output[0]));
            require(!c.bind_duplicate(Lane::out, 0U, false, false));
        } else if (i == 2U) {
            duplicate(c, Lane::out);
            require(c.reserve_duplicate(Lane::err, fixed.output[1]));
            require(!c.bind_duplicate(Lane::err, 0U, false, false));
        }
        require(c.abandon_before_spawn(fixed));
        if (i == 2U)
            close_duplicate(c, Lane::out);
        close_writer(c, Lane::err);
        close_writer(c, Lane::out);
        require(c.verdict() == Verdict::no_child_shape);
        ++positive;
    }
    for (std::size_t i = 0U; i < 16U; ++i) {
        for (const bool alias : {false,true}) {
            auto q = fixed;
            std::array<std::uint64_t*,16> slots{{
                &q.process_record,&q.thread_record,&q.deadline_record,&q.join_record,
                &q.output[0].capture.pipe,&q.output[0].capture.event,&q.output[0].capture.overlapped,
                &q.output[0].capture.buffer,&q.output[0].writer,&q.output[0].writer_record,
                &q.output[1].capture.pipe,&q.output[1].capture.event,&q.output[1].capture.overlapped,
                &q.output[1].capture.buffer,&q.output[1].writer,&q.output[1].writer_record
            }};
            *slots[i] = alias ? *slots[(i+1U)%slots.size()] : 0U;
            if (i == 0U)
                q.binding.process_owner = q.process_record;
            p::Controller c;
            require(!p::shape(q) && !c.start(q));
            ++refused;
        }
    }
    for (std::size_t i = 0U; i < 3U; ++i) {
        auto q = fixed;
        if (i == 0U) q.binding.event_generation = 0U;
        if (i == 1U) q.binding.process_owner = 200U;
        if (i == 2U) q.output[0].writer = std::numeric_limits<std::uint64_t>::max();
        require(!p::shape(q));
        ++refused;
    }
    {
        auto c = started();
        require(!c.reserve_duplicate(Lane::err, fixed.output[1]) &&
                !c.reserve_duplicate(static_cast<Lane>(2U), fixed.output[0]) &&
                !c.reserve_child(fixed));
        refused += 3U;
        auto wrong = fixed.output[0]; wrong.writer = 99U;
        require(!c.reserve_duplicate(Lane::out, wrong));
        stop_unknown(c); ++unknown;
    }
    for (std::size_t i = 0U; i < 5U; ++i) {
        auto c = started();
        require(c.reserve_duplicate(Lane::out, fixed.output[0]));
        const auto raw = i == 0U ? 14U : i == 1U ? 13U : i == 2U ? 0U : 30U;
        require(!c.bind_duplicate(Lane::out, raw, i != 3U, i != 4U));
        require(c.duplicate(Lane::out).raw == raw);
        stop_unknown(c); ++unknown;
    }
    {
        auto c=started(); duplicate(c,Lane::out);
        require(c.reserve_duplicate(Lane::err,fixed.output[1]));
        require(!c.bind_duplicate(Lane::err,30U,true,true));
        stop_unknown(c); ++unknown;
    }
    constexpr std::array<p::DirectPair,6> bad_pairs{{
        {40U,0U},{0U,41U},{0U,0U},{40U,40U},{14U,41U},{30U,41U}
    }};
    for (const auto q : bad_pairs) {
        auto c=both(); require(c.reserve_child(fixed));
        require(!c.bind_child(q,true) && c.child()==q);
        stop_unknown(c); ++unknown;
    }
    for (const auto q : std::array<p::DirectPair,3>{{{40U,0U},{0U,41U},{40U,41U}}}) {
        auto c=both(); require(c.reserve_child(fixed));
        require(!c.bind_child(q,false) && c.child()==q);
        stop_unknown(c); ++unknown;
    }
    for (std::size_t cut=0U; cut<4U; ++cut) {
        auto c=spawned(true);
        for (std::size_t i=0U; i<=cut; ++i) {
            const auto lane=(i%2U)==0U ? Lane::err : Lane::out;
            const auto ix=flitzfs::p1_capture::index(lane);
            if (i<2U) {
                require(c.begin_duplicate_close(lane,30U+ix));
                require(c.finish_duplicate_close(lane,i!=cut)==(i!=cut));
            } else {
                require(c.begin_writer_close(lane,fixed.output[ix]));
                require(c.finish_writer_close(lane,i!=cut)==(i!=cut));
            }
        }
        stop_unknown(c); ++unknown;
    }
    {
        auto c=spawned(true);
        require(!c.begin_duplicate_close(Lane::err,32U));
        stop_unknown(c); ++unknown;
    }
    {
        auto c=spawned(false); close_duplicate(c,Lane::err); close_duplicate(c,Lane::out);
        auto q=fixed.output[1];q.writer_record=88U;
        require(!c.begin_writer_close(Lane::err,q));
        stop_unknown(c); ++unknown;
    }
    require(positive==5U && refused==38U && unknown==22U);
    std::cout << "FLITZ_P1_CAPTURE_OWNER_JOIN state=PASS positive=" << positive << " refused=" << refused
              << " unknown=" << unknown << " capture_owner_distinct=YES native=NO child=NO GO=NO\n";
}
