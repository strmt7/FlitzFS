#pragma once

#include "flitzfs/object_store.hpp"
#include <cstdint>

namespace flitzfs::detail {

// Root-peer placement is independent of the outer volume selector and
// allocator. The caller has already qualified the image isolation unit.
struct PagedRootGeometry {
  std::uint64_t slot_bytes;

  // @param[in] peer Zero-based root peer index (0 or 1).
  // @return Byte offset relative to the start of the paged image.
  constexpr std::uint64_t peer_offset(unsigned peer) const noexcept {
    return peer*slot_bytes;
  }

  // @return Exclusive end of the complete two-peer root region.
  constexpr std::uint64_t extent() const noexcept {return 2*slot_bytes;}
};

inline constexpr PagedRootGeometry kFixedPagedRoots{kStoreCommitUnit};

// @param[in] isolation_unit Previously qualified paged-image write unit.
// @param[in] compact Whether the persisted image uses compact root slots.
// @return Exact root placement, not a new layout policy decision.
constexpr PagedRootGeometry paged_root_geometry(std::uint32_t isolation_unit,bool compact) noexcept {
  return compact?PagedRootGeometry{isolation_unit}:kFixedPagedRoots;
}

} // namespace flitzfs::detail
