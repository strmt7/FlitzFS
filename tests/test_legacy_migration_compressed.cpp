// Bounded old-format codec continuity, independent selected-record audit.
// Only controlled RAM-backed legacy flat/paged sources and same-format copies.
// No provider, device, timing, native mount, or product-format change.
#include "native_legacy_migration_fixture.hpp"
#include "native_legacy_migration_indexed_fixture.hpp"
#include "native_security_fixture.hpp"
#include "paged_physical_inspection.hpp"
#include "record_digest.hpp"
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
WireRecord checked_data(std::span<const std::byte> frame,const RawAudit& audit,const Record& original,
    bool automatic) {
  require(frame.size()==128ULL+original.info.stored_payload_bytes);
  const auto header=frame.first(128),payload=frame.subspan(128);
  const auto codec_code=little(header,12,4),logical=little(header,32,4),stored=little(header,36,4);
  require(magic(header,"FLTXDAT1") && little(header,8,4)==1 && codec_code<=3 &&
      (automatic || codec_code==0) && little(header,16,8)==original.info.id &&
      little(header,24,8)==original.info.generation &&
      logical==original.info.logical_bytes && logical==original.bytes.size() &&
      stored==original.info.stored_payload_bytes && stored==payload.size() && stored<=logical &&
      field<16>(header,40)==audit.identity &&
      detail::record_digest(header.first(96),payload)==field<32>(header,96));
  const auto decoded=std::span<const std::byte>(original.bytes);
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
};
FlatRoot checked_flat_root(std::span<const std::byte> all,unsigned slot,const RawAudit& selected) {
  const auto root=part(all,static_cast<std::uint64_t>(slot)*kStoreCommitUnit,4096);
  require(magic(root,"FLTXR001") && little(root,8,4)==2 && little(root,12,4)==slot &&
      field<16>(root,48)==selected.identity && zero(root.subspan(112,4096-32-112)) &&
      detail::record_digest(root.first(4096-32))==field<32>(root,4096-32));
  const FlatRoot r{little(root,16,8),little(root,104,8),little(root,24,8),little(root,32,8),
      little(root,96,8),little(root,40,4),little(root,44,4),field<32>(root,64)};
  require(r.checkpoint==selected.checkpoint && r.checkpoint>0 &&
      (r.generation==r.checkpoint || r.generation==r.checkpoint+1) &&
      r.generation%2==slot && r.physical==selected.physical && r.physical<=all.size() &&
      r.count==selected.records.size() && r.count>0 && r.count<=64 &&
      r.length==64+r.count*64 && r.length<=kStoreCommitUnit);
  const auto low=(std::min)(r.index,r.peer),high=(std::max)(r.index,r.peer);
  require(low>=2*kStoreCommitUnit && low%kStoreCommitUnit==0 && high%kStoreCommitUnit==0 &&
      high<=r.physical && high-low==kStoreCommitUnit && r.physical-high==kStoreCommitUnit &&
      r.index==(r.generation==r.checkpoint?low:high));
  const auto index=part(all,r.index,r.length);
  require(detail::record_digest(index)==r.digest && magic(index,"FLTXIDX1") &&
      little(index,8,4)==1 && little(index,12,4)==r.count && little(index,16,8)==r.generation &&
      little(index,24,8)==selected.logical && field<16>(index,32)==selected.identity &&
      zero(index.subspan(48,16)));
  return r;
}
EncodedAudit flat_encoded(const Ram& backing,const RawAudit& raw,bool automatic) {
  require(backing.durable_matches_live() && backing.extent()<=image_cap);
  const auto all=std::span<const std::byte>(backing.stable);
  const auto a=checked_flat_root(all,0,raw),b=checked_flat_root(all,1,raw);
  require(a.generation!=b.generation && (std::max)(a.generation,b.generation)==raw.generation &&
      raw.generation==raw.checkpoint+1 && a.checkpoint==b.checkpoint && a.index==b.peer && a.peer==b.index &&
      a.length==b.length && a.count==b.count);
  const auto ax=part(all,a.index,a.length),bx=part(all,b.index,b.length);
  Bytes norm_a(ax.begin(),ax.end()),norm_b(bx.begin(),bx.end());
  std::fill_n(norm_a.begin()+16,8,std::byte{0});std::fill_n(norm_b.begin()+16,8,std::byte{0});
  require(norm_a==norm_b);
  const auto& selected=a.generation==raw.generation?a:b;
  const auto entries=part(all,selected.index,selected.length);
  const auto data_end=(std::min)(selected.index,selected.peer);
  EncodedAudit result;std::uint64_t previous=0;std::vector<Segment> ranges;
  for(std::size_t i=0;i<selected.count;++i) {
    const auto row=entries.subspan(64+i*64,64);
    const auto key=little(row,0,8),generation=little(row,8,8),offset=little(row,16,8),
        logical=little(row,24,4),framed=little(row,28,4);
    require(key>previous && raw.records.contains(key) && offset>=2*kStoreCommitUnit &&
        offset<=data_end && framed>=128 && framed<=data_end-offset);
    previous=key;const auto& decoded=raw.records.at(key);
    require(generation==decoded.info.generation && logical==decoded.info.logical_bytes &&
        framed==128ULL+decoded.info.stored_payload_bytes);
    const auto bytes=part(all,offset,framed);
    require(field<32>(row,32)==field<32>(bytes,96));
    add_encoded(result,key,checked_data(bytes,raw,decoded,automatic));
    ranges.emplace_back(offset,offset+framed);++result.selected_segments;
  }
  nonoverlap(std::move(ranges));
  require(result.records.size()==raw.records.size() && result.stored_one==raw.stored);
  return result;
}
EncodedAudit paged_encoded(const std::shared_ptr<Ram>& backing,const RawAudit& raw,bool automatic) {
  require(backing->durable_matches_live() && backing->extent()<=image_cap);
  const auto all=std::span<const std::byte>(backing->stable);
  const auto snapshot=PagedObjectStoreSnapshot::open(backing,limits);snapshot.verify_all();
  const auto info=snapshot.info();
  require(info.mirrored_payloads && !info.degraded_roots && !info.degraded_metadata &&
      !info.degraded_payloads && snapshot.identity()==raw.identity && info.generation==raw.generation &&
      info.checkpoint_generation==raw.checkpoint && info.physical_end==raw.physical &&
      info.objects==raw.records.size() && info.logical_bytes==raw.logical &&
      info.stored_payload_bytes==raw.stored);
  EncodedAudit result;std::vector<Segment> ranges;
  const auto layout=detail::PagedPhysicalInspection::visit(snapshot,[&](const detail::PagedPhysicalRecord& record){
    require(record.primary && record.peer && record.primary!=record.peer &&
        record.stored_bytes<=kStoreMaxObjectBytes &&
        (record.object_id?record.header_bytes==128:record.header_bytes==0));
    const auto total=std::uint64_t{record.header_bytes}+record.stored_bytes;
    require(total && total<=image_cap);
    Bytes copies;require(total<=image_cap/2);copies.reserve(static_cast<std::size_t>(2*total));
    bool first=true,peer_first=false;
    detail::PagedPhysicalInspection::visit_record_ranges(record,[&](std::uint64_t at,std::uint64_t size){
      require(size && at<=raw.physical && size<=raw.physical-at && copies.size()<=2*total &&
          size<=2*total-copies.size());
      if(first){require(at==record.primary);first=false;}
      if(copies.size()==total){require(at==record.peer);peer_first=true;}
      else if(copies.size()<total)require(size<=total-copies.size());
      const auto bytes=part(all,at,size);copies.insert(copies.end(),bytes.begin(),bytes.end());
      ranges.emplace_back(at,at+size);++result.selected_segments;
    });
    require(!first && peer_first && copies.size()==2*total);
    const auto first_copy=part(copies,0,total),peer_copy=part(copies,total,total);
    require(std::equal(first_copy.begin(),first_copy.end(),peer_copy.begin(),peer_copy.end()));
    if(!record.object_id){++result.metadata_records;return;}
    const auto& decoded=raw.records.at(record.object_id);
    require(record.stored_bytes==decoded.info.stored_payload_bytes);
    add_encoded(result,record.object_id,checked_data(first_copy,raw,decoded,automatic));
  });
  require(layout.end==raw.physical && layout.root_region_bytes>0 && layout.root_region_bytes<=layout.end);
  for(const auto& range:ranges)require(range.first>=layout.root_region_bytes && range.second<=layout.end);
  nonoverlap(std::move(ranges));
  require(result.metadata_records && result.records.size()==raw.records.size() &&
      result.stored_one*2==raw.stored);
  return result;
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
}
int main(int argc,char** argv) {
  try {
    require(argc==2);
    const std::string_view mode=argv[1];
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
