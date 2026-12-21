#pragma once
#include "flitzfs/native_volume_file.hpp"
#include <cstdint>
namespace flitzfs::detail {
// Qualified envelopes are routing evidence only. Parse and validate the uniquely selected format
// before returning a result. The borrowed reader has one owner and a cumulative inspection budget.
struct FormatEvidence { bool plausible=false, verified=false; };
struct ClassifiedNativeInspection {
  static NativeVolumeFileInspection open(ReadOnlyFile file, bool dense);
};
FormatEvidence probe_container_envelope(const ReadOnlyFile&, std::uint64_t logical_bytes, std::uint64_t index_bytes);
FormatEvidence probe_native_linear_selectors(const ReadOnlyFile&, std::uint64_t native_geometry_bytes);
FormatEvidence probe_native_dense_anchors(const ReadOnlyFile&, std::uint64_t native_geometry_bytes);
}
