#pragma once
// Original bounded logical SHA-256 stream. Shared by cold reader qualification;
// derived from the exact clean native vault R1a logical stream. No native IO
// or full logical plaintext retention. The native R1a remains unchanged.
#include "clean_generation.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace flitzfs::clean_generation {
class LogicalDigest final {
public:
    explicit LogicalDigest(std::size_t extent) : extent_(extent) {
        need(extent_ <= max_logical, "CG_STREAM_EXTENT");
    }
    LogicalDigest(const LogicalDigest&) = delete;
    LogicalDigest& operator=(const LogicalDigest&) = delete;
    void append(View fragment) {
        need(!blocked_ && !finished_, "CG_STREAM_STATE");
        blocked_ = true;
        need(consumed_ < extent_ && fragment.size() == std::min(chunk_bytes, extent_ - consumed_),
             "CG_STREAM_FRAGMENT");
        const auto full = fragment.size() / 64;
        for (std::size_t i = 0; i < full; ++i) detail::absorb(state_, fragment.subspan(i * 64, 64));
        const auto remainder = fragment.subspan(full * 64);
        consumed_ += fragment.size();
        need(remainder.empty() || consumed_ == extent_, "CG_STREAM_TAIL");
        tail_size_ = remainder.size();
        std::copy(remainder.begin(), remainder.end(), tail_.begin());
        blocked_ = false;
    }
    [[nodiscard]] Digest finish() {
        need(!blocked_ && !finished_, "CG_STREAM_STATE");
        blocked_ = true;
        const std::size_t tail = extent_ % 64;
        need(consumed_ == extent_ && tail_size_ == tail, "CG_STREAM_TOTAL");
        std::array<Byte, 128> final{};
        std::copy_n(tail_.begin(), tail, final.begin());
        final[tail] = 0x80U;
        const std::size_t used = tail < 56 ? 64 : 128;
        const auto bits = static_cast<std::uint64_t>(extent_) * 8U;
        for (std::size_t i = 0; i < 8; ++i)
            final[used - 1 - i] = static_cast<Byte>((bits >> (i * 8U)) & 255U);
        for (std::size_t i = 0; i < used; i += 64) detail::absorb(state_, View(final).subspan(i, 64));
        Digest result{};
        for (std::size_t i = 0; i < state_.size(); ++i)
            for (std::size_t j = 0; j < 4; ++j)
                result[i * 4 + j] = static_cast<Byte>((state_[i] >> (24U - 8U * j)) & 255U);
        finished_ = true;
        return result;
    }
private:
    std::array<std::uint32_t, 8> state_{{0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
                                         0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U}};
    std::array<Byte, 64> tail_{};
    std::size_t extent_{}, consumed_{}, tail_size_{};
    bool blocked_{}, finished_{};
};

// Reader already owns and verifies its private compressed input. Repeat the
// complete logical digest via exact per-call <=64 KiB reads; never expose or
// retain one complete raw buffer.
inline void verify_logical_digest(const Reader& reader, std::size_t extent, const Digest& expected) {
    need(extent <= max_logical && reader.size() == extent, "CG_STREAM_EXTENT");
    LogicalDigest stream(extent);
    std::size_t offset = 0;
    while (offset < extent) {
        const auto count = std::min(chunk_bytes, extent - offset);
        const auto fragment = reader.read(offset, count);
        need(fragment.size() == count, "CG_STREAM_FRAGMENT");
        stream.append(View(fragment));
        offset += count;
    }
    need(stream.finish() == expected, "CG_STREAM_DIGEST");
}
} // namespace flitzfs::clean_generation
