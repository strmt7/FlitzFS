#pragma once
#include "native_group_settled_prefix_fixture.hpp"

namespace native_fixture::group_settled_cold {
using namespace named_selection;
namespace prefix=native_fixture::group_settled_prefix;

// Input: the same compact selected object inventory and exact prior prefix
// proposals. Output: the ordinary all-data cold price, fixed inner-first
// order, and per-member competing price with complete root capability cost.
// This is a test-only allocation receipt, never a rebuilt publication.
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,
    std::uint32_t unit,unsigned target_id,std::string_view arm) {
  auto selected=ram(unit);
  (void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
  const auto snapshot=NativeFilesystemSnapshot::open_image(selected,storage);verify(corpus,snapshot);
  const auto store=PagedObjectStoreSnapshot::open(selected,{capacity});
  const auto start=std::clock();
  const auto ordinary=cold_stage::price(store,codec);
  const auto cold_end=std::clock();
  const auto proposal=prefix::propose(store,ordinary.rows);
  const auto prefix_end=std::clock();
  auto fixed=ordinary.shadow,competing=ordinary.shadow;
  detail::StoreCodecEncoder encoder(codec);detail::StoreCodecDecoder decoder;
  std::size_t kept=0,lost=0,tied=0;
  std::uint64_t baseline_stored=0,prefix_stored=0,chosen_stored=0;
  for(const auto& change:proposal.changes) {
    const auto& bytes=change.mutation.bytes;
    const auto& incumbent=ordinary.shadow[change.index];
    checked(incumbent.id==change.mutation.id && change.stored>16 &&
        change.stored<ordinary.rows[change.index].stored_payload_bytes,"settled cold source proposal");
    auto candidate=proposal.predicted[change.index];
    const auto trial=encoder.try_cold_encoding(bytes,change.stored);
    checked(trial.evaluated,"settled prefix cold trial refused");
    if(trial.smaller) {
      const auto& e=*trial.smaller;
      checked(e.payload.size()<change.stored &&
          decoder.decode(e.codec,e.payload,static_cast<std::uint32_t>(bytes.size()),
            detail::store_codec_features(e.codec))==bytes,"settled cold changed prefix frame");
      candidate.stored_payload_bytes=static_cast<std::uint32_t>(e.payload.size());
    }
    fixed[change.index]=candidate;
    if(candidate.stored_payload_bytes<incumbent.stored_payload_bytes) {
      competing[change.index]=candidate;++kept;
    }else if(candidate.stored_payload_bytes==incumbent.stored_payload_bytes)++tied;
    else ++lost;
    baseline_stored+=incumbent.stored_payload_bytes;
    prefix_stored+=candidate.stored_payload_bytes;
    chosen_stored+=competing[change.index].stored_payload_bytes;
    std::cout<<"settled_cold_member object="<<incumbent.id<<" foreground="<<ordinary.rows[change.index].stored_payload_bytes
      <<" ordinary_cold="<<incumbent.stored_payload_bytes<<" prefix_foreground="<<change.stored
      <<" prefix_cold="<<candidate.stored_payload_bytes<<" competing="<<competing[change.index].stored_payload_bytes<<" exact=1\n";
  }
  if(proposal.raises()) {
    fixed.front()=proposal.predicted.front();
    if(kept)competing.front()=proposal.predicted.front();
  }
  const auto fixed_end=store.rebuilt_size(fixed),competing_end=store.rebuilt_size(competing);
  const auto end=std::clock();
  checked(chosen_stored<=baseline_stored && chosen_stored<=prefix_stored,"settled cold choice expands");
  checked(selected->durable_matches_live(),"settled cold shadow changed backing");
  const auto& n=proposal.counts;
  std::cout<<"settled_cold arm="<<arm<<" unit="<<unit<<" bases="<<n.bases<<" packed="<<n.packed<<" members="<<n.members
    <<" packed_members="<<n.packed_members<<" trials="<<n.trials<<" foreground_wins="<<proposal.changes.size()
    <<" kept="<<kept<<" tied="<<tied<<" lost="<<lost<<" baseline_stored="<<baseline_stored<<" prefix_stored="<<prefix_stored
    <<" chosen_stored="<<chosen_stored<<" data_records="<<ordinary.data.size()<<" ordinary_before="<<ordinary.before
    <<" ordinary_after="<<ordinary.after<<" baseline="<<store.info().physical_end<<" prefix_foreground="<<store.rebuilt_size(proposal.predicted)
    <<" ordinary_cold="<<ordinary.shadow_end<<" fixed_cold="<<fixed_end<<" competing_cold="<<competing_end
    <<" selected_cold="<<(std::min)(ordinary.shadow_end,competing_end)<<" capability_before="<<proposal.capability_before
    <<" capability_fixed="<<proposal.root.format<<" capability_competing="<<(kept?proposal.root.format:proposal.capability_before)
    <<" exact=1\n";
  std::cout<<"settled_cold_cpu ordinary_ticks="<<cold_end-start<<" prefix_ticks="<<prefix_end-cold_end
    <<" competing_ticks="<<end-prefix_end<<" ticks_per_second="<<CLOCKS_PER_SEC<<'\n';
}
inline void profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","settled cold isolation unit");
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto unit=geometry=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);const auto result=profile_selected(corpus,unit,inspect);
  std::cout<<"settled_cold_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace native_fixture::group_settled_cold
