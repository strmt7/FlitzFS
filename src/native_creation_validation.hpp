#pragma once

#include "flitzfs/native_filesystem.hpp"
#include <limits>

namespace flitzfs {

enum class NativeDispositionPolicy;
enum class NativeDenseAdvicePolicy;
struct NativeVolumeRootMetadata;

namespace detail {

constexpr bool canonical_native_basic_metadata(const NativeBasicMetadata& value,bool directory) noexcept {
  constexpr auto maximum=static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
  return value.creation_time<=maximum && value.last_access_time<=maximum &&
      value.last_write_time<=maximum && value.change_time<=maximum &&
      !(value.attributes&~kNativeBasicAttributeMask) &&
      bool(value.attributes&0x10U)==directory && (!directory || !(value.attributes&0x100U));
}

// Request-only validation for path-backed indexed creation. No I/O, handle
// or backing allocation may occur here; the actual constructors still verify
// their owned backend, geometry and storage admissions independently.
void admit_named_volume_creation(StoreIdentity volume,StoreIdentity image,StoreCompressionOptions,
    NativeDispositionPolicy,const NativeVolumeRootMetadata*,NativeDenseAdvicePolicy);

} // namespace detail
} // namespace flitzfs
