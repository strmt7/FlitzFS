#pragma once
#include "native_cold_stage_fixture.hpp"
#include "../src/native_group_codec.hpp"
#include "../src/extent_size.hpp"
#include <map>
#include <ctime>
namespace native_fixture::group_section_placement {
using namespace named_selection;
using Bytes=std::vector<std::byte>;
using detail::NativeGroupMethod;
constexpr std::size_t extent=kNativeExtentBytes,header=detail::kIndexedExtentHeaderBytes;
inline bool magic(std::span<const std::byte> bytes,std::string_view name) {
  return bytes.size()>=name.size() && std::memcmp(bytes.data(),name.data(),name.size())==0;
}
inline std::uint64_t word(std::span<const std::byte> b,std::size_t off) {
  checked(off+8<=b.size(),"short group frame");std::uint64_t value=0;
  for(unsigned i=0;i<8;++i)value|=std::uint64_t(std::to_integer<unsigned>(b[off+i]))<<(8*i);return value;
}
struct Member {std::size_t index;Bytes record,decoded;std::uint64_t generation;};
struct Group {std::vector<Member> members;bool packed=false;};
// Input: checked selected object inventory. Output: actual shared groups and
// count of packed-slice members excluded from these same-base shadows.
inline auto collect_groups(const PagedObjectStoreSnapshot& store,const std::vector<StoreObjectInfo>& rows) {
  std::map<std::uint64_t,Group> groups;
  std::size_t packed_members=0;
  for(std::size_t i=0;i<rows.size();++i) {
    if(rows[i].id<=detail::kNativeIndexedDataObject||rows[i].id>=2*detail::kNativeIndexedDataObject)continue;
    auto record=store.read(rows[i].id,extent+header);
    if(magic(record,"FLTXPD02")){groups[word(record,24)].packed=true;++packed_members;continue;}
    if(!magic(record,"FLTXPD01"))continue;
    const auto ref=detail::read_native_group_header(std::span(record).subspan(header),NativeGroupMethod::prefixed_zstd);
    groups[ref.base_id].members.push_back({i,std::move(record),{},ref.base_generation});
  }
  return std::pair{std::move(groups),packed_members};
}
// Input: exact member and selected candidate base. Output: existing bounded
// native method alternatives in the same deterministic portfolio order.
template<class Consider> void visit_methods(std::span<const std::byte> bytes,std::span<const std::byte> base,
    std::uint64_t base_id,std::uint64_t generation,const detail::NativeGroupAnchorIndex& anchors,Consider&& consider) {
  consider(detail::encode_native_group_member(bytes,base,base_id,generation),NativeGroupMethod::aligned_patches);
  consider(anchors.encode(bytes,base,base_id,generation,extent),NativeGroupMethod::anchor_copies);
  consider(detail::encode_native_group_xor(bytes,base,base_id,generation,extent),NativeGroupMethod::packed_xor);
  consider(detail::encode_native_group_sparse_xor(bytes,base,base_id,generation,extent),NativeGroupMethod::sparse_xor);
  consider(detail::encode_native_group_delta(bytes,base,base_id,generation,extent),NativeGroupMethod::modular_delta);
  consider(detail::encode_native_group_prefix(bytes,base,base_id,generation,extent),NativeGroupMethod::prefixed_zstd);
}
struct Less {bool operator()(std::span<const std::byte> a,std::span<const std::byte> b) const noexcept {return std::ranges::lexicographical_compare(a,b);}};
struct Seen {std::size_t members=0,last=0,order=0;};
struct SectionBases {Bytes all,tail,head;std::size_t shared_bytes=0;};
// Input: immutable decoded members in selected object order. Output: independent
// exact current synthetic base and shared-only prefix/suffix padding variants.
inline SectionBases section_bases(const Group& group) {
  constexpr auto gear=[] {
    std::array<std::uint64_t,256> values{};
    for(std::size_t byte=0;byte<values.size();++byte){auto value=byte+0x9e3779b97f4a7c15ULL;
      value=(value^(value>>30))*0xbf58476d1ce4e5b9ULL;value=(value^(value>>27))*0x94d049bb133111ebULL;values[byte]=value^(value>>31);}return values;
  }();
  std::map<std::span<const std::byte>,Seen,Less> sections;
  detail::NativeGroupSections reference;
  std::size_t sample=0;
  for(const auto& m:group.members) {
    auto bytes=std::span<const std::byte>(m.decoded);reference.sample(bytes);++sample;
    const auto length=detail::trimmed_extent_size(bytes);std::size_t start=0;std::uint64_t hash=0;
    for(std::size_t at=0;at<length;++at) {
      hash=(hash<<1)+gear[std::to_integer<unsigned>(bytes[at])];const auto size=at+1-start;
      if(size<512 && at+1<length && (size<96 || (hash&255U)))continue;
      if(size>=32) {
        auto& seen=sections.try_emplace(bytes.subspan(start,size),Seen{0,0,sections.size()}).first->second;
        if(seen.last!=sample){++seen.members;seen.last=sample;}
      }
      start=at+1;hash=0;
    }
  }
  using Section=decltype(sections)::value_type;
  std::vector<const Section*> ranked;bool shared=false;
  for(const auto& s:sections){ranked.push_back(&s);shared|=s.second.members>1;}
  auto actual=reference.finish();if(!shared){checked(actual.empty(),"section empty mismatch");return {};}
  auto reward=[](const Section* s){return (s->second.members-1)*s->first.size();};
  std::ranges::sort(ranked,[&](const Section* a,const Section* b){auto x=reward(a),y=reward(b);return x==y?a->second.order<b->second.order:x>y;});
  auto make=[&](bool shared_only,bool head){
    std::vector<const Section*> selected;std::size_t remaining=extent;
    for(auto s:ranked){if((shared_only && s->second.members<2)||s->first.size()>remaining)continue;remaining-=s->first.size();selected.push_back(s);}
    std::ranges::sort(selected,{},[](const Section* s){return s->second.order;});
    Bytes out;out.reserve(extent);if(head)out.resize(remaining);
    for(auto s:selected)out.insert(out.end(),s->first.begin(),s->first.end());
    out.resize(extent);return std::pair{std::move(out),extent-remaining};
  };
  auto [all,ignored]=make(false,false);checked(all==actual,"reproduced current section policy differs");
  auto [tail,shared_bytes]=make(true,false);auto [head,head_bytes]=make(true,true);
  checked(shared_bytes==head_bytes,"shared section placement differs");
  return {std::move(all),std::move(tail),std::move(head),shared_bytes};
}
struct Price {bool valid=false;std::uint64_t stored=0,base=0;std::uint32_t capability=3;std::vector<std::pair<std::size_t,StoreObjectInfo>> records;};
// Input: exact decoded native record and optionally its selected stored price.
// Output: independently decoded strongest supported outer cold payload price.
inline std::uint32_t outer_price(detail::StoreCodecEncoder& encoder,detail::StoreCodecDecoder& decoder,
    std::span<const std::byte> record,std::optional<std::uint32_t> previous={}) {
  auto verify_encoding=[&](const detail::EncodedStoreObject& encoded) {
    checked(std::ranges::equal(decoder.decode(encoded.codec,encoded.payload,static_cast<std::uint32_t>(record.size()),
      detail::store_codec_features(encoded.codec)),record),"section outer encoded frame drift");
    return static_cast<std::uint32_t>(encoded.payload.size());
  };
  auto stored=previous?*previous:verify_encoding(encoder.encode(record));
  if(stored>16){auto trial=encoder.try_cold_encoding(record,stored);checked(trial.evaluated,"section outer cold trial refused");if(trial.smaller)stored=verify_encoding(*trial.smaller);}
  return stored;
}
// Input: candidate materialized base and exact current group inventory.
// Output: minimum outer-protected price among the existing supported member
// methods, or no candidate if even one member cannot encode independently.
inline Price price_base(std::span<const std::byte> base,const Group& group,std::uint64_t base_id,std::size_t base_index,
    const std::vector<StoreObjectInfo>& rows,detail::StoreCodecEncoder& encoder,detail::StoreCodecDecoder& decoder) {
  if(base.empty())return {};
  checked(base.size()==extent,"section base width");
  Price price;auto base_row=rows[base_index];Bytes base_record(extent+8);std::memcpy(base_record.data(),"FLTXPA01",8);
  std::ranges::copy(base,base_record.begin()+8);base_row.stored_payload_bytes=outer_price(encoder,decoder,base_record);
  price.base=price.stored=base_row.stored_payload_bytes;price.records.emplace_back(base_index,base_row);
  detail::NativeGroupAnchorIndex anchors(base);
  for(const auto& m:group.members) {
    std::optional<StoreObjectInfo> best;std::uint32_t capability=3;
    auto consider=[&](std::optional<Bytes> frame,NativeGroupMethod method){
      if(!frame || frame->size()>=extent)return;
      checked(detail::decode_native_group_member(*frame,base,NativeGroupMethod::prefixed_zstd)==m.decoded,"section member independent decode drift");
      Bytes record(m.record.begin(),m.record.begin()+header);record.insert(record.end(),frame->begin(),frame->end());
      auto row=rows[m.index];row.logical_bytes=static_cast<std::uint32_t>(record.size());row.stored_payload_bytes=outer_price(encoder,decoder,record);
      if(!best || row.stored_payload_bytes<best->stored_payload_bytes) {
        best=row;capability=static_cast<std::uint32_t>(method)+2;
      }
    };
    auto bytes=std::span<const std::byte>(m.decoded);const auto generation=m.generation;
    visit_methods(bytes,base,base_id,generation,anchors,consider);
    if(!best)return {};
    price.capability=(std::max)(price.capability,capability);
    price.stored+=best->stored_payload_bytes;price.records.emplace_back(m.index,*best);
  }
  price.valid=true;return price;
}
inline void apply_price(std::vector<StoreObjectInfo>& rows,const Price& p) {for(const auto& [i,row]:p.records)rows[i]=row;}
inline const Price& minimum(const Price& first,const Price& other) {return other.valid && other.stored<first.stored?other:first;}
// Input: actual closed selected arm and mirrored geometry. Output: exact
// hypothetical protected group and complete image prices; no product writes.
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,std::uint32_t unit,unsigned target_id,std::string_view arm) {
  auto selected=ram(unit);(void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
  auto exact=NativeFilesystemSnapshot::open_image(selected,storage);verify(corpus,exact);
  auto store=PagedObjectStoreSnapshot::open(selected,{capacity});const auto rows=cold_stage::inventory(store);
  checked(store.rebuilt_size(rows)==store.info().physical_end,"section original image price");
  auto [groups,packed_members]=collect_groups(store,rows);
  auto original=rows,control=rows,tail=rows,head=rows,best=rows;
  detail::StoreCodecEncoder encoder(codec);detail::StoreCodecDecoder decoder;std::size_t count=0,packed=0,member_count=0,tail_wins=0,head_wins=0,any_wins=0,control_gain=0;
  std::uint64_t original_charge=0,control_charge=0,tail_charge=0,head_charge=0,best_charge=0;
  const auto start=std::clock();
  for(auto& [base_id,group]:groups) {
    if(group.packed){++packed;packed_members+=group.members.size();continue;}
    checked(!group.members.empty(),"empty shared group");
    auto found=std::ranges::find(rows,base_id,&StoreObjectInfo::id);checked(found!=rows.end(),"missing actual selected base");
    const auto base_index=static_cast<std::size_t>(found-rows.begin());auto base_record=store.read(base_id,extent+8);
    checked(base_record.size()==extent+8 && magic(base_record,"FLTXPA01"),"selected base frame");auto base=std::span<const std::byte>(base_record).subspan(8);
    Price actual;actual.valid=true;auto base_row=*found;base_row.stored_payload_bytes=outer_price(encoder,decoder,base_record,found->stored_payload_bytes);actual.base=actual.stored=base_row.stored_payload_bytes;actual.records.emplace_back(base_index,base_row);
    for(auto& member:group.members) {
      checked(member.generation==found->generation,"actual selected generation differs");
      member.decoded=detail::decode_native_group_member(std::span(member.record).subspan(header),base,NativeGroupMethod::prefixed_zstd);
      checked(member.decoded.size()==extent,"actual group decoded width");
      auto row=rows[member.index];row.stored_payload_bytes=outer_price(encoder,decoder,member.record,row.stored_payload_bytes);
      actual.stored+=row.stored_payload_bytes;actual.records.emplace_back(member.index,row);
    }
    const auto section=section_bases(group);
    const auto same=price_base(base,group,base_id,base_index,rows,encoder,decoder);
    const auto heuristic=price_base(section.all,group,base_id,base_index,rows,encoder,decoder);
    const auto t=price_base(section.tail,group,base_id,base_index,rows,encoder,decoder),h=price_base(section.head,group,base_id,base_index,rows,encoder,decoder);
    const auto& incumbent=minimum(minimum(actual,same),heuristic);
    const auto& tp=minimum(incumbent,t);const auto& hp=minimum(incumbent,h);const auto& chosen=minimum(tp,hp);
    apply_price(original,actual);apply_price(control,incumbent);apply_price(tail,tp);apply_price(head,hp);apply_price(best,chosen);
    ++count;member_count+=group.members.size();control_gain+=incumbent.stored<actual.stored;
    tail_wins+=tp.stored<incumbent.stored;head_wins+=hp.stored<incumbent.stored;any_wins+=chosen.stored<incumbent.stored;
    original_charge+=actual.stored;control_charge+=incumbent.stored;tail_charge+=tp.stored;head_charge+=hp.stored;best_charge+=chosen.stored;
    std::cout<<"section_group base="<<base_id<<" members="<<group.members.size()<<" shared_bytes="<<section.shared_bytes
      <<" original="<<actual.stored<<" same="<<(same.valid?same.stored:0)<<" heuristic="<<(heuristic.valid?heuristic.stored:0)
      <<" tail="<<(t.valid?t.stored:0)<<" head="<<(h.valid?h.stored:0)<<" control="<<incumbent.stored<<" best="<<chosen.stored
      <<" original_base="<<actual.base<<" control_base="<<incumbent.base<<" best_base="<<chosen.base<<" exact=1\n";
  }
  auto end=std::clock();checked(selected->durable_matches_live(),"section shadow changed selected backing");
  std::cout<<"section_profile arm="<<arm<<" unit="<<unit<<" groups="<<count<<" packed="<<packed<<" members="<<member_count<<" control_gains="<<control_gain
    <<" tail_wins="<<tail_wins<<" head_wins="<<head_wins<<" any_wins="<<any_wins<<" original_charge="<<original_charge<<" control_charge="<<control_charge
    <<" tail_charge="<<tail_charge<<" head_charge="<<head_charge<<" best_charge="<<best_charge<<" original_end="<<store.rebuilt_size(original)
    <<" control_end="<<store.rebuilt_size(control)<<" tail_end="<<store.rebuilt_size(tail)<<" head_end="<<store.rebuilt_size(head)<<" best_end="<<store.rebuilt_size(best)
    <<" selected_end="<<store.info().physical_end<<" packed_members="<<packed_members<<" exact=1\n";
  std::cout<<"section_cpu ticks="<<(end-start)<<" ticks_per_second="<<CLOCKS_PER_SEC<<'\n';
}
inline void profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","section placement isolation unit");
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto unit=geometry=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);
  const auto result=profile_selected(corpus,unit,inspect);
  std::cout<<"section_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace native_fixture::group_section_placement
