#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
//
// Original private B2 directed trace codec controls. No native provider,
// mount, source backing access or product authority in this test lane.
#include "h10_transfer_stage_b2_trace.hpp"
#include <vector>
#include <stdexcept>
namespace flitzfs::detail::h10_b2 {
inline void trace_need(bool value){if(!value)throw std::runtime_error("B2 trace control");}
inline unsigned trace_controls(){
  std::vector<std::byte> page(trace_section_bytes);
  std::vector<Interval> scratch(trace_limit);
  // Independently calculated SHA-256 of exact domain+NUL (34 bytes) and
  // 524256 zero bytes. This detects a BLAKE3/domain/length substitution.
  constexpr Digest known_zero{{
      std::byte{0xda},std::byte{0xb7},std::byte{0x9b},std::byte{0x80},std::byte{0x9b},std::byte{0xe4},std::byte{0x79},std::byte{0x80},
      std::byte{0x7a},std::byte{0xd3},std::byte{0x20},std::byte{0x33},std::byte{0x59},std::byte{0xa5},std::byte{0xf9},std::byte{0xa0},
      std::byte{0xf2},std::byte{0x8c},std::byte{0xbf},std::byte{0x4e},std::byte{0x6c},std::byte{0xa7},std::byte{0x2e},std::byte{0x75},
      std::byte{0x6b},std::byte{0x84},std::byte{0x2f},std::byte{0xf9},std::byte{0x18},std::byte{0x6a},std::byte{0xf7},std::byte{0x36}
  }};
  trace_need(trace_sha256(std::span<const std::byte>(page).first(trace_digest_at))==known_zero);
  TraceMeta h{};
  h.attempt[0]=std::byte{1};h.authority[0]=std::byte{2};
  h.initial_sequence=10;h.initial_generation=22;h.final_sequence=11;h.final_generation=24;
  h.reads=1;h.writes=2;h.written=8;h.named=h.committed=3;h.cleanup=h.close=2;
  h.lower_success=10;h.named_before=1;h.named_after=2;h.lower_before=3;h.lower_after=7;
  h.ready_rows=2;h.stop_rows=4;h.phases=phase_mask;
  const TraceExpected e{h.attempt,10,22,11,24,h.authority};
  const std::array<Operation,7> rows{{
    {'R',5,0,4096,512,image_data,0,0},
    {'F',0,0,0,0,0,10,22},
    {'W',4,0,8,8,65533,11,24},
    {'F',0,0,0,0,0,11,24},
    {'R',4,eof_status,1,0,logical_extent,0,0},
    {'W',0,0,0,0,image_data,11,24},
    {'F',0,0,0,0,0,11,24}
  }};
  const std::array<Audit,3> audits{{
    {{{2,128,128,96,7,1,0,4,granted_reason,0}},true},
    {{{0,128,0,0,7,1,0,0,0,0xc0000034U}},false},
    {{{1,1048704,1048704,17,3,1,16,5,granted_reason,0}},true}
  }};
  const auto valid=encode_trace(page,h,rows,audits,e,scratch);
  trace_need(valid.has_value()&&valid->operations==7&&valid->audits==3&&
      valid->nonempty_writes==1&&valid->intervals==1&&scratch[0].begin==65533&&scratch[0].end==65541);
  const auto again=decode_trace(page,e,scratch);
  trace_need(again.has_value()&&again->digest==valid->digest&&again->meta.ready_rows==2&&again->meta.stop_rows==4);
  trace_need(!encode_trace(page,h,rows,audits,e,scratch));
  unsigned refused=1;
  auto bad=page;
  const auto refuse=[&](std::size_t offset,unsigned width,std::uint64_t value){
    bad=page;put(bad,offset,width,value);
    const auto digest=trace_sha256(std::span<const std::byte>(bad).first(trace_digest_at));
    trace_need(w::nonzero(digest));std::ranges::copy(digest,bad.begin()+static_cast<std::ptrdiff_t>(trace_digest_at));
    trace_need(!decode_trace(bad,e,scratch));++refused;
  };
  refuse(0,1,0);refuse(8,4,2);refuse(12,4,47);refuse(16,4,49);
  refuse(20,4,trace_limit+1);refuse(24,4,audit_limit+1);refuse(28,1,1);
  refuse(32,1,3);refuse(48,8,9);refuse(64,8,12);refuse(80,8,logical_extent+1);
  refuse(88,8,2);refuse(96,8,1);refuse(104,8,7);refuse(112,8,4);
  refuse(128,8,1);refuse(144,8,3);refuse(152,8,6);refuse(160,8,1);
  refuse(168,8,0);refuse(176,8,1);refuse(184,8,7);
  refuse(200,4,1);refuse(204,4,1);refuse(208,8,phase_mask^parent_flush);
  refuse(216,1,3);refuse(248,4,4);refuse(252,4,8);refuse(248,4,3);
  const auto wr=trace_at+2*trace_row_bytes;
  refuse(trace_at+16,4,4096);refuse(trace_at+32,8,1);
  refuse(wr+1,1,1);refuse(wr+4,4,8);refuse(wr+20,4,1);refuse(wr+24,8,image_data);
  refuse(wr+32,8,10);refuse(wr+40,8,25);
  refuse(trace_at+3*trace_row_bytes+32,8,12);
  refuse(trace_at+4*trace_row_bytes+8,4,0);
  refuse(trace_at+5*trace_row_bytes+32,8,12);
  refuse(trace_at+7*trace_row_bytes,1,1);
  refuse(trace_at+4,4,37);refuse(wr+4,4,36);
  refuse(audit_at+32,4,0);refuse(audit_at+40,1,2);refuse(audit_at+41,1,1);
  refuse(audit_at+12,4,0x1060); // FILE_DELETE_ON_CLOSE
  refuse(audit_at+12,4,0x200060); // FILE_OPEN_REPARSE_POINT
  refuse(audit_at+16,4,8);refuse(audit_at+20,4,2);
  refuse(audit_at+24,4,32);refuse(audit_at+24,4,64);refuse(audit_at+24,4,16);
  refuse(audit_at+24,4,128);refuse(audit_at+12,4,97);
  refuse(audit_at+8,4,129); // mapped does not equal exact access expansion
  refuse(audit_at+2*audit_row_bytes+12,4,0x400011); // file-only no-recall on root
  refuse(audit_at+2*audit_row_bytes+12,4,64); // root non-directory role
  // Two fields jointly wrong: the file-specific disallow-exclusive option
  // requires explicit read-share; each value alone could be legal.
  bad=page;put(bad,audit_at+12,4,0x20060);put(bad,audit_at+16,4,2);
  const auto bad_share=trace_sha256(std::span<const std::byte>(bad).first(trace_digest_at));
  trace_need(w::nonzero(bad_share));std::ranges::copy(bad_share,bad.begin()+static_cast<std::ptrdiff_t>(trace_digest_at));
  trace_need(!decode_trace(bad,e,scratch));++refused;
  refuse(audit_at+audit_row_bytes+8,4,1);
  refuse(audit_at+3*audit_row_bytes,1,1);refuse(unused_at,1,1);
  bad=page;bad[trace_digest_at]^=std::byte{1};trace_need(!decode_trace(bad,e,scratch));++refused;
  trace_need(refused==64);
  // Re-observe the valid canonical union after all corrupt sideband cases.
  const auto final=decode_trace(page,e,scratch);trace_need(final.has_value());
  std::vector<std::byte> original(FixedFileCarrier::seed_piece_bytes),changed(original.size());
  changed[65533]=std::byte{1};changed[65540]=std::byte{2};
  UnionComparison complete(std::span<const Interval>(scratch).first(1));
  trace_need(complete.piece(original,changed));
  std::fill(changed.begin(),changed.end(),std::byte{});
  std::uint64_t remaining=logical_extent-original.size();
  while(remaining){
    const auto n=static_cast<std::size_t>((std::min)(remaining,std::uint64_t(original.size())));
    trace_need(complete.piece(std::span(original).first(n),std::span(changed).first(n)));remaining-=n;
  }
  trace_need(complete.finish()&&complete.changed()==2&&!complete.finish());
  changed[65532]=std::byte{1};
  UnionComparison outside(std::span<const Interval>(scratch).first(1));
  trace_need(!outside.piece(original,changed)&&!outside.finish());
  UnionComparison short_body(std::span<const Interval>(scratch).first(1));
  trace_need(!short_body.finish());
  return refused; // 64 wire/state controls, separate three union observations
}
} // namespace flitzfs::detail::h10_b2
