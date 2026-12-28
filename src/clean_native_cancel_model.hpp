#pragma once
// Original portable model of one bounded, read-only native request owner.
// Inert typed observations only: no OS I/O, file authority or real handles.
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace flitzfs::clean_product::native_cancel_model {
using Tick = std::uint64_t;
using Tag = std::uint64_t;
inline constexpr std::uint32_t max_request = 65536U;
inline constexpr std::uint32_t max_fixture_extent = 1048576U;
inline constexpr Tick max_window = 180000U;
inline constexpr Tick max_grace = 5000U;
inline constexpr std::uint8_t all_retired = 15U;

enum class Mode : std::uint8_t { body, eof_probe };
enum class State : std::uint8_t {
    empty,
    ready,
    acquiring,
    owned,
    submitting,
    pending,
    cancel_inflight,
    terminal,
    retiring,
    retired,
    complete,
    refused,
    unknown
};
enum class Reason : std::uint8_t {
    none,
    plan,
    state,
    time,
    identity,
    user_cancel,
    deadline,
    grace,
    bad_observation,
    read_shape,
    io_error,
    aborted,
    cancel_unrequested,
    cancel_duplicate,
    stage,
    retirement,
    final_repeat
};
enum class Terminal : std::uint8_t { none, no_request, exact_body, exact_eof, bad_shape, error, aborted };
// error/aborted require independent exact terminal evidence. An API error
// that does not prove request retirement is unknown, never error-complete.
enum class Result : std::uint8_t { pending, body, eof, error, aborted, unknown };
enum class Signal : std::uint8_t { not_observed, not_signaled, signaled, unknown };
enum class CancelReturn : std::uint8_t { none, accepted, not_found, other_error };
enum class Resource : std::uint8_t { event, overlapped, buffer, file };

struct Plan {
    Mode mode{};
    std::uint32_t extent{}, offset{}, requested{};
    Tick start{}, window{}, grace{};
};
struct Owners {
    Tag request{}, file{}, buffer{}, overlapped{}, event{};
    friend bool operator==(const Owners&, const Owners&) = default;
};
struct ReadObservation {
    Result result{};
    std::uint32_t transferred{};
    // Submit-return does not observe an event; only the later poll carries
    // exact event evidence. Not observed is not a claim of unsignaled.
    Signal signal{};
};
struct Receipt {
    State state{State::empty};
    Reason reason{Reason::none};
    Reason unknown_cause{Reason::none};
    Terminal terminal{Terminal::none};
    CancelReturn cancel_result{CancelReturn::none};
    std::uint8_t acquisitions{}, submissions{}, cancel_calls{}, cancel_returns{}, polls{}, retire_attempts{},
        retire_known{};
    bool acquired{}, cancel_sticky{}, deadline_sticky{}, late_terminal{}, staged{}, stage_invalidated{},
        publication_eligible{};
    friend bool operator==(const Receipt&, const Receipt&) = default;
};

[[nodiscard]] constexpr bool valid_plan(const Plan& p) noexcept {
    constexpr auto ceiling = (std::numeric_limits<Tick>::max)();
    if (p.window == 0U || p.window > max_window || p.grace == 0U || p.grace > max_grace ||
        p.start > ceiling - p.window - p.grace || p.extent > max_fixture_extent || p.offset > p.extent)
        return false;
    if (p.mode == Mode::body)
        return p.requested > 0U && p.requested <= max_request && p.requested <= p.extent - p.offset;
    return p.mode == Mode::eof_probe && p.offset == p.extent && p.requested == 1U;
}
[[nodiscard]] constexpr bool valid_owners(const Owners& o) noexcept {
    const std::array<Tag, 5> tags{o.request, o.file, o.buffer, o.overlapped, o.event};
    for (std::size_t i = 0; i < tags.size(); ++i) {
        if (tags[i] == 0U)
            return false;
        for (std::size_t j = 0; j < i; ++j)
            if (tags[i] == tags[j])
                return false;
    }
    return true;
}
[[nodiscard]] constexpr bool good_terminal(Terminal t) noexcept {
    return t == Terminal::exact_body || t == Terminal::exact_eof;
}

// An owner of one synthetic operation, not a shared native file scope.
// A future multi-read adapter must separately own its held file/lease and
// cannot treat this model as permission to close a borrowed handle.
class Machine final {
  public:
    Machine() = default;
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;
    Machine(Machine&&) = delete;
    Machine& operator=(Machine&&) = delete;

    [[nodiscard]] const Receipt& receipt() const noexcept {
        return receipt_;
    }
    [[nodiscard]] bool prepare(const Plan& plan) noexcept {
        if (receipt_.state != State::empty)
            return fence(Reason::state);
        if (!valid_plan(plan))
            return refuse_empty(Reason::plan);
        plan_ = plan;
        last_ = plan.start;
        deadline_ = plan.start + plan.window;
        drain_ = deadline_ + plan.grace;
        receipt_.state = State::ready;
        return true;
    }

    // Pre-acquisition admission is distinct from observed owner custody.
    // A caller may not acquire out of this reviewed order.
    [[nodiscard]] bool authorize_acquire(Tick now) noexcept {
        if (receipt_.state != State::ready)
            return fence(Reason::state);
        if (!stamp(now))
            return false;
        if (fenced())
            return refuse_empty(receipt_.reason);
        receipt_.acquisitions = 1U;
        receipt_.state = State::acquiring;
        return true;
    }

    // Exact externally observed owner roster. No OS acquisition is performed.
    // Once acquisition is authorized, missing/partial/foreign evidence is
    // uncertainty, not proof of no acquired resources.
    [[nodiscard]] bool attach(const Owners& owners, bool all_known, Tick now) noexcept {
        if (receipt_.state == State::complete || receipt_.state == State::refused || receipt_.state == State::unknown)
            return false;
        if (receipt_.state != State::acquiring) {
            receipt_.acquired = true;
            return fence(Reason::state);
        }
        if (!stamp(now))
            return false;
        if (!all_known || !valid_owners(owners))
            return fence(Reason::identity);
        receipt_.acquired = true;
        owners_ = owners;
        receipt_.state = State::owned;
        if (fenced())
            return terminal_without_request();
        return true;
    }

    // Pre-issue exact event. Its true result authorizes only this synthetic
    // transition, never a native call. Late/precancel before issuance is HOLD.
    [[nodiscard]] bool begin(Tick now) noexcept {
        if (receipt_.state != State::owned)
            return fence(Reason::state);
        if (!stamp(now))
            return false;
        if (fenced())
            return terminal_without_request();
        receipt_.submissions = 1U;
        receipt_.state = State::submitting;
        return true;
    }

    // A submit return is distinct from a later event/result observation.
    // All terminal statuses are previously classified from the exact operation;
    // ambiguous raw API or owner errors map to Result::unknown.
    // Immediate completion can occur even for an overlapped operation.
    [[nodiscard]] bool submit_return(const Owners& owners, Tick now, const ReadObservation& observation) noexcept {
        if (receipt_.state != State::submitting)
            return fence(Reason::state);
        if (!match(owners) || !stamp(now))
            return false;
        if (observation.signal != Signal::not_observed)
            return fence(Reason::bad_observation);
        if (observation.result == Result::pending) {
            if (observation.transferred != 0U)
                return fence(Reason::bad_observation);
            receipt_.state = State::pending;
            return true;
        }
        return observe_terminal(observation);
    }

    // A user cancellation is sticky as soon as the caller observes it.
    // Cancellation after a known terminal result but before final admission
    // vetoes even a staged result and does not issue CancelIoEx.
    [[nodiscard]] bool cancel(Tick now) noexcept {
        if (receipt_.state == State::empty || receipt_.state == State::complete || receipt_.state == State::refused ||
            receipt_.state == State::unknown)
            return false;
        if (!stamp(now))
            return false;
        if (receipt_.cancel_sticky) {
            note(Reason::cancel_duplicate);
            return false;
        }
        receipt_.cancel_sticky = true;
        note(Reason::user_cancel);
        discard();
        const Tick candidate = now + plan_.grace;  // stamp guards the addition
        if (candidate < drain_)
            drain_ = candidate;
        if (receipt_.state == State::ready)
            return refuse_empty(Reason::user_cancel);
        if (receipt_.state == State::owned)
            return terminal_without_request();
        return true;
    }

    // Deadline progression alone cannot manufacture terminal completion.
    [[nodiscard]] bool advance(Tick now) noexcept {
        if (receipt_.state == State::empty || receipt_.state == State::complete || receipt_.state == State::refused ||
            receipt_.state == State::unknown)
            return false;
        if (!stamp(now))
            return false;
        if (receipt_.state == State::ready && fenced())
            return refuse_empty(receipt_.reason);
        if (receipt_.state == State::owned && fenced())
            return terminal_without_request();
        return true;
    }

    // Cancellation request once, only for this known pending owner.
    [[nodiscard]] bool issue_cancel(const Owners& owners, Tick now) noexcept {
        if (receipt_.state != State::pending)
            return fence(Reason::state);
        if (!match(owners) || !stamp(now))
            return false;
        if (!receipt_.cancel_sticky && !receipt_.deadline_sticky)
            return fence(Reason::cancel_unrequested);
        if (receipt_.cancel_calls != 0U)
            return fence(Reason::cancel_duplicate);
        receipt_.cancel_calls = 1U;
        receipt_.state = State::cancel_inflight;
        return true;
    }
    [[nodiscard]] bool cancel_return(const Owners& owners, Tick now, CancelReturn result) noexcept {
        if (receipt_.state != State::cancel_inflight)
            return fence(Reason::state);
        if (!match(owners) || !stamp(now))
            return false;
        if (result != CancelReturn::accepted && result != CancelReturn::not_found &&
            result != CancelReturn::other_error)
            return fence(Reason::bad_observation);
        receipt_.cancel_returns = 1U;
        receipt_.cancel_result = result;
        receipt_.state = State::pending;
        // All three results leave the I/O outstanding until independently
        // observed terminal completion. ERROR_NOT_FOUND is not a close proof.
        return true;
    }

    [[nodiscard]] bool poll(const Owners& owners, Tick now, const ReadObservation& observation) noexcept {
        if (receipt_.state != State::pending)
            return fence(Reason::state);
        if (!match(owners) || !stamp(now))
            return false;
        // The model's fixed maximum is independent of wall time; no busy-spin.
        if (receipt_.polls >= 32U)
            return fence(Reason::bad_observation);
        ++receipt_.polls;
        if (observation.result == Result::pending) {
            if (observation.transferred != 0U ||
                (observation.signal != Signal::not_signaled && observation.signal != Signal::signaled))
                return fence(Reason::bad_observation);
            // A signaled event plus IO_INCOMPLETE remains outstanding.
            return true;
        }
        if (observation.signal != Signal::signaled)
            return fence(Reason::bad_observation);
        return observe_terminal(observation);
    }

    // This inert evidence represents a separately owned immutable result
    // token. It is not a copy of data, hash authentication or native authority.
    // Stage before owner retirement, and only for exact observed completion.
    [[nodiscard]] bool stage(const Owners& owners, Tag result_owner, std::uint32_t extent, bool expected,
                             Tick now) noexcept {
        if (receipt_.state != State::terminal)
            return fence(Reason::state);
        if (!match(owners) || !stamp(now))
            return false;
        if (fenced() || !good_terminal(receipt_.terminal) || receipt_.staged || result_owner == 0U ||
            result_owner == owners_.request || result_owner == owners_.file || result_owner == owners_.buffer ||
            result_owner == owners_.overlapped || result_owner == owners_.event ||
            extent != (plan_.mode == Mode::body ? plan_.requested : 0U) || !expected) {
            note(Reason::stage);
            discard();
            return false;
        }
        staged_tag_ = result_owner;
        receipt_.staged = true;
        return true;
    }

    // Retirement records known observed outcomes, not CloseHandle/free calls.
    // Terminal I/O must already be known. Each independent owner has one
    // ordered attempt; one failed close is sticky but the remaining known,
    // independent owners may be retired once. No failed owner is retried.
    [[nodiscard]] bool retire(const Owners& owners, Resource resource, bool known, Tick now) noexcept {
        if (receipt_.state != State::terminal && receipt_.state != State::retiring)
            return fence(Reason::state);
        if (!match(owners) || !stamp(now))
            return false;
        const auto ordinal = static_cast<unsigned>(resource);
        if (ordinal >= 4U || ordinal != receipt_.retire_attempts)
            return fence(Reason::retirement);
        const auto bit = static_cast<std::uint8_t>(1U << ordinal);
        ++receipt_.retire_attempts;
        if (known)
            receipt_.retire_known = static_cast<std::uint8_t>(receipt_.retire_known | bit);
        else {
            note(Reason::retirement);
            if (receipt_.unknown_cause == Reason::none)
                receipt_.unknown_cause = Reason::retirement;
            discard();
        }
        receipt_.state = receipt_.retire_attempts == 4U ? State::retired : State::retiring;
        return true;
    }

    // All four request owners and final independent repeat evidence required. A
    // staged synthetic token is matched to the same tag. Invalidating it is
    // only a logical veto: it does not assert actual memory disposal.
    // This is only synthetic eligibility, never a real snapshot or authority.
    [[nodiscard]] bool finish(Tick now, Tag result_owner, bool final_repeat, bool external_expected) noexcept {
        if (receipt_.state != State::retired)
            return fence(Reason::state);
        if (!stamp(now))
            return false;
        if (!final_repeat || !external_expected || (receipt_.staged && result_owner != staged_tag_) ||
            (!receipt_.staged && result_owner != 0U))
            note(Reason::final_repeat);
        if (receipt_.retire_known != all_retired) {
            discard();
            receipt_.state = State::unknown;
            return false;
        }
        if (fenced() || !good_terminal(receipt_.terminal) || !receipt_.staged || staged_tag_ == 0U) {
            if (receipt_.reason == Reason::none)
                note(Reason::stage);
            discard();
            receipt_.state = State::refused;
            return false;
        }
        receipt_.publication_eligible = true;
        receipt_.state = State::complete;
        return true;
    }

  private:
    Plan plan_{};
    Owners owners_{};
    Tick last_{}, deadline_{}, drain_{};
    Receipt receipt_{};
    Tag staged_tag_{};

    [[nodiscard]] bool in_flight() const noexcept {
        const auto s = receipt_.state;
        return s == State::acquiring || s == State::submitting || s == State::pending || s == State::cancel_inflight;
    }
    [[nodiscard]] bool fenced() const noexcept {
        return receipt_.reason != Reason::none || receipt_.unknown_cause != Reason::none;
    }
    void note(Reason reason) noexcept {
        if (receipt_.reason == Reason::none)
            receipt_.reason = reason;
    }
    void discard() noexcept {
        if (receipt_.staged)
            receipt_.stage_invalidated = true;
        receipt_.staged = false;
        staged_tag_ = 0U;
        receipt_.publication_eligible = false;
    }
    [[nodiscard]] bool refuse_empty(Reason reason) noexcept {
        note(reason);
        receipt_.state = State::refused;
        return false;
    }
    [[nodiscard]] bool fence(Reason reason) noexcept {
        if (receipt_.state == State::complete || receipt_.state == State::refused || receipt_.state == State::unknown)
            return false;
        note(reason);
        discard();
        if (receipt_.acquired || receipt_.acquisitions != 0U) {
            if (receipt_.unknown_cause == Reason::none)
                receipt_.unknown_cause = reason;
            receipt_.state = State::unknown;
        } else
            receipt_.state = State::refused;
        return false;
    }
    [[nodiscard]] bool stamp(Tick now) noexcept {
        if (now < last_ || now > (std::numeric_limits<Tick>::max)() - plan_.grace)
            return fence(Reason::time);
        last_ = now;
        if (now >= deadline_) {
            receipt_.deadline_sticky = true;
            note(Reason::deadline);
            discard();
        }
        if (in_flight() && now >= drain_)
            return fence(Reason::grace);
        return true;
    }
    [[nodiscard]] bool match(const Owners& owners) noexcept {
        return owners == owners_ || fence(Reason::identity);
    }
    [[nodiscard]] bool terminal_without_request() noexcept {
        receipt_.terminal = Terminal::no_request;
        receipt_.state = State::terminal;
        return false;
    }
    [[nodiscard]] bool observe_terminal(const ReadObservation& o) noexcept {
        Terminal t = Terminal::none;
        Reason failure = Reason::none;
        if (o.result == Result::body) {
            if (plan_.mode == Mode::body && o.transferred == plan_.requested)
                t = Terminal::exact_body;
            else {
                t = Terminal::bad_shape;
                failure = Reason::read_shape;
            }
        } else if (o.result == Result::eof) {
            if (plan_.mode == Mode::eof_probe && o.transferred == 0U)
                t = Terminal::exact_eof;
            else {
                t = Terminal::bad_shape;
                failure = Reason::read_shape;
            }
        } else if (o.result == Result::error || o.result == Result::aborted) {
            if (o.transferred != 0U) {
                t = Terminal::bad_shape;
                failure = Reason::read_shape;
            } else if (o.result == Result::error) {
                t = Terminal::error;
                failure = Reason::io_error;
            } else {
                t = Terminal::aborted;
                failure = Reason::aborted;
            }
        } else
            return fence(Reason::bad_observation);
        if (failure != Reason::none)
            note(failure);
        receipt_.late_terminal = receipt_.cancel_sticky || receipt_.deadline_sticky;
        receipt_.terminal = t;
        receipt_.state = State::terminal;
        return true;
    }
};
}  // namespace flitzfs::clean_product::native_cancel_model
