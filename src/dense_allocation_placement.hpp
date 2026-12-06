#pragma once

#include "flitzfs/object_store.hpp"
#include <cstddef>
#include <cstdint>

namespace flitzfs::detail::dense_placement {

// Current dense backing placement. Physical allocation ordinals and byte
// offsets are distinct from the logical runs encoded by the directory.
inline constexpr auto unit=kStoreCommitUnit;
inline constexpr std::uint64_t anchor_units=2,directory_units=2;
inline constexpr std::size_t header_bytes=80,run_bytes=16;
inline constexpr std::uint64_t slots_per_group=(unit-header_bytes)/run_bytes;
inline constexpr auto group_units=directory_units+slots_per_group;

// Complete payload slots available within a byte limit, excluding all
// anchor/directory allocations and partial trailing slots.
constexpr std::uint64_t count_slots(std::uint64_t bytes) noexcept {
  const auto units=bytes/unit;
  const auto remaining=units>anchor_units?units-anchor_units:0;
  const auto tail=remaining%group_units;
  return remaining/group_units*slots_per_group+(tail>directory_units?tail-directory_units:0);
}

// Group boundaries are allocation-unit ordinals, not record byte offsets.
constexpr std::uint64_t group_start(std::uint64_t group) noexcept {
  return anchor_units+group*group_units;
}
constexpr std::uint64_t payload_start(std::uint64_t group) noexcept {
  return group_start(group)+directory_units;
}
constexpr std::uint64_t payload_end(std::uint64_t group) noexcept {
  return group_start(group+1);
}
// Input: a physical ordinal at or after the anchor allocation region.
constexpr std::uint64_t group_at(std::uint64_t physical_unit) noexcept {
  return (physical_unit-anchor_units)/group_units;
}

// Anchor and directory peer record locations, independently of payload
// ordinals. Input slot is the zero-based peer index (0 or 1).
constexpr std::uint64_t anchor_offset(unsigned slot) noexcept {
  return slot*unit;
}
constexpr std::uint64_t directory_offset(std::uint64_t group,unsigned slot) noexcept {
  return (group_start(group)+slot)*unit;
}

// Byte extent needed for count densely placed payload slots; zero is
// the no-payload sentinel, not the extent of the two initial anchors.
constexpr std::uint64_t slot_end(std::uint64_t count) noexcept {
  if(!count)return 0;
  const auto last=count-1;
  return (payload_start(last/slots_per_group)+last%slots_per_group+1)*unit;
}

// Does this run fit entirely in a group's existing payload allocation
// region? All three arguments are physical allocation-unit ordinals/counts.
constexpr bool in_payload(std::uint64_t first,std::uint64_t count,std::uint64_t end) noexcept {
  if(first<payload_start(0) || first>=end || count>end-first)return false;
  const auto group=group_at(first);
  return first>=payload_start(group) && count<=payload_end(group)-first;
}

// Byte end adjusted to retain a complete directory pair or neither peer.
// The caller separately enforces its minimum retained extent and budget.
constexpr std::uint64_t preserve_directory_tail(std::uint64_t end) noexcept {
  if(end<anchor_units*unit)return end;
  const auto group=group_at(end/unit);
  if(end>group_start(group)*unit && end<payload_start(group)*unit)
    return payload_start(group)*unit;
  return end;
}

} // namespace flitzfs::detail::dense_placement
