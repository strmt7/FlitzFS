#pragma once
// Original private P1 borrow-only output handoff, no native API or GO.
// Capture owns each original writer/server/event/storage. Parent owns ONLY
// new inheritable duplicates and its separate direct child process/thread.
#include "p1_ready_go_capture_lifecycle.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <limits>

namespace flitzfs::p1_capture_join {
using p1_capture::Binding;
using p1_capture::Held;
using p1_capture::Lane;
enum class SlotState : unsigned char { empty, reserved, live, no_owner, close_attempted, closed, unknown };
enum class ChildState : unsigned char { unused, attempted, no_child, created, unknown };
enum class Verdict : unsigned char { incomplete, process_read_shape, no_child_shape, hold_unknown };
struct LaneOwner {
    Held capture{};
    std::uint64_t writer{}, writer_record{};
    friend constexpr bool operator==(const LaneOwner&, const LaneOwner&) = default;
};
struct Preallocated {
    Binding binding{};
    std::array<LaneOwner, 2> output{};
    std::uint64_t process_record{}, thread_record{}, deadline_record{}, join_record{};
    friend constexpr bool operator==(const Preallocated&, const Preallocated&) = default;
};
struct Slot {
    std::uint64_t raw{};
    SlotState state{SlotState::empty};
};
struct DirectPair {
    std::uint64_t process{}, thread{};
    friend constexpr bool operator==(const DirectPair&, const DirectPair&) = default;
};
[[nodiscard]] constexpr bool raw_handle(std::uint64_t raw) noexcept {
    return raw != 0U && raw < std::numeric_limits<std::uint64_t>::max() - 15U;
}
[[nodiscard]] constexpr bool shape(const Preallocated& p) noexcept {
    if (p.binding.event_generation == 0U || p.binding.process_owner != p.process_record ||
        !p1_capture::preheld(p.binding, {{p.output[0].capture, p.output[1].capture}}))
        return false;
    const std::array<std::uint64_t, 16> ids{{
        p.process_record, p.thread_record, p.deadline_record, p.join_record,
        p.output[0].capture.pipe, p.output[0].capture.event, p.output[0].capture.overlapped,
        p.output[0].capture.buffer, p.output[0].writer, p.output[0].writer_record,
        p.output[1].capture.pipe, p.output[1].capture.event, p.output[1].capture.overlapped,
        p.output[1].capture.buffer, p.output[1].writer, p.output[1].writer_record
    }};
    for (const auto& lane : p.output)
        if (!raw_handle(lane.capture.pipe) || !raw_handle(lane.capture.event) || !raw_handle(lane.writer))
            return false;
    for (std::size_t i = 0U; i < ids.size(); ++i) {
        if (ids[i] == 0U)
            return false;
        for (std::size_t j = 0U; j < i; ++j)
            if (ids[i] == ids[j])
                return false;
    }
    return true;
}
class Controller {
  public:
    [[nodiscard]] constexpr bool start(const Preallocated& p) noexcept {
        if (started_ || unknown_ || !shape(p))
            return false;
        p_ = p;
        started_ = true;
        return true;
    }
    [[nodiscard]] constexpr bool unknown() const noexcept { return unknown_; }
    [[nodiscard]] constexpr bool preallocated_matches(const Preallocated& actual) const noexcept {
        return started_ && !unknown_ && p_ == actual;
    }
    [[nodiscard]] constexpr Slot duplicate(Lane lane) const noexcept {
        return p1_capture::valid(lane) ? duplicate_[p1_capture::index(lane)] : Slot{};
    }
    [[nodiscard]] constexpr Slot writer(Lane lane) const noexcept {
        if (!started_ || !p1_capture::valid(lane))
            return {};
        const auto i = p1_capture::index(lane);
        return Slot{p_.output[i].writer, writer_[i]};
    }
    [[nodiscard]] constexpr DirectPair child() const noexcept { return child_; }
    [[nodiscard]] constexpr ChildState child_state() const noexcept { return child_state_; }
    [[nodiscard]] constexpr bool reserve_duplicate(Lane lane, const LaneOwner& actual) noexcept {
        if (!started_ || unknown_ || held_attempt() || !p1_capture::valid(lane) ||
            child_state_ != ChildState::unused || halted_)
            return false;
        const auto i = p1_capture::index(lane);
        if (duplicate_[i].state != SlotState::empty ||
            (i == 1U && duplicate_[0].state != SlotState::live))
            return false;
        if (actual != p_.output[i]) {
            fence();
            return false;
        }
        // Capture still owns actual writer. Parent reserves only a NEW duplicate.
        duplicate_[i].state = SlotState::reserved;
        return true;
    }
    [[nodiscard]] constexpr bool bind_duplicate(Lane lane, std::uint64_t raw, bool success,
                                                bool observed_inheritable) noexcept {
        if (!started_ || unknown_ || !p1_capture::valid(lane))
            return false;
        const auto i = p1_capture::index(lane);
        auto& s = duplicate_[i];
        if (s.state != SlotState::reserved) {
            fence();
            return false;
        }
        // Retain actual result before all admission decisions.
        s.raw = raw;
        s.state = SlotState::unknown;
        if (!success && raw == 0U) {
            s.state = SlotState::no_owner;
            halted_ = true;
            return false;
        }
        if (!success || !observed_inheritable || !raw_handle(raw) || occupied(raw, i)) {
            fence();
            return false;
        }
        s.state = SlotState::live;
        return true;
    }
    [[nodiscard]] constexpr bool pre_spawn(const Preallocated& actual) const noexcept {
        return started_ && !unknown_ && !halted_ && !held_attempt() && actual == p_ &&
               child_state_ == ChildState::unused && duplicate_[0].state == SlotState::live &&
               duplicate_[1].state == SlotState::live &&
               writer_[0] == SlotState::live && writer_[1] == SlotState::live;
    }
    [[nodiscard]] constexpr bool reserve_child(const Preallocated& actual) noexcept {
        if (!pre_spawn(actual))
            return false;
        child_state_ = ChildState::attempted;
        return true;
    }
    [[nodiscard]] constexpr bool bind_child(DirectPair result, bool created) noexcept {
        if (!started_ || unknown_ || child_state_ != ChildState::attempted)
            return false;
        child_ = result; // paired actual returns kept before any validation
        child_state_ = ChildState::unknown;
        if (!created && result == DirectPair{}) {
            child_state_ = ChildState::no_child;
            halted_ = true;
            return true;
        }
        if (!created || !raw_handle(result.process) || !raw_handle(result.thread) ||
            result.process == result.thread || occupied(result.process, 2U) ||
            occupied(result.thread, 2U)) {
            fence();
            return false;
        }
        child_state_ = ChildState::created;
        return true;
    }
    [[nodiscard]] constexpr bool abandon_before_spawn(const Preallocated& actual) noexcept {
        // Only a known no-spawn path, never a partial/unknown CreateProcess.
        if (!started_ || unknown_ || held_attempt() || actual != p_ ||
            child_state_ != ChildState::unused)
            return false;
        child_state_ = ChildState::no_child;
        halted_ = true;
        return true;
    }
    [[nodiscard]] constexpr bool begin_duplicate_close(Lane lane, std::uint64_t raw) noexcept {
        if (!ready_to_close() || !p1_capture::valid(lane))
            return false;
        const auto i = p1_capture::index(lane);
        if (duplicate_[i].state != SlotState::live ||
            (i == 0U && !retired_duplicate(1U)))
            return false;
        if (duplicate_[i].raw != raw) {
            fence();
            return false;
        }
        duplicate_[i].state = SlotState::close_attempted;
        return true;
    }
    [[nodiscard]] constexpr bool finish_duplicate_close(Lane lane, bool known) noexcept {
        if (!started_ || unknown_ || !p1_capture::valid(lane))
            return false;
        auto& s = duplicate_[p1_capture::index(lane)];
        if (s.state != SlotState::close_attempted || !known) {
            s.state = SlotState::unknown;
            fence();
            return false;
        }
        s.state = SlotState::closed; // raw historical identity, not live/reusable
        return true;
    }
    [[nodiscard]] constexpr bool begin_writer_close(Lane lane, const LaneOwner& actual) noexcept {
        if (!ready_to_close() || !p1_capture::valid(lane) || !retired_duplicate(0U) ||
            !retired_duplicate(1U))
            return false;
        const auto i = p1_capture::index(lane);
        if (writer_[i] != SlotState::live || (i == 0U && writer_[1U] != SlotState::closed))
            return false;
        if (actual != p_.output[i]) {
            fence();
            return false;
        }
        // This is a grant to the CAPTURE owner, never parent CloseHandle.
        writer_[i] = SlotState::close_attempted;
        return true;
    }
    [[nodiscard]] constexpr bool finish_writer_close(Lane lane, bool known) noexcept {
        if (!started_ || unknown_ || !p1_capture::valid(lane))
            return false;
        auto& s = writer_[p1_capture::index(lane)];
        if (s != SlotState::close_attempted || !known) {
            s = SlotState::unknown;
            fence();
            return false;
        }
        s = SlotState::closed;
        return true;
    }
    [[nodiscard]] constexpr Verdict verdict() const noexcept {
        if (unknown_)
            return Verdict::hold_unknown;
        if (!started_ || held_attempt() || !retired_duplicate(0U) || !retired_duplicate(1U) ||
            writer_[0U] != SlotState::closed || writer_[1U] != SlotState::closed)
            return Verdict::incomplete;
        // Child token/actual module/GO, capture lifecycle, terminal process and
        // all later retirement are explicitly outside this source shape.
        return child_state_ == ChildState::created ? Verdict::process_read_shape :
               child_state_ == ChildState::no_child ? Verdict::no_child_shape : Verdict::incomplete;
    }
  private:
    constexpr void fence() noexcept { unknown_ = halted_ = true; }
    [[nodiscard]] constexpr bool occupied(std::uint64_t raw, std::size_t skip) const noexcept {
        if (raw == p_.process_record || raw == p_.thread_record || raw == p_.deadline_record ||
            raw == p_.join_record)
            return true;
        for (const auto& lane : p_.output)
            if (raw == lane.capture.pipe || raw == lane.capture.event || raw == lane.capture.overlapped ||
                raw == lane.capture.buffer || raw == lane.writer || raw == lane.writer_record)
                return true;
        for (std::size_t i = 0U; i < duplicate_.size(); ++i)
            if (i != skip && duplicate_[i].state == SlotState::live && duplicate_[i].raw == raw)
                return true;
        return false;
    }
    [[nodiscard]] constexpr bool held_attempt() const noexcept {
        for (const auto& s : duplicate_)
            if (s.state == SlotState::reserved || s.state == SlotState::close_attempted)
                return true;
        for (const auto s : writer_)
            if (s == SlotState::close_attempted)
                return true;
        return child_state_ == ChildState::attempted;
    }
    [[nodiscard]] constexpr bool ready_to_close() const noexcept {
        return started_ && !unknown_ && !held_attempt() &&
               (child_state_ == ChildState::created || child_state_ == ChildState::no_child);
    }
    [[nodiscard]] constexpr bool retired_duplicate(std::size_t i) const noexcept {
        return duplicate_[i].state == SlotState::closed || duplicate_[i].state == SlotState::no_owner ||
               (child_state_ == ChildState::no_child && duplicate_[i].state == SlotState::empty);
    }
    Preallocated p_{};
    std::array<Slot, 2> duplicate_{};
    std::array<SlotState, 2> writer_{{SlotState::live, SlotState::live}};
    DirectPair child_{};
    ChildState child_state_{ChildState::unused};
    bool started_{}, halted_{}, unknown_{};
};
} // namespace flitzfs::p1_capture_join
