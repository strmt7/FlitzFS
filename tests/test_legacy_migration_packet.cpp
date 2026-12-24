#include "legacy_migration_packet.hpp"
#include "flitzfs/native_session.hpp"
#include "native_fs_fixture.hpp"
#include "native_security_fixture.hpp"
#include "native_indexed_volume.hpp"
#include "paged_physical_inspection.hpp"
#include <array>
#include <cstdio>
#include <map>
#include <source_location>
#include <stdexcept>
#include <string>
using namespace flitzfs;
namespace mig=flitzfs::migration_packet;
namespace {
using Bytes=native_fixture::Bytes;
void require(bool v,const std::source_location at=std::source_location::current()){
  if(!v)throw std::runtime_error("legacy migration packet contract at line "+
      std::to_string(at.line())+" column "+std::to_string(at.column()));
}
template<class F> void rejected(F&& f,const std::source_location at=std::source_location::current()){
  bool refused=false;try{f();}catch(const std::exception&){refused=true;}require(refused,at);
}
template<class F> void rejected_with(F&& f,std::string_view label,
    const std::source_location at=std::source_location::current()) {
  bool matched=false;
  try{f();}catch(const std::exception& e){matched=std::string_view(e.what())==label;}
  require(matched,at);
}
void frozen_writer_refusal() {
  const auto empty=std::make_shared<mig::impl::FrozenIo>(Bytes{});
  auto target=native_fixture::identity();target[1]=std::byte{97};
  // Stock ObjectStoreWriter::Impl::Lease rejects before extent, persistence
  // contract or mutating IO. This is a real attempted writer on private bytes.
  rejected_with([&]{(void)ObjectStoreWriter::create(empty,target,{StoreCompressionMode::raw,1,false});},
      "FlitzFS object store: backend already has a live writer or is missing");
  require(empty->extent()==0 && empty->content_revision()==1);
  const auto bytes=native_fixture::data(17,97);
  const auto frozen=std::make_shared<mig::impl::FrozenIo>(bytes);
  Bytes readback(bytes.size());frozen->read_exact(0,readback);require(readback==bytes);
  auto other_id=target;other_id[1]=std::byte{98};
  rejected_with([&]{(void)ObjectStoreWriter::create(frozen,other_id,{StoreCompressionMode::raw,1,false});},
      "FlitzFS object store: backend already has a live writer or is missing");
  const auto changed=native_fixture::data(bytes.size(),98);require(changed!=bytes);
  rejected_with([&]{frozen->admit_write(bytes.size()+1);},"frozen admission");
  rejected_with([&]{frozen->write_exact(0,changed);},"frozen write");
  rejected_with([&]{frozen->flush();},"frozen flush");
  frozen->read_exact(0,readback);
  require(readback==bytes && frozen->extent()==bytes.size() && frozen->content_revision()==1);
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
void put(Bytes& bytes,std::size_t at,std::uint64_t v,unsigned n){
  require(n && n<=8 && at<=bytes.size() && n<=bytes.size()-at);
  for(unsigned i=0;i<n;++i)bytes[at+i]=static_cast<std::byte>((v>>(8*i))&255);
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
// On a detached healthy copy join the final actual extent of a sparse file
// larger than the inline limit. Resolve its checked name-index key before
// selected physical traversal; reservation does not choose storage layout.
void mirrored_payload_refusal(const Bytes& raw_head,const Bytes& raw_image,
    const mig::Origin& origin,std::string_view sparse_path,std::uint64_t sparse_inode,
    const Bytes& logical) {
  require(logical.size()==131077 && logical.size()>detail::kIndexedInlineFileBytes &&
      logical.size()<kNativeMaxReadBytes && !logical.empty());
  const auto block=(logical.size()-1)/kNativeExtentBytes;
  const auto begin=block*kNativeExtentBytes;
  require(block==2 && begin<logical.size());
  const auto tail=std::span<const std::byte>(logical).subspan(begin);
  const auto requested=static_cast<std::uint32_t>(logical.size()+1);
  require(tail.size()==5 && tail.front()!=std::byte{} && tail.back()!=std::byte{});
  const auto healthy_head=native_fixture::image(raw_head,4096),healthy_back=native_fixture::image(raw_image,4096);
  const auto& selection=origin.selection;
  const auto view=NativeVolumeHeadView::open(healthy_head,selection.volume_identity,
      [&](const StoreIdentity& id)->std::shared_ptr<StoreByteIo>{
        return id==selection.image_identity?healthy_back:nullptr;
      });
  require(view.info().selection==selection && !view.info().degraded &&
      view.filesystem().stat(sparse_path).inode==sparse_inode &&
      view.filesystem().stat(sparse_path).logical_bytes==logical.size() &&
      view.filesystem().read(sparse_path,0,requested)==logical &&
      view.filesystem().read_inode(sparse_inode,logical.size(),1).empty());
  const PagedStoreLimits limits{selection.storage.maximum_physical_bytes};
  const auto paged=PagedObjectStoreSnapshot::open(healthy_back,limits);
  paged.verify_all();
  const auto health=paged.info();
  require(paged.identity()==selection.image_identity && health.generation==origin.generation &&
      health.checkpoint_generation==origin.checkpoint && health.physical_end==origin.physical_end &&
      health.mirrored_payloads && !health.degraded_roots && !health.degraded_metadata && !health.degraded_payloads);
  const detail::NativeNameIndex map(paged);
  const auto earlier=map.find(detail::native_extent_key(sparse_inode,1));
  const auto object=map.find(detail::native_extent_key(sparse_inode,block));
  require(!map.find(detail::native_extent_key(sparse_inode,0)) &&
      earlier && *earlier && object && *object && *earlier!=*object);
  const auto meta=paged.stat(*object);
  const auto frame=paged.read(*object);
  constexpr auto extent_header=detail::kIndexedExtentHeaderBytes;
  require(meta && meta->logical_bytes==frame.size() && meta->stored_payload_bytes==frame.size() &&
      frame.size()==extent_header+tail.size() &&
      mig::same_bytes(std::span<const std::byte>(frame).first(8),mig::bytes_of("FLTXPE01")) &&
      number(frame,8,8)==sparse_inode && number(frame,16,8)==block &&
      mig::same_bytes(std::span<const std::byte>(frame).subspan(extent_header),tail));
  struct Region {std::uint64_t object,at,length;};
  std::vector<Region> regions;
  std::optional<detail::PagedPhysicalRecord> hit;
  detail::PagedPhysicalInspection::visit_published_roots(paged,[&](const auto& root,const auto& record){
    if(!root.selected)return;
    require(root.generation==origin.generation && root.checkpoint==origin.checkpoint &&
        root.layout.end==origin.physical_end && root.layout.end<=raw_image.size());
    if(record.object_id==*object){require(!hit);hit=record;}
    detail::PagedPhysicalInspection::visit_record_ranges(record,[&](std::uint64_t at,std::uint64_t length){
      require(length && at>=root.layout.root_region_bytes && at<root.layout.end &&
          length<=root.layout.end-at && regions.size()<4096);
      regions.push_back({record.object_id,at,length});
    });
  });
  require(hit && hit->primary && hit->peer && hit->primary!=hit->peer &&
      hit->stream_unit==paged.isolation_unit() && hit->stream_unit &&
      hit->primary/hit->stream_unit!=hit->peer/hit->stream_unit &&
      hit->header_bytes && hit->stored_bytes==frame.size());
  const auto complete=std::uint64_t{hit->header_bytes}+hit->stored_bytes;
  const auto payload_byte=std::uint64_t{hit->header_bytes}+extent_header;
  require(payload_byte<complete);
  std::array<Bytes,2> replicas;
  std::optional<std::uint64_t> damage_at;
  for(std::size_t i=0;i<regions.size();++i) {
    const auto& range=regions[i];if(range.object!=*object)continue;
    // Every selected byte range of the target must be uniquely owned.
    for(std::size_t j=0;j<regions.size();++j)if(i!=j){
      const auto& other=regions[j];
      require(range.at+range.length<=other.at || other.at+other.length<=range.at);
    }
    const unsigned copy=replicas[0].size()<complete?0U:1U;
    auto& replica=replicas[copy];
    const auto consumed=replica.size();
    require(consumed<complete && range.length<=complete-consumed);
    if(!consumed)require(range.at==(copy==0?hit->primary:hit->peer));
    if(copy==0 && payload_byte>=consumed && payload_byte-consumed<range.length) {
      require(!damage_at);damage_at=range.at+(payload_byte-consumed);
    }
    const auto part=std::span<const std::byte>(raw_image).subspan(static_cast<std::size_t>(range.at),
        static_cast<std::size_t>(range.length));
    replica.insert(replica.end(),part.begin(),part.end());
  }
  require(damage_at && *damage_at<raw_image.size() && raw_image[static_cast<std::size_t>(*damage_at)]==tail.front());
  for(const auto& replica:replicas)
    require(replica.size()==complete &&
        mig::same_bytes(std::span<const std::byte>(replica).subspan(hit->header_bytes),frame));
  require(healthy_head->calls==0 && healthy_back->calls==0 &&
      healthy_head->live==raw_head && healthy_head->stable==raw_head &&
      healthy_back->live==raw_image && healthy_back->stable==raw_image);
  auto damaged_image=raw_image;
  damaged_image.at(static_cast<std::size_t>(*damage_at))^=std::byte{1};
  const auto broken_head=native_fixture::image(raw_head,4096),broken_back=native_fixture::image(damaged_image,4096);
  const auto damaged=PagedObjectStoreSnapshot::open(broken_back,limits);
  damaged.verify_all();
  const auto after=damaged.info();
  require(after.generation==health.generation && after.checkpoint_generation==health.checkpoint_generation &&
      after.physical_end==health.physical_end && after.mirrored_payloads &&
      after.degraded_payloads && !after.degraded_roots && !after.degraded_metadata && damaged.read(*object)==frame);
  const auto survivor=NativeVolumeHeadView::open(broken_head,selection.volume_identity,
      [&](const StoreIdentity& id)->std::shared_ptr<StoreByteIo>{
        return id==selection.image_identity?broken_back:nullptr;
      });
  const auto surviving=survivor.filesystem().storage_info();
  require(survivor.info().selection==selection && !survivor.info().degraded &&
      survivor.filesystem().sequence()==origin.sequence && surviving.degraded_checkpoint &&
      !surviving.degraded_root && survivor.filesystem().stat(sparse_path).inode==sparse_inode &&
      survivor.filesystem().stat(sparse_path).logical_bytes==logical.size() &&
      survivor.filesystem().read(sparse_path,0,requested)==logical &&
      mig::same_bytes(survivor.filesystem().read_inode(sparse_inode,begin,9),tail) &&
      survivor.filesystem().read_inode(sparse_inode,logical.size(),1).empty());
  auto damaged_origin=origin;damaged_origin.image_digest=detail::record_digest(damaged_image);
  rejected_with([&]{(void)mig::FrozenSource::freeze(raw_head,damaged_image,damaged_origin);},
      "native selected export mismatch");
  require(broken_head->calls==0 && broken_back->calls==0 && broken_head->stable==raw_head &&
      broken_head->live==raw_head && broken_back->stable==damaged_image && broken_back->live==damaged_image);
}
void run(){
  frozen_writer_refusal();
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
  auto clone=mig::FrozenSource::freeze(raw_head,raw_image,origin);
  require(clone.verify(packet));auto retained=std::move(frozen);
  require(!frozen.verify(packet) && retained.verify(packet));
  unsigned wrong_origin=0,packet_refused=0;
  auto bad_origin=[&](mig::Origin candidate){
    rejected([&]{(void)mig::FrozenSource::freeze(raw_head,raw_image,candidate);});++wrong_origin;
  };
  auto wrong=origin;wrong.selection.volume_identity[0]^=std::byte{1};bad_origin(wrong);
  wrong=origin;wrong.selection.image_identity[0]^=std::byte{1};bad_origin(wrong);
  wrong=origin;++wrong.selection.epoch;bad_origin(wrong);
  wrong=origin;++wrong.selection.namespace_sequence;bad_origin(wrong);
  wrong=origin;++wrong.sequence;bad_origin(wrong);
  wrong=origin;++wrong.generation;bad_origin(wrong);
  wrong=origin;++wrong.checkpoint;bad_origin(wrong);
  wrong=origin;++wrong.charged_extents;bad_origin(wrong);
  wrong=origin;--wrong.image_extent;bad_origin(wrong);
  wrong=origin;wrong.head_digest[0]^=std::byte{1};bad_origin(wrong);
  wrong=origin;++wrong.physical_end;bad_origin(wrong);
  auto refused=[&](const Bytes& data){require(!retained.verify(data));++packet_refused;};
  auto altered=packet;altered.back()^=std::byte{1};refused(altered);
  altered=packet;altered.pop_back();refused(altered);
  altered=packet;altered.push_back(std::byte{});refused(altered);
  const RowOffset& k=offsets.at("Top/keep");
  for(const auto at:{std::size_t{8},std::size_t{12},std::size_t{64},std::size_t{120},std::size_t{248},
       k.name,k.fixed+80,k.fixed+40,k.fixed+48,k.security,k.fixed+8}){
    altered=packet;altered.at(at)^=std::byte{1};reseal(altered);refused(altered);
  }
  // Strongest content control: a valid fresh per-file digest AND the complete
  // packet digest do not permit replacement of the true frozen source bytes.
  altered=packet;altered.at(k.payload)^=std::byte{1};
  const auto fake=detail::record_digest(std::span<const std::byte>(altered).subspan(k.payload,k.payload_size));
  std::copy(fake.begin(),fake.end(),altered.begin()+static_cast<std::ptrdiff_t>(k.fixed+104));
  reseal(altered);refused(altered);
  // A body-length-consistent additional byte and valid digest is still
  // rejected by exact native inventory/stream consumption.
  altered=packet;altered.insert(altered.end()-32,std::byte{});
  put(altered,264,number(packet,264,8)+1,8);reseal(altered);refused(altered);
  require(packet_refused==16 && wrong_origin==11 && retained.verify(packet));
  // Genuine stock ordinary read-only selector supports degraded inspection,
  // but this export policy deliberately does not.
  auto damaged_head=raw_head;damaged_head[0]^=std::byte{1};
  const auto dh=native_fixture::image(damaged_head,4096),di=native_fixture::image(raw_image,4096);
  const auto degraded=NativeVolumeHeadView::open(dh,vid,[&](const StoreIdentity& id)->std::shared_ptr<StoreByteIo>{
    return id==iid?di:nullptr;});
  require(degraded.info().degraded);
  wrong=origin;wrong.head_digest=detail::record_digest(damaged_head);
  rejected([&]{(void)mig::FrozenSource::freeze(damaged_head,raw_image,wrong);});
  // Separate exact selected mirrored payload fault: stock read-only recovery
  // from the healthy replica succeeds, but strict migration must refuse it.
  mirrored_payload_refusal(raw_head,raw_image,origin,sparse_path,expected.at(sparse_path).file.inode,logical_sparse);
  // True truncated image rejection by actual stock ordinary selector. No
  // mutating recovery or repair, and no export from its held raw copy.
  auto truncated=raw_image;truncated.resize(1);
  const auto ch=native_fixture::image(raw_head,4096),ci=native_fixture::image(truncated,4096);
  rejected([&]{(void)NativeVolumeHeadView::open(ch,vid,[&](const StoreIdentity& id)->std::shared_ptr<StoreByteIo>{
    return id==iid?ci:nullptr;});});
  wrong=origin;wrong.image_extent=truncated.size();wrong.image_digest=detail::record_digest(truncated);
  rejected([&]{(void)mig::FrozenSource::freeze(raw_head,truncated,wrong);});
  require(head->calls==head_calls && back->calls==back_calls &&
      head->read_calls==head_reads && back->read_calls==back_reads &&
      head->stable==raw_head && back->stable==raw_image && head->live==raw_head && back->live==raw_image);

  // Later real selected descendant, same old volume/image IDs and epoch,
  // distinct immutable source. The earlier packet remains verifiable only
  // against its exact frozen copy, not a rebound/new current generation.
  (void)fs.create_entry("later");(void)fs.flush();
  const auto later_origin=observed(fs,*head,*back);
  require(later_origin.selection==origin.selection && later_origin.sequence>origin.sequence &&
      later_origin.image_digest!=origin.image_digest);
  auto later=mig::FrozenSource::freeze(head->stable,back->stable,later_origin);
  const auto later_packet=later.produce();
  require(later.verify(later_packet) && !later.verify(packet) && !retained.verify(later_packet) &&
      retained.verify(packet) && retained.produce()==packet);
  packet_refused+=2;
  // Actual pending detached original kept alive after Cleanup; dedicated
  // read-only recovery can inspect this state, ordinary export cannot.
  auto detached=fs.create_open("detached",false,keep_basic,root_sd,ordinary);
  require(fs.write_storage_result(detached.handle,0,keep).bytes==keep.size());
  fs.set_delete(detached.handle,true);fs.cleanup(detached.handle,true);(void)fs.flush();
  const auto unresolved_origin=observed(fs,*head,*back);
  const auto uh=native_fixture::image(head->stable,4096),ui=native_fixture::image(back->stable,4096);
  const auto recovery=NativeVolumeHeadView::open_indexed_recovery(uh,vid,
      [&](const StoreIdentity& id)->std::shared_ptr<StoreByteIo>{return id==iid?ui:nullptr;});
  require(recovery.filesystem().needs_session_recovery() &&
      recovery.filesystem().read_inode(detached.info.inode,0,100)==keep);
  rejected([&]{(void)mig::FrozenSource::freeze(head->stable,back->stable,unresolved_origin);});
  fs.close(detached.handle);(void)fs.flush();
  const auto closed_origin=observed(fs,*head,*back);
  auto closed=mig::FrozenSource::freeze(head->stable,back->stable,closed_origin);
  const auto closed_packet=closed.produce();require(closed.verify(closed_packet) && !closed.verify(later_packet));
  ++packet_refused;
  // Authentic sparse logical range exceeding this bounded export budget;
  // no reading/allocating that logical output or publication of a prefix.
  auto huge=fs.create_open("huge",false,keep_basic,root_sd,ordinary);
  (void)fs.truncate_storage_result(huge.handle,mig::max_payload+1);
  fs.cleanup(huge.handle,false);fs.close(huge.handle);(void)fs.flush();
  const auto huge_origin=observed(fs,*head,*back);
  const auto hs=head->stable,bs=back->stable;const auto hc=head->calls,bc=back->calls;
  auto over=mig::FrozenSource::freeze(hs,bs,huge_origin);
  rejected([&]{(void)over.produce();});
  require(head->stable==hs && back->stable==bs && head->calls==hc && back->calls==bc &&
      fs.stats().contexts==0 && retained.verify(packet) && retained.produce()==packet &&
      packet_refused==19 && wrong_origin==11);
  std::puts("FlitzFS legacy export: 9 rows, 131136 bytes, 19 packet and 11 origin refusals, 5 source fences, read-only lease, UTF-8 path, immutable cold copies.");
}
} // namespace
int main(){
  try{run();return 0;}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
