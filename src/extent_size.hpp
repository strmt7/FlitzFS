#pragma once
#include <array>
#include <cstddef>
#include <cstring>
#include <span>

namespace flitzfs::detail {
// Return the stored prefix length while retaining every interior zero byte.
inline std::size_t trimmed_extent_size(std::span<const std::byte> bytes) noexcept {
  auto length=bytes.size();
  if(length && bytes.back()!=std::byte{})return length;
  constexpr std::array<std::byte,32> zero{};
  while(length>=zero.size() &&
      std::memcmp(bytes.data()+length-zero.size(),zero.data(),zero.size())==0)
    length-=zero.size();
  while(length && bytes[length-1]==std::byte{})--length;
  return length;
}
}
