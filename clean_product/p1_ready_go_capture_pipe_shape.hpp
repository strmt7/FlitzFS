#pragma once
// Original private P1 local capture name and ACL geometry, no OS authority.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace flitzfs::p1_pipe_shape {
inline constexpr std::wstring_view local_prefix = L"\\\\.\\pipe\\flitz-p1-owned-event-";
inline constexpr std::array<std::wstring_view, 2> tail{{L"-stdout", L"-stderr"}};
inline constexpr std::size_t suffix_extent = 32U;
inline constexpr std::size_t name_extent = local_prefix.size() + suffix_extent + tail[0].size();
static_assert(tail[0].size() == tail[1].size() && name_extent < 256U);
using Name = std::array<wchar_t, name_extent + 1U>;
using Names = std::array<Name, 2>;
[[nodiscard]] constexpr bool event_suffix(std::wstring_view s) noexcept {
    if (s.size() != suffix_extent)
        return false;
    for (const auto c : s)
        if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f')))
            return false;
    return true;
}
[[nodiscard]] constexpr std::optional<Names> names(std::wstring_view s) noexcept {
    if (!event_suffix(s))
        return std::nullopt;
    Names result{};
    for (std::size_t i = 0; i < result.size(); ++i) {
        std::size_t offset = 0U;
        for (const auto c : local_prefix)
            result[i][offset++] = c;
        for (const auto c : s)
            result[i][offset++] = c;
        for (const auto c : tail[i])
            result[i][offset++] = c;
        if (offset != name_extent || result[i][offset] != L'\0')
            return std::nullopt;
    }
    return result;
}
[[nodiscard]] constexpr bool exact_names(std::wstring_view s, const Names& actual) noexcept {
    const auto expected = names(s);
    return expected && actual == *expected && actual[0] != actual[1];
}

// Fixed SID shape S-1-5-5-X-Y. The SID's actual same-token identity and
// SE_GROUP_LOGON_ID attributes are outside this inert representation check.
inline constexpr std::size_t logon_sid_extent = 20U;
inline constexpr std::size_t acl_extent = 36U; // ACL8 + ACCESS_ALLOWED_ACE8 + SID20
[[nodiscard]] constexpr bool logon_sid(std::span<const unsigned char> bytes) noexcept {
    constexpr std::array<unsigned char, 12> prefix{{
        1U, 3U, 0U, 0U, 0U, 0U, 0U, 5U, 5U, 0U, 0U, 0U
    }};
    if (bytes.size() != logon_sid_extent)
        return false;
    for (std::size_t i = 0; i < prefix.size(); ++i)
        if (bytes[i] != prefix[i])
            return false;
    bool nonzero = false;
    for (std::size_t i = prefix.size(); i < bytes.size(); ++i)
        nonzero |= bytes[i] != 0U;
    return nonzero;
}
// Exact little-endian ACL_REVISION, one ACCESS_ALLOWED_ACE, no inheritance,
// no slack and exact SID/mask. No generic access or ACL parser authority.
[[nodiscard]] constexpr bool acl(std::span<const unsigned char> bytes,
                                 std::span<const unsigned char> sid,
                                 std::uint32_t mask) noexcept {
    if (bytes.size() != acl_extent || !logon_sid(sid))
        return false;
    constexpr std::array<unsigned char, 12> fixed{{
        2U, 0U, 36U, 0U, 1U, 0U, 0U, 0U, 0U, 0U, 28U, 0U
    }};
    for (std::size_t i = 0; i < fixed.size(); ++i)
        if (bytes[i] != fixed[i])
            return false;
    for (std::size_t i = 0; i < 4U; ++i)
        if (bytes[12U + i] != static_cast<unsigned char>((mask >> (i * 8U)) & 0xffU))
            return false;
    for (std::size_t i = 0; i < sid.size(); ++i)
        if (bytes[16U + i] != sid[i])
            return false;
    return true;
}
} // namespace flitzfs::p1_pipe_shape
