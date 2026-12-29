#pragma once
// Original private native-shaped borrow-aware parent preparation.
// This source owns only the prefix parent handles and NEW child duplicates;
// capture originals are separate borrowed facts. No CreateProcess/GO path.
#ifndef _WIN32
#error Private native borrow-aware parent preparation
#endif
#if !defined(FLITZ_P1_BORROW_PARENT_TEST_ONLY) || FLITZ_P1_BORROW_PARENT_TEST_ONLY != 1
#error Distinct test-only compile role
#endif
#include "p1_ready_go_native_token.hpp"
#include "p1_ready_go_borrow_aware_parent_owners.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace flitzfs::p1_parent_borrow_native {
namespace roles = flitzfs::p1_borrow_parent;
namespace loan = flitzfs::p1_capture_join;
namespace tokens = flitzfs::p1_native_fixture;
class NativeBorrowAwareController; // no definition or invocation in this cohort

class NativeParentPreparation {
  private:
    friend class NativeBorrowAwareController;
    NativeParentPreparation() = default;
    ~NativeParentPreparation() = default; // immovable owner retained on any unknown
    NativeParentPreparation(const NativeParentPreparation&) = delete;
    NativeParentPreparation& operator=(const NativeParentPreparation&) = delete;
    NativeParentPreparation(NativeParentPreparation&&) = delete;
    NativeParentPreparation& operator=(NativeParentPreparation&&) = delete;
    using Role = roles::Role;
    enum class Phase : unsigned char { idle, prefix, prefix_known, borrowed, list_shape, hold, unknown, retired };
    struct CaptureView {
        // This typed record is intentionally not constructed here. The future
        // exact local capture controller must originate it from preheld actual
        // server/owner, same token/event, verified DACL and operation storage.
        loan::Preallocated preallocated{};
        tokens::Witness parent{};
        std::uintptr_t capture_owner_record{};
    };
    static_assert(sizeof(std::uintptr_t) == 8U);
    static constexpr DWORD stdin_buffer = 4096U;
    static std::uint64_t raw(HANDLE h) noexcept {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(h));
    }
    static HANDLE handle(std::uint64_t h) noexcept {
        return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(h));
    }
    [[nodiscard]] bool on_thread() const noexcept {
        return thread_ != 0U && GetCurrentThreadId() == thread_;
    }
    [[nodiscard]] bool unknown() const noexcept {
        return phase_ == Phase::unknown || owners_.unknown() || loan_.unknown();
    }
    void fence() noexcept { phase_ = Phase::unknown; }
    bool hold() noexcept {
        if (!unknown())
            phase_ = Phase::hold;
        else
            fence();
        return false;
    }
    [[nodiscard]] HANDLE live(Role role) const noexcept {
        const auto s = owners_.observe(role);
        return !unknown() && s.state == roles::State::live ? handle(s.raw) : nullptr;
    }
    [[nodiscard]] bool observe_flags(Role role, bool inherited) noexcept {
        const auto h = live(role);
        if (!h)
            return false;
        DWORD flags = 0U;
        const auto result = GetHandleInformation(h, &flags);
        if (!owners_.flags(role, result != FALSE, (flags & HANDLE_FLAG_INHERIT) != 0U)) {
            fence();
            return false;
        }
        // Known unexpected flags are refusal, not a way to make an owner valid.
        return flags == (inherited ? HANDLE_FLAG_INHERIT : 0U);
    }
    [[nodiscard]] bool close_parent(Role role) noexcept {
        // There is no enum value for any original capture pipe/writer/event or
        // storage in the parent owner roster. Output duplicate closing needs
        // the separate borrow controller and is deliberately absent here.
        if (role == Role::stdout_child || role == Role::stderr_child || !on_thread() || unknown())
            return false;
        const auto h = live(role);
        if (!h || !owners_.begin_close(role))
            return false;
        const auto result = CloseHandle(h);
        if (!owners_.finish_close(role, result != FALSE)) {
            fence();
            return false;
        }
        return true;
    }
    [[nodiscard]] bool no_thread_token() noexcept {
        if (!owners_.reserve(Role::parent_thread_check))
            return false;
        HANDLE value = nullptr;
        const auto result = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &value);
        const auto error = result == FALSE ? GetLastError() : ERROR_SUCCESS;
        // Exact immediate causal error read; retain raw before any successor.
        const auto bound = owners_.bind(Role::parent_thread_check, raw(value), result != FALSE);
        if (owners_.unknown()) {
            fence();
            return false;
        }
        if (bound)
            return hold(); // actual thread token, including identification, refused
        return result == FALSE && error == ERROR_NO_TOKEN &&
               owners_.observe(Role::parent_thread_check).state == roles::State::no_owner;
    }
    [[nodiscard]] bool own_token() noexcept {
        if (!owners_.reserve(Role::parent_token))
            return false;
        HANDLE value = nullptr;
        const auto result = OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &value);
        if (!owners_.bind(Role::parent_token, raw(value), result != FALSE))
            return hold();
        if (!observe_flags(Role::parent_token, false))
            return hold();
        witness_ = tokens::observe_standard(live(Role::parent_token));
        return witness_.has_value();
    }
    [[nodiscard]] bool repeat_standard() noexcept {
        if (!witness_ || !on_thread() || unknown() || !live(Role::parent_token))
            return false;
        const auto now = tokens::observe_standard(live(Role::parent_token));
        return now && *now == *witness_;
    }
    [[nodiscard]] bool own_event(Role role) noexcept {
        if (!owners_.reserve(role))
            return false;
        // Own private anonymous manual-reset, initially nonsignaled.
        const auto value = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!owners_.bind(role, raw(value), value != nullptr) || !observe_flags(role, false))
            return hold();
        const auto waited = WaitForSingleObject(live(role), 0U);
        if (waited == WAIT_TIMEOUT)
            return true;
        if (waited != WAIT_OBJECT_0)
            fence();
        return false;
    }
    [[nodiscard]] bool own_stdin_pair() noexcept {
        if (!owners_.reserve_pair(Role::stdin_read, Role::stdin_write))
            return false;
        HANDLE read = nullptr, write = nullptr;
        const auto result = CreatePipe(&read, &write, nullptr, stdin_buffer);
        // Both actual raw returns retained before any shape/refusal decision.
        if (!owners_.bind_pair(Role::stdin_read, Role::stdin_write, raw(read), raw(write), result != FALSE))
            return hold();
        return observe_flags(Role::stdin_read, false) && observe_flags(Role::stdin_write, false);
    }
    [[nodiscard]] bool prepare_prefix(std::uint64_t generation) noexcept {
        if (phase_ != Phase::idle || generation == 0U)
            return false;
        thread_ = GetCurrentThreadId();
        if (thread_ == 0U)
            return false;
        generation_ = generation;
        phase_ = Phase::prefix;
        if (!no_thread_token() || !own_token() || !own_event(Role::ready_parent) ||
            !own_event(Role::go_parent) || !own_stdin_pair())
            return hold();
        if (!repeat_standard() || owners_.used() != roles::ix(Role::ready_child))
            return hold();
        phase_ = Phase::prefix_known;
        return true;
    }
    [[nodiscard]] bool plain_writer(const loan::LaneOwner& lane) noexcept {
        if (!loan::raw_handle(lane.writer) || !loan::raw_handle(lane.capture.pipe) ||
            lane.writer == lane.capture.pipe)
            return false;
        const auto writer = handle(lane.writer);
        const auto server = handle(lane.capture.pipe);
        DWORD flags = 0U, server_flags = 0U;
        return GetHandleInformation(writer, &flags) != FALSE && flags == 0U &&
               GetHandleInformation(server, &server_flags) != FALSE && server_flags == 0U &&
               GetFileType(writer) == FILE_TYPE_PIPE && GetFileType(server) == FILE_TYPE_PIPE;
    }
    [[nodiscard]] bool distinct_capture_record(const CaptureView& source) const noexcept {
        const auto id = static_cast<std::uint64_t>(source.capture_owner_record);
        const auto& p = source.preallocated;
        if (id == 0U || id == p.process_record || id == p.thread_record ||
            id == p.deadline_record || id == p.join_record)
            return false;
        for (const auto& lane : p.output)
            if (id == lane.capture.pipe || id == lane.capture.event || id == lane.capture.overlapped ||
                id == lane.capture.buffer || id == lane.writer || id == lane.writer_record)
                return false;
        for (std::size_t i = 0U; i < owners_.used(); ++i)
            if (id == owners_.observe(static_cast<Role>(i)).raw)
                return false;
        return true;
    }
    [[nodiscard]] bool bind_capture_view(const CaptureView& supplied) noexcept {
        if (phase_ != Phase::prefix_known || capture_attempted_ || unknown() || !on_thread())
            return false;
        // A supplied capture owner may already retain native objects, even if
        // view admission later fails. Never use prefix-only cleanup after it.
        capture_attempted_ = true;
        view_ = supplied; // retain supplied typed metadata before any observation/refusal
        const auto& source = *view_;
        if (!repeat_standard() || !witness_ ||
            source.parent != *witness_ || source.preallocated.binding.event_generation != generation_ ||
            !distinct_capture_record(source) || !loan::shape(source.preallocated))
            return hold();
        // Owner records are stable IDs, not ownership transfers. Both typed
        // models must accept exact matching view before acquiring duplicates.
        if (!owners_.bind_capture_view(source.preallocated))
            return hold();
        if (!loan_.start(source.preallocated)) {
            fence();
            return false;
        }
        // Pure prefix alias admission in both models precedes any borrowed
        // raw handle metadata query, even a read-only one.
        if (!plain_writer(source.preallocated.output[0]) || !plain_writer(source.preallocated.output[1]))
            return hold();
        phase_ = Phase::borrowed;
        return true;
    }
    [[nodiscard]] bool duplicate_parent(Role source, Role dest, DWORD access, DWORD options) noexcept {
        if (phase_ != Phase::borrowed || unknown() || !on_thread() || !view_)
            return false;
        const auto h = live(source);
        if (!h || !owners_.reserve(dest))
            return false;
        HANDLE value = nullptr;
        const auto result = DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &value,
                                            access, TRUE, options);
        if (!owners_.bind(dest, raw(value), result != FALSE))
            return hold();
        // This extra stable capture owner record is outside the 16 IDs in
        // the pure Preallocated. Retain the actual new duplicate first.
        if (raw(value) == static_cast<std::uint64_t>(view_->capture_owner_record)) {
            fence();
            return false;
        }
        if (!observe_flags(dest, true))
            return hold();
        return true;
    }
    [[nodiscard]] bool duplicate_borrowed(loan::Lane lane) noexcept {
        if (phase_ != Phase::borrowed || unknown() || !on_thread() || !view_ ||
            !p1_capture::valid(lane))
            return false;
        const auto i = p1_capture::index(lane);
        const auto& original = view_->preallocated.output[i];
        const auto dest = lane == loan::Lane::out ? Role::stdout_child : Role::stderr_child;
        if (!plain_writer(original))
            return hold();
        if (!owners_.reserve(dest))
            return false;
        if (!loan_.reserve_duplicate(lane, original)) {
            // Parent owner reserved but cross-graph reservation not known.
            // No DuplicateHandle, close, rollback or successor.
            fence();
            return false;
        }
        HANDLE value = nullptr;
        const auto result = DuplicateHandle(GetCurrentProcess(), handle(original.writer),
                                            GetCurrentProcess(), &value, 0U, TRUE, DUPLICATE_SAME_ACCESS);
        // Retain actual new duplicate in the parent owner before any API.
        const auto parent_bound = owners_.bind(dest, raw(value), result != FALSE);
        if (!parent_bound) {
            (void)loan_.bind_duplicate(lane, raw(value), result != FALSE, false);
            return hold(); // raw unexpected/cross-graph alias => sticky unknown
        }
        // Extra capture owner record is not a native handle or one of the
        // 16 Preallocated IDs. Retain this unexpected raw in BOTH owners,
        // with no inheritable observation and a sticky global fence.
        if (raw(value) == static_cast<std::uint64_t>(view_->capture_owner_record)) {
            (void)loan_.bind_duplicate(lane, raw(value), true, false);
            fence();
            return false;
        }
        // Loan record reserved, parent owner already retains actual raw. Read
        // flags exactly once and bind facts into both graphs before successor.
        DWORD flags = 0U;
        const auto observed = GetHandleInformation(value, &flags);
        const auto parent_flags = owners_.flags(dest, observed != FALSE,
                                                (flags & HANDLE_FLAG_INHERIT) != 0U);
        const auto loan_bound = loan_.bind_duplicate(lane, raw(value), true,
                                                      observed != FALSE && flags == HANDLE_FLAG_INHERIT);
        if (!parent_flags || !loan_bound || flags != HANDLE_FLAG_INHERIT) {
            fence();
            return false;
        }
        return true;
    }
    [[nodiscard]] bool prepare_duplicates() noexcept {
        if (phase_ != Phase::borrowed || !repeat_standard() || !view_)
            return false;
        if (!duplicate_parent(Role::ready_parent, Role::ready_child, EVENT_MODIFY_STATE, 0U) ||
            !duplicate_parent(Role::go_parent, Role::go_child, SYNCHRONIZE, 0U) ||
            !duplicate_parent(Role::stdin_read, Role::stdin_child, 0U, DUPLICATE_SAME_ACCESS) ||
            !duplicate_borrowed(loan::Lane::out) || !duplicate_borrowed(loan::Lane::err))
            return hold();
        // Parent stdin writer/read originals closed known, child sees EOF.
        // Capture originals remain live. No parent CloseHandle for originals.
        if (!close_parent(Role::stdin_write) || !close_parent(Role::stdin_read))
            return hold();
        if (!repeat_standard())
            return hold();
        const auto list = owners_.inherit_list(loan_, view_->preallocated);
        if (!list)
            return hold();
        list_ = *list;
        phase_ = Phase::list_shape;
        return true;
    }
    [[nodiscard]] bool retire_failed_prefix_without_capture() noexcept {
        // No view, no actual child/process, no output duplicate was ever
        // reserved. Safe parent-only known reverse. Once capture view exists,
        // future exact cross-graph no-child adapter is mandatory instead.
        if (phase_ != Phase::hold || !on_thread() || unknown() || view_ || capture_attempted_ ||
            owners_.used() > roles::ix(Role::ready_child))
            return false;
        while (const auto role = owners_.reverse_live())
            if (!close_parent(*role))
                return false;
        if (!owners_.retired())
            return false;
        phase_ = Phase::retired;
        return true;
    }
    // list_shape is a historical receipt, NOT a CreateProcess/GO grant.
    // No constructible capture authority or public controller, no child,
    // command/environment/attribute creation, token change, signal, runtime
    // or post-capture cleanup exists in this source-only cohort.
    roles::Owners owners_{};
    loan::Controller loan_{};
    Phase phase_{Phase::idle};
    DWORD thread_{};
    std::uint64_t generation_{};
    bool capture_attempted_{};
    std::optional<tokens::Witness> witness_{};
    std::optional<CaptureView> view_{};
    std::optional<std::array<std::uint64_t,5>> list_{};
};
} // namespace flitzfs::p1_parent_borrow_native
