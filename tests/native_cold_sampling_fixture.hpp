#pragma once
#include "native_cold_stage_fixture.hpp"

namespace native_fixture::cold_sampling {
using namespace named_selection;

// Input: actual closed selected source. Output: checked full-data cold
// prices and ordinal receipt, without a new representation or private copy.
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,
    std::uint32_t unit,unsigned target_id,std::string_view arm) {
  auto selected=ram(unit);
  (void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
  const auto exact=NativeFilesystemSnapshot::open_image(selected,storage);
  verify(corpus,exact);
  const auto store=PagedObjectStoreSnapshot::open(selected,{capacity});
  const auto p=cold_stage::price(store,codec);
  std::cout<<"cold_sampling arm="<<arm<<" unit="<<unit<<" original="<<store.info().physical_end
    <<" shadow="<<p.shadow_end<<" data_records="<<p.data.size()<<" grouped_records="<<p.grouped
    <<" original_charge="<<p.before<<" shadow_charge="<<p.after<<" rank_samples="<<p.samples
    <<" rank_compared="<<p.rank_compared<<" rank_saved="<<p.rank_saved<<" rank_admit="<<p.admits()
    <<" files="<<corpus.files().size()<<" logical="<<corpus.logical_bytes()<<" exact=1\n";
  for(auto i:p.data) {
    const auto& r=p.rows[i];
    const auto frame=store.read(r.id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    const std::string_view magic(reinterpret_cast<const char*>(frame.data()),8);
    std::cout<<"cold_sample_trial object="<<r.id<<" generation="<<r.generation<<" logical="<<r.logical_bytes
      <<" stored="<<r.stored_payload_bytes<<" cold="<<p.shadow[i].stored_payload_bytes<<" marker="<<magic<<'\n';
  }
  checked(selected->durable_matches_live(),"cold sample selected bytes changed");
}
inline void profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","named cold sampling isolation unit");
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto unit=geometry=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);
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
  std::cout<<"cold_sampling_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace native_fixture::cold_sampling
