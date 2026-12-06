#include "flitzfs/indexed_coherence.hpp"
#include "flitzfs/native_maintenance.hpp"
#include "flitzfs/native_session.hpp"
#include "flitzfs/native_volume_file.hpp"
#include "dense_file_fixture.hpp"
#include "dense_release_census_fixture.hpp"
#include "dense_volume_backing.hpp"
#include "native_corpus_fixture.hpp"
#include "native_name_index.hpp"
#include "folded_checkpoint.hpp"
#include "native_volume_file_reclaimer.hpp"
#include "paged_physical_inspection.hpp"
#include "record_digest.hpp"
#include "store_codec.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using namespace flitzfs;
using namespace native_fixture;
using Mode=NativeVolumeReclaimMode;
using Reclaim=NativeVolumeReclaimProgress;
using Action=NativeVolumeReclaimAction;
constexpr auto capacity=96ULL*1024*1024;
constexpr PagedStoreLimits limits{32ULL*1024*1024};
constexpr StoreCompressionOptions codec{StoreCompressionMode::automatic,3,true,true};
constexpr unsigned history_writes=32;
constexpr unsigned later_writes=32;
constexpr std::size_t change_bytes=3119;
constexpr std::uint64_t change_offset=kNativeExtentBytes-19;
constexpr unsigned maximum_reclaim_steps=4096;

void require(bool condition,const char* diagnostic) {
  if(!condition)throw std::runtime_error(diagnostic);
}
StoreIdentity id(unsigned value) {
  auto key=identity();
  key[0]=static_cast<std::byte>(value);
  return key;
}
void print_digest(std::span<const std::byte> bytes) {
  constexpr std::string_view hex="0123456789abcdef";
  for(const auto byte:detail::record_digest(bytes)) {
    const auto value=std::to_integer<unsigned>(byte);
    std::cout<<hex[value>>4]<<hex[value&15];
  }
}
struct Io {
  std::uint64_t read,read_calls,written,barriers;
  explicit Io(const DenseTailRam& file):read(file.bytes.read_bytes),read_calls(file.bytes.read_calls),
      written(file.bytes.write_bytes),barriers(file.bytes.flushes){}
  void report(const DenseTailRam& file) const {
    std::cout<<" read_bytes="<<file.bytes.read_bytes-read<<" written_bytes="<<file.bytes.write_bytes-written
        <<" fences="<<file.bytes.flushes-barriers;
  }
};
constexpr std::array action_names{"none","prepare_image","retire_workspace","publish_image",
    "retire_inactive_image","retire_catalog","pack_tail"};
static_assert(action_names.size()==static_cast<std::size_t>(Action::pack_tail)+1);
struct ReclaimIo {
  unsigned steps=0;
  std::uint64_t read_bytes=0,read_calls=0,written_bytes=0,fences=0;
};
constexpr std::uint64_t private_workspace_allowance=16ULL*1024*1024;
struct WorkspaceIo {
  unsigned leases=0,retired=0;
  std::uint64_t maximum_capacity=0,maximum_extent=0,read_bytes=0,read_calls=0,written_bytes=0,fences=0;
};
// One profiler process runs one arm on one control thread. The factory has no context argument.
WorkspaceIo workspace_io;
class ProfileSealScratch final:public detail::NativeSealScratch {
 public:
  ProfileSealScratch(std::uint64_t bytes,StoreIoContract storage) {
    auto ram=std::make_shared<Ram>(Ram::FlushMode::undo_journal);
    ram->capacity=bytes;
    ram->failure_unit=storage.write_failure_unit_bytes;
    store_=std::move(ram);
    ++workspace_io.leases;
    workspace_io.maximum_capacity=(std::max)(workspace_io.maximum_capacity,bytes);
  }
  ~ProfileSealScratch() override {
    const auto& ram=static_cast<const Ram&>(*store_);
    // This model grows its extent monotonically within a lease.
    workspace_io.maximum_extent=(std::max)(workspace_io.maximum_extent,ram.extent());
    workspace_io.read_bytes+=ram.read_bytes;
    workspace_io.read_calls+=ram.read_calls;
    workspace_io.written_bytes+=ram.write_bytes;
    workspace_io.fences+=ram.flushes;
  }
  const std::shared_ptr<StoreByteIo>& store() const noexcept override{return store_;}
  bool retire_step() override {
    if(store_.use_count()!=1)return false;
    ++workspace_io.retired;
    return true;
  }
 private:
  std::shared_ptr<StoreByteIo> store_;
};
std::unique_ptr<detail::NativeSealScratch> offer_profile_scratch(std::uint64_t bytes,StoreIoContract storage) noexcept {
  if(bytes>private_workspace_allowance)return {};
  try{return std::make_unique<ProfileSealScratch>(bytes,storage);}
  catch(const std::bad_alloc&){return {};}
}
struct Settlement {
  unsigned copy_steps=0,published=0,retiring=0,pinned=0,accounting_deferred=0;
  std::uint64_t maximum_extent=0,maximum_owned=0,phase_end=0,epoch=0;
  std::optional<std::uint64_t> phase_owned;
  bool sealed=false;
  std::array<ReclaimIo,action_names.size()> backing_work{};
};
Settlement settle(NativeFileSession& session,Mode mode,unsigned& identity,const DenseTailRam& file,
    detail::NativeSealScratchOffer scratch={}) {
  Settlement result;
  const auto observe=[&] {
    result.phase_end=file.extent();
    result.maximum_extent=(std::max)(result.maximum_extent,result.phase_end);
    try {
      const auto dense=session.dense_file_space();
      require(dense && dense->allocated_file_bytes==dense->file_end && dense->file_end==result.phase_end,
          "lost modeled dense allocation evidence");
      result.maximum_owned=(std::max)(result.maximum_owned,dense->owned_payload_bytes);
      result.phase_owned=dense->owned_payload_bytes;
    } catch (const NativeFsError& error) {
      // Private relocation can temporarily leave the ownership total unsettled.
      if(error.code()!=NativeFsErrorCode::invalid_operation ||
          std::string_view(error.what())!="dense allocation accounting requires settled ownership")throw;
      ++result.accounting_deferred;
      result.phase_owned.reset();
    }
    const auto selected=session.volume_info().selection;
    result.epoch=selected.epoch;
    result.sealed=selected.sealed_range.has_value();
  };
  observe();
  for(unsigned step=0;step<maximum_reclaim_steps;++step) {
    const bool shorten=mode!=Mode::logical_only && session.persistent_reclamation_pending(Mode::shorten_packed_tail);
    if(!shorten && !session.persistent_reclamation_pending(mode,scratch.bytes))return result;
    const Io before(file);
    const auto [progress,action]=session.advance_persistent_reclamation_step([&] {
      require(identity<240,"excess identities in bounded settlement");
      return id(identity++);
    },shorten?Mode::shorten_packed_tail:mode,scratch);
    require(progress!=Reclaim::failed,"native dense settlement failed");
    auto& work=result.backing_work[static_cast<std::size_t>(action)];
    ++work.steps;
    work.read_bytes+=file.bytes.read_bytes-before.read;
    work.read_calls+=file.bytes.read_calls-before.read_calls;
    work.written_bytes+=file.bytes.write_bytes-before.written;
    work.fences+=file.bytes.flushes-before.barriers;
    observe();
    if(progress==Reclaim::idle)return result;
    if(progress==Reclaim::pinned) {
      require(file.bytes.write_bytes==before.written && file.bytes.flushes==before.barriers,
          "pinned retirement performed storage work");
      ++result.pinned;
      return result;
    }
    result.copy_steps+=progress==Reclaim::copying;
    result.published+=progress==Reclaim::published;
    result.retiring+=progress==Reclaim::retiring;
  }
  throw std::runtime_error("dense settlement exhausted its bound");
}
void print_settlement(const Settlement& result,std::string_view phase,const Io& before,const DenseTailRam& file) {
  std::cout<<phase<<" copy_steps="<<result.copy_steps<<" published="<<result.published<<" retiring="<<result.retiring
      <<" pinned="<<result.pinned<<" maximum_file_bytes="<<result.maximum_extent
      <<" maximum_observed_owned="<<result.maximum_owned<<" accounting_deferred="<<result.accounting_deferred
      <<" file_bytes="<<result.phase_end<<" owned=";
  if(result.phase_owned)std::cout<<*result.phase_owned;
  else std::cout<<"unsettled";
  std::cout<<" epoch="<<result.epoch<<" sealed="<<result.sealed;
  before.report(file);
  std::cout<<'\n';
  ReclaimIo total;
  for(std::size_t index=0;index<action_names.size();++index) {
    const auto& work=result.backing_work[index];
    if(!work.steps)continue;
    total.read_bytes+=work.read_bytes;
    total.read_calls+=work.read_calls;
    total.written_bytes+=work.written_bytes;
    total.fences+=work.fences;
    std::cout<<"settlement_action phase="<<phase<<" action="<<action_names[index]<<" steps="<<work.steps
        <<" read_bytes="<<work.read_bytes<<" read_calls="<<work.read_calls
        <<" written_bytes="<<work.written_bytes<<" fences="<<work.fences<<'\n';
  }
  require(total.read_bytes==file.bytes.read_bytes-before.read && total.read_calls==file.bytes.read_calls-before.read_calls &&
      total.written_bytes==file.bytes.write_bytes-before.written &&
      total.fences==file.bytes.flushes-before.barriers,"reclamation action I/O differed from the provider totals");
}

void print_selected_footprint(std::string_view phase,const std::shared_ptr<DenseTailRam>& file,
    const NativeVolumeHeadView& view) {
  const auto selected=view.info().selection;
  const auto& sealed=selected.sealed_range;
  std::uint64_t objects=0,data=0,names=0,inodes=0,pages=0,headers=0,replicas=0;
  const auto layout=detail::PagedPhysicalInspection::visit(view.filesystem(),[&](const auto& record) {
    constexpr auto domain_mask=~(detail::kNativeIndexedInodeLimit-1);
    const auto domain=record.object_id&domain_mask;
    if(!record.object_id)pages+=record.stored_bytes;
    else if(domain==detail::kNativeIndexedDataObject)data+=record.stored_bytes;
    else if(domain==detail::kNativeNameIndexObject)names+=record.stored_bytes;
    else inodes+=record.stored_bytes;
    objects+=record.object_id!=0;
    headers+=record.header_bytes;
    if(sealed && record.primary<sealed->indexed_end) {
      require(record.peer && record.peer<sealed->indexed_end,"selected folded record crosses its paired boundary");
    }else if(record.peer)replicas+=record.header_bytes+record.stored_bytes;
  });
  const auto storage=view.filesystem().storage_info();
  require(layout.end==storage.physical_end && objects==storage.objects &&
      2*(data+names+inodes)==storage.stored_payload_bytes,"footprint differs from the checked paged inventory");
  auto selected_bytes=layout.end,controls=layout.root_region_bytes;
  std::uint64_t stripes=0;
  if(sealed) {
    require(layout.root_region_bytes==detail::kFoldedMirrorRoots && layout.end>=sealed->indexed_end,
        "unexpected folded image root geometry");
    const auto folded=detail::folded_mirror_extent(sealed->indexed_end);
    require(sealed->base_bytes>=folded,"sealed image ends before its folded stream");
    stripes=sealed->base_bytes-folded;
    controls+=sealed->tail_prefix_bytes();
    selected_bytes=sealed->base_bytes+sealed->tail_prefix_bytes()+layout.end-sealed->indexed_end;
  }
  const auto dense=detail::DenseVolumeBacking::open(file,false,true);
  const auto packed=dense->file_space();
  require(packed.file_end==file->extent() && packed.allocated_file_bytes==packed.file_end,
      "footprint requires settled dense RAM backing");
  const auto selected_offset=kNativeVolumeFileImageOffset+
      (selected.epoch%2?0:selected.storage.maximum_physical_bytes);
  const auto selected_rounded=(selected_bytes+kStoreCommitUnit-1)/kStoreCommitUnit*kStoreCommitUnit;
  const auto mapped=dense->mapped_bytes(selected_offset,selected_rounded);
  const auto head=dense->mapped_bytes(0,kVolumeHeadBytes);
  const auto advice=dense->mapped_bytes(kVolumeHeadBytes,kOptimizationAreaBytes);
  const auto accounted=controls+data+names+inodes+pages+headers+replicas+stripes;
  require(accounted<=selected_bytes && accounted<=mapped && mapped+head+advice<=packed.owned_payload_bytes,
      "selected footprint exceeds summarized bounds");
  require(packed.owned_payload_bytes+packed.interior_reusable_bytes+packed.retired_tail_bytes<=packed.file_end,
      "packed footprint exceeds backing extent");
  dense->verify_read_allocation();
  std::cout<<phase<<" file_bytes="<<packed.file_end<<" selected_bytes="<<selected_bytes<<" selected_mapped="<<mapped
      <<" image_controls="<<controls<<" data_objects="<<data<<" name_index_objects="<<names
      <<" inode_and_root_objects="<<inodes<<" paged_index="<<pages<<" record_headers="<<headers
      <<" mirrored_copies="<<replicas<<" stripe_overhead="<<stripes<<" selected_history_alignment="<<mapped-accounted
      <<" volume_head="<<head<<" advice="<<advice<<" other_mapped="<<packed.owned_payload_bytes-mapped-head-advice
      <<" allocator_controls="<<packed.file_end-packed.owned_payload_bytes-packed.interior_reusable_bytes-packed.retired_tail_bytes
      <<" reusable="<<packed.interior_reusable_bytes<<" retired_tail="<<packed.retired_tail_bytes<<'\n';
}
struct EditedFile {
  std::size_t index;
  Bytes payload;
};
Bytes expected_payload(const NamedCorpusFixture& corpus,std::size_t index,std::span<const EditedFile> edits) {
  const auto found=std::ranges::find(edits,index,&EditedFile::index);
  return found==edits.end()?corpus.read(corpus.files()[index]):found->payload;
}
void check_exact(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& snapshot,
    std::span<const EditedFile> edits,std::string_view retired_prefix={}) {
  snapshot.verify_all();
  std::map<std::string,std::map<std::string,bool>> expected;
  expected.try_emplace("");
  const auto put=[&](const std::string& path,bool directory) {
    const auto slash=path.rfind('/');
    const auto parent=slash==path.npos?std::string{}:path.substr(0,slash);
    expected[parent].emplace(path,directory);
    if(directory)expected.try_emplace(path);
  };
  for(const auto& directory:corpus.directories())put(directory,true);
  for(const auto& file:corpus.files())
    if(retired_prefix.empty() || !file.path.starts_with(retired_prefix))put(file.path,false);
  for(const auto& [directory,children]:expected) {
    const auto entries=snapshot.list(directory);
    require(entries.size()==children.size(),"changed directory cardinality");
    auto remaining=children;
    for(const auto& entry:entries) {
      const auto child=remaining.find(entry.path);
      require(child!=remaining.end() && child->second==entry.directory,"changed listed path or kind");
      remaining.erase(child);
    }
  }
  for(std::size_t item=0;item<corpus.files().size();++item) {
    const auto& file=corpus.files()[item];
    if(!retired_prefix.empty() && file.path.starts_with(retired_prefix))continue;
    const auto payload=expected_payload(corpus,item,edits);
    const auto actual=snapshot.read(file.path,0,static_cast<std::uint32_t>(payload.size()));
    require(actual==payload && snapshot.stat(file.path).logical_bytes==payload.size(),"changed selected bytes");
  }
}
void check_ranges(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& snapshot,
    std::span<const EditedFile> edits,std::string_view retired_prefix={}) {
  for(std::size_t item=0;item<corpus.files().size();++item) {
    const auto& file=corpus.files()[item];
    if(!retired_prefix.empty() && file.path.starts_with(retired_prefix))continue;
    const auto payload=expected_payload(corpus,item,edits);
    const auto length=(std::min)(std::size_t{128},payload.size());
    const auto start=(payload.size()-length)/2;
    require(std::ranges::equal(snapshot.read(file.path,start,static_cast<std::uint32_t>(length)),
        std::span(payload).subspan(start,length)),"changed fixed range");
  }
}
void measure_handle_ranges(const NamedCorpusFixture& corpus,NativeFileSession& session,
    std::span<const EditedFile> edits,std::string_view retired_prefix,const DenseTailRam& backing,unsigned cycle) {
  struct Traffic {std::uint64_t bytes=0,calls=0;};
  Traffic open,first,warm;
  unsigned files=0;
  const auto measure=[&](Traffic& traffic,const auto& operation) {
    const Io before(backing);
    auto result=operation();
    require(backing.bytes.write_bytes==before.written && backing.bytes.flushes==before.barriers,
        "read-only handle operation changed the backing");
    traffic.bytes+=backing.bytes.read_bytes-before.read;
    traffic.calls+=backing.bytes.read_calls-before.read_calls;
    return result;
  };
  for(std::size_t item=0;item<corpus.files().size();++item) {
    const auto& file=corpus.files()[item];
    if(!retired_prefix.empty() && file.path.starts_with(retired_prefix))continue;
    const auto payload=expected_payload(corpus,item,edits);
    const auto length=(std::min)(std::size_t{128},payload.size());
    const auto start=(std::min)(payload.size()-length,static_cast<std::size_t>(change_offset));
    const auto expected=std::span(payload).subspan(start,length);
    const auto handle=measure(open,[&]{return session.open(file.path);});
    const auto fetch=[&]{return session.read(handle,start,static_cast<std::uint32_t>(length));};
    require(std::ranges::equal(measure(first,fetch),expected),"changed first handle range");
    require(std::ranges::equal(measure(warm,fetch),expected),"changed warm handle range");
    const Io before_close(backing);
    session.cleanup(handle,false);
    session.close(handle);
    require(backing.bytes.write_bytes==before_close.written && backing.bytes.flushes==before_close.barriers,
        "read-only handle cleanup changed the backing");
    ++files;
  }
  std::cout<<"lifetime_handle_ranges cycle="<<cycle<<" files="<<files
      <<" open_bytes="<<open.bytes<<" open_calls="<<open.calls
      <<" first_bytes="<<first.bytes<<" first_calls="<<first.calls
      <<" warm_bytes="<<warm.bytes<<" warm_calls="<<warm.calls<<'\n';
}
void retire_sources(NativeFileSession& session,const NamedCorpusFixture& corpus,std::string_view prefix,
    const DenseTailRam& backing) {
  const Io before(backing);
  unsigned removed=0;
  for(const auto& file:corpus.files()) {
    if(!file.path.starts_with(prefix))continue;
    const auto handle=session.open(file.path,{false,false,true},NativeOpenKind::file);
    session.set_delete(handle,true);
    session.cleanup(handle,true);
    session.close(handle);
    ++removed;
  }
  const auto groups=session.snapshot().shared_base_info();
  std::cout<<"retired_sources files="<<removed<<" shared_members="<<groups.members
      <<" shared_bases="<<groups.bases;
  before.report(backing);
  std::cout<<'\n';
}
void write_history(NativeFileSession& session,std::string_view path,Bytes& bytes,bool restore,unsigned count) {
  const auto handle=session.open(path,{true,true,false});
  const Bytes original(bytes.begin()+change_offset,bytes.begin()+change_offset+change_bytes);
  for(unsigned trial=0;trial<count;++trial) {
    const auto changed=restore && trial+1==count?original:data(change_bytes,9907+trial+(restore?0:3000));
    require(session.write(handle,change_offset,changed).bytes==changed.size(),"changed write length");
    std::ranges::copy(changed,bytes.begin()+change_offset);
  }
  session.cleanup(handle,false);
  session.close(handle);
}
NativeMaintenanceProgress discover_groups(NativeFileSession& session,bool* settled=nullptr,bool floor_screen=false,
    bool pack_floor_screen=false,bool automatic_pack_floor=false) {
  NativeMaintenancePolicy policy;
  policy.work_share_ppm=50000;
  policy.skip_groups_at_compacted_floor=floor_screen;
  policy.skip_independent_packs_at_compacted_floor=pack_floor_screen;
  policy.automatic_pack_floor=automatic_pack_floor;
  NativeGroupMaintenance groups(session,policy);
  NativeMaintenanceObservation resources{};
  resources.physical_total=16ULL<<30;
  resources.physical_available=12ULL<<30;
  resources.commit_limit=32ULL<<30;
  resources.commit_available=24ULL<<30;
  resources.cpu_total_ticks=1000;
  resources.cpu_window_ms=1000;
  resources.valid=true;
  for(unsigned turn=0;turn<4000 && groups.pending();++turn) {
    ++resources.sequence;
    resources.captured_ms+=10000;
    require(groups.advance(resources,resources.captured_ms).phase!=NativeMaintenancePhase::failed,"group maintenance failed");
  }
  if(settled)*settled=!groups.pending();
  else require(!groups.pending(),"group maintenance did not settle");
  return groups.progress();
}

// Ingest the exact named tree. The copy-only reference explicitly flushes
// each file, while the historical edit profiles retain their original schedule.
void ingest_named(NativeFileSession& session,const NamedCorpusFixture& corpus,bool flush_each) {
  for(const auto& directory:corpus.directories())session.create_entry(directory,true);
  for(const auto& file:corpus.files()) {
    const auto bytes=corpus.read(file);
    session.create_entry(file.path);
    const auto handle=session.open(file.path,{true,true,false});
    require(session.write(handle,0,bytes).bytes==bytes.size(),"initial durable source write differs");
    if(flush_each)session.flush(handle);
    session.cleanup(handle,false);
    session.close(handle);
  }
}

bool offer_cadence_advice(NativeFileSession& session,const DenseTailRam& backing,unsigned window);

// Compare the same copy-only workload as the native NTFS named reference.
// Do not manufacture foreground credit or force a cold layout: report what
// the existing reclamation policy actually selects at this checkpoint.
void profile_named_copy_reference(const NamedCorpusFixture& corpus,unsigned unit,std::string_view arm,
    std::string_view advice_timing) {
  require(store_zstd_available(),"named copy reference requires pinned CPU codecs");
  require(corpus.files().size()<=32 && corpus.logical_bytes()<=8ULL*1024*1024,
      "named copy reference exceeds the admitted fixture");
  const bool grouping=arm=="grouped" || arm=="grouped-cold";
  const bool cold=arm=="independent-cold" || arm=="grouped-cold";
  require(grouping || cold || arm=="independent","unknown named copy reference arm");
  const bool early=advice_timing=="deferred-early",late=advice_timing=="deferred-late";
  require(early || late || advice_timing=="eager","unknown named copy advice timing");
  const auto advice=early || late?NativeDenseAdvicePolicy::deferred_funded:NativeDenseAdvicePolicy::eager;
  auto backing=std::make_shared<DenseTailRam>();
  backing->bytes.failure_unit=unit;
  backing->bytes.capacity=capacity;
  unsigned identity=14;
  std::cout<<"named_copy_reference arm="<<arm<<" failure_unit="<<unit<<" files="<<corpus.files().size()
      <<" directories="<<corpus.directories().size()<<" logical_bytes="<<corpus.logical_bytes()<<'\n';
  if(early || late)std::cout<<"named_copy_advice timing="<<advice_timing<<'\n';
  bool sealed=false;
  const Io before_create(*backing);
  {
    auto session=NativeVolumeFile::create_dense(backing,capacity,id(10),id(11),limits,codec,
        NativeDispositionPolicy::aggregate,{},advice);
    const Io before_copy(*backing);
    const auto empty=backing->extent();
    std::cout<<"named_copy_creation file_bytes="<<empty;
    before_create.report(*backing);
    std::cout<<'\n';
    ingest_named(session,corpus,true);
    const auto acknowledged=session.workload_info().committed_input_bytes;
    require(acknowledged==corpus.logical_bytes(),"copy reference acknowledged unexpected bytes");
    std::cout<<"named_copy_input empty_bytes="<<empty<<" file_bytes="<<backing->extent()
        <<" acknowledged="<<acknowledged;
    before_copy.report(*backing);
    std::cout<<'\n';
    if(early)(void)offer_cadence_advice(session,*backing,1);
    const Io before_groups(*backing);
    const auto groups=grouping?discover_groups(session):NativeMaintenanceProgress{};
    std::cout<<"named_copy_groups selected="<<groups.published_groups
        <<" minimum_compacted_bytes_saved="<<groups.minimum_compacted_bytes_saved
        <<" file_bytes="<<backing->extent();
    before_groups.report(*backing);
    std::cout<<'\n';
    const auto mode=cold?Mode::include_cold:Mode::release_backing;
    const Io before_settle(*backing);
    const auto result=settle(session,mode,identity,*backing);
    require(result.phase_owned && !result.pinned && !session.persistent_reclamation_pending(mode),
        "named copy reference did not settle");
    require(session.workload_info().committed_input_bytes==acknowledged,
        "named copy reference gained unacknowledged input");
    sealed=result.sealed;
    print_settlement(result,"named_copy_settlement",before_settle,*backing);
    if(late) {
      (void)offer_cadence_advice(session,*backing,2);
      const Io after_offer(*backing);
      const auto after=settle(session,mode,identity,*backing);
      require(after.phase_owned && !after.pinned && !session.persistent_reclamation_pending(mode),
          "named copy post-advice reference did not settle");
      require(session.workload_info().committed_input_bytes==acknowledged,
          "named copy advice gained unacknowledged input");
      sealed=after.sealed;
      print_settlement(after,"named_copy_post_advice",after_offer,*backing);
    }
    if(early || late) {
      const auto info=session.optimization_info();
      std::cout<<"named_copy_advice_final ready="<<(info.phase==NativeOptimizationPhase::ready)
          <<" deferred="<<info.deferred_materialization<<" owned_area_bytes="<<info.owned_area_bytes<<'\n';
    }
  }
  std::cout<<"named_copy_total file_bytes="<<backing->extent();
  before_create.report(*backing);
  std::cout<<'\n';
  const auto file=DenseTailRam::replay(*backing);
  const auto final=NativeVolumeFile::inspect(file,id(10));
  require(final.info().selection.sealed_range.has_value()==sealed,"copy reference selection changed on reopen");
  check_exact(corpus,final.filesystem(),{});
  const auto groups=final.filesystem().shared_base_info();
  std::cout<<"named_copy_reopen shared_members="<<groups.members<<" shared_bases="<<groups.bases
      <<" read_bytes="<<file->bytes.read_bytes<<'\n';
  print_selected_footprint("named_copy_footprint",file,final);
  require(!file->bytes.writes && !file->bytes.flushes,"copy reference independent inspection wrote");
  std::cout<<"PASS named_copy_exact=1 independent_reopen_writes=0\n";
}

enum class SealWorkspace {file,required_memory,trial_memory};
void settle_cold(NativeFileSession& session,unsigned& identity,const std::shared_ptr<DenseTailRam>& backing,
    std::string_view label,SealWorkspace workspace=SealWorkspace::file,
    const std::function<void()>& release_reader={}) {
  const auto scratch=workspace==SealWorkspace::file?detail::NativeSealScratchOffer{}:
      detail::NativeSealScratchOffer{private_workspace_allowance,offer_profile_scratch};
  const Io before_price(*backing);
  const auto before_admissions=backing->admission_calls();
  const auto estimate=session.estimate_dense_seal_footprint(scratch.bytes);
  if(scratch.bytes)
    require(!session.estimate_dense_seal_footprint(kStoreCommitUnit-1),"sub-unit private space admitted a quote");
  std::cout<<"dense_seal_footprint available="<<estimate.has_value();
  if(estimate)
    std::cout<<" current_file="<<estimate->current_file_bytes
        <<" current_fully_packed="<<estimate->current_fully_packed_bytes
        <<" additional_advice="<<estimate->additional_advice_bytes
        <<" sealed_fully_packed_bound="<<estimate->sealed_fully_packed_bound.value_or(0)
        <<" sealed_with_advice_fully_packed_bound="<<estimate->sealed_with_advice_fully_packed_bound.value_or(0)
        <<" staging_file_bound="<<estimate->staging_file_bound.value_or(0)
        <<" staging_with_advice_file_bound="<<estimate->staging_with_advice_file_bound.value_or(0);
  if(estimate && estimate->private_workspace_bytes)
    std::cout<<" private_workspace_bytes="<<estimate->private_workspace_bytes;
  if(estimate && estimate->funding) {
    const auto& funding=*estimate->funding;
    std::cout<<" planned_write_bytes="<<funding.planned_write_bytes<<" required_input_bytes="<<funding.required_input_bytes
        <<" funded="<<funding.funded();
    if(funding.available_input_bytes)std::cout<<" available_input_bytes="<<*funding.available_input_bytes;
  }
  before_price.report(*backing);
  std::cout<<'\n';
  require(before_price.read==backing->bytes.read_bytes && before_price.written==backing->bytes.write_bytes &&
      before_price.barriers==backing->bytes.flushes && before_admissions==backing->admission_calls(),
      "seal footprint issued provider I/O or admission");
  if(workspace==SealWorkspace::trial_memory &&
      (!estimate || !estimate->staging_file_bound || !estimate->funding || !estimate->funding->funded())) {
    std::cout<<"scheduled_seal offered=0 memory_leases=0 published=0\n";
    if(release_reader)release_reader();
    return;
  }
  const auto prior_settlement=scratch.bytes?session.optimization_info().settled_input_bytes:std::nullopt;
  Settlement held;
  if(release_reader) {
    const Io before_held(*backing);
    held=settle(session,Mode::include_cold,identity,*backing,scratch);
    print_settlement(held,"lifetime_seal_held",before_held,*backing);
    release_reader();
  }
  const Io before_quiescent(*backing);
  const auto quiescent=settle(session,Mode::include_cold,identity,*backing,scratch);
  print_settlement(quiescent,label,before_quiescent,*backing);
  require(quiescent.phase_owned && !quiescent.pinned &&
      !session.persistent_reclamation_pending(Mode::include_cold,scratch.bytes),"quiescent cold phase did not settle");
  if(workspace==SealWorkspace::required_memory)
    require(quiescent.sealed && quiescent.published==1 && workspace_io.leases && workspace_io.written_bytes,
        "memory workspace seal did not complete exactly once");
  if(workspace==SealWorkspace::trial_memory)
    std::cout<<"scheduled_seal offered=1 memory_leases="<<workspace_io.leases
        <<" published="<<held.published+quiescent.published<<" sealed="<<quiescent.sealed<<'\n';
  if(scratch.bytes && workspace_io.leases) {
    const auto settled=session.optimization_info().settled_input_bytes;
    require(workspace_io.leases==1 && workspace_io.retired==1 && estimate &&
        estimate->private_workspace_bytes==workspace_io.maximum_capacity &&
        estimate->funding && estimate->funding->funded() && prior_settlement && settled &&
        *settled>=*prior_settlement && *settled-*prior_settlement==estimate->funding->required_input_bytes,
        "private workspace lease or settled input differed from the quote");
    std::cout<<"seal_workspace allowance="<<scratch.bytes<<" lease_capacity="<<workspace_io.maximum_capacity
        <<" logical_peak="<<workspace_io.maximum_extent<<" read_bytes="<<workspace_io.read_bytes
        <<" read_calls="<<workspace_io.read_calls<<" written_bytes="<<workspace_io.written_bytes
        <<" flush_calls="<<workspace_io.fences<<" charged_input_bytes="<<*settled-*prior_settlement<<'\n';
  }
  if(quiescent.sealed && estimate && (!scratch.bytes || workspace_io.leases)) {
    const auto peak=(std::max)(held.maximum_extent,quiescent.maximum_extent);
    require(estimate->staging_file_bound && peak<=*estimate->staging_file_bound,
        "sealed staging crossed the dense footprint bound");
    const auto settled=session.dense_file_space();
    if(settled && !settled->interior_reusable_bytes && !settled->retired_tail_bytes)
      require(estimate->sealed_fully_packed_bound && settled->file_end<=*estimate->sealed_fully_packed_bound,
          "settled seal crossed the dense footprint bound");
  }
}

struct ReopenTrace {
  std::array<unsigned,8> writes{};
  unsigned cycles=0;
  std::optional<unsigned> memory_seal_cycle;
  std::optional<std::array<unsigned,8>> edit_pair_starts;
  std::vector<std::string_view> spread_files;
  bool sequenced=false,learning=false,report_locality=false,handle_ranges=false,floor_screen=false,pack_floor_screen=false;
  bool automatic_pack_floor=false,hold_seal=false,record_lifetimes=false;
};

ReopenTrace reopen_trace(std::string_view edits) {
  ReopenTrace trace;
  trace.sequenced=edits.find(',')!=std::string_view::npos;
  do {
    require(trace.cycles<trace.writes.size(),"at most eight edit counts per reopen sequence");
    const auto separator=edits.find(',');
    const auto count=edits.substr(0,separator);
    auto& writes=trace.writes[trace.cycles++];
    const auto [end,error]=std::from_chars(count.data(),count.data()+count.size(),writes);
    require(error==std::errc{} && end==count.data()+count.size() && writes<=later_writes,
        "resumed write count must be between 0 and 32");
    if(separator==std::string_view::npos)break;
    edits.remove_prefix(separator+1);
  } while(true);
  if(!trace.sequenced)trace.writes.fill(trace.writes.front());
  return trace;
}

void pair_edit_cycles(ReopenTrace& trace,bool alternate) {
  const auto active=std::ranges::count_if(trace.writes,[](unsigned writes){return writes!=0;});
  require(active>=2 && active%2==0,"paired edits require an even number of active reopens");
  const auto writes=*std::ranges::find_if(trace.writes,[](unsigned count){return count!=0;});
  require(writes%2==0 && std::ranges::all_of(trace.writes,[=](unsigned count){return !count || count==writes;}),
      "paired edits require the same even write count on every active reopen");
  auto& starts=trace.edit_pair_starts.emplace();
  const auto active_half=static_cast<unsigned>(active/2);
  unsigned active_cycle=0;
  for(unsigned cycle=0;cycle<trace.cycles;++cycle) {
    if(!trace.writes[cycle])continue;
    const auto second=alternate?active_cycle%2!=0:active_cycle>=active_half;
    starts[cycle]=second?2:0;
    ++active_cycle;
  }
}

void trace_scrub(NativeFileSession& session,const DenseTailRam& backing,unsigned cycle,bool reopen) {
  using State=PagedPayloadScrubState;
  constexpr std::uint64_t time=133800000000000000ULL;
  const auto saved=session.optimization_snapshot().state.payload_scrub;
  const bool matching=saved && saved->position.image==session.volume_info().selection.image_identity;
  const Io before(backing);
  unsigned records=0;
  std::uint64_t verified=0,first=0;
  bool checkpoint=false;
  constexpr unsigned maximum_objects=256;
  for(unsigned step=0;step<(reopen?1:maximum_objects);++step) {
    const auto progress=session.scrub_indexed_payload(time+cycle*10'000'000ULL);
    require(progress.state==State::idle || progress.state==State::checked || progress.state==State::complete,
        "lifetime scrub found unexpected protection damage");
    if(!first)first=progress.first_examined_object_id;
    verified+=progress.verified_record_bytes;
    records+=progress.examined_objects;
    if(!reopen)checkpoint=session.checkpoint_indexed_payload_scrub();
    if(checkpoint || progress.state!=State::checked)break;
  }
  std::cout<<"lifetime_scrub cycle="<<cycle<<" reopen="<<reopen<<" matching_cursor="<<matching
      <<" saved_after="<<(matching?saved->position.after:0)<<" first_object="<<first
      <<" resumed_cursor="<<(matching && first>saved->position.after)<<" records="<<records
      <<" verified_bytes="<<verified<<" checkpoint="<<checkpoint;
  before.report(backing);
  std::cout<<'\n';
}

void replay_lifetime(const NamedCorpusFixture& corpus,
    std::string_view retired_prefix,bool recurring_file_seal,const ReopenTrace& trace,
    std::span<EditedFile> expected,unsigned& identity,const std::shared_ptr<DenseTailRam>& backing) {
  if(trace.cycles>1)
    std::cout<<"lifetime_baseline file_bytes="<<backing->extent()<<" written_bytes="<<backing->bytes.write_bytes
        <<" fences="<<backing->bytes.flushes<<'\n';
  unsigned completed_writes=0;
  DenseReleaseCensus census;
  const auto paired=trace.edit_pair_starts.has_value();
  std::array<unsigned,4> member_writes{};
  const auto member_seed_range=static_cast<unsigned>(trace.writes.size())*later_writes;
  for(unsigned cycle=0;cycle<trace.cycles;++cycle) {
    const auto writes=trace.writes[cycle];
    const auto pair_start=paired?(*trace.edit_pair_starts)[cycle]:0;
    const Io before_resume(*backing);
    {
      auto session=NativeVolumeFile::resume(backing,id(10),codec);
      if(trace.cycles>1)std::cout<<"lifetime_cycle index="<<cycle+1<<'\n';
      std::cout<<"resumed_start file_bytes="<<backing->extent()
          <<" sealed="<<session.volume_info().selection.sealed_range.has_value();
      before_resume.report(*backing);std::cout<<'\n';
      if(trace.learning)trace_scrub(session,*backing,cycle+1,true);
      if(trace.handle_ranges)measure_handle_ranges(corpus,session,expected,retired_prefix,*backing,cycle+1);
      else if(trace.cycles>1) {
        const auto snapshot=session.snapshot();
        const Io before(*backing);
        check_ranges(corpus,snapshot,expected,retired_prefix);
        std::cout<<"lifetime_ranges cycle="<<cycle+1;
        before.report(*backing);
        std::cout<<'\n';
      }
      const std::vector<EditedFile> previous(expected.begin(),expected.end());
      {
        const auto retained=session.snapshot();
        if(trace.record_lifetimes)census.observe(ReleaseObservation::pin_open,cycle+1,completed_writes,
            completed_writes*change_bytes,-1,*backing,&retained);
        const auto before_input=trace.report_locality?session.workload_info().committed_input_bytes:0;
        const Io before(*backing);
        if(writes) {
          std::vector<std::optional<NativeFileHandle>> handles(expected.size());
          const auto edit_base=trace.sequenced?completed_writes:cycle*later_writes;
          for(unsigned trial=0;trial<writes;++trial) {
            const auto index=paired?pair_start+trial%2:(completed_writes+trial)%expected.size();
            auto& handle=handles[index];
            auto& file=expected[index];
            if(!handle)handle=session.open(corpus.files()[file.index].path,{true,true,false});
            // Pair ordering varies the reuse interval while each file receives the same ordered edits.
            const auto edit=paired?static_cast<unsigned>(index)*member_seed_range+member_writes[index]++:
                edit_base+trial;
            const auto changed=data(change_bytes,153701+edit);
            require(session.write(*handle,change_offset,changed).bytes==changed.size(),"resumed write length");
            std::ranges::copy(changed,file.payload.begin()+change_offset);
            if(trace.record_lifetimes)census.observe(ReleaseObservation::edit,cycle+1,completed_writes+trial+1,
                (completed_writes+trial+1)*change_bytes,static_cast<int>(index),*backing);
          }
          for(const auto& handle:handles)if(handle) {
            session.cleanup(*handle,false);
            session.close(*handle);
          }
        }
        completed_writes+=writes;
        std::cout<<"resumed_writes count="<<writes<<" file_bytes="<<backing->extent();
        before.report(*backing);std::cout<<'\n';
        if(trace.report_locality) {
          const auto after_input=session.workload_info().committed_input_bytes;
          const auto space=session.indexed_volume_space();
          const auto touched=(std::min)(std::size_t{writes},paired?std::size_t{2}:expected.size());
          require(after_input>=before_input && after_input-before_input==writes*change_bytes,
              "committed input differed from the edit schedule");
          std::cout<<"edit_locality cycle="<<cycle+1<<" files="<<touched<<" extents="<<2*touched
              <<" committed_input="<<after_input-before_input<<" obsolete_bytes="<<space.obsolete_bytes
              <<" image_free_bytes="<<space.free_bytes;
          if(paired)std::cout<<" edited_member_mask="<<(writes?3U<<pair_start:0);
          std::cout<<'\n';
        }
        check_exact(corpus,retained,previous,retired_prefix);
      }
      if(trace.record_lifetimes)census.observe(ReleaseObservation::pin_release,cycle+1,completed_writes,
          completed_writes*change_bytes,-1,*backing);
      const Io before_settlement(*backing);
      const auto resumed=settle(session,Mode::release_backing,identity,*backing);
      print_settlement(resumed,"resumed_settlement",before_settlement,*backing);
      require(resumed.phase_owned && !resumed.pinned &&
          !session.persistent_reclamation_pending(Mode::release_backing),"resumed writes did not settle");
      if(trace.record_lifetimes)census.observe(ReleaseObservation::settled,cycle+1,completed_writes,
          completed_writes*change_bytes,-1,*backing);
      if(trace.learning) {
        const Io before(*backing);
        bool settled=false;
        const auto learned=discover_groups(session,&settled);
        std::cout<<"lifetime_learning cycle="<<cycle+1<<" sampled="<<learned.sampled_extents
            <<" reused="<<learned.reused_features<<" groups="<<learned.published_groups
            <<" restored="<<learned.checkpoints_restored<<" checkpoints="<<learned.checkpoints_published
            <<" catalog_bytes="<<learned.coherence_catalog_bytes<<" settled="<<settled
            <<" discards="<<learned.coherence_discards<<" append_shortfall="<<learned.append_shortfall_bytes
            <<" deferral="<<static_cast<unsigned>(learned.deferral);
        before.report(*backing);
        std::cout<<'\n';
        const Io before_retire(*backing);
        const auto learned_settlement=settle(session,Mode::release_backing,identity,*backing);
        print_settlement(learned_settlement,"lifetime_group_settlement",before_retire,*backing);
        require(learned_settlement.phase_owned && !learned_settlement.pinned,"lifetime grouping did not settle");
      }
      if(trace.cycles>1 && recurring_file_seal)
        settle_cold(session,identity,backing,"lifetime_quiet_settlement");
      if(trace.memory_seal_cycle==cycle+1) {
        if(trace.hold_seal) {
          const Io before_open(*backing);
          auto reader=std::optional{session.snapshot()};
          std::cout<<"lifetime_seal_held_open cycle="<<cycle+1;
          before_open.report(*backing);
          std::cout<<'\n';
          settle_cold(session,identity,backing,"lifetime_quiet_settlement",SealWorkspace::trial_memory,[&] {
            const Io before_read(*backing);
            check_exact(corpus,*reader,expected,retired_prefix);
            std::cout<<"lifetime_seal_held_read cycle="<<cycle+1;
            before_read.report(*backing);
            std::cout<<'\n';
            reader.reset();
          });
        } else settle_cold(session,identity,backing,"lifetime_quiet_settlement",SealWorkspace::trial_memory);
      }
      if(trace.learning)trace_scrub(session,*backing,cycle+1,false);
    }
    if(trace.cycles>1) {
      auto reopened=DenseTailRam::replay(*backing);
      const auto checked=NativeVolumeFile::inspect(reopened,id(10));
      check_exact(corpus,checked.filesystem(),expected,retired_prefix);
      require(!reopened->bytes.calls,"independent cycle inspection wrote");
      std::cout<<"lifetime_selected cycle="<<cycle+1<<" file_bytes="<<reopened->extent()
          <<" sealed="<<checked.info().selection.sealed_range.has_value()
          <<" read_bytes="<<reopened->bytes.read_bytes<<" owner_read_bytes="<<backing->bytes.read_bytes-before_resume.read
          <<" owner_written_bytes="<<backing->bytes.write_bytes-before_resume.written
          <<" owner_fences="<<backing->bytes.flushes-before_resume.barriers<<'\n';
    }
  }
}

std::string_view advice_mode_name(NativeDenseAdvicePolicy mode) {
  switch(mode) {
    case NativeDenseAdvicePolicy::eager:return "eager";
    case NativeDenseAdvicePolicy::deferred_funded:return "deferred";
    case NativeDenseAdvicePolicy::deferred_input_or_scrub:return "scrub";
  }
  throw std::invalid_argument("unknown dense advice profile policy");
}

bool offer_cadence_advice(NativeFileSession& session,const DenseTailRam& backing,unsigned window) {
  const Io before_offer(backing);
  const bool funded=session.deferred_advice_pending();
  const bool materialized=session.advance_deferred_advice();
  const auto info=session.optimization_info();
  require(!funded || materialized,"funded cadence advice did not materialize");
  require(funded || (backing.bytes.read_bytes==before_offer.read && backing.bytes.write_bytes==before_offer.written &&
      backing.bytes.flushes==before_offer.barriers),"unfunded cadence offer performed backing I/O");
  std::cout<<"advice_offer window="<<window<<" funded="<<funded<<" materialized="<<materialized
      <<" ready="<<(info.phase==NativeOptimizationPhase::ready)<<" deferred="<<info.deferred_materialization
      <<" settled_input="<<info.settled_input_bytes.value_or(0);
  before_offer.report(backing);std::cout<<'\n';
  return info.phase==NativeOptimizationPhase::ready;
}

// Attribute complete provider turns by recorded controller events, not
// by estimated catalog bytes. Mixed and unclassified traffic stay explicit.
struct GroupTurnIo {
  std::uint64_t turns=0,read_bytes=0,read_calls=0,written_bytes=0,fences=0;
  std::uint64_t sampled=0,reused=0,lookups=0,cached_misses=0,matches=0,restored=0,checkpoints=0,groups=0;
  void add(const Io& before,const DenseTailRam& backing,const NativeMaintenanceProgress& prior,
      const NativeMaintenanceProgress& after) {
    ++turns;read_bytes+=backing.bytes.read_bytes-before.read;read_calls+=backing.bytes.read_calls-before.read_calls;
    written_bytes+=backing.bytes.write_bytes-before.written;fences+=backing.bytes.flushes-before.barriers;
    sampled+=after.sampled_extents-prior.sampled_extents;reused+=after.reused_features-prior.reused_features;
    lookups+=after.coherence_lookups-prior.coherence_lookups;
    cached_misses+=after.coherence_cached_misses-prior.coherence_cached_misses;
    matches+=after.coherence_matches-prior.coherence_matches;
    restored+=after.checkpoints_restored-prior.checkpoints_restored;
    checkpoints+=after.checkpoints_published-prior.checkpoints_published;
    groups+=after.published_groups-prior.published_groups;
  }
};
enum class CatalogTrace {none,turns,receipts,census};
constexpr std::array group_turn_names{"restore","publish","lookup","cached_miss","sample","group","catalog_reclaim",
    "census_build","duty","mixed","other"};
std::size_t group_turn_kind(const NativeMaintenanceProgress& prior,const NativeMaintenanceProgress& after) {
  const bool lookup=after.coherence_lookups!=prior.coherence_lookups;
  const bool census=after.coherence_census_steps!=prior.coherence_census_steps;
  const std::array events{
      after.checkpoints_restored!=prior.checkpoints_restored,
      after.checkpoints_published!=prior.checkpoints_published,
      lookup,
      !lookup && !census && after.coherence_cached_misses!=prior.coherence_cached_misses,
      after.sampled_extents!=prior.sampled_extents,
      after.attempted_groups!=prior.attempted_groups || after.published_groups!=prior.published_groups ||
          after.declined_groups!=prior.declined_groups,
      after.coherence_compactions!=prior.coherence_compactions || after.coherence_discards!=prior.coherence_discards,
      census};
  const auto count=std::ranges::count(events,true);
  if(!count)return after.deferral==NativeMaintenanceDeferral::duty?group_turn_names.size()-3:group_turn_names.size()-1;
  if(count>1)return group_turn_names.size()-2;
  return static_cast<std::size_t>(std::ranges::find(events,true)-events.begin());
}

// Exact, diagnostic-only direct-mapped caches. Every receipt is still
// checked by the actual provider; the shadow never supplies a result.
struct CatalogReceiptKey {
  StoreIdentity image{},backing{};
  std::uint64_t binding=0,catalog_generation=0,live_generation=0,fingerprint=0;
  std::uint32_t band=0;
  std::optional<std::uint64_t> after;
  bool operator==(const CatalogReceiptKey&) const=default;
};
struct CatalogReceiptResult {
  std::optional<std::uint64_t> cursor;
  std::optional<OptimizationGroupFeature> representative;
  bool operator==(const CatalogReceiptResult&) const=default;
};
template<std::size_t Capacity> struct CatalogReceiptShadow {
  struct Entry {CatalogReceiptKey key;CatalogReceiptResult result;};
  std::array<std::optional<Entry>,Capacity> entries{};
  std::uint64_t hits=0,read_bytes=0,mismatches=0;
  bool hit=false;
  void observe(const CatalogReceiptKey& key,const CatalogReceiptResult& result) noexcept {
    const auto hash=key.fingerprint^(key.fingerprint>>32)^
        (key.after.value_or(0)*0x9e3779b97f4a7c15ULL)^(std::uint64_t(key.band)*0xbf58476d1ce4e5b9ULL)^
        (key.after?0x94d049bb133111ebULL:0);
    auto& slot=entries[hash%Capacity];
    hit=slot && slot->key==key;
    if(hit) {
      ++hits;
      if(slot->result!=result)++mismatches;
    }
    slot=Entry{key,result};
  }
  void account(std::uint64_t bytes) noexcept {
    if(hit)read_bytes+=bytes;
    hit=false;
  }
  void report(unsigned window) const {
    std::cout<<"catalog_shadow window="<<window<<" capacity="<<Capacity<<" hits="<<hits
        <<" lookup_turn_read_bytes="<<read_bytes<<" mismatches="<<mismatches<<'\n';
  }
};
struct CatalogReceiptOutcomes {
  std::uint64_t representatives=0,empty=0,alternate_collisions=0,nominations=0;
  unsigned turn_receipts=0;
  void record(const NativeCatalogQueryReceipt& receipt) noexcept {
    ++turn_receipts;
    if(receipt.representative)++representatives;
    else if(receipt.alternate_cursor)++alternate_collisions;
    else ++empty; // Primary absence and a filtered primary collision are indistinguishable here.
    if(receipt.nominated)++nominations;
  }
  static void observe(void* context,const NativeCatalogQueryReceipt& receipt) noexcept {
    static_cast<CatalogReceiptOutcomes*>(context)->record(receipt);
  }
  void account(std::uint64_t lookups) {
    require(turn_receipts==lookups && lookups<=1,"catalog receipt count disagrees with actual successful query");
    turn_receipts=0;
  }
  void report(unsigned window,std::uint64_t lookups,std::uint64_t matches) const {
    require(representatives+empty+alternate_collisions==lookups && nominations==matches,
        "catalog checked receipt outcomes did not reconcile");
    std::cout<<"catalog_receipts window="<<window<<" representatives="<<representatives<<" empty="<<empty
        <<" alternate_collisions="<<alternate_collisions<<" nominations="<<nominations<<'\n';
  }
};
struct CatalogReceiptTrace {
  CatalogReceiptShadow<64> small;
  CatalogReceiptShadow<256> medium;
  CatalogReceiptShadow<512> large;
  CatalogReceiptOutcomes outcomes;
  static void observe(void* context,const NativeCatalogQueryReceipt& receipt) noexcept {
    auto& self=*static_cast<CatalogReceiptTrace*>(context);
    self.outcomes.record(receipt);
    const CatalogReceiptKey key{receipt.image,receipt.backing,receipt.binding,receipt.catalog_generation,
        receipt.live_generation,receipt.fingerprint,receipt.band,receipt.alternate_after};
    const CatalogReceiptResult result{receipt.alternate_cursor,
        receipt.representative?std::optional{*receipt.representative}:std::nullopt};
    self.small.observe(key,result);self.medium.observe(key,result);self.large.observe(key,result);
  }
  void account(const Io& before,const DenseTailRam& backing,std::uint64_t lookups) {
    outcomes.account(lookups);
    const auto bytes=backing.bytes.read_bytes-before.read;
    small.account(bytes);medium.account(bytes);large.account(bytes);
  }
  void report(unsigned window,std::uint64_t lookups,std::uint64_t matches) const {
    require(!small.mismatches && !medium.mismatches && !large.mismatches,"catalog shadow receipt mismatch");
    outcomes.report(window,lookups,matches);
    small.report(window);medium.report(window);large.report(window);
  }
};

void advance_cadence_groups(NativeGroupMaintenance& groups,NativeMaintenanceObservation& observed,
    const DenseTailRam& backing,unsigned window,CatalogTrace trace=CatalogTrace::none,std::uint32_t minimum_empty_per_step=0) {
  constexpr unsigned maximum_group_turns=4000;
  const auto previous=groups.progress();
  const Io before_groups(backing);
  unsigned turns=0;
  std::array<GroupTurnIo,group_turn_names.size()> traffic{};
  // Fresh cache per quiet window and exact live/catalog binding in every key.
  auto receipts=trace==CatalogTrace::receipts?std::make_unique<CatalogReceiptTrace>():nullptr;
  CatalogReceiptOutcomes census_outcomes;
  const NativeCatalogQueryObserver observer=receipts?
      NativeCatalogQueryObserver{receipts.get(),CatalogReceiptTrace::observe}:
      trace==CatalogTrace::census?NativeCatalogQueryObserver{&census_outcomes,CatalogReceiptOutcomes::observe}:
      NativeCatalogQueryObserver{};
  std::uint64_t peak_census_bytes=previous.coherence_census_bytes;
  while(groups.pending() && turns<maximum_group_turns) {
    ++turns;++observed.sequence;observed.captured_ms+=10000;
    if(trace!=CatalogTrace::none) {
      const auto prior=groups.progress();const Io before(backing);
      observed.catalog_query_observer=observer.observe?&observer:nullptr;
      const auto after=groups.advance(observed,observed.captured_ms);
      observed.catalog_query_observer=nullptr;
      if(receipts)receipts->account(before,backing,after.coherence_lookups-prior.coherence_lookups);
      if(trace==CatalogTrace::census) {
        census_outcomes.account(after.coherence_lookups-prior.coherence_lookups);
        peak_census_bytes=(std::max)(peak_census_bytes,after.coherence_census_bytes);
        require(after.coherence_census_steps-prior.coherence_census_steps<=1 &&
            (after.coherence_census_steps==prior.coherence_census_steps ||
             (after.coherence_lookups==prior.coherence_lookups && after.coherence_census_misses==prior.coherence_census_misses)),
            "census and actual query exceeded one opportunity");
        if(after.coherence_census_steps!=prior.coherence_census_steps && minimum_empty_per_step) {
          const auto ids=after.coherence_census_bytes/sizeof(std::uint64_t);
          const auto required=std::uint64_t(minimum_empty_per_step)*((ids+kCoherenceCensusStepIds-1)/kCoherenceCensusStepIds);
          require(ids && after.coherence_census_demand==required,"census construction lacked binding-scoped actual demand");
        }
      }
      require(after.phase!=NativeMaintenancePhase::failed,"cadence group failed");
      traffic[group_turn_kind(prior,after)].add(before,backing,prior,after);
    }else require(groups.advance(observed,observed.captured_ms).phase!=NativeMaintenancePhase::failed,"cadence group failed");
  }
  const auto progress=groups.progress();
  require(!groups.pending(),"cadence group work exceeded its bound");
  std::cout<<"advice_groups window="<<window<<" turns="<<turns
      <<" samples="<<progress.sampled_extents-previous.sampled_extents<<" reused="<<progress.reused_features-previous.reused_features
      <<" groups="<<progress.published_groups-previous.published_groups<<" restored="<<progress.checkpoints_restored-previous.checkpoints_restored
      <<" checkpoints="<<progress.checkpoints_published-previous.checkpoints_published;
  before_groups.report(backing);std::cout<<'\n';
  if(receipts)receipts->report(window,progress.coherence_lookups-previous.coherence_lookups,
      progress.coherence_matches-previous.coherence_matches);
  if(trace==CatalogTrace::census) {
    census_outcomes.report(window,progress.coherence_lookups-previous.coherence_lookups,
        progress.coherence_matches-previous.coherence_matches);
    std::cout<<"catalog_census window="<<window<<" steps="<<progress.coherence_census_steps-previous.coherence_census_steps
        <<" ready="<<progress.coherence_censuses_ready-previous.coherence_censuses_ready
        <<" misses="<<progress.coherence_census_misses-previous.coherence_census_misses
        <<" peak_bytes="<<peak_census_bytes<<" retained_bytes="<<progress.coherence_census_bytes<<'\n';
  }
  if(trace!=CatalogTrace::none) {
    GroupTurnIo total;
    for(std::size_t i=0;i<traffic.size();++i) {
      const auto& m=traffic[i];
      total.turns+=m.turns;total.read_bytes+=m.read_bytes;total.read_calls+=m.read_calls;
      total.written_bytes+=m.written_bytes;total.fences+=m.fences;total.sampled+=m.sampled;total.reused+=m.reused;
      total.lookups+=m.lookups;total.cached_misses+=m.cached_misses;total.matches+=m.matches;
      total.restored+=m.restored;total.checkpoints+=m.checkpoints;total.groups+=m.groups;
      if(!m.turns)continue;
      if(std::string_view(group_turn_names[i])=="duty")require(!m.read_bytes && !m.read_calls && !m.written_bytes &&
          !m.fences && !m.sampled && !m.reused && !m.lookups && !m.cached_misses && !m.matches && !m.restored &&
          !m.checkpoints && !m.groups,"duty-only turn performed measured backing or group work");
      std::cout<<"catalog_turns window="<<window<<" category="<<group_turn_names[i]<<" turns="<<m.turns
          <<" read_bytes="<<m.read_bytes<<" read_calls="<<m.read_calls<<" written_bytes="<<m.written_bytes<<" fences="<<m.fences
          <<" sampled="<<m.sampled<<" reused="<<m.reused<<" lookups="<<m.lookups<<" cached_misses="<<m.cached_misses
          <<" matches="<<m.matches<<" restored="<<m.restored<<" checkpoints="<<m.checkpoints<<" groups="<<m.groups<<'\n';
    }
    require(total.turns==turns && total.read_bytes==backing.bytes.read_bytes-before_groups.read &&
        total.read_calls==backing.bytes.read_calls-before_groups.read_calls &&
        total.written_bytes==backing.bytes.write_bytes-before_groups.written && total.fences==backing.bytes.flushes-before_groups.barriers &&
        total.sampled==progress.sampled_extents-previous.sampled_extents && total.reused==progress.reused_features-previous.reused_features &&
        total.lookups==progress.coherence_lookups-previous.coherence_lookups &&
        total.cached_misses==progress.coherence_cached_misses-previous.coherence_cached_misses &&
        total.matches==progress.coherence_matches-previous.coherence_matches &&
        total.restored==progress.checkpoints_restored-previous.checkpoints_restored &&
        total.checkpoints==progress.checkpoints_published-previous.checkpoints_published &&
        total.groups==progress.published_groups-previous.published_groups,"catalog turn attribution did not reconcile");
  }
}

void advance_cadence_scrub(NativeFileSession& session,const DenseTailRam& backing,unsigned window,
    unsigned maximum_scrub_turns,std::string_view label="advice_scrub") {
  // Give both arms the same maximum number of scrub opportunities. A
  // checkpoint does not end the window; only idle or completed scrub does.
  const Io before_scrub(backing);
  const auto saved=session.optimization_snapshot().state.payload_scrub;
  const bool matching=saved && saved->position.image==session.volume_info().selection.image_identity;
  std::uint64_t first=0,verified=0;
  unsigned steps=0,checkpoints=0,records=0;
  constexpr std::uint64_t stamp=133800000000000000ULL;
  using Scrub=PagedPayloadScrubState;
  while(steps<maximum_scrub_turns) {
    ++steps;
    const auto result=session.scrub_indexed_payload(stamp+window*10'000'000ULL);
    require(result.state==Scrub::idle || result.state==Scrub::checked || result.state==Scrub::complete,
        "cadence scrub reported unexpected damage");
    if(!first)first=result.first_examined_object_id;
    verified+=result.verified_record_bytes;records+=result.examined_objects;
    const bool reserved=session.optimization_info().deferred_scrub_funding;
    const bool checkpoint=session.checkpoint_indexed_payload_scrub();
    checkpoints+=checkpoint;
    if(checkpoint && reserved) {
      const auto info=session.optimization_info();
      std::cout<<"advice_scrub_materialized window="<<window<<" phase="<<label<<" verified_bytes="<<verified
          <<" sequence="<<info.sequence<<" settled_input="<<info.settled_input_bytes.value_or(0)
          <<" binding_attempts="<<info.binding_attempts<<'\n';
    }
    if(result.state!=Scrub::checked)break;
  }
  std::cout<<label<<" window="<<window<<" turns="<<steps<<" records="<<records<<" verified_bytes="<<verified
      <<" matching_cursor="<<matching<<" saved_after="<<(matching?saved->position.after:0)
      <<" first_object="<<first<<" checkpoints="<<checkpoints;
  before_scrub.report(backing);std::cout<<'\n';
}

struct AdviceVerification { std::uint64_t advice_bytes,checked_reads,map_reads; };
AdviceVerification verify_cadence_window(const NamedCorpusFixture& corpus,const DenseTailRam& backing,
    std::span<const EditedFile> expected) {
  auto copy=DenseTailRam::replay(backing);
  {
    const auto independently=NativeVolumeFile::inspect(copy,id(10));
    check_exact(corpus,independently.filesystem(),expected);
  }
  require(!copy->bytes.calls,"cadence independent reader wrote");
  const auto checked_reads=copy->bytes.read_bytes;
  auto mapped=detail::DenseVolumeBacking::open(copy,false);
  const auto advice_bytes=mapped->mapped_bytes(kVolumeHeadBytes,kOptimizationAreaBytes);
  require(!copy->bytes.calls,"cadence mapping observation wrote");
  return {advice_bytes,checked_reads,copy->bytes.read_bytes-checked_reads};
}

// Matched complete named-corpus arrival. Each quiet window has half the
// advisory bootstrap charge, and only the owner lifetime changes. All
// resulting namespace and file bytes are checked through a fresh reader.
void run_advice_cadence(const NamedCorpusFixture& corpus,unsigned unit,NativeDenseAdvicePolicy advice,unsigned cadence) {
  constexpr std::uint64_t window_bytes=kOptimizationAreaBytes;
  auto backing=std::make_shared<DenseTailRam>();
  backing->bytes.failure_unit=unit;backing->bytes.capacity=capacity;
  std::vector<Bytes> contents;
  std::vector<EditedFile> expected;
  for(std::size_t i=0;i<corpus.files().size();++i) {
    contents.push_back(corpus.read(corpus.files()[i]));
    expected.push_back({i,{}});
  }
  require(corpus.logical_bytes() && corpus.logical_bytes()<=8ULL*1024*1024,
      "advice cadence needs a bounded nonempty corpus");
  std::optional<NativeFileSession> session;
  std::optional<NativeGroupMaintenance> groups;
  NativeMaintenancePolicy policy;policy.work_share_ppm=50000;
  NativeMaintenanceObservation observed{.physical_total=16ULL<<30,.physical_available=12ULL<<30,
      .commit_limit=32ULL<<30,.commit_available=24ULL<<30,.cpu_total_ticks=1000,.cpu_window_ms=1000,.valid=true};
  unsigned identity=14,windows=0,owners=0,first_ready=0;
  std::size_t item=0;
  std::uint64_t acknowledged=0;
  std::cout<<"advice_cadence unit="<<unit<<" mode="<<advice_mode_name(advice)
      <<" cadence="<<cadence<<" files="<<contents.size()<<" input_bytes="<<corpus.logical_bytes()<<'\n';
  while(acknowledged<corpus.logical_bytes()) {
    ++windows;
    const Io before_window(*backing);
    const bool new_owner=!session;
    if(new_owner) {
      ++owners;
      const Io before(*backing);
      if(owners==1) {
        session.emplace(NativeVolumeFile::create_dense(backing,capacity,id(10),id(11),limits,codec,
            NativeDispositionPolicy::aggregate,{},advice));
        for(const auto& directory:corpus.directories())session->create_entry(directory,true);
        for(const auto& file:corpus.files())session->create_entry(file.path);
      }else session.emplace(NativeVolumeFile::resume(backing,id(10),codec,NativeDispositionPolicy::aggregate,{},advice));
      groups.emplace(*session,policy);
      const auto info=session->optimization_info();
      std::cout<<"advice_owner window="<<windows<<" owner="<<owners<<" deferred="<<info.deferred_materialization
          <<" loss_baseline="<<info.loss_input_baseline.value_or(0)<<" settled_input="<<info.settled_input_bytes.value_or(0);
      before.report(*backing);std::cout<<'\n';
    }
    const Io before_write(*backing);
    const auto input=acknowledged;
    auto remaining=window_bytes;
    while(remaining && item<contents.size()) {
      auto& partial=expected[item].payload;
      const auto& full=contents[item];
      if(partial.size()==full.size()){++item;continue;}
      const auto count=static_cast<std::size_t>((std::min)(remaining,std::uint64_t(full.size()-partial.size())));
      const auto bytes=std::span(full).subspan(partial.size(),count);
      const auto handle=session->open(corpus.files()[item].path,{true,true,false});
      require(session->write(handle,partial.size(),bytes).bytes==bytes.size(),"cadence write was not acknowledged");
      session->cleanup(handle,false);session->close(handle);
      partial.insert(partial.end(),bytes.begin(),bytes.end());acknowledged+=count;remaining-=count;
    }
    session->flush();
    require(acknowledged-input<=window_bytes && session->workload_info().committed_input_bytes==acknowledged,
        "cadence changed committed input");
    std::cout<<"advice_foreground window="<<windows<<" input="<<acknowledged-input;
    before_write.report(*backing);std::cout<<'\n';
    const auto storage=settle(*session,Mode::release_backing,identity,*backing);
    require(storage.phase_owned && !storage.pinned,"cadence storage did not settle");
    if(offer_cadence_advice(*session,*backing,windows) && !first_ready)first_ready=windows;
    advance_cadence_groups(*groups,observed,*backing,windows);
    advance_cadence_scrub(*session,*backing,windows,8);
    if(!first_ready && session->optimization_info().phase==NativeOptimizationPhase::ready)first_ready=windows;
    const auto final_storage=settle(*session,Mode::release_backing,identity,*backing);
    require(final_storage.phase_owned && !final_storage.pinned,"cadence group settlement was not complete");
    const auto [advice_bytes,checked_reads,map_reads]=verify_cadence_window(corpus,*backing,expected);
    std::cout<<"advice_window window="<<windows<<" owner="<<owners<<" input="<<acknowledged
        <<" file_bytes="<<backing->extent()<<" advice_bytes="<<advice_bytes<<" verified_reads="<<checked_reads
        <<" map_reads="<<map_reads<<" read_calls="<<backing->bytes.read_calls-before_window.read_calls;
    before_window.report(*backing);std::cout<<'\n';
    if(cadence && windows%cadence==0) {groups.reset();session.reset();}
  }
  groups.reset();session.reset();
  require(acknowledged==corpus.logical_bytes(),"cadence did not reproduce the complete corpus");
  for(std::size_t i=0;i<contents.size();++i)require(expected[i].payload==contents[i],"cadence final bytes differ");
  std::cout<<"advice_final windows="<<windows<<" owners="<<owners<<" first_ready="<<first_ready
      <<" file_bytes="<<backing->extent()<<" read_bytes="<<backing->bytes.read_bytes
      <<" read_calls="<<backing->bytes.read_calls<<" written_bytes="<<backing->bytes.write_bytes
      <<" fences="<<backing->bytes.flushes<<" image_digest=";
  print_digest(backing->bytes.stable);std::cout<<"\nPASS advice_cadence_exact=1\n";
}


// Bulk import plus actual small changes in full-file saves builds credit
// without an advisory offer. The next four equal quiet windows separate
// continuity, retirement before idle, and funding in a fresh owner.
void run_advice_credit(const NamedCorpusFixture& corpus,unsigned unit,NativeDenseAdvicePolicy advice,unsigned cadence,
    CatalogTrace trace=CatalogTrace::none,std::uint32_t minimum_empty_per_step=0) {
  constexpr auto window_bytes=kOptimizationAreaBytes;
  constexpr unsigned quiet_windows=4,bulk_passes=3,scrub_turns=96;
  constexpr std::uint64_t credit_capacity=320ULL*1024*1024;
  constexpr PagedStoreLimits credit_limits{128ULL*1024*1024};
  auto backing=std::make_shared<DenseTailRam>();
  backing->bytes.failure_unit=unit;backing->bytes.capacity=credit_capacity;
  std::vector<EditedFile> expected;
  std::vector<std::size_t> noise;
  for(std::size_t i=0;i<corpus.files().size();++i) {
    const auto& file=corpus.files()[i];
    expected.push_back({i,corpus.read(file)});
    if(file.path.starts_with("mixed-noise/")) {
      require(file.bytes==2*window_bytes,"unexpected high-credit noise member geometry");
      noise.push_back(i);
    }
  }
  require(noise.size()==24 && corpus.logical_bytes()<=8ULL*1024*1024,
      "high-credit replay requires the fixed mixed corpus");
  const Io before_bulk(*backing);
  std::optional<NativeFileSession> session(NativeVolumeFile::create_dense(backing,credit_capacity,id(10),id(11),credit_limits,codec,
      NativeDispositionPolicy::aggregate,{},advice));
  std::optional<NativeGroupMaintenance> groups;
  NativeMaintenancePolicy policy;policy.work_share_ppm=50000;
  if(trace==CatalogTrace::census) {
    policy.catalog_census_maximum_ids=kCoherenceMaxCensusIds;
    policy.catalog_census_minimum_empty_per_step=minimum_empty_per_step;
  }
  if(minimum_empty_per_step)
    std::cout<<"catalog_census_policy minimum_empty_per_step="<<minimum_empty_per_step<<'\n';
  NativeMaintenanceObservation observed{.physical_total=16ULL<<30,.physical_available=12ULL<<30,
      .commit_limit=32ULL<<30,.commit_available=24ULL<<30,.cpu_total_ticks=1000,.cpu_window_ms=1000,.valid=true};
  unsigned identity=14,owners=1,first_ready=0;
  std::uint64_t acknowledged=0;
  const auto write=[&](std::size_t i,std::span<const std::byte> payload) {
    const auto handle=session->open(corpus.files()[i].path,{true,true,false});
    require(session->write(handle,0,payload).bytes==payload.size(),"high-credit write was not acknowledged");
    session->cleanup(handle,false);session->close(handle);
    acknowledged+=payload.size();
  };
  std::cout<<"credit_cadence unit="<<unit<<" mode="<<advice_mode_name(advice)
      <<" cadence="<<cadence<<" files="<<expected.size()<<" input_bytes="<<corpus.logical_bytes()
      <<" quiet_windows="<<quiet_windows<<" bulk_passes="<<bulk_passes
      <<" physical_limit="<<credit_capacity<<" image_limit="<<credit_limits.maximum_physical_bytes<<'\n';
  for(const auto& directory:corpus.directories())session->create_entry(directory,true);
  for(std::size_t i=0;i<expected.size();++i) {
    session->create_entry(corpus.files()[i].path);
    if(!expected[i].payload.empty())write(i,expected[i].payload);
  }
  // Each full-file save changes one byte, while all other bytes match the
  // immediately previous save. Credit comes only from acknowledged real writes.
  for(unsigned pass=0;pass<bulk_passes;++pass)for(const auto i:noise) {
    expected[i].payload[pass*31]^=std::byte{1};
    write(i,expected[i].payload);
  }
  session->flush();
  const auto bulk_input=corpus.logical_bytes()+bulk_passes*noise.size()*2*window_bytes;
  require(acknowledged==bulk_input && session->workload_info().committed_input_bytes==acknowledged,
      "high-credit bulk input was not exact");
  const auto bulk=verify_cadence_window(corpus,*backing,expected);
  require(bulk.advice_bytes==(advice==NativeDenseAdvicePolicy::eager?window_bytes:0),
      "busy import unexpectedly materialized advice");
  std::cout<<"credit_bulk input="<<acknowledged<<" file_bytes="<<backing->extent()
      <<" advice_bytes="<<bulk.advice_bytes<<" pending="<<session->deferred_advice_pending()
      <<" verified_reads="<<bulk.checked_reads<<" map_reads="<<bulk.map_reads
      <<" read_calls="<<backing->bytes.read_calls-before_bulk.read_calls;
  before_bulk.report(*backing);std::cout<<'\n';
  if(cadence)session.reset();
  for(unsigned window=1;window<=quiet_windows;++window) {
    const Io before_window(*backing);
    const bool reopened=!session;
    if(reopened) {
      ++owners;
      session.emplace(NativeVolumeFile::resume(backing,id(10),codec,NativeDispositionPolicy::aggregate,{},advice));
    }
    if(!groups)groups.emplace(*session,policy);
    const auto info=session->optimization_info();
    std::cout<<"credit_owner window="<<window<<" owner="<<owners<<" reopened="<<reopened
        <<" deferred="<<info.deferred_materialization<<" loss_baseline="<<info.loss_input_baseline.value_or(0)
        <<" settled_input="<<info.settled_input_bytes.value_or(0)<<'\n';
    // Probe the prior cursor before any mutation can change its image.
    advance_cadence_scrub(*session,*backing,window,1,"credit_scrub_probe");
    if(!first_ready && session->optimization_info().phase==NativeOptimizationPhase::ready)first_ready=window;
    const auto i=noise[window-1];
    expected[i].payload[window*127]^=std::byte{1};
    const Io before_write(*backing);
    write(i,std::span(expected[i].payload).first(window_bytes));session->flush();
    require(acknowledged==bulk_input+window*window_bytes &&
        session->workload_info().committed_input_bytes==acknowledged,"quiet credit input was not exact");
    std::cout<<"advice_foreground window="<<window<<" input="<<window_bytes;
    before_write.report(*backing);std::cout<<'\n';
    const auto storage=settle(*session,Mode::release_backing,identity,*backing);
    require(storage.phase_owned && !storage.pinned,"high-credit storage did not settle");
    if(offer_cadence_advice(*session,*backing,window) && !first_ready)first_ready=window;
    advance_cadence_groups(*groups,observed,*backing,window,trace,minimum_empty_per_step);
    // Preserve the selected image of the scrub cursor into the next owner.
    const auto group_storage=settle(*session,Mode::release_backing,identity,*backing);
    require(group_storage.phase_owned && !group_storage.pinned,"high-credit group storage did not settle");
    advance_cadence_scrub(*session,*backing,window,scrub_turns);
    if(!first_ready && session->optimization_info().phase==NativeOptimizationPhase::ready)first_ready=window;
    const auto checked=verify_cadence_window(corpus,*backing,expected);
    std::cout<<"credit_window window="<<window<<" owner="<<owners<<" input="<<acknowledged
        <<" file_bytes="<<backing->extent()<<" advice_bytes="<<checked.advice_bytes
        <<" verified_reads="<<checked.checked_reads<<" map_reads="<<checked.map_reads
        <<" read_calls="<<backing->bytes.read_calls-before_window.read_calls;
    before_window.report(*backing);std::cout<<'\n';
    if(cadence && window%cadence==0) {groups.reset();session.reset();}
  }
  groups.reset();session.reset();
  std::cout<<"credit_final windows="<<quiet_windows<<" owners="<<owners<<" first_ready="<<first_ready
      <<" input="<<acknowledged<<" file_bytes="<<backing->extent()<<" read_bytes="<<backing->bytes.read_bytes
      <<" read_calls="<<backing->bytes.read_calls<<" written_bytes="<<backing->bytes.write_bytes
      <<" fences="<<backing->bytes.flushes<<" image_digest=";
  print_digest(backing->bytes.stable);std::cout<<"\nPASS advice_credit_exact=1\n";
}

void run(const NamedCorpusFixture& corpus,std::string_view target,unsigned unit,std::string_view arm,
    std::string_view retired_prefix,const ReopenTrace& trace) {
  const bool grouping=arm.starts_with("grouped");
  const bool repeat_seal=arm.ends_with("-deferred-cold");
  const bool memory_seal=arm=="independent-memory-seal-once";
  const bool initial_seal=repeat_seal || memory_seal || arm=="independent-seal-once";
  const auto files=corpus.files();
  const auto selected=std::ranges::find(files,target,&NamedCorpusFixture::File::path);
  require(selected!=files.end(),"requested corpus target missing");
  if(!retired_prefix.empty()) {
    require(retired_prefix.ends_with('/') && !target.starts_with(retired_prefix) &&
        std::ranges::any_of(files,[&](const auto& file){return file.path.starts_with(retired_prefix);}),
        "retired prefix must select a directory of source files outside the write target");
  }
  const auto edited=static_cast<std::size_t>(selected-files.begin());
  std::vector<EditedFile> original{{edited,corpus.read(*selected)}};
  for(const auto path:trace.spread_files) {
    const auto found=std::ranges::find(files,path,&NamedCorpusFixture::File::path);
    require(found!=files.end() && (retired_prefix.empty() || !path.starts_with(retired_prefix)),
        "spread file must exist in the retained corpus");
    const auto index=static_cast<std::size_t>(found-files.begin());
    require(std::ranges::find(original,index,&EditedFile::index)==original.end(),"spread file is repeated");
    original.push_back({index,corpus.read(*found)});
  }
  for(const auto& file:original)
    require(file.payload.size()>=change_offset+change_bytes,"chosen edit crosses the native extent boundary and fits");
  auto expected=original;
  auto backing=std::make_shared<DenseTailRam>();
  backing->bytes.failure_unit=unit;
  backing->bytes.capacity=capacity;
  unsigned identity=14;
  std::cout<<"case arm="<<arm<<" failure_unit="<<unit<<" files="<<files.size()<<" target="<<target<<'\n';
  if(trace.report_locality)for(const auto& file:original)
    std::cout<<"edit_target path="<<files[file.index].path<<'\n';
  {
    auto session=NativeVolumeFile::create_dense(backing,capacity,id(10),id(11),limits,codec);
    ingest_named(session,corpus,false);
    write_history(session,target,expected.front().payload,true,history_writes);
    require(expected.front().payload==original.front().payload,"sizing history changed frozen contents");
    const Io before_groups(*backing);
    const auto groups=grouping?discover_groups(session,nullptr,trace.floor_screen,trace.pack_floor_screen,
        trace.automatic_pack_floor):NativeMaintenanceProgress{};
    std::cout<<"initial_groups samples="<<groups.sampled_extents<<" selected="<<groups.published_groups
        <<" minimum_compacted_bytes_saved="<<groups.minimum_compacted_bytes_saved
        <<" file_bytes="<<backing->extent();
    if(trace.floor_screen)std::cout<<" geometry_refusals="<<groups.group_floor_refusals;
    if(trace.pack_floor_screen || trace.automatic_pack_floor)std::cout<<" pack_floor_refusals="<<groups.pack_floor_refusals;
    before_groups.report(*backing);
    std::cout<<'\n';
    const Io before(*backing);
    const auto initial=settle(session,arm=="grouped-cold"?Mode::include_cold:Mode::release_backing,identity,*backing);
    print_settlement(initial,"initial_settlement",before,*backing);
    require(initial.phase_owned && !initial.pinned && (trace.learning || initial.published),
        "initial volume history did not settle");
  }
  {
    const auto file=DenseTailRam::replay(*backing);
    const auto first=NativeVolumeFile::inspect(file,id(10));
    check_exact(corpus,first.filesystem(),original);
    print_selected_footprint("initial_selected_footprint",file,first);
    require(!file->bytes.writes && !file->bytes.flushes,"independent initial inspection wrote");
  }
  {
    auto session=NativeVolumeFile::resume(backing,id(10),codec);
    std::optional<NativeFilesystemSnapshot> retained(session.snapshot());
    const Io before_ranges(*backing);
    check_ranges(corpus,*retained,original);
    std::cout<<"before_ranges";
    before_ranges.report(*backing);
    std::cout<<'\n';
    const Io before_writes(*backing);
    write_history(session,target,expected.front().payload,false,later_writes);
    const auto after_writes=session.dense_file_space().value();
    std::cout<<"foreground bytes="<<later_writes*change_bytes<<" file_bytes="<<after_writes.file_end
        <<" owned="<<after_writes.owned_payload_bytes;
    before_writes.report(*backing);std::cout<<'\n';
    if(!retired_prefix.empty())retire_sources(session,corpus,retired_prefix,*backing);
    const Io before_held(*backing);
    const auto held=settle(session,Mode::release_backing,identity,*backing);
    print_settlement(held,"held_settlement",before_held,*backing);
    require((trace.learning && !held.published) || (held.published && held.pinned),
        "post-selection write did not preserve the held image during settlement");
    check_exact(corpus,*retained,original);
    retained.reset();
    const Io before_release(*backing);
    const auto released=settle(session,Mode::release_backing,identity,*backing);
    print_settlement(released,"released_settlement",before_release,*backing);
    require(released.phase_owned && !released.pinned && (!held.published || released.retiring) &&
        !session.persistent_reclamation_pending(Mode::release_backing),"post-selection write did not settle");
    if(initial_seal)
      settle_cold(session,identity,backing,"quiescent_settlement",memory_seal?
          SealWorkspace::required_memory:SealWorkspace::file);
    if(trace.memory_seal_cycle==0)
      settle_cold(session,identity,backing,"quiescent_settlement",SealWorkspace::trial_memory);
    const Io after_ranges(*backing);
    check_ranges(corpus,session.snapshot(),expected,retired_prefix);
    std::cout<<"after_ranges";
    after_ranges.report(*backing);
    std::cout<<'\n';
  }
  replay_lifetime(corpus,retired_prefix,repeat_seal,trace,expected,identity,backing);
  const auto final_file=DenseTailRam::replay(*backing);
  const auto final=NativeVolumeFile::inspect(final_file,id(10));
  check_exact(corpus,final.filesystem(),expected,retired_prefix);
  require(!final_file->bytes.writes && !final_file->bytes.flushes,"independent selected inspection wrote");
  std::cout<<"independent_reopen read_bytes="<<final_file->bytes.read_bytes<<'\n';
  print_selected_footprint("selected_footprint",final_file,final);
  require(!final_file->bytes.writes && !final_file->bytes.flushes,"selected footprint inspection wrote");
  if(!retired_prefix.empty()) {
    const auto groups=final.filesystem().shared_base_info();
    std::cout<<"retired_final shared_members="<<groups.members<<" shared_bases="<<groups.bases<<'\n';
  }
  if(trace.cycles>1)
    std::cout<<"lifetime_provider cycles="<<trace.cycles<<" file_bytes="<<backing->extent()
        <<" read_bytes="<<backing->bytes.read_bytes<<" written_bytes="<<backing->bytes.write_bytes
        <<" fences="<<backing->bytes.flushes<<'\n';
  if(trace.sequenced) {
    std::cout<<"lifetime_edited_file_digest=";
    for(const auto& file:expected) {
      if(&file!=&expected.front())std::cout<<',';
      print_digest(file.payload);
    }
    std::cout<<"\nlifetime_image_digest=";
    print_digest(final_file->bytes.stable);
    std::cout<<'\n';
  }
  std::cout<<"PASS selected_cpu_exact=1 retained_cpu_exact=1 independent_reopen_writes=0\n";
}
}
int main(int argc,char** argv) {
  try {
    if((argc==5 || argc==6) && std::string_view(argv[1])=="--named-copy-reference") {
      const std::string_view unit=argv[3];
      require(unit=="4096" || unit=="65536","invalid named copy failure unit");
      profile_named_copy_reference(NamedCorpusFixture(argv[2]),unit=="4096"?4096:65536,argv[4],
          argc==6?argv[5]:"eager");
      return 0;
    }
    const bool demand_mode=argc==7 && std::string_view(argv[1])=="--advice-credit-catalog-census-demand";
    if(demand_mode || (argc==6 && (std::string_view(argv[1])=="--advice-cadence" || std::string_view(argv[1])=="--advice-credit" ||
        std::string_view(argv[1])=="--advice-credit-catalog-io" ||
        std::string_view(argv[1])=="--advice-credit-catalog-receipts" ||
        std::string_view(argv[1])=="--advice-credit-catalog-census"))) {
      const std::string_view unit=argv[3],policy=argv[4],cadence=argv[5];
      require(unit=="4096" || unit=="65536","invalid advice cadence failure unit");
      require(policy=="eager" || policy=="deferred" || policy=="scrub","invalid advice cadence policy");
      require(cadence=="0" || cadence=="1" || cadence=="2","invalid advisory owner cadence");
      require(store_zstd_available(),"advice cadence requires pinned CPU codecs");
      const auto fixture=NamedCorpusFixture(argv[2]);
      const auto failure_unit=unit=="4096"?4096U:65536U;
      const auto advice=policy=="eager"?NativeDenseAdvicePolicy::eager:policy=="deferred"?NativeDenseAdvicePolicy::deferred_funded:
          NativeDenseAdvicePolicy::deferred_input_or_scrub;
      const auto owner_cadence=cadence=="0"?0U:cadence=="1"?1U:2U;
      if(std::string_view(argv[1])=="--advice-cadence")run_advice_cadence(fixture,failure_unit,advice,owner_cadence);
      else {
        const std::string_view mode=argv[1];
        const auto trace=demand_mode || mode=="--advice-credit-catalog-census"?CatalogTrace::census:
            mode=="--advice-credit-catalog-receipts"?CatalogTrace::receipts:
            mode=="--advice-credit-catalog-io"?CatalogTrace::turns:CatalogTrace::none;
        std::uint32_t minimum_empty_per_step=0;
        if(demand_mode) {
          const std::string_view text=argv[6];
          const auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),minimum_empty_per_step);
          require(error==std::errc{} && end==text.data()+text.size() && minimum_empty_per_step &&
              minimum_empty_per_step<=kCoherenceMaxCensusIds,"invalid census demand threshold");
        }
        run_advice_credit(fixture,failure_unit,advice,owner_cadence,trace,minimum_empty_per_step);
      }
      return 0;
    }
    const bool record_lifetimes=argc==13 && std::string_view(argv[12])=="record-lifetimes";
    if(record_lifetimes)--argc;
    require(argc>=5 && argc<=12,
        "expected fixture, target, failure unit, arm, optional retired prefix, edit schedule, cycles and trace option");
    require(store_zstd_available(),"corpus profile requires pinned CPU codecs");
    const auto unit=std::string_view(argv[3]);
    const auto arm=std::string_view(argv[4]);
    constexpr std::string_view independent_timed="independent-memory-seal-at-";
    constexpr std::string_view grouped_timed="grouped-memory-seal-at-";
    const auto timed_seal_prefix=arm.starts_with(independent_timed)?independent_timed:
        arm.starts_with(grouped_timed)?grouped_timed:std::string_view{};
    require(unit=="4096" || unit=="65536","invalid failure unit");
    require(arm=="independent" || arm=="independent-deferred-cold" || arm=="independent-seal-once" ||
        arm=="independent-memory-seal-once" || arm=="independent-memory-seal-after-reopen" ||
        !timed_seal_prefix.empty() || arm=="grouped" || arm=="grouped-cold" || arm=="grouped-deferred-cold",
        "unknown comparison arm");
    auto trace=argc>=7?reopen_trace(argv[6]):ReopenTrace{};
    if(argc>=8) {
      const std::string_view text(argv[7]);
      unsigned cycles=0;
      const auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),cycles);
      require(error==std::errc{} && end==text.data()+text.size() && cycles && cycles<=trace.writes.size(),
          "reopen cycle count must be between 1 and 8");
      require(!trace.sequenced || trace.cycles==cycles,"reopen count differs from the edit sequence length");
      trace.cycles=cycles;
    }
    require(arm!="independent-memory-seal-after-reopen" || trace.cycles>=2,
        "delayed sealing requires at least two reopens");
    if(arm=="independent-memory-seal-after-reopen")trace.memory_seal_cycle=1;
    if(!timed_seal_prefix.empty()) {
      const auto text=arm.substr(timed_seal_prefix.size());
      unsigned cycle=0;
      const auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),cycle);
      require(error==std::errc{} && end==text.data()+text.size() && cycle<=trace.cycles,
          "seal opportunity must be between zero and the number of reopens");
      trace.memory_seal_cycle=cycle;
    }
    if(argc>=9) {
      auto option=std::string_view(argv[8]);
      require(trace.cycles>1,"trace options require multiple reopen cycles");
      if(option=="repeat-held" || option=="spread-held") {
        require(trace.memory_seal_cycle && *trace.memory_seal_cycle,"holding a reader requires an active seal offer");
        trace.hold_seal=true;
        option.remove_suffix(std::string_view("-held").size());
      }
      const auto paired=option=="clustered-pairs" || option=="alternating-pairs";
      if(option=="spread" || paired) {
        require(trace.sequenced && argc>9,"spread requires an edit sequence and at least one additional file");
        trace.spread_files.assign(argv+9,argv+argc);
        if(paired) {
          require(trace.spread_files.size()==3,"paired edits require four distinct files");
          pair_edit_cycles(trace,option=="alternating-pairs");
        }
      }else require(argc==9 && (option=="learning" || option=="repeat" || option=="first-warm" ||
          option=="first-warm-floor" || option=="first-warm-pack-floor" || option=="first-warm-auto-pack-floor"),
          "invalid reopen trace option");
      trace.learning=option=="learning";
      trace.report_locality=!trace.learning;
      trace.floor_screen=option=="first-warm-floor";
      trace.pack_floor_screen=option=="first-warm-pack-floor";
      trace.automatic_pack_floor=option=="first-warm-auto-pack-floor";
      trace.handle_ranges=trace.floor_screen || trace.pack_floor_screen || trace.automatic_pack_floor || option=="first-warm";
    }
    if(record_lifetimes) {
      require(trace.edit_pair_starts && (arm=="independent" || arm=="grouped"),
          "record lifetimes require ordinary paired edit traces");
      trace.record_lifetimes=true;
    }
    run(NamedCorpusFixture(argv[1]),argv[2],unit=="4096"?4096:65536,arm,argc>=6?argv[5]:"",trace);
    return 0;
  } catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
  }
}
