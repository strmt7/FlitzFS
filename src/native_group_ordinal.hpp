#pragma once

#include "flitzfs/native_filesystem.hpp"
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

namespace flitzfs::detail {
// Each of six fixed aligned 16-bit lanes supplies four bands
// of 32 circular-difference signs. An exact match is a nomination, not proof.
using NativeOrdinalLaneKeys=std::array<std::uint32_t,24>;
inline std::uint16_t native_ordinal_lane_word(std::span<const std::byte> bytes,std::size_t at) noexcept {
  return static_cast<std::uint16_t>(std::to_integer<unsigned>(bytes[at])|
      (std::to_integer<unsigned>(bytes[at+1])<<8));
}
/// @param[in] bytes Complete extent bytes; any other length yields no keys.
/// @return Fixed positional ordinal key array; zero denotes a refused band.
inline NativeOrdinalLaneKeys native_group_ordinal_keys(std::span<const std::byte> bytes) noexcept {
  NativeOrdinalLaneKeys keys{};
  if(bytes.size()!=kNativeExtentBytes)return keys;
  std::size_t next=0;
  for(const unsigned stride:{4U,8U})for(unsigned lane=0;lane<stride;lane+=2)for(unsigned band=0;band<4;++band) {
    std::uint64_t rng=0x9e3779b97f4a7c15ULL^(std::uint64_t(stride)<<32)^band;
    const auto sample=[&] {
      rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;
      return native_ordinal_lane_word(bytes,(rng%(bytes.size()/stride))*stride+lane);
    };
    std::uint32_t bits=0,bins=0,near=0;
    for(unsigned i=0;i<32;++i) {
      const auto a=sample(),b=sample();
      bins|=1U<<(a>>12);bins|=1U<<(b>>12);
      const auto d=static_cast<std::uint16_t>(b-a);
      if(d<32768)bits|=1U<<i;
      if(d<256 || d>=65280 || (d>=32512 && d<33024))++near;
    }
    const auto ones=std::popcount(bits);
    if(ones>=8 && ones<=24 && std::popcount(bins)>=8 && near<=8)keys[next]=bits;
    ++next;
  }
  return keys;
}

inline constexpr std::size_t kNativeOrdinalCompositeCount=36;
/// Visit only pairs of nonzero bands from the same aligned lane.
/// @param[in] keys Current complete-extent nomination keys.
/// @param[in] emit Callable receiving the fixed composite index and 64-bit key.
template<class Emit>void native_group_ordinal_composites(const NativeOrdinalLaneKeys& keys,Emit&& emit) {
  unsigned index=0;
  for(std::size_t lane=0;lane<keys.size();lane+=4) {
    for(unsigned a=0;a<4;++a)for(unsigned b=a+1;b<4;++b,++index)
      if(keys[lane+a] && keys[lane+b])
        emit(index,(std::uint64_t{keys[lane+a]}<<32)|keys[lane+b]);
  }
}
} // namespace flitzfs::detail
