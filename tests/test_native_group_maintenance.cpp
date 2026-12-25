#include "flitzfs/indexed_coherence.hpp"
#include "flitzfs/native_hybrid_backing.hpp"
#include "flitzfs/native_maintenance.hpp"
#include "flitzfs/native_session.hpp"
#include "flitzfs/read_only_file.hpp"
#include "../src/native_group_anchor.hpp"
#include "../src/native_group_codec.hpp"
#include "../src/native_indexed_volume.hpp"
#include "../src/native_maintenance_source.hpp"
#include "../src/native_name_index.hpp"
#include "../src/record_digest.hpp"
#include "../src/store_codec.hpp"
#include "anchor_search_fixture.hpp"
#include "native_fs_fixture.hpp"
#include "native_corpus_fixture.hpp"
#include "native_numeric_fixture.hpp"
#include "native_read_trace_fixture.hpp"
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cstring>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
namespace {
using namespace flitzfs;using namespace native_fixture;
using Phase=NativeMaintenancePhase;using Defer=NativeMaintenanceDeferral;
unsigned checks=0,faults=0;
void require(bool value,const char* why){++checks;if(!value)throw std::runtime_error(why);}
template<class F>void rejects(F&& action,const char* why){++checks;try{action();}catch(const std::exception&){return;}throw std::runtime_error(why);}
// Optional fixture-only telemetry. It never increments the original test census,
// runs no additional maintenance step, and does not change any policy input.
struct PacingLoopEvidence {
  static constexpr std::size_t reasons=8;
  static_assert(static_cast<unsigned>(Defer::none)==0 &&
      static_cast<unsigned>(Defer::observation)==1 && static_cast<unsigned>(Defer::foreground)==2 &&
      static_cast<unsigned>(Defer::cpu)==3 && static_cast<unsigned>(Defer::memory)==4 &&
      static_cast<unsigned>(Defer::duty)==5 && static_cast<unsigned>(Defer::other_maintenance)==6 &&
      static_cast<unsigned>(Defer::capacity)==7);
  const std::uint32_t site,cap;
  std::uint32_t iterations{};
  std::array<std::uint32_t,reasons> reason_counts{};
  constexpr PacingLoopEvidence(std::uint32_t index,std::uint32_t ceiling):site(index),cap(ceiling){}
  void observe(Defer reason) {
    const auto index=static_cast<std::size_t>(reason);
    if(index>=reason_counts.size() || iterations>=cap || reason_counts[index]>=cap)
      throw std::runtime_error("pacing observer reason or cap");
    ++iterations;++reason_counts[index];
  }
};
struct PacingEvidence {
  std::array<PacingLoopEvidence,8> loops{{{0,2000},{1,2000},{2,2000},{3,6000},
      {4,6000},{5,6000},{6,6000},{7,6000}}};
  PacingLoopEvidence* select(std::size_t index,std::uint32_t limit) {
    if(index>=loops.size() || loops[index].site!=index || loops[index].cap!=limit)
      throw std::runtime_error("pacing observer site");
    return &loops[index];
  }
  void report() const {
    constexpr std::uint32_t fixed=50255,maximum=36000;
    std::uint32_t iterations=0,duty=0;
    for(std::size_t i=0;i<loops.size();++i) {
      const auto& loop=loops[i];
      if(loop.site!=i || loop.cap!=(i<3?2000U:6000U) || loop.iterations>loop.cap)
        throw std::runtime_error("pacing observer slot identity or cap");
      std::uint32_t sum=0;
      for(const auto count:loop.reason_counts) {
        if(count>loop.iterations-sum)throw std::runtime_error("pacing observer reason sum");
        sum+=count;
      }
      const auto deferred=loop.reason_counts[static_cast<std::size_t>(Defer::duty)];
      if(sum!=loop.iterations || loop.iterations>maximum-iterations || deferred>maximum-duty)
        throw std::runtime_error("pacing observer census");
      iterations+=loop.iterations;duty+=deferred;
    }
    if(duty>iterations || checks!=fixed+iterations || faults!=0)
      throw std::runtime_error("pacing observer original assertion census");
    constexpr std::array<const char*,PacingLoopEvidence::reasons> labels{
        "none","observation","foreground","cpu","memory","duty","other_maintenance","capacity"};
    for(const auto& loop:loops) {
      const auto deferred=loop.reason_counts[static_cast<std::size_t>(Defer::duty)];
      std::cout<<"GROUP_PACING_SITE site="<<loop.site<<" cap="<<loop.cap
          <<" iterations="<<loop.iterations<<" duty_steps="<<deferred<<" non_duty="<<loop.iterations-deferred;
      for(std::size_t i=0;i<labels.size();++i)std::cout<<' '<<labels[i]<<'='<<loop.reason_counts[i];
      std::cout<<'\n';
    }
    std::cout<<"GROUP_PACING_COMPLETE fixed="<<fixed<<" total="<<checks<<" steps="<<iterations
        <<" duty="<<duty<<" non_duty="<<iterations-duty<<" stable="<<fixed+iterations-duty<<" cap="<<maximum
        <<" faults="<<faults<<"\n";
  }
};
template<class Integer>
std::uint32_t checked_read_size(Integer value) {
  if(!std::in_range<std::uint32_t>(value))throw std::out_of_range("fixture read size");
  return static_cast<std::uint32_t>(value);
}
unsigned fixture_seed(unsigned base,unsigned stride,std::size_t index) {
  constexpr auto max=(std::numeric_limits<unsigned>::max)();
  if(!stride || index>(max-base)/stride)throw std::out_of_range("fixture seed");
  return base+stride*static_cast<unsigned>(index);
}
unsigned checked_fault_count(unsigned current,std::size_t old_selected,std::size_t new_selected) {
  constexpr auto max=(std::numeric_limits<unsigned>::max)();
  const auto remaining=max-current;
  if(old_selected>remaining)throw std::out_of_range("fixture old fault count");
  const auto old_count=static_cast<unsigned>(old_selected);
  if(new_selected>remaining-old_count)throw std::out_of_range("fixture new fault count");
  return current+old_count+static_cast<unsigned>(new_selected);
}
void strict_read_size_geometry() {
  constexpr auto max=(std::numeric_limits<std::uint32_t>::max)();
  require(checked_read_size(std::uint64_t{0})==0,"zero read size");
  require(checked_read_size(std::uint32_t{1})==1,"one read size");
  require(checked_read_size(std::size_t{17})==17,"size_t read size");
  require(checked_read_size(std::uint64_t{max})==max,"maximum read size");
  const auto refused=[](auto value) {
    try {(void)checked_read_size(value);}
    catch(const std::out_of_range&) {return true;}
    return false;
  };
  require(refused(std::uint64_t{max}+1),"oversized read size accepted");
  require(refused((std::numeric_limits<std::uint64_t>::max)()),"wide read size accepted");
  require(refused(std::int64_t{-1}),"negative read size accepted");
}
void strict_fixture_geometry() {
  strict_read_size_geometry();
  constexpr auto max=(std::numeric_limits<unsigned>::max)();
  const auto refused=[](const auto& operation) {
    try {operation();}
    catch(const std::out_of_range&) {return true;}
    return false;
  };
  require(fixture_seed(46273,307,5)==47808,"short family seed");
  require(fixture_seed(947320,17,2)==947354,"cross window seed");
  require(fixture_seed(974113,53,1)==974166,"retained peer seed");
  require(fixture_seed(33109,83,2)==33275,"cross window pack seed");
  require(fixture_seed(72727,1,1)==72728,"displaced candidate seed");
  constexpr auto last=(max-7)/2;
  require(fixture_seed(7,2,last)==max,"largest stepped seed");
  require(fixture_seed(max,1,0)==max,"largest base seed");
  require(refused([&]{(void)fixture_seed(7,2,std::size_t{last}+1);}),"stepped seed overflow accepted");
  require(refused([]{(void)fixture_seed(1,0,0);}),"zero seed stride accepted");
  require(checked_fault_count(0,0,0)==0,"zero fault sum");
  require(checked_fault_count(7,2,3)==12,"ordinary fault sum");
  require(checked_fault_count(max-3,1,2)==max,"largest fault sum");
  require(refused([&]{(void)checked_fault_count(max,1,0);}),"old fault count overflow accepted");
  unsigned observed=max-1;
  require(refused([&]{observed=checked_fault_count(observed,1,1);}) && observed==max-1,
      "new fault count overflow changed the incumbent");
}
StoreIdentity id(unsigned n){auto result=identity();result[0]=static_cast<std::byte>(n);return result;}
auto ram(std::uint32_t unit){auto result=std::make_shared<Ram>();result->failure_unit=unit;return result;}
Bytes family(unsigned n){auto bytes=data(kNativeExtentBytes,714);if(n){bytes[n*719%bytes.size()]^=std::byte{41};bytes[(n*1409+170)%bytes.size()]^=std::byte{77};}return bytes;}
void put(NativeFileSession& session,std::string path,const Bytes& bytes){session.create_entry(path);auto handle=session.open(path,{true,true,false});
  session.write(handle,0,bytes);session.cleanup(handle,false);session.close(handle);}
struct Clock {
  std::uint64_t sequence=0,now=1000;
  NativeMaintenanceObservation next(){NativeMaintenanceObservation o;o.sequence=++sequence;o.captured_ms=now+=1000;
    o.physical_total=16ULL<<30;o.physical_available=12ULL<<30;o.commit_limit=32ULL<<30;o.commit_available=24ULL<<30;
    o.cpu_total_ticks=1000;o.cpu_busy_ticks=0;o.cpu_window_ms=1000;o.valid=true;return o;}
};
struct Fixture {
  std::shared_ptr<Ram> head,image;std::optional<NativeFileSession> session;Clock clock;
  explicit Fixture(std::uint32_t unit,unsigned count=8,bool indexed=false,
      StoreCompressionOptions compression={StoreCompressionMode::raw,1,false},
      NativeIndexedDataLayout layout=NativeIndexedDataLayout::extents,
      NativeVolumeHeadLayout head_layout=NativeVolumeHeadLayout::legacy,
      PagedStoreBankLayout image_layout=PagedStoreBankLayout::shared,
      PagedStoreLimits live_limits={kStoreMaxPhysicalBytes}):head(ram(unit)),image(ram(unit)) {
    if(indexed)session.emplace(NativeFileSession::create_indexed_volume(head,id(90),image,id(1),live_limits,
        compression,NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,layout,head_layout,image_layout));
    else session.emplace(NativeFileSession::create_paged_volume(head,id(90),image,id(1),{kStoreMaxPhysicalBytes},compression));
    for(unsigned i=0;i<count;++i)put(*session,"f"+std::to_string(i),family(i));
  }
  Fixture(std::shared_ptr<Ram> selector,std::shared_ptr<Ram> backing,
      StoreCompressionOptions compression={StoreCompressionMode::raw,1,false})
      :head(std::move(selector)),image(std::move(backing)) {
    session.emplace(NativeFileSession::resume_closed_indexed_volume(head,id(90),1,
        [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?image:nullptr;},
        compression));
  }
  auto step(NativeGroupMaintenance& controller){const auto observed=clock.next();return controller.advance(observed,clock.now);}
  auto finish(NativeGroupMaintenance& controller){for(unsigned i=0;i<6000;++i){const auto result=step(controller);
    require(result.phase!=Phase::failed,"controller failed");if(result.phase==Phase::idle)return result;}throw std::runtime_error("controller did not quiesce");}
  void verify(unsigned count){const auto snapshot=session->snapshot();
    for(unsigned i=0;i<count;++i) {
      require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==family(i),"automatic grouping changed bytes");
    }
    snapshot.verify_all();
  }
};

void indexed_group_geometry_floor() {
  constexpr std::uint32_t unit=65536;
  constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,3,false};
  Fixture f(unit,0,true,encoding);
  const Bytes tiny(143,std::byte{29});
  put(*f.session,"small-a",tiny);
  put(*f.session,"small-b",tiny);
  const auto pinned=f.session->snapshot();
  const auto reads_before=f.image->read_bytes;
  const auto writes=f.image->calls+f.head->calls;
  {
    NativeGroupMaintenance ordinary(*f.session);
    const auto checked=f.finish(ordinary);
    require(checked.sampled_extents==2 && !checked.published_groups &&
        f.image->calls+f.head->calls==writes,"ordinary floor control did not reach a checked refusal");
  }
  const auto ordinary_reads=f.image->read_bytes-reads_before;
  NativeMaintenancePolicy policy;
  policy.skip_groups_at_compacted_floor=true;
  NativeGroupMaintenance screened(*f.session,policy);
  const auto image_reads=f.image->read_calls,head_reads=f.head->read_calls;
  auto deferred=f.clock.next();deferred.foreground_pending=true;
  require(screened.advance(deferred,f.clock.now).deferral==NativeMaintenanceDeferral::foreground &&
      screened.pending(),"foreground deferral consumed a floor check");
  const auto cleared=f.finish(screened);
  require(cleared.group_floor_refusals==1 && !cleared.sampled_extents && !screened.pending() &&
      f.image->read_calls==image_reads && f.head->read_calls==head_reads &&
      f.image->calls+f.head->calls==writes,"floor proof performed backing work or stayed pending");
  f.session->create_entry("empty");
  require(screened.pending() && f.finish(screened).group_floor_refusals==2,
      "floor refusal survived a different checkpoint without rechecking");
  for(unsigned i=0;i<4;++i)put(*f.session,"large-"+std::to_string(i),family(i));
  require(screened.pending(),"new payload above the floor did not reopen discovery");
  const auto raised=f.finish(screened);
  require(raised.group_floor_refusals==2 && raised.sampled_extents>=4 && raised.published_groups,
      "floor screen refused a profitable 64 KiB group");
  auto independent_image=image(f.image->stable,unit);
  auto independent_head=image(f.head->stable,unit);
  const auto checked=NativeVolumeHeadView::open(independent_head,id(90),
      [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?independent_image:nullptr;});
  checked.filesystem().verify_all();
  pinned.verify_all();
  require(pinned.read("small-a",0,143)==tiny && checked.filesystem().read("small-b",0,143)==tiny,
      "floor screen changed the selected or held bytes");
  for(unsigned i=0;i<4;++i)
    require(checked.filesystem().read("large-"+std::to_string(i),0,kNativeExtentBytes)==family(i),
        "above-floor grouping changed independently recovered payload");
  std::cout<<"group_geometry_floor ordinary_read_bytes="<<ordinary_reads
      <<" screened_read_bytes=0 geometry_refusals="<<raised.group_floor_refusals
      <<" new_groups="<<raised.published_groups<<" cpu_exact=1 pinned_exact=1\n";
}

void indexed_independent_pack_floor() {
  constexpr std::uint32_t unit=65536;
  constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,3,false};
  Fixture f(unit,0,true,encoding);
  const std::array originals{data(143,90011),data(149,90029)};
  put(*f.session,"a",originals[0]);
  put(*f.session,"b",originals[1]);
  const auto sample_tokens=[&] {
    auto pages=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes});
    const detail::IndexedVolumeView view(pages,pages.read(1));
    std::array<NativeContentToken,2> selected;
    for(std::size_t i=0;i<selected.size();++i) {
      const auto sample=view.sample_content({view.resolve(i==0?"a":"b").inode,0},detail::IndexedContentLookup::exact,{});
      require(sample && sample->payload && !sample->token.grouped,"packing floor requires checked independent extents");
      selected[i]=sample->token;
    }
    return selected;
  };
  const auto tokens=sample_tokens();
  const auto reached=[&] {
    auto pages=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes});
    const detail::IndexedVolumeView view(pages,pages.read(1));
    return view.independent_pack_floor_reached(tokens);
  };
  const auto durable=f.image->stable;
  require(reached(),"independent pack missed the compacted floor");
  if(store_zstd_available()) {
    {
      NativeMaintenancePolicy policy;
      policy.automatic_pack_floor=false;
      NativeGroupMaintenance ordinary(*f.session,policy);
      const auto unchecked=f.finish(ordinary);
      require(unchecked.attempted_groups && !unchecked.pack_floor_refusals && !unchecked.published_groups &&
          f.image->stable==durable,"explicit floor control changed the selected image or screened the pack");
    }
    NativeGroupMaintenance controller(*f.session);
    const auto checked=f.finish(controller);
    require(checked.pack_floor_refusals && !checked.published_groups && f.image->stable==durable,
        "packing floor did not avoid private preparation cleanly");
    put(*f.session,"filler",data(63584,671901));
    const auto fresh=sample_tokens();
    for(std::size_t i=0;i<tokens.size();++i)
      require(fresh[i].object==tokens[i].object && fresh[i].revision==tokens[i].revision,
          "unrelated write changed an independent pack member");
    require(!reached(),"independent pack refusal survived a changed allocation boundary");
    const auto filler=f.session->open("filler",{false,false,true});
    f.session->set_delete(filler,true);
    f.session->cleanup(filler,true);
    f.session->close(filler);
    require(reached(),"retired data did not restore the checked allocation boundary");
    std::cout<<"independent_pack_floor refusals="<<checked.pack_floor_refusals<<" durable_exact=1\n";
  }
  const auto handle=f.session->open("a",{true,true,false});
  const std::array edited{originals[0].front()^std::byte{1}};
  f.session->write(handle,0,edited);
  f.session->cleanup(handle,false);
  f.session->close(handle);
  require(!reached(),"independent pack floor reused a changed member revision");
  const auto reopened=NativeFilesystemSnapshot::open_image(image(f.image->stable,unit),
      {NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
  reopened.verify_all();
  require(reopened.read("a",0,1).front()==edited.front() && reopened.read("b",0,149)==originals[1],
      "independent pack floor changed the acknowledged files");
}

void indexed_cold_batch_copy() {
  if(!store_zstd_available()) {
    std::cout<<"indexed_cold_copy skipped=zstd_unavailable\n";
    return;
  }
  constexpr StoreCompressionOptions foreground{StoreCompressionMode::automatic,1,true};
  constexpr std::size_t file_count=192,file_bytes=3072;
  const PagedStoreLimits limits{kStoreMaxPhysicalBytes};
  const auto corpus=cold_test_payload();
  Fixture f(4096,0,true,foreground);
  const auto path=[](std::size_t number){return "short-"+std::to_string(number);};
  const auto content=[&](std::size_t number){return std::span(corpus).subspan(number*file_bytes,file_bytes);};
  for(std::size_t i=0;i<file_count;++i) {
    const auto bytes=content(i);
    put(*f.session,path(i),Bytes(bytes.begin(),bytes.end()));
  }
  const auto retained=f.session->snapshot();
  const auto source_objects=PagedObjectStoreSnapshot::open(f.image,limits);
  const auto source=source_objects.info();
  const auto records=source_objects.list_page(0,static_cast<std::size_t>(source.objects));
  const auto cold_begin=std::find_if(records.begin(),records.end(),[](const auto& record) {
    return record.id>detail::kNativeIndexedDataObject;
  });
  require(cold_begin!=records.end(),"short-file cold copy has no data records");
  const auto first_cold=static_cast<std::uint64_t>(std::distance(records.begin(),cold_begin));
  const auto target=ram(4096);
  require(!f.session->idle_compaction_progress(),"no idle copy should be visible before staging");
  using Progress=NativeFileSession::RecompressionProgress;
  {
    Fixture cut(image(f.head->stable,4096),image(f.image->stable,4096),foreground);
    const auto interrupted=ram(4096);
    require(cut.session->begin_idle_compaction(interrupted,id(5),PagedRewriteMode::reconcile_foreground),
        "interrupted cold rewrite did not start");
    for(unsigned i=0;i<4000;++i) {
      const auto progress=cut.session->idle_compaction_progress();
      require(progress.has_value(),"interrupted cold rewrite lost its progress");
      if(progress->phase==PagedRewritePhase::copying && progress->completed_in_phase>=first_cold)break;
      require(cut.session->advance_recompression()==Progress::copying,"cold rewrite skipped its private copy");
    }
    const auto progress=cut.session->idle_compaction_progress();
    require(progress && progress->phase==PagedRewritePhase::copying && progress->completed_in_phase>=first_cold &&
        progress->completed_in_phase<records.size() &&
        records[static_cast<std::size_t>(progress->completed_in_phase)].id<2*detail::kNativeIndexedDataObject,
        "cold rewrite did not reach its private data copy");
    interrupted->fail_at=interrupted->calls;
    interrupted->failure=1;
    rejects([&]{(void)cut.session->advance_recompression();},"torn cold batch did not fail");
    ++faults;
    require(!cut.session->idle_compaction_progress(),"failed cold batch survived");
    const auto old_image=image(cut.image->stable,4096);
    const auto old=NativeVolumeHeadView::open(image(cut.head->stable,4096),id(90),
        [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?old_image:nullptr;});
    const auto first=content(0);
    require(old.info().selection.image_identity==id(1) &&
        old.filesystem().read(path(0),0,file_bytes)==Bytes(first.begin(),first.end()),
        "private cold batch failure changed acknowledged selection or data");
    old.filesystem().verify_all();
  }
  require(f.session->begin_idle_compaction(target,id(5),PagedRewriteMode::reconcile_foreground),
      "short-file cold rewrite did not start");
  std::uint64_t copy_steps=0,copy_reads=0,copy_writes=0,copy_write_bytes=0;
  auto result=Progress::copying;
  for(unsigned i=0;i<4000 && result==Progress::copying;++i) {
    const auto progress=f.session->idle_compaction_progress();
    require(progress.has_value(),"staged idle copy lost its progress");
    const auto reads=f.image->read_calls+target->read_calls;
    const auto writes=target->writes;
    const auto written=target->write_bytes;
    result=f.session->advance_recompression();
    if(progress->phase==PagedRewritePhase::copying) {
      ++copy_steps;
      copy_reads+=f.image->read_calls+target->read_calls-reads;
      copy_writes+=target->writes-writes;
      copy_write_bytes+=target->write_bytes-written;
    }
  }
  require(result==Progress::ready,"short-file cold rewrite never became ready");
  require(copy_steps<file_count/2,"eligible short files bypassed bounded batch copy");
  require(f.session->publish_idle_recompression().has_value(),"short-file cold rewrite did not publish");
  require(!f.session->idle_compaction_progress(),"published candidate was still reported as active");
  const auto target_objects=PagedObjectStoreSnapshot::open(target,limits).info();
  require(target_objects.objects==source.objects && target_objects.stored_payload_bytes<source.stored_payload_bytes,
      "cold copy did not reduce preserved object payloads");
  const auto reopened=NativeVolumeHeadView::open(f.head,id(90),
      [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(5)?target:key==id(1)?f.image:nullptr;});
  require(reopened.info().selection.image_identity==id(5),"CPU reopen did not select the cold copy");
  reopened.filesystem().verify_all();
  retained.verify_all();
  for(std::size_t i=0;i<file_count;++i) {
    const auto bytes=content(i);
    const Bytes expected(bytes.begin(),bytes.end());
    require(reopened.filesystem().read(path(i),0,file_bytes)==expected,"CPU reopen changed short-file data");
    require(retained.read(path(i),0,file_bytes)==expected,"cold copy changed pinned source data");
  }
  std::cout<<"indexed_cold_copy files="<<file_count<<" objects="<<target_objects.objects
      <<" copy_steps="<<copy_steps<<" copy_reads="<<copy_reads<<" copy_writes="<<copy_writes
      <<" copy_write_bytes="<<copy_write_bytes<<" source_payload="<<source.stored_payload_bytes
      <<" target_payload="<<target_objects.stored_payload_bytes<<" target_extent="<<target->extent()
      <<" selector_extent="<<f.head->extent()<<" exact_cpu=1 blake3=";
  constexpr std::string_view hex="0123456789abcdef";
  for(const auto value:detail::record_digest(target->live)) {
    const auto byte=std::to_integer<unsigned>(value);
    std::cout<<hex[byte>>4]<<hex[byte&15U];
  }
  std::cout<<'\n';
}

void indexed_byte_plane_recovery() {
  if(!store_zstd_available())return;
  constexpr StoreCompressionOptions plain{StoreCompressionMode::automatic,3,true};
  constexpr StoreCompressionOptions planes{StoreCompressionMode::automatic,3,true,true};
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  constexpr auto unit=4096U;
  Fixture live(unit,0,true,planes,NativeIndexedDataLayout::extents,
      NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  std::array<Bytes,4> files;
  const auto name=[](std::size_t index){return "numeric-"+std::to_string(index);};
  for(std::size_t file=0;file<files.size();++file) {
    auto& bytes=files[file];
    bytes=data(kNativeExtentBytes-1,52000+static_cast<unsigned>(file));
    for(std::size_t row=0;row<bytes.size()/4;++row) {
      if(file==files.size()-1) {
        for(std::size_t plane=0;plane<4;++plane)
          bytes[4*row+plane]=static_cast<std::byte>((row*(17+plane*32)+plane*7)&255U);
      }else {
        bytes[4*row+2]=std::byte{4};
        bytes[4*row+3]=std::byte{7};
      }
    }
    put(*live.session,name(file),bytes);
  }
  const auto verify=[&](const NativeFilesystemSnapshot& view) {
    view.verify_all();
    for(std::size_t file=0;file<files.size();++file) {
      const auto& expected=files[file];
      require(view.read(name(file),0,kNativeExtentBytes)==expected,"byte-plane recovery changed file bytes");
      for(const auto at:{std::size_t{3},std::size_t{4093},expected.size()-21})
        require(view.read(name(file),at,17)==Bytes(expected.begin()+at,expected.begin()+at+17),
            "byte-plane recovery changed an unaligned range");
    }
  };
  const auto stage=[&](Fixture& fixture) {
    using Progress=NativeFileSession::RecompressionProgress;
    auto target=ram(unit);
    require(fixture.session->begin_idle_compaction(target,id(5),PagedRewriteMode::reconcile_foreground),
        "byte-plane cold copy did not start");
    auto progress=Progress::copying;
    for(unsigned i=0;progress==Progress::copying && i<1000;++i)progress=fixture.session->advance_recompression();
    require(progress==Progress::ready,"byte-plane cold copy did not reach verified publication");
    return target;
  };
  const auto selector=live.head->stable,source=live.image->stable;
  Fixture control(image(selector,unit),image(source,unit),plain);
  const auto ordinary=stage(control);
  require(control.session->publish_idle_recompression().has_value(),"ordinary comparison did not publish");
  verify(control.session->snapshot());

  const auto pinned=live.session->snapshot();
  const auto target=stage(live);
  constexpr std::size_t feature_at=176;
  const auto features=std::to_integer<unsigned>(target->live[feature_at]);
  require(live.image->live[feature_at]==std::byte{0} && ordinary->live[feature_at]==std::byte{0} &&
      (features&3U)==3U && target->live[unit+feature_at]==target->live[feature_at],
      "byte-plane required feature did not match the encoded output");
  require(target->extent()<ordinary->extent() && live.head->extent()==control.head->extent(),
      "byte-plane copy did not reduce settled protected bytes");
  const auto writes=live.head->calls;
  require(live.session->publish_idle_recompression().has_value(),"verified byte-plane copy did not publish");
  const auto cuts=live.head->calls-writes;
  require(cuts && cuts<=8,"byte-plane selector publication changed its cut envelope");
  verify(live.session->snapshot());
  verify(pinned);
  live.session.reset();

  std::size_t old_selected=0,new_selected=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<cuts;++cut) {
    Fixture attempt(image(selector,unit),image(source,unit),planes);
    const auto next=stage(attempt);
    attempt.head->failure=mode;
    attempt.head->fail_at=attempt.head->calls+cut;
    try{(void)attempt.session->publish_idle_recompression();}catch(const std::exception&){}
    const auto recovered_old=image(attempt.image->stable,unit),recovered_next=image(next->stable,unit);
    const auto recovered=NativeVolumeHeadView::open(image(attempt.head->stable,unit),id(90),
        [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?recovered_old:key==id(5)?recovered_next:nullptr;});
    verify(recovered.filesystem());
    if(recovered.info().selection.image_identity==id(5))++new_selected;
    else {
      require(recovered.info().selection.image_identity==id(1),"unknown image selected after a byte-plane cut");
      ++old_selected;
    }
  }
  require(old_selected && new_selected,"byte-plane cuts missed one verified checkpoint");
  faults=checked_fault_count(faults,old_selected,new_selected);

  const auto altered=[&](std::byte feature) {
    auto changed=image(target->stable,unit);
    for(const std::size_t slot:{0U,unit}) {
      auto root=std::span(changed->live).subspan(slot,unit);
      root[feature_at]=feature;
      const auto hash=detail::record_digest(root.first(unit-32));
      std::ranges::copy(hash,root.last(32).begin());
    }
    return changed;
  };
  rejects([&]{(void)NativeFilesystemSnapshot::open_image(altered(std::byte{4}),storage);},
      "unknown required bit did not reject the image on open");
  rejects([&]{NativeFilesystemSnapshot::open_image(altered(std::byte{1}),storage).verify_all();},
      "a delta frame decoded when the image only declared plain byte planes");
  rejects([&]{NativeFilesystemSnapshot::open_image(altered(std::byte{0}),storage).verify_all();},
      "a byte-plane frame decoded when the image had no required feature");
  auto exported=ram(unit);
  (void)NativeFilesystemWriter::recompress(NativeFilesystemSnapshot::open_image(target,storage),exported,id(6),plain);
  require(exported->live[feature_at]==std::byte{0} && exported->live[unit+feature_at]==std::byte{0},
      "full independent reencoding retained an obsolete required feature");
  verify(NativeFilesystemSnapshot::open_image(exported,storage));
  std::cout<<"indexed_byte_planes before="<<ordinary->extent()+control.head->extent()
      <<" after="<<target->extent()+live.head->extent()<<" cuts_old="<<old_selected<<" cuts_new="<<new_selected
      <<" features="<<features<<" exact_cpu=1 independent_reencode=1\n";
}

void indexed_candidate_yield_order() {
  if(!store_zstd_available())return;
  constexpr StoreCompressionOptions compression{StoreCompressionMode::automatic,3,true};
  Fixture f(4096,0,true,compression);
  std::array<Bytes,5> compact;
  std::array<Bytes,3> extensive;
  const auto tile=data(8192,28971);
  for(std::size_t i=0;i<compact.size();++i) {
    auto& bytes=compact[i];
    for(std::size_t offset=0;offset<kNativeExtentBytes;offset+=tile.size())
      bytes.insert(bytes.end(),tile.begin(),tile.end());
    bytes.back()^=std::byte(i);
    put(*f.session,"compact-"+std::to_string(i),bytes);
  }
  for(std::size_t i=0;i<extensive.size();++i) {
    extensive[i]=family(static_cast<unsigned>(i));
    put(*f.session,"extensive-"+std::to_string(i),extensive[i]);
  }
  const auto before=f.session->snapshot();
  const auto pages=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes});
  const detail::IndexedVolumeView source(pages,pages.read(1));
  const auto incumbent=[&](const auto& files,std::string_view prefix) {
    std::uint64_t stored=0;
    for(std::size_t i=0;i<files.size();++i) {
      const auto token=source.content_at({source.resolve(std::string(prefix)+std::to_string(i)).inode,0});
      require(token && token->stored_payload_bytes,"candidate pricing missed the checked record size");
      stored+=token->stored_payload_bytes;
    }
    return stored;
  };
  require(incumbent(extensive,"extensive-")>incumbent(compact,"compact-"),
      "fixture's three-member group needs greater recoverable bytes than the five-member group");
  NativeGroupMaintenance groups(*f.session);
  NativeMaintenanceProgress first;
  for(unsigned i=0;i<1200 && !first.published_groups;++i) {
    first=f.step(groups);
    require(first.phase!=Phase::failed,"candidate ordering failed");
  }
  require(first.published_groups==1 && first.candidate_yield_observations>0 &&
      f.session->snapshot().shared_base_info().members==extensive.size(),
      "candidate ordering did not prioritize the higher-byte group");
  const auto settled=f.finish(groups);
  require(settled.published_groups>=2 && settled.candidate_yield_observations>first.candidate_yield_observations,
      "candidate learning displaced the smaller group");
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  const auto after=NativeFilesystemSnapshot::open_image(f.image,storage);
  for(const auto* snapshot:{&before,&after}) {
    snapshot->verify_all();
    for(std::size_t i=0;i<compact.size();++i)
      require(snapshot->read("compact-"+std::to_string(i),0,kNativeExtentBytes)==compact[i],"compact family changed");
    for(std::size_t i=0;i<extensive.size();++i)
      require(snapshot->read("extensive-"+std::to_string(i),0,kNativeExtentBytes)==extensive[i],"extensive family changed");
  }
  std::cout<<"candidate_yield_orders_verified incumbent_bytes="<<incumbent(extensive,"extensive-")
      <<" first_members="<<extensive.size()<<" observations="<<settled.candidate_yield_observations<<'\n';
}

void indexed_section_reference_reuse() {
  {
    const auto base=data(kNativeExtentBytes,10609);
    constexpr std::size_t displacement=3;
    constexpr auto frame_bytes=detail::kNativeGroupCopyMinimumBytes+4+displacement;
    auto member=base;
    std::rotate(member.begin(),member.begin()+displacement,member.end());
    const detail::NativeGroupAnchorIndex index(base);
    const auto frame=index.encode(member,base,detail::kNativeGroupBaseBit+1,1,frame_bytes+1);
    require(frame && frame->size()==frame_bytes &&
        detail::decode_native_group_member(*frame,base,detail::NativeGroupMethod::anchor_copies)==member,
        "Indexed anchor lost the matching prefix before its first seed");
    require(!index.encode(member,base,detail::kNativeGroupBaseBit+1,1,frame_bytes),
        "An extended anchor exceeded its exclusive competing frame size");
  }
  constexpr unsigned count=8;
  constexpr auto section=kNativeExtentBytes/count;
  const StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  Fixture f(4096,0,true,raw);
  const auto common=data(kNativeExtentBytes,10609);
  std::vector<Bytes> originals;
  originals.reserve(count);
  for(unsigned i=0;i<count;++i) {
    auto bytes=common;
    const auto replacement=data(section,1777+181*i);
    std::ranges::copy(replacement,bytes.begin()+i*section);
    put(*f.session,"f"+std::to_string(i),bytes);
    originals.push_back(std::move(bytes));
  }
  auto added=common;
  added[555]^=std::byte{0x25};
  {
    NativeGroupMaintenance controller(*f.session);
    const auto initial=f.finish(controller);
    const auto grouped=f.session->snapshot().shared_base_info();
    require(initial.section_reference_groups==1 && grouped.bases==1 && grouped.members==count,
        "expected a protected assembled base for the initial related files");
    put(*f.session,"first-extension",common);
    const auto extended=f.finish(controller);
    const auto live=f.session->snapshot().shared_base_info();
    require(extended.published_groups==initial.published_groups+1 && live.bases==1 && live.members==count+1,
        "running scan failed to extend its assembled base");
  }
  const auto removed=f.session->open("f0",{true,true,true});
  f.session->set_delete(removed,true);
  f.session->cleanup(removed,true);
  f.session->close(removed);
  for(unsigned tick=0;tick<32 && f.session->retirement_pending();++tick)
    (void)f.session->reclaim_retired_inode();
  require(!f.session->retirement_pending(),"retired witness remained in the test index");
  const auto resolver=[&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
  f.session.reset();
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolver,raw));
  put(*f.session,"reopened-extension",added);
  const auto footprint=[&](const NativeFilesystemSnapshot& source,unsigned target) {
    auto copy=ram(4096);
    (void)NativeFilesystemWriter::compact(source,copy,id(target),raw);
    const auto reopened=NativeFilesystemSnapshot::open_image(copy,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    reopened.verify_all();
    return copy->extent();
  };
  f.session.reset();
  const auto before=footprint(NativeVolumeHeadView::open(f.head,id(90),resolver).filesystem(),2);
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolver,raw));
  NativeMaintenanceProgress extended;
  {
    NativeGroupMaintenance resumed(*f.session);
    extended=f.finish(resumed);
  }
  f.session.reset();
  const auto verified=NativeVolumeHeadView::open(f.head,id(90),resolver);
  const auto& snapshot=verified.filesystem();
  snapshot.verify_all();
  const auto grouped=snapshot.shared_base_info();
  require(extended.published_groups==1 && !extended.section_reference_groups &&
      grouped.bases==1 && grouped.members==count+1,"restart did not reuse the protected base through a surviving file");
  for(unsigned i=1;i<count;++i)
    require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==originals[i],"related file changed after reuse");
  require(snapshot.read("first-extension",0,kNativeExtentBytes)==common &&
      snapshot.read("reopened-extension",0,kNativeExtentBytes)==added,"added file changed after reuse");
  const auto after=footprint(snapshot,3);
  require(after<before,"reusing an assembled base did not save occupied bytes");
  std::cout<<"assembled_base_reuse groups="<<grouped.bases<<" members="<<grouped.members
      <<" before_compacted_bytes="<<before<<" after_compacted_bytes="<<after
      <<" removed_witness=true reopened=true independent_cpu_readback=true\n";
}

constexpr unsigned prefix_family_count=6;
std::vector<Bytes> prefix_family(const Bytes& base=data(kNativeExtentBytes,3819),unsigned count=prefix_family_count) {
  std::vector<Bytes> originals{base};
  for(unsigned member=1;member<count;++member)
    anchor_search_fixture::apply_prefix_revision(originals.emplace_back(base),base,member);
  return originals;
}

void indexed_assembled_prefix(bool subset=false,bool require_alternate=true) {
  if(!store_zstd_available())return;
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true};
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  constexpr std::size_t count=8,section=kNativeExtentBytes/count,token=8,words=section/token;
  const auto common=data(kNativeExtentBytes,1723);
  const auto name=[](std::size_t file){return "revision-"+std::to_string(file);};
  Fixture f(4096,0,true,policy);
  std::array<Bytes,count> files;
  for(std::size_t file=0;file<files.size();++file) {
    auto& revision=files[file];
    revision=common;
    const auto pool=(file+1)%count*section;
    for(std::size_t word=0;word<words;++word) {
      // Each revision replaces a different section with shuffled short tokens
      // from the common data. The sampled reference may omit a whole section.
      const auto from=(word*(501+2*file)+71*file)%words;
      std::copy_n(common.begin()+pool+from*token,token,revision.begin()+file*section+word*token);
    }
    put(*f.session,name(file),revision);
  }
  const auto unrelated=subset?data(kNativeExtentBytes,87931):Bytes{};
  if(subset)put(*f.session,"unrelated",unrelated);
  f.session.reset();
  const auto pinned=NativeFilesystemSnapshot::open_image(f.image,storage);
  bool assembled=false;
  std::uint64_t prefixed=0;
  if(subset) {
    const auto frozen=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes});
    auto writer=PagedObjectStoreWriter::resume(f.image,id(1),frozen.info().generation,{kStoreMaxPhysicalBytes},policy);
    const auto source=writer.snapshot();
    const detail::IndexedVolumeView view(source,source.read(1));
    auto root=view.root();
    std::array<NativeExtentSelection,count+1> members;
    for(std::size_t file=0;file<count;++file)members[file]={view.resolve(name(file)).inode,0};
    members.back()={view.resolve("unrelated").inode,0};
    const auto outlier=view.content_at(members.back());
    require(outlier.has_value(),"subset fixture lost its unrelated extent");
    detail::IndexedSharedBasePreparation work(source,root,members.front(),members,{},true,false);
    work.admit_variants(true,true,true,true);
    require(!work.advance({},nullptr),"mixed candidate did not enter encoding");
    std::weak_ptr<const void> window;
    for(std::size_t peer=1;peer<members.size();++peer)
      require(work.stage_search(members.size()-1,window,NativeSharedBaseSearchPurpose::section_comparison),
          "mixed candidate did not stage its checked inputs");
    bool done=false;
    for(std::size_t step=0;step<8*members.size() && !done;++step)done=work.advance({},nullptr);
    require(done,"mixed candidate did not complete bounded refinement");
    const auto result=work.finish(writer,source,root);
    require(result.applied && result.members==count && result.skipped_objects==std::vector{outlier->object} &&
        result.reference.inode!=members.back().inode,"mixed candidate failed to retain exactly its related subset");
    const auto committed=writer.snapshot();
    const detail::IndexedVolumeView selected(committed,committed.read(1));
    const auto unchanged=selected.content_at(members.back());
    require(unchanged && unchanged->object==outlier->object && unchanged->revision==outlier->revision &&
        !unchanged->grouped,"refinement rewrote or attached the rejected extent");
    assembled=result.section_reference;
    prefixed=result.prefixed_zstd_members;
  } else {
    const auto resolve=[&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
    f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
    NativeGroupMaintenance maintenance(*f.session);
    const auto progress=f.finish(maintenance);
    assembled=progress.section_reference_groups==1;
    prefixed=progress.prefixed_zstd_members;
  }
  require(!require_alternate || (assembled && prefixed),
      "eligible group did not select Zstandard against its assembled reference");
  f.session.reset();
  const auto current=NativeFilesystemSnapshot::open_image(f.image,storage);
  const auto group=current.shared_base_info();
  require(group.bases==1 && group.members==files.size(),"assembled prefixes lost or duplicated a group member");
  auto target=ram(4096);
  (void)NativeFilesystemWriter::compact(current,target,id(3),policy);
  const auto settled=NativeFilesystemSnapshot::open_image(target,storage);
  for(const auto* reader:{&pinned,&current,&settled}) {
    reader->verify_all();
    if(subset)require(reader->read("unrelated",0,kNativeExtentBytes)==unrelated,"refinement changed the rejected member");
    for(std::size_t file=0;file<files.size();++file) {
      require(reader->read(name(file),0,kNativeExtentBytes)==files[file],"assembled prefix changed a revision");
      const auto offset=file?file*section-8:0;
      const auto expected=std::span(files[file]).subspan(offset,32);
      require(std::ranges::equal(reader->read(name(file),offset,checked_read_size(expected.size())),expected),
          "assembled prefix changed a small CPU range");
    }
  }
  std::cout<<"assembled_prefix_members="<<prefixed<<" assembled="<<assembled<<" skipped_outlier="<<subset
      <<" image_bytes="<<target->extent()<<" selector_bytes="<<f.head->extent()
      <<" independent_cpu_readback=1 pinned_exact=1\n";
}

void indexed_prefix_bank_boundary() {
  if(!store_zstd_available())return;
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true};
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  constexpr std::uint32_t unit=65536;
  constexpr std::size_t start=kNativeExtentBytes/4,token=8,tokens=8192/token;
  const auto base=data(kNativeExtentBytes,3819);
  std::array<Bytes,3> files{base,base,base};
  for(std::size_t file=1;file<files.size();++file) {
    for(std::size_t at=0;at<tokens;++at) {
      const auto from=(at*(2*file+7)+19*file)%tokens;
      std::copy_n(base.begin()+start+from*token,token,files[file].begin()+start+at*token);
    }
  }
  const auto unrelated=data(49152,77);
  const auto name=[](std::size_t file){return "f"+std::to_string(file);};
  Fixture f(unit,0,true,policy);
  for(std::size_t file=0;file<files.size();++file)put(*f.session,name(file),files[file]);
  put(*f.session,"incumbent",unrelated);
  const auto prior=f.session->snapshot();
  NativeMaintenanceProgress progress;
  {
    NativeGroupMaintenance maintenance(*f.session);
    progress=f.finish(maintenance);
  }
  f.session.reset();
  auto target=ram(unit);
  const auto source=NativeFilesystemSnapshot::open_image(f.image,storage);
  (void)NativeFilesystemWriter::compact(source,target,id(3),policy);
  const auto settled=NativeFilesystemSnapshot::open_image(target,storage);
  // The ordinary grouped frames occupy a fifth pair of banks on this image.
  require(progress.published_groups==1 && progress.prefixed_zstd_members==2 && target->extent()==8ULL*unit,
      "New prefixes did not release a pair of 64 KiB allocation banks");
  for(const auto* snapshot:{&prior,&settled}) {
    snapshot->verify_all();
    for(std::size_t file=0;file<files.size();++file)
      require(snapshot->read(name(file),0,kNativeExtentBytes)==files[file],"Prefix bank comparison changed file bytes");
    require(snapshot->read("incumbent",0,checked_read_size(unrelated.size()))==unrelated,"Prefix comparison changed the unrelated file");
  }
  std::cout<<"prefix_bank settled="<<target->extent()<<" selector="<<f.head->extent()
      <<" prefixes="<<progress.prefixed_zstd_members<<" cpu_exact=1 retained_snapshot_exact=1\n";
}

void indexed_relocation_reuses_samples() {
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,false};
  constexpr unsigned count=12;
  const auto name=[](unsigned file){return "relocated-"+std::to_string(file);};
  Fixture f(4096,0,true,policy);
  for(unsigned file=0;file<count;++file)put(*f.session,name(file),data(kNativeExtentBytes,4117+file));
  NativeGroupMaintenance maintenance(*f.session);
  const auto initial=f.finish(maintenance);
  require(initial.sampled_extents==count && !initial.published_groups,"Independent relocation sample set");
  const auto retained=f.session->snapshot();

  auto target=ram(4096);
  require(f.session->begin_idle_compaction(target,id(22),PagedRewriteMode::reconcile_foreground),
      "Could not start indexed relocation");
  using Recompression=NativeFileSession::RecompressionProgress;
  auto phase=Recompression::copying;
  for(unsigned steps=0;steps<1024 && phase==Recompression::copying;++steps)phase=f.session->advance_recompression();
  require(phase==Recompression::ready && f.session->publish_idle_recompression().has_value(),
      "Verified relocation did not publish");

  const auto changed=data(kNativeExtentBytes,8293);
  auto handle=f.session->open(name(0),{true,true,false});
  f.session->write(handle,0,changed);
  f.session->cleanup(handle,false);f.session->close(handle);

  const auto reads=target->read_bytes;
  const auto settled=f.finish(maintenance);
  const auto sampled=settled.sampled_extents-initial.sampled_extents,reused=settled.reused_features-initial.reused_features;
  std::cout<<"relocated_samples new="<<sampled<<" reused="<<reused<<" backing_read_bytes="<<target->read_bytes-reads<<'\n';
  require(sampled==1 && reused==count-1 && !settled.published_groups,
      "Relocation did not reuse exactly the unchanged samples");
  const auto active=f.session->snapshot();
  retained.verify_all();active.verify_all();
  for(unsigned file=0;file<count;++file) {
    const auto original=data(kNativeExtentBytes,4117+file);
    require(retained.read(name(file),0,checked_read_size(original.size()))==original &&
        active.read(name(file),0,checked_read_size(original.size()))==(file?original:changed),"Relocation sample reuse changed file bytes");
  }
}

void indexed_prefixed_reference(std::span<const unsigned> failure_modes) {
  using Method=detail::NativeGroupMethod;
  constexpr auto count=prefix_family_count;
  const auto originals=prefix_family();
  const auto& base=originals.front();
  const auto frame=detail::encode_native_group_prefix(originals[1],base,detail::kNativeGroupBaseBit+1,1,kNativeExtentBytes);
  if(!store_zstd_available()) {
    require(!frame,"codec-free build encoded a Zstandard prefix");
    return;
  }
  require(frame && detail::decode_native_group_member(*frame,base,Method::prefixed_zstd)==originals[1],
      "prefixed member did not round-trip");
  rejects([&]{(void)detail::decode_native_group_member(*frame,base,Method::sparse_xor);},"old wire profile accepted a prefixed member");
  rejects([&]{(void)detail::decode_native_group_member(*frame,originals[2],Method::prefixed_zstd);},"incorrect prefix identity was accepted");
  auto damaged=*frame;
  damaged.back()^=std::byte{1};
  rejects([&]{(void)detail::decode_native_group_member(damaged,base,Method::prefixed_zstd);},"damaged prefixed member was returned");
  auto padded=*frame;
  padded.push_back(std::byte{0});
  const auto payload=padded.size()-detail::kNativeGroupMemberHeaderBytes;
  for(unsigned i=0;i<4;++i)padded[100+i]=static_cast<std::byte>(payload>>(8*i));
  rejects([&]{(void)detail::parse_native_group_member(padded,Method::prefixed_zstd);},"prefixed member accepted trailing bytes");

  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true};
  Fixture f(4096,0,true,policy);
  for(unsigned i=0;i<count;++i)put(*f.session,"f"+std::to_string(i),originals[i]);
  const auto verify=[&](const NativeFilesystemSnapshot& snapshot) {
    snapshot.verify_all();
    for(unsigned i=0;i<count;++i)
      require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==originals[i],"prefixed group changed an acknowledged extent");
  };
  const auto compacted=[&](const auto& source,unsigned number) {
    auto image=ram(4096);
    (void)NativeFilesystemWriter::compact(source,image,id(number),policy);
    const auto verified=NativeFilesystemSnapshot::open_image(image,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    verified.verify_all();
    return image->extent();
  };
  const auto resolve=[&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
  f.session.reset();
  const auto before=compacted(NativeVolumeHeadView::open(f.head,id(90),resolve).filesystem(),2);
  const auto head_bytes=f.head->stable,image_bytes=f.image->stable;
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  NativeGroupMaintenance maintenance(*f.session);
  const auto calls=f.image->calls;
  const auto progress=f.finish(maintenance);
  const auto operations=f.image->calls-calls;
  maintenance.cancel();
  f.session.reset();
  const auto reopened=NativeVolumeHeadView::open(f.head,id(90),resolve);
  const auto& selected=reopened.filesystem();
  verify(selected);
  const auto after=compacted(selected,3);
  require(progress.prefixed_zstd_members>0 && progress.published_groups==1 &&
      selected.shared_base_info().members==count && after<before,
      "normal grouped preparation did not select the smaller prefixed candidate");

  unsigned previous=0,complete=0;
  for(auto mode:failure_modes)for(std::size_t cut=0;cut<operations;++cut) {
    auto head=image(head_bytes,4096),backing=image(image_bytes,4096);
    Fixture attempt(head,backing,policy);
    NativeGroupMaintenance pending(*attempt.session);
    backing->failure=mode;backing->fail_at=backing->calls+cut;
    for(unsigned step=0;step<1000 && pending.pending();++step)(void)attempt.step(pending);
    require(pending.progress().phase==Phase::failed && attempt.session->poisoned(),
        "interrupted prefixed publication left a writable owner");
    const auto recovered=NativeFilesystemSnapshot::open_image(image(backing->stable,4096),
        {NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    verify(recovered);
    const auto members=recovered.shared_base_info().members;
    if(members==0)++previous;
    else if(members==count)++complete;
    else throw std::runtime_error("interrupted prefix transaction exposed an incomplete group");
  }
  if(!failure_modes.empty())
    require(previous && complete && previous+complete==operations*failure_modes.size(),
        "prefixed publication did not exercise every cut and both atomic outcomes");
  faults+=previous+complete;

  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  const auto witness=f.session->open("f0",{true,true,true});
  f.session->set_delete(witness,true);f.session->cleanup(witness,true);f.session->close(witness);
  const auto surviving=f.session->snapshot();
  surviving.verify_all();
  require(surviving.shared_base_info().bases==1 && surviving.shared_base_info().members==count-1,
      "removing a file released a still-referenced Zstandard prefix");
  for(unsigned i=1;i<count;++i)
    require(surviving.read("f"+std::to_string(i),0,kNativeExtentBytes)==originals[i],"prefixed survivor changed");
  std::cout<<"indexed_prefixed_members="<<progress.prefixed_zstd_members
      <<" before_compacted_bytes="<<before<<" after_compacted_bytes="<<after<<" cpu_readback=true"
      <<" cuts="<<previous+complete<<" previous="<<previous<<" complete="<<complete<<"\n";
}

void indexed_prefix_extension(bool verify_improvement,const char* corpus=nullptr) {
  if(!store_zstd_available())return;
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true};
  auto seed=data(kNativeExtentBytes,3819);
  if(corpus) {
    const auto input=ReadOnlyFile::open(corpus);
    require(input.size()>=seed.size(),"Public prefix input needs one full extent");
    input.read_exact_at(0,seed.data(),seed.size());
  }
  const auto originals=prefix_family(seed,prefix_family_count+1);
  Fixture f(4096,0,true,policy);
  const auto name=[](unsigned file){return "f"+std::to_string(file);};
  for(unsigned i=0;i<prefix_family_count;++i)put(*f.session,name(i),originals[i]);
  NativeMaintenanceProgress initial;
  {
    NativeGroupMaintenance seed_groups(*f.session);
    initial=f.finish(seed_groups);
    const auto initial_groups=f.session->snapshot().shared_base_info();
    require(initial_groups.bases==1 && initial_groups.members==prefix_family_count,
        "The initial prefix family did not use one protected base");
  }

  const auto first_base=[&] {
    const auto pages=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes});
    const detail::IndexedVolumeView source(pages,pages.read(1));
    const auto sample=source.sample_content({source.resolve(name(0)).inode,0},
        detail::IndexedContentLookup::published_reference,{});
    require(sample.has_value(),"The original group lost its witness");
    require(sample->payload==originals.front() && sample->token.grouped,
        "The original group lost its linked base");
    const auto record=pages.read(sample->token.object);
    const auto reference=detail::read_native_group_header(
        std::span(record).subspan(detail::kIndexedExtentHeaderBytes),detail::NativeGroupMethod::prefixed_zstd);
    return std::pair{reference.base_id,reference.base_generation};
  };
  const auto original_base=first_base();
  put(*f.session,name(prefix_family_count),originals.back());
  const auto compacted=[&](const auto& source,unsigned number) {
    auto target=ram(4096);
    (void)NativeFilesystemWriter::compact(source,target,id(number),policy);
    const auto checked=NativeFilesystemSnapshot::open_image(target,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    checked.verify_all();
    for(unsigned i=0;i<originals.size();++i)
      require(checked.read(name(i),0,kNativeExtentBytes)==originals[i],"Prefix extension changed acknowledged data");
    return target->extent();
  };
  f.session.reset();
  const auto resolve=[&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
  const auto before=compacted(NativeVolumeHeadView::open(f.head,id(90),resolve).filesystem(),2);
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  NativeMaintenanceProgress extended;
  {
    NativeGroupMaintenance maintenance(*f.session);
    extended=f.finish(maintenance);
  }
  f.session.reset();
  const auto selected=NativeVolumeHeadView::open(f.head,id(90),resolve);
  selected.filesystem().verify_all();
  const auto final_groups=selected.filesystem().shared_base_info();
  const auto after=compacted(selected.filesystem(),3);
  require(final_groups.bases==1 && final_groups.members==originals.size() && after<before && first_base()==original_base,
      "The new revision did not extend the same protected base");
  const auto reused_prefixes=extended.prefixed_zstd_members;
  if(verify_improvement)require(reused_prefixes>0,"The established base did not try the smaller prefix representation");
  std::cout<<"indexed_prefix_extension public_input="<<bool(corpus)<<" bases="<<final_groups.bases
      <<" files="<<originals.size()<<" seeded_prefixes="<<initial.prefixed_zstd_members
      <<" reused_prefixes="<<reused_prefixes
      <<" before_compacted_bytes="<<before<<" after_compacted_bytes="<<after
      <<" same_base_identity=true cpu_reopen_exact=true\n";
}

void indexed_batched_prefix() {
  if(!store_zstd_available())return;
  constexpr auto count=prefix_family_count;
  constexpr StoreCompressionOptions compression{StoreCompressionMode::automatic,3,true};
  constexpr NativeMaintenancePolicy admission{};
  const auto originals=prefix_family();
  const auto name=[](unsigned file){return "f"+std::to_string(file);};

  // Find enough memory for the ordinary group before taking away the
  // additional reference and prefix scratch.
  std::uint64_t lower=0,upper=kStoreMaxTransactionBytes*16ULL;
  while(lower<upper) {
    const auto middle=lower+(upper-lower)/2;
    if(detail::maintenance_group_member_limit({middle,false},true)>=count)upper=middle;
    else lower=middle+1;
  }
  require(detail::maintenance_group_member_limit({lower,false},true)>=count,"ordinary group allowance");

  const auto trial=[&](bool advice,bool pressure) {
    Fixture f(4096,0,true,compression);
    for(unsigned file=0;file<count;++file)put(*f.session,name(file),originals[file]);
    NativeGroupMaintenance maintenance(*f.session,admission);
    NativeMaintenanceProgress progress;
    for(unsigned tick=0;tick<800 && !progress.search_batch_ready;++tick) {
      const auto observed=f.clock.next();
      progress=maintenance.advance(observed,f.clock.now,{count-1,nullptr,true});
      require(progress.phase!=Phase::failed && !progress.published_groups,"prepared group published early");
    }
    const auto windows=maintenance.search_batch();
    require(windows.size()==1 && windows.front().members().size()==count-1,"missing complete advisory window");
    const std::array sizes{count-1};
    const auto plan=detail::plan_anchor_match_batch(sizes,anchor_match::max_members,
        anchor_match::device_bytes(anchor_match::max_members),count);
    detail::AnchorMatchBatchBuilder builder(42,plan);
    builder.append(1,windows.front());
    const auto batch=builder.finish();
    auto copies=detail::verify_anchor_match_records(batch.groups().front(),
        detail::cpu_anchor_match_records(batch.groups().front()));
    const NativeSharedBaseSearchReply reply{windows.front(),copies};

    unsigned preparing=0;
    bool pressure_observed=false;
    const auto barriers=f.image->calls;
    for(unsigned tick=0;tick<800 && progress.phase!=Phase::idle;++tick) {
      auto observed=f.clock.next();
      if(pressure && preparing>=count+2) {
        if(!pressure_observed)
          require(f.image->calls==barriers,"optional comparison wrote before it had a final proposal");
        pressure_observed=true;
        observed.physical_available=observed.physical_total/16+lower*admission.memory_share_divisor;
      }
      progress=maintenance.advance(observed,f.clock.now,{0,advice?&reply:nullptr,true});
      require(progress.phase!=Phase::failed && progress.deferral!=Defer::memory,"ordinary staged group lost its grant");
      if(progress.phase==Phase::preparing && progress.deferral==Defer::none)++preparing;
    }
    require(progress.phase==Phase::idle && progress.published_groups==1 &&
        (!pressure || (pressure_observed && !progress.prefixed_zstd_members)) &&
        (pressure || progress.prefixed_zstd_members>0),"staged reference selection or grant withdrawal failed");
    f.session.reset();
    const auto source=NativeFilesystemSnapshot::open_image(f.image,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    auto compact=ram(4096);
    const auto rebuilt=NativeFilesystemWriter::compact(source,compact,id(4),compression).snapshot();
    rebuilt.verify_all();
    for(unsigned file=0;file<count;++file)
      require(rebuilt.read(name(file),0,kNativeExtentBytes)==originals[file],"staged alternative changed file bytes");
    return compact->extent();
  };
  const auto advised=trial(true,false),fallback=trial(false,false),limited=trial(true,true);
  require(advised==fallback && advised<limited,"staged prefix did not save space over the ordinary admitted route");
  std::cout<<"staged_prefix_advised="<<advised<<" staged_prefix_cpu="<<fallback
      <<" ordinary_after_pressure="<<limited<<" independent_cpu_readback=true\n";
}

Bytes uneven_short_pack_file(unsigned i,unsigned pairs,std::size_t phrase_bytes=72) {
  constexpr std::size_t phrases=256;
  const bool small=i>=pairs;
  const auto dictionary=data(phrases*phrase_bytes,20151+29*(i%pairs));
  auto bytes=data((small?24:40)*1024,185311+307*i);
  for(std::size_t slot=0;slot<phrases;++slot) {
    const auto phrase=small?((627*slot+154)&(phrases-1)):slot;
    const auto from=dictionary.begin()+static_cast<std::ptrdiff_t>(phrase*phrase_bytes);
    const auto into=bytes.begin()+static_cast<std::ptrdiff_t>(slot*(bytes.size()/phrases)+3);
    std::copy_n(from,phrase_bytes,into);
  }
  bytes.back()=std::byte{0x67};
  return bytes;
}

void indexed_profitable_pack_with_floor() {
  if(!store_zstd_available())return;
  constexpr auto unit=65536U;
  constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,3,false};
  Fixture f(unit,0,true,encoding);
  const std::array originals{uneven_short_pack_file(0,1,32),uneven_short_pack_file(1,1,32)};
  put(*f.session,"a",originals[0]);
  put(*f.session,"b",originals[1]);
  NativeGroupMaintenance controller(*f.session);
  const auto progress=f.finish(controller);
  require(progress.packed_reference_groups==1 && progress.minimum_compacted_bytes_saved && !progress.pack_floor_refusals,
      "independent pack screen lost a profitable 64 KiB direct pack");
  const auto reopened=NativeFilesystemSnapshot::open_image(image(f.image->stable,unit),
      {NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
  reopened.verify_all();
  require(reopened.read("a",0,kNativeExtentBytes)==originals[0] && reopened.read("b",0,kNativeExtentBytes)==originals[1],
      "above-floor direct packing changed the acknowledged files");
  std::cout<<"independent_pack_floor_positive compacted_saved="<<progress.minimum_compacted_bytes_saved<<" cpu_exact=1\n";
}

void indexed_uneven_short_packs(bool regression) {
  if(!store_zstd_available())return;
  constexpr unsigned pairs=6,count=2*pairs;
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true};
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  std::array<Bytes,count> inputs;
  const auto path=[](unsigned i){return "uneven-"+std::to_string(i);};
  Fixture f(4096,0,true,policy);
  for(unsigned i=0;i<count;++i) {
    inputs[i]=uneven_short_pack_file(i,pairs);
    put(*f.session,path(i),inputs[i]);
  }
  const auto verify=[&](const NativeFilesystemSnapshot& snapshot) {
    snapshot.verify_all();
    for(unsigned i=0;i<count;++i)
      require(snapshot.read(path(i),0,kNativeExtentBytes)==inputs[i],"uneven short packing changed file contents");
  };
  const auto compact=[&](const NativeFilesystemSnapshot& snapshot,unsigned target) {
    auto backing=ram(4096);
    {
      const auto writer=NativeFilesystemWriter::compact(snapshot,backing,id(target),policy);
      require(writer.snapshot().identity()==id(target),"uneven short packing used an unexpected image");
    }
    verify(NativeFilesystemSnapshot::open_image(backing,storage));
    return backing->extent();
  };
  f.session.reset();
  const auto pinned=NativeFilesystemSnapshot::open_image(f.image,storage);
  const auto before=compact(pinned,2);
  const auto resolve=[&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  NativeMaintenanceProgress outcome;
  {
    NativeGroupMaintenance groups(*f.session);
    outcome=f.finish(groups);
    const auto idle_reads=f.image->read_calls,idle_writes=f.image->writes;
    const auto idle=f.step(groups);
    require(idle.phase==Phase::idle && !idle.owned_payload_bytes &&
        idle_reads==f.image->read_calls && idle_writes==f.image->writes,
        "a settled uneven packing window did more backing work");
    verify(pinned);
  }
  f.session.reset();
  const auto current=NativeFilesystemSnapshot::open_image(f.image,storage);
  const auto info=current.shared_base_info();
  const auto after=compact(current,3);
  std::cout<<"uneven_short_packing files="<<count<<" before_compacted="<<before
      <<" after_compacted="<<after<<" protected_bases="<<info.bases<<" protected_members="<<info.members
      <<" packed_groups="<<outcome.packed_reference_groups<<" attempts="<<outcome.attempted_groups
      <<" affinity_postings="<<outcome.packing_affinity_postings_examined
      <<" published="<<outcome.published_groups<<" independent_cpu_readback=1 pinned_readback=1 idle_io=0\n";
  if(regression)require(after<before && info.members==count && info.bases==pairs &&
      outcome.packed_reference_groups>=2,"packing did not match the later short files to the earlier long files");
}


std::vector<StoreObjectInfo> profile_object_records(const PagedObjectStoreSnapshot& snapshot,
    std::size_t page_size) {
  const auto count=snapshot.info().objects;
  std::vector<StoreObjectInfo> records;
  std::uint64_t after=0;
  for(;;) {
    const auto page=snapshot.list_page(after,page_size);
    if(page.empty())break;
    require(page.size()<=count-records.size(),"object accounting exceeded the declared count");
    for(const auto& record:page) {
      require(record.id>after,"object accounting did not advance to the next object");
      after=record.id;
    }
    records.insert(records.end(),page.begin(),page.end());
  }
  require(records.size()==count,"object accounting did not reach the declared count");
  return records;
}

// Hypothetical old-record charge only: the existing byte-plane decoder
// accepts the ordinary extent marker, not the shared-base marker. Preserve
// the real base and its current encoding; no alternative is written.
std::uint32_t profile_base_plane_charge(const StoreObjectInfo& record,std::span<const std::byte> base,
    std::string_view arm) {
  require(base.size()==8+kNativeExtentBytes,"base shadow requires an exact full shared payload");
  Bytes wrapped(detail::kIndexedExtentHeaderBytes+kNativeExtentBytes);
  std::memcpy(wrapped.data(),"FLTXPE01",8);
  const auto ordinal=record.id&(detail::kNativeIndexedInodeLimit-1);
  for(unsigned i=0;i<8;++i)wrapped[8+i]=static_cast<std::byte>(ordinal>>(8*i));
  std::ranges::copy(base.subspan(8),wrapped.begin()+detail::kIndexedExtentHeaderBytes);
  detail::StoreCodecEncoder encoder({StoreCompressionMode::automatic,3,true,true});
  detail::StoreCodecDecoder decoder;
  const auto trial=encoder.try_cold_encoding(wrapped,record.stored_payload_bytes);
  auto charge=record.stored_payload_bytes;
  std::uint32_t codec=0,candidate=0;
  if(trial.smaller) {
    const auto& encoded=*trial.smaller;
    codec=encoded.codec;candidate=static_cast<std::uint32_t>(encoded.payload.size());
    require(std::ranges::equal(decoder.decode(codec,encoded.payload,static_cast<std::uint32_t>(wrapped.size()),
        detail::store_codec_features(codec)),wrapped),"base shadow equivalent payload changed bytes");
    if(detail::store_codec_features(codec))charge=(std::min)(charge,candidate);
  }
  require(encoder.peak_bytes()<=detail::kStoreEncoderMemoryCap && decoder.peak_bytes()<=detail::kStoreDecoderMemoryCap,
      "base shadow exceeded existing codec allocator bounds");
  std::cout<<"base_plane_trial arm="<<arm<<" object="<<record.id<<" original="<<record.stored_payload_bytes
      <<" wrapped_bytes="<<wrapped.size()<<" candidate="<<candidate<<" codec="<<codec<<" charge="<<charge
      <<" evaluated="<<trial.evaluated<<" exact="<<bool(trial.smaller)<<'\n';
  return charge;
}

void profile_protected_layout(const std::shared_ptr<Ram>& backing,
    std::uint64_t selector_bytes,std::string_view arm,bool transforms=false,bool base_shadow=false) {
  const auto snapshot=PagedObjectStoreSnapshot::open(backing,{kStoreMaxPhysicalBytes});
  const auto info=snapshot.info();
  require(info.mirrored_payloads && info.physical_end==backing->extent(),
      "layout comparison requires a fully packed mirrored image");
  auto records=profile_object_records(snapshot,64);
  require(snapshot.rebuilt_size(records)==info.physical_end,"packed accounting does not reconcile with the image");
  std::uint64_t data_bytes=0,metadata_bytes=0;
  std::array<std::uint64_t,9> counts{},stored{};
  auto shadow_records=base_shadow?records:std::vector<StoreObjectInfo>{};
  std::uint64_t shadow_bases=0,shadow_wins=0,shadow_stored=0;
  constexpr auto domain_mask=~(detail::kNativeIndexedInodeLimit-1);
  for(std::size_t at=0;at<records.size();++at) {
    auto& record=records[at];
    const auto bytes=2ULL*record.stored_payload_bytes;
    if((record.id&domain_mask)==detail::kNativeIndexedDataObject) {
      data_bytes+=bytes;
      if(transforms || base_shadow) {
        const auto frame=snapshot.read(record.id);
        require(frame.size()>=8,"diagnostic extent record too short");
        const std::string_view magic(reinterpret_cast<const char*>(frame.data()),8);
        std::size_t bucket=0;
        if(magic=="FLTXPD01") {
          require(frame.size()>detail::kIndexedExtentHeaderBytes,"diagnostic group record too short");
          bucket=static_cast<std::size_t>(detail::read_native_group_header(
              std::span(frame).subspan(detail::kIndexedExtentHeaderBytes),detail::NativeGroupMethod::prefixed_zstd).method);
        }else if(magic=="FLTXPD02")bucket=7;
        else if(magic=="FLTXPA01")bucket=8;
        else require(magic=="FLTXPE01","unknown diagnostic data record");
        require(bucket<counts.size(),"unknown diagnostic group method");
        ++counts[bucket];stored[bucket]+=bytes;
        if(base_shadow && bucket==8) {
          ++shadow_bases;
          const auto charge=profile_base_plane_charge(record,frame,arm);
          if(charge<record.stored_payload_bytes)++shadow_wins;
          shadow_stored+=2ULL*charge;
          shadow_records[at].stored_payload_bytes=charge;
        }
      }
      record.stored_payload_bytes=0;
    } else metadata_bytes+=bytes;
  }
  require(data_bytes+metadata_bytes==info.stored_payload_bytes &&
      info.stored_payload_bytes<=info.physical_end,"protected payload totals do not reconcile");
  if(base_shadow) {
    const auto modeled=snapshot.rebuilt_size(shadow_records)+selector_bytes;
    require(modeled<=info.physical_end+selector_bytes,"base charge shadow increased protected bytes");
    std::cout<<"base_plane_shadow arm="<<arm<<" bases="<<shadow_bases<<" wins="<<shadow_wins
        <<" original_base_bytes="<<stored[8]<<" modeled_base_bytes="<<shadow_stored
        <<" actual_total="<<info.physical_end+selector_bytes<<" modeled_total="<<modeled
        <<" saved="<<info.physical_end+selector_bytes-modeled<<'\n';
  }
  const auto without_data=snapshot.rebuilt_size(records)+selector_bytes;
  for(auto& record:records)record.stored_payload_bytes=0;
  std::cout<<"protected_layout arm="<<arm<<" objects="<<info.objects
      <<" image_bytes="<<info.physical_end<<" selector_bytes="<<selector_bytes
      <<" mirrored_data_object_bytes="<<data_bytes<<" mirrored_metadata_object_bytes="<<metadata_bytes
      <<" record_index_and_padding_bytes="<<info.physical_end-info.stored_payload_bytes
      <<" zero_data_layout_bytes="<<without_data
      <<" zero_payload_layout_bytes="<<snapshot.rebuilt_size(records)+selector_bytes<<'\n';
  if(transforms) {
    constexpr std::array<std::string_view,9> names{"ordinary","aligned","anchor","xor","delta","sparse_xor","prefix","slice","base"};
    for(std::size_t i=0;i<counts.size();++i)if(counts[i])
      std::cout<<"numeric_records arm="<<arm<<" method="<<names[i]<<" objects="<<counts[i]
          <<" mirrored_stored_bytes="<<stored[i]<<'\n';
  }
}

bool reconcile_profile_image(Fixture& volume,const std::shared_ptr<Ram>& target,unsigned identity=5) {
  using Recompression=NativeFileSession::RecompressionProgress;
  require(volume.session->begin_idle_compaction(target,id(identity),PagedRewriteMode::reconcile_foreground),
      "Could not start the ordinary cold copy");
  auto state=Recompression::copying;
  for(unsigned steps=0;steps<15000 && state==Recompression::copying;++steps)
    state=volume.session->advance_recompression();
  require(state==Recompression::ready,"Cold copy failed to settle in the public-file profile");
  return volume.session->publish_idle_recompression().has_value();
}

template<class Verify,class VerifyRanges>
void profile_group_seal(Fixture& f,NativeHybridControls controls,std::string_view arm,
    const Verify& verify,const VerifyRanges& verify_ranges) {
  const auto report_arm=[arm] {
    if(arm.empty())std::cout<<"grouped_seal";
    else std::cout<<"named_merge_seal arm="<<arm;
  };
  const auto unit=f.image->failure_unit;
  auto workspace=ram(unit),base=ram(unit),tail=ram(unit);
  const auto retained=f.session->snapshot();
  const auto group=retained.shared_base_info();
  const auto selected=f.session->volume_info().selection;
  const auto mirror=f.image->extent()+f.head->extent();
  auto stage=NativeHybridBacking::prepare(*f.session,workspace,base,tail,id(8),
      kStoreMaxPhysicalBytes,kStoreMaxPhysicalBytes,{StoreCompressionMode::automatic,3,true},controls);
  try {
    for(std::uint64_t turn=0;stage.phase()!=NativeHybridBacking::BuildPhase::ready;++turn) {
      require(turn<1024+f.image->extent()/32,"grouped seal exceeded the declared profile work");
      (void)stage.advance(*f.session);
    }
  }catch(const std::runtime_error& error) {
    if(std::string_view(error.what())!="hybrid base and tail do not reduce the protected footprint")throw;
  }
  if(stage.phase()!=NativeHybridBacking::BuildPhase::ready) {
    require(!workspace->write_bytes && !base->write_bytes && !tail->write_bytes &&
        f.session->volume_info().selection==selected,"declined grouped seal touched staging or selection");
    verify(retained);
    report_arm();
    std::cout<<" mirror_bytes="<<mirror<<" settled_bytes="<<mirror
        <<" members="<<group.members<<" bases="<<group.bases<<" selected=0 declined_before_staging=1 cpu_exact=1\n";
  }else {
    std::shared_ptr<NativeHybridBacking> sealed;
    const auto before=f.head->write_bytes;
    if(!stage.publish(*f.session,sealed)) {
      const auto candidate=base->extent()+tail->extent()+f.head->extent();
      require(!sealed && candidate>=mirror && f.session->volume_info().selection==selected &&
          f.head->write_bytes==before,"declined grouped seal changed the selected image or selector");
      verify(retained);
      verify_ranges(retained);
      report_arm();
      std::cout<<" mirror_bytes="<<mirror<<" settled_bytes="<<mirror<<" candidate_bytes="<<candidate
          <<" workspace_write_bytes="<<workspace->write_bytes
          <<" backing_write_bytes="<<base->write_bytes+tail->write_bytes
          <<" members="<<group.members<<" bases="<<group.bases
          <<" selected=0 declined_before_staging=0 cpu_exact=1\n";
      return;
    }
    require(sealed!=nullptr,"selected grouped seal lost its checked backing");
    require(f.session->volume_info().selection.parent_identity==selected.image_identity,
        "grouped seal lost its selected source provenance");
    auto copied_base=image(base->stable,unit),copied_tail=image(tail->stable,unit);
    const auto reopened=NativeHybridBacking::open(copied_base,copied_tail,id(8),
        kStoreMaxPhysicalBytes,kStoreMaxPhysicalBytes);
    const auto view=NativeVolumeHeadView::open(image(f.head->stable,f.head->failure_unit),id(90),
        [&](const auto& identity)->std::shared_ptr<StoreByteIo>{return identity==id(8)?reopened:nullptr;});
    const auto& recovered=view.filesystem();
    require(recovered.shared_base_info().members==group.members && recovered.shared_base_info().bases==group.bases,
        "sealed placement changed a retained group");
    const auto initial_reads=copied_base->read_bytes+copied_tail->read_bytes;
    verify_ranges(recovered);
    const auto sampled_reads=copied_base->read_bytes+copied_tail->read_bytes-initial_reads;
    verify(recovered);
    verify(retained);
    require(reopened->occupied()==base->extent()+tail->extent(),"missing grouped seal occupancy");
    report_arm();
    std::cout<<" mirror_bytes="<<mirror<<" settled_bytes="<<reopened->occupied()+f.head->extent()
        <<" base_bytes="<<base->extent()<<" tail_bytes="<<tail->extent()<<" selector_bytes="<<f.head->extent()
        <<" workspace_write_bytes="<<workspace->write_bytes
        <<" backing_write_bytes="<<base->write_bytes+tail->write_bytes+f.head->write_bytes-before
        <<" sampled_range_read_bytes="<<sampled_reads<<" members="<<group.members<<" bases="<<group.bases
        <<" selected=1 cpu_exact=1\n";
  }
}

std::uint64_t profile_similarity_packing(std::span<const Bytes> inputs,std::size_t expected_members=0,
    bool compare_reencoding=false,NativeIndexedDataLayout layout=NativeIndexedDataLayout::extents,
    NativeVolumeHeadLayout head_layout=NativeVolumeHeadLayout::legacy,
    PagedStoreBankLayout image_layout=PagedStoreBankLayout::shared,bool byte_planes=false,
    std::optional<NativeHybridControls> seal_controls={},bool fragment_nominations=false,
    const native_fixture::NamedCorpusFixture* named=nullptr,std::uint32_t unit=4096,bool transforms=false,bool base_shadow=false,std::optional<bool> ordinal_policy={},bool read_traces=false) {
  if(!store_zstd_available())return 0;
  const StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true,byte_planes};
  NativeMaintenancePolicy maintenance;
  maintenance.fragment_nominations=fragment_nominations;
  maintenance.ordinal_lane_nominations=ordinal_policy.value_or(false);
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  const auto name=[named](std::size_t i){return named?named->files()[i].path:"pack-profile-"+std::to_string(i);};
  Fixture f(unit,0,true,policy,layout,head_layout,image_layout);
  if(named) {
    for(const auto& directory:named->directories())f.session->create_entry(directory,true);
  }
  std::uint64_t input_bytes=0;
  constexpr std::size_t write_bytes=1024*1024;
  for(std::size_t i=0;i<inputs.size();++i) {
    const auto path=name(i);
    const auto bytes=std::span(inputs[i]);
    f.session->create_entry(path);
    auto handle=f.session->open(path,{true,true,false});
    for(std::size_t offset=0;offset<bytes.size();offset+=write_bytes)
      f.session->write(handle,offset,bytes.subspan(offset,(std::min)(write_bytes,bytes.size()-offset)));
    f.session->cleanup(handle,false);
    f.session->close(handle);
    input_bytes+=bytes.size();
  }
  const auto ingested_bytes=f.image->extent();

  const auto verify=[&](const NativeFilesystemSnapshot& snapshot) {
    snapshot.verify_all();
    for(std::size_t i=0;i<inputs.size();++i) {
      const auto path=name(i);
      require(snapshot.stat(path).logical_bytes==inputs[i].size() &&
          snapshot.read(path,0,checked_read_size(inputs[i].size()))==inputs[i],"similarity packing changed file bytes");
    }
  };
  const auto check_image=[&](const std::shared_ptr<Ram>& backing) {
    const auto reader=NativeFilesystemSnapshot::open_image(backing,storage);
    const auto read_start=backing->read_bytes;
    for(std::size_t i=0;i<inputs.size();++i) {
      const auto length=(std::min)(std::size_t{128},inputs[i].size());
      const auto offset=(inputs[i].size()-length)/2;
      require(reader.read(name(i),offset,checked_read_size(length))==Bytes(inputs[i].begin()+offset,inputs[i].begin()+offset+length),
          "short CPU range changed after packing");
    }
    const auto small_reads=backing->read_bytes-read_start;
    verify(reader);
    return std::pair{backing->extent(),small_reads};
  };
  const auto settled_image=[&](const NativeFilesystemSnapshot& source,unsigned target,
      std::string_view arm,int reencode_level=0) {
    auto backing=ram(unit);
    if(reencode_level)
      (void)NativeFilesystemWriter::recompress(source,backing,id(target),
          {StoreCompressionMode::automatic,reencode_level,true});
    else (void)NativeFilesystemWriter::compact(source,backing,id(target),policy);
    const auto result=check_image(backing);
    if(compare_reencoding)profile_protected_layout(backing,f.head->extent(),arm,transforms,base_shadow);
    return result;
  };
  const auto cold_copy=[&](Fixture& volume,std::string_view order) {
    auto target=ram(unit);
    const auto retained=volume.session->snapshot();
    const auto reads=volume.image->read_bytes;
    const bool selected=reconcile_profile_image(volume,target);
    const auto source_reads=volume.image->read_bytes-reads;
    const auto [bytes,range_bytes]=check_image(target);
    verify(retained);
    profile_protected_layout(target,volume.head->extent(),order,transforms,base_shadow);
    std::cout<<"cold_order arm="<<order<<" settled="<<bytes<<" selector="<<volume.head->extent()
        <<" source_read_bytes="<<source_reads<<" target_write_bytes="<<target->write_bytes
        <<" range_read_bytes="<<range_bytes<<" selected="<<selected<<" cpu_exact=1\n";
    if(read_traces) {
      require(selected,"read trace requires selected cold image");
      profile_numerical_reads(*target,inputs,name,order,policy);
    }
    if(selected)volume.image=std::move(target);
  };

  const auto finish_groups=[&](Fixture& volume,NativeGroupMaintenance& groups,std::string_view arm) {
    if(!ordinal_policy)return volume.finish(groups);
    std::uint64_t peak_samples=0,peak_grant=0,peak_bytes=0;
    for(unsigned i=0;i<6000;++i) {
      const auto step=volume.step(groups);
      require(step.phase!=Phase::failed && step.ordinal_lane_retained_samples<=step.ordinal_lane_granted_samples,
          "ordinal controller failed or exceeded its observation grant");
      peak_samples=(std::max)(peak_samples,step.ordinal_lane_retained_samples);
      peak_grant=(std::max)(peak_grant,step.ordinal_lane_granted_samples);
      peak_bytes=(std::max)(peak_bytes,step.ordinal_lane_granted_bytes);
      if(step.phase==Phase::idle) {
        require(!step.ordinal_lane_retained_samples,"completed group scan retained ordinal observations");
        if(!*ordinal_policy)require(!step.ordinal_lane_samples && !step.ordinal_lane_postings &&
            !step.ordinal_lane_groups && !peak_grant,"default unexpectedly admitted ordinal hints");
        std::cout<<"ordinal_controller arm="<<arm<<" enabled="<<*ordinal_policy
            <<" samples="<<step.ordinal_lane_samples<<" postings="<<step.ordinal_lane_postings
            <<" nominations="<<step.ordinal_lane_groups<<" peak_samples="<<peak_samples
            <<" peak_grant="<<peak_grant<<" peak_granted_bytes="<<peak_bytes
            <<" published="<<step.published_groups<<" attempted="<<step.attempted_groups<<'\n';
        return step;
      }
    }
    throw std::runtime_error("ordinal group profile did not quiesce");
  };

  f.session.reset();
  const auto prior=NativeFilesystemSnapshot::open_image(f.image,storage);
  const auto before=settled_image(prior,2,"independent_preserved");
  if(compare_reencoding) {
    for(const int level:{3,9}) {
      const auto [image_bytes,range_bytes]=settled_image(prior,4,level==3?"independent_level_3":"independent_level_9",level);
      std::cout<<"independent_reencode level="<<level<<" image_bytes="<<image_bytes
          <<" selector_bytes="<<f.head->extent()<<" range_read_bytes="<<range_bytes<<" cpu_exact=1\n";
    }
    Fixture cold_first(image(f.head->stable,unit),image(f.image->stable,unit),policy);
    cold_copy(cold_first,"cold_only");
    const auto read_start=cold_first.image->read_bytes,write_start=cold_first.image->write_bytes;
    NativeMaintenanceProgress progress;
    {
      NativeGroupMaintenance groups(*cold_first.session,maintenance);
      progress=finish_groups(cold_first,groups,"cold_then_group");
    }
    const auto read_bytes=cold_first.image->read_bytes-read_start,cold_first_write_bytes=cold_first.image->write_bytes-write_start;
    cold_first.session.reset();
    const auto source=NativeFilesystemSnapshot::open_image(cold_first.image,storage);
    const auto [bytes,range_bytes]=settled_image(source,6,"cold_then_group");
    std::cout<<"cold_order arm=cold_then_group settled="<<bytes<<" selector="<<cold_first.head->extent()
        <<" source_read_bytes="<<read_bytes<<" target_write_bytes="<<cold_first_write_bytes
        <<" range_read_bytes="<<range_bytes<<" groups="<<progress.published_groups<<" cpu_exact=1\n";
  }
  const auto resolve=[&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  NativeMaintenanceProgress outcome;
  const auto before_reads=f.image->read_bytes,before_writes=f.image->write_bytes;
  const auto before_read_calls=f.image->read_calls;
  {
    NativeGroupMaintenance groups(*f.session,maintenance);
    outcome=finish_groups(f,groups,"group_only");
    const auto reads=f.image->read_calls,writes=f.image->writes;
    require(f.step(groups).phase==Phase::idle && f.image->read_calls==reads && f.image->writes==writes,
        "completed similarity packing did more backing I/O");
  }
  const auto maintenance_reads=f.image->read_bytes-before_reads,maintenance_writes=f.image->write_bytes-before_writes;
  const auto maintenance_read_calls=f.image->read_calls-before_read_calls;
  f.session.reset();
  verify(prior);
  const auto current=NativeFilesystemSnapshot::open_image(f.image,storage);
  const auto after=settled_image(current,3,"group_only");
  const auto members=current.shared_base_info().members;
  std::cout<<"similarity_packing files="<<inputs.size()<<" before_compacted="<<before.first
      <<" after_compacted="<<after.first<<" input_bytes="<<input_bytes
      <<" selector_bytes="<<f.head->extent()<<" ingested_image_bytes="<<ingested_bytes
      <<" maintained_image_bytes="<<f.image->extent()<<" before_range_read_bytes="<<before.second
      <<" after_range_read_bytes="<<after.second<<" maintenance_read_bytes="<<maintenance_reads
      <<" maintenance_read_calls="<<maintenance_read_calls
      <<" sampled_extents="<<outcome.sampled_extents<<" reused_features="<<outcome.reused_features
      <<" maintenance_write_bytes="<<maintenance_writes<<" work_ns="<<outcome.elapsed_work_ns
      <<" packed_groups="<<outcome.packed_reference_groups<<" attempts="<<outcome.attempted_groups
      <<" affinity_postings="<<outcome.packing_affinity_postings_examined
      <<" yield_observations="<<outcome.candidate_yield_observations
      <<" fragment_nominations="<<outcome.fragment_nominations
      <<" members="<<members<<" cpu_exact=1 retained_snapshot_exact=1 idle_io=0\n";
  if(compare_reencoding) {
    f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
    cold_copy(f,"group_then_cold");
  }
  if(seal_controls)
    profile_group_seal(f,*seal_controls,{},verify,[&](const NativeFilesystemSnapshot& recovered) {
      for(std::size_t i=0;i<inputs.size();++i) {
        const auto length=(std::min)(std::size_t{128},inputs[i].size());
        const auto offset=(inputs[i].size()-length)/2;
        require(recovered.read(name(i),offset,checked_read_size(length))==Bytes(inputs[i].begin()+offset,inputs[i].begin()+offset+length),
            "grouped seal changed a range");
      }
    });
  if(expected_members) {
    require(after.first<before.first && members==expected_members && outcome.packed_reference_groups,
        "similarity ranking missed the fitting short-file families");
    require(outcome.packing_similar_partners==1 && outcome.packing_postings_examined &&
        outcome.packing_postings_examined<=2*std::tuple_size_v<detail::NativePackingSketch>,
        "singleton ranking did more than its sparse retained-family lookups");
  }
  return members;
}
// Fixed synthetic binary families, not a real model/tensor corpus. All
// transforms are integer/byte operations so each host gets the same bytes.
void profile_numeric_collective(std::string_view cohort,std::uint32_t unit,bool related,bool base_shadow=false,
    std::optional<bool> ordinal_policy={},bool read_traces=false) {
  require(store_zstd_available() && (unit==4096 || unit==65536),"numeric profile needs pinned codecs and supported geometry");
  const bool training=cohort=="calibrated" || cohort=="sparse" || cohort=="quantized" || cohort=="mixed";
  require(training || ordinal_policy.has_value(),"held-out numerical profile requires an explicit policy");
  const auto inputs=training?numeric_collective_inputs(cohort,related):numeric_heldout_inputs(cohort,related);
  constexpr unsigned count=8,blocks=2;
  const bool mixed=cohort=="mixed";
  std::cout<<"numeric_collective cohort="<<cohort<<" unit="<<unit<<" related="<<related
      <<" files="<<count<<" extents_per_file="<<blocks<<" seed_version=1 cold_planes=1\n";
  // Fixed first representative per family, before automatic discovery.
  // Each successful alternative is independently decoded; this is a frame
  // diagnostic, not a physical-size estimate or a proposed product policy.
  for(unsigned i=1;i<count;++i) {
    const auto representative=mixed?4*(i/4):0U;
    if(i==representative)continue;
    for(unsigned block=0;block<blocks;++block) {
      const auto member=std::span(inputs[i]).subspan(block*kNativeExtentBytes,kNativeExtentBytes);
      const auto base=std::span(inputs[representative]).subspan(block*kNativeExtentBytes,kNativeExtentBytes);
      constexpr auto id=detail::kNativeGroupBaseBit+1;
      const auto report=[&](std::string_view name,const std::optional<Bytes>& frame) {
        if(frame)require(std::ranges::equal(detail::decode_native_group_member(*frame,base,
            detail::NativeGroupMethod::prefixed_zstd),member),"numeric diagnostic changed member");
        std::cout<<"numeric_pair file="<<i<<" block="<<block<<" method="<<name
            <<" frame_bytes="<<(frame?frame->size():0)<<" exact="<<bool(frame)<<'\n';
      };
      report("aligned",detail::encode_native_group_member(member,base,id,1));
      report("xor",detail::encode_native_group_xor(member,base,id,1,kNativeExtentBytes));
      report("sparse_xor",detail::encode_native_group_sparse_xor(member,base,id,1,kNativeExtentBytes));
      report("delta",detail::encode_native_group_delta(member,base,id,1,kNativeExtentBytes));
      report("prefix",detail::encode_native_group_prefix(member,base,id,1,kNativeExtentBytes));
    }
  }
  profile_similarity_packing(inputs,0,true,NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,
      PagedStoreBankLayout::compact,true,{},true,nullptr,unit,true,base_shadow,ordinal_policy,read_traces);
}

void profile_named_collective(const std::filesystem::path& filename,std::uint32_t unit,std::optional<bool> ordinal_policy={}) {
  require(store_zstd_available() && (unit==4096 || unit==65536),"named base shadow requires pinned codecs and supported geometry");
  const native_fixture::NamedCorpusFixture corpus(filename);
  std::vector<Bytes> inputs;
  inputs.reserve(corpus.files().size());
  for(const auto& file:corpus.files())inputs.push_back(corpus.read(file));
  std::cout<<(ordinal_policy?"named_ordinal":"named_base_plane")<<" unit="<<unit<<" files="<<inputs.size()<<'\n';
  profile_similarity_packing(inputs,0,true,NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,
      PagedStoreBankLayout::compact,true,{},true,&corpus,unit,true,!ordinal_policy,ordinal_policy);
}

void indexed_ordinal_lane_admission() {
  constexpr std::uint32_t unit=4096;
  const StoreCompressionOptions encoding=store_zstd_available()?
      StoreCompressionOptions{StoreCompressionMode::automatic,3,true}:StoreCompressionOptions{StoreCompressionMode::raw,1,false};
  Fixture f(unit,0,true,encoding,NativeIndexedDataLayout::inline_small_files,
      NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  const auto inputs=numeric_collective_inputs("quantized",true);
  for(unsigned i=0;i<inputs.size();++i)put(*f.session,"lane-"+std::to_string(i),inputs[i]);
  NativeMaintenancePolicy policy;policy.ordinal_lane_nominations=true;
  NativeGroupMaintenance controller(*f.session,policy);
  // Find one tight *ordinary-admitted* observation before retaining a
  // sample. Foreground admission prevents these probes from doing I/O.
  std::uint64_t tight=0;
  const auto read_start=f.image->read_calls,write_start=f.image->calls;
  for(unsigned i=0;i<256 && !tight;++i) {
    auto observed=f.clock.next();observed.foreground_pending=true;
    observed.physical_available=observed.physical_total/16+64*(33ULL*kNativeExtentBytes+2048ULL*i);
    const auto result=controller.advance(observed,f.clock.now);
    if(result.deferral==Defer::foreground && !result.ordinal_lane_granted_samples)tight=observed.physical_available;
    require(result.phase!=Phase::failed && !result.ordinal_lane_samples &&
        f.image->read_calls==read_start && f.image->calls==write_start,"tight ordinal grant probe did work");
  }
  require(tight,"no ordinary-admitted tight ordinal grant control");
  NativeMaintenanceProgress sampled;
  for(unsigned i=0;i<64 && !sampled.ordinal_lane_retained_samples;++i)sampled=f.step(controller);
  require(sampled.ordinal_lane_retained_samples && sampled.ordinal_lane_granted_samples>=2 &&
      sampled.ordinal_lane_retained_samples<=sampled.ordinal_lane_granted_samples,
      "ordinal sample was not admitted under its explicit grant");
  const auto samples=sampled.ordinal_lane_samples,retained=sampled.ordinal_lane_retained_samples;
  const auto reads=f.image->read_calls,writes=f.image->calls;
  auto busy=f.clock.next();busy.cpu_busy_ticks=1000;
  const auto cpu=controller.advance(busy,f.clock.now);
  require(cpu.deferral==Defer::cpu && cpu.ordinal_lane_samples==samples && cpu.ordinal_lane_retained_samples==retained,
      "busy CPU changed an ordinal observation");
  auto foreground=f.clock.next();foreground.foreground_pending=true;
  const auto pending=controller.advance(foreground,f.clock.now);
  require(pending.deferral==Defer::foreground && pending.ordinal_lane_samples==samples &&
      pending.ordinal_lane_retained_samples==retained && f.image->read_calls==reads && f.image->calls==writes,
      "busy or foreground changed an ordinal observation");
  auto continued=foreground;continued.sequence=++f.clock.sequence;continued.foreground_pending=false;continued.continued=true;
  const auto retry=controller.advance(continued,f.clock.now);
  // The existing controller can spend remaining credit on an ordinary
  // scan quantum. An optional key may be sampled only from those bytes;
  // it cannot introduce a write or an uncounted extra payload sample.
  require(retry.ordinal_lane_samples>=samples && retry.sampled_extents>=pending.sampled_extents &&
      retry.ordinal_lane_samples-samples<=retry.sampled_extents-pending.sampled_extents &&
      retry.ordinal_lane_retained_samples<=retry.ordinal_lane_granted_samples && f.image->calls==writes,
      "continued opportunity exceeded its ordinary sample or publication grant");
  const auto continued_samples=retry.ordinal_lane_samples,continued_reads=f.image->read_calls;
  auto narrowed=f.clock.next();narrowed.foreground_pending=true;narrowed.physical_available=tight;
  const auto shed=controller.advance(narrowed,f.clock.now);
  require(shed.deferral==Defer::foreground && !shed.ordinal_lane_retained_samples && !shed.ordinal_lane_granted_samples &&
      shed.ordinal_lane_samples==continued_samples && f.image->read_calls==continued_reads && f.image->calls==writes,
      "optional grant refusal retained lane hints or did provider work");
  auto low=f.clock.next();low.physical_available=1;
  const auto refused=controller.advance(low,f.clock.now);
  require(refused.deferral==Defer::memory && !refused.ordinal_lane_granted_bytes && !refused.ordinal_lane_retained_samples,
      "memory refusal retained ordinal hints");
  const auto finished=f.finish(controller);
  require(finished.ordinal_lane_groups && finished.published_groups && !finished.ordinal_lane_retained_samples,
      "re-admitted ordinal work did not settle");
  controller.cancel();
  const auto cancelled=controller.progress();
  require(!cancelled.ordinal_lane_retained_samples && !cancelled.ordinal_lane_granted_bytes,
      "cancelled ordinal controller retained its grant");
  const auto verified=NativeFilesystemSnapshot::open_image(f.image,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
  verified.verify_all();
  for(unsigned i=0;i<inputs.size();++i)require(verified.read("lane-"+std::to_string(i),0,checked_read_size(inputs[i].size()))==inputs[i],
      "ordinal pressure and reset changed input");
  std::cout<<"ordinal_admission tight_physical="<<tight<<" samples="<<finished.ordinal_lane_samples
      <<" postings="<<finished.ordinal_lane_postings<<" nominations="<<finished.ordinal_lane_groups
      <<" published="<<finished.published_groups<<" retained=0 cpu_exact=1\n";
}

void indexed_ordinal_owner_shed() {
  const StoreCompressionOptions encoding=store_zstd_available()?
      StoreCompressionOptions{StoreCompressionMode::automatic,3,true}:StoreCompressionOptions{StoreCompressionMode::raw,1,false};
  Fixture f(4096,0,true,encoding,NativeIndexedDataLayout::inline_small_files,
      NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  const auto inputs=numeric_collective_inputs("quantized",true);
  for(unsigned i=0;i<inputs.size();++i)put(*f.session,"owner-"+std::to_string(i),inputs[i]);
  NativeMaintenancePolicy policy;policy.ordinal_lane_nominations=true;
  NativeGroupMaintenance controller(*f.session,policy);
  for(unsigned i=0;i<1000 && !controller.active_group();++i)
    require(f.step(controller).phase!=Phase::failed,"could not stage ordinary group before optional owner shed");
  const auto prior=controller.progress();
  const auto members=controller.active_group_members();
  require(members>=2 && prior.ordinal_lane_retained_samples && prior.ordinal_lane_granted_bytes,
      "owner shed fixture lacks retained optional hints and active ordinary work");
  const auto reads=f.image->read_calls,writes=f.image->calls;
  controller.release_optional_discovery_hints();controller.release_optional_discovery_hints();
  const auto shed=controller.progress();
  require(controller.active_group_members()==members && shed.phase==prior.phase &&
      shed.owned_payload_bytes==prior.owned_payload_bytes && shed.attempted_groups==prior.attempted_groups &&
      shed.published_groups==prior.published_groups && !shed.ordinal_lane_retained_samples &&
      !shed.ordinal_lane_granted_bytes && f.image->read_calls==reads && f.image->calls==writes,
      "optional owner shed cancelled ordinary work or did provider I/O");
  const auto done=f.finish(controller);
  require(done.published_groups && !done.ordinal_lane_retained_samples,"ordinary group did not finish after owner shed");
  const auto verified=NativeFilesystemSnapshot::open_image(f.image,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
  verified.verify_all();
  for(unsigned i=0;i<inputs.size();++i)require(verified.read("owner-"+std::to_string(i),0,checked_read_size(inputs[i].size()))==inputs[i],
      "owner shed changed selected input");
  std::cout<<"ordinal_owner_shed active_members="<<members<<" published="<<done.published_groups
      <<" retained=0 cpu_exact=1\n";
}

void profile_short_pack_family(bool regression=false) {
  if(!store_zstd_available())return;
  constexpr std::size_t members=6;
  const auto common=data(6144,28923);
  std::array<Bytes,members> inputs;
  for(std::size_t i=0;i<members;++i) {
    auto& bytes=inputs[i];
    bytes=data(9*1024+113*i,fixture_seed(46273,307,i));
    std::copy(common.begin(),common.end(),bytes.begin()+223+149*i);
    bytes.back()=std::byte{0x82};
  }
  const auto packed=profile_similarity_packing(inputs,0,true,NativeIndexedDataLayout::extents,
      NativeVolumeHeadLayout::legacy,PagedStoreBankLayout::shared,false,NativeHybridControls::packed_descriptors);
  if(regression)require(packed==inputs.size(),"short family packing missed the fitting member");
}

void indexed_pack_family_with_distinct_matches() {
  if(!store_zstd_available())return;
  constexpr unsigned seed=37197,shared=8300;
  std::array<Bytes,3> inputs{data(18421,seed+7),data(23237,seed+11),data(18713,seed+29)};
  std::copy_n(inputs[0].begin()+211,shared,inputs[1].begin()+431);
  std::copy_n(inputs[2].begin()+317,shared,inputs[1].begin()+12007);
  std::array<detail::NativePackingSketch,3> fingerprints;
  for(std::size_t i=0;i<fingerprints.size();++i)
    (void)detail::native_group_shift_features(inputs[i],&fingerprints[i]);
  unsigned left=0,right=0,common=0;
  for(std::size_t i=0;i<fingerprints[1].size();++i) {
    const auto middle=fingerprints[1][i];
    const bool matches_left=middle && middle==fingerprints[0][i];
    const bool matches_right=middle && middle==fingerprints[2][i];
    left+=matches_left;
    right+=matches_right;
    common+=matches_left && matches_right;
  }
  require(left>=2 && right>=2 && common<2,"packing fixture lost its distinct fingerprint matches");
  const auto packed=profile_similarity_packing(inputs,0,false,NativeIndexedDataLayout::inline_small_files,
      NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  require(packed==inputs.size(),"packing stopped at the pair with distinct third-member matches");
}

void profile_shuffled_short_packs() {
  constexpr unsigned pairs=6;
  std::array<Bytes,2*pairs> inputs;
  for(unsigned i=0;i<pairs;++i) {
    inputs[i]=uneven_short_pack_file(i,pairs);
    inputs[pairs+i]=uneven_short_pack_file(pairs+(i+2)%pairs,pairs);
  }
  profile_similarity_packing(inputs);
}


void profile_cross_window_short_families(bool regression=false) {
  constexpr auto files=kNativeMaxDirtyExtents+1;
  auto related=uneven_short_pack_file(1,1);
  related.resize(23*1024);
  related.back()=std::byte{0x67};
  auto query=uneven_short_pack_file(0,1);
  std::vector<Bytes> inputs;
  inputs.reserve(files);
  inputs.push_back(std::move(related));
  inputs.push_back(data(24*1024,33211)); // The size-only lookup prefers this unrelated extent.
  for(std::size_t i=2;i+1<files;++i) {
    auto& payload=inputs.emplace_back(data(kNativeExtentBytes,fixture_seed(947320,17,i)));
    payload.back()=std::byte{0x86};
  }
  inputs.push_back(std::move(query));
  profile_similarity_packing(inputs,regression?2:0);
}

void profile_retained_short_peer() {
  constexpr std::size_t first_window=kNativeMaxDirtyExtents;
  std::vector<Bytes> inputs;
  inputs.reserve(first_window+2);
  inputs.push_back(uneven_short_pack_file(1,1));
  for(std::size_t i=1;i<first_window;++i) {
    auto& bytes=inputs.emplace_back(data(kNativeExtentBytes,fixture_seed(974113,53,i)));
    bytes.back()=std::byte{0x81};
  }
  inputs.push_back(uneven_short_pack_file(0,1));
  inputs.push_back(data(24*1024,69931));
  inputs.back().back()=std::byte{0x67};
  profile_similarity_packing(inputs,2);
}

void profile_public_packs(const std::filesystem::path& filename,bool complete_files,bool compare_reencoding=false,
    NativeIndexedDataLayout layout=NativeIndexedDataLayout::extents,
    NativeVolumeHeadLayout head_layout=NativeVolumeHeadLayout::legacy,
    PagedStoreBankLayout image_layout=PagedStoreBankLayout::shared,bool byte_planes=false,
    std::optional<NativeHybridControls> seal_controls={},
    const std::filesystem::path& second_corpus={},bool fragment_nominations=false) {
  if(!store_zstd_available()) {
    require(!complete_files,"complete-file packing profile requires Zstandard");
    return;
  }
  auto inputs=read_packed_corpus(filename,complete_files);
  if(!second_corpus.empty()) {
    auto extra=read_packed_corpus(second_corpus,complete_files);
    inputs.insert(inputs.end(),std::make_move_iterator(extra.begin()),std::make_move_iterator(extra.end()));
  }
  profile_similarity_packing(inputs,0,compare_reencoding,layout,head_layout,image_layout,byte_planes,seal_controls,
      fragment_nominations);
}

void profile_named_seal(const std::filesystem::path& filename,bool fragments,
    NativeHybridControls controls=NativeHybridControls::compact) {
  require(store_zstd_available(),"named seal profile requires Zstandard");
  const native_fixture::NamedCorpusFixture corpus(filename);
  std::vector<Bytes> inputs;
  inputs.reserve(corpus.files().size());
  for(const auto& file:corpus.files())inputs.push_back(corpus.read(file));
  profile_similarity_packing(inputs,0,true,NativeIndexedDataLayout::extents,NativeVolumeHeadLayout::legacy,
      PagedStoreBankLayout::shared,true,controls,fragments,&corpus);
}

void shifted_fragment_discovery() {
  const auto left=data(kNativeExtentBytes,39410);
  auto right=data(kNativeExtentBytes,841);
  std::copy_n(left.begin()+4195,32768,right.begin()+17357);
  detail::NativePackingSketch left_sketch,right_sketch;
  const auto left_bands=detail::native_group_shift_features(left,&left_sketch);
  const auto right_bands=detail::native_group_shift_features(right,&right_sketch);
  std::size_t matches=0;
  for(std::size_t lane=0;lane<left_sketch.size();++lane)
    matches+=left_sketch[lane] && left_sketch[lane]==right_sketch[lane];
  bool shared_band=false;
  for(std::size_t band=0;band<left_bands.size();++band)
    shared_band|=left_bands[band] && left_bands[band]==right_bands[band];
  require(matches>=2 && !shared_band,"shifted fragment fixture lost its discovery distinction");
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  constexpr StoreCompressionOptions policy{StoreCompressionMode::raw,1,false};
  const auto settled=[&](bool fragments) {
    Fixture f(4096,0,true,policy);
    put(*f.session,"left",left);
    put(*f.session,"right",right);
    NativeMaintenancePolicy settings;
    settings.fragment_nominations=fragments;
    NativeMaintenanceProgress result;
    {
      NativeGroupMaintenance maintenance(*f.session,settings);
      result=f.finish(maintenance);
    }
    require(fragments?(result.fragment_nominations && result.published_groups==1):
        (!result.fragment_nominations && !result.published_groups),"shifted fragment discovery selected wrong arm");
    f.session.reset();
    const auto current=NativeFilesystemSnapshot::open_image(f.image,storage);
    auto backing=ram(4096);
    (void)NativeFilesystemWriter::compact(current,backing,id(2),policy);
    const auto reader=NativeFilesystemSnapshot::open_image(backing,storage);
    reader.verify_all();
    require(reader.read("left",0,checked_read_size(left.size()))==left && reader.read("right",0,checked_read_size(right.size()))==right,
        "shifted fragment changed CPU recovery bytes");
    return backing->extent();
  };
  const auto ordinary=settled(false),fragments=settled(true);
  require(fragments<ordinary,"shifted fragment failed to reduce settled protected size");
  std::cout<<"shifted_fragment_control ordinary_bytes="<<ordinary<<" fragment_bytes="<<fragments
      <<" fine_minima_matches="<<matches<<" cpu_exact=1\n";
}

enum class PairOracleProfile {first_extents,tails,named,named_seal,named_packs,named_pack_portfolios,
    named_pack_opportunities};

struct PackProfileOpportunities {
  static constexpr unsigned limit=128,foreground_interval=8;
  struct Cost {
    unsigned steps=0,over_nominal=0;
    std::uint64_t wall_ns=0,max_ns=0,reads=0,image_writes=0,selector_writes=0;
  } group,copy,selection;
  Clock clock;
  unsigned slots=0,foreground_slots=0,duty_slots=0;
  std::uint64_t ready_ms=0,proved_group_savings=0;
  static constexpr std::uint64_t work_share_ppm=10000;

  template<class Operation>
  bool step(Cost& cost,const Ram& source,const Ram* target,const Ram* selector,Operation&& operation) {
    while(slots<limit) {
      const auto observation=clock.next();
      if(++slots%foreground_interval==0){++foreground_slots;continue;}
      if(observation.captured_ms<ready_ms){++duty_slots;continue;}
      const auto counters=[&] {
        return std::array{source.read_bytes+(target?target->read_bytes:0)+(selector?selector->read_bytes:0),
            source.write_bytes+(target?target->write_bytes:0),selector?selector->write_bytes:0};
      };
      const auto before=counters();
      const auto started=std::chrono::steady_clock::now();
      operation(observation);
      const auto ns=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now()-started).count());
      const auto after=counters();
      ++cost.steps;
      // A slow cooperative operation charges future opportunities before any
      // arm can do more work. This models elapsed pacing at one-percent duty.
      ready_ms=observation.captured_ms+ns/1000000+ns/work_share_ppm+(ns%work_share_ppm!=0);
      if(ns>observation.cpu_window_ms*work_share_ppm)++cost.over_nominal;
      cost.wall_ns+=ns;
      cost.max_ns=(std::max)(cost.max_ns,ns);
      cost.reads+=after[0]-before[0];
      cost.image_writes+=after[1]-before[1];
      cost.selector_writes+=after[2]-before[2];
      return true;
    }
    return false;
  }
};

void profile_indexed_pair_oracle(const std::filesystem::path& filename,
    PairOracleProfile profile=PairOracleProfile::first_extents,
    std::uint32_t unit=4096,bool memory_layout=false,std::string_view rewrite_path={},bool repeat_rewrites=false) {
  require(store_zstd_available(),"pair oracle requires Zstandard");
  const bool seal=profile==PairOracleProfile::named_seal;
  const bool opportunities=profile==PairOracleProfile::named_pack_opportunities;
  const bool portfolios=profile==PairOracleProfile::named_pack_portfolios || opportunities;
  const bool packs=profile==PairOracleProfile::named_packs || portfolios;
  const StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true,seal};
  constexpr PagedStoreLimits limits{kStoreMaxPhysicalBytes};
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};

  const bool tails=profile==PairOracleProfile::tails;
  const bool named=profile==PairOracleProfile::named || seal || packs;
  // Named pricing retains every extent and the original directory structure.
  // The other profiles compare one selected extent per eligible file.
  constexpr std::size_t file_limit=32,extent_limit=64;
  struct SampledFile {std::string path;Bytes bytes;std::size_t first_extent,extent_count;};
  std::vector<SampledFile> cohort;
  const auto layout=memory_layout?NativeIndexedDataLayout::inline_small_files:NativeIndexedDataLayout::extents;
  const auto selector=memory_layout?NativeVolumeHeadLayout::compact:NativeVolumeHeadLayout::legacy;
  const auto banks=memory_layout?PagedStoreBankLayout::compact:PagedStoreBankLayout::shared;
  Fixture volume(unit,0,true,policy,layout,selector,banks);
  if(named) {
    const native_fixture::NamedCorpusFixture corpus(filename);
    require(corpus.files().size()<=file_limit,"named pair oracle cohort exceeds 32 files");
    std::size_t extents=0;
    for(const auto& file:corpus.files()) {
      const auto count=static_cast<std::size_t>((file.bytes+kNativeExtentBytes-1)/kNativeExtentBytes);
      require(count<=extent_limit-extents,"named pair oracle cohort exceeds 64 extents");
      extents+=count;
      cohort.push_back({file.path,corpus.read(file),0,count});
    }
    for(const auto& directory:corpus.directories())volume.session->create_entry(directory,true);
  } else {
    auto files=read_packed_corpus(filename,true);
    for(auto& file:files) {
      if(tails ? file.size()<=kNativeExtentBytes || file.size()%kNativeExtentBytes==0 :
          file.size()<kNativeExtentBytes)continue;
      require(cohort.size()<file_limit,"pair oracle cohort exceeds 32 samples");
      const auto extent=tails?file.size()/kNativeExtentBytes:0;
      if(!tails)file.resize(kNativeExtentBytes);
      cohort.push_back({"oracle-"+std::to_string(cohort.size()),std::move(file),extent,1});
    }
  }
  require(cohort.size()>=2,"pair oracle cohort needs at least two samples");

  for(const auto& file:cohort) {
    const auto& path=file.path;
    const auto bytes=std::span(file.bytes);
    volume.session->create_entry(path);
    auto handle=volume.session->open(path,{true,true,false});
    constexpr std::size_t write_bytes=1024*1024;
    for(std::size_t offset=0;offset<bytes.size();offset+=write_bytes)
      volume.session->write(handle,offset,bytes.subspan(offset,(std::min)(write_bytes,bytes.size()-offset)));
    volume.session->cleanup(handle,false);
    volume.session->close(handle);
  }
  const auto verify=[&](const NativeFilesystemSnapshot& checked) {
    checked.verify_all();
    for(const auto& file:cohort) {
      require(checked.stat(file.path).logical_bytes==file.bytes.size() &&
          checked.read(file.path,0,checked_read_size(file.bytes.size()))==file.bytes,"pair oracle CPU reopen differs");
    }
  };
  const auto check_ranges=[&](const auto& read) {
    for(std::size_t i=0;i<cohort.size();++i) {
      const auto& file=cohort[i];
      const auto length=(std::min)(std::size_t{128},file.bytes.size());
      const auto offset=(file.bytes.size()-length)/2;
      require(std::ranges::equal(read(i,offset,static_cast<std::uint32_t>(length)),
          std::span(file.bytes).subspan(offset,length)),"pair oracle CPU range differs");
    }
  };
  const auto verify_ranges=[&](const NativeFilesystemSnapshot& checked) {
    check_ranges([&](std::size_t i,std::size_t offset,std::uint32_t length) {
      return checked.read(cohort[i].path,offset,length);
    });
  };
  const auto occupied=[&](const std::shared_ptr<Ram>& source) {
    auto compacted=ram(unit);
    (void)NativeFilesystemWriter::compact(NativeFilesystemSnapshot::open_image(source,storage),compacted,id(20),policy);
    const auto checked=NativeFilesystemSnapshot::open_image(compacted,storage);
    verify(checked);
    verify_ranges(checked);
    return compacted->extent()+volume.head->extent();
  };
  volume.session.reset();
  const auto trial_source=packs?image(volume.image->stable,unit):volume.image;
  const auto independent=occupied(volume.image);
  const auto ingest_write_bytes=volume.image->write_bytes;
  const auto resolve=[&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{
    return key==id(1)?volume.image:nullptr;
  };
  volume.session.emplace(NativeFileSession::resume_closed_indexed_volume(volume.head,id(90),1,resolve,policy));
  NativeMaintenanceProgress progress;
  {
    NativeGroupMaintenance groups(*volume.session);
    progress=volume.finish(groups);
  }
  volume.session.reset();
  const auto automatic=occupied(volume.image);
  const auto automatic_write_bytes=volume.image->write_bytes-ingest_write_bytes;

  const auto frozen=PagedObjectStoreSnapshot::open(trial_source,limits);
  const detail::IndexedVolumeView view(frozen,frozen.read(1));
  std::vector<std::pair<std::size_t,NativeContentToken>> peers;
  for(std::size_t i=0;i<cohort.size();++i) {
    const auto& file=cohort[i];
    const auto inode=view.resolve(file.path).inode;
    for(std::size_t j=0;j<file.extent_count;++j) {
      const auto extent=file.first_extent+j;
      const auto sample=view.sample_content({inode,extent},detail::IndexedContentLookup::published_reference,{});
      if(!sample)continue;
      const auto remaining=std::span(file.bytes).subspan(extent*kNativeExtentBytes);
      const auto expected=remaining.first((std::min)(std::size_t{kNativeExtentBytes},remaining.size()));
      require(sample->payload && sample->payload->size()==kNativeExtentBytes &&
          std::ranges::equal(std::span(*sample->payload).first(expected.size()),expected),
          "pair oracle bound to the wrong source extent");
      peers.emplace_back(i,sample->token);
    }
  }

  struct OraclePublication {
    std::shared_ptr<Ram> backing;
    std::uint64_t generation;
  };
  const auto publish_trial=[&](const std::shared_ptr<Ram>& parent,std::uint64_t generation,
      const NativeContentToken& base,std::span<const NativeContentToken> members,bool pack,
      PackProfileOpportunities* trace=nullptr)->std::optional<OraclePublication> {
    auto trial=image(parent->stable,unit);
    NativeSharedBaseCommit result;
    {
      const auto step=[&](const auto& action) {
        if(trace)return trace->step(trace->group,*trial,nullptr,nullptr,[&](const auto&){action();});
        action();
        return true;
      };
      std::optional<PagedObjectStoreWriter> writer;
      std::optional<PagedObjectStoreSnapshot> source;
      detail::IndexedVolumeRoot root;
      std::optional<detail::IndexedSharedBasePreparation> work;
      if(!step([&] {
        writer.emplace(PagedObjectStoreWriter::resume(trial,id(1),generation,limits,policy));
        source.emplace(writer->snapshot());
        root=detail::IndexedVolumeView(*source,source->read(1)).root();
        std::vector<NativeExtentSelection> selected;
        std::vector<NativeContentToken> expected{base};
        for(const auto& member:members) {
          selected.push_back(member.extent);
          expected.push_back(member);
        }
        work.emplace(*source,root,base.extent,selected,expected,false,pack);
        work->admit_variants(true,true,true,true);
      }))return {};
      if(!pack) {
        require(!work->advance({},nullptr),"pair oracle did not enter encoding");
        std::weak_ptr<const void> owned_window;
        for(std::size_t i=0;i<members.size();++i)
          require(work->stage_search(members.size(),owned_window,NativeSharedBaseSearchPurpose::advice),
              "pair oracle did not stage its checked members");
      }
      bool done=false;
      for(std::size_t i=0;i<8*(members.size()+1) && !done;++i) {
        if(!step([&]{done=work->advance({},nullptr);}))return {};
      }
      require(done,"pair oracle did not finish a candidate");
      if(work->progress().phase!=NativeSharedBasePhase::declined &&
          !step([&]{result=work->finish(*writer,*source,root);}))return {};
    }
    if(!result.applied) {
      require(!trial->write_bytes,"declined oracle trial changed its private image");
      return {};
    }
    if(pack)require(result.packed_reference && result.members==members.size()+1,
        "packing oracle did not publish the exact selected pack");
    if(trace)trace->proved_group_savings+=result.before_compacted_lower_bound-result.after_compacted_upper_bound;
    return OraclePublication{std::move(trial),result.transaction.storage.generation};
  };
  const auto price=[&](const NativeContentToken& base,std::span<const NativeContentToken> members,
      bool pack=false,std::shared_ptr<Ram>* retained_trial=nullptr)->std::optional<std::uint64_t> {
    auto trial=publish_trial(trial_source,frozen.info().generation,base,members,pack);
    if(!trial)return {};
    const auto bytes=occupied(trial->backing);
    require(bytes<automatic,"pair oracle published a non-improving protected layout");
    if(retained_trial)*retained_trial=std::move(trial->backing);
    return bytes;
  };

  if(packs) {
    std::vector<NativeContentToken> eligible;
    for(const auto& [file,token]:peers) {
      (void)file;
      if(token.standalone_bytes && token.standalone_bytes<kNativeExtentBytes)eligible.push_back(token);
    }
    constexpr std::size_t maximum_extents=8;
    require(eligible.size()<=maximum_extents && (portfolios || eligible.size()>=2),
        "packing oracle extent count exceeds its profile bounds");
    if(portfolios)std::cout<<"packing_portfolio_geometry unit_bytes="<<unit
        <<" memory_layout="<<memory_layout<<'\n';
    std::ranges::sort(eligible,{},&NativeContentToken::object);
    for(std::size_t i=0;i<eligible.size();++i) {
      const auto& token=eligible[i];
      const auto file=std::ranges::find(peers,token.object,[](const auto& peer){return peer.second.object;});
      std::cout<<"packing_oracle_extent index="<<i<<" path="<<cohort[file->first].path
          <<" block="<<token.extent.extent_index<<" bytes="<<token.standalone_bytes<<'\n';
    }
    struct FittingPack {
      unsigned mask;
      std::uint64_t bytes;
      std::vector<NativeContentToken> members;
    };
    std::vector<FittingPack> fitting;
    for(unsigned mask=1;mask<(1U<<eligible.size());++mask) {
      if(std::popcount(mask)<2)continue;
      std::vector<NativeContentToken> selected;
      std::uint64_t bytes=0;
      for(std::size_t i=0;i<eligible.size();++i) {
        if(!(mask&(1U<<i)))continue;
        selected.push_back(eligible[i]);
        bytes+=eligible[i].standalone_bytes;
      }
      if(bytes<=kNativeExtentBytes)fitting.push_back({mask,bytes,std::move(selected)});
    }
    const auto cold_copy=[unit](Fixture& lane) {
      auto compacted=ram(unit);
      if(reconcile_profile_image(lane,compacted))lane.image=compacted;
      return compacted;
    };
    struct ColdCost {std::uint64_t bytes=0,written=0;};
    const auto cold_price=[&](const std::shared_ptr<Ram>& backing) {
      Fixture lane(image(volume.head->stable,unit),image(backing->stable,unit),policy);
      const auto target=cold_copy(lane);
      const auto identity=lane.session->volume_info().selection.image_identity;
      lane.session.reset();
      const auto durable=image(lane.image->stable,unit);
      const auto reopened=NativeVolumeHeadView::open(image(lane.head->stable,unit),id(90),
          [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==identity?durable:nullptr;});
      verify(reopened.filesystem());
      verify_ranges(reopened.filesystem());
      return ColdCost{durable->extent()+lane.head->extent(),target->write_bytes+lane.head->write_bytes};
    };
    const auto cold_independent=portfolios?cold_price(trial_source):ColdCost{};
    const auto cold_automatic=portfolios?cold_price(volume.image):ColdCost{};
    auto best_cold=cold_independent;
    auto best_single=independent,best_portfolio=independent;
    std::uint64_t best_written=0;
    unsigned best_mask=0;
    std::shared_ptr<Ram> winning_single,winning_portfolio,winning_cold;
    std::vector<unsigned> sequence,best_sequence,best_cold_sequence;
    std::array<unsigned,maximum_extents/2> tested{},improving{};
    const auto print_sequence=[](std::span<const unsigned> masks) {
      if(masks.empty())std::cout<<'-';
      for(std::size_t i=0;i<masks.size();++i) {
        if(i)std::cout<<',';
        std::cout<<masks[i];
      }
    };
    // Visit each order of disjoint fitting packs. Each attempt keeps its parent
    // intact and reuses the ordinary writer's admission at that checkpoint.
    const auto visit=[&](auto&& descend,const std::shared_ptr<Ram>& parent,std::uint64_t generation,
        unsigned used,std::uint64_t before,std::uint64_t written) -> void {
      const auto depth=sequence.size();
      if(depth==tested.size())return;
      for(const auto& pack:fitting) {
        if(pack.mask&used)continue;
        ++tested[depth];
        const auto trial=publish_trial(parent,generation,pack.members.front(),
            std::span(pack.members).subspan(1),true);
        const auto bytes=trial?occupied(trial->backing):before;
        if(trial) {
          require(bytes<before,"packing oracle published a non-improving protected layout");
          ++improving[depth];
        }
        if(!depth) {
          std::cout<<"packing_oracle_trial subset="<<pack.mask<<" members="<<pack.members.size()
              <<" packed_input_bytes="<<pack.bytes<<" admitted="<<bool(trial);
          if(trial)std::cout<<" protected_bytes="<<bytes;
          std::cout<<'\n';
          if(trial && bytes<best_single) {
            best_single=bytes;
            best_mask=pack.mask;
            winning_single=trial->backing;
          }
        }
        if(!portfolios)continue;
        sequence.push_back(pack.mask);
        const auto total_written=written+(trial?trial->backing->write_bytes:0);
        const auto cold=trial?cold_price(trial->backing):ColdCost{};
        std::cout<<"packing_portfolio_trial packs=";
        print_sequence(sequence);
        std::cout<<" admitted="<<bool(trial)<<" before_protected_bytes="<<before
            <<" protected_bytes="<<bytes<<" written_bytes="<<total_written;
        if(trial)std::cout<<" cold_bytes="<<cold.bytes<<" cold_written_bytes="<<cold.written;
        std::cout<<'\n';
        if(trial) {
          if(bytes<best_portfolio || (bytes==best_portfolio && total_written<best_written)) {
            best_portfolio=bytes;
            best_written=total_written;
            best_sequence=sequence;
            winning_portfolio=trial->backing;
          }
          if(std::pair{cold.bytes,total_written+cold.written}<std::pair{best_cold.bytes,best_cold.written}) {
            best_cold={cold.bytes,total_written+cold.written};
            best_cold_sequence=sequence;
            winning_cold=trial->backing;
          }
          descend(descend,trial->backing,trial->generation,used|pack.mask,bytes,total_written);
        }
        sequence.pop_back();
      }
    };
    visit(visit,trial_source,frozen.info().generation,0,independent,0);
    std::cout<<"packing_oracle_summary files="<<cohort.size()<<" short_extents="<<eligible.size()
        <<" tested="<<tested.front()<<" improving="<<improving.front()<<" best_subset="<<best_mask
        <<" independent_bytes="<<independent<<" automatic_bytes="<<automatic
        <<" best_single_pack_bytes="<<best_single
        <<" automatic_attempts="<<progress.attempted_groups<<" automatic_groups="<<progress.published_groups
        <<" affinity_postings="<<progress.packing_affinity_postings_examined
        <<" cpu_verified=1\n";
    if(portfolios) {
      for(std::size_t i=0;i<tested.size();++i)
        std::cout<<"packing_portfolio_depth packs="<<i+1<<" tested="<<tested[i]
            <<" improving="<<improving[i]<<'\n';
      std::cout<<"packing_portfolio_summary best_packs=";
      print_sequence(best_sequence);
      std::cout<<" protected_bytes="<<best_portfolio<<" written_bytes="<<best_written
          <<" automatic_written_bytes="<<automatic_write_bytes<<" cpu_verified=1\n";
      std::cout<<"packing_cold_portfolio_summary best_packs=";
      print_sequence(best_cold_sequence);
      std::cout<<" protected_bytes="<<best_cold.bytes<<" written_bytes="<<best_cold.written
          <<" independent_bytes="<<cold_independent.bytes<<" independent_written_bytes="<<cold_independent.written
          <<" automatic_bytes="<<cold_automatic.bytes
          <<" automatic_written_bytes="<<automatic_write_bytes+cold_automatic.written<<" cpu_verified=1\n";
    }
    if(opportunities) {
      const auto replay=[&](std::string_view arm,bool use_automatic,std::span<const unsigned> masks,bool cut) {
        PackProfileOpportunities trace;
        auto source=image(trial_source->stable,unit);
        auto head=image(volume.head->stable,unit);
        NativeMaintenanceProgress groups_result;
        std::uint64_t published_packs=0;
        if(use_automatic) {
          std::optional<Fixture> lane;
          require(trace.step(trace.group,*source,nullptr,head.get(),[&](const auto&) {
            lane.emplace(head,source,policy);
          }),"automatic replay had no setup opportunity");
          NativeGroupMaintenance groups(*lane->session);
          while(groups.pending() && trace.step(trace.group,*source,nullptr,head.get(),[&](const auto& observation) {
            groups_result=groups.advance(observation,trace.clock.now);
            require(groups_result.phase!=Phase::failed,"automatic replay failed");
          })){}
        }
        auto generation=frozen.info().generation;
        for(const auto mask:masks) {
          const auto pack=std::ranges::find(fitting,mask,&FittingPack::mask);
          require(pack!=fitting.end(),"oracle replay selected an unknown mask");
          const auto& members=pack->members;
          auto trial=publish_trial(source,generation,members.front(),std::span(members).subspan(1),true,&trace);
          if(!trial) {
            require(trace.slots==trace.limit,"oracle replay declined a previously verified pack");
            break;
          }
          source=std::move(trial->backing);
          generation=trial->generation;
          ++published_packs;
        }
        auto target=ram(unit);
        std::optional<Fixture> lane;
        using Recompression=NativeFileSession::RecompressionProgress;
        auto state=Recompression::copying;
        if(trace.step(trace.copy,*source,target.get(),head.get(),[&](const auto&) {
          lane.emplace(head,source,policy);
          require(lane->session->begin_idle_compaction(target,id(5),PagedRewriteMode::reconcile_foreground),
              "opportunity replay cold copy did not start");
        })) {
          while(state==Recompression::copying && trace.step(trace.copy,*source,target.get(),head.get(),[&](const auto&) {
            state=lane->session->advance_recompression();
          })){}
          require(state!=Recompression::stale,"opportunity replay used a stale source");
        }
        bool switched=false,cut_checked=false;
        if(state==Recompression::ready)trace.step(trace.selection,*source,target.get(),head.get(),[&](const auto&) {
          if(cut) {
            head->fail_at=head->calls+1;
            rejects([&]{(void)lane->session->publish_idle_recompression();},"selector cut did not fire");
            require(head->calls==head->fail_at+1,"selector cut failed before the first barrier");
            cut_checked=true;
          } else switched=lane->session->publish_idle_recompression().has_value();
        });
        lane.reset();
        const auto open=[&](const std::shared_ptr<Ram>& selector_image,const std::shared_ptr<Ram>& old_image,
            const std::shared_ptr<Ram>& new_image) {
          return NativeVolumeHeadView::open(selector_image,id(90),[&](const auto& key)->std::shared_ptr<StoreByteIo>{
            if(key==id(1))return old_image;
            return key==id(5)?new_image:nullptr;
          });
        };
        NativeVolumeHeadInfo selected;
        {
          // Use only flushed bytes after the old owner and staged work retire.
          const auto reopened=open(image(head->stable,unit),image(source->stable,unit),image(target->stable,unit));
          selected=reopened.info();
          require(selected.selection.image_identity==id(switched?5:1),"opportunity replay recovered wrong selector");
          verify(reopened.filesystem());
          verify_ranges(reopened.filesystem());
        }
        require(!cut || cut_checked,"opportunity replay did not reach the selector cut");
        const auto inactive_bytes=(switched?source:target)->extent();
        const std::weak_ptr<Ram> retired=switched?source:target;
        if(switched)source.reset();else target.reset();
        require(retired.expired(),"opportunity replay retained an inactive RAM image");
        const auto& backing=switched?target:source;
        const auto sample=[&](std::string_view access,const auto& read,const Ram& sampled,const Ram& sampled_selector) {
          for(unsigned pass=0;pass<3;++pass) {
            const auto reads=sampled.read_bytes+sampled_selector.read_bytes;
            const auto calls=sampled.read_calls+sampled_selector.read_calls;
            check_ranges(read);
            if(pass!=1)std::cout<<"packing_opportunity_access arm="<<arm<<" access="<<access<<" warm="<<(pass==2)
                <<" read_bytes="<<sampled.read_bytes+sampled_selector.read_bytes-reads
                <<" read_calls="<<sampled.read_calls+sampled_selector.read_calls-calls<<" cpu_exact=1\n";
          }
          require(!sampled.write_bytes && !sampled_selector.write_bytes,"opportunity replay range wrote storage");
        };
        {
          const auto durable_head=image(head->stable,unit);
          const auto durable=image(backing->stable,unit);
          const auto reopened=open(durable_head,switched?nullptr:durable,switched?durable:nullptr);
          sample("snapshot",[&](std::size_t i,std::size_t offset,std::uint32_t length) {
            return reopened.filesystem().read(cohort[i].path,offset,length);
          },*durable,*durable_head);
        }
        {
          const auto durable_head=image(head->stable,unit);
          const auto durable=image(backing->stable,unit);
          auto reopened=NativeFileSession::resume_closed_indexed_volume(durable_head,id(90),selected.selection.epoch,
              [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==selected.selection.image_identity?durable:nullptr;},
              policy);
          std::vector<NativeFileHandle> handles;
          for(const auto& file:cohort)handles.push_back(reopened.open(file.path,{true,false,false}));
          sample("handle",[&](std::size_t i,std::size_t offset,std::uint32_t length) {
            return reopened.read(handles[i],offset,length);
          },*durable,*durable_head);
          for(const auto& handle:handles){reopened.cleanup(handle,false);reopened.close(handle);}
        }
        const auto print=[&](std::string_view stage,const PackProfileOpportunities::Cost& cost) {
          std::cout<<"packing_opportunity_work arm="<<arm<<" stage="<<stage<<" steps="<<cost.steps
              <<" wall_ns="<<cost.wall_ns<<" max_ns="<<cost.max_ns<<" over_nominal="<<cost.over_nominal
              <<" backing_reads="<<cost.reads<<" image_writes="<<cost.image_writes
              <<" selector_writes="<<cost.selector_writes<<'\n';
        };
        print("group",trace.group);print("copy",trace.copy);print("selection",trace.selection);
        std::cout<<"packing_opportunity_summary arm="<<arm<<" slots="<<trace.slots
            <<" limit="<<trace.limit<<" foreground_slots="<<trace.foreground_slots<<" duty_slots="<<trace.duty_slots
            <<" attempts="<<groups_result.attempted_groups+published_packs
            <<" groups="<<groups_result.published_groups+published_packs
            <<" declined="<<groups_result.declined_groups
            <<" minimum_compacted_gain="<<groups_result.minimum_compacted_bytes_saved+trace.proved_group_savings
            <<" cold_selected="<<switched
            <<" cut_checked="<<cut_checked<<" image_bytes="<<backing->stable.size()
            <<" selector_bytes="<<head->stable.size()<<" inactive_ram_bytes_released="<<inactive_bytes
            <<" cpu_exact=1\n";
        return switched;
      };
      const bool cold_selected=replay("cold_only",false,{},false);
      replay("automatic",true,{},false);
      replay("oracle",false,best_cold_sequence,false);
      if(unit==4096 && cold_selected)replay("selector_cut",false,{},true);
      return;
    }
    if(!rewrite_path.empty()) {
      struct Edit { unsigned writes;std::size_t offset,bytes;bool hold_through_selection=true,reopen=false; };
      constexpr std::array once{Edit{32,2041,509}};
      constexpr std::array repeated{Edit{1,7,33,false},Edit{8,2041,509,true,true},Edit{32,3072,137}};
      const std::span<const Edit> schedule=repeat_rewrites?std::span<const Edit>(repeated):
          std::span<const Edit>(once);
      const auto edited=std::ranges::find(cohort,rewrite_path,&SampledFile::path);
      require(edited!=cohort.end() && std::ranges::all_of(schedule,[&](const Edit& edit) {
        return edit.offset<=edited->bytes.size() && edit.bytes<=edited->bytes.size()-edit.offset;
      }),"invalid short packing rewrite target");
      const auto expected_bytes=[&](const SampledFile& file,const Bytes& current)->const Bytes& {
        return &file==&*edited?current:file.bytes;
      };
      const auto verify_rewrite=[&](const NativeFilesystemSnapshot& snapshot,const Bytes& current) {
        snapshot.verify_all();
        for(const auto& file:cohort) {
          const auto& expected=expected_bytes(file,current);
          require(snapshot.stat(file.path).logical_bytes==expected.size() &&
              snapshot.read(file.path,0,static_cast<std::uint32_t>(expected.size()))==expected,
              "short packing rewrite CPU reopen differs");
        }
      };
      const auto verify_rewrite_ranges=[&](const auto& read,const Bytes& current) {
        for(std::size_t i=0;i<cohort.size();++i) {
          const auto& expected=expected_bytes(cohort[i],current);
          const auto length=(std::min)(std::size_t{128},expected.size());
          const auto offset=(expected.size()-length)/2;
          require(std::ranges::equal(read(i,offset,static_cast<std::uint32_t>(length)),
              std::span(expected).subspan(offset,length)),"short packing rewrite range changed");
        }
      };
      const auto replay=[&](const std::shared_ptr<Ram>& seed,std::string_view arm) {
        Fixture lane(image(volume.head->stable,unit),image(seed->stable,unit),policy);
        (void)cold_copy(lane);
        auto current=edited->bytes;
        for(unsigned cycle=0;cycle<schedule.size();++cycle) {
          const auto edit=schedule[cycle];
          const auto previous=current;
          const auto initial=lane.image->extent()+lane.head->extent();
          const auto initial_copy_writes=lane.image->write_bytes;
          const auto initial_selector_writes=lane.head->write_bytes;
          std::optional<NativeFilesystemSnapshot> held(lane.session->snapshot());
          const auto initial_groups=held->shared_base_info();
          const auto read_start=lane.image->read_bytes;
          verify_rewrite_ranges([&](std::size_t i,std::size_t at,std::uint32_t length) {
            return held->read(cohort[i].path,at,length);
          },previous);
          const auto initial_ranges=lane.image->read_bytes-read_start;
          if(repeat_rewrites) {
            // Observe the checked representation on a private copy so diagnostic
            // reads cannot change the measured access trace of this arm.
            const auto prior=image(lane.image->stable,unit);
            const auto store=PagedObjectStoreSnapshot::open(prior,limits);
            const detail::IndexedVolumeView indexed(store,store.read(1));
            const auto member=indexed.sample_content({indexed.resolve(edited->path).inode,0},
                detail::IndexedContentLookup::exact,{});
            std::cout<<"packing_evolution_binding arm="<<arm<<" cycle="<<cycle+1
                <<" grouped="<<(member&&member->token.grouped)
                <<" packed="<<(member&&member->token.packed_slice)
                <<" base_witness="<<(member&&member->token.exact_base)<<'\n';
          }
          const auto write_reads=lane.image->read_bytes;
          const auto write_fences=lane.image->flushes;
          const auto handle=lane.session->open(edited->path,{true,true,false});
          for(unsigned write=0;write<edit.writes;++write) {
            const auto bytes=data(edit.bytes,43001+cycle*64+write);
            require(lane.session->write(handle,edit.offset,bytes).bytes==bytes.size(),
                "short packing write was not acknowledged");
            std::ranges::copy(bytes,current.begin()+static_cast<std::ptrdiff_t>(edit.offset));
          }
          lane.session->cleanup(handle,false);
          lane.session->close(handle);
          const auto foreground_writes=lane.image->write_bytes-initial_copy_writes;
          const auto foreground_reads=lane.image->read_bytes-write_reads;
          const auto foreground_fences=lane.image->flushes-write_fences;
          if(!edit.hold_through_selection) {
            verify_rewrite(*held,previous);
            held.reset();
          }
          const auto before_copy_reads=lane.image->read_bytes;
          const auto previous_epoch=lane.session->volume_info().selection.epoch;
          const auto target=ram(unit);
          require(reconcile_profile_image(lane,target,6+cycle),"short packing rewrite did not select a replacement");
          const auto copy_reads=target->read_bytes+lane.image->read_bytes-before_copy_reads;
          const auto retired_image_bytes=lane.image->extent();
          const std::weak_ptr<Ram> retired=lane.image;
          lane.image=target;
          if(held) {
            require(!retired.expired(),"short packing rewrite retired a held image");
            verify_rewrite(*held,previous);
            held.reset();
          }
          require(retired.expired(),"short packing rewrite retained an unpinned image");
          const auto selected=lane.session->volume_info().selection;
          require(selected.epoch==previous_epoch+1,"short packing rewrite selected an unexpected epoch");
          const auto settled=lane.image->extent()+lane.head->extent();
          const auto durable_head=image(lane.head->stable,unit),durable=image(lane.image->stable,unit);
          const auto reopened=NativeVolumeHeadView::open(durable_head,id(90),[&](const auto& key)->std::shared_ptr<StoreByteIo>{
            return key==selected.image_identity?durable:nullptr;
          });
          const auto& final_view=reopened.filesystem();
          const auto final_groups=final_view.shared_base_info();
          const auto final_range_start=durable->read_bytes;
          verify_rewrite_ranges([&](std::size_t i,std::size_t at,std::uint32_t length) {
            return final_view.read(cohort[i].path,at,length);
          },current);
          const auto final_ranges=durable->read_bytes-final_range_start;
          verify_rewrite(final_view,current);
          require(!durable->write_bytes && !durable->flushes && !durable_head->write_bytes && !durable_head->flushes,
              "short packing rewrite independent open wrote");
          std::cout<<(repeat_rewrites?"packing_evolution":"packing_rewrite")<<" arm="<<arm;
          if(repeat_rewrites)std::cout<<" cycle="<<cycle+1<<" offset="<<edit.offset<<" write_bytes="<<edit.bytes
              <<" write_count="<<edit.writes<<" retained="<<edit.hold_through_selection<<" epoch="<<selected.epoch;
          std::cout<<" initial="<<initial<<" initial_copy_writes="<<initial_copy_writes
              <<" initial_selector_writes="<<initial_selector_writes<<" initial_ranges="<<initial_ranges
              <<" initial_members="<<initial_groups.members<<" initial_bases="<<initial_groups.bases
              <<" foreground_logical="<<edit.writes*edit.bytes<<" foreground_writes="<<foreground_writes
              <<" foreground_reads="<<foreground_reads<<" foreground_fences="<<foreground_fences
              <<" with_pin_bytes="<<settled+(edit.hold_through_selection?retired_image_bytes:0)
              <<" retired_image_bytes="<<retired_image_bytes<<" copy_reads="<<copy_reads
              <<" copy_writes="<<target->write_bytes<<" selector_writes="<<lane.head->write_bytes-initial_selector_writes
              <<" settled="<<settled<<" final_ranges="<<final_ranges
              <<" final_members="<<final_groups.members<<" final_bases="<<final_groups.bases<<" cpu_exact=1\n";
          if(!repeat_rewrites)continue;

          const auto written=lane.image->write_bytes+lane.head->write_bytes;
          const auto restart_reads=lane.image->read_bytes+lane.head->read_bytes;
          const auto restart_fences=lane.image->flushes+lane.head->flushes;
          if(edit.reopen) {
            lane.session.reset();
            lane.session.emplace(NativeFileSession::resume_closed_indexed_volume(lane.head,id(90),selected.epoch,
                [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==selected.image_identity?lane.image:nullptr;},
                policy));
            require(lane.session->volume_info().selection==selected,"short packing restart changed selected image");
          }
          std::cout<<"packing_evolution_reopen arm="<<arm<<" cycle="<<cycle+1<<" reopened="<<edit.reopen
              <<" read_bytes="<<lane.image->read_bytes+lane.head->read_bytes-restart_reads
              <<" fences="<<lane.image->flushes+lane.head->flushes-restart_fences<<'\n';
          std::vector<NativeFileHandle> handles;
          handles.reserve(cohort.size());
          for(const auto& file:cohort)handles.push_back(lane.session->open(file.path,{true,false,false}));
          for(bool warm:{false,true}) {
            const auto reads=lane.image->read_bytes+lane.head->read_bytes;
            const auto calls=lane.image->read_calls+lane.head->read_calls;
            verify_rewrite_ranges([&](std::size_t i,std::size_t at,std::uint32_t length) {
              return lane.session->read(handles[i],at,length);
            },current);
            std::cout<<"packing_evolution_handle arm="<<arm<<" cycle="<<cycle+1<<" warm="<<warm
                <<" read_bytes="<<lane.image->read_bytes+lane.head->read_bytes-reads
                <<" read_calls="<<lane.image->read_calls+lane.head->read_calls-calls<<" cpu_exact=1\n";
          }
          for(auto file:handles){lane.session->cleanup(file,false);lane.session->close(file);}
          require(lane.image->write_bytes+lane.head->write_bytes==written,"short packing restart or handle read wrote data");
        }
      };
      replay(trial_source,"independent");
      replay(volume.image,"automatic");
      if(winning_single)replay(winning_single,"best_single_pack");
      else std::cout<<(repeat_rewrites?"packing_evolution":"packing_rewrite")<<" arm=best_single_pack admitted=0\n";
      return;
    }
    const auto settle=[&](const std::shared_ptr<Ram>& backing,std::string_view arm) {
      Fixture lane(image(volume.head->stable,unit),image(backing->stable,unit),policy);
      (void)cold_copy(lane);
      profile_group_seal(lane,NativeHybridControls::packed_descriptors,arm,verify,verify_ranges);
    };
    settle(trial_source,"independent");
    settle(volume.image,"automatic");
    if(winning_single)settle(winning_single,"best_single_pack");
    if(winning_portfolio && winning_portfolio!=winning_single)settle(winning_portfolio,"best_pack_portfolio");
    if(winning_cold && winning_cold!=winning_single && winning_cold!=winning_portfolio)
      settle(winning_cold,"best_cold_pack_portfolio");
    return;
  }

  // Try both orientations against the same settled checkpoint. Reuse a
  // checked base where one exists and leave already grouped peers in place.
  std::uint64_t best=automatic;
  std::size_t attempted=0,accepted=0;
  std::optional<std::pair<std::size_t,std::size_t>> best_pair;
  for(const auto& [base_index,base]:peers) {
    for(const auto& [member_index,member]:peers) {
      if(member.object==base.object || member.grouped)continue;
      ++attempted;
      if(const auto bytes=price(base,std::span(&member,1))) {
        ++accepted;
        if(*bytes<best) {
          best=*bytes;
          best_pair=std::pair{base_index,member_index};
          if(named)std::cout<<"named_oracle_winner arm=reference bytes="<<best
              <<" base_file="<<base_index<<" base_extent="<<base.extent.extent_index
              <<" member_file="<<member_index<<" member_extent="<<member.extent.extent_index<<'\n';
        }
      }
    }
  }

  std::size_t packed=0,improved=0;
  std::uint64_t best_pack=automatic;
  if(tails || named) {
    for(const auto& [base_index,base]:peers) {
      for(const auto& [member_index,member]:peers) {
        if(member.object<=base.object || !base.standalone_bytes || !member.standalone_bytes ||
            base.standalone_bytes+member.standalone_bytes>kNativeExtentBytes)continue;
        ++packed;
        if(const auto bytes=price(base,std::span(&member,1),true)) {
          ++improved;
          if(*bytes<best_pack) {
            best_pack=*bytes;
            if(named)std::cout<<"named_oracle_winner arm=pack bytes="<<best_pack
                <<" base_file="<<base_index<<" base_extent="<<base.extent.extent_index
                <<" member_file="<<member_index<<" member_extent="<<member.extent.extent_index<<'\n';
          }
        }
      }
    }
  }
  if(tails) {
    std::cout<<"indexed_tail_oracle files="<<cohort.size()<<" stored_extents="<<peers.size()
        <<" automatic_attempts="<<progress.attempted_groups<<" automatic_groups="<<progress.published_groups
        <<" tested_pairs="<<attempted<<" improving_pairs="<<accepted
        <<" tested_packs="<<packed<<" improving_packs="<<improved
        <<" independent_bytes="<<independent<<" automatic_bytes="<<automatic
        <<" best_pair_bytes="<<best<<" best_pack_bytes="<<best_pack;
    if(best_pair)std::cout<<" best_base="<<best_pair->first<<" best_member="<<best_pair->second;
    std::cout<<" cpu_verified=1\n";
    return;
  }

  // A one-member move can leave its old base live. Move a whole existing
  // group in the same transaction to price retiring that dependency.
  std::map<std::uint64_t,std::vector<NativeContentToken>> groups;
  for(const auto& [file,token]:peers) {
    if(!token.grouped || token.packed_slice)continue;
    const auto frame=frozen.read(token.object);
    const auto ref=detail::read_native_group_header(
        std::span(frame).subspan(detail::kIndexedExtentHeaderBytes),detail::NativeGroupMethod::prefixed_zstd);
    groups[ref.base_id].push_back(token);
  }
  std::uint64_t best_merge=automatic;
  std::shared_ptr<Ram> settled_merge;
  const detail::NativeNameIndex group_index(frozen);
  std::size_t tried_merges=0,saved_merges=0;
  for(const auto& [base,reference]:groups) {
    for(const auto& [other,members]:groups) {
      if(other==base || members.size()>=kNativeMaxDirtyExtents ||
          (seal && group_index.group_reference_count(other)!=members.size()))continue;
      ++tried_merges;
      std::shared_ptr<Ram> trial;
      if(const auto bytes=price(reference.front(),members,false,seal?&trial:nullptr)) {
        ++saved_merges;
        if(*bytes>=best_merge)continue;
        best_merge=*bytes;
        if(!seal)continue;
        const auto checked=PagedObjectStoreSnapshot::open(trial,limits);
        require(checked.stat(base).has_value() && !checked.stat(other).has_value() && frozen.stat(other).has_value(),
            "complete merge lost its retained base or left its old dependency live");
        std::cout<<"named_merge_reference retained="<<base<<" retired="<<other
            <<" members_moved="<<members.size()<<" mirror_bytes="<<best_merge
            <<" merge_write_bytes="<<trial->write_bytes<<" prior_base_available=1\n";
        settled_merge=std::move(trial);
      }
    }
  }
  std::cout<<"indexed_pair_oracle files="<<cohort.size()<<" stored_extents="<<peers.size()
      <<" automatic_attempts="<<progress.attempted_groups<<" automatic_groups="<<progress.published_groups
      <<" tested_pairs="<<attempted<<" improving_pairs="<<accepted
      <<" independent_bytes="<<independent<<" automatic_bytes="<<automatic
      <<" best_pair_bytes="<<best<<" reusable_groups="<<groups.size()<<" tested_merges="<<tried_merges
      <<" improving_merges="<<saved_merges<<" best_merge_bytes="<<best_merge;
  if(best_pair)std::cout<<" best_base="<<best_pair->first<<" best_member="<<best_pair->second;
  if(named)std::cout<<" original_paths=1 tested_packs="<<packed<<" improving_packs="<<improved
      <<" best_pack_bytes="<<best_pack;
  std::cout<<" cpu_verified=1\n";
  if(settled_merge) {
    verify(NativeFilesystemSnapshot::open_image(volume.image,storage));
    const auto settle=[&](const std::shared_ptr<Ram>& backing,std::string_view arm) {
      Fixture lane(image(volume.head->stable,unit),image(backing->stable,unit),policy);
      auto cold=ram(unit);
      if(reconcile_profile_image(lane,cold))lane.image=std::move(cold);
      profile_group_seal(lane,NativeHybridControls::compact,arm,verify,verify_ranges);
    };
    settle(volume.image,"automatic");
    settle(settled_merge,"merged");
  }
}

std::uint64_t indexed_cross_window_pack(bool replace_retained,bool compare) {
  constexpr auto count=kNativeMaxDirtyExtents+1;
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true};
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  const auto path=[](std::size_t i){return "cross-window-"+std::to_string(i);};
  Fixture f(4096,0,true,policy);
  std::vector<Bytes> originals;
  originals.reserve(count);
  for(std::size_t i=0;i<count;++i) {
    auto bytes=i==0?uneven_short_pack_file(0,1):
        i+1==count?uneven_short_pack_file(1,1):data(kNativeExtentBytes,fixture_seed(33109,83,i));
    bytes.back()=std::byte{0x67};
    put(*f.session,path(i),bytes);
    originals.push_back(std::move(bytes));
  }
  f.session.reset();
  const auto pinned=NativeFilesystemSnapshot::open_image(f.image,storage);
  const auto replacement=data(kNativeExtentBytes,194117);
  const auto verify=[&](const NativeFilesystemSnapshot& snapshot,bool replaced) {
    snapshot.verify_all();
    for(std::size_t i=0;i<count;++i) {
      const auto& expected=replaced && !i?replacement:originals[i];
      require(snapshot.read(path(i),0,kNativeExtentBytes)==expected,"cross-window packing changed file bytes");
    }
  };
  const auto occupied=[&](const NativeFilesystemSnapshot& snapshot,unsigned target,bool replaced) {
    auto backing=ram(4096);
    {
      const auto writer=NativeFilesystemWriter::compact(snapshot,backing,id(target),policy);
    }
    verify(NativeFilesystemSnapshot::open_image(backing,storage),replaced);
    return backing->extent();
  };
  const auto before=occupied(pinned,2,false);
  const auto resolve=[&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  NativeMaintenanceProgress settled;
  {
    NativeMaintenancePolicy maintenance_policy;
    maintenance_policy.fragment_nominations=compare;
    NativeGroupMaintenance groups(*f.session,maintenance_policy);
    for(unsigned tick=0;tick<600;++tick) {
      settled=f.step(groups);
      require(settled.phase!=Phase::failed && !settled.published_groups,
          "the first window published a group before the partner was discovered");
      if(settled.sampled_extents==kNativeMaxDirtyExtents && settled.phase==Phase::scanning)break;
    }
    require(settled.sampled_extents==kNativeMaxDirtyExtents && settled.phase==Phase::scanning,
        "the packing fixture did not cross a retained scan window");
    if(replace_retained) {
      const auto handle=f.session->open(path(0),{true,true,false});
      f.session->write(handle,0,replacement);
      f.session->cleanup(handle,false);
      f.session->close(handle);
    }
    settled=f.finish(groups);
    const auto reads=f.image->read_calls,writes=f.image->writes;
    require(f.step(groups).phase==Phase::idle && f.image->read_calls==reads && f.image->writes==writes,
        "the settled cross-window scan did more backing work");
  }
  f.session.reset();
  verify(pinned,false);
  const auto current=NativeFilesystemSnapshot::open_image(f.image,storage);
  const auto after=occupied(current,3,replace_retained);
  std::cout<<"cross_window_packing files="<<count<<" stale_partner="<<replace_retained<<" compare="<<compare
      <<" before_compacted="<<before<<" after_compacted="<<after
      <<" packed_groups="<<settled.packed_reference_groups<<" attempts="<<settled.attempted_groups
      <<" pair_comparisons="<<settled.packed_pair_comparisons
      <<" independent_cpu_readback=1 pinned_readback=1 idle_io=0\n";
  if(replace_retained)
    require(!settled.published_groups && !settled.packed_pair_comparisons,"stale retained length supplied a group");
  else
    require(settled.published_groups==1 && current.shared_base_info().members==2 && after<before &&
        (compare?settled.packed_pair_comparisons!=0:settled.packed_reference_groups==1),
        "expected size comparison or protected cross-window group was missing");
  return after;
}

void indexed_packing_affinity_fit() {
  if(!store_zstd_available())return;
  // Four rolling windows with low fingerprints in different fine lanes.
  constexpr std::array<std::array<unsigned char,16>,4> shared{{
      {0x85,0x14,0x8f,0xad,0x89,0x6b,0xce,0xe0,0x3d,0xb0,0xb2,0x40,0xb2,0xc8,0xb7,0xd6},
      {0xf1,0xef,0x4c,0x92,0xa4,0x71,0x5a,0x61,0xf0,0xae,0x2b,0xdd,0xeb,0xf8,0x35,0xb3},
      {0x0a,0x8c,0x77,0xa4,0x29,0x81,0xd8,0x7c,0x56,0xaf,0xb5,0x7b,0x5c,0xf7,0x4e,0x61},
      {0x78,0x45,0xd8,0x89,0xf0,0x19,0x78,0x34,0xa9,0x49,0x03,0x0f,0x55,0x73,0xef,0xe8}}};
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true};
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  for(const bool fits:{false,true}) {
    std::array files{data(fits?28672:38401,638914),data(36864,638931)};
    std::array<detail::NativePackingSketch,2> sketches{};
    Fixture volume(4096,0,true,policy);
    for(std::size_t i=0;i<files.size();++i) {
      auto& bytes=files[i];
      bytes.back()=std::byte{1};
      for(std::size_t lane=0;lane<shared.size();++lane) {
        const auto offset=1021+1801*lane+i*137;
        std::ranges::copy(std::as_bytes(std::span(shared[lane])),bytes.data()+offset);
      }
      (void)detail::native_group_shift_features(bytes,&sketches[i]);
      put(*volume.session,"width-"+std::to_string(i),bytes);
    }
    unsigned matches=0;
    for(std::size_t lane=0;lane<sketches.front().size();++lane)
      matches+=sketches[0][lane] && sketches[0][lane]==sketches[1][lane];
    require(matches>=2,"packing geometry fixture lost the common affinity lanes");
    NativeMaintenancePolicy settings;
    settings.fragment_nominations=false;
    NativeMaintenanceProgress progress;
    {
      NativeGroupMaintenance maintenance(*volume.session,settings);
      progress=volume.finish(maintenance);
    }
    require(fits?(progress.packing_affinity_postings_examined && progress.attempted_groups):
        (!progress.packing_affinity_postings_examined && !progress.attempted_groups),
        "packing geometry did not keep exactly fitting attempts or skip overwide pairs");
    volume.session.reset();
    const auto checked=NativeFilesystemSnapshot::open_image(image(volume.image->stable,4096),storage);
    checked.verify_all();
    for(std::size_t i=0;i<files.size();++i)
      require(checked.read("width-"+std::to_string(i),0,checked_read_size(files[i].size()))==files[i],
          "packing geometry changed file bytes");
  }
}

void indexed_pack_distinct_short_extents() {
  if(!store_zstd_available())return;
  constexpr unsigned count=40;
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,3,true};
  std::vector<Bytes> pieces,inputs;
  for(unsigned i=0;i<127;++i)pieces.push_back(data(12,88531+17*i));
  for(unsigned i=0;i<count;++i) {
    auto& member=inputs.emplace_back();
    for(unsigned j=0;j<80;++j) {
      const auto& piece=pieces[(i*13+j*19)%pieces.size()];
      member.insert(member.end(),piece.begin(),piece.end());
      const auto separator=data(5,111770+i*761+j);
      member.insert(member.end(),separator.begin(),separator.end());
    }
    member.push_back(static_cast<std::byte>(i+1));
    member.resize(member.size()+i);
  }
  const auto path=[](unsigned i){return "small-"+std::to_string(i);};
  Fixture f(4096,0,true,policy);
  for(unsigned i=0;i<count;++i)put(*f.session,path(i),inputs[i]);
  const auto verify=[&](const NativeFilesystemSnapshot& snapshot) {
    snapshot.verify_all();
    for(unsigned i=0;i<count;++i)
      require(snapshot.read(path(i),0,kNativeExtentBytes)==inputs[i],"packing changed a short file or its zero tail");
  };
  const auto compare=[&](const NativeFilesystemSnapshot& view,unsigned target) {
    auto backing=ram(4096);
    const auto compact=NativeFilesystemWriter::compact(view,backing,id(target),policy);
    verify(compact.snapshot());
    return backing->extent();
  };
  const auto resolve=[&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
  f.session.reset();
  const auto before=compare(NativeVolumeHeadView::open(f.head,id(90),resolve).filesystem(),2);
  const auto head_before=f.head->stable,image_before=f.image->stable;
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  std::size_t publication_steps=0;
  {
    NativeGroupMaintenance groups(*f.session);
    const auto calls=f.image->calls;
    const auto result=f.finish(groups);
    publication_steps=f.image->calls-calls;
    require(result.packed_reference_groups==1 && result.published_groups==1 &&
        f.session->snapshot().shared_base_info().members==count,
        "distinct short files did not share a protected packed base");
    require(!f.step(groups).owned_payload_bytes,"finished packing retained private payloads");
  }
  f.session.reset();
  const auto selected=NativeVolumeHeadView::open(f.head,id(90),resolve);
  const auto after=compare(selected.filesystem(),3);
  require(after<before,"packed short files did not reduce the complete image");

  {
    Fixture stale(image(head_before,4096),image(image_before,4096),policy);
    NativeGroupMaintenance groups(*stale.session);
    for(unsigned step=0;step<600 && !groups.progress().owned_payload_bytes;++step)(void)stale.step(groups);
    require(groups.active_group() && groups.progress().owned_payload_bytes>0,"missing private pack preparation");
    const auto handle=stale.session->open(path(0),{true,true,false});
    const auto replacement=inputs[0][0]^std::byte{0x01};
    stale.session->write(handle,0,{&replacement,1});
    stale.session->cleanup(handle,false);
    stale.session->close(handle);
    const auto calls=stale.image->calls;
    const auto rejected=stale.step(groups);
    const auto current=stale.session->snapshot();
    require(!groups.active_group() && !rejected.published_groups && stale.image->calls==calls &&
        current.read(path(0),0,1)==Bytes{replacement},"stale packing work touched acknowledged data");
    current.verify_all();
  }
  require(publication_steps>=2,"packed publication omitted modeled recovery boundaries");
  unsigned previous=0,complete=0;
  for(unsigned mode=0;mode<3;++mode)for(const auto cut:{std::size_t{0},publication_steps-1}) {
    auto backing=image(image_before,4096);
    Fixture interrupted(image(head_before,4096),backing,policy);
    NativeGroupMaintenance groups(*interrupted.session);
    backing->failure=mode;
    backing->fail_at=backing->calls+cut;
    for(unsigned step=0;step<2000 && groups.pending();++step)(void)interrupted.step(groups);
    require(backing->calls==backing->fail_at+1,"direct packing did not stop at the scheduled interruption");
    require(groups.progress().phase==Phase::failed && interrupted.session->poisoned(),
        "interrupted direct packing left a writable owner");
    const auto recovered=NativeFilesystemSnapshot::open_image(image(backing->stable,4096),
        {NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    verify(recovered);
    const auto members=recovered.shared_base_info().members;
    if(!members)++previous;
    else if(members==count)++complete;
    else throw std::runtime_error("interrupted direct packing exposed a partial group");
  }
  require(previous && complete,"packing faults did not exercise both complete states");
  faults+=previous+complete;

  Fixture random(4096,0,true,policy);
  for(unsigned i=0;i<16;++i)put(*random.session,path(i),data(3107,907333+i*59));
  const auto size=random.image->extent();
  const auto writes=random.image->writes;
  NativeGroupMaintenance groups(*random.session);
  const auto result=random.finish(groups);
  require(result.attempted_groups && !result.published_groups && random.image->writes==writes &&
      random.image->extent()==size,
      "an unprofitable short-file pack wrote data");
  std::cout<<"distinct_short_files="<<count<<" before="<<before<<" after="<<after
      <<" previous="<<previous<<" complete="<<complete
      <<" stale_selection_rejected=true declined_random_without_writes=true independent_cpu_readback=true\n";
}

std::vector<Bytes> packed_short_inputs(unsigned names) {
  std::vector<Bytes> pieces,inputs;
  for(unsigned i=0;i<29;++i)pieces.push_back(data(81+i*47%119,78011+i));
  const auto common=data(304,79429);
  for(unsigned i=0;i<names;++i) {
    auto& member=inputs.emplace_back(common);
    for(unsigned j=0;j<16;++j) {
      const auto& piece=pieces[(i*3+j*(2*i+1))%pieces.size()];
      member.insert(member.end(),piece.begin(),piece.end());
    }
    member.push_back(static_cast<std::byte>(i+1));
  }
  return inputs;
}

void indexed_packed_subset() {
  if(!store_zstd_available())return;
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,6,true};
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  const auto files=packed_short_inputs(24);
  const auto unrelated=data(kNativeExtentBytes,87931);
  const auto name=[](std::size_t file){return "short-"+std::to_string(file);};
  const auto compare=[&](bool packing) {
    Fixture f(4096,0,true,policy);
    for(std::size_t i=0;i<files.size();++i)put(*f.session,name(i),files[i]);
    put(*f.session,"unrelated",unrelated);
    f.session.reset();
    const auto pinned=NativeFilesystemSnapshot::open_image(f.image,storage);
    {
      const auto frozen=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes});
      auto writer=PagedObjectStoreWriter::resume(f.image,id(1),frozen.info().generation,{kStoreMaxPhysicalBytes},policy);
      const auto source=writer.snapshot();
      const detail::IndexedVolumeView view(source,source.read(1));
      auto root=view.root();
      const NativeExtentSelection outlier_selection{view.resolve("unrelated").inode,0};
      const auto outlier=view.content_at(outlier_selection);
      require(outlier.has_value(),"packed subset lost its unrelated extent");
      std::vector<NativeExtentSelection> members;
      for(std::size_t i=0;i<files.size();++i) {
        if(i==files.size()/2)members.push_back(outlier_selection);
        members.push_back({view.resolve(name(i)).inode,0});
      }
      detail::IndexedSharedBasePreparation work(source,root,members.front(),members,{},true,false);
      work.admit_variants(packing,true,true,true);
      require(!work.advance({},nullptr),"packed subset did not enter encoding");
      std::weak_ptr<const void> window;
      for(std::size_t peer=1;peer<members.size();++peer)
        require(work.stage_search(members.size()-1,window,NativeSharedBaseSearchPurpose::section_comparison),
            "packed subset did not stage its checked inputs");
      bool done=false;
      for(std::size_t step=0;step<10*members.size() && !done;++step)done=work.advance({},nullptr);
      require(done,"packed subset did not finish bounded preparation");
      const auto result=work.finish(writer,source,root);
      std::cout<<"packed_subset_price packing="<<packing<<" lower_before="<<result.before_compacted_lower_bound
          <<" upper_after="<<result.after_compacted_upper_bound<<" selected_packing="<<result.packed_reference<<'\n';
      require(result.applied && result.members==files.size() && result.skipped_objects==std::vector{outlier->object},
          "packed comparison did not keep the same profitable members");
      require(!packing || result.packed_reference,"packing did not win for the retained short members");
      const auto committed=writer.snapshot();
      const detail::IndexedVolumeView selected(committed,committed.read(1));
      const auto untouched=selected.content_at(outlier_selection);
      require(untouched && untouched->object==outlier->object && untouched->revision==outlier->revision &&
          !untouched->grouped,"packed subset changed the rejected extent");
    }
    const auto current=NativeFilesystemSnapshot::open_image(f.image,storage);
    auto target=ram(4096);
    (void)NativeFilesystemWriter::compact(current,target,id(3),policy);
    const auto settled=NativeFilesystemSnapshot::open_image(target,storage);
    for(const auto* reader:{&pinned,&current,&settled}) {
      reader->verify_all();
      require(reader->read("unrelated",0,kNativeExtentBytes)==unrelated,"packed subset changed the outlier bytes");
      for(std::size_t i=0;i<files.size();++i)
        require(reader->read(name(i),0,kNativeExtentBytes)==files[i],"packed subset changed acknowledged bytes");
    }
    return std::pair{target->extent(),f.head->extent()};
  };
  const auto [ordinary,baseline_selector]=compare(false);
  const auto [packed,packed_selector]=compare(true);
  require(baseline_selector==packed_selector,"packed comparison changed the selector cost");
  std::cout<<"packed_subset baseline_image_bytes="<<ordinary<<" packed_image_bytes="<<packed
      <<" selector_bytes="<<packed_selector
      <<" retained="<<files.size()<<" unchanged_outliers=1 exact_cpu_reopen=1\n";
  require(packed<ordinary,"retained packing did not reduce the complete compacted image");
}

void indexed_packed_short_extents() {
  if(!store_zstd_available())return;
  constexpr StoreCompressionOptions policy{StoreCompressionMode::automatic,6,true};
  const auto inputs=packed_short_inputs(16);
  const auto names=static_cast<unsigned>(inputs.size());
  Fixture f(4096,0,true,policy);
  const auto path=[](unsigned id){return "short-"+std::to_string(id);};
  for(unsigned i=0;i<names;++i)put(*f.session,path(i),inputs[i]);
  const auto verify=[&](const NativeFilesystemSnapshot& snapshot,unsigned first=0) {
    snapshot.verify_all();
    for(auto i=first;i<names;++i)
      require(snapshot.read(path(i),0,kNativeExtentBytes)==inputs[i],"packed slice changed acknowledged bytes");
  };
  const auto compacted=[&](const NativeFilesystemSnapshot& source,unsigned role) {
    auto backing=ram(4096);
    const auto writer=NativeFilesystemWriter::compact(source,backing,id(role),policy);
    const auto checked=writer.snapshot();
    verify(checked);
    return backing->extent();
  };
  const auto resolve=[&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;};
  f.session.reset();
  const auto before=compacted(NativeVolumeHeadView::open(f.head,id(90),resolve).filesystem(),2);
  const auto head_before=f.head->stable, image_before=f.image->stable;
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  std::size_t cuts=0;
  {
    NativeGroupMaintenance maintenance(*f.session);
    const auto calls=f.image->calls;
    const auto progress=f.finish(maintenance);
    cuts=f.image->calls-calls;
    require(progress.published_groups==1 && progress.packed_reference_groups==1,
        "normal maintenance did not choose the packed slice candidate");
  }
  f.session.reset();
  const auto reopened=NativeVolumeHeadView::open(f.head,id(90),resolve);
  const auto& selected=reopened.filesystem();
  const auto after=compacted(selected,3);
  require(after<before && selected.shared_base_info().bases==1 &&
      selected.shared_base_info().members==names,"packed short extents did not save complete image bytes");

  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  const auto objects=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes});
  const detail::NativeNameIndex index(objects);
  const auto object=index.find(detail::native_extent_key(selected.stat(path(0)).inode,0));
  require(object.has_value(),"missing packed extent binding");
  const auto frame=objects.read(*object);
  require(frame.size()==80 && std::memcmp(frame.data(),"FLTXPD02",8)==0,
      "packed member retained the legacy full-extent envelope");
  for(const auto offset:{std::size_t{24},std::size_t{32},std::size_t{40},std::size_t{44},std::size_t{48}}) {
    auto malformed=frame;
    malformed.at(offset)^=std::byte{0xff};
    auto backing=image(f.image->stable,4096);
    {
      auto writer=PagedObjectStoreWriter::resume(backing,id(1),objects.info().generation,{kStoreMaxPhysicalBytes},policy);
      const StoreMutation replacement{*object,false,std::move(malformed)};
      writer.commit({&replacement,1});
    }
    const auto bad=NativeFilesystemSnapshot::open_image(backing,storage);
    rejects([&]{(void)bad.read(path(0),0,kNativeExtentBytes);},"malformed packed reference returned data");
  }

  unsigned previous=0,complete=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<cuts;++cut) {
    auto head=image(head_before,4096),backing=image(image_before,4096);
    Fixture attempt(head,backing,policy);
    NativeGroupMaintenance maintenance(*attempt.session);
    backing->failure=mode;backing->fail_at=backing->calls+cut;
    for(unsigned step=0;step<1200 && maintenance.pending();++step)(void)attempt.step(maintenance);
    require(backing->calls==backing->fail_at+1,"packed publication did not stop at the scheduled interruption");
    require(maintenance.progress().phase==Phase::failed && attempt.session->poisoned(),
        "interrupted packed publication left a writable owner");
    const auto recovered=NativeFilesystemSnapshot::open_image(image(backing->stable,4096),storage);
    verify(recovered);
    const auto members=recovered.shared_base_info().members;
    if(!members)++previous;
    else if(members==names)++complete;
    else throw std::runtime_error("interrupted packed publication exposed part of a group");
  }
  require(previous && complete,"packed interruptions did not exercise both valid checkpoints");
  faults+=previous+complete;

  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,policy));
  const auto removed=f.session->open(path(0),{true,true,true});
  f.session->set_delete(removed,true);f.session->cleanup(removed,true);f.session->close(removed);
  const auto surviving=f.session->snapshot();
  require(surviving.shared_base_info().bases==1 && surviving.shared_base_info().members==names-1,
      "removing a packed member retired a still-referenced base");
  verify(surviving,1);
  std::cout<<"indexed_packed_slices="<<names<<" before="<<before<<" after="<<after
      <<" cuts="<<previous+complete<<" previous="<<previous<<" complete="<<complete
      <<" malformed_rejected=5 surviving_bytes_verified=true\n";
}

void indexed_sampling_lookup_reuse() {
  for(const auto unit:{4096U,65536U}) {
    Fixture f(unit,4,true);
    NativeGroupMaintenance controller(*f.session);
    const auto sample=[&] {
      const auto prior=controller.progress().sampled_extents;
      const auto reads=f.image->read_calls;
      for(unsigned attempt=0;attempt<12;++attempt) {
        const auto result=f.step(controller);
        require(result.phase!=Phase::failed,"indexed sampling lookup failed");
        if(result.sampled_extents==prior+1)return f.image->read_calls-reads;
      }
      throw std::runtime_error("indexed sampling lookup skipped the next extent");
    };
    const auto first=sample(),same_checkpoint=sample();
    f.session->create_entry("directory-metadata-only",true);
    const auto new_checkpoint=sample(),next_sample=sample();
    require(same_checkpoint<first && next_sample<new_checkpoint,
        "indexed samples repeated checked metadata or reused a different checkpoint");
    const auto settled=f.finish(controller);
    require(settled.published_groups && settled.sampled_extents>=4,
        "indexed sampling lookup suppressed a profitable group");
    f.verify(4);
    std::cout<<"indexed_sampling_lookup unit="<<unit<<" first="<<first<<" same_checkpoint="<<same_checkpoint
        <<" new_checkpoint="<<new_checkpoint<<" next_sample="<<next_sample<<" cpu_exact=1\n";
  }
}

void indexed_changed_extent_discovery() {
  constexpr unsigned unrelated=1024, originals=8, batch=32;
  const auto independent=[](unsigned i){return data(1024,21001+73*i);};
  const auto name=[](unsigned i){return "unrelated-"+std::to_string(i);};
  auto head=ram(4096),image=ram(4096);
  const auto populate=[&] {
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(image,id(1),{kStoreMaxPhysicalBytes},{StoreCompressionMode::raw,1,false}));
    std::vector<NativeFileMutation> seed;
    seed.reserve(batch*2);
    const auto add=[&](const std::string& path,Bytes contents) {
      seed.push_back(file_create(path));
      seed.push_back(file_write(path,0,std::move(contents)));
    };
    for(unsigned i=0;i<originals;++i)add("f"+std::to_string(i),family(i));
    seed.push_back(file_create("incoming"));
    writer.apply(seed);
    for(unsigned first=0;first<unrelated;first+=batch) {
      seed.clear();
      for(unsigned i=first;i<first+batch;++i)add(name(i),independent(i));
      writer.apply(seed);
    }
    return writer.snapshot();
  };
  (void)NativeVolumeHeadWriter::create(head,id(90),populate());
  Fixture f(head,image);

  NativeGroupMaintenance controller(*f.session);
  const auto visits=[](const auto& p){return p.sampled_extents+p.reused_features;};
  const auto initial=f.finish(controller);
  const auto unchanged=visits(initial);
  const auto group=f.session->snapshot().shared_base_info();
  require(unchanged>=unrelated && group.bases==1 && group.members==originals,
      "initial discovery did not learn the related group and its distant neighbors");
  const auto expected=family(originals);
  const auto incoming=f.session->open("incoming",{true,true,false});
  f.session->write(incoming,0,family(originals+1));
  f.session->write(incoming,0,expected);
  f.session->cleanup(incoming,false);
  f.session->close(incoming);
  const auto changed=f.finish(controller);
  const auto work=visits(changed)-unchanged;
  const auto attached=f.session->snapshot().shared_base_info();
  require(changed.published_groups==initial.published_groups+1 && attached.bases==1 &&
      attached.members==originals+1 && work>0 && work<=3,
      "a coalesced extent change replayed the learned volume or lost its match");

  const auto unmatched=data(kNativeExtentBytes,82091);
  put(*f.session,"unmatched",unmatched);
  const auto full=f.finish(controller);
  const auto unmatched_visits=visits(full)-visits(changed);
  require(unmatched_visits>=unrelated,"unmatched changed content did not get a wider scan");

  // Overflow of the advisory history requires the ordinary scan. All
  // overwritten coordinates still belong to the same authoritative volume.
  constexpr auto edits=kNativeMaxDirtyExtents+1;
  for(unsigned i=0;i<edits;++i) {
    const auto edit=f.session->open(name(i),{true,true,false});
    const std::array replacement{std::byte{37}};
    f.session->write(edit,0,replacement);
    f.session->cleanup(edit,false);
    f.session->close(edit);
  }
  const auto overflow=f.finish(controller);
  const auto overflow_visits=visits(overflow)-visits(full);
  require(overflow_visits>=unrelated,"lost history suppressed a full discovery sweep");
  f.session.reset();
  const auto snapshot=NativeFilesystemSnapshot::open_image(image,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
  snapshot.verify_all();
  for(unsigned i=0;i<unrelated;++i) {
    auto bytes=independent(i);
    if(i<edits)bytes.front()=std::byte{37};
    require(snapshot.read(name(i),0,checked_read_size(bytes.size()))==bytes,"discovery changed an unrelated file");
  }
  for(unsigned i=0;i<originals;++i)
    require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==family(i),"extended group changed an original file");
  require(snapshot.read("incoming",0,checked_read_size(expected.size()))==expected &&
      snapshot.read("unmatched",0,checked_read_size(unmatched.size()))==unmatched,"discovery changed updated logical bytes");
  std::cout<<"changed_extent_discovery files="<<unrelated+originals+2
      <<" initial_visits="<<unchanged<<" matched_visits="<<work
      <<" unmatched_visits="<<unmatched_visits<<" overflow_visits="<<overflow_visits
      <<" coalesced=true independent_cpu_readback=true\n";
}

void advised_indexed_maintenance() {
  constexpr unsigned count=5,band_bytes=kNativeExtentBytes/8;
  Fixture f(4096,0,true);
  const auto base=family(0);
  std::vector<Bytes> original;
  for(unsigned i=0;i<count;++i) {
    auto bytes=i?anchor_search_fixture::fragmented(base,i):base;
    std::copy_n(base.begin(),band_bytes,bytes.begin());
    put(*f.session,"f"+std::to_string(i),bytes);
    original.push_back(std::move(bytes));
  }
  NativeGroupMaintenance controller(*f.session);
  detail::AnchorMatchAdvice hints;
  std::optional<NativeSharedBaseSearchReply> reply;
  for(unsigned tick=0;tick<1000;++tick) {
    const auto observed=f.clock.next();
    const auto progress=controller.advance(observed,f.clock.now,{
        count-1,reply?&*reply:nullptr});
    require(progress.phase!=Phase::failed,"advised maintenance failed");
    if(progress.published_groups)break;
    auto window=controller.search_window();
    if(!window || reply)continue;
    require(progress.search_window_ready && window.members().size()==count-1 && std::ranges::equal(window.base(),base),
        "automatic candidate was not staged for search");
    const std::array<std::uint32_t,1> counts{count-1};
    const auto quantum=anchor_match::max_members;
    const auto plan=detail::plan_anchor_match_batch(counts,quantum,anchor_match::device_bytes(quantum),count+1);
    detail::AnchorMatchBatchBuilder builder(1,plan);
    builder.append(1,window);
    const auto request=builder.finish();
    const auto& group=request.groups().front();
    hints=detail::verify_anchor_match_records(group,detail::cpu_anchor_match_records(group));
    reply.emplace(NativeSharedBaseSearchReply{std::move(window),hints});

    auto busy=f.clock.next();
    busy.foreground_pending=true;
    const auto writes=f.image->calls,reads=f.image->read_calls;
    const auto deferred=controller.advance(busy,f.clock.now,{0,&*reply});
    require(deferred.deferral==Defer::foreground && f.image->calls==writes && f.image->read_calls==reads,
        "completed search bypassed foreground admission");
  }
  const auto result=f.finish(controller);
  require(reply && result.published_groups==1 && result.advised_members_published>0 &&
      result.owned_payload_bytes==0 && !controller.search_window(),"advised automatic group did not publish and retire");
  const auto snapshot=f.session->snapshot();
  snapshot.verify_all();
  for(unsigned i=0;i<count;++i)
    require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==original[i],
        "automatic search advice changed committed bytes");
}
void collective_dense_advice() {
  constexpr auto members=4U;
  Fixture f(4096,0,true);
  const auto base=family(0);
  std::array<Bytes,members+1> originals;
  for(unsigned index=0;index<originals.size();++index) {
    auto& bytes=originals[index];
    bytes=base;
    if(index) {
      const auto changes=data(kNativeExtentBytes,8121+index);
      for(std::size_t at=4096;at<bytes.size();++at)bytes[at]^=changes[at]&std::byte{1};
    }
    put(*f.session,"f"+std::to_string(index),bytes);
  }
  NativeGroupMaintenance controller(*f.session);
  std::vector<Bytes> bodies;
  std::vector<NativePackedGroupCheck> verdicts;
  std::optional<NativeSharedBaseSearchReply> reply;
  for(unsigned tick=0;tick<1000;++tick) {
    const auto observation=f.clock.next();
    const auto progress=controller.advance(observation,f.clock.now,{members,reply?&*reply:nullptr});
    require(progress.phase!=Phase::failed,"Collective packed advice failed");
    if(progress.published_groups)break;
    const auto window=controller.search_window();
    if(!window || reply)continue;
    require(progress.search_window_ready && window.members().size()==members,
        "Collective candidate did not stage a complete group");
    for(const auto& bytes:window.members()) {
      const auto packed=detail::encode_native_group_xor(bytes,window.base(),detail::kNativeGroupBaseBit+1,1,kNativeExtentBytes);
      require(packed && packed->size()>detail::kNativeGroupMemberHeaderBytes,"Missing dense XOR fixture body");
      bodies.push_back(anchor_search_fixture::collective_advice_payload(anchor_match::CollectiveBody::packed_xor,
          std::span(*packed).subspan(detail::kNativeGroupMemberHeaderBytes)));
    }
    // Keep valid framing and make one body reconstruct the wrong plaintext.
    bodies.front().back()^=std::byte{1};
    verdicts.resize(members,NativePackedGroupCheck::pending);
    reply.emplace(NativeSharedBaseSearchReply{window,{},bodies,verdicts,NativePackedGroupMethod::collective});
  }
  const auto result=f.finish(controller);
  require(reply && result.published_groups==1 && result.advised_members_published==members-1 &&
      verdicts.front()==NativePackedGroupCheck::invalid &&
      std::ranges::count(verdicts,NativePackedGroupCheck::verified)==members-1 &&
      result.minimum_compacted_bytes_saved && !result.owned_payload_bytes && !controller.has_retained_search(),
      "Collective dense bodies did not publish with independent CPU fallback");

  f.session.reset();
  const auto original=NativeFilesystemSnapshot::open_image(f.image,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
  auto packed=ram(f.image->failure_unit);
  (void)NativeFilesystemWriter::compact(original,packed,id(2),{StoreCompressionMode::raw,1,false});
  const auto reopened=NativeFilesystemSnapshot::open_image(packed,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
  reopened.verify_all();
  for(unsigned index=0;index<originals.size();++index)
    require(reopened.read("f"+std::to_string(index),0,kNativeExtentBytes)==originals[index],
        "Collective dense advice changed recovered bytes");
  std::cout<<"collective_dense_advice cpu_fixture=true accepted="<<result.advised_members_published
      <<" rejected=1 files="<<originals.size()<<" compacted_bytes="<<packed->extent()
      <<" independent_cpu_readback=true\n";
}
enum class BatchOutcome {accepted,cpu_fallback,changed_source,memory_pressure,
  overlap_success,overlap_fallback,full_overlap_success,full_overlap_fallback};
void batched_indexed_maintenance(BatchOutcome outcome) {
  constexpr unsigned members=4,files=members+1;
  const bool full_overlap=outcome==BatchOutcome::full_overlap_success ||
      outcome==BatchOutcome::full_overlap_fallback;
  const unsigned cohorts=full_overlap?3:2,staged_count=full_overlap?1:cohorts;
  Fixture f(4096,0,true);
  std::vector<Bytes> originals;
  for(unsigned cohort=0;cohort<cohorts;++cohort) {
    const auto base=data(kNativeExtentBytes,714+cohort*5731);
    for(unsigned i=0;i<files;++i) {
      auto bytes=i?anchor_search_fixture::fragmented(base,i):base;
      std::copy_n(base.begin(),kNativeExtentBytes/8,bytes.begin());
      put(*f.session,"f"+std::to_string(originals.size()),bytes);
      originals.push_back(std::move(bytes));
    }
  }
  NativeGroupMaintenance controller(*f.session);
  NativeMaintenanceProgress progress;
  for(unsigned tick=0;tick<800;++tick) {
    const auto observed=f.clock.next();
    progress=controller.advance(observed,f.clock.now,{staged_count*members,nullptr,true});
    require(progress.phase!=Phase::failed && !progress.published_groups,"batch published before receiving advice");
    if(progress.search_batch_ready)break;
  }
  const auto windows=controller.search_batch();
  require(windows.size()==staged_count && controller.active_group_members()==staged_count*files,
      "independent indexed candidates did not fill the admitted batch");
  const auto selection=f.session->snapshot().stat("f0").inode;
  rejects([&]{(void)f.session->prepare_shared_base({selection,0},{});},
      "exclusive writer work entered an active maintenance batch");

  const std::vector<std::uint32_t> counts(staged_count,members);
  const auto quantum=anchor_match::max_members;
  const auto plan=detail::plan_anchor_match_batch(counts,quantum,anchor_match::device_bytes(quantum),staged_count*files);
  detail::AnchorMatchBatchBuilder builder(1,plan);
  for(std::size_t i=0;i<windows.size();++i)builder.append(i+1,windows[i]);
  const auto request=builder.finish();
  std::vector<detail::AnchorMatchAdvice> hints(staged_count);
  std::vector<NativeSharedBaseSearchReply> replies(staged_count);
  for(std::size_t i=0;i<windows.size();++i) {
    const auto& group=request.groups()[i];
    hints[i]=detail::verify_anchor_match_records(group,detail::cpu_anchor_match_records(group));
    replies[staged_count-1-i]={windows[i],hints[i]};
  }
  const bool changed=outcome==BatchOutcome::changed_source;
  if(changed) {
    originals.front()=data(kNativeExtentBytes,32771);
    const auto h=f.session->open("f0",{true,true,false});
    f.session->write(h,0,originals.front());f.session->cleanup(h,false);f.session->close(h);
    require(controller.search_batch().size()==1,"foreground edit did not invalidate exactly one staged group");
  }
  auto foreground=f.clock.next();
  foreground.foreground_pending=true;
  const auto io=f.image->calls,reads=f.image->read_calls;
  require(controller.advance(foreground,f.clock.now,{0,nullptr,true,replies}).deferral==Defer::foreground &&
      f.image->calls==io && f.image->read_calls==reads,"batch advice bypassed foreground admission");
  if(outcome==BatchOutcome::memory_pressure) {
    auto pressure=f.clock.next();
    pressure.physical_available=pressure.physical_total/16;
    const auto deferred=controller.advance(pressure,f.clock.now,{0,nullptr,true,replies});
    require(deferred.deferral==Defer::memory && !deferred.owned_payload_bytes &&
        !controller.active_group() && !controller.has_retained_search(),
        "batch kept preparations after losing its memory grant");
  }
  const bool overlaps=full_overlap || outcome==BatchOutcome::overlap_success ||
      outcome==BatchOutcome::overlap_fallback;
  if(overlaps) {
    const auto staged=std::span<const NativeSharedBaseSearchWindow>{windows};
    const auto prefix=staged.first(1);
    const auto unchanged=[&](std::span<const NativeSharedBaseSearchWindow> submitted,bool foreground_busy,Defer expected) {
      auto observed=f.clock.next();
      observed.foreground_pending=foreground_busy;
      const auto writes=f.image->calls, pending_reads=f.image->read_calls;
      require(controller.advance(observed,f.clock.now,{0,nullptr,true,{},submitted}).deferral==expected &&
          f.image->calls==writes && f.image->read_calls==pending_reads,"pending adviser changed a protected group");
    };
    if(!full_overlap)unchanged(staged.last(1),false,Defer::other_maintenance);
    unchanged(prefix,true,Defer::foreground);
    const auto expected_cpu=cohorts-1;
    for(unsigned tick=0;tick<800 && progress.published_groups<expected_cpu;++tick) {
      const auto observed=f.clock.next();
      progress=controller.advance(observed,f.clock.now,{0,nullptr,true,{},prefix});
      require(progress.phase!=Phase::failed && !progress.search_batch_ready &&
          !progress.checkpoints_published,"Independent CPU batching overlapped the pending adviser");
    }
    require(progress.published_groups==expected_cpu && !progress.advised_members_published &&
        controller.active_group_members()==files && controller.has_retained_search(),
        full_overlap?"a fully reserved batch blocked disjoint CPU groups":
            "unsubmitted work did not finish independently of the adviser");
    for(unsigned tick=0;tick<300;++tick) {
      const auto observed=f.clock.next();
      progress=controller.advance(observed,f.clock.now,{0,nullptr,true,{},prefix});
      require(progress.published_groups==expected_cpu && !progress.search_batch_ready &&
          controller.active_group_members()==files && controller.has_retained_search(),
          "the pending adviser lost its reserved group");
      if(progress.deferral==Defer::other_maintenance)break;
    }
    require(progress.deferral==Defer::other_maintenance,"disjoint CPU work did not park at the reservation");
  }
  const bool accepts=outcome==BatchOutcome::accepted || changed;
  const auto all_replies=std::span<const NativeSharedBaseSearchReply>{replies};
  const auto supplied=accepts?all_replies:
      (outcome==BatchOutcome::overlap_success || outcome==BatchOutcome::full_overlap_success)?all_replies.last(1):
      std::span<const NativeSharedBaseSearchReply>{};
  const auto expected=changed?1U:cohorts;
  for(unsigned tick=0;tick<800;++tick) {
    const auto observed=f.clock.next();
    progress=controller.advance(observed,f.clock.now,{0,nullptr,true,supplied});
    require(progress.phase!=Phase::failed,"staged batch failed after optional adviser completion");
    if(!controller.active_group() && progress.published_groups==expected)break;
  }
  require(progress.published_groups==expected && !controller.active_group() && !controller.has_retained_search() &&
      progress.owned_payload_bytes==0,"staged batch did not publish and retire its independent groups");
  const auto eligible_advice=members*(changed?1:supplied.size());
  const auto replaced_by_cpu=members*progress.section_reference_groups+progress.prefixed_zstd_members;
  require(progress.advised_members_published<=eligible_advice &&
      eligible_advice-progress.advised_members_published<=replaced_by_cpu,
      "batch advice fell outside its live windows or lacked a competing CPU representation");
  const auto snapshot=f.session->snapshot();
  require(snapshot.shared_base_info().bases==expected,"staged groups lost independent bases");
  snapshot.verify_all();
  for(std::size_t i=0;i<originals.size();++i)
    require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==originals[i],"batch readback differs");
}

void indexed_batch_across_scan_windows() {
  constexpr auto families=anchor_search_fixture::indexed_batch_families;
  constexpr auto expected_members=anchor_search_fixture::indexed_batch_members;
  Fixture f(4096,0,true);
  const auto originals=anchor_search_fixture::indexed_batch_files();
  for(std::size_t i=0;i<originals.size();++i)put(*f.session,"f"+std::to_string(i),originals[i]);
  NativeGroupMaintenance controller(*f.session);
  NativeMaintenanceProgress progress;
  for(unsigned tick=0;tick<2000;++tick) {
    const auto observed=f.clock.next();
    // Leave some work unfilled. Reaching the end of the scan must send the
    // partial batch without waiting for more files to appear.
    progress=controller.advance(observed,f.clock.now,{expected_members+families,nullptr,true});
    require(progress.phase!=Phase::failed && !progress.published_groups,
        "cross-window batch published before receiving advice");
    if(progress.search_batch_ready)break;
  }
  auto windows=controller.search_batch();
  require(progress.search_batch_ready && windows.size()==families,
      "batch stopped at the boundary of a scan window");
  std::size_t members=0;
  for(const auto& window:windows) {
    require(window.members().size()==kNativeMaxDirtyExtents-1,"batch changed the transaction work bound");
    members+=window.members().size();
  }
  require(members==expected_members && progress.sampled_extents==families*kNativeMaxDirtyExtents,
      "batch omitted members or rescanned source extents");

  auto pressure=f.clock.next();
  pressure.physical_available=pressure.physical_total/16;
  // The test owns independent references just like the adviser. Retire them
  // before confirming the maintenance owner's memory has been released.
  windows.clear();
  const auto deferred=controller.advance(pressure,f.clock.now,{expected_members+families,nullptr,true});
  require(deferred.deferral==Defer::memory && !deferred.owned_payload_bytes &&
      !controller.active_group() && !controller.has_retained_search(),
      "cross-window batch retained work after its resource grant contracted");
  const auto snapshot=f.session->snapshot();
  snapshot.verify_all();
  for(std::size_t i=0;i<originals.size();++i)
    require(snapshot.read("f"+std::to_string(i),0,checked_read_size(originals[i].size()))==originals[i],
        "cross-window retirement changed acknowledged data");
  std::cout<<"indexed batch scan windows="<<families<<" admitted members="<<members
      <<" source extents="<<progress.sampled_extents<<" retired under memory pressure\n";
}

void indexed_batch_reclaims_append_space() {
  require(!NativeVolumeSpace{100,25,16,0}.reclamation_worthwhile() &&
      !NativeVolumeSpace{100,25,16,17}.reclamation_worthwhile() &&
      NativeVolumeSpace{100,25,16,16}.reclamation_worthwhile(),
      "Reclamation did not price the proved append-space shortfall");
  constexpr auto members=anchor_search_fixture::indexed_batch_members;
  constexpr auto families=anchor_search_fixture::indexed_batch_families;
  const auto original=anchor_search_fixture::indexed_batch_files();
  const auto seed=[&](Fixture& fixture) {
    for(std::size_t i=0;i<original.size();++i)put(*fixture.session,"f"+std::to_string(i),original[i]);
  };
  // Reproduce the populated checkpoint with no append room. Its exact
  // footprint can change as representations and allocation improve.
  const auto occupied=[&] {
    Fixture calibration(kStoreCommitUnit,0,true);
    seed(calibration);
    return calibration.image->extent();
  }();
  Fixture f(kStoreCommitUnit,0,true,{StoreCompressionMode::raw,1,false},NativeIndexedDataLayout::extents,
      NativeVolumeHeadLayout::legacy,PagedStoreBankLayout::shared,{occupied});
  seed(f);
  const auto extent=f.image->extent();
  require(extent==occupied,"Capacity fixture changed the calibrated checkpoint");
  const auto committed=f.image->calls;
  NativeGroupMaintenance controller(*f.session);
  NativeMaintenanceProgress progress;
  for(unsigned i=0;i<2000 && !progress.search_batch_ready;++i) {
    const auto o=f.clock.next();
    progress=controller.advance(o,f.clock.now,{members+families,nullptr,true});
    require(progress.phase!=Phase::failed,"Capacity fixture did not prepare");
  }
  require(controller.search_batch().size()==families,"Capacity fixture did not retain a complete batch");
  for(unsigned i=0;i<2000 && progress.deferral!=Defer::capacity;++i) {
    const auto o=f.clock.next();
    progress=controller.advance(o,f.clock.now,{0,nullptr,true});
    require(progress.phase!=Phase::failed,"Append refusal fenced the indexed volume");
  }
  require(progress.deferral==Defer::capacity && progress.append_shortfall_bytes &&
      progress.published_groups==0 && progress.declined_groups==1 &&
      !controller.pending() && !controller.has_retained_search() && !progress.owned_payload_bytes &&
      f.image->extent()==extent && f.image->calls==committed,
      "Append refusal did not release the batch before publication");
  const auto space=f.session->indexed_volume_space();
  require(space.compression_shortfall_bytes==progress.append_shortfall_bytes && space.reclamation_worthwhile(),
      "The selected image did not offer bounded capacity reclamation");
  const auto reads=f.image->read_calls;
  for(unsigned i=0;i<4;++i) {
    const auto o=f.clock.next();
    require(controller.advance(o,f.clock.now,{members+families,nullptr,true}).deferral==Defer::capacity &&
        !controller.pending(),"Unchanged capacity refusal restarted expensive preparation");
  }
  require(f.image->calls==committed && f.image->read_calls==reads,
      "Paused capacity refusal read or modified the image");

  auto replacement=ram(kStoreCommitUnit);
  require(f.session->begin_idle_compaction(replacement,id(9)),"Capacity fixture could not start a protected rebuild");
  bool ready=false;
  for(unsigned i=0;i<4000 && !ready;++i)
    ready=f.session->advance_recompression()==NativeFileSession::RecompressionProgress::ready;
  require(ready && f.session->publish_idle_recompression().has_value() && f.image->calls==committed &&
      f.session->indexed_volume_space().free_bytes>space.free_bytes &&
      !f.session->indexed_volume_space().compression_shortfall_bytes && controller.pending(),
      "Verified reclamation did not reopen compression on the selected copy");
  // Sanitized operations can require more idle credit. Count admitted work
  // toward the progress bound, and require each idle deferral to pay down debt.
  for(unsigned admitted=0;admitted<1000 && !progress.published_groups;) {
    const auto previous_delay=progress.deferral==Defer::duty?progress.next_opportunity_delay_ms:0;
    progress=f.step(controller);
    require(progress.phase!=Phase::failed,"Compression failed after reclaiming append space");
    if(progress.deferral==Defer::duty) {
      require(progress.next_opportunity_delay_ms &&
          (!previous_delay || progress.next_opportunity_delay_ms<previous_delay),
          "Idle observations did not advance the capacity resume gate");
    } else {
      ++admitted;
    }
  }
  require(progress.published_groups!=0,"Compression did not resume after verified compaction");
  const auto snapshot=f.session->snapshot();
  snapshot.verify_all();
  for(std::size_t i=0;i<original.size();++i)
    require(snapshot.read("f"+std::to_string(i),0,checked_read_size(original[i].size()))==original[i],
        "Reclamation or resumed compression changed acknowledged bytes");
  std::cout<<"indexed capacity shortfall="<<space.compression_shortfall_bytes
      <<" free_before="<<space.free_bytes<<" source_unchanged=true resumed=true\n";
}

void indexed_partial_overlap_preserves_candidates() {
  const auto bank=data(anchor_search_fixture::indexed_sample_bank_bytes,4839);
  auto original=anchor_search_fixture::indexed_batch_files(bank);
  const auto independent=data(kNativeExtentBytes,15293);
  // Put a small independent cohort in the window containing the larger,
  // partially overlapping cohorts. Its candidate ranks below their conflict.
  for(std::size_t i=0;i<3;++i) {
    auto extent=std::span(original[i]).last(kNativeExtentBytes);
    std::ranges::copy(independent,extent.begin());
    extent[23]^=static_cast<std::byte>(i);
  }
  const auto compare=[&](bool offer_batch) {
    Fixture f(4096,0,true);
    for(std::size_t i=0;i<original.size();++i)put(*f.session,"f"+std::to_string(i),original[i]);
    NativeGroupMaintenance controller(*f.session);
    bool emitted=false;
    std::uint64_t previous_delay=0;
    unsigned admitted=0,duty_waits=0;
    while(admitted<5200 && controller.pending()) {
      const auto o=f.clock.next();
      const auto grant=offer_batch && !emitted?anchor_search_fixture::indexed_batch_members:0;
      const auto progress=controller.advance(o,f.clock.now,{grant,nullptr,offer_batch});
      require(progress.phase!=Phase::failed && progress.deferral!=Defer::capacity,"Overlap fixture did not settle");
      // The scheduler charges measured work against synthetic idle credit.
      // Bound the selection work independently of the observations that repay it.
      if(progress.deferral==Defer::duty) {
        require(progress.next_opportunity_delay_ms &&
            (!previous_delay || progress.next_opportunity_delay_ms<previous_delay),
            "Idle observations did not advance overlap admission");
        previous_delay=progress.next_opportunity_delay_ms;
        ++duty_waits;
        continue;
      }
      previous_delay=0;
      ++admitted;
      if(progress.search_batch_ready) {
        const auto windows=controller.search_batch();
        std::cout<<"indexed overlap first_batch_groups="<<windows.size()<<'\n';
        require(std::ranges::any_of(windows,[&](const auto& window) {
          return std::ranges::equal(window.base(),independent) && window.members().size()==2;
        }),"A partial overlap prevented the independent candidate from joining the batch");
        emitted=true;
      }
    }
    std::cout<<"indexed overlap batch="<<offer_batch<<" admitted="<<admitted<<" duty_waits="<<duty_waits<<'\n';
    require(!controller.pending() && emitted==offer_batch && controller.progress().published_groups,
        "Overlap fixture did not exercise its requested grouping path");
    f.session.reset();
    const auto closed=NativeVolumeHeadView::open(f.head,id(90),[&](const auto& image)->std::shared_ptr<StoreByteIo> {
      return image==id(1)?f.image:nullptr;
    });
    auto compacted=ram(4096);
    (void)NativeFilesystemWriter::compact(closed.filesystem(),compacted,id(2),{StoreCompressionMode::raw,1,false});
    auto verified=NativeFilesystemSnapshot::open_image(compacted,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    verified.verify_all();
    for(std::size_t i=0;i<original.size();++i)
      require(verified.read("f"+std::to_string(i),0,checked_read_size(original[i].size()))==original[i],"Overlap fixture changed source bytes");
    return compacted->extent();
  };
  const auto cpu=compare(false),batched=compare(true);
  require(batched<=cpu,"Staging discarded partly overlapping candidates");
  std::cout<<"indexed overlap cpu_bytes="<<cpu<<" batched_bytes="<<batched<<'\n';
}

void modular_delta_indexed_family(const Bytes& base,StoreCompressionOptions compression,bool require_delta) {
  constexpr unsigned count=9;
  Fixture f(4096,0,true,compression);
  std::vector<Bytes> original;
  for(unsigned i=0;i<count;++i) {
    original.push_back(calibrated_extent(base,i));
    put(*f.session,"f"+std::to_string(i),original.back());
  }
  const auto compact_size=[&](const auto& snapshot,unsigned identity) {
    auto output=ram(4096);
    (void)NativeFilesystemWriter::compact(snapshot,output,id(identity),compression);
    auto reopened=NativeFilesystemSnapshot::open_image(output,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    reopened.verify_all();
    for(unsigned i=0;i<count;++i)
      require(reopened.read("f"+std::to_string(i),0,kNativeExtentBytes)==original[i],
          "Modular delta compaction changed source bytes");
    return output->extent();
  };
  const auto resolve=[&](const auto& image)->std::shared_ptr<StoreByteIo> {return image==id(1)?f.image:nullptr;};
  f.session.reset();
  const auto baseline=compact_size(NativeVolumeHeadView::open(f.head,id(90),resolve).filesystem(),2);
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,compression));
  NativeGroupMaintenance controller(*f.session);
  const auto start=std::chrono::steady_clock::now();
  const auto progress=f.finish(controller);
  const auto maintenance_ns=std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now()-start).count();
  controller.cancel();
  f.session.reset();
  const auto closed=NativeVolumeHeadView::open(f.head,id(90),resolve);
  const auto grouped=compact_size(closed.filesystem(),3);
  const auto root=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes}).read(1);
  const auto capability=std::to_integer<unsigned>(root[8]);
  std::cout<<"indexed_modular_delta files="<<count<<" groups="<<progress.published_groups
      <<" capability="<<capability<<" input_bytes="<<baseline<<" output_bytes="<<grouped
      <<" maintenance_ns="<<maintenance_ns<<" cpu_readback=true\n";
  if(require_delta)require(progress.published_groups && capability==6 && grouped<baseline,
      "Automatic maintenance missed fully shifted numeric data");
}

void shifted_indexed_family(const Bytes& base,StoreCompressionOptions compression,bool corpus,bool section_shifts=false) {
  constexpr unsigned count=12;
  constexpr std::uint32_t unit=4096;
  Fixture f(unit,0,true,compression);
  std::vector<Bytes> originals;
  for(unsigned i=0;i<count;++i) {
    auto input=base;
    if(i && section_shifts) {
      constexpr std::size_t section_bytes=256;
      for(std::size_t offset=0;offset<input.size();offset+=section_bytes) {
        const auto from=input.begin()+offset;
        std::rotate(from,from+i,from+section_bytes);
      }
    } else if(i) {
      const auto prefix=7*i+1;
      std::copy_n(base.begin(),base.size()-prefix,input.begin()+prefix);
      std::fill_n(input.begin(),prefix,static_cast<std::byte>(i));
    }
    put(*f.session,"shifted"+std::to_string(i),input);
    originals.push_back(std::move(input));
  }
  std::size_t anchor_frame_bytes=0;
  if(section_shifts) {
    const detail::NativeGroupAnchorIndex anchor(base);
    for(const auto& member:std::span(originals).subspan(1)) {
      const auto frame=anchor.encode(member,base,detail::kNativeGroupBaseBit+1,1,kNativeExtentBytes);
      require(frame && detail::decode_native_group_member(*frame,base,detail::NativeGroupMethod::anchor_copies)==member,
          "Indexed copy comparison changed the member bytes");
      anchor_frame_bytes+=frame->size();
    }
  }
  const auto before=f.session->snapshot();
  const auto workload=f.session->workload_info();
  const NativeImageStorage indexed{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  const auto baseline_source=image(f.image->stable,unit);
  auto baseline=ram(unit);
  auto copied=NativeFilesystemWriter::compact(NativeFilesystemSnapshot::open_image(baseline_source,indexed),
      baseline,id(2),compression);
  copied.snapshot().verify_all();
  NativeGroupMaintenance controller(*f.session);
  const auto result=f.finish(controller);
  const auto after=f.session->snapshot();
  require(result.published_groups==1 && after.shared_base_info().members==count &&
      after.shared_base_info().bases==1 && f.session->workload_info()==workload,"shifted extents were not grouped");
  const auto root=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes}).read(1);
  if(!section_shifts)require(root[8]==std::byte{4},"shifted group did not promote the indexed capability");
  controller.cancel();
  f.session.reset();
  auto compacted=ram(unit);
  (void)NativeFilesystemWriter::compact(after,compacted,id(3),compression);
  const auto reopened=NativeFilesystemSnapshot::open_image(compacted,indexed);
  reopened.verify_all();
  for(unsigned i=0;i<count;++i) {
    const auto path="shifted"+std::to_string(i);
    require(reopened.read(path,0,kNativeExtentBytes)==originals[i] &&
        before.read(path,0,kNativeExtentBytes)==originals[i],"shifted group changed current or prior bytes");
  }
  require(compacted->extent()<baseline->extent(),"complete shifted image did not shrink");
  std::cout<<"shifted_indexed corpus="<<corpus<<" section_shifts="<<section_shifts
      <<" members="<<count<<" capability="<<std::to_integer<unsigned>(root[8])
      <<" assembled_groups="<<result.section_reference_groups<<" before_bytes="<<baseline->extent()
      <<" after_bytes="<<compacted->extent()<<" minimum_compacted_saved="<<result.minimum_compacted_bytes_saved
      <<" anchor_frame_bytes="<<anchor_frame_bytes<<'\n';
}
void xor_indexed_family(bool require_xor,bool throughout=false) {
  constexpr unsigned count=9,unit=4096;
  const StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  const NativeImageStorage indexed{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  Fixture f(unit,0,true,raw);
  const auto base=data(kNativeExtentBytes,714);
  std::array<Bytes,count> originals;
  for(unsigned member=0;member<count;++member) {
    originals[member]=base;
    if(member) {
      const auto variation=data(kNativeExtentBytes,861+member);
      // The projected case varies both middle bit planes in every band.
      const auto start=throughout?0U:kNativeExtentBytes/8;
      const auto mask=throughout?std::byte{0x30}:std::byte{1};
      for(std::size_t i=start;i<base.size();++i)
        originals[member][i]^=variation[i]&mask;
    }
    put(*f.session,"xor"+std::to_string(member),originals[member]);
  }
  const auto prior=f.session->snapshot();
  const auto baseline_source=image(f.image->stable,unit);
  auto baseline=ram(unit);
  (void)NativeFilesystemWriter::compact(NativeFilesystemSnapshot::open_image(baseline_source,indexed),
      baseline,id(2),raw);

  NativeGroupMaintenance maintenance(*f.session);
  const auto workload=f.session->workload_info();
  const auto result=f.finish(maintenance);
  const auto after=f.session->snapshot();
  const auto root=PagedObjectStoreSnapshot::open(f.image,{kStoreMaxPhysicalBytes}).read(1);
  const auto capability=std::to_integer<unsigned>(root[8]);
  require(f.session->workload_info()==workload,"XOR grouping changed user input provenance");
  maintenance.cancel();
  f.session.reset();
  auto compacted=ram(unit);
  (void)NativeFilesystemWriter::compact(after,compacted,id(3),raw);
  const auto reopened=NativeFilesystemSnapshot::open_image(compacted,indexed);
  reopened.verify_all();
  for(unsigned member=0;member<count;++member) {
    const auto path="xor"+std::to_string(member);
    require(reopened.read(path,0,kNativeExtentBytes)==originals[member] &&
        prior.read(path,0,kNativeExtentBytes)==originals[member],"XOR group changed current or prior bytes");
  }
  if(require_xor)
    require(capability==5 && result.published_groups==1 && reopened.shared_base_info().members==count &&
        reopened.shared_base_info().bases==1 && compacted->extent()<baseline->extent()/2,
        "automatic indexed XOR group was absent or missed its expected size");
  std::cout<<"indexed_xor throughout="<<throughout<<" capability="<<capability
      <<" members="<<reopened.shared_base_info().members
      <<" logical_bytes="<<count*kNativeExtentBytes<<" before_bytes="<<baseline->extent()
      <<" after_bytes="<<compacted->extent()<<" groups="<<result.published_groups
      <<" accounted_savings="<<result.minimum_compacted_bytes_saved<<'\n';
}
void xor_reference_selection(anchor_search_fixture::IndexedBatchPattern pattern) {
  using Pattern=anchor_search_fixture::IndexedBatchPattern;
  constexpr unsigned count=9,unit=4096;
  const StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  const NativeImageStorage indexed{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  const bool full=pattern==Pattern::xor_full_reference;
  std::array<Bytes,count> originals;
  const auto base=data(kNativeExtentBytes,74181);
  for(unsigned i=0;i<count;++i) {
    originals[i]=base;
    if(full)anchor_search_fixture::apply_full_reference_variation(originals[i],base,i,count);
    else if(pattern==Pattern::xor_sparse_reference)anchor_search_fixture::apply_sparse_reference_variation(originals[i],i,count);
    else if(pattern==Pattern::xor_tile_reference)anchor_search_fixture::apply_tile_reference_variation(originals[i],i,count);
    else anchor_search_fixture::apply_reference_variation(originals[i],i);
  }
  const auto run=[&](bool automatic) {
    Fixture f(unit,0,true,raw);
    for(unsigned i=0;i<count;++i)put(*f.session,"r"+std::to_string(i),originals[i]);
    const auto before=f.session->snapshot();
    const auto workload=f.session->workload_info();
    if(automatic) {
      NativeGroupMaintenance controller(*f.session);
      if(full) {
        for(unsigned opportunity=0;opportunity<4*count && !controller.progress().cpu_reference_pairs;++opportunity)
          f.step(controller);
        require(controller.progress().cpu_reference_pairs==1,"CPU pricing did not start one pair at a time");
        auto foreground=f.clock.next();
        foreground.foreground_pending=true;
        const auto reads=f.image->read_calls,writes=f.image->calls;
        const auto deferred=controller.advance(foreground,f.clock.now);
        require(deferred.deferral==Defer::foreground && deferred.cpu_reference_pairs==1 &&
            f.image->read_calls==reads && f.image->calls==writes,"CPU pricing did not yield to foreground work");
      }
      const auto result=f.finish(controller);
      require(result.published_groups==1,"Automatic reference did not publish one group");
      if(full)require(result.cpu_reference_pairs==32 && result.reselected_reference_groups==1,
          "The complete search did not improve the sampled reference");
    }else {
      // Apply the same encoder and publication checks using the first extent.
      std::array<NativeExtentSelection,count> group;
      for(unsigned i=0;i<count;++i)group[i]={before.stat("r"+std::to_string(i)).inode,0};
      auto work=f.session->prepare_shared_base(group.front(),group);
      bool ready=false;
      for(unsigned step=0;step<4*count && !ready;++step)ready=f.session->advance_shared_base(work);
      require(ready && f.session->finish_shared_base(work).applied,"First-reference control failed to publish");
    }
    const auto after=f.session->snapshot();
    require(after.shared_base_info().members==count && after.shared_base_info().bases==1 &&
        f.session->workload_info()==workload,"Reference choice changed the group or its input accounting");
    f.session.reset();
    auto packed=ram(unit);
    (void)NativeFilesystemWriter::compact(after,packed,id(2),raw);
    const auto reopened=NativeFilesystemSnapshot::open_image(packed,indexed);
    reopened.verify_all();
    for(unsigned i=0;i<count;++i) {
      const auto path="r"+std::to_string(i);
      require(reopened.read(path,0,kNativeExtentBytes)==originals[i] &&
          before.read(path,0,kNativeExtentBytes)==originals[i],"Reference choice altered current or prior bytes");
    }
    return packed->extent();
  };
  const auto first=run(false),selected=run(true);
  require(selected<first,"Automatic reference did not improve the complete image");
  const auto label=full?"xor_full_reference":pattern==Pattern::xor_sparse_reference?"xor_sparse_reference":
      pattern==Pattern::xor_tile_reference?"xor_tile_reference":"xor_reference";
  std::cout<<label<<" members="<<count
      <<" first_bytes="<<first<<" selected_bytes="<<selected
      <<" byte_exact=true\n";
}
void xor_reference_decline_fallback() {
  constexpr std::size_t count=3,sites=8,tile_bytes=256,spacing=kNativeExtentBytes/(sites*tile_bytes);
  constexpr std::size_t bands=16,band_bytes=64,band_spacing=kNativeExtentBytes/bands;
  Fixture f(4096,0,true);
  const auto base=data(kNativeExtentBytes,73217);
  std::array<Bytes,count> originals{base,base,base};
  const auto variation=data(kNativeExtentBytes,31804);
  for(std::size_t i=0;i<base.size();++i)
    originals[i<base.size()/2?1:2][i]^=variation[i];
  for(std::size_t band=0;band<bands;++band) {
    // Preserve the shared masked signature without introducing long copies
    // between members whose nonmatching halves contain independent bytes.
    for(std::size_t i=0;i<band_bytes;++i) {
      const auto offset=band*band_spacing+i;
      originals[1][offset]=base[offset]^(i%2?std::byte{0x80}:std::byte{});
      originals[2][offset]=originals[1][offset]^std::byte{0x80};
    }
  }
  const auto second=data(kNativeExtentBytes,89325),third=data(kNativeExtentBytes,61773);
  for(std::size_t site=0;site<sites;++site) {
    // The second member shares one plane with each of the other members in
    // the sampled tiles. Those few matches cannot pay for an encoded frame
    // between the second and third members.
    const auto offset=(site*spacing+2*((site*7)%(spacing/2))+1)*tile_bytes;
    for(std::size_t i=offset;i<offset+tile_bytes;++i) {
      originals[1][i]=(second[i]&~std::byte{2})|(base[i]&std::byte{2});
      originals[2][i]=(third[i]&~std::byte{1})|(originals[1][i]&std::byte{1});
    }
  }
  for(std::size_t i=0;i<count;++i)put(*f.session,"r"+std::to_string(i),originals[i]);
  NativeGroupMaintenance controller(*f.session);
  const auto result=f.finish(controller);
  const auto snapshot=f.session->snapshot();
  require(result.published_groups==1 && result.declined_groups>=1 &&
      snapshot.shared_base_info().members==count,"Declined estimate suppressed the first reference");
  snapshot.verify_all();
  for(std::size_t i=0;i<count;++i)
    require(snapshot.read("r"+std::to_string(i),0,kNativeExtentBytes)==originals[i],
        "Reference fallback changed file contents");
  std::cout<<"xor_reference_fallback declined="<<result.declined_groups<<" groups="<<result.published_groups
      <<" byte_exact=true\n";
}
void indexed_group_with_outlier() {
  constexpr unsigned related=4;
  Fixture f(4096,0,true);
  std::array<Bytes,related+1> originals;
  const auto base=family(0);
  for(unsigned i=0;i<related;++i) {
    originals[i]=base;
    const auto variation=data(base.size(),917+4627*i);
    for(std::size_t at=0;at<base.size();++at)
      originals[i][at]^=static_cast<std::byte>(std::to_integer<unsigned>(variation[at])%3);
  }
  auto& outlier=originals.back();
  outlier=data(kNativeExtentBytes,435187);
  // Match one sampled masked-XOR signature. Outside those 16 short ranges
  // the unrelated extents have no common byte runs or complete bit planes.
  for(std::size_t sample=0;sample<16;++sample) {
    const auto start=sample*kNativeExtentBytes/16;
    for(std::size_t at=start;at<start+64;++at)outlier[at]=base[at]^std::byte{3};
  }
  for(unsigned i=0;i<originals.size();++i)put(*f.session,"outlier-"+std::to_string(i),originals[i]);

  NativeGroupMaintenance controller(*f.session);
  bool saw_full_window=false;
  for(unsigned tick=0;tick<1200 && !controller.progress().published_groups;++tick) {
    const auto observation=f.clock.next();
    const auto result=controller.advance(observation,f.clock.now,{related,nullptr});
    require(result.phase!=Phase::failed,"outlier proposal failed");
    if(const auto window=controller.search_window()) {
      if(window.members().size()==related && std::ranges::any_of(window.members(),[&](const auto& member) {
        return member==outlier;
      }))saw_full_window=true;
    }
  }
  const auto result=f.finish(controller);
  const auto snapshot=f.session->snapshot();
  require(saw_full_window && result.published_groups==1 && result.declined_groups>0 &&
      result.minimum_compacted_bytes_saved>0 && snapshot.shared_base_info().members==related,
      "strong members were lost or the outlier joined the published group");
  snapshot.verify_all();
  for(unsigned i=0;i<originals.size();++i)
    require(snapshot.read("outlier-"+std::to_string(i),0,kNativeExtentBytes)==originals[i],
        "subset publication changed file bytes");
  std::cout<<"indexed_group_outlier members="<<snapshot.shared_base_info().members
      <<" declined="<<result.declined_groups<<" byte_exact=true\n";
}
void automatic_and_extension(std::uint32_t unit,bool indexed=false) {
  Fixture f(unit,8,indexed);const auto workload=f.session->workload_info();NativeGroupMaintenance original(*f.session);
  rejects([&]{NativeGroupMaintenance duplicate(*f.session);},"duplicate controller admitted");
  auto controller=std::move(original);require(original.progress().phase==Phase::failed,"moved controller stayed live");
  auto result=f.finish(controller);f.verify(8);
  require(result.published_groups==1 && result.minimum_compacted_bytes_saved>0 && result.retained_history_bytes_added>0,
      "related files not grouped as one beneficial group");
  require(f.session->snapshot().shared_base_info().members==8 && f.session->snapshot().shared_base_info().bases==1 &&
      f.session->workload_info()==workload,"grouping changed provenance or fragmented family");
  const auto reads=f.image->read_calls,calls=f.image->calls,attempts=result.attempted_groups;
  for(unsigned i=0;i<100;++i)require(f.step(controller).phase==Phase::idle,"unchanged source did not stay idle");
  require(f.image->read_calls==reads && f.image->calls==calls,"unchanged opportunities performed backing I/O");
  put(*f.session,"f8",family(8));const auto input=f.session->workload_info();result=f.finish(controller);f.verify(9);
  require(result.published_groups==2 && f.session->snapshot().shared_base_info().members==9 && f.session->snapshot().shared_base_info().bases==1,
      "new related file did not merge into protected existing group");
  require(f.session->workload_info()==input && result.attempted_groups>attempts,"regrouping minted input");
  std::cout<<"automatic_groups indexed="<<indexed<<" unit="<<unit<<" published="<<result.published_groups<<" sampled="<<result.sampled_extents
      <<" reused="<<result.reused_features<<" minimum_compacted_saved="<<result.minimum_compacted_bytes_saved<<'\n';
}
void admission() {
  Fixture f(4096,4);NativeGroupMaintenance controller(*f.session);
  const auto reads=f.image->read_calls,calls=f.image->calls;
  for(unsigned variant=0;variant<12;++variant) {
    auto o=f.clock.next();const auto now=f.clock.now;
    if(variant==0) {o.valid=false;}
    if(variant==1) {o.captured_ms=now+1;}
    if(variant==2) {o.captured_ms=now-251;}
    if(variant==3) {o.physical_total=0;}
    if(variant==4) {o.physical_available=o.physical_total+1;}
    if(variant==5) {o.commit_limit=0;}
    if(variant==6) {o.commit_available=o.commit_limit+1;}
    if(variant==7) {o.cpu_total_ticks=0;}
    if(variant==8) {o.cpu_busy_ticks=1001;}
    if(variant==9) {o.cpu_window_ms=0;}
    if(variant==10) {o.cpu_window_ms=2001;}
    if(variant==11) {o.captured_ms=0;}
    require(controller.advance(o,now).deferral==Defer::observation,"bad observation admitted");
  }
  auto o=f.clock.next();o.foreground_pending=true;require(controller.advance(o,f.clock.now).deferral==Defer::foreground,"foreground queue ignored");
  o=f.clock.next();o.cpu_busy_ticks=126;require(controller.advance(o,f.clock.now).deferral==Defer::cpu,"busy CPU admitted");
  o=f.clock.next();o.physical_available=0;require(controller.advance(o,f.clock.now).deferral==Defer::memory,"pressure admitted");
  require(f.image->read_calls==reads && f.image->calls==calls,"refused observations performed I/O");
  o=f.clock.next();controller.advance(o,f.clock.now);const auto sampled=controller.progress().sampled_extents;
  require(controller.advance(o,f.clock.now).deferral==Defer::observation && controller.progress().sampled_extents==sampled,"replayed observation admitted");
  const auto snapshot=f.session->snapshot();std::vector<NativeExtentSelection> keys;
  for(unsigned i=0;i<4;++i)keys.push_back({snapshot.stat("f"+std::to_string(i)).inode,0});
  auto explicit_work=f.session->prepare_shared_base(keys.front(),keys);const auto before=f.image->read_calls;
  require(f.step(controller).deferral==Defer::other_maintenance && f.image->read_calls==before,"competing work was not deferred");
  explicit_work.cancel();f.finish(controller);f.verify(4);
}
void continued_preparation_admission() {
  Fixture f(4096,8,true);
  NativeMaintenancePolicy policy;policy.work_share_ppm=50000;
  NativeGroupMaintenance controller(*f.session,policy);
  auto seen=f.clock.next();
  controller.advance(seen,f.clock.now);
  const auto held_reads=f.image->read_calls,held_writes=f.image->calls;
  auto invalid=f.clock.next();invalid.continued=true;
  require(controller.advance(invalid,f.clock.now).deferral==Defer::observation &&
      f.image->read_calls==held_reads && f.image->calls==held_writes,"Continuation advanced its CPU capture");

  unsigned continued=0;
  for(unsigned sample=0;sample<128 && controller.progress().phase!=Phase::publishing;++sample) {
    seen=f.clock.next();
    auto result=controller.advance(seen,f.clock.now);
    require(result.phase!=Phase::failed,"Live group preparation failed");
    for(unsigned step=0;step<16 && result.deferral==Defer::none &&
        result.phase!=Phase::publishing && result.phase!=Phase::idle;++step) {
      auto reuse=seen;reuse.sequence=++f.clock.sequence;reuse.continued=true;
      const auto image_calls=f.image->calls,head_calls=f.head->calls;
      result=controller.advance(reuse,f.clock.now);
      require(result.phase!=Phase::failed && f.image->calls==image_calls && f.head->calls==head_calls,
          "Continued preparation changed backing storage");
      if(result.deferral==Defer::none)++continued;
    }
  }
  require(continued && controller.progress().phase==Phase::publishing,"Continuation did not reach prepared group");
  auto reuse=seen;reuse.sequence=++f.clock.sequence;reuse.continued=true;
  const auto image_calls=f.image->calls,head_calls=f.head->calls;
  require(controller.advance(reuse,f.clock.now).deferral==Defer::observation &&
      f.image->calls==image_calls && f.head->calls==head_calls,"Reused CPU capture published a group");
  reuse.sequence=++f.clock.sequence;reuse.foreground_pending=true;
  require(controller.advance(reuse,f.clock.now).deferral==Defer::foreground &&
      f.image->calls==image_calls && f.head->calls==head_calls,"Continued work ignored foreground activity");
  const auto complete=f.finish(controller);
  require(complete.published_groups==1,"Fresh observation did not publish prepared group");
  f.verify(8);
}
void rejected_observation_drops_duty_delay() {
  Fixture f(4096,32,true);
  NativeMaintenancePolicy policy;
  policy.work_share_ppm=1;
  NativeGroupMaintenance controller(*f.session,policy);
  auto observed=f.clock.next();
  auto progress=controller.advance(observed,observed.captured_ms);
  // Each new sample earns one nanosecond of credit. Reach a real duty
  // deferral without relying on host scheduling or a long wall-clock wait.
  for(unsigned i=0;i<64 && progress.deferral!=Defer::duty && controller.pending();++i) {
    ++observed.sequence;
    ++observed.captured_ms;
    progress=controller.advance(observed,observed.captured_ms);
  }
  require(progress.deferral==Defer::duty && progress.next_opportunity_delay_ms,
      "The fixture did not establish an outstanding duty estimate");
  const auto reads=f.image->read_calls,writes=f.image->calls;
  const auto stale=controller.advance(observed,observed.captured_ms);
  require(stale.deferral==Defer::observation && !stale.next_opportunity_delay_ms,
      "Rejected observation retained a previous duty delay");
  ++observed.sequence;
  ++observed.captured_ms;
  const auto fresh=controller.advance(observed,observed.captured_ms);
  require(fresh.deferral==Defer::duty && fresh.next_opportunity_delay_ms &&
      f.image->read_calls==reads && f.image->calls==writes,
      "Reporting a refused observation erased outstanding duty credit");
  std::cout<<"observation_retry stale_delay_cleared=1 remaining_duty_preserved=1 backing_io=0\n";
}
void negative_cache_and_incompressible() {
  Fixture f(4096,2);const auto snapshot=f.session->snapshot();
  const std::array<NativeExtentSelection,2> keys{{{snapshot.stat("f0").inode,0},{snapshot.stat("f1").inode,0}}};
  auto optimized=f.session->prepare_shared_base(keys.front(),keys);
  bool prepared=false;
  for(std::size_t step=0;step<4*keys.size() && !prepared;++step)
    prepared=f.session->advance_shared_base(optimized);
  require(prepared && f.session->finish_shared_base(optimized).applied,"negative fixture not already optimized");
  NativeGroupMaintenance controller(*f.session);const auto state=f.finish(controller);
  require(state.published_groups==0 && state.declined_groups>0,"unprofitable pair published");
  const auto reads=f.image->read_calls,calls=f.image->calls;
  for(unsigned i=0;i<50;++i)f.step(controller);
  require(f.image->read_calls==reads && f.image->calls==calls,"negative source repeated I/O");
  f.session->create_entry("empty");const auto before=controller.progress();const auto after=f.finish(controller);
  require(after.sampled_extents==before.sampled_extents && after.attempted_groups==before.attempted_groups,
      "metadata-only change repeated content sampling/failed group");
  Fixture other(4096,0);put(*other.session,"a",data(kNativeExtentBytes,1));put(*other.session,"b",data(kNativeExtentBytes,2));
  NativeGroupMaintenance no_match(*other.session);const auto result=other.finish(no_match);
  require(result.published_groups==0 && result.attempted_groups==0 && result.sampled_extents==2,"unrelated data incorrectly nominated");
}
void ownership_and_pressure() {
  Fixture f(4096,4);NativeGroupMaintenance controller(*f.session);
  for(unsigned i=0;i<1000 && controller.progress().owned_payload_bytes==0;++i)f.step(controller);
  require(controller.progress().owned_payload_bytes>0,"no private work to pressure");
  auto observation=f.clock.next();observation.commit_available=0;const auto writes=f.image->writes;
  const auto refused=controller.advance(observation,f.clock.now);
  require(refused.deferral==Defer::memory && refused.owned_payload_bytes==0 && f.image->writes==writes,"pressure retained buffers or wrote data");
  NativeFileSession moved=std::move(*f.session);f.session.reset();f.session.emplace(std::move(moved));f.finish(controller);f.verify(4);
  const auto reads=f.image->read_calls;f.session.reset();require(f.step(controller).phase==Phase::failed && f.image->read_calls==reads,"expired session accessed data");
  Fixture next(4096,2);NativeGroupMaintenance cancelled(*next.session);cancelled.cancel();
  require(next.step(cancelled).phase==Phase::failed,"cancelled controller restarted");NativeGroupMaintenance replacement(*next.session);next.finish(replacement);
}
void foreground_change_during_preparation() {
  Fixture f(4096,4);NativeGroupMaintenance controller(*f.session);
  for(unsigned i=0;i<1000 && controller.progress().owned_payload_bytes==0;++i)f.step(controller);
  require(controller.progress().owned_payload_bytes>0,"no prepared content to invalidate");
  const auto replacement=data(kNativeExtentBytes,919);
  auto handle=f.session->open("f0",{true,true,false});f.session->write(handle,0,replacement);
  f.session->cleanup(handle,false);f.session->close(handle);
  const auto sampled=controller.progress().sampled_extents;
  const auto result=f.finish(controller);const auto snapshot=f.session->snapshot();
  require(result.sampled_extents>sampled && result.published_groups==1,"changed content was not resampled and reconciled");
  require(snapshot.read("f0",0,kNativeExtentBytes)==replacement,"stale prepared group overwrote foreground content");
  for(unsigned i=1;i<4;++i)require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==family(i),"reconciled group changed other data");
  require(snapshot.shared_base_info().members==3,"unrelated replacement entered stale group");snapshot.verify_all();
}
void indexed_scan_windows() {
  Fixture f(4096,0,true);NativeGroupMaintenance controller(*f.session);
  require(!controller.pending(),"empty indexed volume requested discovery");
  constexpr unsigned count=2*kNativeMaxDirtyExtents+3;
  constexpr std::uint64_t sparse_offset=1ULL<<38;
  f.session->create_entry("churn");
  auto churn=f.session->open("churn",{true,true,true});
  Bytes expected{std::byte{0x40}};
  f.session->write(churn,sparse_offset,expected);
  require(!controller.pending(),"one sparse extent requested a group");
  for(unsigned i=0;i<count;++i)put(*f.session,"f"+std::to_string(i),family(i));
  require(controller.pending(),"indexed volume did not request discovery");
  std::uint64_t max_scan_bytes=0;unsigned rewrites=0;
  for(unsigned i=0;i<1000 && controller.progress().published_groups==0;++i) {
    if(i%11==0) {
      expected[0]^=std::byte{1};f.session->write(churn,sparse_offset,expected);++rewrites;
    }
    const auto reads=f.image->read_bytes;const auto prior=controller.progress();
    const auto state=f.step(controller);
    require(state.phase!=Phase::failed,"indexed discovery failed while advancing a live cursor");
    if(prior.phase==Phase::scanning || prior.phase==Phase::candidates)
      max_scan_bytes=(std::max)(max_scan_bytes,f.image->read_bytes-reads);
  }
  require(controller.progress().published_groups!=0 && rewrites>1,"indexed cursor did not reach a family under foreground writes");
  const auto final=f.finish(controller);
  require(final.published_groups>=3 && final.minimum_compacted_bytes_saved>0 && max_scan_bytes<1024*1024,
      "indexed batching, sizing or one-extent scan bound failed");
  auto snapshot=f.session->snapshot();
  require(snapshot.shared_base_info().members==count && snapshot.shared_base_info().bases==1,
      "indexed windows failed to extend one immutable base");
  require(snapshot.read("churn",sparse_offset,1)==expected,"background scan changed sparse foreground bytes");
  f.verify(count);
  f.session->rename(churn,"renamed");
  f.session->cleanup(churn,false);f.session->close(churn);
  f.session->create_entry("empty");
  const auto reads=f.image->read_calls,calls=f.image->calls;
  require(!controller.pending() && f.step(controller).phase==Phase::idle &&
      f.image->read_calls==reads && f.image->calls==calls,"indexed metadata changes restarted payload discovery");
  std::cout<<"indexed_scan members="<<count<<" published_groups="<<final.published_groups<<" foreground_rewrites="<<rewrites
      <<" max_scan_read_bytes="<<max_scan_bytes<<" lower_bound_savings="<<final.minimum_compacted_bytes_saved<<'\n';
}
void indexed_stale_binding_and_padding() {
  Fixture f(4096,4,true);NativeGroupMaintenance controller(*f.session);
  for(unsigned i=0;i<1000 && controller.progress().phase!=Phase::candidates;++i)f.step(controller);
  require(controller.progress().phase==Phase::candidates,"indexed sample window was not ready");
  auto handle=f.session->open("f0",{true,true,false});
  const auto changed=data(kNativeExtentBytes,449);
  f.session->write(handle,0,changed);f.session->cleanup(handle,false);f.session->close(handle);
  for(unsigned i=0;i<1000 && !controller.active_group();++i)f.step(controller);
  require(controller.active_group(),"saved candidate did not reach its generation check");
  const auto reads=f.image->read_bytes,calls=f.image->calls;
  for(unsigned i=0;i<1000 && controller.active_group();++i)f.step(controller);
  require(!controller.active_group() && f.image->read_bytes-reads<kNativeExtentBytes && f.image->calls==calls &&
      !f.session->poisoned(),"a changed sampled base was decoded or published");
  (void)f.finish(controller);
  auto view=f.session->snapshot();
  require(view.shared_base_info().members==3 && view.read("f0",0,kNativeExtentBytes)==changed,
      "stale sample caused incomplete recovery or changed the acknowledged bytes");
  view.verify_all();
  Fixture small(4096,0,true);
  put(*small.session,"first",data(128,1));put(*small.session,"second",data(192,2));
  NativeGroupMaintenance padding(*small.session);const auto result=small.finish(padding);
  require(result.sampled_extents==2 && result.attempted_groups==0,"zero-padded bands nominated unrelated small files");
}
void publication_faults(std::uint32_t unit) {
  Fixture original(unit,4);const auto bytes=original.image->stable,head=original.head->stable;original.session.reset();
  auto setup=[&](const auto& data_io,const auto& control){return NativeFileSession::resume_volume(control,id(90),1,
      [&](const auto&)->std::shared_ptr<StoreByteIo>{return data_io;},{StoreCompressionMode::raw,1,false});};
  auto advance_ready=[&](auto& controller,Clock& clock){for(unsigned i=0;i<1000;++i){const auto o=clock.next();const auto result=controller.advance(o,clock.now);
    if(result.phase==Phase::publishing)return;}throw std::runtime_error("publication phase not reached");};
  auto probe=image(bytes,unit),probe_head=image(head,unit);std::size_t cuts=0;
  {auto session=setup(probe,probe_head);NativeGroupMaintenance controller(session);Clock clock;advance_ready(controller,clock);const auto start=probe->calls;
    for(unsigned i=0;i<1000 && controller.progress().published_groups==0;++i){const auto o=clock.next();controller.advance(o,clock.now);}
    require(controller.progress().published_groups==1,"probe did not publish");cuts=probe->calls-start;}
  require(cuts>3 && cuts<256,"automatic publication fault envelope");
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<cuts;++cut) {
    auto data_io=image(bytes,unit),control=image(head,unit);
    {auto session=setup(data_io,control);NativeGroupMaintenance controller(session);Clock clock;advance_ready(controller,clock);
      data_io->failure=mode;data_io->fail_at=data_io->calls+cut;
      for(unsigned i=0;i<1000 && controller.progress().phase!=Phase::failed;++i){const auto o=clock.next();controller.advance(o,clock.now);}
      const auto result=controller.progress();
      require(data_io->calls==data_io->fail_at+1,"automatic publication did not stop at the scheduled interruption");
      require(result.phase==Phase::failed && result.owned_payload_bytes==0 && session.poisoned(),
          "failed automatic publication stayed active");
      const auto calls=data_io->calls,reads=data_io->read_calls;
      for(unsigned i=0;i<5;++i){const auto next=clock.next();controller.advance(next,clock.now);}
      require(data_io->calls==calls && data_io->read_calls==reads,"failed source retried I/O");}
    data_io->live=data_io->stable;
    auto snapshot=NativeFilesystemSnapshot::open_image(data_io,{NativeImageKind::paged,kStoreMaxPhysicalBytes});
    for(unsigned i=0;i<4;++i)require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==family(i),"automatic fault lost file data");
    snapshot.verify_all();++faults;
  }
  std::cout<<"automatic_group_faults unit="<<unit<<" cuts="<<cuts<<" modes=3\n";
}
void reopen_indexed(Fixture& fixture,const std::shared_ptr<Ram>& advice,std::uint64_t sequence) {
  fixture.session.reset();
  fixture.session.emplace(NativeFileSession::resume_closed_indexed_volume(fixture.head,id(90),1,
      [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?fixture.image:nullptr;},
      {StoreCompressionMode::raw,1,false}));
  require(fixture.session->resume_budgeted_optimization_area(advice,sequence).phase==NativeOptimizationPhase::ready,
      "indexed scan advice could not be rebound after closing");
}
void finish_pending(Fixture& fixture,NativeGroupMaintenance& controller,PacingLoopEvidence* pacing=nullptr) {
  for(unsigned i=0;i<6000&&controller.pending();++i) {
    const auto progress=fixture.step(controller);
    require(progress.phase!=Phase::failed,"indexed scan stopped");
    if(pacing)pacing->observe(progress.deferral);
  }
  require(!controller.pending(),"indexed scan did not finish");
}
void persistent_indexed_scan() {
  constexpr unsigned count=static_cast<unsigned>(kNativeMaxDirtyExtents)+9;
  Fixture f(4096,0,true);
  auto advice=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "reserved indexed scan advice unavailable");
  for(unsigned i=0;i<count;++i)put(*f.session,"f"+std::to_string(i),family(i));
  // Sparse all-zero data supplies genuine accepted input without changing the
  // similarity window. Each operation is below the native transaction limit.
  put(*f.session,"sparse-a",Bytes(kOptimizationGroupScanInputBytes/2));
  put(*f.session,"sparse-b",Bytes(kOptimizationGroupScanInputBytes/2));
  {
    NativeGroupMaintenance controller(*f.session);
    for(unsigned i=0;i<3500&&controller.progress().checkpoints_published==0;++i)
      require(f.step(controller).phase!=Phase::failed,"initial indexed scan failed");
    require(controller.progress().checkpoints_published==1 && controller.pending(),
        "indexed scan did not durably checkpoint its first window");
  }
  const auto partial=read_optimization_state(*advice,id(90));
  require(partial.code==OptimizationReadCode::available && !partial.degraded && partial.state.group_scan &&
      !partial.state.group_scan->complete && !partial.state.group_scan->revisit &&
      partial.state.settled_input_bytes==kOptimizationGroupScanInputBytes &&
      std::ranges::any_of(partial.state.group_scan->representatives,[](const auto& item){return item.exact_base;}),
      "first scan checkpoint lacks a checked reusable representation");
  auto old_checkpoint=image(advice->stable,4096);
  reopen_indexed(f,advice,partial.sequence);
  std::uint64_t resumed_samples=0;
  {
    NativeGroupMaintenance controller(*f.session);
    finish_pending(f,controller);
    const auto state=controller.progress();resumed_samples=state.sampled_extents;
    require(state.checkpoints_restored==1 && state.checkpoints_published==1 &&
        state.published_groups==1 && resumed_samples<count-kNativeMaxDirtyExtents+3,
        "reopened discovery repeated the old window or lost its shared base");
    const auto actual=f.session->snapshot().shared_base_info();
    require(actual.bases==1&&actual.members==count,"reopened discovery did not extend the existing group");
  }
  f.verify(count);
  const auto completed=read_optimization_state(*advice,id(90));
  require(completed.state.group_scan && completed.state.group_scan->complete &&
      completed.state.settled_input_bytes==2*kOptimizationGroupScanInputBytes &&
      completed.sequence==partial.sequence+1,"completion or durable write charge is missing");
  reopen_indexed(f,advice,completed.sequence);
  {
    NativeGroupMaintenance controller(*f.session);
    const auto writes=advice->writes;finish_pending(f,controller);
    require(controller.progress().checkpoints_restored==1 && controller.progress().sampled_extents==0 &&
        advice->writes==writes,"completed unchanged scan repeated sampling or wrote state");
  }
  const auto replacement=data(kNativeExtentBytes,809);
  auto handle=f.session->open("f0",{true,true,false});f.session->write(handle,0,replacement);
  f.session->cleanup(handle,false);f.session->close(handle);
  reopen_indexed(f,old_checkpoint,partial.sequence);
  {
    NativeGroupMaintenance controller(*f.session);finish_pending(f,controller);
    require(controller.progress().checkpoints_restored==1 && controller.progress().sampled_extents>=count,
        "changed prefix was skipped after resuming an older cursor");
    const auto snapshot=f.session->snapshot();
    require(snapshot.read("f0",0,kNativeExtentBytes)==replacement,"older checkpoint changed replacement bytes");
    for(unsigned i=1;i<count;++i)
      require(snapshot.read("f"+std::to_string(i),0,kNativeExtentBytes)==family(i),"older checkpoint changed a peer");
    snapshot.verify_all();
  }
  std::cout<<"persistent_indexed_scan total="<<count<<" resumed_samples="<<resumed_samples
      <<" checkpoint_store_bytes="<<advice->extent()<<" write_cost="<<kOptimizationAreaBytes<<'\n';
}
void retain_distant_indexed_candidate(bool projected=false) {
  constexpr auto prefix=2*kNativeMaxDirtyExtents;
  Fixture f(4096,0,true);
  auto advice=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "long-range discovery advice unavailable");
  const auto initial_advice_bytes=advice->write_bytes;
  put(*f.session,"original",family(0));
  for(std::size_t i=1;i<prefix;++i)
    put(*f.session,"unrelated-"+std::to_string(i),data(kNativeExtentBytes,static_cast<unsigned>(3000+i)));
  auto distant=projected?family(0):family(1);
  if(projected) {
    const auto variation=data(kNativeExtentBytes,9121);
    for(std::size_t i=0;i<distant.size();++i)distant[i]^=variation[i]&std::byte{0x30};
  }
  put(*f.session,"distant",distant);
  put(*f.session,"sparse-funding",Bytes(kOptimizationGroupScanInputBytes/2));
  const auto original_inode=f.session->snapshot().stat("original").inode;
  {
    NativeGroupMaintenance controller(*f.session);
    for(unsigned expected=1;expected<=2;++expected) {
      for(unsigned tick=0;tick<3500&&controller.progress().checkpoints_published<expected;++tick)
        require(f.step(controller).phase!=Phase::failed,"long-range discovery failed");
      require(controller.progress().checkpoints_published==expected &&
          controller.progress().attempted_groups==0 && controller.pending(),
          "unrelated windows did not checkpoint before reaching the distant member");
      require(advice->stable.at(7)==std::byte{'5'},"checkpoint did not retain projected samples");
    }
  }
  const auto saved=read_optimization_state(*advice,id(90));
  require(saved.code==OptimizationReadCode::available && !saved.degraded && saved.state.group_scan &&
      !saved.state.group_scan->complete && saved.state.group_scan->representatives.size()==prefix &&
      saved.state.group_scan->representatives.front().inode==original_inode &&
      saved.state.group_scan->xor_sampling && saved.state.group_scan->projections.size()==prefix &&
      saved.state.group_scan->projections.front().representative==0,
      "extended checkpoint lost the early candidate");
  require(advice->extent()==kOptimizationAreaBytes &&
      advice->write_bytes-initial_advice_bytes==2*kOptimizationAreaBytes,
      "retaining more representatives increased the checkpoint footprint or write traffic");
  // A foreground edit after the checkpoint changes one earlier extent.
  const auto replacement=data(kNativeExtentBytes,9001);
  const auto handle=f.session->open("unrelated-1",{true,true,false});
  f.session->write(handle,0,replacement);f.session->cleanup(handle,false);f.session->close(handle);
  reopen_indexed(f,advice,saved.sequence);
  NativeGroupMaintenance controller(*f.session);
  for(unsigned tick=0;tick<2500 && controller.progress().published_groups==0;++tick)
    require(f.step(controller).phase!=Phase::failed,"reopened distant selection failed");
  const auto selected=controller.progress();
  require(selected.checkpoints_restored==1 && selected.published_groups==1 &&
      selected.minimum_compacted_bytes_saved>0 && selected.sampled_extents==1,
      "reopened scanner missed the distant match before revisiting the edited prefix");
  finish_pending(f,controller);
  const auto progress=controller.progress();
  require(progress.reused_features>=prefix-1 && progress.sampled_extents<prefix,
      "unrelated edit discarded the saved scan work");
  const auto snapshot=f.session->snapshot();
  require(snapshot.shared_base_info().members==2 && snapshot.shared_base_info().bases==1 &&
      snapshot.read("original",0,kNativeExtentBytes)==family(0) &&
      snapshot.read("distant",0,kNativeExtentBytes)==distant &&
      snapshot.read("unrelated-1",0,kNativeExtentBytes)==replacement,
      "distant group reopened with different contents");
  snapshot.verify_all();
  std::cout<<"indexed_distant_match projected="<<projected<<" prefix_representatives="<<prefix
      <<" samples_before_match="<<selected.sampled_extents
      <<" total_resumed_samples="<<progress.sampled_extents<<" reused_features="<<progress.reused_features
      <<" minimum_compacted_bytes_saved="<<progress.minimum_compacted_bytes_saved
      <<" checkpoint_bytes="<<advice->extent()<<'\n';
}
class CatalogReadGate final:public StoreByteIo {
 public:
  explicit CatalogReadGate(std::shared_ptr<Ram> backing):backing_(std::move(backing)) {}
  bool refuse=false;
  mutable bool refuse_memory_once=false;
  std::uint64_t extent() const override{return backing_->extent();}
  StoreIoContract contract() const noexcept override{return backing_->contract();}
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
    if(refuse)throw std::runtime_error("injected coherence catalog read failure");
    if(refuse_memory_once) {
      refuse_memory_once=false;
      throw std::bad_alloc{};
    }
    backing_->read_exact(at,out);
  }
  void admit_write(std::uint64_t) override{throw std::runtime_error("read-only catalog fixture");}
  void write_exact(std::uint64_t,std::span<const std::byte>) override{throw std::runtime_error("read-only catalog fixture");}
  void flush() override{throw std::runtime_error("read-only catalog fixture");}
 private:
  std::shared_ptr<Ram> backing_;
};
enum class CatalogCase {available,unavailable,stale,aligned_only,memory_pressure};
void indexed_catalog_discovery(CatalogCase scenario,bool projected=false) {
  Fixture f(4096,0,true);
  auto advice=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "coherence discovery advice binding");
  auto backing=ram(4096);
  auto catalog=IndexedCoherenceWriter::create(backing,id(90),id(1),{kStoreMaxPhysicalBytes});
  f.session->bind_indexed_coherence_writer(std::move(catalog));
  const auto original=family(0);
  put(*f.session,"original",original);
  const bool long_range=projected && (scenario==CatalogCase::available || scenario==CatalogCase::aligned_only);
  const auto noise_count=long_range?kOptimizationGroupRepresentatives+1:4;
  if(long_range) {
    f.session->create_entry("noise");
    const auto noise=f.session->open("noise",{true,true,false});
    for(std::size_t first=0;first<noise_count;first+=kNativeMaxDirtyExtents) {
      const auto count=(std::min)(noise_count-first,kNativeMaxDirtyExtents);
      Bytes batch(count*kNativeExtentBytes);
      for(std::size_t i=0;i<count;++i) {
        const auto bytes=data(kNativeExtentBytes,4000+static_cast<unsigned>(first+i));
        std::ranges::copy(bytes,batch.begin()+i*kNativeExtentBytes);
      }
      f.session->write(noise,first*kNativeExtentBytes,batch);
    }
    f.session->cleanup(noise,false);
    f.session->close(noise);
    // Fund the optional postings and retain a settled checkpoint after the
    // last window, even when the catalog also carries numeric projections.
    for(unsigned i=0;i<6;++i)
      put(*f.session,"funding-"+std::to_string(i),Bytes(3*kOptimizationGroupScanInputBytes/4));
  }else {
    for(unsigned i=0;i<noise_count;++i)
      put(*f.session,"noise-"+std::to_string(i),data(kNativeExtentBytes,590+i));
    put(*f.session,"funding",Bytes(kOptimizationGroupScanInputBytes-5*kNativeExtentBytes));
  }
  put(*f.session,"catalog-input",Bytes(kOptimizationGroupScanInputBytes/2));
  OptimizationGroupFeature original_feature;
  OptimizationXorSignatures original_signatures{};
  {
    NativeGroupMaintenance initial(*f.session);
    for(unsigned tick=0;tick<200 && !initial.progress().checkpoints_published;++tick)
      require(f.step(initial).phase!=Phase::failed,"catalog scanning failed");
    require(!initial.progress().coherence_lookups,"empty catalog consumed a lookup opportunity");
    const auto saved=read_optimization_state(*advice,id(90));
    const auto before_generations=f.session->snapshot();
    require(saved.state.group_scan && !saved.state.group_scan->representatives.empty() &&
        saved.state.group_scan->representatives.front().inode==before_generations.stat("original").inode &&
        !saved.state.group_scan->projections.empty() && saved.state.group_scan->projections.front().representative==0,
        "archive lacked an actual native extent binding");
    original_feature=saved.state.group_scan->representatives.front();
    original_signatures=saved.state.group_scan->projections.front().signatures;
    finish_pending(f,initial);
    require(initial.progress().checkpoints_published && initial.progress().published_groups==0,
        "catalog feature source lacked a funded sample");
    if(long_range) {
      const auto latest=f.session->optimization_snapshot().state.group_scan;
      require(latest && std::ranges::find(latest->representatives,original_feature.object,
          &OptimizationGroupFeature::object)==latest->representatives.end(),
          "long-range test still retained the original in checkpoint history");
    }
  }
  constexpr auto masked_band=static_cast<std::uint32_t>(kOptimizationGroupBands)+2;
  const auto archive=IndexedCoherenceSnapshot::open(backing,id(90),id(1),{kStoreMaxPhysicalBytes});
  auto expected=original_feature;expected.bands={};
  require(archive.has_projected_keys() && archive.find(0,original_feature.bands[0])==original_feature &&
      archive.find(masked_band,original_signatures[2])==expected,
      "ordinary funded sampling did not populate both paged key families");
  if(scenario==CatalogCase::aligned_only) {
    backing=ram(4096);
    auto control=IndexedCoherenceWriter::create(backing,id(90),id(1),{kStoreMaxPhysicalBytes});
    const IndexedCoherencePosting legacy{0,original_feature};
    control.publish(std::span(&legacy,1),UINT64_MAX);
    require(!control.snapshot().has_projected_keys(),"aligned-only control acquired projections");
  }
  auto distant=original;
  if(projected) {
    const auto variation=data(distant.size(),9121);
    for(std::size_t i=0;i<distant.size();++i)distant[i]^=variation[i]&std::byte{0x30};
  }else distant[distant.size()-91]^=std::byte{0x31};
  put(*f.session,"distant",distant);
  const auto edited=scenario==CatalogCase::stale;
  const auto current_original=edited?data(kNativeExtentBytes,811):original;
  if(edited) {
    const auto file=f.session->open("original",{true,true,false});
    f.session->write(file,0,current_original);f.session->cleanup(file,false);f.session->close(file);
  }
  f.session.reset();
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,
      [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;},
      {StoreCompressionMode::raw,1,false}));
  auto gate=std::make_shared<CatalogReadGate>(backing);
  const auto catalog_reads_before=backing->read_calls;
  const auto catalog_writes_before=backing->writes;
  rejects([&]{f.session->bind_indexed_coherence(f.image,{kStoreMaxPhysicalBytes});},
      "native image accepted as optional catalog backing");
  NativeGroupMaintenance controller(*f.session);
  if(edited)finish_pending(f,controller);
  f.session->bind_indexed_coherence(gate,{kStoreMaxPhysicalBytes});
  gate->refuse=scenario==CatalogCase::unavailable;
  const bool memory_pressure=scenario==CatalogCase::memory_pressure;
  gate->refuse_memory_once=memory_pressure;
  require(controller.pending(),"new catalog did not wake settled maintenance");
  bool memory_deferred=false;
  const auto lookup_quanta=(noise_count+2)*(2+kOptimizationXorProjections+kCoherenceModularWidths);
  for(std::size_t tick=0;tick<3000+lookup_quanta && controller.pending();++tick) {
    auto observation=f.clock.next();
    // Reserve just enough modeled headroom for two ordinary members and two
    // cached representatives, forcing the original out of the live window.
    observation.physical_available=observation.physical_total/16+64*(33ULL*kNativeExtentBytes);
    const auto prior=controller.progress();
    const auto pending_memory_refusal=gate->refuse_memory_once;
    const auto progress=controller.advance(observation,f.clock.now);
    if(pending_memory_refusal && !gate->refuse_memory_once)
      memory_deferred=progress.deferral==Defer::memory;
    const auto lookups=progress.coherence_lookups-prior.coherence_lookups;
    const auto cached=progress.coherence_cached_misses-prior.coherence_cached_misses;
    require(progress.phase!=Phase::failed && lookups<=1 && lookups+cached<=4,
        "optional catalog exceeded its lookup budget or affected data maintenance health");
  }
  const auto progress=controller.progress();
  require(!controller.pending() && !f.session->poisoned(),"indexed catalog maintenance did not settle");
  if(memory_pressure) {
    std::cout<<"catalog_memory_lookup deferred="<<memory_deferred<<" retained="<<(progress.coherence_catalog_bytes!=0)
        <<" groups="<<progress.published_groups<<" failures="<<progress.coherence_failures<<'\n';
    require(!gate->refuse_memory_once && memory_deferred && progress.coherence_catalog_bytes==backing->extent() &&
        backing->writes==catalog_writes_before,"transient catalog memory pressure retired or rewrote its backing");
  }
  if(scenario==CatalogCase::unavailable)
    require(progress.coherence_lookups==1 && progress.coherence_failures==1 && progress.published_groups==0,
        "failed catalog lookup retried or manufactured a group");
  else if(scenario==CatalogCase::aligned_only)
    require(!progress.coherence_matches && !progress.coherence_failures && !progress.attempted_groups &&
        !progress.published_groups,"aligned-only catalog found an extent with no matching aligned key");
  else
    require(progress.coherence_matches>=1 && !progress.coherence_failures &&
        progress.published_groups==(edited?0U:1U) && progress.attempted_groups==(edited?0U:1U),
        "paged candidate was missed or an edited binding entered preparation");
  const auto view=f.session->snapshot();
  require(view.read("original",0,kNativeExtentBytes)==current_original &&
      view.read("distant",0,kNativeExtentBytes)==distant &&
      view.shared_base_info().members==(scenario==CatalogCase::available || memory_pressure?2:0),
      "catalog integration changed file data");
  view.verify_all();
  if(memory_pressure) {
    const auto stable=image(f.image->stable,4096);
    const auto reopened=NativeVolumeHeadView::open(image(f.head->stable,4096),id(90),
        [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?stable:nullptr;});
    reopened.filesystem().verify_all();
    require(reopened.filesystem().read("original",0,kNativeExtentBytes)==original &&
        reopened.filesystem().read("distant",0,kNativeExtentBytes)==distant,
        "catalog memory deferral changed independently recovered data");
  }
  if(long_range)std::cout<<"projected_catalog_discovery aligned_only="<<(scenario==CatalogCase::aligned_only)
      <<" intervening_extents="<<noise_count<<" lookups="<<progress.coherence_lookups
      <<" groups="<<progress.published_groups<<" minimum_compacted_bytes_saved="<<progress.minimum_compacted_bytes_saved
      <<" catalog_bytes="<<progress.coherence_catalog_bytes
      <<" catalog_read_calls="<<backing->read_calls-catalog_reads_before<<'\n';
}
void indexed_catalog_displaced_candidate(PacingEvidence* pacing=nullptr) {
  constexpr PagedStoreLimits limits{kStoreMaxPhysicalBytes};
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  Fixture seed(4096,0,true);
  std::vector<std::pair<std::string,Bytes>> originals;
  auto early_decoy=family(0);
  early_decoy[kNativeExtentBytes/4]^=std::byte{0x36};
  originals.emplace_back("early-edited",std::move(early_decoy));
  originals.emplace_back("original",family(0));
  for(unsigned i=0;i<10;++i)
    originals.emplace_back("noise-"+std::to_string(i),data(kNativeExtentBytes,44000+i));
  auto distant=originals[1].second;
  distant[kNativeExtentBytes/2+17]^=std::byte{0x5c};
  originals.emplace_back("distant",std::move(distant));
  auto decoy=originals[1].second;
  decoy[kNativeExtentBytes/3]^=std::byte{0x71};
  originals.emplace_back("edited",std::move(decoy));
  for(const auto& [name,bytes]:originals)put(*seed.session,name,bytes);
  const auto image_pages=PagedObjectStoreSnapshot::open(seed.image,limits);
  const detail::IndexedVolumeView source(image_pages,image_pages.read(1));
  const auto posting=[&](const auto& file) {
    const auto inode=source.resolve(file.first).inode;
    const auto sample=source.sample_content({inode,0},detail::IndexedContentLookup::exact,{});
    require(sample && sample->payload==file.second,"displaced candidate fixture binding");
    const auto digest=detail::record_digest(std::span(file.second).first(kNativeExtentBytes/8));
    OptimizationGroupFeature feature{inode,0,sample->token.object,sample->token.revision,detail::record_digest(file.second)};
    for(unsigned i=0;i<8;++i)feature.bands[0]|=std::uint64_t(std::to_integer<unsigned>(digest[i]))<<(8*i);
    return IndexedCoherencePosting{0,feature};
  };
  const auto early=posting(originals.front()),old=posting(originals[1]),latest=posting(originals.back());
  const auto fingerprint=old.representative.bands[0];
  require(early.representative.bands[0]==fingerprint && latest.representative.bands[0]==fingerprint &&
      early.representative.revision<old.representative.revision &&
      old.representative.revision<latest.representative.revision,"expected a newer nomination for the same key");
  for(auto index:{std::size_t{0},originals.size()-1}) {
    auto& [name,bytes]=originals[index];
    bytes=data(kNativeExtentBytes,fixture_seed(72727,1,index));
    const auto handle=seed.session->open(name,{true,true,false});
    seed.session->write(handle,0,bytes);seed.session->cleanup(handle,false);seed.session->close(handle);
  }
  struct Outcome {std::uint64_t groups,image_bytes,catalog_bytes,selector_bytes,lookups,writes;};
  enum class Replay {latest_only,seeded_history,foreground_rebind};
  const auto run=[&](Replay replay) {
    auto* loop=pacing?pacing->select(static_cast<std::size_t>(replay),2000):nullptr;
    auto catalog=ram(4096);
    auto writer=IndexedCoherenceWriter::create(catalog,id(90),id(1),limits);
    const bool foreground_rebind=replay==Replay::foreground_rebind;
    std::uint64_t writes=0;
    if(replay==Replay::seeded_history)writes+=writer.publish(std::span(&old,1),UINT64_MAX).write_bytes_upper_bound;
    const auto& initial=foreground_rebind?early:latest;
    writes+=writer.publish(std::span(&initial,1),UINT64_MAX).write_bytes_upper_bound;
    const auto pinned=writer.snapshot();
    require(pinned.find(0,fingerprint)==initial.representative,
        "newest representative did not survive catalog publication");
    Fixture f(image(seed.head->stable,4096),image(seed.image->stable,4096),raw);
    f.session->bind_indexed_coherence(catalog,limits);
    NativeGroupMaintenance controller(*f.session);
    unsigned foreground_deferrals=0;
    const auto defer_for_foreground=[&] {
      const auto prior=controller.progress();
      const auto reads=catalog->read_calls,image_reads=f.image->read_calls;
      const auto writes_before=catalog->writes,image_writes=f.image->writes;
      auto observed=f.clock.next();
      observed.foreground_pending=true;
      const auto deferred=controller.advance(observed,f.clock.now);
      require(deferred.deferral==Defer::foreground && deferred.elapsed_work_ns==prior.elapsed_work_ns &&
          deferred.coherence_cached_misses==prior.coherence_cached_misses &&
          deferred.coherence_lookups==prior.coherence_lookups && deferred.published_groups==prior.published_groups &&
          catalog->read_calls==reads && catalog->writes==writes_before &&
          f.image->read_calls==image_reads && f.image->writes==image_writes,
          "pending foreground work did not defer catalog work");
      const auto& [name,bytes]=originals.back();
      const auto handle=f.session->open(name,{true,false,false});
      require(f.session->read(handle,0,kNativeExtentBytes)==bytes,"foreground read crossed catalog generations");
      f.session->cleanup(handle,false);f.session->close(handle);
      ++foreground_deferrals;
    };
    for(unsigned tick=0;tick<2000 && controller.pending();++tick) {
      auto observed=f.clock.next();
      observed.physical_available=observed.physical_total/16+64*(33ULL*kNativeExtentBytes);
      const auto prior=controller.progress();
      const auto reads=catalog->read_calls;
      const auto progress=controller.advance(observed,f.clock.now);
      const auto lookups=progress.coherence_lookups-prior.coherence_lookups;
      const auto cached=progress.coherence_cached_misses-prior.coherence_cached_misses;
      require(progress.phase!=Phase::failed && lookups<=1 && lookups+cached<=4,
          "displaced candidate exceeded its lookup budget");
      if(loop)loop->observe(progress.deferral);
      if(foreground_rebind && !foreground_deferrals && lookups==1 && catalog->read_calls>reads) {
        require(!progress.coherence_matches && controller.pending(),"stale catalog unexpectedly supplied a live match");
        defer_for_foreground();
        const std::array batch{old,latest};
        writes+=writer.publish(batch,UINT64_MAX).write_bytes_upper_bound;
        const auto next=writer.snapshot();
        require(next.info().generation>pinned.info().generation && next.find(0,fingerprint)==latest.representative &&
            next.has_alternates() && pinned.find(0,fingerprint)==early.representative && !pinned.has_alternates(),
            "new catalog checkpoint did not preserve the checked prior generation");
        f.session->bind_indexed_coherence(catalog,limits);
        defer_for_foreground();
      }
    }
    const auto progress=controller.progress();
    require(!controller.pending() && !progress.coherence_failures,"displaced candidate scan did not settle");
    if(foreground_rebind)
      require(foreground_deferrals==2 && progress.coherence_cached_misses && progress.coherence_matches &&
          progress.attempted_groups==1 && progress.published_groups==1,
          "rebinding did not recover the alternate after foreground deferral");
    controller.cancel();f.session.reset();
    const auto closed=NativeVolumeHeadView::open(f.head,id(90),
        [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;});
    const auto compacted=ram(4096);
    (void)NativeFilesystemWriter::compact(closed.filesystem(),compacted,id(2),raw);
    const auto reopened=NativeFilesystemSnapshot::open_image(compacted,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    reopened.verify_all();
    for(const auto& [name,bytes]:originals)
      require(reopened.read(name,0,kNativeExtentBytes)==bytes,"displaced candidate changed acknowledged bytes");
    const Outcome outcome{progress.published_groups,compacted->extent(),catalog->extent(),f.head->extent(),
        progress.coherence_lookups,writes};
    std::cout<<"coherence_displacement replay="<<static_cast<unsigned>(replay)<<" groups="<<outcome.groups
        <<" image_bytes="<<outcome.image_bytes<<" catalog_bytes="<<outcome.catalog_bytes
        <<" selector_bytes="<<outcome.selector_bytes<<" lookups="<<outcome.lookups
        <<" cached_misses="<<progress.coherence_cached_misses<<" foreground_deferrals="<<foreground_deferrals
        <<" catalog_write_bound="<<outcome.writes<<" files="<<originals.size()<<" exact_cpu_readback=1\n";
    return outcome;
  };
  const auto latest_only=run(Replay::latest_only),with_previous=run(Replay::seeded_history);
  const auto rebound=run(Replay::foreground_rebind);
  require(!latest_only.groups && with_previous.groups==1 &&
      with_previous.image_bytes+with_previous.catalog_bytes+with_previous.selector_bytes<
          latest_only.image_bytes+latest_only.catalog_bytes+latest_only.selector_bytes,
      "the displaced live match did not reduce the occupied volume and catalog");
  require(rebound.image_bytes==with_previous.image_bytes && rebound.selector_bytes==with_previous.selector_bytes,
      "foreground deferral and catalog rebinding changed settled volume size");
}
void indexed_catalog_shift_candidate(bool secondary=false,Bytes public_sample={},bool compare_census=false,
    std::uint32_t minimum_empty_per_step=0) {
  constexpr PagedStoreLimits limits{kStoreMaxPhysicalBytes};
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  Fixture seed(4096,0,true);
  auto advice=ram(4096),catalog=ram(4096);
  require(seed.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "shifted discovery requires funded advisory storage");
  seed.session->bind_indexed_coherence_writer(IndexedCoherenceWriter::create(catalog,id(90),id(1),limits));
  std::vector<std::pair<std::string,Bytes>> files;
  const bool public_input=!public_sample.empty();
  if(!public_input)public_sample=data(kNativeExtentBytes,secondary?715:714);
  require(public_sample.size()==kNativeExtentBytes,"shift fixture requires one complete extent");
  files.emplace_back("earlier",std::move(public_sample));
  files.emplace_back("other",data(kNativeExtentBytes,9137));
  for(unsigned i=0;i<2;++i)files.emplace_back("input-"+std::to_string(i),Bytes(3*kOptimizationGroupScanInputBytes/4));
  for(const auto& [name,bytes]:files)put(*seed.session,name,bytes);
  {
    NativeGroupMaintenance scanner(*seed.session);
    finish_pending(seed,scanner);
    require(scanner.progress().checkpoints_published==1 && !scanner.progress().published_groups,
        "initial shifted scan did not publish its funded samples");
  }
  const auto retained_advice=seed.session->optimization_snapshot().state.group_scan;
  require(retained_advice && retained_advice->representatives.size()==2 && retained_advice->projections.size()==2,
      "shifted scan did not retain its earlier sample");
  const auto& earlier=retained_advice->representatives.front();
  const auto shifted_band=detail::coherence_shift_band(earlier.bands);
  require(shifted_band && shifted_band!=detail::coherence_primary_band(earlier.bands),
      "shifted fixture needs a separate rolling key");
  const auto persisted=IndexedCoherenceSnapshot::open(catalog,id(90),id(1),limits);
  require(persisted.find(*shifted_band,earlier.bands[*shifted_band])==earlier,
      "funded scan omitted its shifted posting");

  // Build the prior key families from the same exact checkpoint samples.
  auto prior_catalog=ram(4096);
  {
    std::vector<IndexedCoherencePosting> previous;
    for(std::uint32_t row=0;row<retained_advice->representatives.size();++row) {
      const auto& feature=retained_advice->representatives[row];
      const auto band=detail::coherence_primary_band(feature.bands);
      require(band.has_value() && retained_advice->projections[row].representative==row &&
          feature.content==detail::record_digest(files[row].second),
          "prior catalog control is not bound to the same sample");
      previous.push_back({*band,feature});
      const auto& masked=retained_advice->projections[row].signatures;
      const auto numeric=detail::native_group_delta_signatures(files[row].second);
      for(std::uint32_t i=0;i<masked.size();++i)if(masked[i])previous.push_back({kCoherenceMaskedBand+i,feature,masked[i]});
      for(std::uint32_t i=0;i<numeric.size();++i)if(numeric[i])previous.push_back({kCoherenceModularBand+i,feature,numeric[i]});
    }
    auto writer=IndexedCoherenceWriter::create(prior_catalog,id(90),id(1),limits);
    writer.publish(previous,UINT64_MAX);
    require(!writer.snapshot().find(*shifted_band,earlier.bands[*shifted_band]),"prior catalog gained a rolling key");
  }
  for(unsigned i=0;i<12;++i) {
    files.emplace_back("intervening-"+std::to_string(i),data(kNativeExtentBytes,44000+i));
    put(*seed.session,files.back().first,files.back().second);
  }
  auto displaced=files.front().second;
  constexpr std::size_t shift=67;
  std::copy_n(files.front().second.begin(),displaced.size()-shift,displaced.begin()+shift);
  std::fill_n(displaced.begin(),shift,std::byte{0xf2});
  if(secondary) {
    const auto slot=*shifted_band-(kOptimizationGroupBands-detail::kNativeGroupShiftFeatures);
    const auto stored_key=earlier.bands[*shifted_band];
    constexpr auto edit_bytes=2048U;
    const auto matches_secondary=[&] {
      const auto keys=detail::native_group_shift_features(displaced);
      return keys[slot]==stored_key && std::ranges::any_of(keys,[&](auto key){return key && key<stored_key;});
    };
    if(public_input) {
      const auto shifted_bytes=displaced;
      for(unsigned salt=0;salt<256;++salt) {
        const auto offset=(salt%(kNativeExtentBytes/edit_bytes))*edit_bytes;
        displaced=shifted_bytes;
        std::ranges::copy(data(edit_bytes,32150+salt),displaced.begin()+offset);
        if(matches_secondary())break;
      }
    }else {
      std::ranges::copy(data(edit_bytes,0x85ebca6bU),displaced.begin());
    }
    require(matches_secondary(),"controlled edit did not keep the older key in a secondary band");
  }
  files.emplace_back("later",std::move(displaced));
  put(*seed.session,files.back().first,files.back().second);
  struct ShiftResult {
    std::uint64_t complete_bytes,groups,matches,representatives,collisions,lookups,cached_misses,census_steps,read_bytes;
  };
  const auto run=[&](const std::shared_ptr<Ram>& backing,bool shifted,bool stale,bool census=false) {
    Fixture trial(image(seed.head->stable,4096),image(seed.image->stable,4096),raw);
    const auto before=trial.session->snapshot();
    const auto replacement=data(kNativeExtentBytes,72831);
    if(stale) {
      const auto handle=trial.session->open("earlier",{true,true,false});
      trial.session->write(handle,0,replacement);trial.session->cleanup(handle,false);trial.session->close(handle);
    }
    trial.session->bind_indexed_coherence(backing,limits);
    NativeMaintenancePolicy policy;
    if(census) {
      policy.catalog_census_maximum_ids=kCoherenceMaxCensusIds;
      policy.catalog_census_minimum_empty_per_step=minimum_empty_per_step;
    }
    NativeGroupMaintenance scanner(*trial.session,policy);
    struct ReceiptCounts {std::uint64_t representatives=0,collisions=0;} receipts;
    const NativeCatalogQueryObserver observer{&receipts,[](void* context,const NativeCatalogQueryReceipt& receipt) noexcept {
      auto& counts=*static_cast<ReceiptCounts*>(context);
      if(receipt.representative)++counts.representatives;
      else if(receipt.alternate_cursor)++counts.collisions;
    }};
    const auto reads=[&]{return trial.image->read_bytes+trial.head->read_bytes+backing->read_bytes;};
    const auto before_reads=reads();
    for(unsigned tick=0;tick<2000 && scanner.pending();++tick) {
      auto observed=trial.clock.next();
      observed.physical_available=observed.physical_total/16+64*(33ULL*kNativeExtentBytes+(compare_census?16384:0));
      observed.catalog_query_observer=compare_census?&observer:nullptr;
      const auto prior=scanner.progress();
      const auto progress=scanner.advance(observed,trial.clock.now);
      require(progress.phase!=Phase::failed && progress.coherence_lookups<=prior.coherence_lookups+1 &&
          progress.coherence_census_steps<=prior.coherence_census_steps+1 &&
          (progress.coherence_census_steps==prior.coherence_census_steps ||
           (progress.coherence_lookups==prior.coherence_lookups && progress.coherence_census_misses==prior.coherence_census_misses)),
          "shifted discovery exceeded its admitted lookup quantum");
    }
    const auto progress=scanner.progress();
    const auto read_bytes=reads()-before_reads;
    const auto expected_groups=shifted && !stale?1U:0U;
    require(!scanner.pending() && !progress.coherence_failures &&
        progress.published_groups==expected_groups && progress.attempted_groups==expected_groups,
        "shifted discovery missed a live match or opened a stale one");
    if(census && minimum_empty_per_step) {
      require(!progress.coherence_census_steps && !progress.coherence_census_bytes &&
          progress.coherence_census_demand==progress.coherence_lookups-receipts.representatives-receipts.collisions &&
          progress.coherence_census_demand<minimum_empty_per_step,
          "sparse positive control unnecessarily funded a census");
      if(!public_input && stale) {
        // The same provider selected under a new binding cannot reuse the
        // previous actual-empty demand, even if its bytes are unchanged.
        trial.session->bind_indexed_coherence(backing,limits);
        require(!scanner.progress().coherence_census_demand,"census demand crossed a replacement binding");
        for(unsigned tick=0;tick<2000 && scanner.pending();++tick) {
          auto observed=trial.clock.next();
          observed.physical_available=observed.physical_total/16+64*(33ULL*kNativeExtentBytes+16384);
          const auto next=scanner.advance(observed,trial.clock.now);
          require(next.phase!=Phase::failed && !next.coherence_census_steps,
              "new sparse binding reused old empty-query demand");
        }
        require(!scanner.pending() && !scanner.progress().published_groups,"rebound stale query changed live publication");
      }
    }
    scanner.cancel();trial.session.reset();
    const auto current=NativeVolumeHeadView::open(trial.head,id(90),[&](const auto& key)->std::shared_ptr<StoreByteIo> {
      return key==id(1)?trial.image:nullptr;
    });
    const auto compacted=ram(4096);
    (void)NativeFilesystemWriter::compact(current.filesystem(),compacted,id(2),raw);
    const auto reopened=NativeFilesystemSnapshot::open_image(compacted,{NativeImageKind::indexed_paged,limits.maximum_physical_bytes});
    reopened.verify_all();before.verify_all();
    for(const auto& [name,bytes]:files) {
      const auto& expected=stale && name=="earlier"?replacement:bytes;
      for(std::size_t at=0;at<bytes.size();at+=kNativeExtentBytes) {
        const auto length=(std::min)(std::size_t{kNativeExtentBytes},bytes.size()-at);
        const auto prior=before.read(name,at,checked_read_size(length));
        const auto recovered=reopened.read(name,at,checked_read_size(length));
        require(std::ranges::equal(prior,std::span(bytes).subspan(at,length)) &&
            std::ranges::equal(recovered,std::span(expected).subspan(at,length)),"shifted discovery changed file bytes");
      }
    }
    const auto total=compacted->extent()+trial.head->extent()+advice->extent()+backing->extent();
    std::cout<<"coherence_shift persisted="<<shifted<<" stale="<<stale<<" secondary="<<secondary
        <<" public_input="<<public_input<<" groups="<<progress.published_groups
        <<" lookups="<<progress.coherence_lookups<<" complete_bytes="<<total
        <<" image_bytes="<<compacted->extent()<<" catalog_bytes="<<backing->extent()
        <<" intervening_extents=12 exact_cpu_readback=1";
    if(compare_census)std::cout<<" census="<<census<<" representative_returns="<<receipts.representatives
        <<" alternate_collisions="<<receipts.collisions<<" nominations="<<progress.coherence_matches<<" cached_misses="<<progress.coherence_cached_misses
        <<" census_steps="<<progress.coherence_census_steps<<" census_ready="<<progress.coherence_censuses_ready
        <<" census_misses="<<progress.coherence_census_misses<<" group_read_bytes="<<read_bytes;
    if(minimum_empty_per_step)std::cout<<" minimum_empty_per_step="<<minimum_empty_per_step
        <<" observed_empty_demand="<<progress.coherence_census_demand;
    std::cout<<'\n';
    if(census && !minimum_empty_per_step)require(progress.coherence_census_steps && progress.coherence_censuses_ready,
        "shifted census control did not exercise its admitted complete proof");
    return ShiftResult{total,progress.published_groups,progress.coherence_matches,receipts.representatives,receipts.collisions,
        progress.coherence_lookups,progress.coherence_cached_misses,progress.coherence_census_steps,read_bytes};
  };
  const auto unshifted=run(prior_catalog,false,false);
  const auto settled=run(catalog,true,false);
  require(settled.complete_bytes<unshifted.complete_bytes,"a live rolling match did not reduce the protected footprint");
  const auto stale=run(catalog,true,true);
  if(compare_census) {
    const std::array trials{run(prior_catalog,false,false,true),run(catalog,true,false,true),run(catalog,true,true,true)};
    const std::array baseline{unshifted,settled,stale};
    for(std::size_t i=0;i<trials.size();++i) {
      const auto& a=baseline[i];const auto& b=trials[i];
      require(a.complete_bytes==b.complete_bytes && a.groups==b.groups && a.matches==b.matches &&
          a.representatives==b.representatives && a.collisions==b.collisions &&
          a.lookups+a.cached_misses==b.lookups+b.cached_misses &&
          (minimum_empty_per_step?(!b.census_steps && a.lookups==b.lookups && a.cached_misses==b.cached_misses &&
              a.read_bytes==b.read_bytes):b.census_steps!=0),"exact census changed a checked late nomination, footprint or sparse demand cost");
    }
  }
}
void indexed_catalog_metadata_space_refusal() {
  OptimizationGroupFeature feature{2,0,detail::kNativeIndexedDataObject+1,1,
      detail::record_digest(data(32,48317))};
  feature.bands[0]=0xf29b267913c004eaULL;
  const IndexedCoherencePosting posting{0,feature};
  const auto control=ram(4096);
  auto original=IndexedCoherenceWriter::create(control,id(90),id(1),{kStoreMaxPhysicalBytes});
  const auto before=control->extent();
  const auto required=original.publish(std::span(&posting,1),UINT64_MAX).storage.physical_end;
  const PagedStoreLimits limits{before+4096}; // Space for the payload before allocating its paired pages.
  const auto target=ram(4096);
  auto constrained=IndexedCoherenceWriter::create(target,id(90),id(1),limits);
  const auto writes=target->calls;
  const auto state=target->stable;
  bool refused=false;
  try {(void)constrained.publish(std::span(&posting,1),UINT64_MAX);}
  catch(const PagedStoreCapacityError& error) {
    refused=true;
    std::cout<<"coherence_metadata_capacity required="<<required<<" limit="<<limits.maximum_physical_bytes
        <<" physical="<<error.physical_space_exhausted()<<" shortfall="<<error.append_shortfall_bytes()<<'\n';
    require(error.physical_space_exhausted() && error.append_shortfall_bytes()==required-limits.maximum_physical_bytes,
        "paged metadata capacity did not report the full append shortfall");
  }
  require(refused && target->calls==writes && target->stable==state && !constrained.poisoned(),
      "metadata space refusal modified or fenced the old catalog");
}
void indexed_catalog_alternate_publication() {
  constexpr PagedStoreLimits limits{1024*1024};
  constexpr std::uint64_t fingerprint=0x910fc628acc971a1;
  std::vector<IndexedCoherencePosting> postings;
  for(unsigned i=1;i<=96;++i) {
    OptimizationGroupFeature feature{i+1,0,detail::kNativeIndexedDataObject+i,i,
        detail::record_digest(data(64,34564+i))};
    feature.bands[0]=fingerprint;
    postings.push_back({0,feature});
  }
  const auto make_writer=[&](const auto& backing) {
    return IndexedCoherenceWriter::create(backing,id(90),id(1),limits);
  };
  {
    auto tie=postings.back();
    tie.representative.content.front()^=std::byte{1};
    auto tied=std::array{tie,postings.back()};
    auto backing=ram(4096);
    auto writer=make_writer(backing);
    require(writer.publish(tied,UINT64_MAX).write_bytes_upper_bound &&
        writer.snapshot().find(0,fingerprint)==tie.representative,
        "equal coherence revisions lost the first offered representative");
    const auto writes=backing->writes;
    std::ranges::reverse(tied);
    require(!writer.publish(tied,0).write_bytes_upper_bound && backing->writes==writes &&
        writer.snapshot().find(0,fingerprint)==tie.representative,
        "equal revision replay replaced the selected representative");
  }
  auto control_backing=ram(4096);
  auto control=make_writer(control_backing);
  const auto latest=std::span(postings).last(1);
  const auto primary_budget=control.publish(latest,UINT64_MAX).write_bytes_upper_bound;
  const auto primary=control.snapshot();
  require(!primary.has_alternates() && primary.find(0,fingerprint)==latest.front().representative &&
      !primary.next_alternate(0,fingerprint),"legacy single-row catalog did not reopen");

  auto bounded=ram(4096);
  auto limited=make_writer(bounded);
  const auto stable=bounded->stable;
  const auto before=bounded->calls;
  rejects([&]{limited.publish(postings,0);},"unfunded alternatives or primary rows published");
  require(!limited.poisoned() && bounded->calls==before && bounded->stable==stable,
      "unfunded catalog plan wrote or poisoned the owner");
  const auto restricted=limited.publish(postings,primary_budget);
  const auto limited_view=limited.snapshot();
  require(restricted.write_bytes_upper_bound==primary_budget && !limited_view.has_alternates() &&
      limited_view.find(0,fingerprint)==latest.front().representative,
      "primary-only credit did not preserve the newest row");

  auto expanded=ram(4096);
  auto writer=make_writer(expanded);
  const auto full=writer.publish(postings,UINT64_MAX);
  const auto written=expanded->calls;
  require(full.write_bytes_upper_bound>primary_budget &&
      !writer.publish(postings,0).write_bytes_upper_bound && expanded->calls==written,
      "multi-row replay spent catalog credit");
  const auto view=IndexedCoherenceSnapshot::open(image(expanded->stable,4096),id(90),id(1),limits);
  require(view.has_alternates() && !view.has_projected_keys() && !view.has_modular_keys() &&
      view.find(0,fingerprint)==latest.front().representative && view.info().height>0,
      "paged alternate family changed the primary band profile");
  std::uint64_t cursor=0;
  std::set<std::uint64_t> locations;
  while(const auto next=view.next_alternate(0,fingerprint,cursor)) {
    require(!view.cached_miss(0,fingerprint,cursor),"cached proof skipped a paged alternate");
    require(next->cursor>cursor && next->representative,"paged alternate did not advance to a bound row");
    const auto& feature=*next->representative;
    const auto match=std::ranges::find(postings,feature,&IndexedCoherencePosting::representative);
    require(match!=postings.end() && match!=postings.end()-1 && locations.insert(feature.inode).second,
        "catalog returned a foreign, duplicate or primary location");
    cursor=next->cursor;
  }
  require(locations.size()>64 && locations.size()+2==view.info().objects &&
      view.cached_miss(0,fingerprint,cursor) &&
      !view.next_alternate(0,fingerprint+1),"sparse alternate lookup missed its paged range");
  rejects([&]{(void)view.next_alternate(0,fingerprint+1,cursor);},"foreign alternate cursor accepted");

  const auto first=std::span(postings).first(1);
  std::vector<IndexedCoherencePosting> initial{first.front()},changed{latest.front()},
      prior_bindings{first.front()};
  for(unsigned i=1;i<=144;++i) {
    auto old=postings[i%postings.size()];
    old.representative.inode=1024+i;
    old.representative.object=detail::kNativeIndexedDataObject+1024+i;
    old.representative.revision=1024+i;
    old.representative.bands[0]=fingerprint+2*i;
    initial.push_back(old);
    if(i%4==0) {
      prior_bindings.push_back(old);
      old.representative.inode+=1024;
      old.representative.object+=1024;
      old.representative.revision+=1024;
      changed.push_back(old);
    }
  }
  for(const auto unit:{4096U,65536U}) {
    auto previous_backing=ram(unit);
    auto previous=make_writer(previous_backing);
    const auto source=previous.publish(initial,UINT64_MAX).storage;
    require(source.height>=2,"catalog interruption fixture did not span multiple branch levels");
    const auto durable=previous_backing->stable;
    const auto publisher=[&](const auto& target) {
      return IndexedCoherenceWriter::resume(target,id(90),id(1),source.generation,limits);
    };
    auto exact=image(durable,unit);
    auto promotion=publisher(exact);
    const auto promotion_start=exact->calls;
    promotion.publish(changed,UINT64_MAX);
    const auto promotion_calls=exact->calls-promotion_start;
    require(promotion_calls>=3,"catalog promotion fixture missed publication barriers");
    std::size_t old_survives=0,new_survives=0;
    for(const unsigned failure:{0U,1U,2U})for(std::size_t cut=0;cut<promotion_calls;++cut) {
      auto crash=image(durable,unit);
      auto trial=publisher(crash);
      crash->fail_at=crash->calls+cut;crash->failure=failure;
      rejects([&]{trial.publish(changed,UINT64_MAX);},"catalog promotion ignored the publication cut");
      require(crash->calls==crash->fail_at+1,"catalog promotion did not stop at the scheduled interruption");
      const auto recovered=IndexedCoherenceSnapshot::open(image(crash->stable,unit),id(90),id(1),limits);
      const bool updated=recovered.has_alternates();
      const auto& expected=updated?changed:prior_bindings;
      require(recovered.info().metadata_page_bytes==1024 && recovered.info().height>=2 &&
          recovered.find(0,initial[1].representative.bands[0])==initial[1].representative,
          "recovered catalog lost unchanged geometry or bindings");
      for(std::size_t i=0;i<expected.size();++i) {
        const auto key=expected[i].representative.bands[0];
        const auto alternate=recovered.next_alternate(0,key);
        require(recovered.find(0,key)==expected[i].representative &&
            (updated?(alternate && alternate->representative==prior_bindings[i].representative):!alternate),
            "catalog root exposed a partial batch across changed pages");
      }
      if(updated)++new_survives;
      else ++old_survives;
    }
    require(old_survives && new_survives,"catalog fault matrix missed either complete checkpoint");
    std::cout<<"coherence_metadata_cuts failure_unit_bytes="<<unit<<" old_checkpoints="<<old_survives
        <<" new_checkpoints="<<new_survives<<'\n';
  }
  std::cout<<"coherence_alternate_publication offered="<<postings.size()<<" retained_alternates="<<locations.size()
      <<" primary_write_bound="<<primary_budget<<" full_write_bound="<<full.write_bytes_upper_bound<<'\n';
}
IndexedCoherenceWriter legacy_coherence_catalog(const std::shared_ptr<Ram>& backing,PagedStoreLimits limits) {
  Bytes typed_root(32);
  const std::string_view signature="FLTZCOR1";
  const auto marker=std::as_bytes(std::span(signature));
  std::ranges::copy(marker,typed_root.begin());
  const auto image_id=id(1);
  std::ranges::copy(image_id,typed_root.begin()+8);
  typed_root[24]=std::byte{1};
  const auto generation=[&] {
    auto writer=PagedObjectStoreWriter::create(backing,id(90),limits,{StoreCompressionMode::raw,1,false});
    const StoreMutation root{1,false,std::move(typed_root)};
    return writer.commit(std::span(&root,1)).generation;
  }();
  return IndexedCoherenceWriter::resume(backing,id(90),image_id,generation,limits);
}
void indexed_catalog_sparse_range_reads(unsigned fingerprint_count=4096,
    PagedStoreLimits limits={64*1024*1024},bool legacy=false,bool census=false,unsigned unit=4096) {
  constexpr unsigned groups_per_batch=128;
  constexpr std::uint64_t fingerprint_base=0xd49bd1a5de10aceeULL;
  const auto backing=ram(unit);
  backing->capacity=limits.maximum_physical_bytes;
  const auto feature=[](unsigned group,bool latest) {
    const auto index=group*2+static_cast<unsigned>(latest);
    OptimizationGroupFeature member{2+index,0,detail::kNativeIndexedDataObject+1+index,1+index,
        detail::record_digest(data(32,98347+index))};
    member.bands[0]=fingerprint_base+2*group;
    return member;
  };
  {
    auto writer=legacy?legacy_coherence_catalog(backing,limits):
        IndexedCoherenceWriter::create(backing,id(90),id(1),limits);
    std::optional<IndexedCoherenceSnapshot> earlier;
    std::vector<IndexedCoherencePosting> postings;
    postings.reserve(2*groups_per_batch);
    for(unsigned start=0;start<fingerprint_count;start+=groups_per_batch) {
      postings.clear();
      for(unsigned group=start;group<start+groups_per_batch;++group) {
        if(group%4==0)postings.push_back({0,feature(group,false)});
        postings.push_back({0,feature(group,true)});
      }
      const auto before=backing->write_bytes;
      const auto update=writer.publish(postings,UINT64_MAX);
      require(update.write_bytes_upper_bound==backing->write_bytes-before,
          "catalog charge did not account for every byte written");
      if(!start)earlier.emplace(writer.snapshot());
    }
    const auto last_group=fingerprint_count-4;
    auto later=writer.snapshot();
    const auto oldest=earlier->next_alternate(0,fingerprint_base);
    const auto key=fingerprint_base+2*last_group;
    const auto added=later.next_alternate(0,key);
    require(earlier->info().generation<later.info().generation && oldest &&
        oldest->representative==feature(0,false) && !earlier->next_alternate(0,key) &&
        added && added->representative==feature(last_group,false),
        "catalog snapshots reused a tree root across checkpoints");
    const auto reads=backing->read_calls;
    require(earlier->cached_miss(0,key,0) && !later.cached_miss(0,key,0) &&
        backing->read_calls==reads,"cached alternate proof crossed a catalog generation");
    if(census) {
      using Progress=IndexedCoherenceCensusProgress;
      const auto build=[](IndexedCoherenceSnapshot& snapshot) {
        const auto turns=(snapshot.info().objects+kCoherenceCensusStepIds-1)/kCoherenceCensusStepIds;
        for(std::uint64_t i=0;i<turns;++i) {
          const auto progress=snapshot.advance_key_census(kCoherenceMaxCensusIds);
          if(progress==Progress::ready)return;
          require(progress==Progress::building,"generation census unexpectedly refused");
        }
        require(false,"generation census exceeded its bound");
      };
      build(*earlier);build(later);
      require(earlier->key_census_miss(0,key,0)==true && later.key_census_miss(0,key,0)==false,
          "exact ID census crossed catalog generation");
    }
  }
  auto persisted=image(std::move(backing->stable),unit);
  auto gate=std::make_shared<CatalogReadGate>(persisted);
  const auto view=IndexedCoherenceSnapshot::open(gate,id(90),id(1),limits);
  const auto info=view.info();
  require(view.has_alternates() && info.height>=(census && fingerprint_count==512 && legacy?1U:2U) &&
      info.objects==1+fingerprint_count+fingerprint_count/4 && info.metadata_page_bytes==(legacy?4096U:1024U),
      "catalog fixture did not reopen the expected geometry");

  const auto initial_reads=persisted->read_calls;
  const auto initial_bytes=persisted->read_bytes;
  const auto missing_queries=fingerprint_count+3*fingerprint_count/4;
  for(unsigned group=0;group<fingerprint_count;++group) {
    const auto key=fingerprint_base+2*group;
    require(!view.next_alternate(0,key+1),"unpopulated prefix resolved to a neighboring posting");
    if(group%4)require(!view.next_alternate(0,key),"primary-only prefix resolved to an alternate");
  }
  const auto miss_reads=persisted->read_calls-initial_reads;
  const auto miss_bytes=persisted->read_bytes-initial_bytes;
  const auto positive_start=persisted->read_bytes;
  for(unsigned group=0;group<fingerprint_count;group+=4) {
    const auto key=fingerprint_base+2*group;
    const auto first=view.next_alternate(0,key);
    require(first && first->representative==feature(group,false) &&
        view.find(0,key)==feature(group,true) && !view.next_alternate(0,key,first->cursor),
        "range lookup lost a positive binding or escaped its prefix");
  }
  const auto positive_bytes=persisted->read_bytes-positive_start;
  std::cout<<"coherence_sparse_ranges objects="<<info.objects<<" height="<<info.height
      <<" metadata_page_bytes="<<info.metadata_page_bytes
      <<" catalog_bytes="<<info.physical_end<<" catalog_write_bytes="<<backing->write_bytes
      <<" fingerprints="<<fingerprint_count<<" missing_queries="<<missing_queries
      <<" miss_page_reads="<<miss_reads<<" miss_read_bytes="<<miss_bytes
      <<" checked_positive_ranges="<<fingerprint_count/4<<" positive_read_bytes="<<positive_bytes<<'\n';
  const auto descendant_reads=2*static_cast<std::uint64_t>(missing_queries)*info.height;
  require(!persisted->writes && miss_bytes==miss_reads*info.metadata_page_bytes && miss_reads<descendant_reads,
      "empty alternate ranges reread the verified root or followed unrelated leaves");

  require(view.find(0,fingerprint_base)==feature(0,true),"primary warm lookup lost its representative");
  const auto primary_start=persisted->read_bytes;
  require(view.find(0,fingerprint_base)==feature(0,true),"primary repeated lookup changed its result");
  const auto primary_bytes=persisted->read_bytes-primary_start;
  const auto alternate=view.next_alternate(0,fingerprint_base);
  require(alternate && alternate->representative==feature(0,false),"alternate warm lookup lost its representative");
  const auto alternate_start=persisted->read_bytes;
  const auto repeated=view.next_alternate(0,fingerprint_base);
  require(repeated && repeated->representative==alternate->representative && repeated->cursor==alternate->cursor,
      "alternate repeated lookup changed its result");
  const auto alternate_bytes=persisted->read_bytes-alternate_start;
  std::cout<<"coherence_hot_lookup primary_bytes="<<primary_bytes<<" alternate_bytes="<<alternate_bytes
      <<" metadata_page_bytes="<<info.metadata_page_bytes<<'\n';
  require(primary_bytes && primary_bytes<info.metadata_page_bytes &&
      alternate_bytes && alternate_bytes<info.metadata_page_bytes,
      "repeated catalog probes reread checked lookup pages");
  const auto absent=fingerprint_base+1;
  require(!view.find(0,absent),"missing-key control resolved a primary");
  const auto primary_proof_reads=persisted->read_calls;
  require(view.cached_miss(0,absent) && persisted->read_calls==primary_proof_reads,
      "cached primary proof missed checked absence or issued provider I/O");
  require(!view.next_alternate(0,absent),"missing-key control resolved an alternate");
  const auto alternate_proof_reads=persisted->read_calls;
  require(view.cached_miss(0,absent,0) && persisted->read_calls==alternate_proof_reads,
      "cached alternate proof missed checked absence or issued provider I/O");
  require(!view.next_alternate(0,fingerprint_base,alternate->cursor),"alternate termination was not empty");
  const auto cached_reads=persisted->read_calls;
  require(view.cached_miss(0,fingerprint_base,alternate->cursor) &&
      !view.cached_miss(0,fingerprint_base) && !view.cached_miss(0,fingerprint_base,0),
      "cached lookup did not distinguish proven misses from existing postings");
  rejects([&]{(void)view.cached_miss(0,absent,alternate->cursor);},"foreign cached cursor accepted");
  require(persisted->read_calls==cached_reads && !persisted->writes,"cached proof issued provider I/O");
  gate->refuse=true;
  rejects([&]{(void)view.next_alternate(0,fingerprint_base);},"hot catalog accepted a posting without checking its payload");
  gate->refuse=false;
  require(view.find(0,fingerprint_base)==feature(0,true),"failed optional read changed authority");

  if(census) {
    using Progress=IndexedCoherenceCensusProgress;
    const auto grant=static_cast<std::size_t>(info.objects);
    require(grant<=kCoherenceMaxCensusIds,"census fixture exceeds retained grant");
    const auto open=[&]{return IndexedCoherenceSnapshot::open(gate,id(90),id(1),limits);};
    auto refusal=open();
    const auto refusal_reads=persisted->read_calls;
    require(!refusal.key_census_miss(0,fingerprint_base) && !refusal.key_census_bytes() &&
        refusal.advance_key_census(grant-1)==Progress::refused && persisted->read_calls==refusal_reads,
        "unfunded census issued I/O or provided proof");
    rejects([&]{(void)refusal.advance_key_census(grant,0);},"zero census step accepted");
    rejects([&]{(void)refusal.advance_key_census(grant,kCoherenceCensusStepIds+1);},"oversized census step accepted");
    require(refusal.advance_key_census(grant,1)==Progress::building &&
        !refusal.key_census_miss(0,fingerprint_base+1),"partial census provided a miss");
    gate->refuse=true;
    rejects([&]{(void)refusal.advance_key_census(grant);},"census accepted unavailable checked metadata");
    gate->refuse=false;
    require(!refusal.key_census_bytes() && !refusal.key_census_miss(0,fingerprint_base+1),
        "failed census retained partial proof");

    struct Pass {std::uint64_t reads=0,bytes=0,actual=0,proven=0,positives=0;};
    const auto run=[&](const IndexedCoherenceSnapshot& selected,bool use_census) {
      Pass result;
      const auto start_reads=persisted->read_calls,start_bytes=persisted->read_bytes;
      const auto miss=[&](std::uint64_t key,std::optional<std::uint64_t> after) {
        const auto proof_reads=persisted->read_calls;
        const bool proved=(use_census && selected.key_census_miss(0,key,after)==true) ||
            selected.cached_miss(0,key,after);
        require(persisted->read_calls==proof_reads,"cached range proof issued provider I/O");
        if(proved)++result.proven;else ++result.actual;
        return proved;
      };
      for(unsigned group=0;group<fingerprint_count;++group) {
        const auto key=fingerprint_base+2*group;
        require(!miss(key,{}) && selected.find(0,key)==feature(group,true),"census lost primary representative");
        ++result.positives;
        require(miss(key+1,{}) || !selected.find(0,key+1),"census control returned an absent primary");
        require(miss(key+1,0) || !selected.next_alternate(0,key+1),"census control returned an absent alternate");
        if(group%4)require(miss(key,0) || !selected.next_alternate(0,key),"census control returned absent same-key alternate");
        else {
          require(!miss(key,0),"census suppressed an existing alternate");
          const auto row=selected.next_alternate(0,key);
          require(row && row->representative==feature(group,false),"census lost checked alternate");
          ++result.positives;
          require(miss(key,row->cursor) || !selected.next_alternate(0,key,row->cursor),"census control missed alternate termination");
        }
      }
      result.reads=persisted->read_calls-start_reads;result.bytes=persisted->read_bytes-start_bytes;
      return result;
    };
    auto control=open();
    const auto baseline=run(control,false);
    const auto baseline_repeat=run(control,false);
    auto trial=open();
    const auto build_reads=persisted->read_calls,build_bytes=persisted->read_bytes;
    unsigned turns=0;
    std::uint64_t maximum_step_reads=0,maximum_step_bytes=0;
    Progress progress;
    do {
      const auto step_reads=persisted->read_calls,step_bytes=persisted->read_bytes;
      progress=trial.advance_key_census(grant);
      maximum_step_reads=(std::max)(maximum_step_reads,persisted->read_calls-step_reads);
      maximum_step_bytes=(std::max)(maximum_step_bytes,persisted->read_bytes-step_bytes);
      ++turns;
      require(progress!=Progress::refused && turns<=(grant+kCoherenceCensusStepIds-1)/kCoherenceCensusStepIds,
          "funded census did not finish within its step bound");
      if(progress==Progress::building)require(!trial.key_census_miss(0,fingerprint_base+1),"partial census gave proof");
    }while(progress==Progress::building);
    const auto census_reads=persisted->read_calls-build_reads,census_bytes=persisted->read_bytes-build_bytes;
    const auto retained=trial.key_census_bytes();
    require(retained==grant*sizeof(std::uint64_t) && trial.key_census_miss(0,fingerprint_base+1)==true &&
        trial.key_census_miss(0,fingerprint_base)==false,"complete census failed exact size or primary proof");
    const auto after_build=persisted->read_calls;
    require(trial.advance_key_census(grant)==Progress::ready && persisted->read_calls==after_build,
        "completed census reread metadata");
    const auto checked=run(trial,true);
    const auto checked_repeat=run(trial,true);
    require(baseline_repeat.positives==checked_repeat.positives &&
        baseline_repeat.actual+baseline_repeat.proven==checked_repeat.actual+checked_repeat.proven &&
        checked_repeat.actual==checked_repeat.positives,"repeat census changed checked outcomes");
    require(baseline.positives==checked.positives && baseline.actual+baseline.proven==checked.actual+checked.proven &&
        checked.actual==checked.positives && checked.proven>baseline.proven && !persisted->writes,
        "checked census changed positive outcomes or failed to prove all empty ranges");
    const auto row=trial.next_alternate(0,fingerprint_base);
    require(row && trial.key_census_miss(0,fingerprint_base,row->cursor)==true,
        "exact census lost alternate suffix proof");
    rejects([&]{(void)trial.key_census_miss(0,fingerprint_base+1,row->cursor);},"census accepted foreign cursor");
    gate->refuse=true;
    rejects([&]{(void)trial.find(0,fingerprint_base);},"census permitted unchecked positive payload");
    gate->refuse=false;
    const auto release_reads=persisted->read_calls;
    require(trial.advance_key_census(grant-1)==Progress::refused && !trial.key_census_bytes() &&
        !trial.key_census_miss(0,fingerprint_base+1) && persisted->read_calls==release_reads,
        "reduced grant retained census or performed I/O");
    std::cout<<"coherence_census unit="<<unit<<" legacy="<<legacy<<" fingerprints="<<fingerprint_count
        <<" objects="<<grant<<" turns="<<turns<<" retained_bytes="<<retained
        <<" build_reads="<<census_reads<<" build_bytes="<<census_bytes
        <<" maximum_step_reads="<<maximum_step_reads<<" maximum_step_bytes="<<maximum_step_bytes
        <<" baseline_reads="<<baseline.reads<<" baseline_bytes="<<baseline.bytes
        <<" baseline_queries="<<baseline.actual<<" baseline_proven="<<baseline.proven
        <<" census_reads="<<checked.reads<<" census_bytes="<<checked.bytes
        <<" census_queries="<<checked.actual<<" census_proven="<<checked.proven
        <<" baseline_repeat_bytes="<<baseline_repeat.bytes<<" census_repeat_bytes="<<checked_repeat.bytes
        <<" baseline_repeat_queries="<<baseline_repeat.actual<<" census_repeat_queries="<<checked_repeat.actual
        <<" checked_positives="<<checked.positives<<" exact=1\n";
  }

  if(fingerprint_count>4096 && !census) {
    auto target=ram(4096);
    const auto source=PagedObjectStoreSnapshot::open(persisted,limits);
    const auto packed=PagedObjectStoreWriter::rebuild(source,target,id(91),limits,{StoreCompressionMode::raw,1,false});
    const auto checked=IndexedCoherenceSnapshot::open(target,id(91),id(1),limits);
    require(checked.info().objects==info.objects && checked.info().metadata_page_bytes==info.metadata_page_bytes &&
        checked.info().physical_end==target->extent() && !packed.poisoned(),
        "catalog packing changed the index inventory or geometry");
    for(unsigned group=0;group<fingerprint_count;++group) {
      const auto key=fingerprint_base+2*group;
      require(checked.find(0,key)==feature(group,true),"packed catalog lost its latest binding");
      if(group%4==0) {
        const auto packed_alternate=checked.next_alternate(0,key);
        require(packed_alternate && packed_alternate->representative==feature(group,false),"packed catalog lost its older binding");
      }
    }
    std::cout<<"coherence_packed_catalog objects="<<checked.info().objects
        <<" height="<<checked.info().height<<" metadata_page_bytes="<<checked.info().metadata_page_bytes
        <<" catalog_bytes="<<target->extent()<<" write_bytes="<<target->write_bytes<<'\n';
  }
}
enum class ModularCatalogCase {available,masked_only,stale};
enum class CatalogCensusCase {disabled,admitted,pressure,multi_step_pressure,multi_step_demand,owner_shed,tight_grant,small_cap};
void indexed_modular_catalog_discovery(ModularCatalogCase scenario,CatalogCensusCase census_case=CatalogCensusCase::disabled) {
  const bool owner_shed=census_case==CatalogCensusCase::owner_shed;
  const bool demand=census_case==CatalogCensusCase::multi_step_demand || owner_shed;
  const bool multi=census_case==CatalogCensusCase::multi_step_pressure || demand;
  const bool census=census_case!=CatalogCensusCase::disabled,pressure=census_case==CatalogCensusCase::pressure || multi,
      tight=census_case==CatalogCensusCase::tight_grant,small_cap=census_case==CatalogCensusCase::small_cap;
  Fixture f(4096,0,true);
  const PagedStoreLimits limits{kStoreMaxPhysicalBytes};
  auto advice=ram(4096),backing=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "modular catalog needs a funded advisory journal");
  f.session->bind_indexed_coherence_writer(IndexedCoherenceWriter::create(backing,id(90),id(1),limits));
  const auto original=data(kNativeExtentBytes,19463);
  const auto distant=calibrated_extent(original,1);
  put(*f.session,"original",original);
  put(*f.session,"other",data(kNativeExtentBytes,9137));
  for(unsigned i=0;i<2;++i)put(*f.session,"input-"+std::to_string(i),Bytes(3*kOptimizationGroupScanInputBytes/4));
  {
    NativeGroupMaintenance initial(*f.session);
    finish_pending(f,initial);
    require(initial.progress().checkpoints_published==1 && !initial.progress().published_groups,
        "initial numeric sample did not settle");
  }
  const auto checkpoint=f.session->optimization_snapshot().state.group_scan;
  require(checkpoint && checkpoint->representatives.size()==2 && checkpoint->projections.size()==2,
      "numeric source was absent from the settled scan");
  const auto& measured=checkpoint->representatives.front();
  const auto& masked=checkpoint->projections.front().signatures;
  constexpr auto modular_band=kCoherenceModularBand+2;
  const auto key=detail::native_group_delta_signatures(original)[2];
  require(key && key==detail::native_group_delta_signatures(distant)[2],"fixture lacks a shared numeric signature");
  {
    const auto archived=IndexedCoherenceSnapshot::open(backing,id(90),id(1),limits);
    auto expected=measured;
    expected.bands={};
    require(archived.has_modular_keys() && archived.find(modular_band,key)==expected,
        "automatic funded sampling did not persist the numeric signature");
  }
  if(scenario==ModularCatalogCase::masked_only) {
    backing=ram(4096);
    auto control=IndexedCoherenceWriter::create(backing,id(90),id(1),limits);
    std::vector<IndexedCoherencePosting> postings{{0,measured}};
    for(std::uint32_t i=0;i<masked.size();++i)postings.push_back({kCoherenceMaskedBand+i,measured,masked[i]});
    control.publish(postings,UINT64_MAX);
    require(control.snapshot().has_projected_keys() && !control.snapshot().has_modular_keys(),
        "control did not preserve the preceding catalog schema");
  }
  constexpr unsigned intervening=8;
  for(unsigned i=0;i<intervening;++i)
    put(*f.session,"noise-"+std::to_string(i),data(kNativeExtentBytes,4201+i));
  put(*f.session,"distant",distant);
  const auto current=scenario==ModularCatalogCase::stale?data(kNativeExtentBytes,52943):original;
  if(scenario==ModularCatalogCase::stale) {
    const auto file=f.session->open("original",{true,true,false});
    f.session->write(file,0,current);
    f.session->cleanup(file,false);
    f.session->close(file);
  }
  const auto resolve=[&](const auto& selection_key)->std::shared_ptr<StoreByteIo>{return selection_key==id(1)?f.image:nullptr;};
  const auto compacted_bytes=[&](unsigned identity) {
    const auto closed=NativeVolumeHeadView::open(f.head,id(90),resolve);
    auto output=ram(4096);
    const StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
    (void)NativeFilesystemWriter::compact(closed.filesystem(),output,id(identity),raw);
    auto verified=NativeFilesystemSnapshot::open_image(output,{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes});
    verified.verify_all();
    require(verified.read("original",0,kNativeExtentBytes)==current &&
        verified.read("distant",0,kNativeExtentBytes)==distant,"numeric catalog trial changed a file");
    return output->extent();
  };
  f.session.reset();
  if(multi) {
    // Add an independent set of unrelated advisory bindings so that the
    // first admitted construction step is necessarily incomplete.
    const auto generation=IndexedCoherenceSnapshot::open(backing,id(90),id(1),limits).info().generation;
    auto writer=IndexedCoherenceWriter::resume(backing,id(90),id(1),generation,limits);
    for(unsigned first=0;first<320;first+=160) {
      std::vector<IndexedCoherencePosting> postings;
      for(unsigned i=first;i<first+160;++i) {
        OptimizationGroupFeature feature{4000+i,0,detail::kNativeIndexedDataObject+4000+i,4000+i,
            detail::record_digest(data(32,88000+i))};
        feature.bands[0]=0xa773f07c3020b4d1ULL+2*i;
        postings.push_back({0,feature});
      }
      writer.publish(postings,UINT64_MAX);
    }
    require(writer.snapshot().info().objects>kCoherenceCensusStepIds,"partial census fixture is too small");
  }
  const auto before=compacted_bytes(2);
  f.session.emplace(NativeFileSession::resume_closed_indexed_volume(f.head,id(90),1,resolve,
      {StoreCompressionMode::raw,1,false}));
  f.session->bind_indexed_coherence(backing,limits);
  NativeMaintenancePolicy policy;
  if(census) {
    policy.catalog_census_maximum_ids=small_cap?1:kCoherenceMaxCensusIds;
    policy.catalog_census_minimum_empty_per_step=demand?2:0;
    if(census_case==CatalogCensusCase::admitted && scenario==ModularCatalogCase::available) {
      auto invalid=policy;invalid.catalog_census_maximum_ids=kCoherenceMaxCensusIds+1;
      rejects([&]{NativeGroupMaintenance rejected(*f.session,invalid);},"oversized controller census grant accepted");
      invalid=policy;invalid.catalog_census_minimum_empty_per_step=kCoherenceMaxCensusIds+1;
      rejects([&]{NativeGroupMaintenance rejected(*f.session,invalid);},"oversized census demand accepted");
      invalid={};invalid.catalog_census_minimum_empty_per_step=2;
      rejects([&]{NativeGroupMaintenance rejected(*f.session,invalid);},"census demand without a grant accepted");
    }
  }
  std::optional<NativeGroupMaintenance> owned_controller(std::in_place,*f.session,policy);
  auto& controller=*owned_controller;
  bool exercised_pressure=false;
  struct ReceiptCounts {
    std::uint64_t queries=0,representatives=0,nominations=0,empty=0;
    bool valid=true;
  } receipts;
  const NativeCatalogQueryObserver observer{&receipts,[](void* context,const NativeCatalogQueryReceipt& receipt) noexcept {
    auto& counts=*static_cast<ReceiptCounts*>(context);
    ++counts.queries;
    if(receipt.representative)++counts.representatives;
    else if(!receipt.alternate_cursor)++counts.empty;
    if(receipt.nominated)++counts.nominations;
    counts.valid=counts.valid && receipt.fingerprint && receipt.image==id(1) &&
        receipt.catalog_generation && (!receipt.nominated || receipt.representative) &&
        (!receipt.alternate_cursor || (receipt.alternate_after && *receipt.alternate_cursor>*receipt.alternate_after));
  }};
  for(unsigned i=0;i<1000 && controller.pending();++i) {
    auto observed=f.clock.next();
    // The original tight grant has no spare ID allocation. A separate
    // small reserve admits the census without widening the selected scan.
    observed.physical_available=observed.physical_total/16+64*(33ULL*kNativeExtentBytes+(census && !tight?16384:0));
    observed.catalog_query_observer=&observer;
    const auto prior=controller.progress();
    const auto next=controller.advance(observed,f.clock.now);
    require(next.phase!=Phase::failed && next.coherence_lookups<=prior.coherence_lookups+1 &&
        next.coherence_census_steps<=prior.coherence_census_steps+1 &&
        (next.coherence_census_steps==prior.coherence_census_steps ||
         (next.coherence_lookups==prior.coherence_lookups && next.coherence_census_misses==prior.coherence_census_misses)),
        "numeric catalog exceeded the admitted lookup quantum");
    if(demand && next.coherence_census_steps!=prior.coherence_census_steps) {
      const auto ids=next.coherence_census_bytes/sizeof(std::uint64_t);
      const auto required=2*((ids+kCoherenceCensusStepIds-1)/kCoherenceCensusStepIds);
      require(required>=4 && next.coherence_census_demand==required && receipts.empty>=required,
          "multi-step census did not require actual provider demand per construction step");
    }
    if(pressure && !exercised_pressure && next.coherence_census_bytes) {
      const auto step_count=next.coherence_census_steps;
      if(multi)require(!next.coherence_censuses_ready && !next.coherence_census_misses,
          "partial controller census supplied a proof");
      auto continued=observed;continued.sequence=++f.clock.sequence;continued.continued=true;
      const auto continued_result=controller.advance(continued,f.clock.now);
      require(continued_result.coherence_census_steps==step_count &&
          (!multi || continued_result.coherence_census_misses==next.coherence_census_misses),
          "continued observation built a census page or used incomplete proof");
      const auto catalog_reads=backing->read_calls,image_reads=f.image->read_calls;
      auto foreground=f.clock.next();foreground.physical_available=observed.physical_available;
      foreground.foreground_pending=true;
      const auto foreground_result=controller.advance(foreground,f.clock.now);
      require(foreground_result.deferral==NativeMaintenanceDeferral::foreground &&
          foreground_result.coherence_census_steps==step_count,"foreground census construction was admitted");
      auto busy=f.clock.next();busy.physical_available=observed.physical_available;busy.cpu_busy_ticks=1000;
      const auto busy_result=controller.advance(busy,f.clock.now);
      require(busy_result.deferral==NativeMaintenanceDeferral::cpu && busy_result.coherence_census_steps==step_count &&
          backing->read_calls==catalog_reads && f.image->read_calls==image_reads,
          "foreground or busy CPU census construction was admitted");
      if(owner_shed) {
        const auto before_shed=controller.progress();
        controller.release_optional_discovery_hints();controller.release_optional_discovery_hints();
        const auto shed=controller.progress();
        require(!shed.coherence_census_bytes && !shed.coherence_census_demand &&
            shed.coherence_catalog_bytes==before_shed.coherence_catalog_bytes && shed.coherence_census_steps==step_count &&
            shed.phase==before_shed.phase && shed.deferral==before_shed.deferral && shed.sampled_extents==before_shed.sampled_extents &&
            shed.coherence_lookups==before_shed.coherence_lookups && backing->read_calls==catalog_reads &&
            f.image->read_calls==image_reads,"optional owner shed changed the catalog, group or provider work");
      }else {
        auto low=f.clock.next();low.physical_available=1;
        const auto refused=controller.advance(low,f.clock.now);
        require(refused.deferral==NativeMaintenanceDeferral::memory && !refused.coherence_census_bytes &&
            refused.coherence_census_steps==step_count && !refused.coherence_census_demand,
            "resource refusal retained census allocation or demand, or advanced construction");
      }
      exercised_pressure=true;
    }
  }
  const auto progress=controller.progress();
  const bool grouped=scenario==ModularCatalogCase::available;
  require(!controller.pending() && !f.session->poisoned() && !progress.coherence_failures &&
      progress.published_groups==(grouped?1U:0U) && progress.attempted_groups==(grouped?1U:0U) &&
      (scenario==ModularCatalogCase::masked_only?!progress.coherence_matches:progress.coherence_matches>0),
      "numeric catalog missed a live nomination or used a stale binding");
  require(receipts.valid && receipts.queries==progress.coherence_lookups &&
      receipts.nominations==progress.coherence_matches && receipts.representatives>=receipts.nominations,
      "catalog observer lost a checked result or useful nomination");
  if(census) {
    require((tight || small_cap)?(!progress.coherence_census_steps && !progress.coherence_census_bytes):
        (progress.coherence_census_steps && progress.coherence_censuses_ready &&
         progress.coherence_census_misses<=progress.coherence_cached_misses && (!pressure || exercised_pressure) &&
         (!multi || progress.coherence_census_steps>=3)),
        "explicit census controller did not exercise its admitted proof or tight fallback");
    if(pressure)owned_controller.reset();else controller.cancel();
    NativeGroupMaintenance ordinary(*f.session);
    require(!ordinary.progress().coherence_census_bytes,"retired controller retained catalog census");
    ordinary.cancel();
  }else controller.cancel();
  f.session.reset();
  const auto after=compacted_bytes(3);
  const auto overhead=f.head->extent()+advice->extent()+backing->extent();
  require(grouped?after<before:after==before,"numeric catalog compacted size changed unexpectedly");
  std::cout<<"modular_catalog_discovery scenario="<<static_cast<unsigned>(scenario)
      <<" intervening_extents="<<intervening<<" lookups="<<progress.coherence_lookups
      <<" returned_representatives="<<receipts.representatives<<" nominations="<<receipts.nominations
      <<" groups="<<progress.published_groups<<" catalog_bytes="<<backing->extent()
      <<" complete_before="<<before+overhead<<" complete_after="<<after+overhead<<" byte_exact=true";
  if(census)std::cout<<" census_steps="<<progress.coherence_census_steps<<" censuses_ready="<<progress.coherence_censuses_ready
      <<" census_misses="<<progress.coherence_census_misses<<" pressure="<<exercised_pressure
      <<" tight="<<tight<<" small_cap="<<small_cap<<" multi_step="<<multi;
  if(demand)std::cout<<" minimum_empty_per_step=2 observed_empty_demand="<<progress.coherence_census_demand
      <<" actual_empty_returns="<<receipts.empty;
  std::cout<<'\n';
}
enum class CatalogFunding {available,checkpoint_only,journal_failure,catalog_failure,earlier_keys_only};
void funded_indexed_catalog(CatalogFunding outcome) {
  Fixture f(4096,0,true);
  auto advice=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "funded catalog needs a work journal");
  auto backing=ram(4096);
  auto catalog=IndexedCoherenceWriter::create(backing,id(90),id(1),{kStoreMaxPhysicalBytes});
  const auto initial_end=catalog.snapshot().info().physical_end;
  f.session->bind_indexed_coherence_writer(std::move(catalog));

  const auto first=data(kNativeExtentBytes,117),second=data(kNativeExtentBytes,846);
  put(*f.session,"first",first);put(*f.session,"second",second);
  put(*f.session,"input-a",Bytes(kOptimizationGroupScanInputBytes-2*kNativeExtentBytes));
  if(outcome!=CatalogFunding::checkpoint_only)
    put(*f.session,"input-b",Bytes(kOptimizationGroupScanInputBytes/2));
  const auto before=read_optimization_state(*advice,id(90));
  const auto catalog_writes=backing->write_bytes;
  const auto catalog_calls=backing->calls;
  if(outcome==CatalogFunding::journal_failure)
    advice->fail_at=advice->calls+2; // The first paid slot survives, then the peer fails.
  if(outcome==CatalogFunding::catalog_failure)backing->fail_at=backing->calls;

  {
    NativeGroupMaintenance controller(*f.session);
    finish_pending(f,controller);
    require(controller.progress().checkpoints_published==(outcome==CatalogFunding::journal_failure?0U:1U),
        "catalog reservation confused an acknowledged checkpoint with a failed one");
    const auto reads=backing->read_calls,calls=backing->calls;
    for(unsigned tick=0;tick<4;++tick)f.step(controller);
    require(backing->calls==calls && backing->read_calls==reads,
        "unchanged workload retried catalog maintenance");
  }
  const auto settled=read_optimization_state(*image(advice->stable,4096),id(90));
  const auto view=IndexedCoherenceSnapshot::open(image(backing->stable,4096),id(90),id(1),{kStoreMaxPhysicalBytes});
  require(settled.code==OptimizationReadCode::available && settled.state.group_scan &&
      settled.sequence==before.sequence+1,"funded catalog lost the checked settlement");
  const auto recorded=*settled.state.settled_input_bytes;
  if(outcome==CatalogFunding::available) {
    const auto spent=backing->write_bytes-catalog_writes;
    require(view.info().objects==1+2*(2+kOptimizationXorProjections+kCoherenceModularWidths) &&
        view.has_modular_keys() && view.info().physical_end>initial_end && spent>0 &&
        recorded>=kOptimizationGroupScanInputBytes+spent*kOptimizationGroupScanInputPerWriteByte,
        "automatic feature publication escaped its durable write charge");
    for(const auto& feature:settled.state.group_scan->representatives) {
      const auto shifted=detail::coherence_shift_band(feature.bands);
      require(view.find(0,feature.bands[0])==feature && shifted &&
          view.find(*shifted,feature.bands[*shifted])==feature,"catalog lost its aligned or rolling nomination");
    }
  } else if(outcome==CatalogFunding::checkpoint_only) {
    require(recorded==kOptimizationGroupScanInputBytes && backing->calls==catalog_calls &&
        view.info().objects==1,"checkpoint-only credit permitted catalog writes");
  } else if(outcome==CatalogFunding::journal_failure) {
    require(recorded>kOptimizationGroupScanInputBytes && settled.degraded &&
        backing->calls==catalog_calls && view.info().objects==1 &&
        f.session->optimization_info().phase==NativeOptimizationPhase::terminal,
        "interrupted settlement released catalog writes");
  } else {
    require(recorded>kOptimizationGroupScanInputBytes && backing->calls==catalog_calls+1 &&
        view.info().objects==1 && f.session->optimization_info().phase==NativeOptimizationPhase::ready,
        "a catalog failure discarded the paid checkpoint or retried");
    // Reopening the last valid catalog and charged journal cannot spend the
    // acknowledged input again, even though the optional output was lost.
    reopen_indexed(f,advice,settled.sequence);
    auto recovered=IndexedCoherenceWriter::resume(backing,id(90),id(1),view.info().generation,{kStoreMaxPhysicalBytes});
    f.session->bind_indexed_coherence_writer(std::move(recovered));
    const auto calls=backing->calls;
    NativeGroupMaintenance resumed(*f.session);
    finish_pending(f,resumed);
    require(backing->calls==calls &&
        f.session->optimization_snapshot().state.settled_input_bytes==recorded,
        "catalog restart minted previously charged input");
  }
  const auto user=f.session->snapshot();
  require(!f.session->poisoned() && user.read("first",0,kNativeExtentBytes)==first &&
      user.read("second",0,kNativeExtentBytes)==second,"optional catalog altered acknowledged files");
  user.verify_all();
}
void funded_catalog_generation_refresh() {
  constexpr PagedStoreLimits limits{kStoreMaxPhysicalBytes};
  Fixture f(4096,0,true);
  const auto advice=ram(4096),backing=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "catalog refresh needs funded advice");
  f.session->bind_indexed_coherence_writer(IndexedCoherenceWriter::create(backing,id(90),id(1),limits));
  NativeGroupMaintenance controller(*f.session);
  const auto settle=[&] {
    for(unsigned tick=0;tick<3000 && controller.pending();++tick) {
      auto observed=f.clock.next();
      // Grant only a two-member window and two retained representatives.
      observed.physical_available=observed.physical_total/16+64*(33ULL*kNativeExtentBytes);
      const auto prior=controller.progress();
      const auto progress=controller.advance(observed,f.clock.now);
      const auto lookups=progress.coherence_lookups-prior.coherence_lookups;
      const auto cached=progress.coherence_cached_misses-prior.coherence_cached_misses;
      require(progress.phase!=Phase::failed && !progress.coherence_failures && lookups<=1 &&
          lookups+cached<=4,
          "catalog refresh exceeded the admitted lookup budget");
    }
    require(!controller.pending(),"funded catalog generation did not settle");
    return controller.progress();
  };
  const Bytes credit(3*kOptimizationGroupScanInputBytes/4);
  const auto fund=[&](const char* name) {
    put(*f.session,name,credit);
  };
  const auto prefix=data(kNativeExtentBytes,34113);
  const auto second=data(kNativeExtentBytes,34114);
  put(*f.session,"first",prefix);
  put(*f.session,"second",second);
  fund("credit-a");fund("credit-b");
  const auto initial=settle();
  const auto pinned=IndexedCoherenceSnapshot::open(backing,id(90),id(1),limits);
  require(initial.checkpoints_published==1 && initial.coherence_catalog_bytes==pinned.info().physical_end,
      "first funded generation did not become active");

  const auto original=family(0);
  fund("credit-c");fund("credit-d");
  put(*f.session,"original",original);
  const auto prior_settlement=f.session->optimization_snapshot().state.settled_input_bytes.value();
  const auto prior_writes=backing->write_bytes;
  const auto refreshed=settle();
  const auto current=IndexedCoherenceSnapshot::open(backing,id(90),id(1),limits);
  const auto state=f.session->optimization_snapshot().state;
  require(state.group_scan && state.group_scan->complete && state.settled_input_bytes &&
      refreshed.checkpoints_published==initial.checkpoints_published+1 && !refreshed.published_groups,
      "later foreground input did not fund a new settled generation");
  const auto inode=f.session->snapshot().stat("original").inode;
  const auto feature=std::ranges::find(state.group_scan->representatives,inode,&OptimizationGroupFeature::inode);
  const auto band=feature==state.group_scan->representatives.end()?std::nullopt:detail::coherence_primary_band(feature->bands);
  const auto written=backing->write_bytes-prior_writes;
  require(band && !pinned.find(*band,feature->bands[*band]) && current.find(*band,feature->bands[*band])==*feature &&
      current.info().generation>pinned.info().generation &&
      refreshed.coherence_catalog_bytes==current.info().physical_end && written &&
      *state.settled_input_bytes>=prior_settlement+kOptimizationGroupScanInputBytes+
          written*kOptimizationGroupScanInputPerWriteByte,
      "catalog refresh lost generation isolation or exceeded its durable charge");

  std::vector<std::pair<std::string,Bytes>> expected{{"first",prefix},{"second",second},{"original",original}};
  for(unsigned i=0;i<12;++i) {
    expected.emplace_back("noise-"+std::to_string(i),data(kNativeExtentBytes,34000+i));
    put(*f.session,expected.back().first,expected.back().second);
  }
  auto distant=original;
  distant.back()^=std::byte{0x73};
  expected.emplace_back("distant",std::move(distant));
  put(*f.session,expected.back().first,expected.back().second);
  const auto selected=settle();
  require(selected.coherence_matches>refreshed.coherence_matches && selected.published_groups==1 &&
      selected.attempted_groups==1,"running controller did not use the refreshed catalog");
  const auto stable=image(f.image->stable,4096);
  const auto reopened=NativeVolumeHeadView::open(image(f.head->stable,4096),id(90),
      [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?stable:nullptr;});
  const auto& view=reopened.filesystem();
  view.verify_all();
  require(view.shared_base_info().members==2,"refreshed nomination did not survive independent reopen");
  for(const auto& [name,bytes]:expected)
    require(view.read(name,0,kNativeExtentBytes)==bytes,"catalog refresh changed acknowledged bytes");
  const std::array credit_files{"credit-a","credit-b","credit-c","credit-d"};
  for(const auto* name:credit_files)
    require(view.read(name,0,static_cast<std::uint32_t>(credit.size()+1))==credit,
        "catalog refresh changed sparse funding input");
  std::cout<<"funded_catalog_refresh old_generation="<<pinned.info().generation
      <<" new_generation="<<current.info().generation<<" catalog_write_bytes="<<written
      <<" input_settled="<<*state.settled_input_bytes-prior_settlement
      <<" new_matches="<<selected.coherence_matches-refreshed.coherence_matches
      <<" groups="<<selected.published_groups<<" exact_files="<<expected.size()+credit_files.size()<<'\n';
}
void automatic_indexed_catalog(CatalogFunding outcome) {
  Fixture f(4096,0,true);
  auto advice=ram(4096),backing=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "automatic catalog requires the funded advisory journal");
  unsigned reservations=0;
  const PagedStoreLimits limits{kStoreMaxPhysicalBytes};
  auto storage=std::make_shared<IndexedCoherenceStorage>(limits,[&] {
    ++reservations;
    return backing;
  });
  f.session->configure_indexed_coherence(storage);
  require(!reservations && !backing->extent(),"session attachment allocated an empty catalog");

  const auto first=data(kNativeExtentBytes,214),second=data(kNativeExtentBytes,624);
  put(*f.session,"first",first);put(*f.session,"second",second);
  put(*f.session,"base-input",Bytes(kOptimizationGroupScanInputBytes-2*kNativeExtentBytes));
  const bool earlier_only=outcome==CatalogFunding::earlier_keys_only;
  if(earlier_only) {
    // The grant covers the primary and masked rows plus the root writes.
    // The numeric rows require one further 4 KiB page in this model.
    constexpr auto input=37*4096*kOptimizationGroupScanInputPerWriteByte;
    put(*f.session,"more-input-a",Bytes(input/2));
    put(*f.session,"more-input-b",Bytes(input/2));
  }else if(outcome!=CatalogFunding::checkpoint_only) {
    put(*f.session,"more-input-a",Bytes(3*kOptimizationGroupScanInputBytes/4));
    put(*f.session,"more-input-b",Bytes(3*kOptimizationGroupScanInputBytes/4));
  }
  if(outcome==CatalogFunding::journal_failure)advice->fail_at=advice->calls+2;
  if(outcome==CatalogFunding::catalog_failure)backing->fail_at=0;
  {
    NativeGroupMaintenance controller(*f.session);
    finish_pending(f,controller);
    require(controller.progress().checkpoints_published==(outcome==CatalogFunding::journal_failure?0U:1U),
        "catalog creation changed checkpoint acknowledgment");
  }

  const auto journal=read_optimization_state(*image(advice->stable,4096),id(90));
  require(journal.code==OptimizationReadCode::available && journal.state.group_scan,
      "catalog creation left no recoverable scan checkpoint");
  const auto settled=*journal.state.settled_input_bytes;
  if(outcome==CatalogFunding::checkpoint_only) {
    require(!reservations && !backing->calls && settled==kOptimizationGroupScanInputBytes,
        "checkpoint-only credit allocated or wrote a catalog");
  }else {
    require(reservations==1 && settled>kOptimizationGroupScanInputBytes,
        "a funded catalog creation failed to reserve exactly once");
    if(outcome==CatalogFunding::available || earlier_only) {
      const auto snapshot=IndexedCoherenceSnapshot::open(backing,id(90),id(1),limits);
      const auto projected=kOptimizationXorProjections+(earlier_only?0:kCoherenceModularWidths);
      const auto keys_per_feature=1+projected+static_cast<unsigned>(!earlier_only);
      require(snapshot.info().objects==1+2*keys_per_feature &&
          snapshot.has_projected_keys() && snapshot.has_modular_keys()!=earlier_only && snapshot.info().generation==2 &&
          settled==kOptimizationGroupScanInputBytes+backing->write_bytes*kOptimizationGroupScanInputPerWriteByte,
          "initial catalog and postings escaped one complete charged checkpoint");
      if(earlier_only)std::cout<<"modular_catalog_tight_grant catalog_bytes="<<snapshot.info().physical_end
          <<" charged_catalog_writes="<<backing->write_bytes<<" reservations="<<reservations<<'\n';
      for(const auto& feature:journal.state.group_scan->representatives) {
        const auto shifted=detail::coherence_shift_band(feature.bands);
        require(snapshot.find(0,feature.bands[0])==feature && shifted,
            "initial catalog lost its aligned sample or its expected rolling key");
        const auto rolling=snapshot.find(*shifted,feature.bands[*shifted]);
        require(earlier_only?!rolling:rolling==feature,
            "initial catalog retained a rolling row outside its write grant");
      }
      reopen_indexed(f,advice,journal.sequence);
      const auto mutations=backing->calls;
      f.session->configure_indexed_coherence(storage);
      NativeGroupMaintenance resumed(*f.session);
      finish_pending(f,resumed);
      require(reservations==1 && backing->calls==mutations &&
          f.session->optimization_snapshot().state.settled_input_bytes==settled,
          "retained catalog was reprovisioned or spent credit after reopen");
    } else if(outcome==CatalogFunding::journal_failure) {
      require(!backing->calls && !backing->extent() && journal.degraded,
          "unverified initial settlement exposed catalog writes");
    } else {
      require(backing->calls==1 && !backing->extent() && !journal.degraded,
          "an interrupted initial catalog write invalidated or replayed its paid journal");
      reopen_indexed(f,advice,journal.sequence);
      f.session->configure_indexed_coherence(storage);
      NativeGroupMaintenance resumed(*f.session);
      finish_pending(f,resumed);
      require(reservations==1 && backing->calls==1 &&
          f.session->optimization_snapshot().state.settled_input_bytes==settled,
          "an interrupted initial catalog retried on unchanged evidence");
    }
  }
  const auto user=f.session->snapshot();
  require(!f.session->poisoned() && user.read("first",0,kNativeExtentBytes)==first &&
      user.read("second",0,kNativeExtentBytes)==second,"automatic catalog creation lost acknowledged data");
  user.verify_all();
}
enum class CoherenceCopyOutcome {completed,charge_cut,target_cut};
enum class CatalogSelectionCase {lease_only,selected,before_selection,after_first_barrier,after_selection};
std::size_t compact_full_indexed_catalog(CoherenceCopyOutcome outcome,std::size_t target_cut=0,
    bool alternate_fixture=false,CatalogSelectionCase selection_case=CatalogSelectionCase::lease_only,
    PacingEvidence* pacing=nullptr) {
  if(pacing && (outcome!=CoherenceCopyOutcome::completed || target_cut!=0 || !alternate_fixture ||
      selection_case!=CatalogSelectionCase::lease_only))
    throw std::runtime_error("pacing observer outside selected fixture");
  Fixture f(4096,0,true);
  auto advice=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "catalog copy needs funded advice");
  // The backing holds exactly one incremental page rewrite after creation.
  // This is fixture pressure; Windows uses a headroom-derived layout.
  const PagedStoreLimits limits{39*4096};
  const bool identified=selection_case!=CatalogSelectionCase::lease_only;
  const bool selection_failed=identified && selection_case!=CatalogSelectionCase::selected;
  const auto first_identity=identified?id(40):StoreIdentity{};
  const auto second_identity=identified?id(41):StoreIdentity{};
  std::vector<std::shared_ptr<Ram>> backings;
  const auto reserve=[&]() -> std::shared_ptr<StoreByteIo> {
    if(backings.size()==2)throw std::runtime_error("unexpected catalog reservation");
    return backings.emplace_back(ram(4096));
  };
  auto owner=identified?std::make_shared<IndexedCoherenceStorage>(limits,[&] {
    const auto identity=backings.empty()?first_identity:second_identity;
    return IndexedCoherenceStorage::Reservation{identity,reserve()};
  },[](StoreIdentity)->std::shared_ptr<StoreByteIo> {return {};})
      :std::make_shared<IndexedCoherenceStorage>(limits,reserve);
  f.session->configure_indexed_coherence(owner);
  const auto stable=data(kNativeExtentBytes,1207);
  auto old=data(kNativeExtentBytes,373);
  if(alternate_fixture) {
    // Share one measured masked signature while leaving the rest of the
    // data unrelated. The later live extent becomes the primary row.
    constexpr auto differing=std::byte{0x30};
    for(std::size_t sample=0;sample<16;++sample)for(std::size_t i=0;i<64;++i) {
      const auto at=sample*(kNativeExtentBytes/16)+i;
      old[at]=(old[at]&differing)|(stable[at]&~differing);
    }
    put(*f.session,"edited",old);
    put(*f.session,"keep",stable);
  }else {
    put(*f.session,"keep",stable);
    put(*f.session,"edited",old);
  }
  unsigned funding=0;
  const auto earn=[&](unsigned count) {
    for(unsigned i=0;i<count;++i)
      put(*f.session,"credit-"+std::to_string(funding++),Bytes(3*kOptimizationGroupScanInputBytes/4));
  };
  const auto edit=[&](const Bytes& bytes) {
    const auto opened=f.session->open("edited",{true,true,false});
    f.session->write(opened,0,bytes);f.session->cleanup(opened,false);f.session->close(opened);
  };
  const auto earn_selection=[&] {
    if(identified)for(unsigned i=0;i<2;++i)
      put(*f.session,"credit-"+std::to_string(funding++),Bytes(kOptimizationGroupScanInputBytes/2));
  };
  earn(3);
  earn_selection();
  NativeGroupMaintenance controller(*f.session);
  finish_pending(f,controller,pacing?pacing->select(3,6000):nullptr);
  require(backings.size()==1 && controller.progress().coherence_catalog_bytes>0,"fixture failed to create initial catalog");
  const auto data_view=f.session->snapshot();
  if(identified) {
    const auto initial=IndexedCoherenceSnapshot::open(backings.front(),id(90),id(1),limits,first_identity);
    require(f.session->optimization_snapshot().state.catalog_selection==
        OptimizationCatalogSelection{id(1),first_identity,initial.info().generation},
        "first catalog lacks a durable backing identity");
  }
  const auto first_scan=f.session->optimization_snapshot().state.group_scan;
  require(first_scan.has_value(),"catalog copy fixture lost its first scan checkpoint");
  const auto find_feature=[&](std::string_view name) {
    const auto inode=data_view.stat(name).inode;
    const auto found=std::ranges::find(first_scan->representatives,inode,&OptimizationGroupFeature::inode);
    if(found==first_scan->representatives.end())throw std::runtime_error("fixture lost a sampled file");
    return *found;
  };
  const auto keep=find_feature("keep"),stale=find_feature("edited");
  const auto projected_key=[&](const OptimizationGroupFeature& feature) {
    const auto row=std::ranges::find(first_scan->representatives,feature.object,&OptimizationGroupFeature::object)-
        first_scan->representatives.begin();
    const auto projection=std::ranges::find(first_scan->projections,row,&OptimizationGroupProjection::representative);
    if(projection==first_scan->projections.end())throw std::runtime_error("fixture lost its masked signature");
    return projection->signatures[2];
  };
  constexpr auto masked_band=static_cast<std::uint32_t>(kOptimizationGroupBands)+2;
  const auto keep_key=projected_key(keep),stale_key=projected_key(stale);
  auto projected_keep=keep;projected_keep.bands={};
  const auto active=backings.front();
  edit(data(kNativeExtentBytes,57012));
  earn(2);
  finish_pending(f,controller,pacing?pacing->select(4,6000):nullptr);
  const auto full=active->extent();
  const auto before=f.session->optimization_snapshot();
  require(backings.size()==1 && full==limits.maximum_physical_bytes,"fixture did not fill the selected catalog");
  if(identified)require(before.state.catalog_selection && before.state.catalog_selection->backing==first_identity,
      "append changed the selected backing");

  const auto latest=data(kNativeExtentBytes,27992);
  edit(latest);
  earn(1);
  const auto old_writes=active->calls;
  finish_pending(f,controller,pacing?pacing->select(5,6000):nullptr);
  require(backings.size()==2 && !backings.back()->calls && !backings.back()->extent() &&
      f.session->optimization_snapshot().sequence==before.sequence,
      "blocked copy spent its charge or wrote before sufficient credit");
  const auto candidate=backings.back();
  const auto probe_reads=active->read_calls+candidate->read_calls;
  for(unsigned i=0;i<10;++i)f.step(controller);
  require(!controller.pending() && active->read_calls+candidate->read_calls==probe_reads &&
      active->calls==old_writes && !candidate->calls,"credit wait polled the old catalog or replacement");

  if(outcome==CoherenceCopyOutcome::charge_cut)advice->fail_at=advice->calls+2;
  if(outcome==CoherenceCopyOutcome::target_cut)candidate->fail_at=target_cut;
  if(selection_failed) {
    // The copy charge writes a full two-slot pair first. Cut the separate
    // selection pair before its first write, after its first barrier or
    // after its final barrier reported completion to the backing.
    const auto selection_start=advice->calls+4;
    advice->fail_at=selection_start+(selection_case==CatalogSelectionCase::before_selection?0:
        (selection_case==CatalogSelectionCase::after_first_barrier?1:3));
    if(selection_case!=CatalogSelectionCase::before_selection)advice->failure=1;
  }
  const auto unrelated=data(kNativeExtentBytes,69923);
  put(*f.session,"other",unrelated);
  earn(2); // While the planner pins the previous, immutable file checkpoint.
  earn_selection();
  finish_pending(f,controller,pacing?pacing->select(6,6000):nullptr);
  const auto progress=controller.progress();
  const auto copy_calls=candidate->calls;
  require(backings.size()==2 && active->calls==old_writes,"compaction modified the old catalog or restarted on unrelated input");
  const auto original=IndexedCoherenceSnapshot::open(active,id(90),id(1),limits,first_identity);
  constexpr auto numeric_band=kCoherenceModularBand+2;
  const auto keep_numeric=detail::native_group_delta_signatures(stable)[2];
  const auto stale_numeric=detail::native_group_delta_signatures(old)[2];
  const auto keep_shift=detail::coherence_shift_band(keep.bands),stale_shift=detail::coherence_shift_band(stale.bands);
  require(keep_shift && stale_shift && original.find(*keep_shift,keep.bands[*keep_shift])==keep &&
      original.find(*stale_shift,stale.bands[*stale_shift])==stale,
      "compaction changed the original rolling bindings");
  require(original.find(0,keep.bands[0])==keep && original.find(0,stale.bands[0])==stale,
      "compaction altered the existing catalog's live or old bindings");
  require(original.find(numeric_band,keep_numeric)==projected_keep && original.find(numeric_band,stale_numeric),
      "compaction changed the original numeric catalog");
  if(alternate_fixture) {
    auto projected_stale=stale;projected_stale.bands={};
    const auto retired=original.next_alternate(masked_band,keep_key);
    require(keep_key==stale_key && original.has_alternates() && retired &&
        retired->representative==projected_stale && original.find(masked_band,keep_key)==projected_keep,
        "rotation fixture did not preserve the stale alternate beside its live primary");
  }
  const auto settled=read_optimization_state(*image(advice->stable,4096),id(90));
  require(settled.code==OptimizationReadCode::available && settled.state.settled_input_bytes &&
      before.state.settled_input_bytes &&
      *settled.state.settled_input_bytes>*before.state.settled_input_bytes,"copy did not settle its write budget");
  if(outcome==CoherenceCopyOutcome::completed) {
    const auto replacement=IndexedCoherenceSnapshot::open(candidate,id(90),id(1),limits,second_identity);
    const bool stale_masked_removed=alternate_fixture?
        replacement.has_alternates() && !replacement.next_alternate(masked_band,keep_key):
        !replacement.find(masked_band,stale_key);
    require(replacement.info().objects==3+kOptimizationXorProjections+kCoherenceModularWidths &&
        replacement.find(0,keep.bands[0])==keep && replacement.find(numeric_band,keep_numeric)==projected_keep &&
        !replacement.find(numeric_band,stale_numeric) &&
        replacement.find(*keep_shift,keep.bands[*keep_shift])==keep &&
        !replacement.find(*stale_shift,stale.bands[*stale_shift]) &&
        replacement.find(masked_band,keep_key)==projected_keep && !replacement.find(0,stale.bands[0]) &&
        stale_masked_removed,"compaction kept stale postings or lost a current representative");
    if(selection_failed) {
      require(!progress.coherence_compactions && progress.coherence_discards==1 &&
          progress.coherence_catalog_bytes==full && f.session->optimization_info().phase==NativeOptimizationPhase::terminal,
          "an uncertain selector publication displaced the live catalog");
    }else {
      require(progress.coherence_compactions==1 && !progress.coherence_discards &&
          progress.coherence_compacted_bytes_saved==full-replacement.info().physical_end,
          "verified replacement did not switch the live catalog");
    }
    if(alternate_fixture)std::cout<<"coherence_alternate_rotation old_bytes="<<full
        <<" new_bytes="<<replacement.info().physical_end<<" stale_alternate_removed=1 live_primary_preserved=1\n";
    const bool selected_replacement=identified && selection_case!=CatalogSelectionCase::before_selection;
    const auto selection_cost=selected_replacement?kOptimizationGroupScanInputBytes:0;
    require(*settled.state.settled_input_bytes-*before.state.settled_input_bytes==
        kOptimizationGroupScanInputBytes+selection_cost+candidate->write_bytes*kOptimizationGroupScanInputPerWriteByte,
        "candidate grew beyond the durable write charge");
    if(identified) {
      require(settled.state.catalog_selection==(selected_replacement?
          std::optional(OptimizationCatalogSelection{id(1),second_identity,replacement.info().generation}):
          before.state.catalog_selection),"power-cut journal chose the wrong catalog");
      require(settled.degraded==(selection_case==CatalogSelectionCase::after_first_barrier),
          "selector did not preserve the expected paired-slot state");
      const auto restart=[&](bool misdirect) {
        Fixture restarted(image(f.head->stable,4096),image(f.image->stable,4096));
        auto recovered_advice=image(advice->stable,4096);
        const auto rebound=restarted.session->resume_budgeted_optimization_area(recovered_advice,settled.sequence);
        require(rebound.repair_pending==settled.degraded &&
            rebound.phase==(settled.degraded?NativeOptimizationPhase::unavailable:NativeOptimizationPhase::ready),
            "restart could not reopen the selected advice");
        std::vector<StoreIdentity> resolved;
        const auto prior=image(active->stable,4096),next=image(candidate->stable,4096);
        std::size_t new_reservations=0;
        auto storage=std::make_shared<IndexedCoherenceStorage>(limits,[&] {
          ++new_reservations;
          return IndexedCoherenceStorage::Reservation{};
        },[&](StoreIdentity identity)->std::shared_ptr<StoreByteIo> {
          resolved.push_back(identity);
          return (identity==second_identity)!=misdirect?next:prior;
        });
        restarted.session->configure_indexed_coherence(storage);
        require(resolved.empty(),"configuring the catalog performed synchronous recovery I/O");
        NativeGroupMaintenance reopened(*restarted.session);
        if(rebound.repair_pending) {
          for(unsigned i=0;i<4;++i)restarted.step(reopened);
          require(resolved.empty(),"catalog opened from advice awaiting funded repair");
          put(*restarted.session,"repair-credit",Bytes(kOptimizationAreaBytes));
          require(restarted.session->repair_budgeted_optimization_area().state.phase==NativeOptimizationPhase::ready,
              "fresh input did not repair a split selector pair");
        }
        for(unsigned i=0;i<50 && resolved.empty();++i)restarted.step(reopened);
        const auto catalog_bytes=(selected_replacement?next:prior)->extent();
        require(resolved==std::vector<StoreIdentity>{settled.state.catalog_selection->backing} &&
            reopened.progress().coherence_catalog_bytes==(misdirect?0:catalog_bytes) && !new_reservations,
            "fresh session did not resolve only the durably selected backing");
        require(!prior->writes && !next->writes,"restart rewrote a catalog before fresh work");
        const auto reopened_data=restarted.session->snapshot();
        require(reopened_data.read("keep",0,kNativeExtentBytes)==stable &&
            reopened_data.read("edited",0,kNativeExtentBytes)==latest &&
            reopened_data.read("other",0,kNativeExtentBytes)==unrelated,"restart changed acknowledged files");
        reopened_data.verify_all();
        if(selection_case==CatalogSelectionCase::after_selection) {
          const auto after=data(kNativeExtentBytes,40552);
          put(*restarted.session,"after-restart",after);
          put(*restarted.session,"fresh-credit-a",Bytes(3*kOptimizationGroupScanInputBytes/4));
          put(*restarted.session,"fresh-credit-b",Bytes(3*kOptimizationGroupScanInputBytes/4));
          finish_pending(restarted,reopened);
          const auto continued=IndexedCoherenceSnapshot::open(next,id(90),id(1),limits,second_identity);
          require(continued.info().generation>replacement.info().generation && !prior->writes &&
              restarted.session->optimization_snapshot().state.catalog_selection==settled.state.catalog_selection &&
              continued.find(0,keep.bands[0])==keep &&
              restarted.session->snapshot().read("after-restart",0,kNativeExtentBytes)==after,
              "reopened catalog could not publish fresh advice without changing its selection");
        }
      };
      restart(false);
      if(selection_case==CatalogSelectionCase::before_selection)restart(true);
    }
    if(!selection_failed) {
      put(*f.session,"after-copy",data(kNativeExtentBytes,40552));
      earn(2);
      finish_pending(f,controller,pacing?pacing->select(7,6000):nullptr);
      const auto newer=IndexedCoherenceSnapshot::open(candidate,id(90),id(1),limits,second_identity);
      require(newer.info().generation>replacement.info().generation &&
          newer.find(0,keep.bands[0])==keep,"the compacted catalog did not admit a new write");
    }
  }else {
    require(!progress.coherence_compactions && progress.coherence_discards==1 &&
        progress.coherence_catalog_bytes==full,"interrupted copy displaced the checked old catalog");
    require(outcome==CoherenceCopyOutcome::charge_cut?(!candidate->calls && settled.degraded):
        (candidate->calls==target_cut+1 && (candidate->extent()!=0)==(target_cut!=0) && !settled.degraded),
        "catalog started before the verified charge or retried a failed write");
  }
  const auto view=f.session->snapshot();
  require(!f.session->poisoned() && view.read("keep",0,kNativeExtentBytes)==stable &&
      view.read("edited",0,kNativeExtentBytes)==latest && view.read("other",0,kNativeExtentBytes)==unrelated,
      "catalog copy or recovery affected acknowledged file bytes");
  view.verify_all();
  return copy_calls;
}
void indexed_catalog_reclamation_at_scale(std::optional<std::size_t> final_flush_cut={}) {
  constexpr PagedStoreLimits limits{64*1024*1024};
  constexpr unsigned offered_keys=16384;
  constexpr std::uint64_t fingerprint_base=0xd49bd1a5de10aceeULL;
  Fixture f(4096,0,true);
  auto advice=ram(4096);
  require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
      "large catalog requires an admitted budget area");
  const auto left=data(kNativeExtentBytes,12107),right=data(kNativeExtentBytes,97001);
  put(*f.session,"left",left);
  put(*f.session,"right",right);
  const auto feature=[&](std::string_view path,const Bytes& expected) {
    const auto pages=PagedObjectStoreSnapshot::open(f.image,limits);
    const detail::IndexedVolumeView view(pages,pages.read(1));
    const auto inode=view.resolve(path).inode;
    const auto sample=view.sample_content({inode,0},detail::IndexedContentLookup::exact,{});
    require(sample && sample->payload==expected,"seeded extent is absent or different");
    return OptimizationGroupFeature{inode,0,sample->token.object,sample->token.revision,detail::record_digest(expected)};
  };
  const auto older=feature("left",left),newer=feature("right",right);
  require(older.revision<newer.revision,"fixture needs displaced live nominations");
  auto active=ram(4096);
  const std::weak_ptr<Ram> retired=active;
  auto row=[&](unsigned index,bool newest) {
    auto sample=newest?newer:older;
    sample.bands[0]=fingerprint_base+2*index;
    return IndexedCoherencePosting{0,sample};
  };
  unsigned seeded_keys=0;
  {
    auto seed=IndexedCoherenceWriter::create(active,id(90),id(1),limits);
    std::vector<IndexedCoherencePosting> postings;
    postings.reserve(160);
    for(unsigned width=128;seeded_keys<offered_keys;) {
      const auto count=(std::min)(width,offered_keys-seeded_keys);
      postings.clear();
      for(unsigned i=seeded_keys;i<seeded_keys+count;++i) {
        if(i%4==0)postings.push_back(row(i,false));
        postings.push_back(row(i,true));
      }
      try {
        (void)seed.publish(postings,UINT64_MAX);
        seeded_keys+=count;
      }catch(const PagedStoreCapacityError& error) {
        require(error.physical_space_exhausted() && !seed.poisoned(),"catalog seeding did not reach a clean space refusal");
        if(width==1)break;
        width/=2;
      }
    }
  }
  auto pinned=std::optional(IndexedCoherenceSnapshot::open(active,id(90),id(1),limits));
  const auto old=pinned->info();
  require(seeded_keys>=offered_keys/2 && seeded_keys<offered_keys &&
      old.objects>seeded_keys && old.physical_end<=limits.maximum_physical_bytes,
      "large catalog did not exercise append pressure with live alternates");
  const auto compact_bound=[&] {
    const auto pages=PagedObjectStoreSnapshot::open(active,limits);
    return pages.rebuilt_size(profile_object_records(pages,4096))+8192; // Both commit records are written again.
  }();
  std::shared_ptr<Ram> replacement;
  auto storage=std::make_shared<IndexedCoherenceStorage>(limits,[&]() -> std::shared_ptr<StoreByteIo> {
    require(!replacement,"large catalog repeatedly reserved a replacement");
    return replacement=ram(4096);
  },IndexedCoherenceWriter::resume(active,id(90),id(1),old.generation,limits));
  f.session->configure_indexed_coherence(storage);
  const auto writes_before=active->write_bytes;

  const Bytes zeros(1024*1024);
  f.session->create_entry("credit");
  const auto credit_handle=f.session->open("credit",{true,true,false});
  std::uint64_t credited=0;
  const auto fund=[&](std::uint64_t bytes) {
    while(bytes) {
      const auto count=static_cast<std::size_t>((std::min)(bytes,std::uint64_t{zeros.size()}));
      f.session->write(credit_handle,credited,std::span(zeros).first(count));
      credited+=count;
      bytes-=count;
    }
  };
  fund(kOptimizationGroupScanInputBytes+zeros.size());
  NativeGroupMaintenance controller(*f.session);
  std::uint64_t opportunities=0,maximum_step_read=0,maximum_step_write=0;
  bool foreground_checked=false;
  const auto advance=[&] {
    require(++opportunities<120000,"large catalog did not settle within the modeled opportunities");
    const auto read=active->read_bytes+(replacement?replacement->read_bytes:0);
    const auto written=active->write_bytes+(replacement?replacement->write_bytes:0);
    const auto progress=f.step(controller);
    require(progress.phase!=Phase::failed,"large catalog maintenance failed");
    maximum_step_read=(std::max)(maximum_step_read,active->read_bytes+(replacement?replacement->read_bytes:0)-read);
    maximum_step_write=(std::max)(maximum_step_write,active->write_bytes+(replacement?replacement->write_bytes:0)-written);
    if(replacement && !foreground_checked) {
      const auto traffic=active->read_bytes+active->write_bytes+replacement->read_bytes+replacement->write_bytes;
      auto foreground=f.clock.next();
      foreground.foreground_pending=true;
      const auto deferred=controller.advance(foreground,f.clock.now);
      require(deferred.deferral==Defer::foreground &&
          traffic==active->read_bytes+active->write_bytes+replacement->read_bytes+replacement->write_bytes,
          "catalog copy performed I/O during foreground admission");
      foreground_checked=true;
    }
  };
  while(controller.pending())advance();
  const auto unfunded=f.session->optimization_snapshot();
  require(replacement && !replacement->extent() && !replacement->write_bytes && foreground_checked &&
      !unfunded.state.group_scan && active->write_bytes==writes_before,
      "space refusal failed to wait for credit on the untouched old catalog");
  const auto waiting_reads=active->read_bytes;
  for(unsigned i=0;i<8;++i)f.step(controller);
  require(!controller.pending() && active->read_bytes==waiting_reads && !replacement->calls,
      "unfunded catalog copy continued polling its backings");
  fund((compact_bound+2*1024*1024)*kOptimizationGroupScanInputPerWriteByte);
  f.session->cleanup(credit_handle,false);
  f.session->close(credit_handle);
  const auto verify_files=[&] {
    const auto source=NativeVolumeHeadView::open(f.head,id(90),
        [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?f.image:nullptr;});
    const auto& independent=source.filesystem();
    independent.verify_all();
    require(independent.read("left",0,kNativeExtentBytes)==left &&
        independent.read("right",0,kNativeExtentBytes)==right && independent.stat("credit").logical_bytes==credited,
        "catalog reclamation affected acknowledged file bytes");
    for(std::uint64_t at=0;at<credited;at+=zeros.size()) {
      const auto count=static_cast<std::uint32_t>((std::min)(credited-at,std::uint64_t{zeros.size()}));
      require(std::ranges::equal(independent.read("credit",at,count),std::span(zeros).first(count)),
          "catalog reclamation changed sparse file contents");
    }
  };
  if(final_flush_cut) {
    replacement->fail_at=*final_flush_cut;
    replacement->failure=1;
  }
  while(controller.pending() && !controller.progress().coherence_compactions &&
      !controller.progress().coherence_discards)advance();
  const auto rotation=controller.progress();
  const auto packed=IndexedCoherenceSnapshot::open(replacement,id(90),id(1),limits);
  const auto packed_info=packed.info();
  const auto charged=f.session->optimization_snapshot();
  const auto copy_writes=replacement->write_bytes;
  require(packed_info.objects==old.objects && packed_info.metadata_page_bytes==4096 &&
      packed_info.physical_end<compact_bound-8192 && active->write_bytes==writes_before &&
      !charged.state.group_scan && charged.state.settled_input_bytes && unfunded.state.settled_input_bytes &&
      *charged.state.settled_input_bytes-*unfunded.state.settled_input_bytes==
          kOptimizationGroupScanInputBytes+copy_writes*kOptimizationGroupScanInputPerWriteByte,
      "large copy failed to retain every row, choose the smaller layout or settle its exact charge");
  if(final_flush_cut) {
    require(!rotation.coherence_compactions && rotation.coherence_discards==1 &&
        rotation.coherence_catalog_bytes==old.physical_end && replacement->calls==*final_flush_cut+1 &&
        pinned->find(0,fingerprint_base)==row(0,true).representative,
        "interrupted replacement displaced the selected catalog");
    verify_files();
    std::cout<<"coherence_scale_cut cut="<<*final_flush_cut<<" source_bytes="<<old.physical_end
        <<" unpublished_bytes="<<packed_info.physical_end<<" copy_writes="<<copy_writes
        <<" old_catalog_selected=1 exact_cpu_readback=1\n";
    return;
  }
  require(rotation.coherence_compactions==1 && !rotation.coherence_discards,
      "verified catalog copy was not selected");
  const auto copy_calls=replacement->calls;
  while(controller.pending())advance();
  const auto resumed=IndexedCoherenceSnapshot::open(replacement,id(90),id(1),limits);
  const auto scan=f.session->optimization_snapshot().state.group_scan;
  require(scan && resumed.info().generation>packed_info.generation &&
      resumed.info().objects>old.objects,"the ordinary scan did not append after reclamation");
  std::uint64_t checked_alternates=0;
  for(unsigned i=0;i<seeded_keys;++i) {
    const auto key=fingerprint_base+2*i;
    const auto expected=row(i,true).representative;
    require(pinned->find(0,key)==expected && packed.find(0,key)==expected && resumed.find(0,key)==expected,
        "rotation or resumed append lost a live primary nomination");
    const auto alt=pinned->next_alternate(0,key);
    const auto next=resumed.next_alternate(0,key);
    require(bool(next)==bool(alt) && (!alt || next->representative==alt->representative),
        "rotation lost a live alternate nomination");
    checked_alternates+=bool(alt);
  }
  require(old.objects==1+seeded_keys+checked_alternates &&
      active->write_bytes==writes_before && active->extent()==old.physical_end,
      "the pinned source changed or its inventory was incompletely checked");
  const auto combined=active->extent()+replacement->extent();
  active.reset();
  require(!retired.expired(),"old catalog did not remain owned by its reader");
  pinned.reset();
  require(retired.expired(),"retired catalog backing outlived its final reader");
  verify_files();
  std::cout<<"coherence_scale_reclaimed primary="<<seeded_keys<<" alternates="<<checked_alternates
      <<" source_bytes="<<old.physical_end<<" packed_bytes="<<packed_info.physical_end
      <<" resumed_bytes="<<resumed.info().physical_end<<" retained_reader_combined_bytes="<<combined
      <<" compact_page_projection_bytes="<<compact_bound-8192
      <<" copy_writes="<<copy_writes<<" copy_calls="<<copy_calls<<" opportunities="<<opportunities
      <<" maximum_step_read_bytes="<<maximum_step_read<<" maximum_step_write_bytes="<<maximum_step_write
      <<" input_credit_bytes="<<credited<<" source_released=1 foreground_yield=1 exact_cpu_readback=1\n";
}

void indexed_scan_checkpoint_faults() {
  for(const auto unit:{4096U,65536U})for(unsigned mode=0;mode<3;++mode)for(unsigned cut=0;cut<4;++cut) {
    Fixture f(4096,0,true);auto advice=ram(unit);
    require(f.session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,
        "checkpoint fault fixture advice ownership");
    put(*f.session,"f0",family(0));put(*f.session,"f1",family(1));
    put(*f.session,"funding",Bytes(kOptimizationGroupScanInputBytes-2*kNativeExtentBytes));
    advice->fail_at=advice->calls+cut;advice->failure=mode;
    NativeGroupMaintenance controller(*f.session);finish_pending(f,controller);
    require(advice->calls==advice->fail_at+1,"scan checkpoint did not stop at the scheduled interruption");
    require(!f.session->poisoned() && controller.progress().published_groups==1 &&
        controller.progress().checkpoints_published==0 &&
        f.session->optimization_info().phase==NativeOptimizationPhase::terminal,
        "optional checkpoint failure fenced data or acknowledged an incomplete write");
    const auto writes=advice->writes;
    f.step(controller);require(advice->writes==writes,"failed checkpoint retried");
    const auto recovered=read_optimization_state(*image(advice->stable,unit),id(90));
    require(recovered.code==OptimizationReadCode::available && (recovered.sequence==1 || recovered.sequence==2) &&
        (recovered.sequence==1?!recovered.state.group_scan:
         recovered.state.group_scan && recovered.state.group_scan->complete),
        "power cut exposed a partial scan checkpoint");
    f.verify(2);++faults;
  }
}
}
int main(int argc,char** argv){try{
  if(argc==2 && std::string_view(argv[1])=="--strict-fixture-geometry") {
    strict_fixture_geometry();
    require(checks==21 && faults==0,"strict geometry census");
    std::cout<<"PASS: group strict fixture geometry read_sizes=4 refused=3 seeds=7 refused=2 fault_sums=3 refused=2\n";
    return 0;
  }
  if(argc==2 && std::string_view(argv[1])=="--indexed-cold-copy") {
    indexed_cold_batch_copy();
    indexed_byte_plane_recovery();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-resume") {
    persistent_indexed_scan();
    retain_distant_indexed_candidate();
    retain_distant_indexed_candidate(true);
    indexed_scan_checkpoint_faults();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-displaced-coherence") {
    indexed_catalog_metadata_space_refusal();
    indexed_catalog_displaced_candidate();
    indexed_catalog_alternate_publication();
    compact_full_indexed_catalog(CoherenceCopyOutcome::completed,0,true);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-displaced-coherence-pacing") {
    PacingEvidence pacing;
    indexed_catalog_metadata_space_refusal();
    indexed_catalog_displaced_candidate(&pacing);
    indexed_catalog_alternate_publication();
    compact_full_indexed_catalog(CoherenceCopyOutcome::completed,0,true,CatalogSelectionCase::lease_only,&pacing);
    pacing.report();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-coherence-capacity") {
    indexed_catalog_metadata_space_refusal();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-coherence-ranges") {
    indexed_catalog_sparse_range_reads();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-coherence-census") {
    for(const auto unit:{4096U,65536U})for(const bool legacy:{false,true})
      indexed_catalog_sparse_range_reads(512,{64*1024*1024},legacy,true,unit);
  } else if(argc==2 && std::string_view(argv[1])=="--profile-coherence-census") {
    for(const auto unit:{4096U,65536U})for(const bool legacy:{false,true})
      indexed_catalog_sparse_range_reads(4096,{64*1024*1024},legacy,true,unit);
  } else if(argc==2 && std::string_view(argv[1])=="--profile-coherence-census-large") {
    for(const auto unit:{4096U,65536U})for(const bool legacy:{false,true})
      indexed_catalog_sparse_range_reads(16384,{256*1024*1024},legacy,true,unit);
  } else if(argc==2 && std::string_view(argv[1])=="--profile-coherence-ingestion") {
    indexed_catalog_sparse_range_reads(16384,{256*1024*1024});
  } else if(argc==2 && std::string_view(argv[1])=="--profile-coherence-ingestion-legacy") {
    indexed_catalog_sparse_range_reads(16384,{256*1024*1024},true);
  } else if(argc==2 && std::string_view(argv[1])=="--profile-coherence-reclamation") {
    indexed_catalog_reclamation_at_scale();
  } else if(argc==3 && std::string_view(argv[1])=="--profile-coherence-reclamation-cut") {
    indexed_catalog_reclamation_at_scale(std::stoul(argv[2]));
  } else if((argc==3 && (std::string_view(argv[1])=="--profile-public-secondary-coherence" ||
      std::string_view(argv[1])=="--profile-public-secondary-coherence-census" ||
      std::string_view(argv[1])=="--profile-public-coherence-census")) ||
      (argc==4 && (std::string_view(argv[1])=="--profile-public-coherence-census-demand" ||
      std::string_view(argv[1])=="--profile-public-secondary-coherence-census-demand"))) {
    const auto file=ReadOnlyFile::open(argv[2]);
    require(file.size()==kNativeExtentBytes,"public coherence fixture must be one extent");
    Bytes sample(kNativeExtentBytes);
    file.read_exact_at(0,sample.data(),sample.size());
    const std::string_view mode=argv[1];
    std::uint32_t minimum_empty_per_step=0;
    if(argc==4) {
      const std::string_view text=argv[3];
      const auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),minimum_empty_per_step);
      require(error==std::errc{} && end==text.data()+text.size() && minimum_empty_per_step>=2 &&
          minimum_empty_per_step<=kCoherenceMaxCensusIds,"invalid positive-control demand threshold");
    }
    indexed_catalog_shift_candidate(mode!="--profile-public-coherence-census" && mode!="--profile-public-coherence-census-demand",
        std::move(sample),mode!="--profile-public-secondary-coherence",minimum_empty_per_step);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-optional-owner-shed") {
    indexed_ordinal_owner_shed();
    indexed_modular_catalog_discovery(ModularCatalogCase::available,CatalogCensusCase::owner_shed);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-coherence-census-controller") {
    for(const auto scenario:{ModularCatalogCase::available,ModularCatalogCase::masked_only,ModularCatalogCase::stale})
      indexed_modular_catalog_discovery(scenario,CatalogCensusCase::admitted);
    for(const auto census:{CatalogCensusCase::pressure,CatalogCensusCase::multi_step_pressure,CatalogCensusCase::multi_step_demand,
        CatalogCensusCase::tight_grant,CatalogCensusCase::small_cap})
      indexed_modular_catalog_discovery(ModularCatalogCase::available,census);
    indexed_catalog_shift_candidate(true,{},true);
    indexed_catalog_shift_candidate(true,{},true,2);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-projected-coherence") {
    indexed_catalog_shift_candidate();
    indexed_catalog_shift_candidate(true);
    for(const auto scenario:{ModularCatalogCase::available,ModularCatalogCase::masked_only,ModularCatalogCase::stale})
      indexed_modular_catalog_discovery(scenario);
    for(const auto scenario:{CatalogCase::available,CatalogCase::aligned_only,CatalogCase::unavailable,CatalogCase::stale})
      indexed_catalog_discovery(scenario,true);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-coherence") {
    for(const auto scenario:{CatalogCase::available,CatalogCase::unavailable,CatalogCase::memory_pressure,CatalogCase::stale})
      indexed_catalog_discovery(scenario);
    for(const auto outcome:{CatalogFunding::available,CatalogFunding::checkpoint_only,
        CatalogFunding::journal_failure,CatalogFunding::catalog_failure}) {
      funded_indexed_catalog(outcome);
      automatic_indexed_catalog(outcome);
    }
    funded_catalog_generation_refresh();
    automatic_indexed_catalog(CatalogFunding::earlier_keys_only);
    const auto writes_and_barriers=compact_full_indexed_catalog(CoherenceCopyOutcome::completed);
    require(writes_and_barriers>1,"completed catalog copy never reached the final barrier");
    compact_full_indexed_catalog(CoherenceCopyOutcome::charge_cut);
    compact_full_indexed_catalog(CoherenceCopyOutcome::target_cut);
    compact_full_indexed_catalog(CoherenceCopyOutcome::target_cut,writes_and_barriers-1);
    for(const auto selection:{CatalogSelectionCase::selected,CatalogSelectionCase::before_selection,
        CatalogSelectionCase::after_first_barrier,CatalogSelectionCase::after_selection})
      compact_full_indexed_catalog(CoherenceCopyOutcome::completed,0,false,selection);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-xor") {
    xor_indexed_family(true);
    xor_indexed_family(true,true);
    xor_reference_selection(anchor_search_fixture::IndexedBatchPattern::xor_reference);
    xor_reference_selection(anchor_search_fixture::IndexedBatchPattern::xor_tile_reference);
    xor_reference_selection(anchor_search_fixture::IndexedBatchPattern::xor_sparse_reference);
    xor_reference_selection(anchor_search_fixture::IndexedBatchPattern::xor_full_reference);
    xor_reference_decline_fallback();
    indexed_group_with_outlier();
  } else if(argc==2 && std::string_view(argv[1])=="--profile-projected-xor") {
    xor_indexed_family(false,true);
  } else if(argc==2 && std::string_view(argv[1])=="--profile-group-xor") {
    xor_indexed_family(false);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-modular-delta") {
    modular_delta_indexed_family(data(kNativeExtentBytes,20561),{StoreCompressionMode::raw,1,false},true);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-modular-delta") {
    auto input=ReadOnlyFile::open(argv[2]);
    require(input.size()==kNativeExtentBytes,"expected one extent of public source data");
    Bytes bytes(kNativeExtentBytes);
    input.read_exact_at(0,bytes.data(),bytes.size());
    modular_delta_indexed_family(bytes,{StoreCompressionMode::automatic,6,true},false);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-advice") {
    advised_indexed_maintenance();
    collective_dense_advice();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-shifted-fragment") {
    shifted_fragment_discovery();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-yield-order") {
    indexed_candidate_yield_order();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-section-reuse") {
    indexed_section_reference_reuse();
  } else if((argc==2 || argc==3) && std::string_view(argv[1])=="--indexed-prefix") {
    const std::string_view selection=argc==3?argv[2]:"all";
    constexpr std::array<std::string_view,3> failures{"before","partial","isolation"};
    if(selection=="all" || selection=="success") {
      constexpr std::array all_modes{0U,1U,2U};
      indexed_prefixed_reference(selection=="all"?std::span<const unsigned>{all_modes}:std::span<const unsigned>{});
      indexed_prefix_extension(true);
      indexed_prefix_bank_boundary();
    }else {
      const auto failure=std::ranges::find(failures,selection);
      require(failure!=failures.end(),"unknown prefixed group failure mode");
      const auto mode=static_cast<unsigned>(failure-failures.begin());
      indexed_prefixed_reference(std::span(&mode,1));
    }
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-assembled-prefix") {
    indexed_assembled_prefix();
    indexed_assembled_prefix(true);
  } else if(argc==2 && std::string_view(argv[1])=="--profile-indexed-subset-reference") {
    indexed_assembled_prefix(true,false);
  } else if((argc==2 || argc==3) && std::string_view(argv[1])=="--profile-indexed-prefix-extension") {
    indexed_prefix_extension(false,argc==3?argv[2]:nullptr);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-batched-prefix") {
    indexed_batched_prefix();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-packed-short-extents") {
    indexed_packed_short_extents();
    indexed_packed_subset();
    profile_short_pack_family(true);
    indexed_pack_family_with_distinct_matches();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-ordinal-lanes") {
    indexed_ordinal_lane_admission();
  } else if(argc==6 && (std::string_view(argv[1])=="--profile-numeric-ordinal" ||
      std::string_view(argv[1])=="--profile-numeric-read-trace")) {
    const std::string_view unit=argv[3],relation=argv[4],policy=argv[5];
    require((unit=="4096" || unit=="65536") && (relation=="related" || relation=="unrelated") &&
        (policy=="default" || policy=="ordinal"),"ordinal numerical profile geometry/relation/policy");
    profile_numeric_collective(argv[2],unit=="4096"?4096U:65536U,relation=="related",false,policy=="ordinal",
        std::string_view(argv[1])=="--profile-numeric-read-trace");
  } else if(argc==5 && std::string_view(argv[1])=="--profile-named-ordinal") {
    const std::string_view unit=argv[3],policy=argv[4];
    require((unit=="4096" || unit=="65536") && (policy=="default" || policy=="ordinal"),"named ordinal geometry/policy");
    profile_named_collective(argv[2],unit=="4096"?4096U:65536U,policy=="ordinal");
  } else if(argc==5 && (std::string_view(argv[1])=="--profile-numeric-collective" ||
      std::string_view(argv[1])=="--profile-numeric-base-plane")) {
    const std::string_view unit=argv[3],relation=argv[4];
    require((unit=="4096" || unit=="65536") && (relation=="related" || relation=="unrelated"),
        "numeric collective profile geometry/relation");
    profile_numeric_collective(argv[2],unit=="4096"?4096U:65536U,relation=="related",
        std::string_view(argv[1])=="--profile-numeric-base-plane");
  } else if(argc==4 && std::string_view(argv[1])=="--profile-named-base-plane") {
    const std::string_view unit=argv[3];
    require(unit=="4096" || unit=="65536","named base shadow geometry");
    profile_named_collective(argv[2],unit=="4096"?4096U:65536U);
  } else if(argc==2 && std::string_view(argv[1])=="--profile-short-pack-family") {
    profile_short_pack_family();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-pack-distinct-short-extents") {
    indexed_pack_distinct_short_extents();
    indexed_packing_affinity_fit();
    indexed_uneven_short_packs(true);
    if(store_zstd_available()) {
      profile_cross_window_short_families(true);
      profile_retained_short_peer();
    }
  } else if(argc==2 && std::string_view(argv[1])=="--profile-retained-short-peer") {
    profile_retained_short_peer();
  } else if(argc==2 && std::string_view(argv[1])=="--profile-shuffled-short-packs") {
    profile_shuffled_short_packs();
  } else if(argc==2 && std::string_view(argv[1])=="--profile-cross-window-short-families") {
    profile_cross_window_short_families();
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-short-packs") {
    profile_public_packs(argv[2],false);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-files") {
    profile_public_packs(argv[2],true);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-reencode") {
    profile_public_packs(argv[2],true,true);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-byte-planes") {
    profile_public_packs(argv[2],true,true,NativeIndexedDataLayout::extents,
        NativeVolumeHeadLayout::legacy,PagedStoreBankLayout::shared,true);
  } else if((argc==3 || argc==4) && (std::string_view(argv[1])=="--profile-public-grouped-seal" ||
      std::string_view(argv[1])=="--profile-public-compact-seal" ||
      std::string_view(argv[1])=="--profile-public-fragment-seal")) {
    const auto mode=std::string_view(argv[1]);
    const auto controls=mode=="--profile-public-grouped-seal"?
        NativeHybridControls::legacy:NativeHybridControls::compact;
    profile_public_packs(argv[2],true,true,NativeIndexedDataLayout::extents,
        NativeVolumeHeadLayout::legacy,PagedStoreBankLayout::shared,true,controls,
        argc==4?std::filesystem::path(argv[3]):std::filesystem::path{},mode=="--profile-public-fragment-seal");
  } else if(argc==3 && (std::string_view(argv[1])=="--profile-named-seal" ||
      std::string_view(argv[1])=="--profile-named-seal-existing-bands")) {
    profile_named_seal(argv[2],std::string_view(argv[1])=="--profile-named-seal");
  } else if(argc==3 && std::string_view(argv[1])=="--profile-named-packed-seal") {
    profile_named_seal(argv[2],true,NativeHybridControls::packed_descriptors);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-indexed-tail-oracle") {
    profile_indexed_pair_oracle(argv[2],PairOracleProfile::tails);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-indexed-named-oracle") {
    profile_indexed_pair_oracle(argv[2],PairOracleProfile::named);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-indexed-named-pack-oracle") {
    profile_indexed_pair_oracle(argv[2],PairOracleProfile::named_packs);
  } else if(argc==6 && (std::string_view(argv[1])=="--profile-indexed-named-pack-rewrite" ||
      std::string_view(argv[1])=="--profile-indexed-named-pack-evolution")) {
    const std::string_view unit=argv[3],layout=argv[4],path=argv[5];
    require(unit=="4096" || unit=="65536","packing rewrite failure unit must be 4096 or 65536");
    require(layout=="extents" || layout=="memory","packing rewrite layout must be extents or memory");
    require(!path.empty(),"packing rewrite requires a selected path");
    profile_indexed_pair_oracle(argv[2],PairOracleProfile::named_pack_portfolios,
        unit=="4096"?4096U:65536U,layout=="memory",path,
        std::string_view(argv[1])=="--profile-indexed-named-pack-evolution");
  } else if(argc>=3 && argc<=5 && (std::string_view(argv[1])=="--profile-indexed-named-pack-portfolios" ||
      std::string_view(argv[1])=="--profile-indexed-named-pack-opportunities")) {
    const auto unit=argc>=4?std::string_view(argv[3]):"4096";
    const auto layout=argc==5?std::string_view(argv[4]):"extents";
    require(unit=="4096" || unit=="65536","packing oracle failure unit must be 4096 or 65536");
    require(layout=="extents" || layout=="memory","packing oracle layout must be extents or memory");
    const auto profile=std::string_view(argv[1])=="--profile-indexed-named-pack-opportunities"?
        PairOracleProfile::named_pack_opportunities:PairOracleProfile::named_pack_portfolios;
    profile_indexed_pair_oracle(argv[2],profile,unit=="4096"?4096U:65536U,layout=="memory");
  } else if(argc==3 && std::string_view(argv[1])=="--profile-indexed-named-merge-seal") {
    profile_indexed_pair_oracle(argv[2],PairOracleProfile::named_seal);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-indexed-pair-oracle") {
    profile_indexed_pair_oracle(argv[2]);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-compact-checkpoints") {
    profile_public_packs(argv[2],true,true,NativeIndexedDataLayout::extents,
        NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-compact-selector") {
    profile_public_packs(argv[2],true,true,NativeIndexedDataLayout::extents,NativeVolumeHeadLayout::compact);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-inline") {
    profile_public_packs(argv[2],true,true,NativeIndexedDataLayout::inline_small_files);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-compact-inline") {
    profile_public_packs(argv[2],true,true,NativeIndexedDataLayout::inline_small_files,
        NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  } else if(argc==3 && std::string_view(argv[1])=="--profile-public-packed-inodes") {
    profile_public_packs(argv[2],true,true,NativeIndexedDataLayout::packed_small_file_inodes,
        NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-cross-window-pack") {
    if(store_zstd_available()) {
      const auto packed=indexed_cross_window_pack(false,false);
      const auto selected=indexed_cross_window_pack(false,true);
      require(selected<packed,"pair comparison did not improve the protected layout");
      (void)indexed_cross_window_pack(true,true);
    }
  } else if(argc==2 && std::string_view(argv[1])=="--profile-uneven-short-packs") {
    indexed_uneven_short_packs(false);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-changes") {
    indexed_sampling_lookup_reuse();
    indexed_changed_extent_discovery();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-batch") {
    batched_indexed_maintenance(BatchOutcome::accepted);
    batched_indexed_maintenance(BatchOutcome::cpu_fallback);
    batched_indexed_maintenance(BatchOutcome::changed_source);
    batched_indexed_maintenance(BatchOutcome::memory_pressure);
    batched_indexed_maintenance(BatchOutcome::overlap_success);
    batched_indexed_maintenance(BatchOutcome::overlap_fallback);
    batched_indexed_maintenance(BatchOutcome::full_overlap_success);
    batched_indexed_maintenance(BatchOutcome::full_overlap_fallback);
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-multiwindow-batch") {
    indexed_batch_across_scan_windows();
    indexed_partial_overlap_preserves_candidates();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed-batch-capacity") {
    indexed_batch_reclaims_append_space();
  } else if(argc==2 && std::string_view(argv[1])=="--indexed") {
    indexed_group_geometry_floor();
    indexed_independent_pack_floor();
    indexed_profitable_pack_with_floor();
    for(auto unit:{4096U,65536U})automatic_and_extension(unit,true);
    indexed_scan_windows();indexed_stale_binding_and_padding();
    indexed_relocation_reuses_samples();
    shifted_indexed_family(data(kNativeExtentBytes,714),{StoreCompressionMode::raw,1,false},false);
  } else if(argc==3 && (std::string_view(argv[1])=="--shifted-corpus" ||
      std::string_view(argv[1])=="--shifted-sections-corpus")) {
    auto input=ReadOnlyFile::open(argv[2]);
    require(input.size()==kNativeExtentBytes,"expected one extent of public source data");
    Bytes bytes(kNativeExtentBytes);
    input.read_exact_at(0,bytes.data(),bytes.size());
    const bool sections=std::string_view(argv[1])=="--shifted-sections-corpus";
    shifted_indexed_family(bytes,sections?StoreCompressionOptions{StoreCompressionMode::raw,1,false}:
        StoreCompressionOptions{StoreCompressionMode::automatic,6,true},true,sections);
  } else if(argc==1) {
    for(auto unit:{4096U,65536U}){automatic_and_extension(unit);publication_faults(unit);}
    rejected_observation_drops_duty_delay();
    admission();continued_preparation_admission();negative_cache_and_incompressible();ownership_and_pressure();
    foreground_change_during_preparation();
  } else throw std::invalid_argument("unknown group maintenance test mode");
  std::cout<<"PASS: "<<checks<<" automatic group maintenance checks; "<<faults<<" injected publication cases; model resource observations; memory CPU only\n";return 0;
}catch(const std::exception& error){std::cerr<<"after "<<checks<<" checks: "<<error.what()<<'\n';return 1;}}
