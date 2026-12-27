#include "cfapi_projection_source.hpp"
#include "native_fs_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
namespace p=flitzfs::detail::projection;
using Bytes=std::vector<std::byte>;
std::size_t checks=0,refusals=0,segments=0,compared=0;
void need(bool good,const char* why){++checks;if(!good)throw std::runtime_error(why);}
template<class F> void refused(F&& f,const char* why) {
  ++checks;
  try {f();} catch(const std::exception&) {++refusals;return;}
  throw std::runtime_error(why);
}
StoreIdentity object_id(unsigned n) {
  auto id=native_fixture::identity();id[0]=static_cast<std::byte>(n);return id;
}
const auto volume=object_id(91),image=object_id(92);
const p::Birth birth=object_id(93);
constexpr PagedStoreLimits limits{8ULL*1024*1024};
constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,false};
Bytes pattern(std::size_t n) {
  Bytes out(n);
  constexpr std::array<unsigned,7> motif{3,51,7,92,37,177,1};
  for(std::size_t i=0;i<n;++i)out[i]=static_cast<std::byte>(motif[i%motif.size()]);
  return out;
}
constexpr std::size_t group_members=8;
constexpr std::array<std::string_view,4> fixture_paths{
    "pattern.bin","sparse.bin","empty.bin","group.bin"};
constexpr std::uint64_t authored_nonhole_bytes=65536+4099+23+4133+group_members*kNativeExtentBytes;
static_assert(authored_nonhole_bytes==598079);
struct Seed {
  Bytes source,pattern_file,sparse_file,group_file;
  StoreCommitInfo before_group{},after_group{};
  std::uint64_t before_compacted_lower=0,after_compacted_upper=0;
};
Bytes group_input() {
  // Existing first-party shared-base codec, not a second or supplier encoder.
  // Eight nonzero full extents with the same pseudorandom base and bounded
  // distinct edits; an ordinary framed write is not a periodic store object.
  auto base=native_fixture::data(kNativeExtentBytes,714);
  base.back()=std::byte{0x5d};
  Bytes out;out.reserve(group_members*kNativeExtentBytes);
  for(std::size_t index=0;index<group_members;++index) {
    auto member=base;
    if(index) {
      member[index*719%member.size()]^=std::byte{41};
      member[(index*1409+170)%member.size()]^=std::byte{77};
    }
    out.insert(out.end(),member.begin(),member.end());
  }
  return out;
}
Seed make_seed() {
  Seed out{};out.pattern_file=pattern(65536+4099);
  const auto left=native_fixture::data(23,11),tail=native_fixture::data(4133,13);
  constexpr std::size_t suffix=2U*kNativeExtentBytes+17U;
  out.sparse_file.resize(suffix+tail.size());
  std::copy(left.begin(),left.end(),out.sparse_file.begin());
  std::copy(tail.begin(),tail.end(),out.sparse_file.begin()+static_cast<std::ptrdiff_t>(suffix));
  auto ram=std::make_shared<native_fixture::Ram>();ram->failure_unit=4096;
  {
    auto owner=NativeVolumeFile::create(ram,volume,image,limits,policy);
    owner.create_entry("pattern.bin");auto handle=owner.open("pattern.bin",{true,true,false});
    need(owner.write(handle,0,out.pattern_file).bytes==out.pattern_file.size(),"pattern writer");
    owner.cleanup(handle,false);owner.close(handle);
    owner.create_entry("sparse.bin");handle=owner.open("sparse.bin",{true,true,false});
    need(owner.write(handle,0,left).bytes==left.size()&&owner.write(handle,suffix,tail).bytes==tail.size(),"sparse writer");
    owner.cleanup(handle,false);owner.close(handle);
    owner.create_entry("empty.bin");
    out.group_file=group_input();
    owner.create_entry("group.bin");handle=owner.open("group.bin",{true,true,false});
    need(owner.write(handle,0,out.group_file).bytes==out.group_file.size(),"group writer");
    owner.cleanup(handle,false);owner.close(handle);
    std::array<NativeExtentSelection,group_members> group{};
    {
      const auto before=owner.snapshot();
      const auto entry=before.stat("group.bin");
      out.before_group=before.storage_info();
      need(!entry.directory&&entry.logical_bytes==out.group_file.size()&&
          before.shared_base_info().members==0&&before.shared_base_info().bases==0&&
          before.read("group.bin",0,static_cast<std::uint32_t>(out.group_file.size()))==out.group_file&&
          out.before_group.replicated_checkpoint&&!out.before_group.degraded_root&&
          !out.before_group.degraded_checkpoint,"unoptimized group source");
      for(std::size_t index=0;index<group.size();++index)group[index]={entry.inode,index};
    }
    {
      auto work=owner.prepare_shared_base(group.front(),group);
      bool ready=false;
      for(std::size_t step=0;step<4*group.size()&&!ready;++step)
        ready=owner.advance_shared_base(work);
      need(ready,"bounded shared-base preparation");
      const auto commit=owner.finish_shared_base(work);
      need(commit.applied&&commit.members==group.size()&&commit.prefixed_zstd_members==0&&
          commit.advised_members==0&&commit.skipped_objects.empty()&&
          commit.after_compacted_upper_bound>0&&commit.before_compacted_lower_bound>commit.after_compacted_upper_bound&&
          commit.transaction.storage.stored_payload_bytes<out.before_group.stored_payload_bytes,
          "real shared-base commit and complete compacted price");
      out.before_compacted_lower=commit.before_compacted_lower_bound;
      out.after_compacted_upper=commit.after_compacted_upper_bound;
    }
    (void)owner.flush();
    {
      const auto after=owner.snapshot();
      const auto groups=after.shared_base_info();
      out.after_group=after.storage_info();
      after.verify_all();
      need(groups.members==group.size()&&groups.bases==1&&
          out.after_group.replicated_checkpoint&&!out.after_group.degraded_root&&
          !out.after_group.degraded_checkpoint&&out.after_group.generation>out.before_group.generation&&
          out.after_group.stored_payload_bytes<out.before_group.stored_payload_bytes&&
          out.after_group.stored_payload_bytes<authored_nonhole_bytes&&
          after.read("group.bin",0,static_cast<std::uint32_t>(out.group_file.size()))==out.group_file,
          "mirrored active payload reduction against authored non-hole bytes");
    }
  } // exact model writer released; no provider/native close claim.
  need(ram->durable_matches_live()&&ram->stable.size()>0&&ram->stable.size()<=p::maximum_physical,"fixture durable model");
  out.source=ram->stable;
  need(ram.use_count()==1,"fixture writer alias");
  return out;
}
class Frozen final:public StoreByteIo {
 public:
  explicit Frozen(Bytes bytes):bytes_(std::move(bytes)){}
  mutable std::size_t reads=0;
  bool bad_mark=false,read_fault=false,oversized=false,zero_revision=false;
  std::uint64_t revision=1;
  std::uint64_t extent() const override {
    return oversized?p::maximum_physical+1:bytes_.size();
  }
  std::uint64_t content_revision() const override {return zero_revision?0:revision;}
  void verify_backing() const override {if(bad_mark)throw std::runtime_error("fixture mark changed");}
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
    ++reads;
    if(at>bytes_.size()||out.size()>bytes_.size()-at)throw std::runtime_error("fixture bound");
    if(read_fault) {
      if(!out.empty())out[0]=bytes_[static_cast<std::size_t>(at)];
      throw std::runtime_error("fixture short");
    }
    std::copy_n(bytes_.begin()+static_cast<std::ptrdiff_t>(at),out.size(),out.begin());
  }
  void write_exact(std::uint64_t,std::span<const std::byte>) override {throw std::runtime_error("fixture immutable");}
  void flush() override {throw std::runtime_error("fixture immutable");}
  void admit_write(std::uint64_t) override {throw std::runtime_error("fixture immutable");}
  StoreIoContract contract() const noexcept override {return {};}
 protected:bool allows_writer() const noexcept override{return false;}
 private:const Bytes bytes_;
};
struct Source {
  Frozen* inspect=nullptr; // Test-only borrowed observer, never an owning alias.
  std::shared_ptr<p::BoundedSource> owner;
};
Source source(const Bytes& bytes,p::SourceUse use) {
  auto frozen=std::make_unique<Frozen>(bytes);auto* observer=frozen.get();
  auto bounded=std::make_shared<p::BoundedSource>(std::move(frozen),use);
  return {observer,std::move(bounded)};
}
std::uint64_t le(std::span<const std::byte> bytes,std::size_t at) {
  std::uint64_t value=0;
  for(std::size_t i=8;i>0;--i)value=(value<<8U)|std::to_integer<unsigned>(bytes[at+i-1]);
  return value;
}
void identity_geometry(const p::Row& row,const p::Identity& id) {
  constexpr std::string_view magic="FLTZCP01";
  for(std::size_t i=0;i<magic.size();++i)need(id[i]==static_cast<std::byte>(magic[i]),"identity magic");
  need(std::equal(volume.begin(),volume.end(),id.begin()+8)&&std::equal(image.begin(),image.end(),id.begin()+24),
      "identity volume and image");
  constexpr std::array<std::size_t,9> offsets{40,48,56,64,72,80,88,96,104};
  const std::array<std::uint64_t,9> values{row.selection.epoch,row.selection.minimum_checkpoint,row.namespace_sequence,
      row.storage.generation,row.storage.checkpoint_generation,row.file.inode,row.file.created_sequence,
      row.file.modified_sequence,row.file.logical_bytes};
  for(std::size_t i=0;i<offsets.size();++i)need(le(id,offsets[i])==values[i],"identity field");
  need(std::equal(row.logical_digest.begin(),row.logical_digest.end(),id.begin()+112)&&
      std::equal(birth.begin(),birth.end(),id.begin()+144)&&p::matches_identity(row,id),"identity digest/birth");
}
void compare_piece(p::Reader& reader,const p::Identity& id,const Bytes& expected,std::size_t at,std::size_t count) {
  auto got=reader.read(id,at,static_cast<std::uint32_t>(count));
  need(got.size()==count&&std::equal(got.begin(),got.end(),expected.begin()+static_cast<std::ptrdiff_t>(at)),"core projection bytes");
  ++segments;compared+=count;
}
p::Row positive(const Seed& seed,std::string_view name,const Bytes& expected,bool identity_controls) {
  auto audit=source(seed.source,p::SourceUse::audit);
  auto row=p::admit(audit.owner,name,volume,birth);
  need(row.source_extent==seed.source.size()&&row.physical_digest==record_digest(seed.source)&&
      row.file.logical_bytes==expected.size()&&row.logical_digest==record_digest(expected)&&
      row.storage.replicated_checkpoint&&!row.storage.degraded_checkpoint&&!row.storage.degraded_root&&
      !audit.owner->core_owner_present()&&!audit.owner->counters().fenced&&
      audit.owner->counters().calls<=p::maximum_source_reads,"real native core audit");
  // StoreCommitInfo logical bytes are decoded store-object bodies, not original
  // file bytes; group member records are themselves encoded native objects.
  // Stored payload includes both mirrored copies. Keep the mirror-inclusive
  // strict gate against original authored non-hole content and join cold result.
  need(row.storage.generation==seed.after_group.generation&&
      row.storage.checkpoint_generation==seed.after_group.checkpoint_generation&&
      row.storage.logical_bytes==seed.after_group.logical_bytes&&
      row.storage.stored_payload_bytes==seed.after_group.stored_payload_bytes&&
      row.storage.stored_payload_bytes<seed.before_group.stored_payload_bytes&&
      row.storage.stored_payload_bytes<authored_nonhole_bytes,
      "cold built-in shared-base mirrored payload compression");
  refused([&]{(void)p::admit(audit.owner,name,volume,birth);},"reuse audit");
  auto ra=source(seed.source,p::SourceUse::reader),rb=source(seed.source,p::SourceUse::reader);
  need(ra.owner.get()!=rb.owner.get()&&ra.inspect!=rb.inspect,"independent source provider");
  auto a=p::Reader::open(ra.owner,row),b=p::Reader::open(rb.owner,row);
  need(p::same_row(a->row(),row)&&p::same_row(b->row(),row)&&a->verify()&&b->verify()&&
      ra.owner->core_owner_present()&&rb.owner->core_owner_present(),"independent real recovery");
  refused([&]{(void)p::Reader::open(ra.owner,row);},"duplicate reader owner");
  const auto id=p::identity(row);identity_geometry(row,id);
  if(!expected.empty()){
    for(std::size_t at=0;at<expected.size();) {
      const auto count=(std::min)(p::maximum_piece,expected.size()-at);
      compare_piece(*a,id,expected,at,count);at+=count;
    }
    compare_piece(*b,id,expected,expected.size()-1,1);
    if(expected.size()>4096)compare_piece(*b,id,expected,4095,2);
    if(expected.size()>65536)compare_piece(*b,id,expected,65535,2);
  }
  if(identity_controls){
    const auto reads=rb.owner->counters().calls;
    for(std::size_t i=0;i<id.size();++i) {
      auto bad=id;bad[i]^=std::byte{1};
      need(!p::matches_identity(row,bad),"altered identity not refused");
      refused([&]{(void)b->read(bad,0,1);},"altered identity read");
    }
    refused([&]{(void)b->read(std::span<const std::byte>(id).first(159),0,1);},"short identity");
    refused([&]{(void)b->read(id,0,0);},"empty request");
    refused([&]{(void)b->read(id,row.file.logical_bytes,1);},"extent request");
    refused([&]{(void)b->read(id,row.file.logical_bytes-1,2);},"cross EOF");
    refused([&]{(void)b->read(id,0,static_cast<std::uint32_t>(p::maximum_piece+1));},"piece limit");
    refused([&]{(void)b->read(id,~std::uint64_t{0},1);},"offset overflow");
    need(rb.owner->counters().calls==reads&&!b->fenced(),"invalid request consumed source");
  }
  if(expected.empty())refused([&]{(void)b->read(id,0,1);},"zero-file data read");
  need(a->retire()&&b->retire()&&!a->retire()&&!b->retire()&&
      !ra.owner->core_owner_present()&&!rb.owner->core_owner_present(),"core reader release");
  refused([&]{(void)p::Reader::open(ra.owner,row);},"retired reader role reopened");
  return row;
}
Bytes limited_seed(bool dense) {
  auto ram=std::make_shared<native_fixture::Ram>();ram->failure_unit=4096;
  {
    constexpr PagedStoreLimits excessive{64ULL*1024*1024};
    auto session=dense?NativeVolumeFile::create_dense(ram,limits.maximum_physical_bytes,volume,image,limits,policy):
        NativeVolumeFile::create(ram,volume,image,excessive,policy);
    session.create_entry("pattern.bin");(void)session.flush();
  }
  need(ram->durable_matches_live()&&ram->stable.size()<p::maximum_physical,"fixture native selector source");
  return ram->stable;
}
void negative(const Seed& seed,const p::Row& row) {
  auto wrong_role=source(seed.source,p::SourceUse::reader);
  refused([&]{(void)p::admit(wrong_role.owner,"pattern.bin",volume,birth);},"reader role audit");
  auto audit_role=source(seed.source,p::SourceUse::audit);
  refused([&]{(void)p::Reader::open(audit_role.owner,row);},"audit role reader");
  auto path=source(seed.source,p::SourceUse::audit);
  for(auto bad:{"","../pattern.bin","a/b","a:b","CON","com1.txt","trailing."," .txt"}) {
    refused([&]{(void)p::admit(path.owner,bad,volume,birth);},"path selector");
  }
  need(path.owner->counters().calls==0&&path.inspect->reads==0,"bad path read bytes");
  auto wrong_volume=source(seed.source,p::SourceUse::audit);
  refused([&]{(void)p::admit(wrong_volume.owner,"pattern.bin",object_id(94),birth);},"wrong volume");
  auto bad_selection=row;bad_selection.storage.checkpoint_generation++;
  auto wrong_row=source(seed.source,p::SourceUse::reader);
  refused([&]{(void)p::Reader::open(wrong_row.owner,bad_selection);},"wrong checkpoint");
  auto bad_digest=row;bad_digest.physical_digest[0]^=std::byte{1};
  auto wrong_physical=source(seed.source,p::SourceUse::reader);
  refused([&]{(void)p::Reader::open(wrong_physical.owner,bad_digest);},"wrong physical digest");
  auto bad_logical=row;bad_logical.logical_digest[0]^=std::byte{1};
  auto wrong_logical=source(seed.source,p::SourceUse::reader);
  refused([&]{(void)p::Reader::open(wrong_logical.owner,bad_logical);},"wrong logical digest");
  for(bool dense:{false,true}) {
    const auto body=limited_seed(dense);
    auto unsupported=source(body,p::SourceUse::audit);
    refused([&]{(void)p::admit(unsupported.owner,"pattern.bin",volume,birth);},"unsupported native selector");
    const auto physical_pieces=1U+(body.size()-1U)/p::maximum_piece;
    need(unsupported.owner->counters().calls<=physical_pieces+2U,"unsupported source was fully audited");
  }
  auto changed=seed.source;changed[0]^=std::byte{1};
  auto damaged=source(changed,p::SourceUse::audit);
  refused([&]{(void)p::admit(damaged.owner,"pattern.bin",volume,birth);},"damaged source selector");
  {
    auto f=std::make_unique<Frozen>(seed.source);f->oversized=true;
    refused([&]{(void)p::BoundedSource(std::move(f),p::SourceUse::audit);},"source extent cap");
  }
  {
    auto f=std::make_unique<Frozen>(seed.source);f->zero_revision=true;
    refused([&]{(void)p::BoundedSource(std::move(f),p::SourceUse::audit);},"source revision");
  }
  auto bound=source(seed.source,p::SourceUse::audit);
  std::array<std::byte,1> scratch{};
  refused([&]{bound.owner->read_exact(seed.source.size()+1,scratch);},"physical EOF");
  need(bound.owner->counters().fenced&&bound.inspect->reads==0,"physical bound pre-read");
  auto short_source=source(seed.source,p::SourceUse::audit);
  short_source.inspect->read_fault=true;
  refused([&]{short_source.owner->read_exact(0,scratch);},"physical short failure");
  need(short_source.owner->counters().fenced&&short_source.inspect->reads==1,"physical short fence");
  refused([&]{short_source.owner->read_exact(0,scratch);},"physical short retry");
  need(short_source.inspect->reads==1,"physical retry read");
  auto no_write=source(seed.source,p::SourceUse::audit);
  refused([&]{no_write.owner->write_exact(0,scratch);},"projection writer");
  need(no_write.owner->counters().fenced,"writer refusal sticky");
  for(unsigned fault=0;fault<3;++fault) {
    auto src=source(seed.source,p::SourceUse::reader);
    auto reader=p::Reader::open(src.owner,row);const auto id=p::identity(row);
    if(fault==0)src.inspect->bad_mark=true;
    else if(fault==1)++src.inspect->revision;
    else src.inspect->read_fault=true;
    refused([&]{(void)reader->read(id,0,1);},"changed source read");
    need(reader->fenced()&&src.owner->counters().fenced&&!reader->retire(),"source fault sticky");
    const auto calls=src.owner->counters().calls;
    refused([&]{(void)reader->read(id,0,1);},"fenced source retry");
    need(src.owner->counters().calls==calls,"fenced source extra data");
  }
}
}
int main() {
  try {
    const auto seed=make_seed();
    const auto a=positive(seed,"pattern.bin",seed.pattern_file,true);
    (void)positive(seed,"sparse.bin",seed.sparse_file,false);
    (void)positive(seed,fixture_paths[2],{},false);
    (void)positive(seed,fixture_paths[3],seed.group_file,false);
    negative(seed,a);
    if(checks!=511||refusals!=208||segments!=22||compared!=729160)
      throw std::runtime_error("projection fixture accounting");
    std::printf("CFAPI_PROJECTION_CORE_P1_OK sources=4 independent_readers=8 checks=%zu refusals=%zu segments=%zu compared=%zu native_container_bytes=%zu stored_payload=%llu logical_objects=%llu mirrored_before=%llu authored_nonhole=%llu compacted_before_lower=%llu compacted_after_upper=%llu shared_members=8 shared_bases=1 native=NO provider=NO windows=NO\n",
        checks,refusals,segments,compared,seed.source.size(),
        static_cast<unsigned long long>(a.storage.stored_payload_bytes),static_cast<unsigned long long>(a.storage.logical_bytes),
        static_cast<unsigned long long>(seed.before_group.stored_payload_bytes),
        static_cast<unsigned long long>(authored_nonhole_bytes),
        static_cast<unsigned long long>(seed.before_compacted_lower),
        static_cast<unsigned long long>(seed.after_compacted_upper));
    return 0;
  }catch(const std::exception& e){std::fprintf(stderr,"CFAPI_PROJECTION_CORE_P1_HOLD %s\n",e.what());return 2;}
  catch(...){std::fputs("CFAPI_PROJECTION_CORE_P1_HOLD unexpected\n",stderr);return 3;}
}
