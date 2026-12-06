#pragma once
#include "native_cold_stage_fixture.hpp"

namespace native_fixture::cold_recipe {
using namespace named_selection;
// Input: actual closed selected source and geometry. Output: exact winning
// preset replay and diagnostic process CPU work, no product writes.
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,
    std::uint32_t unit,unsigned target_id,std::string_view arm) {
  auto selected=ram(unit);
  (void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
  const auto exact=NativeFilesystemSnapshot::open_image(selected,storage);
  verify(corpus,exact);
  const auto store=PagedObjectStoreSnapshot::open(selected,{capacity});
  const auto p=cold_stage::price(store,codec);
  checked(p.data.size()>64,"recipe cohort must exceed small screen");
  detail::StoreCodecEncoder encoder(codec);
  detail::StoreCodecEncoder replayer(codec);
  std::uint64_t calls=0,replays=0,wins=0,winning_calls=0,logical=0;
  std::clock_t full_ticks=0,replay_ticks=0;
  std::cout<<"recipe_shadow arm="<<arm<<" unit="<<unit<<" original="<<store.info().physical_end
    <<" shadow="<<p.shadow_end<<" data_records="<<p.data.size()<<" grouped_records="<<p.grouped
    <<" rank_samples="<<p.samples<<" byte_admit="<<p.byte_admits()<<" recipe_bytes="<<sizeof(detail::ColdStoreRecipe)<<" exact=1\n";
  const auto unique=cold_stage::visit_byte_samples(p,[&](std::size_t index,std::size_t i) {
    const auto& row=p.rows[i];
    auto frame=store.read(row.id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    detail::ColdTrialObservation receipt;
    if(row.stored_payload_bytes>16) {
      const auto start=std::clock();
      auto trial=encoder.try_cold_encoding(frame,row.stored_payload_bytes,&receipt);
      const auto stop=std::clock();
      checked(trial.evaluated && (trial.smaller?trial.smaller->payload.size():row.stored_payload_bytes)==p.shadow[i].stored_payload_bytes,
        "recipe selected price drift");
      calls+=receipt.preset_calls;
      checked(bool(trial.smaller)==bool(receipt.winning),"recipe completion mismatch");
      if(trial.smaller) {
        const auto& e=*trial.smaller;const auto& recipe=*receipt.winning;
        checked(recipe.codec==e.codec && recipe.stored==e.payload.size() && recipe.encoded_digest==detail::record_digest(e.payload),"recipe frame identity drift");
        // The separate replay context is reused between different records and
        // starts each request with full session/parameter reset.
        const auto replay_start=std::clock();
        auto result=replayer.replay_cold_encoding(frame,row.stored_payload_bytes,recipe);
        const auto replay_stop=std::clock();
        checked(result && result->codec==e.codec && result->payload==e.payload && result->decoded_digest==e.decoded_digest,
          "winning recipe did not reproduce the exact frame");
        full_ticks+=stop-start;replay_ticks+=replay_stop-replay_start;
        ++wins;++replays;winning_calls+=receipt.preset_calls;logical+=frame.size();
      }
    }
    const auto x=receipt.winning.value_or(detail::ColdStoreRecipe{});
    std::cout<<"recipe_sample ordinal="<<index<<" object="<<row.id<<" logical="<<row.logical_bytes
      <<" old="<<row.stored_payload_bytes<<" cold="<<p.shadow[i].stored_payload_bytes<<" calls="<<receipt.preset_calls
      <<" codec="<<x.codec<<" level="<<x.level<<" limit="<<x.exclusive_limit<<" stored="<<x.stored<<" exact=1\n";
  });
  checked(unique==p.byte_unique && selected->durable_matches_live() && replayer.peak_bytes()<=detail::kStoreEncoderMemoryCap,"recipe selected readback");
  std::cout<<"recipe_complete unique="<<unique<<" wins="<<wins<<" calls="<<calls<<" winning_calls="<<winning_calls
    <<" replays="<<replays<<" logical="<<logical<<" encoder_peak="<<encoder.peak_bytes()<<" replay_peak="<<replayer.peak_bytes()<<" exact=1\n";
  std::cout<<"recipe_cpu full_ticks="<<full_ticks<<" replay_ticks="<<replay_ticks<<" ticks_per_sec="<<CLOCKS_PER_SEC<<'\n';
}
inline void profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","recipe isolation unit");
  const auto unit=geometry=="4096"?4096U:65536U;
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const NamedCorpusFixture corpus(path);
  const auto result=profile_selected(corpus,unit,inspect);
  std::cout<<"recipe_profile_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace native_fixture::cold_recipe
