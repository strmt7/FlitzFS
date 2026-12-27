// Isolated original static-core API controls. No file or provider access.
#include "clean_file_core.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <utility>

namespace p = flitzfs::clean_product;
namespace cg = p::cg;

namespace {
void require(bool condition) {
    if (!condition) throw std::runtime_error("clean core fixture");
}
template<class F> void reject(F&& operation, std::size_t& refusals) {
    try { operation(); }
    catch (const std::invalid_argument&) { ++refusals; return; }
    throw std::runtime_error("clean core refusal missing");
}
}

int main() {
    try {
        const cg::Digest zero{};
        cg::Bytes body(cg::chunk_bytes + 5U, 0U);
        for (std::size_t i = 0; i < cg::chunk_bytes; ++i)
            body[i] = static_cast<cg::Byte>(i % 7U + 1U);
        body.back() = 9U;
        const auto candidate = p::build_candidate(cg::View(body), 1U, zero);
        const auto independently_expected = cg::build_generation(cg::View(body), 1U, zero);
        // Same-process fixture comparison proves the API boundary, not external
        // authority. The separate file fixture uses a previously pinned anchor.
        require(candidate.manifest == independently_expected.manifest &&
                candidate.payload == independently_expected.payload &&
                candidate.manifest_sha == independently_expected.manifest_sha);
        const p::ExpectedAnchor expected{1U, independently_expected.manifest_sha, zero};
        auto copies = candidate;
        auto reader = p::open_candidate(cg::View(copies.manifest), cg::View(copies.payload), expected);
        std::fill(copies.manifest.begin(), copies.manifest.end(), 0U);
        std::fill(copies.payload.begin(), copies.payload.end(), 0U);
        require(reader.generation() == 1U && reader.records() == 2U && reader.size() == body.size());
        require(p::read_range(reader, 0U, cg::chunk_bytes) ==
                cg::Bytes(body.begin(), body.begin() + static_cast<std::ptrdiff_t>(cg::chunk_bytes)));
        const auto cross = cg::View(body).subspan(cg::chunk_bytes - 3U, 8U);
        require(p::read_range(reader, cg::chunk_bytes - 3U, 8U) == cg::Bytes(cross.begin(), cross.end()));
        require(p::read_range_digest(reader, cg::chunk_bytes - 3U, 8U) == cg::sha256(cross));
        require(p::read_range(reader, body.size(), 0U).empty());
        auto moved = std::move(reader);
        require(p::read_range(moved, cg::chunk_bytes, 5U).back() == 9U);
        std::size_t refusals = 0;
        reject([&]{ (void)p::read_range(reader, 0U, 1U); }, refusals);
        reject([&]{ (void)p::read_range(moved, body.size(), 1U); }, refusals);
        reject([&]{ (void)p::read_range(moved, 0U, cg::chunk_bytes + 1U); }, refusals);
        reject([&]{ (void)p::open_candidate(candidate.manifest, candidate.payload, {1U, zero, zero}); }, refusals);
        auto wrong = expected; wrong.manifest[0] = static_cast<cg::Byte>(wrong.manifest[0] ^ 1U);
        reject([&]{ (void)p::open_candidate(candidate.manifest, candidate.payload, wrong); }, refusals);
        wrong = expected; wrong.generation = 2U;
        reject([&]{ (void)p::open_candidate(candidate.manifest, candidate.payload, wrong); }, refusals);
        wrong = expected; wrong.previous[0] = 1U;
        reject([&]{ (void)p::open_candidate(candidate.manifest, candidate.payload, wrong); }, refusals);
        auto tampered = candidate.payload; tampered.back() = static_cast<cg::Byte>(tampered.back() ^ 1U);
        reject([&]{ (void)p::open_candidate(candidate.manifest, tampered, expected); }, refusals);
        reject([&]{ (void)p::build_candidate(body, 0U, zero); }, refusals);
        require(refusals == 9U);
        std::puts("FLITZFS_CLEAN_CORE_LINK_OK candidates=1 records=2 verified_ranges=5 "
                  "refused=9 legacy_link=NO native=NO authority=UNASSESSED product=NO");
        return 0;
    } catch (...) {
        std::fputs("FLITZFS_CLEAN_CORE_LINK_HOLD\n", stderr);
        return 78;
    }
}
