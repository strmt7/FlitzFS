#pragma once
// Original private FLTZFP01 research codec. Not a production stored codec ID.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzfs::detail::framed_prefix_research {
using Bytes = std::vector<std::uint8_t>;
using View = std::span<const std::uint8_t>;
using Mutable = std::span<std::uint8_t>;

inline constexpr std::size_t header_bytes = 32;
inline constexpr std::size_t prefix_bytes = 24;
inline constexpr std::size_t block_bytes = 4096;
inline constexpr std::size_t max_blocks = 16;
inline constexpr std::size_t descriptor_bytes = 8;
inline constexpr std::size_t max_body = block_bytes * max_blocks;
inline constexpr std::size_t max_raw = prefix_bytes + max_body;
inline constexpr std::size_t max_attempt = header_bytes + prefix_bytes + max_blocks * descriptor_bytes + max_body;
inline constexpr std::size_t max_wire = max_raw - 1;
inline constexpr std::array<std::uint8_t, 8> native_magic{'F','L','T','X','P','E','0','1'};
inline constexpr std::array<std::uint8_t, 8> wire_magic{'F','L','T','Z','F','P','0','1'};

enum class Kind : std::uint8_t { raw = 0, zero = 1, period = 2 };
struct Descriptor {
    std::uint16_t logical{};
    std::uint16_t stored{};
    Kind kind{};
    std::array<std::uint8_t, 3> reserved{};
};
using PrefixScratch = std::array<std::uint16_t, block_bytes>;
using Descriptors = std::array<Descriptor, max_blocks>;
static_assert(sizeof(Descriptor) == descriptor_bytes);
static_assert(sizeof(PrefixScratch) == 8192);
static_assert(sizeof(Descriptors) == 128);
static_assert(max_raw == 65560 && max_attempt == 65720 && max_wire == 65559);

struct EncodeResult {
    std::size_t attempted_wire_bytes{};
    std::optional<Bytes> wire;
};

inline void require(bool condition) {
    if (!condition) throw std::invalid_argument("FLTZFP01 shape or canonicality");
}

inline std::uint64_t get_le(View bytes, std::size_t offset, std::size_t width) {
    require(width > 0 && width <= 8 && offset <= bytes.size() && width <= bytes.size() - offset);
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < width; ++i) {
        value |= static_cast<std::uint64_t>(bytes[offset + i]) << (8U * i);
    }
    return value;
}

inline void put_le(Mutable bytes, std::size_t offset, std::size_t width, std::uint64_t value) {
    require(width > 0 && width <= 8 && offset <= bytes.size() && width <= bytes.size() - offset);
    if (width < 8) require(value < (std::uint64_t{1} << (8U * width)));
    for (std::size_t i = 0; i < width; ++i) {
        bytes[offset + i] = static_cast<std::uint8_t>((value >> (8U * i)) & 255U);
    }
}

inline void check_prefix(View prefix) {
    require(prefix.size() == prefix_bytes);
    require(std::equal(native_magic.begin(), native_magic.end(), prefix.begin()));
    const auto inode = get_le(prefix, 8, 8);
    const auto block = get_le(prefix, 16, 8);
    require(inode >= 2 && inode < (std::uint64_t{1} << 61U) && block < (std::uint64_t{1} << 24U));
}

inline void check_raw(View raw) {
    require(raw.size() > prefix_bytes && raw.size() <= max_raw);
    check_prefix(raw.first(prefix_bytes));
    require(raw.back() != 0);
}

inline std::size_t block_count(std::size_t body) {
    require(body > 0 && body <= max_body);
    return 1 + (body - 1) / block_bytes;
}

inline Descriptor classify(View body, PrefixScratch& scratch) {
    const auto n = body.size();
    require(n > 0 && n <= block_bytes);
    const auto logical = static_cast<std::uint16_t>(n);
    if (std::all_of(body.begin(), body.end(), [](std::uint8_t b) { return b == 0; })) {
        return {logical, 0, Kind::zero, {}};
    }
    scratch[0] = 0;
    for (std::size_t i = 1; i < n; ++i) {
        std::size_t q = scratch[i - 1];
        while (q != 0 && body[i] != body[q]) q = scratch[q - 1];
        if (body[i] == body[q]) ++q;
        require(q <= i);
        scratch[i] = static_cast<std::uint16_t>(q);
    }
    const auto p = n - scratch[n - 1];
    require(p > 0 && p <= n);
    if (p < n) {
        // The maximal border proves the shortest partial repetition. Check
        // every suffix byte explicitly; no divisibility requirement.
        for (std::size_t i = p; i < n; ++i) require(body[i] == body[i-p]);
        return {logical, static_cast<std::uint16_t>(p), Kind::period, {}};
    }
    return {logical, logical, Kind::raw, {}};
}

inline bool exact_descriptor(const Descriptor& a, const Descriptor& b) {
    return a.logical == b.logical && a.stored == b.stored && a.kind == b.kind &&
           a.reserved == b.reserved;
}

inline EncodeResult encode(View raw) {
    check_raw(raw);
    const auto body = raw.subspan(prefix_bytes);
    const auto count = block_count(body.size());
    Descriptors descriptors{};
    PrefixScratch scratch{};
    std::size_t stored = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto start = i * block_bytes;
        const auto length = std::min(block_bytes, body.size() - start);
        const auto d = classify(body.subspan(start, length), scratch);
        require(d.stored <= body.size() - stored);
        descriptors[i] = d;
        stored += d.stored;
    }
    const auto desc_size = count * descriptor_bytes;
    const auto data_offset = header_bytes + prefix_bytes + desc_size;
    const auto complete = data_offset + stored;
    require(complete <= max_attempt);
    if (complete >= raw.size()) return {complete, std::nullopt};
    require(complete <= max_wire);
    // Only the strictly smaller complete wire is allocated.
    Bytes wire(complete, 0);
    Mutable dst(wire);
    std::copy(wire_magic.begin(), wire_magic.end(), dst.begin());
    put_le(dst, 8, 2, header_bytes);
    put_le(dst, 10, 2, prefix_bytes);
    put_le(dst, 12, 4, raw.size());
    put_le(dst, 16, 4, body.size());
    put_le(dst, 20, 2, block_bytes);
    put_le(dst, 22, 2, count);
    put_le(dst, 24, 4, desc_size);
    put_le(dst, 28, 4, stored);
    std::copy(raw.first(prefix_bytes).begin(), raw.first(prefix_bytes).end(),
              dst.subspan(header_bytes, prefix_bytes).begin());
    std::size_t written = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto d = descriptors[i];
        const auto offset = header_bytes + prefix_bytes + i * descriptor_bytes;
        put_le(dst, offset, 2, d.logical);
        put_le(dst, offset + 2, 2, d.stored);
        dst[offset + 4] = static_cast<std::uint8_t>(d.kind);
        require(d.stored <= stored - written);
        const auto source = body.subspan(i * block_bytes, d.stored);
        std::copy(source.begin(), source.end(), dst.subspan(data_offset + written, d.stored).begin());
        written += d.stored;
    }
    require(written == stored);
    return {complete, std::move(wire)};
}

inline Bytes decode(View wire) {
    require(wire.size() >= header_bytes + prefix_bytes + descriptor_bytes && wire.size() <= max_wire);
    require(std::equal(wire_magic.begin(), wire_magic.end(), wire.begin()));
    require(get_le(wire, 8, 2) == header_bytes && get_le(wire, 10, 2) == prefix_bytes);
    const auto body64 = get_le(wire, 16, 4);
    require(body64 > 0 && body64 <= max_body);
    const auto body = static_cast<std::size_t>(body64);
    const auto logical = prefix_bytes + body;
    require(get_le(wire, 12, 4) == logical && wire.size() < logical);
    require(get_le(wire, 20, 2) == block_bytes);
    const auto count = block_count(body);
    require(get_le(wire, 22, 2) == count);
    const auto desc_size = descriptor_bytes * count;
    require(get_le(wire, 24, 4) == desc_size);
    const auto data_offset = header_bytes + prefix_bytes + desc_size;
    require(data_offset <= wire.size());
    const auto stored = wire.size() - data_offset;
    require(stored <= body && get_le(wire, 28, 4) == stored);
    const auto literal = wire.subspan(header_bytes, prefix_bytes);
    check_prefix(literal);
    // All attacker-controlled geometry and canonical descriptor shape must
    // be checked before the single bounded decoded allocation.
    Descriptors descriptors{};
    std::size_t sum = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto offset = header_bytes + prefix_bytes + i * descriptor_bytes;
        const auto expected = std::min(block_bytes, body - i * block_bytes);
        const auto length = get_le(wire, offset, 2);
        const auto size = get_le(wire, offset + 2, 2);
        const auto kind_byte = wire[offset + 4];
        require(length == expected && size <= expected && kind_byte <= 2);
        require(wire[offset+5] == 0 && wire[offset+6] == 0 && wire[offset+7] == 0);
        const auto kind = static_cast<Kind>(kind_byte);
        require((kind == Kind::raw && size == length) ||
                (kind == Kind::zero && size == 0) ||
                (kind == Kind::period && size > 0 && size < length));
        require(sum <= stored && size <= stored - sum);
        descriptors[i] = {static_cast<std::uint16_t>(length), static_cast<std::uint16_t>(size), kind, {}};
        sum += static_cast<std::size_t>(size);
    }
    require(sum == stored);
    Bytes decoded(logical, 0);
    Mutable dst(decoded);
    std::copy(literal.begin(), literal.end(), dst.begin());
    PrefixScratch scratch{};
    std::size_t consumed = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto d = descriptors[i];
        require(d.stored <= stored - consumed);
        auto block = dst.subspan(prefix_bytes + i * block_bytes, d.logical);
        const auto payload = wire.subspan(data_offset + consumed, d.stored);
        if (d.kind == Kind::raw) {
            std::copy(payload.begin(), payload.end(), block.begin());
        } else if (d.kind == Kind::period) {
            for (std::size_t j = 0; j < block.size(); ++j) block[j] = payload[j % d.stored];
        } else {
            // The once allocated output is already exactly zero.
            require(d.kind == Kind::zero);
        }
        // Verify exact minimality and zero precedence from the decoded bytes,
        // not an assumed encoder path or an alternative fallback.
        require(exact_descriptor(classify(block, scratch), d));
        require(std::equal(payload.begin(), payload.end(), block.begin()));
        consumed += d.stored;
    }
    require(consumed == stored && decoded.back() != 0);
    return decoded;
}
} // namespace flitzfs::detail::framed_prefix_research
