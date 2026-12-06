#pragma once
#include "native_group_section_placement_fixture.hpp"

namespace native_fixture::group_outer_price {
using namespace named_selection;
namespace section=native_fixture::group_section_placement;
using Bytes=std::vector<std::byte>;
using detail::NativeGroupMethod;
constexpr std::size_t extent=kNativeExtentBytes,header=detail::kIndexedExtentHeaderBytes;
struct Choice {StoreObjectInfo row;std::uint32_t method=0;};
// Input: actual closed selected arm and geometry. Output: exact same-base
// inner-frame versus outer-foreground price and complete mirrored image cost.
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,std::uint32_t unit,unsigned target_id,std::string_view arm) {
  auto selected=ram(unit);(void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
  auto exact=NativeFilesystemSnapshot::open_image(selected,storage);verify(corpus,exact);
  auto store=PagedObjectStoreSnapshot::open(selected,{capacity});const auto rows=cold_stage::inventory(store);
  checked(store.rebuilt_size(rows)==store.info().physical_end,"outer shadow original price");
  auto [groups,packed_members]=section::collect_groups(store,rows);
  auto control=rows,outer=rows;
  detail::StoreCodecEncoder encoder(codec);detail::StoreCodecDecoder decoder;
  std::size_t group_count=0,packed=0,member_count=0,trials=0,control_wins=0,outer_wins=0,groups_won=0;
  std::uint64_t actual_stored=0,control_stored=0,outer_stored=0,extra_inner=0;
  const auto start=std::clock();
  for(auto& [base_id,group]:groups) {
    if(group.packed){++packed;packed_members+=group.members.size();continue;}
    ++group_count;bool group_won=false;
    auto found=std::ranges::find(rows,base_id,&StoreObjectInfo::id);checked(found!=rows.end(),"missing actual base");
    auto base_record=store.read(base_id,extent+8);checked(base_record.size()==extent+8 && section::magic(base_record,"FLTXPA01"),"actual base frame");
    auto base=std::span<const std::byte>(base_record).subspan(8);detail::NativeGroupAnchorIndex anchors(base);
    for(auto& member:group.members) {
      checked(member.generation==found->generation,"actual group generation mismatch");
      const auto original_ref=detail::read_native_group_header(std::span(member.record).subspan(header),NativeGroupMethod::prefixed_zstd);
      member.decoded=detail::decode_native_group_member(std::span(member.record).subspan(header),base,NativeGroupMethod::prefixed_zstd);
      const Choice actual{rows[member.index],static_cast<std::uint32_t>(original_ref.method)};auto inner=actual,best=actual;
      auto consider=[&](std::optional<Bytes> frame,NativeGroupMethod method){
        if(!frame || frame->size()>=extent)return;
        checked(detail::decode_native_group_member(*frame,base,NativeGroupMethod::prefixed_zstd)==member.decoded,"outer candidate member drift");
        Bytes record(member.record.begin(),member.record.begin()+header);record.insert(record.end(),frame->begin(),frame->end());
        auto encoded=encoder.encode(std::span<const std::byte>(record));
        checked(decoder.decode(encoded.codec,encoded.payload,static_cast<std::uint32_t>(record.size()),detail::store_codec_features(encoded.codec))==record,"outer candidate record drift");
        Choice c{actual.row,static_cast<std::uint32_t>(method)};c.row.logical_bytes=static_cast<std::uint32_t>(record.size());c.row.stored_payload_bytes=static_cast<std::uint32_t>(encoded.payload.size());++trials;
        if(c.row.logical_bytes<inner.row.logical_bytes || (c.row.logical_bytes==inner.row.logical_bytes && c.row.stored_payload_bytes<inner.row.stored_payload_bytes))inner=c;
        if(c.row.stored_payload_bytes<best.row.stored_payload_bytes)best=c;
      };
      auto bytes=std::span<const std::byte>(member.decoded);const auto generation=member.generation;
      section::visit_methods(bytes,base,base_id,generation,anchors,consider);
      const auto baseline=inner.row.stored_payload_bytes<actual.row.stored_payload_bytes?inner:actual;
      const bool win=best.row.stored_payload_bytes<baseline.row.stored_payload_bytes;
      if(!win)best=baseline;
      checked(best.row.stored_payload_bytes<=baseline.row.stored_payload_bytes,"outer-aware price expands");
      control[member.index]=baseline.row;outer[member.index]=best.row;
      ++member_count;control_wins+=baseline.row.stored_payload_bytes<actual.row.stored_payload_bytes;outer_wins+=win;group_won|=win;
      actual_stored+=actual.row.stored_payload_bytes;control_stored+=baseline.row.stored_payload_bytes;outer_stored+=best.row.stored_payload_bytes;
      if(win && best.row.logical_bytes>inner.row.logical_bytes)extra_inner+=best.row.logical_bytes-inner.row.logical_bytes;
      std::cout<<"outer_member base="<<base_id<<" object="<<actual.row.id<<" actual_method="<<actual.method<<" inner_method="<<inner.method<<" outer_method="<<best.method
        <<" actual_inner="<<actual.row.logical_bytes<<" inner_bytes="<<inner.row.logical_bytes<<" outer_inner="<<best.row.logical_bytes
        <<" actual_stored="<<actual.row.stored_payload_bytes<<" inner_stored="<<inner.row.stored_payload_bytes<<" control_stored="<<baseline.row.stored_payload_bytes
        <<" outer_stored="<<best.row.stored_payload_bytes<<" exact=1\n";
    }
    groups_won+=group_won;
  }
  auto end=std::clock();checked(selected->durable_matches_live(),"outer shadow changed selected backing");
  std::cout<<"outer_profile arm="<<arm<<" unit="<<unit<<" groups="<<group_count<<" packed="<<packed<<" members="<<member_count<<" packed_members="<<packed_members
    <<" trials="<<trials<<" control_wins="<<control_wins<<" outer_wins="<<outer_wins<<" groups_won="<<groups_won<<" extra_inner="<<extra_inner
    <<" actual_stored="<<actual_stored<<" control_stored="<<control_stored<<" outer_stored="<<outer_stored
    <<" actual_end="<<store.rebuilt_size(rows)<<" control_end="<<store.rebuilt_size(control)<<" outer_end="<<store.rebuilt_size(outer)<<" exact=1\n";
  std::cout<<"outer_cpu ticks="<<(end-start)<<" ticks_per_second="<<CLOCKS_PER_SEC<<'\n';
}
inline void profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","outer price isolation unit");
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto unit=geometry=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);const auto result=profile_selected(corpus,unit,inspect);
  std::cout<<"outer_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace native_fixture::group_outer_price
