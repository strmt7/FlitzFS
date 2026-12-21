#include "flitzfs/ordinary_inspection.hpp"
#include "ordinary_inspection_internal.hpp"
#include <stdexcept>
#include <utility>
namespace flitzfs {
OrdinaryFileInspection inspect_ordinary_file(ReadOnlyFile file, OrdinaryInspectionLimits limits) {
  // Hard caps are deliberate for this inspection entry point only, not a promise of memory or elapsed time.
  if (!limits.physical_bytes || limits.physical_bytes > (1ULL << 30) ||
      !limits.native_geometry_bytes || limits.native_geometry_bytes > (4ULL << 30) ||
      !limits.logical_decode_bytes || limits.logical_decode_bytes > kMaxExplicitInputBytes ||
      limits.index_bytes > (32ULL << 20) || !limits.source_read_bytes ||
      limits.source_read_bytes > (4ULL << 30) || !limits.source_read_calls ||
      limits.source_read_calls > (1ULL << 20))
    throw std::invalid_argument("invalid ordinary-file inspection limits");
  file.verify_shared_pin();
  if (file.size() > limits.physical_bytes) throw std::length_error("ordinary file exceeds physical admission");
  file.limit_reads(limits.source_read_bytes, limits.source_read_calls);
  const auto container = detail::probe_container_envelope(file, limits.logical_decode_bytes, limits.index_bytes);
  const auto linear = detail::probe_native_linear_selectors(file, limits.native_geometry_bytes);
  const auto dense = detail::probe_native_dense_anchors(file, limits.native_geometry_bytes);
  file.verify_shared_pin();
  const unsigned candidates = unsigned(container.plausible) + unsigned(linear.plausible) + unsigned(dense.plausible);
  if (!candidates) throw FormatSelectionError(FormatSelectionFailure::unrecognized, "unrecognized or damaged ordinary file");
  if (candidates != 1) throw FormatSelectionError(FormatSelectionFailure::ambiguous, "conflicting ordinary-file format evidence");
  if (!container.verified && !linear.verified && !dense.verified)
    throw FormatSelectionError(FormatSelectionFailure::damaged, "credible format metadata has no valid envelope or peer");
  if (container.verified)
    return Reader::verify_pinned(std::move(file), limits.logical_decode_bytes, limits.index_bytes);
  auto native = detail::ClassifiedNativeInspection::open(std::move(file), dense.verified);
  if (native.packed_allocation_health.has_value() != dense.verified)
    throw FormatSelectionError(FormatSelectionFailure::inconsistent, "native selection disagrees with classified physical backing");
  return OrdinaryFileInspection{std::move(native)};
}
}
