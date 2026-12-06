#pragma once
#include "native_cold_stage_fixture.hpp"

namespace native_fixture::cold_output_buffers {
using namespace named_selection;
inline std::string hex_digest(const detail::Digest& digest) {
  constexpr std::string_view digits="0123456789abcdef";
  std::string result;result.reserve(2*digest.size());
  for(const auto byte:digest) {
    const auto value=std::to_integer<unsigned>(byte);
    result.push_back(digits[value>>4]);result.push_back(digits[value&15]);
  }
  return result;
}
// Input: exact selected native image. Output: every complete cold trial,
// exact replay and full mirrored allocation, with separate buffer/timing receipts.
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,
    std::uint32_t unit,unsigned target_id,std::string_view arm) {
  auto selected=ram(unit);(void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
  const auto snapshot=NativeFilesystemSnapshot::open_image(selected,storage);verify(corpus,snapshot);
  const auto store=PagedObjectStoreSnapshot::open(selected,{capacity});
  const auto rows=cold_stage::inventory(store);auto shadow=rows;
  checked(store.rebuilt_size(rows)==store.info().physical_end,"cold buffer original price");
  detail::StoreCodecEncoder encoder(codec),replayer(codec);detail::StoreCodecDecoder decoder;
  std::uint64_t records=0,attempted=0,wins=0,calls=0,stored_saved=0,winning_capacity=0,largest_winner=0;
  std::uint64_t growths=0,peak_output=0,copied_output=0;
  std::clock_t full_ticks=0,replay_ticks=0;
  for(std::size_t i=0;i<rows.size();++i) {
    const auto& row=rows[i];
    if(row.id<=detail::kNativeIndexedDataObject || row.id>=2*detail::kNativeIndexedDataObject)continue;
    ++records;
    if(row.stored_payload_bytes<=16)continue;
    ++attempted;
    const auto frame=store.read(row.id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    detail::ColdTrialObservation receipt;
    const auto start=std::clock();const auto result=encoder.try_cold_encoding(frame,row.stored_payload_bytes,&receipt);
    full_ticks+=std::clock()-start;
    checked(result.evaluated && bool(result.smaller)==bool(receipt.winning),"cold buffer complete trial");
    calls+=receipt.preset_calls;growths+=receipt.output_buffer_growths;copied_output+=receipt.copied_output_bytes;
    peak_output=(std::max)(peak_output,std::uint64_t(receipt.peak_output_buffer_capacity));
    checked(receipt.output_buffer_growths<=receipt.preset_calls && receipt.output_buffer_growths<=3 &&
      receipt.peak_output_buffer_capacity<=2ULL*(row.stored_payload_bytes-1) &&
      receipt.copied_output_bytes<=row.stored_payload_bytes,"cold output buffer bound");
    if(result.smaller) {
      const auto& encoded=*result.smaller;const auto& recipe=*receipt.winning;
      checked(recipe.encoded_digest==detail::record_digest(encoded.payload) && recipe.stored==encoded.payload.size() &&
        decoder.decode(encoded.codec,encoded.payload,static_cast<std::uint32_t>(frame.size()),
          detail::store_codec_features(encoded.codec))==frame,"cold buffer exact winner");
      const auto replay_start=std::clock();const auto replay=replayer.replay_cold_encoding(frame,row.stored_payload_bytes,recipe);
      replay_ticks+=std::clock()-replay_start;
      checked(replay && replay->payload==encoded.payload && replay->codec==encoded.codec &&
        replay->decoded_digest==encoded.decoded_digest,"cold buffer exact replay");
      ++wins;winning_capacity+=encoded.payload.capacity();largest_winner=(std::max)(largest_winner,std::uint64_t(encoded.payload.capacity()));
      shadow[i].stored_payload_bytes=static_cast<std::uint32_t>(encoded.payload.size());
      stored_saved+=row.stored_payload_bytes-encoded.payload.size();
    }
    const auto recipe=receipt.winning.value_or(detail::ColdStoreRecipe{});
    std::cout<<"buffer_record object="<<row.id<<" logical="<<row.logical_bytes<<" old="<<row.stored_payload_bytes
      <<" stored="<<shadow[i].stored_payload_bytes<<" calls="<<receipt.preset_calls<<" codec="<<recipe.codec
      <<" level="<<recipe.level<<" limit="<<recipe.exclusive_limit<<" digest="<<hex_digest(recipe.encoded_digest)<<" exact=1\n";
  }
  checked(selected->durable_matches_live(),"cold buffer source changed");
  std::cout<<"buffer_profile arm="<<arm<<" unit="<<unit<<" records="<<records<<" attempted="<<attempted
    <<" wins="<<wins<<" calls="<<calls<<" stored_saved="<<stored_saved<<" baseline="<<store.info().physical_end
    <<" cold="<<store.rebuilt_size(shadow)<<" exact=1\n";
  std::cout<<"buffer_capacity winner_capacity="<<winning_capacity<<" largest_winner="<<largest_winner<<" growths="<<growths<<" peak_output="<<peak_output<<" copied_output="<<copied_output<<" exact=1\n";
  std::cout<<"buffer_cpu full_ticks="<<full_ticks<<" replay_ticks="<<replay_ticks<<" ticks_per_second="<<CLOCKS_PER_SEC<<'\n';
}
inline void profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","cold output buffer isolation unit");
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto unit=geometry=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);const auto result=profile_selected(corpus,unit,inspect);
  std::cout<<"buffer_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace native_fixture::cold_output_buffers
