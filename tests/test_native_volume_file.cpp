#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/indexed_coherence.hpp"
#include "flitzfs/native_maintenance.hpp"
#include "flitzfs/read_only_file.hpp"
#include "dense_allocation_placement.hpp"
#include "dense_volume_backing.hpp"
#include "dense_file_fixture.hpp"
#include "folded_checkpoint.hpp"
#include "native_fs_fixture.hpp"
#include "native_security_fixture.hpp"
#include "native_volume_file_reclaimer.hpp"
#include "native_volume_file_geometry.hpp"
#include "new_file_writer.hpp"
#include "paged_physical_inspection.hpp"
#include "protected_stripe_image.hpp"
#include "record_digest.hpp"
#include "volume_range_fixture.hpp"
#ifdef _WIN32
#define NOMINMAX
#include "windows/positioned_file_io.hpp"
#include "windows/volume_file_lifetime.hpp"
#include "native_capture.hpp"
#include "native_lz4_fixture.hpp"
#include "store_codec.hpp"
#include "store_file.hpp"
#include <charconv>
#include <future>
#include <thread>
#endif
#include <chrono>
#include <ctime>
#include <iostream>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>

namespace {
using namespace flitzfs;
using namespace native_fixture;
constexpr PagedStoreLimits limits{8ULL*1024*1024};
constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
unsigned checks=0;
StoreIdentity id(unsigned value){auto result=identity();result[0]=static_cast<std::byte>(value);return result;}
void require(bool test,const char* message){++checks;if(!test)throw std::runtime_error(message);}
template<class Action>void rejects(Action&& action,const char* message) {
  ++checks;
  try{action();}catch(const std::exception&){return;}
  throw std::runtime_error(message);
}
std::shared_ptr<Ram> empty(std::uint32_t unit) {
  auto io=std::make_shared<Ram>();
  io->failure_unit=unit;
  return io;
}
void put(NativeFileSession& session,std::string_view path,const Bytes& bytes) {
  session.create_entry(path);
  const auto handle=session.open(path,{true,true,false});
  session.write(handle,0,bytes);
  session.cleanup(handle,false);session.close(handle);
}
void update(NativeFileSession& session,const Bytes& bytes) {
  const auto handle=session.open("payload",{true,true,false});
  session.write(handle,0,bytes);
  session.cleanup(handle,false);session.close(handle);
}
void emit_cpu_recovery_fixtures() {
  const auto pattern=[](std::size_t length,unsigned multiplier,unsigned bias) {
    Bytes bytes(length);
    for(std::size_t i=0;i<bytes.size();++i)
      bytes[i]=static_cast<std::byte>((multiplier*i+bias)&255);
    return bytes;
  };
  const auto emit=[](const std::filesystem::path& output,const Ram& backing) {
    detail::ensure_capacity_for_new_file(output,backing.stable.size());
    detail::NewFileWriter writer(output);
    writer.write(backing.stable.data(),backing.stable.size());
    writer.flush();
  };
  const auto prefix=pattern(4133,37,11),tail=pattern(10337,73,19);
  constexpr std::u8string_view name=u8"docs/payload \u03a9 \u6f22 \U0001f680.bin";
  const std::string path(reinterpret_cast<const char*>(name.data()),name.size());
  for(const bool dense:{false,true}) {
    auto backing=empty(4096);
    {
      constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,false};
      auto session=dense?NativeVolumeFile::create_dense(backing,limits.maximum_physical_bytes,id(90),id(91),limits,policy):
          NativeVolumeFile::create(backing,id(90),id(91),limits,policy);
      session.create_entry("docs",true);
      session.create_entry("docs/empty");
      session.create_entry(path);
      const auto handle=session.open(path,{true,true,false});
      require(session.write(handle,0,prefix).bytes==prefix.size() &&
          session.write(handle,2*kNativeExtentBytes-7,tail).bytes==tail.size(),"recovery fixture write differed");
      session.cleanup(handle,false);
      session.close(handle);
    }
    emit(dense?"dense-recovery.flitzfs":"linear-recovery.flitzfs",*backing);
  }
  auto backing=empty(4096);
  std::vector<Bytes> damaged_payloads;
  {
    auto session=NativeVolumeFile::create(backing,id(90),id(91),limits,raw);
    const std::array writes{std::pair{0U,prefix},std::pair{2U,pattern(5399,109,47)},
        std::pair{3U,tail},std::pair{4U,pattern(673,97,5)}};
    for(unsigned failed:{0U,3U,4U}) {
      const auto name="salvage-"+std::to_string(failed);
      session.create_entry(name);
      const auto handle=session.open(name,{true,true,false});
      Bytes bytes(writes.back().first*kNativeExtentBytes+writes.back().second.size());
      for(const auto& [block,data]:writes) {
        auto extent=std::span(bytes).subspan(block*kNativeExtentBytes,data.size());
        std::ranges::copy(data,extent.begin());
        if(block==failed) {
          extent.front()^=std::byte{1};
          damaged_payloads.emplace_back(extent.begin(),extent.end());
        }
      }
      require(session.write(handle,0,bytes).bytes==bytes.size(),"salvage prefix fixture write differed");
      session.cleanup(handle,false);
      session.close(handle);
    }
  }
  for(const auto& payload:damaged_payloads) {
    const auto marker=std::span(payload).first(32);
    auto next=backing->stable.begin();
    unsigned replicas=0;
    for(;;) {
      const auto found=std::ranges::search(std::ranges::subrange(next,backing->stable.end()),marker);
      if(found.empty())break;
      *found.begin()^=std::byte{2};
      next=found.end();
      ++replicas;
    }
    require(replicas==2,"salvage prefix fixture did not identify both raw replicas");
  }
  emit("range-recovery.flitzfs",*backing);
}
void cold_relocation(const Bytes& payload,bool require_reduction) {
  if(!store_zstd_available())return;
  const StoreCompressionOptions foreground=require_reduction?
      StoreCompressionOptions{StoreCompressionMode::fast,3,false}:
      StoreCompressionOptions{StoreCompressionMode::automatic,3,true};
  const auto noise=data(2*kNativeExtentBytes,102019);
  struct Result {std::uint64_t image,stored,read_bytes,written;};
  const auto trial=[&](PagedRewriteMode mode,bool late_edit) {
    auto head=empty(4096),input=empty(4096),target=empty(4096);
    auto expected=payload;
    const auto resolver=[&](const StoreIdentity& requested)->std::shared_ptr<StoreByteIo> {
      return requested==id(71)?input:requested==id(72)?target:nullptr;
    };
    std::uint64_t before=0;
    {
      auto session=NativeFileSession::create_indexed_volume(head,id(70),input,id(71),limits,foreground);
      put(session,"payload",payload);
      put(session,"noise",noise);
      before=input->extent();
      require(session.begin_idle_compaction(target,id(72),mode),"cold copy admission");
      const auto advance=[&] {
        for(unsigned step=0;step<4000;++step) {
          const auto progress=session.advance_recompression();
          if(progress==NativeFileSession::RecompressionProgress::ready)return;
          require(progress==NativeFileSession::RecompressionProgress::copying,"staged cold copy became stale");
        }
        throw std::runtime_error("cold copy did not settle");
      };
      advance();
      if(late_edit) {
        const auto file=session.open("payload",{true,true,false});
        expected[0]^=std::byte{0x42};
        session.write(file,0,{expected.data(),1});
        session.cleanup(file,false);
        session.close(file);
        rejects([&]{(void)session.publish_idle_recompression();},"stale cold candidate published without replay");
        advance();
      }
      require(session.publish_idle_recompression().has_value(),"cold candidate did not publish");
      if(!late_edit)require(input->extent()==before,"cold copy changed its source backing");
    }
    const auto recovered=NativeVolumeHeadView::open(head,id(70),resolver);
    const auto& view=recovered.filesystem();
    view.verify_all();
    const auto reads=target->read_bytes;
    require(view.read("payload",0,static_cast<std::uint32_t>(expected.size()))==expected &&
        view.read("noise",0,static_cast<std::uint32_t>(noise.size()))==noise,"CPU cold relocation changed acknowledged bytes");
    return Result{target->extent(),view.storage_info().stored_payload_bytes,target->read_bytes-reads,target->write_bytes};
  };
  const auto copy=trial(PagedRewriteMode::exact_checkpoint,false);
  const auto cold=trial(PagedRewriteMode::reconcile_foreground,false);
  require(cold.image<=copy.image && cold.stored<=copy.stored,"optional encoding grew a compacted image");
  if(require_reduction) {
    require(cold.image<copy.image && cold.stored<copy.stored,"cold relocation did not reduce the model image");
    (void)trial(PagedRewriteMode::reconcile_foreground,true);
  }
  std::cout<<"cold_relocation payload="<<payload.size()<<" copy_image="<<copy.image<<" cold_image="<<cold.image
      <<" copy_stored="<<copy.stored<<" cold_stored="<<cold.stored
      <<" copy_reads="<<copy.read_bytes<<" cold_reads="<<cold.read_bytes
      <<" copy_writes="<<copy.written<<" cold_writes="<<cold.written
      <<" independent_cpu_readback=1 replay_checked="<<(require_reduction?1:0)<<'\n';
}
Bytes acknowledged(std::uint32_t unit,const Bytes& original,const Bytes& witness) {
  auto io=empty(unit);
  {
    auto session=NativeVolumeFile::create(io,id(70),id(71),limits,raw);
    put(session,"payload",original);
    put(session,"witness",witness);
    session.flush();
  }
  return io->stable;
}
void retired_and_reopened() {
  auto io=empty(4096);
  const auto first=data(8831,17),later=data(first.size(),38),orphan=data(625,47);
  NativeFilesystemSnapshot retained=[&] {
    auto session=NativeVolumeFile::create(io,id(70),id(71),limits,raw);
    require(session.optimization_info().phase==NativeOptimizationPhase::ready,
        "volume file did not create its funded advice pair");
    put(session,"payload",first);
    const auto reads=io->read_calls,writes=io->calls;
    rejects([&]{(void)NativeVolumeFile::resume(io);},"another writer leased the same volume file");
    require(io->read_calls==reads && io->calls==writes,"competing lease reached backing I/O");
    return session.snapshot();
  }();
  rejects([&]{(void)NativeVolumeFile::resume(io);},"retained writer snapshot released its backing owner");
  require(retained.read("payload",0,static_cast<std::uint32_t>(first.size()))==first,
      "old session snapshot lost its file bytes");
  // Model a process restart from a separately recovered file stream.
  auto reopened=image(io->stable,4096);
  std::uint64_t orphan_inode=0;
  {
    auto user=NativeVolumeFile::resume(reopened,id(70),raw);
    require(user.workload_info().committed_input_bytes==first.size() &&
        user.optimization_info().phase==NativeOptimizationPhase::ready,"reopen lost the native input/advice state");
    update(user,later);
    user.create_entry("removed");
    auto handle=user.open("removed",{true,true,true});
    user.write(handle,0,orphan);
    orphan_inode=user.info(handle).info.inode;
    user.set_delete(handle,true);user.cleanup(handle,true);
    require(user.snapshot().needs_session_recovery(),"closed-session recovery fixture did not retain an orphan");
  }

  auto after=image(reopened->stable,4096);
  const auto writes=after->calls;
  {
    const auto reader=NativeVolumeFile::inspect(after);
    require(reader.info().selection.volume_identity==id(70) && reader.info().selection.image_identity==id(71) &&
        reader.info().selection.storage.maximum_physical_bytes==limits.maximum_physical_bytes &&
        reader.filesystem().read("payload",0,10000)==later && reader.filesystem().needs_session_recovery() &&
        reader.filesystem().read_inode(orphan_inode,0,1000)==orphan,"CPU inspection did not bind the durable selected image");
    require(after->calls==writes,"read-only inspection performed recovery writes");
  }
  {
    auto user=NativeVolumeFile::resume(after,{},raw);
    require(!user.snapshot().needs_session_recovery() && user.snapshot().read("payload",0,10000)==later,
        "reopen did not complete retired file lifetimes");
    rejects([&]{(void)user.snapshot().stat("removed");},"reopen revived a durably deleted name");
  }
  require(!NativeVolumeFile::inspect(image(after->stable,4096)).filesystem().needs_session_recovery(),
      "retired lifetime recovery was not durable");
}

void geometry_and_advice() {
  const auto payload=data(3588,16),witness=data(337,33);
  const auto checked=acknowledged(4096,payload,witness);
  auto io=image(checked,4096);
  rejects([&]{(void)NativeVolumeFile::create(io,id(90),id(91),limits,raw);},
      "creation accepted nonempty backing");
  rejects([&]{(void)NativeVolumeFile::resume(io,id(69),raw);},"writable reopen accepted a foreign volume identity");
  require(!io->calls && io->stable==checked,"rejected creation or identity modified acknowledged data");
  {auto wrong=image(checked,4096);wrong->failure_unit=0;
    rejects([&]{(void)NativeVolumeFile::resume(wrong);},"unknown durability contract admitted a writer");
    require(!wrong->calls && NativeVolumeFile::inspect(wrong).filesystem().read("payload",0,4000)==payload,
        "invalid write contract affected independent reads");}

  auto bad_head=image(checked,4096);
  std::fill_n(bad_head->live.begin(),kStoreCommitUnit,std::byte{});
  std::fill_n(bad_head->live.begin()+kVolumeHeadBytes,kOptimizationAreaBytes,std::byte{});
  bad_head->stable=bad_head->live;
  {
    const auto read=NativeVolumeFile::inspect(bad_head);
    require(read.info().degraded && read.filesystem().read("payload",0,4000)==payload,
        "one damaged head and unavailable advice lost CPU data");
  }
  {
    auto mounted=NativeVolumeFile::resume(bad_head,{},raw);
    require(!mounted.volume_info().degraded &&
        mounted.optimization_info().phase==NativeOptimizationPhase::unbound &&
        mounted.snapshot().read("witness",0,1000)==witness,"head repair read or replaced damaged advice");
    require(!mounted.estimate_dense_seal_footprint(),"linear volume reported a dense seal estimate");
  }
  require(!NativeVolumeFile::inspect(image(bad_head->stable,4096)).info().degraded,"repaired head did not survive reopen");

  for(const auto unreadable:{std::uint64_t{0},kStoreCommitUnit}) {
    auto blocked=image(checked,4096);
    blocked->unreadable_offsets={unreadable,Ram::no_read_fault};
    {
      const auto read=NativeVolumeFile::inspect(blocked,id(70));
      require(read.info().degraded && read.filesystem().read("payload",0,4000)==payload,
          "unreadable selector peer prevented exact volume-file readback");
    }
    rejects([&]{(void)NativeVolumeFile::resume(blocked,id(70),raw);},"unreadable peer admitted a writer");
    require(!blocked->calls && blocked->stable==checked,"unreadable selector peer reached a writable operation");
  }

  auto other=empty(4096);
  {auto session=NativeVolumeFile::create(other,id(72),id(73),limits,raw);}
  auto inconsistent=image(checked,4096);
  std::copy_n(other->stable.begin()+kStoreCommitUnit,kStoreCommitUnit,inconsistent->live.begin()+kStoreCommitUnit);
  rejects([&]{(void)NativeVolumeFile::inspect(inconsistent);},"bootstrap accepted two intact foreign peers");
  require(!inconsistent->calls,"bootstrap wrote inconsistent metadata");

  auto truncated=checked;truncated.resize(kNativeVolumeFileImageOffset);
  rejects([&]{(void)NativeVolumeFile::inspect(image(truncated,4096));},"truncated volume image was exposed");
  auto oversized=checked;oversized.resize(kNativeVolumeFileImageOffset+limits.maximum_physical_bytes+1);
  rejects([&]{(void)NativeVolumeFile::inspect(image(oversized,4096));},"image beyond the declared capacity was exposed");
}
void publication_cuts() {
  const auto original=data(4811,374),changed=data(original.size(),806),witness=data(377,932);
  for(const auto unit:{4096U,65536U}) {
    const auto baseline=acknowledged(unit,original,witness);
    std::size_t cuts=0;
    {
      auto probe=image(baseline,unit);
      auto session=NativeVolumeFile::resume(probe,{},raw);
      const auto before=probe->calls;
      update(session,changed);
      cuts=probe->calls-before;
      require(NativeVolumeFile::inspect(image(probe->stable,unit)).filesystem().read("payload",0,6000)==changed,
          "acknowledged update did not survive a real reopen of the model");
    }
    require(cuts>4 && cuts<=320,"unbounded volume file cut matrix");
    for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<cuts;++cut) {
      auto torn=image(baseline,unit);
      {
        auto session=NativeVolumeFile::resume(torn,{},raw);
        torn->failure=mode;torn->fail_at=torn->calls+cut;
        rejects([&]{update(session,changed);},"injected file update cut was acknowledged");
        require(torn->calls==torn->fail_at+1,"file update did not stop at the scheduled interruption");
      }
      const auto recovered=NativeVolumeFile::inspect(image(torn->stable,unit));
      const auto actual=recovered.filesystem().read("payload",0,6000);
      require(actual==original || actual==changed,"interruption exposed mixed payload bytes");
      require(recovered.filesystem().read("witness",0,1000)==witness && !recovered.info().degraded &&
          std::equal(torn->stable.begin(),torn->stable.begin()+kNativeVolumeFileImageOffset,baseline.begin()),
          "image write damaged adjacent metadata or a previously acknowledged object");
    }
    std::cout<<"volume_file_cuts unit="<<unit<<" transaction_boundaries="<<cuts<<" modes=3\n";
  }
}

void inline_file_publication_cuts() {
  const auto witness=data(61,973);
  auto short_contents=data(197,971);
  short_contents.resize(512);
  const auto suffix=data(31,972);
  constexpr auto suffix_offset=kNativeExtentBytes+19;
  auto grown_contents=short_contents;
  grown_contents.resize(suffix_offset);
  grown_contents.insert(grown_contents.end(),suffix.begin(),suffix.end());
  for(const bool dense:{false,true})for(const bool grow:{false,true}) {
    auto seed=empty(4096);
    {
      auto session=dense?NativeVolumeFile::create_dense(seed,limits.maximum_physical_bytes,id(90),id(91),limits,raw):
          NativeVolumeFile::create(seed,id(90),id(91),limits,raw);
      put(session,"short",grow?short_contents:grown_contents);
      put(session,"witness",witness);
    }
    const auto check=[&](const std::shared_ptr<Ram>& backing) {
      const auto reopened=NativeVolumeFile::inspect(image(backing->stable,4096),id(90));
      const auto& fs=reopened.filesystem();
      fs.verify_all();
      const auto actual=fs.read("short",0,grown_contents.size());
      require(actual==short_contents || actual==grown_contents,
          "persistent inline transition exposed incomplete bytes");
      const bool external=actual==grown_contents;
      require(fs.allocation_usage().live_extents==(external?2U:0U) &&
          fs.read("witness",0,witness.size())==witness,"persistent inline transition selected inconsistent mappings");
      return external;
    };
    require(check(seed)!=grow,"new persistent volume selected the wrong short-file layout");
    const auto change=[&](NativeFileSession& session) {
      const auto file=session.open("short",{true,true,false});
      if(grow)session.write(file,suffix_offset,suffix);
      else session.truncate(file,short_contents.size());
      session.cleanup(file,false);
      session.close(file);
    };
    auto complete=image(seed->stable,4096);
    std::size_t boundaries=0;
    {
      auto session=NativeVolumeFile::resume(complete,id(90),raw);
      const auto before=complete->calls;
      change(session);
      boundaries=complete->calls-before;
    }
    require(check(complete)==grow && boundaries>0 && boundaries<=320,
        "acknowledged persistent inline transition did not survive reopen");
    std::size_t previous=0,current=0;
    for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
      auto torn=image(seed->stable,4096);
      {
        auto session=NativeVolumeFile::resume(torn,id(90),raw);
        torn->failure=mode;
        torn->fail_at=torn->calls+cut;
        rejects([&]{change(session);},"interrupted inline transition was acknowledged");
        require(torn->calls==torn->fail_at+1,"inline transition did not stop at the scheduled interruption");
      }
      if(check(torn)==grow)++current;
      else ++previous;
    }
    require(previous && current,"persistent inline interruption did not exercise both complete layouts");
    std::cout<<"inline_file_publication provider="<<(dense?"dense":"range")
        <<" growth="<<grow<<" previous="<<previous<<" complete="<<current<<'\n';
  }
}

void overwrite_and_rename_publication_cuts() {
  const auto original=data(2*kNativeExtentBytes+137,751);
  const auto shortened=data(kNativeExtentBytes+997,752),witness=data(377,753);
  auto written=original;
  std::copy(shortened.begin(),shortened.end(),written.begin());
  const std::array<Bytes,4> contents{original,std::move(written),shortened,shortened};
  const auto continuation=data(907,754);
  for(const auto unit:{4096U,65536U}) {
    const auto baseline=acknowledged(unit,original,witness);
    const auto before=NativeVolumeFile::inspect(image(baseline,unit),id(70));
    const auto sequence=before.filesystem().sequence();
    const auto inode=before.filesystem().stat("payload").inode;
    std::array<std::size_t,4> recovered_states{};
    std::array<bool,4> continued{};
    const auto trial=[&](std::optional<std::size_t> cut,unsigned failure) {
      auto backing=image(baseline,unit);
      std::size_t boundaries=0,completed=0;
      {
        auto session=NativeVolumeFile::resume(backing,id(70),raw);
        const auto handle=session.open("payload",{true,true,true});
        const auto start=backing->calls;
        if(cut){backing->failure=failure;backing->fail_at=start+*cut;}
        try {
          session.write(handle,0,shortened);
          ++completed;
          session.truncate(handle,shortened.size());
          ++completed;
          session.rename(handle,"renamed");
          ++completed;
        }catch(const NativeFsError& error) {
          if(!cut || error.code()!=NativeFsErrorCode::storage_failure)throw;
          require(session.poisoned() && backing->calls==start+*cut+1,
              "Overwrite or rename continued issuing writes after its backing failure");
        }
        boundaries=backing->calls-start;
        require(cut?completed<3:completed==3,"Overwrite or rename acknowledgement differed from the fault schedule");
      }
      const auto recovered=NativeVolumeFile::inspect(image(backing->stable,unit),id(70));
      const auto& snapshot=recovered.filesystem();
      const auto recovered_sequence=snapshot.sequence();
      require(recovered_sequence>=sequence && recovered_sequence-sequence<contents.size(),
          "Overwrite or rename recovered an unrelated sequence");
      const auto state=static_cast<std::size_t>(recovered_sequence-sequence);
      require(state>=completed && state<=completed+(cut?1U:0U),
          "Overwrite or rename lost an acknowledged call or exposed a later call");
      const std::string_view path=state==3?"renamed":"payload";
      const auto info=snapshot.stat(path);
      require(info.inode==inode && info.logical_bytes==contents[state].size() && snapshot.list().size()==2 &&
          snapshot.read(path,0,static_cast<std::uint32_t>(original.size()+1))==contents[state] &&
          snapshot.read("witness",0,1000)==witness,
          "Overwrite or rename recovery mixed names, inode identities, EOF or payload bytes");
      require(recovered.info().selection==before.info().selection && !recovered.info().degraded &&
          std::equal(baseline.begin(),baseline.begin()+kNativeVolumeFileImageOffset,backing->stable.begin()),
          "Ordinary overwrite or rename changed the volume selector or adjacent advisory state");
      if(cut)++recovered_states[state];
      if(!continued[state]) {
        auto reopened=image(backing->stable,unit);
        {
          auto session=NativeVolumeFile::resume(reopened,id(70),raw);
          put(session,"continuation",continuation);
          session.flush();
        }
        const auto verified=NativeVolumeFile::inspect(image(reopened->stable,unit),id(70));
        const auto& next=verified.filesystem();
        require(next.list().size()==3 && next.stat(path).inode==inode && next.read("witness",0,1000)==witness &&
            next.read("continuation",0,1000)==continuation &&
            next.read(path,0,static_cast<std::uint32_t>(original.size()+1))==contents[state],
            "Writable continuation failed after overwrite or rename recovery");
        continued[state]=true;
      }
      return boundaries;
    };
    const auto boundaries=trial(std::nullopt,0);
    require(boundaries>9 && boundaries<=320,"Unbounded overwrite and rename cut matrix");
    for(unsigned failure=0;failure<3;++failure)
      for(std::size_t cut=0;cut<boundaries;++cut)(void)trial(cut,failure);
    require(std::ranges::all_of(recovered_states,[](auto count){return count>0;}),
        "Overwrite and rename cuts did not exercise every complete state");
    std::cout<<"volume_file_overwrite_rename_cuts unit="<<unit<<" boundaries="<<boundaries
        <<" failure_modes=3 states="<<recovered_states[0]<<','<<recovered_states[1]<<','
        <<recovered_states[2]<<','<<recovered_states[3]<<" writable_continuations=4\n";
  }
}

using Reclaim=NativeVolumeReclaimProgress;
const auto witness_bytes=data(613,678);
Bytes establish_history(NativeFileSession& session) {
  auto latest=data(12289,81);
  put(session,"payload",latest);put(session,"witness",witness_bytes);
  for(unsigned i=0;i<28 && !session.persistent_reclamation_pending();++i) {
    latest=data(latest.size(),140+i);
    update(session,latest);
  }
  require(session.persistent_reclamation_pending(),"persistent history never admitted a smaller image");
  return latest;
}

Reclaim stage_compaction(NativeFileSession& session,unsigned next=93,
    NativeVolumeReclaimMode mode=NativeVolumeReclaimMode::logical_only) {
  for(unsigned steps=0;steps<900;++steps) {
    const auto step=session.advance_persistent_reclamation([next]{return id(next);},mode);
    if(step!=Reclaim::copying)return step;
  }
  throw std::runtime_error("persistent compaction never reached publication");
}

void release_inactive(NativeFileSession& session) {
  for(unsigned steps=0;session.persistent_reclamation_pending();++steps) {
    require(steps<5,"unbounded retirement steps");
    const auto step=session.advance_persistent_reclamation({});
    if(step==Reclaim::idle)break;
    require(step==Reclaim::retiring,"inactive range did not retire");
  }
}

std::uint64_t paired_image_start(const NativeVolumeSelection& selection) {
  require(paired_volume_file(selection.placement) && !selection.sealed_range,
      "range coverage requires an unsealed paired fixture");
  return kNativeVolumeFileImageOffset+(selection.epoch%2==0?selection.storage.maximum_physical_bytes:0);
}

std::array<std::optional<NativeVolumeSelection>,2> inspect_selector_slots(
    std::span<const std::byte> bytes,StoreIdentity volume) {
  require(bytes.size()>=kVolumeHeadBytes,"range coverage lacks both selector slots");
  Ram isolated;
  const auto head=bytes.first(kVolumeHeadBytes);
  isolated.live.assign(head.begin(),head.end());
  std::array<std::optional<NativeVolumeSelection>,2> selections;
  for(unsigned slot=0;slot<selections.size();++slot) {
    isolated.unreadable_offsets[0]=(1-slot)*kStoreCommitUnit;
    try { selections[slot]=NativeVolumeHeadView::inspect_selector(isolated,volume).selection; }
    catch(const NativeFsError& error) {
      if(error.code()!=NativeFsErrorCode::storage_failure)throw;
    }
  }
  return selections;
}

using FailureUnits=std::set<std::uint64_t>;

void add_image_units(FailureUnits& units,std::uint64_t start,std::uint64_t capacity,std::uint32_t unit,
    std::uint64_t offset,std::uint64_t bytes,bool paired_stream) {
  while(bytes) {
    require(offset<capacity,"protected frame falls outside its paired image");
    const auto in_unit=(std::min)(bytes,unit-offset%unit);
    units.insert(start+offset-offset%unit);
    bytes-=in_unit;
    // Object frames skip the other replica's bank when they cross a unit.
    offset+=in_unit+(paired_stream?unit:0);
  }
}

FailureUnits checked_image_units(const NativeFilesystemSnapshot& snapshot,const NativeVolumeSelection& selection,
    std::uint32_t unit,const detail::PagedPhysicalInspection::Visitor& observe={}) {
  require(unit && kStoreCommitUnit%unit==0 && snapshot.identity()==selection.image_identity &&
      snapshot.image_storage()==selection.storage && snapshot.sequence()>=selection.namespace_sequence &&
      snapshot.storage_info().checkpoint_generation>=selection.minimum_checkpoint,
      "range coverage snapshot differs from its selector");
  const auto start=paired_image_start(selection);
  snapshot.verify_all();
  FailureUnits units;
  const auto capacity=selection.storage.maximum_physical_bytes;
  const auto geometry=detail::PagedPhysicalInspection::visit(snapshot,[&](const auto& record) {
    require(record.peer!=0,"range coverage expected both stored copies");
    const auto bytes=std::uint64_t{record.header_bytes}+record.stored_bytes;
    add_image_units(units,start,capacity,unit,record.primary,bytes,record.object_id!=0);
    add_image_units(units,start,capacity,unit,record.peer,bytes,record.object_id!=0);
    if(observe)observe(record);
  });
  add_image_units(units,start,capacity,unit,0,geometry.root_region_bytes,false);
  return units;
}

std::uint64_t owned_range_bytes(const SparseVolumeRam& backing,std::uint64_t start,std::uint64_t capacity) {
  std::uint64_t bytes=0;
  for(std::uint64_t offset=0;offset<capacity;offset+=kStoreCommitUnit)
    bytes+=backing.allocated_extent(start+offset,kStoreCommitUnit);
  return bytes;
}

bool allocated_failure_unit(const SparseVolumeRam& backing,std::uint64_t address) {
  return backing.allocated_extent(address-address%kStoreCommitUnit,kStoreCommitUnit)!=0;
}

void packed_range_reclamation() {
  using Mode=NativeVolumeReclaimMode;
  constexpr auto unit=65536U;
  constexpr PagedStoreLimits room{48ULL*1024*1024};
  constexpr auto source_at=kNativeVolumeFileImageOffset;
  constexpr auto spare_at=source_at+room.maximum_physical_bytes;
  constexpr auto files=112U;
  constexpr auto payload_bytes=384U;
  const auto path=[](unsigned i){return "entry-"+std::to_string(i);};
  const auto payload=[](unsigned i){return data(payload_bytes,500+i);};
  auto seed=std::make_shared<SparseVolumeRam>(unit,spare_at+room.maximum_physical_bytes+4*1024*1024);
  {
    auto session=NativeVolumeFile::create(seed,id(90),id(91),room,raw);
    for(unsigned i=0;i<files;++i)put(session,path(i),payload(i));
    require(session.persistent_reclamation_pending(Mode::pack_short_inodes),
        "wide short-file seed did not admit reclaim");
  }

  const auto drain=[&](NativeFileSession& session,SparseVolumeRam& io,std::uint64_t offset) {
    for(unsigned step=0;io.allocated_extent(offset,room.maximum_physical_bytes);++step) {
      require(step<16 && session.advance_persistent_reclamation({},Mode::pack_short_inodes)==Reclaim::retiring,
          "owned range did not retire after pin release");
    }
  };
  const auto verify=[&](const NativeFilesystemSnapshot& view,const Bytes& first) {
    view.verify_all();
    require(view.list().size()==files,"wide short-file reclaim changed the namespace");
    for(unsigned i=0;i<files;++i)
      require(view.read(path(i),0,payload_bytes+1)==(i?payload(i):first),"wide short-file reclaim changed payload");
  };
  std::array<std::uint64_t,2> settled{};
  for(const auto mode:{Mode::logical_only,Mode::pack_short_inodes}) {
    auto io=seed->replay();
    const bool packing=mode==Mode::pack_short_inodes;
    const auto used=io->allocated_extent(source_at,room.maximum_physical_bytes);
    const auto start=io->io.live.begin()+source_at;
    const Bytes active(start,start+used);
    {
      auto session=NativeVolumeFile::resume(io,id(90),raw);
      const auto handle=session.open(path(0),{true,true,false});
      const auto old_selection=session.volume_info().selection;
      const auto old_slots=inspect_selector_slots(io->io.stable,id(90));
      require(old_slots[0]==old_selection && old_slots[1]==old_selection,"source selectors did not agree");
      FailureUnits pinned_units,selected_units;
      std::uint64_t pinned_occupied=0,retained_allocation=0;
      {
        const auto pin=session.snapshot();
        pinned_units=checked_image_units(pin,old_selection,unit);
        require(stage_compaction(session,93,mode)==Reclaim::ready &&
            session.advance_persistent_reclamation({},mode)==Reclaim::published,
            "wide owned range could not publish");
        require(std::equal(active.begin(),active.end(),io->io.live.begin()+source_at) && !io->range_reclaims,
            "wide owned range copy wrote into the selected source");
        require(session.volume_info().selection.epoch==2 && session.volume_info().selection.image_identity==id(93) &&
            session.managed_foreground()->data_layout==(packing?NativeIndexedDataLayout::packed_small_file_inodes:
                NativeIndexedDataLayout::inline_small_files),"wide owned range selected an unexpected image or layout");
        const auto new_selection=session.volume_info().selection;
        const auto new_slots=inspect_selector_slots(io->io.stable,id(90));
        require(new_slots[0]==new_selection && new_slots[1]==new_selection &&
            paired_image_start(old_selection)==source_at && paired_image_start(new_selection)==spare_at,
            "published selectors did not agree on the spare range");
        selected_units=checked_image_units(session.snapshot(),new_selection,unit);
        const auto is_allocated=[&](std::uint64_t address){return allocated_failure_unit(*io,address);};
        require(std::ranges::all_of(pinned_units,is_allocated) && std::ranges::all_of(selected_units,is_allocated),
            "published pair or pinned source has an unallocated unit");
        retained_allocation=owned_range_bytes(*io,source_at,room.maximum_physical_bytes);
        pinned_occupied=io->occupied();
        require(session.advance_persistent_reclamation({},mode)==Reclaim::pinned &&
            io->occupied()==pinned_occupied &&
            session.read(handle,0,payload_bytes+1)==payload(0) && pin.read(path(0),0,payload_bytes+1)==payload(0) && !io->range_reclaims,
            "wide owned range lost a live handle or released a pinned source");
      }
      drain(session,*io,source_at);
      session.cleanup(handle,false);session.close(handle);
      settled[packing]=io->occupied();
      require(pinned_occupied==settled[packing]+retained_allocation && retained_allocation>=pinned_units.size()*unit,
          "retirement did not release exactly the old range's allocation");
      std::cout<<"packed_reclaim_units failure_unit="<<unit<<" packed="<<packing
          <<" selected_reachable_bytes="<<selected_units.size()*unit<<" pinned_reachable_bytes="<<pinned_units.size()*unit
          <<" pinned_allocation_bytes="<<retained_allocation<<" released_while_pinned=0"
          <<" released_after_unpin_bytes="<<pinned_occupied-settled[packing]<<'\n';
    }
    const auto checked=NativeVolumeFile::inspect(io->replay(),id(90));
    verify(checked.filesystem(),payload(0));
  }
  require(settled[1]<settled[0],"wide owned-range packing did not lower settled allocation");

  auto io=seed->replay();
  Bytes latest=data(payload_bytes,871);
  {
    auto session=NativeVolumeFile::resume(io,id(90),raw);
    const auto handle=session.open(path(0),{true,true,false});
    require(session.advance_persistent_reclamation([]{return id(93);},Mode::pack_short_inodes)==Reclaim::copying,
        "wide packed stale test did not start");
    session.write(handle,0,latest);
    require(session.advance_persistent_reclamation({},Mode::pack_short_inodes)==Reclaim::retiring &&
        session.volume_info().selection.epoch==1 && !io->allocated_extent(spare_at,room.maximum_physical_bytes),
        "a stale exact packing attempt wrote or selected its copy");
    require(session.advance_persistent_reclamation({},Mode::pack_short_inodes)==Reclaim::retiring &&
        stage_compaction(session,94,Mode::pack_short_inodes)==Reclaim::ready,
        "ordinary reclaim did not resume after the stale copy");
    latest=data(payload_bytes,872);
    session.write(handle,0,latest);
    require(session.advance_persistent_reclamation({},Mode::pack_short_inodes)==Reclaim::copying &&
        stage_compaction(session,95,Mode::pack_short_inodes)==Reclaim::ready &&
        session.advance_persistent_reclamation({},Mode::pack_short_inodes)==Reclaim::published &&
        session.volume_info().selection.image_identity==id(94) &&
        session.managed_foreground()->data_layout==NativeIndexedDataLayout::inline_small_files &&
        session.read(handle,0,payload_bytes+1)==latest,"ordinary replacement did not reconcile the latest foreground write");
    session.cleanup(handle,false);session.close(handle);
    drain(session,*io,source_at);
  }
  verify(NativeVolumeFile::inspect(io->replay(),id(90)).filesystem(),latest);
  io.reset();

  std::array<unsigned,2> recovered{};
  unsigned mixed_selectors=0;
  std::size_t mixed_union_bytes=0;
  const auto selector_cut=[&](std::optional<std::size_t> cut,unsigned failure) {
    auto trial=seed->replay();
    std::size_t boundaries=0;
    {
      auto session=NativeVolumeFile::resume(trial,id(90),raw);
      require(stage_compaction(session,93,Mode::pack_short_inodes)==Reclaim::ready,
          "wide packed selector candidate did not verify");
      const auto before=trial->io.calls;
      if(cut) {
        trial->io.fail_at=before+*cut;
        trial->io.failure=failure;
      }
      try {
        const auto progress=session.advance_persistent_reclamation({},Mode::pack_short_inodes);
        if(!cut)require(progress==Reclaim::published,"wide packed selector did not publish");
      }catch(const NativeFsError&){if(!cut)throw;}
      boundaries=trial->io.calls-before;
      if(cut)require(boundaries==*cut+1,"packed selector did not stop at the scheduled interruption");
      require(!trial->range_reclaims,"selector uncertainty released an owned range");
    }
    const auto checked=NativeVolumeFile::inspect(trial->replay(),id(90));
    const auto selection=checked.info().selection;
    require((selection.epoch==1 && selection.image_identity==id(91)) ||
        (selection.epoch==2 && selection.image_identity==id(93)),
        "wide packed selector interruption selected an unrelated image");
    if(cut)++recovered[selection.epoch-1];
    else require(selection.epoch==2,"uninterrupted packed selector did not settle on the new image");
    verify(checked.filesystem(),payload(0));
    const auto slots=inspect_selector_slots(trial->io.stable,id(90));
    if(slots[0] && slots[1] && slots[0]!=slots[1]) {
      auto units=checked_image_units(checked.filesystem(),selection,unit);
      const auto winner_count=units.size();
      const auto winner_slot=*slots[0]==selection?0:1;
      auto older=trial->replay();
      older->io.unreadable_offsets[0]=winner_slot*kStoreCommitUnit;
      const auto previous=NativeVolumeFile::inspect(older,id(90));
      require(previous.info().selection==*slots[1-winner_slot],"older durable selector resolved an unrelated image");
      const auto earlier=checked_image_units(previous.filesystem(),previous.info().selection,unit);
      units.insert(earlier.begin(),earlier.end());
      require(units.size()==winner_count+earlier.size() &&
          std::ranges::all_of(units,[&](std::uint64_t address){return allocated_failure_unit(*older,address);}),
          "different durable selectors did not retain both protected image footprints");
      ++mixed_selectors;
      const auto bytes=units.size()*unit;
      require(!mixed_union_bytes || mixed_union_bytes==bytes,"different cuts retained unequal image footprints");
      mixed_union_bytes=bytes;
    }
    return boundaries;
  };
  const auto boundaries=selector_cut({},0);
  require(boundaries>=4 && boundaries<=12,"unbounded wide selector fault matrix");
  for(unsigned failure=0;failure<3;++failure)
    for(std::size_t cut=0;cut<boundaries;++cut)(void)selector_cut(cut,failure);
  require(recovered[0] && recovered[1],"selector cuts did not reach both complete images");
  require(mixed_selectors>0,"selector cuts did not retain two different durable selections");
  std::cout<<"packed_selector_units mixed_cases="<<mixed_selectors<<" reachable_union_bytes="<<mixed_union_bytes<<'\n';
  std::cout<<"packed_owned_range failure_unit="<<unit<<" files="<<files<<" inline_bytes="<<settled[0]
      <<" packed_bytes="<<settled[1]<<" latest_acknowledged_verified=1 stale_fallback=1 pinned_source=1"
      <<" selector_cuts="<<boundaries*3<<" recovered_epochs="<<recovered[0]<<','<<recovered[1]<<'\n';
}

void durable_cold_coverage() {
  if(!store_zstd_available())return;
  const StoreCompressionOptions foreground{StoreCompressionMode::fast,3,false};
  const auto backing=std::make_shared<SparseVolumeRam>(4096);
  // Keep per-extent redundancy while giving each extent its own vocabulary.
  // The real scan should save its cursor without grouping the coverage inputs.
  const auto payload=cold_test_payload(0,7717);
  auto late=cold_test_payload(99173);
  late.resize(kNativeExtentBytes);
  const auto witness=data(2*kNativeExtentBytes,811);
  const auto advice_bytes=[](const SparseVolumeRam& io) {
    return std::span(io.io.stable).subspan(kVolumeHeadBytes,kOptimizationAreaBytes);
  };
  Bytes prior;
  OptimizationColdCoverage saved;
  {
    auto session=NativeVolumeFile::create(backing,id(70),id(71),limits,foreground);
    put(session,"payload",data(payload.size(),799));
    update(session,payload);
    put(session,"witness",witness);
    put(session,"quiet",Bytes(kOptimizationGroupScanInputBytes/2));
    const auto previous=advice_bytes(*backing);
    prior.assign(previous.begin(),previous.end());
    const auto captured=session.snapshot().storage_info().generation;
    require(stage_compaction(session,72)==Reclaim::ready,"initial cold copy did not stage");
    put(session,"late",late);
    const auto replayed=session.snapshot().storage_info().generation;
    require(replayed>captured && stage_compaction(session,72)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published,"cold copy did not replay and publish");
    const auto selection=session.volume_info().selection;
    require(std::ranges::equal(advice_bytes(*backing),prior),"selector handoff wrote optional cold advice");
    release_inactive(session);
    NativeGroupMaintenance groups(session);
    NativeMaintenanceObservation observed;
    observed.physical_total=16ULL<<30;observed.physical_available=12ULL<<30;
    observed.commit_limit=32ULL<<30;observed.commit_available=24ULL<<30;
    observed.cpu_total_ticks=1000;observed.cpu_window_ms=1000;observed.valid=true;
    for(unsigned i=0;i<1200 && !groups.progress().checkpoints_published;++i) {
      ++observed.sequence;observed.captured_ms+=1000;
      require(groups.advance(observed,observed.captured_ms).phase!=NativeMaintenancePhase::failed,
          "funded group scan failed to save cold coverage");
    }
    const auto checkpoint=session.optimization_snapshot();
    require(groups.progress().checkpoints_published==1,"group scan did not publish its funded checkpoint");
    require(checkpoint.sequence==2 && checkpoint.state.settled_input_bytes==kOptimizationGroupScanInputBytes,
        "group scan checkpoint did not account for the expected input credit");
    require(checkpoint.state.group_scan.has_value(),"funded checkpoint did not save the group scan cursor");
    require(checkpoint.state.cold_coverage.has_value(),"funded checkpoint did not save cold coverage");
    require(!session.snapshot().shared_base_info().members,"group scan unexpectedly rewrote the cold coverage fixture");
    saved=*checkpoint.state.cold_coverage;
    require(saved.image==selection.image_identity && saved.selector_epoch==selection.epoch &&
        saved.minimum_checkpoint==selection.minimum_checkpoint && saved.through_generation==captured &&
        saved.through_generation<replayed && saved.zstd_version==store_zstd_version() &&
        saved.foreground_level==3,"saved cold coverage included unevaluated replayed data");
  }
  require(advice_bytes(*backing)[7]==std::byte{'7'} &&
      advice_bytes(*backing)[kStoreCommitUnit+7]==std::byte{'7'},"cold coverage capability was not mirrored");

  // A re-signed, wider hint models an old optimizer overstating coverage.
  // A valid matching hint can only skip compression, even for replayed bytes.
  enum class Advice {matching,wider,wrong_image,wrong_epoch,wrong_checkpoint,wrong_codec,wrong_policy,
      malformed,torn,mixed};
  const auto run=[&](Advice scenario,StoreCompressionOptions options) {
    auto copy=backing->replay();
    auto slots=std::span(copy->io.stable).subspan(kVolumeHeadBytes,kOptimizationAreaBytes);
    if(scenario==Advice::torn || scenario==Advice::mixed) {
      std::ranges::copy(std::span(prior).last(kStoreCommitUnit),slots.last(kStoreCommitUnit).begin());
      if(scenario==Advice::torn)slots[kStoreCommitUnit-1]^=std::byte{1};
    }else if(scenario!=Advice::matching) {
      for(unsigned i=0;i<2;++i) {
        auto bytes=slots.subspan(i*kStoreCommitUnit,kStoreCommitUnit);
        constexpr std::size_t cold=1904,digest_at=kStoreCommitUnit-32;
        const auto put_field=[&](std::size_t at,std::uint64_t value,unsigned width) {
          for(unsigned j=0;j<width;++j)bytes[cold+at+j]=static_cast<std::byte>(value>>(8*j));
        };
        put_field(32,saved.minimum_checkpoint-1,8);
        if(scenario==Advice::wrong_image)bytes[cold]^=std::byte{1};
        if(scenario==Advice::wrong_epoch)put_field(16,saved.selector_epoch+1,8);
        if(scenario==Advice::wrong_checkpoint)put_field(24,saved.minimum_checkpoint+1,8);
        if(scenario==Advice::wrong_codec)put_field(44,saved.zstd_version+1,4);
        if(scenario==Advice::wrong_policy)put_field(40,saved.policy_revision+1,4);
        if(scenario==Advice::malformed)put_field(32,saved.minimum_checkpoint,8);
        const auto digest=detail::record_digest(bytes.first(digest_at));
        std::ranges::copy(digest,bytes.begin()+digest_at);
      }
    }
    copy->io.live=copy->io.stable;
    const auto before=NativeVolumeFile::inspect(copy,id(70)).info().selection;
    Bytes observed_witness=witness;
    {
      auto session=NativeVolumeFile::resume(copy,id(70),options);
      require(session.volume_info().selection==before,"advisory interruption changed volume selection");
      const auto reopened=session.optimization_snapshot();
      if(scenario==Advice::matching)
        require(reopened.state.cold_coverage==saved,"reopen lost the selected cold coverage");
      if(scenario==Advice::malformed)
        require(!reopened.state.cold_coverage,"invalid cold generation supplied progress");
      if(scenario==Advice::torn || scenario==Advice::mixed)
        require(session.optimization_info().phase==NativeOptimizationPhase::unavailable,
            "unfunded reopen rewrote an interrupted advisory pair");
      for(unsigned seed=881;seed<895 && !session.persistent_reclamation_pending();++seed) {
        observed_witness=data(witness.size(),seed);
        const auto file=session.open("witness",{true,true,false});
        session.write(file,0,observed_witness);session.cleanup(file,false);session.close(file);
      }
      require(session.persistent_reclamation_pending(),"foreground history did not fund range rotation");
      require(stage_compaction(session,73)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published,"reopened indexed copy did not publish");
    }
    const auto recovered=NativeVolumeFile::inspect(copy,id(70));
    const auto& view=recovered.filesystem();
    view.verify_all();
    require(view.read("payload",0,static_cast<std::uint32_t>(payload.size()))==payload &&
        view.read("late",0,static_cast<std::uint32_t>(late.size()))==late &&
        view.read("witness",0,static_cast<std::uint32_t>(observed_witness.size()))==observed_witness,
        "cold hint changed independently reopened bytes");
    return view.storage_info().stored_payload_bytes;
  };
  const auto matched=run(Advice::matching,foreground);
  const auto wider=run(Advice::wider,foreground);
  require(matched<wider,"restart ignored the cutoff or failed to reconsider replayed data");
  for(const auto scenario:{Advice::wrong_image,Advice::wrong_epoch,Advice::wrong_checkpoint,Advice::wrong_codec,
      Advice::wrong_policy,Advice::malformed,Advice::torn,Advice::mixed})
    require(run(scenario,foreground)==matched,"foreign or interrupted cold hint excluded eligible data");
  auto different_level=foreground;
  different_level.zstd_level=foreground.zstd_level+1;
  require(run(Advice::wider,different_level)<wider,"changed foreground level reused a prior encoder cutoff");
  std::cout<<"cold_coverage persisted_sequence=2 captured="<<saved.through_generation
      <<" matched_stored="<<matched<<" wider_stored="<<wider
      <<" selected_data_independent=1 binding_mismatches=6 malformed_pairs=1 interrupted_pairs=2\n";
}

void screened_cold_compaction() {
  if(!store_zstd_available())return;
  const StoreCompressionOptions foreground{StoreCompressionMode::fast,1,false};
  const auto retained=cold_test_payload();
  const auto additional=cold_test_payload(130011);
  const Bytes sparse(640*1024);
  enum class Scenario {copy,noise,foreground_commit,journal_fault};
  unsigned successful=0;
  for(const auto scenario:{Scenario::copy,Scenario::noise,Scenario::foreground_commit,Scenario::journal_fault}) {
    auto io=std::make_shared<SparseVolumeRam>(4096);
    auto expected=scenario==Scenario::noise?data(retained.size(),2382):retained;
    const auto sibling=scenario==Scenario::noise?Bytes(1024*1024):additional;
    std::uint64_t old_size=0,old_writes=0,old_settlement=0,new_settlement=0,new_size=0;
    {
      auto session=NativeVolumeFile::create(io,id(70),id(71),limits,foreground);
      put(session,"payload",expected);
      put(session,"sibling",sibling);
      put(session,"sparse",sparse);
      old_size=session.snapshot().storage_info().physical_end;
      old_writes=io->io.write_bytes;
      old_settlement=session.optimization_info().settled_input_bytes.value();
      if(scenario==Scenario::copy)io->admitted_growth=3*kStoreCommitUnit;
      require(!session.persistent_reclamation_pending() && session.persistent_reclamation_pending(true),
          "append-mostly data did not qualify for a screened cold pass");
      require(session.advance_persistent_reclamation([]{return id(72);},true)==Reclaim::copying &&
          io->io.write_bytes==old_writes,"starting a compression screen wrote data");
      if(scenario==Scenario::foreground_commit) {
        expected.front()^=std::byte{1};
        const auto file=session.open("payload",{true,true,false});
        session.write(file,0,std::span(expected).first(1));session.cleanup(file,false);session.close(file);
        old_writes=io->io.write_bytes;
      }
      if(scenario==Scenario::journal_fault)io->io.fail_at=io->io.calls+1;
      bool charged_before_copy=false;
      auto progress=Reclaim::copying;
      for(unsigned step=0;step<2000 && progress==Reclaim::copying;++step) {
        progress=session.advance_persistent_reclamation({},true);
        if(!charged_before_copy &&
            io->allocated_extent(kNativeVolumeFileImageOffset+limits.maximum_physical_bytes,limits.maximum_physical_bytes)) {
          const auto funding=session.optimization_info();
          require(funding.sequence==2 && funding.settled_input_bytes &&
              *funding.settled_input_bytes>old_settlement,"candidate wrote before its durable budget charge");
          charged_before_copy=true;
        }
      }
      if(scenario==Scenario::copy) {
        require(progress==Reclaim::ready && charged_before_copy &&
            session.advance_persistent_reclamation({},true)==Reclaim::published,"funded cold candidate did not publish");
        new_size=session.snapshot().storage_info().physical_end;
        new_settlement=session.optimization_info().settled_input_bytes.value();
        require(new_size<old_size && io->io.write_bytes-old_writes<=2*(new_settlement-old_settlement),
            "cold copy failed its space benefit or exceeded its charge");
        release_inactive(session);
        require(!session.persistent_reclamation_pending(true),"successful cold copy immediately offered another pass");
        ++successful;
      }else {
        require(!charged_before_copy && session.volume_info().selection.epoch==1,
            "refused cold candidate crossed the image boundary");
        if(scenario==Scenario::journal_fault) {
          require(io->io.calls==io->io.fail_at+1,"cold screening did not stop at the scheduled journal interruption");
          require(progress==Reclaim::failed && session.optimization_info().phase==NativeOptimizationPhase::terminal,
              "journal fault did not fence further optional writes");
        }else {
          require((progress==Reclaim::idle || progress==Reclaim::retiring) &&
              io->io.write_bytes==old_writes && session.optimization_info().settled_input_bytes==old_settlement,
              "inconclusive or stale proof wrote storage");
          release_inactive(session);
          require(!session.persistent_reclamation_pending(true),"unchanged funding retried a rejected screen");
        }
      }
    }
    auto replayed=io->replay();
    {
      const auto view=NativeVolumeFile::inspect(replayed,id(70));
      const auto& files=view.filesystem();
      files.verify_all();
      require(files.read("payload",0,static_cast<std::uint32_t>(expected.size()))==expected &&
          files.read("sibling",0,static_cast<std::uint32_t>(sibling.size()))==sibling &&
          files.read("sparse",0,static_cast<std::uint32_t>(sparse.size()))==sparse,
          "screened compaction changed acknowledged file bytes");
    }
    if(scenario==Scenario::copy) {
      auto reopened=NativeVolumeFile::resume(replayed,id(70),foreground);
      require(reopened.optimization_info().settled_input_bytes==new_settlement,
          "reopening restored spent rewrite credit");
      std::cout<<"screened_cold old_image="<<old_size<<" new_image="<<new_size
          <<" input_charge="<<new_settlement-old_settlement<<" incremental_growth=1\n";
    }
  }
  std::cout<<"screened_cold published="<<successful
      <<" negative_screen=1 foreground_cancellation=1 journal_failure=1 exact_readback=4\n";
}

void managed_catalog_ranges() {
  constexpr PagedStoreLimits data_range{16ULL*1024*1024};
  constexpr auto catalog_bytes=data_range.maximum_physical_bytes/32;
  constexpr auto catalog_base=kNativeVolumeFileImageOffset+2*data_range.maximum_physical_bytes;
  constexpr PagedStoreLimits catalog_limit{catalog_bytes};
  const auto volume=id(90),native_image=id(91);
  const auto witness=data(kNativeExtentBytes,27377);
  auto current=data(kNativeExtentBytes,32393);
  Bytes first_switch_payload;
  auto io=std::make_shared<SparseVolumeRam>(4096);
  std::shared_ptr<SparseVolumeRam> before,after;
  OptimizationCatalogSelection old_selection,new_selection;
  std::uint64_t old_bytes=0,new_bytes=0;
  NativeMaintenanceObservation observed;
  observed.physical_total=16ULL<<30;observed.physical_available=12ULL<<30;
  observed.commit_limit=32ULL<<30;observed.commit_available=24ULL<<30;
  observed.cpu_total_ticks=1000;observed.cpu_window_ms=1000;observed.valid=true;
  const auto step=[&](NativeGroupMaintenance& groups) {
    ++observed.sequence;observed.captured_ms+=1000;
    require(groups.advance(observed,observed.captured_ms).phase!=NativeMaintenancePhase::failed,
        "managed catalog maintenance failed");
  };
  const auto extent=[](const SparseVolumeRam& backing,unsigned slot) {
    return backing.allocated_extent(catalog_base+slot*catalog_bytes,catalog_bytes);
  };
  const auto stable_catalog=[&](const SparseVolumeRam& backing,unsigned slot) -> std::optional<IndexedCoherenceSnapshot> {
    const auto offset=catalog_base+slot*catalog_bytes;
    const auto end=(std::min)(offset+extent(backing,slot),std::uint64_t(backing.io.stable.size()));
    if(end<=offset)return {};
    const auto stable=std::span(backing.io.stable).subspan(static_cast<std::size_t>(offset),
        static_cast<std::size_t>(end-offset));
    auto bytes=image(Bytes(stable.begin(),stable.end()),4096);
    try {
      const auto checked=PagedObjectStoreSnapshot::open(bytes,catalog_limit);
      if(checked.info().degraded_roots || checked.info().degraded_metadata)return {};
      checked.verify_all();
      return IndexedCoherenceSnapshot::open(bytes,volume,native_image,catalog_limit,checked.identity());
    }catch(const std::exception&) {return {};}
  };
  const auto verify_files=[&](const NativeFilesystemSnapshot& snapshot,const Bytes& expected) {
    snapshot.verify_all();
    require(snapshot.read("payload",0,kNativeExtentBytes)==expected &&
        snapshot.read("witness",0,kNativeExtentBytes)==witness,"catalog management changed acknowledged files");
  };
  {
    auto session=NativeVolumeFile::create(io,volume,native_image,data_range,raw);
    require(session.volume_info().selection.placement==NativeVolumePlacement::paired_file_catalog_ranges,
        "qualified managed backing did not reserve paired catalog ranges");
    put(session,"payload",current);
    put(session,"witness",witness);
    unsigned earned=0;
    const Bytes zero_credit(3*kOptimizationGroupScanInputBytes/4);
    const auto earn=[&](unsigned count) {
      for(unsigned i=0;i<count;++i)put(session,"catalog-credit-"+std::to_string(earned++),zero_credit);
    };
    earn(5);
    NativeGroupMaintenance groups(session);
    for(unsigned i=0;i<1200 && groups.pending();++i)step(groups);
    const auto initial=session.optimization_snapshot().state.catalog_selection;
    require(initial && extent(*io,0) && !extent(*io,1),"managed scanner did not create its first catalog in the reservation");
    old_selection=*initial;
    const auto initial_catalog=stable_catalog(*io,0);
    require(initial_catalog && initial_catalog->backing_identity()==old_selection.backing &&
        initial_catalog->info().generation>=old_selection.minimum_generation,
        "first selection and independently read reserved catalog differ");
    unsigned revision=0;
    const auto rotate=[&](const OptimizationCatalogSelection& prior,bool capture_cut) {
      for(unsigned edit=0;edit<50;++edit) {
        current=data(kNativeExtentBytes,41011+revision++);update(session,current);earn(3);
        for(unsigned i=0;i<1200 && groups.pending();++i) {
          step(groups);
          const auto selected=session.optimization_snapshot().state.catalog_selection;
          require(selected.has_value(),"catalog selection vanished during append or rotation");
          if(selected->backing!=prior.backing)return *selected;
          if(capture_cut && !before && extent(*io,1) && stable_catalog(*io,1)) {
            const auto count=io->range_reclaims;
            require(session.advance_persistent_reclamation({})==Reclaim::idle && io->range_reclaims==count,
                "reclamation touched an unselected candidate with a live copy pin");
            before=io->replay();
          }
        }
      }
      throw std::runtime_error("catalog rotation never published a replacement");
    };
    new_selection=rotate(old_selection,true);
    first_switch_payload=current;
    require(before && extent(*io,0) && extent(*io,1),
        "normal maintenance never reached a complete reserved replacement and selector switch");
    require(groups.progress().coherence_compactions==1 && !io->range_reclaims,
        "catalog switch unexpectedly reclaimed backing within the publication");
    auto old_catalog=stable_catalog(*before,0),new_catalog=stable_catalog(*io,1);
    require(old_catalog && new_catalog && old_catalog->backing_identity()==old_selection.backing &&
        new_catalog->backing_identity()==new_selection.backing &&
        new_catalog->info().physical_end<old_catalog->info().physical_end,
        "the two durable selections do not name different checked catalog ranges");
    old_bytes=old_catalog->info().physical_end;new_bytes=new_catalog->info().physical_end;
    after=io->replay();
    const auto occupied=io->occupied();
    require(session.advance_persistent_reclamation({})==Reclaim::retiring && !extent(*io,0) &&
        extent(*io,1) && io->occupied()<occupied && session.volume_info().selection.epoch==1,
        "old catalog range was not reclaimed independently of the filesystem image");
    verify_files(session.snapshot(),current);
    const auto reused=rotate(new_selection,false);
    const auto reused_catalog=stable_catalog(*io,0);
    require(reused.backing!=old_selection.backing && reused_catalog &&
        reused_catalog->backing_identity()==reused.backing && groups.progress().coherence_compactions==2,
        "a released range was not reused with a fresh durable backing ID");
    require(session.advance_persistent_reclamation({})==Reclaim::retiring && !extent(*io,1) && extent(*io,0),
        "the previous replacement could not be retired after reuse");
    const auto retained_catalog_bytes=extent(*io,0);
    require(stage_compaction(session,92)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published && session.volume_info().selection.epoch==2,
        "catalog reservations interfered with a data image switch");
    release_inactive(session);
    require(extent(*io,0)==retained_catalog_bytes && !extent(*io,1) &&
        !io->allocated_extent(kNativeVolumeFileImageOffset,data_range.maximum_physical_bytes),
        "data image retirement changed a separately reserved catalog range");
    verify_files(session.snapshot(),current);
  }
  const auto verify_recovery=[&](const std::shared_ptr<SparseVolumeRam>& reopened,
      const OptimizationCatalogSelection& selection,unsigned slot,std::uint64_t bytes,bool torn) {
    auto session=NativeVolumeFile::resume(reopened,volume,raw);
    if(torn) {
      require(session.optimization_info().repair_pending && session.advance_persistent_reclamation({})==Reclaim::idle &&
          extent(*reopened,0) && extent(*reopened,1),"degraded advice authorized catalog retirement");
      verify_files(session.snapshot(),first_switch_payload);
      put(session,"catalog-repair-credit",Bytes(kOptimizationAreaBytes));
      require(session.repair_budgeted_optimization_area().state.phase==NativeOptimizationPhase::ready,
          "fresh input did not repair the catalog selector pair");
    }
    require(session.optimization_snapshot().state.catalog_selection==selection && extent(*reopened,1-slot),
        "independent reopen discarded an occupied catalog before worker admission");
    NativeGroupMaintenance groups(session);
    for(unsigned i=0;i<40 && !groups.progress().coherence_catalog_bytes;++i)step(groups);
    require(groups.progress().coherence_catalog_bytes==bytes && !reopened->range_reclaims,
        "restart did not recover the exact committed catalog");
    require(session.advance_persistent_reclamation({})==Reclaim::retiring && !extent(*reopened,1-slot) &&
        extent(*reopened,slot),"restart reclaimed the wrong catalog reservation");
    verify_files(session.snapshot(),first_switch_payload);
  };
  {
    const auto damaged=before->replay();
    const auto at=kVolumeHeadBytes+kStoreCommitUnit-1;
    damaged->io.stable[at]^=std::byte{1};damaged->io.live[at]^=std::byte{1};
    verify_recovery(damaged,old_selection,0,old_bytes,true);
  }
  verify_recovery(before,old_selection,0,old_bytes,false);
  verify_recovery(after,new_selection,1,new_bytes,false);
  auto cpu=image(after->io.stable,4096);
  verify_files(NativeVolumeFile::inspect(cpu,volume).filesystem(),first_switch_payload);
  std::cout<<"managed_catalog_ranges old_bytes="<<old_bytes<<" new_bytes="<<new_bytes
      <<" preselection_reopen=1 postselection_reopen=1 staged_pin_preserved=1 torn_selector_repair=1 reused_slot=1"
      <<" independent_data_rotation=1\n";
}

void reclaimed_ranges() {
  auto io=std::make_shared<SparseVolumeRam>(4096);
  Bytes expected;
  {
    auto session=NativeVolumeFile::create(io,id(90),id(91),limits,raw);
    expected=establish_history(session);
    const auto original=io->occupied();
    rejects([&]{(void)session.begin_idle_compaction(empty(4096),id(94));},
        "file authority accepted an unrelated replacement image");
    {
      const auto old=session.snapshot();
      require(stage_compaction(session)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published,"verified range switch did not publish");
      require(session.volume_info().selection.epoch==2 && !session.volume_info().degraded &&
          !io->range_reclaims && io->occupied()>original,"source range reclaimed before selection or pin release");
      require(session.advance_persistent_reclamation({})==Reclaim::pinned &&
          old.read("payload",0,50000)==expected && !io->range_reclaims,"live old snapshot failed to pin its physical range");
      rejects([&]{(void)NativeVolumeFile::inspect(io);},"paired CPU read bypassed the exclusive live lease");
    }
    release_inactive(session);
    require(io->occupied()<original && io->range_reclaims &&
        !io->allocated_extent(kNativeVolumeFileImageOffset,limits.maximum_physical_bytes) &&
        session.snapshot().read("witness",0,1000)==witness_bytes,"retired range did not reduce total occupied bytes");
  }
  auto stable=io->replay();
  {
    const auto checked=NativeVolumeFile::inspect(stable,id(90));
    require(checked.info().selection.placement==NativeVolumePlacement::paired_file_ranges &&
        checked.filesystem().read("payload",0,50000)==expected,"independent paired CPU reopen lost bytes");
    rejects([&]{(void)NativeVolumeFile::resume(stable);},"active CPU view failed to pin the paired file");
  }
  auto linear=image(stable->io.stable,4096);
  rejects([&]{(void)NativeVolumeFile::resume(linear);},"paired volume admitted an unqualified allocator");
  require(NativeVolumeFile::inspect(linear).filesystem().read("payload",0,50000)==expected,
      "CPU inspection depended on the sparse writer");
  {
    auto second=NativeVolumeFile::resume(stable,id(90),raw);
    // Retain the same staged physical range after a late foreground edit.
    for(unsigned i=0;i<12 && !second.persistent_reclamation_pending();++i) {
      expected=data(12289,310+i);update(second,expected);
    }
    require(stage_compaction(second,94)==Reclaim::ready,"second range did not stage");
    expected=data(12289,440);update(second,expected);
    require(second.advance_persistent_reclamation({})==Reclaim::copying && second.volume_info().selection.epoch==2,
        "a foreground edit allowed stale selection");
    require(stage_compaction(second,95)==Reclaim::ready && second.advance_persistent_reclamation({})==Reclaim::published &&
        second.volume_info().selection.image_identity==id(94),
        "reconciled first range did not retain the originally staged identity");
    release_inactive(second);
    require(second.volume_info().selection.epoch==3 &&
        !stable->allocated_extent(kNativeVolumeFileImageOffset+limits.maximum_physical_bytes,limits.maximum_physical_bytes),
        "third epoch did not reclaim its inactive range");
  }
  require(NativeVolumeFile::inspect(stable).filesystem().read("payload",0,50000)==expected,
      "recycled first range lost the latest acknowledged foreground data");
}

void dense_replacement_admission() {
  constexpr auto unit=kStoreCommitUnit;
  const auto file=std::make_shared<DenseTailRam>();
  file->bytes.failure_unit=4096;
  const auto existing=data(unit,214);
  const auto added=data(2*unit,215);
  {
    auto dense=detail::DenseVolumeBacking::create(file,id(79),32*unit,16*unit);
    dense->write_exact(0,existing);
    dense->flush();
    // A later smaller provider grant replaces the earlier grant.
    dense->admit_range_write(8*unit,6*unit);
    dense->admit_range_write(8*unit,0);
    dense->write_exact(4*unit,added);
    dense->flush();
    // Keep mappings outside the priced range so its complement also needs a scan.
    for(const auto offset:{8*unit,10*unit}) {
      dense->admit_contiguous_growth(offset+unit,offset,offset+unit);
      dense->write_exact(offset,existing);
      dense->flush();
    }
    const auto eof=file->extent(),limit=file->bytes.capacity;
    const auto samples=file->growth_samples(),admissions=file->admission_calls(),writes=file->bytes.calls;
    const detail::DenseLogicalRange source{0,32*unit};
    unsigned sample_checks=0;
    const auto allow_sample=[&]{++sample_checks;return true;};
    file->bytes.capacity=eof;
    require(!dense->observe_append(source,0,6*unit,1,allow_sample) && !sample_checks &&
        file->growth_samples()==samples,"append observation sampled before finishing its allocation scan");
    require(!dense->observe_append(source,0,6*unit,2,[&]{++sample_checks;return false;}) &&
        sample_checks==1 && file->growth_samples()==samples,"deferred append observation sampled the provider");
    const auto observed=dense->observe_append(source,0,6*unit,2,allow_sample);
    const auto expected=dense->estimate_append(source,0,6*unit,2,NativeDenseProviderSpace{eof,eof});
    require(observed && expected && sample_checks==2 && file->growth_samples()==samples+1 &&
        observed->provider.file_end==eof && observed->provider.provider_file_end==eof &&
        observed->estimate.file_end_bound==expected->file_end_bound &&
        observed->estimate.minimum_retirement_bytes==3*unit &&
        observed->estimate.minimum_retirement_bytes==expected->minimum_retirement_bytes &&
        file->admission_calls()==admissions && file->bytes.calls==writes && file->extent()==eof,
        "observed append differed from the capacity estimate or changed the backing");
    file->bytes.capacity=limit;
  }
  const auto reopened=detail::DenseVolumeBacking::open(DenseTailRam::replay(*file),false);
  Bytes prior(existing.size()),latest(added.size());
  reopened->read_exact(0,prior);
  reopened->read_exact(4*unit,latest);
  require(prior==existing && latest==added,"replacement admission changed acknowledged bytes");
  std::cout<<"dense_replacement_admission fresh_growth=1 cpu_readback=exact\n";
}

void dense_placement_arithmetic() {
  namespace layout=detail::dense_placement;
  constexpr std::uint64_t bytes=65536,slots=4091,stride=4093;
  require(layout::unit==bytes && layout::slots_per_group==slots && layout::group_units==stride,
      "legacy dense placement constants changed");
  require(layout::anchor_offset(0)==0 && layout::anchor_offset(1)==bytes &&
      !layout::count_slots(2*bytes-1) && !layout::slot_end(0),
      "legacy dense anchor or empty capacity changed");
  for(std::uint64_t group=0;group<9;++group) {
    const auto start=2+group*stride,end=start+stride,payload=start+2;
    const auto prior=group*slots;
    require(layout::group_start(group)==start && layout::payload_start(group)==payload &&
        layout::payload_end(group)==end && layout::group_at(start)==group &&
        layout::group_at(end-1)==group,
        "dense group boundary or ordinal changed");
    require(layout::directory_offset(group,0)==start*bytes &&
        layout::directory_offset(group,1)==(start+1)*bytes,
        "dense directory peer byte placement changed");
    require(layout::count_slots(start*bytes)==prior && layout::count_slots((start+1)*bytes)==prior &&
        layout::count_slots(payload*bytes+bytes-1)==prior &&
        layout::count_slots(end*bytes)==prior+slots,
        "directory or partial slot counted as payload");
    require(layout::preserve_directory_tail(start*bytes)==start*bytes &&
        layout::preserve_directory_tail(start*bytes+1)==payload*bytes &&
        layout::preserve_directory_tail((start+1)*bytes)==payload*bytes &&
        layout::preserve_directory_tail(payload*bytes)==payload*bytes,
        "dense truncation split a directory pair");
    require(layout::in_payload(payload,slots,end) &&
        !layout::in_payload(start,1,end) && !layout::in_payload(payload,slots+1,end+1) &&
        !layout::in_payload(end,1,end),
        "dense allocation run crossed a group or extent");
    for(const auto count:{prior+1,prior+slots/2,prior+slots}) {
      const auto extent=layout::slot_end(count);
      require(extent==(payload+(count-prior))*bytes &&
          layout::count_slots(extent)==count && layout::count_slots(extent-1)==count-1,
          "dense slot extent is not the inverse of complete capacity");
    }
  }
  constexpr auto limit=static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
  const auto capacity=layout::count_slots(limit);
  require(capacity && layout::slot_end(capacity)<=limit &&
      layout::count_slots(layout::slot_end(capacity)-1)==capacity-1 &&
      detail::DenseVolumeBacking::payload_capacity(limit)==capacity*bytes,
      "dense placement exceeds the supported physical limit");
}

void dense_allocation() {
  constexpr auto unit=kStoreCommitUnit;
  constexpr std::uint64_t logical_limit=8ULL<<40;
  constexpr auto remote=logical_limit-4*unit;
  auto io=empty(4096);
  {
    auto dense=detail::DenseVolumeBacking::create(io,id(70),logical_limit,8*unit);
    const auto early=data(3*unit,62),late=data(337,63);
    dense->write_exact(0,early);
    dense->write_exact(remote+31,late);
    dense->flush();
    const auto occupied=io->extent();
    require(occupied==8*unit && dense->extent()==remote+unit,
        "logical gaps grew the ordinary backing");
    const auto quote=dense->estimate_append({remote,4*unit},unit,2*unit,8,
        NativeDenseProviderSpace{occupied,occupied+2*unit});
    const auto too_many=dense->estimate_append({5*unit,6*unit},0,5*unit,8,
        NativeDenseProviderSpace{occupied,occupied+2*unit});
    require(quote && quote->image_fits && !quote->file_end_bound && quote->minimum_retirement_bytes==unit &&
        too_many && too_many->image_fits && !too_many->file_end_bound && !too_many->minimum_retirement_bytes,
        "retirement shortfall ignored configured backing slots or an impossible append");
    require(dense->trailing_run_start(0,3*unit)==0 &&
        dense->trailing_run_start(unit,3*unit)==unit &&
        dense->trailing_run_start(3*unit,4*unit)==4*unit,
        "dense mapped suffix did not preserve the caller's ownership boundary");
    dense->admit_contiguous_growth(dense->extent(),remote+32,remote+33);
    rejects([&]{dense->admit_contiguous_growth(remote+2*unit,remote+unit,remote+2*unit);},
        "growth beyond the physical cap was admitted");
    const auto before_retirement=io->flushes;
    dense->reclaim_range(unit,unit);
    require(dense->allocated_extent(unit,unit)==0 && dense->allocated_extent(0,3*unit)==3*unit,
        "removing a middle slice damaged the surrounding runs");
    // Exercise allocation before the caller's flush. The retired mapping
    // must settle first, and the reused private slot must be zero-initialized.
    dense->admit_contiguous_growth(dense->extent(),5*unit,6*unit);
    dense->write_exact(5*unit+19,late);
    const auto retirement_flushes=io->flushes-before_retirement;
    dense->flush();
    const auto new_owner_flushes=io->flushes-before_retirement-retirement_flushes;
    require(io->extent()==occupied,"reuse extended an already full ordinary backing");
    Bytes actual(3*unit),range(unit);
    dense->read_exact(0,actual);
    dense->read_exact(5*unit,range);
    auto expected=early;
    std::fill_n(expected.begin()+unit,unit,std::byte{});
    Bytes replacement(unit);
    std::copy(late.begin(),late.end(),replacement.begin()+19);
    require(actual==expected && range==replacement,"dense split or partial reuse changed logical bytes");
    // Dirty data in a retained slot still needs its own leading fence before
    // either copy of the directory changes.
    dense->write_exact(0,std::span<const std::byte>(early).first(32));
    const auto before_dirty_retirement=io->flushes;
    dense->reclaim_range(5*unit,unit);
    dense->flush();
    const auto dirty_retirement_flushes=io->flushes-before_dirty_retirement;
    dense->flush();
    const auto unchanged_flushes=io->flushes-before_dirty_retirement-dirty_retirement_flushes;
    Bytes retained(3*unit);
    dense->read_exact(0,retained);
    require(retained==expected,"dirty retirement changed retained bytes");
    require(retirement_flushes==2 && new_owner_flushes==3 && dirty_retirement_flushes==3 &&
        unchanged_flushes==1,"dense retirement or new-owner fence accounting differs");
    std::cout<<"dense_retirement_flushes clean="<<retirement_flushes
        <<" new_owner="<<new_owner_flushes<<" dirty="<<dirty_retirement_flushes
        <<" unchanged="<<unchanged_flushes<<'\n';
  }
  auto recovered=detail::DenseVolumeBacking::open(image(io->stable,4096),false);
  const auto late=data(337,63);
  Bytes actual(late.size()),hole(unit);
  recovered->read_exact(remote+31,actual);
  recovered->read_exact(unit,hole);
  require(actual==late && hole==Bytes(unit),"recovered directory lost its mappings");
  rejects([&]{recovered->reclaim_range(0,unit);},"read-only dense inspection retired a range");

  // A single damaged copy is independent at both the anchor and the
  // directory. A writable reopen converges them before publishing reuse.
  auto damaged=image(io->stable,4096);
  damaged->live[0]^=std::byte{1};
  damaged->live[2*unit]^=std::byte{1};
  damaged->stable=damaged->live;
  require(detail::DenseVolumeBacking::recognizes(*damaged),"one lost anchor hid a dense backing");
  {
    auto dense=detail::DenseVolumeBacking::open(damaged,true);
    dense->read_exact(remote+31,actual);
    require(actual==late && !damaged->calls,"dense inspection changed the damaged peers");
    dense->reclaim_range(remote,unit);
    dense->write_exact(6*unit,late);
    dense->flush();
  }
  auto each=image(damaged->stable,4096);
  each->live[unit]^=std::byte{1};
  each->live[3*unit]^=std::byte{1};
  auto repaired=detail::DenseVolumeBacking::open(each,false);
  repaired->read_exact(6*unit,actual);
  require(actual==late && !each->calls,"independently recovered map did not retain repaired peers");
  each->live[2*unit]^=std::byte{1};
  rejects([&]{(void)detail::DenseVolumeBacking::open(each,false);},
      "two unusable directories were treated as reusable space");
}

void dense_divergent_directory_peers() {
  constexpr auto unit=kStoreCommitUnit;
  const auto content=data(373,663);
  const auto make=[&](std::uint64_t at) {
    auto backing=empty(4096);
    {
      auto writer=detail::DenseVolumeBacking::create(backing,id(72),4*unit,5*unit);
      writer->write_exact(at,content);
      writer->flush();
    }
    const auto opened=detail::DenseVolumeBacking::open(backing,false);
    Bytes recovered(content.size());
    opened->read_exact(at,recovered);
    require(recovered==content,"Directory peer fixture did not produce an intact map");
    return backing;
  };
  const auto first=make(0),second=make(unit);
  auto combined=image(first->stable,4096);
  // Both writers published one run at the same sequence, with different owners.
  std::copy_n(second->stable.begin()+3*unit,unit,combined->live.begin()+3*unit);
  combined->stable=combined->live;
  for(const auto writable:{false,true})
    rejects([&]{(void)detail::DenseVolumeBacking::open(combined,writable,true);},
        "Valid same-generation directory peers with different owners were admitted");
  require(!combined->calls && combined->live==combined->stable,"Divergent directory refusal changed the source");
}

// Store unchanged zero units implicitly to exercise the on-disk group stride
// with bounded RAM. The reported physical extent still includes those units.
class DenseStrideRam final:public StoreByteIo,public detail::DenseFileTailIo {
 public:
  explicit DenseStrideRam(std::uint64_t limit):limit_(limit){}
  std::size_t calls=0,cut=(std::numeric_limits<std::size_t>::max)();
  std::uint32_t failure_unit=4096;
  unsigned failure=0;
  bool hit=false;
  std::size_t flushes=0;
  mutable std::uint64_t read_bytes=0,read_calls=0;
  std::optional<DenseTailRam::FlushDamage> flush_damage;
  std::uint64_t extent() const override {return live_.extent;}
  StoreIoContract contract() const noexcept override {return {failure_unit,true,false,true};}
  void admit_write(std::uint64_t end) override {if(end>limit_)throw std::runtime_error("stride fixture capacity");}
  void flush() override {
    const auto fail=interruption();
    if(!fail || failure)stable_=live_;
    if(fail)throw std::runtime_error("stride fixture interrupted flush");
    ++flushes;
    if(flush_damage && flushes==flush_damage->after) {
      std::array<std::byte,1> changed;
      read_exact(flush_damage->offset,changed);
      changed[0]^=std::byte{1};
      write(live_,flush_damage->offset,changed);
      write(stable_,flush_damage->offset,changed);
    }
  }
  std::shared_ptr<DenseStrideRam> replay() const {
    auto output=std::make_shared<DenseStrideRam>(limit_);
    output->failure_unit=failure_unit;
    output->live_=output->stable_=stable_;
    return output;
  }
  std::optional<std::uint64_t> allocated_file_bytes(std::uint64_t expected) const override {
    return expected==extent()?std::optional{expected}:std::nullopt;
  }
  void shorten_file(std::uint64_t expected,std::uint64_t retained) override {
    if(expected!=extent() || retained>=expected || retained%kStoreCommitUnit)
      throw std::runtime_error("stride fixture truncation boundary");
    const auto fail=interruption();
    if(!fail || failure) {
      const auto end=fail && failure==2?retained+(expected-retained)/2:retained;
      shorten(live_,end);
      if(fail)shorten(stable_,(std::min)(stable_.extent,end));
    }
    if(fail)throw std::runtime_error("stride fixture interrupted truncate");
  }
  void write_exact(std::uint64_t offset,std::span<const std::byte> input) override {
    admit_write(offset+input.size());
    if(interruption()) {
      if(failure==1) {
        write(stable_,offset,input.first(input.size()/2));
      } else if(failure==2) {
        const auto begin=offset-offset%failure_unit;
        write(stable_,begin,Bytes(failure_unit));
      }
      live_=stable_;
      throw std::runtime_error("stride fixture interrupted write");
    }
    write(live_,offset,input);
  }
  void read_exact(std::uint64_t offset,std::span<std::byte> output) const override {
    if(offset>extent() || output.size()>extent()-offset)throw std::runtime_error("stride fixture read");
    read_bytes+=output.size();
    ++read_calls;
    while(!output.empty()) {
      const auto slot=offset/kStoreCommitUnit;
      const auto start=offset%kStoreCommitUnit;
      const auto count=(std::min)(output.size(),kStoreCommitUnit-start);
      const auto found=live_.pages.find(slot);
      if(found==live_.pages.end())std::fill_n(output.begin(),count,std::byte{});
      else std::copy_n(found->second->begin()+static_cast<std::ptrdiff_t>(start),count,output.begin());
      offset+=count;
      output=output.subspan(count);
    }
  }
 private:
  struct Image {
    std::uint64_t extent=0;
    std::map<std::uint64_t,std::shared_ptr<Bytes>> pages;
  };
  bool interruption() noexcept {
    if(calls++!=cut)return false;
    return hit=true;
  }
  static void shorten(Image& image,std::uint64_t end) {
    const auto slot=end/kStoreCommitUnit;
    const auto from=end%kStoreCommitUnit;
    image.pages.erase(image.pages.lower_bound(slot+(from!=0)),image.pages.end());
    if(from) {
      const auto last=image.pages.find(slot);
      if(last!=image.pages.end()) {
        if(last->second.use_count()!=1)last->second=std::make_shared<Bytes>(*last->second);
        std::fill(last->second->begin()+static_cast<std::ptrdiff_t>(from),last->second->end(),std::byte{});
      }
    }
    image.extent=end;
  }
  static void write(Image& image,std::uint64_t offset,std::span<const std::byte> input) {
    image.extent=(std::max)(image.extent,offset+input.size());
    while(!input.empty()) {
      const auto slot=offset/kStoreCommitUnit;
      const auto start=offset%kStoreCommitUnit;
      const auto count=(std::min)(input.size(),kStoreCommitUnit-start);
      const auto portion=input.first(count);
      const auto entry=image.pages.find(slot);
      if(entry!=image.pages.end() || std::any_of(portion.begin(),portion.end(),[](auto b){return b!=std::byte{};})) {
        auto& page=image.pages[slot];
        if(!page)page=std::make_shared<Bytes>(kStoreCommitUnit);
        else if(page.use_count()!=1)page=std::make_shared<Bytes>(*page);
        std::copy(portion.begin(),portion.end(),page->begin()+static_cast<std::ptrdiff_t>(start));
      }
      offset+=count;
      input=input.subspan(count);
    }
  }
  std::uint64_t limit_;
  Image live_,stable_;
};

void profile_dense_allocator_reopen() {
  constexpr std::uint64_t unit=kStoreCommitUnit,slots=4091;
  constexpr unsigned groups=4,trials=6,iterations=100;
  const auto volume=id(211);
  for(const std::uint64_t run_units:{std::uint64_t{slots},std::uint64_t{64},std::uint64_t{4}}) {
    const auto capacity=(2+groups*(2+slots))*unit;
    auto backing=std::make_shared<DenseStrideRam>(capacity);
    const auto zero=Bytes(run_units*unit);
    const auto marker=data(79,627);
    std::uint64_t logical=0;
    std::vector<std::uint64_t> last_runs;
    {
      auto writer=detail::DenseVolumeBacking::create(backing,volume,2*capacity,capacity);
      for(unsigned group=0;group<groups;++group) {
        auto remaining=slots;
        while(remaining) {
          const auto used=(std::min)(remaining,run_units);
          writer->write_exact(logical*unit,std::span(zero).first(used*unit));
          if(used==remaining) {
            writer->write_exact(logical*unit+17,marker);
            last_runs.push_back(logical*unit);
          }
          logical+=used+1;
          remaining-=used;
        }
      }
      writer->flush();
    }
    require(backing->extent()==capacity,"Directory fixture failed to fill its expected groups");
    for(unsigned trial=0;trial<trials;++trial) {
      auto observed=backing->replay();
      const auto started=std::clock();
      for(unsigned i=0;i<iterations;++i) {
        auto writer=detail::DenseVolumeBacking::open(observed,true,true);
        writer->flush();
        writer->finish_reopen();
      }
      const auto ticks=std::clock()-started;
      require(observed->calls==2*iterations && observed->flushes==2*iterations,
          "Directory profile changed clean fences or wrote backing bytes");
      const auto measured=observed->read_bytes;
      const auto reader=detail::DenseVolumeBacking::open(observed,false);
      Bytes checked(marker.size());
      for(const auto last:last_runs) {
        reader->read_exact(last+17,checked);
        require(checked==marker,"Directory oracle changed live bytes");
        if(last) {
          reader->read_exact(last-checked.size(),checked);
          require(std::ranges::all_of(checked,[](std::byte b){return b==std::byte{};}),"Directory oracle lost a hole");
        }
      }
      std::cout<<"dense_peers groups="<<groups<<" runs_per_group="<<(slots+run_units-1)/run_units
          <<" trial="<<trial<<" iterations="<<iterations<<" clock_hz="<<CLOCKS_PER_SEC
          <<" ticks="<<ticks<<" read_bytes="<<measured<<" flushes="<<observed->flushes<<" exact=1\n";
    }
  }
}

void profile_dense_reclaim_estimate(std::optional<std::uint64_t> run_budget={}) {
  constexpr auto unit=kStoreCommitUnit;
  constexpr unsigned iterations=2048,trials=5;
  const auto volume=id(212);
  const std::array zero{std::byte{0}};
  struct Layout {unsigned runs,stride;};
  constexpr std::array layouts{Layout{256,1},Layout{4096,1},Layout{65536,1},Layout{16384,8191}};
  for(const auto [run_count,stride]:layouts) {
    const auto capacity=4ULL*run_count*unit;
    auto backing=std::make_shared<DenseStrideRam>(capacity);
    {
      auto writer=detail::DenseVolumeBacking::create(backing,volume,capacity,capacity);
      for(unsigned i=0;i<run_count;++i)writer->write_exact(2ULL*(i*stride%run_count)*unit,zero);
      writer->flush();
    }
    const auto replay=backing->replay();
    const auto writer=detail::DenseVolumeBacking::open(replay,true);
    const auto bytes=writer->file_space();
    require(bytes.owned_payload_bytes==std::uint64_t{run_count}*unit,"estimate profile did not retain all runs");
    const auto initial_reads=replay->read_bytes,initial_calls=replay->calls;

    struct Sample {const char* name;unsigned first,count;};
    const std::array samples{Sample{"dominant",1,run_count-2},Sample{"middle",run_count/4,run_count/2},
        Sample{"narrow",run_count/2,1}};
    for(const auto [name,first,count]:samples) {
      const detail::DenseLogicalRange source{2ULL*first*unit,2ULL*count*unit};
      const auto append_end=source.bytes;
      const auto copy_bound=std::uint64_t{count}*unit;
      const auto full=writer->estimate_reclaim(source,append_end,copy_bound,0);
      require(full && full->source_mapped_bytes==std::uint64_t{count}*unit &&
          full->deferred_file_end_bound==bytes.file_end && full->early_file_end_bound &&
          full->early_file_end_after_release_bound==full->early_file_end_bound,
          "estimate profile disagrees with the independent allocation count");
      const auto bounded=[&](std::uint64_t visits) {
        return writer->estimate_reclaim(source,append_end,copy_bound,0,visits);
      };
      if(std::string_view(name)=="dominant")
        require(!bounded(1) && bounded(2)==full,"dominant range charged the wrong number of exterior runs");
      if(std::string_view(name)=="narrow")
        require(bounded(1)==full,"single run could not be priced with one visit");
      if(std::string_view(name)=="middle")
        require(!bounded(64) && bounded(run_count+32)==full,"large middle range ignored the run budget");
      const auto expected=run_budget?bounded(*run_budget):full;
      const auto expected_bytes=expected?expected->source_mapped_bytes:0;
      for(unsigned trial=0;trial<trials;++trial) {
        std::uint64_t total=0;
        const auto started=std::clock();
        for(unsigned i=0;i<iterations;++i) {
          const auto actual=writer->estimate_reclaim(source,append_end,copy_bound,0,run_budget);
          if(actual)total+=actual->source_mapped_bytes;
        }
        const auto ticks=std::clock()-started;
        require(total==std::uint64_t{iterations}*expected_bytes &&
            replay->read_bytes==initial_reads && replay->calls==initial_calls,
            "estimate profile changed the result or used provider I/O");
        std::cout<<"dense_estimate_profile runs="<<run_count<<" stride="<<stride<<" range="<<name<<" case_runs="<<count
            <<" trial="<<trial<<" iterations="<<iterations<<" clock_hz="<<CLOCKS_PER_SEC<<" ticks="<<ticks
            <<" selected_bytes="<<expected_bytes<<" available="<<bool(expected)<<" file_end="<<bytes.file_end
            <<" run_budget="<<run_budget.value_or(0)
            <<" provider_reads=0 provider_writes=0\n";
      }
    }
  }
}

void dense_mapped_range_accounting() {
  constexpr auto unit=kStoreCommitUnit;
  constexpr unsigned slots=160;
  constexpr auto capacity=slots*unit;
  const auto volume=id(213);
  auto backing=std::make_shared<DenseStrideRam>(capacity);
  std::array<bool,slots> owned{};
  const Bytes zeros(9*unit);
  const auto verify=[&](const detail::DenseVolumeBacking& allocator,const DenseStrideRam& io,bool writable) {
    const auto reads=io.read_bytes,calls=io.calls;
    for(unsigned first=0;first<=slots;++first) {
      require(allocator.mapped_bytes(first*unit,0)==0,"empty dense range reported allocations");
      std::uint64_t expected=0;
      for(unsigned last=first+1;last<=slots;++last) {
        expected+=owned[last-1]?unit:0;
        const auto length=(last-first)*unit;
        require(allocator.mapped_bytes(first*unit,length)==expected,"mapped dense range differs from the independent slot count");
        if(writable && length>unit) {
          const auto estimate=allocator.estimate_reclaim({first*unit,length},length,unit,0);
          require(expected?estimate && estimate->source_mapped_bytes==expected:!estimate,
              "dense estimate differs from the independent slot count");
          const auto append_end=length/2+17;
          const auto growth=length-append_end;
          const auto full=allocator.estimate_reclaim({first*unit,length},append_end,unit,growth);
          for(const auto budget:{1U,8U,64U}) {
            const auto bounded=allocator.estimate_reclaim({first*unit,length},append_end,unit,growth,budget);
            require(!bounded || bounded==full,"budgeted range estimate changed the complete result");
          }
          require(allocator.estimate_reclaim({first*unit,length},append_end,unit,growth,2*(slots+32))==full,
              "funded budget did not complete the range estimate");
        }
      }
    }
    require(io.read_bytes==reads && io.calls==calls,"dense accounting issued backing I/O");
  };
  {
    auto writer=detail::DenseVolumeBacking::create(backing,volume,capacity,capacity);
    const auto allocate=[&](unsigned first,unsigned count) {
      writer->write_exact(first*unit,std::span(zeros).first(count*unit));
      std::fill_n(owned.begin()+first,count,true);
    };
    allocate(2,7);
    allocate(11,9);
    for(unsigned slot=23;slot<slots-7;slot+=2)allocate(slot,1);
    writer->flush();
    const detail::DenseLogicalRange overlapping{unit,9*unit};
    const auto append_end=4*unit+17,growth=overlapping.bytes-append_end;
    const auto expected=writer->estimate_reclaim(overlapping,append_end,unit,growth);
    require(expected && !writer->estimate_reclaim(overlapping,append_end,unit,growth,0) &&
        !writer->estimate_reclaim(overlapping,append_end,unit,growth,1) &&
        writer->estimate_reclaim(overlapping,append_end,unit,growth,2)==expected,
        "source and deferred append did not share one run budget");
    verify(*writer,*backing,true);
    writer->reclaim_range(6*unit,11*unit);
    std::fill_n(owned.begin()+6,11,false);
    allocate(7,4);
    writer->flush();
    verify(*writer,*backing,true);
  }
  const auto reopened=backing->replay();
  const auto reader=detail::DenseVolumeBacking::open(reopened,false);
  verify(*reader,*reopened,false);
}

void dense_group_boundary() {
  constexpr auto unit=kStoreCommitUnit;
  constexpr std::uint64_t group_slots=4091;
  constexpr auto cap=(2+2+group_slots+2+1)*unit;
  const auto first=data(unit,167),second=data(unit,168);
  auto file=std::make_shared<DenseStrideRam>(cap);
  {
    auto dense=detail::DenseVolumeBacking::create(file,id(70),cap,cap);
    const Bytes zeros(unit);
    for(std::uint64_t i=0;i<group_slots-1;++i)dense->write_exact(i*unit,zeros);
    auto pair=first;
    pair.insert(pair.end(),second.begin(),second.end());
    dense->write_exact((group_slots-1)*unit,pair);
    dense->flush();
    require(file->extent()==cap,"group transition miscounted its metadata or payload");
  }
  {
    auto cloned=file->replay();
    auto dense=detail::DenseVolumeBacking::open(cloned,true,true);
    dense->flush();
    dense->finish_reopen();
    detail::DenseInteriorReclaimCursor scan({{(group_slots-2)*unit,3*unit}},3);
    std::uint64_t work=16;
    const auto quote=dense->advance_interior_reclaim(scan,work,3);
    require(quote.quote && quote.quote->retired_mapped_bytes==3*unit,"cross-group batch lost a mapped candidate");
    const auto before=cloned->calls;
    const auto batch=dense->retire_interior_batch(scan);
    require(batch.progress==NativeDenseInteriorRetirementProgress::complete && batch.retired_mapped_bytes==2*unit &&
        cloned->calls-before==4 && dense->mapped_bytes((group_slots-2)*unit,3*unit)==unit &&
        dense->mapped_bytes(group_slots*unit,unit)==unit,"retirement batch changed a second directory");
  }
  {
    auto dense=detail::DenseVolumeBacking::open(file,true);
    Bytes pair(2*unit);
    dense->read_exact((group_slots-1)*unit,pair);
    require(std::equal(first.begin(),first.end(),pair.begin()) &&
        std::equal(second.begin(),second.end(),pair.begin()+unit),"read crossed a physical directory boundary");
    dense->reclaim_range((group_slots-1)*unit,2*unit);
    dense->flush();
    dense->write_exact((group_slots+1)*unit,second);
    dense->flush();
    require(file->extent()==cap && !dense->allocated_extent((group_slots-1)*unit,2*unit),
        "cross-group retire and reuse changed its outer extent or retained a retired owner");
    require(dense->advance_tail(4*unit) && file->extent()==cap-3*unit,
        "empty outer group did not release its directory units and data suffix");
    const auto eof=file->extent(),append=dense->extent();
    const auto reads=file->read_calls,calls=file->calls;
    const detail::DenseLogicalRange region{0,cap};
    const auto directory=dense->estimate_append(region,append,append+unit,8,NativeDenseProviderSpace{eof,cap-unit});
    const auto short_slot=dense->estimate_append(region,append,append+unit,8,NativeDenseProviderSpace{eof,cap-1});
    const auto full_slot=dense->estimate_append(region,append,append+unit,8,NativeDenseProviderSpace{eof,cap});
    require(directory && directory->file_end_bound==cap && directory->minimum_retirement_bytes==unit &&
        short_slot && short_slot->file_end_bound==cap && short_slot->minimum_retirement_bytes==unit &&
        full_slot && full_slot->file_end_bound==cap && full_slot->minimum_retirement_bytes==0 &&
        file->read_calls==reads && file->calls==calls,
        "append shortfall treated a new directory or a partial data slot as reusable space");
    dense->write_exact((group_slots+2)*unit,first);
    dense->flush();
    require(file->extent()==cap,"discarded group did not rebuild durable ownership before reuse");
  }
  auto recovered=detail::DenseVolumeBacking::open(file,false);
  Bytes checked(unit);
  recovered->read_exact((group_slots+1)*unit,checked);
  require(checked==second,"reopened two-group volume could not address a reused run");
  recovered->read_exact((group_slots+2)*unit,checked);
  require(checked==first,"newly rebuilt directory did not bind its recovered data");
}

void paired_image_admission() {
  constexpr auto unit=kStoreCommitUnit;
  constexpr auto minimum_bytes=4*unit+2*4*unit;
  constexpr auto max_file=static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
  require(detail::kVolumeFileSelectorBytes==2*unit && detail::kVolumeFileAdviceOffset==2*unit &&
      detail::kVolumeFileImageOffset==4*unit && detail::kVolumeFileInitialRootBytes==2*unit &&
      detail::kVolumeFileMinimumPairedImageBytes==4*unit,
      "current volume-file control geometry changed");
  require(!detail::valid_volume_file_image_capacity(2*unit-1) &&
      detail::valid_volume_file_image_capacity(2*unit) &&
      detail::valid_volume_file_image_capacity(max_file-4*unit) &&
      !detail::valid_volume_file_image_capacity(max_file-4*unit+1),
      "fixed image-root admission or logical capacity changed");
  require(!detail::plan_paired_file_geometry(0,true) &&
      !detail::plan_paired_file_geometry(2*unit-1,true) &&
      !detail::plan_paired_file_geometry(2*unit+1,true) &&
      !detail::plan_paired_file_geometry((max_file-4*unit)/2+1,true),
      "paired image geometry accepted an invalid logical capacity");
  require(!NativeVolumeFile::paired_image_limits(0,false) &&
      !NativeVolumeFile::paired_image_limits(0,true),"an empty backing admitted paired ranges");
  require(NativeVolumeFile::paired_image_limits(minimum_bytes,false).has_value() &&
      !NativeVolumeFile::paired_image_limits(minimum_bytes,true),
      "paired capacity did not charge packed anchors and directories");
  for(const bool packed:{false,true}) {
    // Exercise both sides of catalog admission, allocation-group rollover and
    // large file limits without allocating the planned volume.
    for(const auto image_units:{4ULL,7ULL,255ULL,256ULL,257ULL,2048ULL,67108864ULL}) {
      const auto catalog_units=image_units/32>=8?image_units/32:0;
      const auto geometry=detail::plan_paired_file_geometry(image_units*unit,true);
      const auto no_catalog=detail::plan_paired_file_geometry(image_units*unit,false);
      require(geometry && no_catalog && geometry->images_end==(4+2*image_units)*unit &&
          geometry->catalog_capacity==catalog_units*unit &&
          geometry->file_end==(4+2*(image_units+catalog_units))*unit &&
          no_catalog->catalog_capacity==0 && no_catalog->file_end==geometry->images_end &&
          detail::paired_image_start(image_units*unit,1)==4*unit &&
          detail::paired_image_start(image_units*unit,2)==(4+image_units)*unit &&
          detail::paired_image_start(image_units*unit,3)==4*unit,
          "logical paired image or catalog geometry changed");
      const auto virtual_units=kNativeVolumeFileImageOffset/unit+2*(image_units+catalog_units);
      const auto directories=2*((virtual_units+4090)/4091);
      const auto backing=(virtual_units+(packed?2+directories:0))*unit;
      const auto exact=NativeVolumeFile::paired_image_limits(backing,packed);
      const auto short_backing=NativeVolumeFile::paired_image_limits(backing-1,packed);
      require(exact && exact->maximum_physical_bytes==image_units*unit &&
          (!short_backing || short_backing->maximum_physical_bytes<exact->maximum_physical_bytes),
          "paired capacity did not respect its exact physical boundary");
    }
    const auto largest=NativeVolumeFile::paired_image_limits(UINT64_MAX,packed);
    require(largest && largest->maximum_physical_bytes%unit==0 &&
        largest->maximum_physical_bytes<UINT64_MAX/2,"paired capacity overflowed the file extent");
  }
}

void dense_cross_group_moves() {
  constexpr auto unit=kStoreCommitUnit;
  constexpr std::uint64_t group_slots=4091;
  constexpr auto group_end=(4+group_slots)*unit;
  constexpr auto source=group_end+2*unit, destination=17*unit;
  constexpr auto capacity=source+2*unit;
  constexpr auto logical=(group_slots-1)*unit;
  constexpr auto quantum=4*unit;
  const auto payload=data(3*unit,6037);
  const Bytes zero(unit);
  std::uint64_t move_cuts=0,recovery_cuts=0,move_fences=0,recovery_fences=0;
  for(const auto unit_bytes:{4096U,65536U}) {
    auto seed=std::make_shared<DenseStrideRam>(capacity);
    seed->failure_unit=unit_bytes;
    {
      auto dense=detail::DenseVolumeBacking::create(seed,id(70),capacity,capacity);
      for(std::uint64_t i=0;i<group_slots-1;++i)dense->write_exact(i*unit,zero);
      dense->write_exact(logical,payload);
      dense->flush();
      dense->reclaim_range(13*unit,2*unit);
      dense->flush();
      require(dense->file_space().interior_reusable_bytes==2*unit && seed->extent()==capacity,
          "cross-group fixture did not retain an older hole and a live tail group");
      const auto forecast=dense->estimate_seal_footprint({logical,3*unit},{13*unit,2*unit},2*unit,2*unit);
      require(forecast && forecast->current_fully_packed_bytes==group_end &&
          forecast->sealed_fully_packed_bound==group_end-unit &&
          forecast->sealed_with_advice_fully_packed_bound==group_end+3*unit &&
          forecast->staging_file_bound==capacity && !forecast->staging_with_advice_file_bound,
          "seal estimate skipped the directory slots at a group boundary");
      const auto reclaim=dense->estimate_reclaim({logical,4*unit},3*unit,2*unit,unit);
      require(reclaim && reclaim->source_mapped_bytes==3*unit && reclaim->deferred_image_fits &&
          reclaim->early_image_fits && reclaim->deferred_file_end_bound==capacity && !reclaim->early_file_end_bound &&
          reclaim->early_file_end_after_release_bound==capacity,
          "reclamation estimate treated directory slots as reusable payload across groups");
      const auto copy_refused=dense->estimate_reclaim({logical,4*unit},3*unit,2*unit+1,0);
      require(copy_refused && copy_refused->early_image_fits && !copy_refused->early_file_end_bound &&
          !copy_refused->early_file_end_after_release_bound,"release estimate credited retirement before the copy could fit");
    }
    const auto verify=[&](const detail::DenseVolumeBacking& view) {
      Bytes actual(payload.size());
      view.read_exact(logical,actual);
      require(actual==payload,"cross-group transition changed acknowledged bytes");
      view.read_exact(13*unit,std::span(actual).first(2*unit));
      require(std::all_of(actual.begin(),actual.begin()+2*unit,[](auto b){return b==std::byte{};}),
          "cross-group recovery reassigned retired virtual offsets");
    };
    const auto finish=[&](const std::shared_ptr<DenseStrideRam>& trial) {
      auto durable=trial->replay();
      {
        const auto reader=detail::DenseVolumeBacking::open(durable,false);
        verify(*reader);
        require(!durable->calls,"independent cross-group inspection wrote to its source");
      }
      {
        auto writer=detail::DenseVolumeBacking::open(durable,true);
        for(unsigned i=0;writer->tail_work_pending(quantum);++i) {
          require(i<3 && writer->advance_tail(quantum),"recovered cross-group retirement did not settle");
          verify(*writer);
        }
        require(durable->extent()==group_end && !writer->file_space().interior_reusable_bytes,
            "cross-group move did not release the complete outer group");
        Bytes copied(2*unit);
        durable->read_exact(destination,copied);
        require(std::equal(copied.begin(),copied.end(),payload.begin()+unit),
            "released tail did not leave its live data in the earlier hole");
        writer->write_exact(logical+payload.size(),std::span(payload).first(unit));
        writer->flush();
      }
      auto reopened=detail::DenseVolumeBacking::open(durable->replay(),false);
      verify(*reopened);
      Bytes appended(unit);
      reopened->read_exact(logical+payload.size(),appended);
      require(std::equal(appended.begin(),appended.end(),payload.begin()),"cross-group recovery did not continue writing");
    };
    const auto pair=[&](const std::shared_ptr<DenseStrideRam>& trial) {
      auto dense=detail::DenseVolumeBacking::open(trial,true);
      try {
        require(dense->advance_tail(quantum),"cross-group move was not admitted");
        verify(*dense);
        require(dense->advance_tail(quantum) && trial->extent()==group_end,"cross-group tail did not shorten");
        return true;
      }catch(const std::runtime_error&) {
        if(!trial->hit)throw;
        rejects([&]{dense->flush();},"interrupted cross-group move admitted writes before reopen");
        verify(*dense);
        return false;
      }
    };
    auto control=seed->replay();
    require(pair(control),"cross-group control failed");
    const auto boundaries=control->calls;
    std::cout<<"dense_cross_group_control failure_unit="<<unit_bytes<<" flushes="<<control->flushes
        <<" read_bytes="<<control->read_bytes<<" read_calls="<<control->read_calls<<'\n';
    require(boundaries==21,"cross-group control missed a data, anchor, directory or length boundary");
    {
      auto repeated=control->replay();
      auto dense=detail::DenseVolumeBacking::open(repeated,true);
      dense->write_exact(logical+payload.size(),std::span(payload).first(unit));
      dense->reclaim_range(20*unit,unit);
      dense->flush();
      require(dense->advance_tail(quantum) && dense->advance_tail(quantum) && repeated->extent()==group_end,
          "settled version-2 allocation could not execute a second move");
      std::byte sequence{};
      repeated->read_exact(80,{&sequence,1});
      require(sequence==std::byte{4},"repeated cross-group relocation lost its authority sequence");
      verify(*detail::DenseVolumeBacking::open(repeated->replay(),false));
    }
    for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
      auto trial=seed->replay();
      trial->cut=cut;
      trial->failure=mode;
      require(!pair(trial),"cross-group interruption was not observed");
      finish(trial);
      ++move_cuts;
    }
    const auto refuse_at_fence=[&](const std::shared_ptr<DenseStrideRam>& image,DenseTailRam::FlushDamage damage) {
      auto trial=image->replay();
      trial->flush_damage=damage;
      {
        const auto writer=detail::DenseVolumeBacking::open(trial,true);
        bool refused=false;
        try { (void)writer->advance_tail(quantum); }
        catch(const NativeFsError& error) {
          require(error.code()==NativeFsErrorCode::storage_failure,"relocation fence lost its storage failure status");
          refused=true;
        }
        require(refused && trial->flushes==damage.after && trial->extent()==capacity,
            "relocation advanced past damaged allocation metadata");
        rejects([&]{writer->flush();},"damaged relocation left the writer usable");
        require(!writer->advance_tail(quantum),"damaged relocation exposed its old source to shortening");
        verify(*writer);
      }
      finish(trial);
    };
    using Damage=DenseTailRam::FlushDamage;
    // Both peers of each relocation stage, including damage to earlier
    // directory records during the final intent-clear fences.
    constexpr std::array<Damage,12> move_damage{{
        {3,unit+48},{4,48},{5,2*unit+48},{6,3*unit+48},{7,group_end+unit+48},
        {8,group_end+48},{8,2*unit+48},{8,unit+48},{9,48},{10,unit+48},
        {10,2*unit+48},{10,group_end+unit+48},
    }};
    for(const auto damage:move_damage) {
      refuse_at_fence(seed,damage);
      ++move_fences;
    }

    auto mixed=seed->replay();
    mixed->cut=5; // One published version-2 peer with the other still version 1.
    require(!pair(mixed),"mixed-version restart fixture did not interrupt");
    auto partial=mixed->replay();
    std::array<std::byte,80> old_anchor{},new_anchor{};
    partial->read_exact(0,old_anchor);
    partial->read_exact(unit,new_anchor);
    const auto digest=detail::record_digest(std::span(new_anchor).first(48));
    require(old_anchor[8]==std::byte{1} && new_anchor[8]==std::byte{2} &&
        std::equal(digest.begin(),digest.end(),new_anchor.begin()+48),
        "legacy readers could miss the newer format marker during upgrade");
    finish(partial);

    auto committed=seed->replay();
    committed->cut=7; // Both intent peers have settled and directories are about to change.
    require(!pair(committed),"pending recovery fixture did not interrupt");
    auto foreign=committed->replay();
    std::array<std::byte,96> directory{};
    foreign->read_exact(group_end,directory);
    directory[80]^=std::byte{1};
    const auto changed=detail::record_digest(std::span(directory).first(48),std::span(directory).subspan(80));
    std::copy(changed.begin(),changed.end(),directory.begin()+48);
    foreign->write_exact(group_end,directory);
    foreign->flush();
    rejects([&]{(void)detail::DenseVolumeBacking::open(foreign,true);},
        "a valid but unrelated directory was accepted under a relocation intent");

    auto damaged=committed->replay();
    const std::array wrong{payload[unit]^std::byte{1}};
    damaged->write_exact(destination,wrong);
    damaged->flush();
    verify(*detail::DenseVolumeBacking::open(damaged,false));
    auto lost=damaged->replay();
    lost->write_exact(source,wrong);
    lost->flush();
    rejects([&]{(void)detail::DenseVolumeBacking::open(lost,false);},"recovery accepted two damaged relocation copies");

    const auto repair=[&](const std::shared_ptr<DenseStrideRam>& trial) {
      auto dense=detail::DenseVolumeBacking::open(trial,true);
      try {
        require(dense->advance_tail(quantum) && trial->extent()==capacity,
            "intent repair tried to shorten before settling");
        return true;
      }catch(const std::runtime_error&) {
        if(!trial->hit)throw;
        verify(*dense);
        return false;
      }
    };
    auto repaired=damaged->replay();
    require(repair(repaired),"verified original did not repair its interrupted destination");
    const auto repair_boundaries=repaired->calls;
    require(repair_boundaries==15,"repair control missed durable recovery boundaries");
    for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<repair_boundaries;++cut) {
      auto trial=damaged->replay();
      trial->cut=cut;
      trial->failure=mode;
      require(!repair(trial),"cross-group recovery interruption was not observed");
      finish(trial);
      ++recovery_cuts;
    }
    constexpr std::array<Damage,3> recovery_damage{{
        {3,2*unit+48},{6,48},{8,group_end+48},
    }};
    for(const auto damage:recovery_damage) {
      refuse_at_fence(damaged,damage);
      ++recovery_fences;
    }
  }
  std::cout<<"dense_cross_group move_cuts="<<move_cuts<<" repair_cuts="<<recovery_cuts
      <<" released_bytes="<<capacity-group_end<<" continued_writes=1 legacy_transition_checked=1\n";
  std::cout<<"dense_cross_group_fences move_refused="<<move_fences<<" recovery_refused="<<recovery_fences
      <<" exact_cpu=1 subsequent_write=1\n";
}

constexpr PagedStoreLimits cross_fixture_limits{384ULL*1024*1024};
constexpr auto cross_fixture_group_end=(4+4091ULL)*kStoreCommitUnit;
constexpr auto cross_fixture_second_payload=cross_fixture_group_end+2*kStoreCommitUnit;
constexpr auto cross_fixture_payload_bytes=2U*1024*1024;

struct NativeCrossFixture {
  Bytes expected;
  NativeDenseFileSpace before,after;
  std::uint64_t peak=0;
  unsigned overwrites=0,steps=0;
};

NativeCrossFixture advance_native_cross_group(NativeFileSession& session) {
  NativeCrossFixture result;
  auto& [expected,before,after,peak,overwrites,steps]=result;
  expected=data(cross_fixture_payload_bytes,16043);
  put(session,"payload",expected);
  put(session,"witness",witness_bytes);
  auto size=session.dense_file_space().value().file_end;
  while(size<=cross_fixture_second_payload) {
    require(++overwrites<100,"bounded native write history did not reach a second group");
    for(std::size_t at=0;at<expected.size();at+=kNativeExtentBytes)
      expected[at]^=std::byte{1};
    update(session,expected);
    size=session.dense_file_space().value().file_end;
  }
  require(session.persistent_reclamation_pending(),"native history did not admit a replacement image");
  {
    const auto old=session.snapshot();
    require(stage_compaction(session)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published,"native image switch failed across groups");
    require(session.advance_persistent_reclamation({})==Reclaim::pinned &&
        old.read("payload",0,cross_fixture_payload_bytes)==expected,"old image was retired while its snapshot was pinned");
  }
  peak=session.dense_file_space().value().file_end;
  require(peak>size,"replacement image was not appended beyond the first group's history");
  for(unsigned i=0;session.persistent_reclamation_pending();++i) {
    require(i<cross_fixture_limits.maximum_physical_bytes/kStoreMaxTransactionBytes &&
        session.advance_persistent_reclamation({})==Reclaim::retiring,"native source retirement did not settle");
  }
  before=session.dense_file_space().value();
  require(before.allocated_file_bytes && before.file_end>cross_fixture_second_payload &&
      before.interior_reusable_bytes>cross_fixture_group_end/2,
      "native rotation did not release reusable holes before the selected image");
  const auto held=session.snapshot();
  while(session.persistent_reclamation_pending(true)) {
    const auto progress=session.advance_persistent_reclamation({},true);
    if(progress==Reclaim::idle)break;
    require(progress==Reclaim::retiring && ++steps<2*cross_fixture_limits.maximum_physical_bytes/kStoreMaxTransactionBytes,
        "cross-group maintenance exceeded the fixture's volume bounds");
    require(held.read("witness",0,1000)==witness_bytes,"held witness changed during cross-group retirement");
  }
  after=session.dense_file_space().value();
  require(after.file_end<cross_fixture_group_end && after.owned_payload_bytes==before.owned_payload_bytes &&
      after.allocated_file_bytes && *after.allocated_file_bytes<*before.allocated_file_bytes &&
      held.read("payload",0,cross_fixture_payload_bytes)==expected,"native cross-group retirement changed data or kept the old allocation");
  return result;
}

void append_cross_fixture_edit(NativeFileSession& writer,Bytes& expected) {
  const auto handle=writer.open("payload",{true,true,false});
  expected.front()^=std::byte{2};
  writer.write(handle,0,std::span(expected).first(1));
  writer.cleanup(handle,false);
  writer.close(handle);
  writer.flush();
}

void verify_cross_fixture(const NativeVolumeHeadView& reopened,const Bytes& expected) {
  reopened.filesystem().verify_all();
  require(reopened.info().selection.epoch==2 && reopened.filesystem().read("payload",0,cross_fixture_payload_bytes)==expected &&
      reopened.filesystem().read("witness",0,1000)==witness_bytes,"upgraded backing lost data after independent reopen");
}

void report_cross_fixture(const char* label,const NativeCrossFixture& state) {
  const auto& before=state.before;
  const auto& after=state.after;
  std::cout<<label<<" peak_eof="<<state.peak<<" before_eof="<<before.file_end<<" after_eof="<<after.file_end
      <<" before_allocation="<<*before.allocated_file_bytes<<" after_allocation="<<*after.allocated_file_bytes
      <<" overwritten="<<state.overwrites<<" steps="<<state.steps
      <<" independent_reopen=1 continued_write=1 held_reader=1 upgraded_anchors=2\n";
}

void modeled_native_dense_cross_file() {
  constexpr auto limit=cross_fixture_limits.maximum_physical_bytes;
  auto backing=std::make_shared<DenseStrideRam>(limit);
  NativeCrossFixture result;
  {
    auto session=NativeVolumeFile::create_dense(backing,limit,id(61),id(62),cross_fixture_limits,raw);
    result=advance_native_cross_group(session);
  }
  std::byte a{},b{};
  backing->read_exact(8,{&a,1});
  backing->read_exact(kStoreCommitUnit+8,{&b,1});
  require(a==std::byte{2} && b==a,"modeled native backing did not settle both upgraded anchors");
  verify_cross_fixture(NativeVolumeFile::inspect(backing->replay(),id(61)),result.expected);
  {
    auto writer=NativeVolumeFile::resume(backing,id(61),raw);
    append_cross_fixture_edit(writer,result.expected);
  }
  verify_cross_fixture(NativeVolumeFile::inspect(backing->replay(),id(61)),result.expected);
  report_cross_fixture("modeled_native_dense_cross",result);
}

void dense_directory_cuts() {
  constexpr auto unit=kStoreCommitUnit;
  const auto first=data(3*unit,99),replacement=data(1231,118);
  auto seed=empty(4096);
  {
    auto io=detail::DenseVolumeBacking::create(seed,id(70),16*unit,8*unit);
    io->write_exact(0,first);
    io->flush();
  }
  const auto exchange=[&](const std::shared_ptr<Ram>& backing) {
    auto io=detail::DenseVolumeBacking::open(backing,true);
    try {
      io->reclaim_range(unit,unit);
      io->write_exact(8*unit+54,replacement);
      io->flush();
      return true;
    } catch(const std::runtime_error&) {
      rejects([&]{io->flush();},"uncertain directory publication admitted another flush");
      return false;
    }
  };
  auto trial=image(seed->stable,4096);
  require(exchange(trial) && trial->extent()==seed->extent(),"control transaction did not reuse its range");
  const auto boundaries=trial->calls;
  require(boundaries>=10 && boundaries<32,"directory exchange did not cover its publication barriers");
  for(unsigned failure=0;failure<3;++failure) {
    for(std::size_t cut=0;cut<boundaries;++cut) {
      auto backing=image(seed->stable,4096);
      backing->fail_at=cut;
      backing->failure=failure;
      require(!exchange(backing),"directory cut was not observed");
      auto reopened=image(backing->stable,4096);
      auto reader=detail::DenseVolumeBacking::open(reopened,false);
      Bytes actual(3*unit);
      reader->read_exact(0,actual);
      require(std::equal(actual.begin(),actual.begin()+unit,first.begin()) &&
          std::equal(actual.begin()+2*unit,actual.end(),first.begin()+2*unit),
          "directory interruption lost a live extent");
      if (reader->allocated_extent(unit,unit)) {
        require(actual==first && !reader->allocated_extent(8*unit,unit),
            "old directory owner aliased reused data");
      } else {
        require(std::all_of(actual.begin()+unit,actual.begin()+2*unit,[](std::byte b){return b==std::byte{};}),
            "retired logical data remained reachable");
      }
      if (reader->allocated_extent(8*unit,unit)) {
        Bytes checked(unit),expected(unit);
        std::copy(replacement.begin(),replacement.end(),expected.begin()+54);
        reader->read_exact(8*unit,checked);
        require(checked==expected,"directory became durable before its replacement data");
      }
      require(!reopened->calls,"fault recovery wrote during CPU-only inspection");
    }
  }
  std::cout<<"dense_directory_cuts boundaries="<<boundaries<<" injected_failures="<<3*boundaries<<'\n';
}

constexpr std::array<std::size_t,4> dense_first_group_replica_digests{
    48,kStoreCommitUnit+48,2*kStoreCommitUnit+48,3*kStoreCommitUnit+48};

void dense_selected_ownership_shadow(std::uint32_t failure_unit,bool packed,unsigned population=48,
    bool budget_profile=false,bool interior_edit=false) {
  const auto physical_limit=(population>48?128ULL:64ULL)*1024*1024;
  const PagedStoreLimits image_limit{(population>48?96ULL:32ULL)*1024*1024};
  const auto backing=std::make_shared<DenseTailRam>();
  backing->bytes.failure_unit=failure_unit;
  backing->bytes.capacity=physical_limit;
  const auto volume=id(176);
  auto session=NativeVolumeFile::create_dense(backing,physical_limit,volume,id(177),image_limit,raw);
  const auto put=[&](std::string_view name,const Bytes& bytes) {
    session.create_entry(name,false);
    const auto handle=session.open(name,{true,true,false});
    session.write(handle,0,bytes);
    session.cleanup(handle,false);
    session.close(handle);
  };
  session.create_entry("Left",true);
  session.create_entry("Right",true);
  for(unsigned i=0;i<population;++i)put("Left/f"+std::to_string(100+i),data(17+i%7,500+i));
  const auto original=data(kNativeExtentBytes+4096,900);
  put("Left/payload",original);
  if(packed) {
    std::uint64_t after=0;
    for(unsigned step_index=0;;++step_index) {
      const auto step=session.advance_packed_inode_migration(after,8*kStoreCommitUnit);
      if(step.complete)break;
      require(step.scanned_through>after && step_index<population,"dense ownership migration did not advance");
      after=step.scanned_through;
    }
  }
  require(session.managed_foreground()->data_layout==(packed?NativeIndexedDataLayout::packed_small_file_inodes:
      NativeIndexedDataLayout::inline_small_files),"dense ownership fixture selected another inode layout");
  auto prior=session.snapshot();
  const auto prior_audit_start=backing->bytes.read_bytes;
  prior.verify_all();
  auto prior_full_bytes=backing->bytes.read_bytes-prior_audit_start;
  const NativeDenseOwnershipBudget ample{4096,kNativeMaxReadBytes,8*kNativeMaxReadBytes,kVolumeHeadBytes};
  const auto counters=[&] {return std::array<std::uint64_t,4>{backing->bytes.read_bytes,backing->bytes.writes,
      backing->bytes.flushes,backing->growth_samples()};};
  const auto no_changes=counters();
  auto zero=ample;zero.maximum_image_read_bytes=0;
  const auto identical=session.observe_dense_ownership_shadow(prior,prior,zero);
  require(identical && !identical->comparison.changed_objects && !identical->comparison.backing_read_bytes &&
      identical->selector_read_bytes==kVolumeHeadBytes && !identical->allocation.binding.provider_content_revision &&
      counters()==std::array<std::uint64_t,4>{no_changes[0]+kVolumeHeadBytes,no_changes[1],no_changes[2],no_changes[3]+1},
      "same selected checkpoint required more than its paired selector and provider sample");
  auto allocation_revision=identical->allocation.binding.allocation_revision;
  auto owned_bytes=identical->allocation.space.owned_payload_bytes;
  const auto mutate=[&](std::string_view operation,const auto& change,const auto& verify_prior) {
    change();
    verify_prior(prior);
    auto current=session.snapshot();
    const auto before=counters();
    auto limited=ample;limited.maximum_selector_read_bytes=kVolumeHeadBytes-1;
    require(!session.observe_dense_ownership_shadow(prior,current,limited) && counters()==before,
        "selector budget refusal did image or provider work");
    require(!session.observe_dense_ownership_shadow(prior,prior,ample) && counters()==before,
        "stale current snapshot performed ownership work");
    const auto result=session.observe_dense_ownership_shadow(prior,current,ample);
    require(result && result->comparison.changed_objects && result->comparison.backing_read_bytes &&
        result->comparison.current.image==current.identity() && result->comparison.current.generation==current.storage_info().generation &&
        result->comparison.baseline.image==prior.identity() && result->comparison.baseline.generation==prior.storage_info().generation &&
        result->source.epoch==session.volume_info().selection.epoch && result->source.image==current.identity() &&
        result->allocation.space.file_end==backing->extent() && result->allocation.provider.file_end==backing->extent() &&
        result->allocation.provider.provider_file_end==physical_limit && result->allocation.binding.allocation_revision>=allocation_revision &&
        counters()==std::array<std::uint64_t,4>{before[0]+result->comparison.backing_read_bytes+kVolumeHeadBytes,
          before[1],before[2],before[3]+1},"selected ownership comparison lost its checkpoint or allocation binding");
    require(result->allocation.space.owned_payload_bytes==owned_bytes ||
        result->allocation.binding.allocation_revision>allocation_revision,"changed allocation did not advance its local revision");
    allocation_revision=result->allocation.binding.allocation_revision;
    owned_bytes=result->allocation.space.owned_payload_bytes;
    limited=ample;limited.maximum_image_read_bytes=result->comparison.backing_read_bytes-1;
    const auto refusal=counters();
    require(!session.observe_dense_ownership_shadow(prior,current,limited) &&
        backing->bytes.read_bytes-refusal[0]<=limited.maximum_image_read_bytes && backing->bytes.writes==refusal[1] &&
        backing->bytes.flushes==refusal[2] && backing->growth_samples()==refusal[3],
        "image-read refusal sampled another provider or exceeded the budget");
    limited.maximum_image_read_bytes=result->comparison.backing_read_bytes;
    const auto retry=counters();
    const auto exact=session.observe_dense_ownership_shadow(prior,current,limited);
    require(exact && exact->comparison.backing_read_bytes==result->comparison.backing_read_bytes &&
        exact->comparison.current.roots==result->comparison.current.roots &&
        exact->comparison.changed_objects==result->comparison.changed_objects &&
        counters()==std::array<std::uint64_t,4>{retry[0]+result->comparison.backing_read_bytes+kVolumeHeadBytes,
          retry[1],retry[2],retry[3]+1},"exact image allowance did not reproduce the selected observation");
    struct BudgetTrial {unsigned quarters;bool object_cap,admitted;std::uint64_t cap,read_bytes;};
    std::vector<BudgetTrial> trials;
    if(budget_profile) {
      // Choose only from the measured earlier full audit, never the later
      // full-audit label or the completed candidate's read count.
      for(const auto quarters:{1U,2U,3U,4U})for(const bool object_cap:{false,true}) {
        auto prospective=ample;
        const auto cap=prior_full_bytes*quarters/4;
        prospective.maximum_image_read_bytes=cap;
        if(object_cap)prospective.maximum_object_work_bytes=cap;
        const auto trial_start=counters();
        const auto admitted=session.observe_dense_ownership_shadow(prior,current,prospective);
        const auto trial_end=counters();
        require(trial_end[1]==trial_start[1] && trial_end[2]==trial_start[2],"prospective ownership budget mutated storage");
        const auto read=trial_end[0]-trial_start[0];
        if(admitted)require(admitted->comparison.current.roots==result->comparison.current.roots &&
            admitted->comparison.changed_objects==result->comparison.changed_objects &&
            read==admitted->comparison.backing_read_bytes+kVolumeHeadBytes &&
            admitted->comparison.backing_read_bytes<=cap &&
            (!object_cap || admitted->comparison.object_work_bytes<=cap) && trial_end[3]==trial_start[3]+1,
            "prospective ownership budget changed an admitted result");
        else require(read<=cap && trial_end[3]==trial_start[3],"prospective refusal exceeded its read cap or sampled a provider");
        trials.push_back({quarters,object_cap,bool(admitted),cap,read});
      }
    }
    const auto full_start=counters();
    current.verify_all();
    const auto full=backing->bytes.read_bytes-full_start[0];
    const auto full_context=session.observe_dense_ownership_shadow(current,current,zero);
    require(full_context && !full_context->comparison.backing_read_bytes &&
        counters()==std::array<std::uint64_t,4>{full_start[0]+full+kVolumeHeadBytes,full_start[1],full_start[2],full_start[3]+1},
        "complete audit context did not use the same selector/provider observation");
    std::cout<<"selected_ownership population="<<population<<" unit="<<failure_unit<<" packed="<<packed<<" operation="<<operation
        <<" image_read_bytes="<<result->comparison.backing_read_bytes<<" selector_read_bytes="<<result->selector_read_bytes
        <<" full_audit_bytes="<<full<<" full_total_bytes="<<full+kVolumeHeadBytes<<" changed_objects="<<result->comparison.changed_objects<<" steps="<<result->comparison.steps
        <<" allocation_revision="<<allocation_revision<<" owned_bytes="<<result->allocation.space.owned_payload_bytes
        <<" file_end="<<result->allocation.space.file_end<<" provider_end="<<result->allocation.provider.provider_file_end<<'\n';
    require(backing->bytes.writes==before[1] && backing->bytes.flushes==before[2],"ownership observation or full audit mutated storage");
    for(const auto& trial:trials) {
      const auto fallback=trial.admitted?0:full+kVolumeHeadBytes;
      std::cout<<"ownership_budget population="<<population<<" unit="<<failure_unit<<" packed="<<packed
          <<" interior_edit="<<interior_edit<<" operation="<<operation<<" quarters="<<trial.quarters
          <<" object_cap="<<trial.object_cap<<" prior_full_bytes="<<prior_full_bytes<<" cap_bytes="<<trial.cap
          <<" admitted="<<trial.admitted<<" comparison_read_bytes="<<trial.read_bytes
          <<" fallback_read_bytes="<<fallback<<" total_read_bytes="<<trial.read_bytes+fallback
          <<" full_total_bytes="<<full+kVolumeHeadBytes<<'\n';
    }
    prior_full_bytes=full;
    prior=std::move(current);
  };
  const auto new_bytes=data(23,901);
  mutate("create",[&] {put("Left/new",new_bytes);},[&](const auto& held) {
    require(held.list("Left").size()==population+1,"earlier create snapshot changed its namespace");
  });
  require(prior.read("Left/new",0,128)==new_bytes,"selected create bytes differ");
  auto updated=original;
  const auto edit=data(3119,902);
  const auto edit_offset=interior_edit?32U:kNativeExtentBytes-19;
  std::copy(edit.begin(),edit.end(),updated.begin()+edit_offset);
  mutate("overwrite",[&] {
    const auto handle=session.open("Left/payload",{true,true,false});
    session.write(handle,edit_offset,edit);
    session.cleanup(handle,false);session.close(handle);
  },[&](const auto& held) {
    require(held.read("Left/payload",0,static_cast<std::uint32_t>(original.size()))==original,"earlier overwrite snapshot changed its bytes");
  });
  require(prior.read("Left/payload",0,static_cast<std::uint32_t>(updated.size()))==updated,"selected overwrite bytes differ");
  mutate("move",[&] {
    const auto handle=session.open("Left/new",{true,true,true});
    session.rename(handle,"Right/new");session.cleanup(handle,false);session.close(handle);
  },[&](const auto& held) {
    require(held.read("Left/new",0,128)==new_bytes && held.list("Right").empty(),"earlier move snapshot changed its namespace");
  });
  require(prior.read("Right/new",0,128)==new_bytes,"selected moved bytes differ");
  mutate("unlink",[&] {
    const auto handle=session.open("Right/new",{true,true,true});
    session.set_delete(handle,true);session.cleanup(handle,true);session.close(handle);
  },[&](const auto& held) {
    require(held.read("Right/new",0,128)==new_bytes,"earlier unlink snapshot lost its file");
  });
  require(prior.list("Right").empty(),"selected unlink retained its name");
  const auto foreign=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),volume);
  const auto foreign_start=counters();
  require(!session.observe_dense_ownership_shadow(foreign.filesystem(),prior,ample) &&
      !session.observe_dense_ownership_shadow(prior,foreign.filesystem(),ample) && counters()==foreign_start,
      "same identity from a different backing admitted ownership comparison");
  backing->bytes.capacity=backing->extent()-1;
  const auto unavailable=counters();
  require(!session.observe_dense_ownership_shadow(prior,prior,zero) &&
      counters()==std::array<std::uint64_t,4>{unavailable[0],unavailable[1],unavailable[2],unavailable[3]+1},
      "unavailable live provider supplied ownership authority or selector I/O");
  backing->bytes.capacity=physical_limit;
  backing->reported_revision=1;
  const auto known=session.observe_dense_ownership_shadow(prior,prior,zero);
  require(known && known->allocation.binding.provider_content_revision==1,"known provider revision was not returned");
  backing->before_growth_sample=[&]{++backing->reported_revision;};
  const auto changed_revision=counters();
  require(!session.observe_dense_ownership_shadow(prior,prior,zero) &&
      counters()==std::array<std::uint64_t,4>{changed_revision[0],changed_revision[1],changed_revision[2],changed_revision[3]+1},
      "changing provider revision produced an observation or selector read");
  backing->before_growth_sample={};
  const auto revised=session.observe_dense_ownership_shadow(prior,prior,zero);
  require(revised && revised->allocation.binding.provider_content_revision==2,"revised provider observation was not reestablished");
  backing->before_read=[&]{++backing->reported_revision;};
  const auto changed_during_selector=counters();
  require(!session.observe_dense_ownership_shadow(prior,prior,zero) &&
      counters()==std::array<std::uint64_t,4>{changed_during_selector[0]+kVolumeHeadBytes,changed_during_selector[1],
        changed_during_selector[2],changed_during_selector[3]+1},"post-selector provider revision change produced an observation");
  backing->before_read={};
  const auto failing_selector=counters();
  backing->bytes.maximum_read_bytes=1;
  rejects([&]{(void)session.observe_dense_ownership_shadow(prior,prior,zero);},"selector read refusal produced ownership authority");
  backing->bytes.maximum_read_bytes=(std::numeric_limits<std::size_t>::max)();
  require(backing->bytes.writes==failing_selector[1] && backing->bytes.flushes==failing_selector[2],
      "selector read refusal mutated the backing");
  require(foreign.filesystem().read("Left/payload",0,static_cast<std::uint32_t>(updated.size()))==updated &&
      foreign.filesystem().list("Right").empty(),"independent selected ownership recovery differs");
  if(population==48 && failure_unit==4096 && !packed) {
    require(stage_compaction(session,178)==Reclaim::ready && session.advance_persistent_reclamation({})==Reclaim::published,
        "ownership fixture did not publish a distinct image");
    auto rotated=session.snapshot();
    const auto rotation=counters();
    require(rotated.identity()!=prior.identity() && !session.observe_dense_ownership_shadow(prior,rotated,ample) &&
        counters()==rotation,"rotated image reused the earlier ownership observation");
    require(prior.read("Left/payload",0,static_cast<std::uint32_t>(updated.size()))==updated,
        "rotated ownership fixture lost the retained image");
    prior=std::move(rotated);
    release_inactive(session);
    require(session.observe_dense_ownership_shadow(prior,prior,zero).has_value(),"new selected image could not observe its own checkpoint");
  }
}

// Exercise the allocator authority beneath the batched fresh advisory pair.
// Both reused physical slots contain an older valid record for this volume,
// but their two logical mappings belong to different directory groups.
void deferred_advice_cross_directory(std::uint32_t failure_unit) {
  constexpr auto unit=kStoreCommitUnit;
  constexpr std::uint64_t group_slots=4091;
  constexpr auto group_end=(4+group_slots)*unit;
  constexpr auto capacity=group_end+3*unit;
  constexpr auto stale_at=(group_slots+1)*unit;
  constexpr auto tail_witness=stale_at+2*unit;
  const auto volume=id(191);
  const auto witness=data(unit,1901);
  const Bytes zero(unit);
  auto reference=empty(failure_unit);
  auto reference_writer=OptimizationStateWriter::create(reference,volume,2);
  const auto expected=reference->stable;
  OptimizationState old;
  old.profiles.push_back({1,65536,1001,100,200,1,1,500000});
  reference_writer.publish(old);
  const auto stale=reference->stable;
  require(expected.size()==2*unit && stale.size()==expected.size() && stale!=expected,
      "cross-directory advice reference did not create distinct valid peers");
  auto seed=std::make_shared<DenseStrideRam>(capacity);seed->failure_unit=failure_unit;
  {
    auto dense=detail::DenseVolumeBacking::create(seed,volume,capacity,capacity);
    for(std::uint64_t i=0;i<group_slots-1;++i) {
      const bool last=i==group_slots-2;
      // Keep the retired logical pair inside the live address space.
      dense->write_exact(last?tail_witness:(i+2)*unit,
          i==0 || last?std::span<const std::byte>(witness):std::span<const std::byte>(zero));
    }
    dense->write_exact(stale_at,stale);dense->flush();
    dense->reclaim_range(stale_at,2*unit);dense->flush();
    require(seed->extent()==capacity && !dense->mapped_bytes(0,2*unit) && !dense->mapped_bytes(stale_at,2*unit),
        "cross-directory fixture did not leave two unmapped logical slots");
    Bytes physical(2*unit);
    seed->read_exact(group_end-unit,std::span(physical).first(unit));
    seed->read_exact(group_end+2*unit,std::span(physical).last(unit));
    require(physical==stale,"cross-directory fixture lost stale physical advisory bytes");
  }
  const auto stage=[&](const std::shared_ptr<DenseStrideRam>& trial) {
    try {
      auto dense=detail::DenseVolumeBacking::open(trial,true);
      dense->admit_contiguous_growth(dense->extent(),0,2*unit);
      dense->write_exact(0,std::span(expected).first(unit));
      dense->write_exact(unit,std::span(expected).last(unit));
      dense->flush();
      return true;
    }catch(const std::exception&) {
      if(!trial->hit)throw;
      return false;
    }
  };
  const auto verify=[&](const detail::DenseVolumeBacking& dense,bool changed=false) {
    Bytes actual(2*unit);
    dense.read_exact(0,actual);
    unsigned mapped=0;
    for(unsigned slot=0;slot<2;++slot) {
      const auto bytes=dense.mapped_bytes(slot*unit,unit);
      require(!bytes || bytes==unit,"cross-directory advisory mapping split a commit unit");
      const auto part=std::span(actual).subspan(slot*unit,unit);
      if(bytes) {
        ++mapped;
        require(std::ranges::equal(part,std::span(expected).subspan(slot*unit,unit)),
            "stable directory exposed stale or torn advisory bytes");
      }else require(std::ranges::equal(part,zero),"unmapped advisory slot exposed stale physical bytes");
    }
    auto state=empty(failure_unit);state->stable=state->live=actual;
    const auto observed=read_optimization_state(*state,volume);
    if(mapped)require(observed.code==OptimizationReadCode::available && observed.sequence==1 &&
        observed.state==OptimizationState{} && observed.degraded==(mapped==1),
        "cross-directory ready or degraded advice selected old history");
    else require(observed.code!=OptimizationReadCode::available,"unmapped peer granted advice");
    dense.read_exact(stale_at,actual);
    require(std::all_of(actual.begin(),actual.end(),[](auto byte){return byte==std::byte{};}),
        "fresh advice resurrected the prior logical owner");
    Bytes first(unit),last(unit);dense.read_exact(2*unit,first);dense.read_exact(tail_witness,last);
    auto expected_first=witness;
    if(changed)expected_first.front()^=std::byte{1};
    require(first==expected_first && last==witness,"cross-directory advice changed retained user ranges");
    return mapped;
  };
  auto control=seed->replay();require(stage(control),"cross-directory advice control failed");
  const auto boundaries=control->calls;
  {
    auto dense=detail::DenseVolumeBacking::open(control->replay(),false);
    require(verify(*dense)==2,"successful batched advice did not map both peers");
    Bytes physical(2*unit);
    control->read_exact(group_end-unit,std::span(physical).first(unit));
    control->read_exact(group_end+2*unit,std::span(physical).last(unit));
    require(physical==expected,"successful batched advice did not reuse the two distinct physical groups");
  }
  std::array<unsigned,3> mapped_cuts{};
  for(std::size_t cut=0;cut<boundaries;++cut)for(unsigned failure=0;failure<3;++failure) {
    auto trial=seed->replay();trial->cut=cut;trial->failure=failure;
    require(!stage(trial) && trial->hit,"cross-directory advice missed a provider interruption");
    auto durable=trial->replay();
    unsigned mapped;
    {
      auto dense=detail::DenseVolumeBacking::open(durable,false);
      mapped=verify(*dense);++mapped_cuts[mapped];
      require(!durable->calls,"read-only cross-directory advice recovery wrote");
    }
    {
      auto writer=detail::DenseVolumeBacking::open(durable,true);
      require(verify(*writer)==mapped,"writable recovery changed selected advice ownership");
      const auto changed=witness.front()^std::byte{1};
      writer->write_exact(2*unit,{&changed,1});writer->flush();
    }
    auto reopened=detail::DenseVolumeBacking::open(durable->replay(),false);
    require(verify(*reopened,true)==mapped,"fresh cross-directory writer changed recovered advice");
  }
  require(mapped_cuts[0] && mapped_cuts[2],"cross-directory cuts did not exercise absent and complete mapping");
  // The stride provider's flush model can commit both directory writes
  // together. Independently retain one group's two prior valid records
  // while the other group is new; check both possible visibility orders.
  for(const auto directory:{2*unit,group_end}) {
    auto mixed=control->replay();Bytes earlier(2*unit);
    seed->read_exact(directory,earlier);mixed->write_exact(directory,earlier);mixed->flush();
    auto durable=mixed->replay();
    {
      auto reader=detail::DenseVolumeBacking::open(durable,false);
      require(verify(*reader)==1 && !durable->calls,"one-group visibility did not retain the exact degraded peer");
    }
    {
      auto writer=detail::DenseVolumeBacking::open(durable,true);
      require(verify(*writer)==1,"one-group writable replay changed the retained peer");
      const auto changed=witness.front()^std::byte{1};
      writer->write_exact(2*unit,{&changed,1});writer->flush();
    }
    auto checked=detail::DenseVolumeBacking::open(durable->replay(),false);
    require(verify(*checked,true)==1,"one-group visibility did not permit a fresh user write");
  }
  std::cout<<"deferred_advice_cross_directory unit="<<failure_unit<<" cut_boundaries="<<boundaries
      <<" absent="<<mapped_cuts[0]<<" one_peer="<<mapped_cuts[1]<<" both_peers="<<mapped_cuts[2]
      <<" split_controls=2 stale_reused=1 independent_exact=1 continued_write=1\n";
}

void verified_scrub_advice(std::uint32_t failure_unit) {
  constexpr PagedStoreLimits limits{32ULL*1024*1024};
  constexpr std::uint64_t capacity=96ULL*1024*1024;
  constexpr auto mode=NativeDenseAdvicePolicy::deferred_input_or_scrub;
  constexpr auto input_charge=2*kOptimizationAreaBytes,verification_charge=64*kOptimizationAreaBytes;
  constexpr std::uint64_t stamp=133800000000000000ULL;
  const auto volume=id(192),image_id=id(193);
  const auto payload=data(6U*1024*1024,1902);
  const auto append=[&](NativeFileSession& session,std::uint64_t offset,std::span<const std::byte> bytes) {
    const auto handle=session.open("payload",{true,true,false});
    require(session.write(handle,offset,bytes).bytes==bytes.size(),"verified scrub fixture write was not acknowledged");
    session.cleanup(handle,false);session.close(handle);session.flush();
  };
  const auto verify=[&](const NativeFilesystemSnapshot& value) {
    require(value.stat("payload").logical_bytes==payload.size(),"verified scrub fixture changed payload size");
    for(std::size_t offset=0;offset<payload.size();offset+=kNativeMaxReadBytes) {
      const auto count=(std::min)(payload.size()-offset,std::size_t{kNativeMaxReadBytes});
      const auto actual=value.read("payload",offset,static_cast<std::uint32_t>(count));
      require(std::ranges::equal(actual,std::span(payload).subspan(offset,count)),"verified scrub fixture changed payload bytes");
    }
  };
  const auto mapped=[&](const DenseTailRam& backing) {
    auto dense=detail::DenseVolumeBacking::open(DenseTailRam::replay(backing),false);
    return dense->mapped_bytes(kVolumeHeadBytes,kOptimizationAreaBytes);
  };
  struct Proof {OptimizationPayloadScrub cursor;std::uint64_t bytes;unsigned steps;};
  const auto collect=[&](NativeFileSession& session,const DenseTailRam& backing) {
    std::uint64_t verified=0;
    for(unsigned step=1;step<=256;++step) {
      const auto result=session.scrub_indexed_payload(stamp);
      require(result.state==PagedPayloadScrubState::checked && result.resumable,"verified scrub proof did not reach a resumable checked object");
      verified+=result.verified_record_bytes;
      if(verified>=verification_charge)return Proof{{*result.resumable,stamp},verified,step};
      const auto reads=backing.bytes.read_bytes,calls=backing.bytes.calls;
      require(!session.checkpoint_indexed_payload_scrub() && backing.bytes.read_bytes==reads && backing.bytes.calls==calls,
          "under-threshold verified scrub offer performed backing I/O");
    }
    throw std::runtime_error("verified scrub proof exceeded bounded object work");
  };
  const auto check_materialized=[&](NativeFileSession& session,const Proof& proof,std::uint64_t settlement) {
    const auto info=session.optimization_info();
    require(info.phase==NativeOptimizationPhase::ready && info.sequence==1 && info.settled_input_bytes==settlement &&
        !info.deferred_materialization && !info.deferred_scrub_funding && info.binding_attempts==1,
        "verified scrub did not retain one exact initial advisory binding");
    require(session.optimization_snapshot().state.payload_scrub==proof.cursor,
        "verified scrub initial pair did not contain its current cursor");
  };
  auto original=std::make_shared<DenseTailRam>();original->bytes.failure_unit=failure_unit;original->bytes.capacity=capacity;
  std::shared_ptr<DenseTailRam> seed;
  {
    auto session=NativeVolumeFile::create_dense(original,capacity,volume,image_id,limits,raw,NativeDispositionPolicy::aggregate,{},mode);
    require(session.optimization_info().deferred_scrub_funding,"purpose-funded reservation was not visible");
    session.create_entry("payload");
    for(std::size_t offset=0;offset<payload.size();offset+=512*1024)
      append(session,offset,std::span(payload).subspan(offset,512*1024));
    require(session.workload_info().committed_input_bytes==payload.size() && session.deferred_advice_pending() && !mapped(*original),
        "verified scrub source did not retain the funded but unmapped reservation");
    seed=DenseTailRam::replay(*original);
    const auto proof=collect(session,*original);
    require(session.checkpoint_indexed_payload_scrub(),"input-funded first pair did not merge its verified cursor");
    check_materialized(session,proof,input_charge);
  }
  const auto reopen=[&](const std::shared_ptr<DenseTailRam>& backing,NativeDenseAdvicePolicy policy=NativeDenseAdvicePolicy::deferred_input_or_scrub) {
    return NativeVolumeFile::resume(backing,volume,raw,NativeDispositionPolicy::aggregate,{},policy);
  };
  {
    auto control=DenseTailRam::replay(*seed);auto session=reopen(control,NativeDenseAdvicePolicy::deferred_funded);
    (void)collect(session,*control);
    const auto reads=control->bytes.read_bytes,calls=control->bytes.calls;
    require(!session.checkpoint_indexed_payload_scrub() && control->bytes.read_bytes==reads &&
        control->bytes.calls==calls && !mapped(*control) && !session.optimization_info().deferred_scrub_funding,
        "input-only policy accepted a purpose-funded scrub offer");
  }
  auto funded=DenseTailRam::replay(*seed);
  Proof proof{};
  std::size_t boundaries=0;
  std::uint64_t writes=0,fences=0;
  {
    auto session=reopen(funded);
    require(!session.deferred_advice_pending() && session.optimization_info().loss_input_baseline==payload.size(),
        "restarted verified scrub fixture reused historical foreground input");
    proof=collect(session,*funded);
    const auto before=funded->bytes.calls,written=funded->bytes.write_bytes,barriers=funded->bytes.flushes;
    require(session.checkpoint_indexed_payload_scrub(),"verified work did not seed an unfunded empty advice area");
    boundaries=funded->bytes.calls-before;writes=funded->bytes.write_bytes-written;fences=funded->bytes.flushes-barriers;
    check_materialized(session,proof,payload.size());
    const auto calls=funded->bytes.calls,reads=funded->bytes.read_bytes;
    require(!session.checkpoint_indexed_payload_scrub() && funded->bytes.calls==calls && funded->bytes.read_bytes==reads,
        "verified first pair reused its work receipt");
    verify(session.snapshot());
  }
  require(mapped(*funded)==kOptimizationAreaBytes,"verified scrub initial pair did not allocate both complete slots");
  {
    auto backing=DenseTailRam::replay(*funded);auto session=reopen(backing);
    check_materialized(session,proof,payload.size());
    const auto resumed=session.scrub_indexed_payload(stamp+1);
    require(resumed.state==PagedPayloadScrubState::checked && resumed.first_examined_object_id>proof.cursor.position.after,
        "fresh owner did not resume the verified initial scrub cursor");
    verify(session.snapshot());
  }
  {
    auto stale=DenseTailRam::replay(*seed);auto session=reopen(stale);
    (void)collect(session,*stale);
    const auto changed=payload.front()^std::byte{1};
    append(session,0,{&changed,1});
    const auto reads=stale->bytes.read_bytes,calls=stale->bytes.calls;
    require(!session.checkpoint_indexed_payload_scrub() && stale->bytes.read_bytes==reads && stale->bytes.calls==calls &&
        session.optimization_info().deferred_materialization && !session.optimization_info().binding_attempts,
        "stale writer generation granted initial scrub authority");
    (void)session.scrub_indexed_payload(stamp+1);
    require(!session.checkpoint_indexed_payload_scrub() && !mapped(*stale) &&
        session.snapshot().read("payload",0,1)==Bytes{changed},"stale scrub receipt or foreground mutation was reused");
  }
  {
    auto full=DenseTailRam::replay(*seed);auto session=reopen(full);
    (void)collect(session,*full);full->bytes.capacity=full->extent();
    const auto before=full->bytes.calls;
    require(!session.checkpoint_indexed_payload_scrub() && full->bytes.calls==before &&
        !session.optimization_info().deferred_materialization && session.optimization_info().binding_attempts==1,
        "full provider did not retain the failed optional verified creation");
    full->bytes.capacity=capacity;verify(session.snapshot());
  }
  unsigned absent=0,ready=0;
  for(std::size_t cut=0;cut<boundaries;++cut)for(unsigned failure=0;failure<3;++failure) {
    auto backing=DenseTailRam::replay(*seed);
    {
      auto session=reopen(backing);
      const auto checked=collect(session,*backing);
      require(checked.cursor==proof.cursor,"verified cut fixture changed its current scrub proof");
      const auto target=backing->bytes.calls+cut;
      backing->bytes.fail_at=target;backing->bytes.failure=failure;
      (void)session.checkpoint_indexed_payload_scrub();
      require(backing->bytes.calls>target && !session.optimization_info().deferred_materialization,
          "verified scrub cut did not reach its admitted provider operation");
    }
    const auto read_copy=DenseTailRam::replay(*backing);
    verify(NativeVolumeFile::inspect(read_copy,volume).filesystem());
    require(!read_copy->bytes.calls,"verified scrub read-only recovery wrote");
    const auto owned=mapped(*backing);
    auto writable=DenseTailRam::replay(*backing);auto session=reopen(writable);
    if(!owned) {
      ++absent;const auto info=session.optimization_info();
      const auto calls=writable->bytes.calls,reads=writable->bytes.read_bytes;
      require(info.deferred_materialization && info.loss_input_baseline==payload.size() &&
          !session.deferred_advice_pending() && !session.checkpoint_indexed_payload_scrub() &&
          writable->bytes.calls==calls && writable->bytes.read_bytes==reads,
          "unmapped cut reused historical verified or foreground credit");
    }else {
      ++ready;check_materialized(session,proof,payload.size());
    }
    append(session,payload.size(),std::span(payload).first(1));
    require(session.snapshot().read("payload",payload.size(),1)==Bytes{payload.front()},
        "fresh writer could not acknowledge data after verified advice interruption");
  }
  require(boundaries && absent && ready,"verified scrub cuts did not exercise absent and ready advice");
  std::cout<<"verified_scrub_advice unit="<<failure_unit<<" verified_bytes="<<proof.bytes<<" objects="<<proof.steps
      <<" input="<<payload.size()<<" written_bytes="<<writes<<" fences="<<fences<<" cut_boundaries="<<boundaries
      <<" absent_cuts="<<absent<<" ready_cuts="<<ready<<" exact_initial_cursor=1 fresh_restore=1 stale_refusal=1\n";
}

void deferred_dense_advice_policy(std::uint32_t failure_unit) {
  constexpr auto physical_limit=16ULL*1024*1024;
  constexpr PagedStoreLimits image_limit{8ULL*1024*1024};
  constexpr auto charge=2*kOptimizationAreaBytes;
  constexpr auto policy=NativeDenseAdvicePolicy::deferred_funded;
  const auto volume=id(181),image_id=id(182);
  const auto prefix=data(109,1801);
  const auto payload=data(static_cast<std::uint32_t>(charge),1802);
  const auto append=[&](NativeFileSession& session,std::uint64_t offset,std::span<const std::byte> bytes) {
    const auto handle=session.open("payload",{true,true,false});
    require(session.write(handle,offset,bytes).bytes==bytes.size(),"deferred advice foreground write was not acknowledged");
    session.cleanup(handle,false);session.close(handle);session.flush();
  };
  const auto make=[&](NativeDenseAdvicePolicy mode) {
    auto backing=std::make_shared<DenseTailRam>();
    backing->bytes.failure_unit=failure_unit;backing->bytes.capacity=physical_limit;
    auto session=NativeVolumeFile::create_dense(backing,physical_limit,volume,image_id,image_limit,raw,
        NativeDispositionPolicy::aggregate,{},mode);
    const auto info=session.optimization_info();
    if(mode==policy)require(info.deferred_materialization && info.budgeted && info.loss_input_baseline==0 &&
        !info.owned_area_bytes && info.reserved_bytes==kOptimizationAreaBytes && !info.binding_attempts,
        "unmapped advice did not retain its reserved owner and zero bootstrap credit");
    else require(info.phase==NativeOptimizationPhase::ready && info.owned_area_bytes==kOptimizationAreaBytes,
        "default eager advisory owner changed");
    session.create_entry("payload");append(session,0,prefix);
    const auto reads=backing->bytes.read_bytes,calls=backing->bytes.calls;
    require(!session.deferred_advice_pending() && !session.advance_deferred_advice() &&
        backing->bytes.read_bytes==reads && backing->bytes.calls==calls,"unfunded advice offer performed backing work");
    if(mode==policy)rejects([&]{(void)session.create_budgeted_optimization_area(empty(failure_unit));},
        "deferred reservation permitted a different advisory owner");
    require(session.snapshot().read("payload",0,128)==prefix,"small advisory policy control changed payload");
    return backing;
  };
  {
    // Exercise the zero baseline in a newly constructed owner, without a restart.
    auto fresh=std::make_shared<DenseTailRam>();
    fresh->bytes.failure_unit=failure_unit;fresh->bytes.capacity=physical_limit;
    auto session=NativeVolumeFile::create_dense(fresh,physical_limit,volume,image_id,image_limit,raw,
        NativeDispositionPolicy::aggregate,{},policy);
    session.create_entry("payload");append(session,0,std::span(payload).first(payload.size()-1));
    const auto calls=fresh->bytes.calls,reads=fresh->bytes.read_bytes;
    require(!session.deferred_advice_pending() && !session.advance_deferred_advice() &&
        fresh->bytes.calls==calls && fresh->bytes.read_bytes==reads,"fresh one-byte-short offer performed backing work");
    append(session,payload.size()-1,std::span(payload).last(1));
    require(session.deferred_advice_pending() && session.advance_deferred_advice() &&
        session.optimization_info().settled_input_bytes==charge,"new owner did not settle the exact bootstrap charge");
  }
  const auto eager=make(NativeDenseAdvicePolicy::eager);
  const auto deferred=make(policy);
  const auto mapped=[&](const DenseTailRam& backing) {
    auto copy=DenseTailRam::replay(backing);
    auto dense=detail::DenseVolumeBacking::open(copy,false);
    return dense->mapped_bytes(kVolumeHeadBytes,kOptimizationAreaBytes);
  };
  const auto eager_size=eager->extent(),deferred_size=deferred->extent();
  require(eager_size==deferred_size+kOptimizationAreaBytes && mapped(*eager)==kOptimizationAreaBytes && !mapped(*deferred),
      "deferred advice did not save exactly its unmapped allocation");
  for(const auto& backing:{eager,deferred}) {
    const auto checked=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),volume);
    require(checked.filesystem().read("payload",0,128)==prefix,"independent small advisory control lost payload");
  }
  const auto reopen=[&](const std::shared_ptr<DenseTailRam>& backing,NativeDenseAdvicePolicy mode) {
    return NativeVolumeFile::resume(backing,volume,raw,NativeDispositionPolicy::aggregate,{},mode);
  };
  {
    auto legacy=DenseTailRam::replay(*deferred);
    auto session=reopen(legacy,NativeDenseAdvicePolicy::eager);
    require(!session.optimization_info().deferred_materialization && session.optimization_info().phase==NativeOptimizationPhase::unbound &&
        !session.deferred_advice_pending() && session.snapshot().read("payload",0,128)==prefix,
        "default reader changed absent advisory compatibility");
  }
  const auto fund=[&](NativeFileSession& session) {
    require(session.optimization_info().deferred_materialization &&
        session.optimization_info().loss_input_baseline==prefix.size() && !session.deferred_advice_pending(),
        "reopen reused earlier input for an unmapped advisory area");
    append(session,prefix.size(),std::span(payload).first(payload.size()-1));
    require(!session.deferred_advice_pending(),"one-byte-short deferred advice became funded");
    append(session,prefix.size()+payload.size()-1,std::span(payload).last(1));
    require(session.deferred_advice_pending(),"fresh exact input did not fund deferred advice");
  };
  auto funded=DenseTailRam::replay(*deferred);
  std::size_t boundaries=0;
  std::uint64_t offer_reads=0,offer_writes=0,offer_fences=0;
  {
    auto session=reopen(funded,policy);fund(session);
    const auto before=funded->bytes.calls;
    const auto reads_before=funded->bytes.read_bytes,writes_before=funded->bytes.write_bytes;
    const auto fences_before=funded->bytes.flushes;
    require(session.advance_deferred_advice(),"funded dense advice did not materialize");
    boundaries=funded->bytes.calls-before;
    offer_reads=funded->bytes.read_bytes-reads_before;
    offer_writes=funded->bytes.write_bytes-writes_before;
    offer_fences=funded->bytes.flushes-fences_before;
    const auto info=session.optimization_info();
    require(boundaries && !info.deferred_materialization && info.phase==NativeOptimizationPhase::ready &&
        info.settled_input_bytes==prefix.size()+charge && info.binding_attempts==1 && info.owned_area_bytes==kOptimizationAreaBytes,
        "funded creation lost its exact conservative input settlement");
    const auto calls=funded->bytes.calls,reads=funded->bytes.read_bytes;
    require(!session.deferred_advice_pending() && !session.advance_deferred_advice() && funded->bytes.calls==calls &&
        funded->bytes.read_bytes==reads,"materialized advice offered another creation");
  }
  require(mapped(*funded)==kOptimizationAreaBytes,"both advisory slots were not allocated");
  auto expected=prefix;expected.insert(expected.end(),payload.begin(),payload.end());
  {
    auto session=reopen(DenseTailRam::replay(*funded),policy);
    require(session.optimization_info().phase==NativeOptimizationPhase::ready &&
        session.optimization_info().settled_input_bytes==prefix.size()+charge && !session.deferred_advice_pending() &&
        session.snapshot().read("payload",0,static_cast<std::uint32_t>(expected.size()))==expected,
        "mapped advice or acknowledged data changed through reopen");
  }
  {
    auto full=DenseTailRam::replay(*deferred);auto session=reopen(full,policy);fund(session);
    full->bytes.capacity=full->extent();const auto before=full->bytes.calls;
    require(!session.advance_deferred_advice() && full->bytes.calls==before && !session.deferred_advice_pending(),
        "full backing wrote optional advice or retained an immediate retry");
    full->bytes.capacity=physical_limit;
    require(session.snapshot().read("payload",0,static_cast<std::uint32_t>(expected.size()))==expected,
        "full optional advice refusal changed selected user bytes");
  }
  unsigned unmapped_cuts=0,mapped_cuts=0,ready_cuts=0,repair_cuts=0;
  for(std::size_t cut=0;cut<boundaries;++cut)for(unsigned failure=0;failure<3;++failure) {
    auto backing=DenseTailRam::replay(*deferred);
    {
      auto session=reopen(backing,policy);fund(session);
      const auto target=backing->bytes.calls+cut;
      backing->bytes.fail_at=target;backing->bytes.failure=failure;
      (void)session.advance_deferred_advice();
      require(backing->bytes.calls>target && !session.deferred_advice_pending(),"optional advice cut did not reach its exact provider operation");
    }
    const auto read_copy=DenseTailRam::replay(*backing);
    const auto recovered=NativeVolumeFile::inspect(read_copy,volume);
    require(recovered.filesystem().read("payload",0,static_cast<std::uint32_t>(expected.size()))==expected && !read_copy->bytes.calls,
        "interrupted optional advice altered committed user data");
    const auto bytes=mapped(*backing);
    auto writable=DenseTailRam::replay(*backing);auto session=reopen(writable,policy);
    if(!bytes) {
      ++unmapped_cuts;
      require(session.optimization_info().deferred_materialization && session.optimization_info().loss_input_baseline==expected.size() &&
          !session.deferred_advice_pending(),"unmapped interrupted advice reused old input after restart");
    } else {
      ++mapped_cuts;
      const auto info=session.optimization_info();
      require(!info.deferred_materialization,"partially allocated advice was treated as unmapped");
      if(info.settled_input_bytes)require(*info.settled_input_bytes==expected.size(),
          "interrupted creation recovered a different input settlement");
      ready_cuts+=info.phase==NativeOptimizationPhase::ready;
      repair_cuts+=info.repair_pending;
    }
    append(session,expected.size(),std::span(payload).first(1));
    require(session.snapshot().read("payload",expected.size(),1)==Bytes{payload.front()},
        "fresh writer could not acknowledge data after optional advice cut");
  }
  std::cout<<"deferred_dense_advice unit="<<failure_unit<<" eager_bytes="<<eager_size<<" deferred_bytes="<<deferred_size
      <<" saved_bytes="<<eager_size-deferred_size<<" funded_bytes="<<funded->extent()<<" charge="<<charge
      <<" cut_boundaries="<<boundaries<<" unmapped_cuts="<<unmapped_cuts<<" mapped_cuts="<<mapped_cuts
      <<" offer_reads="<<offer_reads<<" offer_writes="<<offer_writes<<" offer_fences="<<offer_fences
      <<" ready_cuts="<<ready_cuts<<" repair_cuts="<<repair_cuts
      <<" exact_readback=1 conservative_reopen=1\n";
}

void dense_anchor_creation_fences() {
  constexpr auto unit=kStoreCommitUnit;
  const auto original=data(unit,727);
  const auto create=[](const std::shared_ptr<DenseTailRam>& backing) {
    backing->bytes.failure_unit=4096;
    return detail::DenseVolumeBacking::create(backing,id(70),16*unit,8*unit);
  };
  const auto healthy=std::make_shared<DenseTailRam>();
  require(create(healthy)->extent()==0 && healthy->bytes.flushes==1 && healthy->bytes.writes==2,
      "healthy anchors changed empty ownership or their publication fences");
  std::cout<<"dense_anchor_creation_control flushes="<<healthy->bytes.flushes
      <<" read_bytes="<<healthy->bytes.read_bytes<<" writes="<<healthy->bytes.writes<<'\n';

  for(const auto offset:std::span(dense_first_group_replica_digests).first(2)) {
    const auto backing=std::make_shared<DenseTailRam>();
    backing->flush_damage=DenseTailRam::FlushDamage{1,offset};
    bool refused=false;
    try { (void)create(backing); }
    catch(const NativeFsError& error) {
      require(error.code()==NativeFsErrorCode::storage_failure,"anchor creation lost its storage failure status");
      refused=true;
    }
    require(refused && backing->bytes.flushes==1 && backing->bytes.writes==2,
        "dense creation accepted a damaged anchor");
    const auto durable=DenseTailRam::replay(*backing);
    require(detail::DenseVolumeBacking::open(durable,false)->extent()==0,
        "independent inspection recovered an unexpected owner from empty anchors");
    {
      const auto writer=detail::DenseVolumeBacking::open(durable,true);
      writer->write_exact(0,original);
      writer->flush();
    }
    const auto reader=detail::DenseVolumeBacking::open(DenseTailRam::replay(*durable),false);
    Bytes recovered(unit);
    reader->read_exact(0,recovered);
    require(recovered==original,"fresh writer could not use the repaired empty backing");
  }
  std::cout<<"dense_anchor_creation_fences refused=2 recovered=2\n";
}

void dense_new_allocation_fences() {
  constexpr auto unit=kStoreCommitUnit;
  const auto original=data(unit,728),added=data(unit,729);
  for(const bool initialize:{true,false}) {
    for(std::size_t i=0;i<=dense_first_group_replica_digests.size();++i) {
      const auto backing=std::make_shared<DenseTailRam>();
      backing->bytes.failure_unit=4096;
      auto writer=detail::DenseVolumeBacking::create(backing,id(70),16*unit,8*unit);
      if(!initialize) {
        writer->write_exact(0,original);
        writer->flush();
        writer->write_exact(2*unit,added);
      }
      const auto before=backing->bytes.flushes,writes=backing->bytes.writes;
      const auto reads=backing->bytes.read_bytes, calls=backing->bytes.read_calls;
      const unsigned fences=initialize?1:3;
      const bool healthy=i==dense_first_group_replica_digests.size();
      if(!healthy)
        backing->flush_damage=DenseTailRam::FlushDamage{before+fences,dense_first_group_replica_digests[i]};
      bool refused=false;
      try {
        if(initialize)writer->write_exact(0,original);
        else writer->flush();
      } catch(const NativeFsError& error) {
        require(error.code()==NativeFsErrorCode::storage_failure,"changed ownership lost its storage failure status");
        refused=true;
      }
      require(backing->bytes.flushes==before+fences,"allocation changed its flush boundary");
      if(healthy) {
        require(!refused && backing->bytes.writes==writes+(initialize?3:2),
            "healthy allocation changed its write count");
        std::cout<<"dense_publication_control initialize="<<initialize<<" flushes="<<fences
            <<" read_bytes="<<backing->bytes.read_bytes-reads<<" read_calls="<<backing->bytes.read_calls-calls
            <<" writes="<<backing->bytes.writes-writes<<'\n';
        continue;
      }
      require(refused && backing->bytes.writes==writes+2,"allocation advanced past damaged ownership metadata");
      rejects([&]{writer->flush();},"damaged allocation left the writer usable");
      writer.reset();
      const auto durable=DenseTailRam::replay(*backing);
      {
        const auto reader=detail::DenseVolumeBacking::open(durable,false);
        require(reader->extent()==(initialize?0:3*unit),"damaged metadata changed the recovered logical extent");
        if(!initialize) {
          Bytes retained(unit),newest(unit);
          reader->read_exact(0,retained);
          reader->read_exact(2*unit,newest);
          require(retained==original && newest==added,"a lost peer changed exact recovered bytes");
        }
      }
      writer=detail::DenseVolumeBacking::open(durable,true);
      writer->write_exact(4*unit,original);
      writer->flush();
      writer.reset();
      const auto reader=detail::DenseVolumeBacking::open(DenseTailRam::replay(*durable),false);
      Bytes checked(unit);
      reader->read_exact(4*unit,checked);
      require(checked==original,"new allocation did not persist after peer repair");
    }
    std::cout<<"dense_publication_fences initialize="<<initialize<<" refused="<<dense_first_group_replica_digests.size()
        <<" recovered="<<dense_first_group_replica_digests.size()<<'\n';
  }
}

void dense_claim_after_retirement_fence() {
  constexpr auto unit=kStoreCommitUnit;
  const auto original=data(2*unit,721), replacement=data(unit,722);
  for(const auto offset:dense_first_group_replica_digests) {
    const auto backing=std::make_shared<DenseTailRam>();
    backing->bytes.failure_unit=4096;
    auto writer=detail::DenseVolumeBacking::create(backing,id(70),16*unit,8*unit);
    writer->write_exact(0,original);
    writer->flush();
    writer->reclaim_range(0,unit);
    const auto before=backing->bytes.flushes, writes=backing->bytes.writes;
    const auto end=backing->extent();
    backing->flush_damage=DenseTailRam::FlushDamage{before+2,offset};
    bool refused=false;
    try { writer->write_exact(8*unit,replacement); }
    catch(const NativeFsError& error) {
      require(error.code()==NativeFsErrorCode::storage_failure,"range reuse lost its storage failure status");
      refused=true;
    }
    require(refused && backing->bytes.flushes==before+2 && backing->bytes.writes==writes+2 &&
        backing->extent()==end,"range reuse wrote past an unsettled retirement fence");
    rejects([&]{writer->flush();},"unsettled range retirement left the writer usable");
    writer.reset();
    const auto durable=DenseTailRam::replay(*backing);
    Bytes retained(unit), reused(unit);
    {
      const auto reader=detail::DenseVolumeBacking::open(durable,false);
      require(!reader->allocated_extent(0,unit) && !reader->allocated_extent(8*unit,unit),
          "independent inspection found a retired or unwritten owner");
      reader->read_exact(unit,retained);
      require(std::equal(retained.begin(),retained.end(),original.begin()+unit),
          "interrupted range reuse lost the neighboring owner");
    }
    writer=detail::DenseVolumeBacking::open(durable,true);
    writer->write_exact(8*unit,replacement);
    writer->flush();
    writer.reset();
    const auto reader=detail::DenseVolumeBacking::open(DenseTailRam::replay(*durable),false);
    reader->read_exact(8*unit,reused);
    require(reused==replacement && durable->extent()==end,
        "fresh writer could not reuse the repaired range without growing the backing");
  }
  std::cout<<"dense_retirement_claim refused="<<dense_first_group_replica_digests.size()
      <<" fresh_reuse=1 clean_retirement_fences=2\n";
}

void dense_reopen_allocation_fences(std::uint32_t failure_unit) {
  const auto seed=std::make_shared<DenseTailRam>();
  seed->bytes.failure_unit=failure_unit;
  const auto contents=data(12289,719);
  {
    auto session=NativeVolumeFile::create_dense(seed,seed->bytes.capacity,id(90),id(91),limits,raw);
    put(session,"payload",contents);
  }
  const auto healthy=DenseTailRam::replay(*seed);
  std::size_t fences=0;
  std::uint64_t reopen_reads=0,reopen_calls=0;
  {
    const auto session=NativeVolumeFile::resume(healthy,id(90),raw);
    fences=healthy->bytes.flushes;
    reopen_reads=healthy->bytes.read_bytes;
    reopen_calls=healthy->bytes.read_calls;
    require(session.snapshot().read("payload",0,50000)==contents && !healthy->bytes.writes,
        "healthy packed reopen changed acknowledged bytes or allocation");
  }
  require(fences==3,"clean packed reopen did not reuse its first backing fence");

  // The damage affects one allocator replica. Inner selectors and payloads
  // stay byte-identical through the in-memory dense run map.
  unsigned refused=0;
  for(std::size_t fence=1;fence<=fences;++fence)for(const auto offset:dense_first_group_replica_digests) {
    const auto damaged=DenseTailRam::replay(*seed);
    damaged->flush_damage=DenseTailRam::FlushDamage{fence,offset};
    try { (void)NativeVolumeFile::resume(damaged,id(90),raw); }
    catch(const NativeFsError& error) {
      require(error.code()==NativeFsErrorCode::storage_failure,"allocator fence failure lost its storage status");
      ++refused;
    }
    require(damaged->bytes.flushes>=fence && !damaged->bytes.writes &&
        damaged->bytes.stable.at(offset)!=seed->bytes.stable.at(offset),
        "packed reopen allocation damage fixture did not reach the intended fence");
    {
      const auto rescue=NativeVolumeFile::inspect(damaged,id(90));
      rescue.filesystem().verify_all();
      require(rescue.filesystem().read("payload",0,50000)==contents,
          "allocator peer loss prevented exact independent CPU recovery");
    }
    const auto repair_fences=damaged->bytes.flushes;
    const auto repaired=NativeVolumeFile::resume(damaged,id(90),raw);
    require(repaired.snapshot().read("payload",0,50000)==contents && damaged->bytes.writes &&
        damaged->bytes.stable.at(offset)==seed->bytes.stable.at(offset) && damaged->bytes.flushes-repair_fences==5,
        "fresh packed reopen did not repair the already degraded allocation");
  }
  const auto cases=fences*dense_first_group_replica_digests.size();
  std::cout<<"dense_reopen_allocation_fences failure_unit="<<failure_unit<<" fences="<<fences<<" refused="<<refused
      <<" cpu_recovered="<<cases<<" healthy_read_bytes="<<reopen_reads
      <<" healthy_read_calls="<<reopen_calls<<" healthy_writes=0\n";
  require(refused==cases,"packed reopen admitted a changed allocation checkpoint");
}

void inspect_packed_allocation_health() {
  using Health=NativePackedAllocationHealth;
  const auto payload=data(12289,719);
  const auto check=[&](const std::shared_ptr<StoreByteIo>& backing,const Ram& model,
                       std::optional<Health> health) {
    const auto prior=model.stable;
    const auto calls=model.calls;
    const auto inspected=NativeVolumeFile::inspect_recovery(backing,id(90));
    const auto& view=inspected.view;
    const auto storage=view.filesystem().storage_info();
    require(inspected.packed_allocation_health==health,"CPU inspection reported the wrong packed allocation status");
    require(!view.info().degraded && !storage.degraded_root && !storage.degraded_checkpoint &&
        view.filesystem().read("payload",0,50000)==payload,
        "packed allocation status changed selected image protection or bytes");
    require(model.calls==calls && model.stable==prior && model.live==prior,
        "CPU inspection modified the backing or issued a durability barrier");
  };
  for(const auto unit:{4096U,65536U}) {
    auto packed=empty(unit);
    {
      auto session=NativeVolumeFile::create_dense(packed,limits.maximum_physical_bytes,id(90),id(91),limits,raw);
      put(session,"payload",payload);
    }
    check(packed,*packed,Health::settled);
    for(const auto offset:dense_first_group_replica_digests) {
      auto damaged=image(packed->stable,unit);
      damaged->live.at(offset)^=std::byte{1};
      damaged->stable=damaged->live;
      check(damaged,*damaged,Health::recovery_pending);
      {
        auto session=NativeVolumeFile::resume(damaged,id(90),raw);
        require(session.snapshot().read("payload",0,50000)==payload && damaged->writes==1 &&
            damaged->stable.at(offset)==packed->stable.at(offset),
            "writable reopen did not repair the packed metadata peer");
      }
      check(damaged,*damaged,Health::settled);
    }
    auto linear=empty(unit);
    {
      auto session=NativeVolumeFile::create(linear,id(90),id(91),limits,raw);
      put(session,"payload",payload);
    }
    check(linear,*linear,std::nullopt);
    auto paired=std::make_shared<SparseVolumeRam>(unit);
    {
      auto session=NativeVolumeFile::create(paired,id(90),id(91),limits,raw);
      put(session,"payload",payload);
    }
    check(paired,paired->io,std::nullopt);
  }
  std::cout<<"cpu_packed_allocation_health settled=10 recovery_pending=8 unpacked=4 writable_repairs=8"
      <<" inspection_writes=0 inspection_flushes=0 exact_readback=1\n";
}

void paired_retirement_requires_both_selectors() {
  constexpr auto damaged_byte=kVolumeHeadBytes-33;
  for(const auto unit:{4096U,65536U})for(const bool unreadable:{false,true}) {
    auto file=std::make_shared<SparseVolumeRam>(unit);
    auto& io=file->io;
    Bytes expected;
    {
      auto session=NativeVolumeFile::create(file,id(90),id(91),limits,raw);
      expected=establish_history(session);
      require(stage_compaction(session)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published && session.inactive_image_retirement_ready(),
          "paired selector fixture did not leave an inactive range");
      if(unreadable)io.unreadable_offsets[0]=damaged_byte;
      else io.live.at(damaged_byte)^=std::byte{1};
      const auto reads=io.read_calls,writes=io.calls;
      const auto step=session.advance_persistent_reclamation_step({},NativeVolumeReclaimMode::release_backing);
      require(step.progress==Reclaim::failed && step.action==NativeVolumeReclaimAction::retire_inactive_image &&
          io.read_calls==reads+1 && io.calls==writes,"batched selector verification allowed an unconfirmed retirement");
      if(unreadable)io.unreadable_offsets[0]=Ram::no_read_fault;
      else io.live.at(damaged_byte)^=std::byte{1};
    }
    const auto recovered=NativeVolumeFile::inspect(file,id(90));
    require(recovered.info().selection.epoch==2 && recovered.filesystem().read("payload",0,50000)==expected,
        "retirement refusal altered acknowledged bytes");
  }
  std::cout<<"paired_retirement_selector_readback cases=4 reads_per_refusal=1 exact_cpu=1\n";
}

void dense_retirement_fences() {
  const auto backing=std::make_shared<DenseTailRam>();
  backing->bytes.failure_unit=4096;
  Bytes expected;
  constexpr auto directory_digest=dense_first_group_replica_digests[2];
  {
    auto session=NativeVolumeFile::create_dense(backing,backing->bytes.capacity,id(90),id(91),limits,raw);
    expected=establish_history(session);
    std::size_t before_retire=0;
    {
      const auto retained=session.snapshot();
      require(stage_compaction(session)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published &&
          session.volume_info().selection.epoch==2,"reclamation fence fixture did not switch images");
      before_retire=backing->bytes.flushes;
      const auto writes=backing->bytes.writes;
      backing->flush_damage=DenseTailRam::FlushDamage{before_retire+2,directory_digest};
      require(session.advance_persistent_reclamation({})==Reclaim::pinned &&
          backing->bytes.flushes==before_retire && backing->bytes.writes==writes &&
          retained.read("payload",0,50000)==expected,
          "retained reader did not protect its range before retirement");
    }
    const auto retired=session.advance_persistent_reclamation({});
    const auto writes=backing->bytes.writes;
    std::cout<<"dense_retirement_fences pinned=1 fence="<<backing->bytes.flushes-before_retire
        <<" refused="<<(retired==Reclaim::failed)<<"\n";
    require(backing->bytes.flushes==before_retire+2 && retired==Reclaim::failed,
        "dense range retirement accepted a damaged allocation peer");
    rejects([&]{update(session,data(expected.size(),725));},
        "a fenced allocator accepted another foreground write");
    require(backing->bytes.writes==writes,"fenced retirement wrote new payload");
  }
  const auto durable=DenseTailRam::replay(*backing);
  {
    const auto recovered=NativeVolumeFile::inspect(durable,id(90));
    recovered.filesystem().verify_all();
    require(recovered.info().selection.epoch==2 &&
        recovered.filesystem().read("payload",0,50000)==expected,
        "independent CPU reopen lost the selected image after retirement damage");
  }
  const auto changed=data(expected.size(),726);
  {
    auto session=NativeVolumeFile::resume(durable,id(90),raw);
    release_inactive(session);
    update(session,changed);
  }
  const auto checked=NativeVolumeFile::inspect(DenseTailRam::replay(*durable),id(90));
  require(checked.filesystem().read("payload",0,50000)==changed,
      "fresh allocator owner could not reuse the repaired range");
  std::cout<<"dense_retirement_recovery exact_cpu=1 subsequent_write=1\n";
}

void dense_session_reuse() {
  auto backing=empty(4096);
  Bytes expected;
  {
    auto session=NativeVolumeFile::create_dense(backing,backing->capacity,id(90),id(91),limits,raw);
    expected=establish_history(session);
    const auto original=backing->extent();
    require(original<limits.maximum_physical_bytes,"dense initial image did not pack into its file");
    {
      auto captured=session.snapshot();
      require(stage_compaction(session)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published,
          "dense session could not publish a compacted image");
      require(backing->extent()<limits.maximum_physical_bytes &&
          session.advance_persistent_reclamation({})==Reclaim::pinned &&
          captured.read("payload",0,50000)==expected,"dense storage lost the retained image or allocated a logical gap");
      rejects([&]{(void)NativeVolumeFile::inspect(backing,id(90));},"dense CPU reopen bypassed the live lease");
    }
    release_inactive(session);
  }
  auto restarted=image(backing->stable,4096);
  const auto high_water=restarted->extent();
  {
    auto session=NativeVolumeFile::resume(restarted,id(90),raw);
    for(unsigned i=0;i<12 && !session.persistent_reclamation_pending();++i) {
      expected=data(12289,698+i);
      update(session,expected);
    }
    require(stage_compaction(session,94)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published,
        "dense session could not recycle retired physical slots");
    release_inactive(session);
    require(session.volume_info().selection.epoch==3 &&
        restarted->extent()<=high_water+kStoreCommitUnit,
        "recycled dense session kept extending its ordinary backing");
  }
  auto final=image(restarted->stable,4096);
  const auto independent=NativeVolumeFile::inspect(final,id(90));
  independent.filesystem().verify_all();
  require(independent.filesystem().read("payload",0,50000)==expected &&
      independent.filesystem().read("witness",0,1000)==witness_bytes && !final->calls,
      "independent dense reopen lost acknowledged data");
}

void dense_compaction_admits_exact_target() {
  const auto run=[](std::uint64_t capacity,bool admitted) {
    auto file=std::make_shared<DenseTailRam>();
    file->bytes.failure_unit=4096;
    Bytes expected;
    {
      auto session=NativeVolumeFile::create_dense(file,capacity,id(81),id(82),limits,raw);
      expected=data(2*kNativeExtentBytes+19,701);
      put(session,"payload",expected);
      put(session,"witness",witness_bytes);
      for(unsigned i=0;i<8 && !session.persistent_reclamation_pending();++i) {
        expected=data(expected.size(),703+i);
        update(session,expected);
      }
      require(session.persistent_reclamation_pending(),"dense growth check fixture lacks obsolete records");
    }

    std::uint64_t before=0,published=0;
    {
      auto session=NativeVolumeFile::resume(file,id(81),raw);
      before=session.dense_file_space().value().file_end;
      std::optional<NativeFilesystemSnapshot> held(session.snapshot());
      const auto calls=file->bytes.calls;
      const auto prepared=stage_compaction(session,83);
      if(admitted) {
        require(prepared==Reclaim::ready && session.advance_persistent_reclamation({})==Reclaim::published &&
            session.volume_info().selection.epoch==2,"exact dense target capacity declined a fitting copy");
        published=session.dense_file_space().value().file_end;
        require(session.advance_persistent_reclamation({})==Reclaim::pinned,"dense copy released a retained reader");
      }else {
        require(prepared==Reclaim::failed && file->bytes.calls==calls &&
            session.dense_file_space().value().file_end==before && session.volume_info().selection.epoch==1,
            "dense target capacity refusal wrote or changed the selected image");
      }
      require(held->read("payload",0,static_cast<std::uint32_t>(expected.size()))==expected,
          "dense target admission changed the retained payload");
      held.reset();
      release_inactive(session);
    }
    const auto reopened=NativeVolumeFile::inspect(DenseTailRam::replay(*file),id(81));
    reopened.filesystem().verify_all();
    require(reopened.info().selection.epoch==(admitted?2:1) &&
        reopened.filesystem().read("payload",0,static_cast<std::uint32_t>(expected.size()))==expected &&
        reopened.filesystem().read("witness",0,1000)==witness_bytes,"dense target admission changed acknowledged files");
    return std::pair{before,published};
  };
  const auto [source,peak]=run(limits.maximum_physical_bytes,true);
  require(peak>source+kStoreCommitUnit,"dense capacity control needs more than one target unit");
  require(run(peak-kStoreCommitUnit,false).first==source &&
      run(peak,true)==std::pair{source,peak},"dense capacity controls changed the copied image geometry");
}

void dense_mixed_reuse() {
  using Mode=NativeVolumeReclaimMode;
  constexpr std::size_t offset=2*kNativeExtentBytes+19;
  constexpr unsigned cycles=6;
  for(const auto unit:{4096U,65536U}) {
    auto backing=std::make_shared<DenseTailRam>();
    backing->bytes.failure_unit=unit;
    auto expected=data(17,601);
    std::uint64_t current_inode=0;
    std::optional<NativeDenseFileSpace> previous_settled;
    {
      auto session=NativeVolumeFile::create_dense(backing,backing->bytes.capacity,id(81),id(82),limits,raw);
      put(session,"payload",expected);
      put(session,"witness",witness_bytes);
      current_inode=session.snapshot().stat("payload").inode;
    }
    for(unsigned cycle=0;cycle<cycles;++cycle) {
      std::uint64_t before_owned=0,staged_owned=0,settled_owned=0,settled_eof=0;
      std::uint64_t staged_eof=0,source_mapped=0,retire_reads=0,retire_writes=0,retire_flushes=0;
      std::uint64_t maximum_retire_reads=0,maximum_retire_writes=0;
      unsigned retire_steps=0;
      const auto retained=cycle%2==0;
      Bytes changed(offset+97);
      {
        auto session=NativeVolumeFile::resume(backing,id(81),raw);
        std::optional<NativeFilesystemSnapshot> old(session.snapshot());
        session.create_entry("next");
        const auto next=session.open("next",{true,true,true});
        const auto first=data(61,702+cycle);
        const auto suffix=data(13,810+cycle);
        session.write(next,offset,first);
        session.truncate(next,offset+21);
        session.write(next,offset+84,suffix);
        std::copy_n(first.begin(),21,changed.begin()+offset);
        std::ranges::copy(suffix,changed.begin()+offset+84);
        session.rename(next,"payload",true);
        session.cleanup(next,false);
        session.close(next);

        put(session,"discard",first);
        const auto discarded=session.open("discard",{true,true,true});
        session.set_delete(discarded,true);
        session.cleanup(discarded,true);
        session.close(discarded);
        const auto live=session.open("payload",{true,true,false});
        for(unsigned i=0;i<32 && !session.indexed_volume_space().reclamation_worthwhile();++i) {
          const auto edit=data(9,909+cycle*32+i);
          session.write(live,offset+5,edit);
          std::ranges::copy(edit,changed.begin()+offset+5);
        }
        require(session.read(live,0,static_cast<std::uint32_t>(changed.size()+1))==changed,
            "mixed reclaim changed the acknowledged sparse replacement");
        session.cleanup(live,false);
        session.close(live);

        const auto selected_inode=session.snapshot().stat("payload").inode;
        require(selected_inode!=current_inode && old->stat("payload").inode==current_inode &&
            old->read("payload",0,static_cast<std::uint32_t>(expected.size()+1))==expected,
            "mixed reclaim replacement changed a pinned inode or file");
        if(!retained)old.reset();
        before_owned=session.dense_file_space().value().owned_payload_bytes;
        const auto source=session.volume_info().selection;
        require(stage_compaction(session,83+cycle)==Reclaim::ready &&
            session.advance_persistent_reclamation({})==Reclaim::published &&
            session.volume_info().selection.epoch==2+cycle,"mixed reclaim selected a different replacement");
        const auto published=session.dense_file_space().value();
        staged_owned=published.owned_payload_bytes;
        staged_eof=published.file_end;
        {
          const auto mapping=detail::DenseVolumeBacking::open(DenseTailRam::replay(*backing),false);
          source_mapped=mapping->mapped_bytes(paired_image_start(source),source.storage.maximum_physical_bytes);
          require(source_mapped>0,"published dense allocation map lost the retiree before retirement");
        }
        if(old) {
          const auto writes=backing->bytes.write_bytes;
          const auto flushes=backing->bytes.flushes;
          require(session.advance_persistent_reclamation({})==Reclaim::pinned &&
              backing->bytes.write_bytes==writes && backing->bytes.flushes==flushes &&
              old->read("payload",0,static_cast<std::uint32_t>(expected.size()+1))==expected,
              "mixed reclaim retired an image while its reader held a pin");
          old.reset();
        }
        const auto start_reads=backing->bytes.read_bytes,start_writes=backing->bytes.write_bytes;
        const auto start_flushes=backing->bytes.flushes;
        for(;retire_steps<32;++retire_steps) {
          const auto reads=backing->bytes.read_bytes,writes=backing->bytes.write_bytes;
          const auto step=session.advance_persistent_reclamation({},Mode::release_backing);
          if(step==Reclaim::idle)break;
          require(step==Reclaim::retiring,"mixed reclaim failed to retire or shorten the inactive range");
          maximum_retire_reads=(std::max)(maximum_retire_reads,backing->bytes.read_bytes-reads);
          maximum_retire_writes=(std::max)(maximum_retire_writes,backing->bytes.write_bytes-writes);
        }
        const auto settled=session.dense_file_space().value();
        retire_reads=backing->bytes.read_bytes-start_reads;
        retire_writes=backing->bytes.write_bytes-start_writes;
        retire_flushes=backing->bytes.flushes-start_flushes;
        require(retire_steps && retire_steps<32 && staged_owned>before_owned &&
            settled.owned_payload_bytes<before_owned && settled.allocated_file_bytes==settled.file_end,
            "mixed reclaim retained obsolete allocation after settling");
        require(staged_owned==settled.owned_payload_bytes+source_mapped && settled.file_end<=staged_eof,
            "retired dense ownership or shortened file did not reconcile with the published map");
        require(!previous_settled || (settled.owned_payload_bytes<=previous_settled->owned_payload_bytes &&
            settled.file_end<=previous_settled->file_end),"mixed reclaim grew the settled constant live set");
        previous_settled=settled;
        settled_owned=settled.owned_payload_bytes;
        settled_eof=settled.file_end;
        current_inode=selected_inode;
      }
      backing=DenseTailRam::replay(*backing);
      const auto reopened=NativeVolumeFile::inspect(backing,id(81));
      const auto& view=reopened.filesystem();
      view.verify_all();
      require(reopened.info().selection.epoch==2+cycle && view.list().size()==2 &&
          view.stat("payload").inode==current_inode &&
          view.read("payload",0,static_cast<std::uint32_t>(changed.size()+1))==changed &&
          view.read("witness",0,1000)==witness_bytes && !backing->bytes.calls,
          "mixed reclaim changed acknowledged files or wrote during independent reopen");
      expected=std::move(changed);
      std::cout<<"dense_mixed_reclaim unit="<<unit<<" cycle="<<cycle+1<<" pinned="<<retained
          <<" reserve_per_image="<<limits.maximum_physical_bytes<<" before_owned="<<before_owned
          <<" published_owned="<<staged_owned<<" settled_owned="<<settled_owned<<" settled_eof="<<settled_eof
          <<" retire_steps="<<retire_steps<<" max_retire_read_bytes="<<maximum_retire_reads
          <<" max_retire_write_bytes="<<maximum_retire_writes<<" exact=1\n";
      std::cout<<"dense_reclaim_units unit="<<unit<<" cycle="<<cycle+1<<" pinned="<<retained
          <<" released_mapped_bytes="<<source_mapped<<" shortened_file_bytes="<<staged_eof-settled_eof
          <<" retire_read_bytes="<<retire_reads<<" retire_write_bytes="<<retire_writes
          <<" retire_flushes="<<retire_flushes<<'\n';
    }
  }
}

void dense_reclaim_timing() {
  constexpr unsigned edits=4;
  for(auto unit:{4096U,65536U}) {
    auto seed=std::make_shared<DenseTailRam>();
    seed->bytes.failure_unit=unit;
    Bytes initial;
    std::uint64_t inode=0;
    {
      auto session=NativeVolumeFile::create_dense(seed,seed->bytes.capacity,id(81),id(82),limits,raw);
      initial=establish_history(session);
      inode=session.snapshot().stat("payload").inode;
    }
    std::array<Bytes,edits> writes;
    for(unsigned i=0;i<edits;++i)writes[i]=data(initial.size(),4329+i);
    std::optional<std::uint64_t> sequence;
    for(bool early:{false,true}) {
      auto backing=DenseTailRam::replay(*seed);
      auto session=NativeVolumeFile::resume(backing,id(81),raw);
      std::optional<NativeFilesystemSnapshot> pin(session.snapshot());
      const auto initial_space=session.dense_file_space().value();
      auto peak_eof=initial_space.file_end,held_peak_eof=peak_eof;
      const auto sample=[&] {
        const auto space=session.dense_file_space().value();
        require(space.allocated_file_bytes==space.file_end,"dense timing fixture lost allocation accounting");
        peak_eof=(std::max)(peak_eof,space.file_end);
        if(pin)held_peak_eof=(std::max)(held_peak_eof,space.file_end);
      };
      std::uint64_t copy_reads=0,copy_writes=0,copy_flushes=0;
      const auto publish=[&] {
        const auto reads=backing->bytes.read_bytes,written=backing->bytes.write_bytes;
        const auto fences=backing->bytes.flushes;
        require(stage_compaction(session,83)==Reclaim::ready &&
            session.advance_persistent_reclamation({})==Reclaim::published && session.volume_info().selection.epoch==2,
            "dense timing fixture could not publish the same replacement epoch");
        copy_reads=backing->bytes.read_bytes-reads;
        copy_writes=backing->bytes.write_bytes-written;
        copy_flushes=backing->bytes.flushes-fences;
        sample();
      };
      const auto require_pin=[&] {
        const auto before=session.dense_file_space().value();
        const auto calls=backing->bytes.calls;
        require(session.advance_persistent_reclamation({})==Reclaim::pinned && backing->bytes.calls==calls &&
            session.dense_file_space().value().owned_payload_bytes==before.owned_payload_bytes,
            "early replacement modified held backing ownership");
      };
      if(early) {
        publish();
        require_pin();
      }
      auto minimum_foreground_free=session.indexed_volume_space().free_bytes;
      const auto foreground_reads=backing->bytes.read_bytes,foreground_writes=backing->bytes.write_bytes;
      const auto foreground_flushes=backing->bytes.flushes;
      for(const auto& payload:writes) {
        update(session,payload);
        sample();
        minimum_foreground_free=(std::min)(minimum_foreground_free,session.indexed_volume_space().free_bytes);
      }
      const auto edit_reads=backing->bytes.read_bytes-foreground_reads;
      const auto edit_writes=backing->bytes.write_bytes-foreground_writes;
      const auto edit_flushes=backing->bytes.flushes-foreground_flushes;
      require(pin->read("payload",0,kNativeExtentBytes)==initial && pin->stat("payload").inode==inode &&
          session.snapshot().read("payload",0,kNativeExtentBytes)==writes.back(),
          "compaction timing changed retained or acknowledged data");
      if(early)require_pin();
      pin.reset();
      if(!early)publish();
      const auto retire_reads=backing->bytes.read_bytes,retire_writes=backing->bytes.write_bytes;
      const auto retire_flushes=backing->bytes.flushes;
      const auto before_retirement=session.dense_file_space().value();
      // Include dense tail relocation and shortening in the settlement cost.
      unsigned retirement_steps=0;
      for(;retirement_steps<32;++retirement_steps) {
        const auto step=session.advance_persistent_reclamation({},NativeVolumeReclaimMode::release_backing);
        if(step==Reclaim::idle)break;
        require(step==Reclaim::retiring,"dense timing fixture failed while settling the old range");
        sample();
      }
      const auto settled=session.dense_file_space().value();
      require(retirement_steps && retirement_steps<32 && settled.file_end<peak_eof &&
          settled.owned_payload_bytes<before_retirement.owned_payload_bytes,
          "backing release left the modeled tail occupied after retiring the old ownership");
      const auto reopened=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),id(81));
      const auto& view=reopened.filesystem();
      view.verify_all();
      require(reopened.info().selection.epoch==2 && view.stat("payload").inode==inode &&
          view.read("payload",0,kNativeExtentBytes)==writes.back() && view.read("witness",0,1000)==witness_bytes &&
          (!sequence || *sequence==view.sequence()),"compaction schedules did not preserve the same final state");
      sequence=view.sequence();
      std::cout<<"dense_reclaim_timing unit="<<unit<<" early="<<early<<" edits="<<edits
          <<" initial_eof="<<initial_space.file_end<<" pinned_peak_eof="<<held_peak_eof<<" peak_eof="<<peak_eof
          <<" settled_eof="<<settled.file_end<<" settled_owned="<<settled.owned_payload_bytes
          <<" min_foreground_free="<<minimum_foreground_free<<" copy_reads="<<copy_reads<<" copy_writes="<<copy_writes
          <<" copy_flushes="<<copy_flushes<<" edit_reads="<<edit_reads<<" edit_writes="<<edit_writes
          <<" edit_flushes="<<edit_flushes<<" retire_reads="<<backing->bytes.read_bytes-retire_reads
          <<" retire_writes="<<backing->bytes.write_bytes-retire_writes<<" retire_flushes="<<backing->bytes.flushes-retire_flushes
          <<" retire_steps="<<retirement_steps<<'\n';
    }
  }
}

void dense_reclaim_capacity() {
  constexpr unsigned edits=4;
  const auto initial=data(12289,7123);
  std::array<Bytes,edits> writes;
  for(unsigned i=0;i<edits;++i)writes[i]=data(initial.size(),6231+i);

  enum class Pressure { none, image, backing, configured };
  struct Result {std::uint64_t image_end,admitted_end,growth;unsigned acknowledged;};
  const auto run=[&](std::uint32_t unit,PagedStoreLimits room,std::uint64_t backing_limit,bool early,Pressure pressure,
      std::span<const Bytes> burst,std::optional<std::uint64_t> append_budget={}) {
    auto seed=std::make_shared<DenseTailRam>();
    seed->bytes.failure_unit=unit;
    {
      const auto configured_limit=pressure==Pressure::configured?backing_limit:seed->bytes.capacity;
      auto session=NativeVolumeFile::create_dense(seed,configured_limit,id(81),id(82),room,raw);
      put(session,"payload",data(initial.size(),7115));
      put(session,"witness",witness_bytes);
      for(unsigned i=0;i<7;++i)update(session,data(initial.size(),7116+i));
      update(session,initial);
      require(session.persistent_reclamation_pending(),"pressure fixture needs reclaimable history");
    }
    auto backing=DenseTailRam::replay(*seed);
    require(backing->extent()<=backing_limit,"backing constraint cannot hold the starting image");
    if(pressure==Pressure::backing)backing->bytes.capacity=backing_limit;
    auto session=NativeVolumeFile::resume(backing,id(81),raw);
    const auto file=session.open("payload",{true,true,false});
    std::optional<NativeFilesystemSnapshot> pin(session.snapshot());
    const auto inode=pin->stat("payload").inode;
    const auto initial_sequence=pin->sequence();
    const auto initial_space=session.indexed_volume_space();
    const auto read_calls=backing->bytes.read_calls,write_calls=backing->bytes.calls;
    const auto admission_calls=backing->admission_calls();
    const auto empty_append=session.estimate_dense_reclaim(0);
    const auto unbounded_append=session.estimate_dense_reclaim(UINT64_MAX);
    const auto projected=append_budget?session.estimate_dense_reclaim(*append_budget):empty_append;
    require(empty_append && unbounded_append && projected,"dense reclaim estimate is unavailable for a settled source");
    require(!session.estimate_dense_reclaim(append_budget.value_or(0),0) &&
        session.estimate_dense_reclaim(append_budget.value_or(0),64)==projected,
        "session did not forward the shared dense run budget");
    using Choice=NativeDenseReclaimChoice;
    NativeDenseReclaimQuery query{append_budget.value_or(0),64,backing_limit};
    const auto advice=session.advise_dense_reclaim(query);
    const auto fits=[&](std::optional<std::uint64_t> end){return end && *end<=backing_limit;};
    const auto expected_choice=fits(projected->deferred_file_end_bound)?Choice::append_in_place:
        fits(projected->early_file_end_bound)?Choice::copy_first:Choice::capacity_pressure;
    const NativeDenseReclaimAdvice expected_advice{expected_choice,pin->identity(),pin->storage_info().generation,
        projected->deferred_file_end_bound,projected->early_file_end_bound};
    require(advice==expected_advice,"dense advice disagrees with the full estimate");
    const auto optimistic_choice=session.advise_dense_reclaim({0,64,backing_limit}).choice;
    require(optimistic_choice==Choice::append_in_place,"zero growth should fit on the selected image");
    require(session.advise_dense_reclaim({query.protected_growth,0,backing_limit}).choice==Choice::unavailable &&
        session.advise_dense_reclaim({query.protected_growth,64}).choice==Choice::unavailable &&
        session.advise_dense_reclaim({query.protected_growth,64,backing_limit,query.protected_growth+1}).choice==Choice::unavailable,
        "dense advice accepted missing provider evidence, exhausted work or an invalid reader lifetime");
    if(pressure==Pressure::image && expected_choice==Choice::copy_first) {
      query.provider_file_end=backing->extent();
      require(session.advise_dense_reclaim(query).choice==Choice::capacity_pressure,
          "dense advice ignored simultaneous image and provider pressure");
    }
    require(
        !unbounded_append->deferred_image_fits && !unbounded_append->early_image_fits &&
        !unbounded_append->deferred_file_end_bound && !unbounded_append->early_file_end_bound &&
        !unbounded_append->early_file_end_after_release_bound &&
        empty_append->deferred_file_end_bound==backing->extent() &&
        empty_append->source_append_end==initial_space.total_bytes-initial_space.free_bytes &&
        empty_append->copy_end_bound<empty_append->source_append_end &&
        empty_append->file_limit==(pressure==Pressure::configured?backing_limit:kStoreMaxPhysicalBytes) &&
        backing->bytes.read_calls==read_calls && backing->bytes.calls==write_calls &&
        backing->admission_calls()==admission_calls,"dense reclaim estimate did not use only settled metadata");
    {
      const auto independent=detail::DenseVolumeBacking::open(DenseTailRam::replay(*backing),false);
      const auto source=session.volume_info().selection;
      require(projected->source_mapped_bytes==independent->mapped_bytes(paired_image_start(source),room.maximum_physical_bytes),
          "dense reclaim estimate omitted retained source ownership");
    }
    const auto publish=[&] {
      require(stage_compaction(session,83)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published && session.volume_info().selection.epoch==2,
          "capacity fixture could not publish its replacement");
    };
    const auto verify_replay=[&](const Bytes& expected) {
      const auto reopened=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),id(81));
      const auto& view=reopened.filesystem();
      view.verify_all();
      require(reopened.info().selection==session.volume_info().selection && view.stat("payload").inode==inode &&
          view.sequence()==session.snapshot().sequence() && view.list().size()==2 &&
          view.read("payload",0,kNativeExtentBytes)==expected &&
          view.read("witness",0,1000)==witness_bytes,"capacity fixture did not recover the last acknowledged state");
    };
    if(early) {
      publish();
      require(session.snapshot().storage_info().physical_end<=empty_append->copy_end_bound &&
          backing->peak_admitted_end()<=empty_append->early_file_end_bound.value() && !session.estimate_dense_reclaim(0),
          "dense reclaim estimate missed the base copy or priced a pinned spare range");
    }
    const auto before_appends=session.indexed_volume_space();
    const auto current=[&](unsigned count)->const Bytes& {return count?burst[count-1]:initial;};
    unsigned acknowledged=0;
    std::uint64_t image_shortfall=0;
    for(;acknowledged<burst.size();++acknowledged) {
      const auto calls=backing->bytes.calls;
      const auto sequence=session.snapshot().sequence();
      const auto& bytes=burst[acknowledged];
      try {
        require(session.write(file,0,bytes).bytes==bytes.size(),"capacity fixture returned a short successful write");
      }catch(const NativeFsError& error) {
        if(error.code()!=NativeFsErrorCode::limit || pressure==Pressure::none)throw;
        image_shortfall=error.append_shortfall_bytes();
        const auto expected=pressure==Pressure::configured?"dense backing physical capacity":"RAM admission";
        require(pressure==Pressure::image?image_shortfall>0:
            (image_shortfall==0 && std::string_view(error.what())==expected),"foreground write hit the wrong capacity constraint");
        require(!session.poisoned() && backing->bytes.calls==calls && session.snapshot().sequence()==sequence &&
            session.read(file,0,kNativeExtentBytes)==current(acknowledged),"capacity refusal changed the live acknowledged state");
        if(const auto& demand=error.append_demand()) {
          const auto queries=backing->bytes.read_calls,admissions=backing->admission_calls();
          const auto in_place=session.estimate_refused_dense_append(*demand,64);
          require(in_place && backing->bytes.read_calls==queries && backing->admission_calls()==admissions &&
              backing->bytes.calls==calls,"refused append estimate used provider I/O or lost its checkpoint");
          require(in_place->image_fits==(pressure!=Pressure::image) &&
              in_place->file_end_bound.has_value()==(pressure==Pressure::backing) &&
              (pressure!=Pressure::backing || *in_place->file_end_bound>backing_limit),
              "refused append estimate did not distinguish the three capacity limits");
          const auto provider=session.observe_dense_provider_space();
          require(provider && provider->file_end==in_place->file_end && provider->provider_file_end==backing->bytes.capacity &&
              backing->bytes.read_calls==queries && backing->admission_calls()==admissions && backing->bytes.calls==calls,
              "provider observation lost the current EOF or attempted admission while a prior reader was pinned");
          std::cout<<"dense_refusal_pressure unit="<<unit<<" pressure="<<static_cast<unsigned>(pressure)<<" early="<<early
              <<" image_fits="<<in_place->image_fits<<" projected_end="<<in_place->file_end_bound.value_or(0)
              <<" provider_ceiling="<<backing_limit<<'\n';
        }
        verify_replay(current(acknowledged));
        break;
      }
    }
    const auto image=session.indexed_volume_space();
    const auto image_end=image.total_bytes-image.free_bytes;
    const Result held{image_end,backing->peak_admitted_end(),
        image_end-(before_appends.total_bytes-before_appends.free_bytes),acknowledged};
    const auto file_bound=early?projected->early_file_end_bound:projected->deferred_file_end_bound;
    const auto image_fits=early?projected->early_image_fits:projected->deferred_image_fits;
    if(append_budget) {
      const auto fits=image_fits && file_bound && *file_bound<=backing_limit;
      require(fits==(acknowledged==burst.size()) && (!fits || held.admitted_end<=*file_bound),
          "dense reclaim estimate disagrees with the calibrated pressure trial");
      if((early && advice.choice==Choice::copy_first) || (!early && advice.choice==Choice::append_in_place))
        require(acknowledged==burst.size(),"the shadow choice did not preserve foreground admission");
    }
    require(pin->read("payload",0,kNativeExtentBytes)==initial && pin->stat("payload").inode==inode,
        "capacity trial changed the pinned source");
    if(early)require(session.advance_persistent_reclamation({})==Reclaim::pinned,
        "capacity trial let a reader's source retire");
    pin.reset();
    if(!early && acknowledged!=burst.size())publish();
    for(unsigned step=0;;++step) {
      require(step<16,"capacity trial did not settle within its retirement budget");
      const auto progress=session.advance_persistent_reclamation({},NativeVolumeReclaimMode::release_backing);
      if(progress==Reclaim::idle)break;
      require(progress==Reclaim::retiring,"capacity trial failed during retirement");
    }
    for(;acknowledged<burst.size();++acknowledged) {
      const auto& bytes=burst[acknowledged];
      require(session.write(file,0,bytes).bytes==bytes.size(),"capacity trial lost its retry after reclamation");
    }
    session.cleanup(file,false);
    session.close(file);
    require(session.snapshot().sequence()==initial_sequence+burst.size(),"capacity trial changed namespace sequence during compaction");
    verify_replay(burst.back());
    constexpr std::array pressure_name{"baseline","image","backing","configured"};
    std::cout<<"dense_reclaim_capacity unit="<<unit<<" pressure="<<pressure_name[static_cast<unsigned>(pressure)]
        <<" early="<<early<<" image_limit="<<room.maximum_physical_bytes<<" backing_limit="<<backing_limit
        <<" held_writes="<<held.acknowledged<<" final_writes="<<acknowledged<<" held_image_end="<<held.image_end
        <<" held_admitted_end="<<held.admitted_end<<" image_shortfall="<<image_shortfall
        <<" protected_growth="<<held.growth<<" forecast_growth="<<append_budget.value_or(0)
        <<" forecast_image_fits="<<image_fits<<" forecast_file_end="<<file_bound.value_or(0)
        <<" source_mapped_bytes="<<projected->source_mapped_bytes<<" copy_end_bound="<<projected->copy_end_bound
        <<" configured_file_limit="<<projected->file_limit
        <<" shadow_choice="<<static_cast<unsigned>(advice.choice)
        <<" zero_growth_choice="<<static_cast<unsigned>(optimistic_choice)
        <<" final_epoch="<<session.volume_info().selection.epoch<<'\n';
    return held;
  };

  for(auto unit:{4096U,65536U}) {
    const auto deferred=run(unit,limits,kStoreMaxPhysicalBytes,false,Pressure::none,writes);
    const auto early=run(unit,limits,kStoreMaxPhysicalBytes,true,Pressure::none,writes);
    const auto image_limit=(deferred.image_end-1)/kStoreCommitUnit*kStoreCommitUnit;
    const auto append_budget=(std::max)(deferred.growth,early.growth);
    require(early.image_end<=image_limit && deferred.admitted_end<early.admitted_end,
        "capacity trace did not distinguish the two constraints");
    const auto late_image=run(unit,{image_limit},kStoreMaxPhysicalBytes,false,Pressure::image,writes,append_budget);
    const auto early_image=run(unit,{image_limit},kStoreMaxPhysicalBytes,true,Pressure::image,writes,append_budget);
    const auto late_backing=run(unit,limits,deferred.admitted_end,false,Pressure::backing,writes,append_budget);
    const auto early_backing=run(unit,limits,deferred.admitted_end,true,Pressure::backing,writes,append_budget);
    const auto late_configured=run(unit,limits,deferred.admitted_end,false,Pressure::configured,writes,append_budget);
    const auto early_configured=run(unit,limits,deferred.admitted_end,true,Pressure::configured,writes,append_budget);
    require(late_image.acknowledged<edits && early_image.acknowledged==edits &&
        late_backing.acknowledged==edits && early_backing.acknowledged<edits &&
        late_configured.acknowledged==edits && early_configured.acknowledged<edits,
        "compaction timing did not change foreground admission at the calibrated constraints");

    std::array<Bytes,9> longer;
    for(unsigned i=0;i<longer.size();++i)longer[i]=data(initial.size(),6411+i);
    const auto longer_budget=(append_budget/edits+(append_budget%edits!=0))*longer.size();
    const auto late_longer=run(unit,{image_limit},kStoreMaxPhysicalBytes,false,Pressure::image,longer,longer_budget);
    const auto early_longer=run(unit,{image_limit},kStoreMaxPhysicalBytes,true,Pressure::image,longer,longer_budget);
    require(late_longer.acknowledged==late_image.acknowledged && early_longer.acknowledged==longer.size() &&
        early_longer.growth<=longer_budget,"calibrated append budget did not cover the longer burst");
  }
}

void dense_live_interior_reclaim() {
  using Interior=NativeDenseInteriorProgress;
  using ReaderPolicy=NativeDenseInteriorReaderPolicy;
  constexpr auto current=ReaderPolicy::current_checkpoint;
  constexpr auto window=kStoreCommitUnit;
  constexpr std::uint64_t work=4096;
  constexpr std::size_t intervals=64;
  for(const auto unit:{4096U,65536U}) {
    auto file=std::make_shared<DenseTailRam>();
    file->bytes.failure_unit=unit;
    auto session=NativeVolumeFile::create_dense(file,limits.maximum_physical_bytes,id(81),id(82),limits,raw);
    auto previous=establish_history(session);
    for(unsigned edit=0;edit<5;++edit) {
      previous=data(previous.size(),187+edit);
      update(session,previous);
    }
    const auto writes=file->bytes.calls,admissions=file->admission_calls();
    const auto reads=file->bytes.read_calls;
    const auto empty_owners=session.observe_dense_reader_ownership();
    require(empty_owners && !empty_owners->current_readers && !empty_owners->superseded_readers &&
        !empty_owners->untracked_image_owners && file->bytes.read_calls==reads,
        "dense ownership observation found readers on an unpinned writer or read the provider");
    require(!session.estimate_dense_interior_reclaim(0) && !session.estimate_dense_interior_reclaim(8) &&
        !session.estimate_dense_interior_reclaim(work,NativeDenseInteriorSource{}) && file->bytes.read_calls==reads,
        "dense interior preflight read past its budget or stale identity");
    require(!session.estimate_dense_interior_reclaim(10),"incomplete dense metadata walk returned a quote");
    const auto quote=session.estimate_dense_interior_reclaim(work);
    require(quote && quote->source.epoch==session.volume_info().selection.epoch && quote->source.image==id(82) &&
        quote->retired_mapped_bytes>0 && quote->minimum_packed_file_bytes<quote->current_file_bytes &&
        quote->current_file_bytes==file->extent() && file->bytes.calls==writes && file->admission_calls()==admissions,
        "settled dense image did not yield a read-only interior quote");
    auto other_epoch=quote->source;
    ++other_epoch.epoch;
    const auto epoch_reads=file->bytes.read_calls;
    require(!session.estimate_dense_interior_reclaim(work,other_epoch) && file->bytes.read_calls==epoch_reads,
        "stale selector epoch reached the advisory walk");

    const auto pause_before_confirmation=[&](NativeDenseInteriorScan& scan,ReaderPolicy readers=ReaderPolicy::no_readers) {
      for(unsigned turn=1;turn<512;++turn) {
        const auto before=file->bytes.read_calls;
        const auto step=session.advance_dense_interior_reclaim(scan,8,intervals,quote->source,readers);
        require(step.progress==Interior::pending && !step.estimate && step.work_used<=8 &&
            file->bytes.read_calls-before<=2*step.work_used,"resumable volume quote exceeded its turn or exposed partial output");
        if(!step.work_used)return turn;
      }
      throw std::runtime_error("resumable volume quote did not reach confirmation");
    };
    NativeDenseInteriorScan scan;
    require(session.advance_dense_interior_reclaim(scan,0,intervals).progress==Interior::pending &&
        file->bytes.read_calls==epoch_reads,"zero-work volume scan read the backing");
    const auto turns=pause_before_confirmation(scan);
    const auto finished=session.advance_dense_interior_reclaim(scan,9,intervals,quote->source);
    require(finished.progress==Interior::complete && finished.estimate==quote && finished.work_used==9 &&
        file->bytes.calls==writes && file->admission_calls()==admissions,
        "resumable volume quote did not match the one-call estimate without writes");
    NativeDenseInteriorScan constrained;
    const auto declined=session.advance_dense_interior_reclaim(constrained,work,1,quote->source);
    require(declined.progress==Interior::unavailable && !declined.estimate,
        "one retained interval improperly admitted a complete scan of the fragmented volume");
    require(session.advance_dense_interior_reclaim(constrained,work,intervals,quote->source).estimate==quote,
        "workspace refusal did not discard the unfinished scan");

    NativeDenseInteriorScan fault;
    (void)pause_before_confirmation(fault);
    file->bytes.maximum_read_bytes=4096;
    require(!session.estimate_dense_interior_reclaim(work,quote->source) && !session.poisoned(),
        "unreadable selector pair returned a quote or poisoned the writer");
    const auto failed=session.advance_dense_interior_reclaim(fault,9,intervals,quote->source);
    require(failed.progress==Interior::unavailable && !failed.estimate && !session.poisoned(),
        "selector failure after allocation accounting exposed a resumable quote");
    file->bytes.maximum_read_bytes=(std::numeric_limits<std::size_t>::max)();

    NativeDenseInteriorScan stale,foreign,pinned;
    for(auto* cursor:{&stale,&foreign,&pinned})
      require(session.advance_dense_interior_reclaim(*cursor,12,intervals,quote->source).progress==Interior::pending,
          "lifetime control failed to pause the volume scan");
    auto verification=DenseTailRam::replay(*file);
    {
      auto resumed=NativeVolumeFile::resume(verification,id(81),raw);
      require(resumed.estimate_dense_interior_reclaim(work,quote->source)==quote,
          "writable resume changed the interior quote at the same checkpoint");
      const auto before=verification->bytes.read_calls;
      require(resumed.advance_dense_interior_reclaim(foreign,work,intervals,quote->source).progress==Interior::unavailable &&
          verification->bytes.read_calls==before,"a reopened volume accepted its predecessor's partial scan");
    }
    std::set<std::uint64_t> reachable;
    std::uint64_t start=0,end=0;
    const auto protect=[&](auto offset,auto length) {
      for(auto at=offset/window;at<=(offset+length-1)/window;++at)reachable.insert(at);
    };
    using detail::PagedPhysicalInspection;
    PagedPhysicalInspection::visit_dense_volume_roots(verification,[&](const auto& observed,const auto& root,const auto& record) {
      require(observed.selected && root.selected,"interior quote control observed an unpaired image");
      start=observed.logical_begin;
      end=root.layout.end;
      protect(0,root.layout.root_region_bytes);
      protect(end-1,1);
      PagedPhysicalInspection::visit_record_ranges(record,protect);
    });
    std::array<std::byte,4096> root_bytes{};
    {
      const auto backing=detail::DenseVolumeBacking::open(verification,false);
      backing->read_exact(start,root_bytes);
    }
    const auto physical_root=std::search(file->bytes.stable.begin(),file->bytes.stable.end(),root_bytes.begin(),root_bytes.end());
    require(physical_root!=file->bytes.stable.end(),"final inner-root control could not locate the published page");
    NativeDenseInteriorScan inner_fault;
    (void)pause_before_confirmation(inner_fault);
    file->bytes.unreadable_offsets[0]=static_cast<std::uint64_t>(physical_root-file->bytes.stable.begin());
    const auto failed_root=session.advance_dense_interior_reclaim(inner_fault,9,intervals,quote->source);
    require(failed_root.progress==Interior::unavailable && !failed_root.estimate && !session.poisoned(),
        "paged root failure after allocation accounting exposed a resumable quote");
    file->bytes.unreadable_offsets[0]=Ram::no_read_fault;
    {
      auto backing=detail::DenseVolumeBacking::open(verification,true);
      const auto prior=backing->file_space();
      for(std::uint64_t at=0;at*window<end;++at)
        if(!reachable.contains(at))backing->reclaim_range(start+at*window,window);
      backing->flush();
      require(prior.owned_payload_bytes-backing->file_space().owned_payload_bytes==quote->retired_mapped_bytes,
          "live mapped quote disagreed with the observed retirement");
      unsigned turns=0;
      while(backing->advance_tail(4*window))require(++turns<256,"interior quote control failed to settle");
      require(verification->extent()==quote->minimum_packed_file_bytes,"packed live quote disagreed with realized EOF");
    }
    const auto reopened=NativeVolumeFile::inspect(verification,id(81));
    require(reopened.filesystem().read("payload",0,50000)==previous &&
        reopened.filesystem().read("witness",0,1000)==witness_bytes,"interior quote control lost reachable bytes");

    const auto next=data(previous.size(),203);
    {
      const auto reader=session.snapshot();
      const auto held_reads=file->bytes.read_calls;
      require(session.observe_dense_reader_ownership()==NativeDenseReaderOwnership{quote->source,1,0,false},
          "dense ownership did not account for a current reader");
      require(!session.estimate_dense_interior_reclaim(work,quote->source) &&
          session.advance_dense_interior_reclaim(pinned,work,intervals).progress==Interior::unavailable &&
          file->bytes.read_calls==held_reads,
          "same-generation retained reader reached the advisory walk");
      NativeDenseInteriorScan shared;
      const auto shared_turns=pause_before_confirmation(shared,current);
      {
        const auto another=session.snapshot();
        const auto shared_quote=session.advance_dense_interior_reclaim(shared,9,intervals,quote->source,current);
        require(shared_turns==turns && shared_quote.progress==Interior::complete && shared_quote.estimate==quote &&
            shared_quote.work_used==finished.work_used && file->bytes.calls==writes && file->admission_calls()==admissions &&
            session.observe_dense_reader_ownership()==NativeDenseReaderOwnership{quote->source,2,0,false} &&
            another.read("payload",0,50000)==previous,"current readers changed the complete read-only estimate");
      }
      require(session.advance_dense_interior_reclaim(shared,12,intervals,quote->source,current).progress==Interior::pending,
          "reader-aware invalidation control failed to pause");
      update(session,next);
      const auto older_reads=file->bytes.read_calls;
      const auto historical=session.observe_dense_reader_ownership();
      require(historical && historical->source.generation>quote->source.generation &&
          *historical==NativeDenseReaderOwnership{historical->source,0,1,false},
          "dense ownership counted a retained earlier checkpoint as current");
      require(!session.estimate_dense_interior_reclaim(work) &&
          session.advance_dense_interior_reclaim(shared,work,intervals,{},current).progress==Interior::unavailable &&
          file->bytes.read_calls==older_reads &&
          reader.read("payload",0,50000)==previous,"retained older reader lost its pin or admitted the walk");
      const auto latest=session.snapshot();
      require(session.observe_dense_reader_ownership()==NativeDenseReaderOwnership{historical->source,1,1,false} &&
          latest.read("payload",0,50000)==next,"dense ownership did not distinguish two reader generations");
    }
    const auto stale_reads=file->bytes.read_calls;
    require(!session.estimate_dense_interior_reclaim(work,quote->source) &&
        session.advance_dense_interior_reclaim(stale,work,intervals).progress==Interior::unavailable &&
        file->bytes.read_calls==stale_reads,
        "stale generation reached the advisory walk");
    const auto updated=session.estimate_dense_interior_reclaim(work);
    require(updated && updated->source.generation>quote->source.generation &&
        session.observe_dense_reader_ownership()==NativeDenseReaderOwnership{updated->source,0,0,false} &&
        session.snapshot().read("payload",0,50000)==next,"quote did not recover after the last reader left");
    std::cout<<"dense_live_interior_reclaim unit="<<unit<<" eof="<<quote->current_file_bytes
        <<" retired="<<quote->retired_mapped_bytes<<" packed="<<quote->minimum_packed_file_bytes
        <<" selector_refusal=1 exact_reopen=1 pin_deferrals=2 stale_before_io=1\n";
    std::cout<<"dense_resumable_volume_quote unit="<<unit<<" eight_work_turns="<<turns
        <<" confirmation_work="<<finished.work_used<<" exact=1 cap_refusal=1 stale_before_io=1 reopened_refusal=1"
        <<" inner_fault_refusal=1\n";
    std::cout<<"dense_reader_ownership unit="<<unit<<" current_and_superseded=1 exact_release=1 provider_calls=0\n";
    std::cout<<"dense_reader_aware_quote unit="<<unit<<" same_work_and_bytes=1 new_current_at_confirmation=1"
        <<" superseded_before_io=1\n";
  }
}

void dense_untracked_reader_ownership() {
  using detail::PagedPhysicalInspection;
  const auto file=std::make_shared<DenseTailRam>();
  file->bytes.failure_unit=kStoreCommitUnit;
  std::shared_ptr<StoreByteIo> active=detail::DenseVolumeBacking::create(file,id(90),
      limits.maximum_physical_bytes,limits.maximum_physical_bytes);
  auto writer=NativeFilesystemWriter::initialize_indexed(PagedObjectStoreWriter::create_mirrored(active,id(91),limits,raw));
  const auto report=[&](std::uint64_t current,bool untracked) {
    const auto reads=file->bytes.read_calls,writes=file->bytes.calls;
    const auto ownership=PagedPhysicalInspection::reader_ownership(writer,active);
    require(ownership && ownership->current==current && !ownership->superseded && ownership->untracked==untracked &&
        file->bytes.read_calls==reads && file->bytes.calls==writes,"untracked dense owner accounting differs");
  };
  report(0,false);
  {
    const auto registered=writer.snapshot();
    report(1,false);
    {
      const auto independent=PagedObjectStoreSnapshot::open(active,limits);
      report(1,true);
      PagedPhysicalInspection::MetadataCursor cursor;
      std::uint64_t work=1024;
      const auto reads=file->bytes.read_calls;
      const auto declined=PagedPhysicalInspection::advance_paired_metadata(writer,active,cursor,work,
          [](std::uint64_t,std::uint64_t){throw std::runtime_error("untracked owner reached the range visitor");},true);
      require(declined.progress==PagedPhysicalInspection::MetadataProgress::unavailable && work==1024 &&
          file->bytes.read_calls==reads,"untracked owner reached the reader-aware quote");
      require(independent.info().generation==registered.storage_info().generation,
          "independent ownership fixture selected a different generation");
    }
    report(1,false);
  }
  report(0,false);
  std::cout<<"dense_untracked_reader detected=1 released=1 provider_calls=0 opt_in_refused=1\n";
}

void dense_live_interior_retirement_batches() {
  using detail::DenseVolumeBacking;
  using detail::PagedPhysicalInspection;
  using Progress=NativeDenseInteriorRetirementProgress;
  constexpr auto window=kStoreCommitUnit;
  constexpr std::size_t intervals=64;
  for(const auto failure_unit:{4096U,65536U}) {
    auto seed=std::make_shared<DenseTailRam>();
    seed->bytes.failure_unit=failure_unit;
    Bytes expected;
    {
      auto session=NativeVolumeFile::create_dense(seed,limits.maximum_physical_bytes,id(81),id(82),limits,raw);
      expected=establish_history(session);
      for(unsigned edit=0;edit<5;++edit) {
        expected=data(expected.size(),187+edit);
        update(session,expected);
      }
    }
    std::set<std::uint64_t> protected_units;
    std::uint64_t begin=0,end=0;
    PagedPhysicalInspection::visit_dense_volume_roots(seed,[&](const auto& observed,const auto& root,const auto& record) {
      require(observed.selected && root.selected,"retirement oracle found an alternate checkpoint");
      begin=observed.logical_begin;
      end=begin+root.layout.end;
      const auto protect=[&](auto offset,auto bytes) {
        for(auto at=(begin+offset)/window;at<=(begin+offset+bytes-1)/window;++at)protected_units.insert(at*window);
      };
      protect(0,root.layout.root_region_bytes);
      protect(root.layout.end-1,1);
      PagedPhysicalInspection::visit_record_ranges(record,protect);
    });
    const auto prior=DenseVolumeBacking::open(seed,false);
    std::vector<std::uint64_t> gaps;
    for(auto at=begin;at<end;at+=window)
      if(!protected_units.contains(at) && prior->mapped_bytes(at,window))gaps.push_back(at);
    const auto separated=std::adjacent_find(gaps.begin(),gaps.end(),[](auto first,auto next){return next-first>window;});
    require(separated!=gaps.end() && gaps.size()>=3,"retirement oracle found too few disjoint mapped gaps");
    const auto sample_units=(std::max)(std::size_t{3},static_cast<std::size_t>(separated-gaps.begin())+2);

    enum class DirectoryFault {none,preflight,readback};
    struct Cost {std::uint64_t write_bytes=0,read_bytes=0,work=0,turns=0,fences=0;};
    const auto run=[&](std::size_t units,std::size_t transactions,std::optional<std::size_t> cut={},
        unsigned failure=0,DirectoryFault fault=DirectoryFault::none) {
      auto trial=DenseTailRam::replay(*seed);
      std::shared_ptr<DenseTailRam> durable;
      Cost cost;
      {
        auto session=NativeVolumeFile::resume(trial,id(81),raw);
        const auto reader=session.snapshot();
        for(std::size_t transaction=0;transaction<transactions;++transaction) {
          NativeDenseInteriorScan scan;
          const auto writes=trial->bytes.calls;
          for(unsigned turn=0;;++turn) {
            const auto before=trial->bytes.read_bytes;
            const auto step=session.advance_dense_interior_retirement(scan,8,intervals,{},units);
            require(turn<64 && step.progress==Progress::pending && step.work_used<=8 && !step.retired_mapped_bytes &&
                trial->bytes.calls==writes,"unconfirmed interior retirement wrote to the backing");
            cost.work+=step.work_used;
            cost.read_bytes+=trial->bytes.read_bytes-before;
            ++cost.turns;
            if(!step.work_used)break;
          }
          const auto new_reader=session.snapshot();
          const auto flushed=trial->bytes.flushes,bytes=trial->bytes.write_bytes,admissions=trial->admission_calls();
          const auto read_bytes=trial->bytes.read_bytes;
          if(cut) {
            trial->bytes.fail_at=writes+*cut;
            trial->bytes.failure=failure;
          }
          // This fixture fits in the first physical directory group.
          if(fault!=DirectoryFault::none)trial->bytes.unreadable_offsets[0]=2*window;
          if(fault==DirectoryFault::readback)trial->bytes.read_fault_after_flush=flushed+2;
          const auto step=session.advance_dense_interior_retirement(scan,9,intervals,{},units);
          trial->bytes.unreadable_offsets[0]=Ram::no_read_fault;
          cost.work+=step.work_used;
          cost.read_bytes+=trial->bytes.read_bytes-read_bytes;
          ++cost.turns;
          require(step.work_used==9 && trial->admission_calls()-admissions<=1 && trial->extent()==seed->extent() &&
              reader.read("payload",0,50000)==expected && new_reader.read("witness",0,1000)==witness_bytes,
              "allocation batch changed the file extent, admission or a retained reader");
          if(cut) {
            require(step.progress==Progress::failed && !step.retired_mapped_bytes && session.poisoned() &&
                trial->bytes.calls==writes+*cut+1,"allocation interruption did not fence the session at the selected operation");
          } else if(fault==DirectoryFault::preflight) {
            require(step.progress==Progress::unavailable && !step.retired_mapped_bytes && !session.poisoned() &&
                trial->bytes.calls==writes && trial->admission_calls()==admissions,
                "allocation peer refusal wrote or fenced before the first update");
          } else if(fault==DirectoryFault::readback) {
            require(step.progress==Progress::failed && !step.retired_mapped_bytes && session.poisoned() &&
                trial->bytes.calls-writes==4,"allocation readback failure did not fence the session after both writes");
          } else {
            const auto written=trial->bytes.write_bytes-bytes;
            const auto fences=trial->bytes.flushes-flushed;
            cost.write_bytes+=written;
            cost.fences+=fences;
            require(step.progress==Progress::complete && step.retired_mapped_bytes==units*window && !session.poisoned() &&
                trial->bytes.calls-writes==4 && fences==2 && written && written<=2*window,
                "interior batch exceeded its unit limit or used extra directory fences");
          }
        }
        durable=DenseTailRam::replay(*trial);
        if(!cut && fault==DirectoryFault::none) {
          const auto replacement=data(expected.size(),495);
          update(session,replacement);
          session.flush();
          require(session.snapshot().read("payload",0,50000)==replacement && reader.read("payload",0,50000)==expected,
              "foreground write after live retirement lost the held checkpoint");
        }
      }
      {
        const auto after=DenseVolumeBacking::open(durable,false);
        const auto expected_retired=units*transactions;
        const auto selected=std::span(gaps).first(expected_retired);
        std::size_t removed=0;
        for(auto at=begin;at<end;at+=window) {
          const auto original=prior->mapped_bytes(at,window),recovered=after->mapped_bytes(at,window);
          if(!std::ranges::binary_search(selected,at))
            require(original==recovered,"retirement changed a different logical mapping");
          else if(!recovered)++removed;
        }
        require(cut?(removed==0 || removed==expected_retired):
            removed==(fault==DirectoryFault::preflight?0:expected_retired),"recovered batch allocation differs from its oracle");
        const auto view=NativeVolumeFile::inspect(durable,id(81));
        require(view.filesystem().read("payload",0,50000)==expected && view.filesystem().read("witness",0,1000)==witness_bytes,
            "independent inspection lost acknowledged bytes after interior retirement");
      }
      auto resumed=NativeVolumeFile::resume(durable,id(81),raw);
      const auto replacement=data(expected.size(),493);
      update(resumed,replacement);
      resumed.flush();
      const auto view=resumed.snapshot();
      require(view.read("payload",0,50000)==replacement && view.read("witness",0,1000)==witness_bytes,
          "writable recovery did not continue after interior retirement");
      return cost;
    };
    const auto scalar=run(1,sample_units);
    const auto batch=run(sample_units,1);
    require(batch.write_bytes<scalar.write_bytes && batch.read_bytes<scalar.read_bytes &&
        batch.work<scalar.work && batch.fences==2 && scalar.fences==2*sample_units,
        "same-capacity batch did not reduce directory and scan traffic");
    run(sample_units,1,{},0,DirectoryFault::preflight);
    run(sample_units,1,{},0,DirectoryFault::readback);
    for(unsigned failure=0;failure<3;++failure)
      for(std::size_t cut=0;cut<4;++cut)run(sample_units,1,cut,failure);

    auto changed=DenseTailRam::replay(*seed);
    auto session=NativeVolumeFile::resume(changed,id(81),raw);
    auto older=std::optional{session.snapshot()};
    NativeDenseInteriorScan scan;
    require(session.advance_dense_interior_retirement(scan,12,intervals,{},sample_units).progress==Progress::pending,
        "unit limit control did not start an interior scan");
    const auto limit_reads=changed->bytes.read_calls,limit_calls=changed->bytes.calls;
    require(session.advance_dense_interior_retirement(scan,4096,intervals,{},sample_units-1).progress==Progress::unavailable &&
        session.advance_dense_interior_retirement(scan,4096,intervals,{},0).progress==Progress::unavailable &&
        changed->bytes.read_calls==limit_reads && changed->bytes.calls==limit_calls,
        "changed or zero unit limit consumed a pending retirement scan");
    require(session.advance_dense_interior_retirement(scan,12,intervals).progress==Progress::pending,
        "foreground invalidation control did not start an interior scan");
    const auto acknowledged=data(expected.size(),494);
    update(session,acknowledged);
    const auto calls=changed->bytes.calls,reads=changed->bytes.read_calls;
    const auto refused=session.advance_dense_interior_retirement(scan,4096,intervals);
    require(refused.progress==Progress::unavailable && !refused.work_used && changed->bytes.calls==calls &&
        changed->bytes.read_calls==reads && older->read("payload",0,50000)==expected,
        "superseded reader reached allocation retirement after foreground publication");

    // Keep the current backing extent as the ceiling for both attempts.
    const auto ceiling=changed->extent();
    changed->bytes.capacity=ceiling;
    const auto handle=session.open("payload",{true,true,false});
    const auto large=data(4*kNativeExtentBytes,497);
    const auto sequence=session.snapshot().sequence();
    const auto expect_provider_refusal=[&] {
      const auto prior_calls=changed->bytes.calls;
      try {
        (void)session.write(handle,0,large);
      } catch(const NativeFsError& error) {
        require(error.code()==NativeFsErrorCode::limit && !error.append_shortfall_bytes() && error.append_demand() &&
            !session.poisoned() && changed->bytes.calls==prior_calls && changed->extent()==ceiling &&
            session.snapshot().sequence()==sequence && session.read(handle,0,kNativeMaxReadBytes)==acknowledged,
            "provider refusal published a partial operation or used the wrong limit");
        return *error.append_demand();
      }
      throw std::runtime_error("oversized pressure retry passed the provider ceiling");
    };
    const auto demand=expect_provider_refusal();
    const auto provider=session.observe_dense_provider_space();
    const auto quote=session.estimate_refused_dense_append(demand,64,provider);
    require(provider && provider->provider_file_end==ceiling && quote && quote->minimum_retirement_bytes,
        "pressure fixture did not produce a priced retirement shortfall");
    require(*quote->minimum_retirement_bytes>window,"pressured operation could fit after one retirement unit");
    const auto pinned_reads=changed->bytes.read_calls,pinned_calls=changed->bytes.calls;
    const auto pinned_admissions=changed->admission_calls();
    const auto pinned=session.advance_dense_interior_retirement(scan,4096,intervals);
    require(pinned.progress==Progress::unavailable && !pinned.work_used && !pinned.retired_mapped_bytes &&
        changed->bytes.read_calls==pinned_reads && changed->bytes.calls==pinned_calls &&
        changed->admission_calls()==pinned_admissions && older->read("payload",0,50000)==expected,
        "pressured retirement reached backing I/O while a superseded snapshot remained");
    older.reset();

    const auto retirement_fences=changed->bytes.flushes;
    const auto limited=session.advance_dense_interior_retirement(scan,4096,intervals);
    require(limited.progress==Progress::complete && limited.retired_mapped_bytes==window &&
        changed->bytes.flushes==retirement_fences+2 && changed->extent()==ceiling,
        "one-unit pressure control did not retire one mapped unit");
    const auto after=session.estimate_refused_dense_append(demand,64,provider);
    require(after && after->minimum_retirement_bytes==*quote->minimum_retirement_bytes-window &&
        expect_provider_refusal()==demand,"partial retirement changed the request or admitted its remaining shortfall");
    session.cleanup(handle,false);
    session.close(handle);
    auto durable=DenseTailRam::replay(*changed);
    {
      const auto view=NativeVolumeFile::inspect(durable,id(81));
      view.filesystem().verify_all();
      require(view.filesystem().sequence()==sequence &&
          view.filesystem().read("payload",0,kNativeMaxReadBytes)==acknowledged &&
          view.filesystem().read("witness",0,1000)==witness_bytes,
          "bounded retry changed the independently recovered checkpoint");
    }
    auto reopened=NativeVolumeFile::resume(durable,id(81),raw);
    const auto reopened_handle=reopened.open("payload",{true,true,false});
    require(reopened.read(reopened_handle,0,kNativeMaxReadBytes)==acknowledged &&
        durable->extent()==ceiling && durable->bytes.capacity==ceiling,
        "provider refusal prevented a writable reopen at the same ceiling");
    reopened.cleanup(reopened_handle,false);
    reopened.close(reopened_handle);
    std::cout<<"dense_retirement_retry_deferral unit="<<failure_unit<<" ceiling="<<ceiling
        <<" required="<<*quote->minimum_retirement_bytes<<" retired="<<limited.retired_mapped_bytes
        <<" remaining="<<*after->minimum_retirement_bytes<<" pinned_before_io=1 writable_exact=1\n";
    std::cout<<"dense_grouped_retirement unit="<<failure_unit<<" reclaimed_bytes="<<sample_units*window
        <<" scalar_write_bytes="<<scalar.write_bytes<<" batch_write_bytes="<<batch.write_bytes
        <<" scalar_read_bytes="<<scalar.read_bytes<<" batch_read_bytes="<<batch.read_bytes
        <<" scalar_fences="<<scalar.fences<<" batch_fences="<<batch.fences
        <<" scalar_turns="<<scalar.turns<<" batch_turns="<<batch.turns
        <<" interrupted=12 current_readers=2 same_session_write=1 preflight_refusal=1 readback_fence=1 superseded_refusal=1\n";
  }
}

void profile_dense_retirement_churn(std::uint32_t failure_unit,bool compare_cadence,
    std::optional<std::uint64_t> provider_ceiling={},bool retry_pressure=false) {
  using Progress=NativeDenseInteriorRetirementProgress;
  constexpr std::size_t sector=4096,payload_bytes=2*sector;
  constexpr unsigned cycles=24,units_per_write=2;
  constexpr auto capacity=16ULL*1024*1024;
  constexpr std::string_view path="payload.bin";
  constexpr std::uint64_t stamp=133700000000000011ULL;
  const auto security=native_security_fixture::descriptor();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,0x10},security};
  const auto volume=id(90);
  auto seed=std::make_shared<DenseTailRam>();
  seed->bytes.failure_unit=failure_unit;
  seed->bytes.capacity=capacity;
  const auto fill=[](std::span<std::byte> bytes,unsigned salt) {
    for(std::size_t i=0;i<bytes.size();++i)bytes[i]=std::byte((i/31+i%251+salt)%256);
  };
  Bytes seeded(payload_bytes);
  {
    auto session=NativeVolumeFile::create_dense(seed,capacity,volume,id(1),limits,raw,
        NativeDispositionPolicy::windows_global,root);
    NativePreparedCreateOptions options;
    options.access={true,true,false};
    const auto file=session.create_prepared_storage(path,false,{stamp,stamp,stamp,stamp,0x20},security,0,options).handle;
    session.adopt_prepared(file);
    for(unsigned edit=0;edit<12;++edit) {
      fill(seeded,221+edit);
      require(session.write(file,0,seeded).bytes==seeded.size(),"sustained retirement seed write");
      session.flush(file);
    }
    session.cleanup(file,false);session.close(file);
  }
  struct Arm {unsigned units,cadence;};
  constexpr std::array<Arm,3> controls{{{0,1},{1,1},{2,1}}};
  constexpr std::array<Arm,4> cadences{{{2,1},{4,2},{8,4},{16,8}}};
  const auto arms=compare_cadence?std::span<const Arm>(cadences):std::span<const Arm>(controls);
  for(const auto [units,cadence]:arms) {
    const auto retirement_limit=units_per_write*cadence;
    auto trial=DenseTailRam::replay(*seed);
    if(provider_ceiling) {
      require(trial->extent()<=*provider_ceiling,"retirement pressure ceiling cannot hold the seed");
      trial->bytes.capacity=*provider_ceiling;
    }
    auto expected=seeded;
    Bytes refused_sector;
    std::size_t refused_offset=0;
    unsigned acknowledged=0,writes_since_opportunity=0,pressure_retries=0,recovered_writes=0;
    std::uint64_t total_retired=0,total_fences=0,total_reads=0,sequence=0;
    {
      auto session=NativeVolumeFile::resume(trial,volume,raw,NativeDispositionPolicy::windows_global);
      const auto file=session.open(path,{true,true,false});
      if(provider_ceiling)sequence=session.snapshot().sequence();
      struct RetirementWork { std::uint64_t retired=0,fences=0,reads=0; };
      const auto retire=[&](unsigned allowance) {
        RetirementWork work;
        const auto initial_reads=trial->bytes.read_bytes,initial_fences=trial->bytes.flushes;
        const auto extent=trial->extent();
        for(unsigned batch=0;batch<allowance && work.retired<allowance*kStoreCommitUnit;++batch) {
          NativeDenseInteriorScan census;
          const auto remaining=allowance-work.retired/kStoreCommitUnit;
          const auto limit=(std::min<std::uint64_t>)(units,remaining);
          NativeDenseInteriorRetirementStep step;
          for(unsigned turn=0;turn<64;++turn) {
            step=session.advance_dense_interior_retirement(census,8,256,{},limit);
            if(step.progress!=Progress::pending)break;
            if(!step.work_used) {
              step=session.advance_dense_interior_retirement(census,9,256,{},limit);
              break;
            }
          }
          require(step.progress==Progress::complete && step.retired_mapped_bytes<=limit*kStoreCommitUnit,
              "sustained retirement exceeded or refused an idle batch");
          work.retired+=step.retired_mapped_bytes;
          if(!step.retired_mapped_bytes)break;
        }
        require(trial->extent()==extent,"interior retirement shortened the file without tail work");
        work.fences=trial->bytes.flushes-initial_fences;
        work.reads=trial->bytes.read_bytes-initial_reads;
        total_retired+=work.retired;total_fences+=work.fences;total_reads+=work.reads;
        if(allowance)writes_since_opportunity=0;
        return work;
      };
      const auto attempt_write=[&](std::uint64_t offset,std::span<const std::byte> input)->std::optional<NativeFsError> {
        try {
          require(session.write(file,offset,input).bytes==sector,"sustained retirement sector write");
          return {};
        }catch(const NativeFsError& error) {
          if(!provider_ceiling || error.code()!=NativeFsErrorCode::limit || std::string_view(error.what())!="RAM admission")throw;
          return error;
        }
      };
      for(unsigned cycle=0;cycle<cycles;++cycle) {
        const auto offset=(cycle%2)*sector;
        const auto old=expected;
        std::optional<NativeFilesystemSnapshot> retained{session.snapshot()};
        const auto input=std::span(expected).subspan(offset,sector);
        fill(input,233+cycle);
        const auto initial_calls=trial->bytes.calls;
        const auto before_write=trial->extent();
        if(const auto error=attempt_write(offset,input)) {
          require(!error->append_shortfall_bytes() && error->append_demand() && !session.poisoned() &&
              trial->bytes.calls==initial_calls && trial->extent()==before_write,
              "retirement pressure changed the selected bytes or hit the wrong limit");
          const auto queries=trial->bytes.read_calls,admissions=trial->admission_calls();
          const auto observed=session.observe_dense_provider_space();
          const auto estimate=session.estimate_refused_dense_append(*error->append_demand(),64,observed);
          require(estimate && observed && estimate->image_fits && estimate->file_end_bound &&
              estimate->minimum_retirement_bytes && *estimate->minimum_retirement_bytes>0 &&
              *estimate->file_end_bound>*provider_ceiling && observed->file_end==before_write &&
              observed->provider_file_end==*provider_ceiling && trial->bytes.read_calls==queries &&
              trial->admission_calls()==admissions && trial->bytes.calls==initial_calls,
              "retirement pressure forecast did not bind the provider refusal without backing I/O");
          require(session.snapshot().sequence()==sequence && session.read(file,0,payload_bytes+1)==old &&
              retained->read(path,0,payload_bytes+1)==old,"rejected sector appeared in the live or held view");
          {
            const auto closed=NativeVolumeFile::inspect(DenseTailRam::replay(*trial),volume);
            closed.filesystem().verify_all();
            require(closed.filesystem().sequence()==sequence && closed.filesystem().read(path,0,payload_bytes+1)==old,
                "rejected sector appeared in independent recovery");
          }
          std::cout<<"dense_retirement_pressure_refused failure_unit="<<failure_unit<<" cadence="<<cadence
              <<" ceiling="<<*provider_ceiling<<" cycle="<<cycle+1<<" eof="<<before_write
              <<" projected_eof="<<*estimate->file_end_bound<<" exact=1\n";
          bool recovered=false;
          if(retry_pressure && writes_since_opportunity) {
            ++pressure_retries;
            // Spend only the allowance from writes acknowledged since the last offer.
            const auto work=retire(units_per_write*writes_since_opportunity);
            const auto retry_reads=trial->bytes.read_calls,retry_admissions=trial->admission_calls();
            const auto retry_calls=trial->bytes.calls;
            const auto repriced=session.estimate_refused_dense_append(*error->append_demand(),64,observed);
            const auto required=*estimate->minimum_retirement_bytes;
            require(repriced && repriced->minimum_retirement_bytes==required-(std::min)(required,work.retired) &&
                trial->bytes.calls==retry_calls && trial->bytes.read_calls==retry_reads &&
                trial->admission_calls()==retry_admissions,"retirement did not reduce the append shortfall without I/O");
            recovered=work.retired && !attempt_write(offset,input);
            require(recovered==(!*repriced->minimum_retirement_bytes && work.retired>0),
                "provider result disagrees with the settled retirement shortfall");
            require(recovered || (!session.poisoned() && trial->bytes.calls==retry_calls &&
                session.snapshot().sequence()==sequence && session.read(file,0,payload_bytes+1)==old),
                "a second provider refusal changed the acknowledged state");
            if(recovered)++recovered_writes;
            std::cout<<"dense_retirement_pressure_retry failure_unit="<<failure_unit<<" cadence="<<cadence
                <<" ceiling="<<*provider_ceiling<<" cycle="<<cycle+1<<" retired="<<work.retired
                <<" fences="<<work.fences<<" reads="<<work.reads<<" accepted="<<recovered<<'\n';
          }
          if(!recovered) {
            refused_sector.assign(input.begin(),input.end());
            refused_offset=offset;
            expected=old;
            break;
          }
        }
        session.flush(file);
        ++acknowledged;
        ++writes_since_opportunity;
        require(retained->read(path,0,payload_bytes+1)==old,"sustained retirement altered a retained snapshot");
        const auto write_eof=trial->extent();
        const auto initial_reads=trial->bytes.read_bytes;
        const auto initial_writes=trial->bytes.write_bytes;
        const auto initial_fences=trial->bytes.flushes;
        if(units) {
          NativeDenseInteriorScan pinned;
          const auto refused=session.advance_dense_interior_retirement(pinned,8,256,{},units);
          require(refused.progress==Progress::unavailable && !refused.work_used && !refused.retired_mapped_bytes &&
              trial->bytes.read_bytes==initial_reads && trial->bytes.write_bytes==initial_writes &&
              trial->bytes.flushes==initial_fences,"superseded reader reached sustained retirement backing I/O");
        }
        retained.reset();
        const auto work=units && writes_since_opportunity==cadence?retire(retirement_limit):RetirementWork{};
        require(!provider_ceiling || write_eof<=*provider_ceiling,"accepted write exceeded the provider ceiling");
        sequence=session.snapshot().sequence();
        const auto durable=DenseTailRam::replay(*trial);
        const auto allocated=detail::DenseVolumeBacking::open(durable,false);
        const auto mapped=allocated->mapped_bytes(0,allocated->logical_limit());
        const auto independent=NativeVolumeFile::inspect(durable,volume);
        const auto& view=independent.filesystem();
        view.verify_all();
        require(view.sequence()==sequence && view.read(path,0,payload_bytes+1)==expected,
            "sustained retirement did not recover the acknowledged sector");
        std::cout<<"dense_retirement_churn failure_unit="<<failure_unit;
        if(compare_cadence)std::cout<<" cadence="<<cadence;
        if(provider_ceiling)std::cout<<" ceiling="<<*provider_ceiling;
        std::cout<<" units="<<units<<" cycle="<<cycle+1
            <<" eof="<<write_eof<<" mapped="<<mapped<<" retired="<<work.retired<<" fences="<<work.fences<<" reads="<<work.reads
            <<" exact=1\n";
      }
      session.cleanup(file,false);session.close(file);
    }
    auto durable=DenseTailRam::replay(*trial);
    {
      auto recovered=NativeVolumeFile::resume(durable,volume,raw,NativeDispositionPolicy::windows_global);
      const auto before=recovered.snapshot();
      require(before.sequence()==sequence && before.read(path,0,payload_bytes+1)==expected,
          "sustained retirement fresh writable recovery changed the payload");
      if(provider_ceiling)durable->bytes.capacity=capacity;
      const auto file=recovered.open(path,{true,true,false});
      const auto input=std::span(expected).subspan(refused_offset,sector);
      if(refused_sector.empty())fill(input,233+cycles);
      else std::ranges::copy(refused_sector,input.begin());
      require(recovered.write(file,refused_offset,input).bytes==sector,"fresh owner could not write after sustained retirement");
      recovered.flush(file);
      recovered.cleanup(file,false);recovered.close(file);
    }
    const auto final=NativeVolumeFile::inspect(durable,volume);
    final.filesystem().verify_all();
    require(final.filesystem().read(path,0,payload_bytes+1)==expected,"independent recovery lost the fresh owner's write");
    std::cout<<"dense_retirement_churn_complete failure_unit="<<failure_unit;
    if(compare_cadence)std::cout<<" cadence="<<cadence;
    if(provider_ceiling)std::cout<<" ceiling="<<*provider_ceiling<<" acknowledged="<<acknowledged
        <<" refused="<<!refused_sector.empty();
    if(retry_pressure)std::cout<<" pressure_retries="<<pressure_retries<<" recovered_writes="<<recovered_writes;
    std::cout<<" units="<<units
        <<" retired="<<total_retired<<" fences="<<total_fences<<" reads="<<total_reads<<" writable_exact=1\n";
  }
}

void dense_fragmented_reclaim() {
  const auto initial=data(12289,6792);
  constexpr std::array<std::size_t,7> lengths{12537,18913,32117,kNativeExtentBytes+11,kNativeExtentBytes+6551,
      2*kNativeExtentBytes+7913,3*kNativeExtentBytes+29};
  std::array<Bytes,lengths.size()> burst;
  for(unsigned i=0;i<burst.size();++i)burst[i]=data(lengths[i],7915+i);
  constexpr auto full_hold=static_cast<unsigned>(lengths.size());
  for(auto unit:{4096U,65536U}) {
    auto seed=std::make_shared<DenseTailRam>();
    seed->bytes.failure_unit=unit;
    {
      auto session=NativeVolumeFile::create_dense(seed,seed->bytes.capacity,id(81),id(82),limits,raw);
      put(session,"payload",data(initial.size(),6775));
      put(session,"witness",witness_bytes);
      for(unsigned i=0;i<12;++i)update(session,data(initial.size(),6776+i));
      require(stage_compaction(session,83)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published,"failed to seed the fragmented volume");
      release_inactive(session);
      for(unsigned i=0;i<4;++i)update(session,data(initial.size(),6788+i));
      update(session,initial);
      require(session.persistent_reclamation_pending(),"fragmented history did not admit a second replacement");
    }
    const auto independent=detail::DenseVolumeBacking::open(DenseTailRam::replay(*seed),false);
    const auto start=kNativeVolumeFileImageOffset+limits.maximum_physical_bytes;
    const auto allocated=independent->allocated_extent(start,limits.maximum_physical_bytes);
    const auto tail_start=independent->trailing_run_start(start,start+allocated);
    const auto initial_file=independent->file_space();
    require(tail_start>start && tail_start<start+allocated && initial_file.interior_reusable_bytes &&
        independent->mapped_bytes(start,limits.maximum_physical_bytes)==allocated,
        "fixture did not retain interior holes and a fragmented selected image");

    struct Trial {std::uint64_t growth,copy_peak,peak,prefix_growth;unsigned held_writes;};
    const auto run=[&](bool early,unsigned release_after,std::uint64_t provider_limit,std::uint64_t budget=0,
        std::uint64_t prefix_budget=0) {
      auto backing=DenseTailRam::replay(*seed);
      backing->bytes.capacity=provider_limit;
      auto session=NativeVolumeFile::resume(backing,id(81),raw);
      const auto handle=session.open("payload",{true,true,false});
      std::optional<NativeFilesystemSnapshot> pin(session.snapshot());
      const auto sequence=pin->sequence(),inode=pin->stat("payload").inode;
      const auto reads=backing->bytes.read_calls,calls=backing->bytes.calls,admissions=backing->admission_calls();
      const auto forecast=session.estimate_dense_reclaim(budget);
      std::optional<std::uint64_t> release_forecast;
      if(forecast && early && release_after<full_hold && forecast->early_file_end_after_release_bound) {
        const auto prefix=session.estimate_dense_reclaim(prefix_budget);
        if(prefix && prefix->early_file_end_bound)
          release_forecast=(std::max)(*prefix->early_file_end_bound,*forecast->early_file_end_after_release_bound);
      }
      using Choice=NativeDenseReclaimChoice;
      const auto planned_release=release_after<full_hold?std::optional{prefix_budget}:std::nullopt;
      const NativeDenseReclaimQuery query{budget,64,provider_limit,planned_release};
      const auto advice=session.advise_dense_reclaim(query);
      if(forecast) {
        const auto expected_copy=planned_release?release_forecast:forecast->early_file_end_bound;
        require(advice.append_file_end_bound==forecast->deferred_file_end_bound && advice.copy_file_end_bound==expected_copy &&
            advice.choice==Choice::append_in_place,"fragmented advice disagrees with either full-schedule forecast");
        if(prefix_budget)require(session.advise_dense_reclaim({budget,1,provider_limit,prefix_budget}).choice==Choice::unavailable,
            "fragmented advisor spent more work than the shared prefix budget");
      }
      require(forecast && forecast->source_mapped_bytes==allocated && forecast->file_end==initial_file.file_end &&
          backing->bytes.read_calls==reads && backing->bytes.calls==calls && backing->admission_calls()==admissions,
          "forecast failed to price the fragmented map without provider I/O");
      if(early) {
        require(stage_compaction(session,84)==Reclaim::ready &&
            session.advance_persistent_reclamation({})==Reclaim::published &&
            session.advance_persistent_reclamation({})==Reclaim::pinned,"failed to publish with a retained reader");
      }
      const auto copy_peak=backing->peak_admitted_end();
      const auto before=session.indexed_volume_space();
      unsigned writes=0,held_writes=0;
      std::uint64_t held_peak=copy_peak;
      std::uint64_t prefix_growth=0;
      bool refused=false;
      const auto close_reader=[&] {
        require(pin && pin->read("payload",0,kNativeExtentBytes)==initial,"held reader changed on the fragmented map");
        pin.reset();
        if(early)release_inactive(session);
      };
      const auto verify_replay=[&] {
        const auto reopened=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),id(81));
        const auto& view=reopened.filesystem();
        const auto& expected=writes?burst[writes-1]:initial;
        view.verify_all();
        require(reopened.info().selection==session.volume_info().selection && view.sequence()==sequence+writes &&
            view.stat("payload").inode==inode && view.read("payload",0,kNativeMaxReadBytes)==expected &&
            view.read("witness",0,1000)==witness_bytes,"fragmented volume did not recover the acknowledged trace");
      };
      for(;writes<burst.size();) {
        if(pin && writes==release_after)close_reader();
        const auto writes_before=backing->bytes.calls;
        try {
          const auto& bytes=burst[writes];
          require(session.write(handle,0,bytes).bytes==bytes.size(),"short write on the fragmented map");
        }catch(const NativeFsError& error) {
          if(!pin || refused || !early || error.code()!=NativeFsErrorCode::limit ||
              std::string_view(error.what())!="RAM admission")throw;
          require(backing->bytes.calls==writes_before && session.snapshot().sequence()==sequence+writes,
              "provider refusal changed the selected checkpoint");
          verify_replay();
          refused=true;
          close_reader();
          continue;
        }
        ++writes;
        if(writes==2)prefix_growth=before.free_bytes-session.indexed_volume_space().free_bytes;
        if(pin) {
          held_writes=writes;
          held_peak=backing->peak_admitted_end();
        }
      }
      if(pin)close_reader();
      const auto after=session.indexed_volume_space();
      const auto growth=before.free_bytes-after.free_bytes;
      const auto peak=backing->peak_admitted_end();
      const auto predicted=early?forecast->early_file_end_bound:forecast->deferred_file_end_bound;
      if(budget)require(growth<=budget && predicted && peak<=*predicted,
          "fragmented workload exceeded its protected growth or file-end bound");
      if(budget && early && release_after<full_hold)
        require(!refused && held_writes==release_after && release_forecast && peak<=*release_forecast &&
            *release_forecast<=provider_limit,"release forecast did not cover the planned reader lifetime");
      session.cleanup(handle,false);
      session.close(handle);
      verify_replay();
      std::cout<<"dense_fragmented_reclaim unit="<<unit<<" early="<<early<<" release_after="<<release_after
          <<" held_writes="<<held_writes<<" refused="<<refused<<" provider_limit="<<provider_limit
          <<" growth="<<growth<<" budget="<<budget<<" forecast="<<predicted.value_or(0)
          <<" release_forecast="<<release_forecast.value_or(0)<<" prefix_budget="<<prefix_budget
          <<" shadow_choice="<<static_cast<unsigned>(advice.choice)
          <<" copy_peak="<<copy_peak<<" held_peak="<<held_peak<<" peak="<<peak
          <<" source_bytes="<<allocated<<" interior_bytes="<<initial_file.interior_reusable_bytes<<'\n';
      return Trial{growth,copy_peak,peak,prefix_growth,held_writes};
    };

    const auto deferred=run(false,full_hold,kStoreMaxPhysicalBytes);
    const auto retained=run(true,full_hold,kStoreMaxPhysicalBytes);
    const auto budget=(std::max)(deferred.growth,retained.growth);
    const auto cap=(std::max)(deferred.peak,retained.copy_peak);
    require(retained.peak>cap,"fragmented burst missed the provider pressure boundary");
    const auto deferred_capped=run(false,full_hold,cap,budget);
    const auto early_retained=run(true,full_hold,cap,budget);
    const auto early_closed=run(true,0,cap,budget);
    const auto early_half=run(true,2,cap,budget,retained.prefix_growth);
    require(deferred_capped.held_writes==full_hold && early_retained.held_writes<full_hold &&
        early_closed.held_writes==0 && early_half.held_writes==2,
        "fragmented release timings did not exercise the intended pin lifetimes");
  }
}

void dense_reclaim_growth_history() {
  for(auto unit:{4096U,65536U}) {
    auto backing=std::make_shared<DenseTailRam>();
    backing->bytes.failure_unit=unit;
    auto session=NativeVolumeFile::create_dense(backing,backing->bytes.capacity,id(81),id(82),limits,raw);
    session.create_entry("payload");
    const auto handle=session.open("payload",{true,true,false});
    Bytes expected;
    const auto append_floor=[&] {
      const auto space=session.indexed_volume_space();
      return space.total_bytes-space.free_bytes;
    };
    const auto write=[&](std::uint64_t offset,const Bytes& payload,const auto& publish) {
      const auto before=append_floor();
      const auto image=session.volume_info().selection.image_identity;
      const auto acknowledged=publish(offset,payload);
      const auto& growth=acknowledged.transaction.indexed_append;
      require(acknowledged.offset==offset && acknowledged.bytes==payload.size() && growth && growth->image==image &&
          growth->protected_bytes==append_floor()-before && append_floor()==acknowledged.transaction.storage.physical_end,
          "acknowledged append growth disagrees with the image boundary");
      expected.resize((std::max)(expected.size(),static_cast<std::size_t>(offset+payload.size())));
      std::ranges::copy(payload,expected.begin()+static_cast<std::ptrdiff_t>(offset));
      return *growth;
    };
    const auto regular=[&](auto at,const Bytes& payload){return session.write(handle,at,payload);};
    const auto with_result=[&](auto at,const Bytes& payload){return session.write_result(handle,at,payload);};
    const auto with_storage=[&](auto at,const Bytes& payload){return session.write_storage_result(handle,at,payload);};
    std::uint64_t recent_max=0;
    for(unsigned sample=0;sample<8;++sample) {
      const auto growth=write(0,data(12289,1030+sample),regular);
      recent_max=(std::max)(recent_max,growth.protected_bytes);
    }
    const auto before_metadata=append_floor();
    const auto witness=session.create_entry("witness");
    require(witness.indexed_append && witness.indexed_append->image==id(82) &&
        witness.indexed_append->protected_bytes==append_floor()-before_metadata,
        "metadata append was omitted from its own transaction");
    const auto stable=write(0,data(12289,1119),with_result);
    require(stable.protected_bytes<=recent_max,"steady write exceeded its observed range");

    const auto before_noop=append_floor(),calls=backing->bytes.calls;
    const auto ignored=session.write(handle,kNativeExtentBytes,data(16,1120),{false,true});
    require(!ignored.bytes && !ignored.transaction.indexed_append && append_floor()==before_noop &&
        backing->bytes.calls==calls,"a no-op write reported protected append growth");
    {
      const auto oversized=data(3*kNativeExtentBytes,1121);
      const auto original_capacity=backing->bytes.capacity;
      backing->bytes.capacity=backing->extent();
      std::optional<PagedStoreAppendDemand> live_demand;
      try {
        (void)session.write(handle,0,oversized);
        throw std::runtime_error("live demand fixture did not reach provider refusal");
      }catch(const NativeFsError& error) {
        live_demand=error.append_demand();
        require(error.code()==NativeFsErrorCode::limit && live_demand && backing->bytes.calls==calls &&
            live_demand->append_floor==before_noop,"live provider refusal lost its append floor");
      }
      backing->bytes.capacity=original_capacity;
      auto copy=DenseTailRam::replay(*backing);
      auto control=NativeVolumeFile::resume(copy,id(81),raw);
      const auto file=control.open("payload",{true,true,false});
      const auto generation=control.snapshot().storage_info().generation;
      require(generation==session.snapshot().storage_info().generation,"demand control changed the source checkpoint");
      const auto space=control.indexed_volume_space();
      const auto floor=space.total_bytes-space.free_bytes;
      const auto live_estimate=control.estimate_refused_dense_append(*live_demand,64);
      require(live_estimate.has_value()==(floor==before_noop),"same-generation reopen accepted a stale floor");
      const auto prior_calls=copy->bytes.calls;
      const auto capacity=copy->bytes.capacity;
      copy->bytes.capacity=copy->extent();
      std::optional<PagedStoreAppendDemand> demand;
      try {
        (void)control.write(file,0,oversized);
        throw std::runtime_error("growth fixture failed to reproduce a refused append");
      }catch(const NativeFsError& error) {
        demand=error.append_demand();
        require(error.code()==NativeFsErrorCode::limit && !error.append_shortfall_bytes() && demand &&
            demand->image==id(82) && demand->source_generation==generation && demand->append_floor==floor &&
            copy->bytes.calls==prior_calls && control.indexed_volume_space().free_bytes==space.free_bytes &&
            control.read(file,0,kNativeMaxReadBytes)==expected,"provider refusal changed the acknowledged state or lost its demand");
      }
      const auto reads=copy->bytes.read_calls,admissions=copy->admission_calls(),samples=copy->growth_samples();
      const auto in_place=control.estimate_refused_dense_append(*demand,64);
      require(in_place && in_place->image_fits && in_place->file_end_bound &&
          in_place->file_end==copy->extent() && *in_place->file_end_bound>copy->extent() &&
          *in_place->file_end_bound<=capacity && copy->bytes.read_calls==reads &&
          copy->admission_calls()==admissions && copy->growth_samples()==samples && copy->bytes.calls==prior_calls,
          "exact refusal did not price current allocation without provider I/O");
      auto stale=*demand;
      stale.image=id(84);
      require(!control.estimate_refused_dense_append(stale,64) && !control.estimate_refused_dense_append(*demand,0),
          "in-place refusal estimate accepted an unrelated image or an empty budget");
      auto oversized_plan=*demand;
      oversized_plan.required_end=space.total_bytes+unit;
      const auto overflow=control.estimate_refused_dense_append(oversized_plan,64);
      require(overflow && !overflow->image_fits && !overflow->file_end_bound,
          "in-place refusal estimate ignored the configured image limit");
      const auto without_growth=control.observe_dense_provider_space();
      require(without_growth && without_growth->file_end==in_place->file_end &&
          without_growth->provider_file_end==without_growth->file_end,"zero provider growth lost the verified EOF");
      const auto unfunded=control.estimate_refused_dense_append(*demand,64,without_growth);
      require(unfunded && unfunded->file_end_bound==in_place->file_end_bound &&
          unfunded->minimum_retirement_bytes && *unfunded->minimum_retirement_bytes>0 &&
          *unfunded->minimum_retirement_bytes%kStoreCommitUnit==0 && !in_place->minimum_retirement_bytes,
          "refused append lost its aligned retirement shortfall");
      const auto stale_sample=control.estimate_refused_dense_append(*demand,64,
          NativeDenseProviderSpace{without_growth->file_end-1,without_growth->provider_file_end});
      const auto too_small=control.estimate_refused_dense_append(*demand,64,
          NativeDenseProviderSpace{without_growth->file_end,without_growth->file_end-1});
      const auto no_image_room=control.estimate_refused_dense_append(oversized_plan,64,without_growth);
      require(stale_sample && too_small && no_image_room && !stale_sample->minimum_retirement_bytes &&
          !too_small->minimum_retirement_bytes && !no_image_room->minimum_retirement_bytes,
          "unusable capacity reported a retirement shortfall");
      copy->bytes.capacity=without_growth->file_end-1;
      require(!control.observe_dense_provider_space(),"unavailable reserve reported a provider ceiling");
      copy->bytes.capacity=*in_place->file_end_bound;
      require(!copy->observe_growth_end(without_growth->file_end-1),"provider sampled against a stale EOF");
      const auto restored=control.observe_dense_provider_space();
      require(restored && restored->file_end==without_growth->file_end &&
          restored->provider_file_end==*in_place->file_end_bound && copy->growth_samples()==samples+4 &&
          copy->bytes.read_calls==reads && copy->admission_calls()==admissions && copy->bytes.calls==prior_calls,
          "provider observations attempted admission, read payload data or missed the changed capacity");
      const auto funded=control.estimate_refused_dense_append(*demand,64,restored);
      const auto just_below=control.estimate_refused_dense_append(*demand,64,
          NativeDenseProviderSpace{restored->file_end,restored->provider_file_end-1});
      require(funded && funded->minimum_retirement_bytes==0 && just_below &&
          just_below->minimum_retirement_bytes==kStoreCommitUnit && copy->bytes.read_calls==reads &&
          copy->admission_calls()==admissions && copy->bytes.calls==prior_calls,
          "retirement shortfall disagrees with the byte below the provider threshold");
      const auto written=control.write(file,0,oversized);
      require(written.bytes==oversized.size() && written.transaction.storage.physical_end==demand->required_end &&
          control.read(file,0,kNativeMaxReadBytes)==oversized && copy->peak_admitted_end()==*in_place->file_end_bound &&
          !control.estimate_refused_dense_append(*demand,64),"retry disagrees with the estimate or retained stale advice");
      const auto after_retry=control.observe_dense_provider_space();
      require(after_retry && after_retry->file_end==restored->provider_file_end &&
          after_retry->provider_file_end==after_retry->file_end,"provider did not observe the new EOF after retry");
      control.cleanup(file,false);
      control.close(file);
      std::cout<<"dense_append_demand unit="<<unit<<" live_floor="<<before_noop<<" reopened_floor="<<floor
          <<" source_generation="<<generation<<" required_end="<<demand->required_end<<'\n';
      std::cout<<"dense_refused_append unit="<<unit<<" floor="<<floor<<" current_end="<<in_place->file_end
          <<" projected_end="<<*in_place->file_end_bound<<" admitted_end="<<copy->peak_admitted_end()
          <<" live_receipt_current="<<live_estimate.has_value()<<'\n';
      std::cout<<"dense_provider_space unit="<<unit<<" zero_growth_end="<<without_growth->provider_file_end
          <<" restored_end="<<restored->provider_file_end<<" actual_retry_end="<<after_retry->file_end<<'\n';
    }

    const auto expanded=write(kNativeExtentBytes-80,data(80,1122),with_storage);
    const auto crossed=write(kNativeExtentBytes-64,data(81,1123),with_storage);
    const auto same_request=data(12289,1150);
    const auto widened=write(0,same_request,with_storage);
    require(expanded.protected_bytes>recent_max && crossed.protected_bytes>recent_max && widened.protected_bytes>recent_max,
        "growth fixture did not expose an unseen write footprint");
    for(unsigned extra=0;extra<8 && !session.persistent_reclamation_pending();++extra)
      (void)write(0,data(12289,1124+extra),regular);
    std::optional<NativeFilesystemSnapshot> old(session.snapshot());
    const auto retained=expected;
    require(stage_compaction(session,83)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published &&
        session.advance_persistent_reclamation({})==Reclaim::pinned,"growth fixture did not publish with a retained reader");
    const auto next=write(0,data(12289,1151),with_storage);
    require(next.image==id(83) && next.image!=stable.image && old->identity()==stable.image &&
        retained!=expected && old->read("payload",0,kNativeMaxReadBytes)==retained,
        "append growth crossed the image handoff");
    old.reset();
    release_inactive(session);
    session.cleanup(handle,false);
    session.close(handle);
    const auto reopened=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),id(81));
    reopened.filesystem().verify_all();
    require(reopened.filesystem().read("payload",0,kNativeMaxReadBytes)==expected &&
        reopened.filesystem().stat("witness").logical_bytes==0,"growth replay changed acknowledged bytes");
    std::cout<<"dense_reclaim_growth unit="<<unit<<" history_max="<<recent_max<<" steady="<<stable.protected_bytes
        <<" one_extent_growth="<<expanded.protected_bytes<<" cross_extent_growth="<<crossed.protected_bytes
        <<" same_request_wider_extent="<<widened.protected_bytes<<" after_handoff="<<next.protected_bytes
        <<" metadata_only="<<witness.indexed_append->protected_bytes
        <<" refused_preserved=1 noop_empty=1 image_reset=1\n";
  }
}

void dense_automatic_refusal_estimate() {
  const auto backing=std::make_shared<DenseTailRam>();
  constexpr StoreCompressionOptions automatic{StoreCompressionMode::automatic,3,false};
  auto session=NativeVolumeFile::create_dense(backing,backing->bytes.capacity,id(81),id(82),limits,automatic);
  session.create_entry("payload");
  const auto handle=session.open("payload",{true,true,false});
  const Bytes payload(4*kNativeExtentBytes,std::byte{0x68});
  backing->bytes.capacity=0;
  std::optional<PagedStoreAppendDemand> demand;
  try {
    (void)session.write(handle,0,payload);
    throw std::runtime_error("compressed refusal fixture admitted an exhausted provider");
  }catch(const NativeFsError& error) {
    demand=error.append_demand();
    require(error.code()==NativeFsErrorCode::limit && demand,"automatic refusal fixture lost the completed plan");
  }
  const auto reads=backing->bytes.read_calls,admissions=backing->admission_calls();
  const auto calls=backing->bytes.calls;
  const auto estimate=session.estimate_refused_dense_append(*demand,64);
  require(estimate && estimate->image_fits && estimate->file_end_bound && backing->bytes.read_calls==reads &&
      backing->bytes.calls==calls && backing->admission_calls()==admissions,"exact encoded demand was not priced in place");
  const auto image_growth=demand->required_end-demand->append_floor;
  if(store_zstd_available())require(image_growth<payload.size(),"codec build did not produce the expected compressed extent");
  backing->bytes.capacity=*estimate->file_end_bound;
  const auto written=session.write(handle,0,payload);
  require(written.transaction.storage.physical_end==demand->required_end &&
      backing->peak_admitted_end()==*estimate->file_end_bound && session.read(handle,0,kNativeMaxReadBytes)==payload,
      "compressed retry disagrees with the settled allocation forecast");
  session.cleanup(handle,false);
  session.close(handle);
  std::cout<<"dense_refused_append_codec zstd="<<store_zstd_available()<<" payload="<<payload.size()<<" image_growth="<<image_growth
      <<" projected_end="<<*estimate->file_end_bound<<" admitted_end="<<backing->peak_admitted_end()<<'\n';
}

void dense_cleanup_provider_capacity() {
  constexpr auto unit=kStoreCommitUnit;
  constexpr std::uint64_t stamp=133700000000000011ULL;
  constexpr std::string_view path="payload";
  const auto security=native_security_fixture::descriptor();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,0x10},security};
  const NativeCleanupMetadata cleanup{stamp+17,true,false,true,true};
  for(const auto failure_unit:{4096U,65536U})for(unsigned seed_writes:{12U,13U,14U,15U}) {
    auto backing=std::make_shared<DenseTailRam>();
    backing->bytes.failure_unit=failure_unit;
    auto session=NativeVolumeFile::create_dense(backing,backing->bytes.capacity,id(90),id(1),limits,raw,
        NativeDispositionPolicy::windows_global,root);
    NativePreparedCreateOptions options;
    options.access={true,true,false};
    const auto file=session.create_prepared_storage(path,false,{stamp,stamp,stamp,stamp,0x20},security,0,options).handle;
    session.adopt_prepared(file);
    Bytes expected;
    for(unsigned edit=0;edit<seed_writes;++edit) {
      expected=data(8192,221+edit);
      require(session.write(file,0,expected).bytes==expected.size(),"cleanup pressure seed did not complete");
      session.flush(file);
    }
    const auto held=session.snapshot();
    const auto sequence=held.sequence();
    const auto inode=held.stat(path).inode;
    const auto ceiling=backing->extent();
    backing->bytes.capacity=ceiling;
    const auto calls=backing->bytes.calls;
    const auto expected_units=failure_unit==65536?2U:(seed_writes+1)%2;
    const auto expected_shortfall=expected_units*unit;
    std::optional<PagedStoreAppendDemand> demand;
    try {
      session.cleanup(file,false,cleanup);
    } catch(const NativeFsError& error) {
      require(error.code()==NativeFsErrorCode::limit && !error.append_shortfall_bytes() &&
          std::string_view(error.what())=="RAM admission" && error.append_demand() &&
          !session.poisoned() && backing->bytes.calls==calls && session.snapshot().sequence()==sequence,
          "cleanup pressure changed committed state or hit the wrong limit");
      demand=error.append_demand();
    }
    require(demand.has_value()==(expected_shortfall!=0),"cleanup capacity changed across a known allocation boundary");
    if(demand) {
      {
        const auto durable=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),id(90));
        const auto& view=durable.filesystem();
        require(view.sequence()==sequence && view.read(path,0,kNativeMaxReadBytes)==expected &&
            view.basic_metadata(inode)==held.basic_metadata(inode),"refused cleanup changed the checked checkpoint");
      }
      const auto provider=session.observe_dense_provider_space();
      const auto quote=session.estimate_refused_dense_append(*demand,64,provider);
      require(provider && provider->provider_file_end==ceiling && quote &&
          quote->file_end_bound==ceiling+expected_shortfall && quote->minimum_retirement_bytes==expected_shortfall,
          "exact cleanup quote did not bind the provider refusal");
      const auto fences=backing->bytes.flushes;
      NativeDenseInteriorScan scan;
      const auto retired=session.advance_dense_interior_retirement(scan,4096,256,{},expected_shortfall/unit);
      require(retired.progress==NativeDenseInteriorRetirementProgress::complete &&
          retired.retired_mapped_bytes==expected_shortfall && backing->bytes.flushes==fences+2 &&
          session.snapshot().sequence()==sequence,"bounded retirement did not fund cleanup at the original checkpoint");
      const auto repriced=session.estimate_refused_dense_append(*demand,64,provider);
      require(repriced && repriced->minimum_retirement_bytes==0 && repriced->file_end_bound==ceiling,
          "cleanup shortfall remained after bounded retirement");
      session.cleanup(file,false,cleanup);
    }
    session.close(file);
    const auto reopened=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),id(90));
    const auto& view=reopened.filesystem();
    view.verify_all();
    const auto basic=view.basic_metadata(inode),older=held.basic_metadata(inode);
    require(basic && older && older->last_write_time!=cleanup.utc_time && basic->last_write_time==cleanup.utc_time &&
        basic->change_time==cleanup.utc_time && view.read(path,0,kNativeMaxReadBytes)==expected &&
        held.read(path,0,kNativeMaxReadBytes)==expected && backing->extent()==ceiling,
        "cleanup recovery lost the selected or held data at the original ceiling");
    std::cout<<"dense_cleanup_pressure unit="<<failure_unit<<" seed_writes="<<seed_writes<<" ceiling="<<ceiling
        <<" refused="<<demand.has_value()<<" retired="<<expected_shortfall<<" exact=1\n";
  }
}

void dense_write_and_cleanup_capacity() {
  constexpr auto unit=kStoreCommitUnit;
  constexpr std::uint64_t stamp=133700000000000011ULL;
  constexpr std::string_view path="payload.bin";
  constexpr std::string_view sibling="peer/other.bin";
  const auto volume=id(90);
  const auto security=native_security_fixture::descriptor();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,0x10},security};
  struct Contexts {bool distinct;unsigned neighbors;};
  constexpr std::array cases{Contexts{false,0},Contexts{true,0},Contexts{true,48}};
  for(const auto [distinct,neighbors]:cases)for(const auto retired_units:{2U,4U,6U}) {
    auto backing=std::make_shared<DenseTailRam>();
    backing->bytes.failure_unit=unit;
    const auto image_limits=distinct?PagedStoreLimits{16ULL*1024*1024}:limits;
    auto session=NativeVolumeFile::create_dense(backing,backing->bytes.capacity,volume,id(1),image_limits,raw,
        NativeDispositionPolicy::windows_global,root);
    NativePreparedCreateOptions options;
    options.access={true,true,false};
    const auto first=session.create_prepared_storage(path,false,{stamp,stamp,stamp,stamp,0x20},security,0,options).handle;
    session.adopt_prepared(first);
    NativeFileHandle second;
    if(distinct) {
      session.create_entry("peer",true);
      second=session.create_prepared_storage(sibling,false,{stamp,stamp,stamp,stamp,0x20},security,0,options).handle;
      session.adopt_prepared(second);
      for(unsigned entry=0;entry<neighbors;++entry)session.create_entry("peer/other-"+std::to_string(entry));
    } else second=session.open(path,{true,true,false});
    const auto write=[&](const NativeFileHandle& handle,std::uint64_t offset,std::span<const std::byte> bytes) {
      require(session.write(handle,offset,bytes).bytes==bytes.size(),"combined reserve write was incomplete");
      session.flush(handle);
    };
    auto peer_data=distinct?data(8192,220):Bytes{};
    if(distinct)write(second,0,peer_data);
    for(unsigned edit=221;edit<233;++edit)write(first,0,data(8192,edit));
    auto retained=std::optional{session.snapshot()};
    auto expected=data(8192,232);
    const auto primer=data(4096,233);
    write(second,4096,primer);
    require(retained->read(path,0,8192)==expected,"combined reserve primer changed the earlier reader");
    if(distinct)require(retained->read(sibling,0,8192)==peer_data,"combined reserve primer changed the earlier peer");
    auto& primed=distinct?peer_data:expected;
    std::ranges::copy(primer,primed.begin()+4096);
    const auto ceiling=backing->extent();
    backing->bytes.capacity=ceiling;
    const auto input=data(4096,234);
    const auto refused=[&](auto operation) -> std::optional<PagedStoreAppendDemand> {
      const auto before=session.snapshot().sequence();
      const auto calls=backing->bytes.calls;
      try {
        operation();
        return {};
      } catch(const NativeFsError& error) {
        require(error.code()==NativeFsErrorCode::limit && error.append_demand() && !error.append_shortfall_bytes() &&
            !session.poisoned() && backing->bytes.calls==calls && session.snapshot().sequence()==before,
            "combined reserve refusal changed an acknowledged checkpoint or hit the wrong limit");
        return error.append_demand();
      }
    };
    const auto demand=refused([&]{write(first,0,input);});
    const auto provider=session.observe_dense_provider_space();
    const auto quote=demand?session.estimate_refused_dense_append(*demand,64,provider):std::nullopt;
    require(provider && provider->provider_file_end==ceiling && quote && quote->minimum_retirement_bytes==2*unit,
        "combined reserve did not start with the same two-unit data shortfall");
    retained.reset();
    NativeDenseInteriorScan scan;
    const auto fences=backing->bytes.flushes;
    const auto retirement=session.advance_dense_interior_retirement(scan,4096,256,{},retired_units);
    const auto repriced=session.estimate_refused_dense_append(*demand,64,provider);
    require(retirement.progress==NativeDenseInteriorRetirementProgress::complete &&
        retirement.retired_mapped_bytes==retired_units*unit && backing->bytes.flushes==fences+2 &&
        repriced && repriced->minimum_retirement_bytes==0,"combined reserve did not make the quoted data append fit");
    write(first,0,input);
    std::ranges::copy(input,expected.begin());
    const auto after_data=session.snapshot();
    const auto inode=after_data.stat(path).inode;
    unsigned completed=0;
    std::uint64_t remaining=0;
    for(const auto handle:{first,second}) {
      const NativeCleanupMetadata metadata{stamp+31+completed,true,false,true,true};
      if(const auto cleanup=refused([&]{session.cleanup(handle,false,metadata);})) {
        const auto next=session.estimate_refused_dense_append(*cleanup,64,provider);
        require(next && next->minimum_retirement_bytes==2*unit,"combined reserve lost a Cleanup shortfall");
        remaining=*next->minimum_retirement_bytes;
        break;
      }
      session.close(handle);
      ++completed;
    }
    require(completed==(retired_units-2)/2 && remaining==(retired_units==6?0:2*unit),
        "combined reserve did not fund the expected number of closes");
    const auto recovered=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),volume);
    const auto& view=recovered.filesystem();
    view.verify_all();
    const auto current=view.basic_metadata(inode),older=after_data.basic_metadata(inode);
    const auto updates=distinct?(std::min)(completed,1U):completed;
    const auto expected_stamp=updates?stamp+30+updates:stamp;
    require(current && older && current->last_write_time==expected_stamp && current->change_time==expected_stamp &&
        older->last_write_time==stamp && older->change_time==stamp && view.read(path,0,8192)==expected &&
        after_data.read(path,0,8192)==expected && backing->extent()==ceiling &&
        view.sequence()==after_data.sequence()+completed,"combined reserve recovery changed acknowledged data or times");
    if(distinct) {
      const auto peer=view.basic_metadata(view.stat(sibling).inode);
      const auto peer_stamp=completed==2?stamp+32:stamp;
      require(peer && peer->last_write_time==peer_stamp && peer->change_time==peer_stamp &&
          view.read(sibling,0,8192)==peer_data && after_data.read(sibling,0,8192)==peer_data,
          "combined reserve recovery changed a separate inode's data or times");
    }
    std::cout<<"dense_write_cleanup_reserve retired_units="<<retired_units<<" ceiling="<<ceiling
        <<" cleanups="<<completed<<" remaining_cleanup_bytes="<<remaining<<" exact=1";
    if(distinct)std::cout<<" distinct_inodes=1 neighbors="<<neighbors;
    std::cout<<'\n';
  }
}

void dense_lifecycle_reserve() {
  constexpr auto unit=kStoreCommitUnit;
  constexpr std::uint64_t stamp=133700000000000011ULL;
  constexpr std::string_view path="payload.bin";
  constexpr std::uint64_t reservation=131072;
  const auto volume=id(90);
  const auto security=native_security_fixture::descriptor();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,0x10},security};
  const NativeCleanupMetadata cleanup{stamp+23,true,false,true,true};
  const auto input=data(8192,233),prior_data=data(8192,232);
  using Progress=NativeDenseInteriorRetirementProgress;
  for(const auto failure_unit:{4096U,65536U})for(const bool deleting:{false,true})
      for(const bool keep_reader:{false,true})for(const bool fund_early:{false,true}) {
    auto backing=std::make_shared<DenseTailRam>();
    backing->bytes.failure_unit=failure_unit;
    auto session=NativeVolumeFile::create_dense(backing,backing->bytes.capacity,volume,id(1),limits,raw,
        NativeDispositionPolicy::windows_global,root);
    NativePreparedCreateOptions options;
    options.access={true,true,true};
    options.initial_delete.on_cleanup=deleting;
    const auto file=session.create_prepared_storage(path,false,{stamp,stamp,stamp,stamp,0x20},security,reservation,options).handle;
    session.adopt_prepared(file);
    const auto write=[&](std::span<const std::byte> bytes) {
      require(session.write(file,0,bytes).bytes==bytes.size(),"lifecycle reserve write was incomplete");
      session.flush(file);
    };
    for(unsigned edit=221;edit<233;++edit)write(data(8192,edit));
    const auto inode=session.snapshot().stat(path).inode;
    const auto held=keep_reader?std::optional{session.snapshot()}:std::nullopt;
    const auto ceiling=backing->extent();
    backing->bytes.capacity=ceiling;
    unsigned retired=0,retirement_fences=0;
    const auto retire=[&](unsigned units) {
      NativeDenseInteriorScan scan;
      const auto fences=backing->bytes.flushes,calls=backing->bytes.calls;
      const auto step=session.advance_dense_interior_retirement(scan,4096,256,{},units);
      if(step.progress==Progress::unavailable) {
        require(!step.retired_mapped_bytes && backing->bytes.calls==calls && backing->bytes.flushes==fences,
            "unavailable lifecycle retirement changed the provider");
        return false;
      }
      require(step.progress==Progress::complete && step.retired_mapped_bytes==units*unit &&
          backing->bytes.flushes==fences+2 && backing->extent()==ceiling,"lifecycle retirement changed the quoted budget");
      retired+=units;
      retirement_fences+=2;
      return true;
    };
    const auto allowance=failure_unit==4096?1U:(deleting?6U:4U);
    if(fund_early)require(retire(allowance),"early lifecycle retirement could not fund the close path");
    const auto attempt=[&](auto operation) {
      const auto sequence=session.snapshot().sequence();
      const auto calls=backing->bytes.calls;
      try {
        operation();
        return true;
      } catch(const NativeFsError& error) {
        require(!fund_early && error.code()==NativeFsErrorCode::limit && error.append_demand() &&
            !error.append_shortfall_bytes() && !session.poisoned() && backing->bytes.calls==calls &&
            session.snapshot().sequence()==sequence,"lifecycle attempt missed the prepublication boundary");
        const auto provider=session.observe_dense_provider_space();
        const auto quote=session.estimate_refused_dense_append(*error.append_demand(),64,provider);
        const unsigned units=failure_unit==4096?1U:2U;
        require(provider && provider->provider_file_end==ceiling && quote && quote->minimum_retirement_bytes==units*unit,
            "lifecycle attempt lost its exact provider shortfall");
        if(!retire(units))return false;
        operation();
        return true;
      }
    };
    require(attempt([&]{write(input);}),"lifecycle reserve could not fund the initial write");
    const bool cleaned=attempt([&]{session.cleanup_event(file,deleting,{cleanup,!deleting});});
    const bool closed=cleaned && attempt([&]{session.close(file);});
    const bool all_admitted=fund_early || failure_unit==4096 || (!deleting && !keep_reader);
    require(closed==all_admitted && cleaned==(all_admitted || (deleting && !keep_reader)) &&
        session.stats().contexts==static_cast<unsigned>(!closed) && backing->extent()==ceiling,
        "lifecycle results differed between reactive pricing and early reserve");
    if(held)require(held->read(path,0,8192)==prior_data && held->allocation_info(inode).reserved_bytes==reservation,
        "lifecycle reserve changed the retained file");
    const auto recovered=NativeVolumeFile::inspect(DenseTailRam::replay(*backing),volume);
    const auto& view=recovered.filesystem();
    view.verify_all();
    require(view.needs_session_recovery()==(deleting && cleaned && !closed),"lifecycle recovery found the wrong pending work");
    if(deleting && cleaned) {
      try {
        (void)view.stat(path);
        throw std::runtime_error("lifecycle recovery restored an unlinked name");
      } catch(const NativeFsError& error) {require(error.code()==NativeFsErrorCode::not_found,"lifecycle recovered name lookup failed");}
    }
    if(!deleting || !closed) {
      const auto state=view.allocation_info(inode);
      require(state.reserved_bytes==(!deleting && cleaned?input.size():reservation) && state.info.basic &&
          state.info.basic->last_write_time==(cleaned?cleanup.utc_time:stamp) && view.read_inode(inode,0,8192)==input,
          "lifecycle recovery lost acknowledged data, capacity or timestamps");
    }
    if(view.needs_session_recovery())for(const auto growth_units:{0U,1U,2U}) {
      auto durable=DenseTailRam::replay(*backing);
      durable->bytes.capacity=ceiling+growth_units*unit;
      bool resumed=false;
      try {
        auto reopening=NativeVolumeFile::resume(durable,volume,raw,NativeDispositionPolicy::windows_global);
        const auto selected=reopening.snapshot();
        selected.verify_all();
        require(growth_units==2 && selected.sequence()>view.sequence() && !selected.needs_session_recovery() &&
            durable->extent()==ceiling+2*unit,"writable restart did not retire the detached inode at the expected capacity");
        resumed=true;
      } catch(const NativeFsError& error) {
        require(growth_units<2 && error.code()==NativeFsErrorCode::limit && durable->extent()==ceiling,
            "writable restart failed outside its capacity boundary");
        const auto after=NativeVolumeFile::inspect(durable,volume);
        after.filesystem().verify_all();
        require(after.filesystem().sequence()==view.sequence() && after.filesystem().needs_session_recovery() &&
            after.filesystem().read_inode(inode,0,8192)==input,"refused restart lost the detached lifetime");
      }
      std::cout<<"dense_lifecycle_restart growth_units="<<growth_units<<" resumed="<<resumed
          <<" eof="<<durable->extent()<<" exact=1\n";
    }
    std::cout<<"dense_lifecycle_reserve unit="<<failure_unit<<" deleting="<<deleting<<" held="<<keep_reader
        <<" early="<<fund_early<<" ceiling="<<ceiling<<" retired_units="<<retired<<" fences="<<retirement_fences
        <<" cleaned="<<cleaned<<" closed="<<closed<<" exact=1\n";
  }
}

std::optional<PagedStoreAppendDemand> attempt_dense_inode_reap(NativeFileSession& session,const DenseTailRam& backing) {
  const auto checkpoint=session.snapshot().sequence();
  const auto mutations=backing.bytes.calls;
  const auto admissions=backing.admission_calls();
  try {
    require(session.reclaim_retired_inode(),"expected queued inode retirement");
    return {};
  }catch(const NativeFsError& error) {
    require(error.code()==NativeFsErrorCode::limit && error.append_demand() && !error.append_shortfall_bytes() &&
        !session.poisoned() && backing.bytes.calls==mutations && backing.admission_calls()>admissions &&
        session.snapshot().sequence()==checkpoint && session.retirement_pending(),
        "reaper refusal mutated the backing or lost its retry classification");
    return error.append_demand();
  }
}

void verify_dense_inode_reap(const NativeFileSession& session,const DenseTailRam& backing,StoreIdentity volume,
    const Bytes& kept,std::uint64_t ceiling) {
  const auto checkpoint=session.snapshot().sequence();
  const auto durable=DenseTailRam::replay(backing);
  {
    const auto independent=NativeVolumeFile::inspect(durable,volume);
    independent.filesystem().verify_all();
    require(independent.filesystem().list().size()==1 && independent.filesystem().read("keep",0,static_cast<std::uint32_t>(kept.size()))==kept &&
        independent.filesystem().sequence()==checkpoint,"independent reaper inspection changed acknowledged state");
  }
  const auto reopened=NativeVolumeFile::resume(durable,volume,raw);
  require(reopened.retirement_pending()==session.retirement_pending() && reopened.snapshot().sequence()==checkpoint &&
      durable->extent()==ceiling,"writable restart changed the reaper checkpoint");
}

void dense_reaper_reserve(std::uint32_t failure_unit,unsigned expected_batches) {
  constexpr std::uint64_t stamp=133700000000000011ULL;
  constexpr std::uint64_t maximum_inspection_work=4096;
  constexpr std::size_t maximum_intervals=512;
  constexpr std::uint64_t single_offer_units=8;
  const auto extents=(expected_batches-1)*(kStoreMaxObjects/4)+1;
  const auto security=native_security_fixture::descriptor();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,0x10},security};
  const NativeBasicMetadata basic{stamp,stamp,stamp,stamp,0x20};
  const auto volume=id(81),image=id(82);
  const auto kept=data(31,30);
  auto seed=std::make_shared<DenseTailRam>();
  seed->bytes.failure_unit=failure_unit;
  {
    auto session=NativeVolumeFile::create_dense(seed,seed->bytes.capacity,volume,image,{48ULL*1024*1024},
        raw,NativeDispositionPolicy::windows_global,root);
    session.create_entry("retired",false,basic,security);
    session.create_entry("keep",false,basic,security);
    const auto retired=session.open("retired",{true,true,true});
    for(std::uint64_t block=0;block<extents;++block)
      require(session.write(retired,block*kNativeExtentBytes,data(17,static_cast<unsigned>(block))).bytes==17,
          "retired extent seed was incomplete");
    const auto keep=session.open("keep",{true,true,false});
    require(session.write(keep,0,kept).bytes==kept.size(),"kept extent seed was incomplete");
    session.flush(keep);
    session.cleanup(keep,false);
    session.close(keep);
    session.set_delete(retired,true);
    session.cleanup(retired,true);
    session.close(retired);
  }

  for(const std::string_view arm:{"single","staged","current","superseded"}) {
    auto backing=DenseTailRam::replay(*seed);
    auto session=NativeVolumeFile::resume(backing,volume,raw);
    require(session.retirement_pending(),"fixture lost its deferred retirement");
    const auto ceiling=backing->extent();
    backing->bytes.capacity=ceiling;
    std::optional<NativeFilesystemSnapshot> reader;
    if(arm=="current" || arm=="superseded")reader=session.snapshot();
    unsigned reaped=0,refusals=0,offers=0,pin_deferrals=0;
    while(session.retirement_pending()) {
      const auto checkpoint=session.snapshot().sequence();
      const auto demand=attempt_dense_inode_reap(session,*backing);
      if(!demand) {
        require(++reaped<=expected_batches,"reaper exceeded its expected work");
        continue;
      }
      require(++refusals<=expected_batches,"reaper exceeded its expected refusals");

      const auto provider=session.observe_dense_provider_space();
      const auto quote=session.estimate_refused_dense_append(*demand,128,provider);
      const auto minimum_units=failure_unit==4096?1U:2U;
      require(provider && provider->provider_file_end==ceiling && quote &&
          quote->minimum_retirement_bytes==minimum_units*kStoreCommitUnit,"unexpected reaper shortfall");
      if(offers && arm=="single")break;

      if(reader && reader->sequence()!=checkpoint) {
        NativeDenseInteriorScan deferred_scan;
        const auto reads=backing->bytes.read_calls;
        const auto writes=backing->bytes.calls;
        const auto attempts=backing->admission_calls();
        const auto deferred=session.advance_dense_interior_retirement(
            deferred_scan,maximum_inspection_work,maximum_intervals,{},minimum_units);
        require(arm=="superseded" && deferred.progress==NativeDenseInteriorRetirementProgress::unavailable &&
            !deferred.work_used && !deferred.retired_mapped_bytes && backing->bytes.read_calls==reads &&
            backing->bytes.calls==writes && backing->admission_calls()==attempts && reader->read("keep",0,31)==kept,
            "superseded reader did not defer before backing I/O");
        reader.reset();
        ++pin_deferrals;
      }

      NativeDenseInteriorScan quote_scan,retirement_scan;
      const auto inventory=session.advance_dense_interior_reclaim(quote_scan,maximum_inspection_work,maximum_intervals,{},
          NativeDenseInteriorReaderPolicy::current_checkpoint);
      require(inventory.progress==NativeDenseInteriorProgress::complete && inventory.estimate &&
          inventory.estimate->current_file_bytes==ceiling,"reaper funding inventory was unavailable");
      const auto fences=backing->bytes.flushes;
      const auto reads=backing->bytes.read_bytes;
      const auto expected_units=arm=="single" && failure_unit==65536?single_offer_units:minimum_units;
      const auto retired=session.advance_dense_interior_retirement(retirement_scan,maximum_inspection_work,maximum_intervals,
          inventory.estimate->source,arm=="single"?single_offer_units:minimum_units);
      const auto retirement_reads=backing->bytes.read_bytes-reads;
      require(retired.progress==NativeDenseInteriorRetirementProgress::complete &&
          retired.retired_mapped_bytes==expected_units*kStoreCommitUnit && backing->bytes.flushes==fences+2 &&
          backing->extent()==ceiling,"retirement exceeded the ceiling or missed the expected funding");
      if(reader && arm=="current") {
        require(reader->sequence()==checkpoint && reader->read("keep",0,31)==kept,"current reader changed during retirement");
        reader.reset();
      }
      ++offers;
      std::cout<<"dense_reaper_offer unit="<<failure_unit<<" extents="<<extents<<" arm="<<arm<<" reaped="<<reaped
          <<" shortage="<<minimum_units*kStoreCommitUnit<<" available="<<inventory.estimate->retired_mapped_bytes
          <<" retired="<<retired.retired_mapped_bytes<<" reads="<<retirement_reads<<" work="<<retired.work_used<<'\n';
    }

    const bool pending=arm=="single" && failure_unit==4096 && expected_batches>2;
    const bool pin_deferral=arm=="superseded" && (failure_unit==65536 || expected_batches>2);
    require(session.retirement_pending()==pending && reaped==(pending?1:expected_batches) &&
        pin_deferrals==static_cast<unsigned>(pin_deferral),"reaper retries did not reach their expected checkpoint");
    if(reader)require(reader->read("keep",0,31)==kept,"long-lived reader changed during retirement");
    verify_dense_inode_reap(session,*backing,volume,kept,ceiling);
    std::cout<<"dense_reaper_reserve unit="<<failure_unit<<" extents="<<extents<<" arm="<<arm
        <<" ceiling="<<ceiling<<" reaped="<<reaped<<" refusals="<<refusals<<" offers="<<offers
        <<" pin_deferrals="<<pin_deferrals<<" pending="<<pending<<" exact=1\n";
  }
}

void dense_reaper_multi_inode_reserve(std::uint32_t failure_unit,bool large_first,bool interleaved) {
  constexpr std::uint64_t stamp=133700000000000011ULL;
  constexpr unsigned retirement_quantum=kStoreMaxObjects/4;
  constexpr std::array<std::string_view,3> names{"large","small-a","small-b"};
  constexpr std::array<unsigned,3> extents{2*retirement_quantum+1,retirement_quantum+1,retirement_quantum+1};
  constexpr unsigned expected=7;
  const auto security=native_security_fixture::descriptor();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,0x10},security};
  const NativeBasicMetadata basic{stamp,stamp,stamp,stamp,0x20};
  const auto volume=id(81),image=id(82);
  auto seed=std::make_shared<DenseTailRam>();
  seed->bytes.failure_unit=failure_unit;
  const auto retained=data(31,30);
  {
    auto writer=NativeVolumeFile::create_dense(seed,seed->bytes.capacity,volume,image,{64ULL*1024*1024},
        raw,NativeDispositionPolicy::windows_global,root);
    NativePreparedCreateOptions options;
    options.access={true,true,true};
    std::array<NativeFileHandle,names.size()> files;
    const std::array<unsigned,3> order=large_first?std::array{0U,1U,2U}:std::array{1U,2U,0U};
    for(const auto member:order) {
      files[member]=writer.create_prepared_storage(names[member],false,basic,security,0,options).handle;
      writer.adopt_prepared(files[member]);
    }
    const auto write=[&](unsigned member,unsigned block) {
      require(writer.write(files[member],std::uint64_t(block)*kNativeExtentBytes,
          data(17,member*200+block)).bytes==17,"seed extent write");
    };
    if(interleaved) {
      for(unsigned block=0;block<extents.front();++block)
        for(unsigned member=0;member<names.size();++member)
          if(block<extents[member])write(member,block);
    } else {
      for(unsigned member=0;member<names.size();++member)
        for(unsigned block=0;block<extents[member];++block)write(member,block);
    }
    options.access={true,true,false};
    const auto keep=writer.create_prepared_storage("keep",false,basic,security,0,options).handle;
    writer.adopt_prepared(keep);
    require(writer.write(keep,0,retained).bytes==retained.size(),"kept extent write");
    writer.flush(keep);
    writer.cleanup(keep,false);
    writer.close(keep);
    for(const auto& file:files) {
      writer.set_delete(file,true);
      writer.cleanup(file,true);
      writer.close(file);
    }
    require(writer.retirement_pending(),"lost deferred retirement queue");
  }

  for(const std::string_view funding:{"staged","single","renewed"}) {
    auto backing=DenseTailRam::replay(*seed);
    auto session=NativeVolumeFile::resume(backing,volume,raw);
    const auto ceiling=backing->extent();
    backing->bytes.capacity=ceiling;
    {
      const auto selected=session.snapshot();
      const auto initial_reads=backing->bytes.read_calls;
      require(selected.retirement_backlog(0)==NativeRetirementBacklog{3,0,3} &&
          session.retirement_backlog(0)==NativeRetirementBacklog{3,0,3} &&
          backing->bytes.read_calls==initial_reads,"cached backlog performed a backing read");
      const auto prefix=selected.retirement_backlog(1);
      require(prefix==NativeRetirementBacklog{3,1,large_first?5U:4U} && session.retirement_backlog(1)==prefix,
          "bounded backlog did not start with the first queued inode");
      const auto backlog=selected.retirement_backlog(names.size());
      require(backlog==NativeRetirementBacklog{3,3,expected} && session.retirement_backlog(names.size())==backlog,
          "checked backlog differed from the independent extent counts");
      if(funding=="staged") {
        const auto reads=backing->bytes.read_calls,writes=backing->bytes.calls,fences=backing->bytes.flushes;
        const auto admissions=backing->admission_calls();
        require(session.retirement_backlog(names.size(),[] {return true;})==NativeRetirementBacklog{3,0,3} &&
            backing->bytes.read_calls==reads,"yield before the backlog audit performed a read");
        const auto yield_at=[&](unsigned boundary) {
          unsigned polls=0;
          return session.retirement_backlog(names.size(),[&] {return ++polls==boundary;});
        };
        // The owner polls before root verification, before the marker and before its inode.
        const auto marker_start=backing->bytes.read_bytes;
        require(yield_at(3)==NativeRetirementBacklog{3,0,3},"backlog yield after the marker checked an inode");
        const auto marker_bytes=backing->bytes.read_bytes-marker_start;
        const auto prefix_start=backing->bytes.read_bytes;
        require(yield_at(4)==prefix,"backlog yield lost the checked first inode");
        const auto prefix_bytes=backing->bytes.read_bytes-prefix_start;
        const auto full_start=backing->bytes.read_bytes;
        const auto cooperative=session.retirement_backlog(names.size(),[] {return false;});
        const auto complete_bytes=backing->bytes.read_bytes-full_start;
        require(cooperative==backlog &&
            backing->bytes.calls==writes && backing->bytes.flushes==fences && backing->admission_calls()==admissions &&
            session.snapshot().sequence()==selected.sequence(),"cooperative backlog changed the selected checkpoint");
        require(marker_bytes && prefix_bytes>marker_bytes && complete_bytes>prefix_bytes,
            "backlog yield did not avoid the remaining inode reads");
        std::cout<<"cooperative_reaper_backlog unit="<<failure_unit<<" large_first="<<large_first<<" interleaved="<<interleaved
            <<" marker_bytes="<<marker_bytes<<" prefix_bytes="<<prefix_bytes<<" complete_bytes="<<complete_bytes<<'\n';
      }
    }
    unsigned reaped=0,refusals=0,offers=0;
    std::uint64_t first_mapped=0,write_bytes=0,retired_bytes=0,fences=0;
    while(session.retirement_pending()) {
      const auto demand=attempt_dense_inode_reap(session,*backing);
      if(!demand) {
        require(++reaped<=expected,"multiple-inode reaper exceeded its batch bound");
        continue;
      }
      require(++refusals<=expected+1,"multiple-inode reaper exceeded its refusal bound");
      const auto provider=session.observe_dense_provider_space();
      const auto quote=session.estimate_refused_dense_append(*demand,256,provider);
      require(provider && provider->provider_file_end==ceiling && quote && quote->minimum_retirement_bytes &&
          *quote->minimum_retirement_bytes>0,"quote did not identify exhausted provider space");
      if(funding=="single" && offers)break;
      const auto backlog_reads=backing->bytes.read_bytes;
      const auto backlog=session.retirement_backlog(names.size());
      const auto inspected_bytes=backing->bytes.read_bytes-backlog_reads;
      require(backlog && backlog->inspected_inodes==backlog->queued_inodes &&
          backlog->minimum_batches==expected-reaped && inspected_bytes,"current backlog differed from reaper progress");
      NativeDenseInteriorScan inventory_scan,retire_scan;
      const auto inventory=session.advance_dense_interior_reclaim(inventory_scan,8192,1024);
      require(inventory.progress==NativeDenseInteriorProgress::complete,"bounded reaper inventory did not finish");
      if(!inventory.estimate)break;
      if(!offers)first_mapped=inventory.estimate->retired_mapped_bytes;
      const auto requested_units=*quote->minimum_retirement_bytes/kStoreCommitUnit;
      const auto budget=funding=="staged"?requested_units:requested_units*backlog->minimum_batches;
      const auto start_fences=backing->bytes.flushes;
      const auto start_writes=backing->bytes.write_bytes;
      const auto retirement=session.advance_dense_interior_retirement(retire_scan,8192,1024,inventory.estimate->source,budget);
      require(retirement.progress==NativeDenseInteriorRetirementProgress::complete &&
          retirement.retired_mapped_bytes>0 && backing->bytes.flushes==start_fences+2 &&
          backing->extent()==ceiling,"retirement crossed original provider ceiling");
      ++offers;
      retired_bytes+=retirement.retired_mapped_bytes;
      write_bytes+=backing->bytes.write_bytes-start_writes;
      fences+=backing->bytes.flushes-start_fences;
      std::cout<<"dense_reaper_backlog_offer geometry="<<failure_unit<<" large_first="<<large_first<<" interleaved="<<interleaved<<" funding="<<funding
          <<" reaped="<<reaped<<" shortage="<<*quote->minimum_retirement_bytes<<" mapped="<<inventory.estimate->retired_mapped_bytes
          <<" retired="<<retirement.retired_mapped_bytes<<" queued_inodes="<<backlog->queued_inodes
          <<" remaining_batches="<<backlog->minimum_batches<<" backlog_read_bytes="<<inspected_bytes<<'\n';
    }
    require(session.retirement_pending()==(reaped<expected),"unexpected queue settlement");
    const bool expected_partial=funding=="single" && failure_unit==4096;
    require((reaped<expected)==expected_partial,"multiple-inode funding reached an unexpected checkpoint");
    if(funding=="renewed")
      require(offers==(failure_unit==4096?2U:1U),"refreshed capacity funding lost its bounded cadence");
    if(!expected_partial)require(session.snapshot().retirement_backlog(names.size())==NativeRetirementBacklog{},
        "settled image retained inode retirement work");
    verify_dense_inode_reap(session,*backing,volume,retained,ceiling);
    std::cout<<"dense_reaper_backlog geometry="<<failure_unit<<" large_first="<<large_first<<" interleaved="<<interleaved<<" funding="<<funding
        <<" cap="<<ceiling<<" first_mapped="<<first_mapped<<" completed="<<reaped<<" refused="<<refusals<<" offers="<<offers
        <<" retirement_write_bytes="<<write_bytes<<" retirement_fences="<<fences<<" retired_bytes="<<retired_bytes<<" exact=1\n";
  }
}

void dense_reclaim_growth_forecast() {
  struct Case {
    const char* name;
    std::uint64_t offset;
    std::size_t bytes;
    bool widen=false,many_names=false,zeros=false;
  };
  constexpr auto extent=std::uint64_t{kNativeExtentBytes};
  constexpr std::size_t training_bytes=12289;
  constexpr std::array cases{
      Case{"steady",0,training_bytes},
      Case{"extend",extent-80,80},
      Case{"cross_three",extent-64,kNativeExtentBytes+128},
      Case{"wider_overwrite",0,training_bytes,true},
      Case{"sparse_insert",2*extent+123,64},
      Case{"sparse_zero",2*extent-80,80,false,false,true},
      Case{"zero_over_old_extent",0,training_bytes,true,false,true},
      Case{"populated_index",extent-64,kNativeExtentBytes+128,false,true},
  };
  using Choice=NativeDenseReclaimChoice;
  const auto initial=data(training_bytes,1510);
  for(auto unit:{4096U,65536U}) {
    auto seed=std::make_shared<DenseTailRam>();
    seed->bytes.failure_unit=unit;
    std::uint64_t history=0;
    {
      auto session=NativeVolumeFile::create_dense(seed,seed->bytes.capacity,id(81),id(82),limits,raw);
      session.create_entry("payload");
      const auto handle=session.open("payload",{true,true,false});
      for(unsigned sample=0;sample<8;++sample) {
        const auto payload=sample==7?initial:data(training_bytes,1500+sample);
        const auto written=session.write(handle,0,payload);
        require(written.transaction.indexed_append && written.transaction.indexed_append->image==id(82),
            "growth forecast needs observed training on the selected image");
        history=(std::max)(history,written.transaction.indexed_append->protected_bytes);
      }
      session.cleanup(handle,false);
      session.close(handle);
    }
    require(history%2==0 && history/2>=training_bytes,"growth forecast has an invalid mirrored training span");
    const auto allowance=history/2-training_bytes;
    for(const auto& trial:cases) {
      auto backing=DenseTailRam::replay(*seed);
      auto session=NativeVolumeFile::resume(backing,id(81),raw);
      const auto handle=session.open("payload",{true,true,false});
      auto previous=initial;
      if(trial.widen) {
        const auto suffix=data(80,1530);
        require(session.write(handle,extent-suffix.size(),suffix).bytes==suffix.size(),"wide extent fixture write failed");
        previous.resize(extent);
        std::ranges::copy(suffix,previous.end()-static_cast<std::ptrdiff_t>(suffix.size()));
      }
      if(trial.many_names)for(unsigned entry=0;entry<36;++entry)
        session.create_entry("neighbor-"+std::to_string(entry));
      const auto pin=session.snapshot();
      const auto eof=pin.stat("payload").logical_bytes;
      require(eof==previous.size(),"growth forecast setup lost file geometry");
      const auto payload=trial.zeros?Bytes(trial.bytes):data(trial.bytes,1540);
      const auto end=trial.offset+payload.size();
      const auto first=trial.offset/extent*extent;
      const auto past_last=((end-1)/extent+1)*extent;
      const auto retained_span=(std::min)((std::max)(eof,end),past_last)-first;
      // Model the raw mirrored stream. The allowance also absorbs observed
      // metadata and padding, so it can become stale as the index changes.
      const auto mirrored=[&](std::uint64_t span){return 2ULL*unit*((span+allowance+unit-1)/unit);};
      const auto shape=mirrored(retained_span);
      const auto new_hole=eof<=first && std::ranges::all_of(payload,[](auto value){return value==std::byte{};});
      const auto sparse_shape=new_hole?history:shape;
      const auto reads=backing->bytes.read_calls;
      const auto writes=backing->bytes.calls;
      const auto admissions=backing->admission_calls();
      const auto baseline=session.estimate_dense_reclaim(history,64);
      require(baseline && baseline->deferred_file_end_bound,"missing in-place forecast for the historical workload");
      const auto ceiling=*baseline->deferred_file_end_bound;
      const auto simple=session.advise_dense_reclaim({history,64,ceiling});
      const auto geometry=session.advise_dense_reclaim({shape,64,ceiling});
      const auto sparse=session.advise_dense_reclaim({sparse_shape,64,ceiling});
      require(simple.choice==Choice::append_in_place && geometry.choice!=Choice::unavailable &&
          sparse.choice!=Choice::unavailable && sparse.append_file_end_bound && geometry.append_file_end_bound &&
          simple.source_image==id(82) && geometry.source_image==id(82) && sparse.source_image==id(82) &&
          simple.source_generation==pin.storage_info().generation && geometry.source_generation==simple.source_generation &&
          sparse.source_generation==simple.source_generation &&
          backing->bytes.read_calls==reads && backing->bytes.calls==writes && backing->admission_calls()==admissions,
          "growth forecast disagreed with the read-only opportunity");

      auto limited_backing=DenseTailRam::replay(*backing);
      const auto written=session.write(handle,trial.offset,payload);
      require(written.bytes==payload.size() && written.transaction.indexed_append &&
          written.transaction.indexed_append->image==id(82),"growth forecast lost its unbounded control");
      const auto actual=written.transaction.indexed_append->protected_bytes;
      const auto actual_end=backing->extent();
      const auto expected_end=static_cast<std::size_t>((std::max)(eof,end));
      auto expected=previous;
      expected.resize(expected_end);
      std::ranges::copy(payload,expected.begin()+static_cast<std::ptrdiff_t>(trial.offset));
      require(pin.read("payload",0,kNativeMaxReadBytes)==previous && session.read(handle,0,kNativeMaxReadBytes)==expected,
          "growth forecast did not preserve old and new payloads");

      auto limited=NativeVolumeFile::resume(limited_backing,id(81),raw);
      const auto limited_handle=limited.open("payload",{true,true,false});
      const auto limited_calls=limited_backing->bytes.calls;
      limited_backing->bytes.capacity=ceiling;
      bool admitted=false;
      try {
        admitted=limited.write(limited_handle,trial.offset,payload).bytes==payload.size();
      }catch(const NativeFsError& error) {
        require(error.code()==NativeFsErrorCode::limit && std::string_view(error.what())=="RAM admission" &&
            limited_backing->bytes.calls==limited_calls,"forecast control hit a different refusal boundary");
      }
      require(admitted==(actual_end<=ceiling) &&
          limited.read(limited_handle,0,kNativeMaxReadBytes)==(admitted?expected:previous),
          "forecast control disagreed with the exact provider ceiling");
      const auto replay=NativeVolumeFile::inspect(DenseTailRam::replay(*limited_backing),id(81));
      const auto& restored=replay.filesystem();
      restored.verify_all();
      require(restored.read("payload",0,kNativeMaxReadBytes)==(admitted?expected:previous) &&
          restored.sequence()==pin.sequence()+(admitted?1:0),"forecast control lost a durable acknowledgement");
      limited.cleanup(limited_handle,false);
      limited.close(limited_handle);
      session.cleanup(handle,false);
      session.close(handle);
      std::cout<<"dense_growth_forecast unit="<<unit<<" case="<<trial.name<<" retained_span="<<retained_span
          <<" allowance="<<allowance<<" history="<<history<<" shape="<<shape<<" sparse_shape="<<sparse_shape
          <<" new_hole="<<new_hole<<" actual="<<actual
          <<" provider_ceiling="<<ceiling<<" actual_end="<<actual_end
          <<" shape_end="<<*geometry.append_file_end_bound<<" admitted="<<admitted
          <<" sparse_end="<<*sparse.append_file_end_bound
          <<" shape_append="<<(geometry.choice==Choice::append_in_place)
          <<" sparse_append="<<(sparse.choice==Choice::append_in_place)<<'\n';
    }
  }
}

void selected_file_recovery(bool healthy_moves_only=false) {
  using Scope=NativeRecoveryScope;
  using Recovery=NativeVolumeFile::RecoveryFile;
  static_assert(std::is_nothrow_default_constructible_v<Recovery> &&
      std::is_nothrow_move_constructible_v<Recovery> && std::is_nothrow_move_assignable_v<Recovery> &&
      !std::is_copy_constructible_v<Recovery> && !std::is_copy_assignable_v<Recovery> &&
      noexcept(std::declval<const Recovery&>().empty()));
  const auto prefix=data(3119,718);
  const auto suffix=data(701,580);
  const auto unrelated=data(13517,921);
  Bytes expected(2*kNativeExtentBytes+suffix.size());
  std::ranges::copy(prefix,expected.begin());
  std::ranges::copy(suffix,std::span(expected).last(suffix.size()).begin());
  const auto volume=id(90);
  constexpr std::string_view selected="docs/payload";
  const auto check=[&](const NativeVolumeFile::RecoveryFile& file) {
    require(file.entry().logical_bytes==expected.size() &&
        file.read(0,static_cast<std::uint32_t>(expected.size()))==expected &&
        file.read(kNativeExtentBytes-3,13)==Bytes(13),"selected native recovery changed acknowledged bytes");
    file.verify_source();
  };
  const auto damage=[&](const Bytes& bytes,std::uint32_t unit,std::span<const std::byte> fingerprint) {
    auto damaged=image(bytes,unit);
    const auto marker=fingerprint.first(32);
    auto at=damaged->live.begin();
    unsigned replicas=0;
    for(;;) {
      at=std::search(at,damaged->live.end(),marker.begin(),marker.end());
      if(at==damaged->live.end())break;
      *at^=std::byte{1};
      at+=static_cast<std::ptrdiff_t>(marker.size());
      ++replicas;
    }
    require(replicas==2,"recovery fixture did not identify two raw payload copies");
    damaged->stable=damaged->live;
    return damaged;
  };
  for(const auto unit:{4096U,65536U}) {
    for(unsigned layout=0;layout<3;++layout) {
      if(healthy_moves_only && layout!=0)continue;
      const auto plain=layout==1?nullptr:empty(unit);
      const auto paired=layout==1?std::make_shared<SparseVolumeRam>(unit):nullptr;
      const std::shared_ptr<StoreByteIo> backing=layout==1?std::static_pointer_cast<StoreByteIo>(paired):plain;
      const auto& model=layout==1?paired->io:*plain;
      {
        auto session=layout==2?NativeVolumeFile::create_dense(backing,limits.maximum_physical_bytes,volume,id(91),limits,raw):
            NativeVolumeFile::create(backing,volume,id(91),limits,raw);
        session.create_entry("docs",true);
        session.create_entry(selected);
        const auto file=session.open(selected,{true,true,false});
        require(session.write(file,2*kNativeExtentBytes,suffix).bytes==suffix.size() &&
            session.write(file,0,prefix).bytes==prefix.size(),"selected recovery fixture was not acknowledged");
        session.cleanup(file,false);
        session.close(file);
        put(session,"other",unrelated);
      }
      const auto move_fixture=[&] {
        const auto initial=image(model.stable,unit),advanced=image(model.stable,unit);
        const auto later_bytes=data(123,714);
        {
          auto writer=NativeVolumeFile::resume(advanced,volume,raw);
          put(writer,"later",later_bytes);
        }
        // Move two healthy recovery readers without losing or leaking either backing lease.
        const auto advanced_before=advanced->stable;
        const auto advanced_writes=advanced->writes,advanced_flushes=advanced->flushes;
        const auto invalid=[&](auto&& action,const char* message) {
          bool refused=false;
          try{action();}catch(const NativeFsError& error){refused=error.code()==NativeFsErrorCode::invalid_operation;}
          require(refused,message);
        };
        const auto io_counts=[&] {
          return std::array<std::uint64_t,8>{initial->read_calls,initial->read_bytes,initial->writes,initial->flushes,
              advanced->read_calls,advanced->read_bytes,advanced->writes,advanced->flushes};
        };
        const auto before_empty=io_counts();
        const Recovery empty_reader;
        require(empty_reader.empty(),"default recovery handle owns a checkpoint");
        invalid([&]{(void)empty_reader.entry();},"empty recovery retained its entry");
        invalid([&]{(void)empty_reader.read(0,1);},"empty recovery retained read access");
        invalid([&]{empty_reader.verify_source();},"empty recovery retained source verification");
        require(empty_reader.empty() && io_counts()==before_empty,"empty recovery refusal reached a healthy backing");
        {
          auto original=NativeVolumeFile::open_recovery_file(initial,selected,Scope::selected_file,volume);
          auto moved=std::move(original);
          require(original.empty() && !moved.empty(),"move construction did not transfer recovery ownership");
          check(moved);
          invalid([&]{(void)NativeVolumeFile::open_recovery_file(initial,selected,Scope::selected_file,volume);},
              "move construction lost the selected recovery lease");

          auto assigned=NativeVolumeFile::open_recovery_file(advanced,"later",Scope::selected_file,volume);
          require(assigned.entry().logical_bytes==later_bytes.size() &&
              assigned.read(0,static_cast<std::uint32_t>(later_bytes.size()))==later_bytes,
              "replacement reader did not begin with the other valid entry");
          assigned=std::move(moved);
          require(moved.empty() && !assigned.empty(),"move assignment did not transfer recovery ownership");
          check(assigned);
          invalid([&]{(void)NativeVolumeFile::open_recovery_file(initial,selected,Scope::selected_file,volume);},
              "move assignment lost the selected recovery lease");
          const auto released=NativeVolumeFile::open_recovery_file(advanced,"later",Scope::selected_file,volume);
          require(released.read(0,static_cast<std::uint32_t>(later_bytes.size()))==later_bytes,
              "reopening the retired assignment target changed its bytes");
          released.verify_source();
        }
        require(initial->live==model.stable && initial->stable==model.stable && !initial->writes && !initial->flushes &&
            advanced->live==advanced_before && advanced->stable==advanced_before &&
            advanced->writes==advanced_writes && advanced->flushes==advanced_flushes,
            "moving native recovery readers changed a healthy backing");
        return std::pair{initial,advanced};
      };
      if(healthy_moves_only) {
        (void)move_fixture();
        continue;
      }
      const auto durable=image(model.stable,unit);
      std::uint64_t strict_reads=0,selected_reads=0;
      for(const auto scope:{Scope::whole_image,Scope::selected_file}) {
        const auto initial_reads=durable->read_bytes;
        auto file=NativeVolumeFile::open_recovery_file(durable,selected,scope,volume);
        check(file);
        const auto read_bytes=durable->read_bytes-initial_reads;
        if(scope==Scope::whole_image)strict_reads=read_bytes;else selected_reads=read_bytes;
        rejects([&]{(void)NativeVolumeFile::open_recovery_file(durable,selected,scope,volume);},
            "selected recovery allowed a second owner");
      }
      std::cout<<"selected_file_recovery layout="<<std::array{"linear","paired","packed"}[layout]
          <<" unit="<<unit<<" whole_image_read_bytes="<<strict_reads
          <<" selected_read_bytes="<<selected_reads<<" exact=1\n";
      require(!durable->writes && !durable->flushes && durable->stable==model.stable,
          "healthy selected recovery modified its backing");
      rejects([&]{(void)NativeVolumeFile::open_recovery_file(durable,"docs",Scope::selected_file,volume);},
          "selected recovery returned a directory as a regular file");
      rejects([&]{(void)NativeVolumeFile::open_recovery_file(durable,"missing",Scope::selected_file,volume);},
          "selected recovery returned an absent path");
      rejects([&]{(void)NativeVolumeFile::open_recovery_file(durable,selected,Scope::selected_file,id(4));},
          "selected recovery accepted a foreign volume");
      const auto other_lost=damage(model.stable,unit,unrelated);
      rejects([&]{(void)NativeVolumeFile::open_recovery_file(other_lost,selected,Scope::whole_image,volume);},
          "whole-image recovery ignored unrelated payload loss");
      check(NativeVolumeFile::open_recovery_file(other_lost,selected,Scope::selected_file,volume));
      const auto selected_lost=damage(model.stable,unit,prefix);
      rejects([&]{
        const auto file=NativeVolumeFile::open_recovery_file(selected_lost,selected,Scope::selected_file,volume);
        (void)file.read(0,static_cast<std::uint32_t>(prefix.size()));
      },"selected recovery accepted loss of both required copies");
      require(!other_lost->writes && !other_lost->flushes && !selected_lost->writes && !selected_lost->flushes,
          "recovery wrote to a damaged backing");

      auto changed=NativeVolumeFile::open_recovery_file(durable,selected,Scope::selected_file,volume);
      if(layout==2) {
        durable->live.at(dense_first_group_replica_digests.back())^=std::byte{1};
        rejects([&]{changed.verify_source();},"selected recovery accepted a changed packed allocator");
        check(NativeVolumeFile::open_recovery_file(image(durable->live,unit),selected,Scope::selected_file,volume));
      } else {
        durable->live.at(kStoreCommitUnit-1)^=std::byte{1};
        changed.verify_source();
        durable->live.at(kVolumeHeadBytes-1)^=std::byte{1};
        rejects([&]{changed.verify_source();},"selected recovery accepted lost selectors");
      }
      require(!durable->writes && !durable->flushes,"read-only continuation performed backing writes");
      if(layout==0) {
        const auto [initial,advanced]=move_fixture();
        const auto opened=NativeVolumeFile::open_recovery_file(initial,selected,Scope::selected_file,volume);
        initial->live=advanced->stable;
        rejects([&]{opened.verify_source();},"selected recovery accepted a different image checkpoint");
        require(!initial->writes && !initial->flushes,"checkpoint disagreement changed backing");
      }
    }
  }
}

void stage_file_seal(NativeFileSession&,StoreIdentity,detail::NativeSealScratchOffer);

void publish_test_group(NativeFileSession& session) {
  NativeGroupMaintenance groups(session);
  NativeMaintenanceObservation observed;
  observed.physical_total=16ULL<<30;observed.physical_available=12ULL<<30;
  observed.commit_limit=32ULL<<30;observed.commit_available=24ULL<<30;
  observed.cpu_total_ticks=1000;observed.cpu_window_ms=1000;observed.valid=true;
  for(unsigned tick=0;tick<2000 && groups.pending();++tick) {
    ++observed.sequence;observed.captured_ms+=1000;
    require(groups.advance(observed,observed.captured_ms).phase!=NativeMaintenancePhase::failed,
        "shared base fixture could not publish the group");
  }
  const auto grouped=session.snapshot().shared_base_info();
  require(!groups.pending() && grouped.bases==1 && grouped.members==2,
      "shared base fixture lacks two members with a shared dependency");
  groups.cancel();
}

void shared_base_reclamation() {
  constexpr PagedStoreLimits room{16ULL*1024*1024};
  constexpr auto first_at=kNativeVolumeFileImageOffset;
  constexpr auto tag=std::string_view{"FLTXPA01"};
  const auto anchor=data(kNativeExtentBytes,24377);
  auto member=anchor;
  member[711]^=std::byte{19};
  const auto first_edit=data(kNativeExtentBytes,64183),second_edit=data(kNativeExtentBytes,99211);
  const auto overwrite=[](NativeFileSession& session,std::string_view path,const Bytes& bytes) {
    const auto file=session.open(path,{true,true,false});
    require(session.write(file,0,bytes).bytes==bytes.size(),"shared base fixture did not commit its rewrite");
    session.cleanup(file,false);
    session.close(file);
  };
  const auto verify=[&](const NativeFilesystemSnapshot& view,const Bytes& first,const Bytes& second,unsigned members) {
    const auto groups=view.shared_base_info();
    require(groups.members==members && groups.bases==(members!=0) &&
        view.read("first",0,kNativeExtentBytes+1)==first && view.read("second",0,kNativeExtentBytes+1)==second,
        "shared base lifetime changed member bytes or counts");
  };

  for(auto unit:{4096U,65536U})for(bool release_oldest_first:{false,true}) {
    auto backing=std::make_shared<SparseVolumeRam>(unit,first_at+2*room.maximum_physical_bytes+4*1024*1024);
    auto session=NativeVolumeFile::create(backing,id(90),id(91),room,raw);
    put(session,"first",anchor);
    put(session,"second",member);
    publish_test_group(session);
    const auto source=session.volume_info().selection;
    std::array<std::optional<NativeFilesystemSnapshot>,2> pins;
    pins[0].emplace(session.snapshot());
    overwrite(session,"first",first_edit);
    pins[1].emplace(session.snapshot());
    overwrite(session,"second",second_edit);

    const auto measure=[&](const NativeFilesystemSnapshot& view,const NativeVolumeSelection& selection) {
      const auto start=paired_image_start(selection);
      FailureUnits base_units;
      auto reachable=checked_image_units(view,selection,unit,[&](const auto& record) {
        // The fixture stores the indexed base body verbatim. Identify it by
        // length and format marker at the actual mirrored stream positions.
        if(!record.object_id || record.stored_bytes!=tag.size()+kNativeExtentBytes)return;
        const auto tagged=[&](std::uint64_t at) {
          for(std::size_t i=0;i<tag.size();++i) {
            const auto total=at%unit+record.header_bytes+i;
            const auto address=start+(at-at%unit)+2*unit*(total/unit)+total%unit;
            if(std::byte(tag[i])!=backing->io.stable.at(address))return false;
          }
          return true;
        };
        const auto primary=tagged(record.primary),peer=tagged(record.peer);
        require(primary==peer,"shared base record tag disagrees between replicas");
        if(!primary)return;
        require(base_units.empty(),"shared base fixture found multiple anchor records");
        const auto bytes=record.header_bytes+record.stored_bytes;
        for(const auto at:{record.primary,record.peer})
          add_image_units(base_units,start,selection.storage.maximum_physical_bytes,unit,at,bytes,true);
      });
      require(base_units.empty()==(view.shared_base_info().bases==0),"shared base record coverage differs from the audited root");
      return std::pair{std::move(reachable),std::move(base_units)};
    };

    verify(*pins[0],anchor,member,2);
    verify(*pins[1],first_edit,member,1);
    const auto [oldest,oldest_base]=measure(*pins[0],source);
    const auto [newest,newest_base]=measure(*pins[1],source);
    require(!oldest_base.empty() && oldest_base==newest_base,"detaching one member changed the protected base units");
    auto pinned=oldest;
    pinned.insert(newest.begin(),newest.end());
    require(pinned.size()+oldest_base.size()<=oldest.size()+newest.size(),
        "retained checkpoint union counted a shared base twice");
    verify(session.snapshot(),first_edit,second_edit,0);
    auto history=witness_bytes;
    put(session,"history",history);
    for(unsigned rewrite=0;rewrite<24 && !session.persistent_reclamation_pending();++rewrite) {
      history=data(8192,801+rewrite);
      overwrite(session,"history",history);
    }
    const auto copy_reads=backing->io.read_bytes,copy_writes=backing->io.write_bytes;
    const auto copy_flushes=backing->io.flushes;
    require(stage_compaction(session,92)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published,"shared base retirement fixture could not publish");
    const auto publish_reads=backing->io.read_bytes-copy_reads,publish_writes=backing->io.write_bytes-copy_writes;
    const auto publish_flushes=backing->io.flushes-copy_flushes;
    const auto selected=session.volume_info().selection;
    const auto slots=inspect_selector_slots(backing->io.stable,id(90));
    require(slots[0]==selected && slots[1]==selected && selected.epoch==2,
        "durable selectors still name the retained source");
    const auto [current,current_base]=measure(session.snapshot(),selected);
    require(current_base.empty() && std::ranges::none_of(current,[&](auto address){return pinned.contains(address);}),
        "selected image still needs the old shared base range");
    require(std::ranges::all_of(pinned,[&](auto address){return allocated_failure_unit(*backing,address);}),
        "published volume lost an allocated unit from its retained checkpoints");
    const auto source_allocation=owned_range_bytes(*backing,first_at,room.maximum_physical_bytes);
    const auto occupied=backing->occupied();
    const auto require_pinned=[&] {
      require(session.advance_persistent_reclamation({})==Reclaim::pinned && !backing->range_reclaims &&
          backing->occupied()==occupied,"source units retired with a live shared base reader");
    };
    require_pinned();
    const auto released=release_oldest_first?0U:1U;
    pins[released].reset();
    require_pinned();
    verify(*pins[1-released],release_oldest_first?first_edit:anchor,member,release_oldest_first?1:2);
    pins[1-released].reset();
    const auto retire_reads=backing->io.read_bytes,retire_writes=backing->io.write_bytes;
    const auto retire_flushes=backing->io.flushes;
    release_inactive(session);
    require(!backing->allocated_extent(first_at,room.maximum_physical_bytes) &&
        backing->occupied()+source_allocation==occupied && source_allocation>=pinned.size()*unit,
        "inactive range release did not reconcile after the last reader closed");
    const auto reopened=NativeVolumeFile::inspect(backing->replay(),id(90));
    reopened.filesystem().verify_all();
    verify(reopened.filesystem(),first_edit,second_edit,0);
    require(reopened.filesystem().read("history",0,8192)==history,"reopened retirement lost an acknowledged file");
    std::cout<<"shared_base_reclaim unit="<<unit<<" oldest_first="<<release_oldest_first
        <<" base_bytes="<<oldest_base.size()*unit<<" pinned_union_bytes="<<pinned.size()*unit
        <<" selected_bytes="<<current.size()*unit<<" released_bytes="<<source_allocation
        <<" copy_publish_read_bytes="<<publish_reads<<" copy_publish_write_bytes="<<publish_writes
        <<" copy_publish_flushes="<<publish_flushes<<" retire_read_bytes="<<backing->io.read_bytes-retire_reads
        <<" retire_write_bytes="<<backing->io.write_bytes-retire_writes<<" retire_flushes="<<backing->io.flushes-retire_flushes
        <<" model_retire_zero_bytes="<<backing->reclaimed_model_write_bytes<<'\n';
  }
}

std::array<std::size_t,2> shared_base_stripe_faults(std::span<const std::byte> file,std::size_t base_at,
    NativePairedSealedRange selection,std::uint32_t unit,std::span<const std::byte> tag) {
  const auto sealed=file.subspan(base_at,static_cast<std::size_t>(selection.base_bytes));
  const std::string_view magic=unit==4096?"FLTXSP02":"FLTXSP01";
  require(selection.tail_slot_bytes==unit &&
      std::ranges::equal(sealed.first(magic.size()),std::as_bytes(std::span(magic))),
      "shared base test requires the current paired-file stripe layout");
  const auto logical=detail::folded_mirror_extent(selection.indexed_end);
  const auto blocks=(logical+unit-1)/unit;
  constexpr auto width=detail::kProtectedStripeDataUnits;
  std::optional<std::array<std::size_t,2>> fault;
  for(std::size_t first=0;first<blocks;first+=width) {
    const auto count=(std::min<std::size_t>)(width,blocks-first);
    const auto start=(2+first+(first/width)*2)*unit;
    const auto data=sealed.subspan(start,count*unit);
    const auto located=std::ranges::search(data,tag);
    if(located.empty())continue;
    require(!fault,"shared base was found in multiple sealed stripes");
    const auto offset=static_cast<std::size_t>(located.begin()-data.begin());
    fault=std::array{base_at+start+offset,base_at+start+(count+1)*unit};
  }
  require(fault.has_value(),"shared base was not found in sealed stripe data");
  return *fault;
}

void shared_base_file_recovery() {
  using Scope=NativeRecoveryScope;
  constexpr auto boundary=std::uint64_t{kNativeMaxReadBytes};
  constexpr auto base_magic=std::string_view{"FLTXPA01"};
  const auto volume=id(90);
  const auto base=data(kNativeExtentBytes,24377);
  const auto magic=std::as_bytes(std::span(base_magic));
  Bytes tag(magic.begin(),magic.end());
  tag.insert(tag.end(),base.begin(),base.begin()+24);
  auto member=base;
  member[711]^=std::byte{19};
  const auto small_prefix=data(3119,718),suffix=data(701,580),witness=data(1751,994);
  Bytes prefix(boundary);
  std::ranges::copy(small_prefix,prefix.begin());
  auto tail=member;
  tail.insert(tail.end(),suffix.begin(),suffix.end());

  for(auto unit:{4096U,65536U})for(unsigned layout=0;layout<4;++layout) {
    const bool sealed=layout==3,paired_layout=layout==1 || sealed;
    const PagedStoreLimits plan{(sealed && unit==65536?16ULL:8ULL)*1024*1024};
    const auto slot=plan.maximum_physical_bytes;
    const auto plain=paired_layout?nullptr:empty(unit);
    const auto paired=paired_layout?std::make_shared<SparseVolumeRam>(unit,2*slot+2*1024*1024):nullptr;
    const std::shared_ptr<StoreByteIo> backing=paired_layout?std::static_pointer_cast<StoreByteIo>(paired):plain;
    const auto& model=paired_layout?paired->io:*plain;
    std::optional<NativePairedSealedRange> selected_range;
    auto expected_prefix=prefix,expected_tail=tail,expected_suffix=suffix,expected_witness=witness;
    const auto base_at=static_cast<std::size_t>(kNativeVolumeFileImageOffset+slot);
    {
      auto session=layout==2?NativeVolumeFile::create_dense(backing,limits.maximum_physical_bytes,volume,id(91),limits,raw):
          NativeVolumeFile::create(backing,volume,id(91),plan,raw);
      put(session,"peer",base);
      put(session,"witness",witness);
      session.create_entry("selected");
      const auto file=session.open("selected",{true,true,false});
      session.write(file,0,small_prefix);
      session.write(file,boundary,tail);
      session.cleanup(file,false);
      session.close(file);
      publish_test_group(session);
      if(sealed) {
        put(session,"seal-input",data(2'861'348,167));
        put(session,"seal-credit",Bytes(2*1024*1024));
        stage_file_seal(session,id(92),{});
        require(session.advance_persistent_reclamation({},true)==Reclaim::published,"shared base seal was not selected");
        selected_range=session.volume_info().selection.sealed_range;
        require(selected_range.has_value(),"shared base fixture selected a mirrored rewrite");
        release_inactive(session);
        if(unit==4096) {
          const auto colocated=shared_base_stripe_faults(model.stable,base_at,*selected_range,unit,tag);
          const auto data_block=std::span(model.stable).subspan(colocated[0]/unit*unit,unit);
          require(!std::ranges::search(data_block,std::span(small_prefix).last(32)).empty() &&
              !std::ranges::search(data_block,std::span(suffix).first(32)).empty(),
              "sealed co-location fixture lost the independent extent data");
          const auto blocked=image(model.stable,unit);
          for(auto offset:colocated)blocked->live.at(offset)^=std::byte{1};
          const auto selected=NativeVolumeFile::open_recovery_file(blocked,"selected",Scope::selected_file,volume);
          rejects([&]{(void)selected.read(0,kNativeMaxReadBytes);},"salvage accepted prefix in a lost stripe block");
          rejects([&]{(void)selected.read(boundary+kNativeExtentBytes,2048);},"salvage accepted suffix in a lost stripe block");
          require(!blocked->writes && !blocked->flushes,"co-location refusal wrote to the source");
          std::cout<<"sealed_colocated_file_recovery unit="<<unit<<" prefix_refused=1 suffix_refused=1\n";
        }
        // Put the independently recoverable extents in the writable tail.
        auto prefix_update=small_prefix;
        prefix_update.front()^=std::byte{0x55};
        expected_suffix.front()^=std::byte{0x55};
        expected_witness.front()^=std::byte{0x55};
        expected_prefix.front()=prefix_update.front();
        expected_tail[kNativeExtentBytes]=expected_suffix.front();
        const auto selected=session.open("selected",{true,true,false});
        require(session.write(selected,0,prefix_update).bytes==prefix_update.size() &&
            session.write(selected,boundary+kNativeExtentBytes,expected_suffix).bytes==expected_suffix.size(),
            "sealed fixture did not publish the independent tail extents");
        session.cleanup(selected,false);
        session.close(selected);
        const auto other=session.open("witness",{true,true,false});
        require(session.write(other,0,expected_witness).bytes==expected_witness.size(),
            "sealed fixture did not publish the independent tail file");
        session.cleanup(other,false);
        session.close(other);
        const auto current=session.snapshot().shared_base_info();
        require(session.volume_info().selection.sealed_range==selected_range && current.bases==1 && current.members==2,
            "independent tail extents replaced the sealed shared base");
      }
    }
    std::vector<std::size_t> fault_offsets;
    if(selected_range) {
      const auto fault=shared_base_stripe_faults(model.stable,base_at,*selected_range,unit,tag);
      fault_offsets.assign(fault.begin(),fault.end());
    }else {
      auto remaining=std::span(model.stable);
      for(;;) {
        const auto found=std::ranges::search(remaining,tag);
        if(found.empty())break;
        fault_offsets.push_back(static_cast<std::size_t>(found.begin()-std::span(model.stable).begin()));
        remaining=remaining.subspan(static_cast<std::size_t>(found.end()-remaining.begin()));
      }
    }
    require(fault_offsets.size()==2,"shared recovery fixture did not locate both fault points");
    for(unsigned lost=0;lost<=2;++lost) {
      const auto view=image(model.stable,unit);
      for(unsigned fault=0;fault<lost;++fault)view->live.at(fault_offsets[fault])^=std::byte{1};
      const auto checked_bytes=view->live;
      if(lost==2) {
        rejects([&]{(void)NativeVolumeFile::open_recovery_file(view,"selected",Scope::whole_image,volume);},
            "full recovery ignored an unreadable shared base");
      }else {
        const auto whole=NativeVolumeFile::open_recovery_file(view,"selected",Scope::whole_image,volume);
        require(whole.read(boundary,static_cast<std::uint32_t>(expected_tail.size()))==expected_tail,
            "whole recovery changed shared bytes");
        whole.verify_source();
      }
      {
        const auto selected=NativeVolumeFile::open_recovery_file(view,"selected",Scope::selected_file,volume);
        require(selected.entry().logical_bytes==boundary+expected_tail.size() &&
            selected.read(0,kNativeMaxReadBytes)==expected_prefix,
            "selected recovery changed the prefix written before the damaged dependency");
        if(lost==2) {
          rejects([&]{(void)selected.read(boundary-17,41);},"selected recovery served an unreadable shared extent");
          require(selected.read(boundary+kNativeExtentBytes,2048)==expected_suffix,
              "independent suffix was unavailable after shared dependency loss");
        }else {
          auto crossed=Bytes(17);
          crossed.insert(crossed.end(),expected_tail.begin(),expected_tail.begin()+24);
          require(selected.read(boundary-17,41)==crossed &&
              selected.read(boundary,static_cast<std::uint32_t>(expected_tail.size()))==expected_tail,
              "selected recovery changed bytes across the export read boundary");
        }
        selected.verify_source();
      }
      {
        const auto peer=NativeVolumeFile::open_recovery_file(view,"peer",Scope::selected_file,volume);
        if(lost==2)rejects([&]{(void)peer.read(0,31);},"second file did not verify its shared dependency");
        else require(peer.read(0,kNativeExtentBytes)==base,"shared peer changed during recovery");
      }
      const auto unrelated=NativeVolumeFile::open_recovery_file(view,"witness",Scope::selected_file,volume);
      require(unrelated.read(0,2048)==expected_witness,"shared dependency loss changed an unrelated file");
      unrelated.verify_source();
      require(view->live==checked_bytes && !view->writes && !view->flushes,"shared recovery wrote the source backing");
    }
    std::cout<<"shared_file_recovery layout="<<std::array{"linear","paired","packed","sealed"}[layout]
        <<" unit="<<unit<<" fault_points=2 scopes=2 export_prefix_bytes="<<prefix.size()
        <<" exact_shared_survivor=1 dual_failure_refused=1 unrelated_exact=1\n";
  }
}

void dense_seal_workspace_alignment() {
  if(!store_zstd_available())return;
  constexpr std::uint64_t capacity=96ULL*1024*1024;
  const auto file=std::make_shared<DenseTailRam>();
  file->bytes.failure_unit=4096;
  file->bytes.capacity=capacity;
  const StoreCompressionOptions codec{StoreCompressionMode::fast,1,false};
  auto expected=cold_test_payload();
  const auto sibling=cold_test_payload(130011);
  const Bytes sparse(640*1024);
  using Mode=NativeVolumeReclaimMode;
  using Action=NativeVolumeReclaimAction;
  std::uint64_t initial=0,settled=0;
  std::optional<NativeDenseSealFunding> charged;
  {
    auto session=NativeVolumeFile::create_dense(file,capacity,id(70),id(71),{32ULL*1024*1024},codec);
    put(session,"payload",expected);
    put(session,"sibling",sibling);
    put(session,"sparse",sparse);
    for(unsigned i=0;i<60;++i) {
      const auto change=data(3072,9300+i);
      const auto offset=i*4096;
      const auto h=session.open("payload",{true,true,false});
      session.write(h,offset,change);
      session.cleanup(h,false);
      session.close(h);
      std::copy(change.begin(),change.end(),expected.begin()+offset);
    }
    initial=file->extent();
    unsigned next=72,published=0;
    bool retired_workspace=false,retired_image=false,packed_tail=false;
    for(unsigned step=0;step<6000 && session.persistent_reclamation_pending(Mode::include_cold);++step) {
      const auto mode=session.persistent_reclamation_pending(Mode::shorten_packed_tail)?
          Mode::shorten_packed_tail:Mode::include_cold;
      const auto calls=file->bytes.calls,reads=file->bytes.read_calls,admissions=file->admission_calls();
      const auto estimate=published==1 && mode==Mode::include_cold?session.estimate_dense_seal_footprint():std::nullopt;
      const auto private_quote=estimate?session.estimate_dense_seal_footprint(capacity):std::nullopt;
      if(estimate) {
        require(!session.estimate_dense_seal_footprint(kStoreCommitUnit-1),
            "insufficient private workspace used the file plan");
        require(!session.estimate_dense_seal_footprint(0,0) &&
            session.estimate_dense_seal_footprint(0,64)==estimate &&
            session.estimate_dense_seal_footprint(capacity,64)==private_quote,
            "session seal quotes did not share the allocator run budget");
        const auto both=session.compare_dense_seal_workspaces(capacity,64);
        const auto file_only=session.compare_dense_seal_workspaces(0,64);
        const auto too_small=session.compare_dense_seal_workspaces(kStoreCommitUnit-1,64);
        const auto declined=session.compare_dense_seal_workspaces(capacity,0);
        require(both.file==estimate && both.private_memory==private_quote &&
            file_only.file==estimate && !file_only.private_memory && too_small.file==estimate &&
            !too_small.private_memory && !declined.file && !declined.private_memory,
            "workspace comparison changed individual seal quotes or omitted an available plan");
      }
      require(file->bytes.calls==calls && file->bytes.read_calls==reads && file->admission_calls()==admissions,
          "seal funding quote used the backing");
      const auto prior=session.optimization_info().settled_input_bytes;
      const auto [progress,action]=session.advance_persistent_reclamation_step([&]{return id(next++);},mode);
      require(progress!=Reclaim::failed,"fitted cold-seal workspace did not admit its checked footprint");
      if(estimate && progress==Reclaim::copying && session.idle_compaction_preparation_pending() &&
          !session.idle_compaction_progress()) {
        const auto next_settlement=session.optimization_info().settled_input_bytes;
        require(action==Action::prepare_image && !charged && estimate->funding && estimate->funding->funded() &&
            estimate->funding->planned_write_bytes &&
            prior && next_settlement && *next_settlement>=*prior &&
            *next_settlement-*prior==estimate->funding->required_input_bytes,
            "cold seal funding quote differed from its durable reservation");
        require(!estimate->private_workspace_bytes && private_quote && private_quote->private_workspace_bytes &&
            private_quote->private_workspace_bytes%kStoreCommitUnit==0 && private_quote->funding &&
            private_quote->sealed_fully_packed_bound==estimate->sealed_fully_packed_bound &&
            private_quote->staging_file_bound && estimate->staging_file_bound &&
            *private_quote->staging_file_bound<*estimate->staging_file_bound &&
            private_quote->funding->available_input_bytes==estimate->funding->available_input_bytes &&
            estimate->funding->planned_write_bytes-private_quote->private_workspace_bytes==
                private_quote->funding->planned_write_bytes,
            "private seal quote did not separate backing costs from its workspace lease");
        charged=estimate->funding;
      }
      if(progress==Reclaim::published)require(action==Action::publish_image,"seal publication action was lost");
      retired_workspace|=action==Action::retire_workspace;
      retired_image|=action==Action::retire_inactive_image;
      packed_tail|=action==Action::pack_tail;
      published+=progress==Reclaim::published;
    }
    settled=file->extent();
    require(charged && retired_workspace && retired_image && packed_tail && published==2 && session.volume_info().selection.sealed_range &&
        session.volume_info().selection.epoch==3 && settled<initial &&
        !session.persistent_reclamation_pending(Mode::include_cold),"packed cold sealing did not complete and retire");
  }
  const auto checked=NativeVolumeFile::inspect(DenseTailRam::replay(*file),id(70));
  const auto& view=checked.filesystem();
  view.verify_all();
  require(view.read("payload",0,static_cast<std::uint32_t>(expected.size()))==expected &&
      view.read("sibling",0,static_cast<std::uint32_t>(sibling.size()))==sibling &&
      view.read("sparse",0,static_cast<std::uint32_t>(sparse.size()))==sparse,
      "aligned sealing changed acknowledged files");
  std::cout<<"dense_aligned_seal before="<<initial<<" settled="<<settled<<" epoch=3 cpu_readback=exact"
      <<" planned_write_bytes="<<charged->planned_write_bytes<<" charged_input_bytes="<<charged->required_input_bytes
      <<" available_input_bytes="<<*charged->available_input_bytes<<'\n';
}

enum class DenseSelectorCensus { single, distinct, unsettled };

DenseSelectorCensus check_dense_selector_census(const std::shared_ptr<Ram>& durable,
    const NativeVolumeSelection& selected,std::span<const std::byte> expected,std::uint32_t unit) {
  const auto allocation=detail::DenseVolumeBacking::open(durable,false,true);
  const auto writes=durable->writes,flushes=durable->flushes;
  using detail::PagedPhysicalInspection;
  if(allocation->read_only_allocation_health()!=NativePackedAllocationHealth::settled) {
    bool reported=false,refused=false;
    try {
      PagedPhysicalInspection::visit_dense_volume_roots(durable,[&](const auto&,const auto&,const auto&){reported=true;});
    }catch(const NativeFsError& error) {
      refused=error.code()==NativeFsErrorCode::invalid_operation;
    }
    require(refused && !reported,"unsettled allocation emitted a published root range");
    require(durable->writes==writes && durable->flushes==flushes,"unsettled volume census wrote during inspection");
    return DenseSelectorCensus::unsettled;
  }
  Bytes header(kVolumeHeadBytes);
  allocation->read_exact(0,header);
  const auto slots=inspect_selector_slots(header,selected.volume_identity);
  std::array<FailureUnits,2> expected_units,observed_units;
  for(const auto& slot:slots) {
    if(!slot)continue;
    require(slot->epoch==1 || slot->epoch==2,"dense cut selected an unexpected epoch");
    auto& units=expected_units[slot->epoch-1];
    if(!units.empty())continue;
    const auto start=paired_image_start(*slot),capacity=slot->storage.maximum_physical_bytes;
    Bytes bytes(allocation->allocated_extent(start,capacity));
    allocation->read_exact(start,bytes);
    const auto view=NativeFilesystemSnapshot::open_image(image(std::move(bytes),unit),slot->storage);
    units=checked_image_units(view,*slot,unit);
    require(std::ranges::equal(view.read("payload",0,50000),expected) &&
        view.read("witness",0,1000)==witness_bytes,"independent dense selector image lost acknowledged bytes");
  }
  PagedPhysicalInspection::visit_dense_volume_roots(durable,[&](const auto& observed,const auto& root,const auto& record) {
    const auto& selection=observed.selection;
    require((selection.epoch==1 || selection.epoch==2) && observed.selected==(selection==selected) &&
        observed.logical_begin==paired_image_start(selection) && root.selected,
        "published volume census mixed distinct selectors or paged roots");
    auto& units=observed_units[selection.epoch-1];
    const auto capacity=selection.storage.maximum_physical_bytes;
    add_image_units(units,observed.logical_begin,capacity,unit,0,root.layout.root_region_bytes,false);
    PagedPhysicalInspection::visit_record_ranges(record,[&](auto offset,auto length) {
      add_image_units(units,observed.logical_begin,capacity,unit,offset,length,false);
    });
  });
  require(observed_units==expected_units,"published volume census disagreed with the independent selector slots");
  require(durable->writes==writes && durable->flushes==flushes,"published volume census wrote during inspection");
  return !expected_units[0].empty() && !expected_units[1].empty()?DenseSelectorCensus::distinct:DenseSelectorCensus::single;
}

void dense_session_cuts() {
  unsigned interrupted=0;
  for(const auto unit:{4096U,65536U}) {
    unsigned dual_selectors=0,settled=0,unsettled=0;
    auto seed=empty(unit);
    Bytes expected;
    {
      auto session=NativeVolumeFile::create_dense(seed,limits.maximum_physical_bytes,id(90),id(91),limits,raw);
      expected=establish_history(session);
    }
    const auto rotate=[&](std::optional<std::size_t> cut,unsigned failure) {
      auto file=image(seed->stable,unit);
      std::size_t boundary=0;
      {
        auto session=NativeVolumeFile::resume(file,id(90),raw);
        boundary=file->calls;
        if(cut) {
          file->fail_at=boundary+*cut;
          file->failure=failure;
        }
        try {
          const bool ready=stage_compaction(session)==Reclaim::ready;
          const bool published=ready && session.advance_persistent_reclamation({})==Reclaim::published;
          if(published)release_inactive(session);
          if(!cut)require(published,"dense control failed to publish its alternate image");
        } catch(const std::runtime_error&) {
          if(!cut)throw;
        }
      }
      if(cut)require(file->calls>file->fail_at,"dense candidate did not reach the requested failure cut");
      auto durable=image(file->stable,unit);
      NativeVolumeSelection selected;
      {
        const auto reader=NativeVolumeFile::inspect(durable,id(90));
        selected=reader.info().selection;
        require((reader.info().selection.epoch==1 || reader.info().selection.epoch==2) &&
            reader.filesystem().read("payload",0,50000)==expected &&
            reader.filesystem().read("witness",0,1000)==witness_bytes,
            "dense recovery lost acknowledged bytes during image publication");
      }
      const auto census=check_dense_selector_census(durable,selected,expected,unit);
      settled+=census!=DenseSelectorCensus::unsettled;
      dual_selectors+=census==DenseSelectorCensus::distinct;
      unsettled+=census==DenseSelectorCensus::unsettled;
      {
        auto resumed=NativeVolumeFile::resume(durable,id(90),raw);
        const auto replacement=data(expected.size(),492);
        update(resumed,replacement);
        resumed.flush();
        require(resumed.snapshot().read("payload",0,50000)==replacement,
            "dense recovery could not continue writing");
      }
      return file->calls-boundary;
    };
    const auto operations=rotate({},0);
    require(operations>16 && operations<150,"dense rotation did not cover its bounded directory and selector I/O");
    for(unsigned failure=0;failure<3;++failure)
      for(std::size_t at=0;at<operations;++at) {
        (void)rotate(at,failure);
        ++interrupted;
      }
    require(dual_selectors && settled && unsettled,"dense cut matrix missed a selector or allocation transition");
    std::cout<<"dense_session_cuts unit="<<unit<<" boundaries="<<operations<<'\n';
    std::cout<<"dense_volume_census unit="<<unit<<" checked="<<settled<<" both_selectors="<<dual_selectors
        <<" unsettled_refusals="<<unsettled<<" exact_cpu_reads=1 writes=0\n";
  }
  std::cout<<"dense_session_interruption_cases "<<interrupted<<'\n';
}

void dense_resumable_interior_reclaim() {
  using detail::DenseInteriorReclaimCursor;
  using Progress=detail::DenseInteriorReclaimProgress;
  constexpr auto unit=kStoreCommitUnit;
  const auto volume=id(214);
  auto file=std::make_shared<DenseTailRam>();
  file->bytes.failure_unit=4096;
  auto dense=detail::DenseVolumeBacking::create(file,volume,32*unit,32*unit);
  const auto bytes=data(unit,9031);
  for(const auto window:{2U,4U,6U,9U,10U,20U})dense->write_exact(window*unit,bytes);
  dense->flush();
  const std::vector<detail::DenseLogicalRange> ranges{{0,8*unit},{9*unit,2*unit},{18*unit,unit}};
  const auto reference=dense->estimate_interior_reclaim(ranges,64);
  require(reference && reference->retired_mapped_bytes==5*unit,"cursor fixture mapped retirement differs");
  const auto run=[&](DenseInteriorReclaimCursor& cursor,std::uint64_t work) {
    const auto reads=file->bytes.read_calls,calls=file->bytes.calls,admissions=file->admission_calls();
    const auto step=dense->advance_interior_reclaim(cursor,work);
    require(file->bytes.read_calls==reads && file->bytes.calls==calls && file->admission_calls()==admissions,
        "allocation cursor issued provider I/O");
    return step;
  };
  DenseInteriorReclaimCursor constrained(ranges,3);
  require(run(constrained,64).progress==Progress::unavailable &&
      dense->retire_interior_batch(constrained).progress==NativeDenseInteriorRetirementProgress::unavailable,
      "exhausted retirement workspace authorized a partial directory update");
  DenseInteriorReclaimCursor cursor(ranges,1);
  require(run(cursor,0).progress==Progress::pending,"zero work produced a partial allocation quote");
  unsigned turns=1;
  auto step=run(cursor,1);
  while(step.progress==Progress::pending) {
    require(++turns<32,"allocation cursor did not finish in one-work turns");
    step=run(cursor,1);
  }
  require(step.progress==Progress::complete && step.quote==reference && turns==7,
      "resumed allocation count skipped, duplicated or mispriced a candidate run");

  DenseInteriorReclaimCursor overwrite(ranges);
  require(run(overwrite,2).progress==Progress::pending,"overwrite control did not start a cursor");
  dense->write_exact(2*unit,std::span(bytes).first(13));
  DenseInteriorReclaimCursor unsettled(ranges);
  require(run(unsettled,32).progress==Progress::unavailable,"unfenced write produced an allocation quote");
  dense->flush();
  require(run(overwrite,32).quote==reference,"in-place write altered the mapped count");

  DenseInteriorReclaimCursor changed(ranges);
  require(run(changed,2).progress==Progress::pending,"membership control did not start a cursor");
  const auto owned=dense->file_space().owned_payload_bytes;
  dense->reclaim_range(2*unit,unit);
  dense->flush();
  dense->write_exact(8*unit,bytes);
  dense->flush();
  require(dense->file_space().owned_payload_bytes==owned && run(changed,32).progress==Progress::unavailable,
      "equal-cardinality allocation change reused a stale count");
  const auto stale_calls=file->bytes.calls,stale_reads=file->bytes.read_calls;
  require(dense->retire_interior_batch(cursor).progress==NativeDenseInteriorRetirementProgress::unavailable &&
      file->bytes.calls==stale_calls && file->bytes.read_calls==stale_reads,
      "completed allocation cursor survived a same-cardinality membership change");
  DenseInteriorReclaimCursor current(ranges);
  const auto observed=run(current,32).quote;
  require(observed==dense->estimate_interior_reclaim(ranges,64) && observed && observed->retired_mapped_bytes==4*unit,
      "restarted cursor did not match the settled allocation");

  dense->reclaim_range(20*unit,unit);
  dense->flush();
  DenseInteriorReclaimCursor shortened(ranges);
  require(run(shortened,2).progress==Progress::pending,"tail control did not start a cursor");
  const auto before_tail=file->extent();
  require(dense->advance_tail(unit) && file->extent()==before_tail-unit,"cursor fixture did not shorten the free tail");
  const auto after_tail=run(shortened,32).quote;
  require(after_tail && after_tail->current_file_bytes==file->extent() && after_tail->retired_mapped_bytes==4*unit &&
      after_tail==dense->estimate_interior_reclaim(ranges,64),"physical tail shortening changed logical cursor pricing");

  DenseInteriorReclaimCursor reopened(ranges);
  require(run(reopened,2).progress==Progress::pending,"reopen control did not start a cursor");
  dense.reset();
  dense=detail::DenseVolumeBacking::open(file,true);
  require(run(reopened,32).progress==Progress::unavailable,"new allocator instance accepted a retired cursor");
  DenseInteriorReclaimCursor overlap({{0,8*unit},{6*unit,unit}});
  require(run(overlap,32).progress==Progress::unavailable,"resumable allocation count accepted overlapping ranges");
  std::cout<<"dense_resumable_interior_reclaim turns="<<turns<<" work_per_turn=1 mapped_before="
      <<reference->retired_mapped_bytes<<" mapped_after="<<observed->retired_mapped_bytes
      <<" stale_membership=1 refreshed_eof=1 reopened_refusal=1 provider_calls=0\n";
}

void dense_tail_retirement() {
  constexpr auto unit=kStoreCommitUnit;
  const auto live=data(6*unit,401),witness=data(unit,402);
  auto source=std::make_shared<DenseTailRam>();
  source->bytes.failure_unit=4096;
  {
    auto dense=detail::DenseVolumeBacking::create(source,id(90),32*unit,16*unit);
    require(!dense->estimate_seal_footprint({0,8*unit},{24*unit,2*unit},2*unit+1,5*unit+1),
        "unmapped source received a seal estimate");
    dense->write_exact(0,live);
    dense->write_exact(24*unit,witness);
    dense->flush();
    const std::array ranges{detail::DenseLogicalRange{unit,2*unit},detail::DenseLogicalRange{10*unit,unit}};
    const std::array overlap{detail::DenseLogicalRange{unit,2*unit},detail::DenseLogicalRange{2*unit,unit}};
    const auto quote_reads=source->bytes.read_calls,quote_calls=source->bytes.calls;
    const auto interior=dense->estimate_interior_reclaim(ranges,3);
    require(interior==detail::DenseInteriorReclaimQuote{11*unit,2*unit,9*unit} &&
        !dense->estimate_interior_reclaim(ranges,2) && !dense->estimate_interior_reclaim(overlap,8) &&
        source->bytes.read_calls==quote_reads && source->bytes.calls==quote_calls,
        "interior quote lost exact mapped bytes, work admission or provider isolation");
    dense->reclaim_range(unit,2*unit);
    require(!dense->estimate_seal_footprint({0,8*unit},{24*unit,2*unit},2*unit+1,5*unit+1),
        "uncommitted retirement was priced as settled");
    require(!dense->tail_work_pending(unit),"uncommitted directory retirement authorized physical reuse");
    require(!dense->estimate_interior_reclaim(ranges,3),"interior quote accepted an uncommitted allocation map");
    dense->flush();
    const auto space=dense->file_space();
    require(space.file_end==11*unit && space.owned_payload_bytes==5*unit &&
        space.interior_reusable_bytes==2*unit && !space.retired_tail_bytes &&
        space.allocated_file_bytes==space.file_end,"dense accounting confused interior holes and outer extent");
    const auto reads=source->bytes.read_calls,calls=source->bytes.calls;
    const auto forecast=dense->estimate_seal_footprint({0,8*unit},{24*unit,2*unit},2*unit+1,5*unit+1);
    require(forecast && forecast->current_file_bytes==11*unit && forecast->current_fully_packed_bytes==9*unit &&
        forecast->additional_advice_bytes==unit && forecast->sealed_fully_packed_bound==8*unit &&
        forecast->sealed_with_advice_fully_packed_bound==9*unit && forecast->staging_file_bound==15*unit &&
        forecast->staging_with_advice_file_bound==16*unit && !forecast->funding,
        "allocation-only seal estimate lost live slots, holes or partial advice");
    require(!dense->estimate_seal_footprint({0,8*unit},{24*unit,2*unit},2*unit+1,5*unit+1,0) &&
        !dense->estimate_seal_footprint({0,8*unit},{24*unit,2*unit},2*unit+1,5*unit+1,1) &&
        dense->estimate_seal_footprint({0,8*unit},{24*unit,2*unit},2*unit+1,5*unit+1,2)==forecast,
        "seal estimate did not share the source and advice run budget");
    const detail::DenseSealCandidate file_plan{2*unit+1,5*unit+1}, private_plan{2*unit+1,3*unit};
    const auto quote_pair=[&](std::uint64_t budget) {
      return dense->estimate_seal_footprints({0,8*unit},{24*unit,2*unit},file_plan,private_plan,budget);
    };
    const auto declined=quote_pair(1), together=quote_pair(2);
    const auto private_only=dense->estimate_seal_footprint({0,8*unit},{24*unit,2*unit},
        private_plan.sealed_bytes,private_plan.staging_bytes,2);
    require(!declined.file && !declined.private_memory && together.file==forecast &&
        private_only && together.private_memory==private_only,
        "workspace comparison did not price both plans within the same two visits");
    const auto tight=dense->estimate_seal_footprint({0,8*unit},{24*unit,2*unit},2*unit+1,6*unit+1);
    require(tight && tight->staging_file_bound==16*unit && !tight->staging_with_advice_file_bound,
        "seal estimate admitted advice past the stored physical limit");
    const auto empty=dense->estimate_seal_footprint({0,8*unit},{26*unit,2*unit},2*unit+1,3*unit);
    require(empty && empty->additional_advice_bytes==2*unit && empty->staging_file_bound==12*unit &&
        empty->sealed_with_advice_fully_packed_bound==10*unit &&
        dense->estimate_seal_footprint({0,8*unit},{26*unit,2*unit},2*unit+1,3*unit,1)==empty,
        "seal estimate charged an unmapped advice lookup or lost staging bytes");
    rejects([&]{(void)dense->estimate_seal_footprint({0,8*unit},{7*unit,2*unit},2*unit,3*unit);},
        "overlapping source and advice were priced independently");
    require(source->bytes.calls==calls && source->bytes.read_calls==reads,"seal accounting issued provider I/O");
  }
  const auto check=[&](const detail::DenseVolumeBacking& backing) {
    Bytes content(6*unit),last(unit),expected=live;
    std::fill_n(expected.begin()+unit,2*unit,std::byte{});
    backing.read_exact(0,content);
    backing.read_exact(24*unit,last);
    require(content==expected && last==witness,"dense tail work changed owned data or reclaimed holes");
  };
  const auto turn=[&](const std::shared_ptr<DenseTailRam>& file,bool verify_progress) {
    auto dense=detail::DenseVolumeBacking::open(file,true);
    try {
      require(dense->tail_work_pending(unit) && dense->advance_tail(unit),"tail copy was not admitted");
      const auto moved=dense->file_space();
      require(moved.file_end==11*unit && moved.retired_tail_bytes==unit &&
        moved.interior_reusable_bytes==unit,"relocating one unit did not release the correct tail");
      if(verify_progress)check(*dense);
      require(dense->advance_tail(unit),"published move did not admit suffix release");
      const auto shortened=dense->file_space();
      require(shortened.file_end==10*unit && !shortened.retired_tail_bytes &&
          shortened.allocated_file_bytes==10*unit && shortened.owned_payload_bytes==5*unit,
          "prefix-preserving truncate did not reduce the backing file");
      return true;
    }catch(const std::runtime_error&) {
      if(verify_progress)throw;
      rejects([&]{dense->flush();},"uncertain tail operation admitted another write");
      check(*dense);
      return false;
    }
  };
  const auto control=DenseTailRam::replay(*source);
  require(turn(control,true),"dense tail control failed");
  const auto boundaries=control->bytes.calls;
  std::cout<<"dense_tail_control flushes="<<control->bytes.flushes
      <<" read_bytes="<<control->bytes.read_bytes<<'\n';
  require(boundaries>=9 && boundaries<16,"tail recovery matrix missed publication or shortening boundaries");
  for(unsigned mode=0;mode<3;++mode)
    for(std::size_t cut=0;cut<boundaries;++cut) {
      auto trial=DenseTailRam::replay(*source);
      trial->bytes.fail_at=cut;
      trial->bytes.failure=mode;
      require(!turn(trial,false),"dense tail cut was not observed");
      auto recovered=DenseTailRam::replay(*trial);
      check(*detail::DenseVolumeBacking::open(recovered,false));
      {
        auto dense=detail::DenseVolumeBacking::open(recovered,true);
        for(unsigned i=0;i<6 && dense->tail_work_pending(unit);++i)
          require(dense->advance_tail(unit),"recovered ownership did not continue tail work");
        require(dense->file_space().file_end==9*unit,"continued evacuation did not pack the live prefix");
        check(*dense);
        dense->write_exact(25*unit,witness);
        dense->flush();
      }
      check(*detail::DenseVolumeBacking::open(DenseTailRam::replay(*recovered),false));
    }
  {
    auto neutral=DenseTailRam::replay(*source);
    neutral->truncate_qualified=false;
    auto dense=detail::DenseVolumeBacking::open(neutral,true);
    require(!dense->tail_work_pending(unit) && !dense->advance_tail(unit) && !neutral->bytes.calls,
        "ordinary flush support alone authorized dense shortening");
  }
  enum class CopyFault {source_read,target_read,target_byte};
  for(const auto fault:{CopyFault::source_read,CopyFault::target_read,CopyFault::target_byte}) {
    auto trial=DenseTailRam::replay(*source);
    auto dense=detail::DenseVolumeBacking::open(trial,true);
    const bool reading_source=fault==CopyFault::source_read;
    const auto offset=(reading_source?11:6)*unit-1;
    if(fault==CopyFault::target_byte) {
      trial->bytes.corrupt_read_offset=offset;
      trial->bytes.corrupt_read_number=1;
    }else trial->bytes.unreadable_offsets[0]=offset;
    rejects([&]{(void)dense->advance_tail(unit);},"failed exact payload read published a new physical owner");
    const auto copies=reading_source?0U:1U;
    // The reopened allocator first fences the retained allocation.
    require(trial->bytes.writes==copies && trial->bytes.flushes==1+copies,
        "payload refusal continued into metadata publication");
    rejects([&]{dense->flush();},"failed payload read left the allocator writable");
    check(*detail::DenseVolumeBacking::open(DenseTailRam::replay(*trial),false));
  }
  std::cout<<"dense_tail_payload_read_refusals=3 exact_cpu=1\n";
  using Damage=DenseTailRam::FlushDamage;
  constexpr std::array<Damage,4> replica_damage{{{3,2*unit+48},{4,2*unit+48},{4,3*unit+48},{4,48}}};
  for(const auto damage:replica_damage) {
    auto trial=DenseTailRam::replay(*source);
    trial->flush_damage=damage;
    {
      const auto writer=detail::DenseVolumeBacking::open(trial,true);
      bool refused=false;
      try { (void)writer->advance_tail(unit); }
      catch(const NativeFsError& error) {
        require(error.code()==NativeFsErrorCode::storage_failure,"same-group relocation lost its storage failure status");
        refused=true;
      }
      require(refused && trial->bytes.flushes==damage.after && trial->extent()==11*unit,
          "same-group relocation advanced past damaged allocation metadata");
      rejects([&]{writer->flush();},"damaged same-group relocation left the writer usable");
      require(!writer->advance_tail(unit),"damaged same-group relocation exposed its old source to shortening");
      check(*writer);
    }
    const auto recovered=DenseTailRam::replay(*trial);
    check(*detail::DenseVolumeBacking::open(recovered,false));
    {
      const auto writer=detail::DenseVolumeBacking::open(recovered,true);
      require(writer->advance_tail(unit),"fresh owner could not continue the recovered same-group relocation");
      writer->write_exact(25*unit,witness);
      writer->flush();
    }
    check(*detail::DenseVolumeBacking::open(DenseTailRam::replay(*recovered),false));
  }
  std::cout<<"dense_tail_fences refused="<<replica_damage.size()<<" exact_cpu=1 subsequent_write=1\n";
  std::cout<<"dense_tail_interruption boundaries="<<boundaries<<" cuts="<<boundaries*3
      <<" retained_prefix_verified=1\n";
}

unsigned scratch_leases=0;
std::uint64_t last_scratch_capacity=0;
class ModelSealScratch final:public detail::NativeSealScratch {
 public:
  ModelSealScratch(std::uint64_t capacity,StoreIoContract storage) {
    auto model=std::make_shared<Ram>();
    model->capacity=capacity;
    model->failure_unit=storage.write_failure_unit_bytes;
    store_=std::move(model);
    last_scratch_capacity=capacity;
    ++scratch_leases;
  }
  ~ModelSealScratch() override{--scratch_leases;}
  const std::shared_ptr<StoreByteIo>& store() const noexcept override{return store_;}
  bool retire_step() override {
    if(store_.use_count()!=1)return false;
    store_.reset();
    return true;
  }
 private:
  std::shared_ptr<StoreByteIo> store_;
};
std::unique_ptr<detail::NativeSealScratch> model_seal_scratch(std::uint64_t bytes,StoreIoContract storage) noexcept {
  try{return std::make_unique<ModelSealScratch>(bytes,storage);}
  catch(const std::bad_alloc&){return {};}
}

void stage_file_seal(NativeFileSession& session,StoreIdentity next,detail::NativeSealScratchOffer scratch={}) {
  const auto reclaim=session.persistent_reclamation_pending();
  const auto optional=session.persistent_reclamation_pending(true);
  if(reclaim || !optional) {
    const auto space=session.indexed_volume_space();
    const auto input=session.workload_info();
    const auto advice=session.optimization_info();
    std::cerr<<"paired seal admission reclaim="<<reclaim<<" optional="<<optional
        <<" occupied="<<space.total_bytes-space.free_bytes<<" obsolete="<<space.obsolete_bytes
        <<" input_enabled="<<input.enabled<<" input_bytes="<<input.committed_input_bytes
        <<" advice_phase="<<static_cast<unsigned>(advice.phase)<<" advice_sequence="<<advice.sequence<<'\n';
  }
  require(!reclaim && optional,
      "append-only input did not fund optional paired sealing");
  require(session.advance_persistent_reclamation([&]{return next;},true,scratch)==Reclaim::copying,
      "paired sealing did not reserve private preparation");
  for(unsigned turn=0;turn<4096;++turn) {
    const auto progress=session.advance_persistent_reclamation({},true);
    if(progress==Reclaim::ready)return;
    require(progress==Reclaim::copying,"paired sealing did not reach its checked selection");
  }
  throw std::runtime_error("paired sealing exceeded the fixture's advance limit");
}

void near_full_volatile_seal(bool expect_success,bool private_credit=false) {
  constexpr auto unit=4096U;
  constexpr PagedStoreLimits limits{6ULL*1024*1024};
  constexpr auto slot=limits.maximum_physical_bytes;
  constexpr auto active=kNativeVolumeFileImageOffset;
  constexpr auto spare=active+slot;
  const auto volume=id(78),first=id(79),second=id(80);
  const auto payload=data(2'861'348,167);
  const Bytes sparse(private_credit?256*1024:2*1024*1024);
  auto seed=std::make_shared<SparseVolumeRam>(unit,2*slot+2*1024*1024);
  {
    auto session=NativeVolumeFile::create(seed,volume,first,limits,raw);
    put(session,"payload",payload);
    put(session,"witness",witness_bytes);
    put(session,"sparse",sparse);
    require(!session.persistent_reclamation_pending() &&
        session.persistent_reclamation_pending(NativeVolumeReclaimMode::include_cold,slot) &&
        (!private_credit || !session.persistent_reclamation_pending(true)),
        "near-full fixture did not isolate the intended seal credit");
  }
  const auto verify=[&](const NativeFilesystemSnapshot& snapshot) {
    snapshot.verify_all();
    require(snapshot.read("payload",0,payload.size())==payload &&
        snapshot.read("witness",0,witness_bytes.size())==witness_bytes &&
        snapshot.read("sparse",0,sparse.size())==sparse,"near-full sealing changed acknowledged data");
  };
  const auto original=seed->occupied();
  for(bool offered:{false,true}) {
    auto io=seed->replay();
    auto sealed=false;
    {
      auto session=NativeVolumeFile::resume(io,volume,raw);
      std::optional<NativeFilesystemSnapshot> pinned(session.snapshot());
      const auto offer=offered?detail::NativeSealScratchOffer{slot,model_seal_scratch}:detail::NativeSealScratchOffer{};
      if(private_credit && offered && expect_success) {
        constexpr auto cold=NativeVolumeReclaimMode::include_cold;
        const auto writes=io->io.write_bytes;
        const auto settled=session.optimization_info().settled_input_bytes;
        unsigned identities=0;
        const detail::NativeSealScratchOffer declined{slot,
            [](std::uint64_t,StoreIoContract) noexcept -> std::unique_ptr<detail::NativeSealScratch> {return {};}};
        require(session.persistent_reclamation_pending(cold,slot) &&
            !session.persistent_reclamation_pending(cold,kStoreCommitUnit-1),
            "only a fitting private allocation should make sealing due");
        require(session.advance_persistent_reclamation([&]{++identities;return second;},cold,declined)==Reclaim::idle &&
            !identities && io->io.write_bytes==writes && session.optimization_info().settled_input_bytes==settled &&
            session.persistent_reclamation_pending(cold,slot),"refused scratch charged or wrote persistent state");
      }
      auto step=session.advance_persistent_reclamation([&]{return second;},true,offer);
      for(unsigned i=0;step==Reclaim::copying;++i) {
        require(i<4096,"near-full sealing exceeded its step budget");
        step=session.advance_persistent_reclamation({},true);
      }
      require(session.volume_info().selection.epoch==1 && pinned->read("payload",0,payload.size())==payload,
          "near-full staging changed the selected source");
      if(step==Reclaim::ready) {
        require(session.advance_persistent_reclamation({},true)==Reclaim::published &&
            session.volume_info().selection.sealed_range &&
            session.advance_persistent_reclamation({},true)==Reclaim::pinned,
            "near-full seal did not preserve the old pinned range");
        sealed=true;
      } else {
        require(step==Reclaim::failed || step==Reclaim::idle,"near-full staging did not terminate");
      }
      pinned.reset();
      release_inactive(session);
      require(!scratch_leases && (sealed?!io->allocated_extent(active,slot):!io->allocated_extent(spare,slot)),
          "near-full seal retained abandoned scratch or a released range");
    }
    const auto reopened=NativeVolumeFile::inspect(io->replay(),volume);
    verify(reopened.filesystem());
    require(bool(reopened.info().selection.sealed_range)==sealed,"CPU reopen disagreed with settled selection");
    if(!offered)require(!sealed && io->occupied()==original,"file workspace unexpectedly fit the near-full range");
    if(offered && expect_success)require(sealed && io->occupied()<original,"admitted memory workspace did not seal");
    std::cout<<"near_full_seal offered="<<offered<<" private_credit="<<private_credit
        <<" sealed="<<sealed<<" slot_bytes="<<slot
        <<" source_bytes="<<original<<" settled_bytes="<<io->occupied()
        <<" released_scratch="<<!scratch_leases<<" cpu_exact=1\n";
  }
}

void funded_cold_seal() {
  if(!store_zstd_available())return;
  constexpr auto unit=4096U;
  constexpr PagedStoreLimits limits{12ULL*1024*1024};
  constexpr StoreCompressionOptions planes{StoreCompressionMode::automatic,3,true,true};
  const auto volume=id(81),first=id(82),next=id(83);
  auto payload=data(2'861'348,167);
  for(std::size_t at=0;at+3<payload.size();at+=4) {
    payload[at+2]=std::byte{4};
    payload[at+3]=std::byte{7};
  }
  auto io=std::make_shared<SparseVolumeRam>(unit,2*limits.maximum_physical_bytes+2*1024*1024);
  std::uint64_t before=0;
  std::uint64_t old_projection=0,admitted_workspace=0;
  {
    auto session=NativeVolumeFile::create(io,volume,first,limits,planes);
    put(session,"payload",payload);
    put(session,"witness",witness_bytes);
    before=io->occupied();
    const auto space=session.indexed_volume_space();
    const auto appended=space.total_bytes-space.free_bytes;
    const auto legacy_projection=appended/2+2*kStoreCommitUnit-unit;
    old_projection=((legacy_projection+kStoreCommitUnit-1)/kStoreCommitUnit)*kStoreCommitUnit;
    std::optional<NativeFilesystemSnapshot> held(session.snapshot());
    const detail::NativeSealScratchOffer offer{limits.maximum_physical_bytes,model_seal_scratch};
    last_scratch_capacity=0;
    stage_file_seal(session,next,offer);
    admitted_workspace=last_scratch_capacity;
    require(admitted_workspace && admitted_workspace<old_projection,
        "retired append allocations inflated the funded folded workspace");
    require(session.advance_persistent_reclamation({},true)==Reclaim::published &&
        session.volume_info().selection.sealed_range && session.volume_info().selection.epoch==2 &&
        session.volume_info().selection.image_identity==next,
        "funded cold policy published an intermediate mirrored image");
    require(held->read("payload",0,payload.size())==payload &&
        session.advance_persistent_reclamation({},true)==Reclaim::pinned,
        "funded cold sealing retired the previous generation early");
    held.reset();
    release_inactive(session);
  }
  const auto reopened=NativeVolumeFile::inspect(io->replay(),volume);
  reopened.filesystem().verify_all();
  require(reopened.filesystem().read("payload",0,payload.size())==payload &&
      reopened.filesystem().read("witness",0,witness_bytes.size())==witness_bytes &&
      reopened.info().selection.sealed_range && io->occupied()<before && !scratch_leases,
      "funded folded compression changed durable contents or retained staging");
  std::cout<<"funded_cold_seal before="<<before<<" after="<<io->occupied()
      <<" append_based_workspace_bytes="<<old_projection<<" admitted_workspace_bytes="<<admitted_workspace
      <<" direct_selection=1 scratch_retired=1 cpu_exact=1\n";
}

void sealed_ranges(bool volatile_workspace) {
  const auto payload=data(2'861'348,167);
  const Bytes sparse(2*1024*1024);
  const auto size=static_cast<std::uint32_t>(payload.size());
  const auto volume=id(70),first=id(71),second=id(72),third=id(73);
  for(const auto unit:{4096U,65536U}) {
    const PagedStoreLimits plan{(unit==4096?8ULL:16ULL)*1024*1024};
    const auto slot=plan.maximum_physical_bytes;
    const auto offer=volatile_workspace?detail::NativeSealScratchOffer{slot,model_seal_scratch}:
        detail::NativeSealScratchOffer{};
    const auto older=kNativeVolumeFileImageOffset,newer=older+slot;
    auto seed=std::make_shared<SparseVolumeRam>(unit,2*slot+2*1024*1024);
    {
      auto session=NativeVolumeFile::create(seed,volume,first,plan,raw);
      put(session,"payload",payload);
      put(session,"witness",witness_bytes);
      require(!session.volume_info().selection.sealed_range,"initial layout was not the historical mirror");
      require(!session.persistent_reclamation_pending(true),"unfunded sealing started a persistent rewrite");
      put(session,"sparse",sparse);
    }
    const auto before=seed->occupied();
    auto io=seed->replay();
    std::size_t selection_calls=0;
    std::uint64_t after=0,backing_writes=0;
    {
      auto session=NativeVolumeFile::resume(io,volume,raw);
      const auto handle=session.open("payload",{true,true,false});
      std::optional<NativeFilesystemSnapshot> held(session.snapshot());
      stage_file_seal(session,second,offer);
      require(bool(io->range_reclaims)!=volatile_workspace && scratch_leases==0 &&
          session.volume_info().selection.epoch==1 &&
          NativeVolumeFile::inspect(io->replay(),volume).filesystem().read("payload",0,size)==payload,
          "private workspace retirement affected the selected source");
      const auto start=io->io.calls;
      require(session.advance_persistent_reclamation({},true)==Reclaim::published,"sealed file was not selected");
      selection_calls=io->io.calls-start;
      backing_writes=io->io.write_bytes;
      const auto selected=session.volume_info();
      require(selected.selection.epoch==2 && selected.selection.image_identity==second &&
          selected.selection.sealed_range && !selected.degraded && selection_calls==5,
          "paired publication did not flush the candidate and then bind it in two ordered records");
      require(session.read(handle,0,size)==payload && held->read("payload",0,size)==payload,
          "selection changed a live handle or retained snapshot");
      require(session.advance_persistent_reclamation({})==Reclaim::pinned &&
          io->allocated_extent(older,slot)!=0,"old image retired while its reader was pinned");
      held.reset();
      release_inactive(session);
      after=io->occupied();
      require(!io->allocated_extent(older,slot) && after<before &&
          session.snapshot().read("witness",0,5000)==witness_bytes,
          "sealing did not return physical model allocation or preserve the witness");
      session.cleanup(handle,false);
      session.close(handle);
    }
    // The ordinary byte reader can reopen the selected file without a sparse
    // allocation interface, even though the reported EOF includes discarded workspace.
    const auto portable=image(io->io.stable,unit);
    const auto read_only=NativeVolumeFile::inspect(portable,volume);
    require(read_only.info().selection.sealed_range &&
        read_only.filesystem().read("payload",0,size)==payload,"independent reader did not resolve the sealed pair");
    {
      const auto backing=image(io->io.stable,unit);
      const auto selected_file=NativeVolumeFile::open_recovery_file(backing,"payload",
          NativeRecoveryScope::selected_file,volume);
      require(selected_file.read(0,size)==payload,"selected recovery changed the sealed payload");
      selected_file.verify_source();
      require(!backing->writes && !backing->flushes,"selected recovery wrote to the sealed image");
    }
    auto mismatched=io->replay();
    const auto roundtrip_base=read_only.info().selection.sealed_range->indexed_end;
    for(unsigned index=0;index<2;++index) {
      auto record=std::span(mismatched->io.stable).subspan(index*kStoreCommitUnit,kStoreCommitUnit);
      const auto changed=roundtrip_base+unit;
      for(unsigned byte=0;byte<8;++byte)record[120+byte]=static_cast<std::byte>(255U&(changed>>(8*byte)));
      const auto digest=detail::record_digest(record.first(record.size()-detail::Digest{}.size()));
      std::ranges::copy(digest,record.end()-digest.size());
    }
    mismatched->io.live=mismatched->io.stable;
    rejects([&]{(void)NativeVolumeFile::inspect(mismatched,volume);},
        "an independently valid selector disagreed with the sealed tail binding");
    require(!mismatched->io.writes,"placement verification changed the backing");

    for(bool lose_descriptor:{false,true}) {
      auto damaged=io->replay();
      if(lose_descriptor) {
        // Derive the first descriptor allocation from the selected base geometry.
        const auto range=*read_only.info().selection.sealed_range;
        auto file=std::span(damaged->io.stable);
        require(newer<=file.size() && range.base_bytes>=8 && range.base_bytes<=file.size()-newer,
            "selected sealed base lies outside the file");
        auto base=file.subspan(static_cast<std::size_t>(newer),static_cast<std::size_t>(range.base_bytes));
        const auto magic=[](std::span<const std::byte> unit_bytes) {
          return std::string_view(reinterpret_cast<const char*>(unit_bytes.data()),8);
        };
        const bool packed=magic(base)=="FLTXSP03";
        require(packed || magic(base)=="FLTXSP02" || magic(base)=="FLTXSP01","unexpected sealed base format");
        constexpr auto stripe_blocks=detail::kProtectedStripeDataUnits;
        constexpr auto descriptor_bytes=352U;
        const auto folded=detail::folded_mirror_extent(range.indexed_end);
        const auto blocks=1+(folded-1)/unit;
        const auto stripes=1+(blocks-1)/stripe_blocks;
        const auto first_group=packed?(std::min<std::uint64_t>)(stripes,unit/descriptor_bytes):1;
        const auto data_units=(std::min)(blocks,first_group*stripe_blocks);
        const auto descriptor_offset=(2+data_units+(packed?first_group:0))*unit;
        require(descriptor_offset<=base.size() && unit<=base.size()-descriptor_offset,
            "sealed descriptor allocation lies outside the base");
        auto descriptor=base.subspan(static_cast<std::size_t>(descriptor_offset),unit);
        require(magic(descriptor)=="FLTXSD01","sealed descriptor allocation differs");
        std::ranges::fill(descriptor,std::byte{});
      }else {
        const auto stripe=static_cast<std::size_t>(newer+kVolumeHeadBytes);
        damaged->io.stable.at(stripe)^=std::byte{0x80};
      }
      damaged->io.live=damaged->io.stable;
      {
        const auto reader=damaged->replay();
        const auto recovered=NativeVolumeFile::inspect(reader,volume);
        require(recovered.info().selection.sealed_range &&
            recovered.filesystem().read("payload",0,size)==payload,"sealed parity did not recover the read-only view");
        const auto extractor=damaged->replay();
        const auto selected_file=NativeVolumeFile::open_recovery_file(extractor,"payload",
            NativeRecoveryScope::selected_file,volume);
        require(selected_file.read(0,size)==payload,"selected recovery did not use surviving sealed parity");
        selected_file.verify_source();
        require(!reader->io.writes && !reader->io.flushes && !extractor->io.writes && !extractor->io.flushes,
            "read-only sealed recovery wrote to the source");
        auto refused=damaged->replay();
        rejects([&]{(void)NativeVolumeFile::resume(refused,volume,raw);},
            "degraded sealed layout acquired a writer without a repair range");
        require(!refused->io.writes && !refused->range_reclaims,"refused repair changed the source");
      }
      {
        const auto old_span=std::span(damaged->io.stable).subspan(newer,
            static_cast<std::size_t>((std::min)(slot,damaged->io.extent()-newer)));
        const Bytes damaged_source(old_span.begin(),old_span.end());
        auto restored=NativeVolumeFile::resume(damaged,volume,raw,NativeDispositionPolicy::aggregate,[]{return id(74);});
        require(restored.volume_info().selection.epoch==3 && restored.volume_info().selection.image_identity==id(74) &&
            !restored.volume_info().selection.sealed_range &&
            restored.snapshot().read("payload",0,size)==payload &&
            std::ranges::equal(damaged_source,std::span(damaged->io.stable).subspan(newer,damaged_source.size())),
            "sealed startup repair modified the source or lost reconstructed bytes");
        release_inactive(restored);
        require(!damaged->allocated_extent(newer,slot),"repaired volume kept the damaged range allocated");
      }
      require(NativeVolumeFile::inspect(damaged->replay(),volume).filesystem().read("payload",0,size)==payload,
          "independent reader could not reopen the repaired mirror");
    }

    auto obsolete=seed->replay();
    {
      auto session=NativeVolumeFile::resume(obsolete,volume,raw);
      const auto handle=session.open("payload",{true,true,false});
      require(session.advance_persistent_reclamation([&]{return second;},true,offer)==Reclaim::copying,
          "stale source fixture did not admit its workspace");
      for(unsigned turn=0;!obsolete->allocated_extent(newer,slot) && turn<1024;++turn)
        require(session.advance_persistent_reclamation({},true)==Reclaim::copying,
            "stale source fixture did not reach private writes");
      require(obsolete->allocated_extent(newer,slot)!=0,"stale source fixture has no private allocation");
      const std::byte edited_first=payload.front()^std::byte{1};
      session.write(handle,0,{&edited_first,1});
      require(session.advance_persistent_reclamation({},true)==Reclaim::retiring,
          "changed source allowed private preparation to continue");
      release_inactive(session);
      require(session.volume_info().selection.epoch==1 && !obsolete->allocated_extent(newer,slot) && !scratch_leases &&
          session.read(handle,0,1)==Bytes(1,edited_first) && !session.persistent_reclamation_pending(true),
          "retired stale preparation changed selection, data or funding");
      session.cleanup(handle,false);
      session.close(handle);
    }
    if(volatile_workspace) {
      auto pressure=seed->replay();
      {
        auto session=NativeVolumeFile::resume(pressure,volume,raw);
        require(session.advance_persistent_reclamation([&]{return second;},true,offer)==Reclaim::copying &&
            scratch_leases==1,"paired seal pressure fixture did not acquire its workspace");
        for(unsigned turn=0;!pressure->allocated_extent(newer,slot) && turn<1024;++turn)
          require(session.advance_persistent_reclamation({},true)==Reclaim::copying,
              "paired seal pressure fixture did not create a partial durable candidate");
        require(pressure->allocated_extent(newer,slot) && session.shed_persistent_seal_scratch(0) &&
            !scratch_leases && !session.shed_persistent_seal_scratch(0) &&
            session.volume_info().selection.epoch==1,
            "pressure did not abandon the unselected build and release its immediate memory lease");
        release_inactive(session);
        require(!pressure->allocated_extent(newer,slot),"pressure left an inactive disk allocation");
      }
      require(NativeVolumeFile::inspect(pressure,volume).filesystem().read("payload",0,size)==payload,
          "pressure changed the selected bytes");
    }
    auto resumed=io->replay();
    auto edited=payload;
    const auto edit=data(3119,547);
    const auto edit_at=kNativeExtentBytes-19;
    std::ranges::copy(edit,edited.begin()+edit_at);
    const auto shortened=data(117'372,47);
    {
      auto session=NativeVolumeFile::resume(resumed,volume,raw);
      const auto handle=session.open("payload",{true,true,false});
      session.write(handle,edit_at,edit);
      require(session.read(handle,0,size)==edited &&
          NativeVolumeFile::inspect(resumed->replay(),volume).filesystem().read("payload",0,size)==edited,
          "writable reopen did not persist the changed tail");
      std::optional<NativeFilesystemSnapshot> held(session.snapshot());
      session.truncate(handle,0);
      session.write(handle,0,shortened);
      require(stage_compaction(session,73)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published,"ordinary reclamation did not rotate a sealed source");
      require(session.volume_info().selection.image_identity==third &&
          !session.volume_info().selection.sealed_range && held->read("payload",0,size)==edited &&
          session.advance_persistent_reclamation({})==Reclaim::pinned,"old sealed components lost their common range pin");
      held.reset();
      release_inactive(session);
      require(!resumed->allocated_extent(newer,slot) &&
          session.read(handle,0,static_cast<std::uint32_t>(shortened.size()))==shortened,
          "two-part image retirement changed the new selection");
      session.cleanup(handle,false);
      session.close(handle);
    }
    require(NativeVolumeFile::inspect(resumed->replay(),volume).filesystem().read("payload",0,size)==shortened,
        "mirrored successor after sealed retirement did not reopen");

    std::array<unsigned,2> recovered{};
    for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<selection_calls;++cut) {
      auto torn=seed->replay();
      auto session=NativeVolumeFile::resume(torn,volume,raw);
      stage_file_seal(session,second,offer);
      const auto start=torn->io.calls;
      torn->io.failure=mode;
      torn->io.fail_at=start+cut;
      if(!cut)
        require(session.advance_persistent_reclamation({},true)==Reclaim::failed &&
            session.volume_info().selection.epoch==1,"candidate flush failure affected the source authority");
      else rejects([&]{(void)session.advance_persistent_reclamation({},true);},"interrupted selector was acknowledged");
      require(session.poisoned()==(cut!=0) && torn->io.calls==start+cut+1,
          "selector continued writing after its uncertain boundary");
      auto stable=torn->replay();
      const auto checked=NativeVolumeFile::inspect(stable->replay(),volume);
      const auto select=checked.info().selection;
      require((select.epoch==1 || select.epoch==2) &&
          select.image_identity==(select.epoch==1?first:second) &&
          select.sealed_range.has_value()==(select.epoch==2) &&
          checked.filesystem().read("payload",0,size)==payload &&
          checked.filesystem().read("witness",0,5000)==witness_bytes &&
          checked.filesystem().read("sparse",sparse.size()-4096,4096)==Bytes(4096),
          "selector cut mixed layouts or lost acknowledged files");
      ++recovered[select.epoch-1];
      auto reopened=NativeVolumeFile::resume(stable,volume,raw);
      release_inactive(reopened);
      require(!reopened.volume_info().degraded && reopened.volume_info().selection==select &&
          !stable->allocated_extent(select.epoch==1?newer:older,slot),"closed recovery did not retire the unselected slot");
      if(mode==0 && (cut==1 || cut==4)) {
        torn->io.live=torn->io.stable; // Reopen the modeled durable bytes on the same owned handle.
        require(session.recover_volume().selection==select,"in-place CPU recovery disagreed with independent selection");
        release_inactive(session);
        require(!torn->allocated_extent(select.epoch==1?newer:older,slot),
            "in-place recovery kept the reclaimer on the wrong slot");
      }
    }
    require(recovered[0] && recovered[1],"selector cuts did not reach both durable outcomes");
    std::cout<<"paired_sealed_range unit="<<unit<<" original_bytes="<<before<<" settled_bytes="<<after
        <<" old_selector="<<recovered[0]<<" new_selector="<<recovered[1]
        <<" original_handle=1 cpu_reopen=1 tail_write=1 previous_snapshot_pinned=1 mirror_successor=1"
        <<" damaged_base_repaired=1 stale_workspace_retired=1 volatile_workspace="<<volatile_workspace
        <<" attempted_backing_write_bytes="<<backing_writes<<"\n";
  }
}

void reclamation_after_reopen() {
  for(const auto unit:{4096U,65536U}) {
    auto io=std::make_shared<SparseVolumeRam>(unit);
    auto expected=data(12289,810);
    std::uint64_t original_extent=0;
    {
      auto session=NativeVolumeFile::create(io,id(90),id(91),limits,raw);
      put(session,"payload",expected);
      put(session,"witness",witness_bytes);
      for(unsigned revision=0;revision<12;++revision) {
        expected=data(expected.size(),811+revision);
        update(session,expected);
      }
      require(session.persistent_reclamation_pending(),"known history could not qualify before reopen");
      original_extent=session.snapshot().storage_info().physical_end;
    }
    const auto occupied=io->occupied();
    io=io->replay();
    std::uint64_t lower_bound=0,replacement_extent=0;
    {
      auto session=NativeVolumeFile::resume(io,id(90),raw);
      const auto reads=io->io.read_calls,writes=io->io.writes;
      const auto space=session.indexed_volume_space();
      lower_bound=space.obsolete_bytes;
      const auto pending=session.persistent_reclamation_pending();
      std::cout<<"reopened_reclamation unit="<<unit<<" original_extent="<<original_extent
          <<" lower_bound="<<lower_bound<<" pending="<<pending<<'\n';
      require(pending && space.reclamation_worthwhile() && session.volume_info().selection.epoch==1 &&
          session.advance_persistent_reclamation({})==Reclaim::idle && session.persistent_reclamation_pending() &&
          io->io.read_calls==reads && io->io.writes==writes,
          "reopened history failed to qualify for reclamation without more I/O");
      {
        const auto old=session.snapshot();
        require(stage_compaction(session)==Reclaim::ready &&
            session.advance_persistent_reclamation({})==Reclaim::published,
            "reopened history was not compacted");
        replacement_extent=session.snapshot().storage_info().physical_end;
        require(replacement_extent<original_extent && lower_bound<=original_extent-replacement_extent,
            "reopened reclaimable span exceeded the observed reduction");
        require(session.advance_persistent_reclamation({})==Reclaim::pinned && !io->range_reclaims &&
            old.read("payload",0,50000)==expected && old.read("witness",0,1000)==witness_bytes,
            "reopen reclamation retired a pinned generation");
      }
      release_inactive(session);
      require(io->occupied()<occupied && session.volume_info().selection.epoch==2,
          "reopen reclamation failed to release the old allocation");
    }
    const auto settled=io->replay();
    {
      const auto selected=NativeVolumeFile::inspect(settled,id(90));
      selected.filesystem().verify_all();
      require(selected.filesystem().read("payload",0,50000)==expected &&
          selected.filesystem().read("witness",0,1000)==witness_bytes,
          "reclaimed image lost acknowledged data on independent CPU reopen");
    }
    auto session=NativeVolumeFile::resume(settled,id(90),raw);
    require(!session.indexed_volume_space().obsolete_bytes && !session.persistent_reclamation_pending(),
        "reopen scheduled another compaction of the settled image");
    std::cout<<"reopened_reclamation_verified unit="<<unit<<" replacement_extent="<<replacement_extent
        <<" occupied_before="<<occupied<<" occupied_after="<<io->occupied()
        <<" exact_cpu_readback=1 pin_blocks_retirement=1 settled_idle=1\n";
  }
}

void capacity_repair_rotation() {
  const auto run=[&](std::optional<std::size_t> cut,unsigned mode,bool transient=false) {
    auto io=std::make_shared<SparseVolumeRam>(4096);
    Bytes expected;
    std::size_t operations=0;
    {
      auto session=NativeVolumeFile::create(io,id(90),id(91),limits,raw);
      expected=establish_history(session);
      require(stage_compaction(session)==Reclaim::ready && session.advance_persistent_reclamation({})==Reclaim::published,
          "repair fixture could not pack its selected source");
      release_inactive(session);
      require(session.volume_info().selection.epoch==2 && !session.indexed_volume_space().obsolete_bytes &&
          !session.persistent_reclamation_pending(),"packed source unnecessarily scheduled ordinary compaction");
      const auto handle=session.open("payload",{true,true,true});
      const auto pinned=session.snapshot();
      const auto packed=pinned.storage_info().physical_end;
      const auto& view=io->io.live;
      constexpr std::size_t marker=40;
      const auto start=kNativeVolumeFileImageOffset+limits.maximum_physical_bytes;
      const auto data=std::search(view.begin()+start,view.end(),expected.begin(),expected.begin()+marker);
      require(data!=view.end(),"repair fixture could not identify its active payload");
      const auto offset=static_cast<std::size_t>(data-view.begin());
      const auto peer=offset+io->io.failure_unit;
      require(peer+marker<=view.size() &&
          std::equal(expected.begin(),expected.begin()+marker,view.begin()+peer),"repair fixture peer differs");
      const auto correct=view[offset];
      io->admitted_end=io->extent();
      io->io.live[offset]^=std::byte{1};
      io->io.stable[offset]=io->io.live[offset];
      const auto before=io->io.calls;
      const auto previous_reclaims=io->range_reclaims;
      require(session.read(handle,0,50000)==expected &&
          session.repair_indexed_payload()==PagedPayloadRepairProgress::capacity &&
          session.indexed_capacity_repair_generation() && session.persistent_reclamation_pending() &&
          io->io.calls==before,"verified repair did not escalate on append refusal");

      if(transient) {
        io->io.live[offset]=io->io.stable[offset]=correct;
        require(stage_compaction(session,94)==Reclaim::failed && io->io.calls==before &&
            session.volume_info().selection.epoch==2,"a historical fault authorized a non-saving switch");
        release_inactive(session);
        require(!session.persistent_reclamation_pending(),"unchanged repair evidence retried");
      } else {
        require(stage_compaction(session,94)==Reclaim::ready,"equal-size repair did not verify its candidate");
        const auto handoff_start=io->io.calls;
        if(cut){io->io.failure=mode;io->io.fail_at=handoff_start+*cut;}
        try {
          const auto result=session.advance_persistent_reclamation({});
          require(!cut && result==Reclaim::published,"repair selector did not publish the verified candidate");
        }catch(const NativeFsError&){if(!cut)throw;}
        operations=io->io.calls-handoff_start;
        require(io->range_reclaims==previous_reclaims,"repair retired an old range before checking its readers");
        if(!cut) {
          const auto repaired=session.snapshot();
          repaired.verify_all();
          require(session.volume_info().selection.epoch==3 && repaired.storage_info().physical_end==packed &&
              !repaired.storage_info().degraded_checkpoint && session.read(handle,0,50000)==expected &&
              pinned.read("payload",0,50000)==expected && session.advance_persistent_reclamation({})==Reclaim::pinned,
              "equal-size repair lost bytes, failed to heal, or released a pinned reader");
        }
      }
    }
    const auto reopened=NativeVolumeFile::inspect(io->replay(),id(90));
    const auto epoch=reopened.info().selection.epoch;
    require((cut?(epoch==2 || epoch==3):epoch==(transient?2U:3U)) &&
        reopened.filesystem().read("payload",0,50000)==expected &&
        reopened.filesystem().read("witness",0,1000)==witness_bytes,
        "repair rotation interrupted acknowledged data");
    if(epoch==3)require(!reopened.filesystem().storage_info().degraded_checkpoint,
        "selected repair left an invalid replica");
    return operations;
  };
  const auto boundaries=run({},0);
  require(boundaries==4,"repair selector write and barrier count changed");
  (void)run({},0,true);
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut)(void)run(cut,mode);
  std::cout<<"capacity_repair_rotation equal_size=1 transient_refused=1 selector_interruptions="<<boundaries*3<<'\n';
}

void full_startup_repair_rotation() {
  const auto start=kNativeVolumeFileImageOffset+limits.maximum_physical_bytes;
  const auto make=[&](std::uint32_t unit,bool retired_context) {
    auto io=std::make_shared<SparseVolumeRam>(unit);
    Bytes expected;
    {
      auto session=NativeVolumeFile::create(io,id(90),id(91),limits,raw);
      expected=establish_history(session);
      require(stage_compaction(session)==Reclaim::ready && session.advance_persistent_reclamation({})==Reclaim::published,
          "startup repair fixture did not pack into its second range");
      release_inactive(session);
      if(retired_context) {
        session.create_entry("orphan");
        const auto handle=session.open("orphan",{true,true,true});
        session.write(handle,0,data(225,612));
        session.set_delete(handle,true);session.cleanup(handle,true);
        require(session.snapshot().needs_session_recovery(),"startup fixture did not retain a file lifetime");
      }
    }
    const auto& body=io->io.live;
    const auto marker=std::span(expected).first(40);
    const auto location=std::search(body.begin()+start,body.end(),marker.begin(),marker.end());
    require(location!=body.end(),"startup repair fixture has no selected payload");
    const auto offset=static_cast<std::size_t>(location-body.begin());
    const auto peer=offset+unit;
    require(peer+marker.size()<=body.size() && std::equal(marker.begin(),marker.end(),body.begin()+peer),
        "startup repair fixture has no payload peer");
    io->io.live[peer]^=std::byte{1};
    io->io.stable[peer]=io->io.live[peer];
    return std::pair{io,expected};
  };
  const auto [seed,expected]=make(4096,false);
  const auto verify=[&](const NativeFilesystemSnapshot& source,const Bytes& bytes) {
    require(source.read("payload",0,50000)==bytes && source.read("witness",0,1000)==witness_bytes,
        "startup rotation lost acknowledged bytes");
  };
  unsigned advisory_failures=0;
  const auto run=[&](std::optional<std::size_t> cut,unsigned mode) {
    auto io=seed->replay();io->admitted_end=io->extent();
    if(cut){io->io.fail_at=*cut;io->io.failure=mode;}
    bool attached=false;
    try {
      auto session=NativeVolumeFile::resume(io,id(90),raw,NativeDispositionPolicy::aggregate,[]{return id(94);});
      attached=true;
      const auto selected=session.volume_info().selection;
      require(selected.epoch==3 && selected.image_identity==id(94) && selected.parent_identity==id(93) &&
          !session.snapshot().storage_info().degraded_checkpoint,"startup repair did not select a verified alternate");
      verify(session.snapshot(),expected);
      if(cut) {
        require(io->io.calls>*cut && session.optimization_info().phase==NativeOptimizationPhase::unavailable &&
            session.optimization_snapshot().code==OptimizationReadCode::io_failure,
            "startup rotation accepted an interrupted authority or image operation");
        ++advisory_failures;
      }
    }catch(const std::exception&){if(!cut || attached || io->io.calls<=*cut)throw;}
    require(cut || attached,"startup rotation did not complete in the uninterrupted fixture");
    require(!io->range_reclaims,"startup rotation reclaimed a range before publication");
    const auto old=std::span(seed->io.stable).subspan(start);
    const auto after=std::span(io->io.stable).subspan(start);
    if(!std::ranges::equal(old,after)) {
      const auto differing=std::ranges::mismatch(old,after);
      std::cerr<<"startup source difference at "<<differing.in1-old.begin()
          <<" old bytes="<<old.size()<<" current bytes="<<after.size()<<" mode="<<mode
          <<" operation="<<cut.value_or(io->io.calls)<<'\n';
    }
    require(std::ranges::equal(old,after),"startup rotation changed the selected source range before retirement");
    const auto operations=io->io.calls;
    auto durable=io->replay();durable->admitted_end=durable->extent();
    std::uint64_t observed_epoch=0;
    {
      const auto recovered=NativeVolumeFile::inspect(durable,id(90));
      observed_epoch=recovered.info().selection.epoch;
      require(observed_epoch==3 || (cut && observed_epoch==2),"startup interruption exposed an unrelated selector");
      verify(recovered.filesystem(),expected);
    }
    if(cut) {
      const auto retry_id=observed_epoch==2?id(95):id(94);
      unsigned allocated=0;
      auto session=NativeVolumeFile::resume(durable,id(90),raw,NativeDispositionPolicy::aggregate,[&] {
        ++allocated;return retry_id;
      });
      require(session.volume_info().selection.epoch==3 && session.volume_info().selection.image_identity==retry_id &&
          !session.snapshot().storage_info().degraded_checkpoint && allocated==(observed_epoch==2?1U:0U),
          "startup retry did not recover the verified selection");
      verify(session.snapshot(),expected);
      release_inactive(session);
    }
    return operations;
  };
  const auto operations=run({},0);
  require(operations>6 && operations<180,"startup fallback exceeded its fault fixture bounds");
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<operations;++cut)(void)run(cut,mode);

  {
    auto rejected=seed->replay();rejected->admitted_end=rejected->extent();rejected->admitted_growth=0;
    rejects([&]{(void)NativeVolumeFile::resume(rejected,id(90),raw,NativeDispositionPolicy::aggregate,[]{return id(94);});},
        "startup repair wrote without room for its alternate");
    require(!rejected->io.writes && !rejected->range_reclaims && rejected->io.stable==seed->io.stable,
        "alternate admission refusal changed active or spare bytes");
  }
  {
    // Measure space for the first append, then leave another damaged record.
    // Rotation must use the newer checkpoint produced by that first repair.
    auto partial=seed->replay(),probe=seed->replay();
    const auto original=NativeVolumeFile::inspect(seed,id(90)).filesystem().storage_info().generation;
    {
      auto fit=NativeVolumeFile::resume(probe,id(90),raw);
      require(!fit.snapshot().storage_info().degraded_checkpoint && probe->extent()>seed->extent(),
          "startup append probe did not grow the active range");
    }
    auto& bytes=partial->io.live;
    const auto witness=std::search(bytes.begin()+start,bytes.end(),witness_bytes.begin(),witness_bytes.end());
    require(witness!=bytes.end(),"repair fixture lost its witness");
    const auto offset=static_cast<std::size_t>(witness-bytes.begin());
    bytes[offset]^=std::byte{1};partial->io.stable[offset]=bytes[offset];
    partial->admitted_end=probe->extent();
    auto repaired=NativeVolumeFile::resume(partial,id(90),raw,NativeDispositionPolicy::aggregate,[]{return id(94);});
    require(repaired.volume_info().selection.epoch==3,"partial append repair did not rotate");
    verify(repaired.snapshot(),expected);
    const auto old=image(Bytes(bytes.begin()+start,bytes.end()),4096);
    const auto retained=NativeFilesystemSnapshot::open_image(old,{NativeImageKind::indexed_paged,limits.maximum_physical_bytes});
    retained.verify_all();
    require(retained.storage_info().generation>original && retained.storage_info().degraded_checkpoint,
        "startup rotation did not retain the partially repaired current source");
    verify(retained,expected);
  }

  auto [retired,remaining]=make(65536,true);
  retired->admitted_end=retired->extent();
  auto session=NativeVolumeFile::resume(retired,id(90),raw,NativeDispositionPolicy::aggregate,[]{return id(94);});
  require(session.volume_info().selection.epoch==3 && !session.snapshot().needs_session_recovery(),
      "startup rotation did not finish a detached lifetime after selection");
  verify(session.snapshot(),remaining);
  rejects([&]{(void)session.open("orphan",{true,false,false});},"startup rotation restored a detached filename");
  std::cout<<"full_startup_rotation interruptions="<<operations*3
      <<" advisory_only_failures="<<advisory_failures
      <<" interrupted_candidate_recovered=1 selected_source_preserved=1 retired_context_recovered=1"
      <<" target_refusal_write_free=1 partial_append_reconciled=1\n";
}

void range_publication_cuts() {
  for(const auto unit:{4096U,65536U})for(const bool reconcile:{false,true}) {
    const auto run=[&](std::optional<std::size_t> cut,unsigned mode) {
      std::size_t boundaries=0;
      auto io=std::make_shared<SparseVolumeRam>(unit);
      Bytes expected;
      {
        auto session=NativeVolumeFile::create(io,id(90),id(91),limits,raw);
        expected=establish_history(session);
        require(stage_compaction(session)==Reclaim::ready,"fault matrix could not stage a verified successor");
        if(reconcile) {
          expected=data(expected.size(),170);
          update(session,expected);
        }
        const auto before=io->io.calls;
        if(cut) {
          io->io.fail_at=before+*cut;io->io.failure=mode;
        }
        try {
          const bool ready=!reconcile || stage_compaction(session)==Reclaim::ready;
          const auto published=ready?session.advance_persistent_reclamation({}):Reclaim::failed;
          if(published==Reclaim::published) {
            for(unsigned i=0;i<4 && session.persistent_reclamation_pending();++i)
              (void)session.advance_persistent_reclamation({});
          }
        }catch(const NativeFsError&){if(!cut)throw;}
        boundaries=io->io.calls-before;
        if(!cut)require(boundaries>=6 && boundaries<160 && io->range_reclaims>0,
            "fault matrix did not cross durable selection and reclamation");
      }
      auto stable=io->replay();
      {
        const auto observed=NativeVolumeFile::inspect(stable);
        require(observed.info().selection.epoch>=1 && observed.info().selection.epoch<=2 &&
            observed.filesystem().read("payload",0,50000)==expected &&
            observed.filesystem().read("witness",0,1000)==witness_bytes,
            "interrupted physical reclamation lost acknowledged data");
      }
      {
        auto recovery=NativeVolumeFile::resume(stable,{},raw);
        release_inactive(recovery);
        const auto recovered=recovery.volume_info();
        const auto inactive=kNativeVolumeFileImageOffset+
            (recovered.selection.epoch%2?limits.maximum_physical_bytes:0);
        require(!recovered.degraded && !stable->allocated_extent(inactive,limits.maximum_physical_bytes) &&
            recovery.snapshot().read("payload",0,50000)==expected,
            "interrupted range retirement did not finish after independent reopen");
      }
      return boundaries;
    };
    const auto cuts=run({},0);
    for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<cuts;++cut)(void)run(cut,mode);
    std::cout<<"range_retirement_cuts unit="<<unit<<" reconciled="<<reconcile<<" operation_boundaries="<<cuts<<" modes=3\n";
  }
}

#ifdef _WIN32
void volume_file_lifetime() {
  detail::VolumeFileLifetime healthy;
  for(const DWORD status:{ERROR_NOT_READY,ERROR_BUS_RESET,ERROR_DISK_FULL,
      ERROR_OPERATION_ABORTED,ERROR_IO_DEVICE}) {
    healthy.check(status);
    require(healthy.current(),"A transient request result retired the backing volume");
  }
  const auto observed=[](const detail::VolumeFileLifetime& lifetime,DWORD status) {
    try {
      lifetime.check(status);
    }catch(const std::system_error& error) {
      require(error.code().category()==std::system_category(),"Backing loss lost its Win32 error category");
      return static_cast<DWORD>(error.code().value());
    }
    return static_cast<DWORD>(ERROR_SUCCESS);
  };
  constexpr DWORD loss[]={ERROR_DEV_NOT_EXIST,ERROR_DEVICE_NOT_CONNECTED,
      ERROR_FILE_INVALID,ERROR_MEDIA_CHANGED,ERROR_NO_MEDIA_IN_DRIVE};
  for(const DWORD status:loss) {
    detail::VolumeFileLifetime attachment;
    auto capture=std::async(std::launch::async,[&]{return observed(attachment,status);});
    const auto error=capture.get();
    require(error==status && !attachment.current(),"Capture did not retire its backing volume");
    require(observed(attachment,ERROR_SUCCESS)==status,"Later success reopened a lost backing volume");
    require(observed(attachment,ERROR_FILE_INVALID)==status,"A later error replaced the first media failure");
    require(detail::VolumeFileLifetime{}.current(),"A fresh attachment inherited a previous handle's error");
  }
  std::cout<<"windows_backing_lifetime terminal_statuses=5 transient_statuses=5 shared_capture_fence=1"
      <<" first_error_retained=1 fresh_attachment_independent=1\n";
}

void positioned_request_retirement() {
  struct PipeHandle {
    HANDLE value;
    ~PipeHandle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
  };
  const auto name=L"\\\\.\\pipe\\flitzfs-positioned-"+std::to_wstring(GetCurrentProcessId())+L"-"+
      std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count());
  const PipeHandle server{CreateNamedPipeW(name.c_str(),PIPE_ACCESS_INBOUND|FILE_FLAG_OVERLAPPED|
      FILE_FLAG_FIRST_PIPE_INSTANCE,PIPE_TYPE_BYTE|PIPE_READMODE_BYTE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,
      1,0,4096,0,nullptr)};
  require(server.value!=INVALID_HANDLE_VALUE,"create disposable positioned request pipe");
  const PipeHandle client{CreateFileW(name.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr)};
  require(client.value!=INVALID_HANDLE_VALUE,"open disposable positioned request pipe");
  OVERLAPPED connection{};
  if(!ConnectNamedPipe(server.value,&connection)) {
    const auto status=GetLastError();
    DWORD transferred=0;
    require(status==ERROR_PIPE_CONNECTED || (status==ERROR_IO_PENDING &&
        GetOverlappedResult(server.value,&connection,&transferred,TRUE)),"positioned request pipe connection");
  }

  const detail::PositionedFileIo request;
  std::array<std::byte,8> received{};
  auto cancelled_buffer=received;
  unsigned observations=0;
  const std::function<bool()> cancel=[&]{return ++observations>=3;};
  {
    const detail::StoreCaptureReadScope capture(cancel);
    const auto cancelled=request.read(server.value,0,cancelled_buffer.data(),
        static_cast<DWORD>(cancelled_buffer.size()),&capture);
    require(cancelled.error==ERROR_OPERATION_ABORTED && !cancelled.bytes && observations>=3,
        "a pending positioned request did not retire on cancellation");
  }
  const std::array pattern{std::byte{11},std::byte{22},std::byte{33},std::byte{44},
      std::byte{55},std::byte{66},std::byte{77},std::byte{88}};
  DWORD written=0;
  require(WriteFile(client.value,pattern.data(),static_cast<DWORD>(pattern.size()),&written,nullptr) &&
      written==pattern.size(),"fill pipe after retired request");
  const auto next=request.read(server.value,0,received.data(),static_cast<DWORD>(received.size()));
  require(next.error==ERROR_SUCCESS && next.bytes==pattern.size() && received==pattern &&
      cancelled_buffer==std::array<std::byte,8>{},"retired request retained its buffer or consumed later bytes");
  std::cout<<"windows_positioned_request pending_cancelled=1 event_reused=1 retired_buffer_unchanged=1\n";
}

void disposable_file(const std::filesystem::path& base) {
  // Only the explicit integration fixture takes this path. Retain its new,
  // uniquely owned directory and files for disposal by that environment.
  const auto ticks=std::chrono::steady_clock::now().time_since_epoch().count();
  auto root=std::filesystem::canonical(base)/("flitzfs-volume-file-"+std::to_string(ticks));
  require(std::filesystem::create_directory(root),"could not exclusively create the file fixture directory");
  const auto path=root/"volume.flfs";
  const auto alias=root/"alias.flfs";
  constexpr StoreIoContract model{65536,true};
  constexpr PagedStoreLimits large{128ULL*1024*1024};
  const auto first=data(67539,181),second=data(first.size(),677);
  {
    auto session=NativeVolumeFile::create(path,model,id(61),id(62),large,raw);
    put(session,"payload",first);session.flush();
    rejects([&]{(void)NativeVolumeFile::resume(path,model);},"second Windows write owner acquired the file");
  }
  const auto size=std::filesystem::file_size(path);
  require(size>kNativeVolumeFileImageOffset && size<2*1024*1024,"file creation preallocated its declared capacity");
  rejects([&]{(void)NativeVolumeFile::create(path,model,id(64),id(65),large,raw);},
      "CREATE_NEW modified an existing file");
  {
    const auto cpu=NativeVolumeFile::inspect(path);
    require(cpu.info().selection.volume_identity==id(61) &&
        cpu.info().selection.storage.maximum_physical_bytes==large.maximum_physical_bytes &&
        cpu.filesystem().read("payload",0,100000)==first,"read-only Windows reopen lost acknowledged data");
    rejects([&]{(void)NativeVolumeFile::resume(path,model);},"pinned CPU reader allowed a Windows writer");
  }
  {
    auto session=NativeVolumeFile::resume(path,model,id(61),raw);
    update(session,second);session.flush();
  }
  rejects([&]{(void)NativeVolumeFile::resume(path,model,id(99));},"foreign volume identity accepted on Windows");
  std::filesystem::create_hard_link(path,alias);
  rejects([&]{(void)NativeVolumeFile::resume(alias,model);},"hard-linked backing admitted a Windows writer");
  const auto after=NativeVolumeFile::inspect(path);
  require(after.filesystem().read("payload",0,100000)==second,"Windows reopen altered the durable update");
  std::cout<<"windows_volume_file bytes_before_update="<<size<<" bytes_after_update="<<std::filesystem::file_size(path)<<'\n';
}

void disposable_offline_namespace_file(const std::filesystem::path& base) {
  // The caller supplies a trusted, newly owned ordinary local test parent.
  // Leave our exclusively created child and sole backing for its verified retirement.
  require(base.is_absolute() && base==base.lexically_normal(),"ordinary offline namespace fixture path");
  const auto attrs=GetFileAttributesW(base.c_str());
  require(attrs!=INVALID_FILE_ATTRIBUTES && (attrs&FILE_ATTRIBUTE_DIRECTORY) &&
      !(attrs&FILE_ATTRIBUTE_REPARSE_POINT) && std::filesystem::is_empty(base),
      "empty ordinary offline namespace fixture directory");
  const auto root=base/("flitzfs-offline-namespace-"+std::to_string(GetCurrentProcessId()));
  require(std::filesystem::create_directory(root),"exclusive offline namespace fixture directory");
  const auto path=root/"volume.flfs";
  constexpr StoreIoContract contract{65536,true};
  constexpr std::size_t offset=kNativeExtentBytes-4, size=kNativeExtentBytes+19;
  const auto volume=id(151),image=id(152);
  const Bytes replacement{std::byte{0xb1},std::byte{0xb2},std::byte{0xb3},std::byte{0xb4},
      std::byte{0xb5},std::byte{0xb6},std::byte{0xb7},std::byte{0xb8},std::byte{0xb9}};
  const Bytes witness{std::byte{0x19},std::byte{0x37},std::byte{0x51}};
  Bytes before(size);
  for(std::size_t i=0;i<before.size();++i)before[i]=static_cast<std::byte>(0x20+i%95);
  auto after=before;
  std::copy(replacement.begin(),replacement.end(),after.begin()+offset);
  std::uint64_t before_sequence=0,after_sequence=0,inode=0,witness_inode=0;
  {
    auto writer=NativeVolumeFile::create(path,contract,volume,image,limits,raw);
    writer.create_entry("Left",true);
    writer.create_entry("Right",true);
    put(writer,"Left/payload",before);
    put(writer,"Right/witness",witness);
    require(!writer.stats().contexts,"first offline writer retained open contexts");
    before_sequence=writer.flush().sequence;
  }
  {
    const auto readback=NativeVolumeFile::inspect(path,volume);
    const auto& snapshot=readback.filesystem();
    snapshot.verify_all();
    require(!readback.info().degraded && snapshot.identity()==image &&
        snapshot.sequence()==before_sequence && !snapshot.needs_session_recovery(),
        "first offline checkpoint did not reopen settled");
    inode=snapshot.stat("Left/payload").inode;
    witness_inode=snapshot.stat("Right/witness").inode;
    require(inode && witness_inode && inode!=witness_inode &&
        snapshot.list("Left").size()==1 && snapshot.list("Right").size()==1 &&
        snapshot.read("Left/payload",0,static_cast<std::uint32_t>(size+7))==before &&
        snapshot.read("Right/witness",0,16)==witness,"first offline namespace or data differs");
  }
  {
    auto writer=NativeVolumeFile::resume(path,contract,volume,raw);
    const auto handle=writer.open("Left/payload",{true,true,true},NativeOpenKind::file);
    require(writer.read(handle,0,static_cast<std::uint32_t>(size))==before,"resumed writer selected wrong file");
    const auto write=writer.write(handle,offset,replacement);
    require(write.inode==inode && write.offset==offset && write.bytes==replacement.size(),
        "resumed writer did not acknowledge the bounded update");
    const auto move=writer.rename(handle,"Right/payload",false);
    require(move.sequence>write.transaction.sequence &&
        writer.read(handle,0,static_cast<std::uint32_t>(size))==after,"image rename did not retain the owned inode");
    writer.cleanup(handle,false);
    writer.close(handle);
    require(!writer.stats().contexts,"second offline writer retained open contexts");
    after_sequence=writer.flush().sequence;
  }
  {
    const auto readback=NativeVolumeFile::inspect(path,volume);
    const auto& snapshot=readback.filesystem();
    snapshot.verify_all();
    require(!readback.info().degraded && snapshot.identity()==image && after_sequence>before_sequence &&
        snapshot.sequence()==after_sequence && !snapshot.needs_session_recovery(),
        "updated offline checkpoint did not reopen settled");
    const auto moved=snapshot.stat("Right/payload");
    require(snapshot.list("Left").empty() && snapshot.list("Right").size()==2 &&
        moved.inode==inode && moved.parent==snapshot.stat("Right").inode && moved.logical_bytes==size &&
        snapshot.stat("Right/witness").inode==witness_inode,"cold reopen lost cross-directory name or identity");
    require(snapshot.read("Right/payload",0,static_cast<std::uint32_t>(size+7))==after &&
        snapshot.read("Right/witness",0,16)==witness,"cold reopen lost edited or untouched bytes");
  }
  require(std::filesystem::file_size(path)<=kNativeVolumeFileImageOffset+limits.maximum_physical_bytes,
      "offline namespace fixture exceeded its admitted backing extent");
}

constexpr std::uint64_t offline_reservation_initial=kNativeExtentBytes+19;
constexpr std::uint64_t offline_reservation_grown=2*kNativeExtentBytes;
constexpr auto offline_reservation_volume_id=181U;
constexpr auto offline_reservation_image_id=182U;
constexpr NativeBasicMetadata offline_reservation_basic{101,202,303,0,0x20};
static_assert(kNativeExtentBytes==65536 && kNativeAllocationUnit==4096);

void require_offline_reservation_parent(const std::filesystem::path& base) {
  require(base.is_absolute() && base==base.lexically_normal(),
      "ordinary offline reservation fixture path");
  const auto attrs=GetFileAttributesW(base.c_str());
  require(attrs!=INVALID_FILE_ATTRIBUTES && (attrs&FILE_ATTRIBUTE_DIRECTORY) &&
      !(attrs&FILE_ATTRIBUTE_REPARSE_POINT),"ordinary offline reservation fixture directory");
}

Bytes offline_reservation_bytes() {
  Bytes bytes(offline_reservation_initial);
  for(std::size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<std::byte>(1+i%95);
  return bytes;
}

bool offline_reservation_state(const NativeInodeAllocationInfo& state,std::uint64_t inode,
    std::uint64_t eof,std::optional<std::uint64_t> reserved) {
  return state.info.inode==inode && state.info.logical_bytes==eof &&
      state.info.basic==offline_reservation_basic && !state.info.directory &&
      !state.info.delete_pending && !state.info.unlinked && state.reserved_bytes==reserved;
}

std::pair<std::uint64_t,std::uint64_t> disposable_offline_reservation_write(
    const std::filesystem::path& base) {
  // Trusted caller supplies one fresh owned ordinary local test parent.
  require_offline_reservation_parent(base);
  require(std::filesystem::is_empty(base),"empty offline reservation fixture directory");
  const auto path=base/"volume.flfs";
  const auto original=offline_reservation_bytes();
  constexpr auto read_count=static_cast<std::uint32_t>(offline_reservation_initial);
  std::uint64_t sequence=0,inode=0;
  {
    auto writer=NativeVolumeFile::create(path,{65536,true},id(offline_reservation_volume_id),
        id(offline_reservation_image_id),limits,raw);
    const auto created=writer.create_entry("payload",false,offline_reservation_basic);
    require(created.created_inodes.size()==1 && created.created_inodes.front()!=0,
        "offline reservation failed to create one owned inode");
    inode=created.created_inodes.front();
    const auto handle=writer.open("payload",{true,true,false},NativeOpenKind::file);
    const auto seed=writer.write_storage_result(handle,0,original);
    require(seed.offset==0 && seed.bytes==read_count && seed.transaction.sequence>created.sequence &&
        offline_reservation_state(seed.state,inode,offline_reservation_initial,std::nullopt),
        "offline reservation seed must remain untracked with exact tuple");
    const auto growth=writer.reserve_result(handle,offline_reservation_grown);
    require(growth.transaction.sequence>seed.transaction.sequence &&
        offline_reservation_state(growth.state,inode,offline_reservation_initial,offline_reservation_grown) &&
        writer.read(handle,0,read_count)==original,"reservation growth changed EOF, data or tuple");
    const auto unchanged=writer.reserve_result(handle,offline_reservation_grown);
    require(unchanged.transaction.sequence==growth.transaction.sequence &&
        offline_reservation_state(unchanged.state,inode,offline_reservation_initial,offline_reservation_grown),
        "identical reservation fabricated a namespace commit");
    bool invalid=false;
    try{(void)writer.reserve_result(handle,offline_reservation_grown+1);}
    catch(const NativeFsError& error){invalid=error.code()==NativeFsErrorCode::invalid_operation;}
    require(invalid && writer.snapshot().sequence()==growth.transaction.sequence &&
        offline_reservation_state(writer.allocation_info(handle),inode,offline_reservation_initial,
            offline_reservation_grown),"unaligned reservation did not refuse without commit");
    const auto shrink=writer.reserve_result(handle,kNativeExtentBytes);
    auto expected=original;
    expected.resize(kNativeExtentBytes);
    require(shrink.transaction.sequence>growth.transaction.sequence &&
        offline_reservation_state(shrink.state,inode,kNativeExtentBytes,kNativeExtentBytes) &&
        writer.read(handle,0,read_count)==expected,"allocation shrink left the old tail visible");
    const auto extend=writer.truncate_storage_result(handle,offline_reservation_initial);
    expected.resize(offline_reservation_initial,std::byte{0});
    require(extend.transaction.sequence>shrink.transaction.sequence && extend.bytes==0 &&
        offline_reservation_state(extend.state,inode,offline_reservation_initial,
            kNativeExtentBytes+kNativeAllocationUnit) && writer.read(handle,0,read_count)==expected,
        "EOF re-extend lost reservation/tuple or disclosed the discarded tail");
    writer.cleanup(handle,false);
    writer.close(handle);
    require(writer.stats().contexts==0,"offline reservation owner retained a live context");
    sequence=writer.flush().sequence;
    require(sequence==extend.transaction.sequence,"verified offline flush changed the acknowledged sequence");
  }
  require(std::filesystem::file_size(path)<=kNativeVolumeFileImageOffset+limits.maximum_physical_bytes,
      "offline reservation writer exceeded its backed image extent");
  return {sequence,inode};
}

std::uint64_t offline_reservation_decimal(std::string_view input) {
  std::uint64_t value=0;
  require(!input.empty() && input.front()>='1' && input.front()<='9',"positive offline reservation receipt value");
  const auto parsed=std::from_chars(input.data(),input.data()+input.size(),value);
  require(parsed.ec==std::errc{} && parsed.ptr==input.data()+input.size(),
      "exact offline reservation receipt number");
  return value;
}

void disposable_offline_reservation_read(const std::filesystem::path& base,
    std::uint64_t expected_sequence,std::uint64_t expected_inode) {
  require_offline_reservation_parent(base);
  const auto path=base/"volume.flfs";
  const auto attrs=GetFileAttributesW(path.c_str());
  require(attrs!=INVALID_FILE_ATTRIBUTES && !(attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
      std::filesystem::file_size(path)<=kNativeVolumeFileImageOffset+limits.maximum_physical_bytes,
      "ordinary bounded offline reservation backing");
  const auto view=NativeVolumeFile::inspect(path,id(offline_reservation_volume_id));
  const auto& snapshot=view.filesystem();
  snapshot.verify_all();
  require(!view.info().degraded && !snapshot.needs_session_recovery() &&
      snapshot.identity()==id(offline_reservation_image_id) && snapshot.sequence()==expected_sequence,
      "cold offline reservation open did not match the settled writer flush sequence");
  const auto listing=snapshot.list("");
  const auto entry=snapshot.stat("payload");
  const auto allocation=snapshot.allocation_info(entry.inode);
  require(listing.size()==1 && listing.front().inode==expected_inode && entry.inode==expected_inode &&
      entry.modified_sequence==expected_sequence && offline_reservation_state(allocation,expected_inode,
          offline_reservation_initial,kNativeExtentBytes+kNativeAllocationUnit),
      "cold offline reservation state did not match the complete committed tuple");
  auto expected=offline_reservation_bytes();
  std::fill(expected.begin()+kNativeExtentBytes,expected.end(),std::byte{0});
  require(snapshot.read("payload",0,static_cast<std::uint32_t>(expected.size()+1))==expected,
      "cold offline reservation bytes differ or discarded tail reappeared");
}

void disposable_creation_preflight(const std::filesystem::path& base) {
  require(base.is_absolute() && base==base.lexically_normal(),"ordinary volume preflight fixture path");
  const auto attrs=GetFileAttributesW(base.c_str());
  require(attrs!=INVALID_FILE_ATTRIBUTES && (attrs&FILE_ATTRIBUTE_DIRECTORY) &&
      !(attrs&FILE_ATTRIBUTE_REPARSE_POINT) && std::filesystem::is_empty(base),
      "empty ordinary volume preflight fixture directory");
  const auto root=base/("flitzfs-creation-preflight-"+std::to_string(GetCurrentProcessId()));
  require(std::filesystem::create_directory(root),"exclusive volume preflight fixture directory");
  constexpr StoreIoContract contract{65536,true};
  constexpr auto physical_limit=limits.maximum_physical_bytes;
  const auto volume=id(171),image=id(172);
  const Bytes expected{std::byte{0x2a},std::byte{0x73},std::byte{0x41}};
  for(const bool dense:{false,true}) {
    const auto path=root/(dense?"dense.flfs":"regular.flfs");
    const auto make=[&](StoreIdentity proposed,StoreCompressionOptions compression,
        std::optional<NativeVolumeRootMetadata> metadata,
        NativeDenseAdvicePolicy advice=NativeDenseAdvicePolicy::eager) {
      if(dense)return NativeVolumeFile::create_dense(path,contract,physical_limit,volume,proposed,limits,
          compression,NativeDispositionPolicy::aggregate,metadata,advice);
      return NativeVolumeFile::create(path,contract,volume,proposed,limits,
          compression,NativeDispositionPolicy::aggregate,metadata);
    };
    const auto refuse_options=[&](auto&& create) {
      try{(void)create();}
      catch(const NativeSessionError& error) {
        require(error.code()==NativeSessionErrorCode::invalid_options,"named volume option status changed");
        require(!std::filesystem::exists(path),"invalid named volume request created a file");
        return;
      }
      throw std::runtime_error("invalid named volume request unexpectedly succeeded");
    };
    refuse_options([&]{return make(volume,raw,{});});
    refuse_options([&]{return make(image,raw,NativeVolumeRootMetadata{});});
    if(dense)refuse_options([&]{return make(image,raw,{},static_cast<NativeDenseAdvicePolicy>(-1));});
    auto compression=raw;compression.zstd_level=0;
    bool refused_codec=false;
    try{(void)make(image,compression,{});}
    catch(const std::runtime_error& error) {
      require(std::string_view(error.what())=="FlitzFS store codec: invalid policy or required bounded Zstandard unavailable",
          "named volume codec status changed");
      refused_codec=true;
    }
    require(refused_codec && !std::filesystem::exists(path),"invalid codec created a backing file");

    // The identical ordinary pathname remains available for a legitimate new owner.
    {
      auto session=make(image,raw,{});
      put(session,"witness",expected);
      session.flush();
    }
    const auto readback=NativeVolumeFile::inspect(path,volume);
    const auto& snapshot=readback.filesystem();
    snapshot.verify_all();
    require(!readback.info().degraded && snapshot.identity()==image &&
        snapshot.read("witness",0,16)==expected,"valid same-name create lost its selected image or bytes");
  }
}

void disposable_dense_file(const std::filesystem::path& base) {
  const auto ticks=std::chrono::steady_clock::now().time_since_epoch().count();
  const auto root=std::filesystem::canonical(base)/("flitzfs-dense-file-"+std::to_string(ticks));
  require(std::filesystem::create_directory(root),"could not exclusively create the dense fixture directory");
  const auto path=root/"volume.flfs";
  constexpr StoreIoContract model{4096,true};
  constexpr auto physical_limit=limits.maximum_physical_bytes;
  Bytes expected;
  {
    auto session=NativeVolumeFile::create_dense(path,model,physical_limit,id(61),id(62),limits,raw);
    expected=establish_history(session);
    require(stage_compaction(session)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published,"Windows dense rotation did not publish");
    release_inactive(session);
  }
  const auto high_water=std::filesystem::file_size(path);
  const auto attributes=GetFileAttributesW(path.c_str());
  require(attributes!=INVALID_FILE_ATTRIBUTES && !(attributes&FILE_ATTRIBUTE_SPARSE_FILE) &&
      high_water<physical_limit,"Windows dense file reserved the sparse image gap");
  rejects([&]{(void)NativeVolumeFile::create_dense(path,model,physical_limit,id(64),id(65),limits,raw);},
      "Windows dense creation modified an existing file");
  {
    auto session=NativeVolumeFile::resume(path,model,id(61),raw);
    for(unsigned i=0;i<12 && !session.persistent_reclamation_pending();++i) {
      expected=data(12289,798+i);
      update(session,expected);
    }
    require(stage_compaction(session,94)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published,"Windows dense second rotation did not publish");
    release_inactive(session);
  }
  const auto after=std::filesystem::file_size(path);
  const auto cpu=NativeVolumeFile::inspect(path,id(61));
  cpu.filesystem().verify_all();
  require(cpu.info().selection.epoch==3 && cpu.filesystem().read("payload",0,50000)==expected &&
      cpu.filesystem().read("witness",0,1000)==witness_bytes && after<=high_water+kStoreCommitUnit,
      "Windows dense restart lost bytes or extended beyond reclaimed capacity");
  std::cout<<"windows_dense_file first_rotation_bytes="<<high_water<<" second_rotation_bytes="<<after
      <<" independent_cpu_readback=1 sparse_attribute=0\n";
}

void disposable_dense_tail_file(const std::filesystem::path& base) {
  const auto ticks=std::chrono::steady_clock::now().time_since_epoch().count();
  const auto root=std::filesystem::canonical(base)/("flitzfs-dense-tail-"+std::to_string(ticks));
  require(std::filesystem::create_directory(root),"could not exclusively create the dense tail fixture directory");
  const auto path=root/"volume.flfs";
  constexpr StoreIoContract model{4096,true,false,true};
  Bytes expected;
  NativeDenseFileSpace before,after;
  unsigned steps=0;
  {
    auto session=NativeVolumeFile::create_dense(path,model,limits.maximum_physical_bytes,id(61),id(62),limits,raw);
    expected=establish_history(session);
    {
      auto captured=session.snapshot();
      require(stage_compaction(session)==Reclaim::ready &&
          session.advance_persistent_reclamation({})==Reclaim::published,"dense tail fixture could not rotate its image");
      require(session.advance_persistent_reclamation({},true)==Reclaim::pinned &&
          captured.read("payload",0,50000)==expected,"dense file released a pinned prior image");
    }
    release_inactive(session);
    before=session.dense_file_space().value();
    require(before.allocated_file_bytes && before.interior_reusable_bytes && !before.retired_tail_bytes,
        "dense tail fixture has no interior holes or qualified allocation");
    const auto capture=session.snapshot();
    require(session.persistent_reclamation_pending(true),"ordinary volume did not schedule physical retirement");
    while(session.persistent_reclamation_pending(true)) {
      require(++steps<32 && session.advance_persistent_reclamation({},true)==Reclaim::retiring,
          "dense physical retirement did not complete in admitted steps");
      require(capture.read("payload",0,50000)==expected && capture.read("witness",0,1000)==witness_bytes,
          "held selected snapshot changed while moving physical units");
    }
    after=session.dense_file_space().value();
    std::cout<<"windows_dense_tail_observed eof_before="<<before.file_end<<" eof_after="<<after.file_end
        <<" allocated_before="<<before.allocated_file_bytes.value_or(0)
        <<" allocated_after="<<after.allocated_file_bytes.value_or(0)
        <<" owned_before="<<before.owned_payload_bytes<<" owned_after="<<after.owned_payload_bytes
        <<" selected_epoch="<<session.volume_info().selection.epoch<<" steps="<<steps<<'\n';
    require(after.file_end<before.file_end && after.allocated_file_bytes &&
        *after.allocated_file_bytes<*before.allocated_file_bytes &&
        after.owned_payload_bytes==before.owned_payload_bytes && session.volume_info().selection.epoch==2,
        "dense retirement failed to release host allocation or changed selected data");
  }
  const auto cpu=NativeVolumeFile::inspect(path,id(61));
  cpu.filesystem().verify_all();
  require(std::filesystem::file_size(path)==after.file_end &&
      cpu.filesystem().read("payload",0,50000)==expected &&
      cpu.filesystem().read("witness",0,1000)==witness_bytes,"ordinary file lost acknowledged content after EOF release");
  std::cout<<"windows_dense_tail eof_before="<<before.file_end<<" eof_after="<<after.file_end
      <<" allocated_before="<<*before.allocated_file_bytes<<" allocated_after="<<*after.allocated_file_bytes
      <<" steps="<<steps<<" held_readers_verified=1 independent_cpu_reopen=1\n";
}

void disposable_dense_cross_file(const std::filesystem::path& base) {
  const auto ticks=std::chrono::steady_clock::now().time_since_epoch().count();
  const auto root=std::filesystem::canonical(base)/("flitzfs-dense-cross-"+std::to_string(ticks));
  require(std::filesystem::create_directory(root),"could not exclusively create the cross-group fixture directory");
  const auto path=root/"volume.flfs";
  constexpr StoreIoContract model{4096,true,false,true};
  NativeCrossFixture result;
  {
    auto session=NativeVolumeFile::create_dense(path,model,cross_fixture_limits.maximum_physical_bytes,
        id(61),id(62),cross_fixture_limits,raw);
    result=advance_native_cross_group(session);
  }
  {
    const auto header=ReadOnlyFile::open(path);
    std::byte a{},b{};
    header.read_exact_at(8,&a,1);
    header.read_exact_at(kStoreCommitUnit+8,&b,1);
    require(a==std::byte{2} && b==a,"ordinary backing did not settle both upgraded anchors");
  }
  verify_cross_fixture(NativeVolumeFile::inspect(path,id(61)),result.expected);
  {
    auto writer=NativeVolumeFile::resume(path,model,id(61),raw);
    append_cross_fixture_edit(writer,result.expected);
  }
  verify_cross_fixture(NativeVolumeFile::inspect(path,id(61)),result.expected);
  report_cross_fixture("windows_dense_cross",result);
}

std::uint64_t allocated_bytes(const std::filesystem::path& file) {
  DWORD high=0;
  SetLastError(ERROR_SUCCESS);
  const auto low=GetCompressedFileSizeW(file.c_str(),&high);
  require(low!=INVALID_FILE_SIZE || GetLastError()==ERROR_SUCCESS,"Cannot query Windows allocated bytes");
  return (static_cast<std::uint64_t>(high)<<32)|low;
}
std::wstring fixture_environment(const wchar_t* name) {
  const auto required=GetEnvironmentVariableW(name,nullptr,0);
  if(!required)return {};
  std::wstring value(required,L'\0');
  const auto copied=GetEnvironmentVariableW(name,value.data(),required);
  if(!copied || copied>=required)return {};
  value.resize(copied);
  return value;
}
std::filesystem::path create_sparse_fixture_directory(const std::filesystem::path& base,
    std::string_view prefix) {
  const auto ticks=std::chrono::steady_clock::now().time_since_epoch().count();
  const auto name=std::string(prefix)+std::to_string(ticks);
  const auto create=[&](const std::filesystem::path& parent) {
    const auto root=parent/name;
    require(std::filesystem::create_directory(root),"could not exclusively create the sparse fixture directory");
    return root;
  };
  if(fixture_environment(L"GITHUB_ACTIONS")!=L"true" || fixture_environment(L"RUNNER_ENVIRONMENT")!=L"github-hosted")
    return create(std::filesystem::canonical(base));

  using Candidate=std::pair<const char*,std::filesystem::path>;
  const std::array locations{Candidate{"build",base},
      Candidate{"runner-temp",fixture_environment(L"RUNNER_TEMP")},
      Candidate{"local-app-data",fixture_environment(L"LOCALAPPDATA")}};
  for(const auto& [source,path]:locations) {
    if(path.empty())continue;
    try {
      const auto parent=std::filesystem::canonical(path);
      const auto destination=detail::volume_file_destination(parent/name);
      if(const auto refusal=destination.geometry.sparse_range_refusal) {
        std::cout<<"windows_sparse_fixture_parent source="<<source<<" refused="<<refusal<<'\n';
        continue;
      }
      auto root=create(parent);
      std::cout<<"windows_sparse_fixture_parent source="<<source<<" selected=1 allocation_unit_bytes="
          <<destination.geometry.allocation_unit_bytes<<'\n';
      return root;
    }catch(const std::bad_alloc&){throw;}
    catch(const std::exception&){
      std::cout<<"windows_sparse_fixture_parent source="<<source<<" unavailable=1\n";
    }
  }
  throw std::runtime_error("no qualified NTFS directory for the hosted sparse fixture");
}
void disposable_sparse_file(const std::filesystem::path& base) {
  const auto root=create_sparse_fixture_directory(base,"flitzfs-sparse-volume-");
  const auto path=root/"reclaimable.flfs";
  constexpr StoreIoContract isolated{65536,true,true};
  Bytes expected;
  {
    auto session=NativeVolumeFile::create(path,isolated,id(90),id(91),limits,raw);
    expected=data(12289,81);
    put(session,"payload",expected);put(session,"witness",witness_bytes);
    for(unsigned i=0;i<8;++i) {
      expected=data(12289,100+i);update(session,expected);
    }
  }
  auto previous=allocated_bytes(path);
  rejects([&]{(void)NativeVolumeFile::resume(path,{65536,true});},"Sparse file accepted an unqualified overwrite path");
  for(unsigned epoch=2;epoch<=3;++epoch) {
    {
      auto session=NativeVolumeFile::resume(path,isolated,id(90),raw);
      for(unsigned i=0;i<32 && !session.persistent_reclamation_pending();++i) {
        expected=data(12289,epoch*200+i);update(session,expected);
      }
      require(session.persistent_reclamation_pending(),"Windows sparse history did not admit a rewrite");
      require(stage_compaction(session,91+epoch)==Reclaim::ready,"Windows sparse replacement did not stage");
      require(session.advance_persistent_reclamation({})==Reclaim::published,
          "Windows sparse replacement did not publish");
      release_inactive(session);
      require(session.volume_info().selection.epoch==epoch,"Unexpected selected sparse file generation");
    }
    const auto selected=NativeVolumeFile::inspect(path,id(90));
    require(selected.info().selection.epoch==epoch && selected.filesystem().read("payload",0,50000)==expected &&
        selected.filesystem().read("witness",0,1000)==witness_bytes,"Windows sparse CPU reopen lost acknowledged bytes");
    const auto current=allocated_bytes(path);
    if(epoch==2)require(current<previous,"Old image retirement did not release Windows disk allocation");
    else require(current<=previous,"Recycled range retained superseded Windows allocations");
    previous=current;
    std::cout<<"windows_sparse_epoch verified="<<epoch<<" retired_previous=1\n";
  }
  std::cout<<"windows_sparse_reclamation both_slots_reused=1 independent_cpu_reopen=1 allocation_released=1\n";
}

void disposable_positioned_file(const std::filesystem::path& base) {
  require(store_lz4_available(),"positioned file qualification needs the CPU LZ4 codec");
  const auto root=create_sparse_fixture_directory(base,"flitzfs-positioned-volume-");
  const auto path=root/"positioned.flfs";
  constexpr StoreIoContract isolated{65536,true,true};
  constexpr StoreCompressionOptions fast{StoreCompressionMode::fast,1,false};
  constexpr auto extent=kNativeExtentBytes;
  constexpr auto frame_bytes=extent+detail::kIndexedExtentHeaderBytes;
  auto old=native_lz4_fixture::source();
  const auto tail=native_lz4_fixture::source();
  old.insert(old.end(),tail.begin(),tail.end()-37);
  auto latest=old;
  latest.front()^=std::byte{7};
  using Frames=std::vector<detail::NativeLz4CapturedFrame>;
  const auto verify=[&](const Frames& frames) {
    require(frames.size()==2,"positioned capture did not collect both checked extents");
    detail::StoreCodecDecoder decoder;
    std::size_t matched=0;
    for(const auto& frame:frames) {
      const auto record=decoder.decode(detail::kStoreLz4,frame.encoded(),frame.key().decoded_bytes);
      const auto count=(std::min)(std::size_t(extent),old.size()-matched);
      require(record.size()==detail::kIndexedExtentHeaderBytes+count &&
          std::equal(record.begin()+detail::kIndexedExtentHeaderBytes,record.end(),old.begin()+matched),
          "pinned capture returned a different committed extent");
      matched+=count;
    }
    require(matched==old.size(),"positioned capture did not cover the file");
  };
  {
    auto session=NativeVolumeFile::create(path,isolated,id(90),id(91),limits,fast);
    put(session,"payload",old);
    for(unsigned revision=0;revision<12;++revision) {
      old[1]=static_cast<std::byte>(revision);
      update(session,old);
    }
    latest[1]=old[1];
    const auto file=session.open("payload",{true,true,false});
    const auto bytes=static_cast<std::uint32_t>(old.size());
    auto lease=session.lease_native_lz4_capture(file,0,frame_bytes);
    require(bool(lease),"positioned file could not pin its checked namespace");

    Frames frames;
    std::promise<void> entered,release;
    auto entered_future=entered.get_future();
    auto release_future=release.get_future();
    std::jthread worker([&] {
      unsigned observations=0;
      frames=lease->capture_range(bytes,4*frame_bytes,[&] {
        if(++observations!=2)return false;
        entered.set_value();
        return release_future.wait_for(std::chrono::seconds(5))!=std::future_status::ready;
      });
    });
    require(entered_future.wait_for(std::chrono::seconds(5))==std::future_status::ready,
        "positioned capture did not reach its first request");
    require(session.read(file,0,bytes)==old,"foreground read lost the original bytes during capture");
    (void)session.write(file,0,latest);
    require(session.read(file,0,bytes)==latest,"foreground write was not visible during capture");
    release.set_value();
    worker.join();
    verify(frames);
    session.cleanup(file,false);
    session.close(file);

    require(stage_compaction(session,92)==Reclaim::ready &&
        session.advance_persistent_reclamation({})==Reclaim::published,"positioned volume did not publish its replacement");
    require(session.advance_persistent_reclamation({})==Reclaim::pinned,"lease did not protect the inactive file range");
    std::shared_ptr<detail::PagedReadMetadata> retained_metadata;
    verify(lease->capture_range(bytes,4*frame_bytes,{},&retained_metadata));
    require(bool(retained_metadata),"captured file did not retain checked query metadata");
    lease.reset();
    require(session.advance_persistent_reclamation({})==Reclaim::retiring,
        "checked metadata improperly owned the retired backing");
    release_inactive(session);
  }
  const auto view=NativeVolumeFile::inspect(path,id(90));
  view.filesystem().verify_all();
  require(view.info().selection.epoch==2 &&
      view.filesystem().read("payload",0,static_cast<std::uint32_t>(latest.size()))==latest,
      "independent reopen lost the foreground update after positioned capture");
  std::cout<<"windows_positioned_volume foreground_exact_while_capture_held=1 retained_extent_frames=2"
      <<" inactive_range_pinned=1 retired_after_release=1 independent_cpu_reopen=1 metadata_did_not_pin=1\n";
}
#endif
}
int main(int argc,char** argv){
  try {
    if(argc==2 && std::string_view(argv[1])=="--emit-cpu-recovery-fixtures") {
      emit_cpu_recovery_fixtures();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--healthy-recovery-reader-move") {
      selected_file_recovery(true);
      std::cout<<"PASS: "<<checks<<" healthy native recovery reader ownership checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--selected-file-recovery") {
      selected_file_recovery();
      shared_base_file_recovery();
      std::cout<<"PASS: "<<checks<<" selected native recovery checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--packed-range-reclaim") {
      packed_range_reclamation();
      shared_base_reclamation();
      std::cout<<"PASS: "<<checks<<" packed owned-range checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dense-allocation") {
      dense_placement_arithmetic();
      dense_allocation();
      dense_divergent_directory_peers();
      dense_mapped_range_accounting();
      dense_replacement_admission();
      dense_group_boundary();
      dense_directory_cuts();
      dense_anchor_creation_fences();
      dense_new_allocation_fences();
      dense_claim_after_retirement_fence();
      std::cout<<"PASS: "<<checks<<" dense ownership checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--profile-dense-allocator-reopen") {
      profile_dense_allocator_reopen();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--profile-dense-reclaim-estimate") {
      profile_dense_reclaim_estimate();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--profile-dense-reclaim-estimate-bounded") {
      profile_dense_reclaim_estimate(64);
      return 0;
    }
    if(argc==2 && (std::string_view(argv[1])=="--profile-dense-retirement-churn" ||
        std::string_view(argv[1])=="--profile-dense-retirement-cadence")) {
      const bool compare_cadence=std::string_view(argv[1])=="--profile-dense-retirement-cadence";
      for(const auto unit:{4096U,65536U})profile_dense_retirement_churn(unit,compare_cadence);
      return 0;
    }
    if(argc==2 && (std::string_view(argv[1])=="--profile-dense-retirement-pressure" ||
        std::string_view(argv[1])=="--profile-dense-retirement-pressure-retry")) {
      // Use the two smallest distinct file extents from the unbounded cadence replay for each geometry.
      const bool retry_pressure=std::string_view(argv[1])=="--profile-dense-retirement-pressure-retry";
      for(const auto ceiling:{1179648ULL,1245184ULL})profile_dense_retirement_churn(4096,true,ceiling,retry_pressure);
      for(const auto ceiling:{2883584ULL,3014656ULL})profile_dense_retirement_churn(65536,true,ceiling,retry_pressure);
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dense-reaper-backlog") {
      const auto legacy=NativeFilesystemWriter::initialize(ObjectStoreWriter::create(
          std::make_shared<Ram>(),id(80),raw));
      require(!legacy.snapshot().retirement_backlog(1),"legacy snapshot reported indexed retirement");
      for(const auto unit:{4096U,65536U})for(const auto large_first:{false,true})for(const auto interleaved:{false,true})
        dense_reaper_multi_inode_reserve(unit,large_first,interleaved);
      std::cout<<"PASS: "<<checks<<" dense multiple-inode reaper reserve checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dense-reaper-reserve") {
      for(const auto unit:{4096U,65536U})for(const auto batches:{2U,3U,4U})dense_reaper_reserve(unit,batches);
      std::cout<<"PASS: "<<checks<<" dense reaper reserve checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dense-session") {
      for(const auto unit:{4096U,65536U})dense_reopen_allocation_fences(unit);
      inspect_packed_allocation_health();
      paired_retirement_requires_both_selectors();
      dense_retirement_fences();
      dense_session_reuse();
      dense_compaction_admits_exact_target();
      dense_mixed_reuse();
      dense_reclaim_timing();
      dense_reclaim_capacity();
      dense_live_interior_reclaim();
      dense_untracked_reader_ownership();
      dense_live_interior_retirement_batches();
      dense_fragmented_reclaim();
      dense_reclaim_growth_history();
      dense_automatic_refusal_estimate();
      dense_cleanup_provider_capacity();
      dense_write_and_cleanup_capacity();
      dense_lifecycle_reserve();
      dense_reclaim_growth_forecast();
      dense_seal_workspace_alignment();
      std::cout<<"PASS: "<<checks<<" dense volume session checks\n";
      return 0;
    }
    if(argc==2 && (std::string_view(argv[1])=="--dense-selected-ownership" ||
        std::string_view(argv[1])=="--profile-dense-selected-ownership")) {
      const auto population=std::string_view(argv[1])=="--dense-selected-ownership"?48U:256U;
      for(const auto unit:{4096U,65536U})for(const bool packed:{false,true})dense_selected_ownership_shadow(unit,packed,population);
      std::cout<<"PASS: "<<checks<<" selected dense ownership checks\n";
      return 0;
    }
    if(argc==2 && (std::string_view(argv[1])=="--profile-dense-ownership-budget-training" ||
        std::string_view(argv[1])=="--profile-dense-ownership-budget-holdout")) {
      const auto holdout=std::string_view(argv[1])=="--profile-dense-ownership-budget-holdout";
      for(const auto population:{48U,256U,128U}) {
        if((population==128)!=holdout)continue;
        for(const auto unit:{4096U,65536U})for(const bool packed:{false,true})
          dense_selected_ownership_shadow(unit,packed,population,true,holdout);
      }
      std::cout<<"PASS: "<<checks<<" prospective ownership budget checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--verified-scrub-advice") {
      for(const auto unit:{4096U,65536U})verified_scrub_advice(unit);
      std::cout<<"PASS: "<<checks<<" verified scrub advice checks\n";return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--deferred-dense-advice") {
      for(const auto unit:{4096U,65536U}) {
        deferred_dense_advice_policy(unit);
        deferred_advice_cross_directory(unit);
      }
      std::cout<<"PASS: "<<checks<<" deferred dense advice checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dense-session-cuts") {
      dense_session_cuts();
      std::cout<<"PASS: "<<checks<<" dense publication recovery checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--inline-file") {
      inline_file_publication_cuts();
      std::cout<<"PASS: "<<checks<<" persistent inline file checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dense-tail") {
      dense_resumable_interior_reclaim();
      dense_tail_retirement();
      std::cout<<"PASS: "<<checks<<" dense tail checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dense-cross-group") {
      paired_image_admission();
      dense_cross_group_moves();
      std::cout<<"PASS: "<<checks<<" dense cross-group checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--dense-cross-native") {
      modeled_native_dense_cross_file();
      std::cout<<"PASS: "<<checks<<" modeled native cross-group checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--overwrite-rename-cuts") {
      overwrite_and_rename_publication_cuts();
      std::cout<<"PASS: "<<checks<<" overwrite and rename recovery checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--cold-relocation") {
      cold_relocation(cold_test_payload(),true);
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--cold-coverage") {
      durable_cold_coverage();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--screened-cold") {
      screened_cold_compaction();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--reopened-reclamation") {
      reclamation_after_reopen();
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--cold-corpus") {
      auto source=ReadOnlyFile::open(argv[2]);
      require(source.size()>0 && source.size()<=2*1024*1024,"public cold fixture byte budget");
      Bytes payload(static_cast<std::size_t>(source.size()));
      source.read_exact_at(0,payload.data(),payload.size());
      cold_relocation(payload,false);
      return 0;
    }
#ifdef _WIN32
    if(argc==2 && std::string_view(argv[1])=="--positioned-request") {
      volume_file_lifetime();
      positioned_request_retirement();
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-positioned-file") {
      disposable_positioned_file(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated Windows positioned volume checks\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-file") {
      disposable_file(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated Windows file-handle checks\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-offline-namespace-file") {
      disposable_offline_namespace_file(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated Windows offline namespace checks\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-offline-reservation-write") {
      const auto [sequence,inode]=disposable_offline_reservation_write(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated offline reservation writer checks sequence="<<sequence
          <<" inode="<<inode<<'\n';
      return 0;
    }
    if(argc==5 && std::string_view(argv[1])=="--disposable-offline-reservation-read") {
      const auto sequence=offline_reservation_decimal(argv[3]);
      const auto inode=offline_reservation_decimal(argv[4]);
      disposable_offline_reservation_read(std::filesystem::path(argv[2]),sequence,inode);
      std::cout<<"PASS: "<<checks<<" isolated cold offline reservation reader checks\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-creation-preflight") {
      disposable_creation_preflight(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated Windows volume creation preflight checks\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-dense-file") {
      disposable_dense_file(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated Windows dense backing checks\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-dense-tail-file") {
      disposable_dense_tail_file(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated Windows dense tail checks\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-dense-cross-file") {
      disposable_dense_cross_file(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated Windows cross-group checks\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--disposable-sparse-file") {
      disposable_sparse_file(std::filesystem::path(argv[2]));
      std::cout<<"PASS: "<<checks<<" isolated Windows sparse volume checks\n";
      return 0;
    }
#else
    (void)argv;
#endif
    if(argc==2 && std::string_view(argv[1])=="--catalog-ranges") {
      managed_catalog_ranges();
      std::cout<<"PASS: "<<checks<<" managed catalog range checks\n";
      return 0;
    }
    if(argc==2 && (std::string_view(argv[1])=="--near-full-seal" ||
        std::string_view(argv[1])=="--profile-near-full-seal")) {
      near_full_volatile_seal(std::string_view(argv[1])=="--near-full-seal");
      std::cout<<"PASS: "<<checks<<" near-full seal checks\n";
      return 0;
    }
    if(argc==2 && (std::string_view(argv[1])=="--private-seal-credit" ||
        std::string_view(argv[1])=="--profile-private-seal-credit")) {
      near_full_volatile_seal(std::string_view(argv[1])=="--private-seal-credit",true);
      if(std::string_view(argv[1])=="--private-seal-credit")funded_cold_seal();
      std::cout<<"PASS: "<<checks<<" private seal credit checks\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--sealed-ranges") {
      sealed_ranges(false);
      sealed_ranges(true);
      std::cout<<"PASS: "<<checks<<" paired sealed range checks\n";
      return 0;
    }
    const bool all=argc==1;
    const auto mode=argc==2?std::string_view(argv[1]):std::string_view{};
    const bool lifecycle=all || mode=="--lifecycle";
    const bool repair=all || mode=="--repair-recovery";
    const bool range_cuts=all || mode=="--range-publication-cuts";
    require(lifecycle || repair || range_cuts,"unexpected volume file fixture mode");
    if(lifecycle) {
      retired_and_reopened();
      geometry_and_advice();
      publication_cuts();
      inline_file_publication_cuts();
      reclaimed_ranges();
      reclamation_after_reopen();
    }
    if(repair) {
      capacity_repair_rotation();
      full_startup_repair_rotation();
    }
    if(range_cuts)range_publication_cuts();
    std::cout<<"PASS: "<<checks<<" memory-backed volume-file checks\n";
    return 0;
  }catch(const std::exception& error){std::cerr<<"after "<<checks<<" checks: "<<error.what()<<'\n';return 1;}
}
