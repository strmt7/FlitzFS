#pragma once
#include "native_group_section_placement_fixture.hpp"

namespace native_fixture::group_lane_mosaic {
using namespace named_selection;
namespace section=native_fixture::group_section_placement;
using section::Bytes;
constexpr auto extent=kNativeExtentBytes;
constexpr std::size_t row_bytes=8,lane_bytes=2,samples=64;
using Sample=std::array<std::uint16_t,samples>;

// Input: circular 16-bit samples. Output: bits to cover the shortest cyclic
// interval containing all samples. A constant residual has zero width.
inline unsigned circular_bits(Sample values) {
  std::ranges::sort(values);
  unsigned gap=65536U+values.front()-values.back();
  for(std::size_t i=1;i<values.size();++i)gap=(std::max)(gap,unsigned(values[i])-values[i-1]);
  return std::bit_width(65536U-gap);
}
// Uniform fixed-coordinate sample. A zero candidate is represented by an
// empty span, never by interpreting a missing source member.
inline Sample lane_sample(std::span<const std::byte> bytes,std::size_t first,std::size_t length,std::size_t lane) {
  Sample result{};
  if(bytes.empty())return result;
  checked(bytes.size()==extent && length>=samples*row_bytes && length%row_bytes==0 && first+length<=extent,
      "mosaic sample geometry");
  const auto rows=length/row_bytes;
  for(std::size_t i=0;i<samples;++i) {
    const auto offset=first+(rows*i/samples)*row_bytes+lane;
    result[i]=std::uint16_t(std::to_integer<unsigned>(bytes[offset]) |
        (std::to_integer<unsigned>(bytes[offset+1])<<8));
  }
  return result;
}
inline unsigned lane_score(const Sample& reference,std::span<const Sample> members) {
  unsigned score=circular_bits(reference);
  for(const auto& member:members) {
    Sample residual{};
    for(std::size_t i=0;i<samples;++i)residual[i]=static_cast<std::uint16_t>(member[i]-reference[i]);
    score+=circular_bits(residual);
  }
  return score;
}
struct Mosaic {Bytes base;std::size_t changes=0,zero_lanes=0;std::uint64_t score_saved=0;};
// Copy exactly one chosen existing lane per block; no transformed storage
// representation, additional mapping metadata, residual chain or training.
inline Mosaic make(std::span<const std::byte> incumbent,const section::Group& group,std::size_t block) {
  checked(incumbent.size()==extent && (block==extent || block==4096),"mosaic block geometry");
  Mosaic result{Bytes(incumbent.begin(),incumbent.end())};
  std::vector<Sample> observations(group.members.size());
  for(std::size_t from=0;from<extent;from+=block)for(std::size_t lane=0;lane<row_bytes;lane+=lane_bytes) {
    for(std::size_t i=0;i<group.members.size();++i)
      observations[i]=lane_sample(group.members[i].decoded,from,block,lane);
    const auto original=lane_score(lane_sample(incumbent,from,block,lane),observations);
    auto best=original;
    std::span<const std::byte> selected=incumbent;
    for(std::size_t i=0;i<observations.size();++i) {
      const auto score=lane_score(observations[i],observations);
      if(score<best){best=score;selected=group.members[i].decoded;}
    }
    const auto zero=lane_score(Sample{},observations);
    if(zero<best){best=zero;selected={};}
    if(best==original)continue;
    ++result.changes;result.zero_lanes+=selected.empty();result.score_saved+=original-best;
    for(std::size_t at=from+lane;at<from+block;at+=row_bytes) {
      result.base[at]=selected.empty()?std::byte{}:selected[at];
      result.base[at+1]=selected.empty()?std::byte{}:selected[at+1];
    }
  }
  return result;
}
struct PriceRows {
  std::vector<StoreObjectInfo> rows;
  std::uint32_t capability;
  std::uint64_t stored=0;
  void add(const section::Price& price) {
    section::apply_price(rows,price);stored+=price.stored;
    capability=(std::max)(capability,price.capability);
  }
  std::uint64_t end(const PagedObjectStoreSnapshot& store,detail::IndexedVolumeRoot root,
      detail::StoreCodecEncoder& encoder,detail::StoreCodecDecoder& decoder) {
    if(capability>root.format) {
      root.format=capability;const auto record=detail::rebind_indexed_volume_root(root,root.identity);
      const auto encoded=encoder.encode(record);
      checked(decoder.decode(encoded.codec,encoded.payload,static_cast<std::uint32_t>(record.size()),
        detail::store_codec_features(encoded.codec))==record,"mosaic root decode");
      checked(rows.front().id==1,"mosaic root inventory");
      rows.front().logical_bytes=static_cast<std::uint32_t>(record.size());
      rows.front().stored_payload_bytes=static_cast<std::uint32_t>(encoded.payload.size());
    }
    return store.rebuilt_size(rows);
  }
};
// Input: already independently verified compact selected backing. Output:
// exact complete protected price vs ordinary all-data cold and strongest
// existing group control; no source or target writes.
inline void inspect(const std::shared_ptr<Ram>& selected,std::uint64_t capacity_limit,
    StoreCompressionOptions options,std::uint32_t unit) {
  const auto store=PagedObjectStoreSnapshot::open(selected,{capacity_limit});
  const auto cold_start=std::clock();
  const auto cold=cold_stage::price(store,options);
  const auto cold_end=std::clock();
  const auto& rows=cold.rows;
  auto [groups,packed_members]=section::collect_groups(store,rows);
  const detail::IndexedVolumeView view(store,store.read(1));
  const auto& root=view.root();
  PriceRows control{cold.shadow,root.format},whole{cold.shadow,root.format},blocked{cold.shadow,root.format},combined{cold.shadow,root.format};
  detail::StoreCodecEncoder encoder(options);detail::StoreCodecDecoder decoder;
  std::size_t bases=0,packed=0,members=0,whole_wins=0,block_wins=0,any_wins=0,whole_trials=0,block_trials=0;
  std::uint64_t original_stored=0,whole_lanes=0,block_lanes=0,whole_score=0,block_score=0,whole_zero=0,block_zero=0;
  for(auto& [base_id,group]:groups) {
    if(group.packed){++packed;continue;}
    const auto found=std::ranges::find(rows,base_id,&StoreObjectInfo::id);
    checked(found!=rows.end(),"mosaic base not found");
    const auto index=static_cast<std::size_t>(found-rows.begin());
    const auto record=store.read(base_id,extent+8);
    checked(record.size()==extent+8 && section::magic(record,"FLTXPA01"),"mosaic base frame");
    const auto base=std::span(record).subspan(8);
    section::Price actual;actual.valid=true;actual.capability=root.format;
    const auto& base_row=cold.shadow[index];actual.base=actual.stored=base_row.stored_payload_bytes;
    actual.records.emplace_back(index,base_row);
    for(auto& m:group.members) {
      checked(m.generation==found->generation,"mosaic base generation");
      m.decoded=detail::decode_native_group_member(std::span(m.record).subspan(section::header),base,
        detail::NativeGroupMethod::prefixed_zstd);
      const auto& row=cold.shadow[m.index];actual.stored+=row.stored_payload_bytes;actual.records.emplace_back(m.index,row);
    }
    const auto sections=section::section_bases(group);
    const auto same=section::price_base(base,group,base_id,index,rows,encoder,decoder);
    const auto synthetic=section::price_base(sections.all,group,base_id,index,rows,encoder,decoder);
    const auto& incumbent=section::minimum(section::minimum(actual,same),synthetic);
    const auto a=make(base,group,extent),b=make(base,group,4096);
    const bool changed_a=a.changes!=0,changed_b=b.changes!=0;
    const auto pa=changed_a?section::price_base(a.base,group,base_id,index,rows,encoder,decoder):section::Price{};
    const auto pb=changed_b?section::price_base(b.base,group,base_id,index,rows,encoder,decoder):section::Price{};
    const auto& wa=section::minimum(incumbent,pa);const auto& wb=section::minimum(incumbent,pb);
    const auto& best=section::minimum(wa,wb);
    control.add(incumbent);whole.add(wa);blocked.add(wb);combined.add(best);
    ++bases;members+=group.members.size();whole_trials+=changed_a;block_trials+=changed_b;
    whole_wins+=wa.stored<incumbent.stored;block_wins+=wb.stored<incumbent.stored;any_wins+=best.stored<incumbent.stored;
    original_stored+=actual.stored;whole_lanes+=a.changes;block_lanes+=b.changes;
    whole_score+=a.score_saved;block_score+=b.score_saved;whole_zero+=a.zero_lanes;block_zero+=b.zero_lanes;
    std::cout<<"mosaic_group base="<<base_id<<" members="<<group.members.size()<<" original="<<actual.stored
      <<" control="<<incumbent.stored<<" whole="<<wa.stored<<" blocked="<<wb.stored<<" best="<<best.stored
      <<" base_control="<<incumbent.base<<" base_best="<<best.base<<" whole_lanes="<<a.changes<<" block_lanes="<<b.changes
      <<" whole_score="<<a.score_saved<<" block_score="<<b.score_saved<<" whole_zero="<<a.zero_lanes<<" block_zero="<<b.zero_lanes
      <<" whole_valid="<<pa.valid<<" block_valid="<<pb.valid<<" capability_control="<<incumbent.capability
      <<" capability_whole="<<wa.capability<<" capability_blocked="<<wb.capability<<" capability_best="<<best.capability
      <<" exact=1\n";
  }
  const auto control_end=control.end(store,root,encoder,decoder),whole_end=whole.end(store,root,encoder,decoder);
  const auto block_end=blocked.end(store,root,encoder,decoder),best_end=combined.end(store,root,encoder,decoder);
  const auto end=std::clock();
  checked(selected->durable_matches_live(),"mosaic changed selected backing");
  std::cout<<"mosaic_profile unit="<<unit<<" bases="<<bases<<" packed="<<packed<<" members="<<members
    <<" packed_members="<<packed_members<<" whole_trials="<<whole_trials<<" block_trials="<<block_trials
    <<" whole_wins="<<whole_wins<<" block_wins="<<block_wins<<" any_wins="<<any_wins
    <<" whole_lanes="<<whole_lanes<<" block_lanes="<<block_lanes<<" whole_score="<<whole_score<<" block_score="<<block_score<<" whole_zero="<<whole_zero<<" block_zero="<<block_zero
    <<" original_stored="<<original_stored<<" control_stored="<<control.stored<<" whole_stored="<<whole.stored
    <<" block_stored="<<blocked.stored<<" best_stored="<<combined.stored<<" baseline="<<store.info().physical_end
    <<" ordinary_cold="<<cold.shadow_end<<" control_end="<<control_end<<" whole_end="<<whole_end<<" block_end="<<block_end
    <<" best_end="<<best_end<<" incumbent_end="<<(std::min)(cold.shadow_end,control_end)<<" selected_end="<<(std::min)({cold.shadow_end,control_end,whole_end,block_end,best_end})
    <<" capability_before="<<root.format<<" capability_control="<<control.capability<<" capability_whole="<<whole.capability
    <<" capability_blocked="<<blocked.capability<<" capability_best="<<combined.capability<<" exact=1\n";
  std::cout<<"mosaic_cpu cold_ticks="<<cold_end-cold_start<<" mosaic_ticks="<<end-cold_end
    <<" ticks_per_second="<<CLOCKS_PER_SEC<<'\n';
}
// Named cohorts reuse actual ordinary grouped selection; only the grouped
// arm requires this diagnostic, independent/retained policy stays unchanged.
inline void named_profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","mosaic isolation unit");
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto unit=geometry=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);
  const auto outcome=profile_selected(corpus,unit,[](const auto& corpus,const auto& source,auto unit,auto target_id,auto arm){
    if(arm!="grouped")return;
    auto selected=ram(unit);(void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
    verify(corpus,NativeFilesystemSnapshot::open_image(selected,storage));
    inspect(selected,capacity,codec,unit);
  });
  std::cout<<"mosaic_complete retained_exact=1 selected_exact=1 published="<<outcome.published_groups<<'\n';
}
} // namespace native_fixture::group_lane_mosaic
