#pragma once
#include "native_cold_stage_fixture.hpp"

namespace native_fixture::cold_success_capacity {
using namespace named_selection;
struct Cached {
  std::uint64_t id;
  std::uint32_t logical,old_stored;
  detail::EncodedStoreObject encoding;
};
// Input: actual closed selected source and geometry. Output: exact sampled
// frame capacity and bounded test-only retention; no product writes.
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,
    std::uint32_t unit,unsigned target_id,std::string_view arm) {
  auto selected=ram(unit);
  (void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
  const auto exact=NativeFilesystemSnapshot::open_image(selected,storage);
  verify(corpus,exact);
  const auto store=PagedObjectStoreSnapshot::open(selected,{capacity});
  const auto p=cold_stage::price(store,codec);
  checked(p.data.size()>64,"success capacity cohort must exceed small screen");
  std::vector<std::uint64_t> cumulative;
  std::uint64_t total=0;
  for(auto i:p.data){total+=128+p.rows[i].stored_payload_bytes;cumulative.push_back(total);}
  std::array<std::optional<Cached>,8> cache;
  constexpr std::size_t cap=2*kStoreCommitUnit;
  std::size_t charged=sizeof(cache),peak=charged,retained=0,last=p.data.size(),unique=0,wins=0;
  detail::StoreCodecEncoder encoder(codec);
  detail::StoreCodecDecoder decoder;
  std::uint64_t payload=0,capacity_sum=0,retained_logical=0;
  std::cout<<"cold_success_shadow arm="<<arm<<" unit="<<unit<<" original="<<store.info().physical_end
    <<" shadow="<<p.shadow_end<<" data_records="<<p.data.size()<<" grouped_records="<<p.grouped
    <<" rank_samples="<<p.samples<<" byte_admit="<<p.byte_admits()<<" slot_bytes="<<sizeof(cache[0])
    <<" control_bytes="<<sizeof(cache)<<" cap="<<cap<<" exact=1\n";
  for(std::size_t j=0;j<p.samples;++j) {
    const auto width=total/p.samples,remainder=total%p.samples;
    const auto length=width+(j<remainder),midpoint=width*j+(std::min<std::uint64_t>)(j,remainder)+length/2;
    const auto index=static_cast<std::size_t>(std::ranges::upper_bound(cumulative,midpoint)-cumulative.begin());
    checked(index<p.data.size(),"success capacity sample bounds");
    if(index==last)continue;
    last=index;++unique;
    const auto i=p.data[index];const auto& row=p.rows[i];
    auto frame=store.read(row.id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    std::size_t bytes=0,allocation=0;bool kept=false;
    if(row.stored_payload_bytes>16) {
      auto trial=encoder.try_cold_encoding(frame,row.stored_payload_bytes);
      checked(trial.evaluated,"sample capacity cold trial refused");
      checked((trial.smaller?trial.smaller->payload.size():row.stored_payload_bytes)==p.shadow[i].stored_payload_bytes,"sample capacity exact price drift");
      if(trial.smaller) {
        auto& e=*trial.smaller;bytes=e.payload.size();allocation=e.payload.capacity();
        checked(allocation>=bytes && decoder.decode(e.codec,e.payload,static_cast<std::uint32_t>(frame.size()),detail::store_codec_features(e.codec))==frame &&
          e.decoded_digest==detail::record_digest(frame),"sample capacity exact frame drift");
        ++wins;payload+=bytes;capacity_sum+=allocation;
        if(retained<cache.size() && allocation<=cap-charged) {
          cache[retained++].emplace(Cached{row.id,row.logical_bytes,row.stored_payload_bytes,std::move(e)});
          checked(cache[retained-1]->encoding.payload.capacity()==allocation,"retained capacity changed on move");
          charged+=allocation;
          peak=(std::max)(peak,charged);retained_logical+=row.logical_bytes;kept=true;
        }
      }
    }
    std::cout<<"cold_success_sample ordinal="<<index<<" object="<<row.id<<" logical="<<row.logical_bytes
      <<" old="<<row.stored_payload_bytes<<" cold="<<p.shadow[i].stored_payload_bytes
      <<" winning_payload="<<bytes<<" actual_capacity="<<allocation<<" retained="<<kept<<'\n';
  }
  for(auto& slot:cache)if(slot) {
    const auto current=std::ranges::find(p.rows,slot->id,&StoreObjectInfo::id);
    checked(current!=p.rows.end() && current->logical_bytes==slot->logical &&
        current->stored_payload_bytes==slot->old_stored,"retained sample record identity changed");
    const auto frame=store.read(slot->id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    const auto& e=slot->encoding;
    checked(frame.size()==slot->logical && e.decoded_digest==detail::record_digest(frame) &&
      decoder.decode(e.codec,e.payload,slot->logical,detail::store_codec_features(e.codec))==frame,"retained sampled frame differs");
    charged-=e.payload.capacity();slot.reset();
  }
  checked(charged==sizeof(cache) && peak<=cap && unique==p.byte_unique && selected->durable_matches_live() &&
      encoder.peak_bytes()<=detail::kStoreEncoderMemoryCap && decoder.peak_bytes()<=detail::kStoreDecoderMemoryCap,
      "successful sample cache bound");
  std::cout<<"cold_success_complete unique="<<unique<<" wins="<<wins<<" payload="<<payload
    <<" capacity="<<capacity_sum<<" retained="<<retained<<" retained_logical="<<retained_logical
    <<" peak="<<peak<<" encoder_peak="<<encoder.peak_bytes()<<" decoder_peak="<<decoder.peak_bytes()<<" exact=1\n";
}
inline void profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","success capacity isolation unit");
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto unit=geometry=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);
  const auto result=profile_selected(corpus,unit,inspect);
  std::cout<<"cold_success_profile_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace native_fixture::cold_success_capacity
