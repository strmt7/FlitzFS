#pragma once
#include "flitzfs/container.hpp"
#include "flitzfs/native_volume_file.hpp"
#include <cstdint>
#include <stdexcept>
#include <variant>

namespace flitzfs {
// Admission for a first, bounded ordinary-file inspection. Not a limit on the general filesystem.
// Native geometry includes the virtual geometry of a packed backing; it differs from physical bytes.
struct OrdinaryInspectionLimits {
  std::uint64_t physical_bytes = 64ULL << 20;
  std::uint64_t native_geometry_bytes = 256ULL << 20;
  std::uint64_t logical_decode_bytes = 256ULL << 20;
  std::uint64_t index_bytes = 8ULL << 20;
  std::uint64_t source_read_bytes = 512ULL << 20;
  std::uint64_t source_read_calls = 65536;
};
enum class FormatSelectionFailure { unrecognized, damaged, ambiguous, inconsistent };
class FormatSelectionError final : public std::runtime_error {
 public:
  FormatSelectionError(FormatSelectionFailure reason, const char* message) : std::runtime_error(message), why(reason) {}
  const FormatSelectionFailure why;
};
// Container means full chunk verification; native means its selected recovery view, not a bulk file audit.
// Source read admission remains attached to a returned native recovery view. No new path lookup.
using OrdinaryFileInspection = std::variant<ContainerInfo, NativeVolumeFileInspection>;
OrdinaryFileInspection inspect_ordinary_file(ReadOnlyFile pinned, OrdinaryInspectionLimits limits = {});
}  // namespace flitzfs
