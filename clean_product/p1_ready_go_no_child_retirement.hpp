#pragma once
// Original pure same-owner known-no-child retirement scheduler. No OS API,
// fabricated process, rollback, forced termination, product, or GO authority.
// Caller keeps these exact three metadata models stable and exclusively
// controlled for the whole adapter lifetime; no copied native owner graph.
#include "p1_ready_go_borrow_aware_parent_owners.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <initializer_list>

namespace flitzfs::p1_no_child_retire {
namespace parent = p1_borrow_parent;
namespace loan = p1_capture_join;
namespace capture = p1_capture;
enum class Branch : unsigned char { before_spawn, create_failed_known };
enum class AttributeState : unsigned char { empty, retired_known, unknown };
struct Attributes {
    std::uint64_t owner_record{};
    AttributeState state{AttributeState::unknown};
};
enum class Kind : unsigned char {
    parent_duplicate, capture_writer, capture_event, capture_server, capture_storage, parent_remaining
};
struct Action {
    Kind kind{};
    parent::Role role{parent::Role::count};
    capture::Lane lane{capture::Lane::out};
    capture::Binding binding{};
    std::uint64_t raw{}, second{}, owner_record{};
    std::size_t ordinal{};
    friend constexpr bool operator==(const Action&, const Action&) = default;
};
enum class Phase : unsigned char { idle, duplicates, writers, capture_storage, remaining, retired, unknown };
struct Receipt {
    bool no_child_known{}, all_retired{}, unknown{}, native{}, go{};
    std::size_t issued{}, known{};
};
inline constexpr std::size_t maximum_actions = 18U; // parent10, capture writer2, event/server/storage6
inline constexpr std::array<parent::Role, 5> duplicate_reverse{{
    parent::Role::stderr_child, parent::Role::stdout_child, parent::Role::stdin_child,
    parent::Role::go_child, parent::Role::ready_child
}};
inline constexpr std::array<capture::Lane, 2> reverse_lanes{{capture::Lane::err, capture::Lane::out}};

class Controller {
  public:
    constexpr Controller(parent::Owners& p, loan::Controller& l, capture::Controller& c) noexcept
        : parent_(p), loan_(l), capture_(c) {}
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;
    Controller(Controller&&) = delete;
    Controller& operator=(Controller&&) = delete;
    [[nodiscard]] constexpr bool start(const loan::Preallocated& view, Attributes attributes,
                                       Branch branch) noexcept {
        if (phase_ != Phase::idle || !loan::shape(view) || any_unknown() ||
            !parent_.capture_view_matches(view) || !loan_.preallocated_matches(view) ||
            !attributes_valid(view, attributes) || !known_parent_states() || !exact_duplicates() ||
            !capture_idle(view) || !exact_writers_live(view))
            return false;
        const auto process = parent_.observe(parent::Role::process);
        const auto thread = parent_.observe(parent::Role::primary_thread);
        if (process.raw != 0U || thread.raw != 0U || loan_.child() != loan::DirectPair{})
            return false;
        if (branch == Branch::before_spawn) {
            if (parent_.used() > parent::ix(parent::Role::process) ||
                process.state != parent::State::empty || thread.state != parent::State::empty ||
                loan_.child_state() != loan::ChildState::unused)
                return false;
        } else if (branch == Branch::create_failed_known) {
            if (attributes.state != AttributeState::retired_known || parent_.used() != parent::ix(parent::Role::primary_thread) + 1U ||
                process.state != parent::State::no_owner || thread.state != parent::State::no_owner ||
                loan_.child_state() != loan::ChildState::no_child)
                return false;
        } else {
            return false;
        }
        // Retain exact same view and attribute retirement fact before first
        // cross-graph state mutation. Attribute owner already known empty or
        // retired; this scheduler cannot retire it or infer a process.
        view_ = view;
        attributes_ = attributes;
        branch_ = branch;
        if (branch == Branch::before_spawn && !loan_.abandon_before_spawn(view_)) {
            fence();
            return false;
        }
        phase_ = Phase::duplicates;
        return true;
    }
    [[nodiscard]] constexpr bool unknown() const noexcept {
        return phase_ == Phase::unknown || any_unknown();
    }
    [[nodiscard]] constexpr std::optional<Action> pending() const noexcept { return pending_; }
    [[nodiscard]] constexpr std::optional<Action> observed_action() const noexcept { return observed_action_; }
    [[nodiscard]] constexpr std::optional<bool> observed_known() const noexcept { return observed_known_; }
    [[nodiscard]] constexpr Phase phase() const noexcept { return phase_; }
    [[nodiscard]] constexpr Receipt receipt() const noexcept {
        Receipt r{};
        r.unknown = unknown();
        r.issued = issued_;
        r.known = known_;
        r.no_child_known = phase_ == Phase::retired && !r.unknown;
        r.all_retired = r.no_child_known && issued_ == known_;
        return r;
    }

    [[nodiscard]] constexpr std::optional<Action> reserve_next() noexcept {
        if (phase_ == Phase::idle || phase_ == Phase::retired || unknown() || pending_)
            return std::nullopt;
        if (!same_view() || ((phase_ == Phase::duplicates || phase_ == Phase::writers) && !capture_idle(view_))) {
            fence();
            return std::nullopt;
        }
        // Each pass either returns exactly one pre-reserved action or advances
        // a bounded phase. No unbounded search or implicit owner operation.
        for (std::size_t pass = 0U; pass < 5U; ++pass) {
            if (phase_ == Phase::duplicates) {
                while (duplicate_index_ < duplicate_reverse.size()) {
                    const auto role = duplicate_reverse[duplicate_index_];
                    const auto s = parent_.observe(role);
                    if (s.state == parent::State::empty || s.state == parent::State::no_owner ||
                        s.state == parent::State::closed) {
                        ++duplicate_index_;
                        continue;
                    }
                    if (s.state != parent::State::live || !can_issue() || !parent_.begin_close(role)) {
                        fence();
                        return std::nullopt;
                    }
                    const auto lane = output_lane(role);
                    if (lane && !loan_.begin_duplicate_close(*lane, s.raw)) {
                        fence(); // parent reserve retained, no actual close action
                        return std::nullopt;
                    }
                    return issue(Kind::parent_duplicate, role, lane.value_or(capture::Lane::out), s.raw, 0U, 0U);
                }
                phase_ = Phase::writers;
            }
            if (phase_ == Phase::writers) {
                if (writer_index_ < reverse_lanes.size()) {
                    const auto lane = reverse_lanes[writer_index_];
                    const auto& original = view_.output[capture::index(lane)];
                    if (!can_issue() || !loan_.begin_writer_close(lane, original)) {
                        fence();
                        return std::nullopt;
                    }
                    return issue(Kind::capture_writer, parent::Role::count, lane, original.writer, 0U,
                                 original.writer_record);
                }
                if (loan_.verdict() != loan::Verdict::no_child_shape ||
                    !capture_idle(view_) ||
                    !capture_.child_outcome(view_.binding, capture::Child::no_child) ||
                    !capture_.stop_idle(capture::Lane::err) || !capture_.stop_idle(capture::Lane::out)) {
                    fence();
                    return std::nullopt;
                }
                phase_ = Phase::capture_storage;
            }
            if (phase_ == Phase::capture_storage) {
                if (capture_index_ < reverse_lanes.size()) {
                    const auto lane = reverse_lanes[capture_index_];
                    const auto h = view_.output[capture::index(lane)].capture;
                    if (!can_issue()) {
                        fence();
                        return std::nullopt;
                    }
                    if (capture_step_ == 0U) {
                        if (!capture_.begin_event_close(lane, h)) { fence(); return std::nullopt; }
                        return issue(Kind::capture_event, parent::Role::count, lane, h.event, 0U, 0U);
                    }
                    if (capture_step_ == 1U) {
                        if (!capture_.begin_pipe_close(lane, h)) { fence(); return std::nullopt; }
                        return issue(Kind::capture_server, parent::Role::count, lane, h.pipe, 0U, 0U);
                    }
                    if (capture_step_ != 2U || !capture_.storage_ready(lane, h)) {
                        fence();
                        return std::nullopt;
                    }
                    return issue(Kind::capture_storage, parent::Role::count, lane, h.overlapped, h.buffer, 0U);
                }
                const auto r = capture_.receipt();
                if (r.verdict != capture::Verdict::hold_known || !r.all_retired || r.capture_known ||
                    r.natural_terminal || r.both_eof || r.native || r.go) {
                    fence();
                    return std::nullopt;
                }
                phase_ = Phase::remaining;
            }
            if (phase_ == Phase::remaining) {
                const auto role = parent_.reverse_live();
                if (!role) {
                    if (!parent_.retired() || issued_ != known_ ||
                        loan_.verdict() != loan::Verdict::no_child_shape || any_unknown()) {
                        fence();
                        return std::nullopt;
                    }
                    phase_ = Phase::retired;
                    return std::nullopt;
                }
                // Remaining parent owns only query/events/stdin. No output
                // original or process/thread/child token can appear here.
                if (parent::ix(*role) < parent::ix(parent::Role::parent_token) ||
                    parent::ix(*role) > parent::ix(parent::Role::stdin_write) || !can_issue()) {
                    fence();
                    return std::nullopt;
                }
                const auto raw = parent_.observe(*role).raw;
                if (!parent_.begin_close(*role)) { fence(); return std::nullopt; }
                return issue(Kind::parent_remaining, *role, capture::Lane::out, raw, 0U, 0U);
            }
        }
        fence();
        return std::nullopt;
    }
    [[nodiscard]] constexpr bool finish(const Action& actual, bool known) noexcept {
        if (unknown() || phase_ == Phase::idle || phase_ == Phase::retired)
            return false;
        // Exact supplied result retained before any shape/refusal decision.
        // On unknown the pending reservation and received fact stay separate.
        observed_action_ = actual;
        observed_known_ = known;
        if (!pending_ || !same_view() || actual != *pending_ ||
            ((phase_ == Phase::duplicates || phase_ == Phase::writers) && !capture_idle(view_))) {
            fence();
            return false;
        }
        bool first = false, second = true;
        switch (actual.kind) {
        case Kind::parent_duplicate:
            first = parent_.finish_close(actual.role, known);
            if (const auto lane = output_lane(actual.role))
                second = loan_.finish_duplicate_close(*lane, known && first);
            break;
        case Kind::parent_remaining:
            first = parent_.finish_close(actual.role, known);
            break;
        case Kind::capture_writer:
            first = loan_.finish_writer_close(actual.lane, known);
            break;
        case Kind::capture_event:
            first = capture_.finish_event_close(actual.lane, view_.output[capture::index(actual.lane)].capture, known);
            break;
        case Kind::capture_server:
            first = capture_.finish_pipe_close(actual.lane, view_.output[capture::index(actual.lane)].capture, known);
            break;
        case Kind::capture_storage:
            first = capture_.retire_storage(actual.lane, view_.output[capture::index(actual.lane)].capture, known);
            break;
        }
        if (!known || !first || !second || any_unknown()) {
            fence();
            return false;
        }
        ++known_;
        pending_.reset();
        observed_action_.reset();
        observed_known_.reset();
        if (actual.kind == Kind::parent_duplicate)
            ++duplicate_index_;
        else if (actual.kind == Kind::capture_writer)
            ++writer_index_;
        else if (actual.kind == Kind::capture_event || actual.kind == Kind::capture_server ||
                 actual.kind == Kind::capture_storage) {
            ++capture_step_;
            if (capture_step_ == 3U) {
                capture_step_ = 0U;
                ++capture_index_;
            }
        }
        return true;
    }

  private:
    [[nodiscard]] constexpr bool any_unknown() const noexcept {
        return parent_.unknown() || loan_.unknown() || capture_.unknown();
    }
    [[nodiscard]] constexpr bool same_view() const noexcept {
        return !any_unknown() && parent_.capture_view_matches(view_) && loan_.preallocated_matches(view_);
    }
    constexpr void fence() noexcept { phase_ = Phase::unknown; }
    [[nodiscard]] constexpr bool can_issue() const noexcept {
        return !pending_ && issued_ == known_ && issued_ < maximum_actions;
    }
    [[nodiscard]] constexpr std::optional<Action> issue(Kind kind, parent::Role role, capture::Lane lane,
                                                        std::uint64_t raw, std::uint64_t second,
                                                        std::uint64_t owner_record) noexcept {
        if (!can_issue() || raw == 0U) {
            fence();
            return std::nullopt;
        }
        ++issued_;
        pending_ = Action{kind, role, lane, view_.binding, raw, second, owner_record, issued_};
        return pending_;
    }
    [[nodiscard]] static constexpr std::optional<capture::Lane> output_lane(parent::Role role) noexcept {
        if (role == parent::Role::stdout_child) return capture::Lane::out;
        if (role == parent::Role::stderr_child) return capture::Lane::err;
        return std::nullopt;
    }
    [[nodiscard]] constexpr bool attributes_valid(const loan::Preallocated& p, Attributes a) const noexcept {
        if (a.owner_record == 0U || (a.state != AttributeState::empty && a.state != AttributeState::retired_known) ||
            a.owner_record == p.process_record || a.owner_record == p.thread_record ||
            a.owner_record == p.deadline_record || a.owner_record == p.join_record)
            return false;
        for (const auto& l : p.output)
            if (a.owner_record == l.capture.pipe || a.owner_record == l.capture.event ||
                a.owner_record == l.capture.overlapped || a.owner_record == l.capture.buffer ||
                a.owner_record == l.writer || a.owner_record == l.writer_record)
                return false;
        for (std::size_t i = 0U; i < parent_.used(); ++i)
            if (a.owner_record == parent_.observe(static_cast<parent::Role>(i)).raw)
                return false;
        return true;
    }
    [[nodiscard]] constexpr bool known_parent_states() const noexcept {
        if (parent_.used() < parent::ix(parent::Role::ready_child) ||
            parent_.observe(parent::Role::parent_thread_check).state != parent::State::no_owner)
            return false;
        for (std::size_t i = 0U; i < parent::count; ++i) {
            const auto s = parent_.observe(static_cast<parent::Role>(i));
            if (i >= parent_.used()) {
                if (s.state != parent::State::empty || s.raw != 0U)
                    return false;
            } else if (s.state != parent::State::live && s.state != parent::State::no_owner &&
                       s.state != parent::State::closed) {
                return false;
            }
        }
        return parent_.observe(parent::Role::child_token).state == parent::State::empty &&
               parent_.observe(parent::Role::child_thread_check).state == parent::State::empty &&
               parent_.observe(parent::Role::parent_thread_repeat).state == parent::State::empty;
    }
    [[nodiscard]] constexpr bool exact_duplicates() const noexcept {
        for (const auto role : {parent::Role::stdout_child, parent::Role::stderr_child}) {
            const auto lane = output_lane(role);
            const auto a = parent_.observe(role);
            const auto b = loan_.duplicate(*lane);
            if (a.raw != b.raw)
                return false;
            const auto match = (a.state == parent::State::live && b.state == loan::SlotState::live) ||
                               (a.state == parent::State::empty && b.state == loan::SlotState::empty) ||
                               (a.state == parent::State::no_owner && b.state == loan::SlotState::no_owner) ||
                               (a.state == parent::State::closed && b.state == loan::SlotState::closed);
            if (!match)
                return false;
        }
        return true;
    }
    [[nodiscard]] constexpr bool exact_writers_live(const loan::Preallocated& p) const noexcept {
        for (std::size_t i = 0U; i < p.output.size(); ++i) {
            const auto w = loan_.writer(static_cast<capture::Lane>(i));
            if (w.state != loan::SlotState::live || w.raw != p.output[i].writer)
                return false;
        }
        return true;
    }
    [[nodiscard]] constexpr bool capture_idle(const loan::Preallocated& p) const noexcept {
        const auto receipt = capture_.receipt();
        if (capture_.halted() || capture_.unknown() || receipt.verdict != capture::Verdict::incomplete ||
            receipt.natural_terminal || receipt.all_retired || receipt.capture_known || receipt.native || receipt.go)
            return false;
        for (std::size_t i = 0U; i < p.output.size(); ++i) {
            const auto s = capture_.observe(static_cast<capture::Lane>(i));
            if (s.state != capture::State::idle || s.held != p.output[i].capture ||
                s.operation != 0U || s.bytes != 0U || s.pending_bytes != 0U ||
                s.eof || s.cancelled || s.overflow || s.zero_success)
                return false;
        }
        return true;
    }

    parent::Owners& parent_;
    loan::Controller& loan_;
    capture::Controller& capture_;
    loan::Preallocated view_{};
    Attributes attributes_{};
    Branch branch_{Branch::before_spawn};
    Phase phase_{Phase::idle};
    std::optional<Action> pending_{}, observed_action_{};
    std::optional<bool> observed_known_{};
    std::size_t issued_{}, known_{}, duplicate_index_{}, writer_index_{}, capture_index_{}, capture_step_{};
};
} // namespace flitzfs::p1_no_child_retire
