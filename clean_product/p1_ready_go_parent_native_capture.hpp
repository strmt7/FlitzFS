#pragma once
// Original private native-shaped local capture adapter. It is not a public
// entry point, driver, runtime test, spawn/GO authority, or Store mechanism.
#ifndef _WIN32
#error Native local capture test-only adapter
#endif
#if !defined(FLITZ_P1_PARENT_CAPTURE_TEST_ONLY) || FLITZ_P1_PARENT_CAPTURE_TEST_ONLY != 1
#error Local capture must remain outside all default product targets
#endif
#include "p1_ready_go_native_token.hpp"
#include "p1_ready_go_capture_lifecycle.hpp"
#include "p1_ready_go_capture_pipe_shape.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>

#if defined(FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY) && FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY == 1
namespace flitzfs::p1_parent_borrow_native {
class NativeBorrowAwareController;
}
#endif

namespace flitzfs::p1_parent_launch {
class NativeFixtureOwnerController; // intentionally absent in this cohort
namespace capture = flitzfs::p1_capture;
namespace pipe_shape = flitzfs::p1_pipe_shape;
namespace token_shape = flitzfs::p1_native_fixture;

class NativeLocalCapture {
  private:
    friend class NativeFixtureOwnerController;
#if defined(FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY) && FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY == 1
    friend class flitzfs::p1_parent_borrow_native::NativeBorrowAwareController;
#endif
    NativeLocalCapture() = default;
    ~NativeLocalCapture() = default; // future controller retains this storage on unknown
    NativeLocalCapture(const NativeLocalCapture&) = delete;
    NativeLocalCapture& operator=(const NativeLocalCapture&) = delete;
    NativeLocalCapture(NativeLocalCapture&&) = delete;
    NativeLocalCapture& operator=(NativeLocalCapture&&) = delete;

    enum class OwnerState : unsigned char { empty, attempted, live, no_owner, closing, retired, unknown };
    enum class Phase : unsigned char { idle, preparing, qualified, hold_known, unknown, retired };
    struct Owner {
        HANDLE raw{};
        OwnerState state{OwnerState::empty};
    };
    struct Pipe {
        Owner event{}, server{}, writer{};
        OVERLAPPED operation{}; // single stable connect/read record, never async-reused
        std::array<unsigned char, capture::chunk> buffer{};
        std::optional<capture::Request> request{};
        capture::Held identity{};
        bool connect_attempted{}, connect_pending{}, connected{}, poll_exhausted{};
        std::size_t used{};
    };
    struct Setup {
        capture::Binding binding{};
        token_shape::Witness expected_parent{};
        std::wstring_view event_suffix{};
    };
    // Parent process ownership is not manufactured by this module. This
    // exact typed record must come from the later joined STARTUPINFOEX owner
    // controller, with both inherited output writer roles and their parent
    // duplicates retired. This module has NO bind-to-child transition yet.
    struct ParentJoin {
        capture::Binding binding{};
        HANDLE process{};
        DWORD pid{};
        FILETIME created{};
        std::array<std::uintptr_t, 2> original_writers{};
        std::array<std::uintptr_t, 2> inherited_writer_records{};
        std::uintptr_t terminal_join_record{};
    };

    static_assert(sizeof(std::uintptr_t) == 8U);
    static_assert(sizeof(ACL) == 8U && offsetof(ACCESS_ALLOWED_ACE, SidStart) == 8U);
    static_assert(pipe_shape::acl_extent == 36U);
    static constexpr DWORD server_mode = PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED |
                                         FILE_FLAG_FIRST_PIPE_INSTANCE;
    static constexpr DWORD pipe_mode = PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT |
                                       PIPE_REJECT_REMOTE_CLIENTS;
    // Microsoft requires FILE_CREATE_PIPE_INSTANCE for creating a server
    // instance; this bit is NEVER requested by the client. No generic-write
    // grant, remote/Everyone/administrator ACE, or inheritance. The sole
    // same-logon ACE plus first/sole instance and exact peer checks are
    // local custody measures, not isolation against arbitrary same-process code.
    static constexpr DWORD dacl_mask = FILE_GENERIC_READ | FILE_WRITE_DATA |
                                       FILE_CREATE_PIPE_INSTANCE;
    static constexpr DWORD client_access = FILE_WRITE_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE;
    static_assert(dacl_mask == 0x0012008fU && (client_access & FILE_CREATE_PIPE_INSTANCE) == 0U);
    static constexpr DWORD buffer_request = 1024U;
    static constexpr DWORD observed_buffer_limit = 65536U;
    static constexpr DWORD descriptor_cap = 4096U;

    static std::uint64_t raw(HANDLE h) noexcept {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(h));
    }
    template <typename T>
    static std::uint64_t address(const T* p) noexcept {
        return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(p));
    }
    [[nodiscard]] static bool usable(HANDLE h) noexcept {
        return h != nullptr && h != INVALID_HANDLE_VALUE;
    }
    [[nodiscard]] bool on_thread() const noexcept {
        return thread_ != 0U && GetCurrentThreadId() == thread_;
    }
    void fence() noexcept {
        phase_ = Phase::unknown;
    }
    bool hold() noexcept {
        if (phase_ != Phase::unknown)
            phase_ = Phase::hold_known;
        return false;
    }
    [[nodiscard]] bool unknown() const noexcept {
        return phase_ == Phase::unknown || model_.unknown();
    }
    [[nodiscard]] bool begin(Owner& owner) noexcept {
        if (!on_thread() || unknown() || phase_ != Phase::preparing ||
            owner.state != OwnerState::empty || owner.raw != nullptr)
            return false;
        owner.state = OwnerState::attempted;
        return true;
    }
    [[nodiscard]] bool unique_live(const Owner& owner) const noexcept {
        const std::array<const Owner*, 8> all{{
            &thread_token_, &parent_token_, &lanes_[0].event, &lanes_[0].server, &lanes_[0].writer,
            &lanes_[1].event, &lanes_[1].server, &lanes_[1].writer
        }};
        for (const auto* other : all)
            if (other != &owner && other->state == OwnerState::live && other->raw == owner.raw)
                return false;
        return true;
    }
    [[nodiscard]] bool finish(Owner& owner, bool success, HANDLE failure) noexcept {
        // The native API writes into the pre-reserved owner before this call.
        if (owner.state != OwnerState::attempted) {
            fence();
            return false;
        }
        if (!success && owner.raw == failure) {
            owner.state = OwnerState::no_owner;
            return hold();
        }
        if (!success || !usable(owner.raw) || !unique_live(owner)) {
            owner.state = OwnerState::unknown;
            fence();
            return false;
        }
        owner.state = OwnerState::live;
        return true;
    }
    [[nodiscard]] bool closed(Owner& owner) noexcept {
        if (!on_thread() || unknown() || owner.state != OwnerState::live || !usable(owner.raw))
            return false;
        owner.state = OwnerState::closing;
        const auto result = CloseHandle(owner.raw);
        if (result == FALSE) {
            owner.state = OwnerState::unknown;
            fence();
            return false;
        }
        owner.state = OwnerState::retired;
        owner.raw = nullptr; // clear only after known native return
        return true;
    }
    [[nodiscard]] bool noninherited(const Owner& owner) noexcept {
        if (owner.state != OwnerState::live)
            return false;
        DWORD flags = 0U;
        return GetHandleInformation(owner.raw, &flags) != FALSE && flags == 0U;
    }
    [[nodiscard]] bool no_thread_token() noexcept {
        if (!begin(thread_token_))
            return false;
        const auto result = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &thread_token_.raw);
        const auto error = result == FALSE ? GetLastError() : ERROR_SUCCESS;
        if (result == FALSE && error == ERROR_NO_TOKEN && thread_token_.raw == nullptr) {
            thread_token_.state = OwnerState::no_owner;
            return true;
        }
        if (!finish(thread_token_, result != FALSE, nullptr))
            return false;
        // An actual thread token, even identity-only, is outside this lane.
        return hold();
    }
    [[nodiscard]] bool acquire_logon(const Setup& setup) noexcept {
        if (!no_thread_token() || !begin(parent_token_))
            return false;
        const auto result = OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &parent_token_.raw);
        if (!finish(parent_token_, result != FALSE, nullptr) || !noninherited(parent_token_))
            return hold();
        const auto first = token_shape::observe_standard(parent_token_.raw);
        if (!first || *first != setup.expected_parent)
            return hold();
        alignas(TOKEN_GROUPS) std::array<std::byte, 512U> storage{};
        DWORD got = 0U;
        constexpr auto offset = offsetof(TOKEN_GROUPS, Groups);
        constexpr auto floor = offset + sizeof(SID_AND_ATTRIBUTES);
        if (!token_shape::variable(parent_token_.raw, TokenLogonSid, storage, got) || got < floor)
            return hold();
        DWORD count = 0U;
        SID_AND_ATTRIBUTES row{};
        std::memcpy(&count, storage.data(), sizeof(count));
        std::memcpy(&row, storage.data() + offset, sizeof(row));
        if (count != 1U || (row.Attributes & SE_GROUP_LOGON_ID) != SE_GROUP_LOGON_ID ||
            (row.Attributes & SE_GROUP_ENABLED) == 0U || (row.Attributes & SE_GROUP_USE_FOR_DENY_ONLY) != 0U)
            return hold();
        const auto logon = token_shape::bounded_sid(storage.data(), got, floor, row.Sid);
        const auto second = token_shape::observe_standard(parent_token_.raw);
        if (!logon || !second || *second != *first || logon->extent != pipe_shape::logon_sid_extent ||
            !pipe_shape::logon_sid(std::span<const unsigned char>(logon->bytes.data(), logon->extent)) ||
            logon->bytes == first->user.bytes)
            return hold();
        logon_ = *logon;
        parent_ = *first;
        pid_ = GetCurrentProcessId();
        DWORD session = 0U;
        if (pid_ == 0U || ProcessIdToSessionId(pid_, &session) == FALSE || session != parent_.session)
            return hold();
        return true; // exact current primary token remains held through both pipe admissions
    }
    [[nodiscard]] std::span<const unsigned char> logon_bytes() const noexcept {
        return std::span<const unsigned char>(logon_.bytes.data(), logon_.extent);
    }
    [[nodiscard]] bool build_dacl() noexcept {
        if (phase_ != Phase::preparing || unknown() || !pipe_shape::logon_sid(logon_bytes()))
            return false;
        auto* const acl = reinterpret_cast<PACL>(acl_storage_.data());
        if (InitializeAcl(acl, static_cast<DWORD>(acl_storage_.size()), ACL_REVISION) == FALSE ||
            AddAccessAllowedAceEx(acl, ACL_REVISION, 0U, dacl_mask, logon_.bytes.data()) == FALSE ||
            !pipe_shape::acl(acl_storage_, logon_bytes(), dacl_mask) ||
            InitializeSecurityDescriptor(&descriptor_, SECURITY_DESCRIPTOR_REVISION) == FALSE ||
            SetSecurityDescriptorDacl(&descriptor_, TRUE, acl, FALSE) == FALSE ||
            SetSecurityDescriptorControl(&descriptor_, SE_DACL_PROTECTED, SE_DACL_PROTECTED) == FALSE)
            return hold();
        pipe_security_.nLength = static_cast<DWORD>(sizeof(pipe_security_));
        pipe_security_.lpSecurityDescriptor = &descriptor_;
        pipe_security_.bInheritHandle = FALSE;
        return true;
    }
    [[nodiscard]] bool inspect_descriptor(const std::array<unsigned char, descriptor_cap>& bytes,
                                          DWORD extent) const noexcept {
        // Fixed self-relative descriptor returned into our own buffer; no
        // dynamic allocation or dereference of an unbounded returned pointer.
        if (extent < sizeof(SECURITY_DESCRIPTOR_RELATIVE) || extent > bytes.size())
            return false;
        SECURITY_DESCRIPTOR_RELATIVE sd{};
        std::memcpy(&sd, bytes.data(), sizeof(sd));
        constexpr DWORD required = SE_SELF_RELATIVE | SE_DACL_PRESENT | SE_DACL_PROTECTED;
        if (sd.Revision != SECURITY_DESCRIPTOR_REVISION || sd.Sbz1 != 0U ||
            (sd.Control & required) != required || (sd.Control & SE_DACL_DEFAULTED) != 0U ||
            sd.Owner != 0U || sd.Group != 0U || sd.Sacl != 0U ||
            sd.Dacl < sizeof(sd) || sd.Dacl % 4U != 0U || sd.Dacl > extent ||
            extent - sd.Dacl < pipe_shape::acl_extent)
            return false;
        return pipe_shape::acl(std::span<const unsigned char>(bytes.data() + sd.Dacl,
                              pipe_shape::acl_extent), logon_bytes(), dacl_mask);
    }
    [[nodiscard]] bool exact_actual_dacl(HANDLE server) noexcept {
        // GetKernelObjectSecurity uses a bounded caller buffer. The API is
        // generic kernel-object security; named-pipe support in this selected
        // stock image remains unmeasured. Unsupported/error => HOLD, not a
        // fallback to allocating GetSecurityInfo or modifying an existing ACL.
        alignas(SECURITY_DESCRIPTOR_RELATIVE) std::array<unsigned char, descriptor_cap> a{}, b{};
        DWORD n = 0U, m = 0U;
        if (GetKernelObjectSecurity(server, DACL_SECURITY_INFORMATION, a.data(), descriptor_cap, &n) == FALSE ||
            !inspect_descriptor(a, n) ||
            GetKernelObjectSecurity(server, DACL_SECURITY_INFORMATION, b.data(), descriptor_cap, &m) == FALSE ||
            !inspect_descriptor(b, m) || n != m)
            return false;
        return std::memcmp(a.data(), b.data(), n) == 0;
    }
    [[nodiscard]] bool exact_peers(Pipe& p) noexcept {
        ULONG client_pid = 0U, server_pid = 0U, client_session = 0U, server_session = 0U;
        DWORD flags = 0U, out = 0U, in = 0U, max = 0U, state = 0U, count = 0U;
        // Query the exact held server (documented CreateNamedPipe handle).
        return noninherited(p.server) && noninherited(p.writer) && noninherited(p.event) &&
               GetFileType(p.server.raw) == FILE_TYPE_PIPE && GetFileType(p.writer.raw) == FILE_TYPE_PIPE &&
               GetNamedPipeClientProcessId(p.server.raw, &client_pid) != FALSE &&
               GetNamedPipeServerProcessId(p.server.raw, &server_pid) != FALSE &&
               GetNamedPipeClientSessionId(p.server.raw, &client_session) != FALSE &&
               GetNamedPipeServerSessionId(p.server.raw, &server_session) != FALSE &&
               client_pid == pid_ && server_pid == pid_ && client_session == parent_.session &&
               server_session == parent_.session &&
               GetNamedPipeInfo(p.server.raw, &flags, &out, &in, &max) != FALSE &&
               flags == PIPE_SERVER_END && max == 1U && in != 0U &&
               in <= observed_buffer_limit && out <= observed_buffer_limit &&
               GetNamedPipeHandleStateW(p.server.raw, &state, &count, nullptr, nullptr, nullptr, 0U) != FALSE &&
               state == 0U && count == 1U && exact_actual_dacl(p.server.raw);
    }
    [[nodiscard]] bool prepare_lane(std::size_t i) noexcept {
        if (i >= lanes_.size() || phase_ != Phase::preparing || unknown())
            return false;
        auto& p = lanes_[i];
        if (!begin(p.event))
            return false;
        p.event.raw = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!finish(p.event, p.event.raw != nullptr, nullptr) || !noninherited(p.event) ||
            WaitForSingleObject(p.event.raw, 0U) != WAIT_TIMEOUT)
            return hold();
        if (!begin(p.server))
            return false;
        p.server.raw = CreateNamedPipeW(names_[i].data(), server_mode, pipe_mode, 1U,
                                       0U, buffer_request, 0U, &pipe_security_);
        if (!finish(p.server, p.server.raw != INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE) ||
            !noninherited(p.server))
            return hold();
        // No WaitNamedPipe, generic write, retry, remote, or existing-object
        // DACL mutation. Open the own exact name after the sole server exists.
        if (!begin(p.writer))
            return false;
        p.writer.raw = CreateFileW(names_[i].data(), client_access, 0U, nullptr, OPEN_EXISTING,
                                   SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
        if (!finish(p.writer, p.writer.raw != INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE) ||
            !noninherited(p.writer))
            return hold();
        p.operation.hEvent = p.event.raw;
        p.connect_attempted = true;
        const auto connected = ConnectNamedPipe(p.server.raw, &p.operation);
        const auto error = connected == FALSE ? GetLastError() : ERROR_SUCCESS;
        if (connected == FALSE && error == ERROR_IO_PENDING) {
            // Unexpected after own client open. Exact live connect operation
            // and storage retained; no reset, cancel, close, or successor.
            p.connect_pending = true;
            fence();
            return false;
        }
        if (connected == FALSE && error != ERROR_PIPE_CONNECTED)
            return hold(); // documented non-pending terminal connect failure
        p.connected = true;
        if (!exact_peers(p))
            return hold();
        p.identity = capture::Held{raw(p.server.raw), raw(p.event.raw), address(&p.operation),
                                    address(p.buffer.data())};
        return true;
    }
    [[nodiscard]] bool prepare(const Setup& setup) noexcept {
        if (phase_ != Phase::idle || setup.binding.event_generation == 0U || setup.binding.process_owner == 0U)
            return false;
        const auto names = pipe_shape::names(setup.event_suffix);
        if (!names)
            return false;
        thread_ = GetCurrentThreadId();
        if (thread_ == 0U)
            return false;
        binding_ = setup.binding;
        names_ = *names;
        phase_ = Phase::preparing;
        if (!acquire_logon(setup) || !build_dacl() || !prepare_lane(0U) || !prepare_lane(1U))
            return false;
        const auto last = token_shape::observe_standard(parent_token_.raw);
        if (!last || *last != parent_)
            return hold();
        if (!closed(parent_token_))
            return false;
        const std::array<capture::Held, 2> held{{lanes_[0].identity, lanes_[1].identity}};
        if (!model_.start(binding_, held))
            return hold();
        phase_ = Phase::qualified;
        return true;
    }

    // Narrow precheck before ANY ResetEvent/OVERLAPPED/buffer mutation. Every
    // lifecycle transition still goes through the unchanged R0b Controller.
    [[nodiscard]] bool no_attempts() const noexcept {
        for (const auto lane : {capture::Lane::out, capture::Lane::err}) {
            const auto s = model_.observe(lane).state;
            if (s == capture::State::issue_reserved || s == capture::State::cancel_reserved ||
                s == capture::State::event_attempted || s == capture::State::pipe_attempted ||
                s == capture::State::unknown)
                return false;
        }
        return true;
    }
    [[nodiscard]] bool joined_owner() const noexcept {
        // No code in this cohort can set this record. Future exact parent
        // handle-list and actual process/token/terminal source must bind it.
        return phase_ == Phase::qualified && !unknown() && on_thread() && join_ &&
               join_->binding == binding_ && usable(join_->process) && join_->pid != 0U &&
               join_->terminal_join_record != 0U;
    }
    [[nodiscard]] capture::Held actual_held(const Pipe& p) const noexcept {
        return capture::Held{raw(p.server.raw), raw(p.event.raw), address(&p.operation),
                             address(p.buffer.data())};
    }
    [[nodiscard]] bool exact_live_capture(const Pipe& p) const noexcept {
        return p.connected && !p.connect_pending && p.server.state == OwnerState::live &&
               p.event.state == OwnerState::live && p.identity == actual_held(p);
    }
    [[nodiscard]] std::span<unsigned char> received(capture::Lane lane) noexcept {
        if (lane == capture::Lane::out)
            return out_received_;
        if (lane == capture::Lane::err)
            return err_received_;
        return {};
    }
    [[nodiscard]] bool read_permitted(capture::Lane lane) const noexcept {
        if (!joined_owner() || model_.halted() || !capture::valid(lane) || !no_attempts())
            return false;
        const auto i = capture::index(lane);
        const auto& p = lanes_[i];
        const auto s = model_.observe(lane);
        return exact_live_capture(p) && !p.request &&
               p.writer.state == OwnerState::retired && s.state == capture::State::idle &&
               s.held == p.identity && s.bytes == p.used && capture::requested_for(lane, s.bytes) != 0U &&
               s.operation < capture::caps[i] + 1U;
    }
    bool apply_read(capture::Lane lane, capture::Read outcome, DWORD bytes) noexcept {
        const auto i = capture::index(lane);
        auto& p = lanes_[i];
        if (!exact_live_capture(p)) {
            fence();
            return false;
        }
        if (!p.request || !model_.result(*p.request, outcome, bytes)) {
            if (model_.unknown() || outcome != capture::Read::incomplete)
                fence();
            else
                p.poll_exhausted = true; // still pending, not EOF or a close grant
            return false;
        }
        const auto s = model_.observe(lane);
        if (s.state == capture::State::pending || s.state == capture::State::cancel_wait)
            return true;
        if (s.state == capture::State::data_ready) {
            const auto count = s.pending_bytes;
            if (!model_.copy_allowed(*p.request, count) || p.used != s.bytes ||
                count > p.buffer.size() || p.used > capture::caps[i] ||
                count > capture::caps[i] - p.used) {
                fence();
                return false;
            }
            const auto target = received(lane);
            if (target.size() != capture::caps[i]) {
                fence();
                return false;
            }
            std::memcpy(target.data() + p.used, p.buffer.data(), count);
            if (!model_.consume(*p.request, count, true)) {
                fence();
                return false;
            }
            p.used += count;
        }
        p.request.reset(); // only exact known terminal result + required copy
        p.poll_exhausted = false;
        return true;
    }
    bool completion(capture::Lane lane, bool from_immediate_success) noexcept {
        auto& p = lanes_[capture::index(lane)];
        if (!p.request || !exact_live_capture(p)) {
            fence();
            return false;
        }
        DWORD bytes = 0U;
        const auto result = GetOverlappedResult(p.server.raw, &p.operation, &bytes, FALSE);
        if (result != FALSE)
            return apply_read(lane, capture::Read::data, bytes);
        const auto error = GetLastError();
        if (from_immediate_success)
            return apply_read(lane, capture::Read::unknown, 0U);
        if (error == ERROR_IO_INCOMPLETE)
            return apply_read(lane, capture::Read::incomplete, 0U);
        if (error == ERROR_BROKEN_PIPE)
            return apply_read(lane, capture::Read::broken_pipe, 0U);
        if (error == ERROR_OPERATION_ABORTED)
            return apply_read(lane, capture::Read::aborted, 0U);
        return apply_read(lane, capture::Read::unknown, 0U);
    }
    [[nodiscard]] bool issue(capture::Lane lane) noexcept {
        if (!joined_owner() || !capture::valid(lane))
            return false;
        auto& p = lanes_[capture::index(lane)];
        if (!exact_live_capture(p)) {
            fence();
            return false;
        }
        if (!read_permitted(lane))
            return false;
        const auto reset = ResetEvent(p.event.raw);
        const auto q = model_.reserve(lane, p.identity, reset != FALSE);
        if (!q) {
            fence();
            return false;
        }
        p.request = *q;
        p.operation = OVERLAPPED{};
        p.operation.hEvent = p.event.raw;
        p.buffer.fill(0U);
        p.poll_exhausted = false;
        // Windows 11 overlap, bytes obtained by exact nonwaiting result.
        const auto result = ReadFile(p.server.raw, p.buffer.data(),
                                     static_cast<DWORD>(q->requested), nullptr, &p.operation);
        if (result != FALSE)
            return completion(lane, true);
        const auto error = GetLastError();
        if (error == ERROR_IO_PENDING)
            return apply_read(lane, capture::Read::pending, 0U);
        if (error == ERROR_BROKEN_PIPE)
            return apply_read(lane, capture::Read::broken_pipe, 0U);
        if (error == ERROR_OPERATION_ABORTED)
            return apply_read(lane, capture::Read::aborted, 0U);
        return apply_read(lane, capture::Read::unknown, 0U);
    }
    [[nodiscard]] bool poll(capture::Lane lane) noexcept {
        if (!joined_owner() || !capture::valid(lane) || !no_attempts())
            return false;
        const auto s = model_.observe(lane);
        auto& p = lanes_[capture::index(lane)];
        if (p.request && !exact_live_capture(p)) {
            fence();
            return false;
        }
        if (!p.request || p.poll_exhausted ||
            (s.state != capture::State::pending && s.state != capture::State::cancel_wait))
            return false;
        return completion(lane, false);
    }
    [[nodiscard]] bool cancel_pending(capture::Lane lane) noexcept {
        if (!joined_owner() || !capture::valid(lane) || !no_attempts())
            return false;
        auto& p = lanes_[capture::index(lane)];
        if (p.request && !exact_live_capture(p)) {
            fence();
            return false;
        }
        if (!p.request || !model_.begin_cancel(*p.request))
            return false;
        const auto result = CancelIoEx(p.server.raw, &p.operation);
        const auto error = result == FALSE ? GetLastError() : ERROR_SUCCESS;
        const auto status = result != FALSE ? capture::Cancel::requested :
                            error == ERROR_NOT_FOUND ? capture::Cancel::not_found : capture::Cancel::unknown;
        if (!model_.cancel_result(*p.request, status)) {
            fence();
            return false;
        }
        p.poll_exhausted = false; // separate bounded post-cancel completion polls
        return true; // never the terminal result
    }
    [[nodiscard]] bool known_no_owner(const Owner& o) const noexcept {
        return (o.state == OwnerState::empty && o.raw == nullptr) ||
               (o.state == OwnerState::no_owner && !usable(o.raw)) ||
               (o.state == OwnerState::retired && o.raw == nullptr);
    }
    [[nodiscard]] bool retire_setup_failure() noexcept {
        // Only a FAILED setup, before the qualified transition: no child,
        // inherited duplicate, pending connect, or runtime read can exist.
        if (phase_ != Phase::hold_known || !on_thread() || unknown() || join_)
            return false;
        const std::array<Owner*, 8> reverse{{
            &lanes_[1].writer, &lanes_[1].server, &lanes_[1].event,
            &lanes_[0].writer, &lanes_[0].server, &lanes_[0].event,
            &parent_token_, &thread_token_
        }};
        for (const auto& p : lanes_)
            if (p.connect_pending || p.request)
                return false;
        for (const auto* o : reverse)
            if (!known_no_owner(*o) && (o->state != OwnerState::live || !usable(o->raw)))
                return false;
        for (auto* o : reverse)
            if (o->state == OwnerState::live && !closed(*o))
                return false;
        phase_ = Phase::retired;
        return true;
    }
    [[nodiscard]] bool retire_writers() noexcept {
        // In the later joined controller this record can exist ONLY after
        // exact inheritance and known parent duplicate retirement. It is
        // intentionally never constructed here. Actual process handle remains
        // held; the ID/creation pair is an additional check, not authority.
        if (!joined_owner() || !exact_live_capture(lanes_[0]) || !exact_live_capture(lanes_[1]))
            return false;
        FILETIME created{}, exited{}, kernel{}, user{};
        if (GetProcessId(join_->process) != join_->pid ||
            GetProcessTimes(join_->process, &created, &exited, &kernel, &user) == FALSE ||
            created.dwLowDateTime != join_->created.dwLowDateTime ||
            created.dwHighDateTime != join_->created.dwHighDateTime)
            return false;
        const auto& original = join_->original_writers;
        const auto& records = join_->inherited_writer_records;
        if (records[0] == 0U || records[1] == 0U || records[0] == records[1] ||
            records[0] == binding_.process_owner || records[1] == binding_.process_owner ||
            original[0] != raw(lanes_[0].writer.raw) || original[1] != raw(lanes_[1].writer.raw) ||
            lanes_[0].writer.state != OwnerState::live || lanes_[1].writer.state != OwnerState::live)
            return false;
        return closed(lanes_[1].writer) && closed(lanes_[0].writer);
    }
    [[nodiscard]] bool retire_lane(capture::Lane lane) noexcept {
        if (!joined_owner() || !capture::valid(lane) || !no_attempts())
            return false;
        auto& p = lanes_[capture::index(lane)];
        if (p.request || !exact_live_capture(p) || p.writer.state != OwnerState::retired ||
            !model_.begin_event_close(lane, p.identity))
            return false;
        const auto event_known = closed(p.event);
        if (!model_.finish_event_close(lane, p.identity, event_known) || !event_known) {
            fence();
            return false;
        }
        if (p.server.state != OwnerState::live || raw(p.server.raw) != p.identity.pipe ||
            !model_.begin_pipe_close(lane, p.identity)) {
            fence();
            return false;
        }
        const auto pipe_known = closed(p.server);
        if (!model_.finish_pipe_close(lane, p.identity, pipe_known) || !pipe_known) {
            fence();
            return false;
        }
        if (!model_.storage_ready(lane, p.identity) || p.request) {
            fence();
            return false;
        }
        // Both actual closes known and no outstanding operation; captured
        // output stays in its separate bounded owner until final evaluation.
        p.operation = OVERLAPPED{};
        p.buffer.fill(0U);
        if (!model_.retire_storage(lane, p.identity, true)) {
            fence();
            return false;
        }
        return true;
    }
    [[nodiscard]] bool retire_capture() noexcept {
        // Model requires BOTH terminal I/O and independently supplied exact
        // child terminal/no-child before the first close. Unknown stops all
        // later explicit close/storage/successor work.
        if (!retire_lane(capture::Lane::err))
            return false;
        if (!retire_lane(capture::Lane::out)) {
            fence();
            return false;
        }
        const auto receipt = model_.receipt();
        if (!receipt.all_retired) {
            fence();
            return false;
        }
        phase_ = Phase::retired;
        return true;
    }
    // Known child/terminal join, deadline halt and natural completion are
    // intentionally not manufactured here. In this cohort join_ remains
    // disengaged, so writer retirement, issue/poll/cancel and capture retirement
    // are not callable even after prospective setup. The future owner controller
    // must independently bind these exact transitions. No destructor or retry
    // performs them; the controller must keep this immovable object alive on
    // unknown and must never treat an incomplete receipt as a live GO grant.

    Phase phase_{Phase::idle};
    DWORD thread_{}, pid_{};
    capture::Binding binding_{};
    token_shape::Witness parent_{};
    token_shape::Sid logon_{};
    pipe_shape::Names names_{};
    alignas(DWORD) std::array<unsigned char, pipe_shape::acl_extent> acl_storage_{};
    SECURITY_DESCRIPTOR descriptor_{};
    SECURITY_ATTRIBUTES pipe_security_{};
    Owner thread_token_{}, parent_token_{};
    std::array<Pipe, 2> lanes_{};
    std::array<unsigned char, 512U> out_received_{};
    std::array<unsigned char, 256U> err_received_{};
    capture::Controller model_{};
    std::optional<ParentJoin> join_{};
};
} // namespace flitzfs::p1_parent_launch
