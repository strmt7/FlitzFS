#pragma once
// Original finite, invented restore side-effect evidence model only.
// No OS, filesystem, native handles, or actual mutation authority.
// All values are primitive fake evidence from a separately trusted fixture.
// A copied receipt is historical data, never authority to retry, delete, or
// initiate a successor. Real adapters must retain actual owners/return sites.

#include <array>
#include <cstddef>
#include <cstdint>

namespace flitz::fs::research::restore_publication {

using Id = std::uint64_t;
using Digest = std::array<std::uint8_t, 32>;
using Logical = std::array<std::uint8_t, 16>;

struct Ticket {
    Id ticket{};
    Id attempt{};
    Digest commit{};
    Digest logical_digest{};
    Logical logical{};
    [[nodiscard]] bool operator==(const Ticket&) const noexcept = default;
};

struct Slots {
    Id parent{};
    Id temporary{};
    Id target{};
    Id writer{};
    Id cold{};
    Id token{};
    [[nodiscard]] bool operator==(const Slots&) const noexcept = default;
};

struct Basis {
    Ticket ticket{};
    Slots slots{};
    Id event{};
    Id parent_volume{};
    Id parent_file{};
    [[nodiscard]] bool operator==(const Basis&) const noexcept = default;
};

struct Identity {
    Id volume{};
    Id file{};
    [[nodiscard]] bool operator==(const Identity&) const noexcept = default;
};

enum class Water : std::uint8_t {
    no_rename_call,
    call_entered_unknown,
    returned_failure_no_success,
    success_returned,
    held_destination_verified,
    complete_known
};
enum class State : std::uint8_t {
    fresh, bound, writer_ready, call_pending, post_pending, verified,
    final_ready, retiring, hold_known, hold_unknown, child_complete
};
enum class Role : std::uint8_t { cold, writer, parent, token };
enum class Returned : std::uint8_t { missing, failure, success };
enum class Observation : std::uint8_t { absent, exact, other_or_unknown };
enum class Observed : std::uint8_t { refused, observed_absent, matches_current, other_or_unknown };
enum class External : std::uint8_t { unknown, complete_known };

struct WriterWitness {
    Basis basis{};
    Id owner{};
    Identity identity{};
    Logical bytes{};
    bool acquired_known{};
    bool quality_known{};
    bool private_parent{};
    bool create_new_owned{};
    bool no_replace{};
};

struct RenameRequest {
    Basis basis{};
    Id owner{};
    Identity identity{};
    bool no_replace{};
};

struct ReturnWitness {
    RenameRequest request{};
    Returned returned{Returned::missing};
    bool immediate_error{};
    std::uint32_t error{};
};

struct PostWitness {
    Basis basis{};
    Id writer_owner{};
    Id cold_owner{};
    Identity writer_id{};
    Identity cold_id{};
    Logical bytes{};
    bool writer_live{};
    bool cold_acquired{};
    bool owner_known{};
    bool exact_final_name{};
    bool private_acl{};
    bool full_read_twice_eof{};
};

struct FinalWitness {
    Basis basis{};
    bool parent_repeat{};
    bool token_repeat{};
    bool owner_known{};
};

struct RetirementRequest {
    Basis basis{};
    Role role{};
    Id owner{};
    [[nodiscard]] bool operator==(const RetirementRequest&) const noexcept = default;
};
struct Retirement {
    RetirementRequest request{};
    bool returned_known{};
};

struct Snapshot {
    Basis basis{};
    Water water{Water::no_rename_call};
    State state{State::fresh};
    std::size_t issued{};
    std::size_t retire_attempts{};
    bool known_retirement{};
    bool temporary_may_remain{};
    bool retirement_pending{};
};

struct Reconciliation {
    Basis basis{};
    Id independent_event{};
    bool separately_authorized{};
    bool read_only{};
    bool exact_owners_known_retired{};
    Observation result{Observation::other_or_unknown};
    Identity current{};
    Logical bytes{};
};

struct Reconciled {
    Observed result{Observed::refused};
    bool matched_returned_identity{};
};

struct Transport {
    Basis basis{};
    Snapshot child{};
    bool actual_process_bound{};
    bool natural{};
    int exit_code{};
    bool stdout_eof{};
    bool stderr_eof{};
    bool owners_known_retired{};
    bool exact_receipt{};
};

[[nodiscard]] inline bool nonzero(const Digest& digest) noexcept {
    for (auto v : digest) {
        if (v != 0U) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] inline bool valid(const Basis& b) noexcept {
    const std::array<Id, 6> slots{
        b.slots.parent, b.slots.temporary, b.slots.target,
        b.slots.writer, b.slots.cold, b.slots.token
    };
    if (b.ticket.ticket == 0U || b.ticket.attempt == 0U || b.event == 0U ||
        b.parent_volume == 0U || b.parent_file == 0U ||
        !nonzero(b.ticket.commit) || !nonzero(b.ticket.logical_digest)) {
        return false;
    }
    for (std::size_t i = 0; i < slots.size(); ++i) {
        if (slots[i] == 0U) {
            return false;
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (slots[i] == slots[j]) {
                return false;
            }
        }
    }
    return true;
}

class Controller final {
  public:
    explicit Controller(const Basis& expected) noexcept : expected_(expected) {}
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;
    Controller(Controller&&) = delete;
    Controller& operator=(Controller&&) = delete;

    [[nodiscard]] Snapshot snapshot() const noexcept {
        return {expected_, water_, state_, issued_, retire_attempts_,
                all_retired(), temporary_may_remain_, retirement_pending_};
    }

    [[nodiscard]] bool begin(const Basis& actual) noexcept {
        if (state_ != State::fresh) {
            return refuse();
        }
        if (!valid(expected_) || actual != expected_) {
            return refuse();
        }
        bound_ = true;
        live_[index(Role::parent)] = true;
        live_[index(Role::token)] = true;
        state_ = State::bound;
        return true;
    }

    [[nodiscard]] bool writer_ready(const WriterWitness& w) noexcept {
        if (state_ != State::bound) {
            return refuse();
        }
        // The acquired fake owner observation is retained before all later
        // predicates. An unknown/aliased acquisition prevents further action.
        writer_ = w;
        temporary_may_remain_ = true; // possible side effect before any predicate
        if (!w.acquired_known || w.basis != expected_ || w.owner == 0U ||
            w.owner != expected_.slots.writer) {
            return unknown();
        }
        live_[index(Role::writer)] = true;
        if (!w.quality_known || !w.private_parent ||
            !w.create_new_owned || !w.no_replace ||
            w.identity.volume != expected_.parent_volume ||
            w.identity.file == 0U || w.identity.file == expected_.parent_file ||
            w.bytes != expected_.ticket.logical) {
            return refuse();
        }
        state_ = State::writer_ready;
        return true;
    }

    [[nodiscard]] bool issue(const RenameRequest& r) noexcept {
        if (state_ != State::writer_ready || issued_ != 0U) {
            return refuse();
        }
        if (r.basis != expected_ || r.owner != writer_.owner ||
            r.identity != writer_.identity || !r.no_replace) {
            return refuse();
        }
        request_ = r;
        ++issued_;
        // The call-entered marker precedes any possible result observation.
        water_ = Water::call_entered_unknown;
        state_ = State::call_pending;
        return true;
    }

    [[nodiscard]] bool observe_return(const ReturnWitness& r) noexcept {
        if (state_ != State::call_pending) {
            return refuse();
        }
        return_ = r;
        if (r.request.basis != request_.basis || r.request.owner != request_.owner ||
            r.request.identity != request_.identity || !r.request.no_replace) {
            return unknown();
        }
        if (r.returned == Returned::success && !r.immediate_error && r.error == 0U) {
            // A true return is high-water side effect evidence. No subsequent
            // metadata operation may erase it. No path-presence promise.
            water_ = Water::success_returned;
            state_ = State::post_pending;
            return true;
        }
        if (r.returned == Returned::failure && r.immediate_error && r.error != 0U) {
            water_ = Water::returned_failure_no_success;
            state_ = State::hold_known;
            return false;
        }
        return unknown();
    }

    [[nodiscard]] bool lose_return() noexcept {
        if (state_ != State::call_pending) {
            return refuse();
        }
        return unknown();
    }

    [[nodiscard]] bool observe_post(const PostWitness& p) noexcept {
        if (state_ != State::post_pending) {
            return refuse();
        }
        // Fake borrowed observation only. Real raw owner must be retained by
        // actual adapter before predicates. Unknown is never cleanup authority.
        post_ = p;
        if (!p.owner_known || !p.writer_live || p.basis != expected_ ||
            p.writer_owner != expected_.slots.writer ||
            p.writer_id != writer_.identity) {
            return unknown();
        }
        if (!p.cold_acquired) {
            // Known returned no-owner result is not an unknown live handle.
            return p.cold_owner == 0U ? refuse() : unknown();
        }
        if (p.cold_owner != expected_.slots.cold ||
            p.writer_owner == p.cold_owner) {
            return unknown();
        }
        live_[index(Role::cold)] = true;
        if (p.cold_id != writer_.identity || p.bytes != expected_.ticket.logical ||
            !p.exact_final_name || !p.private_acl || !p.full_read_twice_eof) {
            return refuse();
        }
        // Requires a simultaneous fake writer+read-only cold-owner identity
        // witness. Current legacy close/reopen cannot be assumed to provide it.
        water_ = Water::held_destination_verified;
        state_ = State::verified;
        return true;
    }

    [[nodiscard]] bool final_checks(const FinalWitness& f) noexcept {
        if (state_ != State::verified) {
            return refuse();
        }
        if (!f.owner_known) {
            return unknown();
        }
        if (f.basis != expected_ || !f.parent_repeat || !f.token_repeat) {
            return refuse();
        }
        final_checked_ = true;
        state_ = State::final_ready;
        return true;
    }

    // Exact externally delivered failure observation. Before rename, after a
    // true return, or after verification, preserve the high-water evidence.
    [[nodiscard]] bool fail_known() noexcept {
        if (state_ == State::call_pending) {
            return unknown();
        }
        return refuse();
    }
    [[nodiscard]] bool fail_unknown() noexcept {
        return unknown();
    }

    [[nodiscard]] bool reserve_retirement(const RetirementRequest& r) noexcept {
        if (retirement_pending_ ||
            (state_ != State::hold_known && state_ != State::final_ready &&
             state_ != State::retiring)) {
            return refuse();
        }
        if (r.basis != expected_ || !bound_) {
            return refuse();
        }
        std::size_t next = live_.size();
        for (std::size_t i = 0; i < live_.size(); ++i) {
            if (live_[i] && !retired_[i]) {
                next = i;
                break;
            }
        }
        if (next == live_.size() || index(r.role) != next ||
            r.owner != owner_for(r.role) || r.owner == 0U) {
            return refuse();
        }
        pending_retirement_ = r;
        retirement_pending_ = true;
        ++retire_attempts_; // exact reservation before the external close
        return true;
    }

    [[nodiscard]] bool observe_retirement(const Retirement& r) noexcept {
        // Preserve the first unknown raw return; a stale later observation
        // cannot overwrite that record. Retain the next exact return before
        // predicates; never infer or retry a false/missing/foreign result.
        if (state_ == State::hold_unknown || state_ == State::child_complete) {
            return false;
        }
        observed_retirement_ = r;
        if (!retirement_pending_ ||
            r.request != pending_retirement_ || !r.returned_known) {
            return unknown();
        }
        retired_[index(pending_retirement_.role)] = true;
        retirement_pending_ = false;
        if (state_ != State::hold_known) {
            state_ = State::retiring;
        }
        return true;
    }

    [[nodiscard]] bool lose_retirement() noexcept {
        return unknown();
    }

    [[nodiscard]] bool complete_child() noexcept {
        if (state_ != State::retiring || !all_retired() || !final_checked_ ||
            issued_ != 1U || water_ != Water::held_destination_verified) {
            return refuse();
        }
        water_ = Water::complete_known;
        state_ = State::child_complete;
        return true;
    }

    [[nodiscard]] Reconciled reconcile(const Reconciliation& r) noexcept {
        // No path operation happens here. A fresh, separately authorized
        // read-only observation is descriptive only, never historical authority.
        if (retirement_pending_) {
            static_cast<void>(unknown());
            return {};
        }
        if (state_ != State::hold_known || !all_retired() ||
            reconciliation_attempted_) {
            return {};
        }
        reconciliation_attempted_ = true;
        if (r.basis != expected_ || r.independent_event == 0U ||
            r.independent_event == expected_.event || !r.separately_authorized ||
            !r.read_only || !r.exact_owners_known_retired) {
            return {};
        }
        if (r.result == Observation::absent && r.current == Identity{}) {
            return {Observed::observed_absent, false};
        }
        if (r.result == Observation::exact && r.current.volume == expected_.parent_volume &&
            r.current.file != 0U && r.current.file != expected_.parent_file &&
            r.bytes == expected_.ticket.logical) {
            const bool had_success = water_ == Water::success_returned ||
                                     water_ == Water::held_destination_verified;
            return {Observed::matches_current,
                    had_success && r.current == writer_.identity};
        }
        return {Observed::other_or_unknown, false};
    }

  private:
    [[nodiscard]] static std::size_t index(Role r) noexcept {
        return static_cast<std::size_t>(r);
    }
    [[nodiscard]] Id owner_for(Role r) const noexcept {
        switch (r) {
            case Role::cold: return expected_.slots.cold;
            case Role::writer: return expected_.slots.writer;
            case Role::parent: return expected_.slots.parent;
            case Role::token: return expected_.slots.token;
        }
        return 0U;
    }
    [[nodiscard]] bool all_retired() const noexcept {
        if (!bound_ || state_ == State::hold_unknown || retirement_pending_) {
            return false;
        }
        for (std::size_t i = 0; i < live_.size(); ++i) {
            if (live_[i] && !retired_[i]) {
                return false;
            }
        }
        return true;
    }
    [[nodiscard]] bool refuse() noexcept {
        // Do not downgrade any already observed success, verification or
        // unknown. A duplicate after a completed local command is refused
        // without changing the historical completed receipt.
        if (state_ != State::hold_unknown && state_ != State::child_complete) {
            if (state_ == State::call_pending || retirement_pending_) {
                state_ = State::hold_unknown;
            } else {
                state_ = State::hold_known;
            }
        }
        return false;
    }
    [[nodiscard]] bool unknown() noexcept {
        if (state_ != State::child_complete) {
            state_ = State::hold_unknown;
        }
        return false;
    }

    Basis expected_{};
    State state_{State::fresh};
    Water water_{Water::no_rename_call};
    WriterWitness writer_{};
    RenameRequest request_{};
    ReturnWitness return_{};
    PostWitness post_{};
    RetirementRequest pending_retirement_{};
    Retirement observed_retirement_{};
    std::array<bool, 4> live_{};
    std::array<bool, 4> retired_{};
    std::size_t issued_{};
    std::size_t retire_attempts_{};
    bool bound_{};
    bool temporary_may_remain_{};
    bool final_checked_{};
    bool reconciliation_attempted_{};
    bool retirement_pending_{};
};

[[nodiscard]] inline External external_complete(const Basis& expected,
                                                const Transport& t) noexcept {
    // All values are fake, from the independently qualified transport caller.
    // Generic HOLD, incomplete capture or foreign event never implies absence.
    if (!valid(expected) || t.basis != expected || t.child.basis != expected ||
        !t.actual_process_bound || !t.natural || t.exit_code != 0 ||
        !t.stdout_eof || !t.stderr_eof || !t.owners_known_retired ||
        !t.exact_receipt || t.child.state != State::child_complete ||
        t.child.water != Water::complete_known || t.child.issued != 1U ||
        t.child.retire_attempts != 4U || !t.child.known_retirement ||
        t.child.retirement_pending) {
        return External::unknown;
    }
    return External::complete_known;
}

}  // namespace flitz::fs::research::restore_publication
