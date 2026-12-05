#pragma once

#include "native_fs_fixture.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <string_view>

namespace native_fixture {
// Frozen seed version 1: byte/integer-only synthetic numerical revision
// families. Shared by complete-image and nomination shadow profiles.
inline std::array<Bytes,8> numeric_collective_inputs(std::string_view cohort,bool related) {
  const std::array<std::string_view,4> names{"calibrated","sparse","quantized","mixed"};
  const auto where=std::ranges::find(names,cohort);
  if(where==names.end())throw std::invalid_argument("unknown numerical cohort");
  const auto kind=static_cast<unsigned>(where-names.begin());
  constexpr unsigned count=8,blocks=2;
  std::array<Bytes,count> inputs;
  for(unsigned i=0;i<count;++i)for(unsigned block=0;block<blocks;++block) {
    const auto family=kind==3?i/4:0;
    const auto member=kind==3?i%4:i;
    const auto seed=91261+kind*65537+family*7777+block*571;
    auto base=data(kNativeExtentBytes,seed+(!related?10007*(i+1):0));
    if(kind==2) {
      // Interleaved channels with stable high bytes and changing low words.
      for(std::size_t at=0;at<base.size();at+=4) {
        base[at+2]=static_cast<std::byte>((at/256+block+(!related?i*19:0))&127U);
        base[at+3]=static_cast<std::byte>(0x3eU+(at/4096)%3);
      }
    }
    auto bytes=base;
    if(related && member) {
      if(kind==0 || (kind==3 && family==0))bytes=calibrated_extent(base,member);
      else if(kind==1 || (kind==3 && family==1)) {
        for(std::size_t at=4*member;at<bytes.size();at+=256)
          bytes[at]^=static_cast<std::byte>(1U<<(member%8));
      }else {
        for(std::size_t at=0;at<bytes.size();at+=4)
          add_little_endian(std::span(bytes).subspan(at,2),member*7+(at/4+member)%3);
      }
    }
    // Preserve a full nonzero extent without changing the cohort's relation.
    bytes.back()|=std::byte{0x80};
    inputs[i].insert(inputs[i].end(),bytes.begin(),bytes.end());
  }
  for(unsigned i=0;i<count;++i)for(unsigned j=0;j<i;++j)
    if(inputs[i]==inputs[j])throw std::runtime_error("numeric fixture contains exact duplicate files");
  return inputs;
}
inline std::array<Bytes,8> numeric_heldout_inputs(std::string_view cohort,bool related) {
  constexpr std::array<std::string_view,4> names{"stride8","crossed","degenerate","reordered"};
  const auto where=std::ranges::find(names,cohort);
  if(where==names.end())throw std::invalid_argument("unknown lane holdout");
  const auto kind=static_cast<unsigned>(where-names.begin());
  if(kind>=2 && related)throw std::invalid_argument("degenerate and reordered are negative-only controls");
  std::array<Bytes,8> inputs;
  for(unsigned i=0;i<inputs.size();++i)for(unsigned block=0;block<2;++block) {
    const auto seed=821873+kind*31991+block*113;
    auto bytes=data(kNativeExtentBytes,seed+((!related && kind!=3)?i*10181:0));
    const auto independent=data(kNativeExtentBytes,seed+77431+i*7013);
    for(std::size_t at=0;at<bytes.size();at+=8) {
      const auto row=at/8;
      if(kind==0 && related && i) {
        add_little_endian(std::span(bytes).subspan(at,2),i*11+(row+i)%7);
        add_little_endian(std::span(bytes).subspan(at+4,2),i*19+(5*row+i)%7);
      }else if(kind==1 && related && i) {
        add_little_endian(std::span(bytes).subspan(at,2),i*17+(row+i)%5);
        std::copy_n(independent.begin()+at+2,2,bytes.begin()+at+2);
      }else if(kind==2) {
        const auto value=static_cast<std::uint16_t>(row%64+i*3);
        bytes[at]=static_cast<std::byte>(value);
        bytes[at+1]=static_cast<std::byte>(value>>8);
        bytes[at+4]=bytes[at];bytes[at+5]=bytes[at+1];
      }else if(kind==3) {
        std::rotate(bytes.begin()+at,bytes.begin()+at+2*(i%4),bytes.begin()+at+8);
      }
    }
    if(kind==3)std::rotate(bytes.begin(),bytes.begin()+8*((i+1)*137),bytes.end());
    bytes.back()|=std::byte{0x80};
    inputs[i].insert(inputs[i].end(),bytes.begin(),bytes.end());
  }
  return inputs;
}
} // namespace native_fixture
