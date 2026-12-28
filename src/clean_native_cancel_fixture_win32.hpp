#pragma once
// Original fixed Win32 custody for the separate synthetic read-only
// cancellation fixture. No CFAPI call, alias, mount, user path, driver,
// background worker, overwrite, deletion or product authority.
#include "cfapi_standalone_transport.hpp"
#include "clean_native_cancel_fixture_protocol.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <limits>
#include <string_view>

namespace flitzfs::clean_product::native_cancel_fixture::win32 {
namespace st = flitz::standalone_cfapi;

static_assert(sizeof(wchar_t) == 2U && sizeof(LARGE_INTEGER) == 8U);
static_assert(ERROR_HANDLE_EOF == err_eof && ERROR_OPERATION_ABORTED == err_aborted &&
              ERROR_IO_INCOMPLETE == err_incomplete && ERROR_IO_PENDING == err_pending &&
              ERROR_NOT_FOUND == err_not_found);
static_assert(WAIT_OBJECT_0 == wait_object && WAIT_TIMEOUT == wait_timeout);
static_assert(offsetof(FILE_STREAM_INFO, StreamName) == 24U);
static_assert(offsetof(TOKEN_PRIVILEGES, Privileges) == 4U && sizeof(LUID_AND_ATTRIBUTES) == 12U);

inline constexpr wchar_t drive[] = LR"(D:\)";
inline constexpr wchar_t temp[] = LR"(D:\a\_temp)";
inline constexpr wchar_t root_path[] = LR"(D:\a\_temp\flitz-cancel-readonly-r1-fixed)";
inline constexpr wchar_t file_path[] = LR"(D:\a\_temp\flitz-cancel-readonly-r1-fixed\fixture.bin)";
inline constexpr wchar_t file_final[] = LR"(\\?\D:\a\_temp\flitz-cancel-readonly-r1-fixed\fixture.bin)";
inline constexpr wchar_t search_path[] = LR"(D:\a\_temp\flitz-cancel-readonly-r1-fixed\*)";
inline constexpr wchar_t leaf[] = L"fixture.bin";
struct DirectoryRole {
    const wchar_t* path;
    const wchar_t* final;
};
inline constexpr std::array<DirectoryRole, 4> directory_roles{{
    {drive, LR"(\\?\D:\)"},
    {LR"(D:\a)", LR"(\\?\D:\a)"},
    {temp, LR"(\\?\D:\a\_temp)"},
    {root_path, LR"(\\?\D:\a\_temp\flitz-cancel-readonly-r1-fixed)"},
}};

// Raw slots are distinct from synthetic model owner tags. No destructor
// closes a handle. The enclosing disposable process retains unknown slots.
enum class OwnerState : std::uint8_t { empty, reserved, owned, no_handle, closed, acquire_unknown, close_unknown };
struct RawOwner {
    HANDLE value{INVALID_HANDLE_VALUE};
    HANDLE unresolved{INVALID_HANDLE_VALUE};
    OwnerState state{OwnerState::empty};
};
struct FindOwner {
    HANDLE value{INVALID_HANDLE_VALUE};
    HANDLE unresolved{INVALID_HANDLE_VALUE};
    OwnerState state{OwnerState::empty};
};
struct Caller {
    st::Token token{};
    std::uint64_t authentication{};
};
struct Context {
    // Raw 0..2 caller gates, 3..6 fixed directory chain, 7/8 producer
    // writer/cold, 9..20 four distinct request file/event/final owners.
    std::array<RawOwner, 21> raw{};
    std::array<FindOwner, 5> finds{};
    std::array<st::Mark, 4> directories{};
    Caller caller{};
    std::array<unsigned char, fixture_extent> authored{};
    std::array<unsigned char, fixture_extent> cold{};
    alignas(8) std::array<unsigned char, 65536U> stream{};
    DWORD volume_serial32{};
    bool unknown{};
    bool request_possible{};
    unsigned raw_closed{};
    unsigned find_closed{};
    const char* phase{"INIT"};
};
inline constexpr std::size_t before_thread = 0U, process_token = 1U, after_thread = 2U;
inline constexpr std::size_t directory_begin = 3U, directory_root = 6U, writer_slot = 7U, cold_slot = 8U;
inline constexpr std::array<std::size_t, 5> request_slots{9U, 12U, 21U, 15U, 18U};
static_assert(request_slots[0] + 2U == 11U && request_slots[4] + 2U == 20U);

inline void need(bool good, const char* phase) {
    st::need(good, phase);
}
[[nodiscard]] inline bool valid_handle(HANDLE value) noexcept {
    return value != nullptr && value != INVALID_HANDLE_VALUE;
}
[[nodiscard]] inline bool known_handle(const RawOwner& o) noexcept {
    return o.state == OwnerState::owned && valid_handle(o.value);
}
[[nodiscard]] inline bool distinct(const Context& c, HANDLE value, const RawOwner* raw_self,
                                   const FindOwner* find_self) noexcept {
    if (!valid_handle(value))
        return false;
    for (const auto& o : c.raw)
        if (&o != raw_self && o.state == OwnerState::owned && o.value == value)
            return false;
    for (const auto& o : c.finds)
        if (&o != find_self && o.state == OwnerState::owned && o.value == value)
            return false;
    return true;
}
inline void reserve(RawOwner& o) {
    need(o.state == OwnerState::empty, "OWNER_REUSE");
    o.state = OwnerState::reserved;
}
inline void admit_raw(Context& c, RawOwner& o) {
    if (!distinct(c, o.value, &o, nullptr)) {
        o.state = OwnerState::acquire_unknown;
        c.unknown = true;
        st::stop("OWNER_UNKNOWN");
    }
    o.state = OwnerState::owned;
}
[[nodiscard]] inline bool close_raw(Context& c, RawOwner& o) noexcept {
    if (c.unknown || c.request_possible)
        return false;
    if (!known_handle(o)) {
        c.unknown = true;
        return false;
    }
    o.unresolved = o.value;
    o.value = INVALID_HANDLE_VALUE;
    o.state = OwnerState::close_unknown;
    // The slot is detached before this single attempt. The raw unresolved
    // value is retained if CloseHandle does not report known success.
    if (!CloseHandle(o.unresolved)) {
        c.unknown = true;
        return false;
    }
    o.unresolved = INVALID_HANDLE_VALUE;
    o.state = OwnerState::closed;
    ++c.raw_closed;
    return true;
}
[[nodiscard]] inline bool close_find(Context& c, FindOwner& o) noexcept {
    if (c.unknown || c.request_possible)
        return false;
    if (o.state != OwnerState::owned || !valid_handle(o.value)) {
        c.unknown = true;
        return false;
    }
    o.unresolved = o.value;
    o.value = INVALID_HANDLE_VALUE;
    o.state = OwnerState::close_unknown;
    if (!FindClose(o.unresolved)) {
        c.unknown = true;
        return false;
    }
    o.unresolved = INVALID_HANDLE_VALUE;
    o.state = OwnerState::closed;
    ++c.find_closed;
    return true;
}
inline void open_file(Context& c, std::size_t slot, const wchar_t* path, DWORD rights, DWORD share, DWORD mode,
                      DWORD flags, SECURITY_ATTRIBUTES* security = nullptr) {
    need(slot < c.raw.size() && !c.unknown, "OPEN_SLOT");
    auto& o = c.raw[slot];
    reserve(o);
    o.value = CreateFileW(path, rights, share, security, mode, flags, nullptr);
    if (o.value == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        o.state = OwnerState::no_handle;
        st::stop("FIXTURE_OPEN", error);
    }
    admit_raw(c, o);
}
inline void open_event(Context& c, std::size_t slot) {
    need(slot < c.raw.size() && !c.unknown, "EVENT_SLOT");
    auto& o = c.raw[slot];
    reserve(o);
    o.value = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (o.value == nullptr) {
        const DWORD error = GetLastError();
        o.state = OwnerState::no_handle;
        st::stop("EVENT_OPEN", error);
    }
    admit_raw(c, o);
}
[[nodiscard]] inline HANDLE handle(const Context& c, std::size_t slot) {
    need(slot < c.raw.size() && known_handle(c.raw[slot]), "HANDLE_NOT_OWNED");
    return c.raw[slot].value;
}

[[nodiscard]] inline std::uint64_t luid(const LUID& value) noexcept {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(value.HighPart)) << 32U) |
           static_cast<std::uint64_t>(value.LowPart);
}
inline void no_thread_token(Context& c, std::size_t slot) {
    auto& o = c.raw[slot];
    reserve(o);
    o.value = nullptr;
    const BOOL success = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &o.value);
    const DWORD error = success ? 0U : GetLastError();
    if (!success && error == ERROR_NO_TOKEN && o.value == nullptr) {
        o.state = OwnerState::no_handle;
        return;
    }
    if (success && distinct(c, o.value, &o, nullptr)) {
        o.state = OwnerState::owned;
        need(close_raw(c, o), "THREAD_TOKEN_CLOSE");
        st::stop("THREAD_IMPERSONATING");
    }
    o.state = OwnerState::acquire_unknown;
    c.unknown = true;
    st::stop("THREAD_TOKEN_UNKNOWN", error);
}
[[nodiscard]] inline bool bounded_sid(PSID sid, const unsigned char* buffer, DWORD extent) noexcept {
    if (sid == nullptr || extent < 8U)
        return false;
    const auto start = reinterpret_cast<std::uintptr_t>(buffer);
    const auto address = reinterpret_cast<std::uintptr_t>(sid);
    if (address < start || address - start > extent || extent - (address - start) < 8U)
        return false;
    const auto* raw = static_cast<const unsigned char*>(sid);
    const auto size = 8U + 4U * static_cast<unsigned>(raw[1]);
    return size <= extent - (address - start) && size <= SECURITY_MAX_SID_SIZE && IsValidSid(sid) != FALSE &&
           GetLengthSid(sid) == size;
}
[[nodiscard]] inline TOKEN_STATISTICS statistics(HANDLE token) {
    TOKEN_STATISTICS s{};
    DWORD got = 0U;
    st::win(GetTokenInformation(token, TokenStatistics, &s, static_cast<DWORD>(sizeof(s)), &got), "CALLER_STATISTICS");
    need(got == sizeof(s) && s.TokenType == TokenPrimary && luid(s.AuthenticationId) != 0U, "CALLER_STATISTICS_SHAPE");
    return s;
}
[[nodiscard]] inline bool same_statistics(const TOKEN_STATISTICS& a, const TOKEN_STATISTICS& b) noexcept {
    return luid(a.TokenId) == luid(b.TokenId) && luid(a.AuthenticationId) == luid(b.AuthenticationId) &&
           luid(a.ModifiedId) == luid(b.ModifiedId) && a.TokenType == b.TokenType && a.GroupCount == b.GroupCount &&
           a.PrivilegeCount == b.PrivilegeCount && a.DynamicCharged == b.DynamicCharged &&
           a.DynamicAvailable == b.DynamicAvailable && a.ExpirationTime.QuadPart == b.ExpirationTime.QuadPart;
}
inline void no_backup_restore(HANDLE token) {
    LUID backup{}, restore{};
    st::win(LookupPrivilegeValueW(nullptr, L"SeBackupPrivilege", &backup), "CALLER_BACKUP_PRIV");
    st::win(LookupPrivilegeValueW(nullptr, L"SeRestorePrivilege", &restore), "CALLER_RESTORE_PRIV");
    const auto backup_key = luid(backup), restore_key = luid(restore);
    need(backup_key != 0U && restore_key != 0U && backup_key != restore_key, "CALLER_PRIV_KEYS");
    alignas(TOKEN_PRIVILEGES) std::array<unsigned char, 4U + 128U * sizeof(LUID_AND_ATTRIBUTES)> bytes{};
    DWORD got = 0U, count = 0U;
    st::win(GetTokenInformation(token, TokenPrivileges, bytes.data(), static_cast<DWORD>(bytes.size()), &got),
            "CALLER_PRIVILEGES");
    need(got >= 4U && got <= bytes.size(), "CALLER_PRIV_EXTENT");
    std::memcpy(&count, bytes.data(), sizeof(count));
    need(count <= 128U && got == 4U + count * sizeof(LUID_AND_ATTRIBUTES), "CALLER_PRIV_SHAPE");
    std::array<std::uint64_t, 128> previous{};
    constexpr DWORD known_flags = 0x80000007U;
    static_assert(static_cast<DWORD>(SE_PRIVILEGE_ENABLED_BY_DEFAULT) == 1U &&
                  static_cast<DWORD>(SE_PRIVILEGE_ENABLED) == 2U && static_cast<DWORD>(SE_PRIVILEGE_REMOVED) == 4U &&
                  static_cast<DWORD>(SE_PRIVILEGE_USED_FOR_ACCESS) == 0x80000000U);
    for (DWORD i = 0U; i < count; ++i) {
        LUID_AND_ATTRIBUTES entry{};
        std::memcpy(&entry, bytes.data() + 4U + i * sizeof(entry), sizeof(entry));
        const auto key = luid(entry.Luid);
        need(key != 0U && (entry.Attributes & ~known_flags) == 0U, "CALLER_PRIV_ROW");
        for (DWORD j = 0U; j < i; ++j)
            need(previous[j] != key, "CALLER_PRIV_DUPLICATE");
        previous[i] = key;
        need((key != backup_key && key != restore_key) || (entry.Attributes & SE_PRIVILEGE_ENABLED) == 0U,
             "CALLER_PRIVILEGE_ACTIVE");
    }
}
inline void caller(Context& c) {
    // Initial single-thread current caller observation only. The future
    // outer host must separately exclude a concurrent token mutator.
    no_thread_token(c, before_thread);
    auto& o = c.raw[process_token];
    reserve(o);
    o.value = nullptr;
    const BOOL success = OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &o.value);
    const DWORD error = success ? 0U : GetLastError();
    if (!success || !distinct(c, o.value, &o, nullptr)) {
        o.state = OwnerState::acquire_unknown;
        c.unknown = true;
        st::stop("CALLER_TOKEN_UNKNOWN", error);
    }
    o.state = OwnerState::owned;
    const HANDLE token = handle(c, process_token);
    const auto first = statistics(token);
    no_backup_restore(token);
    auto& t = c.caller.token;
    alignas(TOKEN_USER) std::array<unsigned char, 512> bytes{};
    DWORD got = 0U;
    st::win(GetTokenInformation(token, TokenUser, bytes.data(), static_cast<DWORD>(bytes.size()), &got), "CALLER_USER");
    need(got >= sizeof(TOKEN_USER) && got <= bytes.size(), "CALLER_USER_EXTENT");
    TOKEN_USER user{};
    std::memcpy(&user, bytes.data(), sizeof(user));
    need(bounded_sid(user.User.Sid, bytes.data(), got) && !IsWellKnownSid(user.User.Sid, WinLocalSystemSid),
         "CALLER_USER_SHAPE");
    t.user_size = GetLengthSid(user.User.Sid);
    std::memcpy(t.user.data(), user.User.Sid, t.user_size);
    bytes.fill(0U);
    got = 0U;
    st::win(GetTokenInformation(token, TokenOwner, bytes.data(), static_cast<DWORD>(bytes.size()), &got),
            "CALLER_OWNER");
    need(got >= sizeof(TOKEN_OWNER) && got <= bytes.size(), "CALLER_OWNER_EXTENT");
    TOKEN_OWNER owner{};
    std::memcpy(&owner, bytes.data(), sizeof(owner));
    need(bounded_sid(owner.Owner, bytes.data(), got), "CALLER_OWNER_SHAPE");
    std::memcpy(t.default_owner.data(), owner.Owner, GetLengthSid(owner.Owner));
    no_backup_restore(token);
    const auto last = statistics(token);
    need(same_statistics(first, last), "CALLER_STATISTICS_REPEAT");
    c.caller.authentication = luid(first.AuthenticationId);
    need(close_raw(c, o), "CALLER_TOKEN_CLOSE");
    no_thread_token(c, after_thread);
}

// Stack-owned absolute descriptor and ACL. No SDDL text owner, LocalAlloc,
// privilege adjustment, inherited caller-wide grant or raw pointer escape.
class Security final {
  public:
    Security(st::Token& token, bool directory) {
        DWORD system_size = static_cast<DWORD>(system_.size());
        st::win(CreateWellKnownSid(WinLocalSystemSid, nullptr, system_.data(), &system_size), "FIXTURE_SYSTEM_SID");
        need(system_size > 0U && system_size <= system_.size() && IsValidSid(system_.data()), "SYSTEM_SID_SHAPE");
        st::win(InitializeSecurityDescriptor(&descriptor_, SECURITY_DESCRIPTOR_REVISION), "FIXTURE_SD");
        auto* acl = reinterpret_cast<PACL>(acl_.data());
        st::win(InitializeAcl(acl, static_cast<DWORD>(acl_.size()), ACL_REVISION), "FIXTURE_ACL");
        const DWORD flags = directory ? OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE : 0U;
        st::win(AddAccessAllowedAceEx(acl, ACL_REVISION, flags, FILE_ALL_ACCESS, token.user.data()),
                "FIXTURE_USER_ACE");
        st::win(AddAccessAllowedAceEx(acl, ACL_REVISION, flags, FILE_ALL_ACCESS, system_.data()), "FIXTURE_SYSTEM_ACE");
        st::win(SetSecurityDescriptorOwner(&descriptor_, token.user.data(), FALSE), "FIXTURE_SD_OWNER");
        st::win(SetSecurityDescriptorDacl(&descriptor_, TRUE, acl, FALSE), "FIXTURE_SD_DACL");
        constexpr auto protected_dacl = static_cast<SECURITY_DESCRIPTOR_CONTROL>(SE_DACL_PROTECTED);
        st::win(SetSecurityDescriptorControl(&descriptor_, protected_dacl, protected_dacl), "FIXTURE_SD_PROTECTED");
        attributes_.nLength = static_cast<DWORD>(sizeof(attributes_));
        attributes_.lpSecurityDescriptor = &descriptor_;
        attributes_.bInheritHandle = FALSE;
    }
    Security(const Security&) = delete;
    Security& operator=(const Security&) = delete;
    [[nodiscard]] SECURITY_ATTRIBUTES* attributes() noexcept {
        return &attributes_;
    }

  private:
    SECURITY_DESCRIPTOR descriptor_{};
    SECURITY_ATTRIBUTES attributes_{};
    alignas(ACL) std::array<unsigned char, 1024> acl_{};
    alignas(DWORD) std::array<unsigned char, SECURITY_MAX_SID_SIZE> system_{};
};
[[nodiscard]] inline DWORD volume() {
    std::array<wchar_t, 128> observed{};
    const DWORD n = GetEnvironmentVariableW(L"RUNNER_TEMP", observed.data(), static_cast<DWORD>(observed.size()));
    need(n > 0U && n < observed.size() && observed[n] == L'\0' && std::wstring_view(observed.data(), n) == temp,
         "RUNNER_TEMP_EXACT");
    need(GetDriveTypeW(drive) == DRIVE_FIXED, "FIXTURE_FIXED_DRIVE");
    std::array<wchar_t, 32> name{};
    st::win(GetVolumePathNameW(temp, name.data(), static_cast<DWORD>(name.size())), "FIXTURE_VOLUME_ROOT");
    const auto root_end = std::find(name.begin(), name.end(), L'\0');
    need(root_end != name.end() &&
             std::wstring_view(name.data(), static_cast<std::size_t>(root_end - name.begin())) == drive,
         "FIXTURE_VOLUME_EXACT");
    name.fill(L'\0');
    DWORD serial = 0U;
    st::win(GetVolumeInformationW(drive, nullptr, 0U, &serial, nullptr, nullptr, name.data(),
                                  static_cast<DWORD>(name.size())),
            "FIXTURE_VOLUME_FS");
    const auto fs_end = std::find(name.begin(), name.end(), L'\0');
    need(serial != 0U && fs_end != name.end() &&
             std::wstring_view(name.data(), static_cast<std::size_t>(fs_end - name.begin())) == L"NTFS",
         "FIXTURE_NTFS");
    return serial;
}
inline void final_name(HANDLE held, const wchar_t* expected) {
    std::array<wchar_t, 521> observed{};
    observed.fill(static_cast<wchar_t>(0xffffU));
    const DWORD n = GetFinalPathNameByHandleW(held, observed.data(), static_cast<DWORD>(observed.size()),
                                              FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    need(n > 0U && n < observed.size() && observed[n] == L'\0' && std::wstring_view(observed.data(), n) == expected,
         "FIXTURE_FINAL_NAME");
}
[[nodiscard]] inline Identity identity(const FILE_ID_INFO& key) noexcept {
    Identity result{};
    std::copy_n(key.FileId.Identifier, result.size(), result.begin());
    return result;
}
[[nodiscard]] inline Mark convert(const FILE_BASIC_INFO& basic) {
    need(basic.CreationTime.QuadPart > 0 && basic.LastWriteTime.QuadPart > 0 && basic.ChangeTime.QuadPart > 0,
         "FIXTURE_TIME");
    return {static_cast<std::uint64_t>(basic.CreationTime.QuadPart),
            static_cast<std::uint64_t>(basic.LastWriteTime.QuadPart),
            static_cast<std::uint64_t>(basic.ChangeTime.QuadPart), basic.FileAttributes};
}
[[nodiscard]] inline st::Mark observed_mark(HANDLE held, bool directory, DWORD extent, const wchar_t* final) {
    need(GetFileType(held) == FILE_TYPE_DISK, "FIXTURE_DISK_HANDLE");
    const auto m = st::ordinary(held, directory, extent);
    need(m.key.VolumeSerialNumber != 0U && valid_mark(convert(m.b), directory), "FIXTURE_MARK_SHAPE");
    final_name(held, final);
    return m;
}
inline void bind_directory_mark(Context& c, std::size_t index) {
    need(index < directory_roles.size() && !c.unknown, "FIXTURE_DIR_INDEX");
    const auto& role = directory_roles[index];
    const auto slot = directory_begin + index;
    const auto m = observed_mark(handle(c, slot), true, 0U, role.final);
    if (index != 0U)
        need(m.key.VolumeSerialNumber == c.directories[0].key.VolumeSerialNumber, "FIXTURE_DIR_VOLUME");
    for (std::size_t j = 0; j < index; ++j)
        need(!st::same(m.key, c.directories[j].key), "FIXTURE_DIR_ALIAS");
    c.directories[index] = m;
    if (index + 1U == directory_roles.size())
        st::own_acl(handle(c, slot), c.caller.token, true);
}
inline void hold_directory(Context& c, std::size_t index) {
    need(index < directory_roles.size(), "FIXTURE_DIR_INDEX");
    const auto& role = directory_roles[index];
    open_file(c, directory_begin + index, role.path, FILE_READ_ATTRIBUTES | READ_CONTROL | FILE_LIST_DIRECTORY,
              FILE_SHARE_READ | FILE_SHARE_WRITE, OPEN_EXISTING,
              FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT);
    bind_directory_mark(c, index);
}
inline void root_recheck(Context& c, const Expected* expected) {
    need(c.volume_serial32 != 0U && volume() == c.volume_serial32, "FIXTURE_VOLUME_REPEAT");
    for (std::size_t i = 0; i < directory_roles.size(); ++i) {
        const auto m = observed_mark(handle(c, directory_begin + i), true, 0U, directory_roles[i].final);
        need(st::same(m.key, c.directories[i].key), "FIXTURE_DIR_REPEAT");
        if (i + 1U == directory_roles.size()) {
            st::own_acl(handle(c, directory_root), c.caller.token, true);
            if (expected != nullptr)
                need(m.key.VolumeSerialNumber == expected->volume && identity(m.key) == expected->root &&
                         convert(m.b) == expected->root_mark,
                     "FIXTURE_ROOT_EXPECTED");
            c.directories[i] = m;
        }
    }
}
inline void open_root(Context& c, bool create) {
    c.volume_serial32 = volume();
    for (std::size_t i = 0; i + 1U < directory_roles.size(); ++i)
        hold_directory(c, i);
    if (create) {
        Security security(c.caller.token, true);
        // Sole new sterile sibling. Windows 11 24H2 / Server 2025
        // CreateDirectory2W returns the creating handle itself. Reserve
        // the slot before the call; no path reopen, redirection or fallback.
        // Delete-sharing remains denied until this original owner retires.
        auto& root_owner = c.raw[directory_root];
        reserve(root_owner);
        root_owner.value = CreateDirectory2W(
            root_path, FILE_READ_ATTRIBUTES | READ_CONTROL | FILE_LIST_DIRECTORY | SYNCHRONIZE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, DIRECTORY_FLAGS_DISALLOW_PATH_REDIRECTS, security.attributes());
        if (root_owner.value == INVALID_HANDLE_VALUE) {
            const DWORD error = GetLastError();
            root_owner.state = OwnerState::no_handle;
            st::stop("FIXTURE_ROOT_CREATE_NEW", error);
        }
        // Null or alias is sticky unknown, never passed to CloseHandle.
        admit_raw(c, root_owner);
        bind_directory_mark(c, directory_roles.size() - 1U);
    } else {
        hold_directory(c, directory_roles.size() - 1U);
    }
    root_recheck(c, nullptr);
}
inline void members(Context& c, std::size_t index, bool expected_file) {
    need(index < c.finds.size() && !c.unknown, "FIXTURE_FIND_SLOT");
    auto& o = c.finds[index];
    need(o.state == OwnerState::empty, "FIXTURE_FIND_REUSE");
    o.state = OwnerState::reserved;
    WIN32_FIND_DATAW data{};
    o.value = FindFirstFileW(search_path, &data);
    if (o.value == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        o.state = OwnerState::no_handle;
        need(!expected_file && error == ERROR_FILE_NOT_FOUND, "FIXTURE_FIND_EMPTY");
        return;
    }
    if (!distinct(c, o.value, nullptr, &o)) {
        o.state = OwnerState::acquire_unknown;
        c.unknown = true;
        st::stop("FIXTURE_FIND_UNKNOWN");
    }
    o.state = OwnerState::owned;
    unsigned rows = 0U, files = 0U;
    bool ok = true, eof = false, dot_seen = false, dotdot_seen = false;
    for (;;) {
        ++rows;
        if (rows > 3U) {
            ok = false;
            break;
        }
        const auto* name_end = std::find(data.cFileName, data.cFileName + MAX_PATH, L'\0');
        if (name_end == data.cFileName + MAX_PATH) {
            ok = false;
            break;
        }
        const std::wstring_view name(data.cFileName, static_cast<std::size_t>(name_end - data.cFileName));
        const bool dot = name == L".";
        const bool dotdot = name == L"..";
        if (dot || dotdot) {
            auto& seen = dot ? dot_seen : dotdot_seen;
            if (seen || (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U)
                ok = false;
            seen = true;
        } else {
            ++files;
            if (!expected_file || name != leaf ||
                (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | refused_attrs)) != 0U)
                ok = false;
        }
        if (!FindNextFileW(o.value, &data)) {
            eof = GetLastError() == ERROR_NO_MORE_FILES;
            break;
        }
    }
    const bool closed = close_find(c, o);
    need(closed && ok && eof && files == (expected_file ? 1U : 0U), "FIXTURE_MEMBER_ROSTER");
}
inline void default_stream(Context& c, HANDLE held, DWORD extent) {
    c.stream.fill(0xa5U);
    st::win(GetFileInformationByHandleEx(held, FileStreamInfo, c.stream.data(), static_cast<DWORD>(c.stream.size())),
            "FIXTURE_STREAM_INFO");
    DWORD next = 1U, name_bytes = 0U;
    LONGLONG size = -1, allocated = -1;
    std::memcpy(&next, c.stream.data(), sizeof(next));
    std::memcpy(&name_bytes, c.stream.data() + 4U, sizeof(name_bytes));
    std::memcpy(&size, c.stream.data() + 8U, sizeof(size));
    std::memcpy(&allocated, c.stream.data() + 16U, sizeof(allocated));
    need(next == 0U && name_bytes == 14U && size == static_cast<LONGLONG>(extent) && allocated >= 0 &&
             std::memcmp(c.stream.data() + 24U, L"::$DATA", 14U) == 0,
         "FIXTURE_DEFAULT_STREAM");
}
[[nodiscard]] inline st::Mark file_mark(Context& c, std::size_t slot, DWORD extent, const Expected* expected) {
    const HANDLE held = handle(c, slot);
    const auto m = observed_mark(held, false, extent, file_final);
    st::own_acl(held, c.caller.token, false);
    default_stream(c, held, extent);
    need(m.key.VolumeSerialNumber == c.directories.back().key.VolumeSerialNumber, "FIXTURE_FILE_VOLUME");
    for (const auto& d : c.directories)
        need(!st::same(m.key, d.key), "FIXTURE_FILE_DIR_ALIAS");
    if (expected != nullptr)
        need(m.key.VolumeSerialNumber == expected->volume && identity(m.key) == expected->file &&
                 convert(m.b) == expected->file_mark,
             "FIXTURE_FILE_EXPECTED");
    return m;
}
[[nodiscard]] inline bool close_scope(Context& c) noexcept {
    if (c.unknown || c.request_possible)
        return false;
    for (std::size_t i = directory_roles.size(); i > 0U; --i) {
        auto& o = c.raw[directory_begin + i - 1U];
        if (!close_raw(c, o))
            return false;
    }
    return true;
}
// Known partial no-request failure only. Unknown acquisition/retirement or
// possible outstanding I/O retains the entire process custodian. Closing the
// process is never promoted into evidence of individual I/O completion.
inline void retire_known_failure(Context& c) noexcept {
    if (c.unknown || c.request_possible)
        return;
    for (std::size_t i = c.finds.size(); i > 0U; --i) {
        auto& o = c.finds[i - 1U];
        if (o.state == OwnerState::owned && !close_find(c, o))
            return;
    }
    for (std::size_t i = c.raw.size(); i > 0U; --i) {
        auto& o = c.raw[i - 1U];
        if (o.state == OwnerState::owned && !close_raw(c, o))
            return;
    }
}
}  // namespace flitzfs::clean_product::native_cancel_fixture::win32
