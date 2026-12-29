#pragma once
// Original private P1 test-only parent launch adapter, prospective source only.
// No public launch entry. The separate NativeFixtureOwnerController must first
// establish same-event own image/held stock and directory authority, then
// exact direct capture/terminal custody. This adapter does not authorize GO.
#ifndef _WIN32
#error Windows native test-only parent adapter
#endif
#if !defined(FLITZ_P1_PARENT_STARTUP_TEST_ONLY) || FLITZ_P1_PARENT_STARTUP_TEST_ONLY != 1
#error This distinct parent adapter must never enter a default product target
#endif
#include "p1_ready_go_native_token.hpp"
#include "p1_ready_go_parent_contract.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace flitzfs::p1_parent_launch {
class NativeFixtureOwnerController; // intentionally absent from this source cohort
enum class Phase : unsigned char {
    idle, preparing, prepared, create_attempted, suspended, hold_no_go,
    resumed, ready_observed, natural_terminal, retired, unknown
};
enum class AttributeState : unsigned char { empty, attempted, live, known, unknown };

class NativeParentLaunch {
  public:
    NativeParentLaunch() = default;
    NativeParentLaunch(const NativeParentLaunch&) = delete;
    NativeParentLaunch& operator=(const NativeParentLaunch&) = delete;
    NativeParentLaunch(NativeParentLaunch&&) = delete;
    NativeParentLaunch& operator=(NativeParentLaunch&&) = delete;
    // No implicit cleanup, forced termination, wait, signal, or retry.
    ~NativeParentLaunch() = default;
    [[nodiscard]] Phase phase() const noexcept { return phase_; }
    [[nodiscard]] bool unknown() const noexcept { return owners_.unknown(); }
    [[nodiscard]] Slot observed(Role role) const noexcept {
        return owners_.observation(role);
    }

  private:
    friend class NativeFixtureOwnerController;
    // These externally bound facts do not authenticate themselves. This
    // private input is only to be constructed by a later separately reviewed
    // owner controller holding the actual exact image, stock and directories
    // before spawn. No host invocation or authority constructor exists here.
    struct Inputs {
        std::wstring_view image, image_directory, scratch_directory, fixture_root;
        std::size_t ordinal{};
        std::uint64_t event_generation{};
        bool own_same_event_image_held{};
        bool exact_stock_roster_held{};
        bool private_directory_roster_held{};
        bool local_ntfs_and_owner{};
    };
    enum class CaptureTransport : unsigned char { anonymous_unqualified, local_overlapped_qualified };
    struct OutputCustody {
        std::uintptr_t pipe{}, completion_event{}, overlapped_storage{}, buffer_storage{};
        std::size_t byte_cap{};
    };
    struct DirectCustody {
        std::uint64_t event_generation{};
        std::array<OutputCustody, 2> output{};
        std::uintptr_t terminal_record{}, terminal_deadline_storage{}, terminal_join_record{};
        Role process_role{Role::count}, thread_role{Role::count};
        std::size_t capture_chunk{}, maximum_reads{};
        DWORD terminal_budget_ms{};
    };
    // Default unqualified anonymous transport is the ONLY transport created
    // by this cohort. No constructor for the exact local-overlapped terminal
    // proof exists here. Later reviewed owner/capture source must replace it.
    static_assert(sizeof(std::uintptr_t) == 8U, "fixed native x64 test-only profile");
    static constexpr DWORD ready_deadline_ms = 20000U;
    static constexpr DWORD pipe_buffer_bytes = 4096U;
    static constexpr std::size_t attribute_cap = 65536U;
    static constexpr std::size_t path_cap = 241U;
    static constexpr std::size_t environment_cap = 1024U;

    static std::uintptr_t raw(HANDLE h) noexcept {
        return reinterpret_cast<std::uintptr_t>(h);
    }
    [[nodiscard]] HANDLE live(Role role) const noexcept {
        return reinterpret_cast<HANDLE>(owners_.live(role));
    }
    void fence() noexcept {
        owners_.fence();
        phase_ = Phase::unknown;
    }
    [[nodiscard]] bool check_flags(Role role, bool inherit) noexcept {
        const auto h = live(role);
        if (h == nullptr)
            return false;
        DWORD flags = 0U;
        const auto observed = GetHandleInformation(h, &flags);
        if (!owners_.inherit_observed(role, observed != FALSE,
                                      (flags & HANDLE_FLAG_INHERIT) != 0U)) {
            if (owners_.unknown())
                fence();
            return false;
        }
        // A known unexpected flag is a known HOLD, never an admission.
        return flags == (inherit ? HANDLE_FLAG_INHERIT : 0U);
    }
    [[nodiscard]] bool close(Role role) noexcept {
        const auto h = live(role);
        if (h == nullptr || !owners_.begin_close(role))
            return false;
        const auto result = CloseHandle(h);
        if (!owners_.finish_close(role, result != FALSE)) {
            fence();
            return false;
        }
        return true;
    }
    [[nodiscard]] bool no_thread_token(Role role, HANDLE thread) noexcept {
        if (thread == nullptr || !owners_.reserve(role))
            return false;
        HANDLE value = nullptr;
        const auto result = OpenThreadToken(thread, TOKEN_QUERY, TRUE, &value);
        const auto error = result == FALSE ? GetLastError() : ERROR_SUCCESS;
        // Exact immediate causal error read; retain raw before a successor API.
        const bool bound = owners_.bind(role, raw(value), result != FALSE);
        if (owners_.unknown()) {
            fence();
            return false;
        }
        if (bound) {
            // Any actual thread token, including identification, is refused.
            (void)close(role);
            return false;
        }
        return result == FALSE && error == ERROR_NO_TOKEN &&
               owners_.observation(role).state == State::no_owner;
    }
    [[nodiscard]] bool process_token(Role role, HANDLE process) noexcept {
        if (process == nullptr || !owners_.reserve(role))
            return false;
        HANDLE value = nullptr;
        const auto result = OpenProcessToken(process, TOKEN_QUERY, &value);
        if (!owners_.bind(role, raw(value), result != FALSE)) {
            if (owners_.unknown())
                fence();
            return false;
        }
        return check_flags(role, false);
    }
    [[nodiscard]] bool event(Role role) noexcept {
        if (!owners_.reserve(role))
            return false;
        // Anonymous, manual reset, initially nonsignaled. Null security
        // attributes: no inherited parent owner, no system/default ACL change.
        const auto value = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!owners_.bind(role, raw(value), value != nullptr)) {
            if (owners_.unknown())
                fence();
            return false;
        }
        if (!check_flags(role, false))
            return false;
        const auto waited = WaitForSingleObject(live(role), 0U);
        if (waited == WAIT_TIMEOUT)
            return true;
        if (waited != WAIT_OBJECT_0)
            fence();
        return false;
    }
    [[nodiscard]] bool pipe(Role read_role, Role write_role) noexcept {
        if (!owners_.reserve_pair(read_role, write_role))
            return false;
        HANDLE read = nullptr, write = nullptr;
        const auto result = CreatePipe(&read, &write, nullptr, pipe_buffer_bytes);
        if (!owners_.bind_pair(read_role, write_role, raw(read), raw(write), result != FALSE)) {
            if (owners_.unknown())
                fence();
            return false;
        }
        return check_flags(read_role, false) && check_flags(write_role, false);
    }
    [[nodiscard]] bool duplicate(Role source, Role dest, DWORD access, DWORD options) noexcept {
        const auto h = live(source);
        if (h == nullptr || !owners_.reserve(dest))
            return false;
        HANDLE value = nullptr;
        // Only five private same-process duplicates are inheritable.
        // Pseudo current-process handle is never put into the inheritance list.
        const auto result = DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(),
                                            &value, access, TRUE, options);
        if (!owners_.bind(dest, raw(value), result != FALSE)) {
            if (owners_.unknown())
                fence();
            return false;
        }
        return check_flags(dest, true);
    }
    template <std::size_t N>
    [[nodiscard]] static bool copy_text(std::array<wchar_t, N>& out,
                                        std::wstring_view text) noexcept {
        if (text.empty() || text.size() >= N)
            return false;
        out.fill(L'\0');
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text[i] == L'\0')
                return false;
            out[i] = text[i];
        }
        return true;
    }
    [[nodiscard]] bool paths(const Inputs& input) noexcept {
        // Exact same-event isolated image, scratch and fixture-root siblings.
        // Lexical checks are necessary only; the held NTFS role proof is external.
        return input.event_generation != 0U && input.ordinal < fx::model::direct_count &&
               input.own_same_event_image_held && input.exact_stock_roster_held &&
               input.private_directory_roster_held && input.local_ntfs_and_owner &&
               event_paths(input.image, input.image_directory, input.scratch_directory, input.fixture_root) &&
               copy_text(image_, input.image) && copy_text(directory_, input.image_directory);
    }
    [[nodiscard]] bool environment_field(std::wstring_view key, std::wstring_view value) noexcept {
        // No secret or ambient environment inheritance. Exact bounded six
        // literals, explicit private TEMP/TMP; no generic caller key/value.
        if (key.empty() || value.empty() || environment_used_ >= environment_.size() - 1U)
            return false;
        const auto remaining = environment_.size() - environment_used_ - 1U;
        if (key.size() > remaining || remaining - key.size() < 2U ||
            value.size() > remaining - key.size() - 2U)
            return false;
        for (const auto c : key)
            environment_[environment_used_++] = c;
        environment_[environment_used_++] = L'=';
        for (const auto c : value)
            environment_[environment_used_++] = c;
        environment_[environment_used_++] = L'\0';
        return true;
    }
    [[nodiscard]] bool environment(std::wstring_view scratch) noexcept {
        environment_.fill(L'\0');
        environment_used_ = 0U;
        // Sorted case-insensitive Windows environment names.
        return environment_field(L"PATH", L"C:\\Windows\\System32;C:\\Windows") &&
               environment_field(L"SystemDrive", L"C:") &&
               environment_field(L"SystemRoot", L"C:\\Windows") &&
               environment_field(L"TEMP", scratch) &&
               environment_field(L"TMP", scratch) &&
               environment_field(L"WINDIR", L"C:\\Windows") &&
               environment_used_ < environment_.size() &&
               environment_[environment_used_] == L'\0';
    }
    [[nodiscard]] bool prepare_attribute() noexcept {
        if (attribute_state_ != AttributeState::empty)
            return false;
        const auto ids = owners_.inherit_list();
        if (!ids)
            return false;
        for (std::size_t i = 0; i < handles_.size(); ++i)
            handles_[i] = reinterpret_cast<HANDLE>((*ids)[i]);
        SIZE_T needed = 0U;
        const auto first = InitializeProcThreadAttributeList(nullptr, 1U, 0U, &needed);
        const auto error = first == FALSE ? GetLastError() : ERROR_SUCCESS;
        if (first != FALSE || error != ERROR_INSUFFICIENT_BUFFER ||
            needed == 0U || needed > attribute_storage_.size()) {
            fence();
            return false;
        }
        attribute_ = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_storage_.data());
        attribute_state_ = AttributeState::attempted;
        if (InitializeProcThreadAttributeList(attribute_, 1U, 0U, &needed) == FALSE) {
            attribute_state_ = AttributeState::unknown;
            fence();
            return false;
        }
        attribute_state_ = AttributeState::live;
        if (UpdateProcThreadAttribute(attribute_, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                      handles_.data(), sizeof(handles_), nullptr, nullptr) == FALSE) {
            // Conservative unknown update state: retain list/backing/handles.
            attribute_state_ = AttributeState::unknown;
            fence();
            return false;
        }
        startup_ = STARTUPINFOEXW{};
        startup_.StartupInfo.cb = static_cast<DWORD>(sizeof(startup_));
        startup_.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup_.StartupInfo.hStdInput = handles_[2U];
        startup_.StartupInfo.hStdOutput = handles_[3U];
        startup_.StartupInfo.hStdError = handles_[4U];
        startup_.lpAttributeList = attribute_;
        return true;
    }
    [[nodiscard]] bool delete_attribute() noexcept {
        if (owners_.unknown() || attribute_state_ != AttributeState::live || attribute_ == nullptr)
            return false;
        attribute_state_ = AttributeState::attempted;
        // Void stock API; only the natural return of this exact owner call
        // constitutes known retirement. No destructor or retry.
        DeleteProcThreadAttributeList(attribute_);
        attribute_state_ = AttributeState::known;
        attribute_ = nullptr;
        startup_.lpAttributeList = nullptr;
        return true;
    }
    [[nodiscard]] bool prepare(const Inputs& input) noexcept {
        if (phase_ != Phase::idle || !paths(input) || !environment(input.scratch_directory))
            return false;
        phase_ = Phase::preparing;
        event_generation_ = input.event_generation;
        if (!no_thread_token(Role::parent_thread_check, GetCurrentThread()) ||
            !process_token(Role::parent_token, GetCurrentProcess()))
            return false;
        parent_witness_ = fx::observe_standard(live(Role::parent_token));
        if (!parent_witness_)
            return false;
        if (!event(Role::ready_parent) || !event(Role::go_parent) ||
            !pipe(Role::stdin_read, Role::stdin_write) ||
            !pipe(Role::stdout_read, Role::stdout_write) ||
            !pipe(Role::stderr_read, Role::stderr_write) ||
            !duplicate(Role::ready_parent, Role::ready_child, EVENT_MODIFY_STATE, 0U) ||
            !duplicate(Role::go_parent, Role::go_child, SYNCHRONIZE, 0U) ||
            !duplicate(Role::stdin_read, Role::stdin_child, 0U, DUPLICATE_SAME_ACCESS) ||
            !duplicate(Role::stdout_write, Role::stdout_child, 0U, DUPLICATE_SAME_ACCESS) ||
            !duplicate(Role::stderr_write, Role::stderr_child, 0U, DUPLICATE_SAME_ACCESS))
            return false;
        // Parent stdin writer is retired before creation, so the child sees
        // EOF, not a parent/user input. Keep only the two parent capture readers.
        for (const auto role : {Role::stdin_write, Role::stdin_read, Role::stdout_write,
                                Role::stderr_write})
            if (!close(role))
                return false;
        const auto list = owners_.inherit_list();
        if (!list)
            return false;
        const auto line = command(input.image, input.fixture_root, input.ordinal, (*list)[0U], (*list)[1U]);
        if (!line || !prepare_attribute())
            return false;
        command_ = *line;
        phase_ = Phase::prepared;
        return true;
    }
    [[nodiscard]] static std::uint64_t time64(FILETIME time) noexcept {
        return (static_cast<std::uint64_t>(time.dwHighDateTime) << 32U) |
               static_cast<std::uint64_t>(time.dwLowDateTime);
    }
    [[nodiscard]] bool same_direct_process() noexcept {
        const auto process = live(Role::process), thread = live(Role::primary_thread);
        if (!ever_created_ || event_generation_ == 0U || process == nullptr || thread == nullptr ||
            process_id_ == 0U || thread_id_ == 0U)
            return false;
        FILETIME created{}, exited{}, kernel{}, user{};
        return GetProcessId(process) == process_id_ && GetThreadId(thread) == thread_id_ &&
               GetProcessIdOfThread(thread) == process_id_ &&
               GetProcessTimes(process, &created, &exited, &kernel, &user) != FALSE &&
               time64(created) == creation_stamp_ && creation_stamp_ != 0U;
    }
    [[nodiscard]] bool repeat_tokens() noexcept {
        const auto parent_token = live(Role::parent_token);
        const auto child_token = live(Role::child_token);
        if (parent_token == nullptr || child_token == nullptr ||
            !parent_witness_ || !child_witness_)
            return false;
        const auto parent_now = fx::observe_standard(parent_token);
        const auto child_now = fx::observe_standard(child_token);
        return parent_now && child_now && *parent_now == *parent_witness_ &&
               *child_now == *child_witness_ && fx::same_logon(*parent_now, *child_now);
    }
    [[nodiscard]] bool direct_custody() const noexcept {
        if (capture_transport_ != CaptureTransport::local_overlapped_qualified || !custody_)
            return false;
        const auto& c = *custody_;
        if (c.event_generation != event_generation_ || c.event_generation == 0U ||
            c.process_role != Role::process || c.thread_role != Role::primary_thread ||
            c.capture_chunk != 128U || c.maximum_reads != 770U || c.terminal_budget_ms != 90000U ||
            c.output[0U].pipe != owners_.live(Role::stdout_read) ||
            c.output[1U].pipe != owners_.live(Role::stderr_read) ||
            c.output[0U].byte_cap != fx::model::stdout_cap ||
            c.output[1U].byte_cap != fx::model::stderr_cap)
            return false;
        // Exact identities of preallocated held output and terminal-owner
        // records, not an unbound capture-ready or terminal-ready boolean.
        std::array<std::uintptr_t, 11U> ids{{
            c.output[0U].pipe, c.output[0U].completion_event, c.output[0U].overlapped_storage,
            c.output[0U].buffer_storage, c.output[1U].pipe, c.output[1U].completion_event,
            c.output[1U].overlapped_storage, c.output[1U].buffer_storage,
            c.terminal_record, c.terminal_deadline_storage, c.terminal_join_record
        }};
        if (!valid_raw(c.output[0U].pipe) || !valid_raw(c.output[1U].pipe) ||
            !valid_raw(c.output[0U].completion_event) || !valid_raw(c.output[1U].completion_event))
            return false;
        for (std::size_t i = 0U; i < ids.size(); ++i) {
            if (ids[i] == 0U)
                return false;
            for (std::size_t j = 0U; j < i; ++j)
                if (ids[i] == ids[j])
                    return false;
        }
        // Actual held overlapped mode, event/storage owner and terminal
        // controller admission remain mandatory external evidence.
        return true;
    }
    [[nodiscard]] bool pre_spawn_slots() const noexcept {
        const auto process = owners_.observation(Role::process);
        const auto thread = owners_.observation(Role::primary_thread);
        return owners_.used() == index(Role::process) && process.state == State::empty &&
               thread.state == State::empty && process.raw == 0U && thread.raw == 0U;
    }
    [[nodiscard]] bool create_suspended() noexcept {
        // External actual same-held image/module/fixture/directory authority
        // must be repeated by the future owner controller immediately before
        // this call. No caller executable, argv, environment or handle list.
        if (phase_ != Phase::prepared || owners_.unknown() || !parent_witness_ ||
            attribute_state_ != AttributeState::live || !owners_.inherit_list() ||
            !direct_custody() || !pre_spawn_slots())
            return false;
        const auto parent_now = fx::observe_standard(live(Role::parent_token));
        if (!parent_now || *parent_now != *parent_witness_) {
            phase_ = Phase::hold_no_go;
            return false;
        }
        if (!owners_.reserve_pair(Role::process, Role::primary_thread))
            return false;
        const auto reserved_process = owners_.observation(Role::process);
        const auto reserved_thread = owners_.observation(Role::primary_thread);
        if (reserved_process.state != State::reserved || reserved_thread.state != State::reserved ||
            reserved_process.raw != 0U || reserved_thread.raw != 0U || !direct_custody()) {
            fence();
            return false;
        }
        PROCESS_INFORMATION pi{};
        phase_ = Phase::create_attempted;
        const auto created = CreateProcessW(image_.data(), command_.value.data(), nullptr, nullptr,
                                            TRUE, CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT |
                                                  CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW,
                                            environment_.data(), directory_.data(), &startup_.StartupInfo, &pi);
        // Retain both actual raw handles together before any API or decision.
        if (!owners_.bind_pair(Role::process, Role::primary_thread,
                               raw(pi.hProcess), raw(pi.hThread), created != FALSE)) {
            if (owners_.unknown()) {
                fence();
                return false;
            }
            if (!delete_attribute())
                return false;
            phase_ = Phase::hold_no_go;
            return false;
        }
        ever_created_ = true; // even if a later proof fails, this owner existed
        process_id_ = pi.dwProcessId;
        thread_id_ = pi.dwThreadId;
        FILETIME creation{}, exited{}, kernel{}, user{};
        if (!check_flags(Role::process, false) || !check_flags(Role::primary_thread, false) ||
            GetProcessTimes(live(Role::process), &creation, &exited, &kernel, &user) == FALSE) {
            fence();
            return false;
        }
        creation_stamp_ = time64(creation);
        if (!same_direct_process() || !delete_attribute()) {
            fence();
            return false;
        }
        // Retire only the parent's inheritable duplicates, in reverse order.
        // The child's exact inherited numeric handles remain live in the child.
        for (auto i = inherited_roles.size(); i > 0U; --i)
            if (!close(inherited_roles[i - 1U]))
                return false;
        phase_ = Phase::suspended;
        if (!process_token(Role::child_token, live(Role::process)) ||
            !no_thread_token(Role::child_thread_check, live(Role::primary_thread)))
            return false;
        child_witness_ = fx::observe_standard(live(Role::child_token));
        if (!child_witness_ || !fx::same_logon(*parent_witness_, *child_witness_) ||
            !repeat_tokens()) {
            phase_ = Phase::hold_no_go;
            return false;
        }
        return true;
    }
    [[nodiscard]] bool resume_ready_observation() noexcept {
        // No qualified local-overlapped capture/terminal owner constructor
        // exists in this cohort, so R0 cannot create or resume a child.
        if (phase_ != Phase::suspended)
            return false;
        if (!direct_custody()) {
            phase_ = Phase::hold_no_go;
            return false;
        }
        if (!same_direct_process() || !repeat_tokens()) {
            phase_ = Phase::hold_no_go;
            return false;
        }
        const auto ready = live(Role::ready_parent), go = live(Role::go_parent);
        const auto process = live(Role::process), thread = live(Role::primary_thread);
        if (ready == nullptr || go == nullptr || process == nullptr || thread == nullptr)
            return false;
        const auto ready_before = WaitForSingleObject(ready, 0U);
        if (ready_before != WAIT_TIMEOUT) {
            if (ready_before != WAIT_OBJECT_0)
                fence();
            else
                phase_ = Phase::hold_no_go;
            return false;
        }
        const auto go_before = WaitForSingleObject(go, 0U);
        if (go_before != WAIT_TIMEOUT) {
            if (go_before != WAIT_OBJECT_0)
                fence();
            else
                phase_ = Phase::hold_no_go;
            return false;
        }
        const auto previous = ResumeThread(thread);
        if (previous != 1U) {
            // Unexpected previous suspend count or error. Never retry.
            fence();
            return false;
        }
        phase_ = Phase::resumed;
        // Process first: if both become signaled, natural terminal wins.
        const std::array<HANDLE, 2> wait_handles{{process, ready}};
        const auto waited = WaitForMultipleObjects(static_cast<DWORD>(wait_handles.size()),
                                                    wait_handles.data(), FALSE, ready_deadline_ms);
        if (waited == WAIT_OBJECT_0) {
            phase_ = Phase::natural_terminal; // not yet capture/retirement authority
            return false;
        }
        if (waited == WAIT_TIMEOUT) {
            phase_ = Phase::hold_no_go; // separate bounded natural terminal join required
            return false;
        }
        if (waited != WAIT_OBJECT_0 + 1U) {
            fence();
            return false;
        }
        const auto terminal = WaitForSingleObject(process, 0U);
        if (terminal == WAIT_OBJECT_0) {
            phase_ = Phase::natural_terminal;
            return false;
        }
        if (terminal != WAIT_TIMEOUT) {
            fence();
            return false;
        }
        if (!no_thread_token(Role::parent_thread_repeat, GetCurrentThread()) ||
            !same_direct_process() || !repeat_tokens()) {
            if (!owners_.unknown())
                phase_ = Phase::hold_no_go;
            return false;
        }
        const auto go_state = WaitForSingleObject(go, 0U);
        if (go_state != WAIT_TIMEOUT) {
            if (go_state != WAIT_OBJECT_0)
                fence();
            else
                phase_ = Phase::hold_no_go;
            return false;
        }
        // Observation only. No SetEvent, mapped byte/late-load assertion,
        // product call or fixture action. Actual child module/fixture joins
        // and one-GO authority are a separate future parent component.
        phase_ = Phase::ready_observed;
        return true;
    }
    [[nodiscard]] bool retire_before_child() noexcept {
        // This is the only retirement adapter in R0. It is not a process
        // terminal/capture retirement method, and cannot retire a child.
        if (owners_.unknown() || ever_created_ || owners_.live(Role::process) != 0U ||
            owners_.live(Role::primary_thread) != 0U)
            return false;
        if (attribute_state_ == AttributeState::live && !delete_attribute())
            return false;
        if (attribute_state_ != AttributeState::known && attribute_state_ != AttributeState::empty)
            return false;
        while (const auto role = owners_.reverse_live())
            if (!close(*role))
                return false;
        if (!owners_.retired())
            return false;
        phase_ = Phase::retired;
        return true;
    }

    Owners owners_{};
    Phase phase_{Phase::idle};
    AttributeState attribute_state_{AttributeState::empty};
    std::array<HANDLE, inherited_roles.size()> handles_{};
    alignas(64U) std::array<std::byte, attribute_cap> attribute_storage_{};
    LPPROC_THREAD_ATTRIBUTE_LIST attribute_{nullptr};
    STARTUPINFOEXW startup_{};
    std::array<wchar_t, path_cap> image_{}, directory_{};
    std::array<wchar_t, environment_cap> environment_{};
    std::size_t environment_used_{};
    Command command_{};
    std::optional<fx::Witness> parent_witness_{}, child_witness_{};
    std::uint64_t event_generation_{}, creation_stamp_{};
    DWORD process_id_{}, thread_id_{};
    bool ever_created_{false};
    CaptureTransport capture_transport_{CaptureTransport::anonymous_unqualified};
    std::optional<DirectCustody> custody_{}; // future separate exact owner proof
};
} // namespace flitzfs::p1_parent_launch
