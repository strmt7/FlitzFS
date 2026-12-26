#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
//
// B2 private synthetic healthy local-bridge trace. No provider API, payload,
// names, pointer or native handle in this codec. The caller must separately
// prove exact worker life, exclusive ownership, provider/bridge retirement,
// actual capture completeness and known terminal event. Integrity is unkeyed.
#include "h10_transfer_stage_a.hpp"
#include "fixed_file_carrier.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <span>

namespace flitzfs::detail::h10_b2 {
namespace a=h10_a;
namespace w=worker_transport;
constexpr std::size_t trace_section_bytes=512*1024,
    trace_header_bytes=256, trace_row_bytes=48, audit_row_bytes=48,
    trace_limit=8192, audit_limit=256,
    trace_at=trace_header_bytes, audit_at=trace_at+trace_limit*trace_row_bytes,
    unused_at=audit_at+audit_limit*audit_row_bytes, trace_digest_at=trace_section_bytes-32;
static_assert(unused_at==405760&&trace_digest_at-unused_at==118496);
constexpr std::uint64_t image_data=64ULL*1024*1024, logical_extent=image_data+512;
enum Phase : std::uint64_t {
  bridge_ready=1ULL<<0,letter_exact=1ULL<<1,parent_guest_exact=1ULL<<2,
  parent_write=1ULL<<3,parent_flush=1ULL<<4,parent_guest_closed=1ULL<<5,
  child_guid_guest_exact=1ULL<<6,letter_removed=1ULL<<7,native_retired=1ULL<<8,
  provider_retired=1ULL<<9,healthy_carrier_closed=1ULL<<10,bridge_parent_closed=1ULL<<11
};
constexpr std::uint64_t phase_mask=bridge_ready|letter_exact|parent_guest_exact|parent_write|
    parent_flush|parent_guest_closed|child_guid_guest_exact|letter_removed|native_retired|
    provider_retired|healthy_carrier_closed|bridge_parent_closed;
static_assert(phase_mask==0x0fff); // exact caller facts, not self-authenticating
constexpr std::uint32_t eof_status=0xc0000011U;
constexpr std::uint32_t granted_reason=14, retiring_reason=16, system_requestor=5;
using Nonce=std::array<std::byte,16>;
struct Operation {
  char op='?';
  std::uint32_t flags=0,status=0,requested=0,transferred=0;
  std::uint64_t offset=0,sequence=0,generation=0;
};
struct Audit {
  std::array<std::uint32_t,10> value{};
  bool mapped_valid=false;
};
struct TraceMeta {
  Nonce attempt{};
  std::uint64_t initial_sequence=0,initial_generation=0,final_sequence=0,final_generation=0;
  std::uint64_t extent=logical_extent;
  std::uint64_t reads=0,writes=0,written=0,named=0,committed=0,failed=0,cleanup=0,close=0;
  std::uint64_t lower_success=0,lower_refused=0,named_before=0,named_after=0,lower_before=0,lower_after=0;
  std::uint32_t active=0,cleaned=0,ready_rows=0,stop_rows=0;
  std::uint64_t phases=0;
  Digest authority{};
};
struct TraceExpected {
  Nonce attempt{};
  std::uint64_t initial_sequence=0,initial_generation=0,final_sequence=0,final_generation=0;
  Digest authority{};
};
struct Interval {std::uint64_t begin=0,end=0;};
struct TraceVerified {
  TraceMeta meta{};
  Digest digest{};
  std::uint32_t operations=0,audits=0,nonempty_writes=0,intervals=0;
};
inline void put(std::span<std::byte> bytes,std::size_t at,unsigned width,std::uint64_t value)noexcept {
  for(unsigned i=0;i<width;++i)bytes[at+i]=static_cast<std::byte>((value>>(8U*i))&255U);
}
inline std::uint64_t get(std::span<const std::byte> bytes,std::size_t at,unsigned width)noexcept {
  std::uint64_t result=0;
  for(unsigned i=0;i<width;++i)result|=std::uint64_t(std::to_integer<unsigned>(bytes[at+i]))<<(8U*i);
  return result;
}
template<std::size_t N> inline std::array<std::byte,N>
take(std::span<const std::byte> bytes,std::size_t at)noexcept {
  std::array<std::byte,N> out{};
  std::copy_n(bytes.begin()+static_cast<std::ptrdiff_t>(at),N,out.begin());
  return out;
}
inline bool zero(std::span<const std::byte> bytes)noexcept {
  return std::ranges::all_of(bytes,[](std::byte v){return v==std::byte{};});
}
inline bool sum(std::uint64_t& dst,std::uint64_t v)noexcept {
  if(v>(std::numeric_limits<std::uint64_t>::max)()-dst)return false;
  dst+=v;return true;
}
// Exact SHA-256, not the Stage A BLAKE3 record-domain helper. The already
// native-qualified one-owner CNG wrapper accepts at most 64 KiB mutable
// input per call. Copy the immutable prefix into bounded scratch. Its
// one-shot finish publishes only after known own hash destruction.
inline Digest trace_sha256(std::span<const std::byte> prefix)noexcept {
  if(prefix.size()!=trace_digest_at)return {};
  constexpr char domain[]="FLTZ-H10-STAGE-B2-TRACE-SHA256-v1"; // includes one terminating NUL
  std::array<unsigned char,65536> scratch{};
  w::Sha256 sha;
  if(!sha.start())return {};
  std::memcpy(scratch.data(),domain,sizeof(domain));
  if(!sha.add(std::span<unsigned char>(scratch).first(sizeof(domain))))return {};
  while(!prefix.empty()){
    const auto count=(std::min)(prefix.size(),scratch.size());
    std::memcpy(scratch.data(),prefix.data(),count);
    if(!sha.add(std::span<unsigned char>(scratch).first(count)))return {};
    prefix=prefix.subspan(count);
  }
  Digest result{};
  if(!sha.finish(result)||!w::nonzero(result))return {};
  return result;
}
inline constexpr std::array<std::byte,8> magic{std::byte{'F'},std::byte{'L'},std::byte{'T'},
    std::byte{'Z'},std::byte{'B'},std::byte{'2'},std::byte{'T'},std::byte{'1'}};
inline bool expected_valid(const TraceExpected& e)noexcept {
  return w::nonzero(e.attempt)&&w::nonzero(e.authority)&&e.initial_sequence&&e.initial_generation>1&&
      e.final_sequence>e.initial_sequence&&e.final_generation>e.initial_generation;
}
inline void put_meta(std::span<std::byte> p,const TraceMeta& h,std::uint32_t nr,std::uint32_t na)noexcept {
  std::ranges::copy(magic,p.begin());put(p,8,4,1);put(p,12,4,trace_row_bytes);put(p,16,4,audit_row_bytes);
  put(p,20,4,nr);put(p,24,4,na);std::ranges::copy(h.attempt,p.begin()+32);
  put(p,48,8,h.initial_sequence);put(p,56,8,h.initial_generation);
  put(p,64,8,h.final_sequence);put(p,72,8,h.final_generation);put(p,80,8,h.extent);
  const std::array counters{h.reads,h.writes,h.written,h.named,h.committed,h.failed,h.cleanup,h.close,
                            h.lower_success,h.lower_refused,h.named_before,h.named_after,h.lower_before,h.lower_after};
  for(std::size_t i=0;i<counters.size();++i)put(p,88+8*i,8,counters[i]);
  put(p,200,4,h.active);put(p,204,4,h.cleaned);put(p,208,8,h.phases);
  std::ranges::copy(h.authority,p.begin()+216);
  put(p,248,4,h.ready_rows);put(p,252,4,h.stop_rows);
}
inline TraceMeta get_meta(std::span<const std::byte> p)noexcept {
  TraceMeta h{};
  h.attempt=take<16>(p,32);h.initial_sequence=get(p,48,8);h.initial_generation=get(p,56,8);
  h.final_sequence=get(p,64,8);h.final_generation=get(p,72,8);h.extent=get(p,80,8);
  h.reads=get(p,88,8);h.writes=get(p,96,8);h.written=get(p,104,8);h.named=get(p,112,8);
  h.committed=get(p,120,8);h.failed=get(p,128,8);h.cleanup=get(p,136,8);h.close=get(p,144,8);
  h.lower_success=get(p,152,8);h.lower_refused=get(p,160,8);h.named_before=get(p,168,8);
  h.named_after=get(p,176,8);h.lower_before=get(p,184,8);h.lower_after=get(p,192,8);
  h.active=static_cast<std::uint32_t>(get(p,200,4));h.cleaned=static_cast<std::uint32_t>(get(p,204,4));
  h.phases=get(p,208,8);h.authority=take<32>(p,216);
  h.ready_rows=static_cast<std::uint32_t>(get(p,248,4));
  h.stop_rows=static_cast<std::uint32_t>(get(p,252,4));return h;
}
inline void put_row(std::span<std::byte> p,const Operation& r)noexcept {
  p[0]=static_cast<std::byte>(static_cast<unsigned char>(r.op));
  put(p,4,4,r.flags);put(p,8,4,r.status);put(p,12,4,r.requested);put(p,16,4,r.transferred);
  put(p,24,8,r.offset);put(p,32,8,r.sequence);put(p,40,8,r.generation);
}
inline Operation get_row(std::span<const std::byte> p)noexcept {
  return {static_cast<char>(std::to_integer<unsigned char>(p[0])),
    static_cast<std::uint32_t>(get(p,4,4)),static_cast<std::uint32_t>(get(p,8,4)),
    static_cast<std::uint32_t>(get(p,12,4)),static_cast<std::uint32_t>(get(p,16,4)),
    get(p,24,8),get(p,32,8),get(p,40,8)};
}
inline void put_audit(std::span<std::byte> p,const Audit& r)noexcept {
  for(std::size_t i=0;i<r.value.size();++i)put(p,4*i,4,r.value[i]);
  p[40]=static_cast<std::byte>(r.mapped_valid?1U:0U);
}
namespace trace_detail {
struct TraceBody {
  TraceMeta meta{};
  std::uint32_t operations=0,audits=0,nonempty_writes=0,intervals=0;
};
// The current healthy local bridge only admits FILE_OPEN, the exact
// ordinary role option mask and owner/system requestors. This duplicated
// observation grammar does not grant access or replace the actual adapter.
inline bool admitted_grant(std::uint32_t kind,std::uint32_t access,std::uint32_t mapped,
    std::uint32_t options,std::uint32_t share,std::uint32_t disposition,std::uint32_t flags,
    std::uint32_t requestor,bool mapped_valid)noexcept {
  constexpr std::uint32_t ordinary_options=0x0000cfffU,no_recall=0x00400000U,
      disallow_exclusive=0x00020000U;
  const auto allowed_options=ordinary_options|(kind==2?no_recall|disallow_exclusive:0U);
  if(!kind||kind>2||!mapped_valid||requestor<4||requestor>system_requestor||
      disposition!=1||(share&~7U)||(options&~allowed_options)||
      ((options&disallow_exclusive)&&!(share&FILE_SHARE_READ))||
      (flags&(32U|64U))||
      (kind==1&&(options&0x40U))||
      (kind==2&&((options&1U)||(flags&16U))))return false;
  auto exact=access;
  if(access&GENERIC_READ)exact|=FILE_GENERIC_READ;
  if(access&GENERIC_WRITE)exact|=FILE_GENERIC_WRITE;
  if(access&GENERIC_EXECUTE)exact|=FILE_GENERIC_EXECUTE;
  if(access&GENERIC_ALL)exact|=FILE_ALL_ACCESS;
  exact&=~std::uint32_t(GENERIC_READ|GENERIC_WRITE|GENERIC_EXECUTE|GENERIC_ALL);
  constexpr std::uint32_t permitted=READ_CONTROL|SYNCHRONIZE|FILE_READ_DATA|FILE_WRITE_DATA|
      FILE_APPEND_DATA|FILE_READ_EA|FILE_WRITE_EA|FILE_READ_ATTRIBUTES|FILE_WRITE_ATTRIBUTES;
  constexpr std::uint32_t writing=FILE_WRITE_DATA|FILE_APPEND_DATA|FILE_WRITE_EA|FILE_WRITE_ATTRIBUTES;
  const auto allowed=permitted|(kind==1?std::uint32_t(FILE_TRAVERSE):0U);
  return mapped==exact&&!(mapped&~allowed)&&!(kind==1&&(mapped&writing))&&
      (!(mapped&FILE_APPEND_DATA)||(mapped&FILE_WRITE_DATA));
}
// Internal semantic body validation is used before encoding the final
// digest and by public decode only after its complete digest validation.
// Never returns a TraceVerified receipt without that digest.
inline std::optional<TraceBody> body(std::span<const std::byte> p,const TraceExpected& e,
    std::span<Interval> intervals)noexcept {
  if(p.size()!=trace_section_bytes||intervals.size()<trace_limit||!expected_valid(e)||
      take<8>(p,0)!=magic||get(p,8,4)!=1||get(p,12,4)!=trace_row_bytes||
      get(p,16,4)!=audit_row_bytes||!zero(p.subspan(28,4)))return {};
  const auto nr=static_cast<std::size_t>(get(p,20,4)),na=static_cast<std::size_t>(get(p,24,4));
  if(!nr||nr>trace_limit||!na||na>audit_limit||
      !zero(p.subspan(trace_at+nr*trace_row_bytes,(trace_limit-nr)*trace_row_bytes))||
      !zero(p.subspan(audit_at+na*audit_row_bytes,(audit_limit-na)*audit_row_bytes))||
      !zero(p.subspan(unused_at,trace_digest_at-unused_at)))return {};
  const auto h=get_meta(p);
  if(h.attempt!=e.attempt||h.authority!=e.authority||h.initial_sequence!=e.initial_sequence||
      h.initial_generation!=e.initial_generation||h.final_sequence!=e.final_sequence||
      h.final_generation!=e.final_generation||h.extent!=logical_extent||h.phases!=phase_mask||
      h.active||h.cleaned||h.failed||h.lower_refused||!h.writes||!h.named||
      h.ready_rows>=h.stop_rows||h.stop_rows>nr||
      h.named!=h.committed||h.cleanup!=h.close||!h.close||
      h.named_before>=h.named_after||h.named_after>h.committed||
      h.lower_before>=h.lower_after||h.lower_after>h.lower_success)return {};
  std::uint64_t reads=0,writes=0,written=0,flushes=0,grants=0;
  std::uint64_t pre_ready_flushes=0,pre_stop_flushes=0,interval_writes=0;
  std::uint64_t seq=h.initial_sequence,gen=h.initial_generation;
  std::uint32_t nonempty=0;std::size_t used=0;
  for(std::size_t i=0;i<nr;++i){
    const auto row=p.subspan(trace_at+i*trace_row_bytes,trace_row_bytes);const auto r=get_row(row);
    if(!zero(row.subspan(1,3))||!zero(row.subspan(20,4))||(r.flags&~63U)||(r.flags&32U)||
        r.offset>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))return {};
    if(r.op=='R'){
      if(r.sequence||r.generation)return {};
      if(r.offset>=logical_extent){
        if(r.transferred||r.status!=(r.requested?eof_status:0U))return {};
      }else{
        const auto count=(std::min)(std::uint64_t(r.requested),logical_extent-r.offset);
        if(r.status||count>FixedFileCarrier::maximum_read_bytes||r.transferred!=count||!sum(reads,1))return {};
      }
    }else if(r.op=='W'){
      if(r.status||(r.flags&8U)||r.offset>image_data||r.requested>image_data-r.offset||
          r.requested>FixedFileCarrier::maximum_write_bytes||r.transferred!=r.requested||
          !sum(writes,1)||!sum(written,r.requested))return {};
      if(r.requested){
        const auto end=r.offset+r.requested; // checked subtraction above
        if((end-1)/kNativeExtentBytes-r.offset/kNativeExtentBytes+1>kNativeMaxDirtyExtents||
            !sum(seq,1)||!sum(gen,2)||used>=trace_limit)return {};
        intervals[used++]={r.offset,end};++nonempty;
        if(i>=h.ready_rows&&i<h.stop_rows&&!sum(interval_writes,1))return {};
      }
      if(r.sequence!=seq||r.generation!=gen)return {};
    }else if(r.op=='F'){
      if(r.status||r.offset||r.requested||r.transferred||r.sequence!=seq||r.generation!=gen||
          !sum(flushes,1)||
          (i<h.ready_rows&&!sum(pre_ready_flushes,1))||
          (i<h.stop_rows&&!sum(pre_stop_flushes,1)))return {};
    }else return {};
  }
  if(!nonempty||!interval_writes||seq!=h.final_sequence||gen!=h.final_generation||
      reads!=h.reads||writes!=h.writes||written!=h.written||flushes!=h.committed||
      pre_ready_flushes!=h.named_before||pre_stop_flushes!=h.named_after)return {};
  for(std::size_t i=0;i<na;++i){
    const auto row=p.subspan(audit_at+i*audit_row_bytes,audit_row_bytes);
    const auto u32=[&](std::size_t at){return static_cast<std::uint32_t>(get(row,at,4));};
    const auto kind=u32(0),access=u32(4),mapped=u32(8),options=u32(12),share=u32(16),
               disposition=u32(20),flags=u32(24),requestor=u32(28),reason=u32(32),status=u32(36);
    const auto valid=get(row,40,1);
    if(kind>2||requestor>system_requestor||reason>retiring_reason||valid>1||(flags&~127U)||
        (!valid&&mapped)||!zero(row.subspan(41,7))||
        ((status==0)!=(reason==granted_reason)))return {};
    if(!status){
      if(!admitted_grant(kind,access,mapped,options,share,disposition,flags,requestor,valid!=0)||
          !sum(grants,1))return {};
    }
  }
  if(grants!=h.close)return {};
  std::sort(intervals.begin(),intervals.begin()+static_cast<std::ptrdiff_t>(used),
      [](const Interval& l,const Interval& r){return l.begin<r.begin||(l.begin==r.begin&&l.end<r.end);});
  std::size_t merged=0;
  for(std::size_t i=0;i<used;++i){
    const auto current=intervals[i];
    if(merged&&current.begin<=intervals[merged-1].end)
      intervals[merged-1].end=(std::max)(intervals[merged-1].end,current.end);
    else intervals[merged++]=current;
  }
  return TraceBody{h,static_cast<std::uint32_t>(nr),static_cast<std::uint32_t>(na),
                   nonempty,static_cast<std::uint32_t>(merged)};
}
} // namespace trace_detail
inline std::optional<TraceVerified> decode_trace(std::span<const std::byte> bytes,
    const TraceExpected& e,std::span<Interval> scratch)noexcept {
  if(bytes.size()!=trace_section_bytes)return {};
  const auto digest=trace_sha256(bytes.first(trace_digest_at));
  if(!w::nonzero(digest)||digest!=take<32>(bytes,trace_digest_at))return {};
  const auto exact=trace_detail::body(bytes,e,scratch);
  if(!exact)return {};
  return TraceVerified{exact->meta,digest,exact->operations,exact->audits,
                       exact->nonempty_writes,exact->intervals};
}
// One authored zeroed page per attempt. On a refusal, partial bytes are
// sticky HOLD and the role MUST NOT encode/retry into this section again.
inline std::optional<TraceVerified> encode_trace(std::span<std::byte> page,const TraceMeta& h,
    std::span<const Operation> rows,std::span<const Audit> audit,const TraceExpected& expected,
    std::span<Interval> scratch)noexcept {
  if(page.size()!=trace_section_bytes||!zero(page)||rows.empty()||rows.size()>trace_limit||
      audit.empty()||audit.size()>audit_limit)return {};
  put_meta(page,h,static_cast<std::uint32_t>(rows.size()),static_cast<std::uint32_t>(audit.size()));
  for(std::size_t i=0;i<rows.size();++i)
    put_row(page.subspan(trace_at+i*trace_row_bytes,trace_row_bytes),rows[i]);
  for(std::size_t i=0;i<audit.size();++i)
    put_audit(page.subspan(audit_at+i*audit_row_bytes,audit_row_bytes),audit[i]);
  if(!trace_detail::body(page,expected,scratch))return {};
  const auto digest=trace_sha256(page.first(trace_digest_at));
  if(!w::nonzero(digest))return {};
  std::ranges::copy(digest,page.begin()+static_cast<std::ptrdiff_t>(trace_digest_at));
  return decode_trace(page,expected,scratch);
}

// Complete streaming comparison of the independent original retained seed
// and cold decoded candidate. The validated successful-W union authorizes
// only positions for possible differences, not content of intermediate W
// operations. The exact immutable footer lies outside every interval.
class UnionComparison final {
 public:
  explicit UnionComparison(std::span<const Interval> intervals)noexcept:intervals_(intervals){
    if(intervals.empty()||intervals.size()>trace_limit)return;
    std::uint64_t last=0;
    for(std::size_t i=0;i<intervals.size();++i){
      const auto r=intervals[i];
      if(r.begin>=r.end||r.end>image_data||(i&&r.begin<=last))return;
      last=r.end;
    }
    admitted_=true;
  }
  UnionComparison(const UnionComparison&)=delete;
  UnionComparison& operator=(const UnionComparison&)=delete;
  bool piece(std::span<const std::byte> source,std::span<const std::byte> cold)noexcept {
    if(!admitted_||terminal_)return false;
    if(source.empty()||source.size()!=cold.size()||source.size()>FixedFileCarrier::seed_piece_bytes||
        cursor_>logical_extent||source.size()>logical_extent-cursor_){
      admitted_=false;return false;
    }
    for(std::size_t i=0;i<source.size();++i){
      const auto at=cursor_+i;
      while(next_<intervals_.size()&&intervals_[next_].end<=at)++next_;
      if(source[i]==cold[i])continue;
      if(next_==intervals_.size()||intervals_[next_].begin>at||!sum(changed_,1)){
        admitted_=false;return false;
      }
    }
    cursor_+=source.size();return true;
  }
  bool finish()noexcept {
    if(terminal_)return false;
    terminal_=true;
    return admitted_&&cursor_==logical_extent&&changed_>0;
  }
  std::uint64_t changed()const noexcept{return changed_;}
 private:
  // Caller keeps the verified scratch union immutable and alive through
  // this one serialized comparison. No hidden raw history allocation.
  const std::span<const Interval> intervals_;
  std::size_t next_=0;
  std::uint64_t cursor_=0,changed_=0;
  bool admitted_=false,terminal_=false;
};
} // namespace flitzfs::detail::h10_b2
