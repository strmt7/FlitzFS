#pragma once
#include "native_fs_fixture.hpp"
#include "../src/native_indexed_volume.hpp"
#include "../src/native_name_index.hpp"
#include "../src/native_group_codec.hpp"
#include "../src/record_digest.hpp"
#include <iostream>
#include <map>
#include <set>

namespace scale_layout_fixture {
using namespace flitzfs;
using namespace native_fixture;
inline std::string hex(const detail::Digest& digest) {
  constexpr std::string_view digits="0123456789abcdef";
  std::string out;
  out.reserve(64);
  for(auto b:digest) {
    const auto n=std::to_integer<unsigned>(b);
    out.push_back(digits[n>>4]);out.push_back(digits[n&15]);
  }
  return out;
}
inline void checked(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}

// Read only the actual independently verified compacted selection.
// Input: an owned mirrored backing, its verified native view, canonical full
// extent files and the selected-store physical limit. Output: exact per-record
// charges and non-additive family marginals on stdout; throws on disagreement.
// The diagnostic never contributes to maintenance provider counters.
template<class File>
void inspect(const std::shared_ptr<Ram>& backing,const NativeFilesystemSnapshot& snapshot,
    std::span<const File> files,std::uint64_t maximum) {
  const auto store=PagedObjectStoreSnapshot::open(backing,{maximum});
  const auto info=store.info();
  checked(info.mirrored_payloads && info.physical_end==backing->extent(),"layout is not complete mirrored image");
  const detail::NativeNameIndex names(store);
  std::vector<StoreObjectInfo> records;
  std::uint64_t cursor=0;
  for(;;) {
    const auto page=store.list_page(cursor,64);
    if(page.empty())break;
    checked(records.size()<=info.objects && page.size()<=info.objects-records.size(),"layout record census exceeds inventory");
    for(const auto& row:page){checked(row.id>cursor,"layout record census stalled");cursor=row.id;}
    records.insert(records.end(),page.begin(),page.end());
  }
  checked(records.size()==info.objects && store.rebuilt_size(records)==info.physical_end,
      "layout rebuilt charge differs");
  constexpr auto domain_mask=~(detail::kNativeIndexedInodeLimit-1);
  std::uint64_t data_bytes=0,metadata_bytes=0;
  auto no_data=records;
  for(std::size_t i=0;i<records.size();++i) {
    const auto charge=2ULL*records[i].stored_payload_bytes;
    if((records[i].id&domain_mask)==detail::kNativeIndexedDataObject) {
      data_bytes+=charge;no_data[i].stored_payload_bytes=0;
    }else metadata_bytes+=charge;
  }
  checked(data_bytes+metadata_bytes==info.stored_payload_bytes,"layout mirrored payload charge differs");
  std::cout<<"scale_layout image="<<info.physical_end<<" data_payload="<<data_bytes
      <<" metadata_payload="<<metadata_bytes<<" overhead="<<info.physical_end-info.stored_payload_bytes
      <<" data_marginal="<<info.physical_end-store.rebuilt_size(no_data)<<" objects="<<info.objects<<'\n';
  struct Base {
    std::uint32_t stored=0;
    std::uint64_t generation=0;
    std::string digest;
    int source_family=-1,source_member=-1;
    std::set<unsigned> families;
  };
  std::map<std::uint64_t,Base> bases;
  std::map<unsigned,std::set<std::uint64_t>> family_objects;
  for(const auto& file:files) {
    const auto inode=snapshot.stat(file.name).inode;
    const auto selected=names.find(detail::native_extent_key(inode,0));
    checked(selected.has_value(),"layout extent missing");
    const auto member=store.stat(*selected);
    checked(member.has_value(),"layout extent metadata missing");
    const auto frame=store.read(*selected,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    checked(frame.size()>=8,"layout extent frame short");
    const std::string_view magic(reinterpret_cast<const char*>(frame.data()),8);
    family_objects[file.family].insert(*selected);
    std::uint64_t base_id=0;
    unsigned method=0;
    if(magic=="FLTXPD01") {
      checked(frame.size()>detail::kIndexedExtentHeaderBytes,"group member frame short");
      const auto reference=detail::read_native_group_header(
          std::span(frame).subspan(detail::kIndexedExtentHeaderBytes),detail::NativeGroupMethod::prefixed_zstd);
      checked(reference.member_bytes==frame.size()-detail::kIndexedExtentHeaderBytes && reference.decoded_digest==detail::record_digest(file.bytes),
          "selected member digest or logical size differs");
      base_id=reference.base_id;method=static_cast<unsigned>(reference.method);
      auto [where,inserted]=bases.try_emplace(base_id);
      auto& base=where->second;
      if(inserted) {
        const auto row=store.stat(base_id);
        checked(row.has_value() && row->generation==reference.base_generation,"selected base binding changed");
        const auto bytes=store.read(base_id,kNativeExtentBytes+8);
        checked(bytes.size()==kNativeExtentBytes+8 &&
            std::string_view(reinterpret_cast<const char*>(bytes.data()),8)=="FLTXPA01","unexpected base record");
        const auto payload=std::span(bytes).subspan(8);
        const auto digest=detail::record_digest(payload);
        checked(digest==reference.base_digest,"selected base digest differs");
        base.stored=row->stored_payload_bytes;base.generation=row->generation;base.digest=hex(digest);
        for(const auto& original:files)if(std::ranges::equal(payload,original.bytes)) {
          base.source_family=static_cast<int>(original.family);base.source_member=static_cast<int>(original.member);break;
        }
      }else checked(base.digest==hex(reference.base_digest) && base.generation==reference.base_generation,
          "member bound a different base identity");
      base.families.insert(file.family);family_objects[file.family].insert(base_id);
    }else checked(magic=="FLTXPE01","unexpected packed/nonextent frame in full-extent diagnostic");
    std::cout<<"scale_member family="<<file.family<<" member="<<file.member<<" object="<<*selected
        <<" method="<<method<<" base="<<base_id<<" frame_bytes="<<member->logical_bytes<<" stored="<<member->stored_payload_bytes<<'\n';
  }
  for(const auto& [id,base]:bases) {
    std::cout<<"scale_base object="<<id<<" stored="<<base.stored<<" base_digest="<<base.digest
        <<" source_family="<<base.source_family<<" source_member="<<base.source_member
        <<" families="<<base.families.size()<<" family="<<*base.families.begin()<<'\n';
  }
  for(const auto& [family,ids]:family_objects) {
    auto without=records;std::uint64_t payload=0;
    for(auto& row:without)if(ids.contains(row.id)){payload+=2ULL*row.stored_payload_bytes;row.stored_payload_bytes=0;}
    std::cout<<"scale_family family="<<family<<" objects="<<ids.size()<<" mirrored_payload="<<payload
        <<" marginal="<<info.physical_end-store.rebuilt_size(without)<<'\n';
  }
}
} // namespace scale_layout_fixture
