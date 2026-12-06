#pragma once
#include "native_group_section_placement_fixture.hpp"
#include "native_read_trace_fixture.hpp"

namespace native_fixture::group_settled_prefix {
using namespace named_selection;
namespace section=native_fixture::group_section_placement;
using section::Bytes;
using detail::NativeGroupMethod;
constexpr auto header=detail::kIndexedExtentHeaderBytes;
constexpr std::uint32_t prefix_capability=8;
struct Replacement {
  StoreMutation mutation;
  std::size_t index;
  std::uint32_t stored;
};

// Read both selected images under the same exact changed-member requests.
// Open costs and byte comparisons remain outside the range counters.
inline void read_comparison(const NamedCorpusFixture& corpus,const std::shared_ptr<Ram>& before,
    const std::shared_ptr<Ram>& after,std::span<const Replacement> changes) {
  const auto known=NativeFilesystemSnapshot::open_image(before,storage);
  std::map<std::uint64_t,std::uint64_t> lengths;
  for(const auto& file:corpus.files())lengths.emplace(known.stat(file.path).inode,file.bytes);
  std::vector<NativeInodeReadRange> whole,short_ranges;
  for(const auto& change:changes) {
    const auto bytes=std::span(change.mutation.bytes);
    const auto inode=section::word(bytes,8),offset=section::word(bytes,16)*kNativeExtentBytes;
    const auto size=lengths.at(inode);
    checked(offset<size,"settled prefix read coordinate");
    const auto length=static_cast<std::uint32_t>((std::min)(size-offset,std::uint64_t(kNativeExtentBytes)));
    whole.push_back({inode,offset,length});
    const auto width=(std::min)(length,128U);
    for(unsigned i=0;i<8;++i)short_ranges.push_back({inode,offset+(length-width)*i/7,width});
  }
  for(const auto& [trace,ranges]:std::array<std::pair<std::string_view,std::span<const NativeInodeReadRange>>,2>{{
      {"whole",whole},{"short",short_ranges}}}) {
    std::vector<Bytes> reference;
    for(const std::string_view mode:{"direct","batch"})for(const auto& [arm,backing]:
        std::array<std::pair<std::string_view,std::shared_ptr<Ram>>,2>{{{"baseline",before},{"recoded",after}}}) {
      const auto snapshot=NativeFilesystemSnapshot::open_image(backing,storage);
      const auto opened=ReadTraceCounters::sample(*backing);const auto start=std::clock();
      std::vector<Bytes> results;
      if(mode=="batch")results=snapshot.read_inode_ranges(ranges);
      else for(const auto& r:ranges)results.push_back(snapshot.read_inode(r.inode,r.offset,r.bytes));
      const auto end=std::clock();const auto measured=ReadTraceCounters::sample(*backing)-opened;
      checked(!measured.writes && !measured.fences && results.size()==ranges.size(),"settled prefix read receipt");
      for(std::size_t i=0;i<ranges.size();++i)checked(results[i].size()==ranges[i].bytes,"settled prefix short read");
      if(reference.empty())reference=std::move(results);
      else checked(reference==results,"settled prefix read bytes differ");
      std::cout<<"settled_prefix_read arm="<<arm<<" mode="<<mode<<" trace="<<trace<<" requests="<<ranges.size()
        <<" read_bytes="<<measured.bytes<<" read_calls="<<measured.calls<<" ticks="<<end-start<<" ticks_per_second="
        <<CLOCKS_PER_SEC<<" exact=1\n";
    }
  }
}

struct Counts {std::size_t bases=0,packed=0,members=0,packed_members=0,trials=0;};
struct Proposal {
  Counts counts;
  std::vector<Replacement> changes;
  std::vector<StoreObjectInfo> predicted;
  detail::IndexedVolumeRoot root;
  Bytes root_bytes;
  std::uint32_t capability_before=0;
  std::uint64_t stored_saved=0;
  bool raises() const noexcept {return root.format!=capability_before;}
};
// Input: exact selected object inventory and source. Output: only checked,
// strictly shorter/lower foreground-price anchor-to-prefix replacements.
inline Proposal propose(const PagedObjectStoreSnapshot& store,const std::vector<StoreObjectInfo>& rows) {
  auto [groups,packed_members]=section::collect_groups(store,rows);
  const detail::IndexedVolumeView original(store,store.read(1));
  Proposal result;
  result.capability_before=original.root().format;
  auto& new_root=result.root;new_root=original.root();
  auto& changes=result.changes;auto& predicted=result.predicted;predicted=rows;
  detail::StoreCodecEncoder encoder(codec);detail::StoreCodecDecoder decoder;
  auto& [bases,packed,members,excluded,trials]=result.counts;
  excluded=packed_members;
  auto& stored_saved=result.stored_saved;
  for(const auto& [base_id,group]:groups) {
    if(group.packed){++packed;continue;}
    const auto base_info=store.stat(base_id);
    const auto record=store.read(base_id,kNativeExtentBytes+8);
    checked(base_info && record.size()==kNativeExtentBytes+8 && section::magic(record,"FLTXPA01"),"settled prefix base");
    const auto base=std::span(record).subspan(8);
    for(const auto& member:group.members) {
      ++members;
      const auto body=std::span(member.record).subspan(header);
      const auto old=detail::read_native_group_header(body,NativeGroupMethod::prefixed_zstd);
      if(old.method!=NativeGroupMethod::anchor_copies)continue;
      ++trials;
      checked(old.base_id==base_id && old.base_generation==base_info->generation,"settled prefix dependency");
      const auto decoded=detail::decode_native_group_member(body,base,NativeGroupMethod::prefixed_zstd);
      const auto prefix=detail::encode_native_group_prefix(decoded,base,base_id,old.base_generation,body.size());
      if(!prefix || prefix->size()>=body.size())continue;
      const auto next=detail::read_native_group_header(*prefix,NativeGroupMethod::prefixed_zstd);
      checked(next.method==NativeGroupMethod::prefixed_zstd && next.base_id==old.base_id &&
        next.base_generation==old.base_generation && next.base_digest==old.base_digest &&
        next.decoded_digest==old.decoded_digest && next.member_bytes<old.member_bytes &&
        detail::decode_native_group_member(*prefix,base,NativeGroupMethod::prefixed_zstd)==decoded,"settled prefix change");
      Bytes bytes(member.record.begin(),member.record.begin()+header);
      bytes.insert(bytes.end(),prefix->begin(),prefix->end());
      const auto outer=encoder.encode(std::span<const std::byte>(bytes));
      if(outer.payload.size()>=rows[member.index].stored_payload_bytes)continue;
      checked(decoder.decode(outer.codec,outer.payload,static_cast<std::uint32_t>(bytes.size()),
        detail::store_codec_features(outer.codec))==bytes,"settled prefix outer decode");
      auto& row=predicted[member.index];
      stored_saved+=row.stored_payload_bytes-outer.payload.size();
      row.stored_payload_bytes=static_cast<std::uint32_t>(outer.payload.size());
      row.logical_bytes=static_cast<std::uint32_t>(bytes.size());
      changes.push_back({{row.id,false,std::move(bytes)},member.index,row.stored_payload_bytes});
    }
  }
  if(!changes.empty())new_root.format=(std::max)(new_root.format,prefix_capability);
  bases=groups.size()-packed;
  auto& root_bytes=result.root_bytes;root_bytes=detail::rebind_indexed_volume_root(new_root,original.root().identity);
  if(result.raises()) {
    const auto outer=encoder.encode(root_bytes);
    auto& root=predicted.front();checked(root.id==1,"settled prefix root inventory");
    root.logical_bytes=static_cast<std::uint32_t>(root_bytes.size());
    root.stored_payload_bytes=static_cast<std::uint32_t>(outer.payload.size());
  }
  return result;
}

// Input: settled native snapshot and mirrored geometry. Output: a test-only
// private recoding and compact copy with all unrelated objects unchanged.
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,
    std::uint32_t unit,unsigned target_id,std::string_view arm) {
  auto selected=ram(unit);
  (void)NativeFilesystemWriter::compact(source,selected,id(target_id),codec);
  const auto baseline=NativeFilesystemSnapshot::open_image(selected,storage);
  verify(corpus,baseline);
  const auto store=PagedObjectStoreSnapshot::open(selected,{capacity});
  const auto rows=cold_stage::inventory(store);
  checked(store.rebuilt_size(rows)==store.info().physical_end,"settled prefix baseline price");
  const auto start=std::clock();
  const auto trial=propose(store,rows);
  const auto& [bases,packed,members,packed_members,trials]=trial.counts;
  const auto& changes=trial.changes;const auto& predicted=trial.predicted;
  const auto& new_root=trial.root;const auto& root_bytes=trial.root_bytes;
  const bool raises=trial.raises();
  const auto projected=store.rebuilt_size(predicted);
  const auto trial_end=std::clock();
  // Never mutate the original backing. A different private workspace takes
  // the diagnostic-only ordinary transaction; its final compact copy uses
  // the same identity as baseline on a third independent backing.
  std::uint64_t actual=store.info().physical_end,writes=0,fences=0;
  if(!changes.empty()) {
    auto workspace=ram(unit),target=ram(unit);
    (void)NativeFilesystemWriter::compact(baseline,workspace,id(4),codec);
    const auto frozen=PagedObjectStoreSnapshot::open(workspace,{capacity});
    std::map<std::uint64_t,std::size_t> changed;
    std::vector<StoreMutation> mutations;
    std::size_t input=0;
    for(std::size_t i=0;i<changes.size();++i) {
      const auto& change=changes[i];
      checked(changed.emplace(change.mutation.id,i).second,"duplicate settled prefix replacement");
      input+=change.mutation.bytes.size();
      mutations.push_back(change.mutation);
    }
    if(raises) {
      auto root=detail::rebind_indexed_volume_root(new_root,id(4));
      input+=root.size();mutations.push_back({1,false,std::move(root)});
    }
    checked(mutations.size()<=kStoreMaxObjects && input<=kStoreMaxTransactionBytes,"diagnostic transaction exceeds bound");
    std::uint64_t revision=0;
    {
      const auto before=workspace->write_bytes,old_fences=workspace->flushes;
      auto writer=PagedObjectStoreWriter::resume(workspace,id(4),frozen.info().generation,{capacity},codec);
      revision=writer.commit(mutations).checkpoint_generation;
      writes=workspace->write_bytes-before;fences=workspace->flushes-old_fences;
    }
    const auto updated=NativeFilesystemSnapshot::open_image(workspace,storage);
    verify(corpus,updated);
    (void)NativeFilesystemWriter::compact(updated,target,id(target_id),codec);
    const auto exact=NativeFilesystemSnapshot::open_image(target,storage);verify(corpus,exact);
    const auto final=PagedObjectStoreSnapshot::open(target,{capacity});
    const auto final_rows=cold_stage::inventory(final);
    const detail::IndexedVolumeView final_view(final,final.read(1));
    checked(final_view.root()==new_root && final.read(1)==root_bytes && final_rows.size()==rows.size(),
      "settled prefix final root or inventory");
    for(std::size_t i=0;i<rows.size();++i) {
      const auto& a=rows[i];const auto& b=final_rows[i];
      checked(a.id==b.id && b.logical_bytes==predicted[i].logical_bytes &&
        b.stored_payload_bytes==predicted[i].stored_payload_bytes,"settled prefix actual price mismatch");
      if(a.id==1 && raises)checked(b.generation==revision,"settled prefix root revision");
      else if(auto found=changed.find(a.id);found!=changed.end()) {
        const auto& c=changes[found->second];
        checked(c.index==i && b.generation==revision && final.read(b.id)==c.mutation.bytes,
          "settled prefix replacement revision or bytes");
      }else checked(a.generation==b.generation && store.read(a.id)==final.read(b.id),
        "settled prefix unrelated record changed");
    }
    checked(final.rebuilt_size(final_rows)==final.info().physical_end && final.info().physical_end==projected,
      "settled prefix complete price mismatch");
    actual=final.info().physical_end;
    read_comparison(corpus,selected,target,changes);
    checked(target->durable_matches_live() && workspace->durable_matches_live(),"settled prefix incomplete private durability");
  }
  verify(corpus,baseline);
  checked(selected->durable_matches_live(),"settled prefix source changed");
  const auto end=std::clock();
  std::cout<<"settled_prefix arm="<<arm<<" unit="<<unit<<" bases="<<bases<<" packed="<<packed
    <<" members="<<members<<" packed_members="<<packed_members<<" trials="<<trials<<" wins="<<changes.size()
    <<" stored_saved="<<trial.stored_saved<<" capability_before="<<trial.capability_before<<" capability_after="<<new_root.format
    <<" baseline="<<store.info().physical_end<<" predicted="<<projected<<" actual="<<actual<<" private_writes="<<writes
    <<" private_fences="<<fences<<" exact=1\n";
  std::cout<<"settled_prefix_cpu trial_ticks="<<(trial_end-start)<<" total_ticks="<<(end-start)
    <<" ticks_per_second="<<CLOCKS_PER_SEC<<'\n';
}
inline void profile(const std::filesystem::path& path,std::string_view geometry) {
  checked(geometry=="4096" || geometry=="65536","settled prefix isolation unit");
  if(!store_zstd_available()){std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto unit=geometry=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);const auto result=profile_selected(corpus,unit,inspect);
  std::cout<<"settled_prefix_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace native_fixture::group_settled_prefix
