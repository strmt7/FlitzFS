#pragma once
#include "native_fs_fixture.hpp"
#include "native_corpus_fixture.hpp"
#include "flitzfs/native_session.hpp"
#include "flitzfs/native_maintenance.hpp"

namespace native_fixture::named_selection {
inline void checked(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
constexpr std::uint64_t capacity=128ULL*1024*1024;
constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,capacity};
constexpr StoreCompressionOptions codec{StoreCompressionMode::automatic,3,true,true};
inline auto ram(std::uint32_t unit) {
  auto result=std::make_shared<Ram>(Ram::FlushMode::written_ranges);
  result->capacity=capacity;result->failure_unit=unit;return result;
}
inline StoreIdentity id(unsigned n){auto result=identity();result[0]=static_cast<std::byte>(n);return result;}
template<class Corpus> inline void verify(const Corpus& corpus,const NativeFilesystemSnapshot& snapshot) {
  snapshot.verify_all();
  for(const auto& f:corpus.files())
    checked(snapshot.stat(f.path).logical_bytes==f.bytes &&
      snapshot.read(f.path,0,static_cast<std::uint32_t>(f.bytes))==corpus.read(f),"named transform selected bytes changed");
}
// Create the same compact-metadata indexed test volume for named studies.
inline NativeFileSession create(const std::shared_ptr<Ram>& head,const std::shared_ptr<Ram>& backing,
    StoreCompressionOptions compression=codec) {
  return NativeFileSession::create_indexed_volume(head,id(90),backing,id(1),{capacity},compression,
      NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,NativeIndexedDataLayout::inline_small_files,
      NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
}
template<class Corpus> inline void ingest(NativeFileSession& session,const Corpus& corpus) {
  for(const auto& name:corpus.directories())session.create_entry(name,true);
  for(const auto& f:corpus.files()) {
    session.create_entry(f.path);
    auto handle=session.open(f.path,{true,true,false});
    checked(session.write(handle,0,corpus.read(f)).bytes==f.bytes,"named transform ingest length");
    session.cleanup(handle,false);session.close(handle);
  }
}
inline NativeMaintenanceProgress settle_groups(NativeFileSession& session) {
  NativeMaintenancePolicy policy;
  policy.ordinal_lane_nominations=true;
  policy.ordinal_lane_maximum_representatives=kOptimizationGroupRepresentatives;
  policy.ordinal_lane_defer_cross_window_publication=true;
  NativeMaintenanceProgress result;
  {
    NativeGroupMaintenance controller(session,policy);
    NativeMaintenanceObservation observation{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true};
    for(unsigned i=0;i<12000;++i) {
      ++observation.sequence;observation.captured_ms+=1000;
      result=controller.advance(observation,observation.captured_ms);
      checked(result.phase!=NativeMaintenancePhase::failed,"named transform controller failed");
      if(result.phase==NativeMaintenancePhase::idle)break;
    }
  }
  checked(result.phase==NativeMaintenancePhase::idle && !result.ordinal_lane_retained_samples &&
    !result.ordinal_lane_retained_representatives,"named transform controller did not settle");
  return result;
}
// Input: frozen named corpus and mirrored isolation geometry.
// Output: both ordinary selected arms inspected after closing the owner,
// with the earlier independent reader verified after ordinary grouping.
template<class Inspect> NativeMaintenanceProgress profile_selected(const NamedCorpusFixture& corpus,
    std::uint32_t unit,Inspect&& inspect) {
  auto head=ram(unit),backing=ram(unit);
  std::optional<NativeFileSession> session;
  session.emplace(create(head,backing));
  ingest(*session,corpus);
  session.reset();
  const auto prior=NativeFilesystemSnapshot::open_image(backing,storage);
  inspect(corpus,prior,unit,2,"independent");
  session.emplace(NativeFileSession::resume_closed_indexed_volume(head,id(90),1,
      [&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?backing:nullptr;},codec));
  const auto result=settle_groups(*session);
  session.reset();
  inspect(corpus,NativeFilesystemSnapshot::open_image(backing,storage),unit,3,"grouped");
  verify(corpus,prior);
  return result;
}
} // namespace native_fixture::named_selection
