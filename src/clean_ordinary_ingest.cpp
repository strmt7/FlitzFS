#include "clean_ordinary_ingest.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace flitz::clean_ordinary_ingest {
namespace {
constexpr std::string_view auth_tag{"FLITZING1"};
constexpr wchar_t provider_name[] = L"FlitzFS Private Ordinary Ingest";
constexpr wchar_t provider_version[] = L"1";
constexpr std::array<const wchar_t*, 2> outer_names{{view_leaf, vault_leaf}};
constexpr std::array<const wchar_t*, 1> view_names{{file_leaf}};
constexpr std::array<const wchar_t*, 3> vault_names{{L"g0.payload", L"g0.manifest", L"g0.commit"}};
constexpr DWORD extent = static_cast<DWORD>(logical_extent);
constexpr DWORD io_chunk = static_cast<DWORD>(cg::chunk_bytes);
constexpr DWORD share_all = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
constexpr DWORD capture_rights = GENERIC_READ | GENERIC_WRITE | READ_CONTROL;
constexpr std::array<DWORD, 3> contender_access{{GENERIC_READ, GENERIC_WRITE, DELETE}};
static_assert(auth_tag.size() + 1 + 16 + 7 * 32 + 7 * 16 == authority_extent);
static_assert(2 * cg::chunk_bytes + 4101 == logical_extent);

void checked(bool value, const char* phase) { nt::need(value, phase); }
[[nodiscard]] unsigned nibble(char value) {
    if (value >= '0' && value <= '9') return static_cast<unsigned>(value - '0');
    if (value >= 'a' && value <= 'f') return 10U + static_cast<unsigned>(value - 'a');
    nt::stop("INGEST_AUTH_HEX");
}
constexpr char hexchar(unsigned value) { return "0123456789abcdef"[value & 15U]; }
void add_u64(std::string& out, std::uint64_t value) {
    for (std::size_t at = 16; at > 0; --at)
        out.push_back(hexchar(static_cast<unsigned>((value >> (4U * (at - 1))) & 15U)));
}
[[nodiscard]] std::uint64_t read_u64(std::string_view text) {
    checked(text.size() == 16, "INGEST_AUTH_U64");
    std::uint64_t value = 0;
    for (char ch : text) value = (value << 4U) | static_cast<std::uint64_t>(nibble(ch));
    return value;
}
template<std::size_t N>
[[nodiscard]] std::array<cg::Byte, N> hex_array(std::string_view text) {
    checked(text.size() == 2 * N, "INGEST_AUTH_WIDTH");
    std::array<cg::Byte, N> value{};
    for (std::size_t at = 0; at < N; ++at)
        value[at] = static_cast<cg::Byte>(16U * nibble(text[2 * at]) + nibble(text[2 * at + 1]));
    return value;
}
void add_key(std::string& out, const Key& key) {
    for (const auto byte : key) {
        const auto value = static_cast<unsigned>(byte);
        out.push_back(hexchar(value >> 4U));
        out.push_back(hexchar(value));
    }
}
[[nodiscard]] bool zero(const Key& key) { return std::all_of(key.begin(), key.end(), [](auto b) { return b == 0; }); }
void validate(const Authority& value, unsigned expected = 0) {
    checked(value.stage >= 1 && value.stage <= 4 && (!expected || value.stage == expected) &&
            value.volume != 0, "INGEST_AUTH_STAGE");
    const std::size_t keys = value.stage == 1 ? 3U : value.stage == 2 ? 4U : 7U;
    const std::size_t fields = value.stage == 1 ? 1U : value.stage == 2 ? 5U : 7U;
    for (std::size_t at = 0; at < value.keys.size(); ++at) {
        checked(zero(value.keys[at]) == (at >= keys), "INGEST_AUTH_KEY");
        if (at < keys)
            for (std::size_t prior = 0; prior < at; ++prior)
                checked(value.keys[at] != value.keys[prior], "INGEST_AUTH_ALIAS");
    }
    for (std::size_t at = 0; at < value.values.size(); ++at) {
        checked((value.values[at] == 0) == (at >= fields), "INGEST_AUTH_FIELD");
        if (at >= 2 && at < fields)
            checked(value.values[at] <= static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()),
                    "INGEST_AUTH_POSITIVE");
    }
    if (value.stage >= 2) checked(value.values[0] != value.values[1], "INGEST_AUTH_LEGACY_ALIAS");
    if (value.stage >= 3) checked(value.values[6] >= value.values[5], "INGEST_AUTH_POST_USN_ORDER");
}

[[nodiscard]] Key key_of(const FILE_ID_INFO& id) {
    Key key{};
    static_assert(sizeof(id.FileId.Identifier) == 16);
    std::copy(std::begin(id.FileId.Identifier), std::end(id.FileId.Identifier), key.begin());
    checked(!zero(key), "INGEST_NATIVE_KEY");
    return key;
}
void matches(const Authority& auth, std::size_t role, const FILE_ID_INFO& id) {
    checked(role < auth.keys.size() && auth.volume == id.VolumeSerialNumber &&
            auth.keys[role] == key_of(id), "INGEST_NATIVE_ID");
}
void acquire(Authority& auth, std::size_t role, const FILE_ID_INFO& id) {
    checked(role < auth.keys.size() && auth.volume == id.VolumeSerialNumber &&
            zero(auth.keys[role]), "INGEST_ID_BIRTH");
    const auto key = key_of(id);
    for (const auto& seen : auth.keys) checked(key != seen, "INGEST_ID_ALIAS");
    auth.keys[role] = key;
}
[[nodiscard]] std::uint64_t legacy_id(HANDLE h, const FILE_ID_INFO& expected) {
    checked(nt::same(nt::id(h), expected), "INGEST_LEGACY_ID_BEFORE");
    BY_HANDLE_FILE_INFORMATION info{};
    nt::win(GetFileInformationByHandle(h, &info), "INGEST_LEGACY_ID_QUERY");
    const auto value = (static_cast<std::uint64_t>(info.nFileIndexHigh) << 32U) |
        static_cast<std::uint64_t>(info.nFileIndexLow);
    checked(value != 0 && nt::same(nt::id(h), expected), "INGEST_LEGACY_ID_REPEAT");
    return value;
}
[[nodiscard]] std::uint64_t timestamp(LARGE_INTEGER value) {
    checked(value.QuadPart > 0, "INGEST_TIMESTAMP");
    return static_cast<std::uint64_t>(value.QuadPart);
}
using UsnRelation = nt::directory_path::FixtureUsnRelation;
static_assert(std::numeric_limits<USN>::is_signed &&
              static_cast<std::uint64_t>((std::numeric_limits<USN>::max)()) ==
                  nt::directory_path::fixture_usn_max);
[[nodiscard]] std::uint64_t observed_usn(HANDLE h, const FILE_ID_INFO& expected, std::uint64_t legacy) {
    checked(nt::same(nt::id(h), expected) && legacy_id(h, expected) == legacy, "INGEST_USN_ID_BEFORE");
    READ_FILE_USN_DATA request{2, 3};
    alignas(USN_RECORD_V3) std::array<unsigned char, 1024> body{};
    DWORD count = 0;
    nt::win(DeviceIoControl(h, FSCTL_READ_FILE_USN_DATA, &request, static_cast<DWORD>(sizeof(request)),
                            body.data(), static_cast<DWORD>(body.size()), &count, nullptr), "INGEST_USN_READ");
    checked(count >= sizeof(USN_RECORD_COMMON_HEADER) && count <= body.size(), "INGEST_USN_EXTENT");
    USN_RECORD_COMMON_HEADER head{};
    std::memcpy(&head, body.data(), sizeof(head));
    checked(head.RecordLength == count && head.RecordLength % 8 == 0 && head.MinorVersion == 0,
            "INGEST_USN_RECORD");
    USN usn = 0;
    WORD offset = 0, length = 0;
    std::size_t minimum = 0;
    if (head.MajorVersion == 2) {
        minimum = offsetof(USN_RECORD_V2, FileName);
        checked(count >= minimum, "INGEST_USN_V2_EXTENT");
        USN_RECORD_V2 value{};
        std::memcpy(&value, body.data(), minimum);
        checked(value.FileReferenceNumber == legacy, "INGEST_USN_V2_ID");
        usn = value.Usn; offset = value.FileNameOffset; length = value.FileNameLength;
    } else if (head.MajorVersion == 3) {
        minimum = offsetof(USN_RECORD_V3, FileName);
        checked(count >= minimum, "INGEST_USN_V3_EXTENT");
        USN_RECORD_V3 value{};
        std::memcpy(&value, body.data(), minimum);
        checked(std::memcmp(value.FileReferenceNumber.Identifier, expected.FileId.Identifier,
                            sizeof(expected.FileId.Identifier)) == 0, "INGEST_USN_V3_ID");
        usn = value.Usn; offset = value.FileNameOffset; length = value.FileNameLength;
    } else nt::stop("INGEST_USN_VERSION");
    checked(offset >= minimum && offset <= count && length > 0 && length % 2 == 0 &&
            length <= count - offset && usn > 0 && nt::same(nt::id(h), expected) &&
            legacy_id(h, expected) == legacy, "INGEST_USN_BOUND");
    return static_cast<std::uint64_t>(usn);
}
[[nodiscard]] const cg::Digest& logical_sha() {
    static const auto value = hex_array<32>("9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0");
    return value;
}
[[nodiscard]] const cg::Digest& payload_sha() {
    static const auto value = hex_array<32>("a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe");
    return value;
}
[[nodiscard]] const cg::Digest& manifest_sha() {
    static const auto value = hex_array<32>("ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501");
    return value;
}
[[nodiscard]] const cg::Digest& commit_sha() {
    static const auto value = hex_array<32>("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026");
    return value;
}
[[nodiscard]] std::size_t role_extent(std::size_t role) {
    checked(role < vault_names.size(), "INGEST_VAULT_ROLE");
    return role == 0 ? payload_extent : role == 1 ? manifest_extent : rc::commit_bytes;
}
[[nodiscard]] const cg::Digest& role_sha(std::size_t role) {
    checked(role < vault_names.size(), "INGEST_VAULT_ROLE");
    return role == 0 ? payload_sha() : role == 1 ? manifest_sha() : commit_sha();
}
[[nodiscard]] DWORD body_size(std::size_t size) {
    checked(size > 0 && size <= logical_extent && size <= nt::body_extent_cap, "INGEST_BODY_CAP");
    return static_cast<DWORD>(size);
}
[[nodiscard]] bool exact_digest(cg::View body, const cg::Digest& want) {
    return cg::sha256(body) == want && nt::sha(body.data(), body_size(body.size())) == want;
}
[[nodiscard]] bool exact_bytes(cg::View actual, cg::View expected) {
    return actual.size() == expected.size() && std::equal(actual.begin(), actual.end(), expected.begin());
}
[[nodiscard]] std::wstring fixed_child(const nt::Dir& directory, const wchar_t* leaf) {
    const auto path = directory.name + L"\\" + leaf;
    checked(nt::local_name(path), "INGEST_FIXED_PATH");
    return path;
}
template<std::size_t N>
void roster(const nt::Dir& dir, const std::array<const wchar_t*, N>& names,
            std::size_t count, bool directories, bool cloud_file = false) {
    checked(count <= N, "INGEST_ROSTER_BOUND");
    WIN32_FIND_DATAW entry{};
    HANDLE search = FindFirstFileW((dir.name + L"\\*").c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        checked(count == 0 && error == ERROR_FILE_NOT_FOUND, "INGEST_ROSTER_OPEN");
        return;
    }
    std::array<bool, N> seen{};
    std::size_t observed = 0;
    bool valid = true;
    const DWORD forbidden = cloud_file ? nt::bad_attrs & ~FILE_ATTRIBUTE_REPARSE_POINT : nt::bad_attrs;
    for (;;) {
        if (std::wcscmp(entry.cFileName, L".") != 0 && std::wcscmp(entry.cFileName, L"..") != 0) {
            ++observed;
            std::size_t at = 0;
            while (at < count && std::wcscmp(entry.cFileName, names[at]) != 0) ++at;
            if (observed > count || at == count || seen[at] ||
                ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != directories ||
                (entry.dwFileAttributes & forbidden) != 0) {
                valid = false; break;
            }
            seen[at] = true;
        }
        if (!FindNextFileW(search, &entry)) {
            if (GetLastError() != ERROR_NO_MORE_FILES) valid = false;
            break;
        }
    }
    const auto old = std::exchange(search, INVALID_HANDLE_VALUE);
    nt::win(FindClose(old), "INGEST_ROSTER_CLOSE");
    checked(valid && observed == count &&
            std::all_of(seen.begin(), seen.begin() + static_cast<std::ptrdiff_t>(count),
                        [](bool item) { return item; }), "INGEST_ROSTER");
}
void require_absent(const std::wstring& path, bool directory = false) {
    checked(nt::local_name(path), "INGEST_ABSENCE_PATH");
    const DWORD flags = FILE_FLAG_OPEN_REPARSE_POINT | (directory ? FILE_FLAG_BACKUP_SEMANTICS : 0U);
    HANDLE probe = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES | READ_CONTROL, share_all,
                               nullptr, OPEN_EXISTING, flags, nullptr);
    if (probe != INVALID_HANDLE_VALUE) {
        nt::close(probe);
        nt::stop("INGEST_EXPECTED_ABSENT");
    }
    const DWORD error = GetLastError();
    checked(error == ERROR_FILE_NOT_FOUND, "INGEST_ABSENCE_UNKNOWN");
}

template<std::size_t N>
void put64(std::array<cg::Byte, N>& body, std::size_t at, std::uint64_t value) {
    checked(at <= N && N - at >= 8, "INGEST_IDENTITY_BOUND");
    for (std::size_t i = 0; i < 8; ++i) body[at + i] = static_cast<cg::Byte>((value >> (i * 8U)) & 255U);
}
[[nodiscard]] std::array<cg::Byte, 32> root_identity(const Authority& auth) {
    std::array<cg::Byte, 32> value{};
    constexpr std::array<cg::Byte, 8> tag{{'F', 'L', 'I', 'T', 'Z', 'I', 'R', '1'}};
    std::copy(tag.begin(), tag.end(), value.begin());
    std::copy(auth.keys[1].begin(), auth.keys[1].end(), value.begin() + 8);
    put64(value, 24, auth.volume);
    return value;
}
[[nodiscard]] std::array<cg::Byte, 64> file_identity(const Authority& auth) {
    std::array<cg::Byte, 64> value{};
    constexpr std::array<cg::Byte, 8> tag{{'F', 'L', 'I', 'T', 'Z', 'I', 'F', '1'}};
    std::copy(tag.begin(), tag.end(), value.begin());
    std::copy(auth.keys[3].begin(), auth.keys[3].end(), value.begin() + 8);
    put64(value, 24, 1);
    std::copy(manifest_sha().begin(), manifest_sha().end(), value.begin() + 32);
    return value;
}
template<std::size_t N, std::size_t M>
bool exact_name(const wchar_t (&actual)[N], const wchar_t (&expected)[M]) {
    const auto end = std::find(std::begin(actual), std::end(actual), L'\0');
    return end != std::end(actual) && static_cast<std::size_t>(end - std::begin(actual)) == M - 1 &&
        std::equal(std::begin(actual), end, std::begin(expected));
}
struct Scope {
    nt::Token principal{nt::token()};
    std::vector<nt::Dir> ancestors{nt::hold_chain(nt::env(L"RUNNER_TEMP"))};
    nt::Dir outer{INVALID_HANDLE_VALUE, {}, {}};
    nt::Dir view{INVALID_HANDLE_VALUE, {}, {}};
    nt::Dir vault{INVALID_HANDLE_VALUE, {}, {}};
    Authority auth{};
    explicit Scope(Authority original = {}) : auth(std::move(original)) {
        checked(!ancestors.empty(), "INGEST_PARENT_CHAIN");
        outer.name = fixed_child(ancestors.back(), outer_leaf);
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    void parents() const {
        for (const auto& ancestor : ancestors) nt::repeat_dir(ancestor);
    }
    void independent(const FILE_ID_INFO& id) const {
        checked(id.VolumeSerialNumber == ancestors[0].key.VolumeSerialNumber, "INGEST_VOLUME");
        for (const auto& ancestor : ancestors) checked(!nt::same(id, ancestor.key), "INGEST_ANCESTOR_ALIAS");
    }
    void registered() {
        nt::repeat_owned_dir(view, principal, true);
        matches(auth, 1, nt::id(view.h));
        auto named = nt::hold_dir(view.name, true);
        matches(auth, 1, named.key);
        nt::own_acl(named.h, principal, true);
        alignas(CF_SYNC_ROOT_STANDARD_INFO) std::array<unsigned char, 4096> body{};
        DWORD count = 0;
        nt::cf(CfGetSyncRootInfoByHandle(named.h, CF_SYNC_ROOT_INFO_STANDARD, body.data(),
                    static_cast<DWORD>(body.size()), &count), "INGEST_ROOT_REGISTERED");
        constexpr auto offset = offsetof(CF_SYNC_ROOT_STANDARD_INFO, SyncRootIdentity);
        const auto identity = root_identity(auth);
        checked(count >= offset && count <= body.size() && count - offset >= identity.size(),
                "INGEST_ROOT_INFO_EXTENT");
        CF_SYNC_ROOT_STANDARD_INFO info{};
        std::memcpy(&info, body.data(), offset);
        checked(static_cast<std::uint64_t>(info.SyncRootFileId.QuadPart) == auth.values[0] &&
                info.SyncRootIdentityLength == identity.size() &&
                std::memcmp(body.data() + offset, identity.data(), identity.size()) == 0 &&
                info.HydrationPolicy.Primary == CF_HYDRATION_POLICY_PARTIAL &&
                info.HydrationPolicy.Modifier == CF_HYDRATION_POLICY_MODIFIER_NONE &&
                info.PopulationPolicy.Primary == CF_POPULATION_POLICY_ALWAYS_FULL &&
                info.PopulationPolicy.Modifier == CF_POPULATION_POLICY_MODIFIER_NONE &&
                info.InSyncPolicy == CF_INSYNC_POLICY_NONE && info.HardLinkPolicy == CF_HARDLINK_POLICY_NONE &&
                info.ProviderStatus == CF_PROVIDER_STATUS_DISCONNECTED &&
                exact_name(info.ProviderName, provider_name) && exact_name(info.ProviderVersion, provider_version),
                "INGEST_ROOT_ID_POLICY");
        matches(auth, 1, nt::id(named.h));
        nt::close(named.h);
    }
    void repeat(std::size_t view_count, std::size_t vault_count, bool cloud = false, bool active_root = true) {
        parents();
        nt::repeat_owned_dir(outer, principal);
        matches(auth, 0, nt::id(outer.h));
        // Outer members are directories, only the registered view may be reparse.
        roster(outer, outer_names, outer_names.size(), true, active_root);
        nt::repeat_owned_dir(view, principal, active_root);
        matches(auth, 1, nt::id(view.h));
        nt::repeat_owned_dir(vault, principal);
        matches(auth, 2, nt::id(vault.h));
        roster(view, view_names, view_count, false, cloud);
        roster(vault, vault_names, vault_count, false);
        if (active_root) registered();
        parents();
    }
    void open_existing(std::size_t view_count, std::size_t vault_count, bool cloud = false) {
        parents();
        outer = nt::hold_dir(outer.name);
        independent(outer.key); matches(auth, 0, outer.key);
        nt::repeat_owned_dir(outer, principal);
        roster(outer, outer_names, outer_names.size(), true, true);
        view = nt::hold_dir(fixed_child(outer, view_leaf), true);
        independent(view.key); matches(auth, 1, view.key);
        vault = nt::hold_dir(fixed_child(outer, vault_leaf));
        independent(vault.key); matches(auth, 2, vault.key);
        checked(legacy_id(view.h, view.key) == auth.values[0], "INGEST_ROOT_LEGACY");
        repeat(view_count, vault_count, cloud);
    }
    void retire(std::size_t view_count, std::size_t vault_count, bool cloud, bool active_root = true) {
        repeat(view_count, vault_count, cloud, active_root);
        nt::close(vault.h); nt::close(view.h); nt::close(outer.h);
        for (std::size_t at = ancestors.size(); at > 0; --at) nt::close(ancestors[at - 1].h);
    }
    [[nodiscard]] std::wstring file() const { return fixed_child(view, file_leaf); }
    [[nodiscard]] std::wstring body_path(std::size_t role) const {
        checked(role < vault_names.size(), "INGEST_VAULT_ROLE");
        return fixed_child(vault, vault_names[role]);
    }
};

[[nodiscard]] nt::Mark ordinary_mark(Scope& scope, HANDLE h) {
    nt::own_acl(h, scope.principal, false);
    const auto mark = nt::ordinary(h, false, extent);
    matches(scope.auth, 3, mark.key);
    checked(legacy_id(h, mark.key) == scope.auth.values[1] &&
            timestamp(mark.b.CreationTime) == scope.auth.values[2] &&
            timestamp(mark.b.LastWriteTime) == scope.auth.values[3] &&
            (mark.b.FileAttributes & (FILE_ATTRIBUTE_SPARSE_FILE | FILE_ATTRIBUTE_COMPRESSED)) == 0,
            "INGEST_ORDINARY_STAMP");
    return mark;
}
[[nodiscard]] nt::Mark file_mark(Scope& scope, HANDLE h) {
    nt::own_acl(h, scope.principal, false);
    const nt::Mark mark{nt::id(h), nt::basic(h)};
    const auto info = nt::standard(h);
    matches(scope.auth, 3, mark.key);
    checked(legacy_id(h, mark.key) == scope.auth.values[1] && !info.Directory &&
            info.NumberOfLinks == 1 && info.EndOfFile.QuadPart == extent &&
            timestamp(mark.b.CreationTime) == scope.auth.values[2] &&
            timestamp(mark.b.LastWriteTime) == scope.auth.values[3] &&
            (mark.b.FileAttributes & (nt::bad_attrs & ~FILE_ATTRIBUTE_REPARSE_POINT)) == 0,
            "INGEST_FILE_MARK");
    // Ordinary applications can see hidden cloud reparse information. If a
    // reparse attribute is actually exposed it must be a cloud placeholder.
    FILE_ATTRIBUTE_TAG_INFO tag{};
    nt::win(GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof(tag)), "INGEST_TAG");
    if (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
        const auto state = CfGetPlaceholderStateFromAttributeTag(tag.FileAttributes, tag.ReparseTag);
        checked(state != CF_PLACEHOLDER_STATE_INVALID &&
                (state & CF_PLACEHOLDER_STATE_PLACEHOLDER) != 0, "INGEST_CLOUD_TAG");
    }
    return mark;
}
[[nodiscard]] std::uint64_t allocation(HANDLE h) {
    const auto result = nt::standard(h).AllocationSize.QuadPart;
    checked(result >= 0, "INGEST_ALLOCATION");
    return static_cast<std::uint64_t>(result);
}
void read_logical(HANDLE h, cg::Mut buffer, cg::View expected, Receipt& result) {
    checked(buffer.size() == logical_extent && expected.size() == logical_extent &&
            h != INVALID_HANDLE_VALUE && h != nullptr && GetFileType(h) == FILE_TYPE_DISK,
            "INGEST_READ_SCOPE");
    nt::win(SetFilePointerEx(h, nt::li(0), nullptr, FILE_BEGIN), "INGEST_READ_SEEK");
    DWORD offset = 0;
    while (offset < extent) {
        const DWORD count = (std::min)(io_chunk, extent - offset);
        DWORD got = 0;
        nt::win(ReadFile(h, buffer.data() + offset, count, &got, nullptr), "INGEST_READ");
        checked(got == count, "INGEST_READ_EXTENT");
        offset += count;
    }
    unsigned char extra = 0;
    DWORD got = 1;
    nt::win(ReadFile(h, &extra, 1, &got, nullptr), "INGEST_READ_EOF");
    checked(got == 0 && exact_bytes(cg::View(buffer), expected) &&
            exact_digest(cg::View(buffer), logical_sha()), "INGEST_LOGICAL_BYTES");
    ++result.view_reads;
}
void ordinary_repeat(Scope& scope, HANDLE held, const nt::Mark& mark, std::uint64_t usn,
                     cg::View expected, Receipt& result) {
    checked(nt::stable(mark, ordinary_mark(scope, held)) &&
            observed_usn(held, mark.key, scope.auth.values[1]) == usn, "INGEST_CAPTURE_BEFORE");
    cg::Bytes buffer(logical_extent);
    read_logical(held, cg::Mut(buffer), expected, result);
    checked(nt::stable(mark, ordinary_mark(scope, held)) &&
            observed_usn(held, mark.key, scope.auth.values[1]) == usn, "INGEST_CAPTURE_REPEAT");
}
[[nodiscard]] std::uint64_t range_total(HANDLE h, CF_PLACEHOLDER_RANGE_INFO_CLASS kind, bool full) {
    std::array<CF_FILE_RANGE, 32> ranges{};
    DWORD count = 0;
    nt::cf(CfGetPlaceholderRangeInfo(h, kind, nt::li(0), nt::li(extent), ranges.data(),
                                    static_cast<DWORD>(sizeof(ranges)), &count), "INGEST_RANGE");
    checked(count <= sizeof(ranges) && count % sizeof(CF_FILE_RANGE) == 0, "INGEST_RANGE_EXTENT");
    const auto n = static_cast<std::size_t>(count) / sizeof(CF_FILE_RANGE);
    if (!full) {
        checked(n == 0, "INGEST_MODIFIED_RANGE");
        return 0;
    }
    LONGLONG end = 0;
    for (std::size_t at = 0; at < n; ++at) {
        const auto begin = ranges[at].StartingOffset.QuadPart;
        const auto length = ranges[at].Length.QuadPart;
        checked(begin == end && begin >= 0 && begin <= extent && length > 0 &&
                length <= static_cast<LONGLONG>(extent) - begin, "INGEST_FULL_RANGE");
        end = begin + length;
    }
    checked(n > 0 && end == extent, "INGEST_FULL_RANGE_TOTAL");
    return static_cast<std::uint64_t>(end);
}
[[nodiscard]] nt::Mark clean_placeholder(Scope& scope, HANDLE h) {
    const auto mark = file_mark(scope, h);
    const auto ident = file_identity(scope.auth);
    alignas(CF_PLACEHOLDER_STANDARD_INFO) std::array<unsigned char, 512> bytes{};
    DWORD count = 0;
    nt::cf(CfGetPlaceholderInfo(h, CF_PLACEHOLDER_INFO_STANDARD, bytes.data(),
                                static_cast<DWORD>(bytes.size()), &count), "INGEST_PLACEHOLDER_INFO");
    constexpr auto offset = offsetof(CF_PLACEHOLDER_STANDARD_INFO, FileIdentity);
    checked(count >= offset && count <= bytes.size() && count - offset >= ident.size(),
            "INGEST_PLACEHOLDER_EXTENT");
    CF_PLACEHOLDER_STANDARD_INFO info{};
    std::memcpy(&info, bytes.data(), offset);
    checked(info.FileIdentityLength == ident.size() &&
            std::memcmp(bytes.data() + offset, ident.data(), ident.size()) == 0 &&
            static_cast<std::uint64_t>(info.FileId.QuadPart) == scope.auth.values[1] &&
            static_cast<std::uint64_t>(info.SyncRootFileId.QuadPart) == scope.auth.values[0] &&
            info.InSyncState == CF_IN_SYNC_STATE_IN_SYNC && info.ModifiedDataSize.QuadPart == 0 &&
            info.OnDiskDataSize.QuadPart == extent && nt::known_nonpinned_fixture_state(info.PinState) &&
            range_total(h, CF_PLACEHOLDER_RANGE_INFO_ONDISK, true) == extent &&
            range_total(h, CF_PLACEHOLDER_RANGE_INFO_MODIFIED, false) == 0,
            "INGEST_PLACEHOLDER_CLEAN_FULL");
    const auto final_mark = file_mark(scope, h);
    checked(nt::stable(mark, final_mark), "INGEST_PLACEHOLDER_MARK");
    return final_mark;
}
[[nodiscard]] std::uint64_t clean_repeat(Scope& scope, HANDLE held, std::uint64_t wanted_usn,
                                      UsnRelation relation, cg::View expected, Receipt& result) {
    const auto mark = clean_placeholder(scope, held);
    const auto usn = observed_usn(held, mark.key, scope.auth.values[1]);
    checked(nt::directory_path::fixture_usn_matches(wanted_usn, usn, relation),
            "INGEST_POST_CONVERT_USN");
    cg::Bytes buffer(logical_extent);
    read_logical(held, cg::Mut(buffer), expected, result);
    checked(nt::stable(mark, clean_placeholder(scope, held)) &&
            nt::directory_path::fixture_usn_matches(usn,
                observed_usn(held, mark.key, scope.auth.values[1]), UsnRelation::exact),
            "INGEST_CLEAN_REPEAT");
    result.projected_allocation = allocation(held);
    return usn;
}
[[nodiscard]] HANDLE create_file(const std::wstring& path, Scope& scope) {
    auto descriptor = nt::descriptor(scope.principal, false);
    SECURITY_ATTRIBUTES security{sizeof(security), descriptor, FALSE};
    HANDLE writer = nt::opened(path, capture_rights, 0, CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, &security);
    auto old = std::exchange(descriptor, nullptr);
    checked(LocalFree(old) == nullptr, "INGEST_DESCRIPTOR_CLOSE");
    nt::own_acl(writer, scope.principal, false);
    return writer;
}
void denied(const std::wstring& path, DWORD rights, DWORD share, Receipt& result) {
    HANDLE unexpected = CreateFileW(path.c_str(), rights, share, nullptr, OPEN_EXISTING,
                                    FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    const DWORD error = unexpected == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
    if (unexpected != INVALID_HANDLE_VALUE) {
        nt::close(unexpected);
        nt::stop("INGEST_SHARING_UNEXPECTED_SUCCESS");
    }
    checked(error == ERROR_SHARING_VIOLATION, "INGEST_SHARING_UNEXPECTED_ERROR");
    ++result.contention_denials;
}
void block_controls(Scope& scope, Receipt& result) {
    for (DWORD access : contender_access) {
        scope.repeat(1, 0);
        HANDLE blocker = nt::opened(scope.file(), access | FILE_READ_ATTRIBUTES | READ_CONTROL,
                                    share_all, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
        const auto mark = ordinary_mark(scope, blocker);
        denied(scope.file(), capture_rights, 0, result);
        checked(nt::stable(mark, ordinary_mark(scope, blocker)), "INGEST_BLOCKER_MARK");
        nt::close(blocker);
        scope.repeat(1, 0);
    }
    // A real writable mapping with no byte access. No file-handle or mapping
    // handle remains to cause the denial; view itself must exclude share zero.
    scope.repeat(1, 0);
    HANDLE file = nt::opened(scope.file(), capture_rights, share_all, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    const auto mark = ordinary_mark(scope, file);
    HANDLE mapping = CreateFileMappingW(file, nullptr, PAGE_READWRITE, 0, 0, nullptr);
    if (mapping == nullptr) nt::stop("INGEST_MAP_CREATE", GetLastError());
    void* view = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, logical_extent);
    if (view == nullptr) nt::stop("INGEST_MAP_VIEW", GetLastError());
    checked(nt::stable(mark, ordinary_mark(scope, file)), "INGEST_MAPPING_MARK");
    nt::close(mapping);
    nt::close(file);
    denied(scope.file(), capture_rights, 0, result);
    const auto owned = std::exchange(view, nullptr);
    nt::win(UnmapViewOfFile(owned), "INGEST_MAP_UNMAP");
    scope.repeat(1, 0);
}
void held_denials(Scope& scope, std::size_t vault_count, bool cloud, Receipt& result) {
    for (DWORD access : contender_access) {
        scope.repeat(1, vault_count, cloud);
        denied(scope.file(), access | FILE_READ_ATTRIBUTES | READ_CONTROL, share_all, result);
    }
    scope.repeat(1, vault_count, cloud);
}
struct VaultProof {
    nt::Mark mark{};
    rc::Witness witness{};
};
[[nodiscard]] VaultProof write_vault(Scope& scope, std::size_t role, cg::View body, Receipt& result) {
    checked(role < vault_names.size() && body.size() == role_extent(role) &&
            exact_digest(body, role_sha(role)), "INGEST_VAULT_INPUT");
    scope.repeat(1, role);
    const auto path = scope.body_path(role);
    require_absent(path);
    scope.repeat(1, role);
    HANDLE writer = create_file(path, scope);
    const auto birth = nt::ordinary(writer, false, 0);
    scope.independent(birth.key);
    acquire(scope.auth, role + 4, birth.key);
    const auto written = nt::persist_new_held(writer, scope.principal, birth, body);
    checked(nt::same(written.key, birth.key), "INGEST_VAULT_WRITTEN");
    nt::close(writer);
    ++result.writer_closes;
    scope.repeat(1, role + 1);
    HANDLE cold = nt::opened(path, GENERIC_READ | READ_CONTROL, FILE_SHARE_READ,
                             OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
    nt::own_acl(cold, scope.principal, false);
    const auto mark = nt::ordinary(cold, false, body_size(body.size()));
    matches(scope.auth, role + 4, mark.key);
    checked(nt::same(mark.key, birth.key), "INGEST_VAULT_COLD_ID");
    cg::Bytes buffer(body.size());
    nt::read_verified_held(cold, scope.principal, mark, buffer, role_sha(role));
    checked(exact_bytes(cg::View(buffer), body) && exact_digest(cg::View(buffer), role_sha(role)),
            "INGEST_VAULT_COLD_BYTES");
    ++result.vault_cold_reads;
    scope.repeat(1, role + 1);
    nt::own_acl(cold, scope.principal, false);
    checked(nt::stable(mark, nt::ordinary(cold, false, body_size(body.size()))), "INGEST_VAULT_MARK");
    nt::close(cold);
    ++result.cold_closes;
    scope.repeat(1, role + 1);
    return {mark, rc::Witness{body.size(), role_sha(role), true, true, true, true, true, true}};
}
class VaultGuards final {
public:
    VaultGuards() { owners_.fill(INVALID_HANDLE_VALUE); }
    VaultGuards(const VaultGuards&) = delete;
    VaultGuards& operator=(const VaultGuards&) = delete;
    void append(Scope& scope, std::size_t role, std::size_t roster_count, bool cloud,
                const VaultProof* prior = nullptr) {
        checked(role == count_ && role < owners_.size() && roster_count >= role + 1,
                "INGEST_GUARD_ORDER");
        scope.repeat(1, roster_count, cloud);
        auto& handle = owners_[role];
        handle = nt::opened(scope.body_path(role), GENERIC_READ | READ_CONTROL,
                             FILE_SHARE_READ, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
        nt::own_acl(handle, scope.principal, false);
        const auto mark = nt::ordinary(handle, false, body_size(role_extent(role)));
        matches(scope.auth, role + 4, mark.key);
        if (prior) checked(nt::stable(prior->mark, mark), "INGEST_GUARD_PRIOR");
        for (std::size_t at = 0; at < count_; ++at)
            checked(handle != owners_[at] && !nt::same(mark.key, marks_[at].key), "INGEST_GUARD_ALIAS");
        marks_[role] = mark;
        ++count_;
    }
    void repeat(Scope& scope, std::size_t roster_count, bool cloud, Receipt& result,
                bool active_root = true) const {
        checked(count_ <= roster_count, "INGEST_GUARD_COUNT");
        for (std::size_t at = 0; at < count_; ++at) {
            scope.repeat(1, roster_count, cloud, active_root);
            const auto body = read(scope, at, result);
            checked(exact_digest(cg::View(body), role_sha(at)), "INGEST_GUARD_DIGEST");
        }
        scope.repeat(1, roster_count, cloud, active_root);
    }
    void deny_write_delete(Scope& scope, std::size_t roster_count, bool cloud, Receipt& result) const {
        for (std::size_t at = 0; at < count_; ++at) {
            scope.repeat(1, roster_count, cloud);
            denied(scope.body_path(at), GENERIC_WRITE | FILE_READ_ATTRIBUTES | READ_CONTROL, share_all, result);
            denied(scope.body_path(at), DELETE | FILE_READ_ATTRIBUTES | READ_CONTROL, share_all, result);
        }
    }
    void reader(Scope& scope, bool cloud, Receipt& result, bool active_root = true) const {
        checked(count_ == 3, "INGEST_GUARD_COMPLETE");
        scope.repeat(1, 3, cloud, active_root);
        const auto payload = read(scope, 0, result);
        scope.repeat(1, 3, cloud, active_root);
        const auto manifest = read(scope, 1, result);
        scope.repeat(1, 3, cloud, active_root);
        const auto commit = read(scope, 2, result);
        const auto record = rc::decode(cg::View(commit), commit_sha());
        checked(record.generation == 1 && record.logical == logical_extent &&
                record.manifest_extent == manifest_extent && record.payload_extent == payload_extent &&
                record.manifest_sha == manifest_sha() && record.payload_sha == payload_sha() &&
                record.previous_commit == cg::Digest{} && record.previous_manifest == cg::Digest{},
                "INGEST_COMMIT_AUTHORITY");
        const auto logical = cg::Reader::open(cg::View(manifest), cg::View(payload), 1,
                                              manifest_sha(), cg::Digest{});
        cg::verify_logical_digest(logical, logical_extent, logical_sha());
        scope.repeat(1, 3, cloud, active_root);
        std::uint64_t total = 0;
        for (std::size_t at = 0; at < count_; ++at) {
            const auto observed = allocation(owners_[at]);
            checked(observed <= 2U * nt::body_extent_cap && total <= 3ULL * 2U * nt::body_extent_cap - observed,
                    "INGEST_VAULT_ALLOCATION");
            total += observed;
        }
        result.vault_allocation = total;
    }
    void named_after_unregister(Scope& scope, Receipt& result) const {
        checked(count_ == 3, "INGEST_GUARD_COMPLETE");
        for (std::size_t at = 0; at < count_; ++at) {
            scope.repeat(1, 3, false, false);
            HANDLE independent = nt::opened(scope.body_path(at), GENERIC_READ | READ_CONTROL,
                                             FILE_SHARE_READ, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
            checked(independent != owners_[at], "INGEST_POST_VAULT_OWNER");
            nt::own_acl(independent, scope.principal, false);
            const auto mark = nt::ordinary(independent, false, body_size(role_extent(at)));
            matches(scope.auth, at + 4, mark.key);
            checked(nt::stable(marks_[at], mark), "INGEST_POST_VAULT_MARK");
            cg::Bytes body(role_extent(at));
            nt::read_verified_held(independent, scope.principal, mark, body, role_sha(at));
            checked(exact_digest(cg::View(body), role_sha(at)), "INGEST_POST_VAULT_DIGEST");
            ++result.vault_cold_reads;
            scope.repeat(1, 3, false, false);
            nt::own_acl(independent, scope.principal, false);
            checked(nt::stable(mark, nt::ordinary(independent, false, body_size(body.size()))),
                    "INGEST_POST_VAULT_REPEAT");
            nt::close(independent);
            ++result.cold_closes;
        }
        scope.repeat(1, 3, false, false);
    }
    void retire(Receipt& result) {
        for (std::size_t at = count_; at > 0; --at) {
            nt::close(owners_[at - 1]);
            ++result.guard_closes;
        }
        count_ = 0;
    }
private:
    [[nodiscard]] cg::Bytes read(Scope& scope, std::size_t role, Receipt& result) const {
        checked(role < count_, "INGEST_GUARD_READ_ROLE");
        cg::Bytes body(role_extent(role));
        nt::read_verified_held(owners_[role], scope.principal, marks_[role], body, role_sha(role));
        nt::own_acl(owners_[role], scope.principal, false);
        checked(nt::stable(marks_[role], nt::ordinary(owners_[role], false, body_size(body.size()))) &&
                exact_digest(cg::View(body), role_sha(role)), "INGEST_GUARD_READ");
        ++result.vault_guard_reads;
        return body;
    }
    std::array<HANDLE, 3> owners_{};
    std::array<nt::Mark, 3> marks_{};
    std::size_t count_{};
};
} // namespace

std::string encode(const Authority& value) {
    validate(value);
    std::string text(auth_tag);
    text.reserve(authority_extent);
    text.push_back(static_cast<char>('0' + value.stage));
    add_u64(text, value.volume);
    for (const auto& key : value.keys) add_key(text, key);
    for (const auto field : value.values) add_u64(text, field);
    checked(text.size() == authority_extent, "INGEST_AUTH_EXTENT");
    return text;
}
Authority decode(std::string_view text) {
    checked(text.size() == authority_extent && text.substr(0, auth_tag.size()) == auth_tag &&
            text[auth_tag.size()] >= '1' && text[auth_tag.size()] <= '4',
            "INGEST_AUTH_TEXT");
    Authority value{};
    value.stage = static_cast<unsigned>(text[auth_tag.size()] - '0');
    std::size_t at = auth_tag.size() + 1;
    value.volume = read_u64(text.substr(at, 16));
    at += 16;
    for (auto& key : value.keys) { key = hex_array<16>(text.substr(at, 32)); at += 32; }
    for (auto& field : value.values) { field = read_u64(text.substr(at, 16)); at += 16; }
    checked(at == text.size(), "INGEST_AUTH_TAIL");
    validate(value);
    checked(encode(value) == text, "INGEST_AUTH_CANONICAL");
    return value;
}
void authority_controls() {
    Authority sample{};
    sample.stage = 1;
    sample.volume = 0x0123456789abcdefULL;
    for (std::size_t at = 0; at < 3; ++at) sample.keys[at].fill(static_cast<cg::Byte>(at + 1));
    sample.values[0] = 8;
    const auto first = encode(sample);
    checked(first.size() == authority_extent && first.substr(0, 26) == "FLITZING110123456789abcdef" &&
            decode(first) == sample, "INGEST_AUTH_PREPARE_KAT");
    sample.stage = 2;
    sample.keys[3].fill(4);
    sample.values[1] = 9; sample.values[2] = 10; sample.values[3] = 11; sample.values[4] = 12;
    const auto second = encode(sample);
    checked(decode(second) == sample, "INGEST_AUTH_WRITE_KAT");
    sample.stage = 3;
    for (std::size_t at = 4; at < 7; ++at) sample.keys[at].fill(static_cast<cg::Byte>(at + 1));
    sample.values[5] = 13; sample.values[6] = 14;
    const auto third = encode(sample);
    checked(decode(third) == sample, "INGEST_AUTH_CONVERT_KAT");
    sample.stage = 4;
    const auto fourth = encode(sample);
    checked(decode(fourth) == sample && fourth.substr(10) == third.substr(10), "INGEST_AUTH_READ_KAT");
    std::size_t refused = 0;
    for (std::size_t control = 0; control < 16; ++control) {
        auto body = fourth;
        switch (control) {
        case 0: body.pop_back(); break;
        case 1: body.push_back('\n'); break;
        case 2: body[0] = 'f'; break;
        case 3: body[9] = '5'; break;
        case 4: body[10] = 'A'; break;
        case 5: body[26] = 'z'; break;
        case 6: body.replace(10, 16, 16, '0'); break;
        case 7: body.replace(26, 32, 32, '0'); break;
        case 8: body.replace(58, 32, body.substr(26, 32)); break;
        case 9: body.replace(250, 16, body.substr(266, 16)); break;
        case 10: body.replace(314, 16, 16, '0'); break;
        case 11: body.replace(346, 16, 16, 'f'); break;
        case 12: body[9] = '1'; break;
        case 13: body = first; body[26 + 3 * 32] = '1'; break;
        case 14: body = second; body[330] = '1'; break;
        case 15: body.replace(346, 16, body.substr(314, 16)); break;
        default: nt::stop("INGEST_AUTH_CONTROL");
        }
        try { static_cast<void>(decode(body)); }
        catch (const nt::Failure&) { ++refused; continue; }
        nt::stop("INGEST_AUTH_UNEXPECTED_ACCEPT");
    }
    checked(refused == 16, "INGEST_AUTH_REFUSALS");
}

cg::Bytes expected_body() {
    cg::Bytes body(logical_extent, 0);
    for (std::size_t at = 0; at < cg::chunk_bytes; ++at)
        body[at] = static_cast<cg::Byte>(1 + at % 7);
    std::uint32_t x = 0x9e3779b9U;
    for (std::size_t at = cg::chunk_bytes; at < 2 * cg::chunk_bytes; ++at) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        body[at] = static_cast<cg::Byte>(x & 255U);
    }
    const std::array<cg::Byte, 5> tail{{9, 0, 9, 0, 0}};
    std::copy(tail.begin(), tail.end(), cg::Mut(body).last(5).begin());
    checked(exact_digest(cg::View(body), logical_sha()), "INGEST_ORIGINAL_KAT");
    return body;
}

Receipt prepare() {
    authority_controls();
    Scope scope;
    Receipt result;
    scope.parents();
    require_absent(scope.outer.name, true);
    scope.parents();
    scope.outer = nt::create_dir(scope.outer.name, scope.principal);
    scope.independent(scope.outer.key);
    scope.auth.stage = 1;
    scope.auth.volume = scope.outer.key.VolumeSerialNumber;
    acquire(scope.auth, 0, scope.outer.key);
    scope.parents();
    nt::repeat_owned_dir(scope.outer, scope.principal);
    roster(scope.outer, outer_names, 0, true);
    const auto view_path = fixed_child(scope.outer, view_leaf);
    require_absent(view_path, true);
    scope.parents();
    nt::repeat_owned_dir(scope.outer, scope.principal);
    scope.view = nt::create_dir(view_path, scope.principal);
    scope.independent(scope.view.key);
    acquire(scope.auth, 1, scope.view.key);
    scope.auth.values[0] = legacy_id(scope.view.h, scope.view.key);
    nt::repeat_owned_dir(scope.view, scope.principal);
    roster(scope.outer, outer_names, 1, true);
    roster(scope.view, view_names, 0, false);
    const auto vault_path = fixed_child(scope.outer, vault_leaf);
    require_absent(vault_path, true);
    scope.parents();
    nt::repeat_owned_dir(scope.outer, scope.principal);
    scope.vault = nt::create_dir(vault_path, scope.principal);
    scope.independent(scope.vault.key);
    acquire(scope.auth, 2, scope.vault.key);
    validate(scope.auth, 1);
    scope.repeat(0, 0, false, false);
    const auto identity = root_identity(scope.auth);
    CF_SYNC_REGISTRATION registration{};
    registration.StructSize = sizeof(registration);
    registration.ProviderName = provider_name;
    registration.ProviderVersion = provider_version;
    registration.SyncRootIdentity = identity.data();
    registration.SyncRootIdentityLength = static_cast<DWORD>(identity.size());
    CF_SYNC_POLICIES policy{};
    policy.StructSize = sizeof(policy);
    policy.Hydration.Primary = CF_HYDRATION_POLICY_PARTIAL;
    policy.Hydration.Modifier = CF_HYDRATION_POLICY_MODIFIER_NONE;
    policy.Population.Primary = CF_POPULATION_POLICY_ALWAYS_FULL;
    policy.Population.Modifier = CF_POPULATION_POLICY_MODIFIER_NONE;
    policy.InSync = CF_INSYNC_POLICY_NONE;
    policy.HardLink = CF_HARDLINK_POLICY_NONE;
    policy.PlaceholderManagement = CF_PLACEHOLDER_MANAGEMENT_POLICY_DEFAULT;
    // Register the exact own fresh root, never connect or set provider status.
    nt::cf(CfRegisterSyncRoot(scope.view.name.c_str(), &registration, &policy, CF_REGISTER_FLAG_NONE),
           "INGEST_REGISTER");
    scope.repeat(0, 0);
    scope.retire(0, 0, false);
    result.next = scope.auth;
    return result;
}

Receipt ordinary_write(const Authority& input) {
    authority_controls();
    validate(input, 1);
    auto body = expected_body();
    Scope scope(input);
    Receipt result;
    scope.open_existing(0, 0);
    scope.repeat(0, 0);
    require_absent(scope.file());
    scope.repeat(0, 0);
    // Ordinary Win32 application write; no Cloud Files creation/connection.
    HANDLE writer = create_file(scope.file(), scope);
    const auto birth = nt::ordinary(writer, false, 0);
    scope.independent(birth.key);
    acquire(scope.auth, 3, birth.key);
    const auto mark = nt::persist_new_held(writer, scope.principal, birth, cg::View(body));
    checked(nt::same(mark.key, birth.key) &&
            (mark.b.FileAttributes & (FILE_ATTRIBUTE_SPARSE_FILE | FILE_ATTRIBUTE_COMPRESSED)) == 0,
            "INGEST_ORDINARY_BIRTH");
    nt::close(writer);
    ++result.writer_closes;
    // Windows may finish last-write metadata when the writing handle closes.
    // Bind settled metadata from a fresh read-share ordinary owner, not a
    // timestamp guessed from the pre-close writer.
    scope.repeat(1, 0);
    HANDLE settled = nt::opened(scope.file(), GENERIC_READ | READ_CONTROL, FILE_SHARE_READ,
                                 OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    nt::own_acl(settled, scope.principal, false);
    const auto final_mark = nt::ordinary(settled, false, extent);
    checked(nt::same(final_mark.key, birth.key) &&
            timestamp(final_mark.b.CreationTime) == timestamp(mark.b.CreationTime),
            "INGEST_SETTLED_WRITER_ID");
    scope.auth.values[1] = legacy_id(settled, final_mark.key);
    scope.auth.values[2] = timestamp(final_mark.b.CreationTime);
    scope.auth.values[3] = timestamp(final_mark.b.LastWriteTime);
    scope.auth.values[4] = observed_usn(settled, final_mark.key, scope.auth.values[1]);
    scope.auth.stage = 2;
    validate(scope.auth, 2);
    ordinary_repeat(scope, settled, final_mark, scope.auth.values[4], cg::View(body), result);
    result.projected_allocation = allocation(settled);
    nt::close(settled);
    ++result.cold_closes;
    scope.retire(1, 0, false);
    result.next = scope.auth;
    return result;
}

Receipt convert(const Authority& input) {
    authority_controls();
    validate(input, 2);
    const auto expected = expected_body();
    Scope scope(input);
    Receipt result;
    scope.open_existing(1, 0);
    block_controls(scope, result);
    scope.repeat(1, 0);
    HANDLE held = nt::opened(scope.file(), capture_rights, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    const auto original = ordinary_mark(scope, held);
    const auto usn = observed_usn(held, original.key, scope.auth.values[1]);
    cg::Bytes captured(logical_extent);
    read_logical(held, cg::Mut(captured), cg::View(expected), result);
    checked(nt::stable(original, ordinary_mark(scope, held)) &&
            observed_usn(held, original.key, scope.auth.values[1]) == usn, "INGEST_CAPTURE_USN");
    ordinary_repeat(scope, held, original, usn, cg::View(captured), result);
    held_denials(scope, 0, false, result);
    const auto generation = cg::build_generation(cg::View(captured), 1, cg::Digest{});
    checked(generation.payload.size() == payload_extent &&
            generation.manifest.size() == manifest_extent && generation.manifest_sha == manifest_sha() &&
            exact_digest(cg::View(generation.payload), payload_sha()) &&
            exact_digest(cg::View(generation.manifest), manifest_sha()), "INGEST_G0_BYTES");
    const auto payload = write_vault(scope, 0, cg::View(generation.payload), result);
    const auto manifest = write_vault(scope, 1, cg::View(generation.manifest), result);
    VaultGuards guards;
    guards.append(scope, 0, 2, false, &payload);
    guards.append(scope, 1, 2, false, &manifest);
    guards.repeat(scope, 2, false, result);
    guards.deny_write_delete(scope, 2, false, result);
    const auto commit = rc::issue(generation, 1, cg::Digest{}, cg::Digest{},
                                  manifest.witness, payload.witness);
    checked(commit.body.size() == rc::commit_bytes && commit.sha == commit_sha() &&
            exact_digest(cg::View(commit.body), commit_sha()), "INGEST_G0_COMMIT");
    const auto record = write_vault(scope, 2, cg::View(commit.body), result);
    guards.append(scope, 2, 3, false, &record);
    guards.reader(scope, false, result);
    guards.deny_write_delete(scope, 3, false, result);
    // No authority is published or conversion attempted until all original
    // immutable generation bodies, actual flush/known-close cold witnesses,
    // commit KAT and independent compressed Reader succeeded.
    ordinary_repeat(scope, held, original, usn, cg::View(captured), result);
    held_denials(scope, 3, false, result);
    guards.repeat(scope, 3, false, result);
    scope.repeat(1, 3);
    checked(nt::stable(original, ordinary_mark(scope, held)) &&
            observed_usn(held, original.key, scope.auth.values[1]) == usn, "INGEST_LAST_CAPTURE");
    scope.auth.values[5] = usn;
    const auto identity = file_identity(scope.auth);
    // Exactly one metadata-only conversion of this own ordinary file.
    // ConvertUsn is an optional output, not an input compare or a success
    // criterion. Request no API output. Reobserve the exact same held
    // ordinary-to-clean placeholder identity and positive per-file USN.
    nt::cf(CfConvertToPlaceholder(held, identity.data(), static_cast<DWORD>(identity.size()),
                                  CF_CONVERT_FLAG_MARK_IN_SYNC, nullptr, nullptr), "INGEST_CONVERT");
    scope.repeat(1, 3, true);
    const auto post_mark = clean_placeholder(scope, held);
    const auto post_usn = observed_usn(held, post_mark.key, scope.auth.values[1]);
    // Equality is permitted (journal changes can coalesce); reverse,
    // nonpositive/unknown, wrong identity, or a later repeat mismatch HOLD.
    checked(nt::same(original.key, post_mark.key) &&
            nt::directory_path::fixture_usn_matches(usn, post_usn, UsnRelation::at_least),
            "INGEST_CONVERT_USN");
    scope.auth.values[6] = post_usn;
    scope.auth.stage = 3;
    validate(scope.auth, 3);
    scope.repeat(1, 3, true);
    static_cast<void>(clean_repeat(scope, held, scope.auth.values[6], UsnRelation::exact,
                                   cg::View(captured), result));
    held_denials(scope, 3, true, result);
    guards.reader(scope, true, result);
    scope.repeat(1, 3, true);
    const auto after = clean_placeholder(scope, held);
    checked(observed_usn(held, after.key, scope.auth.values[1]) == scope.auth.values[6],
            "INGEST_FINAL_CONVERT_USN");
    nt::close(held);
    guards.retire(result);
    scope.retire(1, 3, true);
    checked(result.writer_closes == 3 && result.cold_closes == 3 && result.vault_cold_reads == 3 &&
            result.vault_guard_reads == 11 && result.guard_closes == 3 &&
            result.view_reads == 4 && result.contention_denials == 23,
            "INGEST_CONVERT_COUNTS");
    result.next = scope.auth;
    return result;
}

Receipt ordinary_read(const Authority& input) {
    authority_controls();
    validate(input, 3);
    const auto expected = expected_body();
    Scope scope(input);
    Receipt result;
    scope.open_existing(1, 3, true);
    scope.repeat(1, 3, true);
    // Normal app IO, not FILE_FLAG_OPEN_REPARSE_POINT, provider transfer or
    // decompression. No child write, mapping, reclaim or forced hydration.
    HANDLE reader = nt::opened(scope.file(), GENERIC_READ | READ_CONTROL, FILE_SHARE_READ,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    // The authenticated post-convert USN is a positive lower bound across
    // stages. A close can advance it; a reversed or zero observation HOLDs.
    static_cast<void>(clean_repeat(scope, reader, scope.auth.values[6], UsnRelation::at_least,
                                   cg::View(expected), result));
    nt::close(reader);
    scope.retire(1, 3, true);
    scope.auth.stage = 4;
    validate(scope.auth, 4);
    checked(result.view_reads == 1, "INGEST_APP_READ_COUNT");
    result.next = scope.auth;
    return result;
}

Receipt finish(const Authority& input) {
    authority_controls();
    validate(input, 4);
    const auto expected = expected_body();
    Scope scope(input);
    Receipt result;
    scope.open_existing(1, 3, true);
    VaultGuards guards;
    for (std::size_t role = 0; role < vault_names.size(); ++role)
        guards.append(scope, role, 3, true);
    guards.reader(scope, true, result);
    scope.repeat(1, 3, true);
    HANDLE clean = nt::opened(scope.file(), capture_rights, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    const auto clean_usn = clean_repeat(scope, clean, scope.auth.values[6], UsnRelation::at_least,
                                        cg::View(expected), result);
    held_denials(scope, 3, true, result);
    // Keep source exclusion through the independent full vault repeat.
    guards.repeat(scope, 3, true, result);
    const auto last = clean_placeholder(scope, clean);
    const auto usn = observed_usn(clean, last.key, scope.auth.values[1]);
    checked(nt::directory_path::fixture_usn_matches(clean_usn, usn, UsnRelation::at_least) &&
            nt::stable(last, clean_placeholder(scope, clean)) &&
            nt::directory_path::fixture_usn_matches(usn,
                observed_usn(clean, last.key, scope.auth.values[1]), UsnRelation::exact),
            "INGEST_PREUNREGISTER");
    nt::close(clean);
    scope.repeat(1, 3, true);
    // Disconnected exact own disposable root; no dirty or unhydrated file.
    // No hostile-same-logon atomic namespace claim across the native close.
    nt::cf(CfUnregisterSyncRoot(scope.view.name.c_str()), "INGEST_UNREGISTER");
    scope.repeat(1, 3, false, false);
    HANDLE survivor = nt::opened(scope.file(), GENERIC_READ | READ_CONTROL, FILE_SHARE_READ,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    const auto mark = ordinary_mark(scope, survivor);
    const auto survivor_usn = observed_usn(survivor, mark.key, scope.auth.values[1]);
    checked(nt::directory_path::fixture_usn_matches(usn, survivor_usn, UsnRelation::at_least),
            "INGEST_SURVIVOR_USN_ORDER");
    ordinary_repeat(scope, survivor, mark, survivor_usn, cg::View(expected), result);
    result.projected_allocation = allocation(survivor);
    nt::close(survivor);
    // Fresh independent post-unregister vault observation with unchanged
    // exact external identity, plus retained read-share holders.
    guards.reader(scope, false, result, false);
    guards.named_after_unregister(scope, result);
    guards.retire(result);
    scope.retire(1, 3, false, false);
    checked(result.view_reads == 2 && result.vault_guard_reads == 9 &&
            result.guard_closes == 3 && result.contention_denials == 3 &&
            result.vault_cold_reads == 3 && result.cold_closes == 3, "INGEST_FINISH_COUNTS");
    result.next = scope.auth;
    return result;
}
} // namespace flitz::clean_ordinary_ingest
