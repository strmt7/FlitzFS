#include "native_indexed_volume.hpp"
#include "extent_size.hpp"
#include "indexed_names.hpp"
#include "native_lz4_read.hpp"
#include "native_group_codec.hpp"
#include "native_group_read.hpp"
#include "native_object_storage.hpp"
#include "store_codec.hpp"
#include "flitzfs/gpu_anchor_match.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <new>
#include <set>
#include <utility>

namespace flitzfs::detail {
namespace {
using Bytes=std::vector<std::byte>;
using Code=NativeFsErrorCode;
constexpr std::string_view root_magic="FLTXPV01",extent_magic="FLTXPE01";
constexpr std::string_view inode_page_magic="FLTXIP01";
constexpr std::size_t inode_page_slots=8;
constexpr std::size_t inode_page_header=8+2*inode_page_slots;
constexpr std::size_t indexed_inode_header_bytes=104;
constexpr std::size_t maximum_packed_inode_bytes=1024;
constexpr std::size_t maximum_inode_page_bytes=inode_page_header+inode_page_slots*maximum_packed_inode_bytes;
constexpr std::string_view member_magic="FLTXPD01",packed_member_magic="FLTXPD02",base_magic="FLTXPA01";
constexpr std::uint64_t namespace_object=1,inode_domain=1ULL<<63;
constexpr std::uint64_t lifetime_domain=2ULL<<61,retirement_domain=5ULL<<61;
constexpr std::uint64_t ordinal_mask=kNativeIndexedInodeLimit-1;
constexpr std::size_t original_root_size=96,lifetime_root_size=120,root_size=kIndexedVolumeRootMaximumBytes;
constexpr auto extent_header=kIndexedExtentHeaderBytes;
constexpr std::size_t base_size=8+kNativeExtentBytes;
constexpr std::size_t packed_slice_size=80;
constexpr std::uint32_t anchor_copy_capability=4,packed_xor_capability=5,modular_delta_capability=6,sparse_xor_capability=7;
constexpr std::uint32_t prefixed_zstd_capability=8,packed_slice_capability=9;
constexpr std::uint32_t directory_shape_feature=1U<<8;
constexpr std::uint32_t directory_backfill_complete_feature=1U<<9;
constexpr std::uint32_t inline_file_feature=1U<<10,packed_inode_feature=1U<<11;
constexpr std::uint32_t namespace_features=kIndexedOrdinalNames|directory_shape_feature|
    directory_backfill_complete_feature|inline_file_feature|packed_inode_feature;
constexpr NativeGroupMethod available_group_method(std::uint32_t capability) noexcept {
  if(capability>=prefixed_zstd_capability)return NativeGroupMethod::prefixed_zstd;
  if(capability>=sparse_xor_capability)return NativeGroupMethod::sparse_xor;
  if(capability>=modular_delta_capability)return NativeGroupMethod::modular_delta;
  if(capability>=packed_xor_capability)return NativeGroupMethod::packed_xor;
  if(capability>=anchor_copy_capability)return NativeGroupMethod::anchor_copies;
  return NativeGroupMethod::aligned_patches;
}
static_assert(kNativeIndexedDataObject==kNativeGroupBaseBit);
constexpr std::size_t maximum_inode_bytes=indexed_inode_header_bytes+kIndexedNameBytes+kNativeMaxSecurityBytes+
    (std::max)(kIndexedInlineFileBytes,
        kIndexedShapeHeaderBytes+kIndexedShapeBucketBytes*(kIndexedPathUnits+kIndexedPathDepth));

[[noreturn]] void fail(Code code,const char* message){throw NativeFsError(code,message);}
std::uint64_t add(std::uint64_t left,std::uint64_t right) {
  if(right>(std::numeric_limits<std::uint64_t>::max)()-left)fail(Code::corrupt,"indexed volume count overflow");
  return left+right;
}
void put(std::span<std::byte> bytes,std::size_t at,std::uint64_t value,unsigned width=8) {
  for(unsigned i=0;i<width;++i)bytes[at+i]=static_cast<std::byte>(value>>(8*i));
}
std::uint64_t get(std::span<const std::byte> bytes,std::size_t at,unsigned width=8) {
  std::uint64_t value=0;
  for(unsigned i=0;i<width;++i)value|=std::uint64_t(std::to_integer<unsigned char>(bytes[at+i]))<<(8*i);
  return value;
}
bool magic(std::span<const std::byte> bytes,std::string_view expected) noexcept {
  return bytes.size()>=expected.size() &&
      std::string_view(reinterpret_cast<const char*>(bytes.data()),expected.size())==expected;
}
void set_magic(std::span<std::byte> bytes,std::string_view value) {
  for(std::size_t i=0;i<value.size();++i)bytes[i]=static_cast<std::byte>(value[i]);
}
std::uint64_t domain(std::uint64_t id) noexcept {return id&~ordinal_mask;}
bool active_lifetime(IndexedLifetime state) noexcept {
  return state==IndexedLifetime::pending || state==IndexedLifetime::detached;
}
std::uint64_t marker_id(std::uint64_t id,IndexedLifetime state) noexcept {
  if(state==IndexedLifetime::linked)return 0;
  return (state==IndexedLifetime::retiring?retirement_domain:lifetime_domain)|id;
}
std::optional<Bytes> fetch(const PagedObjectStoreSnapshot& store,std::uint64_t id,std::size_t budget,
    std::optional<std::uint64_t> expected_generation={}) {
  try{return expected_generation?store.read_if_generation(id,*expected_generation,budget):
      store.read_if_present(id,budget);}
  catch(const std::bad_alloc&){throw;}
  catch(const std::exception&){fail(Code::storage_failure,"indexed object integrity or read failure");}
}
Bytes required(const PagedObjectStoreSnapshot& store,std::uint64_t id,std::size_t budget) {
  auto bytes=fetch(store,id,budget);
  if(!bytes)fail(Code::corrupt,"indexed object reference missing");
  return std::move(*bytes);
}
std::string name_key(std::string_view path,bool root=false) {
  return indexed_path_name(path,root).key;
}
std::uint64_t index_entries(const IndexedVolumeRoot& root) {
  return add(add(root.inodes-1-root.detached_inodes,root.extents),root.shared_members);
}
NativeIndexKind index_kind(const IndexedVolumeRoot& root) noexcept {
  return root.format>=3?NativeIndexKind::names_extents_and_references:NativeIndexKind::names_and_extents;
}
void validate_header_fields(const IndexedVolumeRoot& root) {
  if(root.directory_backfill_complete && !root.directory_shapes)
    fail(Code::corrupt,"completed indexed backfill lacks shape capability");
  if(root.inline_files && root.format<2)
    fail(Code::corrupt,"inline files require indexed lifetime support");
  if(root.packed_inodes && !root.inline_files)
    fail(Code::corrupt,"packed inodes require inline file support");
  if(root.identity==StoreIdentity{} || !root.sequence || root.next_inode<2 ||
      root.next_inode>kNativeIndexedInodeLimit || !root.next_extent ||
      root.next_extent>kNativeIndexedInodeLimit || (!root.workload.enabled && root.workload.committed_input_bytes))
    fail(Code::corrupt,"invalid indexed root identity or allocator");
  const auto non_root=root.inodes?root.inodes-1:0;
  if(root.format<1 || root.format>packed_slice_capability || root.name_profile>kIndexedOrdinalNames ||
      root.active_lifetimes>non_root ||
      root.retiring_inodes>non_root-root.active_lifetimes ||
      root.detached_inodes<root.retiring_inodes ||
      root.detached_inodes-root.retiring_inodes>root.active_lifetimes ||
      (root.format==1 && (root.active_lifetimes || root.detached_inodes || root.retiring_inodes)))
    fail(Code::corrupt,"invalid indexed lifetime counts");
  if(root.shared_members>root.extents || root.shared_bases>root.shared_members ||
      bool(root.shared_bases)!=bool(root.shared_members) ||
      (root.format<3 && (root.shared_bases || root.shared_members)))
    fail(Code::corrupt,"invalid indexed shared-base counts");
}
IndexedVolumeRoot decode_root(std::span<const std::byte> bytes) {
  if((bytes.size()!=original_root_size && bytes.size()!=lifetime_root_size && bytes.size()!=root_size) ||
      !magic(bytes,root_magic) ||
      get(bytes,12,4)>1 || get(bytes,88,4)!=kNativeExtentBytes || (get(bytes,92,4)&~std::uint64_t(namespace_features)))
    fail(Code::corrupt,"unsupported indexed native volume root");
  IndexedVolumeRoot root;
  root.format=static_cast<std::uint32_t>(get(bytes,8,4));
  const auto features=static_cast<std::uint32_t>(get(bytes,92,4));
  root.name_profile=features&kIndexedOrdinalNames;
  root.directory_shapes=(features&directory_shape_feature)!=0;
  root.directory_backfill_complete=(features&directory_backfill_complete_feature)!=0;
  root.inline_files=(features&inline_file_feature)!=0;
  root.packed_inodes=(features&packed_inode_feature)!=0;
  const auto expected_size=root.format==1?original_root_size:root.format==2?lifetime_root_size:root_size;
  if(root.format<1 || root.format>packed_slice_capability || bytes.size()!=expected_size)
    fail(Code::corrupt,"indexed native volume capability and length differ");
  if(root.format>=2) {
    root.active_lifetimes=get(bytes,96);root.detached_inodes=get(bytes,104);root.retiring_inodes=get(bytes,112);
  }
  if(root.format>=3) {root.shared_bases=get(bytes,120);root.shared_members=get(bytes,128);}
  std::copy_n(bytes.begin()+kIndexedVolumeIdentityOffset,16,root.identity.begin());
  root.sequence=get(bytes,16);root.next_inode=get(bytes,24);root.next_extent=get(bytes,32);
  root.inodes=get(bytes,40);root.extents=get(bytes,48);root.charged_extents=get(bytes,56);
  root.workload={get(bytes,12,4)==1,get(bytes,64)};
  return root;
}
Bytes encode_root(const IndexedVolumeRoot& root) {
  Bytes bytes(root.format==1?original_root_size:root.format==2?lifetime_root_size:root_size);
  set_magic(bytes,root_magic);put(bytes,8,root.format,4);put(bytes,12,root.workload.enabled,4);
  if(root.format>=2) {
    put(bytes,96,root.active_lifetimes);put(bytes,104,root.detached_inodes);put(bytes,112,root.retiring_inodes);
  }
  if(root.format>=3) {put(bytes,120,root.shared_bases);put(bytes,128,root.shared_members);}
  put(bytes,16,root.sequence);put(bytes,24,root.next_inode);put(bytes,32,root.next_extent);
  put(bytes,40,root.inodes);put(bytes,48,root.extents);put(bytes,56,root.charged_extents);
  put(bytes,64,root.workload.committed_input_bytes);
  std::copy(root.identity.begin(),root.identity.end(),bytes.begin()+kIndexedVolumeIdentityOffset);
  const auto features=root.name_profile|(root.directory_shapes?directory_shape_feature:0)|
      (root.directory_backfill_complete?directory_backfill_complete_feature:0)|
      (root.inline_files?inline_file_feature:0)|
      (root.packed_inodes?packed_inode_feature:0);
  put(bytes,88,kNativeExtentBytes,4);put(bytes,92,features,4);
  return bytes;
}
IndexedInodeFrame decode_inode_frame_with_lifetime(const PagedObjectStoreSnapshot& store,const IndexedVolumeRoot& root,
    std::uint64_t id,std::span<const std::byte> bytes) {
  if(bytes.size()>maximum_inode_bytes)fail(Code::corrupt,"indexed inode frame exceeds its bound");
  auto frame=decode_indexed_inode_frame(bytes,id,root);
  auto& inode=frame.inode;
  if(inode.lifetime!=IndexedLifetime::linked) {
    const auto active=fetch(store,lifetime_domain|id,1);
    const auto retirement=fetch(store,retirement_domain|id,1);
    if(active && retirement)fail(Code::corrupt,"indexed inode has two lifetime markers");
    if(active && *active==Bytes{static_cast<std::byte>(inode.lifetime)})return frame;
    if(!active && inode.lifetime==IndexedLifetime::detached &&
        retirement && *retirement==Bytes{static_cast<std::byte>(IndexedLifetime::retiring)}) {
      inode.lifetime=IndexedLifetime::retiring;
      return frame;
    }
    fail(Code::corrupt,"indexed inode and lifetime marker disagree");
  }
  return frame;
}
IndexedInodeInput decode_inode_with_lifetime(const PagedObjectStoreSnapshot& store,const IndexedVolumeRoot& root,
    std::uint64_t id,std::span<const std::byte> bytes) {
  return decode_inode_frame_with_lifetime(store,root,id,bytes).materialize();
}
std::uint64_t inode_page_object(std::uint64_t inode) noexcept {
  return kIndexedInodePageObject|(inode/inode_page_slots+1);
}
std::uint64_t first_page_inode(const IndexedVolumeRoot& root,std::uint64_t object) {
  const auto page=object&ordinal_mask;
  if(!root.packed_inodes || domain(object)!=kIndexedInodePageObject || !page ||
      page-1>(root.next_inode-1)/inode_page_slots)
    fail(Code::corrupt,"invalid indexed inode page identity");
  return (page-1)*inode_page_slots;
}
bool packable_inode(const IndexedInodeInput& inode,std::size_t encoded_bytes) noexcept {
  return !inode.directory && inode.lifetime==IndexedLifetime::linked &&
      inode.size<=kIndexedInlineFileBytes && encoded_bytes<=maximum_packed_inode_bytes;
}
using InodePageRows=std::array<std::span<const std::byte>,inode_page_slots>;
InodePageRows inode_page_rows(
    const IndexedVolumeRoot& root,std::uint64_t object,std::span<const std::byte> bytes) {
  const auto first=first_page_inode(root,object);
  if(bytes.size()<inode_page_header || bytes.size()>maximum_inode_page_bytes || !magic(bytes,inode_page_magic))
    fail(Code::corrupt,"invalid indexed inode page frame");
  InodePageRows rows{};
  auto offset=inode_page_header;
  for(std::size_t i=0;i<rows.size();++i) {
    const auto length=get(bytes,8+2*i,2);
    if(!length)continue;
    if(length>maximum_packed_inode_bytes || length>bytes.size()-offset || first+i<=1 || first+i>=root.next_inode)
      fail(Code::corrupt,"invalid indexed inode page row");
    rows[i]=bytes.subspan(offset,static_cast<std::size_t>(length));
    offset+=static_cast<std::size_t>(length);
  }
  if(offset==inode_page_header || offset!=bytes.size())
    fail(Code::corrupt,"indexed inode page length differs from its rows");
  return rows;
}
IndexedInodeFrame decode_packed_inode_frame(const IndexedVolumeRoot& root,std::uint64_t id,
    std::span<const std::byte> row) {
  auto frame=decode_indexed_inode_frame(row,id,root);
  if(!packable_inode(frame.inode,row.size()))fail(Code::corrupt,"ineligible packed indexed inode");
  return frame;
}
IndexedInodeInput decode_packed_inode(const IndexedVolumeRoot& root,std::uint64_t id,
    std::span<const std::byte> row) {
  return decode_packed_inode_frame(root,id,row).materialize();
}
std::span<const std::byte> packed_inode_row(const IndexedVolumeRoot& root,std::uint64_t id,
    const std::optional<Bytes>& bytes) {
  if(!bytes)return {};
  return inode_page_rows(root,inode_page_object(id),*bytes)[id%inode_page_slots];
}
std::optional<IndexedInodeInput> inode_from_page(const IndexedVolumeRoot& root,std::uint64_t id,
    const std::optional<Bytes>& bytes) {
  const auto row=packed_inode_row(root,id,bytes);
  if(row.empty())return {};
  return decode_packed_inode(root,id,row);
}
template<class ReadPacked>
IndexedInodeInput load_inode(const PagedObjectStoreSnapshot& store,const IndexedVolumeRoot& root,std::uint64_t id,
    bool directory_expected,const ReadPacked& read_packed) {
  if(!id || id>=root.next_inode)fail(Code::not_found,"indexed inode is outside the namespace");
  const auto standalone=[&]() ->std::optional<IndexedInodeInput> {
    const auto bytes=fetch(store,inode_domain|id,maximum_inode_bytes);
    if(!bytes)return {};
    return decode_inode_with_lifetime(store,root,id,*bytes);
  };
  if(!root.packed_inodes || id==1) {
    auto inode=standalone();
    if(!inode)fail(Code::not_found,"indexed inode does not exist");
    return std::move(*inode);
  }
  // Path parents normally use standalone records. Still check a packed
  // leaf in that position so a valid file ancestor yields not_directory.
  if(directory_expected) {
    auto inode=standalone();
    if(inode)return std::move(*inode);
  }
  auto inode=read_packed();
  if(!inode && !directory_expected)inode=standalone();
  if(!inode)fail(Code::not_found,"indexed inode does not exist");
  return std::move(*inode);
}
IndexedInodeInput load_inode(const PagedObjectStoreSnapshot& store,const IndexedVolumeRoot& root,std::uint64_t id,
    bool directory_expected=false) {
  return load_inode(store,root,id,directory_expected,[&]{
    return inode_from_page(root,id,fetch(store,inode_page_object(id),maximum_inode_page_bytes));
  });
}
Bytes encode_inode_page(const InodePageRows& rows) {
  std::size_t size=inode_page_header;
  for(const auto& row:rows)size+=row.size();
  if(size==inode_page_header)return {};
  Bytes frame(size);
  set_magic(frame,inode_page_magic);
  auto output=frame.begin()+inode_page_header;
  for(std::size_t i=0;i<rows.size();++i) {
    const auto& row=rows[i];
    put(frame,8+2*i,row.size(),2);
    output=std::copy(row.begin(),row.end(),output);
  }
  return frame;
}
// Inode edits arrive in ID order. Unchanged rows view the checked source page
// until its replacement is encoded with the ordinary namespace edits.
class IndexedInodeUpdates {
 public:
  IndexedInodeUpdates(const PagedObjectStoreSnapshot& store,const IndexedVolumeRoot& before,
      const IndexedVolumeRoot& next,std::vector<StoreMutation>& records) noexcept:
      store_(store),before_(before),next_(next),records_(records) {}
  IndexedInodeUpdates(const IndexedInodeUpdates&)=delete;
  IndexedInodeUpdates& operator=(const IndexedInodeUpdates&)=delete;

  void stage(std::uint64_t id,const IndexedInodeInput* value,bool existed) {
    if(!value && !existed)return;
    auto frame=value?encode_indexed_inode(*value,next_):Bytes{};
    const bool pack=value && packable_inode(*value,frame.size());
    if(!next_.packed_inodes || id==1 || (!existed && !pack)) {
      records_.push_back({inode_domain|id,!value,std::move(frame)});
      return;
    }

    open_page(inode_page_object(id));
    const auto slot=id%inode_page_slots;
    const bool was_packed=!rows_[slot].empty();
    if(was_packed && !existed)fail(Code::corrupt,"new indexed inode already occupies a page slot");
    if(pack) {
      if(existed && !was_packed)records_.push_back({inode_domain|id,true,{}});
      set_row(slot,std::move(frame));
      return;
    }
    if(was_packed)set_row(slot,{});
    if(value || !was_packed)records_.push_back({inode_domain|id,!value,std::move(frame)});
  }

  void pack_standalone(std::uint64_t id,Bytes frame) {
    open_page(inode_page_object(id));
    const auto slot=id%inode_page_slots;
    if(!rows_[slot].empty())fail(Code::corrupt,"indexed inode already occupies a page slot");
    records_.push_back({inode_domain|id,true,{}});
    set_row(slot,std::move(frame));
  }

  void flush_page() {
    if(!dirty_)return;
    auto frame=encode_inode_page(rows_);
    records_.push_back({page_,frame.empty(),std::move(frame)});
    dirty_=false;
  }

 private:
  void set_row(std::size_t slot,Bytes frame) noexcept {
    changed_rows_[slot]=std::move(frame);
    rows_[slot]=changed_rows_[slot];
    dirty_=true;
  }

  void open_page(std::uint64_t id) {
    if(page_==id)return;
    flush_page();
    page_=id;
    rows_={};
    changed_rows_={};
    source_page_.reset();
    source_page_=fetch(store_,id,maximum_inode_page_bytes);
    if(source_page_)rows_=inode_page_rows(before_,id,*source_page_);
  }

  const PagedObjectStoreSnapshot& store_;
  const IndexedVolumeRoot& before_;
  const IndexedVolumeRoot& next_;
  std::vector<StoreMutation>& records_;
  std::optional<Bytes> source_page_;
  std::array<Bytes,inode_page_slots> changed_rows_;
  InodePageRows rows_{};
  std::uint64_t page_=0;
  bool dirty_=false;
};
struct IndexedExtentOwner {
  explicit IndexedExtentOwner(const IndexedInodeInput& entry) noexcept:
      inode(entry.inode),size(entry.size),directory(entry.directory),
      has_inline_data(!entry.inline_data.empty()),has_allocation(entry.allocation.has_value()) {}
  std::uint64_t inode,size;
  bool directory,has_inline_data,has_allocation;
};
std::uint64_t extent_begin(const IndexedExtentOwner& inode,std::uint64_t block) {
  if(inode.directory || !inode.size || block>(inode.size-1)/kNativeExtentBytes)
    fail(Code::corrupt,"indexed extent outside its file");
  return block*kNativeExtentBytes;
}
void validate_payload(const IndexedExtentOwner& inode,std::uint64_t block,std::span<const std::byte> payload) {
  if(inode.has_inline_data)fail(Code::corrupt,"inline inode has an external extent");
  const auto begin=extent_begin(inode,block);
  if(payload.empty() || payload.size()>kNativeExtentBytes || payload.size()>inode.size-begin ||
      payload.back()==std::byte{0})
    fail(Code::corrupt,"invalid indexed extent bytes");
}
Bytes encode_extent(const IndexedInodeInput& inode,const IndexedExtentInput& extent) {
  validate_payload(IndexedExtentOwner(inode),extent.block,extent.bytes);
  Bytes bytes(extent_header+extent.bytes.size());
  set_magic(bytes,extent_magic);put(bytes,8,inode.inode);put(bytes,16,extent.block);
  std::copy(extent.bytes.begin(),extent.bytes.end(),bytes.begin()+extent_header);
  return bytes;
}
std::span<const std::byte> unique_extent_candidate(std::span<const NativeLz4ExtentCandidate> candidates,
    std::uint64_t block) noexcept {
  const NativeLz4ExtentCandidate* found=nullptr;
  for(const auto& candidate:candidates)if(candidate.extent_index==block) {
    if(found)return {};
    found=&candidate;
  }
  return found?found->payload:std::span<const std::byte>{};
}
void apply_extent_candidate(StoreMutation& mutation,std::span<const std::byte> candidate) {
  if(candidate.empty() || candidate.size()>=mutation.bytes.size()-extent_header || !store_lz4_available())return;
  try {
    mutation.lz4_candidate.assign(candidate.begin(),candidate.end());
    mutation.lz4_literal_prefix_bytes=extent_header;
  }catch(const std::bad_alloc&) {
    // Optional acceleration leaves the authoritative CPU frame available.
  }
}
struct DecodedIndexedExtent {
  Bytes data;
  std::size_t payload_offset=0;
  std::uint64_t base=0,reusable_anchor_generation=0;
  bool packed_slice=false,tiled_group=false;
  std::uint64_t base_generation=0;
  std::span<const std::byte> payload() const {return std::span(data).subspan(payload_offset);}
};
void verify_base_frame(const Bytes& bytes) {
  if(bytes.size()!=base_size || !magic(bytes,base_magic))
    fail(Code::corrupt,"invalid indexed shared base");
}
struct IndexedPackedSlice {
  std::uint64_t base,generation;
  std::size_t offset,length;
};
IndexedPackedSlice read_packed_slice(std::span<const std::byte> frame) {
  if(frame.size()!=packed_slice_size)fail(Code::corrupt,"indexed packed slice field length");
  const IndexedPackedSlice slice{get(frame,24),get(frame,32),
      static_cast<std::size_t>(get(frame,40,4)),static_cast<std::size_t>(get(frame,44,4))};
  if(slice.base<=kNativeIndexedDataObject || domain(slice.base)!=kNativeIndexedDataObject || !slice.generation ||
      !slice.length || slice.offset>=kNativeExtentBytes || slice.length>kNativeExtentBytes-slice.offset)
    fail(Code::corrupt,"indexed packed slice identity or range");
  return slice;
}
std::span<const std::byte> checked_packed_payload(std::span<const std::byte> frame,
    const IndexedPackedSlice& slice,std::span<const std::byte> base) {
  const auto data=base.subspan(slice.offset,slice.length);
  if(!std::ranges::equal(record_digest(data),frame.subspan(48)))
    fail(Code::corrupt,"indexed packed slice digest differs");
  return data;
}
Bytes make_packed_slice(NativeExtentSelection extent,std::size_t offset,
    std::span<const std::byte> expected,std::span<const std::byte> base) {
  Bytes record(packed_slice_size);
  set_magic(record,packed_member_magic);
  put(record,8,extent.inode);
  put(record,16,extent.extent_index);
  put(record,24,kNativeGroupBaseBit+1);
  put(record,32,1);
  put(record,40,offset,4);
  put(record,44,expected.size(),4);
  const auto digest=record_digest(expected);
  std::copy(digest.begin(),digest.end(),record.begin()+48);
  const auto slice=read_packed_slice(record);
  if(!std::ranges::equal(checked_packed_payload(record,slice,base),expected))
    fail(Code::corrupt,"indexed packed slice private CPU comparison failed");
  return record;
}
DecodedIndexedExtent decode_extent(const PagedObjectStoreSnapshot& source,const NativeNameIndex& index,
    const IndexedVolumeRoot& root,std::uint64_t object,Bytes bytes,const IndexedExtentOwner& inode,
    std::uint64_t block,bool compare_anchor=false,IndexedSharedBaseRead* cached_base=nullptr,
    IndexedSharedBaseCache* retained=nullptr) {
  if(bytes.size()<=extent_header || get(bytes,8)!=inode.inode || get(bytes,16)!=block)
    fail(Code::corrupt,"indexed extent owner or logical offset mismatch");
  if(magic(bytes,extent_magic)) {
    validate_payload(inode,block,std::span(bytes).subspan(extent_header));
    return {std::move(bytes),extent_header,0};
  }
  const bool packed=magic(bytes,packed_member_magic);
  if(packed?root.format<packed_slice_capability:root.format<3 || !magic(bytes,member_magic))
    fail(Code::corrupt,"unsupported indexed extent frame");
  const auto member=std::span<const std::byte>(bytes).subspan(extent_header);
  try {
    const auto maximum_method=available_group_method(root.format);
    std::optional<IndexedPackedSlice> slice;
    if(packed)slice=read_packed_slice(bytes);
    const auto reference=slice?NativeGroupReference{slice->base,slice->generation}:read_native_group_header(member,maximum_method);
    if(reference.base_id==object || (reference.base_id&ordinal_mask)>=root.next_extent ||
        index.find(native_group_reference_key(reference.base_id,object))!=object)
      fail(Code::corrupt,"indexed shared-base backreference is missing");
    IndexedSharedBaseRead local_base;
    auto& scratch=cached_base?*cached_base:local_base;
    const auto* anchor=retained?retained->find(reference.base_id,reference.base_generation):nullptr;
    if(!anchor) {
      if(scratch.object!=reference.base_id || scratch.generation!=reference.base_generation) {
        auto frame=fetch(source,reference.base_id,base_size,reference.base_generation);
        if(!frame)fail(Code::corrupt,"indexed shared-base generation mismatch");
        verify_base_frame(*frame);
        scratch={reference.base_id,reference.base_generation,NativeGroupBase(std::move(*frame),base_magic.size())};
      }
      anchor=&scratch;
    }
    if(!anchor->base)fail(Code::corrupt,"indexed shared-base frame missing");
    if(slice) {
      const auto anchor_payload=anchor->base->payload();
      if(anchor_payload.size()!=kNativeExtentBytes)fail(Code::corrupt,"indexed shared-base size differs");
      const auto data=checked_packed_payload(bytes,*slice,anchor_payload);
      validate_payload(inode,block,data);
      Bytes decoded(data.begin(),data.end());
      if(retained && anchor==&scratch)retained->remember(scratch);
      return {std::move(decoded),0,reference.base_id,0,true,false,reference.base_generation};
    }
    auto decoded=decode_native_group_member(member,*anchor->base,maximum_method);
    const auto reusable=compare_anchor && std::ranges::equal(decoded,anchor->base->payload())?anchor->generation:0;
    decoded.resize(trimmed_extent_size(decoded));
    validate_payload(inode,block,decoded);
    if(retained && anchor==&scratch)retained->remember(scratch);
    return {std::move(decoded),0,reference.base_id,reusable,false,native_group_tiled(reference.method),
        reference.base_generation};
  }catch(const std::bad_alloc&){throw;}
  catch(const NativeFsError&){throw;}
  catch(const std::exception&){fail(Code::corrupt,"indexed shared-base proof failed");}
}
Bytes full_extent(DecodedIndexedExtent extent) {
  auto bytes=std::move(extent.data);
  bytes.erase(bytes.begin(),bytes.begin()+static_cast<std::ptrdiff_t>(extent.payload_offset));
  bytes.resize(kNativeExtentBytes);
  return bytes;
}
using RetiredGroupReferences=std::map<std::uint64_t,std::uint64_t>;

void retire_group_reference(std::uint64_t base,std::uint64_t member,IndexedVolumeRoot& root,
    RetiredGroupReferences& retired,std::vector<NativeNameEdit>& edits) {
  if(!root.shared_members)fail(Code::corrupt,"missing indexed shared member count");
  edits.push_back({native_group_reference_key(base,member),member,{}});
  ++retired[base];
  --root.shared_members;
}
void remove_unreferenced_bases(const NativeNameIndex& index,const RetiredGroupReferences& retired,
    IndexedVolumeRoot& root,std::vector<StoreMutation>& records) {
  for(const auto& [base,removed]:retired) {
    const auto count=index.group_reference_count(base);
    if(count<removed)fail(Code::corrupt,"indexed group reference count underflow");
    if(count==removed) {
      if(!root.shared_bases)fail(Code::corrupt,"missing indexed shared base count");
      records.push_back({base,true,{}});
      --root.shared_bases;
    }
  }
}

NativeFileInfo file_info(const IndexedInodeInput& inode,std::string path) {
  return {inode.inode,inode.parent,inode.size,inode.born,inode.modified,inode.directory,std::move(path)};
}
std::uint64_t reserved_extents(const IndexedInodeInput& inode) {
  return inode.allocation && *inode.allocation ? 1+(*inode.allocation-1)/kNativeExtentBytes : 0;
}
std::uint64_t inode_charge(const IndexedInodeInput& inode,bool has_inline_data) {
  return inode.allocation?reserved_extents(inode):has_inline_data;
}
std::uint64_t inode_charge(const IndexedInodeInput& inode) {
  return inode_charge(inode,!inode.inline_data.empty());
}
} // namespace


namespace {

void subtract(std::uint64_t& count,std::uint64_t removed=1) {
  if(removed>count)fail(Code::corrupt,"indexed volume count underflow");
  count-=removed;
}

// Leave record slots for adjacent index pages, the checked inode and roots.
// This limits one retirement transaction, independent of total file size.
constexpr std::size_t retirement_quantum=kStoreMaxObjects/4;

IndexedPathBound child_path_bound(std::size_t name_units,IndexedPathBound suffix) {
  const auto units=name_units+(suffix.units?1+suffix.units:0);
  const auto components=1+suffix.components;
  if(!units || units>kIndexedPathUnits || components>static_cast<int>(kIndexedPathDepth))
    fail(Code::corrupt,"indexed child exceeds directory shape bounds");
  return {static_cast<std::uint16_t>(units),static_cast<std::uint16_t>(components)};
}

std::optional<IndexedPathBound> child_path_bound(const IndexedInodeInput& inode) {
  if(inode.directory && !inode.shape)return {};
  return child_path_bound(indexed_utf16_length(inode.name),inode.shape?inode.shape->bound():IndexedPathBound{});
}

class IndexedVolumeTransaction final {
 public:
  IndexedVolumeTransaction(const PagedObjectStoreSnapshot& source,const IndexedVolumeRoot& expected,
      IndexedContentWatch watched)
      :source_(source),before_(expected),next_(expected),index_(source),watched_(watched) {
    if(decode_root(required(source_,namespace_object,root_size))!=before_ ||
        index_.kind()!=index_kind(before_) || index_.size()!=index_entries(before_))
      fail(Code::corrupt,"indexed transaction source changed");
    if(next_.sequence==(std::numeric_limits<std::uint64_t>::max)())
      fail(Code::limit,"indexed sequence exhausted");
    ++next_.sequence;
  }

  void apply_paths(std::span<const NativeFileMutation> operations) {
    if(operations.size()<2) {
      if(!operations.empty())apply(operations.front());
      return;
    }
    // Reuse checked pages and ancestors from this transaction's immutable source.
    const auto checked_names=index_.scoped_audit();
    checked_ancestors_.emplace();
    capture_reversions_=true;
    for(const auto& op:operations)apply(op);
    capture_reversions_=false;
    checked_ancestors_.reset();
  }

  void apply(const NativeFileMutation& op) {
    auto path=indexed_path_name(op.path);
    const auto write=op.operation==NativeFileOperation::write;
    const auto truncate=op.operation==NativeFileOperation::truncate;
    const auto rename=op.operation==NativeFileOperation::rename;
    if((!write && (op.offset || !op.data.empty())) || (!truncate && op.size) ||
        (!rename && (!op.target.empty() || op.replace)))
      fail(Code::invalid_operation,"unused indexed mutation fields");
    switch(op.operation) {
      case NativeFileOperation::create_file:
      case NativeFileOperation::create_directory:
        create(op.path,std::move(path),op.operation==NativeFileOperation::create_directory);
        return;
      case NativeFileOperation::write: write_file(resolve(path.key),op.offset,op.data);return;
      case NativeFileOperation::truncate: truncate_file(resolve(path.key),op.size);return;
      case NativeFileOperation::rename: move(resolve(path.key),op,path.utf16_units);return;
      case NativeFileOperation::remove: {
        const auto n=resolve(path.key);
        if(n.lifetime==IndexedLifetime::pending)
          fail(Code::invalid_operation,"indexed removal needs the pending inode's lifetime transaction");
        discard(n);
        return;
      }
    }
    fail(Code::invalid_operation,"unknown indexed mutation");
  }

  void apply(const NativeBasicMutation& op) {
    const auto n=metadata_inode(op.inode,op.created_ordinal);
    if(bool(op.value.attributes&0x10U)!=n.directory)
      fail(Code::invalid_operation,"indexed basic metadata type mismatch");
    if(n.basic!=op.value)edit(n).basic=op.value;
  }

  void apply(const NativeSecurityMutation& op) {
    const auto n=metadata_inode(op.inode,op.created_ordinal);
    if(n.security!=op.value)edit(n).security=op.value;
  }

  NativeInodeStorageMutationCommit write_inode(PagedObjectStoreWriter& writer,IndexedVolumeRoot& current,
      std::uint64_t id,std::uint64_t offset,std::span<const std::byte> bytes,NativeInodeWriteOptions options,
      const NativeAutomaticMetadata& effect,std::span<const NativeLz4ExtentCandidate> candidates) {
    const auto inode=data_inode(id);
    NativeInodeStorageMutationCommit result;
    result.offset=options.append?inode.size:offset;
    auto count=bytes.size();
    if(options.constrained) {
      const auto remaining=result.offset>=inode.size?0:inode.size-result.offset;
      count=static_cast<std::size_t>((std::min)(std::uint64_t(count),remaining));
    }
    // The opt-in owns one immutable format-3 group candidate, never new
    // grouping, growth, packed slices, append/constrained or advice routes.
    const auto within=result.offset%kNativeExtentBytes;
    if(options.experimental_retain_grouped_overwrite && !options.append && !options.constrained &&
        before_.format==3 && inode.lifetime==IndexedLifetime::linked && candidates.empty() &&
        count && count<=4096 && count<=kNativeExtentBytes-within && result.offset<inode.size &&
        inode.size-(result.offset-within)>=kNativeExtentBytes &&
        NativeNameIndex::raw_retention_available(writer,source_))
      retain_coordinate_=std::pair{id,result.offset/kNativeExtentBytes};
    write_file(inode,result.offset,bytes.first(count));
    if(count)apply_automatic(inode,effect);
    result.bytes=static_cast<std::uint32_t>(count);
    result.state=staged_allocation(inode);
    result.transaction=finish(writer,current,id,candidates);
    return result;
  }

  NativeInodeStorageMutationCommit truncate_inode(PagedObjectStoreWriter& writer,IndexedVolumeRoot& current,
      std::uint64_t id,std::uint64_t size,const NativeAutomaticMetadata& effect) {
    const auto inode=data_inode(id);
    truncate_file(inode,size);
    apply_automatic(inode,effect);
    NativeInodeStorageMutationCommit result;
    result.state=staged_allocation(inode);
    result.transaction=finish(writer,current);
    return result;
  }

  void set_delete(std::uint64_t id,bool requested) {
    require_lifetimes();
    const auto n=node(id);
    if(id==1 || indexed_detached(n.lifetime))
      fail(Code::invalid_operation,"indexed delete intent requires a linked non-root inode");
    const auto phase=requested?IndexedLifetime::pending:IndexedLifetime::linked;
    if(n.lifetime==phase)return;
    if(requested)require_empty_directory(n);
    edit(id).lifetime=phase;
  }

  void unlink(std::uint64_t id) {
    require_lifetimes();
    const auto n=node(id);
    if(n.lifetime==IndexedLifetime::detached)return;
    if(n.lifetime!=IndexedLifetime::pending)
      fail(Code::invalid_operation,"indexed unlink requires durable delete intent");
    require_empty_directory(n);
    detach(n,IndexedLifetime::detached);
  }

  void retire(std::uint64_t id) {
    require_lifetimes();
    const auto n=node(id);
    if(n.lifetime!=IndexedLifetime::detached)
      fail(Code::invalid_operation,"indexed retirement requires a detached inode");
    discard(n);
  }

  void finish_context(std::uint64_t id) {
    const auto n=node(id);
    if(!active_lifetime(n.lifetime))fail(Code::corrupt,"indexed lifetime record has no active owner");
    discard(n);
  }

  void reclaim(std::uint64_t id) {
    const auto n=node(id,InodeUse::allow_retiring);
    if(n.lifetime!=IndexedLifetime::retiring)
      fail(Code::corrupt,"indexed retirement record has no retired owner");
    (void)edit(id);
    const auto parent=native_extent_key(id,0).parent;
    const auto page=index_.list(parent,{},retirement_quantum+1);
    for(std::size_t i=0;i<(std::min)(retirement_quantum,page.size());++i) {
      const auto& row=page[i];
      clear_enumerated_extent(id,row);
    }
    if(page.size()<=retirement_quantum)nodes_.at(id).value.reset();
  }

  void reserve(std::uint64_t id,std::uint64_t bytes) {
    const auto n=data_inode(id);
    if(bytes%kNativeAllocationUnit)
      fail(Code::invalid_operation,"indexed reservation is not allocation-unit aligned");
    if(bytes<n.size)truncate_file(n,bytes);
    if(n.allocation!=bytes)edit(id).allocation=bytes;
  }

  void overwrite(std::uint64_t id,const NativeOverwriteMetadata& effect) {
    const auto n=data_inode(id);
    if(n.lifetime!=IndexedLifetime::linked || !n.basic)
      fail(Code::invalid_operation,"indexed overwrite needs a live file with basic metadata");
    auto basic=*n.basic;
    basic.attributes=(effect.replace_attributes?effect.attributes:(basic.attributes|effect.attributes))|0x20U;
    basic.last_access_time=basic.last_write_time=basic.change_time=effect.utc_time;
    truncate_file(n,0);
    edit(id).basic=basic;
  }

  void cleanup(std::uint64_t id,bool deleting,bool initial,const NativeCleanupMetadata& effect) {
    const auto n=node(id);
    apply_automatic(n,effect);
    if(initial) {
      require_lifetimes();
      if(id==1)fail(Code::invalid_operation,"indexed root cannot have initial delete intent");
      if(n.directory && has_children(id)) {
        if(n.lifetime==IndexedLifetime::pending)
          fail(Code::corrupt,"indexed nonempty directory has durable delete intent");
        return;
      }
      if(!indexed_detached(n.lifetime))set_delete(id,true);
    }
    if(deleting)unlink(id);
  }

  void trim_reservation(std::uint64_t id) {
    const auto n=node(id);
    if(n.directory)return;
    if(!n.allocation)fail(Code::invalid_operation,"indexed Cleanup trim needs a tracked reservation");
    reserve(id,aligned_size(n.size));
  }

  std::uint64_t created_inode() const {
    if(created_.size()!=1)fail(Code::invalid_operation,"indexed creation must select exactly one inode");
    return created_.front();
  }

  NativeInodeAllocationInfo allocation(std::uint64_t id) const {
    return indexed_inode_allocation(node(id));
  }

  void automatic(std::uint64_t id,const NativeCleanupMetadata& effect) {
    apply_automatic(node(id),effect);
  }

  void enable_workload() noexcept {next_.workload.enabled=true;}

  NativeDirectoryBackfillStep prepare_directory_backfill(IndexedDirectoryBackfill& work) {
    using Step=NativeDirectoryBackfillStep;
    if(before_.directory_backfill_complete)return Step::idle;
    if(work.stack.empty())work.stack.push_back({1});
    auto& frame=work.stack.back();
    IndexedInodeInput directory;
    try {directory=node(frame.inode);}
    catch(const NativeFsError& error) {
      if(error.code()!=Code::not_found)throw;
      if(frame.inode==1)fail(Code::corrupt,"indexed backfill has no root directory");
      work.stack.pop_back();
      return Step::scanning;
    }
    if(indexed_detached(directory.lifetime) || (directory.shape && directory.inode!=1)) {
      work.stack.pop_back();
      return Step::scanning;
    }
    if(!directory.directory)fail(Code::corrupt,"indexed backfill inode is a regular file");
    if(directory.shape) {
      next_.directory_backfill_complete=true;
      return Step::published;
    }
    if(frame.revision!=directory.modified)frame={directory.inode,directory.modified};
    if(frame.ready) {
      edit(directory.inode).shape=frame.shape;
      next_.directory_shapes=true;
      next_.directory_backfill_complete=directory.inode==1;
      return Step::published;
    }
    constexpr std::size_t rows_per_opportunity=64;
    const auto rows=index_.list(directory.inode,frame.after,rows_per_opportunity);
    if(!rows.empty() && directory.lifetime!=IndexedLifetime::linked)
      fail(Code::corrupt,"indexed backfill found children of a pending directory");
    for(const auto& row:rows) {
      const auto child=linked_inode(row.key,row.value);
      const auto contribution=child_path_bound(child);
      if(!contribution) {
        if(work.stack.size()==kIndexedPathDepth+1)work.stack.clear(); // An ancestry may have moved.
        else work.stack.push_back({child.inode,child.modified});
        return Step::scanning;
      }
      frame.shape.replace({},contribution);
      frame.after=row.key.name;
    }
    frame.ready=rows.size()<rows_per_opportunity;
    return Step::scanning;
  }

  NativeFsCommit finish(PagedObjectStoreWriter& writer,IndexedVolumeRoot& current,
      std::uint64_t advised_inode=0,std::span<const NativeLz4ExtentCandidate> candidates={}) {
    NativeFsCommit result;
    result.created_inodes=std::move(created_);
    if(nodes_.empty() && next_.workload==before_.workload &&
        next_.directory_backfill_complete==before_.directory_backfill_complete) {
      result.storage=native_paged_info(healthy_checkpoint());result.sequence=before_.sequence;
      return result;
    }

    std::vector<StoreMutation> records;
    std::vector<NativeNameEdit> edits;
    RetiredGroupReferences retired;
    std::optional<RetainedGroupOffer> retained_offer;
    bool content_changed=false,needs_scan=false;
    if(next_.inline_files) {
      for(auto& [id,changed]:nodes_)
        if(changed.value && !changed.value->directory)prepare_inline_data(id,*changed.value);
    }
    for(const auto& [key,change]:names_)
      if(change.expected!=change.replacement)edits.push_back({key,change.expected,change.replacement});
    for(auto& [key,extent]:extents_) {
      if(!extent.dirty)continue;
      const auto [id,block]=key;
      const auto payload=extent.payload();
      if(extent.original || !payload.empty()) {
        content_changed=true;
        watch_selection([&](const auto& preparation){return preparation.watches_extent(id,block);});
      }
      auto& changed=nodes_.at(id);
      if(extent.base) {
        needs_scan=true; // Keep existing dirty/watch behavior even if bytes reverted.
        if(changed.value && changed.original_size && reversion_matches(key,extent,*changed.value,*changed.original_size))
          continue;
        if(retain_coordinate_ && *retain_coordinate_==key && changed.value && !payload.empty()) {
          if(retained_offer)fail(Code::corrupt,"more than one retained group offer");
          retained_offer=make_retained_offer(key,extent,*changed.value,writer);
        }
        retire_group_reference(extent.base,*extent.original,next_,retired,edits);
      }
      if(payload.empty()) {
        if(!extent.original)continue;
        records.push_back({*extent.original,true,{}});
        edits.push_back({native_extent_key(id,block),extent.original,{}});
        subtract(next_.extents);
        ++changed.removed_extents;
      } else {
        const auto& n=*changed.value;
        auto object=extent.original;
        if(!object) {
          if(next_.next_extent==kNativeIndexedInodeLimit)fail(Code::limit,"indexed extent identity exhausted");
          object=kNativeIndexedDataObject|next_.next_extent++;
          edits.push_back({native_extent_key(id,block),{},object});
          ++next_.extents;
          ++changed.added_extents;
        }
        // A decoded plain record already has the checked inode and block header.
        // Reuse it for the same key after validating the edited payload.
        Bytes frame;
        if(extent.has_header) {
          validate_payload(IndexedExtentOwner(n),block,payload);
          frame=take_extent_bytes(extent);
        }else frame=encode_extent(n,{id,block,payload});
        StoreMutation mutation{*object,false,std::move(frame)};
        if(id==advised_inode)
          apply_extent_candidate(mutation,unique_extent_candidate(candidates,block));
        records.push_back(std::move(mutation));
      }
    }
    IndexedInodeUpdates inode_updates(source_,before_,next_,records);
    for(const auto& [id,changed]:nodes_) {
      inode_updates.stage(id,changed.value?&*changed.value:nullptr,changed.original_size.has_value());
      if(changed.value && !changed.original_size)++next_.inodes;
      else if(!changed.value && changed.original_size)subtract(next_.inodes);
      update_charge(id,changed);
      const auto phase=changed.value?changed.value->lifetime:IndexedLifetime::linked;
      if(!changed.value || phase!=changed.original_lifetime) {
        content_changed=true;
        needs_scan=true;
        watch_selection([&](const auto& preparation){return preparation.watches_inode(id);});
      }
      if(phase!=changed.original_lifetime) {
        const auto original=marker_id(id,changed.original_lifetime);
        const auto current_marker=marker_id(id,phase);
        if(original && original!=current_marker)records.push_back({original,true,{}});
        if(current_marker)records.push_back({current_marker,false,Bytes{static_cast<std::byte>(phase)}});
        remove_lifetime(changed.original_lifetime);
        add_lifetime(phase);
      }
    }
    inode_updates.flush_page();
    remove_unreferenced_bases(index_,retired,next_,records);
    validate_header_fields(next_);
    auto count=index_.size();
    for(const auto& edit:edits) {
      if(!edit.expected)++count;
      if(!edit.replacement)subtract(count);
    }
    if(count!=index_entries(next_) || next_.charged_extents<next_.extents)
      fail(Code::corrupt,"indexed transaction produced inconsistent counts");
    records.push_back({namespace_object,false,encode_root(next_)});
    if(records.size()>kStoreMaxObjects)fail(Code::limit,"indexed record transaction budget");
    std::size_t input=0;
    for(const auto& record:records) {
      if(record.bytes.size()>kStoreMaxTransactionBytes-input)
        fail(Code::limit,"indexed record transaction input budget");
      input+=record.bytes.size();
    }
    (void)healthy_checkpoint();
    std::optional<RetainedGroupChoice> choice;
    if(retained_offer)choice=choose_retention(writer,*retained_offer,records,edits,retired);
    NativeIndexedAppend append{next_.identity};
    try {
      if(choice) {
        result.storage=native_paged_info(NativeNameIndex::commit(writer,{},std::move(choice->records),
              &append,&choice->projection));
        // The root/count change becomes acknowledged only after the existing
        // mirrored writer publishes the exact independently priced batch.
        next_=choice->root;
      }else result.storage=native_paged_info(NativeNameIndex::commit(writer,edits,std::move(records),&append));
    }catch(const NativeFsError&){throw;}
    catch(const PagedStoreCapacityError& error) {
      if(writer.poisoned())fail(Code::storage_failure,"indexed publication failed after admission");
      throw NativeFsError(Code::limit,error.what(),error.append_shortfall_bytes(),error.append_demand());
    }catch(const std::bad_alloc&) {
      if(writer.poisoned())fail(Code::storage_failure,"indexed publication failed after admission");
      throw;
    }catch(const std::exception&){fail(Code::storage_failure,"indexed storage commit failed");}
    result.sequence=next_.sequence;
    const auto& components=append.components;
    append.protected_bytes=components.record_bytes+components.index_page_bytes+components.padding_bytes;
    append.retired_group_members=static_cast<std::uint32_t>(before_.shared_members-next_.shared_members);
    append.retired_group_bases=static_cast<std::uint32_t>(before_.shared_bases-next_.shared_bases);
    if(append.protected_bytes)result.indexed_append=append;
    current=next_;
    if(content_changed) {
      watched_.sequence=result.sequence;
      if(needs_scan)watched_.changes.require_scan(result.sequence);
      else for(const auto& [key,extent]:extents_) {
        if(extent.dirty && (extent.original || !extent.payload().empty()))
          watched_.changes.record({key.first,key.second},result.sequence);
      }
    }
    for(const auto& watch:watched_.preparations) {
      if(watch.changed)
        if(const auto preparation=watch.preparation.lock())preparation->invalidate();
    }
    return result;
  }

 private:
  template<class Matches>
  void watch_selection(Matches matches) noexcept {
    for(auto& watch:watched_.preparations) {
      if(!watch.changed)
        if(const auto preparation=watch.preparation.lock())watch.changed=matches(*preparation);
    }
  }

  struct InodeEdit {
    std::optional<IndexedInodeInput> value;
    std::optional<std::uint64_t> original_size,original_allocation;
    std::uint64_t original_reserved=0;
    IndexedLifetime original_lifetime=IndexedLifetime::linked;
    bool original_inline=false;
    std::uint64_t added_extents=0,removed_extents=0;
  };
  struct ExtentEdit {
    std::optional<std::uint64_t> original;
    Bytes bytes;
    std::uint64_t base=0;
    bool dirty=false;
    bool has_header=false;
    std::size_t payload_offset() const noexcept {return has_header?extent_header:0;}
    std::span<const std::byte> payload() const noexcept {return std::span(bytes).subspan(payload_offset());}
    std::span<std::byte> writable_payload() noexcept {return std::span(bytes).subspan(payload_offset());}
  };
  // Optional originals for at most four verified shared extents in one
  // ordered path batch. The fixed arena is independent of staging admission.
  static constexpr std::size_t reversion_slots=4;
  struct ReversionOriginal {
    std::pair<std::uint64_t,std::uint64_t> key;
    std::uint64_t object=0;
    std::size_t payload_bytes=0;
  };
  struct RetainedGroupOffer {
    std::uint64_t member=0,base=0;
    Bytes frame;
  };
  struct RetainedGroupChoice {
    IndexedVolumeRoot root;
    std::vector<StoreMutation> records;
    PagedStoreAppendProjection projection;
  };
  struct NameChange {
    std::optional<std::uint64_t> expected,replacement;
  };
  enum class InodeUse { live, allow_retiring, path_ancestor };
  struct AncestorInodes {
    std::optional<IndexedInodeInput> root;
    std::array<std::optional<IndexedInodeInput>,8> directories;
  };
  const PagedObjectStoreSnapshot& source_;
  IndexedVolumeRoot before_,next_;
  NativeNameIndex index_;
  IndexedContentWatch watched_;
  std::map<std::uint64_t,InodeEdit> nodes_;
  std::map<NativeNameKey,NameChange> names_;
  std::map<std::pair<std::uint64_t,std::uint64_t>,ExtentEdit> extents_;
  std::vector<std::uint64_t> created_;
  std::size_t payload_bytes_=0;
  std::unique_ptr<std::byte[]> reversion_bytes_;
  std::array<ReversionOriginal,reversion_slots> reversions_{};
  std::size_t reversion_count_=0;
  bool capture_reversions_=false;
  // This anchor is populated only by the already checked old member decode
  // on the one coordinate. It cannot survive this serialized transaction.
  std::optional<std::pair<std::uint64_t,std::uint64_t>> retain_coordinate_;
  IndexedSharedBaseRead retain_base_;
  mutable std::optional<AncestorInodes> checked_ancestors_;

  PagedStoreInfo healthy_checkpoint() const {
    const auto info=source_.info();
    if(info.degraded_roots || info.degraded_metadata)
      fail(Code::storage_failure,"indexed transaction encountered degraded metadata");
    if(info.degraded_payloads)
      fail(Code::replica_repair_pending,"indexed transaction needs verified payload repair");
    return info;
  }

  void require_clean_optional_fallback(const PagedObjectStoreWriter& writer) const {
    (void)healthy_checkpoint();
    if(!NativeNameIndex::raw_retention_available(writer,source_))
      fail(Code::storage_failure,"retained group optional work lost its source authority");
  }

  std::optional<RetainedGroupOffer> make_retained_offer(
      std::pair<std::uint64_t,std::uint64_t> key,const ExtentEdit& extent,
      const IndexedInodeInput& inode,const PagedObjectStoreWriter& writer) {
    if(!extent.original || !extent.base || retain_base_.object!=extent.base ||
        !retain_base_.generation || !retain_base_.base)
      fail(Code::corrupt,"retained group private anchor binding differs");
    bool verified=false;
    try {
      // The exact member/base entries have already been decoded and linked
      // by the old path. Require both independently checked stored copies of
      // each same held entry; a single damaged copy never becomes fallback.
      const auto member=source_.stat(*extent.original);
      const auto base=source_.stat(extent.base);
      if(!member || member->id!=*extent.original || !member->generation ||
          !base || base->id!=extent.base || base->generation!=retain_base_.generation ||
          base->logical_bytes!=base_size)
        fail(Code::corrupt,"retained group source record identity differs");
      NativeNameIndex::require_retained_group_copies(source_,member->id,member->generation,kNativeExtentBytes+extent_header);
      NativeNameIndex::require_retained_group_copies(source_,base->id,base->generation,base_size);
      require_clean_optional_fallback(writer);
      verified=true;
      const auto payload=extent.payload();
      validate_payload(IndexedExtentOwner(inode),key.second,payload);
      Bytes full(payload.begin(),payload.end());
      full.resize(kNativeExtentBytes); // canonical logical zero padding
      const auto anchor=retain_base_.base->payload();
      auto inner=encode_native_group_member(full,anchor,base->id,base->generation);
      if(!inner || inner->size()>=payload.size())return {};
      if(decode_native_group_member(*inner,*retain_base_.base,NativeGroupMethod::aligned_patches)!=full)
        fail(Code::corrupt,"retained group private full decode differs");
      Bytes frame(extent_header+inner->size());
      set_magic(frame,member_magic);put(frame,8,key.first);put(frame,16,key.second);
      std::copy(inner->begin(),inner->end(),frame.begin()+extent_header);
      return RetainedGroupOffer{member->id,base->id,std::move(frame)};
    }catch(const std::bad_alloc&){
      if(!verified)throw; // Mandatory old-replica proof cannot become fallback.
      require_clean_optional_fallback(writer);return {};
    }
    catch(const NativeFsError&){throw;}
    catch(const std::exception&){fail(Code::storage_failure,"retained group optional source proof failed");}
  }

  static bool retention_price_bound(std::span<const StoreMutation> records) noexcept {
    constexpr std::size_t maximum_records=32,maximum_bytes=262144;
    if(records.empty() || records.size()>maximum_records)return false;
    std::size_t bytes=0;
    for(const auto& record:records) {
      if(!record.lz4_candidate.empty() || record.lz4_literal_prefix_bytes ||
          record.bytes.size()>maximum_bytes-bytes)return false;
      bytes+=record.bytes.size();
    }
    return true;
  }

  std::optional<RetainedGroupChoice> choose_retention(PagedObjectStoreWriter& writer,
      const RetainedGroupOffer& offer,const std::vector<StoreMutation>& stock,
      std::span<const NativeNameEdit> edits,const RetiredGroupReferences& retired) {
    // The complete original materialization is already prepared. Do not
    // alter it while considering the one bounded alternative.
    if(!retention_price_bound(stock))return {};
    const auto reference=retired.find(offer.base);
    if(edits.size()!=1 || edits.front().key!=native_group_reference_key(offer.base,offer.member) ||
        edits.front().expected!=offer.member || edits.front().replacement ||
        retired.size()!=1 || reference==retired.end() || reference->second!=1 ||
        before_.shared_members!=next_.shared_members+1)
      fail(Code::corrupt,"retained group fallback reference shape differs");
    bool pricing=false;
    try {
      const auto original_member=std::ranges::find(stock,offer.member,&StoreMutation::id);
      const auto original_base=std::ranges::find(stock,offer.base,&StoreMutation::id);
      if(original_member==stock.end() || original_member->erase ||
          !magic(original_member->bytes,extent_magic) || offer.frame.size()>=original_member->bytes.size() ||
          (original_base!=stock.end() && (!original_base->erase || !original_base->bytes.empty())))
        fail(Code::corrupt,"retained group fallback record shape differs");
      const bool last=original_base!=stock.end();
      if(before_.shared_bases!=next_.shared_bases+static_cast<std::uint64_t>(last))
        fail(Code::corrupt,"retained group fallback base count differs");
      auto alternative=stock;
      auto member=std::ranges::find(alternative,offer.member,&StoreMutation::id);
      member->bytes=offer.frame;
      if(last) {
        const auto base=std::ranges::find(alternative,offer.base,&StoreMutation::id);
        alternative.erase(base);
      }
      auto new_root=next_;
      ++new_root.shared_members;
      if(last)++new_root.shared_bases;
      validate_header_fields(new_root);
      if(new_root.shared_members!=before_.shared_members || new_root.shared_bases!=before_.shared_bases ||
          index_.size()!=index_entries(new_root) || new_root.charged_extents<new_root.extents)
        fail(Code::corrupt,"retained group alternative accounting differs");
      auto root=std::ranges::find(alternative,namespace_object,&StoreMutation::id);
      if(root==alternative.end() || root->erase)fail(Code::corrupt,"retained group alternative root absent");
      root->bytes=encode_root(new_root);
      if(!retention_price_bound(alternative))return {};
      pricing=true;
      auto complete_stock=NativeNameIndex::prepare_commit(source_,edits,stock);
      if(!retention_price_bound(complete_stock))return {};
      const auto prices=NativeNameIndex::price_raw_retention(writer,source_,complete_stock,alternative);
      if(prices[1].physical_end_upper_bound>=prices[0].physical_end_upper_bound)return {};
      return RetainedGroupChoice{std::move(new_root),std::move(alternative),prices[1]};
    }catch(const std::bad_alloc&){
      if(pricing)throw; // An indeterminate complete price is not a cheap fallback.
      require_clean_optional_fallback(writer);return {};
    }
  }

  void require_lifetimes() const {
    if(next_.format<2)fail(Code::invalid_operation,"indexed lifetime capability is absent");
  }

  void update_charge(std::uint64_t id,const InodeEdit& n) {
    if(n.original_allocation || (n.value && n.value->allocation)) {
      const auto original=n.original_allocation?n.original_reserved:
          n.original_size?(n.original_inline?1:index_.extent_count(id)):0;
      subtract(next_.charged_extents,original);
      if(n.value && n.value->allocation)
        next_.charged_extents=add(next_.charged_extents,reserved_extents(*n.value));
      else if(n.value)
        fail(Code::corrupt,"indexed reservation was cleared on a retained inode");
    } else {
      subtract(next_.charged_extents,n.removed_extents+n.original_inline);
      next_.charged_extents=add(next_.charged_extents,n.added_extents+(n.value && !n.value->inline_data.empty()));
    }
  }

  void remove_lifetime(IndexedLifetime lifetime) {
    if(active_lifetime(lifetime))subtract(next_.active_lifetimes);
    if(indexed_detached(lifetime))subtract(next_.detached_inodes);
    if(lifetime==IndexedLifetime::retiring)subtract(next_.retiring_inodes);
  }

  void add_lifetime(IndexedLifetime lifetime) noexcept {
    if(active_lifetime(lifetime))++next_.active_lifetimes;
    if(indexed_detached(lifetime))++next_.detached_inodes;
    if(lifetime==IndexedLifetime::retiring)++next_.retiring_inodes;
  }

  IndexedInodeInput source_inode(std::uint64_t id,InodeUse use) const {
    if(use!=InodeUse::path_ancestor || !checked_ancestors_)return load_inode(source_,before_,id);
    auto& ancestors=*checked_ancestors_;
    auto& slot=id==1?ancestors.root:ancestors.directories[id%ancestors.directories.size()];
    if(!slot || slot->inode!=id)slot=load_inode(source_,before_,id);
    return *slot;
  }

  IndexedInodeInput node(std::uint64_t id,InodeUse use=InodeUse::live) const {
    const auto staged=nodes_.find(id);
    if(staged!=nodes_.end() && !staged->second.value)
      fail(Code::not_found,"indexed inode was removed in this transaction");
    auto n=staged==nodes_.end()?source_inode(id,use):*staged->second.value;
    if(n.lifetime==IndexedLifetime::retiring && use!=InodeUse::allow_retiring)
      fail(Code::not_found,"indexed inode no longer accepts file operations");
    return n;
  }

  IndexedInodeInput data_inode(std::uint64_t id) const {
    auto n=node(id);
    if(n.directory)fail(Code::is_directory,"indexed inode data mutation needs a regular file");
    if(!indexed_detached(n.lifetime) && binding({n.parent,name_key(n.name)})!=id)
      fail(Code::corrupt,"indexed inode lost its live binding");
    return n;
  }

  void apply_automatic(const IndexedInodeInput& inode,const NativeAutomaticMetadata& effect) {
    if(const auto basic=updated_automatic_basic(inode.basic,inode.directory,effect))
      if(inode.basic!=*basic)edit(inode.inode).basic=*basic;
  }

  NativeInodeAllocationInfo staged_allocation(const IndexedInodeInput& before) const noexcept {
    const auto pending=nodes_.find(before.inode);
    return indexed_inode_allocation(pending==nodes_.end()?before:*pending->second.value);
  }

  IndexedInodeInput linked_inode(const NativeNameKey& key,std::uint64_t id,InodeUse use=InodeUse::live) const {
    try {
      auto n=node(id,use);
      if(indexed_detached(n.lifetime) || n.parent!=key.parent || name_key(n.name)!=key.name)
        fail(Code::corrupt,"indexed transaction name and inode disagree");
      return n;
    }catch(const NativeFsError& error) {
      if(error.code()==Code::not_found)fail(Code::corrupt,"indexed transaction name has no inode");
      throw;
    }
  }

  IndexedInodeInput resolve(std::string_view key,
      NativeFsError::MissingPath last=NativeFsError::MissingPath::name) const {
    auto n=node(1,InodeUse::path_ancestor);
    for(std::size_t begin=0;begin<key.size();) {
      if(!n.directory)fail(Code::not_directory,"indexed path ancestor is a file");
      const auto separator=key.find('/',begin);
      const auto end=separator==std::string_view::npos?key.size():separator;
      const NativeNameKey component{n.inode,std::string(key.substr(begin,end-begin))};
      const auto id=binding(component);
      if(!id)throw NativeFsError(separator==std::string_view::npos?last:NativeFsError::MissingPath::parent,
          "indexed path not found");
      const auto use=separator!=std::string_view::npos || last==NativeFsError::MissingPath::parent?
          InodeUse::path_ancestor:InodeUse::live;
      n=linked_inode(component,*id,use);
      begin=end+1;
    }
    return n;
  }

  std::optional<std::uint64_t> binding(const NativeNameKey& key) const {
    const auto staged=names_.find(key);
    return staged==names_.end()?index_.find(key):staged->second.replacement;
  }

  void stage_name(NativeNameKey key,std::optional<std::uint64_t> previous,
      std::optional<std::uint64_t> replacement) {
    // Keep the first checked binding for the editor's committed-leaf check.
    const auto [it,inserted]=names_.try_emplace(std::move(key),NameChange{previous,replacement});
    if(!inserted) {
      if(it->second.replacement!=previous)fail(Code::corrupt,"indexed staged name differs from its binding");
      it->second.replacement=replacement;
    }
  }

  NativeNameKey destination(std::string_view path,IndexedPathName&& parsed,std::string& spelling) {
    auto& key=parsed.key;
    const auto slash=key.rfind('/');
    const auto start=slash==std::string::npos?0:slash+1;
    auto parent=resolve(start?std::string_view(key).substr(0,slash):std::string_view{},
        NativeFsError::MissingPath::parent);
    if(!parent.directory)fail(Code::not_directory,"indexed destination parent is a file");
    if(parent.lifetime==IndexedLifetime::pending)
      fail(Code::invalid_operation,"indexed destination directory has pending delete intent");
    const auto display_slash=path.rfind('/');
    spelling=path.substr(display_slash==std::string_view::npos?0:display_slash+1);
    if(parsed.extended)next_.name_profile=kIndexedOrdinalNames;
    return {parent.inode,start?key.substr(start):std::move(key)};
  }

  IndexedInodeInput& edit(const IndexedInodeInput& checked) {
    return edit(checked.inode,&checked);
  }

  IndexedInodeInput& edit(std::uint64_t id,const IndexedInodeInput* checked=nullptr) {
    auto it=nodes_.find(id);
    if(it==nodes_.end()) {
      if(nodes_.size()==kStoreMaxObjects)fail(Code::limit,"indexed inode transaction budget");
      // Resolved inodes come from this transaction's immutable source or its staged edits.
      auto n=checked?*checked:load_inode(source_,before_,id);
      const auto original_size=n.size;
      const auto original_allocation=n.allocation;
      const auto reserved=reserved_extents(n);
      const auto lifetime=n.lifetime;
      const auto inline_file=!n.inline_data.empty();
      it=nodes_.emplace(id,InodeEdit{std::move(n),original_size,original_allocation,reserved,lifetime,inline_file}).first;
    }
    if(!it->second.value)fail(Code::not_found,"indexed inode was removed in this transaction");
    it->second.value->modified=next_.sequence;
    return *it->second.value;
  }

  IndexedInodeInput metadata_inode(std::uint64_t id,std::uint32_t ordinal) const {
    if(ordinal) {
      if(ordinal>created_.size())fail(Code::invalid_operation,"indexed creation selector out of range");
      id=created_[ordinal-1];
    }
    return node(id);
  }

  void create(std::string_view path,IndexedPathName&& parsed,bool directory) {
    std::string spelling;
    auto key=destination(path,std::move(parsed),spelling);
    if(const auto id=binding(key)) {
      (void)linked_inode(key,*id);
      fail(Code::already_exists,"indexed destination exists");
    }
    if(next_.next_inode==kNativeIndexedInodeLimit || nodes_.size()==kStoreMaxObjects)
      fail(Code::limit,"indexed inode allocation budget");
    const auto id=next_.next_inode++;
    IndexedInodeInput n{id,key.parent,0,next_.sequence,next_.sequence,directory,std::move(spelling),{},{},{}};
    if(directory) {
      n.shape.emplace();
      next_.directory_shapes=true;
    }
    change_child(key.parent,nullptr,&n);
    nodes_.emplace(id,InodeEdit{std::move(n),{},{},0});
    stage_name(std::move(key),{},id);
    created_.push_back(id);
  }

  template<class Visitor>
  bool visit_children(std::uint64_t id,Visitor&& visitor) const {
    for(auto it=names_.lower_bound({id,{}});it!=names_.end() && it->first.parent==id;++it)
      if(it->second.replacement && !visitor(linked_inode(it->first,*it->second.replacement)))return false;
    std::string after;
    for(;;) {
      const auto page=index_.list(id,after,64);
      if(page.empty())return true;
      for(const auto& row:page)
        if(!names_.contains(row.key) && !visitor(linked_inode(row.key,row.value)))return false;
      after=page.back().key.name;
    }
  }

  void verify_descendant_paths(std::uint64_t id,std::size_t units,unsigned depth) {
    visit_children(id,[&](const IndexedInodeInput& child) {
      const auto length=units+1+indexed_utf16_length(child.name);
      validate_move_bounds(length,depth+1);
      if(child.shape)check_directory_move(*child.shape,length,depth+1);
      else if(child.directory)verify_descendant_paths(child.inode,length,depth+1);
      return true;
    });
  }

  void validate_move_bounds(std::size_t units,unsigned components) {
    if(units>kIndexedPathUnits || components>kIndexedPathDepth)
      fail(Code::invalid_path,"indexed rename exceeds descendant path bounds");
    if(units>240)next_.name_profile=kIndexedOrdinalNames;
  }

  void check_directory_move(const IndexedDirectoryShape& shape,std::size_t units,unsigned components) {
    const auto suffix=shape.bound();
    if(suffix.units)validate_move_bounds(units+1+suffix.units,components+suffix.components);
  }

  void change_child(std::uint64_t parent,const IndexedInodeInput* removed,const IndexedInodeInput* added) {
    auto* directory=&edit(parent);
    if(!directory->shape)return;
    auto before=removed?child_path_bound(*removed):std::nullopt;
    auto after=added?child_path_bound(*added):std::nullopt;
    if(removed && !before)fail(Code::corrupt,"indexed measured directory contains an unmeasured child");
    if(added && !after) {
      // Importing an older subtree invalidates summaries on its new ancestry.
      while(directory->shape) {
        directory->shape.reset();
        if(!directory->parent) {
          next_.directory_backfill_complete=false;
          return;
        }
        directory=&edit(directory->parent);
      }
      return;
    }
    while(directory->shape && before!=after) {
      const auto old_bound=directory->shape->bound();
      directory->shape->replace(before,after);
      const auto new_bound=directory->shape->bound();
      if(old_bound==new_bound || !directory->parent)return;
      const auto name_units=indexed_utf16_length(directory->name);
      before=child_path_bound(name_units,old_bound);
      after=child_path_bound(name_units,new_bound);
      directory=&edit(directory->parent);
    }
  }

  void move(const IndexedInodeInput& n,const NativeFileMutation& op,std::size_t source_units) {
    if(n.lifetime==IndexedLifetime::pending)
      fail(Code::invalid_operation,"indexed rename source is delete-pending");
    auto target_path=indexed_path_name(op.target);
    const auto target_units=target_path.utf16_units;
    std::string spelling;
    auto key=destination(op.target,std::move(target_path),spelling);
    for(auto id=key.parent;id;) {
      if(id==n.inode)fail(Code::invalid_operation,"indexed rename would create a cycle");
      id=node(id).parent;
    }
    if(const auto target=binding(key)) {
      if(*target==n.inode) {
        if(n.name==spelling)return;
      } else {
        if(!op.replace)fail(Code::already_exists,"indexed rename destination exists");
        const auto victim=linked_inode(key,*target);
        if(victim.lifetime==IndexedLifetime::pending)
          fail(Code::invalid_operation,"indexed replacement target is delete-pending");
        if(victim.directory!=n.directory)fail(Code::invalid_operation,"indexed rename type mismatch");
        discard(victim);
      }
    }
    if(n.directory) {
      const auto source_depth=std::count(op.path.begin(),op.path.end(),'/');
      const auto target_depth=std::count(op.target.begin(),op.target.end(),'/');
      const auto target_components=static_cast<unsigned>(target_depth+1);
      if(n.shape)check_directory_move(*n.shape,target_units,target_components);
      else if(target_units>source_units || target_depth>source_depth)
        verify_descendant_paths(n.inode,target_units,target_components);
    }
    stage_name({n.parent,name_key(n.name)},n.inode,{});
    auto& entry=edit(n.inode);
    entry.parent=key.parent;entry.name=std::move(spelling);
    if(n.parent==key.parent)change_child(key.parent,&n,&entry);
    else {
      change_child(n.parent,&n,nullptr);
      change_child(key.parent,nullptr,&entry);
    }
    stage_name(std::move(key),{},n.inode);
  }

  bool has_children(std::uint64_t id) const {
    return !visit_children(id,[](const auto&){return false;});
  }

  void require_empty_directory(const IndexedInodeInput& n) const {
    if(n.directory && has_children(n.inode))fail(Code::not_empty,"indexed directory is not empty");
  }

  void remove_visible_name(const IndexedInodeInput& n) {
    if(n.parent) {
      NativeNameKey key{n.parent,name_key(n.name)};
      if(binding(key)!=n.inode)fail(Code::corrupt,"indexed inode lost its visible name");
      stage_name(std::move(key),n.inode,{});
      change_child(n.parent,&n,nullptr);
    }
  }

  void detach(const IndexedInodeInput& n,IndexedLifetime lifetime) {
    remove_visible_name(n);
    auto& changed=edit(n.inode);
    changed.parent=0;changed.name.clear();changed.lifetime=lifetime;
  }

  void discard(const IndexedInodeInput& n) {
    require_empty_directory(n);
    (void)edit(n.inode);
    if(!n.directory && next_.format>=2 && nodes_.at(n.inode).original_size &&
        index_.extent_count(n.inode)>retirement_quantum) {
      // A closed inode becomes inaccessible at this checkpoint. Keep its
      // original range until bounded retirement commits dispose of it.
      auto it=extents_.lower_bound({n.inode,0});
      while(it!=extents_.end() && it->first.first==n.inode) {
        payload_bytes_-=it->second.bytes.capacity();
        it=extents_.erase(it);
      }
      const auto original=load_inode(source_,before_,n.inode);
      auto& retiring=edit(n.inode);
      retiring.size=original.size;retiring.allocation=original.allocation;
      detach(n,IndexedLifetime::retiring);
      return;
    }
    if(!n.directory)clear_extents(n.inode,0);
    nodes_.at(n.inode).value.reset();
    remove_visible_name(n);
  }

  void resize(ExtentEdit& extent,std::size_t size) {
    // Keep the frame within its existing allocation. Use payload-only growth
    // when retaining the header would require a larger allocation.
    if(extent.has_header && size>extent.bytes.capacity()-extent_header)
      remove_extent_header(extent);
    size+=extent.payload_offset();
    const auto rest=payload_bytes_-extent.bytes.capacity();
    if(size>kStoreMaxTransactionBytes-rest)fail(Code::limit,"indexed staging payload budget");
    extent.bytes.resize(size);
    if(extent.bytes.capacity()>kStoreMaxTransactionBytes-rest)fail(Code::limit,"indexed staging payload budget");
    payload_bytes_=rest+extent.bytes.capacity();
  }

  ExtentEdit& load_extent(std::uint64_t id,std::uint64_t block,const NativeNameEntry* enumerated_removal=nullptr) {
    auto it=extents_.find({id,block});
    if(it!=extents_.end())return it->second;
    if(extents_.size()==kStoreMaxObjects)fail(Code::limit,"indexed extent transaction budget");
    ExtentEdit value;
    const auto& n=nodes_.at(id);
    if(n.original_size) {
      // Enumeration and point lookup use the same immutable name index.
      value.original=enumerated_removal?std::optional{enumerated_removal->value}:
          index_.find(native_extent_key(id,block));
      if(n.original_inline && block==0) {
        if(value.original)fail(Code::corrupt,"inline inode has an external extent");
        const auto& data=n.value->inline_data;
        resize(value,data.size());
        std::ranges::copy(data,value.writable_payload().begin());
      }else if(value.original) {
        if(domain(*value.original)!=kNativeIndexedDataObject || !(*value.original&ordinal_mask) ||
            (*value.original&ordinal_mask)>=before_.next_extent)
          fail(Code::corrupt,"indexed data identity outside allocator");
        IndexedInodeInput original;original.inode=id;original.size=*n.original_size;
        auto* retained_anchor=retain_coordinate_ && *retain_coordinate_==std::pair{id,block}?&retain_base_:nullptr;
        auto extent=decode_extent(source_,index_,before_,*value.original,
            required(source_,*value.original,kNativeExtentBytes+extent_header),IndexedExtentOwner(original),block,
            false,retained_anchor);
        auto& bytes=extent.data;
        if(bytes.capacity()>kStoreMaxTransactionBytes-payload_bytes_)
          fail(Code::limit,"indexed staging payload budget");
        // Removal still verifies the complete old record and any shared base.
        // Keep its binding and dependency for the commit.
        if(!enumerated_removal) {
          payload_bytes_+=bytes.capacity();
          value.bytes=std::move(bytes);
          value.has_header=extent.payload_offset!=0;
        }
        value.base=extent.base;
      }
    }
    return extents_.emplace(std::pair{id,block},std::move(value)).first->second;
  }

  static void remove_extent_header(ExtentEdit& extent) {
    extent.bytes.erase(extent.bytes.begin(),extent.bytes.begin()+extent_header);
    extent.has_header=false;
  }

  Bytes take_extent_bytes(ExtentEdit& extent) noexcept {
    extent.dirty=extent.dirty || extent.original.has_value() || !extent.payload().empty();
    payload_bytes_-=extent.bytes.capacity();
    extent.has_header=false;
    return std::exchange(extent.bytes,{});
  }

  void clear_extent(ExtentEdit& extent) noexcept {
    (void)take_extent_bytes(extent);
  }

  void clear_enumerated_extent(std::uint64_t id,const NativeNameEntry& row) {
    clear_extent(load_extent(id,native_extent_block(row.key.name),&row));
  }

  void clear_extents(std::uint64_t id,std::uint64_t first) {
    if(!first && nodes_.at(id).original_inline)(void)load_extent(id,0);
    const auto start=native_extent_key(id,first?first-1:0);
    auto after=first?start.name:std::string{};
    if(nodes_.at(id).original_size)for(;;) {
      const auto page=index_.list(start.parent,after,64);
      if(page.empty())break;
      for(const auto& row:page)clear_enumerated_extent(id,row);
      after=page.back().key.name;
    }
    for(auto it=extents_.lower_bound({id,first});it!=extents_.end() && it->first.first==id;++it)
      clear_extent(it->second);
  }

  void trim(ExtentEdit& extent) {
    extent.bytes.resize(extent.payload_offset()+trimmed_extent_size(extent.payload()));
    if(extent.payload().empty())clear_extent(extent);
  }

  void prepare_inline_data(std::uint64_t id,IndexedInodeInput& inode) {
    if(inode.size>kIndexedInlineFileBytes) {
      if(!inode.inline_data.empty()) {
        // A sparse extension may leave the leading bytes untouched. Stage
        // them in the ordinary extent domain in this same publication.
        load_extent(id,0).dirty=true;
        inode.inline_data.clear();
      }
      return;
    }
    const auto found=extents_.find({id,0});
    if(found==extents_.end())return; // Metadata-only changes preserve the existing placement.
    auto& extent=found->second;
    const auto payload=extent.payload();
    if(payload.size()>inode.size)fail(Code::corrupt,"indexed inline data exceeds file size");
    if(extent.bytes.capacity()<=kIndexedInlineFileBytes) {
      if(extent.has_header)remove_extent_header(extent);
      inode.inline_data=take_extent_bytes(extent);
      return;
    }
    // A truncated full extent may retain a much larger staging allocation.
    inode.inline_data.assign(payload.begin(),payload.end());
    clear_extent(extent);
  }

  static std::uint64_t aligned_size(std::uint64_t size) {
    const auto remainder=size%kNativeAllocationUnit;
    const auto padding=remainder?kNativeAllocationUnit-remainder:0;
    if(padding>(std::numeric_limits<std::uint64_t>::max)()-size)
      fail(Code::limit,"indexed reservation alignment overflow");
    return size+padding;
  }

  void set_size(IndexedInodeInput& n,std::uint64_t size) {
    if(n.allocation && size>*n.allocation)n.allocation=aligned_size(size);
    n.size=size;
  }

  void retain_reversion_original(std::pair<std::uint64_t,std::uint64_t> key,const ExtentEdit& extent) noexcept {
    if(!capture_reversions_ || extent.dirty || !extent.base || !extent.original ||
        reversion_count_==reversions_.size())return;
    // load_extent already decoded and verified this record from source_. No
    // reread, hash shortcut, cross-generation cache or required allocation.
    const auto payload=extent.payload();
    if(payload.empty() || payload.size()>kNativeExtentBytes)return;
    if(!reversion_bytes_)
      reversion_bytes_.reset(new(std::nothrow) std::byte[reversion_slots*kNativeExtentBytes]);
    if(!reversion_bytes_){capture_reversions_=false;return;}
    const auto slot=reversion_count_++;
    reversions_[slot]={key,*extent.original,payload.size()};
    std::ranges::copy(payload,reversion_bytes_.get()+slot*kNativeExtentBytes);
  }

  bool reversion_matches(std::pair<std::uint64_t,std::uint64_t> key,const ExtentEdit& extent,
      const IndexedInodeInput& result,std::uint64_t original_size) const noexcept {
    if(!extent.original || !reversion_count_)return false;
    const auto begin=key.second*kNativeExtentBytes;
    if(begin>=original_size || begin>=result.size ||
        (std::min)(original_size-begin,std::uint64_t{kNativeExtentBytes})!=
        (std::min)(result.size-begin,std::uint64_t{kNativeExtentBytes}))return false;
    for(std::size_t slot=0;slot<reversion_count_;++slot) {
      const auto& saved=reversions_[slot];
      if(saved.key!=key || saved.object!=*extent.original)continue;
      return std::ranges::equal(extent.payload(),std::span<const std::byte>(
          reversion_bytes_.get()+slot*kNativeExtentBytes,saved.payload_bytes));
    }
    return false;
  }

  void write_file(const IndexedInodeInput& n,std::uint64_t offset,std::span<const std::byte> bytes) {
    if(n.directory)fail(Code::is_directory,"cannot write indexed directory");
    if(bytes.size()>(std::numeric_limits<std::uint64_t>::max)()-offset)
      fail(Code::limit,"indexed write range overflow");
    if(bytes.empty())return;
    auto& updated=edit(n);
    for(std::size_t done=0;done<bytes.size();) {
      const auto position=offset+done;
      const auto within=static_cast<std::size_t>(position%kNativeExtentBytes);
      const auto count=(std::min)(bytes.size()-done,kNativeExtentBytes-within);
      const auto input=bytes.subspan(done,count);
      auto& extent=load_extent(n.inode,position/kNativeExtentBytes);
      const auto old=extent.payload();
      const auto overlap=old.size()>within?(std::min)(count,old.size()-within):0;
      if((overlap && !std::ranges::equal(input.first(overlap),old.subspan(within,overlap))) ||
          std::ranges::any_of(input.subspan(overlap),[](std::byte b){return b!=std::byte{};})) {
        retain_reversion_original({n.inode,position/kNativeExtentBytes},extent);
        if(old.size()<within+count)resize(extent,within+count);
        std::ranges::copy(input,extent.writable_payload().subspan(within).begin());
        extent.dirty=true;
        trim(extent);
      }
      done+=count;
    }
    set_size(updated,(std::max)(n.size,offset+bytes.size()));
    if(next_.workload.enabled) {
      const auto room=(std::numeric_limits<std::uint64_t>::max)()-next_.workload.committed_input_bytes;
      next_.workload.committed_input_bytes+=(std::min)(room,static_cast<std::uint64_t>(bytes.size()));
    }
  }

  void truncate_file(const IndexedInodeInput& n,std::uint64_t size) {
    if(n.directory)fail(Code::is_directory,"cannot truncate indexed directory");
    if(size==n.size)return;
    auto& updated=edit(n);
    if(size<n.size) {
      const auto block=size/kNativeExtentBytes;
      const auto tail=static_cast<std::size_t>(size%kNativeExtentBytes);
      clear_extents(n.inode,block+(tail?1U:0U));
      if(tail) {
        auto& extent=load_extent(n.inode,block);
        if(extent.payload().size()>tail) {
          resize(extent,tail);trim(extent);extent.dirty=true;
        }
      }
    }
    set_size(updated,size);
  }
};

} // namespace

IndexedPathBound IndexedDirectoryShape::bound() const noexcept {
  if(units.empty())return {};
  return {units.back().bound,components.back().bound};
}

void IndexedDirectoryShape::replace(std::optional<IndexedPathBound> before,std::optional<IndexedPathBound> after) {
  const auto replace_bucket=[](auto& axis,std::uint16_t removed,std::uint16_t added) {
    if(removed==added)return;
    if(removed) {
      const auto at=std::ranges::lower_bound(axis,removed,{},&Bucket::bound);
      if(at==axis.end() || at->bound!=removed)fail(Code::corrupt,"indexed directory shape is missing a child bucket");
      if(!--at->children)axis.erase(at);
    }
    if(added) {
      const auto at=std::ranges::lower_bound(axis,added,{},&Bucket::bound);
      if(at==axis.end() || at->bound!=added)axis.insert(at,{added,1});
      else if(at->children==ordinal_mask)fail(Code::limit,"indexed directory shape child count exhausted");
      else ++at->children;
    }
  };
  replace_bucket(units,before?before->units:0,after?after->units:0);
  replace_bucket(components,before?before->components:0,after?after->components:0);
}

IndexedVolumeRoot initialize_indexed_volume(PagedObjectStoreWriter& writer,NativeIndexedDataLayout layout) {
  const auto snapshot=writer.snapshot();
  if(writer.poisoned() || snapshot.info().generation!=2 || !snapshot.info().mirrored_payloads ||
      snapshot.info().objects)
    fail(Code::invalid_operation,"indexed initialization requires a new mirrored store");
  if(!valid_native_indexed_data_layout(layout))
    fail(Code::invalid_operation,"unknown indexed data layout");
  IndexedVolumeRoot root;
  root.identity=snapshot.identity();root.sequence=1;root.inodes=1;root.workload.enabled=true;
  root.format=2;root.directory_shapes=true;root.directory_backfill_complete=true;
  root.inline_files=layout!=NativeIndexedDataLayout::extents;
  root.packed_inodes=layout==NativeIndexedDataLayout::packed_small_file_inodes;
  IndexedInodeInput directory;
  directory.inode=1;directory.born=1;directory.modified=1;directory.directory=true;
  directory.shape.emplace();
  std::vector<StoreMutation> initial;
  initial.push_back({namespace_object,false,encode_root(root)});
  initial.push_back({inode_domain|1,false,encode_indexed_inode(directory,root)});
  NativeNameIndex::initialize(writer,std::move(initial),NativeIndexKind::names_and_extents);
  return root;
}

void IndexedContentChanges::record(NativeExtentSelection extent,std::uint64_t sequence) noexcept {
  const auto retained=std::span(entries_).first(used_);
  const auto existing=std::ranges::find_if(retained,[&](const Change& change) {
    return change.extent.inode==extent.inode && change.extent.extent_index==extent.extent_index;
  });
  if(existing!=retained.end()) {
    existing->sequence=sequence;
    return;
  }
  if(used_<entries_.size()) {
    entries_[used_++]={extent,sequence};
    return;
  }
  const auto oldest=std::ranges::min_element(retained,{},&Change::sequence);
  lost_through_=(std::max)(lost_through_,oldest->sequence);
  *oldest={extent,sequence};
}

void IndexedContentChanges::require_scan(std::uint64_t sequence) noexcept {
  used_=0;
  lost_through_=sequence;
}

std::optional<std::size_t> IndexedContentChanges::after(std::uint64_t sequence,
    std::span<NativeExtentSelection> output) const noexcept {
  if(sequence<lost_through_)return {};
  std::size_t count=0;
  for(const auto& change:std::span(entries_).first(used_)) {
    if(change.sequence<=sequence)continue;
    if(count==output.size())return {};
    output[count++]=change.extent;
  }
  std::ranges::sort(output.first(count),{},[](NativeExtentSelection extent) {
    return std::pair{extent.inode,extent.extent_index};
  });
  return count;
}

NativeFsCommit commit_indexed_volume(PagedObjectStoreWriter& writer,const PagedObjectStoreSnapshot& source,
    IndexedVolumeRoot& current,const IndexedVolumeEdit& request,NativeInodeCommitInfo* published,
    NativeInodeAllocationInfo* allocation,IndexedContentWatch watched) {
  IndexedVolumeTransaction transaction(source,current,watched);
  auto id=request.inode;
  switch(request.action) {
    case NativeInodeAction::path_mutations:
      transaction.apply_paths(request.paths);
      break;
    case NativeInodeAction::create:
      if(id || request.paths.size()!=1 ||
          (request.paths.front().operation!=NativeFileOperation::create_file &&
           request.paths.front().operation!=NativeFileOperation::create_directory))
        fail(Code::invalid_operation,"invalid indexed creation transaction");
      transaction.apply(request.paths.front());
      id=transaction.created_inode();
      if(request.reservation)transaction.reserve(id,*request.reservation);
      if(request.deleting)transaction.set_delete(id,true);
      break;
    case NativeInodeAction::overwrite:
      if(!request.overwrite)fail(Code::invalid_operation,"indexed overwrite metadata is missing");
      transaction.overwrite(id,*request.overwrite);
      if(request.reservation)transaction.reserve(id,*request.reservation);
      break;
    case NativeInodeAction::reserve:
      if(!request.reservation)fail(Code::invalid_operation,"indexed reservation is missing");
      transaction.reserve(id,*request.reservation);
      if(request.automatic)transaction.automatic(id,*request.automatic);
      break;
    case NativeInodeAction::set_delete:transaction.set_delete(id,true);break;
    case NativeInodeAction::clear_delete:transaction.set_delete(id,false);break;
    case NativeInodeAction::unlink:transaction.unlink(id);break;
    case NativeInodeAction::retire:transaction.retire(id);break;
    case NativeInodeAction::cleanup:
    case NativeInodeAction::cleanup_initial:
      if(!request.automatic)fail(Code::invalid_operation,"indexed Cleanup metadata is missing");
      transaction.cleanup(id,request.deleting,request.action==NativeInodeAction::cleanup_initial,
          *request.automatic);
      if(request.trim_allocation)transaction.trim_reservation(id);
      break;
    case NativeInodeAction::enable_workload:transaction.enable_workload();break;
    default:fail(Code::invalid_operation,"operation is unavailable for the indexed capability");
  }
  for(const auto& op:request.basic)transaction.apply(op);
  for(const auto& op:request.security)transaction.apply(op);
  NativeInodeAllocationInfo committed;
  if(published || allocation)committed=transaction.allocation(id);
  auto result=transaction.finish(writer,current);
  if(published)*published=committed.info;
  if(allocation)*allocation=committed;
  return result;
}

void advance_indexed_retirement(PagedObjectStoreWriter& writer,const PagedObjectStoreSnapshot& source,
    IndexedVolumeRoot& current,bool closed_session,IndexedContentWatch watched) {
  IndexedVolumeTransaction transaction(source,current,watched);
  const auto marker_domain=closed_session?lifetime_domain:retirement_domain;
  const auto page=source.list_page(marker_domain,1);
  if(page.empty() || domain(page.front().id)!=marker_domain)
    fail(Code::corrupt,"indexed root references missing retirement work");
  const auto id=page.front().id&ordinal_mask;
  if(closed_session)transaction.finish_context(id);
  else transaction.reclaim(id);
  (void)transaction.finish(writer,current);
}

namespace {
struct PackedInodeRows {
  std::uint64_t scanned_through=0;
  std::vector<std::pair<std::uint64_t,Bytes>> rows;
};
std::optional<PackedInodeRows> scan_packed_inode_rows(const PagedObjectStoreSnapshot& source,
    const IndexedVolumeRoot& root,std::uint64_t after) {
  const auto last=root.next_inode-1;
  if(after>=last || last==1)return {};
  const auto entries=source.list_page(inode_domain|(std::max)(after,std::uint64_t{1}),inode_page_slots);
  if(entries.empty() || domain(entries.front().id)!=inode_domain)return {};
  PackedInodeRows group;
  group.scanned_through=(std::min)(last,(entries.front().id&ordinal_mask)|(inode_page_slots-1));
  for(const auto& entry:entries) {
    if(domain(entry.id)!=inode_domain)break;
    const auto id=entry.id&ordinal_mask;
    if(id>group.scanned_through)break;
    if(entry.logical_bytes>maximum_packed_inode_bytes)continue;
    auto frame=required(source,entry.id,maximum_packed_inode_bytes);
    if(packable_inode(decode_inode_with_lifetime(source,root,id,frame),frame.size()))
      group.rows.emplace_back(id,std::move(frame));
  }
  return group;
}
class IndexedInodeProjection {
 public:
  IndexedInodeProjection(const PagedObjectStoreSnapshot& input,IndexedVolumeRoot selected):
      source_(input),root_(selected) {}
  const ProjectedInodeGroup* group(std::uint64_t object) {
    const auto type=domain(object),ordinal=object&ordinal_mask;
    if(type!=inode_domain && type!=kIndexedInodePageObject)return nullptr;
    if(!ordinal)return nullptr;
    const auto page=type==inode_domain?ordinal/inode_page_slots:ordinal-1;
    if(page>(root_.next_inode-1)/inode_page_slots)return nullptr;
    const auto first=page*inode_page_slots;
    if(cached_object_!=inode_page_object(first)) {
      auto rows=scan_packed_inode_rows(source_,root_,first?first-1:0);
      if(rows && inode_page_object(rows->scanned_through)==inode_page_object(first))
        cache(std::move(*rows));
      else {
        cached_object_=inode_page_object(first);
        cached_={};
      }
    }
    return cached_.object?&cached_:nullptr;
  }
  std::optional<ProjectedInodeStep> next(std::uint64_t after) {
    auto rows=scan_packed_inode_rows(source_,root_,after);
    if(!rows)return {};
    const auto cursor=rows->scanned_through;
    cache(std::move(*rows));
    return ProjectedInodeStep{cursor,cached_.object?&cached_:nullptr};
  }
 private:
  void cache(PackedInodeRows group) {
    cached_object_=inode_page_object(group.scanned_through);
    cached_={};
    if(group.rows.size()<2)return;
    InodePageRows rows{};
    for(const auto& [id,frame]:group.rows) {
      rows[id%inode_page_slots]=frame;
      cached_.replaced.push_back(inode_domain|id);
    }
    cached_.object=cached_object_;
    cached_.bytes=encode_inode_page(rows);
  }
  const PagedObjectStoreSnapshot& source_;
  IndexedVolumeRoot root_;
  std::uint64_t cached_object_=0;
  ProjectedInodeGroup cached_;
};
}

PagedInodeProjection project_indexed_inode_pages(PagedObjectStoreSnapshot source,
    const IndexedVolumeRoot& current,StoreIdentity target) {
  if(!current.inline_files || current.packed_inodes || !source.info().mirrored_payloads)
    fail(Code::invalid_operation,"packed copy needs an unpacked mirrored inline volume");
  auto next=current;
  next.identity=target;
  next.packed_inodes=true;
  struct OwnedProjection {
    PagedObjectStoreSnapshot source;
    IndexedInodeProjection projection;
    OwnedProjection(PagedObjectStoreSnapshot snapshot,IndexedVolumeRoot root):
        source(std::move(snapshot)),projection(source,root) {}
  };
  const auto owned=std::make_shared<OwnedProjection>(std::move(source),current);
  return {kIndexedInodePageObject,encode_root(next),
      [owned](std::uint64_t id){return owned->projection.group(id);},
      [owned](std::uint64_t after){return owned->projection.next(after);}};
}

NativePackedInodeMigrationStep advance_indexed_packed_inode_migration(PagedObjectStoreWriter& writer,
    const PagedObjectStoreSnapshot& source,IndexedVolumeRoot& current,std::uint64_t after,
    std::uint64_t maximum_write_bytes) {
  const auto last=current.next_inode-1;
  if(!source.info().mirrored_payloads || after>=last || last==1)return {after,0,0,true};
  const auto require_healthy=[&] {
    const auto info=source.info();
    if(info.degraded_roots || info.degraded_metadata)
      fail(Code::storage_failure,"packed inode migration needs healthy metadata");
    if(info.degraded_payloads)
      fail(Code::replica_repair_pending,"packed inode migration needs verified payload repair");
  };
  require_healthy();
  const NativeNameIndex index(source);
  if(decode_root(required(source,namespace_object,root_size))!=current ||
      index.kind()!=index_kind(current) || index.size()!=index_entries(current))
    fail(Code::corrupt,"packed inode migration source changed");

  auto group=scan_packed_inode_rows(source,current,after);
  require_healthy();
  if(!group)return {last,0,0,true};
  auto& rows=group->rows;
  NativePackedInodeMigrationStep result{group->scanned_through,0,0,group->scanned_through==last};
  // Amortize the page header and tree edits over multiple standalone rows.
  // A later compacted-size comparison decides whether this pays at volume scale.
  if(rows.size()<2)return result;
  auto next=current;
  next.packed_inodes=true;
  std::vector<StoreMutation> records;
  IndexedInodeUpdates updates(source,current,next,records);
  for(auto& [id,frame]:rows)updates.pack_standalone(id,std::move(frame));
  updates.flush_page();
  records.push_back({namespace_object,false,encode_root(next)});
  require_healthy();
  try {
    result.write_bytes_upper_bound=writer.commit_with_write_budget(records,maximum_write_bytes).write_bytes_upper_bound;
  }catch(const PagedStoreCapacityError& error) {
    if(writer.poisoned())fail(Code::storage_failure,"packed inode migration failed after admission");
    throw NativeFsError(Code::limit,error.what(),error.append_shortfall_bytes());
  }
  current=next;
  result.packed_inodes=rows.size();
  return result;
}

NativeDirectoryBackfillStep advance_indexed_directory_backfill(PagedObjectStoreWriter& writer,
    const PagedObjectStoreSnapshot& source,IndexedVolumeRoot& current,IndexedDirectoryBackfill& work,
    IndexedContentWatch watched) {
  IndexedVolumeTransaction transaction(source,current,watched);
  const auto step=transaction.prepare_directory_backfill(work);
  if(step==NativeDirectoryBackfillStep::published) {
    (void)transaction.finish(writer,current);
    work.stack.pop_back();
  }
  return step;
}

namespace {
auto extent_coordinate(NativeExtentSelection selection) noexcept {
  return std::pair{selection.inode,selection.extent_index};
}
PagedStoreInfo check_group_storage(const PagedObjectStoreSnapshot& source) {
  const auto info=source.info();
  if(!info.mirrored_payloads || info.degraded_roots || info.degraded_metadata || info.degraded_payloads)
    fail(Code::storage_failure,"indexed shared-base work requires healthy mirrored storage");
  return info;
}
void check_group_root(const PagedObjectStoreSnapshot& source,const NativeNameIndex& index,
    const IndexedVolumeRoot& root) {
  if(decode_root(required(source,namespace_object,root_size))!=root ||
      index.kind()!=index_kind(root) || index.size()!=index_entries(root))
    fail(Code::corrupt,"indexed shared-base checkpoint differs");
}
}

IndexedSharedBasePreparation::IndexedSharedBasePreparation(const PagedObjectStoreSnapshot& source,
    IndexedVolumeRoot root,NativeExtentSelection base,std::span<const NativeExtentSelection> members,
    std::span<const NativeContentToken> expected,bool allow_subset,bool packed_only,bool compare_packed_pair)
    :source_(source),original_(root),allow_subset_(allow_subset),packed_only_(packed_only),
      compare_packed_pair_(compare_packed_pair) {
  if(members.size()>=kStoreMaxObjects)fail(Code::limit,"indexed shared-base selection budget");
  members_.reserve(members.size()+1);
  members_.push_back(Member{base});
  for(const auto selected:members)members_.push_back(Member{selected});
  const auto coordinate=[](const Member& member){return extent_coordinate(member.selected);};
  std::ranges::sort(members_,{},coordinate);
  const auto duplicates=std::ranges::unique(members_,{},coordinate);
  members_.erase(duplicates.begin(),duplicates.end());
  const auto base_position=std::ranges::lower_bound(members_,extent_coordinate(base),{},coordinate);
  base_index_=static_cast<std::size_t>(base_position-members_.begin());
  if(!expected.empty()) {
    if(expected.size()!=members_.size())fail(Code::invalid_operation,"incomplete indexed candidate bindings");
    for(const auto& binding:expected) {
      const auto key=extent_coordinate(binding.extent);
      const auto found=std::ranges::lower_bound(members_,key,{},coordinate);
      if(found==members_.end() || coordinate(*found)!=key || found->object || !binding.object || !binding.revision)
        fail(Code::invalid_operation,"invalid indexed candidate binding");
      found->object=binding.object;found->generation=binding.revision;
      found->reuse_bound_base=binding.exact_base;
    }
  }
  progress_.total_members=members_.size();
  if(members_.size()<2)progress_.phase=NativeSharedBasePhase::declined;
}

bool IndexedSharedBasePreparation::watches_extent(std::uint64_t inode,std::uint64_t block) const noexcept {
  if(invalidated_)return false;
  const auto key=std::pair{inode,block};
  const auto member=std::ranges::lower_bound(members_,key,{},[](const Member& item){return extent_coordinate(item.selected);});
  return member!=members_.end() && extent_coordinate(member->selected)==key && !member->skipped;
}
bool IndexedSharedBasePreparation::watches_inode(std::uint64_t inode) const noexcept {
  if(invalidated_)return false;
  auto member=std::ranges::lower_bound(members_,inode,{},[](const Member& item){return item.selected.inode;});
  for(;member!=members_.end() && member->selected.inode==inode;++member)
    if(!member->skipped)return true;
  return false;
}

std::vector<std::byte> IndexedSharedBasePreparation::read_member(Member& member,bool find_reusable_anchor) {
  const auto [id,block]=member.selected;
  const auto inode=load_inode(source_,original_,id);
  if(inode.directory || inode.lifetime!=IndexedLifetime::linked)
    fail(Code::invalid_operation,"indexed shared-base selection requires a linked file");
  const auto object=index_->find(native_extent_key(id,block));
  if(member.object && object!=member.object)fail(Code::invalid_operation,"indexed candidate object changed");
  if(!object)fail(Code::not_found,"indexed shared-base selection is a sparse extent");
  if((*object&ordinal_mask)>=original_.next_extent)fail(Code::corrupt,"invalid selected extent ordinal");
  const auto metadata=source_.stat(*object);
  if(!metadata)fail(Code::corrupt,"indexed selected extent record is missing");
  if(member.generation && metadata->generation!=member.generation)
    fail(Code::invalid_operation,"indexed candidate generation changed");
  const bool reuse_bound_base=find_reusable_anchor && member.reuse_bound_base;
  IndexedSharedBaseRead bound;
  auto extent=decode_extent(source_,*index_,original_,*object,
      required(source_,*object,kNativeExtentBytes+extent_header),IndexedExtentOwner(inode),block,
      find_reusable_anchor && !reuse_bound_base,reuse_bound_base?&bound:nullptr);
  member.object=*object;
  member.generation=metadata->generation;
  member.previous_base=extent.base;
  member.payload_bytes=extent.payload().size();
  if(reuse_bound_base) {
    if(!bound.object || bound.object!=extent.base || !bound.generation || !bound.base)
      fail(Code::invalid_operation,"indexed candidate no longer refers to a shared base");
    reusable_anchor_=bound.object;
    reusable_generation_=bound.generation;
    return std::move(*bound.base).take_payload();
  }
  if(extent.reusable_anchor_generation) {
    reusable_anchor_=extent.base;
    reusable_generation_=extent.reusable_anchor_generation;
  }
  return full_extent(std::move(extent));
}

NativeSharedBaseProgress IndexedSharedBasePreparation::progress() const noexcept {
  auto result=progress_;
  result.reference_changed=reference_member_!=0;
  result.packed_pair_comparison=compare_packed_pair_;
  result.section_comparison=section_reference_.has_value() || prefixed_reference_.has_value() ||
      (!compare_packed_pair_ && search_ && search_->purpose==NativeSharedBaseSearchPurpose::section_comparison);
  result.owned_payload_bytes+=nominated_base_.size();
  if(section_reference_)result.owned_payload_bytes+=section_reference_->base.size()+section_reference_->frame_bytes;
  if(prefixed_reference_)result.owned_payload_bytes+=prefixed_reference_->frame_bytes;
  if(prefixed_sections_)result.owned_payload_bytes+=prefixed_sections_->frame_bytes;
  if(packed_reference_)result.owned_payload_bytes+=packed_reference_->base.capacity()+packed_reference_->frame_bytes;
  if(search_)result.owned_payload_bytes+=search_->bytes->base.size()+
      search_->bytes->members.size()*std::uint64_t(kNativeExtentBytes);
  return result;
}

std::size_t IndexedSharedBasePreparation::search_slot(std::size_t position) const noexcept {
  return position-search_->first-(base_index_>=search_->first && base_index_<position);
}

bool IndexedSharedBasePreparation::stage_search(std::size_t maximum_members,std::weak_ptr<const void>& owner_window,
    NativeSharedBaseSearchPurpose purpose) {
  if(packed_only_ || progress_.phase!=NativeSharedBasePhase::encoding_members || search_storage_unavailable_)return false;
  const auto first=progress_.completed_members;
  if(!search_) {
    const auto available=members_.size()-first-(base_index_>=first);
    const auto count=(std::min)(available,maximum_members);
    if(!count || !owner_window.expired())return false;
    if(compare_packed_pair_) {
      if(purpose!=NativeSharedBaseSearchPurpose::section_comparison || !packing_admitted_ ||
          first || count!=1 || available!=1 || reusable_anchor_)return false;
    } else if(purpose==NativeSharedBaseSearchPurpose::section_comparison &&
        (first || count!=available || (reusable_anchor_?!store_zstd_available():count<2)))return false;
    try {
      auto bytes=std::make_shared<NativeSharedBaseSearchWindow::Payload>();
      bytes->members.reserve(count);
      bytes->base=base_;
      bytes->whole_new_group=!first && count==available && !reusable_anchor_;
      owner_window=bytes;
      search_.emplace(SearchWindow{std::move(bytes),first,count,purpose});
    }catch(const std::bad_alloc&){
      search_storage_unavailable_=true;
      return false;
    }
  }
  auto& window=*search_;
  auto& staged=window.bytes->members;
  if(window.purpose!=purpose || window.first!=first || maximum_members<window.member_count || staged.size()==window.member_count)
    return false;
  auto next=first+staged.size();
  if(base_index_>=first && base_index_<=next)++next;
  (void)check_group_storage(source_);
  auto bytes=read_member(members_[next],false);
  (void)check_group_storage(source_);
  staged.push_back(std::move(bytes));
  return true;
}

NativeSharedBaseSearchWindow IndexedSharedBasePreparation::search_window() const noexcept {
  NativeSharedBaseSearchWindow window;
  if(!invalidated_ && search_ && search_->purpose==NativeSharedBaseSearchPurpose::advice &&
      search_->bytes->members.size()==search_->member_count)
    window.payload_=search_->bytes;
  return window;
}

bool IndexedSharedBasePreparation::can_change_reference() const noexcept {
  return !progress_.completed_members && !reference_member_ && search_ && search_->bytes->whole_new_group &&
      search_->bytes->members.size()==search_->member_count;
}

void IndexedSharedBasePreparation::change_reference(std::uint32_t member) {
  if(!member)return;
  auto selected=search_->bytes->members[member-1];
  nominated_base_=std::move(base_);
  base_=std::move(selected);
  reference_member_=member;
}

bool IndexedSharedBasePreparation::price_reference() {
  if(!can_change_reference() || search_->member_count<2)return false;
  const auto members=static_cast<std::uint32_t>(search_->member_count);
  const auto candidates=static_cast<std::uint32_t>(std::bit_width(members+1));
  auto& progress=pricing_;
  if(progress.candidate>=candidates)return false;
  const auto reference=anchor_match::reference_member_at(progress.candidate,candidates,members);
  const auto peer=progress.peer+(progress.peer>=reference);
  const auto staged=[&](auto ordinal)->const Bytes& {
    return ordinal?search_->bytes->members[ordinal-1]:search_->bytes->base;
  };
  progress.total+=price_native_group_xor(staged(peer),staged(reference));
  if(++progress.peer==members) {
    if(!progress.candidate || progress.total<progress.best) {
      progress.best=progress.total;
      progress.selected=reference;
    }
    progress.peer=0;
    progress.total=0;
    if(++progress.candidate==candidates)change_reference(progress.selected);
  }
  return true;
}

void IndexedSharedBasePreparation::admit_variants(bool packing,bool staged_reference,bool automatic,
    bool assembled_prefix) noexcept {
  packing_admitted_=packing;
  automatic_compression_=automatic;
  assembled_prefix_admitted_=assembled_prefix;
  if(!assembled_prefix) {
    compare_section_prefix_=false;
    prefixed_sections_.reset();
  }
  if(!packing) {
    packed_reference_.reset();
    if(packed_only_ || compare_packed_pair_)progress_.phase=NativeSharedBasePhase::declined;
  }
  staged_reference_admitted_=staged_reference;
  if(!staged_reference && staged_reference_comparison_) {
    compare_sections_=false;
    compare_prefix_=false;
    compare_section_prefix_=false;
    staged_reference_comparison_=false;
    section_reference_.reset();
    prefixed_reference_.reset();
    prefixed_sections_.reset();
  }
}

bool IndexedSharedBasePreparation::stage_section_reference() {
  try {
    if(!section_reference_)section_reference_.emplace();
    auto& trial=*section_reference_;
    if(!trial.index) {
      if(trial.sampled<=search_->member_count) {
        const auto sample=trial.sampled++;
        auto position=base_index_;
        if(sample) {
          position=sample-1;
          if(position>=base_index_)++position;
        }
        if(!members_[position].skipped) {
          const auto& bytes=sample?search_->bytes->members[sample-1]:search_->bytes->base;
          trial.sections.sample(bytes);
        }
        return true;
      }
      trial.base=trial.sections.finish();
      if(trial.base.empty() || trial.base==base_) {
        section_reference_.reset();
        return false;
      }
      trial.frames.reserve(members_.size());
      trial.index.emplace(trial.base);
      return true;
    }
    const auto position=trial.frames.size();
    if(position==members_.size())return false;
    const auto& member=members_[position];
    if(member.skipped) {
      trial.frames.emplace_back();
      return true;
    }

    const auto& bytes=position==base_index_?search_->bytes->base:search_->bytes->members[search_slot(position)];
    auto frame=encode_native_group_member(bytes,trial.base,kNativeGroupBaseBit+1,1);
    if(auto copies=trial.index->encode(bytes,trial.base,kNativeGroupBaseBit+1,1,
        frame?frame->size():kNativeExtentBytes))frame=std::move(copies);
    if(!frame || root_size+base_size+trial.frame_bytes+extent_header+frame->size()>kStoreMaxTransactionBytes) {
      section_reference_.reset();
      return false;
    }
    if(!std::ranges::equal(decode_native_group_member(*frame,trial.base,NativeGroupMethod::anchor_copies),bytes)) {
      section_reference_.reset();
      return false;
    }
    auto& record=trial.frames.emplace_back(extent_header+frame->size());
    set_magic(record,member_magic);
    put(record,8,member.selected.inode);
    put(record,16,member.selected.extent_index);
    std::copy(frame->begin(),frame->end(),record.begin()+extent_header);
    trial.frame_bytes+=record.size();
    return true;
  }catch(const std::bad_alloc&) {
    // The independent representation remains available when optional work
    // cannot allocate its training or encoding scratch.
    section_reference_.reset();
    return false;
  }
}

bool IndexedSharedBasePreparation::stage_prefixed_reference(std::optional<PrefixedReference>& proposal,
    const SectionReference* sections) {
  if(!search_ || !store_zstd_available())return false;
  try {
    if(!proposal)proposal.emplace();
    auto& trial=*proposal;
    const auto position=trial.frames.size();
    if(position==members_.size()) {
      if(!trial.frame_bytes)proposal.reset();
      return false;
    }
    const auto& bytes=position==base_index_?search_->bytes->base:search_->bytes->members[search_slot(position)];
    const auto& member=members_[position];
    const auto& incumbent=sections?sections->frames[position]:member.frame;
    const auto& base=sections?sections->base:base_;
    auto& frame=trial.frames.emplace_back();
    if(incumbent.size()<=extent_header+kNativeGroupMemberHeaderBytes)return true;
    const auto limit=incumbent.size()-extent_header;
    const auto encoded=encode_native_group_prefix(bytes,base,kNativeGroupBaseBit+1,1,limit);
    if(!encoded)return true;
    if(!std::ranges::equal(decode_native_group_member(*encoded,base,NativeGroupMethod::prefixed_zstd),bytes)) {
      proposal.reset();
      return false;
    }
    frame.resize(extent_header+encoded->size());
    set_magic(frame,member_magic);
    put(frame,8,member.selected.inode);
    put(frame,16,member.selected.extent_index);
    std::copy(encoded->begin(),encoded->end(),frame.begin()+extent_header);
    trial.frame_bytes+=frame.size();
    return true;
  }catch(const std::exception&) {
    proposal.reset();
    return false;
  }
}

bool IndexedSharedBasePreparation::stage_packed_reference() {
  if(!packed_reference_)return false;
  try {
    auto& trial=*packed_reference_;
    if(trial.sampled<members_.size()) {
      const auto position=trial.sampled++;
      const auto& member=members_[position];
      if(!position)trial.base.reserve(kNativeExtentBytes);
      if(!member.skipped) {
        const auto& bytes=position==base_index_?search_->bytes->base:search_->bytes->members[search_slot(position)];
        trial.base.insert(trial.base.end(),bytes.begin(),bytes.begin()+static_cast<std::ptrdiff_t>(member.payload_bytes));
      }
      if(trial.sampled==members_.size())trial.base.resize(kNativeExtentBytes);
      return true;
    }
    const auto position=trial.frames.size();
    if(position==members_.size())return false;
    const auto& member=members_[position];
    if(member.skipped) {
      // Keep frame slots aligned with the original selection.
      trial.frames.emplace_back();
      return true;
    }
    const auto& bytes=position==base_index_?search_->bytes->base:search_->bytes->members[search_slot(position)];
    if(root_size+base_size+trial.frame_bytes+packed_slice_size>kStoreMaxTransactionBytes) {
      packed_reference_.reset();
      return false;
    }
    const auto expected=std::span(bytes).first(member.payload_bytes);
    trial.frames.push_back(make_packed_slice(member.selected,trial.slice_offset,expected,trial.base));
    trial.frame_bytes+=packed_slice_size;
    trial.slice_offset+=expected.size();
    return true;
  }catch(const std::bad_alloc&) {
    packed_reference_.reset();
    return false;
  }
}

bool IndexedSharedBasePreparation::advance_packed_group() {
  using Phase=NativeSharedBasePhase;
  if(progress_.phase==Phase::reading_base) {
    index_.emplace(source_);
    check_group_root(source_,*index_,original_);
    packed_reference_.emplace().base.resize(kNativeExtentBytes);
    progress_.phase=Phase::encoding_members;
  }
  auto& trial=*packed_reference_;
  auto& member=members_[progress_.completed_members];
  const auto bytes=read_member(member,false);
  (void)check_group_storage(source_);
  if(member.previous_base || !member.payload_bytes || member.payload_bytes>trial.base.size()-trial.slice_offset) {
    packed_reference_.reset();
    progress_.phase=Phase::declined;
    return true;
  }
  const auto expected=std::span(bytes).first(member.payload_bytes);
  std::ranges::copy(expected,trial.base.begin()+static_cast<std::ptrdiff_t>(trial.slice_offset));
  trial.frames.push_back(make_packed_slice(member.selected,trial.slice_offset,expected,trial.base));
  trial.frame_bytes+=packed_slice_size;
  trial.slice_offset+=expected.size();
  if(++progress_.completed_members<members_.size())return false;
  progress_.phase=Phase::ready;
  return true;
}

bool IndexedSharedBasePreparation::advance(std::span<const NativeSharedBaseCopyRange> advice,
    const NativeSharedBaseSearchReply* reply) {
  using Phase=NativeSharedBasePhase;
  if(invalidated_)fail(Code::invalid_operation,"selected indexed shared-base content changed");
  if(progress_.phase==Phase::ready || progress_.phase==Phase::declined)return true;
  (void)check_group_storage(source_);
  if(packed_only_)return advance_packed_group();
  if(progress_.phase==Phase::reading_base) {
    index_.emplace(source_);
    check_group_root(source_,*index_,original_);
    base_=read_member(members_[base_index_],true);
    (void)check_group_storage(source_);
    progress_.owned_payload_bytes=base_.size();
    progress_.phase=Phase::encoding_members;
    return false;
  }
  if(compare_packed_pair_ && progress_.completed_members<members_.size() &&
      (!search_ || search_->bytes->members.size()!=1)) {
    // Leave this pair eligible for the ordinary packing pass.
    progress_.phase=Phase::declined;
    return true;
  }

  if(progress_.completed_members==members_.size()) {
    if(stage_packed_reference())return false;
    if(compare_sections_) {
      if(stage_section_reference())return false;
      compare_sections_=false;
      if(section_reference_) {
        section_reference_->index.reset();
        compare_section_prefix_=assembled_prefix_admitted_;
      }
    }
    if(compare_section_prefix_) {
      if(stage_prefixed_reference(prefixed_sections_,&*section_reference_))return false;
      compare_section_prefix_=false;
    }
    if(compare_prefix_ && stage_prefixed_reference(prefixed_reference_))return false;
    search_.reset();
    progress_.phase=Phase::ready;
    return true;
  }
  const auto position=progress_.completed_members;
  auto& member=members_[position];
  const auto is_base=position==base_index_;
  const bool same_window=reply && search_ && reply->window.payload_==search_->bytes;
  if(same_window && can_change_reference() && reply->reference_member<=search_->member_count &&
      reply->body_method==NativePackedGroupMethod::sparse_xor && reply->packed_bodies.size()==search_->member_count)
    change_reference(reply->reference_member);
  Bytes owned;
  std::span<const std::byte> bytes=reference_member_?nominated_base_:base_,packed_body{};
  auto body_method=NativePackedGroupMethod::xor_planes;
  NativePackedGroupCheck* packed_check=nullptr;
  if(!is_base) {
    const auto slot=search_?search_slot(position):0;
    if(search_ && slot<search_->bytes->members.size()) {
      bytes=search_->bytes->members[slot];
      if(same_window && reply->reference_member==reference_member_) {
        if(reply->copies.size()==search_->member_count)advice=reply->copies[slot];
        if(reply->packed_bodies.size()==search_->member_count) {
          packed_body=reply->packed_bodies[slot];
          body_method=reply->body_method;
          if(reply->packed_checks.size()==search_->member_count)packed_check=&reply->packed_checks[slot];
        }
      }
      else if(same_window && reply->packed_checks.size()==search_->member_count)
        reply->packed_checks[slot]=NativePackedGroupCheck::invalid;
    } else {
      owned=read_member(member,false);
      bytes=owned;
    }
  }
  (void)check_group_storage(source_);
  if(body_method==NativePackedGroupMethod::collective && !packed_body.empty()) {
    if(const auto body=parse_collective_group_body(packed_body)) {
      body_method=body->method;
      packed_body=body->bytes;
    } else {
      if(packed_check)*packed_check=NativePackedGroupCheck::invalid;
      packed_check=nullptr;
      packed_body={};
    }
  }
  if(!reusable_anchor_ || member.previous_base!=reusable_anchor_) {
    // The private placeholder binds no stored dependency. The final anchor
    // identity and generation come from the live transaction at finish.
    auto encoded=encode_native_group_member(bytes,base_,kNativeGroupBaseBit+1,1);
    std::uint32_t capability=3;
    bool selected_advice=false;
    if(!is_base && !advice.empty()) {
      if(auto candidate=encode_native_group_copies(bytes,base_,kNativeGroupBaseBit+1,1,advice,
          encoded?encoded->size():kNativeExtentBytes)) {
        encoded=std::move(candidate);
        capability=anchor_copy_capability;
        selected_advice=true;
      }
    }
    const auto xor_limit=encoded?encoded->size():kNativeExtentBytes;
    const bool sparse_advice=body_method==NativePackedGroupMethod::sparse_xor;
    const auto xor_body=body_method==NativePackedGroupMethod::xor_planes?packed_body:std::span<const std::byte>{};
    auto checked=sparse_advice?check_native_group_sparse_xor_body(packed_body,bytes,base_,kNativeGroupBaseBit+1,1,xor_limit):
        check_native_group_xor_body(xor_body,bytes,base_,kNativeGroupBaseBit+1,1,xor_limit,true);
    if(packed_check && (sparse_advice || body_method==NativePackedGroupMethod::xor_planes))*packed_check=checked.check;
    const bool checked_packed=checked.frame.has_value();
    auto packed=std::move(checked.frame);
    auto xor_method=checked.method;
    if(checked.check!=NativePackedGroupCheck::verified || (sparse_advice && !packed)) {
      packed=encode_native_group_xor(bytes,base_,kNativeGroupBaseBit+1,1,xor_limit);
      if(checked.check!=NativePackedGroupCheck::verified) {
        if(auto sparse=encode_native_group_sparse_xor(bytes,base_,kNativeGroupBaseBit+1,1,
            packed?packed->size():xor_limit)) {
          packed=std::move(sparse);
          xor_method=NativeGroupMethod::sparse_xor;
        }
      }
    }
    if(packed) {
      encoded=std::move(packed);
      capability=xor_method==NativeGroupMethod::sparse_xor?sparse_xor_capability:packed_xor_capability;
      selected_advice=checked_packed;
    }
    if(!is_base || reference_member_) {
      const auto delta_limit=encoded?encoded->size():kNativeExtentBytes;
      const auto delta_body=body_method==NativePackedGroupMethod::modular_delta?packed_body:std::span<const std::byte>{};
      auto checked_delta=check_native_group_delta_body(delta_body,bytes,base_,kNativeGroupBaseBit+1,1,delta_limit);
      if(packed_check && body_method==NativePackedGroupMethod::modular_delta)*packed_check=checked_delta.check;
      const bool advised_delta=checked_delta.frame.has_value();
      auto delta=std::move(checked_delta.frame);
      if(!delta)delta=encode_native_group_delta(bytes,base_,kNativeGroupBaseBit+1,1,delta_limit);
      if(delta) {
        encoded=std::move(delta);
        capability=modular_delta_capability;
        selected_advice=advised_delta;
      }
    }
    const auto limit=encoded?encoded->size():kNativeExtentBytes;
    if(limit>kNativeGroupCopyMinimumBytes) {
      if(!anchor_index_)anchor_index_.emplace(base_);
      if(auto shifted=anchor_index_->encode(bytes,base_,kNativeGroupBaseBit+1,1,limit)) {
        encoded=std::move(shifted);
        capability=anchor_copy_capability;
        selected_advice=false;
      }
    }
    if(!encoded) {
      if(allow_subset_) {
        member.skipped=true;
        return complete_member();
      }
      anchor_index_.reset();
      search_.reset();
      progress_.phase=Phase::declined;
      return true;
    }
    const auto packed_advice=selected_advice && (capability==packed_xor_capability || capability==modular_delta_capability ||
        (sparse_advice && capability==sparse_xor_capability));
    if(!packed_advice &&
        !std::ranges::equal(decode_native_group_member(*encoded,base_,available_group_method(capability)),bytes))
      fail(Code::corrupt,"indexed shared-base private CPU comparison failed");
    group_capability_=(std::max)(group_capability_,capability);
    if(selected_advice)++progress_.selected_advice_members;
    member.advised=selected_advice;
    const auto frame_bytes=extent_header+encoded->size();
    const auto committed_input=root_size+(reusable_anchor_?0:base_size)+progress_.owned_payload_bytes-base_.size();
    if(frame_bytes>kStoreMaxTransactionBytes-committed_input)
      fail(Code::limit,"indexed shared-base staging input budget");
    member.frame.resize(frame_bytes);
    set_magic(member.frame,member_magic);
    put(member.frame,8,member.selected.inode);
    put(member.frame,16,member.selected.extent_index);
    std::copy(encoded->begin(),encoded->end(),member.frame.begin()+extent_header);
    progress_.owned_payload_bytes+=frame_bytes;
  }
  return complete_member();
}

bool IndexedSharedBasePreparation::complete_member() {
  using Phase=NativeSharedBasePhase;
  ++progress_.completed_members;
  const bool complete_window=search_ && search_->bytes->members.size()==search_->member_count &&
      search_->first==0 && search_->member_count+1==members_.size();
  if(search_ && !complete_window && search_slot(progress_.completed_members)>=search_->bytes->members.size())
    search_.reset();
  if(progress_.completed_members!=members_.size())return false;

  anchor_index_.reset();
  if(complete_window) {
    const auto retained=members_.size()-static_cast<std::size_t>(std::ranges::count(members_,true,&Member::skipped));
    const bool reserved=!compare_packed_pair_ && search_->purpose==NativeSharedBaseSearchPurpose::section_comparison;
    const auto header=extent_header+kNativeGroupMemberHeaderBytes;
    if(retained>=2 && (reserved || staged_reference_admitted_)) {
      // Compare against the members that would actually be published.
      const auto minimum=base_.size()+retained*header;
      compare_sections_=!reusable_anchor_ &&
          progress_.owned_payload_bytes>=minimum+source_.isolation_unit();
      // Automatic compression can try small improvements on the same base.
      // A few bytes at a bank boundary can release a whole protected pair.
      compare_prefix_=(automatic_compression_ || reusable_anchor_ || compare_sections_) && store_zstd_available() &&
          std::ranges::any_of(members_,[&](const auto& member){return member.frame.size()>header;});
      staged_reference_comparison_=!reserved && (compare_sections_ || compare_prefix_);
    }
    if(retained>=2 && packing_admitted_ && !reusable_anchor_) {
      std::size_t bytes=0;
      for(const auto& member:members_) {
        if(member.skipped)continue;
        if(!member.payload_bytes || member.payload_bytes>kNativeExtentBytes-bytes) {
          bytes=0;
          break;
        }
        bytes+=member.payload_bytes;
      }
      if(bytes)packed_reference_.emplace();
    }
    if(compare_sections_ || compare_prefix_ || packed_reference_)return false;
  }
  search_.reset();
  progress_.phase=Phase::ready;
  return true;
}

NativeSharedBaseCommit IndexedSharedBasePreparation::finish(PagedObjectStoreWriter& writer,
    const PagedObjectStoreSnapshot& source,IndexedVolumeRoot& current) {
  if(invalidated_ || progress_.phase!=NativeSharedBasePhase::ready)
    fail(Code::invalid_operation,"indexed shared-base preparation is stale or incomplete");
  const auto before=check_group_storage(source);
  const NativeNameIndex index(source);
  check_group_root(source,index,current);

  NativeSharedBaseCommit result;
  result.transaction.storage=native_paged_info(before);
  result.transaction.sequence=current.sequence;
  if(current.sequence==(std::numeric_limits<std::uint64_t>::max)() ||
      before.generation>(std::numeric_limits<std::uint64_t>::max)()-2)
    fail(Code::limit,"indexed shared-base generation exhausted");
  auto next=current;
  next.format=(std::max)(current.format,packed_only_?packed_slice_capability:group_capability_);
  ++next.sequence;
  auto anchor=reusable_anchor_,generation=reusable_generation_;
  const bool new_anchor=!anchor;
  if(new_anchor) {
    if(next.next_extent==kNativeIndexedInodeLimit)fail(Code::limit,"indexed shared-base identity exhausted");
    anchor=kNativeIndexedDataObject|next.next_extent++;
    if(source.stat(anchor))fail(Code::corrupt,"indexed shared-base identity already exists");
    generation=before.generation+1;
    ++next.shared_bases;
  } else {
    const auto metadata=source.stat(anchor);
    if(!metadata || metadata->generation!=generation)
      fail(Code::corrupt,"selected indexed shared base changed");
    const auto existing=required(source,anchor,base_size);
    verify_base_frame(existing);
    if(!std::ranges::equal(base_,std::span(existing).subspan(base_magic.size())))
      fail(Code::corrupt,"selected indexed shared base bytes differ");
  }

  std::vector<StoreMutation> records;
  std::vector<NativeNameEdit> edits;
  RetiredGroupReferences retired;
  auto* direct_pack=packed_only_?&packed_reference_.value():nullptr;
  std::optional<IndexedInodeInput> selected_inode;
  for(std::size_t i=0;i<members_.size();++i) {
    auto& member=members_[i];
    if(member.skipped) {
      result.skipped_objects.push_back(member.object);
      continue;
    }
    ++result.members;
    const auto [id,block]=member.selected;
    // Members are in inode and extent order on this checked snapshot.
    if(!selected_inode || selected_inode->inode!=id)selected_inode=load_inode(source,current,id);
    const auto metadata=source.stat(member.object);
    if(selected_inode->directory || selected_inode->lifetime!=IndexedLifetime::linked ||
        index.find(native_extent_key(id,block))!=member.object || !metadata || metadata->generation!=member.generation)
      fail(Code::invalid_operation,"selected indexed shared-base binding changed");
    auto& frame=direct_pack?direct_pack->frames[i]:member.frame;
    if(frame.empty())continue;
    if(direct_pack) {
      put(frame,24,anchor);
      put(frame,32,generation);
    }else bind_native_group_member(std::span(frame).subspan(extent_header),anchor,generation,
        available_group_method(next.format));
    records.push_back({member.object,false,std::move(frame)});
    if(member.previous_base)retire_group_reference(member.previous_base,member.object,next,retired,edits);
    edits.push_back({native_group_reference_key(anchor,member.object),{},member.object});
    ++next.shared_members;
  }
  (void)check_group_storage(source);
  std::ranges::sort(result.skipped_objects);
  if(records.empty())return result;
  if(new_anchor) {
    Bytes frame(base_size);
    set_magic(frame,base_magic);
    const auto& plaintext=direct_pack?direct_pack->base:base_;
    std::copy(plaintext.begin(),plaintext.end(),frame.begin()+static_cast<std::ptrdiff_t>(base_magic.size()));
    records.push_back({anchor,false,std::move(frame)});
  }
  remove_unreferenced_bases(index,retired,next,records);
  validate_header_fields(next);
  records.push_back({namespace_object,false,encode_root(next)});
  auto proposed=NativeNameIndex::prepare_commit(source,edits,std::move(records),current.format<3);
  const auto replace_records=[&](std::span<const StoreMutation> original,std::map<std::uint64_t,Bytes>& replacements) {
    std::vector<StoreMutation> variant;
    std::uint64_t input=0;
    variant.reserve(original.size());
    for(const auto& mutation:original) {
      const auto replacement=replacements.find(mutation.id);
      if(replacement==replacements.end())variant.push_back(mutation);
      else variant.push_back({mutation.id,false,std::move(replacement->second)});
      input+=variant.back().bytes.size();
    }
    if(input>kStoreMaxTransactionBytes)variant.clear();
    return variant;
  };
  std::vector<StoreMutation> section,prefixed,packed;
  auto section_root=next,prefixed_root=next,packed_root=next;
  const auto alternate_reference=[&](auto& trial,IndexedVolumeRoot& root,bool slices)->std::vector<StoreMutation> {
    if(!new_anchor || !trial || trial->frames.size()!=members_.size())return {};
    try {
      std::map<std::uint64_t,Bytes> replacements;
      for(std::size_t i=0;i<members_.size();++i) {
        if(members_[i].skipped)continue;
        auto& frame=trial->frames[i];
        if(slices) {
          put(frame,24,anchor);
          put(frame,32,generation);
        } else bind_native_group_member(std::span(frame).subspan(extent_header),anchor,generation,NativeGroupMethod::anchor_copies);
        replacements.emplace(members_[i].object,std::move(frame));
      }
      auto& base=replacements[anchor];
      base.resize(base_size);
      set_magic(base,base_magic);
      std::copy(trial->base.begin(),trial->base.end(),base.begin()+static_cast<std::ptrdiff_t>(base_magic.size()));
      root.format=(std::max)(current.format,slices?packed_slice_capability:anchor_copy_capability);
      replacements.emplace(namespace_object,encode_root(root));

      return replace_records(proposed,replacements);
    }catch(const std::bad_alloc&) {
      return {};
    }
  };
  section=alternate_reference(section_reference_,section_root,false);
  if(!direct_pack)packed=alternate_reference(packed_reference_,packed_root,true);
  if(compare_packed_pair_ && packed.empty())return result;
  const auto prefix_variant=[&](std::span<const StoreMutation> original,std::optional<PrefixedReference>& trial,
      IndexedVolumeRoot& root)->std::vector<StoreMutation> {
    if(original.empty() || !trial || trial->frames.size()!=members_.size())return {};
    try {
      std::vector<StoreMutation> replacements;
      replacements.reserve(members_.size()+1);
      for(std::size_t i=0;i<members_.size();++i) {
        auto& frame=trial->frames[i];
        if(frame.empty())continue;
        if(frame.size()<extent_header)fail(Code::corrupt,"compatible group member frame is short");
        bind_native_group_member(std::span(frame).subspan(extent_header),anchor,generation,NativeGroupMethod::prefixed_zstd);
        const auto object=members_[i].object;
        const auto incumbent=std::ranges::find(original,object,&StoreMutation::id);
        if(incumbent==original.end() || incumbent->erase || !magic(incumbent->bytes,member_magic) ||
            incumbent->bytes.size()<extent_header || frame.size()>incumbent->bytes.size() ||
            !std::ranges::equal(std::span(frame).first(extent_header),std::span(incumbent->bytes).first(extent_header)))
          fail(Code::corrupt,"compatible group member binding differs");
        const auto incumbent_reference=read_native_group_header(std::span(incumbent->bytes).subspan(extent_header),
            NativeGroupMethod::prefixed_zstd);
        const auto after=read_native_group_header(std::span(frame).subspan(extent_header),NativeGroupMethod::prefixed_zstd);
        if(after.method!=NativeGroupMethod::prefixed_zstd ||
            incumbent_reference.base_id!=after.base_id || incumbent_reference.base_generation!=after.base_generation ||
            incumbent_reference.base_digest!=after.base_digest || incumbent_reference.decoded_digest!=after.decoded_digest)
          fail(Code::corrupt,"compatible group member content differs");
        if(frame!=incumbent->bytes)replacements.push_back({object,false,std::move(frame)});
      }
      if(replacements.empty())return {};
      root.format=(std::max)(root.format,prefixed_zstd_capability);
      replacements.push_back({namespace_object,false,encode_root(root)});
      return replacements;
    }catch(const std::bad_alloc&) {return {};}
  };
  prefixed=prefix_variant(proposed,prefixed_reference_,prefixed_root);
  auto section_prefixed_root=section_root;
  auto section_prefixed=prefix_variant(section,prefixed_sections_,section_prefixed_root);
  enum Variant : std::size_t { section_copy=1,packed_slice };
  (void)check_group_storage(source);
  std::size_t selected=0;
  std::vector<std::uint64_t> selected_compatible;
  try {
    PagedCompactedSizes sizes;
    // Each pair shares a fully checked base binding and object membership.
    // Choose actual outer costs within that family before comparing complete
    // protected allocation with a different base or packed representation.
    const std::array<PagedObjectStoreWriter::CompactedFamily,3> families{{
        {proposed,prefixed,0,2},{section,section_prefixed,1,4},{packed,{},3,3}}};
    const auto published=writer.commit_if_compacted_smaller(families,namespace_object,sizes,selected,selected_compatible);
    result.before_compacted_lower_bound=sizes.before;
    result.after_compacted_upper_bound=sizes.after_upper;
    if(!published)return result;
    result.transaction.storage=native_paged_info(*published);
  }catch(const PagedStoreCapacityError& error) {
    if(writer.poisoned())fail(Code::storage_failure,"indexed shared-base publication failed after admission");
    throw NativeFsError(Code::limit,error.what(),error.append_shortfall_bytes());
  }
  result.section_reference=selected==section_copy;
  result.packed_reference=packed_only_ || selected==packed_slice;
  const bool replaced_reference=result.section_reference || result.packed_reference;
  result.prefixed_zstd_members=selected_compatible.size();
  const auto replaced_advice=static_cast<std::size_t>(std::ranges::count_if(members_,[&](const Member& member) {
    return member.advised && std::ranges::binary_search(selected_compatible,member.object);
  }));
  result.advised_members=replaced_reference?0:progress_.selected_advice_members-replaced_advice;
  if(result.packed_reference)current=packed_root;
  else if(result.section_reference)current=selected_compatible.empty()?section_root:section_prefixed_root;
  else current=selected_compatible.empty()?next:prefixed_root;
  result.transaction.sequence=current.sequence;
  auto reference_index=base_index_;
  if(!replaced_reference && reference_member_) {
    const auto slot=static_cast<std::size_t>(reference_member_-1);
    reference_index=slot+(slot>=base_index_);
  }
  if(replaced_reference && members_[reference_index].skipped)
    reference_index=static_cast<std::size_t>(std::ranges::find(members_,false,&Member::skipped)-members_.begin());
  result.reference=members_[reference_index].selected;
  result.applied=true;
  return result;
}

NativeInodeStorageMutationCommit write_indexed_inode(PagedObjectStoreWriter& writer,
    const PagedObjectStoreSnapshot& source,IndexedVolumeRoot& current,std::uint64_t id,
    std::uint64_t offset,std::span<const std::byte> bytes,NativeInodeWriteOptions options,
    const NativeAutomaticMetadata& effect,std::span<const NativeLz4ExtentCandidate> candidates,
    IndexedContentWatch watched) {
  IndexedVolumeTransaction transaction(source,current,watched);
  return transaction.write_inode(writer,current,id,offset,bytes,options,effect,candidates);
}
NativeInodeStorageMutationCommit truncate_indexed_inode(PagedObjectStoreWriter& writer,
    const PagedObjectStoreSnapshot& source,IndexedVolumeRoot& current,std::uint64_t id,
    std::uint64_t size,const NativeAutomaticMetadata& effect,IndexedContentWatch watched) {
  IndexedVolumeTransaction transaction(source,current,watched);
  return transaction.truncate_inode(writer,current,id,size,effect);
}
NativeInodeAllocationInfo indexed_inode_allocation(const IndexedInodeInput& n) noexcept {
  return {{n.inode,n.size,n.modified,n.basic,n.directory,n.lifetime==IndexedLifetime::pending,
      indexed_detached(n.lifetime)},n.allocation};
}
std::optional<NativeBasicMetadata> updated_automatic_basic(const std::optional<NativeBasicMetadata>& previous,
    bool directory,const NativeAutomaticMetadata& effect) {
  const bool times=effect.set_access_time || effect.set_write_time || effect.set_change_time;
  const bool archive=effect.set_archive && !directory;
  if(!times && !archive)return {};
  if(!previous)fail(Code::invalid_operation,"automatic metadata needs existing basic metadata");
  auto value=*previous;
  if(archive)value.attributes|=0x20U;
  if(effect.set_access_time)value.last_access_time=effect.utc_time;
  if(effect.set_write_time)value.last_write_time=effect.utc_time;
  if(effect.set_change_time)value.change_time=effect.utc_time;
  return value;
}

bool indexed_volume_root(std::span<const std::byte> bytes) noexcept {return magic(bytes,root_magic);}
Bytes rebind_indexed_volume_root(IndexedVolumeRoot root,StoreIdentity identity) {
  root.identity=identity;
  validate_header_fields(root);
  return encode_root(root);
}
struct IndexedVolumeView::InodePageCache {
  struct Slot {
    std::uint64_t object=0;
    std::optional<Bytes> bytes;
    Slot* older=nullptr;
    Slot* newer=nullptr;
    std::size_t charge() const noexcept {return bytes?bytes->capacity():0;}
  };
  Slot single;
  std::unique_ptr<Slot[]> slots;
  Slot* oldest=nullptr;
  Slot* newest=nullptr;
  std::size_t slot_count=0;
  std::size_t page_budget=0,retained_bytes=0;
  const PagedObjectStoreSnapshot::AuditMetadataReads* audit_reads=nullptr;

  InodePageCache()=default;
  InodePageCache(const IndexedVolumeRoot& root,std::size_t scratch_bytes,
      const PagedObjectStoreSnapshot::AuditMetadataReads* reads=nullptr):audit_reads(reads) {
    if(!root.packed_inodes)return;
    const auto possible_pages=1+(root.next_inode-1)/inode_page_slots;
    if(scratch_bytes<=maximum_inode_page_bytes)return;
    scratch_bytes-=maximum_inode_page_bytes;
    // Reserve room for the slot table and at least one inode row per slot.
    // Admission below charges each retained frame's actual allocation.
    const auto capacity=scratch_bytes/(inode_page_header+indexed_inode_header_bytes+sizeof(Slot));
    const auto count=static_cast<std::size_t>((std::min)({root.inodes,possible_pages,std::uint64_t{capacity}}));
    if(count<2)return;
    try {
      slots=std::make_unique<Slot[]>(count);
      slot_count=count;
      page_budget=scratch_bytes-count*sizeof(Slot);
    }catch(const std::bad_alloc&) {
      // Cache allocation is optional. The checked single page still serves reads.
    }
  }

  void unlink(Slot& slot) noexcept {
    if(slot.older)slot.older->newer=slot.newer;
    else oldest=slot.newer;
    if(slot.newer)slot.newer->older=slot.older;
    else newest=slot.older;
  }
  void touch(Slot& slot) noexcept {
    slot.older=newest;
    slot.newer=nullptr;
    if(newest)newest->newer=&slot;
    else oldest=&slot;
    newest=&slot;
  }
  void evict(Slot& slot) noexcept {
    unlink(slot);
    retained_bytes-=slot.charge();
    slot=Slot{};
  }

  // Use the row before another lookup can evict its owning page.
  std::span<const std::byte> row(const PagedObjectStoreSnapshot& store,const IndexedVolumeRoot& root,
      std::uint64_t inode) {
    if(!root.packed_inodes || inode<=1)return {};
    const auto key=inode_page_object(inode);
    auto* slot=slot_count?&slots[(key&ordinal_mask)%slot_count]:nullptr;
    if(slot && slot->object==key) {
      if(slot!=newest) {
        unlink(*slot);
        touch(*slot);
      }
      return packed_inode_row(root,inode,slot->bytes);
    }
    if(single.object==key)return packed_inode_row(root,inode,single.bytes);
    const auto fetch_page=[&] {
      if(!audit_reads)return fetch(store,key,maximum_inode_page_bytes);
      try{return store.read_audit_frame(*audit_reads,key,maximum_inode_page_bytes);}
      catch(const std::bad_alloc&){throw;}
      catch(const std::exception&){fail(Code::storage_failure,"indexed object integrity or read failure");}
    };
    Slot loaded{key,fetch_page()};
    const auto charge=loaded.charge();
    if(slot && charge<=page_budget) {
      if(slot->object)evict(*slot);
      while(charge>page_budget-retained_bytes)evict(*oldest);
      retained_bytes+=charge;
      *slot=std::move(loaded);
      touch(*slot);
      return packed_inode_row(root,inode,slot->bytes);
    }
    single=std::move(loaded);
    return packed_inode_row(root,inode,single.bytes);
  }
  std::optional<IndexedInodeInput> read(const PagedObjectStoreSnapshot& store,const IndexedVolumeRoot& root,
      std::uint64_t inode) {
    const auto frame=row(store,root,inode);
    if(frame.empty())return {};
    return decode_packed_inode(root,inode,frame);
  }
};
IndexedVolumeView::IndexedVolumeView(const PagedObjectStoreSnapshot& store,std::span<const std::byte> root)
    :IndexedVolumeView(store,decode_root(root)) {}
IndexedVolumeView::IndexedVolumeView(const PagedObjectStoreSnapshot& store,IndexedVolumeRoot root)
    :store_(store),root_(root),index_(store) {
  validate_header_fields(root_);
  if(root_.identity!=store_.identity() || index_.kind()!=index_kind(root_) ||
      !root_.inodes || root_.inodes>=root_.next_inode || root_.extents>=root_.next_extent ||
      root_.shared_bases>=root_.next_extent-root_.extents ||
      root_.charged_extents<root_.extents ||
      root_.charged_extents>(std::numeric_limits<std::size_t>::max)() ||
      index_.size()!=index_entries(root_))
    fail(Code::corrupt,"wrong indexed root capability or counts");
  const auto directory=referenced_inode(1);
  if(root_.directory_backfill_complete && !directory.shape)
    fail(Code::corrupt,"completed indexed backfill lacks root shape");
}
IndexedInodeInput IndexedVolumeView::inode(std::uint64_t id) const {
  auto input=load_inode(store_,root_,id);
  if(input.lifetime==IndexedLifetime::retiring)fail(Code::not_found,"indexed inode is retired");
  return input;
}
NativeRetirementBacklog IndexedVolumeView::retirement_backlog(
    std::size_t maximum_inodes,const std::function<bool()>& should_yield) const {
  const auto queued=root_.retiring_inodes;
  NativeRetirementBacklog result{queued,0,queued};
  auto remaining=static_cast<std::size_t>((std::min)(queued,static_cast<std::uint64_t>(maximum_inodes)));
  if(!remaining)return result;
  InodePageCache inode_pages;
  const NativeNameIndex count_index(index_);
  const auto metadata=count_index.scoped_audit();
  auto after=retirement_domain;
  const auto list=[&](std::size_t limit) {
    try {
      return store_.list_page(after,limit);
    }catch(const std::bad_alloc&){throw;}
    catch(const std::runtime_error&){fail(Code::storage_failure,"indexed retirement marker read failed");}
  };
  while(remaining) {
    // A cooperative quote fetches only the next marker before the next yield point.
    if(should_yield && should_yield())return result;
    const auto count=should_yield?1:(std::min)(remaining,kStoreMaxObjects);
    const auto page=list(count);
    if(page.size()!=count)fail(Code::corrupt,"indexed retirement count exceeds its marker range");
    for(const auto& marker:page) {
      if(domain(marker.id)!=retirement_domain)
        fail(Code::corrupt,"indexed retirement count exceeds its marker range");
      // A foreground request may have arrived while the marker page was read.
      if(should_yield && should_yield())return result;
      const auto inode=referenced_inode(marker.id&ordinal_mask,InodeReference::allow_retiring,&inode_pages);
      if(inode.directory || inode.lifetime!=IndexedLifetime::retiring)
        fail(Code::corrupt,"indexed retirement marker has no retiring file");
      const auto extents=count_index.extent_count(inode.inode);
      if(!extents)fail(Code::corrupt,"indexed retirement has no remaining extents");
      result.minimum_batches=add(result.minimum_batches,(extents-1)/retirement_quantum);
    }
    after=page.back().id;
    result.inspected_inodes+=count;
    remaining-=count;
  }
  if(result.inspected_inodes==queued) {
    const auto next=list(1);
    if(!next.empty() && domain(next.front().id)==retirement_domain)
      fail(Code::corrupt,"indexed retirement marker range exceeds its count");
  }
  return result;
}
IndexedInodeInput IndexedVolumeView::referenced_inode(std::uint64_t id,InodeReference use,InodePageCache* pages) const {
  try {
    const auto directory=use==InodeReference::directory;
    auto entry=pages?load_inode(store_,root_,id,directory,[&]{return pages->read(store_,root_,id);}):
        load_inode(store_,root_,id,directory);
    if(use!=InodeReference::allow_retiring && entry.lifetime==IndexedLifetime::retiring)
      fail(Code::corrupt,"indexed reference selects a retired inode");
    return entry;
  }catch(const NativeFsError& error) {
    if(error.code()==Code::not_found)fail(Code::corrupt,"indexed reference has no inode");
    throw;
  }
}
IndexedInodeInput IndexedVolumeView::resolve(std::string_view path_value,std::string* spelling) const {
  const auto parsed=indexed_path_name(path_value,true);
  const auto& key=parsed.key;
  auto current=inode(1);
  for(std::size_t start=0;start<key.size();) {
    if(!current.directory)fail(Code::not_directory,"indexed path ancestor is a file");
    const auto separator=key.find('/',start),end=separator==std::string::npos?key.size():separator;
    const auto component=key.substr(start,end-start);
    const auto child=index_.find({current.inode,component});
    if(!child)throw NativeFsError(separator==std::string::npos?NativeFsError::MissingPath::name:
        NativeFsError::MissingPath::parent,"indexed path not found");
    auto entry=referenced_inode(*child,separator==std::string_view::npos?InodeReference::live:InodeReference::directory);
    if(indexed_detached(entry.lifetime) || entry.parent!=current.inode || name_key(entry.name)!=component)
      fail(Code::corrupt,"indexed name points to a different inode");
    if(spelling) {
      if(!spelling->empty())spelling->push_back('/');
      spelling->append(entry.name);
    }
    current=std::move(entry);
    start=end+1;
  }
  if(!root_.name_profile && parsed.utf16_units>240)
    fail(Code::corrupt,"indexed path exceeds the selected legacy name profile");
  return current;
}
std::string IndexedVolumeView::path(const IndexedInodeInput& input,bool include_spelling) const {
  if(indexed_detached(input.lifetime))return {};
  std::string result;
  if(include_spelling)result=input.name;
  const auto limit=root_.name_profile?kIndexedPathUnits:240;
  auto units=indexed_utf16_length(input.name);
  auto current=&input;
  IndexedInodeInput parent;
  for(unsigned depth=0;current->inode!=1;++depth) {
    if(depth==kIndexedPathDepth || units>limit ||
        index_.find({current->parent,name_key(current->name)})!=current->inode)
      fail(Code::corrupt,"indexed inode ancestry mismatch");
    parent=referenced_inode(current->parent,InodeReference::directory);
    if(!parent.directory || parent.lifetime!=IndexedLifetime::linked)
      fail(Code::corrupt,"indexed inode has an unavailable parent");
    if(parent.inode!=1) {
      units+=indexed_utf16_length(parent.name)+1;
      if(include_spelling)result=parent.name+"/"+result;
    }
    current=&parent;
  }
  return result;
}
NativeInodeState IndexedVolumeView::state(std::string_view path_value) const {
  std::string spelling;
  const auto selected=resolve(path_value,&spelling);
  return {file_info(selected,std::move(spelling)),selected.lifetime==IndexedLifetime::pending,false};
}
NativeInodeState IndexedVolumeView::state_inode(std::uint64_t id) const {
  const auto selected=inode(id);
  return {file_info(selected,path(selected)),selected.lifetime==IndexedLifetime::pending,
      indexed_detached(selected.lifetime)};
}
NativeInodeAllocationInfo IndexedVolumeView::allocation_inode(std::uint64_t id,bool verify_ancestry) const {
  const auto selected=inode(id);
  if(verify_ancestry)(void)path(selected,false);
  return indexed_inode_allocation(selected);
}
std::optional<NativeDirectoryRecordPage> IndexedVolumeView::directory_records(std::uint64_t directory,std::string_view after,
    std::size_t maximum,const std::function<bool(const NativeInodeState&)>& admit) const {
  const auto parent=inode(directory);
  // Resolve the owned handle and its ancestry in the same view as the page.
  if(!admit({file_info(parent,path(parent)),parent.lifetime==IndexedLifetime::pending,indexed_detached(parent.lifetime)}))
    return {};
  const auto key=after.empty() || after=="." || after==".."?std::string{}:indexed_component_key(after);
  if(!parent.directory)fail(Code::not_directory,"indexed enumeration of a file");
  NativeDirectoryRecordPage result;
  const auto rows=index_.list(directory,key,maximum,&result.more);
  if(!rows.empty() && parent.lifetime!=IndexedLifetime::linked)
    fail(Code::corrupt,"indexed deleted directory retains visible entries");
  result.entries.reserve(rows.size());
  InodePageCache pages;
  for(const auto& row:rows) {
    auto n=referenced_inode(row.value,InodeReference::live,&pages);
    if(indexed_detached(n.lifetime) || n.parent!=directory || name_key(n.name)!=row.key.name)
      fail(Code::corrupt,"indexed directory entry differs from inode");
    result.entries.push_back({std::move(n.name),indexed_inode_allocation(n)});
  }
  return result;
}
IndexedDirectoryPage IndexedVolumeView::list(std::uint64_t directory,std::string_view after,std::size_t maximum) const {
  const auto query=store_.scoped_query();
  IndexedDirectoryPage result;
  InodePageCache pages;
  result.after=append_list_page(listing_directory(directory),after,maximum,pages,result.entries);
  return result;
}
IndexedVolumeView::ListingDirectory IndexedVolumeView::listing_directory(std::uint64_t directory) const {
  const auto parent=inode(directory);
  if(!parent.directory)fail(Code::not_directory,"indexed enumeration of a file");
  auto prefix=path(parent);
  if(!prefix.empty())prefix.push_back('/');
  const auto units=indexed_utf16_length(prefix);
  const auto depth=static_cast<std::size_t>(std::count(prefix.begin(),prefix.end(),'/'));
  return {directory,parent.lifetime,std::move(prefix),units,depth};
}
// Append one checked name page to the caller's output. The continuation is
// exclusive; the caller owns the single decoded inode-page cache for its query.
std::optional<std::string> IndexedVolumeView::append_list_page(const ListingDirectory& directory,
    std::string_view after,std::size_t maximum,InodePageCache& pages,std::vector<NativeFileInfo>& output) const {
  bool more=false;
  auto records=index_.list(directory.inode,after,maximum,&more);
  if(!records.empty() && directory.lifetime!=IndexedLifetime::linked)
    fail(Code::corrupt,"indexed deleted directory retains visible entries");
  if(!records.empty() && directory.depth>=kIndexedPathDepth)
    fail(Code::corrupt,"indexed directory exceeds native path depth");
  const auto limit=root_.name_profile?kIndexedPathUnits:240;
  if(output.empty())output.reserve(records.size());
  for(const auto& record:records) {
    const auto child=referenced_inode(record.value,InodeReference::live,&pages);
    if(child.parent!=directory.inode || name_key(child.name)!=record.key.name ||
        directory.prefix_units+indexed_utf16_length(child.name)>limit)
      fail(Code::corrupt,"indexed directory entry differs from inode");
    output.push_back(file_info(child,directory.prefix+child.name));
  }
  if(more)return std::move(records.back().key.name);
  return {};
}
std::vector<NativeFileInfo> IndexedVolumeView::list_all(std::uint64_t directory) const {
  // All pages use the same immutable directory binding and single decoded
  // inode-page cache. Append directly without intermediate result vectors.
  // Each public page call still verifies its own ancestry and child bindings.
  const auto query=store_.scoped_query();
  const auto parent=listing_directory(directory);
  std::vector<NativeFileInfo> entries;
  InodePageCache pages;
  std::optional<std::string> after;
  do {
    after=append_list_page(parent,after?std::string_view(*after):std::string_view{},128,pages,entries);
  }while(after);
  return entries;
}
std::vector<Bytes> IndexedVolumeView::read_inode_ranges(std::span<const NativeInodeReadRange> ranges) const {
  const auto query=store_.scoped_query();
  InodePageCache pages;
  IndexedSharedBaseRead base;
  // Charge the requested output, not the possibly shortened EOF result.
  // A full batch retains the existing single-frame scratch fallback.
  std::size_t allowance=kNativeMaxReadBytes;
  for(const auto& range:ranges)allowance-=(std::min)(allowance,std::size_t(range.bytes));
  IndexedSharedBaseCache cache(allowance);
  auto* retained=ranges.size()>1 && cache.enabled()?&cache:nullptr;
  std::vector<Bytes> result;
  result.reserve(ranges.size());
  for(const auto& range:ranges) {
    const auto selected=load_inode(store_,root_,range.inode,false,[&]{return pages.read(store_,root_,range.inode);});
    result.push_back(read_with_base(selected,range.offset,range.bytes,base,retained,nullptr,nullptr));
  }
  return result;
}
std::vector<Bytes> IndexedVolumeView::read_inode_ranges_cached(std::span<const NativeInodeReadRange> ranges) const {
  // Keep the original request/error order. Only explicitly admitted packed
  // snapshots can retain multiple verified decoded inode pages for this query.
  if(!root_.packed_inodes || ranges.size()<2)return read_inode_ranges(ranges);
  std::size_t allowance=kNativeMaxReadBytes;
  for(const auto& range:ranges)allowance-=(std::min)(allowance,std::size_t(range.bytes));
  constexpr std::size_t maximum_cache=1024U*1024U;
  const auto grant=(std::min)(maximum_cache,allowance/4);
  // The existing cache reserves one maximum page; reserve one more for the
  // transient load beside its checked single-page fallback.
  if(grant<=2*maximum_inode_page_bytes)return read_inode_ranges(ranges);
  const auto scratch=grant-maximum_inode_page_bytes;
  const auto slots=(scratch-maximum_inode_page_bytes)/
      (inode_page_header+indexed_inode_header_bytes+sizeof(InodePageCache::Slot));
  const auto possible=1+(root_.next_inode-1)/inode_page_slots;
  if((std::min)({root_.inodes,possible,std::uint64_t{slots}})<2)return read_inode_ranges(ranges);
  const auto healthy=[](const PagedStoreInfo& info) noexcept {
    return info.mirrored_payloads && !info.degraded_roots && !info.degraded_metadata && !info.degraded_payloads;
  };
  const auto initial=store_.info();
  if(!healthy(initial))return read_inode_ranges(ranges);
  const auto backing=store_.backing_for_volume_head();
  const auto identity=store_.identity();
  const auto revision=[&] {
    try{return backing->content_revision();}
    catch(...){fail(Code::storage_failure,"indexed packed query revision unavailable");}
  };
  const auto admitted=revision();
  if(!admitted)return read_inode_ranges(ranges);
  const auto query=store_.scoped_query();
  InodePageCache pages(root_,scratch);
  // A known optional table allocation refusal leaves the checked single
  // page intact. Keep the more conservative split; no data was attempted.
  const bool entered=pages.slot_count>=2;
  IndexedSharedBaseRead base;
  IndexedSharedBaseCache cache(allowance-grant);
  auto* retained=cache.enabled()?&cache:nullptr;
  const auto check=[&] {
    if(!entered)return;
    const auto now=store_.info();
    if(!healthy(now) || store_.identity()!=identity || now.generation!=initial.generation ||
       now.checkpoint_generation!=initial.checkpoint_generation || now.physical_end!=initial.physical_end ||
       revision()!=admitted)fail(Code::storage_failure,"indexed packed query continuity changed");
  };
  std::vector<Bytes> result;
  result.reserve(ranges.size());
  for(const auto& range:ranges) {
    check();
    const auto selected=load_inode(store_,root_,range.inode,false,[&]{return pages.read(store_,root_,range.inode);});
    result.push_back(read_with_base(selected,range.offset,range.bytes,base,retained,nullptr,nullptr));
    check();
  }
  check();
  return result;
}
IndexedSharedBaseCache::IndexedSharedBaseCache(std::size_t budget) noexcept {
  constexpr auto tile=kNativeExtentBytes+sizeof(TiledMember);
  budget=(std::min)(budget,std::size_t{kNativeMaxReadBytes});
  if(budget>tile)capacity_=(budget-tile)/(base_size+sizeof(IndexedSharedBaseRead));
}
bool IndexedSharedBaseCache::bind(const PagedObjectStoreSnapshot& source) noexcept {
  if(!enabled())return false;
  const auto info=source.info();
  if(!info.mirrored_payloads || info.degraded_roots || info.degraded_metadata || info.degraded_payloads) {
    clear();
    return false;
  }
  const auto image=source.identity();
  if(checkpoint_!=info.generation || image_!=image) {
    clear();
    checkpoint_=info.generation;
    image_=image;
  }
  return true;
}

const IndexedSharedBaseRead* IndexedSharedBaseCache::find(std::uint64_t object,std::uint64_t generation) noexcept {
  const auto hit=std::ranges::find_if(frames_,[&](const auto& entry) {
    return entry.object==object && entry.generation==generation;
  });
  if(hit==frames_.end())return nullptr;
  std::rotate(hit,hit+1,frames_.end());
  return &frames_.back();
}

void IndexedSharedBaseCache::remember(IndexedSharedBaseRead& entry) noexcept {
  // Allocate only on a successful group decode; reserve metadata once so
  // geometric vector growth cannot consume the output-funded allowance.
  // Allocation refusal leaves the request-local verified frame usable.
  if(!enabled())return;
  if(frames_.size()==capacity_) {
    std::rotate(frames_.begin(),frames_.begin()+1,frames_.end());
    frames_.back()=std::move(entry);
  } else {
    (void)trim_members(frames_.size()+1,0);
    try {
      if(frames_.empty())frames_.reserve(capacity_);
      frames_.push_back(std::move(entry));
    } catch(const std::bad_alloc&){clear();return;}
  }
  entry={};
}

const Bytes* IndexedSharedBaseCache::find_tiled(std::uint64_t inode,std::uint64_t block,
    std::uint64_t object) const noexcept {
  if(member_.object!=object || member_.inode!=inode || member_.block!=block)return nullptr;
  return &member_.bytes;
}

void IndexedSharedBaseCache::remember_tiled(std::uint64_t inode,std::uint64_t block,
    std::uint64_t object,Bytes&& bytes) noexcept {
  member_={inode,block,object,std::move(bytes)};
}

std::optional<IndexedSharedBaseCache::DecodedMemberView> IndexedSharedBaseCache::find_member(
    std::uint64_t inode,std::uint64_t block,std::uint64_t object) noexcept {
  const auto hit=std::ranges::find_if(members_,[&](const auto& entry) {
    return entry.object==object && entry.inode==inode && entry.block==block;
  });
  if(hit==members_.end())return {};
  // A grouped CPU decode would revisit its verified base. Preserve that
  // exact base recency even when a decoded member saves the record read.
  if(hit->base && !find(hit->base,hit->generation))return {};
  std::rotate(hit,hit+1,members_.end());
  const auto& entry=members_.back();
  return DecodedMemberView{std::span<const std::byte>(entry.bytes).subspan(entry.payload_offset),entry.base};
}

bool IndexedSharedBaseCache::trim_members(std::size_t base_slots,std::size_t incoming) noexcept {
  // Reserve every original base metadata slot; only unoccupied base payload
  // allowance can hold decoded ordinary members, even before base allocation.
  const auto spare=(capacity_-base_slots)*base_size;
  const auto metadata=members_.capacity()*sizeof(CachedMember);
  if(metadata>spare) {
    std::vector<CachedMember>{}.swap(members_);
    return false;
  }
  if(incoming>spare-metadata)return false;
  auto bytes=incoming;
  for(const auto& member:members_)bytes+=member.bytes.capacity();
  auto first=members_.begin();
  while(bytes>spare-metadata)bytes-=(first++)->bytes.capacity();
  members_.erase(members_.begin(),first);
  return true;
}

void IndexedSharedBaseCache::remember_member(std::uint64_t inode,std::uint64_t block,std::uint64_t object,
    Bytes&& bytes,std::size_t payload_offset,std::uint64_t base,std::uint64_t generation) noexcept {
  if(!enabled() || payload_offset>bytes.size() || bytes.size()-payload_offset>kNativeExtentBytes ||
      bytes.capacity()>kNativeExtentBytes+extent_header)return;
  const auto spare=(capacity_-frames_.size())*base_size;
  if(members_.capacity()==0) {
    if(capacity_*sizeof(CachedMember)+bytes.capacity()>spare)return;
    try {members_.reserve(capacity_);}
    catch(const std::bad_alloc&){return;}
  }
  std::erase_if(members_,[&](const auto& entry) {
    return entry.object==object && entry.inode==inode && entry.block==block;
  });
  if(!trim_members(frames_.size(),bytes.capacity()))return;
  // Short or sparse members may reach the metadata limit first.
  if(members_.size()==members_.capacity())members_.erase(members_.begin());
  members_.push_back({inode,block,object,base,generation,std::move(bytes),payload_offset});
}

void IndexedSharedBaseCache::clear() noexcept {
  member_={};
  std::vector<CachedMember>{}.swap(members_);
  std::vector<IndexedSharedBaseRead>{}.swap(frames_);
  image_={};
  checkpoint_=0;
}

Bytes IndexedVolumeView::read(const IndexedInodeInput& selected,std::uint64_t offset,std::uint32_t bytes,
    IndexedSharedBaseCache* retained,NativeLz4ReadRoute* route,NativeGroupReadRoute* groups) const {
  IndexedSharedBaseRead base;
  return read_with_base(selected,offset,bytes,base,retained,route,groups);
}
Bytes IndexedVolumeView::read_with_base(const IndexedInodeInput& selected,std::uint64_t offset,std::uint32_t bytes,
    IndexedSharedBaseRead& cached_base,IndexedSharedBaseCache* retained,NativeLz4ReadRoute* route,
    NativeGroupReadRoute* groups) const {
  if(groups) {
    groups->decoded_tiled=false;
    groups->tiled_suffix_bytes=0;
    groups->ready_bytes=0;
  }
  if(selected.lifetime==IndexedLifetime::retiring)fail(Code::not_found,"indexed inode is retired");
  if(selected.directory)fail(Code::is_directory,"cannot read indexed directory");
  if(bytes>kNativeMaxReadBytes)fail(Code::limit,"indexed read budget");
  if(!bytes || offset>=selected.size)return {};
  const auto count=(std::min)(std::uint64_t(bytes),selected.size-offset);
  Bytes output(static_cast<std::size_t>(count));
  if(!selected.inline_data.empty()) {
    if(offset<selected.inline_data.size()) {
      const auto data=std::span(selected.inline_data).subspan(static_cast<std::size_t>(offset));
      std::ranges::copy(data.first((std::min)(data.size(),output.size())),output.begin());
    }
    return output;
  }
  const auto end=offset+count,first=offset/kNativeExtentBytes,last=(end-1)/kNativeExtentBytes;
  const auto start=native_extent_key(selected.inode,first?first-1:0);
  const auto range=index_.list(start.parent,first?std::string_view(start.name):std::string_view{},
      static_cast<std::size_t>(last-first+1));
  if(retained && !retained->bind(store_))retained=nullptr;
  // Explicit decode routes must still inspect their checked frame and
  // validate/retire any prepared result. The optional CPU member pool is
  // not a replacement for their contract or the dedicated tiled slot.
  const auto use_member_pool=!route && !groups;
  const IndexedExtentOwner owner(selected);
  auto tiled_end=offset;
  std::uint32_t tiled_bytes=0;
  const auto copy_payload=[&](std::uint64_t begin,std::span<const std::byte> data,bool tiled) {
    const auto from=(std::max)(begin,offset),to=(std::min)(end,begin+data.size());
    if(from<to)std::copy_n(data.begin()+static_cast<std::ptrdiff_t>(from-begin),
        static_cast<std::size_t>(to-from),output.begin()+static_cast<std::ptrdiff_t>(from-offset));
    if(groups && tiled) {
      const auto covered_end=begin+(std::min)(end-begin,std::uint64_t{kNativeExtentBytes});
      if(tiled_end!=from)tiled_bytes=0;
      tiled_bytes+=static_cast<std::uint32_t>(covered_end-from);
      tiled_end=covered_end;
      if(tiled_end==end)groups->tiled_suffix_bytes=tiled_bytes;
    }
  };
  for(const auto& entry:range) {
    const auto block=native_extent_block(entry.key.name);
    if(block>last)break;
    if((entry.value&ordinal_mask)>=root_.next_extent)
      fail(Code::corrupt,"indexed extent reference exceeds allocator");
    const auto begin=block*kNativeExtentBytes;
    if(groups && groups->ready) {
      auto& pending=*groups->ready;
      const auto within=(std::max)(begin,offset)-begin;
      auto* ready=pending.find(selected.inode,block,entry.value,within);
      const auto current_bytes=(std::min)(std::uint64_t{kNativeExtentBytes},selected.size-begin);
      if(ready && ready->logical_bytes==current_bytes && ready->method<=available_group_method(root_.format) &&
          store_.matches_group_read(ready->record,ready->base,*pending.metadata_,[&]{
            return (ready->base.object&ordinal_mask)<root_.next_extent &&
                index_.find(native_group_reference_key(ready->base.object,entry.value))==entry.value;
          })) {
        validate_payload(owner,block,ready->bytes);
        copy_payload(begin,ready->bytes,true);
        groups->ready_bytes+=pending.delivered(*ready,within,end-begin);
        continue;
      }
      // The prepared lookup may have found damage in the backing.
      if(ready && retained && !retained->bind(store_))retained=nullptr;
    }
    if(retained && first==last) {
      if(const auto* member=retained->find_tiled(selected.inode,block,entry.value)) {
        validate_payload(owner,block,*member);
        copy_payload(begin,*member,true);
        continue;
      }
      if(use_member_pool) {
        if(const auto member=retained->find_member(selected.inode,block,entry.value)) {
          // Keep the normal checked descriptor/backreference lookup order;
          // avoiding payload I/O must not evict the surrounding metadata path.
          if(!store_.stat(entry.value) || (member->base &&
              index_.find(native_group_reference_key(member->base,entry.value))!=entry.value))
            fail(Code::corrupt,"cached indexed extent association changed");
          if(retained->bind(store_)) {
            validate_payload(owner,block,member->payload);
            copy_payload(begin,member->payload,false);
            continue;
          }
          retained=nullptr;
        }
      }
    }
    std::optional<Bytes> record;
    try {
      record=store_.read_matching(entry.value,extent_header+kNativeExtentBytes,std::nullopt,route);
    }catch(const std::bad_alloc&){throw;}
    catch(const std::exception&){fail(Code::storage_failure,"indexed object integrity or read failure");}
    if(!record)fail(Code::corrupt,"indexed object reference missing");
    auto extent=decode_extent(store_,index_,root_,entry.value,std::move(*record),
        owner,block,false,&cached_base,retained);
    copy_payload(begin,extent.payload(),extent.tiled_group);
    if(extent.tiled_group) {
      if(groups)groups->decoded_tiled=true;
      // Preserve the final tile only when a following read can reuse it.
      if(retained && block==last && end-begin<kNativeExtentBytes && end<selected.size)
        retained->remember_tiled(selected.inode,block,entry.value,std::move(extent.data));
    } else if(use_member_pool && retained && block==last && end-begin<kNativeExtentBytes && end<selected.size) {
      retained->remember_member(selected.inode,block,entry.value,std::move(extent.data),extent.payload_offset,
          extent.base,extent.base_generation);
    }
  }
  if(retained)(void)retained->bind(store_);
  return output;
}
bool IndexedVolumeView::capture_native_lz4(const IndexedInodeInput& selected,std::uint64_t offset,
    std::size_t maximum_encoded,NativeLz4CapturedFrame& out) const {
  if(selected.directory || selected.lifetime!=IndexedLifetime::linked || offset>=selected.size)return false;
  const auto object=index_.find(native_extent_key(selected.inode,offset/kNativeExtentBytes));
  if(!object || (*object&ordinal_mask)>=root_.next_extent)return false;
  return store_.capture_native_lz4(*object,extent_header+kNativeExtentBytes,maximum_encoded,out);
}
std::vector<NativeLz4CapturedFrame> IndexedVolumeView::capture_native_lz4_range(
    const IndexedInodeInput& selected,std::uint64_t offset,std::uint32_t bytes,std::size_t maximum_encoded,
    std::size_t remaining_frame_bytes,const std::function<bool()>& interrupted,NativeLz4CapturePrefix* prefix) const {
  if(selected.directory || selected.lifetime!=IndexedLifetime::linked || offset>=selected.size ||
      offset%kNativeExtentBytes || !bytes || bytes>kNativeMaxReadBytes || !remaining_frame_bytes)return {};
  const auto end=offset+(std::min)(std::uint64_t(bytes),selected.size-offset);
  const auto first=offset/kNativeExtentBytes,last=(end-1)/kNativeExtentBytes;
  const auto start=native_extent_key(selected.inode,first?first-1:0);
  const auto range=index_.list(start.parent,first?std::string_view(start.name):std::string_view{},
      static_cast<std::size_t>(last-first+1));
  std::vector<NativeLz4CapturedFrame> frames;
  frames.reserve(range.size());
  std::size_t prefix_frames=0;
  for(const auto& entry:range) {
    if(interrupted && interrupted())return {};
    const auto block=native_extent_block(entry.key.name);
    if(block>last || !remaining_frame_bytes)break;
    if((entry.value&ordinal_mask)>=root_.next_extent)return {};
    NativeLz4CapturedFrame frame;
    if(store_.capture_native_lz4(entry.value,extent_header+kNativeExtentBytes,maximum_encoded,frame,
          remaining_frame_bytes)) {
      remaining_frame_bytes-=frame.key().decoded_bytes+frame.encoded().size();
      frames.push_back(std::move(frame));
      if(prefix && block-first<prefix->bytes/kNativeExtentBytes)++prefix_frames;
    }
  }
  const auto info=store_.info();
  if(info.degraded_roots || info.degraded_metadata || info.degraded_payloads ||
      (interrupted && interrupted()))return {};
  if(prefix)prefix->frames=prefix_frames;
  return frames;
}
std::unique_ptr<NativeGroupReadBatch> IndexedVolumeView::capture_group_range(
    const IndexedInodeInput& selected,std::uint64_t offset,std::uint32_t bytes,
    std::size_t remaining,const std::function<bool()>& interrupted) const {
  if(root_.format<packed_xor_capability || !root_.shared_members || selected.directory ||
      selected.lifetime!=IndexedLifetime::linked || offset>=selected.size || offset%kNativeExtentBytes ||
      !bytes || bytes>kNativeMaxReadBytes)return {};
  constexpr auto frame_limit=extent_header+kNativeExtentBytes-1;
  // Unfunded or ineligible probes can hold a member and base temporarily.
  constexpr auto scratch=frame_limit+base_size;
  if(remaining<=scratch)return {};
  remaining-=scratch;
  const auto descriptor=NativeGroupReadyReads::descriptor_bytes();
  const auto end=offset+(std::min)(std::uint64_t{bytes},selected.size-offset);
  const auto first=offset/kNativeExtentBytes,last=(end-1)/kNativeExtentBytes;
  const auto capacity=static_cast<std::size_t>((std::min)(last-first+1,
      std::uint64_t{remaining/(descriptor+kNativeExtentBytes)}));
  if(!capacity)return {};
  remaining-=capacity*descriptor;
  (void)check_group_storage(store_);
  const auto start=native_extent_key(selected.inode,first?first-1:0);
  const auto range=index_.list(start.parent,first?std::string_view(start.name):std::string_view{},
      static_cast<std::size_t>(last-first+1));
  auto batch=std::unique_ptr<NativeGroupReadBatch>(new NativeGroupReadBatch);
  batch->inode_=selected.inode;
  batch->members_.reserve(capacity);
  batch->bases_.reserve(capacity);
  for(const auto& entry:range) {
    if(interrupted && interrupted())return {};
    const auto block=native_extent_block(entry.key.name);
    if(block>last || batch->members_.size()==capacity || remaining<=kNativeExtentBytes)break;
    if((entry.value&ordinal_mask)>=root_.next_extent)return {};
    PagedGroupReadFrame member;
    if(!store_.capture_group_read_record(entry.value,frame_limit,std::nullopt,member) ||
        !magic(member.bytes,member_magic))continue;
    if(member.bytes.size()<=extent_header || get(member.bytes,8)!=selected.inode ||
        get(member.bytes,16)!=block)return {};
    const auto frame=std::span<const std::byte>(member.bytes).subspan(extent_header);
    const auto reference=read_native_group_header(frame,available_group_method(root_.format));
    if(!native_group_tiled(reference.method))continue;
    if(reference.base_id==entry.value || (reference.base_id&ordinal_mask)>=root_.next_extent ||
        index_.find(native_group_reference_key(reference.base_id,entry.value))!=entry.value)return {};
    const auto parameters=native_group_tile_parameters(frame,reference.method);
    const auto offsets=native_group_tile_offsets(frame.subspan(kNativeGroupMemberHeaderBytes),reference.method,parameters);
    const auto existing=std::ranges::find_if(batch->bases_,[&](const auto& base) {
      return base.record.object==reference.base_id && base.record.generation==reference.base_generation;
    });
    const auto base_index=static_cast<std::size_t>(existing-batch->bases_.begin());
    const auto cost=member.bytes.size()+kNativeExtentBytes+(existing==batch->bases_.end()?base_size:0);
    if(cost>remaining)continue;
    if(existing==batch->bases_.end()) {
      PagedGroupReadFrame base;
      if(!store_.capture_group_read_record(reference.base_id,base_size,reference.base_generation,base))return {};
      verify_base_frame(base.bytes);
      batch->bases_.push_back({base.record,NativeGroupBase(std::move(base.bytes),base_magic.size())});
    }
    if(batch->bases_[base_index].bytes.payload_digest()!=reference.base_digest)return {};
    const auto available=selected.size-extent_begin(IndexedExtentOwner(selected),block);
    const auto maximum=static_cast<std::uint32_t>((std::min)(available,std::uint64_t{kNativeExtentBytes}));
    member.bytes.erase(member.bytes.begin(),member.bytes.begin()+extent_header);
    batch->members_.push_back({member.record,block,maximum,base_index,reference.decoded_digest,
        reference.method,parameters,offsets,std::move(member.bytes)});
    remaining-=cost;
  }
  if(batch->members_.empty() || (interrupted && interrupted()))return {};
  (void)check_group_storage(store_);
  return batch;
}
std::optional<IndexedVolumeView::CheckedContent> IndexedVolumeView::locate_content(
    NativeExtentSelection extent,IndexedContentLookup lookup) const {
  (void)check_group_storage(store_);
  std::optional<std::uint64_t> object;
  if(lookup==IndexedContentLookup::first || lookup==IndexedContentLookup::after) {
    const auto start=lookup==IndexedContentLookup::first?std::nullopt:
        std::optional(native_extent_key(extent.inode,extent.extent_index));
    if(const auto entry=index_.next_extent(start)) {
      extent={entry->key.parent-kNativeIndexedInodeLimit,native_extent_block(entry->key.name)};
      object=entry->value;
    }
  } else object=index_.find(native_extent_key(extent.inode,extent.extent_index));
  (void)check_group_storage(store_);
  if(!object)return {};
  auto inode=referenced_inode(extent.inode,InodeReference::allow_retiring);
  NativeContentToken token{extent};
  if(inode.lifetime==IndexedLifetime::linked) {
    if(inode.directory || !inode.size || extent.extent_index>(inode.size-1)/kNativeExtentBytes ||
        (*object&ordinal_mask)>=root_.next_extent)
      fail(Code::corrupt,"invalid indexed content selection");
    const auto metadata=store_.stat(*object);
    if(!metadata)fail(Code::corrupt,"indexed content record is missing");
    token.object=*object;
    token.revision=token.content_revision=metadata->generation;
    token.stored_payload_bytes=metadata->stored_payload_bytes;
  }
  (void)check_group_storage(store_);
  return CheckedContent{token,std::move(inode)};
}
std::optional<NativeContentToken> IndexedVolumeView::content_at(NativeExtentSelection extent) const {
  if(const auto checked=locate_content(extent,IndexedContentLookup::exact))return checked->token;
  return {};
}
bool IndexedVolumeView::independent_pack_floor_reached(std::span<const NativeContentToken> members) const {
  if(members.size()<2 || root_.next_extent==kNativeIndexedInodeLimit ||
      std::ranges::any_of(members,[](const auto& token) {
        return !token.object || !token.revision || token.grouped || !token.standalone_bytes;
      }))return false;
  const auto anchor=kNativeIndexedDataObject|root_.next_extent;
  if(store_.stat(anchor))return false;
  const auto pages=index_.append_frontier(native_group_reference_key(anchor,members.front().object).parent);
  if(!pages || members.size()+pages->size()+3>kStoreMaxObjects)return false;
  std::vector<StoreMutation> changes;
  changes.reserve(members.size()+pages->size()+3);
  for(const auto& token:members) {
    const auto checked=content_at(token.extent);
    if(!checked || checked->object!=token.object || checked->revision!=token.revision)return false;
    changes.push_back({token.object,false,{}});
  }
  // Treat every terminal path page as retired and price changed payloads at
  // zero. The native namespace record still has its mandatory rebound size.
  for(const auto page:*pages)changes.push_back({page,true,{}});
  changes.push_back({kNativeNameIndexObject,false,{}});
  changes.push_back({anchor,false,{}});
  changes.push_back({namespace_object,false,Bytes(root_size)});
  const auto floor=store_.rebuilt_size_after(changes,namespace_object);
  (void)check_group_storage(store_);
  return floor.after_upper>=floor.before;
}
std::optional<IndexedContentSample> IndexedVolumeView::sample_content(NativeExtentSelection extent,
    IndexedContentLookup lookup,const std::function<bool(const NativeContentToken&)>& read_payload) const {
  const auto checked=locate_content(extent,lookup);
  if(!checked)return {};
  IndexedContentSample sample{checked->token,{}};
  // Coordinate, inode, and revision come from this same checked snapshot.
  if(sample.token.object && (!read_payload || read_payload(sample.token)))
    sample.payload=materialize_content(sample.token,checked->inode,lookup==IndexedContentLookup::published_reference);
  return sample;
}
Bytes IndexedVolumeView::materialize_content(NativeContentToken& token,const IndexedInodeInput& inode,
    bool published_reference) const {
  auto extent=decode_extent(store_,index_,root_,token.object,
      required(store_,token.object,extent_header+kNativeExtentBytes),
      IndexedExtentOwner(inode),token.extent.extent_index,!published_reference);
  (void)check_group_storage(store_);
  token.grouped=extent.base!=0;
  token.exact_base=false;
  token.packed_slice=extent.packed_slice;
  token.standalone_bytes=token.grouped?0:static_cast<std::uint32_t>(extent.payload().size());
  if(!token.grouped)return full_extent(std::move(extent));
  // A member whose bytes equal the base still supplies its existing feature.
  // Otherwise sample the first checked reverse reference once per shared base.
  if(!published_reference && !extent.reusable_anchor_generation) {
    const auto witnesses=index_.list(native_group_reference_key(extent.base,token.object).parent,{},1);
    (void)check_group_storage(store_);
    if(witnesses.empty())fail(Code::corrupt,"shared base lost its indexed references");
    if(witnesses.front().value!=token.object)
      return token.packed_slice?full_extent(std::move(extent)):Bytes{};
  }
  token.exact_base=true;
  // Match the member's logical layout, then fetch its protected base for
  // encoding. The assembled base can place shared sections at other offsets.
  return full_extent(std::move(extent));
}
std::uint64_t IndexedVolumeView::verify_namespace(const IndexedInodeInput& directory,std::size_t path_units,
    unsigned components,PagedObjectStoreSnapshot::AuditMetadataReads& reads,InodePageCache& pages,
    const std::function<void(const IndexedInodeInput&,bool,bool)>& visit) const {
  IndexedDirectoryShape expected;
  std::uint64_t reachable=1;
  const auto limit=root_.name_profile?kIndexedPathUnits:240;
  index_.visit_directory(directory.inode,[&](std::string_view key,std::uint64_t inode,std::uint64_t last_inode) {
    if(directory.lifetime!=IndexedLifetime::linked || components==kIndexedPathDepth)
      fail(Code::corrupt,"indexed directory contains unreachable children");
    if(!inode || inode>=root_.next_inode)fail(Code::corrupt,"indexed reference has no inode");
    bool verified=false;
    const auto [child,has_inline_data]=[&] {
      // Account each packed row during the complete verified inventory pass.
      if(const auto row=pages.row(store_,root_,inode);!row.empty()) {
        auto frame=decode_packed_inode_frame(root_,inode,row);
        return std::pair{std::move(frame.inode),!frame.inline_bytes.empty()};
      }
      const auto bytes=[&] {
        try {
          return store_.read_audit_metadata(reads,inode_domain|inode,inode_domain|(std::min)(last_inode,root_.next_inode-1),
              maximum_inode_bytes,verified);
        }catch(const std::bad_alloc&){throw;}
        catch(const std::exception&){fail(Code::storage_failure,"indexed object integrity or read failure");}
      }();
      if(!bytes)fail(Code::corrupt,"indexed reference has no inode");
      auto frame=decode_inode_frame_with_lifetime(store_,root_,inode,*bytes);
      return std::pair{std::move(frame.inode),!frame.inline_bytes.empty()};
    }();
    if(indexed_detached(child.lifetime) || child.parent!=directory.inode)
      fail(Code::corrupt,"indexed namespace child differs from its name binding");
    const auto name=indexed_path_name(child.name);
    if(name.key!=key)fail(Code::corrupt,"indexed namespace child differs from its name binding");
    const auto units=path_units+(components?1:0)+name.utf16_units;
    if(units>limit)fail(Code::corrupt,"indexed namespace path exceeds its profile");
    if(directory.shape) {
      if(child.directory && !child.shape)fail(Code::corrupt,"indexed directory shape has an unmeasured child");
      const auto suffix=child.shape?child.shape->bound():IndexedPathBound{};
      expected.replace({},child_path_bound(name.utf16_units,suffix));
    }
    visit(child,verified,has_inline_data);
    reachable=add(reachable,child.directory?verify_namespace(child,units,components+1,reads,pages,visit):1);
  });
  if(directory.shape && expected!=*directory.shape)
    fail(Code::corrupt,"indexed directory shape differs from its children");
  return reachable;
}

void IndexedVolumeView::verify_inventory(bool published,const IndexedReopenAdmission& admission) const {
  // Related lookups share the bounded scratch cache for this audit. The
  // verified object walk still checks both copies directly.
  const auto query=store_.scoped_query();
  const auto names=index_.scoped_audit();
  auto remaining_name_pages=index_.verify_reachable_pages();
  std::uint64_t inodes=0,extents=0,charged=0,lifetimes=0,detached=0,retiring=0;
  std::uint64_t bases=0,members=0;
  const auto account_inode=[&](const IndexedInodeInput& entry,bool has_inline_data) {
    ++inodes;charged=add(charged,inode_charge(entry,has_inline_data));
    if(active_lifetime(entry.lifetime))++lifetimes;
    if(indexed_detached(entry.lifetime))++detached;
    if(entry.lifetime==IndexedLifetime::retiring)++retiring;
    if(entry.directory && entry.lifetime!=IndexedLifetime::linked && !index_.list(entry.inode,{},1).empty())
      fail(Code::corrupt,"indexed deleted directory retains children");
  };
  // Retain only the fields needed for extent validation. A checked lookup
  // remains available for owners that do not fit this bound.
  std::vector<IndexedExtentOwner> namespace_owners;
  constexpr auto capacity=std::uint64_t{kNativeMaxReadBytes/sizeof(IndexedExtentOwner)};
  const auto limit=static_cast<std::size_t>((std::min)({capacity,root_.inodes,root_.extents}));
  try{namespace_owners.reserve(limit);}catch(const std::bad_alloc&){}
  // Assign namespace cache memory to the selected inode representation.
  const auto scratch=kNativeMaxReadBytes-(std::min<std::size_t>)(kNativeMaxReadBytes,
      namespace_owners.capacity()*sizeof(IndexedExtentOwner));
  const auto packed_lookup=root_.packed_inodes?scratch/4:0;
  PagedObjectStoreSnapshot::AuditMetadataReads reads{store_,root_.packed_inodes?packed_lookup:scratch};
  const auto verified_limit=(std::min)(root_.inodes,std::uint64_t{kNativeMaxReadBytes/sizeof(std::uint64_t)});
  try{reads.verified_ids.reserve(static_cast<std::size_t>(verified_limit));}catch(const std::bad_alloc&){}
  const auto visit=[&](const IndexedInodeInput& entry,bool verified,bool has_inline_data) {
    if(admission)admission(indexed_inode_allocation(entry),entry.security);
    if(verified)account_inode(entry,has_inline_data);
    if(entry.size && !entry.directory && !has_inline_data && namespace_owners.size()<limit &&
        namespace_owners.size()<namespace_owners.capacity())namespace_owners.emplace_back(entry);
  };
  const auto root_inode=referenced_inode(1);
  visit(root_inode,false,false);
  {
    // A renamed namespace can visit the same packed pages out of inode order.
    // Share the fixed audit allowance with the object lookup pages and extent-owner list.
    const bool split=packed_lookup && reads.lookup;
    InodePageCache pages(root_,scratch-(split?packed_lookup:0),split?&reads:nullptr);
    if(verify_namespace(root_inode,0,0,reads,pages,visit)!=root_.inodes-root_.detached_inodes)
      fail(Code::corrupt,"indexed namespace has unreachable inodes");
  }
  reads.release_lookup();
  // The separate object walk still rereads and checks the physical replicas.
  InodePageCache pages;
  std::ranges::sort(namespace_owners,{},&IndexedExtentOwner::inode);
  bool found_root=false;
  IndexedSharedBaseCache checked_bases;
  std::optional<IndexedExtentOwner> extent_owner;
  store_.visit_verified_objects([&](std::uint64_t id,Bytes bytes) {
    if(id==namespace_object) {
      if(!published || bytes!=encode_root(root_))
        fail(Code::corrupt,"unexpected indexed root publication");
      found_root=true;
    } else if(domain(id)==inode_domain) {
      const auto inode=id&ordinal_mask;
      if(pages.read(store_,root_,inode))fail(Code::corrupt,"indexed inode has two representations");
      const auto frame=decode_inode_frame_with_lifetime(store_,root_,inode,bytes);
      account_inode(frame.inode,!frame.inline_bytes.empty());
    } else if(domain(id)==kIndexedInodePageObject) {
      const auto first=first_page_inode(root_,id);
      const auto rows=inode_page_rows(root_,id,bytes);
      for(std::size_t i=0;i<rows.size();++i) {
        if(rows[i].empty())continue;
        const auto frame=decode_packed_inode_frame(root_,first+i,rows[i]);
        account_inode(frame.inode,!frame.inline_bytes.empty());
      }
    } else if(domain(id)==lifetime_domain || domain(id)==retirement_domain) {
      const auto entry=referenced_inode(id&ordinal_mask,InodeReference::allow_retiring);
      if(root_.format<2 || marker_id(entry.inode,entry.lifetime)!=id)
        fail(Code::corrupt,"unreferenced indexed lifetime marker");
    } else if(domain(id)==kNativeIndexedDataObject) {
      if(!(id&ordinal_mask) || (id&ordinal_mask)>=root_.next_extent)
        fail(Code::corrupt,"indexed extent allocator mismatch");
      if(bytes.size()>extent_header+kNativeExtentBytes)
        fail(Code::storage_failure,"indexed extent exceeds its frame bound");
      if(magic(bytes,base_magic)) {
        verify_base_frame(bytes);
        if(root_.format<3 || !index_.group_reference_count(id))
          fail(Code::corrupt,"unreferenced indexed shared base");
        ++bases;
        return;
      }
      if(bytes.size()<=extent_header)fail(Code::corrupt,"truncated indexed extent");
      const auto inode=get(bytes,8);
      if(!extent_owner || extent_owner->inode!=inode) {
        const auto known=std::ranges::lower_bound(namespace_owners,inode,{},&IndexedExtentOwner::inode);
        extent_owner=known!=namespace_owners.end() && known->inode==inode?
            *known:IndexedExtentOwner(referenced_inode(inode,InodeReference::allow_retiring));
      }
      const auto& owner=*extent_owner;
      const auto block=get(bytes,16);
      const auto decoded=decode_extent(store_,index_,root_,id,std::move(bytes),owner,block,
          false,nullptr,&checked_bases);
      if(decoded.base)++members;
      if(index_.find(native_extent_key(owner.inode,block))!=id)
        fail(Code::corrupt,"unreferenced indexed extent");
      ++extents;
      if(!owner.has_allocation)charged=add(charged,1);
    } else if(domain(id)==kNativeNameIndexObject)index_.account_verified_page(id,remaining_name_pages);
    else fail(Code::corrupt,"foreign indexed object domain");
  },&reads);
  if(remaining_name_pages)fail(Code::corrupt,"missing name index pages");
  if(found_root!=published || inodes!=root_.inodes || extents!=root_.extents || charged!=root_.charged_extents ||
      lifetimes!=root_.active_lifetimes || detached!=root_.detached_inodes || retiring!=root_.retiring_inodes ||
      bases!=root_.shared_bases || members!=root_.shared_members)
    fail(Code::corrupt,"indexed volume inventory mismatch");
}
void IndexedVolumeView::verify_all(const IndexedReopenAdmission& admission) const {verify_inventory(true,admission);}

std::optional<PagedObjectDifference> IndexedVolumeView::compare_ownership(const IndexedVolumeView& baseline,
    OwnershipBudget budget) const {
  const auto backing=store_.scoped_read_budget(baseline.store_,budget.maximum_backing_read_bytes);
  try {
    auto observed=compare_ownership_impl(baseline,budget);
    if(backing.exhausted())return {};
    if(observed)observed->backing_read_bytes=backing.bytes();
    return observed;
  }catch(const std::bad_alloc&){throw;}
  catch(const std::exception&) {
    if(backing.exhausted())return {};
    throw;
  }
}

std::optional<PagedObjectDifference> IndexedVolumeView::compare_ownership_impl(const IndexedVolumeView& baseline,
    const OwnershipBudget& budget) const {
  const auto& prior=baseline.root_;
  if(prior.name_profile!=root_.name_profile)return {};
  if(root_.sequence<prior.sequence || root_.next_inode<prior.next_inode || root_.next_extent<prior.next_extent)
    return {};

  using Bindings=std::map<NativeNameKey,std::uint64_t>;
  struct Changes {
    Bindings records,leaves;
    std::uint64_t inodes=0,extents=0,lifetimes=0,detached=0,retiring=0,bases=0,members=0;
  } removed,added;
  std::set<std::uint64_t> affected_inodes;
  // In the audited baseline each page has one incoming link. Track how
  // the changed records affect incoming links minus stored page presence.
  std::map<std::uint64_t,std::int64_t> changed_name_links;
  const auto adjust_link_balance=[&](std::uint64_t id,std::int64_t delta) {
    const auto position=changed_name_links.try_emplace(id,0).first;
    position->second+=delta;
    if(!position->second)changed_name_links.erase(position);
  };
  const auto bind=[](Bindings& bindings,NativeNameKey key,std::uint64_t value) {
    if(!bindings.emplace(std::move(key),value).second)
      fail(Code::corrupt,"duplicate changed indexed ownership binding");
  };
  const auto account=[&](const IndexedVolumeView& view,Changes& changes,std::uint64_t id,const Bytes& bytes,
      std::int64_t delta) {
    const auto account_inode=[&](const IndexedInodeInput& inode) {
      ++changes.inodes;
      changes.lifetimes+=active_lifetime(inode.lifetime);
      changes.detached+=indexed_detached(inode.lifetime);
      changes.retiring+=inode.lifetime==IndexedLifetime::retiring;
      affected_inodes.insert(inode.inode);
      if(inode.inode!=1 && !indexed_detached(inode.lifetime)) {
        NativeNameKey key{inode.parent,name_key(inode.name)};
        if(view.index_.find(key)!=inode.inode)fail(Code::corrupt,"changed inode lost its name binding");
        bind(changes.records,std::move(key),inode.inode);
      }
    };
    const auto kind=domain(id);
    if(id==namespace_object) {
      if(bytes!=encode_root(view.root_))fail(Code::corrupt,"changed indexed root differs");
    }else if(kind==inode_domain) {
      const auto inode=id&ordinal_mask;
      if(view.root_.packed_inodes && inode>1 && inode_from_page(view.root_,inode,
          fetch(view.store_,inode_page_object(inode),maximum_inode_page_bytes)))
        fail(Code::corrupt,"changed inode has two representations");
      account_inode(decode_inode_with_lifetime(view.store_,view.root_,inode,bytes));
    }else if(kind==kIndexedInodePageObject) {
      const auto first=first_page_inode(view.root_,id);
      const auto rows=inode_page_rows(view.root_,id,bytes);
      for(std::size_t i=0;i<rows.size();++i) {
        if(rows[i].empty())continue;
        if(view.store_.stat(inode_domain|(first+i)))fail(Code::corrupt,"changed inode has two representations");
        account_inode(decode_packed_inode(view.root_,first+i,rows[i]));
      }
    }else if(kind==lifetime_domain || kind==retirement_domain) {
      const auto inode=view.referenced_inode(id&ordinal_mask,InodeReference::allow_retiring);
      if(marker_id(inode.inode,inode.lifetime)!=id)
        fail(Code::corrupt,"unreferenced changed indexed lifetime marker");
    }else if(kind==kNativeNameIndexObject) {
      if(id!=kNativeNameIndexObject)adjust_link_balance(id,-delta);
      view.index_.audit_changed_page(id,bytes,[&](const NativeNameKey& key,std::uint64_t value) {
        bind(changes.leaves,key,value);
      },[&](std::uint64_t child){adjust_link_balance(child,delta);});
    }else if(kind==kNativeIndexedDataObject) {
      if(!(id&ordinal_mask) || (id&ordinal_mask)>=view.root_.next_extent ||
          bytes.size()>extent_header+kNativeExtentBytes)
        fail(Code::corrupt,"changed indexed data frame is outside its allocator or bounds");
      if(magic(bytes,base_magic)) {
        verify_base_frame(bytes);
        if(view.root_.format<3 || !view.index_.group_reference_count(id))
          fail(Code::corrupt,"unreferenced changed indexed base");
        ++changes.bases;
        return;
      }
      if(bytes.size()<=extent_header)fail(Code::corrupt,"truncated changed indexed extent");
      const auto inode=get(bytes,8),block=get(bytes,16);
      const IndexedExtentOwner owner(view.referenced_inode(inode,InodeReference::allow_retiring));
      const auto extent=decode_extent(view.store_,view.index_,view.root_,id,bytes,owner,block);
      const auto key=native_extent_key(inode,block);
      if(view.index_.find(key)!=id)fail(Code::corrupt,"unreferenced changed indexed extent");
      bind(changes.records,key,id);
      ++changes.extents;
      affected_inodes.insert(inode);
      if(extent.base) {
        bind(changes.records,native_group_reference_key(extent.base,id),id);
        ++changes.members;
      }
    }else fail(Code::corrupt,"foreign changed indexed object domain");
  };

  const auto old_query=baseline.store_.scoped_query(),new_query=store_.scoped_query();
  const auto old_names=baseline.index_.scoped_audit(),new_names=index_.scoped_audit();
  const auto compare=[&] {
    try {
      return store_.visit_changed_objects(baseline.store_,budget.maximum_steps,budget.maximum_object_work_bytes,
          [&](std::uint64_t id,const std::optional<Bytes>& before,const std::optional<Bytes>& after) {
        if(before)account(baseline,removed,id,*before,-1);
        if(after)account(*this,added,id,*after,1);
      });
    }catch(const std::bad_alloc&){throw;}
    catch(const NativeFsError&){throw;}
    catch(const std::exception&){fail(Code::storage_failure,"changed indexed object verification failed");}
  };
  const auto observed=compare();
  if(!observed)return {};
  if(!changed_name_links.empty())fail(Code::corrupt,"changed name index links do not match stored pages");

  const auto discard_unchanged=[](Bindings& before,Bindings& after) {
    for(auto at=before.begin();at!=before.end();) {
      const auto peer=after.find(at->first);
      if(peer!=after.end() && at->second==peer->second) {
        after.erase(peer);
        at=before.erase(at);
      }else ++at;
    }
  };
  discard_unchanged(removed.records,added.records);
  discard_unchanged(removed.leaves,added.leaves);
  if(removed.records!=removed.leaves || added.records!=added.leaves)
    fail(Code::corrupt,"changed name index leaves disagree with indexed ownership");

  const auto charged=[&](const IndexedVolumeView& view) {
    std::uint64_t charges=0;
    for(const auto id:affected_inodes) {
      try {
        const auto inode=load_inode(view.store_,view.root_,id);
        charges=add(charges,inode_charge(inode));
        if(!inode.allocation && !inode.directory)charges=add(charges,view.index_.extent_count(id));
      }catch(const NativeFsError& error) {
        if(error.code()!=Code::not_found)throw;
      }
    }
    return charges;
  };
  const auto matches=[](std::uint64_t before,std::uint64_t after,std::uint64_t lost,std::uint64_t gained) {
    return before>=lost && after>=gained && before-lost==after-gained;
  };
  if(!matches(prior.inodes,root_.inodes,removed.inodes,added.inodes) ||
      !matches(prior.extents,root_.extents,removed.extents,added.extents) ||
      !matches(prior.active_lifetimes,root_.active_lifetimes,removed.lifetimes,added.lifetimes) ||
      !matches(prior.detached_inodes,root_.detached_inodes,removed.detached,added.detached) ||
      !matches(prior.retiring_inodes,root_.retiring_inodes,removed.retiring,added.retiring) ||
      !matches(prior.shared_bases,root_.shared_bases,removed.bases,added.bases) ||
      !matches(prior.shared_members,root_.shared_members,removed.members,added.members) ||
      !matches(prior.charged_extents,root_.charged_extents,charged(baseline),charged(*this)))
    fail(Code::corrupt,"changed indexed ownership disagrees with root accounting");
  const auto healthy=[](const PagedStoreInfo& info) {
    return !info.degraded_roots && !info.degraded_metadata && !info.degraded_payloads;
  };
  if(!healthy(baseline.store_.info()) || !healthy(store_.info()))return {};
  return observed;
}

void IndexedVolumeView::verify_equivalent(const IndexedVolumeView& target) const {
  auto rebound=root_;
  rebound.identity=target.root_.identity;
  const bool converts=root_.inline_files && !root_.packed_inodes && target.root_.packed_inodes;
  if(converts)rebound.packed_inodes=true;
  if(rebound!=target.root_)fail(Code::invalid_operation,"indexed handoff changes the native root");
  // Reuse verified index pages on each immutable side of the comparison.
  // The object reads below still check the payloads independently.
  const auto left_query=store_.scoped_query();
  const auto right_query=target.store_.scoped_query();
  if(converts) {
    // An interrupted selector may choose the new layout. Independently
    // account every expected target key and compare its canonical bytes.
    IndexedInodeProjection projection(store_,root_);
    const auto generation=store_.info().generation;
    std::uint64_t expected=0,after=0;
    bool packed_page_seen=false;
    for(;;) {
      const auto page=store_.list_page(after,64);
      if(page.empty())break;
      for(const auto& entry:page) {
        if(entry.id>=kIndexedInodePageObject)fail(Code::invalid_operation,"invalid standalone source inventory");
        const auto* group=projection.group(entry.id);
        if(group && std::ranges::binary_search(group->replaced,entry.id)) {
          if(entry.id!=group->replaced.front())continue;
          const auto packed=target.store_.stat(group->object);
          if(!packed || packed->generation!=generation || packed->logical_bytes!=group->bytes.size() ||
              target.store_.read(group->object,maximum_inode_page_bytes)!=group->bytes)
            fail(Code::invalid_operation,"indexed handoff changes a packed inode page");
          packed_page_seen=true;
        }else {
          const auto record=target.store_.stat(entry.id);
          if(!record || record->generation!=entry.generation || record->logical_bytes!=entry.logical_bytes ||
              (entry.id!=namespace_object && target.store_.read(entry.id)!=store_.read(entry.id)))
            fail(Code::invalid_operation,"indexed handoff changes a standalone object");
        }
        ++expected;
      }
      after=page.back().id;
    }
    if(!packed_page_seen || expected!=target.store_.info().objects)
      fail(Code::invalid_operation,"indexed handoff changes the projected inventory");
    return;
  }
  std::uint64_t after=0;
  for(;;) {
    const auto left=store_.list_page(after,64);
    const auto right=target.store_.list_page(after,64);
    if(left.size()!=right.size())fail(Code::invalid_operation,"indexed handoff changes the inventory");
    if(left.empty())return;
    for(std::size_t i=0;i<left.size();++i) {
      const auto& a=left[i];const auto& b=right[i];
      if(a.id!=b.id || a.generation!=b.generation || a.logical_bytes!=b.logical_bytes)
        fail(Code::invalid_operation,"indexed handoff changes object identity or length");
      if(a.id!=namespace_object && store_.read(a.id)!=target.store_.read(b.id))
        fail(Code::invalid_operation,"indexed handoff changes logical object bytes");
    }
    after=left.back().id;
  }
}

IndexedVolumeBuilder::IndexedVolumeBuilder(PagedObjectStoreWriter output,std::uint64_t sequence,
    std::uint64_t next_inode,NativeWorkloadInfo workload,std::uint32_t format):writer_(std::move(output)) {
  root_.identity=writer_->snapshot().identity();
  root_.sequence=sequence;root_.next_inode=next_inode;root_.workload=workload;root_.format=format;
  validate_header_fields(root_);
  NativeNameIndex::initialize(*writer_,{},NativeIndexKind::names_and_extents);
}
void IndexedVolumeBuilder::append(std::span<const IndexedInodeInput> inodes,std::span<const IndexedExtentInput> extents) {
  if(!writer_)fail(Code::invalid_operation,"indexed volume is already published");
  if(inodes.empty() && extents.empty())fail(Code::invalid_operation,"empty indexed import batch");
  if(inodes.size()>=kStoreMaxObjects || extents.size()>=kStoreMaxObjects-inodes.size())
    fail(Code::limit,"indexed import batch budget");
  const auto snapshot=writer_->snapshot();
  auto next=root_;
  std::map<std::uint64_t,const IndexedInodeInput*> incoming;
  std::vector<NativeNameEdit> edits;
  std::vector<StoreMutation> records;
  std::size_t input_bytes=0;
  const auto append_record=[&](std::uint64_t id,Bytes bytes) {
    if(bytes.size()>kStoreMaxTransactionBytes-input_bytes)fail(Code::limit,"indexed import input budget");
    input_bytes+=bytes.size();
    records.push_back({id,false,std::move(bytes)});
  };
  for(const auto& inode:inodes) {
    if(inode.lifetime!=IndexedLifetime::linked)
      fail(Code::invalid_operation,"indexed import requires a resolved inode");
    auto frame=encode_indexed_inode(inode,next);
    const auto id=inode_domain|inode.inode;
    if(!incoming.emplace(inode.inode,&inode).second || snapshot.stat(id))
      fail(Code::already_exists,"indexed import repeats an inode");
    if(inode.inode!=1)edits.push_back({{inode.parent,name_key(inode.name)},{},inode.inode});
    append_record(id,std::move(frame));
    ++next.inodes;next.charged_extents=add(next.charged_extents,inode_charge(inode));
  }
  for(const auto& extent:extents) {
    const auto staged=incoming.find(extent.inode);
    const auto inode=staged==incoming.end()?load_inode(snapshot,next,extent.inode):*staged->second;
    if(next.next_extent==kNativeIndexedInodeLimit)fail(Code::limit,"indexed extent identity exhausted");
    const auto id=kNativeIndexedDataObject|next.next_extent++;
    append_record(id,encode_extent(inode,extent));
    edits.push_back({native_extent_key(inode.inode,extent.block),{},id});
    ++next.extents;
    if(!inode.allocation)next.charged_extents=add(next.charged_extents,1);
  }
  NativeNameIndex::commit(*writer_,edits,std::move(records));
  root_=next;
}
NativeFilesystemSnapshot IndexedVolumeBuilder::finish() {
  if(!writer_)fail(Code::invalid_operation,"indexed volume is already published");
  const auto staged=writer_->snapshot();
  IndexedVolumeView(staged,root_).verify_inventory(false);
  const auto info=staged.info();
  if(info.degraded_roots || info.degraded_metadata || info.degraded_payloads)
    fail(Code::storage_failure,"indexed import has degraded copies");
  const StoreMutation root{namespace_object,false,encode_root(root_)};
  writer_->commit({&root,1});
  auto published=writer_->snapshot();
  writer_.reset();
  return NativeFilesystemSnapshot::open(std::move(published));
}
} // namespace flitzfs::detail
