#pragma once
// Original independent clean-generation core boundary. No legacy FlitzFS,
// provider, operating-system I/O or package/runtime authority.
#include "clean_generation.hpp"
#include <cstddef>
#include <cstdint>

namespace flitzfs::clean_product {
namespace cg = flitzfs::clean_generation;

// These are caller-supplied expected integrity facts, not authenticated title,
// freshness, file ownership, persistence, installation or writer authority.
struct ExpectedAnchor {
    std::uint64_t generation;
    cg::Digest manifest;
    cg::Digest previous;
};

// No candidate result installs or advances an expected anchor.
[[nodiscard]] cg::Generation build_candidate(cg::View logical,
                                              std::uint64_t generation,
                                              const cg::Digest& previous);

// No implicit expected-anchor overload; Reader owns verified private copies.
[[nodiscard]] cg::Reader open_candidate(cg::View manifest, cg::View payload,
                                        const ExpectedAnchor& expected);

[[nodiscard]] cg::Bytes read_range(const cg::Reader& reader,
                                    std::size_t offset, std::size_t extent);
[[nodiscard]] cg::Digest read_range_digest(const cg::Reader& reader,
                                          std::size_t offset, std::size_t extent);
} // namespace flitzfs::clean_product
