#pragma once

namespace flitzfs::detail {
// Header and linked-runtime versions must agree. Numeric qualification is
// independent of supplier identity, which belongs to the build evidence.
inline constexpr bool native_lz4_versions_supported(int headers,int runtime) noexcept {
  return headers>=11200 && headers==runtime;
}
} // namespace flitzfs::detail
