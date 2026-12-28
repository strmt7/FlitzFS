// Original independent Windows clean generation development executable.
// Source-only until exact Windows stock compile and protected fixture qualification.
// No overwrite, delete, legacy FlitzFS, CFAPI, driver, network, or Store API.
#ifndef _WIN32
#error Windows clean file route only
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <aclapi.h>
#if !defined(NTDDI_WIN11_GE) || NTDDI_VERSION < NTDDI_WIN11_GE
#error Windows 11 24H2 (SDK 26100) or later source profile required
#endif
#include "clean_file_core.hpp"
#include "clean_generation_recovery.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace cg = flitzfs::clean_generation;
namespace core = flitzfs::clean_product;
namespace rec = cg::recovery;
constexpr std::size_t path_cap = 240U;
constexpr std::size_t owner_cap = 64U;
constexpr std::size_t file_cap = cg::max_logical;
constexpr std::size_t body_chunk = cg::chunk_bytes;
constexpr DWORD bad_attrs = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_OFFLINE |
                            FILE_ATTRIBUTE_SPARSE_FILE | FILE_ATTRIBUTE_ENCRYPTED | FILE_ATTRIBUTE_RECALL_ON_OPEN |
                            FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
constexpr wchar_t manifest_name[] = L"manifest.cg1";
constexpr wchar_t payload_name[] = L"payload.cg1";
constexpr wchar_t commit_name[] = L"commit.cg1";
constexpr wchar_t temp_suffix[] = L".flitz-incomplete";

struct Hold {
    const char* label;
};
void require(bool ok, const char* label) {
    if (!ok) {
        throw Hold{label};
    }
}
enum class SlotKind : unsigned char { none, file, directory, token };
enum class SlotState : unsigned char { empty, reserved, live, retire_attempted, retired, unknown };
struct Slot {
    HANDLE value{INVALID_HANDLE_VALUE};
    SlotKind kind{SlotKind::none};
    SlotState state{SlotState::empty};
};

// Win32 ordinary returned failure is a known no-handle result. Every success
// goes into a reserved distinct slot before any subsequent observation.
// Close failure is sticky: no retry, numerical probe or successor.
class Owners {
  public:
    Owners() = default;
    Owners(const Owners&) = delete;
    Owners& operator=(const Owners&) = delete;
    ~Owners() = default;  // explicit retirement by outer command, never hide failure

    [[nodiscard]] std::size_t reserve() {
        require(!unknown_, "CLEAN_WIN_OWNER_UNKNOWN");
        require(used_ < slots_.size(), "CLEAN_WIN_OWNER_CAP");
        const auto i = used_;
        ++used_;
        slots_[i].state = SlotState::reserved;
        return i;
    }
    void admit(std::size_t i, HANDLE h, SlotKind kind) {
        require(i < used_ && slots_[i].state == SlotState::reserved && kind != SlotKind::none, "CLEAN_WIN_SLOT");
        // Preserve the returned numeric value before checking it. In a
        // contradictory return we cannot infer which owner, if any, is real.
        slots_[i] = Slot{h, kind, SlotState::unknown};
        if (h == nullptr || h == INVALID_HANDLE_VALUE) {
            unknown_ = true;
            throw Hold{"CLEAN_WIN_OWNER_INVALID"};
        }
        bool alias = false;
        for (std::size_t n = 0; n < used_; ++n) {
            if (n != i && slots_[n].value == h &&
                (slots_[n].state == SlotState::live || slots_[n].state == SlotState::unknown ||
                 slots_[n].state == SlotState::retire_attempted)) {
                slots_[n].state = SlotState::unknown;
                alias = true;
            }
        }
        if (alias) {
            unknown_ = true;
            throw Hold{"CLEAN_WIN_OWNER_ALIAS"};
        }
        slots_[i].state = SlotState::live;
    }
    [[nodiscard]] HANDLE get(std::size_t i) const {
        require(!unknown_ && i < used_ && slots_[i].state == SlotState::live, "CLEAN_WIN_OWNER_UNKNOWN");
        return slots_[i].value;
    }
    [[nodiscard]] std::size_t open(const std::wstring& path, DWORD access, DWORD share, DWORD disposition, DWORD flags,
                                   SlotKind kind) {
        const auto i = reserve();
        const auto h = CreateFileW(path.c_str(), access, share, nullptr, disposition, flags, nullptr);
        require(h != INVALID_HANDLE_VALUE, "CLEAN_WIN_OPEN");
        admit(i, h, kind);
        return i;
    }
    void close(std::size_t i) {
        require(!unknown_, "CLEAN_WIN_OWNER_UNKNOWN");
        require(i < used_ && slots_[i].state == SlotState::live, "CLEAN_WIN_RETIRE_STATE");
        if (!retire_one(slots_[i])) {
            throw Hold{"CLEAN_WIN_CLOSE_UNKNOWN"};
        }
    }
    void unknown_descriptor(HLOCAL raw) noexcept {
        // This is a separate LocalFree owner, never a kernel handle. No
        // subsequent ACL acquisition can start after this sticky uncertainty.
        uncertain_descriptor_ = raw;
        unknown_ = true;
    }
    [[nodiscard]] bool retire_all() noexcept {
        // Any earlier unknown alias, acquisition, descriptor or close is a
        // process-wide HOLD. Do not explicitly retire another native owner.
        if (unknown_) {
            return false;
        }
        for (std::size_t i = used_; i != 0; --i) {
            auto& s = slots_[i - 1];
            if (s.state == SlotState::live && !retire_one(s)) {
                return false;
            }
        }
        return true;
    }

  private:
    [[nodiscard]] bool retire_one(Slot& s) noexcept {
        // Retain the exact raw value even on failure. Mark the sole attempt
        // first; never retry an uncertain or ambiguous numeric owner.
        s.state = SlotState::retire_attempted;
        if (!CloseHandle(s.value)) {
            s.state = SlotState::unknown;
            unknown_ = true;
            return false;
        }
        s.state = SlotState::retired;
        return true;
    }
    std::array<Slot, owner_cap> slots_{};
    std::size_t used_{};
    HLOCAL uncertain_descriptor_{nullptr};
    bool unknown_{false};
};

[[nodiscard]] wchar_t upper_ascii(wchar_t c) noexcept {
    return c >= L'a' && c <= L'z' ? static_cast<wchar_t>(c - L'a' + L'A') : c;
}
[[nodiscard]] bool reserved_component(std::wstring_view part) {
    const auto dot = part.find(L'.');
    auto base = std::wstring(part.substr(0, dot));
    std::transform(base.begin(), base.end(), base.begin(), upper_ascii);
    if (base == L"CON" || base == L"PRN" || base == L"AUX" || base == L"NUL" || base == L"CONIN$" ||
        base == L"CONOUT$" || base == L"CLOCK$") {
        return true;
    }
    if (base.size() == 4U && (base.starts_with(L"COM") || base.starts_with(L"LPT"))) {
        const auto c = base[3];
        return (c >= L'1' && c <= L'9') || c == L'\u00b9' || c == L'\u00b2' || c == L'\u00b3';
    }
    return false;
}
void component(std::wstring_view part) {
    require(!part.empty() && part.size() <= 128U && part != L"." && part != L".." && part.back() != L' ' &&
                part.back() != L'.' && !reserved_component(part),
            "CLEAN_WIN_PATH_COMPONENT");
    for (std::size_t i = 0; i < part.size(); ++i) {
        const auto c = static_cast<unsigned int>(part[i]);
        require(c >= 32U && c != 127U && part[i] != L':' && part[i] != L'/' && part[i] != L'\\' && part[i] != L'"' &&
                    part[i] != L'<' && part[i] != L'>' && part[i] != L'|' && part[i] != L'?' && part[i] != L'*',
                "CLEAN_WIN_PATH_CHARACTER");
        if (c >= 0xd800U && c <= 0xdbffU) {
            require(i + 1U < part.size(), "CLEAN_WIN_PATH_UTF16");
            const auto next = static_cast<unsigned int>(part[i + 1U]);
            require(next >= 0xdc00U && next <= 0xdfffU, "CLEAN_WIN_PATH_UTF16");
            ++i;
        } else {
            require(c < 0xdc00U || c > 0xdfffU, "CLEAN_WIN_PATH_UTF16");
        }
    }
}
struct Path {
    std::wstring root;
    std::vector<std::wstring> parts;
};
[[nodiscard]] Path parse_path(std::wstring_view p) {
    require(p.size() >= 4U && p.size() <= path_cap && p[0] >= L'A' && p[0] <= L'Z' && p[1] == L':' && p[2] == L'\\',
            "CLEAN_WIN_PATH_ABSOLUTE");
    Path result{std::wstring(p.substr(0, 3)), {}};
    std::size_t at = 3U;
    while (at < p.size()) {
        const auto end = p.find(L'\\', at);
        const auto n = (end == std::wstring_view::npos ? p.size() : end) - at;
        const auto part = p.substr(at, n);
        component(part);
        require(result.parts.size() < 12U, "CLEAN_WIN_PATH_DEPTH");
        result.parts.emplace_back(part);
        if (end == std::wstring_view::npos) {
            break;
        }
        at = end + 1U;
        require(at < p.size(), "CLEAN_WIN_PATH_TRAILING");
    }
    require(!result.parts.empty(), "CLEAN_WIN_PATH_ROOT");
    return result;
}
[[nodiscard]] std::wstring child(const std::wstring& parent, std::wstring_view leaf) {
    component(leaf);
    auto p = parent;
    if (p.back() != L'\\') {
        p.push_back(L'\\');
    }
    p.append(leaf);
    require(p.size() <= path_cap, "CLEAN_WIN_PATH_CAP");
    return p;
}
[[nodiscard]] std::wstring extended(const std::wstring& p) {
    return L"\\\\?\\" + p;
}
[[nodiscard]] bool luid_eq(const LUID& a, const LUID& b) noexcept {
    return a.LowPart == b.LowPart && a.HighPart == b.HighPart;
}
struct UserSid {
    std::array<BYTE, SECURITY_MAX_SID_SIZE> bytes{};
    DWORD extent{};
    [[nodiscard]] PSID sid() const noexcept {
        return const_cast<BYTE*>(bytes.data());
    }
};
[[nodiscard]] UserSid token_gate(Owners& owners) {
    // Refuse an elevated or impersonating operation, including enabled backup
    // or restore privileges that could change directory-open access semantics.
    // This one-thread CLI has no mutator or token adjustment path.
    auto ti = owners.reserve();
    HANDLE thread_token = nullptr;
    if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &thread_token)) {
        owners.admit(ti, thread_token, SlotKind::token);
        owners.close(ti);
        throw Hold{"CLEAN_WIN_IMPERSONATION"};
    }
    require(GetLastError() == ERROR_NO_TOKEN, "CLEAN_WIN_THREAD_TOKEN_UNKNOWN");
    auto pi = owners.reserve();
    HANDLE process_token = nullptr;
    require(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &process_token) != FALSE, "CLEAN_WIN_PROCESS_TOKEN");
    owners.admit(pi, process_token, SlotKind::token);
    TOKEN_ELEVATION elevation{};
    DWORD got = 0;
    require(GetTokenInformation(owners.get(pi), TokenElevation, &elevation, static_cast<DWORD>(sizeof(elevation)),
                                &got) != FALSE &&
                got == sizeof(elevation) && elevation.TokenIsElevated == 0,
            "CLEAN_WIN_ELEVATION");
    LUID backup{}, restore{};
    require(LookupPrivilegeValueW(nullptr, L"SeBackupPrivilege", &backup) != FALSE &&
                LookupPrivilegeValueW(nullptr, L"SeRestorePrivilege", &restore) != FALSE && !luid_eq(backup, restore),
            "CLEAN_WIN_PRIVILEGE_LOOKUP");
    constexpr std::size_t max_rows = 128U;
    constexpr std::size_t extent = offsetof(TOKEN_PRIVILEGES, Privileges) + max_rows * sizeof(LUID_AND_ATTRIBUTES);
    alignas(TOKEN_PRIVILEGES) std::array<std::byte, extent> buf{};
    got = 0;
    require(GetTokenInformation(owners.get(pi), TokenPrivileges, buf.data(), static_cast<DWORD>(buf.size()), &got) !=
                    FALSE &&
                got >= offsetof(TOKEN_PRIVILEGES, Privileges) && got <= buf.size(),
            "CLEAN_WIN_PRIVILEGE_READ");
    DWORD count = 0;
    std::memcpy(&count, buf.data(), sizeof(count));
    require(count <= max_rows && got == offsetof(TOKEN_PRIVILEGES, Privileges) +
                                            static_cast<std::size_t>(count) * sizeof(LUID_AND_ATTRIBUTES),
            "CLEAN_WIN_PRIVILEGE_SHAPE");
    for (DWORD i = 0; i < count; ++i) {
        LUID_AND_ATTRIBUTES row{};
        const auto pos = offsetof(TOKEN_PRIVILEGES, Privileges) + static_cast<std::size_t>(i) * sizeof(row);
        std::memcpy(&row, buf.data() + pos, sizeof(row));
        if (luid_eq(row.Luid, backup) || luid_eq(row.Luid, restore)) {
            require((row.Attributes & SE_PRIVILEGE_ENABLED) == 0U, "CLEAN_WIN_BACKUP_RESTORE_ENABLED");
        }
    }
    alignas(TOKEN_USER) std::array<std::byte, 512U> user_buf{};
    got = 0;
    require(GetTokenInformation(owners.get(pi), TokenUser, user_buf.data(), static_cast<DWORD>(user_buf.size()),
                                &got) != FALSE &&
                got >= sizeof(TOKEN_USER) && got <= user_buf.size(),
            "CLEAN_WIN_USER_TOKEN");
    TOKEN_USER token_user{};
    std::memcpy(&token_user, user_buf.data(), sizeof(token_user));
    const auto base = reinterpret_cast<std::uintptr_t>(user_buf.data());
    const auto ptr = reinterpret_cast<std::uintptr_t>(token_user.User.Sid);
    require(ptr >= base && ptr - base <= got && got - (ptr - base) >= 8U, "CLEAN_WIN_USER_SID_RANGE");
    const auto offset = static_cast<std::size_t>(ptr - base);
    const auto count_sid = std::to_integer<unsigned>(user_buf[offset + 1U]);
    const auto size = 8U + 4U * count_sid;
    UserSid user{};
    require(size <= user.bytes.size() && size <= got - offset && IsValidSid(token_user.User.Sid) != FALSE &&
                GetLengthSid(token_user.User.Sid) == size,
            "CLEAN_WIN_USER_SID_SHAPE");
    std::memcpy(user.bytes.data(), user_buf.data() + offset, size);
    user.extent = static_cast<DWORD>(size);
    owners.close(pi);
    return user;
}
struct Mark {
    FILE_ID_INFO id{};
    FILE_BASIC_INFO basic{};
    FILE_STANDARD_INFO standard{};
};
[[nodiscard]] bool same_id(const FILE_ID_INFO& a, const FILE_ID_INFO& b) noexcept {
    return a.VolumeSerialNumber == b.VolumeSerialNumber &&
           std::memcmp(a.FileId.Identifier, b.FileId.Identifier, sizeof(a.FileId.Identifier)) == 0;
}
[[nodiscard]] bool same_file_mark(const Mark& a, const Mark& b) noexcept {
    return same_id(a.id, b.id) && a.basic.CreationTime.QuadPart == b.basic.CreationTime.QuadPart &&
           a.basic.LastWriteTime.QuadPart == b.basic.LastWriteTime.QuadPart &&
           a.basic.ChangeTime.QuadPart == b.basic.ChangeTime.QuadPart &&
           a.basic.FileAttributes == b.basic.FileAttributes &&
           a.standard.EndOfFile.QuadPart == b.standard.EndOfFile.QuadPart &&
           a.standard.NumberOfLinks == b.standard.NumberOfLinks &&
           a.standard.DeletePending == b.standard.DeletePending && a.standard.Directory == b.standard.Directory;
}
void exact_final(HANDLE h, const std::wstring& expected) {
    std::array<wchar_t, path_cap + 16U> got{};
    const auto n = GetFinalPathNameByHandleW(h, got.data(), static_cast<DWORD>(got.size()),
                                             FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    require(n > 0 && n < got.size() && got[n] == L'\0' && std::wstring_view(got.data(), n) == extended(expected),
            "CLEAN_WIN_FINAL_PATH");
}
void exact_default_stream(HANDLE h, std::uint64_t size) {
    constexpr wchar_t name[] = L"::$DATA";
    alignas(FILE_STREAM_INFO) std::array<std::byte, 4096U> raw{};
    require(GetFileInformationByHandleEx(h, FileStreamInfo, raw.data(), static_cast<DWORD>(raw.size())) != FALSE,
            "CLEAN_WIN_STREAM_INFO");
    constexpr auto off = offsetof(FILE_STREAM_INFO, StreamName);
    FILE_STREAM_INFO header{};
    static_assert(off <= sizeof(header));
    std::memcpy(&header, raw.data(), off);
    require(header.NextEntryOffset == 0 && header.StreamNameLength == sizeof(name) - sizeof(wchar_t) &&
                header.StreamSize.QuadPart >= 0 && static_cast<std::uint64_t>(header.StreamSize.QuadPart) == size &&
                std::memcmp(raw.data() + off, name, sizeof(name) - sizeof(wchar_t)) == 0,
            "CLEAN_WIN_STREAM_SHAPE");
}
[[nodiscard]] Mark mark(HANDLE h, bool directory, const std::wstring& path) {
    Mark m{};
    require(
        GetFileType(h) == FILE_TYPE_DISK &&
            GetFileInformationByHandleEx(h, FileIdInfo, &m.id, static_cast<DWORD>(sizeof(m.id))) != FALSE &&
            GetFileInformationByHandleEx(h, FileBasicInfo, &m.basic, static_cast<DWORD>(sizeof(m.basic))) != FALSE &&
            GetFileInformationByHandleEx(h, FileStandardInfo, &m.standard, static_cast<DWORD>(sizeof(m.standard))) !=
                FALSE,
        "CLEAN_WIN_FILE_IDENTITY");
    require(m.id.VolumeSerialNumber != 0 &&
                std::any_of(std::begin(m.id.FileId.Identifier), std::end(m.id.FileId.Identifier),
                            [](unsigned char b) { return b != 0U; }) &&
                (m.basic.FileAttributes & bad_attrs) == 0U && (m.standard.Directory != FALSE) == directory &&
                m.standard.DeletePending == FALSE &&
                ((m.basic.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) == directory,
            "CLEAN_WIN_FILE_SHAPE");
    exact_final(h, path);
    if (!directory) {
        require(m.standard.NumberOfLinks == 1 && m.standard.EndOfFile.QuadPart >= 0, "CLEAN_WIN_FILE_LINKS_OR_EXTENT");
        exact_default_stream(h, static_cast<std::uint64_t>(m.standard.EndOfFile.QuadPart));
    }
    return m;
}
struct Dir {
    std::size_t slot{};
    std::wstring path;
    FILE_ID_INFO id{};
};

class Tree {
  public:
    Tree(Owners& owners, const Path& p, bool include_leaf) : owners_(owners) {
        require(GetDriveTypeW(p.root.c_str()) == DRIVE_FIXED, "CLEAN_WIN_DRIVE");
        dirs_.reserve(p.parts.size() + 1U);
        add(p.root);
        std::array<wchar_t, 16> fs{};
        require(GetVolumeInformationByHandleW(owners_.get(dirs_.front().slot), nullptr, 0, nullptr, nullptr, nullptr,
                                              fs.data(), static_cast<DWORD>(fs.size())) != FALSE &&
                    fs[4] == L'\0' && std::wstring_view(fs.data(), 4U) == L"NTFS",
                "CLEAN_WIN_NTFS");
        const auto count = p.parts.size() - (include_leaf ? 0U : 1U);
        for (std::size_t i = 0; i < count; ++i) {
            add(child(dirs_.back().path, p.parts[i]));
        }
        repeat();
    }
    Tree(const Tree&) = delete;
    Tree& operator=(const Tree&) = delete;
    ~Tree() = default;  // outer closes all on exception
    [[nodiscard]] const Dir& parent() const {
        return dirs_.back();
    }
    void repeat() const {
        for (const auto& d : dirs_) {
            require(same_id(mark(owners_.get(d.slot), true, d.path).id, d.id), "CLEAN_WIN_DIRECTORY_CHANGED");
        }
    }
    void create_append(const std::wstring& path) {
        repeat();
        const auto slot = owners_.reserve();
        const auto name = extended(path);
        const auto h =
            CreateDirectory2W(name.c_str(), FILE_READ_ATTRIBUTES | FILE_TRAVERSE | READ_CONTROL,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, DIRECTORY_FLAGS_DISALLOW_PATH_REDIRECTS, nullptr);
        // Official prose describes zero failure while its example checks an
        // invalid handle. Both are refused, without a path-open fallback.
        require(h != nullptr && h != INVALID_HANDLE_VALUE, "CLEAN_WIN_DIRECTORY_CREATE_NEW");
        owners_.admit(slot, h, SlotKind::directory);
        add_held(slot, path);
        repeat();
    }
    void close() {
        repeat();
        for (std::size_t i = dirs_.size(); i != 0; --i) {
            owners_.close(dirs_[i - 1U].slot);
        }
        dirs_.clear();
    }

  private:
    void add(const std::wstring& p) {
        auto slot = owners_.open(extended(p), FILE_READ_ATTRIBUTES | FILE_TRAVERSE | READ_CONTROL,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE, OPEN_EXISTING,
                                 FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::directory);
        add_held(slot, p);
    }
    void add_held(std::size_t slot, const std::wstring& p) {
        auto m = mark(owners_.get(slot), true, p);
        if (!dirs_.empty()) {
            require(m.id.VolumeSerialNumber == dirs_.front().id.VolumeSerialNumber, "CLEAN_WIN_DIRECTORY_VOLUME");
        }
        for (const auto& d : dirs_) {
            require(!same_id(d.id, m.id), "CLEAN_WIN_DIRECTORY_ALIAS");
        }
        dirs_.push_back(Dir{slot, p, m.id});
    }
    Owners& owners_;
    std::vector<Dir> dirs_;
};

// Require a simple private destination DACL for P1. Neither current user SID
// nor ACL contents are exported. The initial fixture must create this private
// parent beforehand. This does not claim containment against a different
// process already running as the same user or SYSTEM.
void private_acl(Owners& owners, HANDLE handle, const UserSid& user, bool directory) {
    std::array<BYTE, SECURITY_MAX_SID_SIZE> system{};
    DWORD system_extent = static_cast<DWORD>(system.size());
    require(CreateWellKnownSid(WinLocalSystemSid, nullptr, system.data(), &system_extent) != FALSE,
            "CLEAN_WIN_SYSTEM_SID");
    PSID owner = nullptr;
    PACL dacl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const auto rc = GetSecurityInfo(handle, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
                                    &owner, nullptr, &dacl, nullptr, &descriptor);
    if (rc != ERROR_SUCCESS) {
        // A failed call does not establish a returned descriptor owner.
        if (descriptor != nullptr) {
            owners.unknown_descriptor(descriptor);
        }
        throw Hold{"CLEAN_WIN_DIRECTORY_ACL"};
    }
    if (descriptor == nullptr) {
        owners.unknown_descriptor(nullptr);
        throw Hold{"CLEAN_WIN_DIRECTORY_ACL_OWNER"};
    }
    bool live = true;
    auto retire = [&]() noexcept {
        if (live) {
            live = false;
            if (LocalFree(descriptor) != nullptr) {
                owners.unknown_descriptor(descriptor);
                return false;
            }
        }
        return true;
    };
    try {
        require(owner != nullptr && dacl != nullptr && IsValidSecurityDescriptor(descriptor) != FALSE &&
                    IsValidSid(owner) != FALSE && EqualSid(owner, user.sid()) != FALSE && IsValidAcl(dacl) != FALSE,
                "CLEAN_WIN_PRIVATE_DIRECTORY");
        ACL_SIZE_INFORMATION info{};
        require(GetAclInformation(dacl, &info, static_cast<DWORD>(sizeof(info)), AclSizeInformation) != FALSE &&
                    info.AceCount >= 1U && info.AceCount <= 2U && info.AclBytesInUse <= 4096U,
                "CLEAN_WIN_PRIVATE_DACL");
        bool user_seen = false;
        bool system_seen = false;
        for (DWORD i = 0; i < info.AceCount; ++i) {
            void* ptr = nullptr;
            require(GetAce(dacl, i, &ptr) != FALSE && ptr != nullptr, "CLEAN_WIN_PRIVATE_ACE");
            const auto* ace = static_cast<const ACCESS_ALLOWED_ACE*>(ptr);
            constexpr auto sid_off = offsetof(ACCESS_ALLOWED_ACE, SidStart);
            require(ace->Header.AceType == ACCESS_ALLOWED_ACE_TYPE && ace->Header.AceSize >= sid_off + 8U &&
                        (ace->Header.AceFlags & ~(OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE | INHERITED_ACE)) == 0U &&
                        ace->Mask == FILE_ALL_ACCESS &&
                        (!directory || (ace->Header.AceFlags & (OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE)) ==
                                           (OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE)),
                    "CLEAN_WIN_PRIVATE_ACE");
            const auto* sid_bytes = reinterpret_cast<const BYTE*>(ptr) + sid_off;
            const auto sid_extent = 8U + 4U * static_cast<unsigned>(sid_bytes[1]);
            auto sid = const_cast<BYTE*>(sid_bytes);
            require(sid_extent <= static_cast<unsigned>(ace->Header.AceSize - sid_off) && IsValidSid(sid) != FALSE &&
                        GetLengthSid(sid) == sid_extent,
                    "CLEAN_WIN_PRIVATE_ACE_SID");
            if (EqualSid(sid, user.sid()) != FALSE) {
                require(!user_seen, "CLEAN_WIN_PRIVATE_ACE_DUPLICATE");
                user_seen = true;
            } else {
                require(!system_seen && EqualSid(sid, system.data()) != FALSE, "CLEAN_WIN_PRIVATE_ACE_UNEXPECTED");
                system_seen = true;
            }
        }
        require(user_seen, "CLEAN_WIN_PRIVATE_USER_MISSING");
    } catch (...) {
        (void)retire();
        throw;
    }
    require(retire(), "CLEAN_WIN_ACL_CLOSE_UNKNOWN");
}
void private_directory(Owners& owners, const Tree& tree, const UserSid& user) {
    tree.repeat();
    private_acl(owners, owners.get(tree.parent().slot), user, true);
    tree.repeat();
}

[[nodiscard]] cg::Bytes read_body(HANDLE h, std::size_t extent) {
    cg::Bytes out(extent);
    LARGE_INTEGER zero{};
    require(SetFilePointerEx(h, zero, nullptr, FILE_BEGIN) != FALSE, "CLEAN_WIN_REWIND");
    std::size_t done = 0;
    while (done < extent) {
        const auto want = static_cast<DWORD>(std::min(body_chunk, extent - done));
        DWORD n = 0;
        require(ReadFile(h, out.data() + done, want, &n, nullptr) != FALSE && n > 0 && n <= want, "CLEAN_WIN_READ");
        done += static_cast<std::size_t>(n);
    }
    cg::Byte extra{};
    DWORD got = 1U;
    require(ReadFile(h, &extra, 1, &got, nullptr) != FALSE && got == 0U, "CLEAN_WIN_EOF");
    return out;
}
struct Body {
    cg::Bytes bytes;
    Mark held;
};
[[nodiscard]] Body read_twice(Owners& owners, Tree& tree, std::size_t slot, const std::wstring& p,
                              std::size_t max_extent) {
    tree.repeat();
    const auto h = owners.get(slot);
    const auto first = mark(h, false, p);
    require(first.id.VolumeSerialNumber == tree.parent().id.VolumeSerialNumber &&
                static_cast<std::uint64_t>(first.standard.EndOfFile.QuadPart) <= max_extent,
            "CLEAN_WIN_BODY_CAP");
    const auto n = static_cast<std::size_t>(first.standard.EndOfFile.QuadPart);
    auto a = read_body(h, n);
    require(same_file_mark(first, mark(h, false, p)), "CLEAN_WIN_BODY_CHANGED");
    auto b = read_body(h, n);
    require(a == b && same_file_mark(first, mark(h, false, p)), "CLEAN_WIN_BODY_CHANGED");
    tree.repeat();
    return Body{std::move(a), first};
}
[[nodiscard]] Body read_leaf(Owners& owners, Tree& tree, std::wstring_view name, std::size_t cap) {
    const auto p = child(tree.parent().path, name);
    const auto slot = owners.open(extended(p), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::file);
    auto result = read_twice(owners, tree, slot, p, cap);
    owners.close(slot);
    return result;
}
void write_all(HANDLE h, cg::View body) {
    std::size_t done = 0;
    while (done < body.size()) {
        const auto want = static_cast<DWORD>(std::min(body_chunk, body.size() - done));
        DWORD n = 0;
        require(WriteFile(h, body.data() + done, want, &n, nullptr) != FALSE && n > 0 && n <= want, "CLEAN_WIN_WRITE");
        done += static_cast<std::size_t>(n);
    }
    require(FlushFileBuffers(h) != FALSE, "CLEAN_WIN_FLUSH");
}
struct Written {
    Mark mark;
    rec::Witness witness;
};
[[nodiscard]] Written new_body(Owners& owners, Tree& tree, std::wstring_view name, cg::View body, const UserSid& user) {
    private_directory(owners, tree, user);
    require(body.size() <= file_cap, "CLEAN_WIN_OUTPUT_CAP");
    const auto p = child(tree.parent().path, name);
    const auto slot = owners.open(extended(p), GENERIC_READ | GENERIC_WRITE, 0, CREATE_NEW,
                                  FILE_FLAG_OPEN_REPARSE_POINT | FILE_ATTRIBUTE_NORMAL, SlotKind::file);
    const auto h = owners.get(slot);
    private_acl(owners, h, user, false);
    const auto before = mark(h, false, p);
    require(before.id.VolumeSerialNumber == tree.parent().id.VolumeSerialNumber &&
                before.standard.EndOfFile.QuadPart == 0,
            "CLEAN_WIN_NEW_FILE");
    write_all(h, body);
    const auto after = mark(h, false, p);
    require(same_id(before.id, after.id) &&
                static_cast<std::uint64_t>(after.standard.EndOfFile.QuadPart) == body.size(),
            "CLEAN_WIN_WRITE_RESULT");
    private_acl(owners, h, user, false);
    owners.close(slot);  // no cold witness until the writer has retired
    const auto cold_slot = owners.open(extended(p), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                                       FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::file);
    private_acl(owners, owners.get(cold_slot), user, false);
    const auto cold = read_twice(owners, tree, cold_slot, p, body.size());
    private_acl(owners, owners.get(cold_slot), user, false);
    owners.close(cold_slot);
    // Last-write/change metadata can settle on writer close. Compare identity,
    // exact extent and bytes across close, then retain the stable cold mark.
    require(same_id(after.id, cold.held.id) &&
                static_cast<std::uint64_t>(cold.held.standard.EndOfFile.QuadPart) == body.size() &&
                std::equal(cold.bytes.begin(), cold.bytes.end(), body.begin(), body.end()),
            "CLEAN_WIN_COLD_WRITE");
    private_directory(owners, tree, user);
    return Written{cold.held, rec::Witness{body.size(), cg::sha256(body), true, true, true, true, true, true}};
}
[[nodiscard]] cg::Digest digest_text(std::wstring_view s) {
    require(s.size() == 64U, "CLEAN_WIN_DIGEST_TEXT");
    auto nibble = [](wchar_t c) -> unsigned {
        if (c >= L'0' && c <= L'9') {
            return static_cast<unsigned>(c - L'0');
        }
        require(c >= L'a' && c <= L'f', "CLEAN_WIN_DIGEST_TEXT");
        return static_cast<unsigned>(c - L'a') + 10U;
    };
    cg::Digest d{};
    for (std::size_t i = 0; i < d.size(); ++i) {
        d[i] = static_cast<cg::Byte>((nibble(s[2U * i]) << 4U) | nibble(s[2U * i + 1U]));
    }
    require(!cg::zero(cg::View(d)), "CLEAN_WIN_DIGEST_ZERO");
    return d;
}
[[nodiscard]] std::string hex_digest(const cg::Digest& d) {
    constexpr char digits[] = "0123456789abcdef";
    std::string s;
    s.reserve(d.size() * 2U);
    for (auto v : d) {
        s.push_back(digits[v >> 4U]);
        s.push_back(digits[v & 15U]);
    }
    return s;
}
[[nodiscard]] cg::Bytes read_logical(const cg::Reader& reader) {
    cg::Bytes out;
    out.reserve(reader.size());
    for (std::size_t i = 0; i < reader.size();) {
        auto n = std::min(body_chunk, reader.size() - i);
        const auto part = core::read_range(reader, i, n);
        require(part.size() == n, "CLEAN_WIN_READER_EXTENT");
        out.insert(out.end(), part.begin(), part.end());
        i += n;
    }
    require(out.size() == reader.size(), "CLEAN_WIN_READER_EXTENT");
    return out;
}
struct Bundle {
    rec::Record record;
    cg::Bytes logical;
    cg::Digest expected;
    FILE_ID_INFO manifest_id;
    FILE_ID_INFO payload_id;
    FILE_ID_INFO commit_id;
};
[[nodiscard]] Bundle inspect(Owners& owners, Tree& tree, const cg::Digest& expected) {
    // Imported data is verified against the external digest. Its historical
    // writer/flush/close flags are unknown; never fabricate a rec::Witness.
    const auto cp = child(tree.parent().path, commit_name);
    const auto cs = owners.open(extended(cp), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                                FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::file);
    auto c = read_twice(owners, tree, cs, cp, rec::commit_bytes);
    const auto r = rec::decode(cg::View(c.bytes), expected);
    require(r.generation == 1 && cg::zero(cg::View(r.previous_commit)) && cg::zero(cg::View(r.previous_manifest)),
            "CLEAN_WIN_GENERATION_PROFILE");
    const auto mp = child(tree.parent().path, manifest_name);
    const auto pp = child(tree.parent().path, payload_name);
    const auto ms = owners.open(extended(mp), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                                FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::file);
    const auto ps = owners.open(extended(pp), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                                FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::file);
    auto m = read_twice(owners, tree, ms, mp, r.manifest_extent);
    auto p = read_twice(owners, tree, ps, pp, r.payload_extent);
    require(m.bytes.size() == r.manifest_extent && p.bytes.size() == r.payload_extent &&
                cg::sha256(cg::View(m.bytes)) == r.manifest_sha && cg::sha256(cg::View(p.bytes)) == r.payload_sha &&
                !same_id(c.held.id, m.held.id) && !same_id(c.held.id, p.held.id) && !same_id(m.held.id, p.held.id),
            "CLEAN_WIN_BUNDLE_RELATION");
    const auto reader = core::open_candidate(cg::View(m.bytes), cg::View(p.bytes),
                                             core::ExpectedAnchor{r.generation, r.manifest_sha, r.previous_manifest});
    require(reader.size() == r.logical, "CLEAN_WIN_BUNDLE_READER");
    auto logical = read_logical(reader);
    tree.repeat();
    require(same_file_mark(c.held, mark(owners.get(cs), false, cp)) &&
                same_file_mark(m.held, mark(owners.get(ms), false, mp)) &&
                same_file_mark(p.held, mark(owners.get(ps), false, pp)),
            "CLEAN_WIN_BUNDLE_CHANGED");
    owners.close(ps);
    owners.close(ms);
    owners.close(cs);
    return Bundle{r, std::move(logical), expected, m.held.id, p.held.id, c.held.id};
}

struct Result {
    const char* operation{};
    std::size_t logical{};
    cg::Digest expected{};
};
[[nodiscard]] Result create(Owners& owners, const Path& in, const Path& out, const UserSid& user) {
    Tree input(owners, in, false);
    const auto ip = child(input.parent().path, in.parts.back());
    const auto is = owners.open(extended(ip), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                                FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::file);
    auto source = read_twice(owners, input, is, ip, file_cap);
    require(source.bytes.size() <= file_cap, "CLEAN_WIN_INPUT_CAP");
    const cg::Digest zero{};
    const auto gen = core::build_candidate(cg::View(source.bytes), 1U, zero);
    const auto reader = core::open_candidate(cg::View(gen.manifest), cg::View(gen.payload),
                                             core::ExpectedAnchor{1U, gen.manifest_sha, zero});
    require(read_logical(reader) == source.bytes, "CLEAN_WIN_CANDIDATE_PARITY");

    // The Windows 11 24H2 route returns the handle from directory creation
    // itself and disallows path redirects. No reopen interval or fallback.
    Tree output(owners, out, false);
    const auto path = child(output.parent().path, out.parts.back());
    private_directory(owners, output, user);
    output.create_append(path);
    private_directory(owners, output, user);
    auto wm = new_body(owners, output, manifest_name, cg::View(gen.manifest), user);
    auto wp = new_body(owners, output, payload_name, cg::View(gen.payload), user);
    require(!same_id(wm.mark.id, wp.mark.id) && !same_id(source.held.id, wm.mark.id) &&
                !same_id(source.held.id, wp.mark.id),
            "CLEAN_WIN_OUTPUT_ALIAS");
    input.repeat();
    require(same_file_mark(source.held, mark(owners.get(is), false, ip)), "CLEAN_WIN_INPUT_CHANGED");
    const auto commit = rec::issue(gen, 1U, zero, zero, wm.witness, wp.witness);
    auto wc = new_body(owners, output, commit_name, cg::View(commit.body), user);
    const auto checked = inspect(owners, output, commit.sha);
    require(checked.logical == source.bytes && same_id(checked.manifest_id, wm.mark.id) &&
                same_id(checked.payload_id, wp.mark.id) && same_id(checked.commit_id, wc.mark.id) &&
                !same_id(source.held.id, wc.mark.id),
            "CLEAN_WIN_CREATED_BUNDLE");
    private_directory(owners, output, user);
    output.close();
    input.repeat();
    const auto source_repeat = read_twice(owners, input, is, ip, file_cap);
    require(same_file_mark(source.held, source_repeat.held) && source.bytes == source_repeat.bytes,
            "CLEAN_WIN_INPUT_CHANGED");
    owners.close(is);
    input.close();
    return Result{"create", source.bytes.size(), commit.sha};
}

[[nodiscard]] Result inspect_command(Owners& owners, const Path& path, const cg::Digest& expected) {
    Tree tree(owners, path, true);
    auto b = inspect(owners, tree, expected);
    tree.close();
    return Result{"inspect", b.logical.size(), expected};
}
void rename_owned(Owners& owners, Tree& tree, std::wstring_view temporary, std::wstring_view target,
                  const Written& writer, cg::View logical, const UserSid& user) {
    const auto src = child(tree.parent().path, temporary);
    const auto dst = child(tree.parent().path, target);
    const auto slot = owners.open(extended(src), GENERIC_READ | DELETE, FILE_SHARE_READ, OPEN_EXISTING,
                                  FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::file);
    private_acl(owners, owners.get(slot), user, false);
    auto held = read_twice(owners, tree, slot, src, logical.size());
    require(same_file_mark(writer.mark, held.held) &&
                std::equal(held.bytes.begin(), held.bytes.end(), logical.begin(), logical.end()),
            "CLEAN_WIN_RENAME_OWNED");
    // Single documented absolute-name same-parent route. All ancestor
    // directory names are held without FILE_SHARE_DELETE. The source remains
    // a known owned handle, and ReplaceIfExists is false. No fallback.
    constexpr std::size_t off = offsetof(FILE_RENAME_INFO, FileName);
    alignas(FILE_RENAME_INFO) std::array<std::byte, off + (path_cap + 1U) * sizeof(wchar_t)> raw{};
    FILE_RENAME_INFO header{};
    header.ReplaceIfExists = FALSE;
    header.RootDirectory = nullptr;
    header.FileNameLength = static_cast<DWORD>(dst.size() * sizeof(wchar_t));
    std::memcpy(raw.data(), &header, off);
    std::memcpy(raw.data() + off, dst.data(), dst.size() * sizeof(wchar_t));
    const auto size = off + (dst.size() + 1U) * sizeof(wchar_t);
    require(size <= raw.size(), "CLEAN_WIN_RENAME_EXTENT");
    tree.repeat();
    require(SetFileInformationByHandle(owners.get(slot), FileRenameInfo, raw.data(), static_cast<DWORD>(size)) != FALSE,
            "CLEAN_WIN_RENAME_NO_REPLACE");
    const auto named = mark(owners.get(slot), false, dst);
    require(same_id(named.id, writer.mark.id) &&
                named.standard.EndOfFile.QuadPart == writer.mark.standard.EndOfFile.QuadPart,
            "CLEAN_WIN_RENAME_RESULT");
    private_acl(owners, owners.get(slot), user, false);
    owners.close(slot);
    const auto cold_slot = owners.open(extended(dst), GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING,
                                       FILE_FLAG_OPEN_REPARSE_POINT, SlotKind::file);
    private_acl(owners, owners.get(cold_slot), user, false);
    const auto cold = read_twice(owners, tree, cold_slot, dst, logical.size());
    private_acl(owners, owners.get(cold_slot), user, false);
    owners.close(cold_slot);
    require(same_id(cold.held.id, writer.mark.id) &&
                std::equal(cold.bytes.begin(), cold.bytes.end(), logical.begin(), logical.end()),
            "CLEAN_WIN_RESTORE_COLD");
}
[[nodiscard]] Result restore(Owners& owners, const Path& bundle, const cg::Digest& expected, const Path& dest,
                             const UserSid& user) {
    Tree input(owners, bundle, true);
    auto b = inspect(owners, input, expected);
    input.close();
    Tree output(owners, dest, false);
    private_directory(owners, output, user);
    const auto leaf = dest.parts.back();
    const auto target = child(output.parent().path, leaf);
    const auto attrs = GetFileAttributesW(extended(target).c_str());
    require(attrs == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND,
            "CLEAN_WIN_RESTORE_TARGET_EXISTS_OR_UNKNOWN");
    auto temporary = leaf;
    temporary.append(temp_suffix);
    component(temporary);
    const auto writer = new_body(owners, output, temporary, cg::View(b.logical), user);
    require(!same_id(writer.mark.id, b.manifest_id) && !same_id(writer.mark.id, b.payload_id) &&
                !same_id(writer.mark.id, b.commit_id),
            "CLEAN_WIN_RESTORE_ALIAS");
    rename_owned(owners, output, temporary, leaf, writer, cg::View(b.logical), user);
    private_directory(owners, output, user);
    output.close();
    return Result{"restore", b.logical.size(), expected};
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    Owners owners;
    try {
        require(argc >= 2 && argv != nullptr, "CLEAN_WIN_ARGV");
        const std::wstring_view command(argv[1]);
        const auto user = token_gate(owners);
        Result result{};
        if (command == L"create" && argc == 4) {
            const auto in = parse_path(argv[2]);
            const auto out = parse_path(argv[3]);
            result = create(owners, in, out, user);
        } else if (command == L"inspect" && argc == 4) {
            const auto bundle = parse_path(argv[2]);
            const auto expected = digest_text(argv[3]);
            result = inspect_command(owners, bundle, expected);
        } else if (command == L"restore" && argc == 5) {
            const auto bundle = parse_path(argv[2]);
            const auto expected = digest_text(argv[3]);
            const auto dest = parse_path(argv[4]);
            result = restore(owners, bundle, expected, dest, user);
        } else {
            throw Hold{"CLEAN_WIN_ARGV"};
        }
        const auto repeat_user = token_gate(owners);
        require(user.extent == repeat_user.extent && EqualSid(user.sid(), repeat_user.sid()) != FALSE,
                "CLEAN_WIN_USER_CHANGED");
        const auto hex = hex_digest(result.expected);
        if (!owners.retire_all()) {
            std::fputs("FLITZ_CLEAN_WINDOWS HOLD owner=UNKNOWN\n", stderr);
            return 78;
        }
        std::printf("FLITZ_CLEAN_WINDOWS COMPLETE operation=%s logical=%zu expected=%s "
                    "known_close=YES overwrite=NO physical_durability=UNASSESSED store=NO\n",
                    result.operation, result.logical, hex.c_str());
        return 0;
    } catch (const Hold& h) {
        // Only fixed private code labels, no caller strings or identities.
        const bool known = owners.retire_all();
        std::fprintf(stderr, "FLITZ_CLEAN_WINDOWS HOLD reason=%s owner=%s\n", h.label, known ? "KNOWN" : "UNKNOWN");
        return 78;
    } catch (const std::exception&) {
        // Core/allocator exceptions cannot export arbitrary exception text.
        const bool known = owners.retire_all();
        std::fprintf(stderr, "FLITZ_CLEAN_WINDOWS HOLD reason=CORE_OR_ALLOCATION owner=%s\n",
                     known ? "KNOWN" : "UNKNOWN");
        return 78;
    } catch (...) {
        const bool known = owners.retire_all();
        std::fprintf(stderr, "FLITZ_CLEAN_WINDOWS HOLD owner=%s\n", known ? "KNOWN" : "UNKNOWN");
        return 78;
    }
}
