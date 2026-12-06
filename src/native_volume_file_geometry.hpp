#pragma once

#include "flitzfs/native_volume_file.hpp"
#include "paged_root_geometry.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>

namespace flitzfs::detail {

// Current volume-file logical geometry. A persisted dense allocator version
// can change physical placement without changing these logical offsets.
inline constexpr auto kVolumeFileMaximumBytes=static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
inline constexpr auto kVolumeFileSelectorBytes=kVolumeHeadBytes;
// The current logical selector reservation is two allocation units. A
// future shorter persisted selector must not silently move the advice.
inline constexpr auto kVolumeFileAdviceOffset=2*kStoreCommitUnit;
inline constexpr auto kVolumeFileImageOffset=kVolumeFileAdviceOffset+kOptimizationAreaBytes;
inline constexpr auto kVolumeFileInitialRootBytes=kFixedPagedRoots.extent();
inline constexpr auto kVolumeFileMinimumPairedImageBytes=kVolumeFileInitialRootBytes+2*kStoreCommitUnit;
static_assert(kVolumeFileSelectorBytes<=kVolumeFileAdviceOffset &&
    kVolumeFileImageOffset==kNativeVolumeFileImageOffset && kVolumeFileImageOffset%kStoreCommitUnit==0);

// @param[in] bytes Logical capacity of one indexed image.
// @return Whether it admits the current root region within the file limit.
constexpr bool valid_volume_file_image_capacity(std::uint64_t bytes) noexcept {
  return bytes>=kVolumeFileInitialRootBytes && bytes<=kVolumeFileMaximumBytes-kVolumeFileImageOffset;
}

struct PairedFileGeometry {
  std::uint64_t images_end,catalog_capacity,file_end;
};

// @param[in] bytes Aligned logical capacity of each of the two image ranges.
// @param[in] catalog Whether the persisted placement reserves catalog ranges.
// @return Exact paired logical geometry, or no value for an invalid capacity.
constexpr std::optional<PairedFileGeometry> plan_paired_file_geometry(std::uint64_t bytes,bool catalog) noexcept {
  if(!valid_volume_file_image_capacity(bytes) || bytes%kStoreCommitUnit ||
      bytes>(kVolumeFileMaximumBytes-kVolumeFileImageOffset)/2)return {};
  const auto images_end=kVolumeFileImageOffset+2*bytes;
  // Capability 5's divisor is part of the persisted placement geometry,
  // independent of any tunable advisory write budget.
  constexpr std::uint64_t catalog_capacity_divisor=32;
  const auto available=(std::min)(bytes/catalog_capacity_divisor,(kVolumeFileMaximumBytes-images_end)/2);
  const auto aligned=available-available%kStoreCommitUnit;
  // Two catalog roots and two allocations: a payload unit and metadata
  // pair for each. Do not reserve a catalog that cannot admit both.
  constexpr auto minimum=kFixedPagedRoots.extent()+6*kStoreCommitUnit;
  const auto capacity=catalog && aligned>=minimum?aligned:0;
  return PairedFileGeometry{images_end,capacity,images_end+2*capacity};
}

// @param[in] capacity Logical capacity of each paired image.
// @param[in] epoch Selected volume epoch (odd: first image, even: second).
// @return Absolute logical image-range start, for admitted capacity/epoch.
constexpr std::uint64_t paired_image_start(std::uint64_t capacity,std::uint64_t epoch) noexcept {
  return kVolumeFileImageOffset+(epoch%2==0?capacity:0);
}

} // namespace flitzfs::detail
