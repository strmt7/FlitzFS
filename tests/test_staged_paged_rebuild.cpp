#include "native_fs_fixture.hpp"
#include "record_digest.hpp"
#include <iostream>
#include <optional>
#include <set>
#include <type_traits>
#include <utility>
namespace {
using namespace flitzfs;
using namespace native_fixture;
constexpr PagedStoreLimits limits{kStoreMaxPhysicalBytes};
unsigned checks=0,faults=0;
void require(bool value,const char* why){++checks;if(!value)throw std::runtime_error(why);}
template<class F> void rejects(F&& action,const char* why) {
  ++checks;try{action();}catch(const std::exception&){return;}throw std::runtime_error(why);
}
StoreIdentity next_id(){auto id=identity();id[7]=std::byte{54};return id;}
NativeFilesystemWriter fresh(std::shared_ptr<Ram> ram,unsigned layout) {
  auto objects=PagedObjectStoreWriter::create(ram,identity(),limits,{StoreCompressionMode::raw,1,false});
  if(layout==1)return NativeFilesystemWriter::initialize_inode_records(std::move(objects));
  if(layout==2)return NativeFilesystemWriter::initialize_indexed_names(std::move(objects));
  return NativeFilesystemWriter::initialize(std::move(objects));
}
std::uint64_t io(const Ram& a,const Ram& b){return a.read_calls+b.read_calls+a.calls+b.calls;}
void staged_native(unsigned layout,std::uint32_t unit,bool reencode) {
  auto source=std::make_shared<Ram>(),target=std::make_shared<Ram>();source->failure_unit=target->failure_unit=unit;
  auto writer=fresh(source,layout);writer.apply(baseline());
  const auto original=source->live;const auto calls=source->calls;
  auto first=writer.prepare_paged_recompression(target,next_id(),{StoreCompressionMode::automatic,1,false},reencode);
  require(target->extent()==0 && target->calls==0,"preparation wrote candidate");
  auto candidate=std::move(first);
  require(first.empty() && !candidate.empty(),"move construction did not transfer rebuild ownership");
  auto extra=std::make_shared<Ram>();extra->failure_unit=unit;const auto before_extra=io(*source,*extra);
  rejects([&]{writer.prepare_paged_recompression(extra,next_id());},"multiple candidates admitted for one source");
  require(io(*source,*extra)==before_extra,"duplicate candidate performed I/O");
  rejects([&]{writer.finish_paged_recompression(candidate);},"premature finish accepted");
  rejects([&]{PagedObjectStoreWriter::create(target,next_id(),limits);},"candidate did not lease target");
  std::set<PagedRewritePhase> phases;unsigned steps=0,verification_batches=0;std::uint64_t maximum_bytes=0;
  while(candidate.progress().phase!=PagedRewritePhase::ready) {
    const auto before=candidate.progress();phases.insert(before.phase);
    const auto read_bytes=source->read_bytes+target->read_bytes,write_bytes=target->write_bytes;
    writer.advance_paged_recompression(candidate);
    const auto after=candidate.progress();
    if(before.phase==after.phase) {
      const auto count=after.completed_in_phase-before.completed_in_phase;
      const auto budget=before.phase==PagedRewritePhase::copying?1U:62U;
      require(count<=budget,"step exceeded its payload or index budget");
      if(before.phase!=PagedRewritePhase::building_index && count>1)++verification_batches;
    }
    const auto bytes=source->read_bytes+target->read_bytes-read_bytes+target->write_bytes-write_bytes;
    maximum_bytes=(std::max)(maximum_bytes,bytes);
    require(bytes<=8ULL*1024*1024,"bounded step exceeded fixture I/O envelope");
    if(after.phase==PagedRewritePhase::verifying_source)require(target->extent()==0,"source verification wrote target");
    if(after.phase==PagedRewritePhase::copying || after.phase==PagedRewritePhase::building_index ||
        after.phase==PagedRewritePhase::verifying_target)
      require(std::all_of(target->live.begin(),target->live.begin()+2*kStoreCommitUnit,
          [](auto byte){return byte==std::byte{0};}),"roots published before candidate verification");
    require(writer.read_inode(writer.inspect_path("stable.bin").info.inode,0,100)==data(31,18),"foreground read failed between steps");
    require(++steps<256,"staged copy made no forward progress");
  }
  require(phases.size()==6 && phases.contains(PagedRewritePhase::building_index),"candidate skipped a rebuild phase");
  const auto before_finish=io(*source,*target);auto copied=writer.finish_paged_recompression(candidate);
  require(io(*source,*target)==before_finish,"finish hid a full backing scan or barrier");
  require(candidate.empty() && candidate.progress().phase==PagedRewritePhase::failed,"finished candidate remained usable");
  expected(copied.snapshot(),false);require(copied.snapshot().identity()==next_id(),"native root identity not rebound");
  auto independent=NativeFilesystemSnapshot::open(PagedObjectStoreSnapshot::open(target,limits));expected(independent,false);
  file_apply(copied,file_write("stable.bin",0,Bytes{std::byte{77}}));
  require(writer.snapshot().read("stable.bin",0,100)==data(31,18),"candidate changed source");
  require(source->live==original && source->calls==calls,"staged operation wrote or flushed source");
  std::cout<<"staged_native layout="<<layout<<" unit="<<unit<<" reencode="<<reencode<<" steps="<<steps
      <<" verification_batches="<<verification_batches<<" maximum_step_io_bytes="<<maximum_bytes<<'\n';
}
void stale_phases(unsigned layout) {
  for(const auto phase:{PagedRewritePhase::verifying_source,PagedRewritePhase::copying,PagedRewritePhase::building_index,
      PagedRewritePhase::verifying_target,PagedRewritePhase::publishing,PagedRewritePhase::verifying_publication,PagedRewritePhase::ready}) {
    auto source=std::make_shared<Ram>(),target=std::make_shared<Ram>();source->failure_unit=target->failure_unit=4096;
    auto writer=fresh(source,layout);writer.apply(baseline());auto candidate=writer.prepare_paged_recompression(target,next_id());
    unsigned steps=0;while(candidate.progress().phase!=phase) {
      writer.advance_paged_recompression(candidate);require(++steps<256,"stale phase unreachable");
    }
    file_apply(writer,file_create("foreground"));const auto before=io(*source,*target),extent=target->extent();
    rejects([&]{writer.advance_paged_recompression(candidate);},"stale candidate continued");
    require(candidate.progress().phase==PagedRewritePhase::failed && io(*source,*target)==before && target->extent()==extent,
        "stale path performed I/O or stayed active");
    require(writer.snapshot().stat("foreground").inode!=0,"stale copy lost foreground mutation");
  }
}
void cancellation_and_owner() {
  auto source=std::make_shared<Ram>(),target=std::make_shared<Ram>();source->failure_unit=target->failure_unit=4096;
  {
    auto writer=fresh(source,2);writer.apply(baseline());
    {auto canceled=writer.prepare_paged_recompression(target,next_id());}
    auto reusable=PagedObjectStoreWriter::create(target,next_id(),limits);
  }
  target=std::make_shared<Ram>();target->failure_unit=4096;
  std::optional<PagedObjectStoreWriter::Rewrite> candidate;
  {
    auto objects=PagedObjectStoreSnapshot::open(source,limits);
    auto writer=NativeFilesystemWriter::resume(PagedObjectStoreWriter::resume(source,identity(),objects.info().generation,limits));
    candidate.emplace(writer.prepare_paged_recompression(target,next_id()));
  }
  auto objects=PagedObjectStoreSnapshot::open(source,limits);
  auto reopened=NativeFilesystemWriter::resume(PagedObjectStoreWriter::resume(source,identity(),objects.info().generation,limits));
  const auto before=io(*source,*target);
  rejects([&]{reopened.advance_paged_recompression(*candidate);},"new owner reused old candidate");
  require(io(*source,*target)==before,"expired owner reached backing");
  auto reusable=PagedObjectStoreWriter::create(target,next_id(),limits);
}
void generic_maximum_and_empty() {
  using Rewrite=PagedObjectStoreWriter::Rewrite;
  static_assert(std::is_nothrow_default_constructible_v<Rewrite> &&
      std::is_nothrow_move_constructible_v<Rewrite> && std::is_nothrow_move_assignable_v<Rewrite> &&
      !std::is_copy_constructible_v<Rewrite> && !std::is_copy_assignable_v<Rewrite> &&
      noexcept(std::declval<const Rewrite&>().empty()));
  for(bool populated:{false,true}) {
    auto source=std::make_shared<Ram>(),target=std::make_shared<Ram>();source->failure_unit=target->failure_unit=4096;
    auto writer=PagedObjectStoreWriter::create(source,identity(),limits,{StoreCompressionMode::raw,1,false});
    const auto bytes=data(kStoreMaxObjectBytes,29),short_record=data(41,32);
    const std::array records{StoreMutation{698,false,short_record},StoreMutation{699,false,short_record},
        StoreMutation{700,false,bytes},StoreMutation{701,false,short_record},StoreMutation{702,false,short_record}};
    if(populated)writer.commit(records);
    auto original=writer.snapshot();
    Rewrite candidate;
    const auto empty_progress=candidate.progress();
    require(candidate.empty() && empty_progress.phase==PagedRewritePhase::failed &&
        !empty_progress.objects && !empty_progress.completed_in_phase && !empty_progress.required_write_bytes &&
        empty_progress.candidate_identity==StoreIdentity{} && !empty_progress.cold_codec_trials &&
        !empty_progress.cold_no_gain_reused && !empty_progress.cold_recipe_attempts && !empty_progress.cold_recipe_reused,
        "empty rebuild reported nondefault progress");
    const auto before_empty=io(*source,*target),target_extent=target->extent(),source_extent=source->extent();
    require(!candidate.matches(writer) && !candidate.ready_for(writer) && candidate.identity()==StoreIdentity{} &&
        !candidate.replaces_native_root() && !candidate.verified_capacity_repair_generation(),
        "empty rebuild reported ownership or readiness");
    rejects([&]{candidate.advance(writer);},"empty rebuild advanced");
    rejects([&]{(void)candidate.finish(writer);},"empty rebuild finished");
    require(candidate.empty() && io(*source,*target)==before_empty && target->extent()==target_extent &&
        source->extent()==source_extent,"empty rebuild refusal reached a backing");
    const auto reads=source->read_bytes;
    auto prepared=writer.prepare_rebuild(target,next_id(),{StoreCompressionMode::raw,1,false});
    require(source->read_bytes-reads<=16384,"prepare hid a source inventory scrub");
    candidate=std::move(prepared);
    require(prepared.empty() && !candidate.empty(),"move assignment did not transfer rebuild ownership");
    require(!candidate.replaces_native_root(),"generic rebuild claims native rebinding");
    auto moved=std::move(writer);unsigned steps=0,checked_large=0,small_batches=0;
    for(;;) {
      const auto before=candidate.progress();
      const auto ready=candidate.advance(moved);
      const auto after=candidate.progress();
      using Phase=PagedRewritePhase;
      const bool verifying=before.phase==Phase::verifying_source || before.phase==Phase::verifying_target ||
          before.phase==Phase::verifying_publication;
      if(verifying && after.phase==before.phase) {
        if(after.completed_in_phase-before.completed_in_phase>1)++small_batches;
        if(before.completed_in_phase<3 && after.completed_in_phase>=3) {
          require(before.completed_in_phase==2 && after.completed_in_phase==3,
              "maximum object verification shared a quantum with short records");
          ++checked_large;
        }
      }
      if(ready)break;
      require(++steps<32,"generic rebuild stalled");
    }
    require(checked_large==(populated?3U:0U) && small_batches==(populated?6U:0U),
        "bounded verification did not batch the short records around the maximum object");
    const auto before=io(*source,*target);auto copy=candidate.finish(moved);
    require(candidate.empty() && io(*source,*target)==before,"generic finish retained ownership or performed backing I/O");
    const auto independent=PagedObjectStoreSnapshot::open(target,limits);
    require(independent.info().objects==(populated?records.size():0U) &&
        independent.info().objects==copy.snapshot().info().objects,"generic inventory differs");
    if(populated)for(const auto& record:records)
      require(independent.read(record.id)==original.read(record.id),"mixed-size rebuild bytes differ");
  }
}
void mirrored_rebuild_io(bool fragmented,bool spanning=false) {
  constexpr auto count=4*kStoreMaxObjects;
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  auto source=std::make_shared<Ram>(),target=std::make_shared<Ram>();
  source->failure_unit=target->failure_unit=4096;
  source->capacity=target->capacity=spanning?12*1024*1024:8*1024*1024;
  auto writer=PagedObjectStoreWriter::create_mirrored(source,identity(),limits,raw);
  std::vector<StoreMutation> records;
  records.reserve(count);
  for(std::size_t i=0;i<count;++i) {
    const auto bytes=spanning?895+i%9*303:192+i%17*31;
    records.push_back({i+1,false,data(bytes,static_cast<unsigned>(5500+i))});
  }
  for(std::size_t at=0;at<count;at+=kStoreMaxObjects)
    writer.commit(std::span(records).subspan(at,kStoreMaxObjects));
  if(fragmented) {
    std::vector<StoreMutation> edits;
    for(std::size_t i=1;i<count;i+=2) {
      std::ranges::reverse(records[i].bytes);
      edits.push_back(records[i]);
      if(edits.size()==kStoreMaxObjects){writer.commit(edits);edits.clear();}
    }
    require(edits.empty(),"fragmented fixture did not complete its commits");
  }
  using Phase=PagedRewritePhase;
  struct Work {
    std::uint64_t source_calls=0,target_calls=0,source_bytes=0,target_bytes=0;
    std::uint64_t target_writes=0,target_write_bytes=0,steps=0;
  };
  const auto counters=[&]{return Work{source->read_calls,target->read_calls,source->read_bytes,target->read_bytes,
      target->writes,target->write_bytes,0};};
  std::array<Work,static_cast<std::size_t>(Phase::declined)+1> phases{};
  const auto writes=source->calls;
  auto candidate=writer.prepare_rebuild(target,next_id(),raw,false);
  for(unsigned step=0;;++step) {
    require(step<8*count,"mirrored rebuild did not settle its inventory");
    const auto phase=candidate.progress().phase;
    const auto before=counters();
    const bool complete=candidate.advance(writer);
    const auto after=counters();
    auto& measured=phases[static_cast<std::size_t>(phase)];
    measured.source_calls+=after.source_calls-before.source_calls;
    measured.target_calls+=after.target_calls-before.target_calls;
    measured.source_bytes+=after.source_bytes-before.source_bytes;
    measured.target_bytes+=after.target_bytes-before.target_bytes;
    measured.target_writes+=after.target_writes-before.target_writes;
    measured.target_write_bytes+=after.target_write_bytes-before.target_write_bytes;
    ++measured.steps;
    if(complete)break;
  }
  auto completed=candidate.finish(writer);
  const auto independent=PagedObjectStoreSnapshot::open(target,limits);
  require(independent.info().objects==count && completed.snapshot().info().objects==count &&
      source->calls==writes,"mirrored rebuild changed the inventory or wrote to its source");
  for(const auto& record:records)
    require(independent.read(record.id)==record.bytes,"mirrored rebuild changed a verified record");
  if(fragmented && spanning) {
    const auto& source_work=phases[static_cast<std::size_t>(Phase::verifying_source)];
    require(source_work.source_calls<4*count,"fragmented audit split bounded headers from payloads");
  }
  const auto& copy_work=phases[static_cast<std::size_t>(Phase::copying)];
  require(copy_work.target_calls<2*count && copy_work.target_writes<2*count && copy_work.steps<count/4,
      "mirrored copy did not group bounded physical bank operations");
  if(!fragmented)
    require(copy_work.source_calls<count/2,"contiguous copy did not combine adjacent source frames");
  if(!spanning) {
    for(const auto phase:{Phase::verifying_target,Phase::verifying_publication}) {
      require(phases[static_cast<std::size_t>(phase)].target_calls<count,
          "packed verification did not combine adjacent target frames");
      if(!fragmented)
        require(phases[static_cast<std::size_t>(phase)].source_calls<count/2,
            "packed verification did not combine adjacent source frames");
    }
  }
  for(const auto phase:{Phase::verifying_source,Phase::copying,Phase::building_index,Phase::verifying_target,
      Phase::verifying_publication}) {
    const auto& measured=phases[static_cast<std::size_t>(phase)];
    std::cout<<"staged_io fragmented="<<fragmented<<" spanning="<<spanning<<" phase="<<static_cast<unsigned>(phase)
        <<" objects="<<count<<" source_calls="<<measured.source_calls<<" target_calls="<<measured.target_calls
        <<" source_bytes="<<measured.source_bytes<<" target_bytes="<<measured.target_bytes
        <<" target_writes="<<measured.target_writes<<" target_write_bytes="<<measured.target_write_bytes
        <<" steps="<<measured.steps<<" exact_cpu=1\n";
  }
  constexpr std::string_view hex="0123456789abcdef";
  std::string digest;
  for(const auto value:detail::record_digest(target->live)) {
    const auto byte=std::to_integer<unsigned>(value);
    digest.push_back(hex[byte>>4]);
    digest.push_back(hex[byte&15U]);
  }
  std::cout<<"staged_copy_image fragmented="<<fragmented<<" spanning="<<spanning
      <<" bytes="<<target->extent()<<" blake3="<<digest<<'\n';
}
class RebuildReadSource final : public StoreByteIo {
 public:
  explicit RebuildReadSource(std::shared_ptr<Ram> backing):backing_(std::move(backing)) {}
  std::uint64_t extent() const override{return backing_->extent();}
  StoreIoContract contract() const noexcept override{return backing_->contract();}
  void admit_write(std::uint64_t end) override{backing_->admit_write(end);}
  void write_exact(std::uint64_t at,std::span<const std::byte> bytes) override{backing_->write_exact(at,bytes);}
  void flush() override{backing_->flush();}
  void read_exact(std::uint64_t at,std::span<std::byte> bytes) const override {
    if(fail_at && *fail_at>=at && *fail_at-at<bytes.size()) {
      fail_at.reset();
      failed_read_start=at;
      throw std::runtime_error("injected copy source read failure");
    }
    backing_->read_exact(at,bytes);
  }
  mutable std::optional<std::uint64_t> fail_at,failed_read_start;

 private:
  std::shared_ptr<Ram> backing_;
};
void mirrored_rebuild_read_faults(bool spanning=false) {
  using Phase=PagedRewritePhase;
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  // With the larger records, the second frame crosses a bank and the
  // third frame follows its tail in the later bank.
  const std::array records{StoreMutation{1,false,data(spanning?2048:319,866)},
      StoreMutation{2,false,data(spanning?2145:271,867)},StoreMutation{3,false,data(401,868)}};
  const auto& damaged_record=records[spanning?2:1].bytes;
  auto source=std::make_shared<Ram>();source->failure_unit=4096;
  auto source_io=std::make_shared<RebuildReadSource>(source);
  auto writer=PagedObjectStoreWriter::create_mirrored(source_io,identity(),limits,raw);
  writer.commit(records);
  const auto payload_offsets=[](const Ram& io,const Bytes& bytes) {
    const auto first=std::search(io.live.begin(),io.live.end(),bytes.begin(),bytes.end());
    require(first!=io.live.end(),"verification fixture payload missing");
    const auto peer=std::search(first+bytes.size(),io.live.end(),bytes.begin(),bytes.end());
    require(peer!=io.live.end(),"verification fixture peer missing");
    return std::array{static_cast<std::uint64_t>(first-io.live.begin()),
        static_cast<std::uint64_t>(peer-io.live.begin())};
  };
  const auto source_calls=source->calls;
  for(const auto phase:{Phase::verifying_target,Phase::verifying_publication}) {
    auto target=std::make_shared<Ram>();target->failure_unit=4096;
    auto candidate=writer.prepare_rebuild(target,next_id(),raw,false);
    for(unsigned step=0;candidate.progress().phase!=phase;++step) {
      require(step<32,"mirrored verification fault phase unreachable");
      candidate.advance(writer);
    }
    const auto first_peer=payload_offsets(*target,records[0].bytes).back();
    target->corrupt_read_offset=payload_offsets(*target,damaged_record).back();
    target->corrupt_read_number=1;
    rejects([&]{candidate.advance(writer);},"transient packed replica mismatch admitted a candidate");
    if(spanning) {
      const auto bank=target->corrupt_read_offset-target->corrupt_read_offset%target->failure_unit;
      require(target->corrupted_read_start==bank,"verification missed the adjacent peer bytes in the later bank");
    }else {
      require(target->corrupted_read_start<first_peer,"verification missed the adjacent peer bytes in the first bank");
    }
    require(candidate.progress().phase==Phase::failed && !writer.poisoned() && source->calls==source_calls,
        "batched target corruption failed to fence just the candidate");
  }

  const auto first_primary=payload_offsets(*source,records[0].bytes).front();
  const auto [primary,peer]=payload_offsets(*source,damaged_record);
  enum class SourceFault {primary_frame,both_frames,backing_read};
  const auto exercise_source_fault=[&](Phase phase,SourceFault fault) {
    auto target=std::make_shared<Ram>();target->failure_unit=4096;
    auto candidate=writer.prepare_rebuild(target,next_id(),raw,false);
    for(unsigned step=0;candidate.progress().phase!=phase;++step) {
      require(step<32,"staged source fault phase unreachable");
      candidate.advance(writer);
    }
    if(fault==SourceFault::backing_read)source_io->fail_at=primary;
    else {
      source->corrupt_read_offset=primary;
      source->corrupt_read_number=1;
      source->matching_reads=0;
      if(fault==SourceFault::both_frames)source->corrupt_followup_offset=peer;
    }
    const auto target_calls=target->calls;
    if(fault==SourceFault::both_frames) {
      rejects([&]{candidate.advance(writer);},"rebuild accepted a source frame with no verified replica");
      require(candidate.progress().phase==Phase::failed && target->calls==target_calls &&
          source->corrupt_followup_offset==Ram::no_read_fault,
          "unreadable source frame changed the target during this step");
    }else {
      for(unsigned step=0;!candidate.advance(writer);++step)
        require(step<32,"staged source fault recovery stalled");
      const auto completed=candidate.finish(writer);
      const auto reader=PagedObjectStoreSnapshot::open(target,limits);
      reader.verify_all();
      require(completed.snapshot().info().objects==records.size(),"staged source fault changed rebuilt inventory");
      for(const auto& record:records)
        require(reader.read(record.id)==record.bytes,"staged source fault changed rebuilt content");
      const auto observed=fault==SourceFault::backing_read?source_io->failed_read_start.value_or(Ram::no_read_fault):
          source->corrupted_read_start;
      const auto bank=primary-primary%source->failure_unit;
      require(spanning?observed==bank:observed<first_primary,"injected fault missed the coalesced primary read");
    }
    source->corrupt_read_offset=Ram::no_read_fault;
    require(!writer.poisoned() && source->calls==source_calls,"staged source fault changed or fenced the writer");
  };
  for(const auto phase:{Phase::copying,Phase::verifying_target,Phase::verifying_publication}) {
    for(const auto fault:{SourceFault::primary_frame,SourceFault::both_frames,SourceFault::backing_read})
      exercise_source_fault(phase,fault);
  }

  source->live[static_cast<std::size_t>(peer)]^=std::byte{1};
  auto target=std::make_shared<Ram>();target->failure_unit=4096;
  auto candidate=writer.prepare_rebuild(target,next_id(),raw,false);
  for(unsigned step=0;!candidate.advance(writer);++step)
    require(step<32,"source survivor rebuild stalled");
  auto rebuilt=candidate.finish(writer);
  const auto reader=PagedObjectStoreSnapshot::open(target,limits);
  reader.verify_all();
  require(source->calls==source_calls && rebuilt.snapshot().info().objects==records.size(),
      "source survivor rebuild changed its source or inventory");
  for(const auto& record:records)
    require(reader.read(record.id)==record.bytes,"source survivor rebuild changed content");
}
void mirrored_copy_write_faults(bool spanning) {
  using Phase=PagedRewritePhase;
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  const std::array records{StoreMutation{1,false,data(spanning?1800:319,840)},
      StoreMutation{2,false,data(spanning?2200:271,841)},StoreMutation{3,false,data(spanning?2519:401,842)}};
  const std::size_t bank_writes=spanning?4:2;
  auto source=std::make_shared<Ram>();source->failure_unit=4096;
  auto writer=PagedObjectStoreWriter::create_mirrored(source,identity(),limits,raw);
  writer.commit(records);
  const auto source_calls=source->calls;
  const auto original=source->live;
  const auto prepare=[&](const std::shared_ptr<Ram>& target) {
    target->failure_unit=4096;
    auto candidate=writer.prepare_rebuild(target,next_id(),raw,false);
    for(unsigned step=0;candidate.progress().phase!=Phase::copying;++step) {
      require(step<16,"copy fault phase unreachable");
      candidate.advance(writer);
    }
    return candidate;
  };
  {
    auto target=std::make_shared<Ram>();
    auto candidate=prepare(target);
    const auto before=target->calls;
    candidate.advance(writer);
    require(candidate.progress().completed_in_phase==records.size() && target->calls-before==bank_writes,
        "copy did not write the checked stream one bank at a time");
  }
  for(std::size_t cut=0;cut<bank_writes;++cut)for(unsigned mode=0;mode<3;++mode) {
    auto target=std::make_shared<Ram>();
    auto candidate=prepare(target);
    target->failure=mode;
    target->fail_at=target->calls+cut;
    rejects([&]{candidate.advance(writer);},"interrupted copy batch advanced toward publication");
    require(candidate.progress().phase==Phase::failed && !writer.poisoned() &&
        source->calls==source_calls && source->live==original,"copy failure affected the authoritative source");
    target->live=target->stable;
    rejects([&]{PagedObjectStoreSnapshot::open(target,limits);},"interrupted private batch exposed a root");
    ++faults;
  }
}
void admission_and_read_failures() {
  auto source=std::make_shared<Ram>();source->failure_unit=4096;auto writer=fresh(source,2);writer.apply(baseline());
  const auto original=source->live;const auto calls=source->calls;
  for(bool contract:{false,true}) {
    auto target=std::make_shared<Ram>();target->failure_unit=4096;
    auto candidate=writer.prepare_paged_recompression(target,next_id());
    if(contract)target->failure_unit=65536;else target->live.push_back(std::byte{0});
    const auto before=io(*source,*target);
    rejects([&]{writer.advance_paged_recompression(candidate);},"changed target extent/contract admitted");
    require(io(*source,*target)==before && candidate.progress().phase==PagedRewritePhase::failed,
        "bad target transition performed data I/O or retained resources");
  }
  auto target=std::make_shared<Ram>();target->failure_unit=4096;
  Bytes known(kNativeExtentBytes);const auto bytes=data(31,18);std::copy(bytes.begin(),bytes.end(),known.begin());
  const auto at=std::search(source->live.begin(),source->live.end(),known.begin(),known.end());
  require(at!=source->live.end(),"source integrity fixture not found");
  auto candidate=writer.prepare_paged_recompression(target,next_id());
  source->corrupt_read_offset=std::distance(source->live.begin(),at);source->corrupt_read_number=1;
  rejects([&]{while(!writer.advance_paged_recompression(candidate)){};},"source integrity failure accepted");
  require(target->extent()==0 && candidate.progress().phase==PagedRewritePhase::failed,"source refusal wrote target");
  source->corrupt_read_offset=(std::numeric_limits<std::uint64_t>::max)();
  {
    auto canceled=writer.prepare_paged_recompression(target,next_id());
    while(!writer.advance_paged_recompression(canceled)){}
  }
  const auto objects=PagedObjectStoreSnapshot::open(target,limits);
  auto reused=PagedObjectStoreWriter::resume(target,next_id(),objects.info().generation,limits);
  require(source->live==original && source->calls==calls,"admission/read failure altered source");
}
void changed_copied_descriptor(bool mirrored) {
  auto source=std::make_shared<Ram>(),target=std::make_shared<Ram>();
  source->failure_unit=target->failure_unit=4096;
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  auto writer=mirrored?PagedObjectStoreWriter::create_mirrored(source,identity(),limits,raw):
      PagedObjectStoreWriter::create(source,identity(),limits,raw);
  const StoreMutation first{1,false,data(512,33)};
  writer.commit({&first,1});
  const auto unchanged=source->live;
  auto work=writer.prepare_rebuild(target,next_id(),raw,false);
  unsigned steps=0;
  while(work.progress().phase!=PagedRewritePhase::building_index) {
    work.advance(writer);
    require(++steps<32,"packed index phase unreachable");
  }
  // Change only a private candidate's stored-digest field after copy verification.
  // Descriptor framing still matches the stream. The copy transcript must refuse it.
  target->live[2*kStoreCommitUnit+96]^=std::byte{1};
  require(!work.advance(writer) && work.progress().completed_in_phase==1,
      "descriptor test did not reach packed index finalization");
  rejects([&]{work.advance(writer);},"index trusted a changed copied descriptor");
  require(work.progress().phase==PagedRewritePhase::failed && !writer.poisoned() && source->live==unchanged,
      "candidate descriptor failure affected the source");
  rejects([&]{PagedObjectStoreSnapshot::open(target,limits);},"changed descriptor exposed a root");
}
void failures(unsigned layout,std::uint32_t unit) {
  auto source=std::make_shared<Ram>();source->failure_unit=unit;auto writer=fresh(source,layout);writer.apply(baseline());
  const auto original=source->live;const auto source_calls=source->calls;
  auto run=[&](const std::shared_ptr<Ram>& target) {
    auto candidate=writer.prepare_paged_recompression(target,next_id(),{StoreCompressionMode::automatic,1,false});
    while(!writer.advance_paged_recompression(candidate)){}
    return writer.finish_paged_recompression(candidate);
  };
  auto probe=std::make_shared<Ram>();probe->failure_unit=unit;{auto result=run(probe);expected(result.snapshot(),false);}
  const auto cuts=probe->calls;require(cuts>3 && cuts<160,"staged failure envelope");
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<cuts;++cut) {
    auto target=std::make_shared<Ram>();target->failure_unit=unit;target->failure=mode;target->fail_at=cut;
    rejects([&]{run(target);},"failed staged target acknowledged");
    require(source->live==original && source->calls==source_calls && !writer.poisoned(),"target failure changed/poisoned source");
    target->live=target->stable;target->fail_at=(std::numeric_limits<std::size_t>::max)();
    std::optional<PagedObjectStoreSnapshot> exposed;
    try{exposed=PagedObjectStoreSnapshot::open(target,limits);}catch(const std::exception&){}
    if(exposed){auto independent=NativeFilesystemSnapshot::open(std::move(*exposed));expected(independent,false);}
    ++faults;
  }
  for(bool root_slot:{false,true}) {
    auto target=std::make_shared<Ram>();target->failure_unit=unit;
    auto candidate=writer.prepare_paged_recompression(target,next_id());unsigned steps=0;
    const auto desired=root_slot?PagedRewritePhase::publishing:PagedRewritePhase::verifying_target;
    while(candidate.progress().phase!=desired){writer.advance_paged_recompression(candidate);require(++steps<256,"corruption phase unreachable");}
    if(root_slot)target->corrupt_read_offset=0;
    else {
      const std::array magic{std::byte{'F'},std::byte{'L'},std::byte{'T'},std::byte{'X'},std::byte{'P'},std::byte{'G'},std::byte{'N'},std::byte{'1'}};
      const auto at=std::search(target->live.begin(),target->live.end(),magic.begin(),magic.end());
      require(at!=target->live.end(),"missing staged page fixture");target->corrupt_read_offset=std::distance(target->live.begin(),at);
    }
    target->corrupt_read_number=1;
    rejects([&]{writer.advance_paged_recompression(candidate);},"bad root/page verification acknowledged");
    require(candidate.progress().phase==PagedRewritePhase::failed,"failed verification remained active");
  }
  require(source->live==original && source->calls==source_calls,"staged failures changed source");
  file_apply(writer,file_create("continued"));require(writer.snapshot().stat("continued").inode!=0,"foreground could not continue");
  std::cout<<"staged_faults layout="<<layout<<" unit="<<unit<<" cuts="<<cuts<<" modes=3\n";
}
void backing_budget_defaults(){
  // Public detail type: inspect the actual default-initialized object as
  // well as the existing explicit aggregate semantics, with no I/O.
  detail::PagedBackingReadBudget empty;
  const detail::PagedBackingReadBudget cap{17};
  const detail::PagedBackingReadBudget consumed{17,5,true};
  if(empty.maximum_bytes!=0 || empty.bytes!=0 || empty.exhausted ||
      cap.maximum_bytes!=17 || cap.bytes!=0 || cap.exhausted ||
      consumed.maximum_bytes!=17 || consumed.bytes!=5 || !consumed.exhausted)
    throw std::runtime_error("paged backing read budget initialization");
}
}
int main(int argc,char** argv){try {
  backing_budget_defaults();
  if(argc==2&&std::string_view(argv[1])=="--backing-budget-defaults"){
    std::cout<<"PAGED_BACKING_READ_BUDGET default=0 explicit=17 full=17/5/true; no I/O\n";return 0;
  }
  if(argc!=1)throw std::runtime_error("staged paged rebuild argument");
  generic_maximum_and_empty();cancellation_and_owner();admission_and_read_failures();
  mirrored_rebuild_io(false);mirrored_rebuild_io(true);mirrored_rebuild_io(true,true);
  mirrored_rebuild_read_faults();mirrored_rebuild_read_faults(true);
  mirrored_copy_write_faults(false);mirrored_copy_write_faults(true);
  for(bool mirrored:{false,true})changed_copied_descriptor(mirrored);
  for(unsigned layout=0;layout<3;++layout) {
    stale_phases(layout);
    for(auto unit:{4096U,65536U}) {
      for(bool reencode:{false,true})staged_native(layout,unit,reencode);
      failures(layout,unit);
    }
  }
  std::cout<<"PASS: "<<checks<<" staged paged checks; "<<faults<<" injected write/barrier cases; memory CPU only\n";return 0;
}catch(const std::exception& error){std::cerr<<"after "<<checks<<" checks: "<<error.what()<<'\n';return 1;}}
