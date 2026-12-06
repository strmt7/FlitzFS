#pragma once
#include "native_named_selection_fixture.hpp"
#include "../src/native_indexed_volume.hpp"
#include "../src/store_codec.hpp"
#include <bit>
#include <chrono>
#include <ctime>
#include <iostream>

namespace native_fixture::cold_stage {
using named_selection::capacity;
using named_selection::storage;
using named_selection::codec;
using named_selection::ram;
using named_selection::id;
using named_selection::checked;

struct Price {
  std::vector<StoreObjectInfo> rows,shadow;
  std::vector<std::size_t> data;
  std::uint64_t before=0,after=0,rank_compared=0,rank_saved=0,estimated_saved=0;
  std::uint64_t shadow_end=0,estimated_lower_end=0,exact_lower_end=0;
  std::uint64_t byte_compared=0,byte_saved=0,byte_decoded=0;
  std::size_t samples=0,grouped=0,byte_unique=0,byte_no_gain=0;
  bool admits() const noexcept {return rank_compared && rank_saved>=(rank_compared+31)/32;}
  bool byte_admits() const noexcept {return byte_compared && byte_saved>=(byte_compared+31)/32;}
};

// Input: exact large selected data price and a record visitor (ordinal, inventory index).
// Output: visits each distinct protected-byte midpoint record in order, once.
template<class Visit> std::size_t visit_byte_samples(const Price& price,Visit&& visit) {
  checked(price.data.size()>64 && price.samples,"large byte sample domain");
  std::vector<std::uint64_t> cumulative;
  std::uint64_t total=0;
  for(auto i:price.data){total+=128+price.rows[i].stored_payload_bytes;cumulative.push_back(total);}
  std::size_t last=price.data.size(),unique=0;
  for(std::size_t j=0;j<price.samples;++j) {
    const auto width=total/price.samples,remainder=total%price.samples;
    const auto length=width+(j<remainder),midpoint=width*j+(std::min<std::uint64_t>)(j,remainder)+length/2;
    const auto index=static_cast<std::size_t>(std::ranges::upper_bound(cumulative,midpoint)-cumulative.begin());
    checked(index<price.data.size(),"byte sample outside selected inventory");
    if(index==last)continue;
    last=index;++unique;
    visit(index,price.data[index]);
  }
  checked(unique==price.byte_unique,"selected sample count differs");
  return unique;
}

inline std::vector<StoreObjectInfo> inventory(const PagedObjectStoreSnapshot& store) {
  std::vector<StoreObjectInfo> rows;
  std::uint64_t cursor=0;
  for(;;) {
    auto page=store.list_page(cursor,64);
    if(page.empty())break;
    checked(page.size()<=store.info().objects-rows.size(),"cold inventory count");
    for(const auto& row:page){checked(row.id>cursor,"cold inventory stalled");cursor=row.id;}
    rows.insert(rows.end(),page.begin(),page.end());
  }
  checked(rows.size()==store.info().objects,"cold inventory count");return rows;
}

// Input: checked compacted selected source and its actual foreground codec.
// Output: all-data exact cold cost, sampled price, and optimistic whole-image
// lower bounds with the rebound root charged zero; no writes are performed.
inline Price price(const PagedObjectStoreSnapshot& store,StoreCompressionOptions options) {
  Price result;
  result.rows=inventory(store);
  checked(store.rebuilt_size(result.rows)==store.info().physical_end,"cold initial charge");
  result.shadow=result.rows;
  detail::StoreCodecEncoder encoder(options);
  detail::StoreCodecDecoder decoder;
  constexpr auto data_begin=detail::kNativeIndexedDataObject+1;
  constexpr auto data_end=2*detail::kNativeIndexedDataObject;
  for(std::size_t i=0;i<result.rows.size();++i) {
    const auto& r=result.rows[i];
    if(r.id<data_begin || r.id>=data_end)continue;
    result.data.push_back(i);
    const auto frame=store.read(r.id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    checked(frame.size()>=8,"cold data frame short");
    const std::string_view magic(reinterpret_cast<const char*>(frame.data()),8);
    result.grouped+=magic=="FLTXPD01" || magic=="FLTXPD02";
    if(r.stored_payload_bytes>16) {
      const auto trial=encoder.try_cold_encoding(frame,r.stored_payload_bytes);
      checked(trial.evaluated,"cold shadow candidate refused");
      if(trial.smaller) {
        const auto& e=*trial.smaller;
        checked(decoder.decode(e.codec,e.payload,static_cast<std::uint32_t>(frame.size()),detail::store_codec_features(e.codec))==frame,
            "supported cold shadow changed frame");
        result.shadow[i].stored_payload_bytes=static_cast<std::uint32_t>(e.payload.size());
      }
    }
    result.before+=r.stored_payload_bytes;result.after+=result.shadow[i].stored_payload_bytes;
  }
  const auto count=result.data.size();
  result.samples=(std::min)(count,2*static_cast<std::size_t>(std::bit_width(count)));
  for(std::size_t j=0;j<result.samples;++j) {
    const auto width=count/result.samples,remainder=count%result.samples;
    const auto length=width+(j<remainder);
    const auto i=result.data[width*j+(std::min)(j,remainder)+length/2];
    const auto saved=result.rows[i].stored_payload_bytes-result.shadow[i].stored_payload_bytes;
    result.rank_compared+=128+result.rows[i].stored_payload_bytes;
    result.rank_saved+=saved;
    result.estimated_saved+=length*saved;
  }
  // Independent inventory-vector reference for the checked tree's
  // protected-byte midpoint lookup; one price contribution per interval.
  std::vector<std::uint64_t> cumulative;
  for(auto i:result.data) {
    result.byte_compared+=128+result.rows[i].stored_payload_bytes;
    cumulative.push_back(result.byte_compared);
  }
  std::size_t last=result.data.size();
  for(std::size_t j=0;j<result.samples;++j) {
    const auto width=result.byte_compared/result.samples,remainder=result.byte_compared%result.samples;
    const auto length=width+(j<remainder),midpoint=width*j+(std::min<std::uint64_t>)(j,remainder)+length/2;
    const auto found=std::ranges::upper_bound(cumulative,midpoint);
    checked(found!=cumulative.end(),"byte sample outside inventory");
    const auto index=static_cast<std::size_t>(found-cumulative.begin());
    const auto i=result.data[index];
    const auto& row=result.rows[i];
    const auto price=std::uint64_t{128}+row.stored_payload_bytes;
    const auto gain=row.stored_payload_bytes-result.shadow[i].stored_payload_bytes;
    result.byte_saved+=length*gain/price;
    if(index!=last) {
      ++result.byte_unique;
      if(row.stored_payload_bytes>16) {
        result.byte_decoded+=row.logical_bytes;
        result.byte_no_gain+=gain==0;
      }
      last=index;
    }
  }
  result.shadow_end=store.rebuilt_size(result.shadow);
  auto lower=result.shadow,estimated=result.rows;
  checked(!lower.empty() && lower.front().id==1,"missing native root");
  lower.front().stored_payload_bytes=estimated.front().stored_payload_bytes=0;
  auto remaining=result.estimated_saved;
  for(auto i:result.data) {
    const auto change=(std::min<std::uint64_t>)(remaining,estimated[i].stored_payload_bytes);
    estimated[i].stored_payload_bytes-=static_cast<std::uint32_t>(change);remaining-=change;
  }
  result.exact_lower_end=store.rebuilt_size(lower);
  result.estimated_lower_end=store.rebuilt_size(estimated);
  return result;
}

struct Counters {
  std::uint64_t reads,calls,writes,fences;
  static Counters get(const Ram& r){return {r.read_bytes,r.read_calls,r.write_bytes,r.flushes};}
  Counters operator-(const Counters& r)const{return {reads-r.reads,calls-r.calls,writes-r.writes,fences-r.fences};}
};
inline void print_cost(std::string_view label,Counters c) {
  std::cout<<' '<<label<<"_reads="<<c.reads<<' '<<label<<"_calls="<<c.calls
    <<' '<<label<<"_writes="<<c.writes<<' '<<label<<"_fences="<<c.fences;
}
struct Outcome {
  std::uint64_t original=0,selected=0,shadow=0,estimated_lower=0,exact_lower=0;
  bool admitted=false,ready=false,published=false,rank_admits=false,byte_admits=false;
  std::uint64_t screen_steps=0,data_records=0,target_writes=0,advice_writes=0,source_reads=0;
  std::uint64_t cold_trials=0,cold_reused=0,cold_recipe_attempts=0,cold_recipe_reused=0;
  std::size_t samples=0,byte_unique=0,byte_no_gain=0;
};

// Input: bounded corpus, isolation geometry and optional ordinary grouping.
// Output: real input-funded cold stage with selected/retained CPU verification
// and independent complete-price proof. All writes go to private RAM fixtures.
template<class Corpus> Outcome run(const Corpus& corpus,std::uint32_t bytes,bool grouped,
    StoreCompressionOptions options=codec,bool timing=false) {
  auto head=ram(bytes),backing=ram(bytes),advice=ram(bytes),compact=ram(bytes),target=ram(bytes);
  std::optional<NativeFileSession> session;
  session.emplace(named_selection::create(head,backing,options));
  checked(session->create_budgeted_optimization_area(advice).phase==NativeOptimizationPhase::ready,"funded area not ready");
  named_selection::ingest(*session,corpus);
  const auto pre_group=session->snapshot();
  NativeMaintenanceProgress groups;
  if(grouped)groups=named_selection::settle_groups(*session);
  const auto original=session->snapshot();
  using Progress=NativeFileSession::RecompressionProgress;
  checked(session->begin_idle_compaction(compact,id(2),PagedRewriteMode::exact_checkpoint),"exact checkpoint did not begin");
  auto state=Progress::copying;
  for(unsigned i=0;i<15000 && state==Progress::copying;++i)state=session->advance_recompression();
  checked(state==Progress::ready && session->publish_idle_recompression().has_value(),"exact checkpoint did not publish");
  auto retained=session->snapshot();
  named_selection::verify(corpus,retained);named_selection::verify(corpus,original);
  const auto epoch=session->volume_info().selection.epoch,sequence=session->optimization_info().sequence;
  session.reset();
  session.emplace(NativeFileSession::resume_closed_indexed_volume(head,id(90),epoch,
    [&](const auto& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?backing:key==id(2)?compact:nullptr;},options));
  checked(session->resume_budgeted_optimization_area(advice,sequence).phase==NativeOptimizationPhase::ready,"resume budgeted area failed");
  const auto store=PagedObjectStoreSnapshot::open(compact,{capacity});
  const auto p=price(store,options);
  const auto settled=session->optimization_info().settled_input_bytes;
  const auto input=session->workload_info();
  const auto original_cost=Counters::get(*compact),target_cost=Counters::get(*target);
  const auto head_cost=Counters::get(*head),advice_cost=Counters::get(*advice);
  Outcome out;
  out.original=retained.storage_info().physical_end;
  out.shadow=p.shadow_end;out.estimated_lower=p.estimated_lower_end;out.exact_lower=p.exact_lower_end;
  out.rank_admits=p.admits();out.data_records=p.data.size();
  out.byte_admits=p.byte_admits();out.samples=p.samples;out.byte_unique=p.byte_unique;out.byte_no_gain=p.byte_no_gain;
  const auto clock_start=timing?std::clock():std::clock_t{};
  const auto wall_start=std::chrono::steady_clock::now();
  out.admitted=session->idle_cold_compaction_pending();
  checked(session->begin_idle_compaction(target,id(3),PagedRewriteMode::cold_compression)==out.admitted,"cold funding changed before admission");
  std::map<int,unsigned> phases;
  if(out.admitted) {
    state=Progress::copying;
    for(unsigned i=0;i<15000 && state==Progress::copying;++i) {
      const auto progress=session->idle_compaction_progress();checked(progress.has_value(),"screen progress missing");
      ++phases[static_cast<int>(progress->phase)];state=session->advance_recompression();
      if(target->write_bytes>target_cost.writes)
        checked(session->optimization_info().settled_input_bytes>settled,"target wrote before durable credit");
    }
    checked(state==Progress::ready || state==Progress::declined,"funded screen did not settle");
    out.ready=state==Progress::ready;
    if(out.ready) {
      const auto final_progress=session->idle_compaction_progress();
      checked(final_progress.has_value(),"ready cold receipt missing");
      out.cold_trials=final_progress->cold_codec_trials;
      out.cold_reused=final_progress->cold_no_gain_reused;
      out.cold_recipe_attempts=final_progress->cold_recipe_attempts;
      out.cold_recipe_reused=final_progress->cold_recipe_reused;
    }
    out.published=out.ready && session->publish_idle_recompression().has_value();
  }
  const auto clock_end=timing?std::clock():std::clock_t{};
  const auto wall_end=std::chrono::steady_clock::now();
  checked(!session->idle_cold_compaction_pending(),"unchanged cold stage immediately reoffered");
  out.screen_steps=phases[static_cast<int>(PagedRewritePhase::screening_compression)];
  const auto measured_source=Counters::get(*compact)-original_cost,measured_target=Counters::get(*target)-target_cost;
  const auto measured_head=Counters::get(*head)-head_cost,measured_advice=Counters::get(*advice)-advice_cost;
  out.target_writes=measured_target.writes;out.advice_writes=measured_advice.writes;
  out.source_reads=measured_source.reads;
  const auto final=session->snapshot();
  out.selected=final.storage_info().physical_end;
  named_selection::verify(corpus,final);named_selection::verify(corpus,retained);
  named_selection::verify(corpus,original);named_selection::verify(corpus,pre_group);
  if(out.ready) {
    const auto target_store=PagedObjectStoreSnapshot::open(target,{capacity});
    auto actual=inventory(target_store);
    checked(actual.size()==p.rows.size(),"cold changed record inventory");
    for(auto i:p.data) {
      const auto& row=p.rows[i];const auto& now=actual[i];
      checked(now.id==row.id && now.generation==row.generation && now.logical_bytes==row.logical_bytes &&
          now.stored_payload_bytes==p.shadow[i].stored_payload_bytes,"cold stage record price or identity drift");
      checked(store.read(row.id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes)==
          target_store.read(row.id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes),"cold changed data frame");
    }
    checked(target_store.info().physical_end==p.shadow_end,"cold target complete price drift");
  } else {
    checked(!measured_target.writes && !measured_advice.writes && out.selected==out.original,"declined cold stage wrote or changed selection");
  }
  std::cout<<"cold_stage arm="<<(grouped?"grouped":"independent")<<" unit="<<bytes<<" original="<<out.original
    <<" shadow="<<out.shadow<<" selected="<<out.selected<<" data_records="<<out.data_records<<" grouped_records="<<p.grouped
    <<" before_charge="<<p.before<<" shadow_charge="<<p.after<<" rank_samples="<<p.samples<<" rank_compared="<<p.rank_compared
    <<" rank_saved="<<p.rank_saved<<" rank_admit="<<p.admits()<<" estimated_saved="<<p.estimated_saved
    <<" estimated_lower_end="<<out.estimated_lower<<" exact_lower_end="<<out.exact_lower<<" funded="<<out.admitted
    <<" input="<<input.committed_input_bytes<<" settled="<<settled.value()<<" next_settlement="<<session->optimization_info().settled_input_bytes.value()
    <<" groups="<<groups.published_groups<<" members="<<retained.shared_base_info().members<<" bases="<<retained.shared_base_info().bases
    <<" ready="<<out.ready<<" published="<<out.published<<" exact=1";
  if(out.ready)std::cout<<" cold_trials="<<out.cold_trials<<" cold_reused="<<out.cold_reused
    <<" cold_recipe_attempts="<<out.cold_recipe_attempts<<" cold_recipe_reused="<<out.cold_recipe_reused;
  if(p.data.size()>64)std::cout<<" byte_compared="<<p.byte_compared<<" byte_saved="<<p.byte_saved
      <<" byte_admit="<<p.byte_admits()<<" byte_unique="<<p.byte_unique<<" byte_decoded="<<p.byte_decoded;
  print_cost("source",measured_source);print_cost("target",measured_target);
  print_cost("head",measured_head);print_cost("advice",measured_advice);
  for(auto [phase,n]:phases)std::cout<<" phase"<<phase<<'='<<n;
  std::cout<<'\n';
  if(timing && out.admitted) {
    checked(clock_start!=static_cast<std::clock_t>(-1) && clock_end>=clock_start,"cold stage clock unavailable");
    std::cout<<"cold_stage_time arm="<<(grouped?"grouped":"independent")<<" cpu_ticks="<<clock_end-clock_start
      <<" ticks_per_second="<<CLOCKS_PER_SEC<<" wall_ns="
      <<std::chrono::duration_cast<std::chrono::nanoseconds>(wall_end-wall_start).count()<<'\n';
  }
  return out;
}

// Deterministic bounded input: the same vocabulary stream as existing
// cold-copy tests, plus a genuine sparse write that funds the real stage.
struct ControlCorpus {
  struct File {std::string path;std::uint64_t bytes;Bytes content;};
  std::vector<File> entries;
  std::array<std::string,0> dirs{};
  explicit ControlCorpus(unsigned extents) {
    auto payload=cold_test_payload();payload.resize(extents*kNativeExtentBytes);
    entries.push_back({"payload",payload.size(),std::move(payload)});
    entries.push_back({"sparse",512*1024,Bytes(512*1024)});
  }
  const auto& files() const noexcept {return entries;}
  const auto& directories() const noexcept {return dirs;}
  const Bytes& read(const File& file) const noexcept {return file.content;}
};

inline void control() {
  if(!store_zstd_available() || !store_lz4_available()) {
    std::cout<<"cold_allocation skipped=codec_unavailable\n";return;
  }
  constexpr StoreCompressionOptions fast{StoreCompressionMode::fast,1,false};
  const auto no_gain=run(ControlCorpus(11),65536,false,fast);
  checked(no_gain.admitted && no_gain.rank_admits && no_gain.exact_lower>=no_gain.original &&
      no_gain.estimated_lower>=no_gain.original && no_gain.screen_steps>8 && !no_gain.ready &&
      !no_gain.published && !no_gain.target_writes && !no_gain.advice_writes,"coarse exact no-gain proof failed");
  const auto benefit=run(ControlCorpus(9),65536,false,fast);
  checked(benefit.admitted && benefit.rank_admits && benefit.ready && benefit.published &&
      benefit.selected<benefit.original && benefit.target_writes && benefit.advice_writes,"coarse beneficial cold stage lost");
  const auto fine=run(ControlCorpus(11),4096,false,fast);
  checked(fine.admitted && fine.rank_admits && fine.ready && fine.published &&
      fine.selected<fine.original,"fine cold stage changed");
  const auto weak=run(ControlCorpus(11),65536,false,codec);
  checked(weak.admitted && !weak.rank_admits && !weak.ready && !weak.target_writes &&
      !weak.advice_writes,"original weak-sample decline changed");
  std::cout<<"cold_allocation exact=1 controls=4\n";
}

// Larger inventory controls: heterogeneous compressible/ordinary records,
// and a dominant incompressible record representing repeated byte midpoints.
struct LargeControlCorpus {
  std::vector<ControlCorpus::File> entries;
  std::array<std::string,0> dirs{};
  explicit LargeControlCorpus(bool duplicate_midpoints) {
    for(unsigned i=0;i<64;++i) {
      Bytes payload=duplicate_midpoints?Bytes(4096,static_cast<std::byte>(1+i)):data(4096,71379+i);
      entries.push_back({"small-"+std::to_string(i),payload.size(),std::move(payload)});
    }
    auto payload=duplicate_midpoints?data(kNativeExtentBytes,81937):cold_test_payload();
    if(!duplicate_midpoints)payload.resize(11*kNativeExtentBytes);
    entries.push_back({"payload",payload.size(),std::move(payload)});
    entries.push_back({"sparse",512*1024,Bytes(512*1024)});
  }
  const auto& files() const noexcept {return entries;}
  const auto& directories() const noexcept {return dirs;}
  const Bytes& read(const ControlCorpus::File& file) const noexcept {return file.content;}
};

inline void byte_control() {
  if(!store_zstd_available() || !store_lz4_available()) {
    std::cout<<"cold_byte_sampling skipped=codec_unavailable\n";return;
  }
  constexpr StoreCompressionOptions fast{StoreCompressionMode::fast,1,false};
  const auto benefit=run(LargeControlCorpus(false),4096,false,fast);
  checked(benefit.admitted && benefit.data_records>64 && benefit.byte_admits &&
      benefit.ready && benefit.published && benefit.selected<benefit.original,
      "larger protected-byte cold stage did not publish");
  checked(benefit.cold_reused && benefit.cold_reused==benefit.byte_no_gain &&
      benefit.cold_recipe_reused && benefit.cold_recipe_attempts==benefit.cold_recipe_reused &&
      benefit.cold_trials+benefit.cold_reused+benefit.cold_recipe_reused==benefit.data_records+benefit.byte_unique,
      "completed sampled cold decisions were not reused exactly once");
  const auto duplicate=run(LargeControlCorpus(true),4096,false,codec);
  checked(duplicate.admitted && duplicate.data_records>64 && duplicate.byte_unique<duplicate.samples &&
      duplicate.screen_steps==duplicate.samples && !duplicate.byte_admits && !duplicate.ready &&
      !duplicate.target_writes && !duplicate.advice_writes && duplicate.source_reads<4*kNativeExtentBytes,
      "repeated protected-byte midpoint was not bounded");
  std::cout<<"cold_byte_sampling exact=1 controls=2\n";
}

inline void profile(const std::filesystem::path& path,std::string_view unit,bool timing=false) {
  checked(unit=="4096" || unit=="65536","named cold isolation unit");
  if(!store_zstd_available()) {std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto bytes=unit=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);
  (void)run(corpus,bytes,false,codec,timing);
  (void)run(corpus,bytes,true,codec,timing);
}
} // namespace native_fixture::cold_stage
