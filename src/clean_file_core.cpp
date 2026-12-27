// Original noninline static-core boundary. No legacy library linkage.
#include "clean_file_core.hpp"

namespace flitzfs::clean_product {
cg::Generation build_candidate(cg::View logical, std::uint64_t generation,
                               const cg::Digest& previous) {
    return cg::build_generation(logical, generation, previous);
}
cg::Reader open_candidate(cg::View manifest, cg::View payload,
                          const ExpectedAnchor& expected) {
    cg::need(!cg::zero(cg::View(expected.manifest)), "CLEAN_CORE_EXPECTED_ANCHOR");
    return cg::Reader::open(manifest, payload, expected.generation,
                            expected.manifest, expected.previous);
}
cg::Bytes read_range(const cg::Reader& reader, std::size_t offset, std::size_t extent) {
    return reader.read(offset, extent);
}
cg::Digest read_range_digest(const cg::Reader& reader, std::size_t offset, std::size_t extent) {
    const auto verified = read_range(reader, offset, extent);
    return cg::sha256(cg::View(verified));
}
} // namespace flitzfs::clean_product
