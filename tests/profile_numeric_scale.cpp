#include "native_fs_fixture.hpp"
#include "flitzfs/native_maintenance.hpp"
#include "flitzfs/native_session.hpp"
#include "../src/record_digest.hpp"
#include "../src/store_codec.hpp"
#include <charconv>
#include <iostream>
#include <set>

namespace {
using namespace native_fixture;
using Phase=NativeMaintenancePhase;
constexpr unsigned members=4;
// Explicit fixture capacity, not the legacy 64 MiB object-store default.
constexpr std::uint64_t capacity=512ULL*1024*1024;
constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,capacity};
constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,3,true,true};

void require(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
StoreIdentity id(unsigned n){auto result=identity();result[0]=static_cast<std::byte>(n);return result;}
auto ram(std::uint32_t unit) {
  auto result=std::make_shared<Ram>(Ram::FlushMode::written_ranges);
  result->failure_unit=unit;result->capacity=capacity;
  return result;
}
struct File {
  std::string name;
  Bytes bytes;
};

std::vector<File> inputs(std::string_view cohort,unsigned families,bool related) {
  const bool alternate=cohort=="crossed_alt";
  const bool crossed=cohort=="crossed" || alternate;
  require(crossed || cohort=="stride8","unknown scale cohort");
  std::vector<File> result;
  result.reserve(families*members);
  std::set<detail::Digest> distinct;
  for(unsigned f=0;f<families;++f) {
    const unsigned seed=719347+f*131071+(alternate?2*1048573:crossed?1048573:0);
    const auto base=data(kNativeExtentBytes,seed);
    for(unsigned m=0;m<members;++m) {
      auto bytes=related?base:data(kNativeExtentBytes,seed+1009*(m+1));
      if(related && m) {
        const auto independent=crossed?data(kNativeExtentBytes,seed+7013*m):Bytes{};
        for(std::size_t at=0;at<bytes.size();at+=8) {
          const auto row=at/8;
          if(alternate) {
            add_little_endian(std::span(bytes).subspan(at+4,2),m*23+(3*row+m)%7);
            std::copy_n(independent.begin()+at,2,bytes.begin()+at);
          }else {
            add_little_endian(std::span(bytes).subspan(at,2),m*11+(row+m)%7);
            if(crossed)std::copy_n(independent.begin()+at+2,2,bytes.begin()+at+2);
            else add_little_endian(std::span(bytes).subspan(at+4,2),m*19+(5*row+m)%7);
          }
        }
      }
      bytes.back()|=std::byte{0x80};
      require(distinct.insert(detail::record_digest(bytes)).second,"scale fixture contains duplicate files");
      result.push_back({"family-"+std::to_string(f)+"-member-"+std::to_string(m),std::move(bytes)});
    }
  }
  return result;
}

std::string input_digest(std::span<const File> files) {
  Bytes hashes;
  hashes.reserve(files.size()*detail::Digest{}.size());
  for(const auto& file:files) {
    const auto digest=detail::record_digest(std::as_bytes(std::span(file.name)),file.bytes);
    hashes.insert(hashes.end(),digest.begin(),digest.end());
  }
  const auto root=detail::record_digest(hashes);
  constexpr std::string_view hex="0123456789abcdef";
  std::string result;
  for(auto b:root) {
    const auto value=std::to_integer<unsigned>(b);
    result.push_back(hex[value>>4]);result.push_back(hex[value&15]);
  }
  return result;
}

void put(NativeFileSession& session,const File& file) {
  session.create_entry(file.name);
  auto handle=session.open(file.name,{true,true,false});
  session.write(handle,0,file.bytes);
  session.cleanup(handle,false);session.close(handle);
}

void verify(const NativeFilesystemSnapshot& snapshot,std::span<const File> files) {
  snapshot.verify_all();
  for(const auto& file:files)
    require(snapshot.stat(file.name).logical_bytes==file.bytes.size() &&
        snapshot.read(file.name,0,static_cast<std::uint32_t>(file.bytes.size()))==file.bytes,
        "scale profile changed file bytes");
}
struct ProtectedImage {
  std::uint64_t bytes;
  NativeSharedBaseInfo groups;
};
ProtectedImage compact(const NativeFilesystemSnapshot& source,std::span<const File> files,
    std::uint32_t unit,unsigned target_id) {
  auto target=ram(unit);
  (void)NativeFilesystemWriter::compact(source,target,id(target_id),encoding);
  const auto snapshot=NativeFilesystemSnapshot::open_image(target,storage);
  verify(snapshot,files);
  require(target->durable_matches_live(),"scale target is not durably verified");
  return {target->extent(),snapshot.shared_base_info()};
}

void profile(std::string_view cohort,unsigned families,std::uint32_t unit,bool related,bool spread,bool ordinal,bool history=false) {
  const auto files=inputs(cohort,families,related);
  auto head=ram(unit),backing=ram(unit);
  std::optional<NativeFileSession> session;
  session.emplace(NativeFileSession::create_indexed_volume(head,id(90),backing,id(1),
      {capacity},encoding,NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,
      NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact));
  for(unsigned i=0;i<files.size();++i) {
    const auto index=spread?(i%families)*members+i/families:i;
    put(*session,files[index]);
  }
  session.reset();
  const auto prior=NativeFilesystemSnapshot::open_image(backing,storage);
  const auto before=compact(prior,files,unit,2);
  require(!before.groups.members && !before.groups.bases,"independent scale image has references");
  const auto before_head=head->extent(),ingested=backing->extent();
  session.emplace(NativeFileSession::resume_closed_indexed_volume(head,id(90),1,
      [&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?backing:nullptr;},encoding));
  NativeMaintenancePolicy policy;policy.ordinal_lane_nominations=ordinal;
  if(history)policy.ordinal_lane_maximum_representatives=kOptimizationGroupRepresentatives;
  const auto before_reads=backing->read_bytes,before_calls=backing->read_calls,before_writes=backing->write_bytes;
  NativeMaintenanceProgress outcome;
  std::uint64_t peak_samples=0,peak_grant=0,peak_bytes=0,peak_history=0,peak_history_grant=0,peak_history_bytes=0;
  {
    NativeGroupMaintenance controller(*session,policy);
    NativeMaintenanceObservation o{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true};
    for(unsigned step=0;step<12000;++step) {
      ++o.sequence;o.captured_ms+=1000;
      outcome=controller.advance(o,o.captured_ms);
      require(outcome.phase!=Phase::failed && outcome.ordinal_lane_retained_samples<=outcome.ordinal_lane_granted_samples &&
          outcome.ordinal_lane_retained_representatives<=outcome.ordinal_lane_granted_representatives,
          "scale controller failed or exceeded grant");
      peak_samples=(std::max)(peak_samples,outcome.ordinal_lane_retained_samples);
      peak_grant=(std::max)(peak_grant,outcome.ordinal_lane_granted_samples);
      peak_bytes=(std::max)(peak_bytes,outcome.ordinal_lane_granted_bytes);
      peak_history=(std::max)(peak_history,outcome.ordinal_lane_retained_representatives);
      peak_history_grant=(std::max)(peak_history_grant,outcome.ordinal_lane_granted_representatives);
      peak_history_bytes=(std::max)(peak_history_bytes,outcome.ordinal_lane_granted_representative_bytes);
      if(outcome.phase==Phase::idle || (outcome.deferral==NativeMaintenanceDeferral::capacity && !controller.pending()))break;
    }
    if(outcome.phase!=Phase::idle || outcome.ordinal_lane_retained_samples)
      std::cerr<<"numeric_scale_unsettled phase="<<static_cast<unsigned>(outcome.phase)
          <<" deferral="<<static_cast<unsigned>(outcome.deferral)<<" sampled="<<outcome.sampled_extents
          <<" attempted="<<outcome.attempted_groups<<" published="<<outcome.published_groups
          <<" retained="<<outcome.ordinal_lane_retained_samples<<" grant="<<outcome.ordinal_lane_granted_samples
          <<" owned_payload="<<outcome.owned_payload_bytes<<" append_shortfall="<<outcome.append_shortfall_bytes
          <<" pending="<<controller.pending()<<'\n';
    require(outcome.phase==Phase::idle && !outcome.ordinal_lane_retained_samples &&
        !outcome.ordinal_lane_retained_representatives,"scale controller did not settle");
    if(!history)require(!outcome.ordinal_lane_history_samples && !outcome.ordinal_lane_history_groups &&
        !peak_history_grant,"current-only scale policy admitted prior ordinal observations");
    const auto reads=backing->read_calls,writes=backing->writes;
    ++o.sequence;o.captured_ms+=1000;
    require(controller.advance(o,o.captured_ms).phase==Phase::idle && backing->read_calls==reads && backing->writes==writes,
        "settled scale controller performed more I/O");
  }
  const auto maintenance_reads=backing->read_bytes-before_reads;
  const auto maintenance_calls=backing->read_calls-before_calls;
  const auto maintenance_writes=backing->write_bytes-before_writes;
  session.reset();
  verify(prior,files);
  const auto current=NativeFilesystemSnapshot::open_image(backing,storage);
  const auto after=compact(current,files,unit,3);
  const auto selected=current.shared_base_info();
  require(after.groups.members==selected.members && after.groups.bases==selected.bases &&
      backing->durable_matches_live() && head->durable_matches_live(),"scale compaction changed referenced inventory");
  if(history && related && spread && cohort=="stride8" && families==32)
    require(selected.members==files.size() && selected.bases==families && outcome.ordinal_lane_history_groups,
        "cross-window training regression lost a related family");
  std::cout<<"numeric_scale cohort="<<cohort<<" families="<<families<<" members_per_family="<<members
      <<" unit="<<unit<<" capacity="<<capacity<<" related="<<related<<" order="<<(spread?"spread":"clustered")
      <<" policy="<<(history?"ordinal_history":ordinal?"ordinal":"default")<<" files="<<files.size()
      <<" logical_bytes="<<files.size()*kNativeExtentBytes<<" input_digest="<<input_digest(files)<<'\n';
  std::cout<<"numeric_scale_profile independent="<<before.bytes<<" independent_head="<<before_head
      <<" grouped="<<after.bytes<<" grouped_head="<<head->extent()
      <<" ingested="<<ingested<<" maintained="<<backing->extent()
      <<" members="<<selected.members<<" bases="<<selected.bases
      <<" published="<<outcome.published_groups<<" attempted="<<outcome.attempted_groups
      <<" sampled="<<outcome.sampled_extents<<" reused="<<outcome.reused_features
      <<" ordinal_samples="<<outcome.ordinal_lane_samples<<" postings="<<outcome.ordinal_lane_postings
      <<" nominations="<<outcome.ordinal_lane_groups<<" peak_samples="<<peak_samples
      <<" peak_grant="<<peak_grant<<" peak_granted_bytes="<<peak_bytes
      <<" maintenance_reads="<<maintenance_reads<<" maintenance_calls="<<maintenance_calls
      <<" maintenance_writes="<<maintenance_writes<<" minimum_saving="<<outcome.minimum_compacted_bytes_saved
      <<" cpu_exact=1 retained_exact=1 idle_io=0";
  if(history)std::cout<<" history_samples="<<outcome.ordinal_lane_history_samples
      <<" history_groups="<<outcome.ordinal_lane_history_groups<<" peak_history="<<peak_history
      <<" peak_history_grant="<<peak_history_grant<<" peak_history_bytes="<<peak_history_bytes;
  std::cout<<'\n';
}
// Actual separated prior bindings, replay/foreground preservation, fresh
// refusal, narrow owner release, and a stale file mutation before the next
// window. No codec dependency or retained decoded data is required.
void history_pressure() {
  constexpr unsigned families=64;
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  auto all=inputs("stride8",families,true);
  std::vector<File> files;
  for(unsigned f=0;f<families;++f)for(unsigned m=0;m<2;++m)
    files.push_back(std::move(all[f*members+m]));
  auto head=ram(4096),backing=ram(4096);
  auto session=NativeFileSession::create_indexed_volume(head,id(90),backing,id(1),
      {capacity},raw,NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,
      NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  for(unsigned m=0;m<2;++m)for(unsigned f=0;f<families;++f)put(session,files[2*f+m]);
  NativeMaintenancePolicy policy;policy.ordinal_lane_nominations=true;
  policy.ordinal_lane_maximum_representatives=kOptimizationGroupRepresentatives;
  for(bool missing_enable:{true,false}) {
    auto invalid=policy;
    if(missing_enable)invalid.ordinal_lane_nominations=false;
    else invalid.ordinal_lane_maximum_representatives=kOptimizationGroupRepresentatives+1;
    bool refused=false;
    try{NativeGroupMaintenance rejected(session,invalid);}
    catch(const NativeFsError& error){refused=error.code()==NativeFsErrorCode::invalid_operation;}
    require(refused,"invalid ordinal representative policy admitted");
  }
  NativeGroupMaintenance controller(session,policy);
  NativeMaintenanceObservation o{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true};
  const auto next=[&](std::uint64_t available=12ULL<<30,bool foreground=false) {
    ++o.sequence;o.captured_ms+=1000;o.physical_available=available;o.foreground_pending=foreground;
    const auto progress=controller.advance(o,o.captured_ms);
    require(progress.phase!=Phase::failed && progress.ordinal_lane_retained_representatives<=
        progress.ordinal_lane_granted_representatives,"history pressure controller failed");
    return progress;
  };
  const auto retain=[&] {
    for(unsigned step=0;step<2000;++step) {
      const auto progress=next();
      if(progress.ordinal_lane_retained_representatives)return progress;
      if(progress.phase==Phase::idle)break;
    }
    throw std::runtime_error("history pressure did not retain a prior window");
  };
  const auto retained=retain();
  const auto reads=backing->read_calls,writes=backing->calls;
  const auto foreground=next(12ULL<<30,true);
  require(foreground.deferral==NativeMaintenanceDeferral::foreground &&
      foreground.ordinal_lane_retained_representatives==retained.ordinal_lane_retained_representatives,
      "foreground deferral discarded admitted historical observations");
  auto replay=o;replay.physical_available=1;replay.foreground_pending=false;
  const auto replayed=controller.advance(replay,o.captured_ms);
  require(replayed.deferral==NativeMaintenanceDeferral::observation &&
      replayed.ordinal_lane_retained_representatives==retained.ordinal_lane_retained_representatives,
      "replayed resource refusal changed historical observations");
  const auto low=next(1);
  require(low.deferral==NativeMaintenanceDeferral::memory && !low.ordinal_lane_retained_representatives &&
      !low.ordinal_lane_granted_representatives && backing->read_calls==reads && backing->calls==writes,
      "fresh resource refusal retained history or did provider work");
  const auto admitted=retain();
  const auto release_reads=backing->read_calls,release_writes=backing->calls;
  controller.release_optional_discovery_hints();controller.release_optional_discovery_hints();
  const auto released=controller.progress();
  require(!released.ordinal_lane_retained_representatives && !released.ordinal_lane_granted_representatives &&
      !released.ordinal_lane_retained_samples && backing->read_calls==release_reads && backing->calls==release_writes &&
      released.published_groups==admitted.published_groups,"narrow owner release changed historical authority or work");
  (void)next(1);
  (void)retain();
  const auto prior=session.snapshot();
  const auto original=files.front().bytes;
  auto replacement=data(kNativeExtentBytes,990173);
  auto handle=session.open(files.front().name,{true,true,false});
  session.write(handle,0,replacement);session.cleanup(handle,false);session.close(handle);
  files.front().bytes=std::move(replacement);
  NativeMaintenanceProgress done;
  for(unsigned step=0;step<12000;++step) {
    done=next();
    if(done.phase==Phase::idle)break;
  }
  require(done.phase==Phase::idle && !done.ordinal_lane_retained_representatives &&
      done.ordinal_lane_history_groups && done.published_groups,"stale history did not settle");
  require(prior.read(files.front().name,0,original.size())==original,"stale history changed a retained snapshot");
  verify(session.snapshot(),files);
  std::cout<<"ordinal_history_pressure retained="<<retained.ordinal_lane_retained_representatives
      <<" grant="<<retained.ordinal_lane_granted_representatives<<" replay_preserved=1 fresh_shed=1 owner_shed=1"
      <<" history_groups="<<done.ordinal_lane_history_groups<<" published="<<done.published_groups<<" cpu_exact=1\n";
}

unsigned number(std::string_view value) {
  unsigned result=0;const auto parsed=std::from_chars(value.data(),value.data()+value.size(),result);
  require(parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size(),"invalid scale number");
  return result;
}
} // namespace

int main(int argc,char** argv) {
  try {
    if(argc==2 && std::string_view(argv[1])=="--history-pressure"){history_pressure();return 0;}
    require(argc==7,"usage: numeric-scale COHORT FAMILIES UNIT RELATION ORDER POLICY");
    const auto families=number(argv[2]),unit=number(argv[3]);
    const std::string_view cohort=argv[1],relation=argv[4],order=argv[5],mode=argv[6];
    require((cohort=="stride8" || cohort=="crossed" || cohort=="crossed_alt") &&
        (families==4 || families==8 || families==32 || families==64 || families==96)
        && (unit==4096 || unit==65536) && (relation=="related" || relation=="unrelated")
        && (order=="clustered" || order=="spread") && (mode=="default" || mode=="ordinal" || mode=="ordinal_history"),
        "invalid frozen scale scope");
    if(!store_zstd_available()) {
      std::cout<<"numeric_scale skipped=zstd_unavailable\n";
      return 0;
    }
    profile(cohort,families,unit,relation=="related",order=="spread",mode!="default",mode=="ordinal_history");
  } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
