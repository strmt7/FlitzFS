#pragma once
// Original private native-shaped adapter for an exact, known-no-child
// retirement only. No constructor, entry point, acquisition, spawn, GO or
// runtime authorization is exposed. Unknown retains both immovable owners.
#ifndef _WIN32
#error Private native-shaped known-no-child adapter
#endif
#if !defined(FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY) || FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY != 1
#error Distinct test-only compile role required
#endif
#if !defined(FLITZ_P1_BORROW_PARENT_TEST_ONLY) || FLITZ_P1_BORROW_PARENT_TEST_ONLY != 1 || \
    !defined(FLITZ_P1_PARENT_CAPTURE_TEST_ONLY) || FLITZ_P1_PARENT_CAPTURE_TEST_ONLY != 1
#error Both independently scoped native-shaped donors required
#endif
#include "p1_ready_go_native_borrow_parent_preparation.hpp"
#include "p1_ready_go_parent_native_capture.hpp"
#include "p1_ready_go_no_child_retirement.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#if defined(FLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY) && FLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY == 1
#include <atomic>
#include <string_view>
#endif

namespace flitzfs::p1_parent_borrow_native {
namespace cap = flitzfs::p1_capture;
namespace retire = flitzfs::p1_no_child_retire;
using NativeCapture = flitzfs::p1_parent_launch::NativeLocalCapture;

class NativeBorrowAwareController {
  private:
    NativeBorrowAwareController() = default;
    ~NativeBorrowAwareController() = default; // no implicit native close
    NativeBorrowAwareController(const NativeBorrowAwareController&) = delete;
    NativeBorrowAwareController& operator=(const NativeBorrowAwareController&) = delete;
    NativeBorrowAwareController(NativeBorrowAwareController&&) = delete;
    NativeBorrowAwareController& operator=(NativeBorrowAwareController&&) = delete;

    using Parent = NativeParentPreparation;
    using Role = roles::Role;
    using Action = retire::Action;
    using Kind = retire::Kind;
    enum class Phase : unsigned char { idle, bound, retiring, retired, unknown };
    // These are preallocated stable identity records, NOT native process,
    // thread, attribute-list, or deadline owners. This source never acquires
    // any of those objects and has only the before-spawn branch.
    struct DirectRecord {
        std::uint64_t raw{};
    };
    struct DeadlineRecord {
        std::uint64_t generation{};
    };
    struct JoinRecord {
        std::uint64_t generation{};
    };
    struct AttributeRecord {
        retire::AttributeState state{retire::AttributeState::empty};
    };

    template <typename T>
    static std::uint64_t address(const T* p) noexcept {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(p));
    }
    [[nodiscard]] bool fenced() const noexcept {
        return phase_ == Phase::unknown || parent_.unknown() ||
               capture_.unknown() || scheduler_.unknown();
    }
    bool fence() noexcept {
        phase_ = Phase::unknown;
        parent_.fence();
        capture_.fence();
        return false;
    }
    [[nodiscard]] bool on_same_thread() const noexcept {
        return parent_.thread_ == capture_.thread_ &&
               parent_.on_thread() && capture_.on_thread();
    }
    [[nodiscard]] bool attribute_empty() const noexcept {
        return attributes_.state == retire::AttributeState::empty &&
               process_.raw == 0U && thread_.raw == 0U &&
               !capture_.join_;
    }
    [[nodiscard]] bool exact_idle(const NativeCapture::Pipe& p,
                                  cap::Lane lane) const noexcept {
        if (!cap::valid(lane))
            return false;
        const auto m = capture_.model_.observe(lane);
        return capture_.exact_live_capture(p) && p.connect_attempted &&
               !p.connect_pending && !p.request && !p.poll_exhausted && p.used == 0U &&
               p.writer.state == NativeCapture::OwnerState::live &&
               NativeCapture::usable(p.writer.raw) &&
               m.state == cap::State::idle && m.held == p.identity &&
               m.operation == 0U && m.bytes == 0U && m.pending_bytes == 0U &&
               !m.eof && !m.cancelled && !m.overflow && !m.zero_success;
    }
    [[nodiscard]] bool exact_join_view(loan::Preallocated& view) const noexcept {
        // Called only for a separately already-qualified capture and parent
        // prefix. The typed record originates from the SAME immovable actual
        // owners, not raw handles supplied by an outside caller.
        if (fenced() || parent_.phase_ != Parent::Phase::prefix_known ||
            capture_.phase_ != NativeCapture::Phase::qualified ||
            !parent_.witness_ || !on_same_thread() || !attribute_empty() ||
            capture_.parent_ != *parent_.witness_ ||
            capture_.binding_.event_generation != parent_.generation_ ||
            capture_.binding_.process_owner != address(&process_) ||
            capture_.thread_token_.state != NativeCapture::OwnerState::no_owner ||
            capture_.thread_token_.raw != nullptr ||
            !cleared(capture_.parent_token_) ||
            capture_.model_.halted())
            return false;
        view.binding = capture_.binding_;
        view.process_record = address(&process_);
        view.thread_record = address(&thread_);
        view.deadline_record = address(&deadline_);
        view.join_record = address(&join_);
        for (std::size_t i = 0U; i < capture_.lanes_.size(); ++i) {
            const auto& p = capture_.lanes_[i];
            if (!exact_idle(p, static_cast<cap::Lane>(i)))
                return false;
            view.output[i] = {p.identity, NativeCapture::raw(p.writer.raw), address(&p.writer)};
        }
        // Parent preparation separately rejects the extra capture-owner
        // record against all prefix/raw/stable IDs; the empty attribute
        // record has independent identity and no native allocation.
        if (!loan::shape(view) || address(&attributes_) == address(&capture_) ||
            address(&attributes_) == view.process_record ||
            address(&attributes_) == view.thread_record ||
            address(&attributes_) == view.deadline_record ||
            address(&attributes_) == view.join_record)
            return false;
        for (const auto& lane : view.output)
            if (address(&attributes_) == lane.capture.pipe ||
                address(&attributes_) == lane.capture.event ||
                address(&attributes_) == lane.capture.overlapped ||
                address(&attributes_) == lane.capture.buffer ||
                address(&attributes_) == lane.writer ||
                address(&attributes_) == lane.writer_record)
                return false;
        return true;
    }
    [[nodiscard]] bool bind_already_qualified() noexcept {
        if (phase_ != Phase::idle || bind_attempted_ || fenced())
            return false;
        bind_attempted_ = true;
        // Preallocate/retain the view before all later admission decisions.
        view_.emplace();
        if (!exact_join_view(*view_))
            return fence();
        Parent::CaptureView supplied{*view_, *parent_.witness_,
                                     reinterpret_cast<std::uintptr_t>(&capture_)};
        // This is the existing borrow-only admission, not a transfer of an
        // original capture handle or creation of an inherited duplicate.
        if (!parent_.bind_capture_view(supplied))
            return fence();
        if (!parent_.view_ || parent_.view_->preallocated != *view_ ||
            parent_.view_->capture_owner_record != reinterpret_cast<std::uintptr_t>(&capture_) ||
            !parent_.owners_.capture_view_matches(*view_) ||
            !parent_.loan_.preallocated_matches(*view_))
            return fence();
        phase_ = Phase::bound;
        return true;
    }

    [[nodiscard]] bool same_join() const noexcept {
        return view_ && parent_.view_ && parent_.witness_ &&
               parent_.view_->preallocated == *view_ &&
               parent_.view_->parent == *parent_.witness_ &&
               parent_.view_->capture_owner_record == reinterpret_cast<std::uintptr_t>(&capture_) &&
               capture_.parent_ == *parent_.witness_ &&
               capture_.binding_ == view_->binding &&
               capture_.binding_.process_owner == address(&process_) &&
               parent_.generation_ == view_->binding.event_generation &&
               parent_.owners_.capture_view_matches(*view_) &&
               parent_.loan_.preallocated_matches(*view_) &&
               attribute_empty();
    }
    [[nodiscard]] static bool duplicate_role(Role r) noexcept {
        for (const auto q : retire::duplicate_reverse)
            if (q == r)
                return true;
        return false;
    }
    [[nodiscard]] static bool remaining_role(Role r) noexcept {
        return roles::ix(r) >= roles::ix(Role::parent_token) &&
               roles::ix(r) <= roles::ix(Role::stdin_write);
    }
    [[nodiscard]] static bool matches(const NativeCapture::Owner& o,
                                      std::uint64_t raw) noexcept {
        return o.state == NativeCapture::OwnerState::live &&
               NativeCapture::usable(o.raw) && NativeCapture::raw(o.raw) == raw;
    }
    [[nodiscard]] static bool cleared(const NativeCapture::Owner& o) noexcept {
        return o.state == NativeCapture::OwnerState::retired && o.raw == nullptr;
    }
    [[nodiscard]] bool exact_lane(const NativeCapture::Pipe& p, cap::Lane lane) const noexcept {
        const auto& expected = view_->output[cap::index(lane)];
        return p.identity == expected.capture &&
               address(&p.operation) == expected.capture.overlapped &&
               address(p.buffer.data()) == expected.capture.buffer &&
               address(&p.writer) == expected.writer_record &&
               p.connect_attempted && p.connected && !p.connect_pending &&
               !p.poll_exhausted && !p.request && p.used == 0U;
    }

    // One explicit action from the retained pure scheduler. An absent result
    // means NO action issued by this adapter (exact precondition mismatch).
    // A present false is an attempted action whose terminal close is unknown.
    // The adapter retains the exact scheduler action and actual observation
    // separately until BOTH native-side and pure-side retirement are known.
    [[nodiscard]] std::optional<bool> parent_close(const Action& a) noexcept {
        if (a.second != 0U || a.owner_record != 0U ||
            (a.kind == Kind::parent_duplicate && !duplicate_role(a.role)) ||
            (a.kind == Kind::parent_remaining && !remaining_role(a.role)))
            return std::nullopt;
        const auto slot = parent_.owners_.observe(a.role);
        if (slot.state != roles::State::close_attempted ||
            slot.raw != a.raw || !loan::raw_handle(slot.raw))
            return std::nullopt;
        // The parent graph alone owns this duplicate/prefix handle. The
        // scheduler has already reserved exact owner closure. Never call
        // parent_.close_parent(), which would reserve it a second time.
        if (a.role == Role::stdout_child || a.role == Role::stderr_child) {
            const auto lane = a.role == Role::stdout_child ? cap::Lane::out : cap::Lane::err;
            const auto duplicate = parent_.loan_.duplicate(lane);
            if (a.kind != Kind::parent_duplicate || a.lane != lane ||
                duplicate.state != loan::SlotState::close_attempted ||
                duplicate.raw != slot.raw)
                return std::nullopt;
        } else if (a.lane != cap::Lane::out) {
            return std::nullopt;
        }
        action_attempted_ = true;
        const auto closed = CloseHandle(Parent::handle(slot.raw));
        const auto known = closed != FALSE;
        observed_result_ = known;
        return known;
    }

    [[nodiscard]] std::optional<bool> capture_close(NativeCapture::Owner& o,
                                                    std::uint64_t raw) noexcept {
        if (!matches(o, raw))
            return std::nullopt;
        const auto value = o.raw;
        // Capture owner, not parent, performs this exact reserved action.
        // Its established primitive retains unknown raw and clears only a
        // known native close. A precondition refusal is NOT a native result.
        action_attempted_ = true;
        const bool ok = capture_.closed(o);
        if (ok && cleared(o)) {
            observed_result_ = true;
            return true;
        }
        if (!ok && o.state == NativeCapture::OwnerState::unknown && o.raw == value) {
            observed_result_ = false;
            return false;
        }
        return std::nullopt;
    }
    [[nodiscard]] std::optional<bool> capture_action(const Action& a) noexcept {
        if (a.role != Role::count || !cap::valid(a.lane) ||
            !view_ || a.binding != view_->binding)
            return std::nullopt;
        const auto i = cap::index(a.lane);
        auto& p = capture_.lanes_[i];
        const auto& expected = view_->output[i];
        if (!exact_lane(p, a.lane) || storage_done_[i])
            return std::nullopt;
        const auto model = capture_.model_.observe(a.lane);
        if (model.held != expected.capture || model.operation != 0U ||
            model.bytes != 0U || model.pending_bytes != 0U || model.eof ||
            model.cancelled || model.overflow || model.zero_success)
            return std::nullopt;
        if (a.kind == Kind::capture_writer) {
            const auto w = parent_.loan_.writer(a.lane);
            if (a.owner_record != expected.writer_record || a.raw != expected.writer ||
                a.second != 0U || w.state != loan::SlotState::close_attempted ||
                w.raw != a.raw || model.state != cap::State::idle ||
                !capture_.exact_live_capture(p))
                return std::nullopt;
            return capture_close(p.writer, a.raw);
        }
        if (a.owner_record != 0U || !cleared(p.writer))
            return std::nullopt;
        if (a.kind == Kind::capture_event) {
            if (a.second != 0U || a.raw != expected.capture.event ||
                model.state != cap::State::event_attempted ||
                !capture_.exact_live_capture(p))
                return std::nullopt;
            return capture_close(p.event, a.raw);
        }
        if (a.kind == Kind::capture_server) {
            if (a.second != 0U || a.raw != expected.capture.pipe ||
                model.state != cap::State::pipe_attempted || !cleared(p.event))
                return std::nullopt;
            return capture_close(p.server, a.raw);
        }
        if (a.kind != Kind::capture_storage || a.raw != expected.capture.overlapped ||
            a.second != expected.capture.buffer || model.state != cap::State::pipe_retired ||
            !cleared(p.event) || !cleared(p.server) ||
            !capture_.model_.storage_ready(a.lane, expected.capture))
            return std::nullopt;
        // No API call or release of embedded memory. Both capture handles
        // and the writer are already known closed; no operation exists.
        action_attempted_ = true;
        p.operation = OVERLAPPED{};
        p.buffer.fill(0U);
        observed_result_ = true;
        return true;
    }
    [[nodiscard]] std::optional<bool> perform(const Action& a) noexcept {
        if (phase_ != Phase::retiring || fenced() || !on_same_thread() ||
            !same_join() || !active_ || a != *active_ || action_attempted_ ||
            observed_result_ || scheduler_.pending() != active_ ||
            a.binding != view_->binding || a.ordinal == 0U ||
            a.ordinal != scheduler_.receipt().issued || a.raw == 0U)
            return std::nullopt;
        if (a.kind == Kind::parent_duplicate || a.kind == Kind::parent_remaining)
            return parent_close(a);
        return capture_action(a);
    }
    [[nodiscard]] bool final_shape() const noexcept {
        const auto r = scheduler_.receipt();
        if (fenced() || active_ || observed_result_ || action_attempted_ ||
            !same_join() || !parent_.owners_.retired() ||
            parent_.loan_.verdict() != loan::Verdict::no_child_shape ||
            !r.no_child_known || !r.all_retired || r.unknown || r.native || r.go ||
            r.issued != r.known || r.issued > retire::maximum_actions ||
            !storage_done_[0] || !storage_done_[1])
            return false;
        const auto c = capture_.model_.receipt();
        if (c.verdict != cap::Verdict::hold_known || !c.all_retired ||
            c.natural_terminal || c.both_eof || c.capture_known || c.native || c.go)
            return false;
        for (std::size_t i = 0U; i < capture_.lanes_.size(); ++i) {
            const auto& p = capture_.lanes_[i];
            if (!exact_lane(p, static_cast<cap::Lane>(i)) ||
                !cleared(p.writer) || !cleared(p.event) || !cleared(p.server) ||
                p.operation.Internal != 0U || p.operation.InternalHigh != 0U ||
                p.operation.hEvent != nullptr ||
                !std::ranges::all_of(p.buffer, [](unsigned char ch) { return ch == 0U; }))
                return false;
        }
        return true;
    }

    [[nodiscard]] bool retire_known_before_spawn() noexcept {
        if (phase_ != Phase::bound || retire_attempted_ || fenced())
            return false;
        retire_attempted_ = true;
        // No actual attribute-list construction or child attempt in this
        // cohort. The pure scheduler alone admits the known-before-spawn
        // branch from all three same-view graphs. Known-create-failure and
        // any child result remain intentionally inaccessible here.
        if (!on_same_thread() || !same_join() ||
            (parent_.phase_ != Parent::Phase::borrowed &&
             parent_.phase_ != Parent::Phase::list_shape &&
             parent_.phase_ != Parent::Phase::hold) ||
            capture_.phase_ != NativeCapture::Phase::qualified ||
            !scheduler_.start(*view_, {address(&attributes_), attributes_.state},
                              retire::Branch::before_spawn))
            return fence();
        phase_ = Phase::retiring;
        for (std::size_t i = 0U; i <= retire::maximum_actions; ++i) {
            // Reserve exactly once. The last pass may only join terminal
            // metadata; no unbounded retry, automatic rollback or successor.
            const auto action = scheduler_.reserve_next();
            if (!action) {
                if (!final_shape())
                    return fence();
                parent_.phase_ = Parent::Phase::retired;
                capture_.phase_ = NativeCapture::Phase::retired;
                phase_ = Phase::retired;
                return true;
            }
            if (active_ || action_attempted_ || observed_result_)
                return fence();
            active_ = *action; // retain exact pre-reserved action before API
            if (i == retire::maximum_actions)
                return fence();
            const auto result = perform(*active_);
            if (!result || !observed_result_ || *result != *observed_result_)
                return fence(); // no fabricated return and no later close
            const bool joined = scheduler_.finish(*active_, *result);
            if (!joined || !*result || fenced())
                return fence();
            if (active_->kind == Kind::capture_storage)
                storage_done_[cap::index(active_->lane)] = true;
            active_.reset();
            observed_result_.reset();
            action_attempted_ = false;
        }
        return fence();
    }

#if defined(FLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY) && FLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY == 1
  public:
    enum class GatewayOutcome : unsigned char {
        input_refused, repeated_refused, known_hold, known_no_child, owner_unknown
    };
    enum class GatewayPhase : unsigned char { input, prefix, capture, borrow, duplicates, retirement };
    struct GatewayReceipt {
        GatewayOutcome outcome{GatewayOutcome::input_refused};
        GatewayPhase phase{GatewayPhase::input};
        bool attempted{}, all_retired{}, owner_unknown{};
        std::size_t scheduler_issued{}, scheduler_known{};
        // This distinct gateway has no process, attribute-list, GO, file,
        // driver, mount, provider or ordinary product entry point.
        bool child_attempted{}, attributes_attempted{}, go{};
    };
    // Only the explicit separately compiled test-only source can see this
    // entry. Static immovable storage survives an unknown until the fresh
    // ephemeral process naturally terminates. No explicit cleanup or raw-owner
    // discard follows an unknown; no operating-system cleanup claim is made.
    // The one-shot reservation precedes input validation. No outside raw
    // handle, address, path, token or capture authority is accepted.
    [[nodiscard]] static GatewayReceipt run_no_child_gateway_r0(
        std::uint64_t generation, std::wstring_view suffix) noexcept {
        static std::atomic_flag consumed = ATOMIC_FLAG_INIT;
        if (consumed.test_and_set(std::memory_order_acq_rel))
            return {GatewayOutcome::repeated_refused, GatewayPhase::input};
        if (generation == 0U || !flitzfs::p1_pipe_shape::event_suffix(suffix))
            return {GatewayOutcome::input_refused, GatewayPhase::input};
        static NativeBorrowAwareController retained{};
        return retained.gateway_no_child_r0(generation, suffix);
    }

  private:
    [[nodiscard]] GatewayReceipt gateway_unknown(GatewayPhase at) noexcept {
        (void)fence(); // both original owners remain in static retained storage
        const auto row = scheduler_.receipt();
        return {GatewayOutcome::owner_unknown, at, true, false, true, row.issued, row.known};
    }

    [[nodiscard]] GatewayReceipt gateway_known_prefix_hold() noexcept {
        // Only a known parent-only failure before any capture acquisition or
        // supplied view. The existing reverse owner path is authoritative.
        if (fenced() || parent_.phase_ != Parent::Phase::hold ||
            capture_.phase_ != NativeCapture::Phase::idle ||
            parent_.view_ || parent_.capture_attempted_ ||
            !parent_.retire_failed_prefix_without_capture())
            return gateway_unknown(GatewayPhase::prefix);
        return {GatewayOutcome::known_hold, GatewayPhase::prefix, true, true, false};
    }

    [[nodiscard]] GatewayReceipt gateway_known_capture_hold() noexcept {
        // No supplied view exists yet. The capture owner must retire its own
        // failed setup known before the parent-only prefix can retire. Pending
        // connect or unknown terminal is never converted into a known hold.
        if (fenced() || parent_.phase_ != Parent::Phase::prefix_known ||
            capture_.phase_ != NativeCapture::Phase::hold_known ||
            parent_.view_ || parent_.capture_attempted_ || !parent_.repeat_standard() ||
            !capture_.retire_setup_failure())
            return gateway_unknown(GatewayPhase::capture);
        (void)parent_.hold();
        if (parent_.phase_ != Parent::Phase::hold ||
            !parent_.retire_failed_prefix_without_capture())
            return gateway_unknown(GatewayPhase::capture);
        return {GatewayOutcome::known_hold, GatewayPhase::capture, true, true, false};
    }

    [[nodiscard]] GatewayReceipt gateway_retire_r0(bool prepared) noexcept {
        // A known duplicate refusal can use the existing exact before-spawn
        // scheduler only with the same bound view and fresh standard token.
        // An observation failure or unexpected phase does not justify closing
        // later owners or entering another action.
        const auto at = prepared ? GatewayPhase::retirement : GatewayPhase::duplicates;
        const auto expected = prepared ? Parent::Phase::list_shape : Parent::Phase::hold;
        if (fenced() || parent_.phase_ != expected || !same_join() ||
            !parent_.repeat_standard() || !retire_known_before_spawn())
            return gateway_unknown(at);
        const auto row = scheduler_.receipt();
        if (phase_ != Phase::retired || fenced() || !row.no_child_known || !row.all_retired ||
            row.unknown || row.native || row.go || row.issued != row.known ||
            row.issued > retire::maximum_actions || (prepared && row.issued != 16U))
            return gateway_unknown(GatewayPhase::retirement);
        return {prepared ? GatewayOutcome::known_no_child : GatewayOutcome::known_hold,
                at, true, true, false, row.issued, row.known};
    }

    [[nodiscard]] GatewayReceipt gateway_no_child_r0(
        std::uint64_t generation, std::wstring_view suffix) noexcept {
        // Parent first observes the exact unchanged Default-only non-elevated
        // token. No token change, alternate host, fallback or child launch.
        if (phase_ != Phase::idle || fenced() || !attribute_empty())
            return gateway_unknown(GatewayPhase::prefix);
        if (!parent_.prepare_prefix(generation))
            return gateway_known_prefix_hold();
        if (!parent_.witness_ || !parent_.repeat_standard() ||
            parent_.phase_ != Parent::Phase::prefix_known)
            return gateway_unknown(GatewayPhase::prefix);
        const NativeCapture::Setup setup{
            cap::Binding{generation, address(&process_)}, *parent_.witness_, suffix};
        // Actual capture owns its own two original writers and servers. We
        // borrow the exact same preallocated IDs, never create another pipe
        // owner or instantiate the older separate launcher.
        if (!capture_.prepare(setup))
            return gateway_known_capture_hold();
        if (!bind_already_qualified())
            return gateway_unknown(GatewayPhase::borrow);
        const auto prepared = parent_.prepare_duplicates();
        return gateway_retire_r0(prepared);
    }
#endif

    // All acquisition/real authority remains absent. These members exist
    // together for source-shaped compile and owner-retirement review only.
    // No constructible public controller, process, runtime, GO, release, or
    // automatic cleanup path is reachable from this cohort.
    Parent parent_{};
    NativeCapture capture_{};
    DirectRecord process_{}, thread_{};
    DeadlineRecord deadline_{};
    JoinRecord join_{};
    AttributeRecord attributes_{};
    retire::Controller scheduler_{parent_.owners_, parent_.loan_, capture_.model_};
    std::optional<loan::Preallocated> view_{};
    std::optional<Action> active_{};
    std::optional<bool> observed_result_{};
    std::array<bool, 2> storage_done_{};
    bool bind_attempted_{}, retire_attempted_{}, action_attempted_{};
    Phase phase_{Phase::idle};
};
} // namespace flitzfs::p1_parent_borrow_native
