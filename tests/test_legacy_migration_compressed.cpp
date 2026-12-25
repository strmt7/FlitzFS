// Bounded old-format codec continuity, independent selected-record audit.
// Only controlled RAM-backed legacy flat/paged sources and same-format copies.
// No provider, device, timing, native mount, or product-format change.
#include "native_legacy_migration_fixture.hpp"
#include "native_legacy_migration_indexed_fixture.hpp"
#include "native_security_fixture.hpp"
#include "paged_physical_inspection.hpp"
#include "record_digest.hpp"
#include "store_codec.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace flitzfs;
namespace {
using namespace native_fixture::legacy_migration;
using Digest=detail::Digest;
using Segment=std::pair<std::uint64_t,std::uint64_t>;
constexpr std::size_t block_bytes=kNativeExtentBytes;
static_assert(block_bytes==65536 && kStoreCommitUnit==65536);
constexpr std::size_t panel_bytes=4*block_bytes+23;
constexpr std::array<std::uint64_t,4> block_numbers{0,1,2,4};
constexpr StoreCompressionOptions automatic_codec{StoreCompressionMode::automatic,6,true,false};
constexpr std::string_view panel_path="top/panel";

template<class Range> std::string hex(const Range& bytes) {
  constexpr char digits[]="0123456789abcdef";
  std::string result;
  result.reserve(bytes.size()*2);
  for(const auto b:bytes) {
    const auto value=std::to_integer<unsigned>(b);
    result.push_back(digits[value>>4]);result.push_back(digits[value&15U]);
  }
  return result;
}
std::span<const std::byte> part(std::span<const std::byte> bytes,std::uint64_t at,std::uint64_t size) {
  require(at<=bytes.size() && size<=bytes.size()-at);
  return bytes.subspan(static_cast<std::size_t>(at),static_cast<std::size_t>(size));
}
template<std::size_t N> std::array<std::byte,N> field(std::span<const std::byte> bytes,std::size_t at) {
  const auto checked=part(bytes,at,N);std::array<std::byte,N> result{};
  std::copy(checked.begin(),checked.end(),result.begin());return result;
}
bool zero(std::span<const std::byte> bytes) {
  return std::all_of(bytes.begin(),bytes.end(),[](std::byte b){return b==std::byte{0};});
}
bool magic(std::span<const std::byte> bytes,std::string_view expected) {
  return bytes.size()>=expected.size() &&
      std::equal(expected.begin(),expected.end(),bytes.begin(),[](char a,std::byte b){
        return static_cast<unsigned char>(a)==std::to_integer<unsigned char>(b);
      });
}
void nonoverlap(std::vector<Segment> ranges) {
  require(!ranges.empty());std::sort(ranges.begin(),ranges.end());
  for(std::size_t i=0;i<ranges.size();++i) {
    require(ranges[i].first<ranges[i].second);
    if(i)require(ranges[i-1].second<=ranges[i].first);
  }
}
std::size_t minimum_period(std::span<const std::byte> bytes) {
  require(!bytes.empty());std::vector<std::size_t> prefix(bytes.size());
  for(std::size_t i=1;i<bytes.size();++i) {
    auto j=prefix[i-1];
    while(j && bytes[i]!=bytes[j])j=prefix[j-1];
    if(bytes[i]==bytes[j])++j;
    prefix[i]=j;
  }
  return bytes.size()-prefix.back();
}
struct Panel {
  std::array<Bytes,4> blocks;
  Bytes logical;
};
Panel authored_panel() {
  const auto dictionary=native_fixture::data(4096,2501);
  Panel result{{Bytes(block_bytes),native_fixture::data(block_bytes,2502),
      Bytes(block_bytes,std::byte{0xa7}),native_fixture::data(23,2503)},Bytes(panel_bytes)};
  auto& structured=result.blocks[0];
  for(std::size_t i=0;i<16;++i) {
    const auto at=i*4096;std::copy(dictionary.begin(),dictionary.end(),
        structured.begin()+static_cast<std::ptrdiff_t>(at));
    const auto tag=0x46534c5000000000ULL+static_cast<std::uint64_t>(i);
    for(unsigned j=0;j<8;++j)structured[at+j]=static_cast<std::byte>((tag>>(j*8))&255U);
  }
  require(minimum_period(structured)==block_bytes && minimum_period(result.blocks[1])==block_bytes);
  require(result.blocks[1].front()==std::byte{60} && result.blocks[1].back()==std::byte{207} &&
      result.blocks[3].front()==std::byte{48} && result.blocks[3].back()==std::byte{201});
  for(std::size_t i=0;i<block_numbers.size();++i) {
    const auto at=static_cast<std::size_t>(block_numbers[i]*block_bytes);
    const auto& input=result.blocks[i];require(at<=result.logical.size() && input.size()<=result.logical.size()-at);
    std::copy(input.begin(),input.end(),result.logical.begin()+static_cast<std::ptrdiff_t>(at));
  }
  require(zero(part(result.logical,3*block_bytes,block_bytes)));
  return result;
}
Bytes padded(std::span<const std::byte> input) {
  require(!input.empty() && input.size()<=block_bytes && !zero(input));
  Bytes r(input.begin(),input.end());r.resize(block_bytes);return r;
}

struct WireRecord {
  std::uint32_t codec=0;
  Bytes frame;
  std::span<const std::byte> encoded() const {return std::span<const std::byte>(frame).subspan(128);}
};
WireRecord checked_data_parts(std::span<const std::byte> frame,const StoreIdentity& identity,
    const StoreObjectInfo& info,std::span<const std::byte> expected_decoded,bool automatic) {
  require(frame.size()==128ULL+info.stored_payload_bytes);
  const auto header=frame.first(128),payload=frame.subspan(128);
  const auto codec_code=little(header,12,4),logical=little(header,32,4),stored=little(header,36,4);
  require(magic(header,"FLTXDAT1") && little(header,8,4)==1 && codec_code<=3 &&
      (automatic || codec_code==0) && little(header,16,8)==info.id &&
      little(header,24,8)==info.generation &&
      logical==info.logical_bytes && logical==expected_decoded.size() &&
      stored==info.stored_payload_bytes && stored==payload.size() && stored<=logical &&
      field<16>(header,40)==identity &&
      detail::record_digest(header.first(96),payload)==field<32>(header,96));
  const auto decoded=expected_decoded;
  if(codec_code==0) {
    require(stored==logical && zero(header.subspan(56,40)) &&
        std::equal(decoded.begin(),decoded.end(),payload.begin(),payload.end()));
  }else{
    require(zero(header.subspan(88,8)) && detail::record_digest(decoded)==field<32>(header,56) &&
        stored<logical);
    if(codec_code==2)require(logical && !stored && zero(decoded));
    else if(codec_code==3) {
      require(stored && stored<=4096);
      for(std::size_t i=0;i<decoded.size();++i)require(decoded[i]==payload[i%payload.size()]);
    }else{
      require(codec_code==1 && stored>=4 && stored+16<=logical &&
          payload[0]==std::byte{0x28} && payload[1]==std::byte{0xb5} &&
          payload[2]==std::byte{0x2f} && payload[3]==std::byte{0xfd});
    }
  }
  return {static_cast<std::uint32_t>(codec_code),Bytes(frame.begin(),frame.end())};
}
WireRecord checked_data(std::span<const std::byte> frame,const RawAudit& audit,const Record& original,
    bool automatic) {
  return checked_data_parts(frame,audit.identity,original.info,original.bytes,automatic);
}
struct EncodedAudit {
  std::map<std::uint64_t,WireRecord> records;
  std::array<std::uint64_t,4> codecs{};
  std::uint64_t stored_one=0,selected_segments=0,metadata_records=0;
};
void add_encoded(EncodedAudit& result,std::uint64_t key,WireRecord record) {
  require(key && record.codec<result.codecs.size());
  ++result.codecs[record.codec];result.stored_one+=record.encoded().size();
  require(result.records.emplace(key,std::move(record)).second);
}
struct FlatRoot {
  std::uint64_t generation,checkpoint,physical,index,peer,length,count;
  Digest digest;
  StoreIdentity identity;
  std::uint64_t logical;
};
// Genuine raw selected metadata can be decoded without asking the stock flat
// snapshot to open: its open() always verifies every reachable data payload.
FlatRoot decode_flat_root(std::span<const std::byte> all,unsigned slot) {
  require(slot<2);
  const auto root=part(all,static_cast<std::uint64_t>(slot)*kStoreCommitUnit,4096);
  require(magic(root,"FLTXR001") && little(root,8,4)==2 && little(root,12,4)==slot &&
      zero(root.subspan(112,4096-32-112)) &&
      detail::record_digest(root.first(4096-32))==field<32>(root,4096-32));
  FlatRoot r{little(root,16,8),little(root,104,8),little(root,24,8),little(root,32,8),
      little(root,96,8),little(root,40,4),little(root,44,4),field<32>(root,64),field<16>(root,48),0};
  require(r.identity!=StoreIdentity{} && r.checkpoint>0 && r.checkpoint<0xffffffffffffffffULL &&
      (r.generation==r.checkpoint || r.generation==r.checkpoint+1) &&
      r.generation%2==slot && r.physical<=all.size() &&
      r.count>0 && r.count<=64 && r.length==64+r.count*64 && r.length<=kStoreCommitUnit);
  const auto low=(std::min)(r.index,r.peer),high=(std::max)(r.index,r.peer);
  require(low>=2*kStoreCommitUnit && low%kStoreCommitUnit==0 && high%kStoreCommitUnit==0 &&
      high<=r.physical && high-low==kStoreCommitUnit && r.physical-high==kStoreCommitUnit &&
      r.index==(r.generation==r.checkpoint?low:high));
  const auto index=part(all,r.index,r.length);
  require(detail::record_digest(index)==r.digest && magic(index,"FLTXIDX1") &&
      little(index,8,4)==1 && little(index,12,4)==r.count && little(index,16,8)==r.generation &&
      field<16>(index,32)==r.identity && zero(index.subspan(48,16)));
  r.logical=little(index,24,8);return r;
}
template<class Selection>
FlatRoot checked_flat_root(std::span<const std::byte> all,unsigned slot,const Selection& selected) {
  const auto r=decode_flat_root(all,slot);
  require(r.identity==selected.identity && r.checkpoint==selected.checkpoint &&
      r.physical==selected.physical && r.count==selected.records.size() && r.logical==selected.logical);
  return r;
}
FlatRoot selected_flat_pair(std::span<const std::byte> all,const FlatRoot& a,const FlatRoot& b) {
  require(a.generation!=b.generation && a.checkpoint==b.checkpoint &&
      (std::max)(a.generation,b.generation)==a.checkpoint+1 &&
      a.identity==b.identity && a.physical==b.physical && a.logical==b.logical &&
      a.index==b.peer && a.peer==b.index && a.length==b.length && a.count==b.count);
  const auto ax=part(all,a.index,a.length),bx=part(all,b.index,b.length);
  Bytes norm_a(ax.begin(),ax.end()),norm_b(bx.begin(),bx.end());
  std::fill_n(norm_a.begin()+16,8,std::byte{0});std::fill_n(norm_b.begin()+16,8,std::byte{0});
  require(norm_a==norm_b);
  return a.generation>b.generation?a:b;
}
// Actual selected metadata and physical frames are distinct from a fully decoded
// RawAudit. Only the original full-audit path calls verify_all at this seam.
const StoreObjectInfo& entry_info(const Record& record) {return record.info;}
const StoreObjectInfo& entry_info(const StoreObjectInfo& info) {return info;}
struct PhysicalFrame {
  Bytes frame;
  std::vector<Segment> primary,peer; // checked half-open actual ranges
};
struct PhysicalFrames {
  std::map<std::uint64_t,PhysicalFrame> records;
  std::uint64_t stored_one=0,selected_segments=0,metadata_records=0;
};
template<class Selection>
PhysicalFrames flat_physical(const Ram& backing,const Selection& raw) {
  require(backing.durable_matches_live() && backing.extent()<=image_cap);
  const auto all=std::span<const std::byte>(backing.stable);
  const auto a=checked_flat_root(all,0,raw),b=checked_flat_root(all,1,raw);
  const auto selected=selected_flat_pair(all,a,b);
  require(selected.generation==raw.generation && raw.generation==raw.checkpoint+1);
  const auto entries=part(all,selected.index,selected.length);
  const auto data_end=(std::min)(selected.index,selected.peer);
  PhysicalFrames result;std::uint64_t previous=0;std::vector<Segment> ranges;
  for(std::size_t i=0;i<selected.count;++i) {
    const auto row=entries.subspan(64+i*64,64);
    const auto key=little(row,0,8),generation=little(row,8,8),offset=little(row,16,8),
        logical=little(row,24,4),framed=little(row,28,4);
    require(key>previous && raw.records.contains(key) && offset>=2*kStoreCommitUnit &&
        offset<=data_end && framed>=128 && framed<=data_end-offset);
    previous=key;const auto& info=entry_info(raw.records.at(key));
    require(generation==info.generation && logical==info.logical_bytes &&
        framed==128ULL+info.stored_payload_bytes);
    const auto bytes=part(all,offset,framed);
    require(field<32>(row,32)==field<32>(bytes,96));
    const Segment range{offset,offset+framed};
    require(result.records.emplace(key,PhysicalFrame{
        Bytes(bytes.begin(),bytes.end()),{range},{}}).second);
    result.stored_one+=framed-128;
    ranges.push_back(range);++result.selected_segments;
  }
  nonoverlap(std::move(ranges));
  require(result.records.size()==raw.records.size() && result.stored_one==raw.stored);
  return result;
}
template<class Selection>
PhysicalFrames paged_physical(const std::shared_ptr<Ram>& backing,const Selection& raw,bool verify_payloads) {
  require(backing->durable_matches_live() && backing->extent()<=image_cap);
  const auto all=std::span<const std::byte>(backing->stable);
  const auto snapshot=PagedObjectStoreSnapshot::open(backing,limits);
  if(verify_payloads)snapshot.verify_all();
  const auto info=snapshot.info();
  require(info.mirrored_payloads && !info.degraded_roots && !info.degraded_metadata &&
      (!verify_payloads || !info.degraded_payloads) && snapshot.identity()==raw.identity &&
      info.generation==raw.generation && info.checkpoint_generation==raw.checkpoint &&
      info.physical_end==raw.physical && info.objects==raw.records.size() &&
      info.logical_bytes==raw.logical && info.stored_payload_bytes==raw.stored);
  PhysicalFrames result;std::vector<Segment> ranges;
  const auto layout=detail::PagedPhysicalInspection::visit(snapshot,[&](const detail::PagedPhysicalRecord& record){
    require(record.primary && record.peer && record.primary!=record.peer &&
        record.stored_bytes<=kStoreMaxObjectBytes &&
        (record.object_id?record.header_bytes==128:record.header_bytes==0));
    const auto total=std::uint64_t{record.header_bytes}+record.stored_bytes;
    require(total && total<=image_cap);
    Bytes copies;require(total<=image_cap/2);copies.reserve(static_cast<std::size_t>(2*total));
    std::vector<Segment> primary_ranges,peer_ranges;
    bool first=true,peer_first=false;
    detail::PagedPhysicalInspection::visit_record_ranges(record,[&](std::uint64_t at,std::uint64_t size){
      require(size && at<=raw.physical && size<=raw.physical-at && copies.size()<=2*total &&
          size<=2*total-copies.size());
      if(first){require(at==record.primary);first=false;}
      if(copies.size()==total){require(at==record.peer);peer_first=true;}
      else if(copies.size()<total)require(size<=total-copies.size());
      const Segment range{at,at+size};
      (copies.size()<total?primary_ranges:peer_ranges).push_back(range);
      const auto bytes=part(all,at,size);copies.insert(copies.end(),bytes.begin(),bytes.end());
      ranges.push_back(range);++result.selected_segments;
    });
    require(!first && peer_first && copies.size()==2*total);
    const auto first_copy=part(copies,0,total),peer_copy=part(copies,total,total);
    require(std::equal(first_copy.begin(),first_copy.end(),peer_copy.begin(),peer_copy.end()));
    if(!record.object_id){++result.metadata_records;return;}
    const auto& object=entry_info(raw.records.at(record.object_id));
    require(record.stored_bytes==object.stored_payload_bytes);
    require(result.records.emplace(record.object_id,PhysicalFrame{
        Bytes(first_copy.begin(),first_copy.end()),std::move(primary_ranges),std::move(peer_ranges)}).second);
    result.stored_one+=record.stored_bytes;
  });
  require(layout.end==raw.physical && layout.root_region_bytes>0 && layout.root_region_bytes<=layout.end);
  for(const auto& range:ranges)require(range.first>=layout.root_region_bytes && range.second<=layout.end);
  nonoverlap(std::move(ranges));
  require(result.metadata_records && result.records.size()==raw.records.size() &&
      result.stored_one*2==raw.stored);
  return result;
}
EncodedAudit decoded_frames(const PhysicalFrames& physical,const RawAudit& raw,bool automatic) {
  EncodedAudit result;
  result.selected_segments=physical.selected_segments;result.metadata_records=physical.metadata_records;
  for(const auto& [key,record]:physical.records)
    add_encoded(result,key,checked_data(record.frame,raw,raw.records.at(key),automatic));
  require(result.stored_one==physical.stored_one && result.records.size()==raw.records.size());
  return result;
}
EncodedAudit flat_encoded(const Ram& backing,const RawAudit& raw,bool automatic) {
  return decoded_frames(flat_physical(backing,raw),raw,automatic);
}
EncodedAudit paged_encoded(const std::shared_ptr<Ram>& backing,const RawAudit& raw,bool automatic) {
  return decoded_frames(paged_physical(backing,raw,true),raw,automatic);
}
EncodedAudit encoded_audit(const std::shared_ptr<Ram>& b,NativeImageStorage storage,const RawAudit& raw,
    bool automatic) {
  if(storage.kind==NativeImageKind::flat)return flat_encoded(*b,raw,automatic);
  require((storage.kind==NativeImageKind::paged || storage.kind==NativeImageKind::indexed_paged) &&
      storage.maximum_physical_bytes==limits.maximum_physical_bytes);
  return paged_encoded(b,raw,automatic);
}
struct Seed {
  Rows expected;
  NativeVolumeSelection floor;
  NativeAllocationUsage usage;
  NativeWorkloadInfo workload;
  StoreCommitInfo measured;
  std::uint64_t sequence=0,retired=0;
};
Seed seed(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,StoreIdentity volume,
    StoreIdentity own_image,NativeImageStorage storage,StoreCompressionOptions policy,const Panel& panel) {
  const NativeBasicMetadata root_basic{11,12,13,0,0x10},dir_basic{21,22,23,24,0x10},
      panel_basic{31,32,33,0,0x20},empty_basic{41,42,43,44,0};
  const auto root_sd=native_security_fixture::descriptor(1),dir_sd=native_security_fixture::descriptor(2),
      panel_sd=native_security_fixture::descriptor(3);
  const std::uint64_t reserved_bytes=5*block_bytes;
  auto fs=storage.kind==NativeImageKind::flat?
      NativeFileSession::create_volume(h,volume,b,own_image,policy,{},NativeDispositionPolicy::windows_global,
        NativeVolumeRootMetadata{root_basic,root_sd}):
      NativeFileSession::create_paged_volume(h,volume,b,own_image,limits,policy,NativeDispositionPolicy::windows_global,
        NativeVolumeRootMetadata{root_basic,root_sd});
  Seed known;known.floor=fs.volume_info().selection;require(known.floor.storage==storage);
  (void)fs.create_entry("top",true,dir_basic,dir_sd);
  const NativePreparedCreateOptions prepared{{true,true,true},{true},{true,true},{false}};
  const NativeSessionCreateOptions ordinary{{true,true,true},{true},{true,true},false};
  const auto opened=fs.create_prepared_storage(panel_path,false,panel_basic,panel_sd,
      std::optional<std::uint64_t>{reserved_bytes},prepared);
  fs.adopt_prepared(opened.handle);
  for(std::size_t i=0;i<block_numbers.size();++i)
    require(fs.write_storage_result(opened.handle,block_numbers[i]*block_bytes,panel.blocks[i]).bytes==
        panel.blocks[i].size());
  (void)fs.set_basic_metadata(opened.handle,panel_basic);
  fs.cleanup(opened.handle,false);fs.close(opened.handle);
  (void)fs.create_entry("top/empty",false,empty_basic,dir_sd);
  const auto retired=fs.create_open("retire",false,empty_basic,root_sd,ordinary);
  known.retired=retired.info.inode;fs.set_delete(retired.handle,true);
  fs.cleanup(retired.handle,true);fs.close(retired.handle);
  known.sequence=fs.flush().sequence;
  const auto stats=fs.stats();
  require(!stats.fenced && !stats.contexts && !stats.cleaned && !stats.delete_requests &&
      !stats.latched_inodes && !fs.retirement_pending() && fs.volume_info().selection==known.floor);
  const auto snap=fs.snapshot();
  require(healthy(snap) && snap.image_storage()==storage && snap.identity()==own_image &&
      snap.sequence()==known.sequence && known.sequence>known.floor.namespace_sequence);
  known.usage=snap.allocation_usage();known.workload=snap.workload_info();known.measured=snap.storage_info();
  auto add=[&](std::string path,bool directory,std::optional<NativeBasicMetadata> basic,
      std::optional<NativeSecurityDescriptor> sd,std::optional<std::uint64_t> reserve,Bytes data){
    const auto file=snap.stat(path);
    require(file.path==path && file.directory==directory && file.logical_bytes==data.size() &&
        file.inode<known.retired && known.expected.emplace(path,
          Expected{file,basic,std::move(sd),reserve,std::move(data)}).second);
  };
  add("",true,root_basic,root_sd,{},{});add("top",true,dir_basic,dir_sd,{},{});
  add(std::string(panel_path),false,panel_basic,panel_sd,reserved_bytes,panel.logical);
  add("top/empty",false,empty_basic,dir_sd,{},{});
  rows(snap,known.expected,known.sequence);
  require(known.expected.size()==4 && known.retired==5 && known.usage.live_extents==4 &&
      h->durable_matches_live() && b->durable_matches_live());
  reject_native([&]{(void)snap.stat("retire");},Code::not_found);
  return known;
}

struct NamespaceWire {
  std::uint64_t format=0,wire=0,sequence=0,next_inode=0;
  NativeWorkloadInfo workload;
  std::map<std::uint64_t,std::uint64_t> panel_objects;
};
NamespaceWire checked_namespace(const RawAudit& raw,const Seed& known,NativeImageStorage storage,
    const Panel& panel) {
  const auto& root=raw.records.at(1).bytes;
  require(root.size()>=64 && root.size()<=kNativeExtentBytes);
  const auto wire=little(root,8,4);
  if(storage.kind==NativeImageKind::flat) {
    require(wire>=5 && wire<=7 && magic(root,std::string("FLTXNS0")+static_cast<char>('0'+wire)));
  }else require(storage.kind==NativeImageKind::paged && wire==3 && root.size()==64 && magic(root,"FLTXPN01"));
  const auto format=storage.kind==NativeImageKind::flat?wire:7;
  NamespaceWire result{format,wire,little(root,16,8),little(root,24,8),
      {format>=6,format>=6?little(root,56,8):0},{}};
  require(result.sequence==known.sequence && result.next_inode==known.retired+1 &&
      little(root,12,4)==known.expected.size() && little(root,36,4)==4 &&
      little(root,32,4)==kNativeExtentBytes && field<16>(root,40)==raw.identity &&
      result.workload==known.workload);
  std::map<std::uint64_t,const Expected*> by_id;
  for(const auto& [path,row]:known.expected)require(path==row.file.path && by_id.emplace(row.file.inode,&row).second);
  std::set<std::uint64_t> inode_seen,objects{1};
  const auto frame=[&](std::span<const std::byte> node)->std::size_t{
    constexpr std::size_t fixed=104;
    require(node.size()>=fixed);
    const auto inode=little(node,0,8),name_bytes=little(node,48,2),extent_count=little(node,50,2),
        security_bytes=little(node,88,4);
    require(name_bytes<=node.size()-fixed && security_bytes<=node.size()-fixed-name_bytes &&
        extent_count<=(node.size()-fixed-name_bytes-security_bytes)/16 &&
        inode_seen.insert(inode).second);
    const auto& row=*by_id.at(inode);
    const auto name=std::string(reinterpret_cast<const char*>(node.data()+fixed),static_cast<std::size_t>(name_bytes));
    const auto pos=row.file.path.find_last_of('/');
    const auto leaf=pos==std::string::npos?row.file.path:row.file.path.substr(pos+1);
    const std::uint64_t flags=(row.basic?4U:0U)|(row.sd?8U:0U)|(row.reserve?16U:0U);
    require(name==leaf && little(node,8,8)==row.file.parent && little(node,16,4)==(row.file.directory?1U:2U) &&
        little(node,20,4)==flags && little(node,24,8)==row.file.logical_bytes &&
        little(node,32,8)==row.file.created_sequence && little(node,40,8)==row.file.modified_sequence &&
        little(node,96,8)==row.reserve.value_or(0));
    if(row.basic)require(little(node,52,4)==row.basic->attributes && little(node,56,8)==row.basic->creation_time &&
        little(node,64,8)==row.basic->last_access_time && little(node,72,8)==row.basic->last_write_time &&
        little(node,80,8)==row.basic->change_time);
    const auto sd_at=fixed+static_cast<std::size_t>(name_bytes);
    if(row.sd)require(security_bytes==row.sd->size() &&
        std::equal(row.sd->begin(),row.sd->end(),node.begin()+static_cast<std::ptrdiff_t>(sd_at)));
    else require(!security_bytes);
    auto at=sd_at+static_cast<std::size_t>(security_bytes);
    const bool is_panel=row.file.path==panel_path;
    require(extent_count==(is_panel?block_numbers.size():0));
    for(std::size_t i=0;i<extent_count;++i) {
      const auto block=little(node,at,8),key=little(node,at+8,8);
      require(block==block_numbers[i] && key>1 && objects.insert(key).second &&
          raw.records.at(key).bytes==padded(panel.blocks[i]) &&
          result.panel_objects.emplace(block,key).second);
      at+=16;
    }
    return at;
  };
  if(storage.kind==NativeImageKind::flat) {
    std::size_t at=64;
    for(std::size_t i=0;i<known.expected.size();++i){require(at<root.size());at+=frame(std::span(root).subspan(at));}
    require(at==root.size());
  }else{
    for(const auto& [inode,row]:by_id) {
      const auto key=(1ULL<<63)|inode;
      const auto& body=raw.records.at(key).bytes;
      require(objects.insert(key).second && little(body,0,8)==row->file.inode && frame(body)==body.size());
    }
    // Wire-3 legacy paged namespaces additionally own a separately keyed
    // canonical directory-name record for each directory (not indexed-paged).
    std::size_t directories=0;
    for(const auto& [inode,row]:by_id)if(row->file.directory) {
      ++directories;
      const auto key=(1ULL<<62)|inode;
      const auto& body=raw.records.at(key).bytes;
      std::map<std::string,std::uint64_t> children;
      for(const auto& [child_id,child]:by_id)if(child_id!=inode && child->file.parent==inode) {
        const auto pos=child->file.path.find_last_of('/');
        const auto leaf=pos==std::string::npos?child->file.path:child->file.path.substr(pos+1);
        require(!leaf.empty() && children.emplace(leaf,child_id).second);
      }
      require(objects.insert(key).second && body.size()>=24 && body.size()<=kNativeExtentBytes &&
          magic(body,"FLTXDN01") && little(body,8,4)==1 && little(body,12,4)==children.size() &&
          little(body,16,8)==inode);
      std::size_t at=24;
      for(const auto& [leaf,child_id]:children) {
        require(at<=body.size() && body.size()-at>=12);
        const auto len=little(body,at+8,2);
        require(len==leaf.size() && len<=body.size()-at-12 &&
            little(body,at,8)==child_id && little(body,at+10,2)==0);
        const std::string_view actual(reinterpret_cast<const char*>(body.data()+at+12),
            static_cast<std::size_t>(len));
        require(actual==leaf);at+=12+static_cast<std::size_t>(len);
      }
      require(at==body.size());
    }
    require(directories==2);
  }
  require(inode_seen.size()==known.expected.size() && objects.size()==raw.records.size() &&
      result.panel_objects.size()==block_numbers.size() && !result.panel_objects.contains(3));
  return result;
}

struct Cold {
  RawAudit raw;
  EncodedAudit encoded;
  NamespaceWire names;
  Bytes panel;
  std::uint64_t image_reads=0,image_read_bytes=0,head_reads=0,head_read_bytes=0;
};
Cold audit(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,const NativeVolumeSelection& selected,
    const Seed& known,const Panel& panel,bool automatic,bool original) {
  const Preserved before_h(*h),before_b(*b);
  const auto current=read_head(h,b,selected.volume_identity,selected.image_identity);
  const auto info=current.info();const auto& fs=current.filesystem();
  require(!info.degraded && info.selection==selected && selected.epoch==1 &&
      selected.placement==NativeVolumePlacement::external && selected.parent_identity==StoreIdentity{} &&
      !selected.parent_checkpoint && !selected.sealed_range && fs.sequence()==known.sequence &&
      selected.namespace_sequence<=fs.sequence() && selected.minimum_checkpoint<=fs.storage_info().checkpoint_generation &&
      fs.image_storage()==selected.storage && fs.identity()==selected.image_identity &&
      same_usage(fs.allocation_usage(),known.usage) && fs.workload_info()==known.workload && healthy(fs));
  if(original)require(selected==known.floor && same_store(fs.storage_info(),known.measured));
  else require(selected.namespace_sequence==fs.sequence() &&
      selected.minimum_checkpoint==fs.storage_info().checkpoint_generation);
  rows(fs,known.expected,known.sequence);
  auto raw=raw_audit(b,selected.storage);join(fs,raw);
  auto encoded=encoded_audit(b,selected.storage,raw,automatic);
  auto names=checked_namespace(raw,known,selected.storage,panel);
  const auto structured=names.panel_objects.at(0),uniform=names.panel_objects.at(2);
  if(automatic) {
    require(encoded.records.at(structured).codec==1);
    require(encoded.records.at(uniform).codec==3 &&
        encoded.records.at(uniform).encoded().size()==1 &&
        encoded.records.at(uniform).encoded().front()==std::byte{0xa7});
  }else require(encoded.codecs[0]==raw.records.size());
  auto observed=fs.read(panel_path,0,static_cast<std::uint32_t>(panel_bytes+1));
  require(observed==panel.logical && fs.read_inode(known.expected.at(std::string(panel_path)).file.inode,
      panel_bytes,1).empty());
  before_h.check(*h,true);before_b.check(*b,true);
  return {std::move(raw),std::move(encoded),std::move(names),std::move(observed),
      b->read_calls-before_b.read_calls,b->read_bytes-before_b.read_bytes,
      h->read_calls-before_h.read_calls,h->read_bytes-before_h.read_bytes};
}
NativeVolumeSelection publish(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,
    NativeImageStorage storage,StoreIdentity volume,StoreIdentity own_image,std::uint64_t seq) {
  require(!h->extent() && !h->calls && b->durable_matches_live());
  const auto snap=NativeFilesystemSnapshot::open_image(b,storage);
  require(healthy(snap) && snap.sequence()==seq && snap.identity()==own_image);
  const auto calls=b->calls,writes=b->writes,flushes=b->flushes;
  NativeVolumeSelection selected;
  {
    auto owner=NativeVolumeHeadWriter::create(h,volume,snap,NativeVolumePlacement::external,NativeVolumeHeadLayout::legacy);
    const auto info=owner.info();selected=info.selection;require(!info.degraded);
  }
  require(selected.volume_identity==volume && selected.image_identity==own_image && selected.storage==storage &&
      selected.epoch==1 && selected.placement==NativeVolumePlacement::external && !selected.sealed_range &&
      selected.parent_identity==StoreIdentity{} && !selected.parent_checkpoint &&
      selected.namespace_sequence==seq && selected.minimum_checkpoint==snap.storage_info().checkpoint_generation &&
      b->calls==calls+1 && b->writes==writes && b->flushes==flushes+1 &&
      h->extent()==kVolumeHeadBytes && h->writes && h->flushes &&
      h->durable_matches_live() && b->durable_matches_live());
  return selected;
}
void verify_compact(const Cold& before,const Cold& after,NativeImageStorage storage) {
  const auto& old=before.raw;const auto& fresh=after.raw;
  require(old.identity!=fresh.identity && fresh.checkpoint==old.generation+1 &&
      fresh.generation==old.generation+2 && old.records.size()==fresh.records.size() &&
      old.logical==fresh.logical && before.names.format==after.names.format &&
      before.names.wire==after.names.wire && before.names.sequence==after.names.sequence &&
      before.names.next_inode==after.names.next_inode && before.names.workload==after.names.workload &&
      before.names.panel_objects==after.names.panel_objects && before.panel==after.panel);
  for(const auto& [key,record]:old.records) {
    const auto& next=fresh.records.at(key);
    auto expected=record.bytes;
    if(key==1)std::copy(fresh.identity.begin(),fresh.identity.end(),expected.begin()+40);
    const auto generation=key==1 && storage.kind==NativeImageKind::flat?old.generation+1:record.info.generation;
    require(next.info.id==key && next.info.generation==generation && next.bytes==expected);
    if(key==1)continue;
    const auto& prior_frame=before.encoded.records.at(key);
    const auto& next_frame=after.encoded.records.at(key);
    require(prior_frame.codec==next_frame.codec && next.info.stored_payload_bytes==record.info.stored_payload_bytes);
    auto rebound=prior_frame.frame;
    std::copy(fresh.identity.begin(),fresh.identity.end(),rebound.begin()+40);
    const auto digest=detail::record_digest(std::span(rebound).first(96),std::span(rebound).subspan(128));
    std::copy(digest.begin(),digest.end(),rebound.begin()+96);
    require(rebound==next_frame.frame);
  }
}
void allocator(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,const NativeVolumeSelection& selected,
    const Seed& known,StoreCompressionOptions policy,const Panel& panel) {
  const Preserved prior_h(*h),prior_b(*b);
  const auto clone_h=head(h->stable),clone_b=image(b->stable);
  std::uint64_t sequence=0;
  {
    auto fs=NativeFileSession::resume_volume(clone_h,selected.volume_identity,selected.epoch,
        [&](const StoreIdentity& wanted)->std::shared_ptr<StoreByteIo>{
          return wanted==selected.image_identity?clone_b:nullptr;
        },policy,NativeDispositionPolicy::windows_global);
    rows(fs.snapshot(),known.expected,known.sequence);
    const auto id_next=fs.create_entry("next").created_inodes.at(0);
    require(id_next==known.retired+1 && id_next!=known.retired);
    sequence=fs.flush().sequence;require(sequence>known.sequence && !fs.stats().contexts);
  }
  const auto cold=read_head(head(clone_h->stable),image(clone_b->stable),selected.volume_identity,selected.image_identity);
  const auto& fs=cold.filesystem();
  require(healthy(fs) && fs.sequence()==sequence && fs.stat("next").inode==known.retired+1 &&
      fs.stat(panel_path).inode==known.expected.at(std::string(panel_path)).file.inode &&
      fs.read(panel_path,0,static_cast<std::uint32_t>(panel_bytes+1))==panel.logical);
  reject_native([&]{(void)fs.stat("retire");},Code::not_found);
  prior_h.check(*h,false);prior_b.check(*b,false);
}
const char* kind(NativeImageStorage storage) {
  return storage.kind==NativeImageKind::flat?"flat":"paged";
}
unsigned long long q(std::uint64_t n) {return static_cast<unsigned long long>(n);}
void report(const char* mode,const char* stage,NativeImageStorage storage,const NativeVolumeSelection& selected,
    const Ram& h,const Ram& b,const Cold& cold,const Seed& known) {
  const auto& r=cold.raw;const auto& enc=cold.encoded;
  require(cold.image_reads && cold.image_read_bytes && cold.head_reads && cold.head_read_bytes &&
      h.extent()==kVolumeHeadBytes && r.physical<=b.extent());
  std::printf("CODEC_STAGE %s %s %s format=%llu wire=%llu seq=%llu floor_seq=%llu floor_checkpoint=%llu gen=%llu checkpoint=%llu next=%llu rows=%zu extents=%llu charged=%llu records=%zu logical=%llu stored_one=%llu stored_all=%llu physical=%llu image=%llu head=%llu gross=%llu c0=%llu c1=%llu c2=%llu c3=%llu segments=%llu metadata=%llu writes=%zu flushes=%zu write_bytes=%llu head_writes=%zu head_flushes=%zu head_write_bytes=%llu cold_reads=%llu cold_read_bytes=%llu cold_head_reads=%llu cold_head_read_bytes=%llu\n",
      mode,kind(storage),stage,q(cold.names.format),q(cold.names.wire),q(cold.names.sequence),
      q(selected.namespace_sequence),q(selected.minimum_checkpoint),q(r.generation),q(r.checkpoint),
      q(cold.names.next_inode),known.expected.size(),q(known.usage.live_extents),q(known.usage.charged_extents),
      r.records.size(),q(r.logical),q(enc.stored_one),q(r.stored),q(r.physical),q(b.extent()),q(h.extent()),
      q(b.extent()+h.extent()),q(enc.codecs[0]),q(enc.codecs[1]),q(enc.codecs[2]),q(enc.codecs[3]),
      q(enc.selected_segments),q(enc.metadata_records),b.writes,b.flushes,q(b.write_bytes),
      h.writes,h.flushes,q(h.write_bytes),q(cold.image_reads),q(cold.image_read_bytes),
      q(cold.head_reads),q(cold.head_read_bytes));
  for(const auto& [block,key]:cold.names.panel_objects) {
    const auto& decoded=r.records.at(key);const auto& encoded=enc.records.at(key);
    const auto body=hex(detail::record_digest(decoded.bytes)),
        payload=hex(detail::record_digest(encoded.encoded()));
    std::printf("CODEC_BLOCK %s %s %s block=%llu id=%llu gen=%llu logical=%u stored=%u codec=%u decoded=%s encoded=%s\n",
        mode,kind(storage),stage,q(block),q(key),q(decoded.info.generation),
        static_cast<unsigned>(decoded.info.logical_bytes),static_cast<unsigned>(decoded.info.stored_payload_bytes),
        static_cast<unsigned>(encoded.codec),body.c_str(),payload.c_str());
  }
}
Bytes exercise(NativeImageStorage storage,unsigned tag,StoreCompressionOptions policy,const Panel& panel,
    bool automatic) {
  const auto h=head(),b=image(),target_h=head(),target_b=image();
  const auto volume=id(tag),own_image=id(tag+1),target_volume=id(tag+2),target_image=id(tag+3);
  const auto known=seed(h,b,volume,own_image,storage,policy,panel);
  const Preserved original_h(*h),original_b(*b);
  const auto old_h=head(h->stable),old_b=image(b->stable);
  const std::array<std::shared_ptr<Ram>,6> roles{h,b,target_h,target_b,old_h,old_b};
  for(std::size_t i=0;i<roles.size();++i)for(std::size_t j=0;j<i;++j)require(separate(roles[i],roles[j]));
  const Preserved held_h(*old_h),held_b(*old_b);
  const auto source=audit(old_h,old_b,known.floor,known,panel,automatic,true);
  const auto old=read_head(old_h,old_b,volume,own_image);
  {
    // Genuine flat stock compact_replacing requests an ordinary writer
    // lease on this trusted controlled clone. No global immutability claim.
    auto writer=NativeFilesystemWriter::compact(old.filesystem(),target_b,target_image,policy);
    require(writer.flush().sequence==known.sequence);
  }
  require(target_b->durable_matches_live() && target_b->writes && target_b->flushes);
  const auto target=publish(target_h,target_b,storage,target_volume,target_image,known.sequence);
  const Preserved published_h(*target_h),published_b(*target_b);
  const auto detached_h=head(target_h->stable),detached_b=image(target_b->stable);
  require(separate(detached_h,detached_b));
  for(const auto& role:roles)require(separate(detached_h,role) && separate(detached_b,role));
  const auto copied=audit(detached_h,detached_b,target,known,panel,automatic,false);
  verify_compact(source,copied,storage);
  allocator(target_h,target_b,target,known,policy,panel);
  const auto old_again=audit(old_h,old_b,known.floor,known,panel,automatic,true);
  require(same_raw(source.raw,old_again.raw) && source.names.panel_objects==old_again.names.panel_objects &&
      source.encoded.records.size()==old_again.encoded.records.size());
  for(const auto& [key,encoded]:source.encoded.records)
    require(old_again.encoded.records.at(key).frame==encoded.frame);
  held_h.check(*old_h,true);held_b.check(*old_b,true);
  original_h.check(*h,false);original_b.check(*b,false);
  published_h.check(*target_h,false);published_b.check(*target_b,false);
  const char* mode=automatic?"automatic":"raw";
  report(mode,"old",storage,known.floor,*h,*b,source,known);
  report(mode,"compact",storage,target,*target_h,*target_b,copied,known);
  return source.panel;
}
// Separate old-to-indexed conversion cohort: new target records may choose
// different codecs; old-to-compact physical frame continuity is not implied.
constexpr IndexedExtentExpectation panel_geometry{
    4,3ULL*block_bytes+23+4ULL*detail::kIndexedExtentHeaderBytes,5};
static_assert(panel_geometry.frame_bytes==196727);
struct IndexedCold {
  RawAudit raw;
  EncodedAudit encoded;
  IndexedAudit indexed;
  Bytes payload;
  std::uint64_t image_reads=0,image_read_bytes=0,head_reads=0,head_read_bytes=0;
};
IndexedCold indexed_cold(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,
    const NativeVolumeSelection* selected,const Rows& expected,std::uint64_t sequence,
    const Seed& known,StoreIdentity target_id,const Panel& panel,bool automatic) {
  const Preserved before_h(*h),before_b(*b);
  std::optional<NativeVolumeHeadView> volume;
  std::optional<NativeFilesystemSnapshot> direct;
  if(selected) {
    volume.emplace(read_head(h,b,selected->volume_identity,selected->image_identity));
    const auto info=volume->info();
    require(!info.degraded && info.selection==*selected && selected->epoch==1 &&
        selected->placement==NativeVolumePlacement::external && selected->storage==indexed_storage &&
        selected->parent_identity==StoreIdentity{} && !selected->parent_checkpoint &&
        !selected->sealed_range && selected->namespace_sequence==sequence &&
        selected->image_identity==target_id && h->extent()==kVolumeHeadBytes);
  }else{
    require(!h->extent() && !h->calls && !h->read_calls);
    direct.emplace(NativeFilesystemSnapshot::open_image(b,indexed_storage));
  }
  const auto& fs=selected?volume->filesystem():*direct;
  require(healthy(fs) && fs.identity()==target_id && fs.image_storage()==indexed_storage &&
      fs.sequence()==sequence && fs.workload_info()==known.workload &&
      same_usage(fs.allocation_usage(),known.usage));
  if(selected)require(selected->minimum_checkpoint==fs.storage_info().checkpoint_generation);
  rows(fs,expected,sequence);
  reject_native([&]{(void)fs.stat("retire");},Code::not_found);
  auto raw=raw_audit(b,indexed_storage);join(fs,raw);
  auto encoded=encoded_audit(b,indexed_storage,raw,automatic);
  auto indexed=indexed_audit(b,expected,raw,sequence,panel_geometry);
  require(indexed.root.next_inode==known.retired+1 && indexed.root.name_profile==0 &&
      indexed.root.workload==known.workload && indexed.root.charged_extents==known.usage.charged_extents &&
      indexed.root.extents==known.usage.live_extents);
  const auto inode=expected.at(std::string(panel_path)).file.inode;
  require(indexed.extent_objects.size()==block_numbers.size() &&
      !indexed.extent_objects.contains({inode,3}));
  for(std::size_t i=0;i<block_numbers.size();++i) {
    const auto key=indexed.extent_objects.at({inode,block_numbers[i]});
    const auto& body=raw.records.at(key).bytes;
    const auto actual=std::span(body).subspan(detail::kIndexedExtentHeaderBytes);
    require(actual.size()==panel.blocks[i].size() &&
        std::equal(actual.begin(),actual.end(),panel.blocks[i].begin(),panel.blocks[i].end()));
  }
  auto payload=fs.read(panel_path,0,static_cast<std::uint32_t>(panel_bytes+1));
  require(payload==panel.logical && fs.read_inode(inode,panel_bytes,1).empty());
  before_h.check(*h,selected!=nullptr);before_b.check(*b,true);
  return {std::move(raw),std::move(encoded),std::move(indexed),std::move(payload),
      b->read_calls-before_b.read_calls,b->read_bytes-before_b.read_bytes,
      h->read_calls-before_h.read_calls,h->read_bytes-before_h.read_bytes};
}
// Full selected encoded frame and object generation equality is only a
// same-target assertion across metadata-only backfill, not across conversion.
void verify_backfill_extents(const IndexedCold& imported,const IndexedCold& final) {
  require(imported.raw.identity==final.raw.identity &&
      imported.indexed.extent_objects==final.indexed.extent_objects &&
      imported.indexed.extent_frame_bytes==panel_geometry.frame_bytes &&
      final.indexed.extent_frame_bytes==imported.indexed.extent_frame_bytes &&
      imported.payload==final.payload);
  for(const auto& [logical,key]:imported.indexed.extent_objects) {
    const auto& before=imported.raw.records.at(key);
    const auto& after=final.raw.records.at(key);
    require(final.indexed.extent_objects.at(logical)==key &&
        before.info.id==key && after.info.id==key &&
        before.info.generation==after.info.generation &&
        before.info.logical_bytes==after.info.logical_bytes &&
        before.info.stored_payload_bytes==after.info.stored_payload_bytes &&
        before.bytes==after.bytes &&
        imported.encoded.records.at(key).frame==final.encoded.records.at(key).frame);
  }
}
void conversion_report(const char* mode,const char* origin,const char* stage,const char* target_format,
    const NativeVolumeSelection* selected,const Preserved& image_state,const Preserved& head_state,
    const RawAudit& raw,const EncodedAudit& encoded,std::uint64_t format,std::uint64_t legacy_wire,
    std::uint64_t sequence,std::uint64_t next_inode,
    std::uint64_t extent_frames,const std::map<std::uint64_t,std::uint64_t>& blocks,
    std::uint64_t image_reads,std::uint64_t image_read_bytes,std::uint64_t head_reads,std::uint64_t head_read_bytes,
    std::uint64_t shapes) {
  require(blocks.size()==block_numbers.size() && image_reads && image_read_bytes &&
      raw.physical<=image_state.bytes.size() &&
      (selected?(head_state.bytes.size()==kVolumeHeadBytes && head_reads && head_read_bytes):
          (head_state.bytes.empty() && !head_state.calls && !head_reads && !head_read_bytes)));
  std::printf("CONVERT_STAGE %s %s %s target=%s selector=%s format=%llu legacy_wire=%llu seq=%llu floor_seq=%llu floor_checkpoint=%llu gen=%llu checkpoint=%llu next=%llu rows=4 extents=4 charged=5 frames=%llu shapes=%llu records=%zu logical=%llu stored_one=%llu stored_all=%llu physical=%llu image=%zu head=%zu gross=%zu c0=%llu c1=%llu c2=%llu c3=%llu segments=%llu metadata=%llu writes=%zu flushes=%zu write_bytes=%llu head_writes=%zu head_flushes=%zu head_write_bytes=%llu cold_reads=%llu cold_read_bytes=%llu cold_head_reads=%llu cold_head_read_bytes=%llu\n",
      mode,origin,stage,target_format,selected?"bound":"absent",q(format),q(legacy_wire),q(sequence),
      q(selected?selected->namespace_sequence:0),q(selected?selected->minimum_checkpoint:0),
      q(raw.generation),q(raw.checkpoint),q(next_inode),q(extent_frames),q(shapes),
      raw.records.size(),q(raw.logical),q(encoded.stored_one),q(raw.stored),q(raw.physical),
      image_state.bytes.size(),head_state.bytes.size(),image_state.bytes.size()+head_state.bytes.size(),
      q(encoded.codecs[0]),q(encoded.codecs[1]),q(encoded.codecs[2]),q(encoded.codecs[3]),
      q(encoded.selected_segments),q(encoded.metadata_records),image_state.writes,image_state.flushes,
      q(image_state.write_bytes),head_state.writes,head_state.flushes,q(head_state.write_bytes),
      q(image_reads),q(image_read_bytes),q(head_reads),q(head_read_bytes));
  for(const auto& [block,key]:blocks) {
    const auto& record=raw.records.at(key);const auto& frame=encoded.records.at(key);
    const auto decoded=hex(detail::record_digest(record.bytes));
    const auto stored=hex(detail::record_digest(frame.encoded()));
    const auto framed=hex(detail::record_digest(frame.frame));
    std::printf("CONVERT_BLOCK %s %s %s block=%llu id=%llu gen=%llu logical=%u stored=%u codec=%u decoded=%s encoded=%s frame=%s\n",
        mode,origin,stage,q(block),q(key),q(record.info.generation),
        static_cast<unsigned>(record.info.logical_bytes),static_cast<unsigned>(record.info.stored_payload_bytes),
        static_cast<unsigned>(frame.codec),decoded.c_str(),stored.c_str(),framed.c_str());
  }
}
std::map<std::uint64_t,std::uint64_t> panel_keys(const IndexedCold& cold,std::uint64_t inode) {
  std::map<std::uint64_t,std::uint64_t> keys;
  for(const auto& [logical,key]:cold.indexed.extent_objects)
    require(logical.first==inode && keys.emplace(logical.second,key).second);
  return keys;
}
Bytes convert_indexed(NativeImageStorage storage,unsigned tag,StoreCompressionOptions policy,const Panel& panel,
    bool automatic) {
  const auto h=head(),b=image(),target_h=head(),target_b=image(),rejected_target=image();
  const auto volume=id(tag),own_image=id(tag+1),target_volume=id(tag+2),target_image=id(tag+3);
  const auto known=seed(h,b,volume,own_image,storage,policy,panel);
  require(known.usage.charged_extents==5 && known.usage.live_extents==4);
  const Preserved original_h(*h),original_b(*b);
  const auto old_h=head(h->stable),old_b=image(b->stable);
  const std::array<std::shared_ptr<Ram>,7> roles{h,b,old_h,old_b,target_h,target_b,rejected_target};
  for(std::size_t i=0;i<roles.size();++i)for(std::size_t j=0;j<i;++j)require(separate(roles[i],roles[j]));
  const Preserved held_h(*old_h),held_b(*old_b);
  const auto source=audit(old_h,old_b,known.floor,known,panel,automatic,true);
  const auto old=read_head(old_h,old_b,volume,own_image);
  require(source.names.next_inode==known.retired+1 && old.info().selection==known.floor &&
      source.names.sequence==known.sequence);
  {
    const auto converted=old.filesystem().create_indexed_copy(target_b,target_image,limits,policy);
    require(healthy(converted) && converted.identity()==target_image && converted.image_storage()==indexed_storage &&
        converted.workload_info()==known.workload && same_usage(converted.allocation_usage(),known.usage));
    rows(converted,known.expected,known.sequence);
  }
  require(target_b->durable_matches_live() && target_b->writes && target_b->flushes &&
      !target_h->calls && !target_h->extent() && !target_h->read_calls);
  const Preserved imported_image(*target_b),imported_head(*target_h);
  const auto imported_copy=image(target_b->stable),absent_head=head();
  require(separate(imported_copy,absent_head));
  for(const auto& role:roles)require(separate(imported_copy,role) && separate(absent_head,role));
  const Preserved held_imported(*imported_copy),held_absent(*absent_head);
  const auto imported=indexed_cold(absent_head,imported_copy,nullptr,known.expected,known.sequence,
      known,target_image,panel,automatic);
  require(imported.indexed.shapes.empty() && !imported.indexed.root.directory_shapes &&
      !imported.indexed.root.directory_backfill_complete);
  {
    const auto direct=NativeFilesystemSnapshot::open_image(imported_copy,indexed_storage);
    reject_native([&]{(void)direct.create_indexed_copy(rejected_target,id(tag+4),limits,policy);},Code::invalid_operation);
    require(!rejected_target->calls && !rejected_target->read_calls && !rejected_target->extent());
  }
  held_h.check(*old_h,true);held_b.check(*old_b,true);
  constexpr std::array<std::string_view,2> order{"top",""};
  const auto final=backfill(target_b,imported.raw,known.expected,imported.indexed,panel_geometry,order,policy);
  require(final.baseline_calls==1 && final.baseline_flushes==1 && final.scanning && final.published==2 &&
      final.final_root.sequence==known.sequence+2 && final.final_root.next_inode==known.retired+1 &&
      final.final_root.next_extent==panel_geometry.next_extent && final.final_root.directory_shapes &&
      final.final_root.directory_backfill_complete && final.final_root.workload==known.workload &&
      final.final_root.charged_extents==known.usage.charged_extents &&
      final.final_root.extents==known.usage.live_extents);
  imported_head.check(*target_h,false);
  const auto selected=publish(target_h,target_b,indexed_storage,target_volume,target_image,final.final_root.sequence);
  const Preserved published_h(*target_h),published_b(*target_b);
  const auto detached_h=head(target_h->stable),detached_b=image(target_b->stable);
  require(separate(detached_h,detached_b) && separate(detached_h,imported_copy) &&
      separate(detached_b,imported_copy) && separate(detached_h,absent_head) && separate(detached_b,absent_head));
  for(const auto& role:roles)require(separate(detached_h,role) && separate(detached_b,role));
  const auto cold=indexed_cold(detached_h,detached_b,&selected,final.expected,final.final_root.sequence,
      known,target_image,panel,automatic);
  require(cold.indexed.root==final.final_root && cold.indexed.shapes.size()==2 &&
      same_raw(cold.raw,final.converted));
  verify_backfill_extents(imported,cold);
  auto final_known=known;final_known.expected=final.expected;final_known.sequence=final.final_root.sequence;
  allocator(target_h,target_b,selected,final_known,policy,panel);
  const auto old_again=audit(old_h,old_b,known.floor,known,panel,automatic,true);
  require(same_raw(source.raw,old_again.raw) && source.names.panel_objects==old_again.names.panel_objects &&
      source.encoded.records.size()==old_again.encoded.records.size() && source.panel==cold.payload);
  for(const auto& [key,record]:source.encoded.records)
    require(old_again.encoded.records.at(key).frame==record.frame);
  const auto imported_again=indexed_cold(absent_head,imported_copy,nullptr,known.expected,known.sequence,
      known,target_image,panel,automatic);
  require(same_raw(imported.raw,imported_again.raw) && imported.indexed.root==imported_again.indexed.root &&
      imported.indexed.shapes==imported_again.indexed.shapes &&
      imported.indexed.extent_objects==imported_again.indexed.extent_objects);
  for(const auto& [key,record]:imported.encoded.records)
    require(imported_again.encoded.records.at(key).frame==record.frame);
  original_h.check(*h,false);original_b.check(*b,false);
  held_h.check(*old_h,true);held_b.check(*old_b,true);
  held_imported.check(*imported_copy,true);held_absent.check(*absent_head,false);
  published_h.check(*target_h,false);published_b.check(*target_b,false);
  const auto inode=known.expected.at(std::string(panel_path)).file.inode;
  const char* mode=automatic?"automatic":"raw",*origin=kind(storage);
  conversion_report(mode,origin,"old",origin,&known.floor,original_b,original_h,source.raw,source.encoded,
      source.names.format,source.names.wire,known.sequence,source.names.next_inode,
      block_numbers.size()*block_bytes,source.names.panel_objects,
      source.image_reads,source.image_read_bytes,source.head_reads,source.head_read_bytes,0);
  conversion_report(mode,origin,"imported","indexed",nullptr,imported_image,imported_head,imported.raw,imported.encoded,
      imported.indexed.root.format,0,known.sequence,imported.indexed.root.next_inode,
      imported.indexed.extent_frame_bytes,panel_keys(imported,inode),
      imported.image_reads,imported.image_read_bytes,imported.head_reads,imported.head_read_bytes,0);
  conversion_report(mode,origin,"final","indexed",&selected,published_b,published_h,cold.raw,cold.encoded,
      cold.indexed.root.format,0,final.final_root.sequence,cold.indexed.root.next_inode,
      cold.indexed.extent_frame_bytes,panel_keys(cold,inode),
      cold.image_reads,cold.image_read_bytes,cold.head_reads,cold.head_read_bytes,cold.indexed.shapes.size());
  std::printf("CONVERT_BACKFILL %s %s scan=%u publish=%u resume=%llu/%llu extents=4 frame_bytes=%llu next_extent=%llu already_indexed_refused=1 allocator=1 source_unchanged=1 imported_unchanged=1\n",
      mode,origin,final.scanning,final.published,q(final.baseline_calls),q(final.baseline_flushes),
      q(cold.indexed.extent_frame_bytes),q(cold.indexed.root.next_extent));
  return cold.payload;
}
int conversion(std::string_view mode) {
  const bool automatic=mode=="--convert-automatic-on",enabled=automatic || mode=="--convert-raw-on";
  require(enabled || mode=="--convert-raw-off");
  require(store_zstd_available()==enabled && store_zstd_version()==(enabled?10600U:0U) &&
      !store_lz4_available());
  const auto panel=authored_panel();
  const auto policy=automatic?automatic_codec:StoreCompressionOptions{StoreCompressionMode::raw,1,false,false};
  const unsigned tag=automatic?220U:200U;
  const auto flat=convert_indexed({NativeImageKind::flat,0},tag,policy,panel,automatic);
  const auto paged=convert_indexed({NativeImageKind::paged,limits.maximum_physical_bytes},tag+8,policy,panel,automatic);
  require(flat==paged && flat==panel.logical && flat.size()==panel_bytes);
  const auto payload=hex(flat);
  const char* name=automatic?"automatic":"raw";
  std::printf("CONVERT_PAYLOAD %s %s\n",name,payload.c_str());
  std::printf("CONVERT_CONTINUITY %s cells=2 stages=6 blocks=24 panel_bytes=%zu backfills=4 allocator=2 immutable_sources=2 immutable_imports=2\n",
      name,panel_bytes);
  return 0;
}
// V50d cross-actor private packet: complete old RAM image/selector plus selected
// genuine frame ranges. This is test custody only, not a FlitzFS on-disk format.
constexpr std::uint64_t transfer_image_cap=4ULL*1024*1024;
constexpr std::uint64_t transfer_packet_cap=5ULL*1024*1024;
constexpr std::uint64_t transfer_range_cap=32;
struct SelectedMetadata {
  StoreIdentity identity{};
  std::uint64_t generation=0,checkpoint=0,physical=0,logical=0,stored=0;
  std::map<std::uint64_t,StoreObjectInfo> records;
};
void enroll_metadata(SelectedMetadata& result,std::span<const StoreObjectInfo> entries,
    std::uint64_t& previous) {
  for(const auto& info:entries) {
    require(info.id>previous && info.generation && info.generation<=result.generation &&
        info.logical_bytes<=kStoreMaxObjectBytes && info.stored_payload_bytes<=info.logical_bytes &&
        result.records.size()<64);
    previous=info.id;require(result.records.emplace(info.id,info).second);
  }
}
SelectedMetadata selected_metadata(const std::shared_ptr<Ram>& backing,NativeImageStorage storage) {
  require(backing && backing->durable_matches_live() && backing->extent()<=transfer_image_cap);
  SelectedMetadata result;std::uint64_t previous=0;
  if(storage.kind==NativeImageKind::flat) {
    require(!storage.maximum_physical_bytes);
    // ObjectStoreSnapshot::open in the genuine stock source performs
    // verify() over all payloads. The OFF negative must instead bind
    // independently checked raw duplicate roots and the selected index.
    const auto all=std::span<const std::byte>(backing->stable);
    const auto selected=selected_flat_pair(all,decode_flat_root(all,0),decode_flat_root(all,1));
    result.identity=selected.identity;result.generation=selected.generation;
    result.checkpoint=selected.checkpoint;result.physical=selected.physical;
    result.logical=selected.logical;
    const auto entries=part(all,selected.index,selected.length);
    const auto data_end=(std::min)(selected.index,selected.peer);
    for(std::size_t i=0;i<selected.count;++i) {
      const auto row=entries.subspan(64+i*64,64);
      const auto key=little(row,0,8),generation=little(row,8,8),offset=little(row,16,8),
          logical=little(row,24,4),framed=little(row,28,4);
      require(key>previous && generation && generation<=result.generation &&
          offset>=2*kStoreCommitUnit && offset<=data_end && framed>=128 && framed<=data_end-offset &&
          logical<=kStoreMaxObjectBytes && framed-128<=logical);
      const StoreObjectInfo info{key,generation,static_cast<std::uint32_t>(logical),
          static_cast<std::uint32_t>(framed-128)};
      enroll_metadata(result,std::span<const StoreObjectInfo>(&info,1),previous);
      result.stored+=info.stored_payload_bytes;
    }
    require(result.records.size()==selected.count);
    // The shared flat_physical path independently rejoins these exact
    // ordered metadata rows to actual offsets, frame lengths and index
    // record digests before any direct selected payload attempt.
  }else{
    require(storage.kind==NativeImageKind::paged && storage.maximum_physical_bytes==limits.maximum_physical_bytes);
    const auto store=PagedObjectStoreSnapshot::open(backing,limits);
    const auto s=store.info();
    require(s.mirrored_payloads && !s.degraded_roots && !s.degraded_metadata);
    result.identity=store.identity();result.generation=s.generation;result.checkpoint=s.checkpoint_generation;
    result.physical=s.physical_end;result.logical=s.logical_bytes;result.stored=s.stored_payload_bytes;
    for(unsigned pages=0;;) {
      require(++pages<=23);
      const auto page=store.list_page(previous,3);
      if(page.empty())break;
      require(page.size()<=3);enroll_metadata(result,page,previous);
    }
    require(result.records.size()==s.objects);
  }
  std::uint64_t logical=0,stored=0;
  for(const auto& [key,info]:result.records) {
    require(key==info.id);logical+=info.logical_bytes;stored+=info.stored_payload_bytes;
  }
  require(result.identity!=StoreIdentity{} && result.generation==result.checkpoint+1 &&
      result.physical==backing->extent() && result.records.contains(1) &&
      logical==result.logical &&
      (storage.kind==NativeImageKind::flat?stored:2*stored)==result.stored);
  // This inventory is not a decoded payload audit. The raw flat index
  // and genuine paged load-only open are used only for selected metadata.
  return result;
}
struct TransferMode {
  std::string_view argument;
  bool exporting,automatic,enabled,paged;
};
std::optional<TransferMode> transfer_mode(std::string_view argument) {
  constexpr std::array<TransferMode,14> modes{{
      {"--export-raw-flat-on",true,false,true,false},
      {"--export-raw-flat-off",true,false,false,false},
      {"--export-raw-paged-on",true,false,true,true},
      {"--export-raw-paged-off",true,false,false,true},
      {"--export-automatic-flat-on",true,true,true,false},
      {"--export-automatic-paged-on",true,true,true,true},
      {"--import-raw-flat-on",false,false,true,false},
      {"--import-raw-flat-off",false,false,false,false},
      {"--import-raw-paged-on",false,false,true,true},
      {"--import-raw-paged-off",false,false,false,true},
      {"--import-automatic-flat-on",false,true,true,false},
      {"--import-automatic-flat-off",false,true,false,false},
      {"--import-automatic-paged-on",false,true,true,true},
      {"--import-automatic-paged-off",false,true,false,true}}};
  for(const auto& mode:modes)if(mode.argument==argument)return mode;
  return {};
}
NativeImageStorage transfer_storage(const TransferMode& mode) {
  return mode.paged?NativeImageStorage{NativeImageKind::paged,limits.maximum_physical_bytes}:
      NativeImageStorage{NativeImageKind::flat,0};
}
unsigned transfer_tag(const TransferMode& mode) {
  return (mode.automatic?180U:160U)+(mode.paged?4U:0U);
}
std::uint64_t transfer_image_bytes(const TransferMode& mode) {
  return mode.automatic?(mode.paged?491520U:2818048U):(mode.paged?876544U:3014656U);
}
struct TransferRow {
  std::uint64_t block=0,key=0,generation=0;
  std::uint32_t logical=0,stored=0,codec=0;
  PhysicalFrame physical;
};
struct TransferPacket {
  StoreIdentity volume{},image_id{};
  std::uint64_t generation=0,checkpoint=0,sequence=0,floor_sequence=0,floor_checkpoint=0;
  Bytes head_bytes,image_bytes;
  std::vector<TransferRow> rows;
};
void transfer_packet_append(Bytes& out,std::span<const std::byte> bytes) {
  require(out.size()<=transfer_packet_cap && bytes.size()<=transfer_packet_cap-out.size());
  out.insert(out.end(),bytes.begin(),bytes.end());
}
void transfer_put(Bytes& out,std::uint64_t value,unsigned width) {
  require((width==4 && value<=0xffffffffULL) || width==8);
  require(out.size()<=transfer_packet_cap && width<=transfer_packet_cap-out.size());
  for(unsigned i=0;i<width;++i)out.push_back(static_cast<std::byte>((value>>(8U*i))&255U));
}
void transfer_magic(Bytes& out,std::string_view value) {
  for(const auto c:value) {
    require(out.size()<transfer_packet_cap);
    out.push_back(static_cast<std::byte>(static_cast<unsigned char>(c)));
  }
}
void transfer_row_geometry(const TransferRow& row,const TransferMode& mode,std::size_t i) {
  constexpr std::array<std::uint32_t,4> old_stored{4167,65536,1,46},old_codecs{1,0,3,1};
  require(i<block_numbers.size() && row.block==block_numbers[i] &&
      row.key==2U+i && row.generation==(mode.paged?11U:9U)+2U*i &&
      row.logical==block_bytes && row.stored==(mode.automatic?old_stored[i]:block_bytes) &&
      row.codec==(mode.automatic?old_codecs[i]:0U) &&
      row.physical.frame.size()==128ULL+row.stored &&
      !row.physical.primary.empty() && row.physical.primary.size()<=transfer_range_cap &&
      row.physical.peer.size()<=transfer_range_cap &&
      (mode.paged?!row.physical.peer.empty():
          row.physical.primary.size()==1 && row.physical.peer.empty()));
  const auto ranges=[&](const std::vector<Segment>& values) {
    std::uint64_t total=0;
    for(const auto& [at,end]:values) {
      require(at<end && end<=transfer_image_bytes(mode) &&
          total<=row.physical.frame.size() && end-at<=row.physical.frame.size()-total);
      total+=end-at;
    }
    require(total==row.physical.frame.size());
  };
  ranges(row.physical.primary);
  if(mode.paged)ranges(row.physical.peer);
}
void transfer_geometry(const TransferPacket& packet,const TransferMode& mode) {
  const auto tag=transfer_tag(mode);
  require(packet.volume==id(tag) && packet.image_id==id(tag+1) &&
      packet.generation==(mode.paged?28U:26U) && packet.checkpoint==packet.generation-1U &&
      packet.sequence==13 && packet.floor_sequence==2 && packet.floor_checkpoint==(mode.paged?5U:3U) &&
      packet.head_bytes.size()==kVolumeHeadBytes && packet.image_bytes.size()==transfer_image_bytes(mode) &&
      packet.image_bytes.size()<=transfer_image_cap && packet.rows.size()==block_numbers.size());
  std::vector<Segment> ranges;
  for(std::size_t i=0;i<packet.rows.size();++i) {
    const auto& row=packet.rows[i];
    transfer_row_geometry(row,mode,i);
    // Check exact actual image partition against the complete selected frame,
    // independently of the payload decoder and before lower image reads.
    const auto join_ranges=[&](const std::vector<Segment>& rs) {
      std::uint64_t at=0;
      for(const auto& [start,end]:rs) {
        const auto whole=part(packet.image_bytes,start,end-start);
        const auto expected=part(row.physical.frame,at,end-start);
        require(std::equal(whole.begin(),whole.end(),expected.begin(),expected.end()));
        at+=end-start;ranges.emplace_back(start,end);
      }
      require(at==row.physical.frame.size());
    };
    join_ranges(row.physical.primary);
    if(mode.paged)join_ranges(row.physical.peer);
  }
  nonoverlap(std::move(ranges));
}
Bytes transfer_encode(const TransferPacket& packet,const TransferMode& mode) {
  transfer_geometry(packet,mode);
  Bytes out;transfer_magic(out,"FLTZDPR1");
  transfer_put(out,1,4);transfer_put(out,mode.paged?1U:0U,4);
  transfer_put(out,mode.automatic?1U:0U,4);transfer_put(out,packet.rows.size(),4);
  transfer_packet_append(out,packet.volume);transfer_packet_append(out,packet.image_id);
  transfer_put(out,packet.generation,8);transfer_put(out,packet.checkpoint,8);
  transfer_put(out,packet.sequence,8);transfer_put(out,packet.floor_sequence,8);
  transfer_put(out,packet.floor_checkpoint,8);transfer_put(out,packet.image_bytes.size(),8);
  transfer_put(out,packet.head_bytes.size(),8);transfer_put(out,transfer_storage(mode).maximum_physical_bytes,8);
  transfer_put(out,0,8);require(out.size()==128);
  transfer_packet_append(out,packet.head_bytes);transfer_packet_append(out,packet.image_bytes);
  for(const auto& row:packet.rows) {
    transfer_put(out,row.block,8);transfer_put(out,row.key,8);transfer_put(out,row.generation,8);
    transfer_put(out,row.logical,4);transfer_put(out,row.stored,4);transfer_put(out,row.codec,4);
    transfer_put(out,row.physical.primary.size(),4);transfer_put(out,row.physical.peer.size(),4);
    transfer_put(out,row.physical.frame.size(),4);transfer_put(out,0,8);transfer_put(out,0,8);
    for(const auto* ranges:{&row.physical.primary,&row.physical.peer})
      for(const auto& [at,end]:*ranges){transfer_put(out,at,8);transfer_put(out,end-at,8);}
    transfer_packet_append(out,row.physical.frame);
  }
  const auto digest=detail::record_digest(out);transfer_packet_append(out,digest);
  return out;
}
struct TransferReader {
  std::span<const std::byte> bytes;
  std::uint64_t cursor=0;
  std::span<const std::byte> take(std::uint64_t n) {
    const auto result=part(bytes,cursor,n);cursor+=n;return result;
  }
  std::uint64_t value(unsigned width) {return little(take(width),0,width);}
  Bytes owned(std::uint64_t n) {const auto v=take(n);return Bytes(v.begin(),v.end());}
};
TransferPacket transfer_parse(std::span<const std::byte> wire,const TransferMode& mode) {
  require(wire.size()>=160 && wire.size()<=transfer_packet_cap &&
      detail::record_digest(wire.first(wire.size()-32))==field<32>(wire,wire.size()-32));
  TransferReader r{wire.first(wire.size()-32)};
  require(magic(r.take(8),"FLTZDPR1") && r.value(4)==1 && r.value(4)==(mode.paged?1U:0U) &&
      r.value(4)==(mode.automatic?1U:0U) && r.value(4)==block_numbers.size());
  TransferPacket packet;
  packet.volume=field<16>(r.take(16),0);packet.image_id=field<16>(r.take(16),0);
  packet.generation=r.value(8);packet.checkpoint=r.value(8);packet.sequence=r.value(8);
  packet.floor_sequence=r.value(8);packet.floor_checkpoint=r.value(8);
  const auto image_size=r.value(8),head_size=r.value(8),capacity=r.value(8);
  require(r.value(8)==0 && r.cursor==128 && capacity==transfer_storage(mode).maximum_physical_bytes &&
      image_size==transfer_image_bytes(mode) && image_size<=transfer_image_cap && head_size==kVolumeHeadBytes);
  packet.head_bytes=r.owned(head_size);packet.image_bytes=r.owned(image_size);
  for(std::size_t i=0;i<block_numbers.size();++i) {
    TransferRow row;
    row.block=r.value(8);row.key=r.value(8);row.generation=r.value(8);
    row.logical=static_cast<std::uint32_t>(r.value(4));row.stored=static_cast<std::uint32_t>(r.value(4));
    row.codec=static_cast<std::uint32_t>(r.value(4));const auto primary=r.value(4),peer=r.value(4),framed=r.value(4);
    require(r.value(8)==0 && r.value(8)==0 && primary && primary<=transfer_range_cap &&
        peer<=transfer_range_cap && row.logical==block_bytes && row.stored<=row.logical &&
        framed==128ULL+row.stored && framed<=128ULL+block_bytes);
    const auto read_ranges=[&](std::uint64_t count,std::vector<Segment>& ranges) {
      for(std::uint64_t j=0;j<count;++j) {
        const auto offset=r.value(8),n=r.value(8);
        require(n && offset<=image_size && n<=image_size-offset);
        ranges.emplace_back(offset,offset+n);
      }
    };
    read_ranges(primary,row.physical.primary);read_ranges(peer,row.physical.peer);
    row.physical.frame=r.owned(framed);
    transfer_row_geometry(row,mode,i);
    packet.rows.push_back(std::move(row));
  }
  require(r.cursor==r.bytes.size());
  transfer_geometry(packet,mode);return packet;
}
void transfer_emit(std::span<const std::byte> wire) {
  require(wire.size()<=transfer_packet_cap);
  const auto encoded=hex(wire);
  require(std::fwrite(encoded.data(),1,encoded.size(),stdout)==encoded.size() &&
      std::fputc('\n',stdout)!=EOF && std::fflush(stdout)==0);
}
Bytes transfer_input() {
  const auto nibble=[](int c)->unsigned {
    if(c>='0' && c<='9')return static_cast<unsigned>(c-'0');
    require(c>='a' && c<='f');return static_cast<unsigned>(c-'a'+10);
  };
  Bytes out;
  for(;;) {
    const int first=std::fgetc(stdin);
    if(first=='\n')break;
    require(first!=EOF && out.size()<transfer_packet_cap);
    const int second=std::fgetc(stdin);require(second!=EOF && second!='\n');
    out.push_back(static_cast<std::byte>(nibble(first)*16U+nibble(second)));
  }
  require(!out.empty() && std::fgetc(stdin)==EOF && !std::ferror(stdin));
  return out;
}
void transfer_export(const TransferMode& mode) {
  require(mode.exporting && (!mode.automatic || mode.enabled));
  const auto storage=transfer_storage(mode);
  const auto tag=transfer_tag(mode);
  const auto policy=mode.automatic?automatic_codec:StoreCompressionOptions{StoreCompressionMode::raw,1,false,false};
  const auto panel=authored_panel();
  const auto h=head(),b=image();const auto volume=id(tag),own_image=id(tag+1);
  const auto known=seed(h,b,volume,own_image,storage,policy,panel);
  const Preserved original_h(*h),original_b(*b);
  const auto cold_h=head(h->stable),cold_b=image(b->stable);
  require(separate(h,b) && separate(h,cold_h) && separate(h,cold_b) &&
      separate(b,cold_h) && separate(b,cold_b) && separate(cold_h,cold_b));
  const Preserved held_cold_h(*cold_h),held_cold_b(*cold_b);
  const auto observed=audit(cold_h,cold_b,known.floor,known,panel,mode.automatic,true);
  auto physical=mode.paged?paged_physical(cold_b,observed.raw,true):flat_physical(*cold_b,observed.raw);
  TransferPacket packet{volume,own_image,observed.raw.generation,observed.raw.checkpoint,
      observed.names.sequence,known.floor.namespace_sequence,known.floor.minimum_checkpoint,
      cold_h->stable,cold_b->stable,{}};
  for(const auto block:block_numbers) {
    const auto key=observed.names.panel_objects.at(block);
    const auto& record=observed.raw.records.at(key);const auto& encoded=observed.encoded.records.at(key);
    require(physical.records.at(key).frame==encoded.frame);
    packet.rows.push_back({block,key,record.info.generation,record.info.logical_bytes,
        record.info.stored_payload_bytes,encoded.codec,std::move(physical.records.at(key))});
  }
  original_h.check(*h,false);original_b.check(*b,false);
  held_cold_h.check(*cold_h,true);held_cold_b.check(*cold_b,true);
  require(cold_h->stable==original_h.bytes && cold_b->stable==original_b.bytes);
  const auto wire=transfer_encode(packet,mode);
  transfer_emit(wire);
}
int transfer_import(const TransferMode& mode) {
  require(!mode.exporting);
  const auto wire=transfer_input();const auto wire_digest=hex(detail::record_digest(wire));
  const auto packet=transfer_parse(wire,mode);
  const auto storage=transfer_storage(mode);
  const auto panel=authored_panel();
  const auto h=head(packet.head_bytes),b=image(packet.image_bytes);require(separate(h,b));
  const Preserved held_h(*h),held_b(*b);
  const auto selector=NativeVolumeHeadView::inspect_selector(*h,packet.volume);
  const auto& selected=selector.selection;
  require(!selector.degraded && selected.volume_identity==packet.volume && selected.image_identity==packet.image_id &&
      selected.storage==storage && selected.namespace_sequence==packet.floor_sequence &&
      selected.minimum_checkpoint==packet.floor_checkpoint && selected.epoch==1 &&
      selected.placement==NativeVolumePlacement::external && selected.parent_identity==StoreIdentity{} &&
      !selected.parent_checkpoint && !selected.sealed_range);
  const auto meta=selected_metadata(b,storage);
  require(meta.identity==packet.image_id && meta.generation==packet.generation &&
      meta.checkpoint==packet.checkpoint && meta.physical==packet.image_bytes.size() &&
      meta.records.size()==(mode.paged?11U:5U));
  const auto physical=mode.paged?paged_physical(b,meta,false):flat_physical(*b,meta);
  const auto mode_name=mode.automatic?"automatic":"raw";
  const auto actor=mode.enabled?"on":"off";
  std::size_t direct_ok=0,direct_refused=0;
  for(std::size_t i=0;i<packet.rows.size();++i) {
    const auto& row=packet.rows[i];const auto& info=meta.records.at(row.key);
    const auto& frame=physical.records.at(row.key);
    require(info.id==row.key && info.generation==row.generation && info.logical_bytes==row.logical &&
        info.stored_payload_bytes==row.stored && frame.frame==row.physical.frame &&
        frame.primary==row.physical.primary && frame.peer==row.physical.peer);
    // Authored padded panel is expected bytes for validation/comparison only.
    // The following fresh actual decoder is the sole authority for a restore.
    const auto expected=padded(panel.blocks[i]);
    const auto checked=checked_data_parts(frame.frame,meta.identity,info,expected,mode.automatic);
    require(checked.codec==row.codec && detail::store_codec_framing(row.codec,row.logical,row.stored));
    detail::StoreCodecDecoder decoder;
    Bytes actual;bool refused=false;
    try{actual=decoder.decode(row.codec,checked.encoded(),row.logical);}
    catch(const std::runtime_error& e) {
      require(!mode.enabled && row.codec==detail::kStoreZstd &&
          std::string_view(e.what())=="FlitzFS store codec: Zstandard recovery unavailable");
      refused=true;
    }
    const bool expect_refused=!mode.enabled && mode.automatic && row.codec==detail::kStoreZstd;
    require(refused==expect_refused);
    std::string decoded;
    if(refused) {
      require(actual.empty() && decoder.peak_bytes()==0);++direct_refused;decoded="UNAVAILABLE";
    }else{
      require(actual==expected);++direct_ok;decoded=hex(detail::record_digest(actual));
    }
    const auto stored=hex(detail::record_digest(checked.encoded()));
    const auto framed=hex(detail::record_digest(frame.frame));
    std::printf("V50D_ROW %s %s %s block=%llu id=%llu gen=%llu logical=%u stored=%u codec=%u primary=%zu peer=%zu payload=%s frame=%s decoded=%s status=%s\n",
        mode_name,kind(storage),actor,q(row.block),q(row.key),q(row.generation),
        static_cast<unsigned>(row.logical),static_cast<unsigned>(row.stored),static_cast<unsigned>(row.codec),
        frame.primary.size(),frame.peer.size(),stored.c_str(),framed.c_str(),decoded.c_str(),
        refused?"ZSTD_UNAVAILABLE":"DECODED");
  }
  const bool whole_expected_refusal=!mode.enabled && mode.automatic;
  std::uint64_t resolves=0;
  bool whole_refused=false;std::string_view whole_status="RESTORED";
  Bytes full;
  try {
    const auto view=NativeVolumeHeadView::open(h,packet.volume,[&](const StoreIdentity& wanted)->std::shared_ptr<StoreByteIo>{
      ++resolves;return wanted==packet.image_id && resolves==1?b:nullptr;
    });
    require(!whole_expected_refusal && !view.info().degraded && view.info().selection==selected);
    const auto& fs=view.filesystem();
    require(healthy(fs) && fs.identity()==packet.image_id && fs.image_storage()==storage &&
        fs.sequence()==packet.sequence && fs.storage_info().generation==packet.generation &&
        fs.storage_info().checkpoint_generation==packet.checkpoint &&
        fs.stat(panel_path).logical_bytes==panel_bytes);
    full=fs.read(panel_path,0,static_cast<std::uint32_t>(panel_bytes+1));
    require(full==panel.logical && fs.read(panel_path,panel_bytes,1).empty());
  }catch(const NativeFsError& e) {
    require(whole_expected_refusal && e.code()==Code::storage_failure);
    const std::string_view message=e.what();
    require(message=="native backing object verification failed" ||
        message=="volume head/image read failed; no fallback");
    whole_refused=true;
    whole_status=message=="native backing object verification failed"?
        "BACKING_OBJECT_STORAGE_FAILURE":"HEAD_IMAGE_STORAGE_FAILURE";
  }
  require(whole_refused==whole_expected_refusal && resolves==1 &&
      direct_ok==(whole_expected_refusal?2U:4U) && direct_refused==(whole_expected_refusal?2U:0U));
  require(whole_refused?full.empty():full==panel.logical);
  held_h.check(*h,true);held_b.check(*b,true);
  require(h->read_calls>held_h.read_calls && b->read_calls>held_b.read_calls);
  std::printf("V50D_WHOLE %s %s %s packet=%s image=%zu head=%zu gen=%llu checkpoint=%llu floor_seq=%llu floor_checkpoint=%llu resolves=%llu direct_ok=%zu direct_refused=%zu whole=%s panel_bytes=%zu image_reads=%llu head_reads=%llu writes=0 flushes=0\n",
      mode_name,kind(storage),actor,wire_digest.c_str(),packet.image_bytes.size(),packet.head_bytes.size(),
      q(packet.generation),q(packet.checkpoint),q(packet.floor_sequence),q(packet.floor_checkpoint),
      q(resolves),direct_ok,direct_refused,whole_status.data(),full.size(),
      q(b->read_calls-held_b.read_calls),q(h->read_calls-held_h.read_calls));
  if(!whole_refused) {
    const auto payload=hex(full);
    std::printf("V50D_PANEL %s %s %s %s\n",mode_name,kind(storage),actor,payload.c_str());
  }
  return 0;
}
int transfer(const TransferMode& mode) {
  require(store_zstd_available()==mode.enabled && store_zstd_version()==(mode.enabled?10600U:0U) &&
      !store_lz4_available());
  if(mode.exporting){transfer_export(mode);return 0;}
  return transfer_import(mode);
}
}
int main(int argc,char** argv) {
  try {
    require(argc==2);
    const std::string_view mode=argv[1];
    if(const auto selected=transfer_mode(mode))return transfer(*selected);
    if(mode=="--convert-automatic-on" || mode=="--convert-raw-on" || mode=="--convert-raw-off")
      return conversion(mode);
    const bool automatic=mode=="--automatic-on",enabled=automatic || mode=="--raw-on";
    require(enabled || mode=="--raw-off");
    require(store_zstd_available()==enabled && store_zstd_version()==(enabled?10600U:0U) &&
        !store_lz4_available());
    const auto panel=authored_panel();
    const auto policy=automatic?automatic_codec:StoreCompressionOptions{StoreCompressionMode::raw,1,false,false};
    const unsigned tag=automatic?180U:160U;
    const auto flat=exercise({NativeImageKind::flat,0},tag,policy,panel,automatic);
    const auto paged=exercise({NativeImageKind::paged,limits.maximum_physical_bytes},tag+4,policy,panel,automatic);
    require(flat==paged && flat==panel.logical && flat.size()==panel_bytes);
    const auto payload=hex(flat); // actual independently cold-reopened data, not authored substitution
    const char* name=automatic?"automatic":"raw";
    std::printf("CODEC_PAYLOAD %s %s\n",name,payload.c_str());
    std::printf("CODEC_CONTINUITY %s cells=2 stages=4 panel_blocks=16 panel_bytes=%zu retired_allocator=2 original_unchanged=2\n",
        name,panel_bytes);
    return 0;
  }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
