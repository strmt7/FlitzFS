#pragma once
// Original fixed synthetic native read-only cancellation fixture contract.
// No platform calls, file authority, process, caller data or publication.
#include "clean_native_cancel_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace flitzfs::clean_product::native_cancel_fixture {
namespace model = native_cancel_model;
using Digest = std::array<unsigned char, 32>;
using Identity = std::array<unsigned char, 16>;

inline constexpr std::uint32_t fixture_extent = 131073U;
inline constexpr std::uint32_t seed = 0x712ac4f1U;
inline constexpr model::Tick request_window = 2000U;
inline constexpr model::Tick drain_grace = 4000U;
inline constexpr std::string_view expected_body_sha =
    "cfb904f350bdc887a3e91a0b5e5ab704cea70e4a0b4d0e25bb96e71a5ac37320";
inline constexpr std::string_view magic = "FZCANCEL1";
inline constexpr std::size_t token_extent = 294U;
using TokenText = std::array<char, token_extent + 1U>;

enum class Phase : std::uint8_t { a, b, c, d, e };
struct PhaseSpec {
    Phase phase{};
    model::Mode mode{};
    std::uint32_t offset{}, requested{};
    bool pre_cancel{}, late_cancel{}, pending_cancel{};
    std::string_view expected_sha{};
};
inline constexpr std::array<PhaseSpec, 5> phases{{
    {Phase::a, model::Mode::body, 17U, 4097U, false, false, false,
     "d2dafbbaae1ca4e9d0727585f89600757192b45d287601a78c7a88b4c45de3e4"},
    {Phase::b, model::Mode::eof_probe, fixture_extent, 1U, false, false, false,
     "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    // The pre-acquire control prepares one valid inert plan, but submits nothing.
    {Phase::c, model::Mode::body, 0U, 1U, true, false, false, {}},
    {Phase::d, model::Mode::body, 8193U, 4097U, false, true, false,
     "ccb9add6aa69e0e6d7b0f1a28d7d92bdb4657152b1852f919f289ebafe870cca"},
    {Phase::e, model::Mode::body, 65536U, 65536U, false, true, true,
     "eb45deb7ffc606af797dd0f5a270c2f385d68bc487d67d62babb39c861867155"},
}};
[[nodiscard]] constexpr model::Plan plan(const PhaseSpec& p, model::Tick start) noexcept {
    return {p.mode, fixture_extent, p.offset, p.requested, start, request_window, drain_grace};
}

[[nodiscard]] constexpr bool generate(std::span<unsigned char> output) noexcept {
    if (output.size() != fixture_extent)
        return false;
    auto x = seed;
    for (auto& byte : output) {
        x ^= x << 13U;
        x ^= x >> 17U;
        x ^= x << 5U;
        byte = static_cast<unsigned char>(x & 255U);
    }
    return true;
}

[[nodiscard]] constexpr int nibble(char c) noexcept {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}
template <std::size_t N> [[nodiscard]] constexpr bool nonzero(const std::array<unsigned char, N>& bytes) noexcept {
    for (const auto byte : bytes)
        if (byte != 0U)
            return true;
    return false;
}
[[nodiscard]] constexpr bool digest_text(const Digest& digest, std::string_view text) noexcept {
    if (text.size() != digest.size() * 2U)
        return false;
    for (std::size_t i = 0; i < digest.size(); ++i) {
        const int hi = nibble(text[i * 2U]);
        const int lo = nibble(text[i * 2U + 1U]);
        if (hi < 0 || lo < 0 || digest[i] != static_cast<unsigned char>(hi * 16 + lo))
            return false;
    }
    return true;
}

// The root and file are exact independently supplied expectations, not
// generated authority. The ephemeral AuthenticationId and exact own ACL
// revalidation are separate. No pathname, SID/digest, OS handle or pointer.
struct Mark {
    std::uint64_t creation{}, write{}, change{};
    std::uint32_t attributes{};
    friend bool operator==(const Mark&, const Mark&) = default;
};
struct Expected {
    std::uint64_t authentication{}, volume{};
    Identity root{}, file{};
    Mark root_mark{}, file_mark{};
    Digest body_digest{};
    friend bool operator==(const Expected&, const Expected&) = default;
};
inline constexpr std::uint32_t directory_attr = 0x10U;
inline constexpr std::uint32_t refused_attrs =
    0x40U | 0x200U | 0x400U | 0x800U | 0x1000U | 0x4000U | 0x40000U | 0x400000U;
[[nodiscard]] constexpr bool valid_mark(const Mark& m, bool directory) noexcept {
    constexpr auto max_time = static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
    return m.creation > 0U && m.creation <= max_time && m.write > 0U && m.write <= max_time && m.change > 0U &&
           m.change <= max_time && m.attributes != 0U && (m.attributes & refused_attrs) == 0U &&
           ((m.attributes & directory_attr) != 0U) == directory;
}
[[nodiscard]] constexpr bool valid(const Expected& e) noexcept {
    return e.authentication != 0U && e.volume != 0U && nonzero(e.root) && nonzero(e.file) && e.root != e.file &&
           valid_mark(e.root_mark, true) && valid_mark(e.file_mark, false) &&
           digest_text(e.body_digest, expected_body_sha);
}

namespace detail {
inline constexpr std::string_view alphabet = "0123456789abcdef";
struct Writer {
    TokenText value{};
    std::size_t at{};
    bool good{true};
    constexpr void put(char c) noexcept {
        if (at >= token_extent) {
            good = false;
            return;
        }
        value[at++] = c;
    }
    constexpr void text(std::string_view s) noexcept {
        for (const auto c : s)
            put(c);
    }
    constexpr void separator() noexcept {
        put('|');
    }
    constexpr void number(std::uint64_t n, unsigned width) noexcept {
        if (width == 0U || width > 16U) {
            good = false;
            return;
        }
        for (unsigned i = width; i > 0U; --i) {
            const auto part = static_cast<std::size_t>((n >> ((i - 1U) * 4U)) & 15U);
            put(alphabet[part]);
        }
    }
    template <std::size_t N> constexpr void bytes(const std::array<unsigned char, N>& a) noexcept {
        for (const auto b : a)
            number(b, 2U);
    }
    constexpr void mark(const Mark& m) noexcept {
        separator();
        number(m.creation, 16U);
        separator();
        number(m.write, 16U);
        separator();
        number(m.change, 16U);
        separator();
        number(m.attributes, 8U);
    }
};
struct Cursor {
    std::string_view raw;
    std::size_t at{};
    [[nodiscard]] constexpr bool take(std::string_view want) noexcept {
        if (at > raw.size() || want.size() > raw.size() - at || raw.substr(at, want.size()) != want)
            return false;
        at += want.size();
        return true;
    }
    [[nodiscard]] constexpr bool number(unsigned width, std::uint64_t& value) noexcept {
        if (width == 0U || width > 16U || at > raw.size() || width > raw.size() - at)
            return false;
        std::uint64_t next = 0U;
        for (unsigned i = 0; i < width; ++i) {
            const int v = nibble(raw[at + i]);
            if (v < 0)
                return false;
            next = (next << 4U) | static_cast<std::uint64_t>(v);
        }
        value = next;
        at += width;
        return true;
    }
    template <std::size_t N> [[nodiscard]] constexpr bool bytes(std::array<unsigned char, N>& target) noexcept {
        for (auto& b : target) {
            std::uint64_t n = 0U;
            if (!number(2U, n))
                return false;
            b = static_cast<unsigned char>(n);
        }
        return true;
    }
    [[nodiscard]] constexpr bool mark(Mark& m) noexcept {
        std::uint64_t attr = 0U;
        if (!take("|") || !number(16U, m.creation) || !take("|") || !number(16U, m.write) || !take("|") ||
            !number(16U, m.change) || !take("|") || !number(8U, attr))
            return false;
        m.attributes = static_cast<std::uint32_t>(attr);
        return true;
    }
};
}  // namespace detail

static_assert(token_extent == 9U + 16U + 16U + 32U + 32U + 6U * 16U + 2U * 8U + 64U + 13U);
[[nodiscard]] constexpr std::optional<TokenText> encode(const Expected& e) noexcept {
    if (!valid(e))
        return std::nullopt;
    detail::Writer w{};
    w.text(magic);
    w.separator();
    w.number(e.authentication, 16U);
    w.separator();
    w.number(e.volume, 16U);
    w.separator();
    w.bytes(e.root);
    w.separator();
    w.bytes(e.file);
    w.mark(e.root_mark);
    w.mark(e.file_mark);
    w.separator();
    w.bytes(e.body_digest);
    if (!w.good || w.at != token_extent || w.value[token_extent] != '\0')
        return std::nullopt;
    return w.value;
}
[[nodiscard]] constexpr std::optional<Expected> decode(std::string_view raw) noexcept {
    if (raw.size() != token_extent)
        return std::nullopt;
    detail::Cursor c{raw};
    Expected e{};
    if (!c.take(magic) || !c.take("|") || !c.number(16U, e.authentication) || !c.take("|") ||
        !c.number(16U, e.volume) || !c.take("|") || !c.bytes(e.root) || !c.take("|") || !c.bytes(e.file) ||
        !c.mark(e.root_mark) || !c.mark(e.file_mark) || !c.take("|") || !c.bytes(e.body_digest) ||
        c.at != token_extent || !valid(e))
        return std::nullopt;
    return e;
}

// Fixed raw Win32 status values; native source separately static_asserts the
// installed SDK definitions. Classification is inert and owns no resource.
inline constexpr std::uint32_t err_eof = 38U, err_aborted = 995U, err_incomplete = 996U, err_pending = 997U,
                               err_not_found = 1168U;
inline constexpr std::uint32_t wait_object = 0U, wait_timeout = 258U;
enum class SubmitKind : std::uint8_t { immediate, pending, eof_terminal, unknown };
[[nodiscard]] constexpr SubmitKind submit(bool success, std::uint32_t error, model::Mode mode) noexcept {
    if (success)
        return error == 0U ? SubmitKind::immediate : SubmitKind::unknown;
    if (error == err_pending)
        return SubmitKind::pending;
    if (error == err_eof && mode == model::Mode::eof_probe)
        return SubmitKind::eof_terminal;
    return SubmitKind::unknown;
}
[[nodiscard]] constexpr model::Signal signal(std::uint32_t wait) noexcept {
    if (wait == wait_object)
        return model::Signal::signaled;
    if (wait == wait_timeout)
        return model::Signal::not_signaled;
    return model::Signal::unknown;
}
[[nodiscard]] constexpr model::ReadObservation result(bool success, std::uint32_t error, std::uint32_t transferred,
                                                      model::Mode mode, model::Signal observed) noexcept {
    if (observed == model::Signal::unknown || (success && error != 0U))
        return {model::Result::unknown, 0U, observed};
    if (success)
        return {model::Result::body, transferred, observed};
    // Never use the out count on failure. Zero is credited application
    // extent, not physical transfer evidence.
    if (error == err_incomplete)
        return {model::Result::pending, 0U, observed};
    if (error == err_aborted)
        return {model::Result::aborted, 0U, observed};
    if (error == err_eof && mode == model::Mode::eof_probe)
        return {model::Result::eof, 0U, observed};
    return {model::Result::unknown, 0U, observed};
}
[[nodiscard]] constexpr model::CancelReturn cancel_result(bool success, std::uint32_t error) noexcept {
    if (success && error == 0U)
        return model::CancelReturn::accepted;
    if (!success && error == err_not_found)
        return model::CancelReturn::not_found;
    return model::CancelReturn::other_error;
}
}  // namespace flitzfs::clean_product::native_cancel_fixture
