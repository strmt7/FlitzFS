#include "flitzfs/native_session.hpp"
#include "native_fs_fixture.hpp"
#include "native_lz4_fixture.hpp"
#include "store_codec.hpp"
#include <functional>
#include <iostream>
#include <limits>
#include <new>
#include <string_view>

namespace {
using namespace flitzfs;
using namespace native_fixture;
unsigned checks=0;
void require(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
template<class F>void rejects(F&& action,const char* why) {
  ++checks;try{action();}catch(const std::exception&){return;}throw std::runtime_error(why);
}
template<class F>void rejects_fs(F&& action,NativeFsErrorCode code,const char* why) {
  ++checks;try{action();}catch(const NativeFsError& error){if(error.code()==code)return;throw;}
  throw std::runtime_error(why);
}
template<class F>void rejects_session(F&& action,NativeSessionErrorCode code,const char* why) {
  ++checks;try{action();}catch(const NativeSessionError& error){if(error.code()==code)return;throw;}
  throw std::runtime_error(why);
}
std::uint64_t get(const Bytes& bytes,std::size_t at,unsigned width=8) {
  std::uint64_t value=0;
  for(unsigned i=0;i<width;++i)value|=std::uint64_t(std::to_integer<unsigned char>(bytes.at(at+i)))<<(8*i);
  return value;
}
std::uint64_t record_offset(const Ram& ram,std::uint64_t id) {
  const auto root=get(ram.live,16)>get(ram.live,kStoreCommitUnit+16)?0U:kStoreCommitUnit;
  const auto manifest=get(ram.live,static_cast<std::size_t>(root+32));
  for(std::uint64_t i=0;i<get(ram.live,static_cast<std::size_t>(manifest+12),4);++i) {
    const auto at=static_cast<std::size_t>(manifest+64+64*i);
    if(get(ram.live,at)==id)return get(ram.live,at+16);
  }
  throw std::runtime_error("synthetic record missing");
}
bool same(const StoreCommitInfo& a,const StoreCommitInfo& b) {
  return a.generation==b.generation && a.physical_end==b.physical_end &&
      a.logical_bytes==b.logical_bytes && a.objects==b.objects &&
      a.degraded_root==b.degraded_root && a.stored_payload_bytes==b.stored_payload_bytes &&
      a.checkpoint_generation==b.checkpoint_generation &&
      a.replicated_checkpoint==b.replicated_checkpoint && a.degraded_checkpoint==b.degraded_checkpoint &&
      a.stored_lz4_candidates==b.stored_lz4_candidates &&
      a.stored_lz4_without_cpu_comparison==b.stored_lz4_without_cpu_comparison;
}
class Observed final:public StoreByteIo {
 public:
  std::shared_ptr<Ram> ram=std::make_shared<Ram>();
  mutable std::size_t reads=0,extents=0;
  std::size_t barriers=0,read_failure=(std::numeric_limits<std::size_t>::max)();
  std::size_t extent_failure=(std::numeric_limits<std::size_t>::max)();
  bool allocation_failure=false,after=false,post_allocation=false;
  std::function<void()> at_barrier,after_barrier;
  std::function<void(std::uint64_t,std::size_t,bool)> on_read;
  StoreIoContract contract() const noexcept override{return ram->contract();}
  std::uint64_t extent() const override {
    if(extents++==extent_failure)throw std::runtime_error("injected extent observation failure");
    return ram->extent();
  }
  void admit_write(std::uint64_t bytes) override{ram->admit_write(bytes);}
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
    if((after && post_allocation) || reads++==read_failure) {
      if(allocation_failure || post_allocation)throw std::bad_alloc();
      throw std::runtime_error("injected metadata observation failure");
    }
    ram->read_exact(at,out);
    if(on_read)on_read(at,out.size(),after);
  }
  void write_exact(std::uint64_t at,std::span<const std::byte> bytes) override{ram->write_exact(at,bytes);}
  void flush() override {
    ++barriers;if(at_barrier)at_barrier();
    ram->flush();after=true;
    if(after_barrier)after_barrier();
  }
  void observe() {
    reads=extents=barriers=0;after=false;
    read_failure=extent_failure=(std::numeric_limits<std::size_t>::max)();
    allocation_failure=post_allocation=false;at_barrier={};after_barrier={};on_read={};
  }
};
ObjectStoreWriter generic(std::shared_ptr<Observed> io,StoreCompressionMode mode,bool replicated) {
  auto writer=ObjectStoreWriter::create(io,identity(),{mode,6,false});
  const std::array<StoreMutation,2> changes{{{1,false,data(73,171)},{2,false,data(91,172)}}};
  if(replicated)writer.commit_replicated(changes);else writer.commit(changes);
  return writer;
}
NativeFileSession native(std::shared_ptr<Observed> io,StoreCompressionMode mode) {
  auto writer=NativeFilesystemWriter::initialize(ObjectStoreWriter::create(io,identity(),{mode,6,false}));
  const std::array<NativeFileMutation,4> setup{{file_create("f"),file_write("f",0,data(73,173)),
      file_create("keep"),file_write("keep",0,data(91,174))}};
  writer.apply(setup);return NativeFileSession::create(std::move(writer));
}
constexpr PagedStoreLimits indexed_limits{8U*1024*1024};
NativeFilesystemWriter indexed(const std::shared_ptr<Observed>& io,StoreCompressionMode mode,bool branch) {
  io->ram->failure_unit=4096;
  io->ram->capacity=indexed_limits.maximum_physical_bytes;
  auto writer=NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(io,identity(),indexed_limits,{mode,6,false}));
  auto setup=std::vector{file_create("f"),file_write("f",0,data(73,173)),
      file_create("keep"),file_write("keep",0,data(91,174))};
  if(branch)for(unsigned i=0;i<56;++i)setup.push_back(file_create("entry-"+std::to_string(i)));
  writer.apply(setup);
  return writer;
}
std::size_t indexed_root_slot(const Ram& ram) {
  return get(ram.live,16)>get(ram.live,kStoreCommitUnit+16)?0:kStoreCommitUnit;
}
bool indexed_flush_io(StoreCompressionMode mode,bool branch) {
  auto io=std::make_shared<Observed>();auto writer=indexed(io,mode,branch);
  const auto previous=writer.snapshot();const auto bytes=io->ram->stable;
  const auto offset=indexed_root_slot(*io->ram);
  const auto height=get(bytes,offset+128,4);
  require((height!=0)==branch,"indexed flush fixture has an unexpected tree shape");
  const std::array pages{get(bytes,offset+104),get(bytes,offset+112)};
  std::array<unsigned,2> before{},after{};
  const auto read_bytes=io->ram->read_bytes,read_calls=io->ram->read_calls,writes=io->ram->writes;
  io->observe();
  io->on_read=[&](std::uint64_t at,std::size_t count,bool flushed) {
    if(count!=4096)return;
    for(std::size_t i=0;i<pages.size();++i)if(pages[i]==at)++(flushed?after:before)[i];
  };
  const auto result=writer.flush();
  require(same(result.storage,previous.storage_info()) && result.sequence==previous.sequence() &&
      !writer.poisoned() && io->barriers==1 && io->ram->writes==writes &&
      io->ram->stable==bytes && io->ram->live==bytes,"indexed flush changed acknowledged data or metadata");
  std::cout<<"Indexed flush I/O: {\"mode\":\""<<(mode==StoreCompressionMode::raw?"raw":"automatic")
      <<"\",\"height\":"<<height<<",\"calls\":"<<io->ram->read_calls-read_calls
      <<",\"bytes\":"<<io->ram->read_bytes-read_bytes
      <<",\"root_reads_before\":["<<before[0]<<','<<before[1]
      <<"],\"root_reads_after\":["<<after[0]<<','<<after[1]<<"]}\n";
  return before==std::array{1U,1U} && after==before;
}
void indexed_flush_damage(StoreCompressionMode mode,bool during_barrier) {
  auto io=std::make_shared<Observed>();auto writer=indexed(io,mode,true);
  const auto offset=indexed_root_slot(*io->ram);
  const auto damaged=get(io->ram->live,offset+(during_barrier?112:104));
  const auto damage=[&] {
    io->ram->live.at(static_cast<std::size_t>(damaged))^=std::byte{1};
    io->ram->stable.at(static_cast<std::size_t>(damaged))^=std::byte{1};
  };
  const auto writes=io->ram->writes;io->observe();
  if(during_barrier)io->after_barrier=damage;else damage();
  rejects_fs([&]{writer.flush();},NativeFsErrorCode::storage_failure,"indexed flush accepted a damaged root page");
  require(writer.poisoned() && io->barriers==(during_barrier?1U:0U) && io->ram->writes==writes,
      "indexed flush failed to fence damage at its observed phase");
  const auto observed=io->reads;
  rejects_fs([&]{writer.flush();},NativeFsErrorCode::storage_failure,"fenced indexed writer flushed again");
  require(io->reads==observed,"fenced indexed writer reached the backing");
  const auto recovered=NativeFilesystemSnapshot::open(
      PagedObjectStoreSnapshot::open(image(io->ram->stable,4096),indexed_limits));
  require(recovered.read("f",0,73)==data(73,173) && recovered.read("keep",0,91)==data(91,174),
      "independent CPU reader failed to recover acknowledged files through the surviving peer");
}
void indexed_flush_allocation(StoreCompressionMode mode,bool after_barrier) {
  auto io=std::make_shared<Observed>();auto writer=indexed(io,mode,false);
  const auto bytes=io->ram->stable;
  io->observe();
  // Metadata pages are read in 4 KiB units. Fail the native record read
  // after the tree has been admitted in the selected phase.
  io->on_read=[&](std::uint64_t,std::size_t count,bool flushed) {
    if(count<4096 && flushed==after_barrier)throw std::bad_alloc();
  };
  const auto code=after_barrier?NativeFsErrorCode::storage_failure:NativeFsErrorCode::limit;
  rejects_fs([&]{writer.flush();},code,"indexed flush allocation failure returned the wrong status");
  require(writer.poisoned()==after_barrier && io->barriers==(after_barrier?1U:0U) &&
      io->ram->stable==bytes,"indexed flush allocation failure handled the publication phase incorrectly");
  if(!after_barrier) {
    io->observe();writer.flush();
    require(!writer.poisoned() && io->barriers==1,"indexed flush could not retry preflight allocation pressure");
  }
}
void unchanged_barrier(StoreCompressionMode mode,bool replicated) {
  auto io=std::make_shared<Observed>();auto writer=generic(io,mode,replicated);
  const auto old=writer.snapshot();const auto info=old.info();const auto bytes=io->ram->live;
  const auto writes=io->ram->writes,flushes=io->ram->flushes;
  io->observe();const auto result=writer.flush_checkpoint();
  require(same(result,info) && io->barriers==1 && io->ram->flushes==flushes+1 &&
      io->ram->writes==writes && io->ram->live==bytes && io->ram->stable==bytes && !writer.poisoned(),
      "checkpoint flush was a no-op, mutated bytes/generation, or lost metadata");
  require(old.read(1)==data(73,171) && writer.snapshot().read(2)==data(91,172),
      "checkpoint flush changed retained/live contents");
  // Success cannot rely on a single hardcoded metadata shape.
  writer.flush_checkpoint();require(io->barriers==2 && same(writer.snapshot().info(),info),"repeated real barrier changed state");
}
void advice_counters_are_commit_local() {
  auto io=std::make_shared<Observed>();
  const StoreCompressionOptions options{StoreCompressionMode::fast,6,false};
  auto writer=ObjectStoreWriter::create(io,identity(),options);
  StoreMutation change{1,false,native_lz4_fixture::source()};
  const auto encoded=detail::StoreCodecEncoder(options).encode(change.bytes);
  const bool has_lz4=store_lz4_available();
  require((encoded.codec==detail::kStoreLz4)==has_lz4,"flush fixture codec selection differed");
  if(has_lz4)change.lz4_candidate=encoded.payload;
  const auto committed=writer.commit_replicated({&change,1});
  require(committed.stored_lz4_candidates==static_cast<unsigned>(has_lz4),
      "flush fixture did not exercise the selected advice path");
  const auto before=io->ram->stable;
  io->observe();
  const auto flushed=writer.flush_checkpoint();
  const auto reopened=ObjectStoreSnapshot::open(image(io->ram->stable));
  require(!flushed.stored_lz4_candidates && !flushed.stored_lz4_without_cpu_comparison &&
      same(flushed,reopened.info()) && io->barriers==1 && io->ram->stable==before &&
      reopened.read(1)==change.bytes,"checkpoint flush retained commit-local advice or changed recovery");
}
void native_lifetimes(StoreCompressionMode mode) {
  auto io=std::make_shared<Observed>();auto session=native(io,mode);
  const NativeFileAccess access{true,true,true};auto a=session.open("f",access),b=session.open("f",access);
  session.set_delete(a,true);session.cleanup(a,true);const auto suffix=data(13,175);
  session.write(b,UINT64_MAX,suffix,{true,false});
  const auto before=session.snapshot();const auto stats=session.stats();const auto bytes=io->ram->live;
  io->observe();const auto writes=io->ram->writes;
  const auto result=session.flush(a);
  require(result.sequence==before.sequence() && result.created_inodes.empty() &&
      same(result.storage,before.storage_info()) && io->barriers==1 && io->ram->writes==writes &&
      io->ram->live==bytes && session.stats().contexts==stats.contexts &&
      session.stats().cleaned==stats.cleaned && session.info(b).unlinked,
      "file flush retired/advanced a cleaned live inode");
  session.flush();require(io->barriers==2 && session.stats().contexts==2,"volume flush skipped barrier or changed contexts");
  session.close(a);session.cleanup(b,false);session.close(b);
  const auto barriers=io->barriers,reads=io->ram->read_calls;
  rejects_session([&]{session.flush(a);},NativeSessionErrorCode::invalid_handle,"closed context flush reached backing");
  require(io->barriers==barriers && io->ram->read_calls==reads,"invalid file flush performed I/O");
  session.flush();require(io->barriers==barriers+1 && !session.snapshot().needs_session_recovery(),
      "flush after clean retirement failed");
}
void barrier_failure(StoreCompressionMode mode,unsigned failure) {
  auto io=std::make_shared<Observed>();auto session=native(io,mode);const auto handle=session.open("f",{true,true,true});
  const auto snapshot=session.snapshot();const auto info=snapshot.storage_info();const auto bytes=io->ram->live;
  io->observe();io->ram->fail_at=io->ram->calls;io->ram->failure=failure;
  rejects_fs([&]{session.flush(handle);},NativeFsErrorCode::storage_failure,"backend flush error hidden");
  require(session.poisoned() && session.stats().contexts==1 && !session.stats().cleaned &&
      io->barriers==1 && io->ram->live==bytes,"flush failure changed context/acknowledged bytes or did not fence");
  const auto barriers=io->barriers,reads=io->ram->read_calls;
  rejects_session([&]{session.flush();},NativeSessionErrorCode::terminal,"failed session retried barrier");
  require(io->barriers==barriers && io->ram->read_calls==reads,"fenced flush performed I/O");
  auto recovered=NativeFilesystemSnapshot::open(ObjectStoreSnapshot::open(image(io->ram->stable)));
  require(same(recovered.storage_info(),info) && recovered.read("f",0,100)==data(73,173) &&
      recovered.read("keep",0,100)==data(91,174),"flush failure lost an earlier acknowledgement");
}
// Private fixture-only transport model. No real Cache Manager or driver.
// Do not place a Flitz-specific implementation into a provider project.
enum class StrictKind {file, volume};
enum class StrictGrant {none, file_only, file_and_real_volume};
enum class StrictStage {idle, draining, ready, commit_pending, terminal};
enum class StrictResult {pending, success, invalid_handle, wrong_receipt, unsupported,
    cache_error, backend_error, canceled, incomplete};
struct StrictRequest {
  std::uint64_t mount, serial, generation, frontier;
  StrictKind kind;
  friend bool operator==(const StrictRequest&,const StrictRequest&)=default;
};
struct StrictModel {
  StrictStage stage=StrictStage::idle;
  StrictResult result=StrictResult::pending;
  StrictRequest subject{};
  unsigned due=0, seen=0, dispatches=0;
  bool cache=false;

  StrictResult stop(StrictResult r) {
    if(stage!=StrictStage::terminal){stage=StrictStage::terminal;result=r;}
    return result;
  }
  StrictResult admit(StrictRequest request,StrictGrant grant,bool volume_role,
      std::uint64_t active_generation,unsigned preceding_write_mask) {
    if(stage!=StrictStage::idle)return StrictResult::wrong_receipt;
    if(grant!=StrictGrant::file_only && grant!=StrictGrant::file_and_real_volume)
      return stop(StrictResult::unsupported);
    if(request.kind==StrictKind::volume && grant!=StrictGrant::file_and_real_volume)
      return stop(StrictResult::unsupported);
    if((request.kind!=StrictKind::file && request.kind!=StrictKind::volume) ||
        !request.mount || !request.serial || !request.frontier ||
        (request.kind==StrictKind::file
          ? volume_role || !request.generation || request.generation!=active_generation
          : !volume_role || request.generation!=0))
      return stop(StrictResult::invalid_handle);
    subject=request;due=preceding_write_mask;stage=StrictStage::draining;
    return result;
  }
  // Paging that originated in this drain extends its membership before Cache
  // Manager completion seals it. A foreign/later write cannot fill a hole.
  bool add_paging(const StrictRequest& q,unsigned slot) {
    if(stage!=StrictStage::draining || cache || q!=subject || !slot ||
        (slot&(slot-1)) || (due&slot))return false;
    due|=slot;return true;
  }
  bool complete_write(const StrictRequest& q,unsigned slot) {
    if(stage!=StrictStage::draining || q!=subject || !slot ||
        (slot&(slot-1)) || !(due&slot) || (seen&slot))return false;
    seen|=slot;if(cache && seen==due)stage=StrictStage::ready;
    return true;
  }
  StrictResult close_cache(const StrictRequest& q,bool success) {
    if(stage!=StrictStage::draining || q!=subject || cache)return StrictResult::wrong_receipt;
    if(!success)return stop(StrictResult::cache_error);
    cache=true;if(seen==due)stage=StrictStage::ready;
    return result;
  }
  StrictResult begin_backend(const StrictRequest& q) {
    if(q!=subject)return StrictResult::wrong_receipt;
    if(stage!=StrictStage::ready)return StrictResult::incomplete;
    ++dispatches;stage=StrictStage::commit_pending;return result;
  }
  StrictResult end_backend(const StrictRequest& q,StrictResult reply) {
    if(q!=subject || stage!=StrictStage::commit_pending)return StrictResult::wrong_receipt;
    if(reply!=StrictResult::success && reply!=StrictResult::backend_error &&
        reply!=StrictResult::unsupported)return StrictResult::wrong_receipt;
    return stop(reply);
  }
  void cancel(){(void)stop(StrictResult::canceled);}
};

void strict_provider_flush_model() {
  using K=StrictKind;using G=StrictGrant;using R=StrictResult;using S=StrictStage;
  const StrictRequest vol{1,11,0,9,K::volume};
  const StrictRequest unjoined{2,11,0,9,K::volume};
  const StrictRequest later{1,12,0,10,K::volume};
  const StrictRequest wrong_frontier{1,11,0,10,K::volume};
  const StrictRequest file{1,13,21,10,K::file};
  {
    StrictModel m;
    require(m.admit(vol,G::file_and_real_volume,true,0,1U)==R::pending &&
        m.add_paging(vol,2U) && !m.add_paging(unjoined,4U),
        "strict volume did not own its scoped paging membership");
    require(m.close_cache(vol,true)==R::pending && !m.add_paging(vol,4U) &&
        m.begin_backend(vol)==R::incomplete && m.dispatches==0U,
        "cache return replaced pending writes");
    require(m.complete_write(vol,2U) && !m.complete_write(vol,2U) &&
        !m.complete_write(later,1U) && !m.complete_write(wrong_frontier,1U) &&
        m.begin_backend(vol)==R::incomplete,
        "foreign or later work satisfied the older frontier");
    require(m.complete_write(vol,1U) && m.stage==S::ready &&
        m.begin_backend(vol)==R::pending && m.dispatches==1U &&
        m.end_backend(unjoined,R::success)==R::wrong_receipt &&
        m.end_backend(vol,R::success)==R::success &&
        m.end_backend(vol,R::success)==R::wrong_receipt,
        "exact backend request was not acknowledged once");
  }
  {
    StrictModel m;
    require(m.admit(vol,G::file_and_real_volume,false,0,0U)==R::invalid_handle && m.dispatches==0U,
        "directory-root or missing file context impersonated a true volume");
    auto unknown=vol;unknown.kind=static_cast<K>(7);
    StrictModel bad_kind;
    require(bad_kind.admit(unknown,G::file_and_real_volume,true,0,0U)==R::invalid_handle &&
        bad_kind.dispatches==0U,"unknown modeled intent was treated as a true volume");
    StrictModel unsupported;
    require(unsupported.admit(vol,G::none,true,0,0U)==R::unsupported &&
        unsupported.dispatches==0U,"an unnegotiated mount entered strict mode");
    StrictModel file_only;
    require(file_only.admit(vol,G::file_only,true,0,0U)==R::unsupported &&
        file_only.stage==S::terminal && file_only.dispatches==0U &&
        file_only.close_cache(vol,true)==R::wrong_receipt,
        "an otherwise valid true-volume request exceeded a file-only grant");
    StrictModel stale;
    require(stale.admit(file,G::file_only,false,22,0U)==R::invalid_handle &&
        stale.dispatches==0U,"wrong handle generation reached drain state");
    StrictModel cache_fail;
    require(cache_fail.admit(vol,G::file_and_real_volume,true,0,1U)==R::pending &&
        cache_fail.close_cache(vol,false)==R::cache_error && cache_fail.dispatches==0U,
        "failed cache drain reached backing");
  }
  {
    for(const auto failure:{R::backend_error,R::unsupported}) {
      StrictModel m;
      require(m.admit(vol,G::file_and_real_volume,true,0,0U)==R::pending &&
          m.close_cache(vol,true)==R::pending && m.begin_backend(vol)==R::pending &&
          m.end_backend(vol,failure)==failure && m.result==failure &&
          m.dispatches==1U,"backend failure lost its distinct terminal result");
    }
    StrictModel early;
    require(early.admit(vol,G::file_and_real_volume,true,0,1U)==R::pending,"early cancellation did not reach drain state");
    early.cancel();
    require(early.result==R::canceled && !early.complete_write(vol,1U) &&
        early.begin_backend(vol)==R::incomplete && early.dispatches==0U,
        "canceled drain later started a backing barrier");
    StrictModel late;
    require(late.admit(vol,G::file_and_real_volume,true,0,0U)==R::pending &&
        late.close_cache(vol,true)==R::pending && late.begin_backend(vol)==R::pending,
        "late cancellation fixture did not reach exactly one backend start");
    late.cancel();
    require(late.end_backend(vol,R::success)==R::wrong_receipt &&
        late.result==R::canceled && late.dispatches==1U,
        "late real storage success changed a canceled caller result");
  }
  {
    auto io=std::make_shared<Observed>();auto session=native(io,StoreCompressionMode::raw);
    auto stale=session.open("f",{true,true,true});session.cleanup(stale,false);session.close(stale);
    auto live=session.open("f",{true,true,true});
    auto foreign_io=std::make_shared<Observed>();auto other=native(foreign_io,StoreCompressionMode::raw);
    auto foreign=other.open("f",{true,true,true});
    io->observe();const auto reads=io->ram->read_calls;
    // Real stock owner/token validation: same path after close is not the same
    // native handle, and an equivalent open in a foreign owner is not local.
    rejects_session([&]{(void)session.flush(stale);},NativeSessionErrorCode::invalid_handle,
        "closed handle was admitted after same-name reopen");
    rejects_session([&]{(void)session.flush(foreign);},NativeSessionErrorCode::invalid_handle,
        "foreign owner was admitted for same-name flush");
    require(io->barriers==0U && io->ram->read_calls==reads,
        "stale or foreign handle performed backing I/O");
    StrictModel m;
    require(m.admit(file,G::file_only,false,21,0U)==R::pending &&
        m.close_cache(file,true)==R::pending && m.begin_backend(file)==R::pending,
        "current file-model request did not reach the core boundary");
    (void)session.flush(live);
    require(io->barriers==1U && m.end_backend(file,R::success)==R::success,
        "actual stock native handle did not execute its one barrier");
    session.cleanup(live,false);session.close(live);
    other.cleanup(foreign,false);other.close(foreign);
  }
  {
    auto io=std::make_shared<Observed>();auto session=native(io,StoreCompressionMode::raw);
    const auto original=io->ram->stable;io->observe();
    io->ram->fail_at=io->ram->calls;io->ram->failure=0;
    StrictModel m;
    require(m.admit(vol,G::file_and_real_volume,true,0,0U)==R::pending &&
        m.close_cache(vol,true)==R::pending && m.begin_backend(vol)==R::pending,
        "actual backing failure did not reach one modeled volume dispatch");
    bool typed=false;
    try{(void)session.flush();}
    catch(const NativeFsError& error){
      if(error.code()!=NativeFsErrorCode::storage_failure)throw;
      typed=true;
    }
    require(typed && io->barriers==1U && io->ram->stable==original &&
        m.end_backend(vol,R::backend_error)==R::backend_error,
        "actual RAM backing failure was lost or changed prior durable bytes");
  }
}

void observation_failures(StoreCompressionMode mode) {
  std::size_t read_steps=0,extent_steps=0;
  {
    auto io=std::make_shared<Observed>();auto writer=generic(io,mode,true);io->observe();
    writer.flush_checkpoint();read_steps=io->reads;extent_steps=io->extents;
  }
  require(read_steps>0 && read_steps<=16 && extent_steps>0 && extent_steps<=16,"flush observation trace cap");
  for(bool extent:{false,true})for(std::size_t step=0;step<(extent?extent_steps:read_steps);++step) {
    auto io=std::make_shared<Observed>();auto writer=generic(io,mode,true);
    const auto bytes=io->ram->live;io->observe();
    if(extent)io->extent_failure=step;else io->read_failure=step;
    rejects([&]{writer.flush_checkpoint();},"metadata observation failure accepted");
    require(writer.poisoned() && io->barriers<=1 && io->ram->live==bytes,
        "observation failure changed bytes, retried or failed to fence");
    const auto before=io->barriers;
    rejects([&]{writer.flush_checkpoint();},"poisoned metadata observer retried");
    require(io->barriers==before,"poisoned observer called backend");
    require(ObjectStoreSnapshot::open(image(io->ram->stable)).read(2)==data(91,172),
        "metadata observation failure lost earlier acknowledged data");
  }
}
void degradation_and_during_barrier(StoreCompressionMode mode) {
  for(unsigned unit=0;unit<4;++unit)for(bool during:{false,true}) {
    auto io=std::make_shared<Observed>();auto writer=generic(io,mode,true);
    const auto info=writer.snapshot().info();const auto root=static_cast<std::size_t>((info.generation%2)*kStoreCommitUnit);
    const std::array<std::uint64_t,4> offsets{{0,kStoreCommitUnit,get(io->ram->live,root+32),get(io->ram->live,root+96)}};
    const auto damage=[&] {
      std::fill_n(io->ram->live.begin()+static_cast<std::ptrdiff_t>(offsets[unit]),
          static_cast<std::size_t>(kStoreCommitUnit),std::byte{0});
    };
    io->observe();if(during)io->at_barrier=damage;else damage();
    const auto writes=io->ram->writes;
    rejects([&]{writer.flush_checkpoint();},"degraded checkpoint flush accepted");
    require(writer.poisoned() && io->barriers==(during?1U:0U) && io->ram->writes==writes,
        "degraded flush repaired metadata, wrote bytes or skipped fencing");
    auto recovered=ObjectStoreSnapshot::open(image(io->ram->live));
    require(recovered.info().degraded_checkpoint && recovered.read(1)==data(73,171) &&
        recovered.read(2)==data(91,172),"flush degradation damaged acknowledged payloads");
  }
  {
    auto io=std::make_shared<Observed>();auto session=native(io,mode);auto handle=session.open("f");
    io->observe();io->at_barrier=[] {throw 7;};
    rejects_fs([&]{session.flush(handle);},NativeFsErrorCode::storage_failure,"unknown backend exception escaped native flush domain");
    require(session.poisoned() && io->barriers==1 && session.stats().contexts==1,
        "unknown backend failure did not retain/fence context");
  }
  // Raw extent must remain stable across the barrier; uncertain tails are retained.
  {
    auto io=std::make_shared<Observed>();auto writer=generic(io,mode,true);const auto size=io->ram->live.size();
    io->observe();io->at_barrier=[&]{io->ram->live.resize(size+17);};
    rejects([&]{writer.flush_checkpoint();},"changed raw extent accepted after barrier");
    require(writer.poisoned() && io->ram->live.size()==size+17,"changed tail was truncated or ignored");
  }
  // The native layer verifies its namespace AFTER the real barrier too.
  {
    auto io=std::make_shared<Observed>();auto session=native(io,mode);auto handle=session.open("f");
    const auto offset=record_offset(*io->ram,1);
    io->observe();io->after_barrier=[&]{io->ram->live.at(static_cast<std::size_t>(offset+128))^=std::byte{1};};
    rejects_fs([&]{session.flush(handle);},NativeFsErrorCode::storage_failure,"post-barrier namespace corruption accepted");
    require(session.poisoned() && io->barriers==1 && session.stats().contexts==1,
        "namespace flush corruption lost context/fence");
  }
}
void allocation_and_tails(StoreCompressionMode mode) {
  {
    auto io=std::make_shared<Observed>();auto writer=generic(io,mode,true);io->observe();
    io->read_failure=0;io->allocation_failure=true;
    rejects([&]{writer.flush_checkpoint();},"preflight allocation failure accepted");
    require(!writer.poisoned() && !io->barriers,"preflight allocation pressure fenced a healthy unentered barrier");
    io->observe();writer.flush_checkpoint();require(io->barriers==1,"healthy retry after preflight pressure failed");
  }
  {
    auto io=std::make_shared<Observed>();auto writer=generic(io,mode,true);io->observe();
    io->post_allocation=true;
    rejects([&]{writer.flush_checkpoint();},"post-barrier allocation failure accepted");
    require(writer.poisoned() && io->barriers==1,"unverified barrier completion did not fence");
  }
  {
    auto io=std::make_shared<Observed>();auto session=native(io,mode);io->observe();
    io->read_failure=0;io->allocation_failure=true;
    rejects_fs([&]{session.flush();},NativeFsErrorCode::limit,"native preflight allocation error hidden");
    require(!session.poisoned() && !io->barriers,"native preflight pressure entered/fenced barrier");
    io->observe();session.flush();const auto read_steps=io->reads;
    require(read_steps>=12 && read_steps<=20,"native flush metadata trace outside cap");
    io->observe();io->read_failure=read_steps-1;io->allocation_failure=true;
    rejects_fs([&]{session.flush();},NativeFsErrorCode::storage_failure,"native post-barrier allocation error hidden");
    require(session.poisoned() && io->barriers==1,"native unverified completion remained usable");
  }
  auto source=std::make_shared<Observed>();Bytes acknowledged;std::uint64_t generation=0;
  {auto writer=generic(source,mode,true);acknowledged=source->ram->stable;generation=writer.snapshot().info().generation;}
  auto io=std::make_shared<Observed>();io->ram=image(acknowledged);io->ram->live.resize(acknowledged.size()+17);
  io->ram->stable=io->ram->live;
  auto writer=ObjectStoreWriter::resume(io,identity(),generation,{mode,6,false});
  const auto tail=io->ram->live;io->observe();writer.flush_checkpoint();
  require(io->barriers==1 && io->ram->live==tail,"flush erased/rewrote admitted uncertain tail");
  auto moved=std::move(writer);const auto before=io->barriers;
  rejects([&]{writer.flush_checkpoint();},"moved-from writer flushed");
  require(io->barriers==before,"moved-from flush reached backend");
  moved.flush_checkpoint();
}
}
int main(int argc,char** argv){try {
  if(argc==2 && std::string_view(argv[1])=="--strict-provider-flush-model") {
    strict_provider_flush_model();
    std::cout<<"PASS: "<<checks<<" isolated provider-neutral strict flush model checks\n";
    return std::cout.flush()?0:1;
  }
  {
    auto io=std::make_shared<Observed>();auto writer=ObjectStoreWriter::create(io,identity());
    const auto bytes=io->ram->live;io->observe();const auto result=writer.flush_checkpoint();
    require(result.generation==0 && result.objects==0 && io->barriers==1 && io->ram->live==bytes,
        "empty generation-zero checkpoint could not flush unchanged");
  }
  advice_counters_are_commit_local();
  bool root_reads_once_per_phase=true;
  for(auto mode:{StoreCompressionMode::raw,StoreCompressionMode::automatic}) {
    unchanged_barrier(mode,false);unchanged_barrier(mode,true);native_lifetimes(mode);
    for(unsigned failure=0;failure<3;++failure)barrier_failure(mode,failure);
    observation_failures(mode);degradation_and_during_barrier(mode);allocation_and_tails(mode);
    for(const bool branch:{false,true}) {
      if(!indexed_flush_io(mode,branch))root_reads_once_per_phase=false;
      indexed_flush_damage(mode,branch);
      indexed_flush_allocation(mode,branch);
    }
  }
  require(root_reads_once_per_phase,"indexed flush reread its verified root within a barrier phase");
  std::cout<<"Native flush evidence: {\"schema\":1,\"checks\":"<<checks
      <<",\"complete\":true}\n";
  return 0;
}catch(const std::exception& error){std::cerr<<"native flush failure after "<<checks<<": "<<error.what()<<'\n';return 1;}}
