#pragma once
// Original pure P1 dual-output capture lifecycle. Supplied facts represent
// exact held native pipe/event/OVERLAPPED/buffer operations, not OS authority.
// No cancellation, read, close, process, fixture, GO, or digest operation.
#include "p1_fixed18_owner_model.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace flitzfs::p1_capture {
inline constexpr std::size_t chunk = 128U;
inline constexpr std::size_t max_incomplete = 4U;
inline constexpr std::array<std::size_t, 2> caps{{p1_fixture::stdout_cap, p1_fixture::stderr_cap}};
static_assert(caps[0] == 512U && caps[1] == 256U);
enum class Lane : unsigned char { out, err };
enum class State : unsigned char {
    empty, idle, issue_reserved, pending, data_ready, cancel_reserved,
    cancel_wait, eof, stopped, event_attempted, event_retired,
    pipe_attempted, pipe_retired, retired, unknown
};
enum class Read : unsigned char { pending, incomplete, data, broken_pipe, aborted, failed_known, unknown };
enum class Cancel : unsigned char { requested, not_found, unknown };
enum class Child : unsigned char { running, natural_terminal, no_child, unknown };
enum class Verdict : unsigned char { incomplete, capture_known, hold_known, hold_unknown };
struct Binding {
    std::uint64_t event_generation{}, process_owner{};
    friend constexpr bool operator==(const Binding&, const Binding&) = default;
};
struct Held {
    std::uint64_t pipe{}, event{}, overlapped{}, buffer{};
    friend constexpr bool operator==(const Held&, const Held&) = default;
};
struct Request {
    Binding binding{};
    Held held{};
    Lane lane{Lane::out};
    std::size_t operation{}, requested{};
    friend constexpr bool operator==(const Request&, const Request&) = default;
};
struct Slot {
    Held held{};
    State state{State::empty};
    std::size_t operation{}, requested{}, pending_bytes{}, bytes{};
    std::size_t incomplete{}, cancel_incomplete{};
    bool eof{}, cancelled{}, overflow{}, zero_success{};
};
struct Receipt {
    Verdict verdict{Verdict::incomplete};
    bool natural_terminal{}, both_eof{}, all_retired{}, capture_known{};
    std::array<std::size_t, 2> bytes{}, operations{};
    // Exact content, process-level product result, fixture/GO authority and
    // actual native operation semantics remain outside this shape model.
    bool stream_digest_assessed{}, native{}, go{};
};
[[nodiscard]] constexpr std::size_t index(Lane lane) noexcept {
    return static_cast<std::size_t>(lane);
}
[[nodiscard]] constexpr bool valid(Lane lane) noexcept { return index(lane) < caps.size(); }
[[nodiscard]] constexpr std::size_t requested_for(Lane lane, std::size_t bytes) noexcept {
    if (!valid(lane) || bytes > caps[index(lane)])
        return 0U;
    const auto remain = caps[index(lane)] - bytes;
    // One sentinel byte catches excess even when the exact cap is filled.
    return remain < chunk ? remain + 1U : chunk;
}
[[nodiscard]] constexpr bool preheld(Binding b, const std::array<Held, 2>& held) noexcept {
    if (b.event_generation == 0U || b.process_owner == 0U)
        return false;
    const std::array<std::uint64_t, 9> ids{{
        b.process_owner, held[0].pipe, held[0].event, held[0].overlapped, held[0].buffer,
        held[1].pipe, held[1].event, held[1].overlapped, held[1].buffer
    }};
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
    [[nodiscard]] constexpr bool start(Binding binding, const std::array<Held, 2>& held) noexcept {
        if (configured_ || unknown_ || !preheld(binding, held))
            return false;
        binding_ = binding;
        for (std::size_t i = 0U; i < held.size(); ++i) {
            slots_[i].held = held[i];
            slots_[i].state = State::idle;
        }
        configured_ = true;
        return true;
    }
    [[nodiscard]] constexpr Slot observe(Lane lane) const noexcept {
        return valid(lane) ? slots_[index(lane)] : Slot{};
    }
    [[nodiscard]] constexpr bool unknown() const noexcept { return unknown_; }
    [[nodiscard]] constexpr bool halted() const noexcept { return halted_; }
    constexpr void halt_known() noexcept {
        // Explicit same-job deadline or independent known HOLD, not a close,
        // cancellation-completion or natural process-terminal observation.
        if (configured_ && !unknown_)
            halted_ = true;
    }
    [[nodiscard]] constexpr std::optional<Request> reserve(Lane lane, Held actual,
                                                            bool event_reset_known) noexcept {
        if (!configured_ || unknown_ || halted_ || !valid(lane) || has_attempt())
            return std::nullopt;
        auto& s = slots_[index(lane)];
        if (s.state != State::idle || s.held != actual)
            return std::nullopt;
        if (!event_reset_known) {
            fence(s);
            return std::nullopt;
        }
        const auto count = requested_for(lane, s.bytes);
        // Every successful data read transfers at least one byte. After at
        // most cap such reads there is exactly one bounded sentinel read.
        if (count == 0U || s.operation >= caps[index(lane)] + 1U) {
            halted_ = true;
            s.state = State::stopped;
            return std::nullopt;
        }
        ++s.operation;
        s.requested = count;
        s.pending_bytes = s.incomplete = s.cancel_incomplete = 0U;
        s.state = State::issue_reserved; // preallocate identity before ReadFile
        return Request{binding_, s.held, lane, s.operation, count};
    }
    [[nodiscard]] constexpr bool result(const Request& request, Read condition,
                                        std::size_t transferred) noexcept {
        if (!configured_ || unknown_)
            return false;
        if (!valid(request.lane)) {
            unknown_ = halted_ = true;
            return false;
        }
        auto& s = slots_[index(request.lane)];
        if ((s.state != State::issue_reserved && s.state != State::pending &&
             s.state != State::cancel_wait) ||
            (has_attempt() && s.state != State::issue_reserved)) {
            fence(s);
            return false;
        }
        if (!matches(request, s) || (condition != Read::data && transferred != 0U)) {
            fence(s);
            return false;
        }
        const auto before = s.state;
        if (condition == Read::pending) {
            if (before != State::issue_reserved) {
                fence(s);
                return false;
            }
            s.state = State::pending;
            return true;
        }
        if (condition == Read::incomplete) {
            if (before == State::issue_reserved) {
                fence(s);
                return false;
            }
            auto& polls = before == State::cancel_wait ? s.cancel_incomplete : s.incomplete;
            if (polls >= max_incomplete) {
                // Still pending, not completion. No further read/reuse; the
                // exact pending operation must be joined or retained.
                halted_ = true;
                return false;
            }
            ++polls;
            return true;
        }
        if (condition == Read::data) {
            if (transferred > request.requested) {
                fence(s);
                return false;
            }
            if (transferred == 0U) {
                // Successful zero-byte pipe read is not broken-pipe EOF.
                s.zero_success = true;
                s.state = State::stopped;
                halted_ = true;
                return true;
            }
            if (transferred > caps[index(request.lane)] - s.bytes) {
                s.overflow = true;
                s.state = State::stopped;
                halted_ = true;
                return true;
            }
            s.pending_bytes = transferred;
            s.state = State::data_ready; // known completion; held buffer not yet consumed
            return true;
        }
        if (condition == Read::broken_pipe) {
            s.eof = true;
            s.state = State::eof;
            return true;
        }
        if (condition == Read::aborted || condition == Read::failed_known) {
            // Exact terminal I/O error, even raced/unrequested aborted, is
            // not EOF or a successful capture. Never infer cancellation from it.
            s.state = State::stopped;
            halted_ = true;
            return true;
        }
        fence(s);
        return false;
    }
    [[nodiscard]] constexpr bool copy_allowed(const Request& request, std::size_t bytes) const noexcept {
        if (!configured_ || unknown_ || !valid(request.lane) || has_attempt())
            return false;
        const auto& s = slots_[index(request.lane)];
        return s.state == State::data_ready && matches(request, s) && bytes == s.pending_bytes &&
               bytes != 0U && bytes <= caps[index(request.lane)] - s.bytes;
    }
    [[nodiscard]] constexpr bool consume(const Request& request, std::size_t bytes,
                                         bool same_held_buffer_copy_known) noexcept {
        if (!configured_ || unknown_)
            return false;
        if (!valid(request.lane)) {
            unknown_ = halted_ = true;
            return false;
        }
        auto& s = slots_[index(request.lane)];
        if (!copy_allowed(request, bytes) || !same_held_buffer_copy_known) {
            fence(s);
            return false;
        }
        s.bytes += bytes;
        s.pending_bytes = 0U;
        s.state = halted_ ? State::stopped : State::idle;
        return true;
    }
    [[nodiscard]] constexpr bool begin_cancel(const Request& request) noexcept {
        if (!configured_ || unknown_ || !halted_ || !valid(request.lane) || has_attempt())
            return false;
        auto& s = slots_[index(request.lane)];
        if (s.state != State::pending)
            return false;
        if (!matches(request, s)) {
            fence(s);
            return false;
        }
        s.state = State::cancel_reserved;
        return true;
    }
    [[nodiscard]] constexpr bool cancel_result(const Request& request, Cancel condition) noexcept {
        if (!configured_ || unknown_)
            return false;
        if (!valid(request.lane)) {
            unknown_ = halted_ = true;
            return false;
        }
        auto& s = slots_[index(request.lane)];
        if (s.state != State::cancel_reserved) {
            fence(s);
            return false;
        }
        if (!matches(request, s) || (condition != Cancel::requested && condition != Cancel::not_found)) {
            fence(s);
            return false;
        }
        // CancelIoEx success and ERROR_NOT_FOUND race are both only observed
        // request outcomes. Event/storage/handle remain live until completion.
        s.cancelled = true;
        s.state = State::cancel_wait;
        return true;
    }
    [[nodiscard]] constexpr bool child_outcome(Binding actual, Child result) noexcept {
        if (!configured_ || unknown_ || child_ != Child::running)
            return false;
        if (has_attempt() || actual != binding_ ||
            (result != Child::natural_terminal && result != Child::no_child)) {
            unknown_ = halted_ = true;
            child_ = Child::unknown;
            return false;
        }
        child_ = result;
        if (result == Child::no_child)
            halted_ = true;
        return true;
    }
    [[nodiscard]] constexpr bool stop_idle(Lane lane) noexcept {
        if (!configured_ || unknown_ || !halted_ || !valid(lane) || !terminal() || has_attempt())
            return false;
        auto& s = slots_[index(lane)];
        if (s.state != State::idle)
            return false;
        s.state = State::stopped;
        return true;
    }
    [[nodiscard]] constexpr bool begin_event_close(Lane lane, Held actual) noexcept {
        if (!configured_ || unknown_ || !valid(lane) || !terminal() || has_attempt())
            return false;
        auto& s = slots_[index(lane)];
        const auto other = slots_[1U - index(lane)].state;
        if ((s.state != State::eof && s.state != State::stopped) || s.pending_bytes != 0U ||
            (lane == Lane::out && other != State::retired) ||
            (lane == Lane::err && other != State::eof && other != State::stopped))
            return false;
        if (actual != s.held) {
            fence(s);
            return false;
        }
        s.state = State::event_attempted;
        return true;
    }
    [[nodiscard]] constexpr bool finish_event_close(Lane lane, Held actual, bool known) noexcept {
        if (!configured_ || unknown_)
            return false;
        if (!valid(lane)) {
            unknown_ = halted_ = true;
            return false;
        }
        auto& s = slots_[index(lane)];
        if (s.state != State::event_attempted) {
            fence(s);
            return false;
        }
        if (actual != s.held || !known) {
            fence(s);
            return false;
        }
        s.state = State::event_retired;
        return true;
    }
    [[nodiscard]] constexpr bool begin_pipe_close(Lane lane, Held actual) noexcept {
        if (!configured_ || unknown_ || !valid(lane) || has_attempt())
            return false;
        auto& s = slots_[index(lane)];
        if (s.state != State::event_retired)
            return false;
        if (actual != s.held) {
            fence(s);
            return false;
        }
        s.state = State::pipe_attempted;
        return true;
    }
    [[nodiscard]] constexpr bool finish_pipe_close(Lane lane, Held actual, bool known) noexcept {
        if (!configured_ || unknown_)
            return false;
        if (!valid(lane)) {
            unknown_ = halted_ = true;
            return false;
        }
        auto& s = slots_[index(lane)];
        if (s.state != State::pipe_attempted) {
            fence(s);
            return false;
        }
        if (actual != s.held || !known) {
            fence(s);
            return false;
        }
        s.state = State::pipe_retired;
        return true;
    }
    [[nodiscard]] constexpr bool storage_ready(Lane lane, Held actual) const noexcept {
        if (!configured_ || unknown_ || !valid(lane) || has_attempt())
            return false;
        const auto& s = slots_[index(lane)];
        return s.state == State::pipe_retired && s.held == actual;
    }
    [[nodiscard]] constexpr bool retire_storage(Lane lane, Held actual, bool known) noexcept {
        if (!configured_ || unknown_)
            return false;
        if (!valid(lane)) {
            unknown_ = halted_ = true;
            return false;
        }
        auto& s = slots_[index(lane)];
        if (!storage_ready(lane, actual) || !known) {
            fence(s);
            return false;
        }
        // OVERLAPPED and buffer remain retained until both known close calls.
        s.state = State::retired;
        return true;
    }
    [[nodiscard]] constexpr Receipt receipt() const noexcept {
        Receipt out{};
        out.natural_terminal = child_ == Child::natural_terminal;
        out.both_eof = slots_[0U].eof && slots_[1U].eof;
        out.all_retired = slots_[0U].state == State::retired && slots_[1U].state == State::retired;
        for (std::size_t i = 0U; i < slots_.size(); ++i) {
            out.bytes[i] = slots_[i].bytes;
            out.operations[i] = slots_[i].operation;
        }
        if (unknown_) {
            out.verdict = Verdict::hold_unknown;
        } else if (configured_ && out.all_retired && terminal()) {
            out.capture_known = !halted_ && out.natural_terminal && out.both_eof;
            out.verdict = out.capture_known ? Verdict::capture_known : Verdict::hold_known;
        }
        return out;
    }
  private:
    [[nodiscard]] constexpr bool has_attempt() const noexcept {
        for (const auto& s : slots_)
            if (s.state == State::issue_reserved || s.state == State::cancel_reserved ||
                s.state == State::event_attempted || s.state == State::pipe_attempted)
                return true;
        return false;
    }
    [[nodiscard]] constexpr bool terminal() const noexcept {
        return child_ == Child::natural_terminal || child_ == Child::no_child;
    }
    [[nodiscard]] constexpr bool matches(const Request& request, const Slot& s) const noexcept {
        return request.binding == binding_ && request.held == s.held &&
               request.operation == s.operation && request.requested == s.requested;
    }
    constexpr void fence(Slot& s) noexcept {
        s.state = State::unknown;
        unknown_ = halted_ = true;
    }
    Binding binding_{};
    std::array<Slot, 2> slots_{};
    Child child_{Child::running};
    bool configured_{}, halted_{}, unknown_{};
};
} // namespace flitzfs::p1_capture
