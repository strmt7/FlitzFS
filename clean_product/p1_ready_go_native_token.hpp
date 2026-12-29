#pragma once
// Original private P1 test-only native token witness. Read-only token queries.
// Caller owns the exact TOKEN_QUERY handle; this module never closes/changes it.
#ifndef _WIN32
#error Windows native test-only token witness
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>

namespace flitzfs::p1_native_fixture {
inline constexpr std::size_t max_rows = 128U;
inline constexpr std::size_t max_token_bytes = 65536U;
struct Sid {
    std::array<BYTE, SECURITY_MAX_SID_SIZE> bytes{};
    DWORD extent{};
    friend constexpr bool operator==(const Sid&, const Sid&) = default;
};
struct Witness {
    Sid user{};
    std::uint64_t token{}, authentication{}, modification{};
    DWORD session{}, groups{}, privileges{};
    friend constexpr bool operator==(const Witness&, const Witness&) = default;
};
[[nodiscard]] constexpr std::uint64_t luid(LUID value) noexcept {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(value.HighPart)) << 32U) |
           static_cast<std::uint64_t>(value.LowPart);
}
[[nodiscard]] constexpr bool same_logon(const Witness& a, const Witness& b) noexcept {
    // Token IDs are process-token identities, not a parent/child equality rule.
    return a.user == b.user && a.authentication == b.authentication && a.session == b.session;
}
template <typename T>
[[nodiscard]] bool scalar(HANDLE token, TOKEN_INFORMATION_CLASS role, T& out) noexcept {
    DWORD got = 0;
    return GetTokenInformation(token, role, &out, static_cast<DWORD>(sizeof(out)), &got) != FALSE &&
           got == sizeof(out);
}
template <std::size_t N>
[[nodiscard]] bool variable(HANDLE token, TOKEN_INFORMATION_CLASS role,
                            std::array<std::byte, N>& raw, DWORD& got) noexcept {
    static_assert(N <= max_token_bytes);
    got = 0;
    return GetTokenInformation(token, role, raw.data(), static_cast<DWORD>(raw.size()), &got) != FALSE &&
           got > 0U && got <= raw.size();
}
[[nodiscard]] std::optional<Sid> bounded_sid(const std::byte* raw, std::size_t got,
                                             std::size_t floor, PSID sid) noexcept {
    const auto base = reinterpret_cast<std::uintptr_t>(raw);
    const auto ptr = reinterpret_cast<std::uintptr_t>(sid);
    if (ptr < base || ptr % alignof(SID) != 0U || ptr - base < floor || ptr - base > got ||
        got - (ptr - base) < 8U)
        return std::nullopt;
    const auto at = static_cast<std::size_t>(ptr - base);
    const auto count = std::to_integer<unsigned>(raw[at + 1U]);
    const auto extent = 8U + 4U * count;
    Sid out{};
    if (extent > out.bytes.size() || extent > got - at ||
        std::to_integer<unsigned>(raw[at]) != SID_REVISION ||
        IsValidSid(sid) == FALSE || GetLengthSid(sid) != extent)
        return std::nullopt;
    std::memcpy(out.bytes.data(), raw + at, extent);
    out.extent = static_cast<DWORD>(extent);
    return out;
}
[[nodiscard]] std::optional<Sid> well_known(WELL_KNOWN_SID_TYPE type) noexcept {
    Sid out{};
    DWORD got = static_cast<DWORD>(out.bytes.size());
    if (CreateWellKnownSid(type, nullptr, out.bytes.data(), &got) == FALSE ||
        got < 8U || got > out.bytes.size() || IsValidSid(out.bytes.data()) == FALSE ||
        GetLengthSid(out.bytes.data()) != got)
        return std::nullopt;
    out.extent = got;
    return out;
}
[[nodiscard]] bool same_statistics(const TOKEN_STATISTICS& a, const TOKEN_STATISTICS& b) noexcept {
    return luid(a.TokenId) == luid(b.TokenId) && luid(a.AuthenticationId) == luid(b.AuthenticationId) &&
           luid(a.ModifiedId) == luid(b.ModifiedId) && a.TokenType == b.TokenType &&
           a.GroupCount == b.GroupCount && a.PrivilegeCount == b.PrivilegeCount;
}
[[nodiscard]] bool exact_medium(const Sid& sid) noexcept {
    // S-1-16-8192: one subauthority, security mandatory label authority.
    constexpr std::array<BYTE, 8> prefix{{SID_REVISION, 1U, 0U, 0U, 0U, 0U, 0U, 16U}};
    if (sid.extent != 12U)
        return false;
    for (std::size_t i = 0; i < prefix.size(); ++i)
        if (sid.bytes[i] != prefix[i])
            return false;
    DWORD rid = 0;
    std::memcpy(&rid, sid.bytes.data() + 8U, sizeof(rid));
    return rid == SECURITY_MANDATORY_MEDIUM_RID;
}
[[nodiscard]] std::optional<Witness> observe_standard(HANDLE token) noexcept {
    // Conservative admission, not a general Windows account classifier.
    // Default elevation type alone is insufficient (e.g. admin with UAC off).
    TOKEN_STATISTICS first{}, last{};
    TOKEN_TYPE type{};
    TOKEN_ELEVATION elevation{};
    TOKEN_ELEVATION_TYPE elevation_type{};
    DWORD session = 0, ui_access = 1, app_container = 1, restrictions = 1;
    if (!scalar(token, TokenStatistics, first) || first.TokenType != TokenPrimary ||
        luid(first.TokenId) == 0U || luid(first.AuthenticationId) == 0U ||
        luid(first.ModifiedId) == 0U || !scalar(token, TokenType, type) || type != TokenPrimary ||
        !scalar(token, TokenElevation, elevation) || elevation.TokenIsElevated != 0U ||
        !scalar(token, TokenElevationType, elevation_type) || elevation_type != TokenElevationTypeDefault ||
        !scalar(token, TokenSessionId, session) || session == 0U ||
        !scalar(token, TokenUIAccess, ui_access) || ui_access != 0U ||
        !scalar(token, TokenIsAppContainer, app_container) || app_container != 0U ||
        !scalar(token, TokenHasRestrictions, restrictions) || restrictions != 0U)
        return std::nullopt;

    // Fixed local data only. Preserve no raw SID, path, LUID or attribute output.
    constexpr std::array<WELL_KNOWN_SID_TYPE, 7> roles{{
        WinBuiltinAdministratorsSid, WinLocalSystemSid, WinLocalServiceSid, WinNetworkServiceSid,
        WinAnonymousSid, WinAuthenticatedUserSid, WinBuiltinUsersSid
    }};
    std::array<Sid, roles.size()> known{};
    for (std::size_t i = 0; i < roles.size(); ++i) {
        const auto s = well_known(roles[i]);
        if (!s)
            return std::nullopt;
        known[i] = *s;
        for (std::size_t j = 0; j < i; ++j)
            if (known[j] == known[i])
                return std::nullopt;
    }
    alignas(TOKEN_USER) std::array<std::byte, 512U> user_raw{};
    DWORD got = 0;
    if (!variable(token, TokenUser, user_raw, got) || got < sizeof(TOKEN_USER))
        return std::nullopt;
    TOKEN_USER user{};
    std::memcpy(&user, user_raw.data(), sizeof(user));
    const auto sid = bounded_sid(user_raw.data(), got, sizeof(TOKEN_USER), user.User.Sid);
    if (!sid || *sid == known[0] || *sid == known[1] || *sid == known[2] ||
        *sid == known[3] || *sid == known[4])
        return std::nullopt;

    alignas(TOKEN_MANDATORY_LABEL) std::array<std::byte, 512U> integrity_raw{};
    if (!variable(token, TokenIntegrityLevel, integrity_raw, got) || got < sizeof(TOKEN_MANDATORY_LABEL))
        return std::nullopt;
    TOKEN_MANDATORY_LABEL label{};
    std::memcpy(&label, integrity_raw.data(), sizeof(label));
    const auto integrity = bounded_sid(integrity_raw.data(), got, sizeof(label), label.Label.Sid);
    if (!integrity || !exact_medium(*integrity) || (label.Label.Attributes & SE_GROUP_INTEGRITY) == 0U)
        return std::nullopt;

    alignas(TOKEN_GROUPS) std::array<std::byte, max_token_bytes> group_raw{};
    constexpr auto group_off = offsetof(TOKEN_GROUPS, Groups);
    if (!variable(token, TokenGroups, group_raw, got) || got < group_off)
        return std::nullopt;
    DWORD groups = 0;
    std::memcpy(&groups, group_raw.data(), sizeof(groups));
    if (groups == 0U || groups > max_rows || groups != first.GroupCount ||
        groups > (got - group_off) / sizeof(SID_AND_ATTRIBUTES))
        return std::nullopt;
    const auto floor = group_off + static_cast<std::size_t>(groups) * sizeof(SID_AND_ATTRIBUTES);
    std::array<Sid, max_rows> seen{};
    bool authenticated = false, users = false;
    for (DWORD i = 0; i < groups; ++i) {
        SID_AND_ATTRIBUTES row{};
        const auto at = group_off + static_cast<std::size_t>(i) * sizeof(row);
        std::memcpy(&row, group_raw.data() + at, sizeof(row));
        const auto gs = bounded_sid(group_raw.data(), got, floor, row.Sid);
        if (!gs || *gs == known[0]) // Admin SID absent even if disabled or deny-only.
            return std::nullopt;
        for (DWORD j = 0; j < i; ++j)
            if (seen[j] == *gs)
                return std::nullopt;
        seen[i] = *gs;
        const bool enabled = (row.Attributes & SE_GROUP_ENABLED) != 0U;
        const bool deny_only = (row.Attributes & SE_GROUP_USE_FOR_DENY_ONLY) != 0U;
        // No deny-only group is accepted in this conservative unfiltered profile.
        if (deny_only)
            return std::nullopt;
        if (*gs == known[5]) authenticated = enabled;
        if (*gs == known[6]) users = enabled;
    }
    if (!authenticated || !users)
        return std::nullopt;
    group_raw.fill(std::byte{});
    if (!variable(token, TokenRestrictedSids, group_raw, got) || got < group_off)
        return std::nullopt;
    DWORD restricted = 1;
    std::memcpy(&restricted, group_raw.data(), sizeof(restricted));
    if (restricted != 0U)
        return std::nullopt;

    // Admin-like privileges must be absent, even disabled, for this test lane.
    constexpr std::array<const wchar_t*, 9> excluded{{
        L"SeBackupPrivilege", L"SeRestorePrivilege", L"SeTakeOwnershipPrivilege",
        L"SeDebugPrivilege", L"SeLoadDriverPrivilege", L"SeTcbPrivilege",
        L"SeAssignPrimaryTokenPrivilege", L"SeCreateTokenPrivilege", L"SeImpersonatePrivilege"
    }};
    std::array<std::uint64_t, excluded.size()> forbidden{};
    for (std::size_t i = 0; i < excluded.size(); ++i) {
        LUID q{};
        if (LookupPrivilegeValueW(nullptr, excluded[i], &q) == FALSE)
            return std::nullopt;
        forbidden[i] = luid(q);
        for (std::size_t j = 0; j < i; ++j)
            if (forbidden[j] == forbidden[i])
                return std::nullopt;
    }
    alignas(TOKEN_PRIVILEGES) std::array<std::byte, offsetof(TOKEN_PRIVILEGES, Privileges) +
        max_rows * sizeof(LUID_AND_ATTRIBUTES)> privilege_raw{};
    constexpr auto privilege_off = offsetof(TOKEN_PRIVILEGES, Privileges);
    if (!variable(token, TokenPrivileges, privilege_raw, got) || got < privilege_off)
        return std::nullopt;
    DWORD privileges = 0;
    std::memcpy(&privileges, privilege_raw.data(), sizeof(privileges));
    if (privileges > max_rows || privileges != first.PrivilegeCount ||
        got != privilege_off + static_cast<std::size_t>(privileges) * sizeof(LUID_AND_ATTRIBUTES))
        return std::nullopt;
    std::array<std::uint64_t, max_rows> found{};
    for (DWORD i = 0; i < privileges; ++i) {
        LUID_AND_ATTRIBUTES row{};
        const auto at = privilege_off + static_cast<std::size_t>(i) * sizeof(row);
        std::memcpy(&row, privilege_raw.data() + at, sizeof(row));
        const auto q = luid(row.Luid);
        for (const auto f : forbidden)
            if (q == f)
                return std::nullopt;
        for (DWORD j = 0; j < i; ++j)
            if (found[j] == q)
                return std::nullopt;
        found[i] = q;
    }
    if (!scalar(token, TokenStatistics, last) || !same_statistics(first, last))
        return std::nullopt;
    return Witness{*sid, luid(first.TokenId), luid(first.AuthenticationId), luid(first.ModifiedId),
                   session, groups, privileges};
}
} // namespace flitzfs::p1_native_fixture
