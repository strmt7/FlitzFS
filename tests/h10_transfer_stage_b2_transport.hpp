#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
// Private H10 B2 one-attempt synthetic bridge envelope and unnamed IPC.
// SHA256 domains are integrity receipts, not source authentication. No
// provider, process startup, filesystem mutation or mount in wire predicates.
#include "h10_transfer_output_stage_b1.hpp"
#include "h10_transfer_stage_b2_trace.hpp"
#include <objbase.h>
namespace flitzfs::detail::h10_b2 {
namespace b=h10_b1;
namespace fs=std::filesystem;
constexpr std::uint64_t capacity=2ULL*1024*1024*1024;
constexpr PagedStoreLimits limits{capacity};
constexpr DWORD stage_ms=240000;
constexpr std::uint64_t guest_bytes=69633,guest_patch_at=65520;
constexpr std::uint32_t guest_patch_bytes=4096;
constexpr std::wstring_view guest_name=L"flitz-owned-baseline.bin";
constexpr Digest guest_initial_sha{std::byte{0xc2},std::byte{0x7a},std::byte{0x75},std::byte{0xae},std::byte{0x66},std::byte{0xef},std::byte{0x45},std::byte{0x9a},std::byte{0xf6},std::byte{0x74},std::byte{0x71},std::byte{0xef},std::byte{0xbd},std::byte{0x28},std::byte{0x25},std::byte{0x09},std::byte{0xa6},std::byte{0x6e},std::byte{0x21},std::byte{0x7a},std::byte{0xc0},std::byte{0x91},std::byte{0x59},std::byte{0x43},std::byte{0xaa},std::byte{0xd3},std::byte{0xe4},std::byte{0x91},std::byte{0xee},std::byte{0xc8},std::byte{0xf4},std::byte{0x80}};
constexpr Digest guest_final_sha{std::byte{0x19},std::byte{0x2e},std::byte{0xc9},std::byte{0x8f},std::byte{0xe8},std::byte{0xe7},std::byte{0x6f},std::byte{0x0e},std::byte{0x12},std::byte{0x87},std::byte{0x09},std::byte{0xbb},std::byte{0xc7},std::byte{0xc3},std::byte{0x24},std::byte{0x1d},std::byte{0xb4},std::byte{0xb8},std::byte{0xc8},std::byte{0xaf},std::byte{0x8a},std::byte{0x01},std::byte{0xc5},std::byte{0xa6},std::byte{0xdb},std::byte{0xd8},std::byte{0xe9},std::byte{0x3c},std::byte{0x72},std::byte{0x41},std::byte{0xd3},std::byte{0x50}};
static_assert(guest_patch_at<65536&&guest_patch_at+guest_patch_bytes>65536&&
              guest_patch_at+guest_patch_bytes<guest_bytes);
inline std::byte guest_byte(std::uint64_t at,bool after)noexcept {
  if(after&&at>=guest_patch_at&&at-guest_patch_at<guest_patch_bytes)
    return static_cast<std::byte>(((at-guest_patch_at)*29U+0x45U)&255U);
  if(at>=65529&&at-65529<4097)
    return static_cast<std::byte>(((at-65529)*11U+57U)&255U);
  return static_cast<std::byte>((at*73U+19U)&255U);
}
inline bool guest_model_sha(bool after)noexcept {
  w::Sha256 sha;Digest actual{};std::array<std::byte,4096> piece{};
  if(!sha.start())return false;
  for(std::uint64_t at=0;at<guest_bytes;){
    const auto n=static_cast<std::size_t>((std::min)(guest_bytes-at,std::uint64_t{piece.size()}));
    for(std::size_t i=0;i<n;++i)piece[i]=guest_byte(at+i,after);
    if(!b::sha_add(sha,std::span(piece).first(n)))return false;
    at+=n;
  }
  return sha.finish(actual)&&actual==(after?guest_final_sha:guest_initial_sha);
}
struct Deadline {
  explicit Deadline(DWORD duration=stage_ms)noexcept
      :cap(duration==stage_ms||duration==3*stage_ms?duration:0){}
  const ULONGLONG born=GetTickCount64();
  const DWORD cap;
  DWORD left()const noexcept {
    const auto elapsed=GetTickCount64()-born;
    return elapsed>=cap?0:static_cast<DWORD>(cap-elapsed);
  }
  bool live()const noexcept{return left()!=0;}
};
using Packet=std::array<std::byte,w::section_bytes-2*w::frame_bytes>;
constexpr std::size_t digest_at=sizeof(Packet)-32,authority_join_at=880,paths_at=960;
static_assert(sizeof(Packet)==3840&&digest_at==3808&&2192+8<digest_at);
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C1_CONTROLLER) || defined(FLITZFS_H10_C2_APP_PROBE)
#error C4c is a distinct maintained durable-app engineering route
#endif
static_assert(FLITZFS_H10_C4C_DURABLE_APP==1);
constexpr std::size_t selected_root_at=2208,durable_intent_at=2240,durable_prior_at=2272,durable_generation_at=2304;
static_assert(selected_root_at>2192+8&&selected_root_at+1<durable_intent_at&&
              durable_intent_at+32==durable_prior_at&&durable_prior_at+32==durable_generation_at&&
              durable_generation_at+8<digest_at);
constexpr std::uint32_t packet_version=3;
constexpr std::string_view packet_magic="FLTZH4CW";
constexpr std::string_view authority_domain="FLTZ-H10-STAGE-C4C-AUTHORITY-v1";
constexpr std::string_view response_domain="FLTZ-H10-STAGE-C4C-RESPONSE-v1";
constexpr std::string_view ready_domain="FLTZ-H10-STAGE-C4C-READY-v1";
constexpr std::string_view stop_domain="FLTZ-H10-STAGE-C4C-STOP-v1";
constexpr std::string_view terminal_domain="FLTZ-H10-STAGE-C4C-TERMINAL-v1";
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
constexpr std::uint8_t fixture_selected_root='U';
#elif defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
constexpr std::uint8_t fixture_selected_root='R';
#else
#error C4c requires native x64 or ARM64
#endif
constexpr bool wire_root_admitted(std::uint8_t root)noexcept{return root=='R'||root=='U';}
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
#if defined(FLITZFS_H10_C1_CONTROLLER) || defined(FLITZFS_H10_C2_APP_PROBE)
#error C3 is a distinct standalone engineering route
#endif
static_assert(FLITZFS_H10_C3_EXISTING_ROOT==1);
constexpr std::size_t selected_root_at=2208;
static_assert(selected_root_at>2192+8&&selected_root_at+1<digest_at);
constexpr std::uint32_t packet_version=2;
constexpr std::string_view packet_magic="FLTZHTC3";
constexpr std::string_view authority_domain="FLTZ-H10-STAGE-C3-AUTHORITY-v1";
constexpr std::string_view response_domain="FLTZ-H10-STAGE-C3-RESPONSE-v1";
constexpr std::string_view ready_domain="FLTZ-H10-STAGE-C3-READY-v1";
constexpr std::string_view stop_domain="FLTZ-H10-STAGE-C3-STOP-v1";
constexpr std::string_view terminal_domain="FLTZ-H10-STAGE-C3-TERMINAL-v1";
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
constexpr std::uint8_t fixture_selected_root='U';
#elif defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
constexpr std::uint8_t fixture_selected_root='R';
#else
#error C3 requires native x64 or ARM64
#endif
constexpr bool wire_root_admitted(std::uint8_t root)noexcept{return root=='R'||root=='U';}
#else
constexpr std::uint32_t packet_version=1;
constexpr std::string_view packet_magic="FLTZHTB2";
constexpr std::string_view authority_domain="FLTZ-H10-STAGE-B2-AUTHORITY-v1";
constexpr std::string_view response_domain="FLTZ-H10-STAGE-B2-RESPONSE-v1";
constexpr std::string_view ready_domain="FLTZ-H10-STAGE-B2-READY-v1";
constexpr std::string_view stop_domain="FLTZ-H10-STAGE-B2-STOP-v1";
constexpr std::string_view terminal_domain="FLTZ-H10-STAGE-B2-TERMINAL-v1";
#endif
enum class Role:std::uint32_t {authority=4,terminal=5};
struct Envelope {
  Role role=Role::authority;
  w::Attempt attempt{};
  w::Birth peer{};
  TransferOutputSeal seal{};
  Digest initial_authority{};
  std::wstring backing_path,stage_path;
  a::Id disk{};
  std::uint64_t partition_at=0,partition_bytes=0;
  a::Id volume{};
  a::Identity guest{};
  Digest guest_before{},guest_after{},trace{};
  std::uint32_t trace_writes=0;
  Digest seed_sha{};
  std::uint64_t phases=0;
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  std::uint8_t selected_root=fixture_selected_root;
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  // Exact prior CLEAN and live INTENT full-record links from the held
  // supervisor's separately verified physical journal. Integrity only;
  // the worker never receives a journal handle or reopens the journal.
  Digest durable_intent{},durable_prior{};
  std::uint64_t durable_generation=0;
#endif
};
inline a::Id pack_guid(const GUID& v)noexcept {
  a::Id out{};
  a::write_le(out,0,4,v.Data1);a::write_le(out,4,2,v.Data2);a::write_le(out,6,2,v.Data3);
  for(unsigned i=0;i<8;++i)out[8+i]=static_cast<std::byte>(v.Data4[i]);
  return out;
}
inline GUID unpack_guid(const a::Id& id)noexcept {
  GUID out{};
  out.Data1=static_cast<unsigned long>(a::read_le(id,0,4));
  out.Data2=static_cast<unsigned short>(a::read_le(id,4,2));
  out.Data3=static_cast<unsigned short>(a::read_le(id,6,2));
  for(unsigned i=0;i<8;++i)out.Data4[i]=std::to_integer<unsigned char>(id[8+i]);
  return out;
}
inline std::optional<std::wstring> volume_path(const a::Id& id) {
  if(!w::nonzero(id))return {};
  const auto guid=unpack_guid(id);
  std::array<wchar_t,39> text{};
  if(StringFromGUID2(guid,text.data(),static_cast<int>(text.size()))!=static_cast<int>(text.size()))return {};
  return std::wstring(L"\\\\?\\Volume")+text.data()+L"\\";
}
inline bool geometry_valid(const Envelope& value)noexcept {
  const auto terminal=value.role==Role::terminal;
  return
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
    wire_root_admitted(value.selected_root)&&
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
    w::nonzero(value.durable_intent)&&w::nonzero(value.durable_prior)&&
    value.durable_intent!=value.durable_prior&&value.durable_generation==2&&
#endif
    w::nonzero(value.disk)&&w::nonzero(value.volume)&&value.disk!=value.volume&&
    value.partition_at&&value.partition_at%512==0&&value.partition_at<image_data&&
    value.partition_bytes&&value.partition_bytes%512==0&&value.partition_bytes<=image_data-value.partition_at&&
    value.guest.valid()&&value.guest_before==guest_initial_sha&&value.guest_after==guest_final_sha&&
    w::nonzero(value.seed_sha)&&w::nonzero(value.trace)==terminal&&
    (terminal?(value.trace_writes>0&&value.trace_writes<=trace_limit&&value.phases==phase_mask):
               (!value.trace_writes&&!value.phases));
}
inline bool seal_admitted(const TransferOutputSeal& s,Role role)noexcept {
  const auto& c=s.checkpoint;const auto& k=c.accepted;
  const auto unit=[](std::uint32_t v){return v&&!(v&(v-1U))&&v<=4096U;};
  return (role==Role::authority||role==Role::terminal)&&b::stamp_admitted(s.file)&&
      b::contract_exact(s.contract)&&s.profile.maximum_extent>=capacity&&
      unit(s.profile.logical_sector_bytes)&&unit(s.profile.physical_atomicity_bytes)&&
      unit(s.profile.effective_atomicity_bytes)&&s.profile.qualified_failure_unit_bytes==4096&&
      !s.profile.removable_reported&&!s.profile.isolated_sparse_ranges&&
      c.capacity==capacity&&w::nonzero(k.image)&&k.inode&&k.sequence&&k.generation>1&&
      k.data_bytes==image_data&&w::nonzero(k.trailer)&&w::nonzero(c.logical)&&w::nonzero(s.raw)&&
      s.raw_pieces==s.file.extent/65536+(s.file.extent%65536!=0)&&
      s.logical_pieces==image_data/FixedFileCarrier::seed_piece_bytes+1&&
      s.read_calls>=s.raw_pieces&&s.read_calls<=FixedCarrierOutputTransfer::maximum_read_calls&&
      s.read_bytes>=s.file.extent&&s.read_bytes<=FixedCarrierOutputTransfer::maximum_read_bytes&&
      s.event_closes>=1&&s.event_closes<=2&&s.parent_closed&&s.backing_closed==(role==Role::terminal);
}
inline Digest sha_domain(std::string_view name,std::span<const std::byte> bytes)noexcept {
  w::Sha256 sha;Digest d{};std::array<unsigned char,65> domain{};
  if(name.empty()||name.size()>=domain.size()||!sha.start())return {};
  std::memcpy(domain.data(),name.data(),name.size());
  if(!sha.add(std::span(domain).first(name.size()+1))||!b::sha_add(sha,bytes)||
      !sha.finish(d)||!w::nonzero(d))return {};
  return d;
}
inline void put_text(Packet& p,std::size_t at,std::wstring_view value)noexcept {
  for(std::size_t i=0;i<value.size();++i)a::write_le(p,at+2*i,2,static_cast<std::uint16_t>(value[i]));
}
inline std::optional<std::wstring> get_text(const Packet& p,std::size_t at,std::uint64_t size) {
  if(!size||size>255)return {};
  std::wstring out;out.reserve(static_cast<std::size_t>(size));
  for(std::size_t i=0;i<static_cast<std::size_t>(size);++i)
    out.push_back(static_cast<wchar_t>(a::read_le(p,at+2*i,2)));
  if(!a::valid_text(out))return {};
  return out;
}
inline std::optional<Packet> encode(const Envelope& value)noexcept {
  const auto& s=value.seal;
  if(!w::nonzero(value.attempt)||!value.peer.pid||!value.peer.creation||
      !seal_admitted(s,value.role)||!a::valid_text(value.backing_path)||!a::valid_text(value.stage_path)||!geometry_valid(value)||
      w::nonzero(value.initial_authority)!=(value.role==Role::terminal))return {};
  Packet p{};
  for(std::size_t i=0;i<packet_magic.size();++i)p[i]=static_cast<std::byte>(packet_magic[i]);
  a::write_le(p,8,4,packet_version);a::write_le(p,12,4,static_cast<std::uint32_t>(value.role));
  a::write_le(p,16,4,p.size());a::copy_bytes(p,24,value.attempt);
  a::write_le(p,40,4,value.peer.pid);a::write_le(p,48,8,value.peer.creation);
  a::write_le(p,56,8,s.file.identity.volume);a::copy_bytes(p,64,s.file.identity.file);
  a::write_le(p,80,8,s.file.parent.volume);a::copy_bytes(p,88,s.file.parent.file);
  a::write_le(p,104,8,static_cast<std::uint64_t>(s.file.created));
  a::write_le(p,112,8,static_cast<std::uint64_t>(s.file.written));
  a::write_le(p,120,8,static_cast<std::uint64_t>(s.file.changed));a::write_le(p,128,8,s.file.extent);
  a::write_le(p,136,4,s.file.attributes);a::write_le(p,140,4,s.event_closes);
  a::write_le(p,144,8,s.profile.maximum_extent);a::write_le(p,152,8,s.profile.allocation_unit_bytes);
  a::write_le(p,160,4,s.profile.logical_sector_bytes);a::write_le(p,164,4,s.profile.physical_atomicity_bytes);
  a::write_le(p,168,4,s.profile.physical_performance_bytes);a::write_le(p,172,4,s.profile.effective_atomicity_bytes);
  a::write_le(p,176,4,s.profile.alignment_flags);a::write_le(p,180,4,s.profile.qualified_failure_unit_bytes);
  a::write_le(p,184,1,s.profile.removable_reported);a::write_le(p,185,1,s.profile.isolated_sparse_ranges);
  a::write_le(p,186,1,s.contract.successful_flush_persists);a::write_le(p,187,1,s.contract.isolated_range_reclamation);
  a::write_le(p,188,1,s.contract.isolated_tail_truncation);
  a::write_le(p,192,8,s.checkpoint.capacity);a::copy_bytes(p,200,s.checkpoint.accepted.image);
  a::write_le(p,216,8,s.checkpoint.accepted.inode);a::write_le(p,224,8,s.checkpoint.accepted.sequence);
  a::write_le(p,232,8,s.checkpoint.accepted.generation);a::write_le(p,240,8,s.checkpoint.accepted.data_bytes);
  a::copy_bytes(p,248,s.checkpoint.accepted.trailer);a::copy_bytes(p,760,s.checkpoint.logical);
  a::copy_bytes(p,792,s.raw);a::write_le(p,824,8,s.read_calls);a::write_le(p,832,8,s.read_bytes);
  a::write_le(p,840,8,s.raw_pieces);a::write_le(p,848,8,s.logical_pieces);
  a::write_le(p,856,1,s.parent_closed);a::write_le(p,857,1,s.backing_closed);
  a::write_le(p,864,4,s.contract.write_failure_unit_bytes);
  a::write_le(p,872,4,value.backing_path.size());a::write_le(p,876,4,value.stage_path.size());
  a::copy_bytes(p,authority_join_at,value.initial_authority);
  put_text(p,paths_at,value.backing_path);put_text(p,paths_at+512,value.stage_path);
  a::copy_bytes(p,1984,value.disk);a::write_le(p,2000,8,value.partition_at);
  a::write_le(p,2008,8,value.partition_bytes);a::copy_bytes(p,2016,value.volume);
  a::write_le(p,2032,8,value.guest.volume);a::copy_bytes(p,2040,value.guest.id);
  a::copy_bytes(p,2056,value.guest_before);a::copy_bytes(p,2088,value.guest_after);
  a::copy_bytes(p,2120,value.trace);a::write_le(p,2152,4,value.trace_writes);
  a::copy_bytes(p,2160,value.seed_sha);a::write_le(p,2192,8,value.phases);
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  a::write_le(p,selected_root_at,1,value.selected_root);
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  a::copy_bytes(p,durable_intent_at,value.durable_intent);a::copy_bytes(p,durable_prior_at,value.durable_prior);
  a::write_le(p,durable_generation_at,8,value.durable_generation);
#endif
  const auto d=sha_domain(value.role==Role::authority?authority_domain:response_domain,
      std::span<const std::byte>(p).first(digest_at));
  if(!w::nonzero(d))return {};
  a::copy_bytes(p,digest_at,d);return p;
}
inline std::optional<Envelope> decode(const Packet& p) {
  const auto role=a::read_le(p,12,4);
  if(a::read_le(p,8,4)!=packet_version||a::read_le(p,16,4)!=p.size()||
      (role!=static_cast<std::uint32_t>(Role::authority)&&role!=static_cast<std::uint32_t>(Role::terminal)))return {};
  auto backing=get_text(p,paths_at,a::read_le(p,872,4));
  auto stage=get_text(p,paths_at+512,a::read_le(p,876,4));
  if(!backing||!stage)return {};
  const auto u=[&](std::size_t off){return a::read_le(p,off,8);};
  const auto d=[&](std::size_t off){return static_cast<std::uint32_t>(a::read_le(p,off,4));};
  const auto b=[&](std::size_t off){return a::read_le(p,off,1)!=0;};
  if(u(104)>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
      u(112)>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
      u(120)>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))return {};
  TransferOutputSeal s{};
  s.file={{u(56),a::bytes_at<16>(p,64)},{u(80),a::bytes_at<16>(p,88)},
      static_cast<std::int64_t>(u(104)),static_cast<std::int64_t>(u(112)),static_cast<std::int64_t>(u(120)),u(128),d(136)};
  s.event_closes=d(140);
  s.profile={u(144),u(152),d(160),d(164),d(168),d(172),d(176),d(180),b(184),b(185)};
  s.contract={d(864),b(186),b(187),b(188)};
  s.checkpoint={{a::bytes_at<16>(p,200),u(216),u(224),u(232),u(240),a::bytes_at<512>(p,248)},
                  a::bytes_at<32>(p,760),u(192)};
  s.raw=a::bytes_at<32>(p,792);s.read_calls=u(824);s.read_bytes=u(832);
  s.raw_pieces=u(840);s.logical_pieces=u(848);s.parent_closed=b(856);s.backing_closed=b(857);
  Envelope result{static_cast<Role>(role),a::bytes_at<16>(p,24),{d(40),u(48)},s,
                  a::bytes_at<32>(p,authority_join_at),std::move(*backing),std::move(*stage),a::bytes_at<16>(p,1984),u(2000),u(2008),
      a::bytes_at<16>(p,2016),{u(2032),a::bytes_at<16>(p,2040)},
      a::bytes_at<32>(p,2056),a::bytes_at<32>(p,2088),a::bytes_at<32>(p,2120),
      d(2152),a::bytes_at<32>(p,2160),u(2192)};
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  result.selected_root=static_cast<std::uint8_t>(a::read_le(p,selected_root_at,1));
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  result.durable_intent=a::bytes_at<32>(p,durable_intent_at);
  result.durable_prior=a::bytes_at<32>(p,durable_prior_at);
  result.durable_generation=a::read_le(p,durable_generation_at,8);
#endif
  const auto exact=encode(result);
  if(!exact||*exact!=p)return {};
  return result;
}
inline Digest digest(const Packet& p)noexcept{return a::bytes_at<32>(p,digest_at);}
inline w::Frame hello(const Envelope& a0,const Packet& p)noexcept{
  return w::frame(w::Kind::hello,a0.attempt,a0.peer,digest(p));
}
inline w::Frame ready(const Envelope& a0,const Packet& p,w::Birth worker)noexcept{
  const auto d=sha_domain(ready_domain,digest(p));
  return w::nonzero(d)?w::frame(w::Kind::ready,a0.attempt,worker,d):w::Frame{};
}
inline w::Frame stop(const Envelope& a0,const Packet& p)noexcept{
  const auto d=sha_domain(stop_domain,digest(p));
  return w::nonzero(d)?w::frame(w::Kind::stop,a0.attempt,a0.peer,d):w::Frame{};
}
inline w::Frame terminal(const Envelope& a0,const Packet& p,w::Birth worker)noexcept{
  const auto d=sha_domain(terminal_domain,p);
  return w::nonzero(d)?w::frame(w::Kind::terminal,a0.attempt,worker,d):w::Frame{};
}

inline bool same_authority(const Envelope& x,const Envelope& y)noexcept {
  return
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
      x.selected_root==y.selected_root&&
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
      x.durable_intent==y.durable_intent&&x.durable_prior==y.durable_prior&&
      x.durable_generation==y.durable_generation&&
#endif
      x.attempt==y.attempt&&x.backing_path==y.backing_path&&x.stage_path==y.stage_path&&
      x.disk==y.disk&&x.partition_at==y.partition_at&&x.partition_bytes==y.partition_bytes&&
      x.volume==y.volume&&x.guest==y.guest&&x.guest_before==y.guest_before&&
      x.guest_after==y.guest_after&&x.seed_sha==y.seed_sha;
}
inline bool final_matches(const Envelope& response,const Envelope& initial,
                          const Packet& authority,w::Birth worker,const TraceVerified& trace)noexcept {
  const auto& x=response.seal;const auto& y=initial.seal;
  const auto& after=x.checkpoint.accepted;const auto& before=y.checkpoint.accepted;
  return seal_admitted(x,Role::terminal)&&seal_admitted(y,Role::authority)&&
      geometry_valid(response)&&geometry_valid(initial)&&initial.role==Role::authority&&response.role==Role::terminal&&
      same_authority(initial,response)&&response.peer==worker&&response.initial_authority==digest(authority)&&
      x.file.identity==y.file.identity&&x.file.parent==y.file.parent&&x.file.created==y.file.created&&
      x.profile==y.profile&&b::contract_exact(x.contract)&&x.checkpoint.capacity==y.checkpoint.capacity&&
      after.image==before.image&&after.inode==before.inode&&after.data_bytes==before.data_bytes&&
      after.trailer==before.trailer&&x.raw!=y.raw&&x.checkpoint.logical!=y.checkpoint.logical&&
      trace.meta.attempt==initial.attempt&&trace.meta.authority==digest(authority)&&
      trace.meta.initial_sequence==before.sequence&&trace.meta.initial_generation==before.generation&&
      trace.meta.final_sequence==after.sequence&&trace.meta.final_generation==after.generation&&
      response.trace==trace.digest&&response.trace_writes==trace.nonempty_writes&&response.phases==trace.meta.phases;
}
class PageView final {
 public:
  PageView()=default;
  PageView(const PageView&)=delete;
  PageView& operator=(const PageView&)=delete;
  bool map(HANDLE h,DWORD access)noexcept {
    if(data_||(access!=FILE_MAP_READ&&access!=FILE_MAP_WRITE))return false;
    data_=MapViewOfFile(h,access,0,0,w::section_bytes);
    MEMORY_BASIC_INFORMATION memory{};
    if(!data_||VirtualQuery(data_,&memory,sizeof(memory))!=sizeof(memory)||
       memory.BaseAddress!=data_||memory.RegionSize<w::section_bytes||
       memory.State!=MEM_COMMIT||memory.Type!=MEM_MAPPED||
       memory.Protect!=static_cast<DWORD>(access==FILE_MAP_WRITE?PAGE_READWRITE:PAGE_READONLY))return false;
    writable_=access==FILE_MAP_WRITE;admitted_=true;return true;
  }
  w::Page snapshot()const noexcept {
    w::Page p{};if(admitted_)std::memcpy(p.data(),data_,p.size());return p;
  }
  w::Frame slot(unsigned index)const noexcept {
    w::Frame f{};
    if(admitted_&&index<2)std::memcpy(f.data(),static_cast<const std::byte*>(data_)+index*w::frame_bytes,f.size());
    return f;
  }
  template<class Side>
  bool side(const Side& side)noexcept {
    if(!admitted_||!writable_||side.size()>Packet{}.size()||!a::zero_tail(
       std::span<const std::byte>(static_cast<const std::byte*>(data_)+a::side_at,w::section_bytes-a::side_at)))return false;
    std::memcpy(static_cast<std::byte*>(data_)+a::side_at,side.data(),side.size());return true;
  }
  bool publish(unsigned index,const w::Frame& f)noexcept {
    if(!admitted_||!writable_||index>=2||w::nonzero(slot(index)))return false;
    std::memcpy(static_cast<std::byte*>(data_)+index*w::frame_bytes,f.data(),f.size());return true;
  }
  bool close()noexcept {
    if(!admitted_)return false;
    admitted_=false;const auto view=std::exchange(data_,nullptr);
    return UnmapViewOfFile(view)!=FALSE;
  }
 private:
  void* data_=nullptr;
  bool writable_=false,admitted_=false;
};
inline bool section(PageView& parent,w::Handle& child,DWORD pa,DWORD ca)noexcept {
  auto h=w::new_section();
  if(!h.valid()||!parent.map(h.get(),pa)||w::nonzero(parent.snapshot()))return false;
  child=w::duplicate(h.get(),ca,true);
  return child.valid()&&h.close();
}
inline bool inherited_shape(std::span<const HANDLE> handles)noexcept {
  return handles.size()==9&&w::distinct(handles);
}
class Attributes9 final {
 public:
  Attributes9()=default;
  Attributes9(const Attributes9&)=delete;
  Attributes9& operator=(const Attributes9&)=delete;
  ~Attributes9(){if(list_)DeleteProcThreadAttributeList(list_);}
  bool create(std::array<HANDLE,9>& handles){
    if(list_||!inherited_shape(handles)||std::ranges::any_of(handles,[](HANDLE h){return !w::flag_exact(h,true);}))return false;
    SIZE_T size=0;SetLastError(ERROR_SUCCESS);
    if(InitializeProcThreadAttributeList(nullptr,1,0,&size)||GetLastError()!=ERROR_INSUFFICIENT_BUFFER||
       !size||size>65536)return false;
    bytes_.resize(size);
    auto* list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes_.data());
    if(!InitializeProcThreadAttributeList(list,1,0,&size))return false;
    list_=list;
    return UpdateProcThreadAttribute(list_,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles.data(),
                                    handles.size()*sizeof(HANDLE),nullptr,nullptr)!=FALSE;
  }
  LPPROC_THREAD_ATTRIBUTE_LIST get()const noexcept{return list_;}
 private:
  std::vector<std::byte> bytes_;
  LPPROC_THREAD_ATTRIBUTE_LIST list_=nullptr;
};
class HeldExecutable final {
 public:
  bool open(){
    std::array<wchar_t,1024> name{};
    const auto n=GetModuleFileNameW(nullptr,name.data(),static_cast<DWORD>(name.size()));
    if(!n||n>=name.size())return false;
    path_=fs::path(std::wstring_view(name.data(),n));
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
    constexpr auto expected_image=L"flitzfs_volume_app.exe";
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
    constexpr auto expected_image=L"flitzfs_h10_local_bridge_stage_c3_fixture.exe";
#elif defined(FLITZFS_H10_C2_APP_PROBE)
    constexpr auto expected_image=L"flitzfs_volume_app.exe";
#elif defined(FLITZFS_H10_C1_CONTROLLER)
    constexpr auto expected_image=L"flitzfs_h10_local_bridge_stage_c1_fixture.exe";
#else
    constexpr auto expected_image=L"flitzfs_h10_local_bridge_stage_b2_fixture.exe";
#endif
    if(!a::ordinary_local(path_)||path_.filename()!=expected_image||
       !a::ancestors(path_.parent_path()))return false;
    file_=w::Handle(CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                    FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    return file_.valid()&&w::flag_exact(file_.get(),false)&&w::image_stamp(file_.get(),stamp_)&&
      a::final_path(file_.get(),path_)&&w::hash_image(file_.get(),stamp_,digest_);
  }
  bool repeat()const noexcept {
    w::ImageStamp stamp{};Digest now{};
    return file_.valid()&&a::final_path(file_.get(),path_)&&w::image_stamp(file_.get(),stamp)&&
      w::same_stamp(stamp_,stamp)&&w::hash_image(file_.get(),stamp,now)&&now==digest_;
  }
  bool child_image(HANDLE process)const noexcept {
    std::array<wchar_t,1024> name{};DWORD n=static_cast<DWORD>(name.size());
    return QueryFullProcessImageNameW(process,0,name.data(),&n)&&n>0&&n<name.size()&&
      a::ordinal(std::wstring_view(name.data(),n),path_.native());
  }
  bool close()noexcept{return file_.close();}
  const fs::path& path()const noexcept{return path_;}
 private:
  w::Handle file_;
  fs::path path_;
  w::ImageStamp stamp_{};
  Digest digest_{};
};


// The trace section is not a command page. Its writer maps only after
// acquiring the exact child handle, and publishes once after known complete
// callback/native retirement. The supervisor never maps WRITE; it only
// snapshots after the held child has naturally retired and terminal signaled.
class TraceView final {
 public:
  TraceView()=default;
  TraceView(const TraceView&)=delete;
  TraceView& operator=(const TraceView&)=delete;
  TraceView(TraceView&&)=delete;
  TraceView& operator=(TraceView&&)=delete;
  bool map(HANDLE h,DWORD access)noexcept {
    if(data_||(access!=FILE_MAP_READ&&access!=FILE_MAP_WRITE))return false;
    data_=MapViewOfFile(h,access,0,0,trace_section_bytes);
    MEMORY_BASIC_INFORMATION memory{};
    if(!data_||VirtualQuery(data_,&memory,sizeof(memory))!=sizeof(memory)||
       memory.BaseAddress!=data_||memory.RegionSize!=trace_section_bytes||
       memory.State!=MEM_COMMIT||memory.Type!=MEM_MAPPED||
       memory.Protect!=static_cast<DWORD>(access==FILE_MAP_WRITE?PAGE_READWRITE:PAGE_READONLY))return false;
    admitted_=true;writable_=access==FILE_MAP_WRITE;return true;
  }
  bool publish(std::span<const std::byte> bytes)noexcept {
    if(!admitted_||!writable_||published_||bytes.size()!=trace_section_bytes||
       !zero(std::span<const std::byte>(static_cast<const std::byte*>(data_),trace_section_bytes)))return false;
    std::memcpy(data_,bytes.data(),bytes.size());published_=true;return true;
  }
  bool snapshot(std::span<std::byte> bytes)const noexcept {
    if(!admitted_||writable_||bytes.size()!=trace_section_bytes)return false;
    std::memcpy(bytes.data(),data_,bytes.size());return true;
  }
  bool empty()const noexcept{return admitted_&&zero(std::span<const std::byte>(
      static_cast<const std::byte*>(data_),trace_section_bytes));}
  bool close()noexcept {
    if(!admitted_)return false;
    admitted_=false;const auto view=std::exchange(data_,nullptr);
    return UnmapViewOfFile(view)!=FALSE;
  }
 private:
  void* data_=nullptr;
  bool admitted_=false,writable_=false,published_=false;
};
// Execute-negative requests use the documented read or write base access
// plus FILE_MAP_EXECUTE on the unchanged non-executable section. Only
// ERROR_ACCESS_DENIED is accepted; other errors/maps HOLD, with one unmap.
inline bool denied_map(HANDLE section,DWORD requested,const char** parent_exec_phase=nullptr)noexcept {
  SetLastError(ERROR_SUCCESS);
  auto* view=MapViewOfFile(section,requested,0,0,trace_section_bytes);
  if(!view){
    const auto error=GetLastError();
    if(error==ERROR_ACCESS_DENIED)return true;
    if(parent_exec_phase)*parent_exec_phase=error==ERROR_INVALID_PARAMETER?
      "child-trace-parent-exec-invalid-parameter":"child-trace-parent-exec-other-error";
    return false;
  }
  (void)UnmapViewOfFile(view);
  if(parent_exec_phase)*parent_exec_phase="child-trace-parent-exec-unexpected-map";
  return false;
}
inline bool trace_section(TraceView& parent,w::Handle& child,const char*& phase)noexcept {
  phase="child-trace-create";
  w::Handle full(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,
                                    static_cast<DWORD>(trace_section_bytes),nullptr));
  if(!full.valid())return false;
  phase="child-trace-full-flags";
  if(!w::flag_exact(full.get(),false))return false;
  phase="child-trace-read-duplicate";
  auto read=w::duplicate(full.get(),SECTION_MAP_READ,false);
  phase="child-trace-write-duplicate";
  child=w::duplicate(full.get(),SECTION_MAP_WRITE,true);
  phase="child-trace-read-owner";
  if(!read.valid())return false;
  phase="child-trace-write-owner";
  if(!child.valid())return false;
  phase="child-trace-full-close";
  if(!full.close())return false;
  phase="child-trace-parent-write-denial";
  if(!denied_map(read.get(),FILE_MAP_WRITE))return false;
  phase="child-trace-parent-exec-denial";
  if(!denied_map(read.get(),FILE_MAP_READ|FILE_MAP_EXECUTE,&phase))return false;
  phase="child-trace-worker-exec-denial";
  if(!denied_map(child.get(),FILE_MAP_WRITE|FILE_MAP_EXECUTE))return false;
  phase="child-trace-parent-map";
  if(!parent.map(read.get(),FILE_MAP_READ))return false;
  phase="child-trace-parent-empty";
  if(!parent.empty())return false;
  phase="child-trace-read-close";
  return read.close();
}
} // namespace flitzfs::detail::h10_b2
