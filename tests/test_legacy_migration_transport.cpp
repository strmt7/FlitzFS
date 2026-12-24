#include "legacy_migration_transport.hpp"
#include "flitzfs/native_session.hpp"
#include "native_fs_fixture.hpp"
#include "native_security_fixture.hpp"
#include "paged_physical_inspection.hpp"
#include <array>
#include <cstdio>
#include <map>
#include <source_location>
#include <stdexcept>
#include <string>
using namespace flitzfs;
namespace mig=flitzfs::migration_packet;
namespace tr=flitzfs::migration_transport;
namespace {
using Bytes=native_fixture::Bytes;
void require(bool v,const std::source_location at=std::source_location::current()){
  if(!v)throw std::runtime_error("legacy migration packet contract at line "+
      std::to_string(at.line())+" column "+std::to_string(at.column()));
}
template<class F> void rejected_with(F&& f,std::string_view label,
    const std::source_location at=std::source_location::current()) {
  bool matched=false;
  try{f();}catch(const std::exception& e){matched=std::string_view(e.what())==label;}
  require(matched,at);
}
mig::Origin observed(NativeFileSession& session,const native_fixture::Ram& head,const native_fixture::Ram& image){
  require(head.durable_matches_live() && image.durable_matches_live());
  const auto fs=session.snapshot();const auto storage=fs.storage_info();const auto usage=fs.allocation_usage();
  return {session.volume_info().selection,fs.sequence(),storage.generation,storage.checkpoint_generation,
      storage.physical_end,head.stable.size(),image.stable.size(),usage.charged_extents,usage.live_extents,
      detail::record_digest(head.stable),detail::record_digest(image.stable)};
}
std::uint64_t number(std::span<const std::byte> bytes,std::size_t at,unsigned n){
  require(n && n<=8 && at<=bytes.size() && n<=bytes.size()-at);
  std::uint64_t value=0;for(unsigned i=0;i<n;++i)value|=std::uint64_t(std::to_integer<unsigned>(bytes[at+i]))<<(8*i);
  return value;
}
void reseal(Bytes& packet){
  require(packet.size()>=32);
  const auto digest=detail::record_digest(std::span<const std::byte>(packet).first(packet.size()-32));
  std::copy(digest.begin(),digest.end(),packet.end()-32);
}
struct Expected {
  NativeFileInfo file;
  std::optional<NativeBasicMetadata> basic;
  std::optional<NativeSecurityDescriptor> sd;
  std::optional<std::uint64_t> reservation;
  Bytes payload;
};
struct RowOffset {std::size_t fixed=0,name=0,security=0,payload=0,payload_size=0;};

// Separate fixture oracle using the documented byte positions, true direct
// native lookup/readback and authored expected old data. Does not use the
// exporter/receiver row parser or recompute its encoded source.
std::map<std::string,RowOffset> inspect(const Bytes& packet,const mig::Origin& origin,
    const std::map<std::string,Expected>& expected){
  constexpr std::size_t header=272,fixed=136;
  require(packet.size()>=header+32 && mig::same_bytes(std::span<const std::byte>(packet).first(8),mig::bytes_of("FLTZMIG1")));
  require(number(packet,8,4)==1 && number(packet,12,4)==0 &&
      mig::same_bytes(std::span<const std::byte>(packet).subspan(16,16),origin.selection.volume_identity) &&
      mig::same_bytes(std::span<const std::byte>(packet).subspan(32,16),origin.selection.image_identity) &&
      number(packet,64,8)==origin.selection.epoch && number(packet,72,8)==origin.selection.minimum_checkpoint &&
      number(packet,80,8)==origin.selection.namespace_sequence && number(packet,120,8)==origin.sequence &&
      number(packet,128,8)==origin.generation && number(packet,136,8)==origin.checkpoint &&
      number(packet,144,8)==origin.physical_end && number(packet,152,8)==origin.head_extent &&
      number(packet,160,8)==origin.image_extent && number(packet,168,8)==origin.charged_extents &&
      number(packet,176,8)==origin.live_extents &&
      mig::same_bytes(std::span<const std::byte>(packet).subspan(184,32),origin.head_digest) &&
      mig::same_bytes(std::span<const std::byte>(packet).subspan(216,32),origin.image_digest) &&
      number(packet,248,4)==expected.size() && number(packet,252,4)==0 &&
      number(packet,264,8)==packet.size()-header-32);
  std::map<std::string,RowOffset> offsets;
  const auto end=packet.size()-32;std::size_t at=header;std::uint64_t logical=0;
  auto raw=std::span<const std::byte>(packet);
  for(std::size_t row=0;row<expected.size();++row){
    require(at<=end && fixed<=end-at);
    const auto path_len=number(raw,at+92,4),sd_len=number(raw,at+96,4),data_len=number(raw,at+100,4);
    require(path_len<=end-at-fixed && sd_len<=end-at-fixed-path_len &&
        data_len<=end-at-fixed-path_len-sd_len);
    const auto name_at=at+fixed,sd_at=name_at+static_cast<std::size_t>(path_len),
        data_at=sd_at+static_cast<std::size_t>(sd_len);
    std::string name(reinterpret_cast<const char*>(packet.data()+name_at),static_cast<std::size_t>(path_len));
    const auto& row_info=expected.at(name);
    require(offsets.emplace(name,RowOffset{at,name_at,sd_at,data_at,static_cast<std::size_t>(data_len)}).second);
    const auto& file=row_info.file;
    const auto profile=(file.directory?1U:0U)|(row_info.reservation?2U:0U)|
        (row_info.basic?4U:0U)|(row_info.sd?8U:0U);
    require(number(raw,at,8)==file.inode && number(raw,at+8,8)==file.parent &&
        number(raw,at+16,8)==file.logical_bytes && number(raw,at+24,8)==file.created_sequence &&
        number(raw,at+32,8)==file.modified_sequence && number(raw,at+40,8)==profile &&
        number(raw,at+48,8)==row_info.reservation.value_or(0));
    const auto basic=row_info.basic.value_or(NativeBasicMetadata{});
    require(number(raw,at+56,8)==basic.creation_time && number(raw,at+64,8)==basic.last_access_time &&
        number(raw,at+72,8)==basic.last_write_time && number(raw,at+80,8)==basic.change_time &&
        number(raw,at+88,4)==basic.attributes);
    if(row_info.sd)require(sd_len==row_info.sd->size() &&
        mig::same_bytes(raw.subspan(sd_at,static_cast<std::size_t>(sd_len)),*row_info.sd));
    else require(sd_len==0);
    require(data_len==row_info.payload.size() &&
        mig::same_bytes(raw.subspan(data_at,static_cast<std::size_t>(data_len)),row_info.payload) &&
        mig::same_bytes(raw.subspan(at+104,32),detail::record_digest(row_info.payload)));
    logical+=data_len;at=data_at+static_cast<std::size_t>(data_len);
  }
  require(at==end && number(raw,256,8)==logical &&
      mig::same_bytes(raw.last(32),detail::record_digest(raw.first(end))));
  return offsets;
}

inline constexpr PagedStoreLimits target_limits{tr::target_physical_cap};
inline constexpr StoreCompressionOptions target_codec{StoreCompressionMode::raw,1,false};
std::shared_ptr<native_fixture::Ram> target_copy(const Bytes& data) {
  auto ram=native_fixture::image(data,4096);ram->capacity=target_limits.maximum_physical_bytes;return ram;
}
bool same_inventory_checkpoint(const PagedStoreInfo& a,const PagedStoreInfo& b) {
  return a.checkpoint_generation==b.checkpoint_generation && a.physical_end==b.physical_end &&
      a.objects==b.objects && a.logical_bytes==b.logical_bytes &&
      a.stored_payload_bytes==b.stored_payload_bytes && a.height==b.height &&
      a.metadata_page_bytes==b.metadata_page_bytes && a.mirrored_payloads==b.mirrored_payloads;
}
bool same_checkpoint(const PagedStoreInfo& a,const PagedStoreInfo& b) {
  return same_inventory_checkpoint(a,b) && a.generation==b.generation &&
      a.degraded_roots==b.degraded_roots && a.degraded_metadata==b.degraded_metadata &&
      a.degraded_payloads==b.degraded_payloads;
}
bool healthy(const PagedStoreInfo& info) {
  return info.mirrored_payloads && !info.degraded_roots && !info.degraded_metadata && !info.degraded_payloads;
}
bool exact_cut_checkpoint(const PagedStoreInfo& seen,const PagedStoreInfo& expected) {
  // Successful measured checkpoints have the two ordinary published root
  // generations checkpoint and checkpoint+1; a cut can select the low peer
  // only with actually degraded roots, never a healthy lower generation.
  return healthy(expected) && expected.generation>expected.checkpoint_generation &&
      expected.generation-expected.checkpoint_generation==1 &&
      same_inventory_checkpoint(seen,expected) &&
      (seen.generation==expected.generation ||
       (seen.degraded_roots && seen.generation==expected.checkpoint_generation));
}
std::optional<tr::Observed> read_cold(const tr::Plan& plan,const Bytes& bytes,tr::State expected) {
  const auto backing=target_copy(bytes);
  std::optional<tr::Observed> result;
  try {
    const auto selected=PagedObjectStoreSnapshot::open(backing,target_limits);
    result=plan.observe(selected,expected);
  }catch(const std::exception&){}
  require(backing->calls==0 && backing->writes==0 && backing->flushes==0 &&
      backing->live==bytes && backing->stable==bytes);
  return result;
}
struct Baseline {Bytes bytes;PagedStoreInfo storage;};
void resume_control(const native_fixture::Ram& backing,const Bytes& seed,
    const PagedObjectStoreWriter& writer,const PagedStoreInfo& expected) {
  require(backing.calls==1 && backing.writes==0 && backing.flushes==1 &&
      backing.live==seed && backing.stable==seed && !writer.poisoned() &&
      same_checkpoint(writer.snapshot().info(),expected));
  require(backing.calls==1 && backing.writes==0 && backing.flushes==1);
}
struct Counts {
  std::size_t cases=0,old=0,next=0,degraded=0,ready_manifest_after_error=0,
      healthy_ready_after_error=0,degraded_ready_after_error=0,returned_commit=0;
};
struct StageCounts {std::size_t calls=0,writes=0,flushes=0;};
PagedStoreInfo issue(PagedObjectStoreWriter& writer,const tr::Plan& plan,std::uint32_t ordinal,
    bool& committed,bool& flushed) {
  if(ordinal<plan.chunks()) {
    const auto changes=plan.stage(ordinal);
    const auto out=writer.commit(changes);committed=true;return out;
  }
  require(ordinal==plan.chunks());
  const auto change=plan.finish();
  const auto out=writer.commit({&change,1});committed=true;
  const auto checked=writer.flush_checkpoint();flushed=true;
  require(same_checkpoint(out,checked));return checked;
}
Baseline stage_and_cuts(const tr::Plan& plan,const Baseline& prior,
    std::uint32_t ordinal,std::array<Counts,3>& fault_counts,StageCounts& boundaries) {
  const tr::State old{tr::Phase::pending,ordinal};
  const bool final=ordinal==plan.chunks();
  const tr::State next{final?tr::Phase::ready:tr::Phase::pending,final?ordinal:ordinal+1};
  const auto old_seen=read_cold(plan,prior.bytes,old);
  require(old_seen && old_seen->healthy() && old_seen->complete==final && !old_seen->healthy_ready() &&
      same_checkpoint(old_seen->storage,prior.storage));
  auto measured=target_copy(prior.bytes);
  PagedStoreInfo new_info;
  {
    auto writer=PagedObjectStoreWriter::resume(measured,plan.identity(),prior.storage.generation,target_limits,target_codec);
    resume_control(*measured,prior.bytes,writer,prior.storage);
    const auto calls=measured->calls,writes=measured->writes,flushes=measured->flushes;
    bool committed=false,flushed=false;
    new_info=issue(writer,plan,ordinal,committed,flushed);
    require(committed && flushed==final && !writer.poisoned() && healthy(new_info));
    boundaries={measured->calls-calls,measured->writes-writes,measured->flushes-flushes};
    require(boundaries.calls && boundaries.calls<=128 && boundaries.calls==boundaries.writes+boundaries.flushes &&
        boundaries.writes && boundaries.flushes==(final?4U:3U) && measured->durable_matches_live());
  }
  const auto new_bytes=measured->durable_bytes();
  const auto new_seen=read_cold(plan,new_bytes,next);
  require(new_seen && new_seen->healthy() && new_seen->healthy_ready()==final &&
      same_checkpoint(new_seen->storage,new_info) && !read_cold(plan,new_bytes,old) &&
      exact_cut_checkpoint(old_seen->storage,prior.storage) && exact_cut_checkpoint(new_seen->storage,new_info) &&
      !exact_cut_checkpoint(old_seen->storage,new_info) && !exact_cut_checkpoint(new_seen->storage,prior.storage));
  for(unsigned fault=0;fault<3;++fault)for(std::size_t cut=0;cut<boundaries.calls;++cut) {
    auto& counts=fault_counts.at(fault);
    auto trial=target_copy(prior.bytes);
    bool committed=false,flushed=false,failed=false;
    {
      auto writer=PagedObjectStoreWriter::resume(trial,plan.identity(),prior.storage.generation,target_limits,target_codec);
      resume_control(*trial,prior.bytes,writer,prior.storage);
      const auto calls=trial->calls;
      trial->failure=fault;trial->fail_at=calls+cut;
      try{(void)issue(writer,plan,ordinal,committed,flushed);}
      catch(const std::exception&){failed=true;}
      require(failed && writer.poisoned() && !flushed && (!committed || final) &&
          trial->calls==calls+cut+1);
    }
    const auto durable=trial->durable_bytes();
    const auto before=read_cold(plan,durable,old),after=read_cold(plan,durable,next);
    require(bool(before)!=bool(after));
    const auto& seen=before?*before:*after;
    require(exact_cut_checkpoint(seen.storage,before?prior.storage:new_info));
    if(before){++counts.old;require(!seen.healthy_ready());}
    else {
      ++counts.next;
      if(final) {
        ++counts.ready_manifest_after_error;
        if(seen.healthy())++counts.healthy_ready_after_error;
        else ++counts.degraded_ready_after_error;
      }
      require(seen.healthy_ready()==(final && seen.healthy()));
    }
    if(!seen.healthy())++counts.degraded;
    if(committed)++counts.returned_commit;
    ++counts.cases;
  }
  return {new_bytes,new_info};
}
void replace_digest(Bytes& bytes,std::size_t at,const mig::Digest& digest) {
  require(at<=bytes.size() && digest.size()<=bytes.size()-at);
  std::copy(digest.begin(),digest.end(),bytes.begin()+static_cast<std::ptrdiff_t>(at));
}
void target_negatives(const tr::Plan& plan,const Baseline& baseline) {
  const tr::State ready{tr::Phase::ready,plan.chunks()};
  // A true valid store transaction with internally rehashed alternative chunk
  // and manifest is not the independently admitted original packet.
  auto changed=plan.chunk(0);changed.at(tr::chunk_header)^=std::byte{1};
  replace_digest(changed,88,detail::record_digest(std::span<const std::byte>(changed).subspan(tr::chunk_header,tr::chunk_cap)));
  reseal(changed);auto chain=detail::record_digest(plan.initial_chain(),changed);
  for(std::uint32_t i=1;i<plan.chunks();++i){const auto bytes=plan.chunk(i);chain=detail::record_digest(chain,bytes);}
  auto forged=plan.manifest(ready);replace_digest(forged,312,chain);reseal(forged);
  for(unsigned test=0;test<5;++test) {
    auto clone=target_copy(baseline.bytes);
    {
      auto writer=PagedObjectStoreWriter::resume(clone,plan.identity(),baseline.storage.generation,target_limits,target_codec);
      resume_control(*clone,baseline.bytes,writer,baseline.storage);
      if(test==0) {
        const std::array<StoreMutation,2> changes{{{1,false,forged},{2,false,changed}}};
        (void)writer.commit(changes);
      }else if(test==1) {
        const StoreMutation missing{std::uint64_t{plan.chunks()}+1,true,{}};
        (void)writer.commit({&missing,1});
      }else if(test==2) {
        const StoreMutation extra{99,false,plan.chunk(0)};(void)writer.commit({&extra,1});
      }else {
        auto wrong=plan.manifest(ready);wrong.at(test==3?308U:136U)^=std::byte{1};reseal(wrong);
        const StoreMutation wrong_header{1,false,std::move(wrong)};(void)writer.commit({&wrong_header,1});
      }
      require(!writer.poisoned() && clone->durable_matches_live());
    }
    const auto durable=clone->durable_bytes();
    const auto checked=PagedObjectStoreSnapshot::open(target_copy(durable),target_limits);
    checked.verify_all();require(healthy(checked.info()));
    require(!plan.observe(checked,ready));
  }
}
// Separate actual selected target payload mirror control on a cold clone of
// the fully verified ready export. Geometry comes from the stock current
// checkpoint, not a byte search, fixed physical offset or discarded root.
void target_mirror_refusal(const tr::Plan& plan,const Baseline& baseline) {
  const auto backing=target_copy(baseline.bytes);
  const auto snapshot=PagedObjectStoreSnapshot::open(backing,target_limits);
  snapshot.verify_all();require(snapshot.identity()==plan.identity() && healthy(snapshot.info()) &&
      same_checkpoint(snapshot.info(),baseline.storage));
  constexpr std::uint64_t object=2;
  const auto expected=plan.chunk(0),frame=snapshot.read(object,tr::chunk_header+tr::chunk_cap+32);
  const auto meta=snapshot.stat(object);
  require(meta && frame==expected && meta->logical_bytes==frame.size() && meta->stored_payload_bytes==frame.size());
  struct Region {std::uint64_t object,at,length;};
  std::vector<Region> regions;
  std::optional<detail::PagedPhysicalRecord> hit;
  detail::PagedPhysicalInspection::visit_published_roots(snapshot,[&](const auto& root,const auto& record){
    if(!root.selected)return;
    require(root.generation==baseline.storage.generation && root.checkpoint==baseline.storage.checkpoint_generation &&
        root.layout.end==baseline.storage.physical_end && root.layout.end<=baseline.bytes.size());
    if(record.object_id==object){require(!hit);hit=record;}
    detail::PagedPhysicalInspection::visit_record_ranges(record,[&](std::uint64_t at,std::uint64_t length){
      require(length && at>=root.layout.root_region_bytes && at<root.layout.end &&
          length<=root.layout.end-at && regions.size()<4096);
      regions.push_back({record.object_id,at,length});
    });
  });
  require(hit && hit->primary && hit->peer && hit->primary!=hit->peer && hit->stream_unit &&
      hit->stream_unit==snapshot.isolation_unit() &&
      hit->primary/hit->stream_unit!=hit->peer/hit->stream_unit &&
      hit->header_bytes && hit->stored_bytes==frame.size());
  const auto complete=std::uint64_t{hit->header_bytes}+hit->stored_bytes;
  const auto payload_byte=std::uint64_t{hit->header_bytes}+tr::chunk_header;
  require(payload_byte<complete);
  std::array<Bytes,2> replicas;
  std::optional<std::uint64_t> damage_at;
  for(std::size_t i=0;i<regions.size();++i) {
    const auto& range=regions[i];if(range.object!=object)continue;
    for(std::size_t j=0;j<regions.size();++j)if(i!=j){
      const auto& other=regions[j];
      require(range.at+range.length<=other.at || other.at+other.length<=range.at);
    }
    const unsigned copy=replicas[0].size()<complete?0U:1U;
    auto& replica=replicas[copy];const auto consumed=replica.size();
    require(consumed<complete && range.length<=complete-consumed);
    if(!consumed)require(range.at==(copy==0?hit->primary:hit->peer));
    if(copy==0 && payload_byte>=consumed && payload_byte-consumed<range.length) {
      require(!damage_at);damage_at=range.at+(payload_byte-consumed);
    }
    const auto part=std::span<const std::byte>(baseline.bytes).subspan(static_cast<std::size_t>(range.at),
        static_cast<std::size_t>(range.length));
    replica.insert(replica.end(),part.begin(),part.end());
  }
  require(damage_at && *damage_at<baseline.bytes.size() &&
      baseline.bytes[static_cast<std::size_t>(*damage_at)]==expected.at(tr::chunk_header));
  for(const auto& replica:replicas)
    require(replica.size()==complete &&
        mig::same_bytes(std::span<const std::byte>(replica).subspan(hit->header_bytes),frame));
  require(backing->calls==0 && backing->stable==baseline.bytes && backing->live==baseline.bytes);
  auto broken=baseline.bytes;broken.at(static_cast<std::size_t>(*damage_at))^=std::byte{1};
  const auto damaged_backing=target_copy(broken);
  const auto damaged=PagedObjectStoreSnapshot::open(damaged_backing,target_limits);
  damaged.verify_all();const auto after=damaged.info();
  require(after.generation==baseline.storage.generation && after.checkpoint_generation==baseline.storage.checkpoint_generation &&
      after.physical_end==baseline.storage.physical_end && after.mirrored_payloads &&
      after.degraded_payloads && !after.degraded_roots && !after.degraded_metadata &&
      damaged.read(object,tr::chunk_header+tr::chunk_cap+32)==frame);
  const auto verified=plan.observe(damaged,{tr::Phase::ready,plan.chunks()});
  require(verified && verified->complete && verified->storage.degraded_payloads &&
      !verified->healthy() && !verified->healthy_ready() &&
      damaged_backing->calls==0 && damaged_backing->stable==broken && damaged_backing->live==broken);
}
void run(){
  const auto head=native_fixture::image({},4096),back=native_fixture::image({},4096);
  auto vid=native_fixture::identity(),iid=vid;iid[1]=std::byte{96};
  const auto root_sd=native_security_fixture::descriptor(1),top_sd=native_security_fixture::descriptor(2);
  const auto nested_sd=native_security_fixture::descriptor(3),rich=native_security_fixture::descriptor(4);
  auto null_sd=rich;null_sd.resize(44);native_security_fixture::put(null_sd,16,0);
  auto absent_sd=null_sd;native_security_fixture::put(absent_sd,2,0x8000,2);
  auto empty_sd=null_sd;empty_sd.resize(52);native_security_fixture::put(empty_sd,16,44);
  native_security_fixture::put(empty_sd,44,2,1);native_security_fixture::put(empty_sd,46,8,2);
  for(const auto* sd:std::array<const Bytes*,7>{&root_sd,&top_sd,&nested_sd,&rich,&null_sd,&absent_sd,&empty_sd})
    require(native_security_descriptor_framed(*sd));
  const NativeBasicMetadata root_basic{1101,2202,3303,0,0x10};
  const NativeBasicMetadata top_basic{1109,2210,3311,0,0x10},nested_basic{1120,2221,3322,4423,0x10};
  const NativeBasicMetadata keep_basic{1124,2225,3326,0,0x20},sparse_basic{1127,2228,3329,4430,0x20};
  const NativeBasicMetadata empty_basic{1131,2232,3333,0,0},after_basic{1134,2235,3336,0,0x20};
  const NativeBasicMetadata fresh_basic{1137,2238,3339,4440,0x20};
  auto fs=NativeFileSession::create_indexed_volume(head,vid,back,iid,{128ULL*1024*1024},
      {StoreCompressionMode::raw,1,false},NativeDispositionPolicy::windows_global,
      NativeVolumeRootMetadata{root_basic,root_sd},NativeVolumePlacement::external,NativeIndexedDataLayout::extents);
  (void)fs.create_entry("Top",true,top_basic,top_sd);
  (void)fs.create_entry("Top/Nested",true,nested_basic,nested_sd);
  const NativePreparedCreateOptions prepared{{true,true,true},{true},{true,true},{false}};
  const NativeSessionCreateOptions ordinary{{true,true,true},{true},{true,true},false};
  const auto keep=native_fixture::data(37,71),tail=native_fixture::data(9,72),
      prior=native_fixture::data(17,73),fresh=native_fixture::data(5,74);
  auto reserved=fs.create_prepared_storage("Top/keep",false,keep_basic,null_sd,
      std::optional<std::uint64_t>{8192},prepared);
  fs.adopt_prepared(reserved.handle);
  require(fs.write_storage_result(reserved.handle,0,keep).bytes==keep.size());
  (void)fs.set_basic_metadata(reserved.handle,keep_basic);
  fs.cleanup(reserved.handle,false);fs.close(reserved.handle);
  // Actual old stored UTF-8 path, including a supplementary Unicode scalar.
  const std::string sparse_path="Top/Nested/\xF0\x9F\x98\x80-Sparse";
  auto sparse=fs.create_open(sparse_path,false,sparse_basic,absent_sd,ordinary);
  require(fs.write_storage_result(sparse.handle,131068,tail).bytes==tail.size());
  (void)fs.set_basic_metadata(sparse.handle,sparse_basic);
  fs.cleanup(sparse.handle,false);fs.close(sparse.handle);
  (void)fs.create_entry("Top/empty",false,empty_basic,empty_sd);
  auto original=fs.create_open("Top/old",false,after_basic,rich,ordinary);
  require(fs.write_storage_result(original.handle,0,prior).bytes==prior.size());
  (void)fs.rename(original.handle,"Top/After",false);(void)fs.set_basic_metadata(original.handle,after_basic);
  fs.cleanup(original.handle,false);fs.close(original.handle);
  auto replacement=fs.create_open("Top/old",false,fresh_basic,top_sd,ordinary);
  require(replacement.info.inode!=original.info.inode &&
      fs.write_storage_result(replacement.handle,0,fresh).bytes==fresh.size());
  (void)fs.set_basic_metadata(replacement.handle,fresh_basic);
  fs.cleanup(replacement.handle,false);fs.close(replacement.handle);
  (void)fs.create_entry("legacy"); // historical unstamped/no-descriptor inode
  const auto committed=fs.flush().sequence;require(fs.stats().contexts==0 && !fs.poisoned());
  Bytes logical_sparse(131077);std::copy(tail.begin(),tail.end(),logical_sparse.begin()+131068);
  std::map<std::string,Expected> expected;
  {
    const auto snap=fs.snapshot();
    auto add=[&](std::string path,std::optional<NativeBasicMetadata> basic,std::optional<NativeSecurityDescriptor> sd,
        std::optional<std::uint64_t> reservation,Bytes bytes){
      const auto file=snap.stat(path);
      require(file.path==path && snap.basic_metadata(file.inode)==basic &&
          snap.security_descriptor(file.inode)==sd && snap.allocation_info(file.inode).reserved_bytes==reservation &&
          file.logical_bytes==bytes.size());
      if(!file.directory)require(snap.read(path,0,static_cast<std::uint32_t>(bytes.size()+1))==bytes);
      require(expected.emplace(std::move(path),Expected{file,basic,std::move(sd),reservation,std::move(bytes)}).second);
    };
    add("",root_basic,root_sd,{},{});add("Top",top_basic,top_sd,{},{});
    add("Top/Nested",nested_basic,nested_sd,{},{});
    add("Top/keep",keep_basic,null_sd,8192,keep);add(sparse_path,sparse_basic,absent_sd,{},logical_sparse);
    add("Top/empty",empty_basic,empty_sd,{},{});add("Top/After",after_basic,rich,{},prior);
    add("Top/old",fresh_basic,top_sd,{},fresh);add("legacy",{},{},{},{});
    require(snap.stat("Top/After").inode==original.info.inode && snap.stat("Top/old").inode==replacement.info.inode &&
        snap.list().size()==2 && snap.list("Top").size()==5 && snap.list("Top/Nested").size()==1 &&
        !snap.needs_session_recovery() && snap.sequence()==committed);
  }
  const auto origin=observed(fs,*head,*back);
  require(origin.sequence==committed && origin.live_extents==5);
  const auto raw_head=head->stable,raw_image=back->stable;
  const auto head_calls=head->calls,back_calls=back->calls;
  const auto head_reads=head->read_calls,back_reads=back->read_calls;
  auto frozen=mig::FrozenSource::freeze(raw_head,raw_image,origin);
  const auto packet=frozen.produce(),packet_again=frozen.produce();
  require(packet==packet_again && frozen.verify(packet) && number(packet,256,8)==131136 &&
      number(packet,248,4)==9);
  const auto offsets=inspect(packet,origin,expected);
  const auto name_at=offsets.at(sparse_path).name;
  require(sparse_path.size()==22 &&
      mig::same_bytes(std::span<const std::byte>(packet).subspan(name_at+11,4),
      mig::bytes_of("\xF0\x9F\x98\x80")));
  auto tid=vid;tid[1]=std::byte{99};
  require(packet.size()==133238);
  const auto new_target=target_copy({});
  rejected_with([&]{(void)tr::Plan::admit(std::move(frozen),origin,tid,packet,head,head);},
      "export transport original backing scope");
  rejected_with([&]{(void)tr::Plan::admit(std::move(frozen),origin,tid,packet,head,new_target);},
      "export transport original backing scope");
  rejected_with([&]{(void)tr::Plan::admit(std::move(frozen),origin,iid,packet,head,back);},"export transport independent origin");
  auto wrong_origin=origin;++wrong_origin.sequence;
  rejected_with([&]{(void)tr::Plan::admit(std::move(frozen),wrong_origin,tid,packet,head,back);},"packet integer mismatch");
  auto changed_packet=packet;const auto& kept=offsets.at("Top/keep");
  changed_packet.at(kept.payload)^=std::byte{1};
  replace_digest(changed_packet,kept.fixed+104,detail::record_digest(
      std::span<const std::byte>(changed_packet).subspan(kept.payload,kept.payload_size)));
  reseal(changed_packet);
  rejected_with([&]{(void)tr::Plan::admit(std::move(frozen),origin,tid,changed_packet,head,back);},
      "export transport unverified source packet");
  const Bytes oversized(tr::packet_cap+1);
  rejected_with([&]{(void)tr::Plan::admit(std::move(frozen),origin,tid,oversized,head,back);},"export transport packet budget");
  rejected_with([&]{(void)tr::Plan::admit(std::move(frozen),origin,tid,{},head,back);},"export transport packet budget");
  require(frozen.verify(packet));
  const auto plan=tr::Plan::admit(std::move(frozen),origin,tid,packet,head,back);
  require(!frozen.verify(packet) && plan.source_unchanged() && plan.chunks()==3 && plan.packet_bytes()==packet.size() &&
      plan.chunk(0).size()==65688 && plan.chunk(1).size()==65688 && plan.chunk(2).size()==2318);
  rejected_with([&]{plan.admit_new_backing(head);},"export transport shared backing");
  // Safe live address/control-group negative aliases, not fabricated pointers.
  const std::shared_ptr<StoreByteIo> same_address(head.get(),[](StoreByteIo*){});
  const std::shared_ptr<StoreByteIo> same_owner(head,new_target.get());
  const std::shared_ptr<StoreByteIo> ownerless(std::shared_ptr<StoreByteIo>{},new_target.get());
  const std::shared_ptr<StoreByteIo> owned_null(head,nullptr);
  rejected_with([&]{plan.admit_new_backing(same_address);},"export transport shared backing");
  rejected_with([&]{plan.admit_new_backing(same_owner);},"export transport shared backing");
  rejected_with([&]{plan.admit_new_backing(ownerless);},"export transport shared backing");
  rejected_with([&]{plan.admit_new_backing(owned_null);},"export transport shared backing");
  const auto nonempty=target_copy(Bytes{std::byte{1}});
  rejected_with([&]{plan.admit_new_backing(nonempty);},"export transport nonempty backing");
  require(new_target->calls==0 && new_target->extent()==0 && nonempty->calls==0 && nonempty->extent()==1);
  plan.admit_new_backing(new_target);
  PagedStoreInfo baseline_info;
  {
    auto writer=PagedObjectStoreWriter::create_mirrored(new_target,tid,target_limits,target_codec);
    const StoreMutation initial{1,false,plan.manifest({tr::Phase::pending,0})};
    baseline_info=writer.commit({&initial,1});
    require(healthy(baseline_info) && !writer.poisoned() && new_target->durable_matches_live());
  }
  Baseline baseline{new_target->durable_bytes(),baseline_info};
  const auto seen=read_cold(plan,baseline.bytes,{tr::Phase::pending,0});
  require(seen && seen->healthy() && !seen->complete && !seen->healthy_ready() &&
      same_checkpoint(seen->storage,baseline_info));
  Counts counts;std::array<StageCounts,4> measured{};
  std::array<std::array<Counts,3>,4> observed_cuts{};
  for(std::uint32_t stage=0;stage<4;++stage)
    baseline=stage_and_cuts(plan,baseline,stage,observed_cuts.at(stage),measured.at(stage));
  for(std::size_t stage=0;stage<observed_cuts.size();++stage)
    for(const auto& part:observed_cuts[stage]) {
      require(part.cases==measured[stage].calls && part.old+part.next==part.cases &&
          part.degraded<=part.cases && part.ready_manifest_after_error<=part.next &&
          part.ready_manifest_after_error==part.healthy_ready_after_error+part.degraded_ready_after_error &&
          part.degraded_ready_after_error<=part.degraded &&
          part.returned_commit==(stage==3?1U:0U) &&
          (stage==3 || !part.ready_manifest_after_error));
      counts.cases+=part.cases;counts.old+=part.old;counts.next+=part.next;
      counts.degraded+=part.degraded;counts.ready_manifest_after_error+=part.ready_manifest_after_error;
      counts.healthy_ready_after_error+=part.healthy_ready_after_error;
      counts.degraded_ready_after_error+=part.degraded_ready_after_error;
      counts.returned_commit+=part.returned_commit;
    }
  target_negatives(plan,baseline);
  target_mirror_refusal(plan,baseline);
  auto foreign_id=tid;foreign_id[1]=std::byte{100};
  auto foreign_source=mig::FrozenSource::freeze(raw_head,raw_image,origin);
  const auto foreign=tr::Plan::admit(std::move(foreign_source),origin,foreign_id,packet,head,back);
  require(!read_cold(foreign,baseline.bytes,{tr::Phase::ready,3}));
  const auto stale=target_copy(baseline.bytes);
  require(baseline.storage.generation!=baseline_info.generation);
  rejected_with([&]{(void)PagedObjectStoreWriter::resume(stale,tid,baseline_info.generation,target_limits,target_codec);},
      "FlitzFS paged store: recovery lease/contract mismatch");
  require(stale->calls==0 && stale->stable==baseline.bytes && stale->live==baseline.bytes);
  const auto ready=read_cold(plan,baseline.bytes,{tr::Phase::ready,3});
  const auto total=measured[0].calls+measured[1].calls+measured[2].calls+measured[3].calls;
  require(ready && ready->healthy_ready() && same_checkpoint(ready->storage,baseline.storage) &&
      total<=512 && counts.cases==3*total && counts.old+counts.next==counts.cases &&
      counts.old && counts.next && counts.degraded && counts.ready_manifest_after_error &&
      counts.healthy_ready_after_error && counts.degraded_ready_after_error &&
      counts.ready_manifest_after_error==counts.healthy_ready_after_error+counts.degraded_ready_after_error &&
      counts.returned_commit==3 &&
      plan.source_unchanged() &&
      head->calls==head_calls && back->calls==back_calls &&
      head->read_calls==head_reads && back->read_calls==back_reads &&
      head->stable==raw_head && back->stable==raw_image && head->live==raw_head && back->live==raw_image);
  for(std::size_t i=0;i<measured.size();++i) {
    std::printf("export-stage %zu calls %zu writes %zu flushes %zu\n",i,measured[i].calls,measured[i].writes,measured[i].flushes);
    for(std::size_t fault=0;fault<observed_cuts[i].size();++fault) {
      const auto& part=observed_cuts[i][fault];
      std::printf("export-cut %zu fault %zu cases %zu old %zu next %zu degraded %zu ready-manifest %zu healthy-ready %zu degraded-ready %zu commit-returned %zu\n",
          i,fault,part.cases,part.old,part.next,part.degraded,part.ready_manifest_after_error,
          part.healthy_ready_after_error,part.degraded_ready_after_error,part.returned_commit);
    }
  }
  std::printf("FlitzFS durable export: 133238 packet, 3 chunks, 4 stages, %zu cuts %zu old %zu next %zu degraded, %zu ready-manifest-error (%zu healthy %zu degraded), %zu commit-returned, 20 refusals, 1 readable degraded target.\n",
      counts.cases,counts.old,counts.next,counts.degraded,counts.ready_manifest_after_error,
      counts.healthy_ready_after_error,counts.degraded_ready_after_error,counts.returned_commit);
}
} // namespace
int main(){
  try{run();return 0;}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
