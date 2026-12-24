#include "flitzfs/native_session.hpp"
#include "native_fs_fixture.hpp"
#include "native_read_trace_fixture.hpp"
#include "record_digest.hpp"
#include "native_security_fixture.hpp"
#include "native_indexed_volume.hpp"
#include "native_name_index.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace flitzfs;
namespace {
using Bytes=native_fixture::Bytes;
using Ram=native_fixture::Ram;
using Code=NativeFsErrorCode;
constexpr StoreCompressionOptions codec{StoreCompressionMode::raw,1,false};
constexpr std::uint64_t image_cap=32ULL*1024*1024;
constexpr PagedStoreLimits limits{128ULL*1024*1024};
constexpr NativeImageStorage indexed_storage{NativeImageKind::indexed_paged,limits.maximum_physical_bytes};

void require(bool ok,const std::source_location at=std::source_location::current()) {
  if(!ok)throw std::runtime_error("legacy format continuity at line "+
      std::to_string(at.line())+" column "+std::to_string(at.column()));
}
template<class F> void reject_native(F&& f,Code code,const std::source_location at=std::source_location::current()) {
  bool refused=false;
  try{f();}catch(const NativeFsError& e){refused=e.code()==code;}
  require(refused,at);
}
std::shared_ptr<Ram> image(const Bytes& data={}) {
  require(data.size()<=image_cap);
  auto r=native_fixture::image(data,4096);r->capacity=image_cap;return r;
}
std::shared_ptr<Ram> head(const Bytes& data={}) {
  require(data.size()<=kVolumeHeadBytes);
  auto r=native_fixture::image(data,4096);r->capacity=kVolumeHeadBytes;return r;
}
StoreIdentity id(unsigned value) {
  auto result=native_fixture::identity();result[1]=static_cast<std::byte>(value);return result;
}
bool separate(const std::shared_ptr<Ram>& a,const std::shared_ptr<Ram>& b) {
  return a && b && a.get()!=b.get() && (a.owner_before(b)||b.owner_before(a));
}
struct Preserved {
  Bytes bytes;
  std::size_t calls,writes,flushes;
  std::uint64_t read_calls,read_bytes,write_bytes;
  explicit Preserved(const Ram& r):bytes(r.stable),calls(r.calls),writes(r.writes),
      flushes(r.flushes),read_calls(r.read_calls),read_bytes(r.read_bytes),write_bytes(r.write_bytes) {
    require(r.durable_matches_live());
  }
  void check(const Ram& r,bool may_read) const {
    require(r.live==bytes && r.stable==bytes && r.extent()==bytes.size() &&
        r.calls==calls && r.writes==writes && r.flushes==flushes && r.write_bytes==write_bytes);
    if(!may_read)require(r.read_calls==read_calls && r.read_bytes==read_bytes);
    else require(r.read_calls>=read_calls && r.read_bytes>=read_bytes);
  }
};
bool same_store(const StoreCommitInfo& a,const StoreCommitInfo& b) {
  return a.generation==b.generation && a.checkpoint_generation==b.checkpoint_generation &&
      a.physical_end==b.physical_end && a.objects==b.objects && a.logical_bytes==b.logical_bytes &&
      a.stored_payload_bytes==b.stored_payload_bytes && a.replicated_checkpoint==b.replicated_checkpoint &&
      a.degraded_checkpoint==b.degraded_checkpoint && a.degraded_root==b.degraded_root;
}
bool same_usage(NativeAllocationUsage a,NativeAllocationUsage b) {
  return a.charged_extents==b.charged_extents && a.live_extents==b.live_extents;
}
bool healthy(const NativeFilesystemSnapshot& fs) {
  fs.verify_all();
  const auto s=fs.storage_info();
  return s.replicated_checkpoint && !s.degraded_checkpoint && !s.degraded_root &&
      s.checkpoint_generation && s.generation && fs.sequence() && !fs.needs_session_recovery();
}
NativeVolumeHeadView read_head(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,
    StoreIdentity volume,StoreIdentity own_image) {
  return NativeVolumeHeadView::open(h,volume,[&](const StoreIdentity& wanted)->std::shared_ptr<StoreByteIo>{
    return wanted==own_image?b:nullptr;
  });
}
struct Expected {
  NativeFileInfo file;
  std::optional<NativeBasicMetadata> basic;
  std::optional<NativeSecurityDescriptor> sd;
  std::optional<std::uint64_t> reserve;
  Bytes payload;
};
using Rows=std::map<std::string,Expected>;
bool same_row(const NativeFileInfo& a,const NativeFileInfo& b) {
  return a.inode==b.inode && a.parent==b.parent && a.path==b.path && a.directory==b.directory &&
      a.logical_bytes==b.logical_bytes && a.created_sequence==b.created_sequence &&
      a.modified_sequence==b.modified_sequence;
}
void rows(const NativeFilesystemSnapshot& fs,const Rows& expected,std::uint64_t sequence) {
  require(fs.sequence()==sequence && !fs.needs_session_recovery());
  std::set<std::uint64_t> seen;
  for(const auto& [key,row]:expected) {
    const auto file=fs.stat(key);
    require(same_row(file,row.file) && same_row(fs.stat_inode(file.inode),row.file) &&
        seen.insert(file.inode).second && fs.basic_metadata(file.inode)==row.basic &&
        fs.security_descriptor(file.inode)==row.sd &&
        fs.allocation_info(file.inode).reserved_bytes==row.reserve);
    if(!file.directory) {
      require(row.payload.size()==file.logical_bytes);
      const auto size=static_cast<std::uint32_t>(row.payload.size()+1);
      require(fs.read(key,0,size)==row.payload && fs.read_inode(file.inode,0,size)==row.payload &&
          fs.read_inode(file.inode,file.logical_bytes,1).empty());
    }
  }
  // Exhaust both normal and bounded enumeration independently. The cursor is
  // from this actual retained snapshot, not an externally invented rank.
  for(const auto& [key,row]:expected)if(row.file.directory) {
    std::set<std::string> wanted,whole,paged;
    for(const auto& [path,child]:expected)
      if(child.file.parent==row.file.inode && child.file.inode!=row.file.inode)wanted.insert(path);
    for(const auto& entry:fs.list(key)) {
      require(same_row(entry,expected.at(entry.path).file) && whole.insert(entry.path).second);
    }
    NativeDirectoryCursor cursor;unsigned pages=0;
    for(;;) {
      require(++pages<=expected.size()+1);
      auto page=fs.list_inode_page(row.file.inode,cursor,1);
      require(page.entries.size()<=1 && (!page.next || !page.entries.empty()));
      for(const auto& entry:page.entries)
        require(same_row(entry,expected.at(entry.path).file) && paged.insert(entry.path).second);
      if(!page.next)break;
      cursor=*page.next;
    }
    require(whole==wanted && paged==wanted);
  }
}
std::uint64_t little(std::span<const std::byte> bytes,std::size_t at,unsigned count) {
  require(count && count<=8 && at<=bytes.size() && count<=bytes.size()-at);
  std::uint64_t value=0;
  for(unsigned i=0;i<count;++i)value|=std::uint64_t(std::to_integer<unsigned>(bytes[at+i]))<<(i*8);
  return value;
}
struct Record {StoreObjectInfo info;Bytes bytes;};
using Inventory=std::map<std::uint64_t,Record>;
struct RawAudit {
  StoreIdentity identity{};
  std::uint64_t generation=0,checkpoint=0,physical=0,logical=0,stored=0;
  Inventory records;
};
template<class Store>
void add_records(const Store& store,std::span<const StoreObjectInfo> entries,RawAudit& result,
    std::uint64_t& previous) {
  for(const auto& entry:entries) {
    require(entry.id>previous && entry.logical_bytes<=kStoreMaxObjectBytes);
    previous=entry.id;auto bytes=store.read(entry.id);
    require(bytes.size()==entry.logical_bytes && result.records.emplace(entry.id,
        Record{entry,std::move(bytes)}).second);
  }
}
RawAudit raw_audit(const std::shared_ptr<Ram>& b,NativeImageStorage storage) {
  require(b && b->durable_matches_live() && b->extent()<=b->capacity);
  RawAudit result;std::uint64_t last=0;
  if(storage.kind==NativeImageKind::flat) {
    require(!storage.maximum_physical_bytes);
    const auto store=ObjectStoreSnapshot::open(b);store.verify_all();
    const auto s=store.info();
    require(s.replicated_checkpoint && !s.degraded_checkpoint && !s.degraded_root);
    result.identity=store.identity();result.generation=s.generation;result.checkpoint=s.checkpoint_generation;
    result.physical=s.physical_end;result.logical=s.logical_bytes;result.stored=s.stored_payload_bytes;
    const auto entries=store.list();add_records(store,entries,result,last);
    require(result.records.size()==s.objects && store.source_bytes()==b->extent());
  }else{
    require((storage.kind==NativeImageKind::paged || storage.kind==NativeImageKind::indexed_paged) &&
        storage.maximum_physical_bytes==limits.maximum_physical_bytes);
    const auto store=PagedObjectStoreSnapshot::open(b,limits);store.verify_all();
    const auto s=store.info();
    require(s.mirrored_payloads && !s.degraded_roots && !s.degraded_metadata && !s.degraded_payloads);
    result.identity=store.identity();result.generation=s.generation;result.checkpoint=s.checkpoint_generation;
    result.physical=s.physical_end;result.logical=s.logical_bytes;result.stored=s.stored_payload_bytes;
    // Force page boundaries even on the small fixture. Complete monotone
    // keyed exhaustion is independently checked against the selected count.
    for(unsigned pages=0;;) {
      require(++pages<=257);
      const auto page=store.list_page(last,3);
      if(page.empty())break;
      require(page.size()<=3);add_records(store,page,result,last);
    }
    require(result.records.size()==s.objects);
  }
  std::uint64_t decoded=0;
  for(const auto& [key,record]:result.records) {
    require(key==record.info.id && record.info.generation &&
        record.info.generation<=result.generation);
    decoded+=record.bytes.size();
  }
  require(result.identity!=StoreIdentity{} && result.generation && result.checkpoint &&
      result.physical<=b->extent() && result.records.contains(1) && decoded==result.logical);
  return result;
}
bool same_raw(const RawAudit& before,const RawAudit& after) {
  if(before.identity!=after.identity || before.generation!=after.generation ||
      before.checkpoint!=after.checkpoint || before.physical!=after.physical ||
      before.logical!=after.logical || before.stored!=after.stored ||
      before.records.size()!=after.records.size())return false;
  for(const auto& [key,record]:before.records) {
    const auto at=after.records.find(key);
    if(at==after.records.end() || record.info.id!=at->second.info.id ||
        record.info.generation!=at->second.info.generation ||
        record.info.logical_bytes!=at->second.info.logical_bytes ||
        record.info.stored_payload_bytes!=at->second.info.stored_payload_bytes ||
        record.bytes!=at->second.bytes)return false;
  }
  return true;
}
void join(const NativeFilesystemSnapshot& fs,const RawAudit& raw) {
  require(healthy(fs) && fs.identity()==raw.identity);
  const auto s=fs.storage_info();
  require(s.generation==raw.generation && s.checkpoint_generation==raw.checkpoint &&
      s.physical_end==raw.physical && s.objects==raw.records.size() &&
      s.logical_bytes==raw.logical && s.stored_payload_bytes==raw.stored);
}
// Independent old namespace root observation from an actually verified object
// 1. Stock native_filesystem.cpp encode_namespace_header/namespace_record/decode
// define these positions. No inferred allocator maximum from visible names.
struct LegacyRoot {std::uint64_t version,format,sequence,next_inode,nodes,extents;NativeWorkloadInfo workload;};
LegacyRoot legacy_root(const RawAudit& raw,NativeImageStorage storage) {
  const auto& b=raw.records.at(1).bytes;
  require(b.size()>=64 && b.size()<=kNativeExtentBytes);
  const auto version=little(b,8,4);
  const std::string magic(reinterpret_cast<const char*>(b.data()),8);
  if(storage.kind==NativeImageKind::flat) {
    require(version>=5 && version<=7 && magic==std::string("FLTXNS0")+static_cast<char>('0'+version));
  }else{
    require(storage.kind==NativeImageKind::paged && version==3 && b.size()==64 && magic=="FLTXPN01");
  }
  const auto format=storage.kind==NativeImageKind::flat?version:7;
  require(little(b,32,4)==kNativeExtentBytes &&
      std::equal(raw.identity.begin(),raw.identity.end(),b.begin()+40));
  return {version,format,little(b,16,8),little(b,24,8),little(b,12,4),little(b,36,4),
      {format>=6,format>=6?little(b,56,8):0}};
}
// Independently derive each old nonzero logical block, including its
// zero-filled legacy physical object suffix, from the authored payload.
Bytes authored_block(const Expected& row,std::uint64_t block,bool full) {
  require(block<=row.payload.size()/kNativeExtentBytes);
  const auto start=static_cast<std::size_t>(block*kNativeExtentBytes);
  const auto count=(std::min)(row.payload.size()-start,static_cast<std::size_t>(kNativeExtentBytes));
  Bytes bytes(row.payload.begin()+static_cast<std::ptrdiff_t>(start),
      row.payload.begin()+static_cast<std::ptrdiff_t>(start+count));
  while(!bytes.empty() && bytes.back()==std::byte{0})bytes.pop_back();
  if(full && !bytes.empty())bytes.resize(kNativeExtentBytes);
  return bytes;
}
std::uint64_t old_extents(const RawAudit& raw,NativeImageStorage storage,const LegacyRoot& root,
    const Rows& expected) {
  // Native legacy node_header(format>=5)=104; frame length uses exact
  // counted component/security/extent entries. Flat embeds frames in object
  // 1; paged format 3 holds each same frame at (1<<63)|inode.
  std::map<std::uint64_t,const Expected*> by_id;
  for(const auto& [path,row]:expected) {
    require(path==row.file.path && by_id.emplace(row.file.inode,&row).second);
  }
  std::set<std::uint64_t> seen,inode_seen;
  std::uint64_t bytes=0;
  auto frame=[&](std::span<const std::byte> data)->std::size_t {
    constexpr std::size_t fixed=104;
    require(data.size()>=fixed);
    const auto inode=little(data,0,8),name_bytes=little(data,48,2),
        extent_count=little(data,50,2),security_bytes=little(data,88,4);
    require(name_bytes<=data.size()-fixed && security_bytes<=data.size()-fixed-name_bytes &&
        extent_count<=(data.size()-fixed-name_bytes-security_bytes)/16 &&
        inode_seen.insert(inode).second);
    const auto& row=*by_id.at(inode);
    const auto name=std::string(reinterpret_cast<const char*>(data.data()+fixed),
        static_cast<std::size_t>(name_bytes));
    const auto slash=row.file.path.find_last_of('/');
    const auto expected_name=slash==std::string::npos?row.file.path:row.file.path.substr(slash+1);
    const std::uint64_t flags=(row.basic?4U:0U)|(row.sd?8U:0U)|(row.reserve?16U:0U);
    require(name==expected_name && little(data,8,8)==row.file.parent &&
        little(data,16,4)==(row.file.directory?1U:2U) && little(data,20,4)==flags &&
        little(data,24,8)==row.file.logical_bytes && little(data,32,8)==row.file.created_sequence &&
        little(data,40,8)==row.file.modified_sequence && little(data,96,8)==row.reserve.value_or(0));
    if(row.basic)require(little(data,52,4)==row.basic->attributes && little(data,56,8)==row.basic->creation_time &&
        little(data,64,8)==row.basic->last_access_time && little(data,72,8)==row.basic->last_write_time &&
        little(data,80,8)==row.basic->change_time);
    const auto sd_at=fixed+static_cast<std::size_t>(name_bytes);
    if(row.sd)require(security_bytes==row.sd->size() &&
        std::equal(row.sd->begin(),row.sd->end(),data.begin()+static_cast<std::ptrdiff_t>(sd_at)));
    else require(security_bytes==0);
    auto at=sd_at+static_cast<std::size_t>(security_bytes);
    std::map<std::uint64_t,Bytes> wanted;
    for(std::uint64_t block=0;block*kNativeExtentBytes<row.payload.size();++block) {
      auto body=authored_block(row,block,true);
      if(!body.empty())wanted.emplace(block,std::move(body));
    }
    require(extent_count==wanted.size());
    for(const auto& [block,body]:wanted) {
      const auto object=little(data,at+8,8);
      require(little(data,at,8)==block && object>1 && seen.insert(object).second &&
          raw.records.at(object).bytes==body && body.size()==kNativeExtentBytes);
      at+=16;bytes+=body.size();
    }
    return at;
  };
  if(storage.kind==NativeImageKind::flat) {
    const auto data=std::span<const std::byte>(raw.records.at(1).bytes);
    std::size_t at=64;
    for(std::size_t i=0;i<expected.size();++i) {
      require(at<data.size());at+=frame(data.subspan(at));
    }
    require(at==data.size());
  }else{
    for(const auto& [inode,row]:by_id) {
      const auto& data=raw.records.at((1ULL<<63)|inode).bytes;
      require(little(data,0,8)==row->file.inode && frame(data)==data.size());
    }
  }
  require(inode_seen.size()==expected.size() && seen.size()==root.extents && seen.size()==3 &&
      bytes==3ULL*kNativeExtentBytes);
  return bytes;
}
void same_compact(const RawAudit& old,const RawAudit& fresh,NativeImageStorage storage) {
  require(old.identity!=fresh.identity && fresh.checkpoint==old.generation+1 &&
      fresh.generation==old.generation+2 && old.records.size()==fresh.records.size() &&
      old.logical==fresh.logical);
  for(const auto& [key,record]:old.records) {
    const auto& next=fresh.records.at(key);auto expected=record.bytes;
    if(key==1)std::copy(fresh.identity.begin(),fresh.identity.end(),expected.begin()+40);
    // Flat replacement receives the initial new generation; paged rebuilding
    // deliberately preserves every source object generation including root 1.
    const auto generation=key==1 && storage.kind==NativeImageKind::flat?
        old.generation+1:record.info.generation;
    require(next.info.id==key && next.info.generation==generation && next.bytes==expected);
    if(key!=1)require(next.info.stored_payload_bytes==record.info.stored_payload_bytes);
  }
}
struct Seed {
  Rows expected;
  std::uint64_t sequence=0,retired=0;
  NativeVolumeSelection floor;
  NativeAllocationUsage usage;
  NativeWorkloadInfo workload;
  StoreCommitInfo measured;
};
Seed seed(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,NativeImageStorage storage,
    StoreIdentity volume,StoreIdentity own_image) {
  const NativeBasicMetadata root_basic{11,12,13,0,0x10},top_basic{21,22,23,24,0x10},
      nested_basic{31,32,33,0,0x10},keep_basic{41,42,43,0,0x20},
      sparse_basic{51,52,53,54,0x20},empty_basic{61,62,63,0,0};
  const auto root_sd=native_security_fixture::descriptor(1);
  const auto top_sd=native_security_fixture::descriptor(2);
  const auto nested_sd=native_security_fixture::descriptor(3);
  const auto keep=native_fixture::data(37,71),tail=native_fixture::data(9,72);
  require(tail.back()!=std::byte{0});
  auto fs=storage.kind==NativeImageKind::flat?
      NativeFileSession::create_volume(h,volume,b,own_image,codec,{},NativeDispositionPolicy::windows_global,
        NativeVolumeRootMetadata{root_basic,root_sd}):
      NativeFileSession::create_paged_volume(h,volume,b,own_image,limits,codec,NativeDispositionPolicy::windows_global,
        NativeVolumeRootMetadata{root_basic,root_sd});
  Seed result;result.floor=fs.volume_info().selection;
  require(result.floor.storage==storage);
  (void)fs.create_entry("top",true,top_basic,top_sd);
  (void)fs.create_entry("top/nested",true,nested_basic,nested_sd);
  const NativePreparedCreateOptions prepared{{true,true,true},{true},{true,true},{false}};
  const NativeSessionCreateOptions ordinary{{true,true,true},{true},{true,true},false};
  auto reserved=fs.create_prepared_storage("top/keep",false,keep_basic,root_sd,
      std::optional<std::uint64_t>{8192},prepared);
  fs.adopt_prepared(reserved.handle);
  require(fs.write_storage_result(reserved.handle,0,keep).bytes==keep.size());
  (void)fs.set_basic_metadata(reserved.handle,keep_basic);
  fs.cleanup(reserved.handle,false);fs.close(reserved.handle);
  auto sparse=fs.create_open("top/nested/sparse",false,sparse_basic,top_sd,ordinary);
  require(fs.write_storage_result(sparse.handle,131068,tail).bytes==tail.size());
  (void)fs.set_basic_metadata(sparse.handle,sparse_basic);
  fs.cleanup(sparse.handle,false);fs.close(sparse.handle);
  (void)fs.create_entry("top/empty",false,empty_basic,nested_sd);
  (void)fs.create_entry("legacy");
  auto retired=fs.create_open("retire",false,empty_basic,root_sd,ordinary);
  result.retired=retired.info.inode;
  fs.set_delete(retired.handle,true);fs.cleanup(retired.handle,true);fs.close(retired.handle);
  result.sequence=fs.flush().sequence;
  const auto stats=fs.stats();
  require(!stats.fenced && !stats.contexts && !stats.cleaned && !stats.delete_requests &&
      !stats.latched_inodes && !fs.retirement_pending() && fs.volume_info().selection==result.floor);
  const auto snap=fs.snapshot();
  require(healthy(snap) && snap.image_storage()==storage && snap.identity()==own_image &&
      snap.sequence()==result.sequence && result.sequence>result.floor.namespace_sequence);
  result.usage=snap.allocation_usage();result.workload=snap.workload_info();result.measured=snap.storage_info();
  Bytes logical_sparse(131077);std::copy(tail.begin(),tail.end(),logical_sparse.begin()+131068);
  auto add=[&](std::string path,bool directory,std::optional<NativeBasicMetadata> basic,
      std::optional<NativeSecurityDescriptor> sd,std::optional<std::uint64_t> reserve,Bytes data) {
    const auto file=snap.stat(path);
    require(file.path==path && file.directory==directory && file.logical_bytes==data.size() &&
        file.inode<result.retired && result.expected.emplace(path,
          Expected{file,basic,std::move(sd),reserve,std::move(data)}).second);
  };
  add("",true,root_basic,root_sd,{},{});add("top",true,top_basic,top_sd,{},{});
  add("top/nested",true,nested_basic,nested_sd,{},{});
  add("top/keep",false,keep_basic,root_sd,8192,keep);
  add("top/nested/sparse",false,sparse_basic,top_sd,{},logical_sparse);
  add("top/empty",false,empty_basic,nested_sd,{},{});
  add("legacy",false,{},{},{},{});
  rows(snap,result.expected,result.sequence);
  reject_native([&]{(void)snap.stat("retire");},Code::not_found);
  require(result.expected.size()==7 && result.retired==8 && h->durable_matches_live() &&
      b->durable_matches_live());
  return result;
}
bool old_ready(const NativeVolumeHeadView& v,const Seed& known,NativeImageStorage storage,StoreIdentity vol,StoreIdentity iid) {
  const auto selected=v.info();
  const auto& fs=v.filesystem();
  return !selected.degraded && selected.selection==known.floor && selected.selection.volume_identity==vol &&
      selected.selection.image_identity==iid && selected.selection.storage==storage &&
      selected.selection.epoch==1 && selected.selection.placement==NativeVolumePlacement::external &&
      !selected.selection.sealed_range && selected.selection.parent_identity==StoreIdentity{} &&
      !selected.selection.parent_checkpoint && fs.image_storage()==storage && fs.identity()==iid &&
      fs.sequence()==known.sequence && known.floor.namespace_sequence<=fs.sequence() &&
      known.floor.minimum_checkpoint<=fs.storage_info().checkpoint_generation &&
      healthy(fs) && same_store(fs.storage_info(),known.measured) &&
      same_usage(fs.allocation_usage(),known.usage) && fs.workload_info()==known.workload;
}
bool new_target(const std::shared_ptr<Ram>& source_head,const std::shared_ptr<Ram>& source_image,
    const std::shared_ptr<Ram>& target_head,const std::shared_ptr<Ram>& target_image,
    StoreIdentity volume,StoreIdentity own_image,StoreIdentity target_volume,StoreIdentity target_id) {
  return separate(source_head,source_image) && separate(source_head,target_head) &&
      separate(source_head,target_image) && separate(source_image,target_head) &&
      separate(source_image,target_image) && separate(target_head,target_image) &&
      target_volume!=StoreIdentity{} && target_id!=StoreIdentity{} && target_volume!=target_id &&
      target_volume!=volume && target_volume!=own_image && target_id!=volume && target_id!=own_image &&
      !target_head->extent() && !target_image->extent() && !target_head->calls && !target_image->calls;
}
unsigned old_refusals(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,const Seed& known,
    NativeImageStorage storage,StoreIdentity vol,StoreIdentity iid,StoreIdentity tv,StoreIdentity ti) {
  const Preserved original_head(*h),original_image(*b);
  const auto empty_head=head(),empty_image=image();unsigned negatives=0;
  require(!new_target(h,b,h,empty_image,vol,iid,tv,ti));++negatives;
  require(!new_target(h,b,empty_head,b,vol,iid,tv,ti));++negatives;
  require(!new_target(h,b,empty_image,empty_image,vol,iid,tv,ti));++negatives;
  require(!new_target(h,b,empty_head,empty_image,vol,iid,vol,ti));++negatives;
  require(!new_target(h,b,empty_head,empty_image,vol,iid,tv,tv));++negatives;
  require(!new_target(h,b,empty_head,empty_image,vol,iid,tv,iid));++negatives;
  // Safe alias controls: the pointed-to Ram objects are live throughout.
  const std::shared_ptr<Ram> same_owner(h,empty_head.get());
  const std::shared_ptr<Ram> same_address(empty_head,h.get());
  require(!new_target(h,b,same_owner,empty_image,vol,iid,tv,ti));++negatives;
  require(!new_target(h,b,same_address,empty_image,vol,iid,tv,ti));++negatives;
  require(new_target(h,b,empty_head,empty_image,vol,iid,tv,ti));
  const auto c_h=head(h->stable),c_b=image(b->stable);
  reject_native([&]{(void)read_head(c_h,c_b,tv,iid);},Code::corrupt);++negatives;
  reject_native([&]{(void)read_head(c_h,c_b,vol,ti);},Code::corrupt);++negatives;
  const auto absent=image();
  reject_native([&]{(void)read_head(c_h,absent,vol,iid);},Code::storage_failure);++negatives;
  if(storage.kind==NativeImageKind::flat) {
    reject_native([&]{(void)NativeFilesystemSnapshot::open_image(c_b,{NativeImageKind::flat,limits.maximum_physical_bytes});},
        Code::invalid_operation);
  }else{
    reject_native([&]{(void)NativeFilesystemSnapshot::open_image(c_b,indexed_storage);},Code::corrupt);
  }
  ++negatives;
  // Genuine degraded reader: corrupt only the first actual legacy selector
  // slot's magic in a detached copy. Both original providers remain intact.
  auto damaged_head=h->stable;require(damaged_head.size()==kVolumeHeadBytes);
  damaged_head[0]^=std::byte{1};
  const auto d_h=head(damaged_head);
  const auto selected=read_head(d_h,c_b,vol,iid);
  require(selected.info().degraded && selected.info().selection==known.floor &&
      !old_ready(selected,known,storage,vol,iid));++negatives;
  rows(selected.filesystem(),known.expected,known.sequence);
  // Both actual selected storage layouts begin slot 0 at offset zero. In
  // each detached copy damage its first magic byte, retaining the peer.
  auto damaged_image=b->stable;require(damaged_image.size()>kStoreCommitUnit);
  damaged_image[0]^=std::byte{1};
  const auto d_b=image(damaged_image);
  const auto surviving=read_head(c_h,d_b,vol,iid);
  require(surviving.filesystem().storage_info().degraded_root &&
      !old_ready(surviving,known,storage,vol,iid));++negatives;
  rows(surviving.filesystem(),known.expected,known.sequence);
  require(!empty_head->calls && !empty_head->extent() && !empty_image->calls && !empty_image->extent() &&
      c_h->calls==0 && c_b->calls==0 && d_h->calls==0 && d_b->calls==0);
  // An actual separately resumed clone retains an unresolved durable
  // pending inode. Direct legacy compact and indexed conversion must both
  // refuse this native snapshot before any target write; ordinary selector
  // open of its separate copied image must refuse, not recover it.
  const auto pending_h=head(h->stable),pending_b=image(b->stable);
  {
    auto owner=NativeFileSession::resume_volume(pending_h,vol,known.floor.epoch,
        [&](const StoreIdentity& wanted)->std::shared_ptr<StoreByteIo>{
          return wanted==iid?pending_b:nullptr;
        },codec,NativeDispositionPolicy::windows_global);
    const NativeSessionCreateOptions ordinary{{true,true,true},{true},{true,true},false};
    const auto descriptor=native_security_fixture::descriptor(1);
    auto pending=owner.create_open("pending",false,NativeBasicMetadata{71,72,73,0,0},descriptor,ordinary);
    owner.set_delete(pending.handle,true);
    (void)owner.flush();
    const auto open=owner.snapshot();
    require(owner.stats().contexts==1 && open.needs_session_recovery() &&
        open.inode_state(pending.info.inode).delete_pending);
    const Preserved held_h(*pending_h),held_b(*pending_b);
    reject_native([&]{(void)NativeFilesystemWriter::compact(open,empty_image,ti,codec);},Code::invalid_operation);
    ++negatives;
    reject_native([&]{(void)open.create_indexed_copy(empty_image,ti,limits,codec);},Code::invalid_operation);
    ++negatives;
    reject_native([&]{(void)read_head(head(pending_h->stable),image(pending_b->stable),vol,iid);},Code::corrupt);
    ++negatives;
    require(empty_image->calls==0 && empty_image->extent()==0);
    held_h.check(*pending_h,true);held_b.check(*pending_b,true);
    owner.cleanup(pending.handle,true);owner.close(pending.handle);
    (void)owner.flush();require(!owner.snapshot().needs_session_recovery() && !owner.stats().contexts);
  }
  original_head.check(*h,false);original_image.check(*b,false);
  return negatives;
}
NativeVolumeSelection publish(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,
    NativeImageStorage storage,StoreIdentity vol,StoreIdentity iid,const RawAudit& audited,std::uint64_t seq) {
  require(h->extent()==0 && h->calls==0 && b->durable_matches_live());
  const auto snap=NativeFilesystemSnapshot::open_image(b,storage);join(snap,audited);
  require(snap.identity()==iid && snap.sequence()==seq);
  const auto prior_calls=b->calls,prior_writes=b->writes,prior_flushes=b->flushes;
  NativeVolumeSelection selection;
  {
    auto owner=NativeVolumeHeadWriter::create(h,vol,snap,NativeVolumePlacement::external,NativeVolumeHeadLayout::legacy);
    const auto info=owner.info();selection=info.selection;require(!info.degraded);
  }
  require(selection.volume_identity==vol && selection.image_identity==iid && selection.storage==storage &&
      selection.epoch==1 && selection.placement==NativeVolumePlacement::external &&
      selection.parent_identity==StoreIdentity{} && !selection.parent_checkpoint && !selection.sealed_range &&
      selection.namespace_sequence==seq && selection.minimum_checkpoint==audited.checkpoint &&
      b->calls==prior_calls+1 && b->writes==prior_writes && b->flushes==prior_flushes+1 &&
      h->extent()==kVolumeHeadBytes && h->writes && h->flushes &&
      h->durable_matches_live() && b->durable_matches_live());
  return selection;
}
void cold_target(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,NativeVolumeSelection selected,
    const RawAudit& measured,const Rows& expected,NativeAllocationUsage usage,NativeWorkloadInfo workload) {
  const Preserved prior_h(*h),prior_b(*b);
  const auto c_h=head(h->stable),c_b=image(b->stable);
  const auto v=read_head(c_h,c_b,selected.volume_identity,selected.image_identity);
  require(!v.info().degraded && v.info().selection==selected &&
      v.filesystem().sequence()==selected.namespace_sequence && v.filesystem().image_storage()==selected.storage &&
      same_usage(v.filesystem().allocation_usage(),usage) && v.filesystem().workload_info()==workload);
  join(v.filesystem(),measured);rows(v.filesystem(),expected,selected.namespace_sequence);
  const auto independently=raw_audit(c_b,selected.storage);
  require(same_raw(measured,independently));
  require(c_h->calls==0 && c_b->calls==0);
  prior_h.check(*h,false);prior_b.check(*b,false);
}
void allocator(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,
    NativeVolumeSelection selection,const Rows& old_rows,std::uint64_t next,std::uint64_t retired) {
  const Preserved prior_h(*h),prior_b(*b);
  const auto c_h=head(h->stable),c_b=image(b->stable);
  std::uint64_t committed=0;
  {
    auto fs=NativeFileSession::resume_volume(c_h,selection.volume_identity,selection.epoch,
        [&](const StoreIdentity& wanted)->std::shared_ptr<StoreByteIo>{
          return wanted==selection.image_identity?c_b:nullptr;
        },codec,NativeDispositionPolicy::windows_global);
    rows(fs.snapshot(),old_rows,selection.namespace_sequence);
    const auto new_id=fs.create_entry("new").created_inodes.at(0);
    require(new_id==next && new_id!=retired);
    committed=fs.flush().sequence;
    require(committed>selection.namespace_sequence && !fs.stats().contexts);
  }
  const auto v=read_head(head(c_h->stable),image(c_b->stable),selection.volume_identity,selection.image_identity);
  require(healthy(v.filesystem()) && v.filesystem().sequence()==committed &&
      v.filesystem().stat("new").inode==next &&
      v.filesystem().stat("top/keep").inode==old_rows.at("top/keep").file.inode);
  reject_native([&]{(void)v.filesystem().stat("retire");},Code::not_found);
  prior_h.check(*h,false);prior_b.check(*b,false);
}
struct IndexedAudit {
  detail::IndexedVolumeRoot root;
  std::map<std::uint64_t,detail::IndexedPathBound> shapes;
  std::uint64_t extent_frame_bytes=0;
};
IndexedAudit indexed_audit(const std::shared_ptr<Ram>& source,const Rows& expected,const RawAudit& raw,
    std::uint64_t sequence) {
  const auto p=PagedObjectStoreSnapshot::open(source,limits);p.verify_all();
  const auto s=p.info();
  require(p.identity()==raw.identity && s.generation==raw.generation && s.checkpoint_generation==raw.checkpoint &&
      s.physical_end==raw.physical && s.objects==raw.records.size() && s.mirrored_payloads &&
      !s.degraded_roots && !s.degraded_metadata && !s.degraded_payloads);
  const auto bytes=p.read(1);require(bytes==raw.records.at(1).bytes);
  const detail::IndexedVolumeView v(p,bytes);
  v.verify_all();
  IndexedAudit result{v.root(),{},0};
  const detail::NativeNameIndex index(p);
  std::set<std::uint64_t> selected_extents;
  require(result.root.identity==raw.identity && result.root.sequence==sequence &&
      result.root.inodes==expected.size() && !result.root.active_lifetimes && !result.root.retiring_inodes &&
      !result.root.detached_inodes && !result.root.shared_members && !result.root.shared_bases &&
      !result.root.inline_files && !result.root.packed_inodes && result.root.format==2);
  for(const auto& [path,row]:expected) {
    const auto n=v.inode(row.file.inode);
    require(n.inode==row.file.inode && n.parent==row.file.parent && n.size==row.file.logical_bytes &&
        n.born==row.file.created_sequence && n.modified==row.file.modified_sequence &&
        n.directory==row.file.directory && n.basic==row.basic && n.security==row.sd &&
        n.allocation==row.reserve && n.lifetime==detail::IndexedLifetime::linked && n.inline_data.empty());
    const auto leaf=path.empty()?std::string{}:path.substr(path.find_last_of('/')==std::string::npos?
        0:path.find_last_of('/')+1);
    require(n.name==leaf);
    for(std::uint64_t block=0;block*kNativeExtentBytes<row.payload.size();++block) {
      const auto wanted=authored_block(row,block,false);
      const auto object=index.find(detail::native_extent_key(n.inode,block));
      if(wanted.empty()){require(!object);continue;}
      require(object && selected_extents.insert(*object).second);
      const auto extent=p.read(*object);
      constexpr auto header=detail::kIndexedExtentHeaderBytes;
      require(extent.size()==header+wanted.size() && raw.records.at(*object).bytes==extent &&
          std::string(reinterpret_cast<const char*>(extent.data()),8)=="FLTXPE01" &&
          little(extent,8,8)==row.file.inode && little(extent,16,8)==block &&
          std::equal(wanted.begin(),wanted.end(),extent.begin()+static_cast<std::ptrdiff_t>(header)));
      result.extent_frame_bytes+=extent.size();
    }
    if(n.shape) {
      require(n.directory && result.shapes.emplace(n.inode,n.shape->bound()).second);
      // Independent complete histogram from authored ASCII descendants.
      // One contribution per actual immediate child; the two axes have
      // independent maxima across that child's subtree.
      using Histogram=std::map<std::uint16_t,std::uint64_t>;
      Histogram unit_counts,component_counts;
      const auto prefix=path.empty()?std::string{}:path+"/";
      for(const auto& [child,entry]:expected)if(entry.file.inode!=n.inode && entry.file.parent==n.inode) {
        require(child.starts_with(prefix) && child.size()>prefix.size());
        const auto child_leaf=child.substr(prefix.size());
        require(child_leaf.find('/')==std::string::npos && child_leaf.size()<=100);
        std::uint16_t units=static_cast<std::uint16_t>(child_leaf.size()),components=1;
        const auto child_prefix=child+"/";
        for(const auto& [descendant,desc]:expected)if(descendant.starts_with(child_prefix)) {
          require(desc.file.inode!=entry.file.inode && descendant.size()>prefix.size());
          const auto relative=descendant.substr(prefix.size());
          require(relative.size()<=100);
          units=(std::max)(units,static_cast<std::uint16_t>(relative.size()));
          components=(std::max)(components,static_cast<std::uint16_t>(1+std::count(relative.begin(),relative.end(),'/')));
        }
        ++unit_counts[units];++component_counts[components];
      }
      const auto matches=[](const auto& observed,const Histogram& wanted) {
        if(observed.size()!=wanted.size())return false;
        auto at=wanted.begin();
        for(const auto& bucket:observed) {
          if(bucket.bound!=at->first || bucket.children!=at->second)return false;
          ++at;
        }
        return true;
      };
      require(matches(n.shape->units,unit_counts) && matches(n.shape->components,component_counts));
      const auto units=unit_counts.empty()?std::uint16_t{0}:unit_counts.rbegin()->first;
      const auto components=component_counts.empty()?std::uint16_t{0}:component_counts.rbegin()->first;
      require(n.shape->bound()==detail::IndexedPathBound{units,components});
    }
  }
  require(selected_extents.size()==result.root.extents && selected_extents.size()==3 &&
      result.root.next_extent==selected_extents.size()+1 &&
      result.extent_frame_bytes==3ULL*detail::kIndexedExtentHeaderBytes+37+65536+5);
  return result;
}
struct Backfilled {
  RawAudit converted;
  detail::IndexedVolumeRoot final_root;
  Rows expected;
  unsigned scanning=0,published=0;
  std::uint64_t baseline_calls=0,baseline_flushes=0;
};
Backfilled backfill(const std::shared_ptr<Ram>& live,const RawAudit& initial,const Rows& original,
    const IndexedAudit& imported) {
  require(imported.shapes.empty() && !imported.root.directory_shapes && !imported.root.directory_backfill_complete);
  const auto old_copy=image(live->stable);const Preserved preserved(*old_copy);
  Backfilled result;result.expected=original;
  auto current=imported;auto raw=initial;
  {
    const Preserved before_resume(*live);
    auto writer=NativeFilesystemWriter::resume(PagedObjectStoreWriter::resume(live,
        initial.identity,initial.generation,limits,codec));
    require(!writer.poisoned() && writer.directory_backfill_pending());
    require(live->writes==before_resume.writes && live->write_bytes==before_resume.write_bytes &&
        live->stable==before_resume.bytes && live->live==before_resume.bytes &&
        live->calls>=before_resume.calls && live->flushes>=before_resume.flushes);
    result.baseline_calls=live->calls-before_resume.calls;
    result.baseline_flushes=live->flushes-before_resume.flushes;
    require(result.baseline_calls==result.baseline_flushes);
    for(unsigned opportunities=0;writer.directory_backfill_pending();++opportunities) {
      require(opportunities<64);
      const Preserved before(*live);
      const auto step=writer.advance_directory_backfill();
      require(live->durable_matches_live() && !writer.poisoned());
      const auto c=image(live->stable);const auto native=NativeFilesystemSnapshot::open_image(c,indexed_storage);
      auto next_raw=raw_audit(c,indexed_storage);
      join(native,next_raw);
      auto wanted=current.root;
      if(step==NativeDirectoryBackfillStep::scanning) {
        ++result.scanning;before.check(*live,true);
        require(next_raw.generation==raw.generation && next_raw.checkpoint==raw.checkpoint);
      }else{
        require(step==NativeDirectoryBackfillStep::published && result.published<3);
        require(live->writes>before.writes && live->flushes>before.flushes &&
            next_raw.generation==raw.generation+2 && next_raw.checkpoint==raw.generation+1);
        ++result.published;++wanted.sequence;wanted.directory_shapes=true;
        // Exact deterministic child-before-parent publication. No file
        // modified_sequence change is permitted, and no fabricated metadata.
        const std::array<std::string_view,3> order{"top/nested","top",""};
        const auto changed=std::string(order.at(result.published-1));
        result.expected.at(changed).file.modified_sequence=wanted.sequence;
        wanted.directory_backfill_complete=result.published==3;
      }
      rows(native,result.expected,wanted.sequence);
      const auto observed=indexed_audit(c,result.expected,next_raw,wanted.sequence);
      require(observed.root==wanted && observed.extent_frame_bytes==imported.extent_frame_bytes);
      if(step==NativeDirectoryBackfillStep::scanning)require(observed.shapes==current.shapes);
      else {
        require(observed.shapes.size()==current.shapes.size()+1);
        for(const auto& [inode,shape]:current.shapes)require(observed.shapes.at(inode)==shape);
        const std::array<std::string_view,3> order{"top/nested","top",""};
        require(observed.shapes.contains(result.expected.at(std::string(order.at(result.published-1))).file.inode));
      }
      require(c->calls==0);
      current=observed;raw=std::move(next_raw);
    }
    require(result.scanning && result.published==3 && current.root.directory_backfill_complete &&
        current.shapes.size()==3 && !writer.directory_backfill_pending());
    const Preserved before_flush(*live);
    const auto barrier=writer.flush();
    require(barrier.sequence==current.root.sequence && live->stable==before_flush.bytes &&
        live->live==before_flush.bytes && live->writes==before_flush.writes &&
        live->write_bytes==before_flush.write_bytes && live->flushes==before_flush.flushes+1 &&
        live->calls==before_flush.calls+1);
  }
  result.converted=raw_audit(image(live->stable),indexed_storage);
  result.final_root=current.root;
  require(same_raw(result.converted,raw));
  const auto old_snap=NativeFilesystemSnapshot::open_image(old_copy,indexed_storage);
  join(old_snap,initial);rows(old_snap,original,imported.root.sequence);
  const auto old_raw=raw_audit(old_copy,indexed_storage);
  require(same_raw(old_raw,initial));
  const auto old_audit=indexed_audit(old_copy,original,old_raw,imported.root.sequence);
  require(old_audit.root==imported.root && old_audit.shapes.empty());
  preserved.check(*old_copy,true);return result;
}
// Preserve the established native_fixture::ReadTrace and ReadTraceCounters
// shapes, but use an independent authored EOF/hole cohort. Only snapshot
// direct/batch are selected here; the stock retained Paged writer arm is
// deliberately not reused for these old flat images.
struct ReadTotals {
  std::uint64_t audits=0,cells=0,requests=0,requested=0,returned=0,zero=0,baselines=0;
  std::uint64_t head_baselines=0,opens=0,closes=0,refusals=0,segments=0;
};
using TraceCounter=native_fixture::ReadTraceCounters;
using ReadTrace=native_fixture::ReadTrace;
constexpr std::array<std::string_view,4> read_paths{"top/keep","top/nested/sparse","top/empty","legacy"};
struct TraceShape {std::uint64_t requests,requested,returned,zero;};
constexpr std::array<TraceShape,5> read_shapes{{
    {4,131118,131114,2},{10,4149,4118,5},{96,4416,4416,0},{64,512,240,16},{6,5,0,6}}};
std::array<ReadTrace,5> migration_read_traces() {
  std::array<ReadTrace,5> traces{{
      {"whole",{{0,0,38},{1,0,131078},{2,0,1},{3,0,1}}},
      {"boundary",{{1,0,4096},{1,65534,4},{1,131066,12},{1,131072,8},{1,131077,8},
          {1,131078,8},{0,35,8},{0,37,1},{0,0,0},{3,0,4}}},
      {"hot-partial",{}},{"interleaved-short",{}},
      {"zero-return",{{0,37,1},{1,131077,1},{1,131078,1},{3,0,1},{2,0,1},{0,0,0}}}}};
  for(unsigned cycle=0;cycle<32;++cycle) {
    traces[2].requests.push_back({0,4,8});traces[2].requests.push_back({1,131068,2});
    traces[2].requests.push_back({1,65540,128});
  }
  for(unsigned cycle=0;cycle<16;++cycle) {
    traces[3].requests.push_back({0,35,8});traces[3].requests.push_back({1,131072,8});
    traces[3].requests.push_back({1,0,8});traces[3].requests.push_back({3,0,8});
  }
  return traces;
}
TraceCounter read_delta(const TraceCounter& after,const TraceCounter& before) {
  require(after.bytes>=before.bytes && after.calls>=before.calls &&
      after.writes==before.writes && after.fences==before.fences);
  return after-before;
}
bool same_reads(const TraceCounter& a,const TraceCounter& b) {
  return a.bytes==b.bytes && a.calls==b.calls && a.writes==b.writes && a.fences==b.fences;
}
void append_trace_word(Bytes& bytes,std::uint64_t value) {
  for(unsigned i=0;i<8;++i)bytes.push_back(static_cast<std::byte>((value>>(8*i))&0xffU));
}
template<class Range> std::string read_hex(const Range& bytes) {
  std::string result;result.reserve(bytes.size()*2);
  constexpr std::string_view glyph="0123456789abcdef";
  for(const auto b:bytes) {
    const auto n=std::to_integer<unsigned>(b);
    result.push_back(glyph[n>>4]);result.push_back(glyph[n&15]);
  }
  return result;
}
const char* read_kind(NativeImageStorage storage) {
  if(storage.kind==NativeImageKind::flat)return "flat";
  if(storage.kind==NativeImageKind::paged)return "paged";
  require(storage.kind==NativeImageKind::indexed_paged);return "indexed";
}
// This is a deliberately bounded in-process selected-image observation.
// The independent audit clone verifies the complete native/root/object
// inventory; each measured clone starts uncached at the native snapshot
// boundary. The public open itself may read eagerly. Do not mix its lower
// calls with the later range phase or infer physical media/cache state.
void read_admit(const NativeFilesystemSnapshot& snapshot,NativeImageStorage storage,
    const RawAudit& expected,std::uint64_t sequence) {
  const auto s=snapshot.storage_info();
  require(snapshot.identity()==expected.identity && snapshot.image_storage()==storage &&
      snapshot.sequence()==sequence && !snapshot.needs_session_recovery() &&
      s.replicated_checkpoint && !s.degraded_checkpoint && !s.degraded_root &&
      s.generation==expected.generation && s.checkpoint_generation==expected.checkpoint &&
      s.physical_end==expected.physical && s.objects==expected.records.size() &&
      s.logical_bytes==expected.logical && s.stored_payload_bytes==expected.stored);
}
std::string read_phase(const TraceCounter& counter) {
  require(!counter.writes && !counter.fences);
  // Format is lower requested read calls/bytes, NOT successfully transferred
  // physical sectors, decoded bytes or wall-clock time.
  return std::to_string(counter.calls)+"/"+std::to_string(counter.bytes);
}
// Pure authored request/delivery oracle shared by snapshot and retained
// modes. It has no provider handle or authority and cannot issue a read.
struct PreparedMigrationReads {
  std::vector<NativeInodeReadRange> ranges;
  Bytes request_wire,expected_wire;
  std::uint64_t requested=0,returned=0,zeros=0;
};
PreparedMigrationReads prepare_migration_reads(const Rows& expected,const ReadTrace& trace,
    const TraceShape& wanted,const std::array<std::uint64_t,read_paths.size()>& inodes) {
  PreparedMigrationReads plan;
  require(trace.requests.size()<=1024 && trace.requests.size()==wanted.requests);
  plan.ranges.reserve(trace.requests.size());
  for(const auto& req:trace.requests) {
    require(req.file<inodes.size() && inodes[req.file] && plan.requested<=kNativeMaxReadBytes &&
        req.bytes<=kNativeMaxReadBytes-plan.requested);
    const auto& authored=expected.at(std::string(read_paths[req.file])).payload;
    const auto extent=static_cast<std::uint64_t>(authored.size());
    const auto size=req.offset>=extent?0:std::min<std::uint64_t>(req.bytes,extent-req.offset);
    plan.requested+=req.bytes;plan.returned+=size;plan.zeros+=size==0?1U:0U;
    plan.ranges.push_back({inodes[req.file],req.offset,req.bytes});
    append_trace_word(plan.request_wire,req.file);append_trace_word(plan.request_wire,inodes[req.file]);
    append_trace_word(plan.request_wire,req.offset);append_trace_word(plan.request_wire,req.bytes);
    append_trace_word(plan.expected_wire,size);
    if(size) {
      const auto first=authored.begin()+static_cast<std::ptrdiff_t>(req.offset);
      plan.expected_wire.insert(plan.expected_wire.end(),first,first+static_cast<std::ptrdiff_t>(size));
    }
  }
  require(plan.requested==wanted.requested && plan.returned==wanted.returned && plan.zeros==wanted.zero &&
      plan.request_wire.size()==trace.requests.size()*32 &&
      plan.expected_wire.size()==trace.requests.size()*8+plan.returned);
  return plan;
}
Bytes verify_migration_reads_span(const Rows& expected,const ReadTrace& trace,
    const PreparedMigrationReads& plan,std::span<const Bytes> results) {
  require(results.size()==plan.ranges.size());
  std::uint64_t observed=0,observed_zero=0;
  Bytes delivered_wire;
  for(std::size_t i=0;i<results.size();++i) {
    const auto& req=trace.requests[i];const auto& result=results[i];
    const auto& authored=expected.at(std::string(read_paths[req.file])).payload;
    const auto extent=static_cast<std::uint64_t>(authored.size());
    const auto size=req.offset>=extent?0:std::min<std::uint64_t>(req.bytes,extent-req.offset);
    require(result.size()==size);
    if(size)require(std::equal(result.begin(),result.end(),
        authored.begin()+static_cast<std::ptrdiff_t>(req.offset)));
    observed+=result.size();observed_zero+=result.empty()?1U:0U;
    append_trace_word(delivered_wire,result.size());
    delivered_wire.insert(delivered_wire.end(),result.begin(),result.end());
  }
  require(observed==plan.returned && observed_zero==plan.zeros && delivered_wire==plan.expected_wire);
  return delivered_wire;
}
Bytes verify_migration_reads(const Rows& expected,const ReadTrace& trace,
    const PreparedMigrationReads& plan,const std::vector<Bytes>& results) {
  return verify_migration_reads_span(expected,trace,plan,std::span<const Bytes>(results));
}

TraceCounter migration_read_cell(const std::shared_ptr<Ram>& source,const std::shared_ptr<Ram>& audited,
    std::string_view origin,std::string_view stage,NativeImageStorage storage,
    const RawAudit& bound,std::uint64_t sequence,const Rows& expected,const ReadTrace& trace,
    const TraceShape& wanted,bool batch,ReadTotals& total) {
  const auto backing=image(source->stable);
  require(separate(backing,source) && separate(backing,audited) && backing->stable==audited->stable &&
      backing->failure_unit==source->failure_unit && backing->capacity==source->capacity);
  const Preserved frozen(*backing);
  const auto start=TraceCounter::sample(*backing);
  require(!start.calls && !start.bytes && !start.writes && !start.fences && !backing->calls);
  TraceCounter open{},admit{},lookup{},data{},after_data{};
  PreparedMigrationReads plan;
  Bytes delivered_wire;
  {
    const auto snapshot=NativeFilesystemSnapshot::open_image(backing,storage);
    const auto opened=TraceCounter::sample(*backing);open=read_delta(opened,start);
    read_admit(snapshot,storage,bound,sequence);
    const auto admitted=TraceCounter::sample(*backing);admit=read_delta(admitted,opened);
    std::array<std::uint64_t,read_paths.size()> inodes{};
    std::set<std::uint64_t> unique;
    for(std::size_t i=0;i<read_paths.size();++i) {
      const auto& authored=expected.at(std::string(read_paths[i]));
      const auto f=snapshot.stat(read_paths[i]);
      require(!f.directory && same_row(f,authored.file) &&
          same_row(snapshot.stat_inode(f.inode),authored.file) &&
          f.logical_bytes==authored.payload.size() && unique.insert(f.inode).second);
      inodes[i]=f.inode;
    }
    const auto resolved=TraceCounter::sample(*backing);lookup=read_delta(resolved,admitted);
    plan=prepare_migration_reads(expected,trace,wanted,inodes);
    require(same_reads(TraceCounter::sample(*backing),resolved));
    std::vector<Bytes> results;
    if(batch)results=snapshot.read_inode_ranges(plan.ranges);
    else {
      results.reserve(plan.ranges.size());
      for(const auto& r:plan.ranges)results.push_back(snapshot.read_inode(r.inode,r.offset,r.bytes));
    }
    after_data=TraceCounter::sample(*backing);data=read_delta(after_data,resolved);
    delivered_wire=verify_migration_reads(expected,trace,plan,results);
    require(same_reads(TraceCounter::sample(*backing),after_data));
  }
  const auto retired=read_delta(TraceCounter::sample(*backing),after_data);
  frozen.check(*backing,true);
  require(backing->stable==source->stable && backing->stable==audited->stable);
  const auto request_digest=read_hex(detail::record_digest(plan.request_wire));
  const auto response_digest=read_hex(detail::record_digest(delivered_wire));
  const auto ratio=plan.returned?std::to_string(data.bytes)+"/"+std::to_string(plan.returned):std::string{"NA"};
  const auto q=[](std::uint64_t n){return static_cast<unsigned long long>(n);};
  std::printf("migration-read cohort=%.*s stage=%.*s api=%s trace=%.*s req=%llu requested=%llu returned=%llu zero=%llu request=%s response=%s open=%s admit=%s lookup=%s range=%s retire=%s range_amp=%s mut_calls=0 mut_writes=0 mut_bytes=0 mut_flushes=0\n",
      static_cast<int>(origin.size()),origin.data(),static_cast<int>(stage.size()),stage.data(),batch?"batch":"direct",
      static_cast<int>(trace.name.size()),trace.name.data(),q(trace.requests.size()),q(plan.requested),q(plan.returned),q(plan.zeros),
      request_digest.c_str(),response_digest.c_str(),read_phase(open).c_str(),read_phase(admit).c_str(),
      read_phase(lookup).c_str(),read_phase(data).c_str(),read_phase(retired).c_str(),ratio.c_str());
  ++total.cells;total.requests+=trace.requests.size();total.requested+=plan.requested;
  total.returned+=plan.returned;total.zero+=plan.zeros;
  return data;
}

// A retained native writer is not a read-only snapshot and its genuine
// baseline fence can do work. This restricted healthy-copy cohort permits
// exactly the one real recovery flush and no repair/write/extent change.
void retained_baseline(const Ram& backing,const Preserved& before,
    const TraceCounter& started,const TraceCounter& resumed) {
  require(backing.stable==before.bytes && backing.live==before.bytes &&
      backing.extent()==before.bytes.size() && backing.calls==before.calls+1 &&
      backing.flushes==before.flushes+1 && backing.writes==before.writes &&
      backing.write_bytes==before.write_bytes && resumed.calls>=started.calls &&
      resumed.bytes>=started.bytes && resumed.writes==started.writes &&
      resumed.fences==started.fences+1 && backing.read_bytes_at_flush>0 &&
      backing.read_bytes_at_flush<=resumed.bytes);
}
void migration_retained_cell(const std::shared_ptr<Ram>& source,const std::shared_ptr<Ram>& audited,
    std::string_view origin,std::string_view stage,NativeImageStorage storage,
    const RawAudit& bound,std::uint64_t sequence,const Rows& expected,const ReadTrace& trace,
    const TraceShape& wanted,ReadTotals& total) {
  const auto backing=image(source->stable);
  require(separate(backing,source) && separate(backing,audited) && backing->stable==audited->stable &&
      backing->failure_unit==source->failure_unit && backing->capacity==source->capacity);
  const Preserved frozen(*backing);
  const auto start=TraceCounter::sample(*backing);
  require(!start.calls && !start.bytes && !start.writes && !start.fences && !backing->calls);
  std::optional<NativeFilesystemWriter> writer;
  std::optional<Preserved> after_fence;
  TraceCounter resumed{},admitted{};
  const auto baseline=[&] {
    resumed=TraceCounter::sample(*backing);
    retained_baseline(*backing,frozen,start,resumed);
    after_fence.emplace(*backing);
  };
  if(storage.kind==NativeImageKind::flat) {
    auto objects=ObjectStoreWriter::resume(backing,bound.identity,bound.generation,codec);
    baseline();
    writer.emplace(NativeFilesystemWriter::resume(std::move(objects)));
  }else{
    require(storage.kind==NativeImageKind::paged || storage.kind==NativeImageKind::indexed_paged);
    auto objects=PagedObjectStoreWriter::resume(backing,bound.identity,bound.generation,
        {storage.maximum_physical_bytes},codec);
    baseline();
    writer.emplace(NativeFilesystemWriter::resume(std::move(objects)));
  }
  admitted=TraceCounter::sample(*backing);
  require(writer && after_fence && !writer->poisoned());
  after_fence->check(*backing,true);
  const auto native_admit=read_delta(admitted,resumed);
  // Genuine current selected view from the same retained writer. Drop that
  // snapshot before the typed, current writer lookup and range calls.
  {
    const auto selected=writer->snapshot();
    read_admit(selected,storage,bound,sequence);
  }
  const auto snapshot_checked=TraceCounter::sample(*backing);
  const auto snapshot_admit=read_delta(snapshot_checked,admitted);
  std::array<std::uint64_t,read_paths.size()> inodes{};
  std::set<std::uint64_t> unique;
  for(std::size_t i=0;i<read_paths.size();++i) {
    const auto& authored=expected.at(std::string(read_paths[i]));
    const auto f=writer->inspect_path(read_paths[i]);
    const auto by_inode=writer->inspect_inode(f.info.inode);
    require(!f.delete_pending && !f.unlinked && !f.info.directory &&
        !by_inode.delete_pending && !by_inode.unlinked && same_row(f.info,authored.file) &&
        same_row(by_inode.info,authored.file) && f.info.logical_bytes==authored.payload.size() &&
        unique.insert(f.info.inode).second);
    inodes[i]=f.info.inode;
  }
  const auto resolved=TraceCounter::sample(*backing);
  const auto lookup=read_delta(resolved,snapshot_checked);
  const auto plan=prepare_migration_reads(expected,trace,wanted,inodes);
  require(same_reads(TraceCounter::sample(*backing),resolved));
  std::vector<Bytes> results;results.reserve(plan.ranges.size());
  for(const auto& r:plan.ranges) {
    // Actual foreground owner uses its CPU-only checked read path. No
    // prepared accelerator, shared read route or invented cache identity.
    results.push_back(writer->read_inode(r.inode,r.offset,r.bytes,nullptr,nullptr));
  }
  const auto after_data=TraceCounter::sample(*backing);
  const auto data=read_delta(after_data,resolved);
  const auto delivered_wire=verify_migration_reads(expected,trace,plan,results);
  require(!writer->poisoned() && same_reads(TraceCounter::sample(*backing),after_data));
  writer.reset();
  const auto retired=TraceCounter::sample(*backing);
  const auto retirement=read_delta(retired,after_data);
  after_fence->check(*backing,true);
  require(backing->stable==audited->stable && backing->stable==source->stable);
  // This fresh open follows retirement of the actual provider writer.
  // Distinguish it and the full postcheck from data-phase lower reads.
  TraceCounter post_opened{},post_checked{};
  {
    const auto final=NativeFilesystemSnapshot::open_image(backing,storage);
    post_opened=TraceCounter::sample(*backing);
    read_admit(final,storage,bound,sequence);
    join(final,bound);rows(final,expected,sequence);
    const auto raw=raw_audit(backing,storage);require(same_raw(bound,raw));
    post_checked=TraceCounter::sample(*backing);
  }
  const auto post_retired=TraceCounter::sample(*backing);
  after_fence->check(*backing,true);
  retained_baseline(*backing,frozen,start,TraceCounter::sample(*backing));
  require(backing->stable==source->stable && backing->stable==audited->stable);
  const TraceCounter store_resume{resumed.bytes-start.bytes,resumed.calls-start.calls,0,0};
  const auto request_digest=read_hex(detail::record_digest(plan.request_wire));
  const auto response_digest=read_hex(detail::record_digest(delivered_wire));
  const auto ratio=plan.returned?std::to_string(data.bytes)+"/"+std::to_string(plan.returned):std::string{"NA"};
  const auto q=[](std::uint64_t n){return static_cast<unsigned long long>(n);};
  std::printf("migration-retained cohort=%.*s stage=%.*s trace=%.*s req=%llu requested=%llu returned=%llu zero=%llu request=%s response=%s store_resume=%s baseline_calls=1 baseline_flushes=1 resume_fence_read_bytes=%llu native_admit=%s snapshot_admit=%s lookup=%s range=%s retire=%s post_open=%s post_verify=%s post_retire=%s range_amp=%s post_mut_calls=0 post_mut_writes=0 post_mut_bytes=0 post_mut_flushes=0\n",
      static_cast<int>(origin.size()),origin.data(),static_cast<int>(stage.size()),stage.data(),
      static_cast<int>(trace.name.size()),trace.name.data(),q(trace.requests.size()),q(plan.requested),
      q(plan.returned),q(plan.zeros),request_digest.c_str(),response_digest.c_str(),read_phase(store_resume).c_str(),
      q(backing->read_bytes_at_flush),read_phase(native_admit).c_str(),read_phase(snapshot_admit).c_str(),
      read_phase(lookup).c_str(),read_phase(data).c_str(),read_phase(retirement).c_str(),
      read_phase(read_delta(post_opened,retired)).c_str(),read_phase(read_delta(post_checked,post_opened)).c_str(),
      read_phase(read_delta(post_retired,post_checked)).c_str(),ratio.c_str());
  ++total.cells;++total.baselines;total.requests+=trace.requests.size();total.requested+=plan.requested;
  total.returned+=plan.returned;total.zero+=plan.zeros;
}

void migration_read_profile(std::string_view origin,std::string_view stage,
    const std::shared_ptr<Ram>& source,NativeImageStorage storage,const RawAudit& selected,
    const Rows& expected,std::uint64_t sequence,const NativeVolumeSelection* selector,ReadTotals& total,bool retained) {
  const Preserved original(*source);
  if(selector)require(selector->image_identity==selected.identity && selector->storage==storage &&
      selector->namespace_sequence<=sequence && selector->minimum_checkpoint<=selected.checkpoint &&
      selector->epoch==1 && selector->placement==NativeVolumePlacement::external);
  const auto audited=image(source->stable);
  require(separate(source,audited) && audited->stable==source->stable &&
      audited->failure_unit==source->failure_unit && audited->capacity==source->capacity);
  const Preserved audit_preserved(*audited);
  const auto start=TraceCounter::sample(*audited);
  require(!start.calls && !start.bytes && !start.writes && !start.fences && !audited->calls);
  const auto raw=raw_audit(audited,storage);
  require(same_raw(selected,raw));
  const auto storage_checked=TraceCounter::sample(*audited);
  TraceCounter opened{},checked{};
  {
    const auto snap=NativeFilesystemSnapshot::open_image(audited,storage);
    opened=TraceCounter::sample(*audited);
    read_admit(snap,storage,selected,sequence);
    join(snap,raw);rows(snap,expected,sequence);
    checked=TraceCounter::sample(*audited);
  }
  const auto audit_retired=TraceCounter::sample(*audited);
  audit_preserved.check(*audited,true);
  require(audited->stable==source->stable);
  const auto digest=read_hex(detail::record_digest(source->stable));
  const auto identity=read_hex(selected.identity);
  const auto q=[](std::uint64_t n){return static_cast<unsigned long long>(n);};
  const auto floor=selector?std::to_string(selector->namespace_sequence)+"/"+
      std::to_string(selector->minimum_checkpoint):std::string{"none"};
  std::printf("migration-image cohort=%.*s stage=%.*s kind=%s identity=%s generation=%llu checkpoint=%llu sequence=%llu selector_floor=%s source=%s extent=%llu selected_end=%llu objects=%zu logical=%llu stored=%llu audit_raw=%s audit_open=%s audit_verified_rows=%s audit_retire=%s mut_calls=0 mut_writes=0 mut_bytes=0 mut_flushes=0\n",
      static_cast<int>(origin.size()),origin.data(),static_cast<int>(stage.size()),stage.data(),read_kind(storage),
      identity.c_str(),q(selected.generation),q(selected.checkpoint),q(sequence),floor.c_str(),digest.c_str(),
      q(source->extent()),q(selected.physical),selected.records.size(),q(selected.logical),q(selected.stored),
      read_phase(read_delta(storage_checked,start)).c_str(),read_phase(read_delta(opened,storage_checked)).c_str(),
      read_phase(read_delta(checked,opened)).c_str(),read_phase(read_delta(audit_retired,checked)).c_str());
  ++total.audits;
  // Real hole0 versus allocated zero prefix in block1 was proved by V44's
  // old/new extent audit; these are separate fixed requests in this trace.
  const auto traces=migration_read_traces();
  for(std::size_t i=0;i<traces.size();++i) {
    if(retained) {
      migration_retained_cell(source,audited,origin,stage,storage,selected,sequence,expected,
          traces[i],read_shapes[i],total);
    }else{
      const auto d=migration_read_cell(source,audited,origin,stage,storage,selected,sequence,expected,
          traces[i],read_shapes[i],false,total);
      const auto b=migration_read_cell(source,audited,origin,stage,storage,selected,sequence,expected,
          traces[i],read_shapes[i],true,total);
      // Stock legacy read_inode_ranges really loops read_inode; do not
      // extrapolate an improvement or impose an indexed-cache win.
      if(storage.kind!=NativeImageKind::indexed_paged)require(same_reads(d,b));
    }
  }
  audit_preserved.check(*audited,true);
  require(same_reads(TraceCounter::sample(*audited),audit_retired));
  original.check(*source,false);
}

// Separate selector-backed session mode. Retained raw-image writers are not
// evidence of a volume owner or file-context lifecycle. This cohort owns a
// fresh, healthy, controlled pair per cell; it never lends original providers
// to the writer, nor supplies a filesystem authorization or OS-cache claim.
struct VolumeReads {
  TraceCounter h{},b{};
  static VolumeReads sample(const Ram& head,const Ram& image) {
    return {TraceCounter::sample(head),TraceCounter::sample(image)};
  }
};
VolumeReads volume_read_delta(const VolumeReads& after,const VolumeReads& before) {
  return {read_delta(after.h,before.h),read_delta(after.b,before.b)};
}
bool same_volume_reads(const VolumeReads& a,const VolumeReads& b) {
  return same_reads(a.h,b.h) && same_reads(a.b,b.b);
}
std::string volume_read_phase(const VolumeReads& reads) {
  return read_phase(reads.h)+","+read_phase(reads.b); // head calls/bytes,image calls/bytes
}
TraceCounter volume_startup(const Ram& backing,const Preserved& before,
    const TraceCounter& started,const TraceCounter& resumed,std::uint64_t fences) {
  require(backing.stable==before.bytes && backing.live==before.bytes &&
      backing.extent()==before.bytes.size() && backing.calls==before.calls+fences &&
      backing.flushes==before.flushes+fences && backing.writes==before.writes &&
      backing.write_bytes==before.write_bytes && resumed.calls>=started.calls &&
      resumed.bytes>=started.bytes && resumed.writes==started.writes &&
      resumed.fences==started.fences+fences && backing.read_bytes_at_flush>0 &&
      backing.read_bytes_at_flush<=resumed.bytes);
  return {resumed.bytes-started.bytes,resumed.calls-started.calls,0,0};
}
template<class F> void reject_session(F&& f,NativeSessionErrorCode code,
    const std::source_location at=std::source_location::current()) {
  bool refused=false;
  try{f();}catch(const NativeSessionError& e){refused=e.code()==code;}
  require(refused,at);
}
void session_lifetime(const NativeFileSession& session,std::uint32_t opened,std::uint32_t cleaned) {
  const auto status=session.stats();
  require(!session.poisoned() && !status.fenced && status.contexts==opened && status.cleaned==cleaned &&
      !status.delete_requests && !status.latched_inodes && !session.retirement_pending());
}
void selected_volume(const NativeVolumeHeadInfo& info,const NativeVolumeSelection& selected) {
  require(!info.degraded && info.selection==selected);
}
template<std::size_t N> void distinct_read_roles(const std::array<std::shared_ptr<Ram>,N>& roles) {
  for(std::size_t i=0;i<roles.size();++i)
    for(std::size_t j=i+1;j<roles.size();++j)require(separate(roles[i],roles[j]));
}
struct VolumeSegment {
  std::string_view name;
  std::uint64_t requests=0,requested=0,returned=0,zero=0;
  std::string request,response;
  VolumeReads range;
};
void migration_volume_cell(const std::shared_ptr<Ram>& source_h,const std::shared_ptr<Ram>& source_b,
    const std::shared_ptr<Ram>& audit_h,const std::shared_ptr<Ram>& audit_b,
    std::string_view origin,std::string_view stage,const NativeVolumeSelection& selector,
    const RawAudit& bound,std::uint64_t sequence,const Rows& expected,const ReadTrace& trace,
    const TraceShape& wanted,ReadTotals& total,const std::array<ReadTrace,5>* components=nullptr) {
  const auto h=head(source_h->stable),b=image(source_b->stable);
  distinct_read_roles(std::array{source_h,source_b,audit_h,audit_b,h,b});
  require(h->stable==audit_h->stable && b->stable==audit_b->stable &&
      h->failure_unit==source_h->failure_unit && b->failure_unit==source_b->failure_unit &&
      h->capacity==source_h->capacity && b->capacity==source_b->capacity);
  const Preserved frozen_h(*h),frozen_b(*b);
  const auto start=VolumeReads::sample(*h,*b);
  require(same_volume_reads(start,{}) && !h->calls && !b->calls);
  std::optional<Preserved> after_h,after_b;
  VolumeReads resumed{},admitted{},resolved{},after_data{},after_cleanup{},after_close{},startup{};
  PreparedMigrationReads plan;
  Bytes delivered_wire;
  std::array<VolumeSegment,5> segments{};
  std::size_t segment_count=0;
  unsigned resolver_calls=0;
  {
    auto owner=NativeFileSession::resume_volume(h,selector.volume_identity,selector.epoch,
        [&](const StoreIdentity& wanted_image)->std::shared_ptr<StoreByteIo>{
          ++resolver_calls;
          return wanted_image==selector.image_identity?b:nullptr;
        },codec);
    resumed=VolumeReads::sample(*h,*b);
    require(resolver_calls==1);
    // Exact healthy ordinary path: image resume, head resume's selected
    // image barrier, then image resume; one independent selector flush.
    // These are modeled provider operations, not OS or physical guarantees.
    startup={volume_startup(*h,frozen_h,start.h,resumed.h,1),
        volume_startup(*b,frozen_b,start.b,resumed.b,3)};
    after_h.emplace(*h);after_b.emplace(*b);
    selected_volume(owner.volume_info(),selector);
    require(owner.namespace_sequence()==sequence);
    session_lifetime(owner,0,0);
    {
      const auto snap=owner.snapshot();
      read_admit(snap,selector.storage,bound,sequence);
    }
    admitted=VolumeReads::sample(*h,*b);
    std::array<NativeFileHandle,read_paths.size()> handles{};
    std::array<std::uint64_t,read_paths.size()> inodes{};
    std::set<std::uint64_t> unique;
    for(std::size_t i=0;i<handles.size();++i) {
      // Truly separate live local engine contexts, pre-authorized as
      // read-only by this synthetic caller; not actual Windows grants.
      handles[i]=owner.open(read_paths[i],NativeFileAccess{true,false,false},NativeOpenKind::file);
      const auto info=owner.info(handles[i]);
      const auto& authored=expected.at(std::string(read_paths[i]));
      require(!info.delete_pending && !info.unlinked && !info.info.directory &&
          same_row(info.info,authored.file) && info.info.logical_bytes==authored.payload.size() &&
          unique.insert(info.info.inode).second);
      inodes[i]=info.info.inode;
      session_lifetime(owner,static_cast<std::uint32_t>(i+1),0);
    }
    resolved=VolumeReads::sample(*h,*b);
    const auto probe_bytes=std::array{std::byte{1}};
    for(const auto& handle:handles) {
      reject_session([&]{(void)owner.write(handle,0,probe_bytes);},NativeSessionErrorCode::access_denied);
      reject_session([&]{owner.set_delete(handle,true);},NativeSessionErrorCode::access_denied);
      reject_session([&]{owner.close(handle);},NativeSessionErrorCode::invalid_options);
      total.refusals+=3;
      session_lifetime(owner,4,0);
    }
    plan=prepare_migration_reads(expected,trace,wanted,inodes);
    require(same_volume_reads(VolumeReads::sample(*h,*b),resolved));
    std::vector<Bytes> results;results.reserve(plan.ranges.size());
    if(!components) {
      for(const auto& req:trace.requests)
        results.push_back(owner.read(handles.at(req.file),req.offset,req.bytes,nullptr,nullptr));
    }else{
      // One actual selected owner and one set of four real open contexts,
      // with the same authored requests in the same fixed component order.
      // No new cache, prefetch, grant, or CPU/OS performance assumption.
      std::size_t ordinal=0;
      for(std::size_t i=0;i<components->size();++i) {
        const auto& component=components->at(i);
        const auto before=VolumeReads::sample(*h,*b);
        const auto subplan=prepare_migration_reads(expected,component,read_shapes[i],inodes);
        require(same_volume_reads(VolumeReads::sample(*h,*b),before) && results.size()==ordinal);
        const auto first=ordinal;
        for(const auto& req:component.requests) {
          require(ordinal<trace.requests.size());
          const auto& combined=trace.requests[ordinal];
          require(combined.file==req.file && combined.offset==req.offset && combined.bytes==req.bytes);
          results.push_back(owner.read(handles.at(req.file),req.offset,req.bytes,nullptr,nullptr));
          ++ordinal;
        }
        const auto after=VolumeReads::sample(*h,*b);
        const auto range=volume_read_delta(after,before);
        require(same_reads(range.h,{}));
        const auto delivered=verify_migration_reads_span(expected,component,subplan,
            std::span<const Bytes>(results).subspan(first,component.requests.size()));
        require(same_volume_reads(VolumeReads::sample(*h,*b),after));
        segments.at(segment_count++)={component.name,component.requests.size(),subplan.requested,
            subplan.returned,subplan.zeros,read_hex(detail::record_digest(subplan.request_wire)),
            read_hex(detail::record_digest(delivered)),range};
        session_lifetime(owner,4,0);
      }
      require(ordinal==trace.requests.size() && segment_count==segments.size());
    }
    after_data=VolumeReads::sample(*h,*b);
    delivered_wire=verify_migration_reads(expected,trace,plan,results);
    require(same_reads(after_data.h,resolved.h) &&
        same_volume_reads(VolumeReads::sample(*h,*b),after_data));
    for(std::size_t i=0;i<handles.size();++i) {
      owner.cleanup(handles[i],false);
      session_lifetime(owner,4,static_cast<std::uint32_t>(i+1));
    }
    after_cleanup=VolumeReads::sample(*h,*b);
    for(std::size_t i=0;i<handles.size();++i) {
      owner.close(handles[i]);
      session_lifetime(owner,static_cast<std::uint32_t>(handles.size()-i-1),
          static_cast<std::uint32_t>(handles.size()-i-1));
    }
    after_close=VolumeReads::sample(*h,*b);
    for(const auto& handle:handles) {
      reject_session([&]{(void)owner.read(handle,0,1,nullptr,nullptr);},NativeSessionErrorCode::invalid_handle);
      ++total.refusals;
    }
    selected_volume(owner.volume_info(),selector);
    require(owner.namespace_sequence()==sequence &&
        same_volume_reads(VolumeReads::sample(*h,*b),after_close));
    session_lifetime(owner,0,0);
    total.opens+=handles.size();
    total.closes+=handles.size();
  }
  const auto retired=VolumeReads::sample(*h,*b);
  require(after_h && after_b);
  after_h->check(*h,true);after_b->check(*b,true);
  require(h->stable==audit_h->stable && b->stable==audit_b->stable &&
      h->stable==source_h->stable && b->stable==source_b->stable);
  // Independently reopen both providers only after actual session retirement.
  VolumeReads post_opened{},post_checked{};
  {
    const auto final=read_head(h,b,selector.volume_identity,selector.image_identity);
    post_opened=VolumeReads::sample(*h,*b);
    selected_volume(final.info(),selector);
    read_admit(final.filesystem(),selector.storage,bound,sequence);
    const auto raw=raw_audit(b,selector.storage);
    require(same_raw(bound,raw));
    join(final.filesystem(),raw);rows(final.filesystem(),expected,sequence);
    post_checked=VolumeReads::sample(*h,*b);
  }
  const auto post_retired=VolumeReads::sample(*h,*b);
  after_h->check(*h,true);after_b->check(*b,true);
  (void)volume_startup(*h,frozen_h,start.h,post_retired.h,1);
  (void)volume_startup(*b,frozen_b,start.b,post_retired.b,3);
  require(h->stable==audit_h->stable && b->stable==audit_b->stable &&
      h->stable==source_h->stable && b->stable==source_b->stable);
  const auto data=volume_read_delta(after_data,resolved);
  if(components) {
    VolumeReads sum{};
    std::uint64_t requests=0,requested=0,returned=0,zero=0;
    for(const auto& segment:segments) {
      // The exact component lower reads must partition the combined data
      // phase. No additional read may be hidden between segment deliveries.
      sum.h.calls+=segment.range.h.calls;sum.h.bytes+=segment.range.h.bytes;
      sum.b.calls+=segment.range.b.calls;sum.b.bytes+=segment.range.b.bytes;
      requests+=segment.requests;requested+=segment.requested;
      returned+=segment.returned;zero+=segment.zero;
    }
    require(same_volume_reads(sum,data) && requests==trace.requests.size() &&
        requested==plan.requested && returned==plan.returned && zero==plan.zeros);
  }
  const auto request_digest=read_hex(detail::record_digest(plan.request_wire));
  const auto response_digest=read_hex(detail::record_digest(delivered_wire));
  const auto ratio=plan.returned?std::to_string(data.b.bytes)+"/"+std::to_string(plan.returned):std::string{"NA"};
  const auto q=[](std::uint64_t n){return static_cast<unsigned long long>(n);};
  std::printf("migration-volume cohort=%.*s stage=%.*s trace=%.*s req=%llu requested=%llu returned=%llu zero=%llu request=%s response=%s resume=%s baseline_h=1 baseline_b=3 fence_read_h=%llu fence_read_b=%llu resolver=%u admit=%s open=%s range=%s cleanup=%s close=%s retire=%s post_open=%s post_verify=%s post_retire=%s image_range_amp=%s opens=4 cleanups=4 closes=4 refusals=16 post_mut_calls=0 post_mut_writes=0 post_mut_bytes=0 post_mut_flushes=0\n",
      static_cast<int>(origin.size()),origin.data(),static_cast<int>(stage.size()),stage.data(),
      static_cast<int>(trace.name.size()),trace.name.data(),q(trace.requests.size()),q(plan.requested),
      q(plan.returned),q(plan.zeros),request_digest.c_str(),response_digest.c_str(),
      volume_read_phase(startup).c_str(),q(h->read_bytes_at_flush),q(b->read_bytes_at_flush),resolver_calls,
      volume_read_phase(volume_read_delta(admitted,resumed)).c_str(),
      volume_read_phase(volume_read_delta(resolved,admitted)).c_str(),volume_read_phase(data).c_str(),
      volume_read_phase(volume_read_delta(after_cleanup,after_data)).c_str(),
      volume_read_phase(volume_read_delta(after_close,after_cleanup)).c_str(),
      volume_read_phase(volume_read_delta(retired,after_close)).c_str(),
      volume_read_phase(volume_read_delta(post_opened,retired)).c_str(),
      volume_read_phase(volume_read_delta(post_checked,post_opened)).c_str(),
      volume_read_phase(volume_read_delta(post_retired,post_checked)).c_str(),ratio.c_str());
  if(components) {
    for(const auto& segment:segments) {
      const auto amp=segment.returned?std::to_string(segment.range.b.bytes)+"/"+
          std::to_string(segment.returned):std::string{"NA"};
      std::printf("migration-volume-segment cohort=%.*s stage=%.*s trace=%.*s req=%llu requested=%llu returned=%llu zero=%llu request=%s response=%s range=%s image_range_amp=%s\n",
          static_cast<int>(origin.size()),origin.data(),static_cast<int>(stage.size()),stage.data(),
          static_cast<int>(segment.name.size()),segment.name.data(),q(segment.requests),
          q(segment.requested),q(segment.returned),q(segment.zero),segment.request.c_str(),
          segment.response.c_str(),volume_read_phase(segment.range).c_str(),amp.c_str());
    }
    total.segments+=segment_count;
  }
  ++total.cells;++total.head_baselines;total.baselines+=3;
  total.requests+=trace.requests.size();total.requested+=plan.requested;
  total.returned+=plan.returned;total.zero+=plan.zeros;
}
void migration_volume_profile(std::string_view origin,std::string_view stage,
    const std::shared_ptr<Ram>& source_h,const std::shared_ptr<Ram>& source_b,
    const NativeVolumeSelection& selector,const RawAudit& selected,const Rows& expected,
    std::uint64_t sequence,ReadTotals& total,bool retain_session) {
  require(selector.image_identity==selected.identity && selector.volume_identity!=selector.image_identity &&
      selector.namespace_sequence<=sequence && selector.minimum_checkpoint<=selected.checkpoint &&
      selector.epoch==1 && selector.placement==NativeVolumePlacement::external && !selector.sealed_range);
  const Preserved frozen_h(*source_h),frozen_b(*source_b);
  const auto audited_h=head(source_h->stable),audited_b=image(source_b->stable);
  distinct_read_roles(std::array{source_h,source_b,audited_h,audited_b});
  require(audited_h->stable==source_h->stable && audited_b->stable==source_b->stable &&
      audited_h->failure_unit==source_h->failure_unit && audited_b->failure_unit==source_b->failure_unit &&
      audited_h->capacity==source_h->capacity && audited_b->capacity==source_b->capacity);
  const Preserved audit_h(*audited_h),audit_b(*audited_b);
  const auto start=VolumeReads::sample(*audited_h,*audited_b);
  require(same_volume_reads(start,{}) && !audited_h->calls && !audited_b->calls);
  const auto raw=raw_audit(audited_b,selector.storage);
  require(same_raw(selected,raw));
  const auto raw_checked=VolumeReads::sample(*audited_h,*audited_b);
  VolumeReads opened{},checked{};
  {
    const auto cold=read_head(audited_h,audited_b,selector.volume_identity,selector.image_identity);
    opened=VolumeReads::sample(*audited_h,*audited_b);
    selected_volume(cold.info(),selector);
    read_admit(cold.filesystem(),selector.storage,selected,sequence);
    join(cold.filesystem(),raw);rows(cold.filesystem(),expected,sequence);
    checked=VolumeReads::sample(*audited_h,*audited_b);
  }
  const auto retired=VolumeReads::sample(*audited_h,*audited_b);
  audit_h.check(*audited_h,true);audit_b.check(*audited_b,true);
  const auto identity=read_hex(selector.image_identity),volume=read_hex(selector.volume_identity);
  const auto image_digest=read_hex(detail::record_digest(source_b->stable));
  const auto head_digest=read_hex(detail::record_digest(source_h->stable));
  const auto q=[](std::uint64_t n){return static_cast<unsigned long long>(n);};
  std::printf("migration-volume-pair cohort=%.*s stage=%.*s kind=%s volume=%s identity=%s epoch=%llu floor=%llu/%llu sequence=%llu generation=%llu checkpoint=%llu head_digest=%s image_digest=%s head_extent=%llu image_extent=%llu selected_end=%llu objects=%zu logical=%llu stored=%llu audit_raw=%s audit_open=%s audit_verified_rows=%s audit_retire=%s mut_calls=0 mut_writes=0 mut_bytes=0 mut_flushes=0\n",
      static_cast<int>(origin.size()),origin.data(),static_cast<int>(stage.size()),stage.data(),
      read_kind(selector.storage),volume.c_str(),identity.c_str(),q(selector.epoch),
      q(selector.namespace_sequence),q(selector.minimum_checkpoint),q(sequence),
      q(selected.generation),q(selected.checkpoint),head_digest.c_str(),image_digest.c_str(),
      q(source_h->extent()),q(source_b->extent()),q(selected.physical),selected.records.size(),
      q(selected.logical),q(selected.stored),volume_read_phase(volume_read_delta(raw_checked,start)).c_str(),
      volume_read_phase(volume_read_delta(opened,raw_checked)).c_str(),
      volume_read_phase(volume_read_delta(checked,opened)).c_str(),
      volume_read_phase(volume_read_delta(retired,checked)).c_str());
  ++total.audits;
  const auto traces=migration_read_traces();
  if(retain_session) {
    ReadTrace combined{"ordered-five",{}};
    constexpr TraceShape whole{180,140200,139888,29};
    combined.requests.reserve(static_cast<std::size_t>(whole.requests));
    for(const auto& trace:traces)
      combined.requests.insert(combined.requests.end(),trace.requests.begin(),trace.requests.end());
    require(combined.requests.size()==whole.requests);
    migration_volume_cell(source_h,source_b,audited_h,audited_b,origin,stage,selector,
        selected,sequence,expected,combined,whole,total,&traces);
  }else{
    for(std::size_t i=0;i<traces.size();++i)
      migration_volume_cell(source_h,source_b,audited_h,audited_b,origin,stage,selector,
          selected,sequence,expected,traces[i],read_shapes[i],total);
  }
  audit_h.check(*audited_h,true);audit_b.check(*audited_b,true);
  require(same_volume_reads(VolumeReads::sample(*audited_h,*audited_b),retired));
  frozen_h.check(*source_h,false);frozen_b.check(*source_b,false);
}

// Separate healthy indexed owner handoff. No new cache, Windows grant or
// provider-global lease is inferred from this serialized RAM-backed cohort.
struct RebindTotals {
  std::uint64_t cohorts=0,opens=0,closes=0,refusals=0,mutations=0,barriers=0,handoffs=0,
      phases=0,requests=0,requested=0,returned=0,zeros=0;
};
struct RebindAudit {
  RawAudit raw;
  IndexedAudit indexed;
  std::array<std::uint64_t,3> extent_ids{};
};
RebindAudit rebind_audit(const std::shared_ptr<Ram>& source_h,const std::shared_ptr<Ram>& source_b,
    const NativeVolumeSelection& selected,const Rows& expected,std::uint64_t sequence) {
  const Preserved before_h(*source_h),before_b(*source_b);
  const auto h=head(source_h->stable),b=image(source_b->stable);
  distinct_read_roles(std::array{source_h,source_b,h,b});
  const auto v=read_head(h,b,selected.volume_identity,selected.image_identity);
  selected_volume(v.info(),selected);
  rows(v.filesystem(),expected,sequence);
  auto raw=raw_audit(b,indexed_storage);
  join(v.filesystem(),raw);
  auto indexed=indexed_audit(b,expected,raw,sequence);
  const auto p=PagedObjectStoreSnapshot::open(b,limits);
  const detail::NativeNameIndex names(p);
  const auto sparse=expected.at("top/nested/sparse").file.inode;
  const auto keep=expected.at("top/keep").file.inode;
  const auto neighbor=names.find(detail::native_extent_key(keep,0));
  const auto first=names.find(detail::native_extent_key(sparse,1));
  const auto second=names.find(detail::native_extent_key(sparse,2));
  require(neighbor && first && second && !names.find(detail::native_extent_key(sparse,0)) &&
      *neighbor!=*first && *neighbor!=*second && *first!=*second &&
      indexed.root.next_extent==4 && indexed.extent_frame_bytes==65650 &&
      raw.records.contains(*neighbor) && raw.records.contains(*first) && raw.records.contains(*second));
  before_h.check(*source_h,false);before_b.check(*source_b,false);
  return {std::move(raw),std::move(indexed),{*neighbor,*first,*second}};
}
void rebind_commit_join(const NativeFsCommit& commit,const RebindAudit& actual,std::uint64_t sequence) {
  const auto& s=commit.storage;
  const auto& r=actual.raw;
  require(commit.sequence==sequence && commit.created_inodes.empty() &&
      s.replicated_checkpoint && !s.degraded_checkpoint && !s.degraded_root &&
      s.generation==r.generation && s.checkpoint_generation==r.checkpoint &&
      s.physical_end==r.physical && s.objects==r.records.size() &&
      s.logical_bytes==r.logical && s.stored_payload_bytes==r.stored);
}
void rebind_expected_patch(Rows& expected,std::uint64_t offset,std::span<const std::byte> patch,
    std::uint64_t sequence) {
  auto& row=expected.at("top/nested/sparse");
  require(!patch.empty() && offset<=row.payload.size() &&
      patch.size()<=row.payload.size()-offset && row.file.modified_sequence<sequence);
  const auto at=static_cast<std::size_t>(offset);
  for(std::size_t i=0;i<patch.size();++i)require(patch[i]!=std::byte{} && patch[i]!=row.payload[at+i]);
  std::copy(patch.begin(),patch.end(),row.payload.begin()+static_cast<std::ptrdiff_t>(at));
  row.file.modified_sequence=sequence;
}
void rebind_mutation_delta(const RebindAudit& old,const RebindAudit& fresh,std::uint64_t inode,
    std::uint64_t sequence,std::size_t count) {
  auto root=old.indexed.root;
  require(sequence==root.sequence+1);
  root.sequence=sequence;
  if(root.workload.enabled) {
    const auto room=(std::numeric_limits<std::uint64_t>::max)()-root.workload.committed_input_bytes;
    root.workload.committed_input_bytes+=(std::min)(room,static_cast<std::uint64_t>(count));
  }
  require(fresh.indexed.root==root && fresh.indexed.shapes==old.indexed.shapes &&
      fresh.extent_ids==old.extent_ids && fresh.indexed.extent_frame_bytes==old.indexed.extent_frame_bytes &&
      fresh.raw.identity==old.raw.identity && fresh.raw.generation>old.raw.generation &&
      fresh.raw.checkpoint>old.raw.checkpoint && fresh.raw.records.size()==old.raw.records.size() &&
      fresh.raw.logical==old.raw.logical);
  const std::set<std::uint64_t> expected_changed{1,(1ULL<<63)|inode,old.extent_ids[1],old.extent_ids[2]};
  std::set<std::uint64_t> changed;
  for(const auto& [key,record]:old.raw.records) {
    const auto& next=fresh.raw.records.at(key);
    require(next.info.id==key && next.info.logical_bytes==record.info.logical_bytes);
    if(expected_changed.contains(key)) {
      require(next.bytes!=record.bytes && next.info.generation>record.info.generation);
      changed.insert(key);
    }else{
      require(next.bytes==record.bytes && next.info.generation==record.info.generation &&
          next.info.stored_payload_bytes==record.info.stored_payload_bytes);
    }
  }
  require(changed==expected_changed);
}
void rebind_compact_delta(const RebindAudit& old,const RebindAudit& fresh,StoreIdentity next_id) {
  auto root=old.indexed.root;root.identity=next_id;
  require(fresh.indexed.root==root && fresh.indexed.shapes==old.indexed.shapes &&
      fresh.indexed.extent_frame_bytes==old.indexed.extent_frame_bytes && fresh.extent_ids==old.extent_ids &&
      fresh.raw.identity==next_id && old.raw.identity!=next_id &&
      fresh.raw.checkpoint==old.raw.generation+1 && fresh.raw.generation==old.raw.generation+2 &&
      fresh.raw.records.size()==old.raw.records.size() && fresh.raw.logical==old.raw.logical);
  for(const auto& [key,record]:old.raw.records) {
    const auto& next=fresh.raw.records.at(key);auto expected=record.bytes;
    if(key==1) {
      // The indexed root has a different identity location than the old
      // flat/paged legacy namespace record used by same_compact().
      constexpr auto at=detail::kIndexedVolumeIdentityOffset;
      require(at==72 && expected.size()>=at+next_id.size());
      std::copy(next_id.begin(),next_id.end(),expected.begin()+static_cast<std::ptrdiff_t>(at));
    }
    require(next.info.id==key && next.info.logical_bytes==record.info.logical_bytes &&
        next.info.generation==record.info.generation && next.bytes==expected);
    if(key!=1)require(next.info.stored_payload_bytes==record.info.stored_payload_bytes);
  }
}
void rebind_read_phase(NativeFileSession& owner,const std::array<NativeFileHandle,3>& handles,
    const Rows& expected,const Ram& h,const Ram& current,std::string_view origin,std::string_view phase,
    RebindTotals& total) {
  constexpr std::array<std::string_view,3> paths{"top/nested/sparse","top/nested/sparse","top/keep"};
  constexpr std::array<native_fixture::ReadTraceRequest,10> requests{{
      {0,0,131078},{0,0,4096},{0,131066,16},{0,131077,1},
      {1,0,131078},{1,0,4096},{1,131066,16},{1,131077,1},{2,0,38},{2,37,1}}};
  for(std::size_t i=0;i<handles.size();++i) {
    const auto info=owner.info(handles[i]);
    require(!info.delete_pending && !info.unlinked && !info.info.directory &&
        same_row(info.info,expected.at(std::string(paths[i])).file));
  }
  session_lifetime(owner,3,0);
  const Preserved prior_h(h),prior_b(current);
  const auto before=VolumeReads::sample(h,current);
  std::uint64_t asked=0,returned=0,zero=0;
  Bytes request_wire,expected_wire,actual_wire;
  for(const auto& request:requests) {
    const auto i=request.file;
    const auto& authored=expected.at(std::string(paths.at(i)));
    const auto at=static_cast<std::size_t>(request.offset);
    require(at<=authored.payload.size());
    const auto length=(std::min)(static_cast<std::size_t>(request.bytes),authored.payload.size()-at);
    const auto bytes=owner.read(handles.at(i),request.offset,request.bytes,nullptr,nullptr);
    require(bytes.size()==length && std::ranges::equal(bytes,std::span(authored.payload).subspan(at,length)));
    asked+=request.bytes;returned+=bytes.size();zero+=bytes.empty();
    append_trace_word(request_wire,i);append_trace_word(request_wire,authored.file.inode);
    append_trace_word(request_wire,request.offset);append_trace_word(request_wire,request.bytes);
    append_trace_word(expected_wire,length);append_trace_word(actual_wire,bytes.size());
    const auto slice=std::span(authored.payload).subspan(at,length);
    expected_wire.insert(expected_wire.end(),slice.begin(),slice.end());
    actual_wire.insert(actual_wire.end(),bytes.begin(),bytes.end());
  }
  const auto lower=volume_read_delta(VolumeReads::sample(h,current),before);
  require(same_reads(lower.h,{}) && expected_wire==actual_wire &&
      asked==270421 && returned==270405 && zero==3);
  prior_h.check(h,true);prior_b.check(current,true);
  session_lifetime(owner,3,0);
  const auto req=read_hex(detail::record_digest(request_wire));
  const auto body=read_hex(detail::record_digest(actual_wire));
  const auto counts=volume_read_phase(lower);
  std::printf("migration-rebind-read cohort=%.*s phase=%.*s requests=10 asked=270421 returned=270405 zero=3 request=%s response=%s lower=%s\n",
      static_cast<int>(origin.size()),origin.data(),static_cast<int>(phase.size()),phase.data(),
      req.c_str(),body.c_str(),counts.c_str());
  ++total.phases;total.requests+=requests.size();total.requested+=asked;total.returned+=returned;
  total.zeros+=zero;
}
NativeFsCommit rebind_named_barrier(NativeFileSession& owner,const NativeFileHandle& handle,const Ram& current) {
  const Preserved before(current);
  auto commit=owner.flush(handle);
  require(current.live==before.bytes && current.stable==before.bytes && current.extent()==before.bytes.size() &&
      current.calls==before.calls+1 && current.flushes==before.flushes+1 &&
      current.writes==before.writes && current.write_bytes==before.write_bytes &&
      current.read_calls>=before.read_calls && current.read_bytes>=before.read_bytes);
  return commit;
}
void rebind_readonly_refusals(NativeFileSession& owner,const std::array<NativeFileHandle,3>& handles,
    const Ram& h,const Ram& b,RebindTotals& total) {
  const Preserved before_h(h),before_b(b);
  constexpr std::array denied{std::byte{99}};
  for(const auto i:{0U,2U}) {
    reject_session([&]{(void)owner.write(handles.at(i),0,denied);},NativeSessionErrorCode::access_denied);
    ++total.refusals;
  }
  before_h.check(h,false);before_b.check(b,false);
  session_lifetime(owner,3,0);
}
void migration_rebind_profile(std::string_view origin,const std::shared_ptr<Ram>& source_h,
    const std::shared_ptr<Ram>& source_b,const NativeVolumeSelection& selected,const Rows& expected,
    std::uint64_t sequence,StoreIdentity next_id,RebindTotals& total) {
  require(selected.storage==indexed_storage && selected.namespace_sequence==sequence);
  const Preserved source_head(*source_h),source_image(*source_b);
  const auto h=head(source_h->stable),old=image(source_b->stable),target=image();
  distinct_read_roles(std::array{source_h,source_b,h,old,target});
  const auto baseline=rebind_audit(h,old,selected,expected,sequence);
  constexpr std::array first_patch{std::byte{1},std::byte{2},std::byte{3},std::byte{4},std::byte{5}};
  constexpr std::array second_patch{std::byte{6},std::byte{7},std::byte{8},std::byte{9},std::byte{10},std::byte{11}};
  auto first_expected=expected;rebind_expected_patch(first_expected,131070,first_patch,sequence+1);
  auto final_expected=first_expected;rebind_expected_patch(final_expected,131069,second_patch,sequence+2);
  const auto inode=expected.at("top/nested/sparse").file.inode;
  std::shared_ptr<Ram> archived_head;
  std::optional<Preserved> retired_old,archived_before,final_h,final_b;
  std::optional<RebindAudit> first_audit,final_audit;
  NativeVolumeSelection published;
  const Preserved started_h(*h),started_old(*old),empty_target(*target);
  const auto initial=VolumeReads::sample(*h,*old);
  unsigned resolver_calls=0;
  {
    auto owner=NativeFileSession::resume_volume(h,selected.volume_identity,selected.epoch,
        [&](const StoreIdentity& wanted)->std::shared_ptr<StoreByteIo>{
          ++resolver_calls;return wanted==selected.image_identity?old:nullptr;
        },codec);
    const auto resumed=VolumeReads::sample(*h,*old);
    require(resolver_calls==1);
    (void)volume_startup(*h,started_h,initial.h,resumed.h,1);
    (void)volume_startup(*old,started_old,initial.b,resumed.b,3);
    selected_volume(owner.volume_info(),selected);
    {
      const auto snap=owner.snapshot();read_admit(snap,indexed_storage,baseline.raw,sequence);
    }
    session_lifetime(owner,0,0);
    std::array<NativeFileHandle,3> handles{
        owner.open("top/nested/sparse",{true,false,false},NativeOpenKind::file),
        owner.open("top/nested/sparse",{true,true,false},NativeOpenKind::file),
        owner.open("top/keep",{true,false,false},NativeOpenKind::file)};
    total.opens+=handles.size();
    require(owner.info(handles[0]).info.inode==inode && owner.info(handles[1]).info.inode==inode &&
        owner.info(handles[2]).info.inode==expected.at("top/keep").file.inode &&
        owner.info(handles[2]).info.inode!=inode);
    session_lifetime(owner,3,0);
    rebind_read_phase(owner,handles,expected,*h,*old,origin,"baseline",total);
    {
      const Preserved before_h(*h),before_old(*old);
      reject_session([&]{(void)owner.compact_volume(old,next_id,codec);},NativeSessionErrorCode::invalid_options);
      reject_session([&]{(void)owner.compact_volume(h,next_id,codec);},NativeSessionErrorCode::invalid_options);
      total.refusals+=2;before_h.check(*h,false);before_old.check(*old,false);empty_target.check(*target,false);
      selected_volume(owner.volume_info(),selected);session_lifetime(owner,3,0);
    }
    rebind_readonly_refusals(owner,handles,*h,*old,total);
    {
      const Preserved unchanged_h(*h),before_write(*old);
      const auto write=owner.write(handles[1],131070,first_patch,{false,true});
      require(write.inode==inode && write.offset==131070 && write.bytes==first_patch.size() &&
          owner.namespace_sequence()==sequence+1 && old->writes>before_write.writes &&
          old->flushes>before_write.flushes && old->durable_matches_live());
      const auto barrier=rebind_named_barrier(owner,handles[1],*old);
      first_audit.emplace(rebind_audit(h,old,selected,first_expected,sequence+1));
      rebind_commit_join(write.transaction,*first_audit,sequence+1);
      rebind_commit_join(barrier,*first_audit,sequence+1);
      rebind_mutation_delta(baseline,*first_audit,inode,sequence+1,first_patch.size());
      unchanged_h.check(*h,false);empty_target.check(*target,false);
      ++total.mutations;++total.barriers;
    }
    rebind_read_phase(owner,handles,first_expected,*h,*old,origin,"before-handoff",total);
    // Archive the old selector BEFORE compaction publishes a new image. The
    // old source is never used as a live reader after the actual handoff.
    archived_head=head(h->stable);archived_before.emplace(*archived_head);
    distinct_read_roles(std::array{source_h,source_b,h,old,target,archived_head});
    const Preserved before_handoff_old(*old);
    const auto result=owner.compact_volume(target,next_id,codec);
    before_handoff_old.check(*old,true);
    retired_old.emplace(*old);
    published=result.selection;
    require(!result.degraded && published.volume_identity==selected.volume_identity &&
        published.image_identity==next_id && published.epoch==selected.epoch+1 &&
        published.parent_identity==selected.image_identity && published.parent_checkpoint==first_audit->raw.checkpoint &&
        published.namespace_sequence==sequence+1 && published.storage==selected.storage &&
        published.placement==selected.placement && !published.sealed_range);
    selected_volume(owner.volume_info(),published);
    const auto compact=rebind_audit(h,target,published,first_expected,sequence+1);
    require(published.minimum_checkpoint==compact.raw.checkpoint);
    rebind_compact_delta(*first_audit,compact,next_id);
    retired_old->check(*old,false);archived_before->check(*archived_head,false);
    session_lifetime(owner,3,0);++total.handoffs;
    rebind_read_phase(owner,handles,first_expected,*h,*target,origin,"after-handoff",total);
    retired_old->check(*old,false);
    rebind_readonly_refusals(owner,handles,*h,*target,total);
    retired_old->check(*old,false);
    {
      const Preserved unchanged_h(*h),before_write(*target);
      const auto write=owner.write(handles[1],131069,second_patch,{false,true});
      require(write.inode==inode && write.offset==131069 && write.bytes==second_patch.size() &&
          owner.namespace_sequence()==sequence+2 && target->writes>before_write.writes &&
          target->flushes>before_write.flushes && target->durable_matches_live());
      const auto barrier=rebind_named_barrier(owner,handles[1],*target);
      final_audit.emplace(rebind_audit(h,target,published,final_expected,sequence+2));
      rebind_commit_join(write.transaction,*final_audit,sequence+2);
      rebind_commit_join(barrier,*final_audit,sequence+2);
      rebind_mutation_delta(compact,*final_audit,inode,sequence+2,second_patch.size());
      unchanged_h.check(*h,false);retired_old->check(*old,false);
      ++total.mutations;++total.barriers;
    }
    selected_volume(owner.volume_info(),published);
    rebind_read_phase(owner,handles,final_expected,*h,*target,origin,"continued",total);
    final_h.emplace(*h);final_b.emplace(*target);
    for(std::size_t i=0;i<handles.size();++i) {
      owner.cleanup(handles[i],false);
      session_lifetime(owner,static_cast<std::uint32_t>(handles.size()-i),1);
      owner.close(handles[i]);
      session_lifetime(owner,static_cast<std::uint32_t>(handles.size()-i-1),0);
      const Preserved before_h(*h),before_b(*target);
      reject_session([&]{(void)owner.read(handles[i],0,1,nullptr,nullptr);},NativeSessionErrorCode::invalid_handle);
      ++total.closes;++total.refusals;before_h.check(*h,false);before_b.check(*target,false);
      retired_old->check(*old,false);
    }
    selected_volume(owner.volume_info(),published);
    require(owner.namespace_sequence()==sequence+2);
    final_h->check(*h,true);final_b->check(*target,true);retired_old->check(*old,false);
  }
  require(archived_head && archived_before && retired_old && final_h && final_b && first_audit && final_audit);
  // All original contexts and writer are now retired. Both independent cold
  // audits clone bytes, so later engine work must not touch the old provider.
  const auto cold_old=rebind_audit(archived_head,old,selected,first_expected,sequence+1);
  const auto cold_new=rebind_audit(h,target,published,final_expected,sequence+2);
  require(same_raw(cold_old.raw,first_audit->raw) && same_raw(cold_new.raw,final_audit->raw) &&
      cold_old.indexed.root==first_audit->indexed.root && cold_new.indexed.root==final_audit->indexed.root &&
      cold_old.extent_ids==first_audit->extent_ids && cold_new.extent_ids==final_audit->extent_ids);
  archived_before->check(*archived_head,false);retired_old->check(*old,false);
  final_h->check(*h,true);final_b->check(*target,true);
  source_head.check(*source_h,false);source_image.check(*source_b,false);
  const auto q=[](std::uint64_t n){return static_cast<unsigned long long>(n);};
  std::printf("migration-rebind-cold cohort=%.*s volume=%s old=%s new=%s epoch=%llu/%llu prior_floor=%llu/%llu new_floor=%llu/%llu parent_checkpoint=%llu final_sequence=%llu old_current=%llu/%llu/%llu new_current=%llu/%llu/%llu objects=%zu extents=%llu framed=%llu old_retired_counters=%llu/%llu/%llu/%llu old_post_delta=0/0/0/0 old_raw=%s new_raw=%s\n",
      static_cast<int>(origin.size()),origin.data(),read_hex(selected.volume_identity).c_str(),
      read_hex(selected.image_identity).c_str(),read_hex(published.image_identity).c_str(),
      q(selected.epoch),q(published.epoch),q(selected.namespace_sequence),q(selected.minimum_checkpoint),
      q(published.namespace_sequence),q(published.minimum_checkpoint),q(published.parent_checkpoint),q(sequence+2),
      q(cold_old.raw.generation),q(cold_old.raw.checkpoint),q(cold_old.raw.physical),
      q(cold_new.raw.generation),q(cold_new.raw.checkpoint),q(cold_new.raw.physical),cold_new.raw.records.size(),
      q(cold_new.indexed.root.extents),q(cold_new.indexed.extent_frame_bytes),
      q(retired_old->read_calls),q(retired_old->read_bytes),q(retired_old->writes),q(retired_old->flushes),
      read_hex(detail::record_digest(old->stable)).c_str(),read_hex(detail::record_digest(target->stable)).c_str());
  ++total.cohorts;
}

void exercise(NativeImageStorage storage,unsigned tag,ReadTotals* profile,bool retained,bool volume_session,bool retain_session,
    RebindTotals* rebind=nullptr) {
  const auto h=head(),b=image();const auto vol=id(tag),iid=id(tag+1),
      compact_volume=id(tag+2),compact_id=id(tag+3),converted_volume=id(tag+4),converted_id=id(tag+5);
  const auto known=seed(h,b,storage,vol,iid); // local mutable owner retired by return
  const Preserved original_h(*h),original_b(*b);
  const unsigned refused=old_refusals(h,b,known,storage,vol,iid,compact_volume,compact_id);
  const auto old_head=head(h->stable),old_image=image(b->stable);
  const Preserved source_h(*old_head),source_b(*old_image);
  const auto old=read_head(old_head,old_image,vol,iid);
  require(old_ready(old,known,storage,vol,iid));rows(old.filesystem(),known.expected,known.sequence);
  const auto original=raw_audit(old_image,storage);join(old.filesystem(),original);
  const auto legacy=legacy_root(original,storage);
  require(legacy.sequence==known.sequence && legacy.nodes==known.expected.size() &&
      legacy.next_inode==known.retired+1 && legacy.extents==known.usage.live_extents &&
      legacy.workload==known.workload);
  const auto old_extent_bytes=old_extents(original,storage,legacy,known.expected);
  const auto ch=head(),ci=image();
  require(new_target(old_head,old_image,ch,ci,vol,iid,compact_volume,compact_id));
  {
    // Genuine flat stock compact_replacing takes an ordinary source writer
    // lease on this controlled mutable-in-practice clone. Not an external
    // immutable provider claim. Paged stock uses exclusive readable copy.
    auto writer=NativeFilesystemWriter::compact(old.filesystem(),ci,compact_id,codec);
    require(writer.flush().sequence==known.sequence);
  }
  require(ci->calls && ci->writes && ci->flushes && ci->durable_matches_live());
  const auto compact=raw_audit(image(ci->stable),storage);
  same_compact(original,compact,storage);
  const auto compact_root=legacy_root(compact,storage);
  require(compact_root.version==legacy.version && compact_root.format==legacy.format &&
      compact_root.next_inode==legacy.next_inode && compact_root.sequence==legacy.sequence &&
      compact_root.nodes==legacy.nodes && compact_root.extents==legacy.extents &&
      compact_root.workload==legacy.workload &&
      old_extents(compact,storage,compact_root,known.expected)==old_extent_bytes);
  require(old_ready(old,known,storage,vol,iid));
  source_h.check(*old_head,true);source_b.check(*old_image,true);
  require(same_raw(original,raw_audit(old_image,storage)));
  const auto selected=publish(ch,ci,storage,compact_volume,compact_id,compact,known.sequence);
  cold_target(ch,ci,selected,compact,known.expected,known.usage,known.workload);
  allocator(ch,ci,selected,known.expected,legacy.next_inode,known.retired);
  const Preserved compact_h(*ch),compact_b(*ci);

  const auto th=head(),ti=image();
  require(new_target(old_head,old_image,th,ti,vol,iid,converted_volume,converted_id) &&
      separate(th,ch) && separate(th,ci) && separate(ti,ch) && separate(ti,ci));
  NativeAllocationUsage converted_usage;
  {
    const auto converted=old.filesystem().create_indexed_copy(ti,converted_id,limits,codec);
    require(healthy(converted) && converted.identity()==converted_id &&
        converted.image_storage()==indexed_storage && converted.workload_info()==known.workload);
    rows(converted,known.expected,known.sequence);converted_usage=converted.allocation_usage();
  }
  require(ti->writes && ti->flushes && ti->durable_matches_live() && !th->calls && !th->extent());
  const auto imported_copy=image(ti->stable);
  const Preserved baseline_copy(*imported_copy);
  const auto imported_snapshot=NativeFilesystemSnapshot::open_image(imported_copy,indexed_storage);
  const auto imported_raw=raw_audit(imported_copy,indexed_storage);
  join(imported_snapshot,imported_raw);rows(imported_snapshot,known.expected,known.sequence);
  const auto imported=indexed_audit(imported_copy,known.expected,imported_raw,known.sequence);
  require(imported.root.next_inode==legacy.next_inode && imported.root.workload==known.workload &&
      imported.root.charged_extents==converted_usage.charged_extents && imported.root.extents==converted_usage.live_extents &&
      imported.root.name_profile==0 && imported.root.next_extent>0 && imported.shapes.empty() &&
      !imported.root.directory_shapes && !imported.root.directory_backfill_complete);
  const auto rejected_target=image();
  reject_native([&]{(void)imported_snapshot.create_indexed_copy(rejected_target,id(tag+6),limits,codec);},
      Code::invalid_operation);
  require(rejected_target->calls==0 && rejected_target->extent()==0);
  require(old_ready(old,known,storage,vol,iid));
  source_h.check(*old_head,true);source_b.check(*old_image,true);

  auto final=backfill(ti,imported_raw,known.expected,imported);
  require(final.final_root.next_inode==legacy.next_inode && final.final_root.sequence==known.sequence+3 &&
      final.final_root.directory_backfill_complete && final.final_root.directory_shapes &&
      final.final_root.workload==known.workload && final.final_root.charged_extents==converted_usage.charged_extents &&
      final.final_root.extents==converted_usage.live_extents && final.final_root.next_extent==imported.root.next_extent);
  const auto final_selected=publish(th,ti,indexed_storage,converted_volume,converted_id,final.converted,final.final_root.sequence);
  cold_target(th,ti,final_selected,final.converted,final.expected,converted_usage,known.workload);
  allocator(th,ti,final_selected,final.expected,legacy.next_inode,known.retired);
  baseline_copy.check(*imported_copy,true);compact_h.check(*ch,false);compact_b.check(*ci,false);
  const auto fresh_old=read_head(old_head,old_image,vol,iid);
  require(old_ready(fresh_old,known,storage,vol,iid));rows(fresh_old.filesystem(),known.expected,known.sequence);
  require(same_raw(original,raw_audit(old_image,storage)));
  source_h.check(*old_head,true);source_b.check(*old_image,true);
  original_h.check(*h,false);original_b.check(*b,false);

  const auto q=[](std::uint64_t n){return static_cast<unsigned long long>(n);};
  std::printf("%s legacy: format %llu wire %llu, floor %llu/%llu current %llu/%llu, rows %zu retired %llu next %llu, refusals %u.\n",
      storage.kind==NativeImageKind::flat?"flat":"paged",q(legacy.format),q(legacy.version),
      q(known.floor.namespace_sequence),q(known.floor.minimum_checkpoint),q(known.sequence),
      q(original.checkpoint),known.expected.size(),q(known.retired),q(legacy.next_inode),refused+1);
  std::printf("old %llu/%llu/%zu/%llu/%llu/%zu/%zu compact %llu/%llu/%zu/%llu/%llu converted %llu/%llu/%zu/%llu/%llu/%zu/%zu final %llu/%llu/%zu/%llu/%llu; shape %u scan %u publish; resume %llu/%llu.\n",
      q(original.physical),q(b->extent()),original.records.size(),q(original.logical),q(original.stored),
      known.usage.charged_extents,known.usage.live_extents,
      q(compact.physical),q(ci->extent()),compact.records.size(),q(compact.logical),q(compact.stored),
      q(imported_raw.physical),q(imported_copy->extent()),imported_raw.records.size(),q(imported_raw.logical),
      q(imported_raw.stored),converted_usage.charged_extents,converted_usage.live_extents,
      q(final.converted.physical),q(ti->extent()),final.converted.records.size(),q(final.converted.logical),
      q(final.converted.stored),final.scanning,final.published,q(final.baseline_calls),q(final.baseline_flushes));
  require(old_head->read_calls>source_h.read_calls && old_image->read_calls>source_b.read_calls);
  std::printf("extent frames old %llu indexed %llu; authored hole and zero-padded tail exact.\n",
      q(old_extent_bytes),q(imported.extent_frame_bytes));
  std::printf("model image calls/writes/flushes source %zu/%zu/%zu compact %zu/%zu/%zu indexed %zu/%zu/%zu; heads %zu/%zu/%zu, source-copy reads %llu/%llu bytes.\n",
      b->calls,b->writes,b->flushes,ci->calls,ci->writes,ci->flushes,ti->calls,ti->writes,ti->flushes,
      h->calls,ch->calls,th->calls,q(old_image->read_calls-source_b.read_calls),q(old_image->read_bytes-source_b.read_bytes));
  if(rebind) {
    require(!profile && !volume_session && !retain_session && !retained);
    migration_rebind_profile(read_kind(storage),th,ti,final_selected,final.expected,final.final_root.sequence,id(tag+7),*rebind);
    original_h.check(*h,false);original_b.check(*b,false);
    compact_h.check(*ch,false);compact_b.check(*ci,false);baseline_copy.check(*imported_copy,true);
  }else if(profile && volume_session) {
    const std::string_view origin=read_kind(storage);
    // The pre-backfill converted image deliberately has no selector in the
    // old construction. Do not invent one merely to report another cell.
    migration_volume_profile(origin,"old",old_head,old_image,known.floor,original,known.expected,known.sequence,*profile,retain_session);
    migration_volume_profile(origin,"compact",ch,ci,selected,compact,known.expected,known.sequence,*profile,retain_session);
    migration_volume_profile(origin,"final",th,ti,final_selected,final.converted,final.expected,final.final_root.sequence,*profile,retain_session);
    original_h.check(*h,false);original_b.check(*b,false);
    compact_h.check(*ch,false);compact_b.check(*ci,false);
    baseline_copy.check(*imported_copy,true);
  }else if(profile) {
    const std::string_view origin=read_kind(storage);
    migration_read_profile(origin,"old",old_image,storage,original,known.expected,known.sequence,&known.floor,*profile,retained);
    migration_read_profile(origin,"compact",ci,storage,compact,known.expected,known.sequence,&selected,*profile,retained);
    migration_read_profile(origin,"converted",imported_copy,indexed_storage,imported_raw,known.expected,known.sequence,nullptr,*profile,retained);
    migration_read_profile(origin,"final",ti,indexed_storage,final.converted,final.expected,final.final_root.sequence,&final_selected,*profile,retained);
    // The added mode never changes the already verified live originals or
    // target success images and never reads the original head providers.
    original_h.check(*h,false);original_b.check(*b,false);
    compact_h.check(*ch,false);compact_b.check(*ci,false);
    baseline_copy.check(*imported_copy,true);
  }
}
}
int main(int argc,char** argv) {
  try {
    const auto argument=argc==2?std::string_view(argv[1]):std::string_view{};
    require(argc==1 || (argc==2 && (argument=="--read-amplification" || argument=="--retained-read" ||
        argument=="--volume-session-read" || argument=="--volume-session-retained-read" ||
        argument=="--volume-session-compaction-rebind")));
    const bool retained=argument=="--retained-read";
    const bool retain_session=argument=="--volume-session-retained-read";
    const bool volume_session=argument=="--volume-session-read" || retain_session;
    const bool rebind=argument=="--volume-session-compaction-rebind";
    ReadTotals observations;
    RebindTotals rebind_observations;
    auto* profile=argc==2 && !rebind?&observations:nullptr;
    auto* rebind_profile=rebind?&rebind_observations:nullptr;
    exercise({NativeImageKind::flat,0},140,profile,retained,volume_session,retain_session,rebind_profile);
    exercise({NativeImageKind::paged,limits.maximum_physical_bytes},150,profile,retained,volume_session,retain_session,rebind_profile);
    std::puts("FlitzFS legacy format continuity: two old kinds, two same-format compactions, two indexed conversions, six target-only shape publications, four allocator clones.");
    if(rebind_profile) {
      const auto& t=rebind_observations;
      require(t.cohorts==2 && t.opens==6 && t.closes==6 && t.refusals==18 && t.mutations==4 &&
          t.barriers==4 && t.handoffs==2 && t.phases==8 && t.requests==80 &&
          t.requested==2163368 && t.returned==2163240 && t.zeros==24);
      std::puts("FlitzFS indexed owner rebind: 2 cohorts, 6 retained original lifetimes, 4 constrained writes, 4 named barriers, 2 compactions, 8 read phases, 80 requests, 2163368 requested bytes, 2163240 returned bytes, 24 zero results, 18 refusals, old/new independent cold equality.");
    }else if(profile && retain_session) {
      require(observations.audits==6 && observations.cells==6 && observations.segments==30 &&
          observations.baselines==18 && observations.head_baselines==6 &&
          observations.opens==24 && observations.closes==24 && observations.refusals==96 &&
          observations.requests==1080 && observations.requested==841200 &&
          observations.returned==839328 && observations.zero==174);
      std::puts("FlitzFS legacy retained volume sessions: 6 selected pairs, 6 independent audits, 6 cells, 30 ordered trace segments, 6 head and 18 image baseline fences, 24 open/cleanup/close lifetimes, 96 refusals, 1080 requests, 841200 requested bytes, 839328 returned bytes, 174 zero results.");
    }else if(profile && volume_session) {
      require(observations.audits==6 && observations.cells==30 && observations.baselines==90 &&
          observations.head_baselines==30 && observations.opens==120 && observations.closes==120 &&
          observations.refusals==480 && observations.requests==1080 && observations.requested==841200 &&
          observations.returned==839328 && observations.zero==174);
      std::puts("FlitzFS legacy volume session reads: 6 selected pairs, 6 independent audits, 30 cells, 30 head and 90 image baseline fences, 120 open/cleanup/close lifetimes, 480 refusals, 1080 requests, 841200 requested bytes, 839328 returned bytes, 174 zero results.");
    }else if(profile && retained) {
      require(observations.audits==8 && observations.cells==40 && observations.baselines==40 &&
          observations.requests==1440 && observations.requested==1121600 &&
          observations.returned==1119104 && observations.zero==232);
      std::puts("FlitzFS legacy retained native reads: 8 selected images, 8 independent audits, 40 cells, 40 baseline fences, 1440 requests, 1121600 requested bytes, 1119104 returned bytes, 232 zero results.");
    }else if(profile) {
      require(observations.audits==8 && observations.cells==80 && !observations.baselines && observations.requests==2880 &&
          observations.requested==2243200 && observations.returned==2238208 && observations.zero==464);
      std::puts("FlitzFS legacy read amplification: 8 selected images, 8 independent audits, 80 cells, 2880 requests, 2243200 requested bytes, 2238208 returned bytes, 464 zero results.");
    }
    return 0;
  }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
