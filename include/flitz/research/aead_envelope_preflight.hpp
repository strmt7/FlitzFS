#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

// Original research-only preflight for an optional authenticated payload.
// This does NOT authenticate, encrypt, decrypt, allocate, derive keys or admit
// a shipping format. Every returned byte remains untrusted until an approved
// AEAD provider verifies the full tag under the independently selected key.
namespace flitz::research::aead {

inline constexpr std::size_t kHeader = 96U;
inline constexpr std::size_t kNonce = 12U;
inline constexpr std::size_t kTag = 16U;
inline constexpr std::uint64_t kMaxRecord = 1024U * 1024U;
inline constexpr std::array<std::byte, 8U> kMagic{
    std::byte{'F'}, std::byte{'Z'}, std::byte{'A'}, std::byte{'E'},
    std::byte{'R'}, std::byte{'0'}, std::byte{'0'}, std::byte{'1'}};

using Epoch = std::array<std::byte, 16U>;
enum class Product : std::uint8_t { zip = 1U, fs = 2U, ram = 3U };

// Values must come from an independently trusted, context-bound manifest or
// caller admission, not merely be copied back from this untrusted header.
struct ExpectedContext {
    Product product{};
    Epoch epoch{};
    std::uint64_t object{};
    std::uint64_t generation{};
    std::uint64_t ordinal{};
    std::uint64_t logical{};
    std::uint64_t ciphertext{};
    std::uint32_t codec{};
};

struct Limits {
    std::uint64_t logical{};
    std::uint64_t ciphertext{};
};

// This is an untrusted, borrowed view. Lifetime and immutability remain the
// caller's responsibility. The provider later receives the exact header as
// AAD, the exact 96-bit nonce, the complete ciphertext and full 128-bit tag.
struct UnauthenticatedView {
    std::span<const std::byte> aad;
    std::span<const std::byte> nonce;
    std::span<const std::byte> ciphertext;
    std::span<const std::byte> tag;
};

namespace detail {
inline constexpr unsigned octet(std::byte value) noexcept {
    return std::to_integer<unsigned>(value);
}

// Only used on the complete fixed-size header and fixed fields below.
inline constexpr std::uint64_t little(std::span<const std::byte, kHeader> bytes,
                                      std::size_t offset, std::size_t width) noexcept {
    std::uint64_t value = 0U;
    for (std::size_t i = 0; i < width; ++i)
        value |= static_cast<std::uint64_t>(octet(bytes[offset + i])) << (8U * i);
    return value;
}

inline constexpr bool product_ok(Product product) noexcept {
    return product == Product::zip || product == Product::fs || product == Product::ram;
}

inline constexpr bool nonzero_epoch(const Epoch& value) noexcept {
    return std::any_of(value.begin(), value.end(), [](std::byte b) { return b != std::byte{0}; });
}
}  // namespace detail

[[nodiscard]] inline std::optional<UnauthenticatedView>
preflight(std::span<const std::byte> frame, const ExpectedContext& expected, Limits limits) noexcept {
    if (!detail::product_ok(expected.product) || !detail::nonzero_epoch(expected.epoch) ||
        expected.generation == 0U || expected.object == 0U || limits.logical > kMaxRecord ||
        limits.ciphertext > kMaxRecord || expected.logical > limits.logical ||
        expected.ciphertext > limits.ciphertext || (expected.logical == 0U) != (expected.ciphertext == 0U) ||
        frame.size() < kHeader + kTag || frame.size() > kHeader + kMaxRecord + kTag)
        return std::nullopt;

    const auto header = frame.first<kHeader>();
    if (!std::equal(kMagic.begin(), kMagic.end(), header.begin()) ||
        detail::little(header, 8U, 2U) != kHeader || detail::little(header, 10U, 2U) != 1U ||
        detail::octet(header[12U]) != 1U ||
        detail::octet(header[13U]) != static_cast<unsigned>(expected.product) ||
        header[14U] != std::byte{0} || header[15U] != std::byte{0})
        return std::nullopt;

    const auto ciphertext = detail::little(header, 16U, 8U);
    const auto logical = detail::little(header, 24U, 8U);
    if (ciphertext != expected.ciphertext || logical != expected.logical ||
        !std::equal(expected.epoch.begin(), expected.epoch.end(), header.begin() + 32) ||
        detail::little(header, 48U, 8U) != expected.object ||
        detail::little(header, 56U, 8U) != expected.generation ||
        detail::little(header, 64U, 8U) != expected.ordinal ||
        detail::little(header, 84U, 4U) != expected.codec ||
        detail::little(header, 88U, 8U) != 0U)
        return std::nullopt;

    const auto extent = static_cast<std::size_t>(ciphertext);  // bounded above before conversion
    if (extent != frame.size() - kHeader - kTag)
        return std::nullopt;
    return UnauthenticatedView{header, header.subspan<72U, kNonce>(),
                               frame.subspan(kHeader, extent), frame.last<kTag>()};
}

}  // namespace flitz::research::aead
