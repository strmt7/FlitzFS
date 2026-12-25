#include "aead_envelope_preflight.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <stdexcept>
#include <vector>

namespace aead = flitz::research::aead;
using Bytes = std::vector<std::byte>;

namespace {
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("envelope preflight control failed");
}

void put(Bytes& bytes, std::size_t offset, std::size_t width, std::uint64_t value) {
    for (std::size_t i = 0; i < width; ++i)
        bytes[offset + i] = static_cast<std::byte>((value >> (8U * i)) & 255U);
}

Bytes fixture(const aead::ExpectedContext& c) {
    require(c.ciphertext <= aead::kMaxRecord);
    Bytes bytes(aead::kHeader + static_cast<std::size_t>(c.ciphertext) + aead::kTag);
    std::copy(aead::kMagic.begin(), aead::kMagic.end(), bytes.begin());
    put(bytes, 8U, 2U, aead::kHeader);
    put(bytes, 10U, 2U, 1U);
    put(bytes, 12U, 1U, 1U);
    put(bytes, 13U, 1U, static_cast<std::uint8_t>(c.product));
    put(bytes, 16U, 8U, c.ciphertext);
    put(bytes, 24U, 8U, c.logical);
    std::copy(c.epoch.begin(), c.epoch.end(), bytes.begin() + 32);
    put(bytes, 48U, 8U, c.object);
    put(bytes, 56U, 8U, c.generation);
    put(bytes, 64U, 8U, c.ordinal);
    for (unsigned i = 0; i < aead::kNonce; ++i)
        bytes[72U + i] = static_cast<std::byte>(i);
    put(bytes, 84U, 4U, c.codec);
    for (std::size_t i = aead::kHeader; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::byte>(i % 251U);
    return bytes;
}
}  // namespace

int main() {
    try {
        aead::ExpectedContext expected{aead::Product::zip, {}, 7U, 13U, 0U, 64U, 19U, 2U};
        expected.epoch[4] = std::byte{1};
        const aead::Limits limits{aead::kMaxRecord, aead::kMaxRecord};
        const auto valid = fixture(expected);
        const auto view = aead::preflight(valid, expected, limits);
        require(view && view->aad.data() == valid.data() && view->aad.size() == aead::kHeader &&
                view->nonce.data() == valid.data() + 72U && view->nonce.size() == aead::kNonce &&
                view->ciphertext.data() == valid.data() + aead::kHeader && view->ciphertext.size() == 19U &&
                view->tag.data() == valid.data() + aead::kHeader + 19U && view->tag.size() == aead::kTag);
        std::size_t positives = 1U, refusals = 0U;
        for (auto product : {aead::Product::fs, aead::Product::ram}) {
            auto c = expected;
            c.product = product;
            require(aead::preflight(fixture(c), c, limits).has_value());
            ++positives;
        }
        auto empty = expected;
        empty.ciphertext = 0U;
        empty.logical = 0U;
        const auto empty_frame = fixture(empty);
        const auto empty_view = aead::preflight(empty_frame, empty, limits);
        require(empty_view && empty_view->ciphertext.empty() && empty_view->tag.size() == aead::kTag);
        ++positives;
        auto maximum = expected;
        maximum.ciphertext = aead::kMaxRecord;
        maximum.logical = aead::kMaxRecord;
        const auto maximum_frame = fixture(maximum);
        require(aead::preflight(maximum_frame, maximum, limits).has_value());
        ++positives;

        // Every truncation must fail, including partial tag and complete header.
        for (std::size_t n = 0; n < valid.size(); ++n) {
            require(!aead::preflight(std::span(valid).first(n), expected, limits));
            ++refusals;
        }
        auto trailing = valid;
        trailing.push_back(std::byte{0});
        require(!aead::preflight(trailing, expected, limits));
        ++refusals;
        // Every fixed header byte outside the nonce is context-bound, a fixed
        // control field, or reserved. Any one-bit mutation must refuse.
        for (std::size_t i = 0; i < aead::kHeader; ++i) {
            if (i >= 72U && i < 84U)
                continue;
            auto altered = valid;
            altered[i] ^= std::byte{1};
            require(!aead::preflight(altered, expected, limits));
            ++refusals;
        }
        // Preflight is NOT authentication: nonce, ciphertext and tag mutations
        // are deliberately not rejected by this structural layer. An AEAD
        // provider must later reject them. Never report these as trusted.
        for (std::size_t i : std::array<std::size_t, 3U>{72U, aead::kHeader, valid.size() - 1U}) {
            auto altered = valid;
            altered[i] ^= std::byte{1};
            require(aead::preflight(altered, expected, limits).has_value());
            ++positives;
        }
        for (auto bad : {aead::Limits{63U, 19U}, aead::Limits{64U, 18U},
                         aead::Limits{aead::kMaxRecord + 1U, aead::kMaxRecord}}) {
            require(!aead::preflight(valid, expected, bad));
            ++refusals;
        }
        auto wrong = expected;
        wrong.epoch.fill(std::byte{0});
        require(!aead::preflight(valid, wrong, limits));
        ++refusals;
        wrong = expected;
        wrong.product = static_cast<aead::Product>(99U);
        require(!aead::preflight(valid, wrong, limits));
        ++refusals;
        wrong = expected;
        wrong.generation = 0U;
        require(!aead::preflight(valid, wrong, limits));
        ++refusals;
        wrong = expected;
        wrong.object = 0U;
        require(!aead::preflight(valid, wrong, limits));
        ++refusals;
        wrong = expected;
        wrong.ciphertext = 0U;
        require(!aead::preflight(valid, wrong, limits));
        ++refusals;
        require(positives == 8U && refusals == valid.size() + 1U + 84U + 3U + 5U);
        std::printf("FLITZ_AEAD_PREFLIGHT controls=%zu refusals=%zu auth=NO encryption=NO shipping=NO\n",
                    positives, refusals);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
