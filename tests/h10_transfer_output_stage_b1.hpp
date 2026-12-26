#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
// Original private Stage B1 fixture support. The already qualified Stage A
// process/handle/page helpers are unchanged; this distinct authority carries
// an actual maintained compressed-store checkpoint, not a synthetic raw-file
// stamp. All inputs are authored in the protected hosted stage.
#include "h10_transfer_stage_a.hpp"
#include "windows/fixed_carrier_output_transfer.hpp"
#include "blake3.h"
#include <limits>

namespace flitzfs::detail::h10_b1 {
namespace a=h10_a;
namespace w=worker_transport;
namespace fs=std::filesystem;
constexpr std::uint64_t data_bytes=4ULL*1024*1024;
constexpr std::uint64_t capacity=2ULL*1024*1024*1024;
constexpr std::uint64_t patch_at=kNativeExtentBytes-3;
constexpr std::array<std::byte,8> patch{
  std::byte{0xa1},std::byte{0x33},std::byte{0x5e},std::byte{0x07},
  std::byte{0xf2},std::byte{0x4c},std::byte{0x90},std::byte{0x18}};
constexpr StoreIoContract contract{4096,true,false,false};
constexpr PagedStoreLimits limits{capacity};
constexpr DWORD stage_ms=120000;
static_assert(kNativeExtentBytes==65536&&data_bytes%kNativeExtentBytes==0);
static_assert(patch_at<kNativeExtentBytes&&patch_at+patch.size()>kNativeExtentBytes);
struct Deadline {
  ULONGLONG born=GetTickCount64();
  DWORD left()const noexcept {
    const auto elapsed=GetTickCount64()-born;
    return elapsed>=stage_ms?0:static_cast<DWORD>(stage_ms-elapsed);
  }
  bool live()const noexcept{return left()!=0;}
};
using Packet=a::Authority;
constexpr std::size_t digest_at=2016,authority_join_at=880,paths_at=960;
static_assert(a::side_at+sizeof(Packet)+1792==w::section_bytes);
enum class Role:std::uint32_t {authority=2,terminal=3};
struct Envelope {
  Role role=Role::authority;
  w::Attempt attempt{};
  w::Birth peer{};
  TransferOutputSeal seal{};
  Digest initial_authority{};
  std::wstring backing_path,stage_path;
};
inline std::array<std::byte,512> footer()noexcept {
  std::array<std::byte,512> result{};
  for(std::size_t i=0;i<result.size();++i)
    result[i]=static_cast<std::byte>((i*19U+3U)&255U);
  return result;
}
// Deterministic sparse logical payload with nonzero repeated material in
// every fourth extent. The opaque authored footer is NOT a native VHD.
inline std::byte model_byte(std::uint64_t at,bool after)noexcept {
  if(at>=data_bytes)return static_cast<std::byte>(((at-data_bytes)*19U+3U)&255U);
  if(after&&at>=patch_at&&at-patch_at<patch.size())return patch[static_cast<std::size_t>(at-patch_at)];
  if((at/kNativeExtentBytes)%4||at%kNativeExtentBytes>=4096)return std::byte{};
  return static_cast<std::byte>((at%251U+1U)&255U);
}
class DigestBuilder final {
 public:
  DigestBuilder()noexcept{blake3_hasher_init(&state_);}
  void add(std::span<const std::byte> bytes)noexcept{blake3_hasher_update(&state_,bytes.data(),bytes.size());}
  Digest finish()const noexcept {
    Digest out{};
    static_assert(BLAKE3_OUT_LEN==32);
    blake3_hasher_finalize(&state_,reinterpret_cast<std::uint8_t*>(out.data()),out.size());
    return out;
  }
 private:
  blake3_hasher state_{};
};
inline Digest model_digest(bool after)noexcept {
  DigestBuilder d;std::array<std::byte,4096> piece{};
  for(std::uint64_t at=0;at<data_bytes;at+=piece.size()){
    for(std::size_t i=0;i<piece.size();++i)piece[i]=model_byte(at+i,after);
    d.add(piece);
  }
  d.add(footer());return d.finish();
}

constexpr Digest neutral_initial_sha256{std::byte{0xb1},std::byte{0xb9},std::byte{0x05},std::byte{0xa0},std::byte{0x77},std::byte{0xf5},std::byte{0xc3},std::byte{0x0a},std::byte{0xa9},std::byte{0x5c},std::byte{0x69},std::byte{0x63},std::byte{0x23},std::byte{0xb9},std::byte{0x43},std::byte{0xa9},std::byte{0x7d},std::byte{0x1d},std::byte{0xe8},std::byte{0x79},std::byte{0x97},std::byte{0x19},std::byte{0x35},std::byte{0x6d},std::byte{0x29},std::byte{0x0c},std::byte{0x9f},std::byte{0x10},std::byte{0xd2},std::byte{0x6c},std::byte{0xba},std::byte{0x8d}};
constexpr Digest neutral_final_sha256{std::byte{0x37},std::byte{0xb2},std::byte{0x8b},std::byte{0xb6},std::byte{0x11},std::byte{0xe8},std::byte{0x24},std::byte{0x48},std::byte{0xa3},std::byte{0xcb},std::byte{0x04},std::byte{0xf4},std::byte{0x19},std::byte{0xce},std::byte{0xf9},std::byte{0x1e},std::byte{0x01},std::byte{0xcc},std::byte{0x5f},std::byte{0x9f},std::byte{0x6e},std::byte{0x9c},std::byte{0xe5},std::byte{0xd3},std::byte{0x92},std::byte{0x9d},std::byte{0x8a},std::byte{0x9e},std::byte{0xcf},std::byte{0x4c},std::byte{0x89},std::byte{0xec}};
// Neutral independently generated SHA-256 pins for the complete authored
// 4,194,816-byte model; the maintained BLAKE3 checkpoint digest is separate.
inline bool sha_add(w::Sha256& sha,std::span<const std::byte> bytes)noexcept {
  std::array<unsigned char,65536> scratch{};
  while(!bytes.empty()){
    const auto n=(std::min)(bytes.size(),scratch.size());
    for(std::size_t i=0;i<n;++i)scratch[i]=std::to_integer<unsigned char>(bytes[i]);
    if(!sha.add(std::span<unsigned char>(scratch).first(n)))return false;
    bytes=bytes.subspan(n);
  }
  return true;
}
inline bool model_sha_control(bool after)noexcept {
  w::Sha256 sha;Digest actual{};std::array<std::byte,4096> piece{};
  if(!sha.start())return false;
  for(std::uint64_t at=0;at<data_bytes;at+=piece.size()){
    for(std::size_t i=0;i<piece.size();++i)piece[i]=model_byte(at+i,after);
    if(!sha_add(sha,piece))return false;
  }
  return sha_add(sha,footer())&&sha.finish(actual)&&actual==(after?neutral_final_sha256:neutral_initial_sha256);
}
inline bool nonzero_identity(const TransferFileIdentity& id)noexcept {
  return id.volume&&w::nonzero(id.file);
}
inline bool contract_exact(StoreIoContract c)noexcept {
  return c.write_failure_unit_bytes==contract.write_failure_unit_bytes&&
      c.successful_flush_persists&&!c.isolated_range_reclamation&&!c.isolated_tail_truncation;
}
inline bool stamp_admitted(const TransferFileStamp& s)noexcept {
  constexpr DWORD forbidden=a::forbidden|FILE_ATTRIBUTE_SPARSE_FILE|FILE_ATTRIBUTE_READONLY|
      FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_VIRTUAL;
  return nonzero_identity(s.identity)&&nonzero_identity(s.parent)&&s.identity!=s.parent&&
      s.identity.volume==s.parent.volume&&s.created>0&&s.written>0&&s.changed>0&&
      s.extent&&s.extent<=FixedCarrierOutputTransfer::maximum_raw_bytes&&s.attributes&&
      !(s.attributes&(forbidden|FILE_ATTRIBUTE_DIRECTORY));
}
inline bool seal_admitted(const TransferOutputSeal& s,Role role)noexcept {
  const auto& c=s.checkpoint;
  const auto& b=c.accepted;
  const auto unit=[](std::uint32_t v){return v&&!(v&(v-1U))&&v<=4096U;};
  return (role==Role::authority||role==Role::terminal)&&stamp_admitted(s.file)&&
      contract_exact(s.contract)&&s.profile.maximum_extent>=capacity&&
      unit(s.profile.logical_sector_bytes)&&unit(s.profile.physical_atomicity_bytes)&&
      unit(s.profile.effective_atomicity_bytes)&&s.profile.qualified_failure_unit_bytes==4096&&
      !s.profile.removable_reported&&!s.profile.isolated_sparse_ranges&&
      c.capacity==capacity&&w::nonzero(b.image)&&b.inode&&b.sequence&&b.generation>1&&
      b.data_bytes==data_bytes&&b.trailer==footer()&&w::nonzero(c.logical)&&w::nonzero(s.raw)&&
      s.raw_pieces==s.file.extent/65536+(s.file.extent%65536!=0)&&
      s.logical_pieces==data_bytes/FixedFileCarrier::seed_piece_bytes+1&&
      s.read_calls>=s.raw_pieces&&s.read_calls<=FixedCarrierOutputTransfer::maximum_read_calls&&
      s.read_bytes>=s.file.extent&&s.read_bytes<=FixedCarrierOutputTransfer::maximum_read_bytes&&
      s.event_closes>=1&&s.event_closes<=2&&s.parent_closed&&s.backing_closed==(role==Role::terminal);
}
inline std::optional<Packet> encode(const Envelope& value)noexcept {
  const auto& s=value.seal;
  if(!w::nonzero(value.attempt)||!value.peer.pid||!value.peer.creation||
      !seal_admitted(s,value.role)||!a::valid_text(value.backing_path)||!a::valid_text(value.stage_path)||
      w::nonzero(value.initial_authority)!=(value.role==Role::terminal))return {};
  Packet p{};
  constexpr std::string_view magic="FLTZHTB1";
  for(std::size_t i=0;i<magic.size();++i)p[i]=static_cast<std::byte>(magic[i]);
  a::write_le(p,8,4,1);a::write_le(p,12,4,static_cast<std::uint32_t>(value.role));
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
  a::put_text(p,paths_at,value.backing_path);a::put_text(p,paths_at+512,value.stage_path);
  const auto domain=value.role==Role::authority?"FLTZ-H10-STAGE-B1-AUTHORITY-v1":"FLTZ-H10-STAGE-B1-RESPONSE-v1";
  a::copy_bytes(p,digest_at,a::domain(domain,std::span<const std::byte>(p).first(digest_at)));
  return p;
}
inline std::optional<Envelope> decode(const Packet& p) {
  const auto role=a::read_le(p,12,4);
  if(a::read_le(p,8,4)!=1||a::read_le(p,16,4)!=p.size()||
      (role!=static_cast<std::uint32_t>(Role::authority)&&role!=static_cast<std::uint32_t>(Role::terminal)))return {};
  auto backing=a::get_text(p,paths_at,a::read_le(p,872,4));
  auto stage=a::get_text(p,paths_at+512,a::read_le(p,876,4));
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
                  a::bytes_at<32>(p,authority_join_at),std::move(*backing),std::move(*stage)};
  const auto exact=encode(result);
  if(!exact||*exact!=p)return {};
  return result;
}
inline Digest digest(const Packet& p)noexcept{return a::bytes_at<32>(p,digest_at);}
inline w::Frame hello(const Envelope& a0,const Packet& p)noexcept{
  return w::frame(w::Kind::hello,a0.attempt,a0.peer,digest(p));
}
inline w::Frame ready(const Envelope& a0,const Packet& p,w::Birth worker)noexcept{
  return w::frame(w::Kind::ready,a0.attempt,worker,a::domain("FLTZ-H10-STAGE-B1-READY-v1",digest(p)));
}
inline w::Frame stop(const Envelope& a0,const Packet& p)noexcept{
  return w::frame(w::Kind::stop,a0.attempt,a0.peer,a::domain("FLTZ-H10-STAGE-B1-STOP-v1",digest(p)));
}
inline w::Frame terminal(const Envelope& a0,const Packet& p,w::Birth worker)noexcept{
  return w::frame(w::Kind::terminal,a0.attempt,worker,a::domain("FLTZ-H10-STAGE-B1-TERMINAL-v1",p));
}
inline std::optional<TransferCheckpoint> expected_final(const TransferCheckpoint& initial)noexcept {
  const auto& b=initial.accepted;
  if(b.sequence==(std::numeric_limits<std::uint64_t>::max)()||
      b.generation>(std::numeric_limits<std::uint64_t>::max)()-2||
      initial.logical!=model_digest(false)||b.trailer!=footer())return {};
  // Independent source-derived arithmetic: one indexed transaction sequence
  // advance, one mirrored paged commit publishes checkpoint+root generation
  // pair. No automatic metadata, truncation, delete intent or second write.
  auto final=initial;++final.accepted.sequence;final.accepted.generation+=2;
  final.logical=model_digest(true);return final;
}
inline bool checkpoint_equal(const TransferCheckpoint& a0,const TransferCheckpoint& b)noexcept {
  const auto& x=a0.accepted;const auto& y=b.accepted;
  return a0.capacity==b.capacity&&a0.logical==b.logical&&x.image==y.image&&x.inode==y.inode&&
      x.sequence==y.sequence&&x.generation==y.generation&&x.data_bytes==y.data_bytes&&x.trailer==y.trailer;
}
inline bool authority_equal(const Envelope& expected,const Envelope& observed)noexcept {
  const auto& x=expected.seal;const auto& y=observed.seal;
  return expected.role==Role::authority&&observed.role==Role::authority&&
      expected.attempt==observed.attempt&&expected.peer==observed.peer&&
      expected.backing_path==observed.backing_path&&expected.stage_path==observed.stage_path&&
      expected.initial_authority==observed.initial_authority&&x.file==y.file&&x.profile==y.profile&&
      contract_exact(x.contract)&&contract_exact(y.contract)&&checkpoint_equal(x.checkpoint,y.checkpoint)&&
      x.raw==y.raw&&x.read_calls==y.read_calls&&x.read_bytes==y.read_bytes&&x.raw_pieces==y.raw_pieces&&
      x.logical_pieces==y.logical_pieces&&x.event_closes==y.event_closes&&
      x.parent_closed==y.parent_closed&&x.backing_closed==y.backing_closed;
}
inline bool final_matches(const Envelope& response,const Envelope& initial,const Packet& authority,
                          w::Birth worker,const TransferCheckpoint& wanted)noexcept {
  const auto& x=response.seal;const auto& y=initial.seal;
  return seal_admitted(x,Role::terminal)&&seal_admitted(y,Role::authority)&&
      initial.role==Role::authority&&response.role==Role::terminal&&
      response.attempt==initial.attempt&&response.peer==worker&&
      response.initial_authority==digest(authority)&&response.backing_path==initial.backing_path&&
      response.stage_path==initial.stage_path&&x.file.identity==y.file.identity&&x.file.parent==y.file.parent&&
      x.file.created==y.file.created&&x.profile==y.profile&&contract_exact(x.contract)&&
      checkpoint_equal(x.checkpoint,wanted)&&x.raw!=y.raw;
}
class HeldExecutable final {
 public:
  bool open(){
    std::array<wchar_t,1024> name{};
    const auto n=GetModuleFileNameW(nullptr,name.data(),static_cast<DWORD>(name.size()));
    if(!n||n>=name.size())return false;
    path_=fs::path(std::wstring_view(name.data(),n));
    if(!a::ordinary_local(path_)||path_.filename()!=L"flitzfs_h10_output_stage_b1_fixture.exe"||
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

class ModelSeed final:public StoreByteIo {
 public:
  std::uint64_t extent()const override{return data_bytes+512;}
  std::uint64_t content_revision()const override{return 1;}
  StoreIoContract contract()const noexcept override{return {};}
  void read_exact(std::uint64_t at,std::span<std::byte> out)const override{
    if(at>extent()||out.size()>extent()-at||reads_>=15)
      throw std::runtime_error("B1 authored seed range/cap");
    ++reads_;
    for(std::size_t i=0;i<out.size();++i)out[i]=model_byte(at+i,false);
  }
  void write_exact(std::uint64_t,std::span<const std::byte>)override{deny();}
  void admit_write(std::uint64_t)override{deny();}
  void flush()override{deny();}
  std::uint64_t reads()const noexcept{return reads_;}
 protected:
  bool allows_writer()const noexcept override{return false;}
 private:
  [[noreturn]]static void deny(){throw std::runtime_error("B1 immutable seed");}
  mutable std::uint64_t reads_=0;
};

inline bool identity_match(const a::Identity& id,const TransferFileIdentity& expected)noexcept{
  return id.volume==expected.volume&&id.id==expected.file;
}
inline bool same_preclose(const a::Stamp& from,const TransferFileStamp& expected,
                          bool exact_times)noexcept {
  const auto identity=identity_match(from.file,expected.identity)&&from.extent==expected.extent&&
      expected.created>0&&from.creation==static_cast<std::uint64_t>(expected.created)&&
      from.attrs==expected.attributes&&from.links==1;
  return identity&&(!exact_times||(expected.written>0&&expected.changed>0&&
      from.write==static_cast<std::uint64_t>(expected.written)&&
      from.change==static_cast<std::uint64_t>(expected.changed)));
}

// Separate new cold read-only object. Synchronous, serialized reads; every
// returned status is known before the next request. No fallback/reopen,
// pathname write, second handle, or close on uncertain result.
class ColdInput final:public StoreByteIo {
 public:
  bool open(const fs::path& path,const TransferFileStamp& prior,const Deadline& limit){
    if(!a::ordinary_local(path)||owner_.state()!=a::Ownership::empty||!limit.live())return false;
    path_=path;limit_=&limit;
    if(!owner_.take(CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr))||
        !w::flag_exact(owner_.get(),false)||!a::ordinary_stamp(owner_.get(),path_,stamp_)||
        !same_preclose(stamp_,prior,false)){
      owner_.unknown();return false;
    }
    const DWORD forbidden=FILE_ATTRIBUTE_SPARSE_FILE|FILE_ATTRIBUTE_READONLY|
        FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_VIRTUAL;
    if(stamp_.attrs&forbidden){owner_.unknown();return false;}
    return repeat();
  }
  std::uint64_t extent()const override {
    if(!repeat())deny();
    return stamp_.extent;
  }
  StoreIoContract contract()const noexcept override{return {};}
  void verify_backing()const override{(void)extent();}
  void read_exact(std::uint64_t at,std::span<std::byte> output)const override{
    if(!repeat()||at>stamp_.extent||output.size()>stamp_.extent-at)deny();
    if(output.empty())return;
    if(calls_>=FixedCarrierOutputTransfer::maximum_read_calls||
        output.size()>FixedCarrierOutputTransfer::maximum_read_bytes-bytes_)deny();
    ++calls_;bytes_+=output.size();
    while(!output.empty()){
      if(!limit_->live()||native_reads_>=FixedCarrierOutputTransfer::maximum_read_calls)deny();
      LARGE_INTEGER offset{};offset.QuadPart=static_cast<LONGLONG>(at);
      const auto n=static_cast<DWORD>((std::min)(output.size(),std::size_t{65536}));
      DWORD done=0;
      if(!SetFilePointerEx(owner_.get(),offset,nullptr,FILE_BEGIN))deny();
      ++native_reads_;
      if(!ReadFile(owner_.get(),output.data(),n,&done,nullptr)||done!=n||!limit_->live())deny();
      at+=n;output=output.subspan(n);
    }
    if(!repeat())deny();
  }
  void write_exact(std::uint64_t,std::span<const std::byte>)override{deny();}
  void admit_write(std::uint64_t)override{deny();}
  void flush()override{deny();}
  bool repeat()const noexcept{
    a::Stamp now{};
    return owner_.owned()&&limit_&&limit_->live()&&a::ordinary_stamp(owner_.get(),path_,now)&&now==stamp_;
  }
  bool close()noexcept {
    if(!repeat()){owner_.unknown();return false;}
    return owner_.close();
  }
  std::uint64_t calls()const noexcept{return calls_;}
  std::uint64_t bytes()const noexcept{return bytes_;}
  std::uint64_t native_reads()const noexcept{return native_reads_;}
  void hold()noexcept{owner_.unknown();}
 protected:
  bool allows_writer()const noexcept override{return false;}
 private:
  [[noreturn]]void deny()const{
    owner_.unknown();throw std::runtime_error("B1 cold exact read refused");
  }
  mutable a::ExplicitHandle owner_;
  fs::path path_;
  const Deadline* limit_=nullptr;
  a::Stamp stamp_{};
  mutable std::uint64_t calls_=0,bytes_=0,native_reads_=0;
};

inline bool cold_verify(const std::shared_ptr<ColdInput>& cold,const TransferOutputSeal& terminal){
  if(!cold||!cold->repeat())return false;
  DigestBuilder raw,logical;w::Sha256 independent_sha;
  if(!independent_sha.start())return false;
  std::vector<std::byte> buffer(65536);
  const auto length=cold->extent();
  if(length!=terminal.file.extent)return false;
  for(std::uint64_t at=0;at<length;){
    const auto n=static_cast<std::size_t>((std::min)(length-at,std::uint64_t{buffer.size()}));
    auto chunk=std::span(buffer).first(n);cold->read_exact(at,chunk);raw.add(chunk);at+=n;
  }
  if(raw.finish()!=terminal.raw)return false;
  {
    auto objects=PagedObjectStoreSnapshot::open(cold,limits);
    objects.verify_all();const auto mirror=objects.info();
    const auto& accepted=terminal.checkpoint.accepted;
    if(!mirror.mirrored_payloads||mirror.degraded_roots||mirror.degraded_metadata||
        mirror.degraded_payloads||mirror.generation!=accepted.generation)return false;
    const auto image=NativeFilesystemSnapshot::open(std::move(objects));
    image.verify_all();const auto info=image.storage_info();
    if(image.identity()!=accepted.image||image.sequence()!=accepted.sequence||
        image.image_storage().kind!=NativeImageKind::indexed_paged||image.needs_session_recovery()||
        info.generation!=accepted.generation||info.checkpoint_generation!=accepted.generation-1||
        !info.replicated_checkpoint||info.degraded_root||info.degraded_checkpoint)return false;
    const auto root=image.stat("");
    if(!root.directory||!root.inode)return false;
    const auto listed=image.list_inode_page(root.inode,{},2);
    const auto file=image.stat(FixedFileCarrier::seed_file_name);
    if(listed.next||listed.entries.size()!=1||listed.entries.front().path!=FixedFileCarrier::seed_file_name||
        listed.entries.front().inode!=accepted.inode||listed.entries.front().directory||file.directory||
        file.inode!=accepted.inode||file.path!=FixedFileCarrier::seed_file_name||file.logical_bytes!=data_bytes+512)return false;
    for(std::uint64_t at=0;at<data_bytes;){
      const auto n=static_cast<std::uint32_t>((std::min)(std::uint64_t{FixedFileCarrier::seed_piece_bytes},data_bytes-at));
      const auto chunk=image.read(FixedFileCarrier::seed_file_name,at,n);
      if(chunk.size()!=n)return false;
      for(std::size_t i=0;i<chunk.size();++i)if(chunk[i]!=model_byte(at+i,true))return false;
      logical.add(chunk);if(!sha_add(independent_sha,chunk))return false;at+=n;
    }
    const auto tail=image.read(FixedFileCarrier::seed_file_name,data_bytes,512);
    if(!std::ranges::equal(tail,accepted.trailer)||!std::ranges::equal(tail,footer()))return false;
    logical.add(tail);if(!sha_add(independent_sha,tail))return false;
  }
  Digest actual_sha{};
  return independent_sha.finish(actual_sha)&&actual_sha==neutral_final_sha256&&
      cold->repeat()&&logical.finish()==terminal.checkpoint.logical&&
      terminal.checkpoint.logical==model_digest(true);
}

} // namespace flitzfs::detail::h10_b1
