#pragma once
#include "flitzfs/volume_head.hpp"
#include "record_digest.hpp"
#include <algorithm>
#include <limits>
#include <set>
#include <utility>

// Private bounded, read-only export experiment. Not a new native image kind,
// block volume, OS backup stream, authorization interface, or product format.
// Whole original bytes reach only an already-authorized in-process owner.
namespace flitzfs::migration_packet {
using Bytes=std::vector<std::byte>;
using Digest=detail::Digest;
inline constexpr std::size_t max_rows=64,max_path_bytes=4096,page_rows=2;
inline constexpr std::uint64_t max_payload=4ULL*1024*1024,max_image=32ULL*1024*1024;
inline constexpr std::size_t max_packet=8U*1024*1024;
inline constexpr std::size_t row_header=136;
inline constexpr std::size_t header_bytes=272;
class Error final:public std::runtime_error {
 public:
  explicit Error(const char* label):std::runtime_error(label){}
};
inline void require(bool value,const char* label){if(!value)throw Error(label);}
inline auto bytes_of(std::string_view s) noexcept {
  return std::as_bytes(std::span(s.data(),s.size()));
}
inline bool same_bytes(std::span<const std::byte> a,std::span<const std::byte> b) noexcept {
  return std::equal(a.begin(),a.end(),b.begin(),b.end());
}
inline constexpr StoreIdentity no_identity{};

// Exact expected facts from a trusted source owner, independently captured
// before calling freeze(). Digests identify contents, NOT original authority.
struct Origin {
  NativeVolumeSelection selection;
  std::uint64_t sequence=0,generation=0,checkpoint=0,physical_end=0;
  std::uint64_t head_extent=0,image_extent=0,charged_extents=0,live_extents=0;
  Digest head_digest{},image_digest{};
};

namespace impl {
// A real immutable byte-copy provider for the bounded fixture. No file path,
// external handle, mutable buffer, or write/fence path can escape this object.
class FrozenIo final:public StoreByteIo {
 public:
  explicit FrozenIo(Bytes owned):owned_(std::move(owned)){}
  std::uint64_t extent() const override{return owned_.size();}
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
    require(at<=owned_.size() && out.size()<=owned_.size()-at,"frozen exact read");
    std::copy_n(owned_.begin()+static_cast<std::ptrdiff_t>(at),out.size(),out.begin());
  }
  std::uint64_t content_revision() const override{return 1;}
  StoreIoContract contract() const noexcept override{return {};}
  void write_exact(std::uint64_t,std::span<const std::byte>) override{throw Error("frozen write");}
  void flush() override{throw Error("frozen flush");}
  void admit_write(std::uint64_t) override{throw Error("frozen admission");}
 protected:
  bool allows_writer() const noexcept override{return false;}
 private:
  const Bytes owned_;
};

inline bool equal_info(const NativeFileInfo& a,const NativeFileInfo& b) noexcept {
  return a.inode==b.inode && a.parent==b.parent && a.logical_bytes==b.logical_bytes &&
      a.created_sequence==b.created_sequence && a.modified_sequence==b.modified_sequence &&
      a.directory==b.directory && a.path==b.path;
}
struct Row {
  NativeFileInfo info;
  std::optional<std::uint64_t> reservation;
  std::optional<NativeBasicMetadata> basic;
  std::optional<NativeSecurityDescriptor> security;
  Bytes payload;
};
struct Inventory {
  std::vector<Row> rows;
  std::uint64_t logical=0;
};
inline unsigned flags(const Row& r) noexcept {
  return unsigned(r.info.directory) | (unsigned(r.reservation.has_value())<<1) |
      (unsigned(r.basic.has_value())<<2) | (unsigned(r.security.has_value())<<3);
}
inline std::uint64_t reserve_value(const Row& r) noexcept{return r.reservation.value_or(0);}
inline NativeBasicMetadata basic_value(const Row& r) noexcept{return r.basic.value_or(NativeBasicMetadata{});}
inline std::span<const std::byte> security_bytes(const Row& r) noexcept {
  if(!r.security)return {};
  return *r.security;
}
inline Row observe(const NativeFilesystemSnapshot& fs,const NativeFileInfo& info,
    std::uint64_t& logical,bool by_path) {
  require(info.inode && info.path.size()<=max_path_bytes &&
      info.created_sequence && info.created_sequence<=info.modified_sequence &&
      info.modified_sequence<=fs.sequence(),"bounded native identity");
  const auto by_id=fs.inode_state(info.inode);
  require(!by_id.delete_pending && !by_id.unlinked && equal_info(info,by_id.info) &&
      equal_info(info,fs.stat(info.path)),"visible native identity mismatch");
  const auto allocation=fs.allocation_info(info.inode);
  const auto basic=fs.basic_metadata(info.inode);
  require(allocation.info.inode==info.inode && allocation.info.logical_bytes==info.logical_bytes &&
      allocation.info.directory==info.directory && allocation.info.modified_sequence==info.modified_sequence &&
      !allocation.info.unlinked && !allocation.info.delete_pending && allocation.info.basic==basic,
      "native facts mismatch");
  auto security=fs.security_descriptor(info.inode);
  if(security)require(!security->empty() && security->size()<=kNativeMaxSecurityBytes &&
      native_security_descriptor_framed(*security),"native descriptor framing");
  // Absence is explicitly represented. No defaults, privilege checks or
  // rewriting of SID/ACL/clock bytes are done in this old-format exporter.
  Row out{info,allocation.reserved_bytes,basic,std::move(security),{}};
  if(info.directory) {
    require(info.logical_bytes==0 && !out.reservation,"native directory payload");
    return out;
  }
  require(info.logical_bytes<=max_payload-logical,"logical export budget");
  logical+=info.logical_bytes;
  out.payload.reserve(static_cast<std::size_t>(info.logical_bytes));
  for(std::uint64_t at=0;at<info.logical_bytes;){
    const auto count=static_cast<std::uint32_t>((std::min)(std::uint64_t{kNativeExtentBytes},info.logical_bytes-at));
    const auto block=by_path?fs.read(info.path,at,count):fs.read_inode(info.inode,at,count);
    require(block.size()==count,"native short export read");
    out.payload.insert(out.payload.end(),block.begin(),block.end());at+=count;
  }
  require((by_path?fs.read(info.path,info.logical_bytes,1):
      fs.read_inode(info.inode,info.logical_bytes,1)).empty(),"native EOF");
  return out;
}
inline Inventory inventory(const NativeFilesystemSnapshot& fs,bool by_path) {
  Inventory out;out.rows.reserve(max_rows);
  std::set<std::uint64_t> inodes;std::set<std::string> paths;
  const auto root=fs.stat("");
  require(root.inode==1 && root.parent==0 && root.directory && root.path.empty(),"root identity");
  auto add=[&](const NativeFileInfo& info){
    require(out.rows.size()<max_rows,"row budget");
    require(inodes.insert(info.inode).second && paths.insert(info.path).second,"duplicate native row");
    out.rows.push_back(observe(fs,info,out.logical,by_path));
  };
  add(root);
  // One bounded, genuine snapshot cursor per current directory; parent rows
  // precede their children and names are the actual canonical indexed spelling.
  for(std::size_t n=0;n<out.rows.size();++n) {
    if(!out.rows[n].info.directory)continue;
    const auto parent=out.rows[n].info.inode;
    auto prefix=out.rows[n].info.path;if(!prefix.empty())prefix.push_back('/');
    NativeDirectoryCursor cursor;
    for(;;){
      auto page=fs.list_inode_page(parent,cursor,page_rows);
      require(page.entries.size()<=page_rows && (!page.next || !page.entries.empty()),"native page geometry");
      for(const auto& item:page.entries){
        require(item.inode!=1 && item.parent==parent && item.path.starts_with(prefix),"native child identity");
        const auto leaf=std::string_view(item.path).substr(prefix.size());
        require(!leaf.empty() && leaf!="." && leaf!=".." &&
            leaf.find('/')==std::string_view::npos,"native child spelling");
        // The native validated index is the authority for canonical Unicode
        // comparisons. We do not invent a Windows/NTFS sort or case key.
        add(item);
      }
      if(!page.next)break;
      cursor=std::move(*page.next);
    }
  }
  return out;
}
class Writer final {
 public:
  void raw(std::span<const std::byte> bytes){
    require(bytes.size()<=max_packet-data_.size(),"packet budget");
    data_.insert(data_.end(),bytes.begin(),bytes.end());
  }
  void number(std::uint64_t value,unsigned n){
    require(n && n<=8 && (n==8 || value<(std::uint64_t{1}<<(8*n))),"integer extent");
    require(n<=max_packet-data_.size(),"packet budget");
    for(unsigned i=0;i<n;++i)data_.push_back(static_cast<std::byte>((value>>(8*i))&255));
  }
  const Bytes& bytes() const noexcept{return data_;}
  Bytes take(){return std::move(data_);}
 private:
  Bytes data_;
};
class Reader final {
 public:
  explicit Reader(std::span<const std::byte> bytes):bytes_(bytes){}
  std::span<const std::byte> take(std::size_t n){
    require(n<=bytes_.size()-at_,"packet truncated");
    const auto out=bytes_.subspan(at_,n);at_+=n;return out;
  }
  std::uint64_t number(unsigned n){
    require(n && n<=8,"integer extent");
    const auto b=take(n);std::uint64_t out=0;
    for(unsigned i=0;i<n;++i)out|=std::uint64_t(std::to_integer<unsigned>(b[i]))<<(8*i);
    return out;
  }
  void expect(std::uint64_t value,unsigned n){require(number(n)==value,"packet integer mismatch");}
  void expect(std::span<const std::byte> value){require(same_bytes(take(value.size()),value),"packet bytes mismatch");}
  std::size_t left() const noexcept{return bytes_.size()-at_;}
 private:
  std::span<const std::byte> bytes_;
  std::size_t at_=0;
};

inline void encode_row(Writer& w,const Row& r) {
  w.number(r.info.inode,8);w.number(r.info.parent,8);w.number(r.info.logical_bytes,8);
  w.number(r.info.created_sequence,8);w.number(r.info.modified_sequence,8);
  w.number(flags(r),8);w.number(reserve_value(r),8);
  const auto basic=basic_value(r);
  w.number(basic.creation_time,8);w.number(basic.last_access_time,8);
  w.number(basic.last_write_time,8);w.number(basic.change_time,8);w.number(basic.attributes,4);
  const auto descriptor=security_bytes(r);
  w.number(r.info.path.size(),4);w.number(descriptor.size(),4);w.number(r.payload.size(),4);
  w.raw(detail::record_digest(r.payload));w.raw(bytes_of(r.info.path));w.raw(descriptor);w.raw(r.payload);
}
// Independent incoming parser: compare actual fields and raw bytes against
// a fresh native walk by path, not regenerated serialized output or digest.
inline void check_row(Reader& r,const Row& expected){
  r.expect(expected.info.inode,8);r.expect(expected.info.parent,8);
  r.expect(expected.info.logical_bytes,8);r.expect(expected.info.created_sequence,8);
  r.expect(expected.info.modified_sequence,8);r.expect(flags(expected),8);
  r.expect(reserve_value(expected),8);const auto basic=basic_value(expected);
  r.expect(basic.creation_time,8);r.expect(basic.last_access_time,8);
  r.expect(basic.last_write_time,8);r.expect(basic.change_time,8);r.expect(basic.attributes,4);
  const auto name=r.number(4),security=r.number(4),data=r.number(4);
  const auto sd=security_bytes(expected);
  require(name<=max_path_bytes && security<=kNativeMaxSecurityBytes && data<=max_payload &&
      name==expected.info.path.size() && security==sd.size() && data==expected.payload.size(),
      "packet row lengths");
  const auto digest=r.take(32);
  r.expect(bytes_of(expected.info.path));r.expect(sd);const auto payload=r.take(static_cast<std::size_t>(data));
  require(same_bytes(payload,expected.payload) && same_bytes(digest,detail::record_digest(payload)),
      "packet source payload mismatch");
}
inline void encode_header(Writer& w,const Origin& o,std::size_t rows,std::uint64_t logical,
    std::size_t body_size) {
  w.raw(bytes_of("FLTZMIG1"));w.number(1,4);w.number(0,4);
  const auto& s=o.selection;
  w.raw(s.volume_identity);w.raw(s.image_identity);w.raw(s.parent_identity);
  w.number(s.epoch,8);w.number(s.minimum_checkpoint,8);w.number(s.namespace_sequence,8);
  w.number(s.parent_checkpoint,8);w.number(static_cast<std::uint32_t>(s.storage.kind),4);
  w.number(static_cast<std::uint32_t>(s.placement),4);w.number(s.storage.maximum_physical_bytes,8);
  // This prototype only admits external indexed, not hybrid/sealed ranges.
  w.number(0,8);
  w.number(o.sequence,8);w.number(o.generation,8);w.number(o.checkpoint,8);w.number(o.physical_end,8);
  w.number(o.head_extent,8);w.number(o.image_extent,8);
  w.number(o.charged_extents,8);w.number(o.live_extents,8);
  w.raw(o.head_digest);w.raw(o.image_digest);
  w.number(rows,4);w.number(0,4);w.number(logical,8);w.number(body_size,8);
}
struct HeaderCounts {std::uint64_t rows=0,logical=0;};
inline HeaderCounts check_header(Reader& r,const Origin& expected){
  r.expect(bytes_of("FLTZMIG1"));r.expect(1,4);r.expect(0,4);
  const auto& s=expected.selection;
  r.expect(s.volume_identity);r.expect(s.image_identity);r.expect(s.parent_identity);
  r.expect(s.epoch,8);r.expect(s.minimum_checkpoint,8);r.expect(s.namespace_sequence,8);
  r.expect(s.parent_checkpoint,8);r.expect(static_cast<std::uint32_t>(s.storage.kind),4);
  r.expect(static_cast<std::uint32_t>(s.placement),4);r.expect(s.storage.maximum_physical_bytes,8);r.expect(0,8);
  r.expect(expected.sequence,8);r.expect(expected.generation,8);r.expect(expected.checkpoint,8);
  r.expect(expected.physical_end,8);r.expect(expected.head_extent,8);r.expect(expected.image_extent,8);
  r.expect(expected.charged_extents,8);r.expect(expected.live_extents,8);
  r.expect(expected.head_digest);r.expect(expected.image_digest);
  const auto rows=r.number(4);r.expect(0,4);const auto logical=r.number(8);
  const auto body=r.number(8);require(body==r.left() && rows>0 && rows<=max_rows &&
      logical<=max_payload && rows<=body/row_header,"packet body extent");
  return {rows,logical};
}
} // namespace impl

class FrozenSource final {
 public:
  // An already-authorized, independently frozen owner supplies stable source
  // spans for the duration of this bounded copy. An equal byte clone is
  // intentionally content-equal; this is not a proof of
  // live backing identity, actor authorization, or production rollback policy.
  static FrozenSource freeze(std::span<const std::byte> head,
      std::span<const std::byte> image,Origin expected){
    const auto& s=expected.selection;
    require(s.volume_identity!=no_identity && s.image_identity!=no_identity &&
        s.volume_identity!=s.image_identity && s.epoch && s.minimum_checkpoint &&
        expected.sequence && expected.generation && expected.checkpoint && expected.physical_end &&
        s.storage.kind==NativeImageKind::indexed_paged &&
        s.placement==NativeVolumePlacement::external && !s.sealed_range,
        "unqualified native export selection");
    require(!head.empty() && head.size()<=kVolumeHeadBytes && !image.empty() &&
        image.size()<=max_image && expected.head_extent==head.size() &&
        expected.image_extent==image.size() && expected.physical_end<=image.size(),
        "native image copy budget");
    Bytes owned_head(head.begin(),head.end()),owned_image(image.begin(),image.end());
    require(detail::record_digest(owned_head)==expected.head_digest &&
        detail::record_digest(owned_image)==expected.image_digest,"native original bytes mismatch");
    auto h=std::make_shared<impl::FrozenIo>(std::move(owned_head));
    auto b=std::make_shared<impl::FrozenIo>(std::move(owned_image));
    // Stock ordinary open verifies all inventory and rejects unresolved
    // detached lifetimes. Do not select open_indexed_recovery for export.
    auto view=NativeVolumeHeadView::open(h,s.volume_identity,
        [&](const StoreIdentity& id)->std::shared_ptr<StoreByteIo>{
          return id==s.image_identity?b:nullptr;
        });
    const auto selected=view.info();const auto& fs=view.filesystem();
    const auto info=fs.storage_info();const auto usage=fs.allocation_usage();
    require(!selected.degraded && selected.selection==s && fs.identity()==s.image_identity &&
        fs.image_storage()==s.storage && !fs.needs_session_recovery() &&
        info.replicated_checkpoint && !info.degraded_root && !info.degraded_checkpoint &&
        fs.sequence()==expected.sequence && info.generation==expected.generation &&
        info.checkpoint_generation==expected.checkpoint && info.physical_end==expected.physical_end &&
        usage.charged_extents==expected.charged_extents && usage.live_extents==expected.live_extents,
        "native selected export mismatch");
    return FrozenSource(std::move(expected),std::move(h),std::move(b),std::move(view));
  }
  FrozenSource(FrozenSource&&) noexcept=default;
  FrozenSource& operator=(FrozenSource&&) noexcept=delete;
  FrozenSource(const FrozenSource&)=delete;
  FrozenSource& operator=(const FrozenSource&)=delete;
  Bytes produce() const {
    const auto rows=impl::inventory(view_.filesystem(),false);
    impl::Writer body;for(const auto& row:rows.rows)impl::encode_row(body,row);
    impl::Writer packet;impl::encode_header(packet,expected_,rows.rows.size(),rows.logical,body.bytes().size());
    require(packet.bytes().size()==header_bytes,"private header geometry");
    packet.raw(body.bytes());const auto digest=detail::record_digest(packet.bytes());
    packet.raw(digest);return packet.take();
  }
  bool verify(std::span<const std::byte> packet) const noexcept {
    try {
      if(packet.size()<header_bytes+32 || packet.size()>max_packet)return false;
      const auto body=packet.first(packet.size()-32);
      if(!same_bytes(packet.last(32),detail::record_digest(body)))return false;
      impl::Reader reader(body);const auto counts=impl::check_header(reader,expected_);
      const auto source=impl::inventory(view_.filesystem(),true);
      if(counts.rows!=source.rows.size() || counts.logical!=source.logical)return false;
      for(const auto& row:source.rows)impl::check_row(reader,row);
      return reader.left()==0;
    } catch(...) {return false;}
  }
 private:
  FrozenSource(Origin expected,std::shared_ptr<impl::FrozenIo> h,std::shared_ptr<impl::FrozenIo> b,
      NativeVolumeHeadView view):expected_(std::move(expected)),head_(std::move(h)),image_(std::move(b)),
      view_(std::move(view)){}
  Origin expected_;
  // Explicit leases span parsing, native access and export result construction.
  std::shared_ptr<impl::FrozenIo> head_,image_;
  NativeVolumeHeadView view_;
};
} // namespace flitzfs::migration_packet
