#include "cfapi_projection_source.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace flitzfs::detail::projection {
namespace {
[[noreturn]] void reject(const char* reason) {throw std::runtime_error(reason);}
void require(bool condition,const char* reason) {if(!condition)reject(reason);}
template<class A> bool nonzero(const A& value) noexcept {
  return std::any_of(value.begin(),value.end(),[](std::byte b){return b!=std::byte{};});
}
bool same_entry(const NativeFileInfo& a,const NativeFileInfo& b) noexcept {
  return a.inode==b.inode&&a.parent==b.parent&&a.logical_bytes==b.logical_bytes&&
      a.created_sequence==b.created_sequence&&a.modified_sequence==b.modified_sequence&&
      a.directory==b.directory&&a.path==b.path;
}
bool same_storage(const StoreCommitInfo& a,const StoreCommitInfo& b) noexcept {
  return a.generation==b.generation&&a.physical_end==b.physical_end&&a.logical_bytes==b.logical_bytes&&
      a.objects==b.objects&&a.degraded_root==b.degraded_root&&a.stored_payload_bytes==b.stored_payload_bytes&&
      a.checkpoint_generation==b.checkpoint_generation&&a.replicated_checkpoint==b.replicated_checkpoint&&
      a.degraded_checkpoint==b.degraded_checkpoint&&a.stored_lz4_candidates==b.stored_lz4_candidates&&
      a.stored_lz4_without_cpu_comparison==b.stored_lz4_without_cpu_comparison;
}
bool path_admitted(std::string_view path) noexcept {
  // P1 is a single explicit canonical root-relative regular file, no directory
  // traversal, aliases, alternate streams, or generic Windows path conversion.
  if(path.empty()||path.size()>128||path.front()=='.'||path.back()=='.')return false;
  for(char c:path)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
      c=='.'||c=='_'||c=='-'))return false;
  std::array<char,4> base{};std::size_t n=0;
  for(char c:path){if(c=='.')break;if(n>=base.size())return true;
    base[n++]=c>='a'&&c<='z'?static_cast<char>(c-'a'+'A'):c;}
  const std::string_view stem(base.data(),n);
  return stem!="CON"&&stem!="PRN"&&stem!="AUX"&&stem!="NUL"&&
      !(n==4&&(stem.substr(0,3)=="COM"||stem.substr(0,3)=="LPT")&&stem[3]>='0'&&stem[3]<='9');
}
bool row_admitted(const Row& r) noexcept {
  return nonzero(r.selection.volume_identity)&&nonzero(r.selection.image_identity)&&
      r.selection.volume_identity!=r.selection.image_identity&&r.selection.epoch>0&&
      r.selection.placement==NativeVolumePlacement::external&&r.selection.epoch==1&&
      r.selection.storage.kind==NativeImageKind::indexed_paged&&r.selection.storage.maximum_physical_bytes>0&&
      r.selection.storage.maximum_physical_bytes<=maximum_physical&&r.selection.minimum_checkpoint>0&&r.selection.namespace_sequence>0&&
      r.namespace_sequence>=r.selection.namespace_sequence&&
      r.storage.generation>=r.selection.minimum_checkpoint&&r.storage.checkpoint_generation>=r.selection.minimum_checkpoint&&
      r.storage.generation>=r.storage.checkpoint_generation&&
      r.storage.replicated_checkpoint&&!r.storage.degraded_root&&!r.storage.degraded_checkpoint&&
      r.file.inode>0&&r.file.created_sequence>0&&r.file.modified_sequence>=r.file.created_sequence&&
      r.file.modified_sequence<=r.namespace_sequence&&!r.file.directory&&path_admitted(r.file.path)&&
      r.file.logical_bytes<=maximum_logical&&r.source_extent>0&&r.source_extent<=maximum_physical&&
      nonzero(r.physical_digest)&&nonzero(r.logical_digest)&&nonzero(r.birth);
}
template<std::size_t N> void put(Identity& out,std::size_t& at,const std::array<std::byte,N>& in) {
  require(at<=out.size()&&N<=out.size()-at,"projection identity extent");
  std::copy(in.begin(),in.end(),out.begin()+static_cast<std::ptrdiff_t>(at));at+=N;
}
void put_u64(Identity& out,std::size_t& at,std::uint64_t value) {
  std::array<std::byte,8> raw{};
  for(auto& b:raw){b=static_cast<std::byte>(value&255U);value>>=8U;}
  put(out,at,raw);
}
// The existing selector parser requires an exact head extent. Project only
// the two fixed ordinary linear selector slots; no duplicate format parser.
class SelectorPrefix final:public StoreByteIo {
 public:
  explicit SelectorPrefix(BoundedSource& source):source_(source) {}
  std::uint64_t extent() const override {return kVolumeHeadBytes;}
  void read_exact(std::uint64_t at,std::span<std::byte> bytes) const override {
    require(at<=kVolumeHeadBytes&&bytes.size()<=kVolumeHeadBytes-at,"projection selector extent");
    source_.read_exact(at,bytes);
  }
  void write_exact(std::uint64_t,std::span<const std::byte>) override {reject("projection selector read only");}
  void flush() override {reject("projection selector read only");}
  void admit_write(std::uint64_t) override {reject("projection selector read only");}
  StoreIoContract contract() const noexcept override {return {};}
  std::uint64_t content_revision() const override {return source_.content_revision();}
  bool backing_degraded() const noexcept override {return source_.backing_degraded();}
  void verify_backing() const override {source_.verify_backing();}
 protected:bool allows_writer() const noexcept override{return false;}
 private:BoundedSource& source_;
};
NativeVolumeHeadInfo preflight(BoundedSource& source,const StoreIdentity& expected) {
  require(source.extent()>=kNativeVolumeFileImageOffset,"projection linear source extent");
  const SelectorPrefix prefix(source);
  const auto head=NativeVolumeHeadView::inspect_selector(prefix,expected);
  const auto& s=head.selection;
  require(!head.degraded&&s.volume_identity==expected&&s.placement==NativeVolumePlacement::external&&
      s.epoch==1&&s.storage.kind==NativeImageKind::indexed_paged&&s.storage.maximum_physical_bytes>0&&
      s.storage.maximum_physical_bytes<=maximum_physical&&
      source.extent()<=kNativeVolumeFileImageOffset+s.storage.maximum_physical_bytes,
      "projection linear native capacity");
  source.verify_backing();return head;
}
Digest physical(BoundedSource& source) {
  source.verify_backing();const auto extent=source.extent();
  require(extent>0&&extent<=maximum_physical,"projection physical limit");
  std::vector<std::byte> content(static_cast<std::size_t>(extent));
  for(std::size_t at=0;at<content.size();) {
    const auto count=(std::min)(maximum_piece,content.size()-at);
    source.read_exact(at,std::span<std::byte>(content).subspan(at,count));at+=count;
  }
  source.verify_backing();require(source.extent()==extent,"projection physical extent drift");
  return record_digest(content);
}
template<class Read> Digest entire(std::uint64_t extent,Read&& read) {
  require(extent<=maximum_logical,"projection logical limit");
  std::vector<std::byte> full(static_cast<std::size_t>(extent));
  for(std::size_t at=0;at<full.size();) {
    const auto count=(std::min)(maximum_piece,full.size()-at);
    auto got=read(at,static_cast<std::uint32_t>(count));
    require(got.size()==count,"projection full short read");
    std::copy(got.begin(),got.end(),full.begin()+static_cast<std::ptrdiff_t>(at));at+=count;
  }
  return record_digest(full);
}
}
bool same_row(const Row& a,const Row& b) noexcept {
  return a.selection==b.selection&&same_storage(a.storage,b.storage)&&same_entry(a.file,b.file)&&
      a.namespace_sequence==b.namespace_sequence&&a.source_extent==b.source_extent&&
      a.physical_digest==b.physical_digest&&a.logical_digest==b.logical_digest&&a.birth==b.birth;
}
Identity identity(const Row& r) {
  require(row_admitted(r),"projection row admission");
  Identity out{};std::size_t at=0;
  constexpr std::string_view tag="FLTZCP01";
  for(char c:tag)out[at++]=static_cast<std::byte>(c);
  put(out,at,r.selection.volume_identity);put(out,at,r.selection.image_identity);
  put_u64(out,at,r.selection.epoch);put_u64(out,at,r.selection.minimum_checkpoint);
  put_u64(out,at,r.namespace_sequence);put_u64(out,at,r.storage.generation);
  put_u64(out,at,r.storage.checkpoint_generation);put_u64(out,at,r.file.inode);
  put_u64(out,at,r.file.created_sequence);put_u64(out,at,r.file.modified_sequence);
  put_u64(out,at,r.file.logical_bytes);put(out,at,r.logical_digest);put(out,at,r.birth);
  require(at==out.size(),"projection identity extent");
  return out;
}
bool matches_identity(const Row& r,std::span<const std::byte> supplied) noexcept {
  if(supplied.size()!=Identity{}.size())return false;
  try {const auto expected=identity(r);return std::equal(supplied.begin(),supplied.end(),expected.begin());}
  catch(...){return false;}
}
BoundedSource::BoundedSource(std::unique_ptr<StoreByteIo> immutable,SourceUse use)
  :source_(std::move(immutable)),use_(use) {
  require(source_!=nullptr&&(use_==SourceUse::audit||use_==SourceUse::reader),"projection missing source");
  source_->verify_backing();extent_=source_->extent();revision_=source_->content_revision();
  require(extent_>0&&extent_<=maximum_physical&&revision_!=0&&!source_->backing_degraded(),"projection source admission");
  verify_backing();
}
bool BoundedSource::claim(SourceUse use) noexcept {
  if(claimed_||counts_.fenced||use_!=use||core_owner_present())return false;
  claimed_=true;return true;
}
std::uint64_t BoundedSource::extent() const {verify_backing();return extent_;}
void BoundedSource::read_exact(std::uint64_t offset,std::span<std::byte> out) const {
  verify_backing();
  if(offset>extent_||out.size()>extent_-offset||out.size()>maximum_source_request||counts_.calls>=maximum_source_reads||
      out.size()>maximum_source_read_bytes-counts_.bytes) {
    counts_.fenced=true;reject("projection source read bound");
  }
  ++counts_.calls;counts_.bytes+=out.size();
  try {source_->read_exact(offset,out);verify_backing();}
  catch(...) {counts_.fenced=true;throw;}
}
void BoundedSource::write_exact(std::uint64_t,std::span<const std::byte>) {counts_.fenced=true;reject("projection no writer");}
void BoundedSource::flush() {counts_.fenced=true;reject("projection no writer");}
void BoundedSource::admit_write(std::uint64_t) {counts_.fenced=true;reject("projection no writer");}
std::uint64_t BoundedSource::content_revision() const {verify_backing();return revision_;}
bool BoundedSource::backing_degraded() const noexcept {return counts_.fenced||source_->backing_degraded();}
void BoundedSource::verify_backing() const {
  if(counts_.fenced)reject("projection fenced source");
  try {
    source_->verify_backing();
    require(source_->extent()==extent_&&source_->content_revision()==revision_&&!source_->backing_degraded(),
        "projection source changed");
  } catch(...) {counts_.fenced=true;throw;}
}
namespace {
Row audit_core(const std::shared_ptr<BoundedSource>& source,std::string_view path,
    const StoreIdentity& expected_volume,const Birth& birth) {
  require(source&&!source->core_owner_present()&&path_admitted(path)&&nonzero(expected_volume)&&nonzero(birth),"projection selection");
  Row r{};r.birth=birth;r.source_extent=source->extent();r.physical_digest=physical(*source);
  const auto admitted_head=preflight(*source,expected_volume);
  {
    auto inspected=NativeVolumeFile::inspect_recovery(source,expected_volume);
    const auto head=inspected.view.info();
    require(!head.degraded&&head.selection==admitted_head.selection&&
        !inspected.packed_allocation_health,
        "projection native selector");
    const auto& fs=inspected.view.filesystem();
    fs.verify_all();
    require(!fs.needs_session_recovery(),"projection unresolved lifetimes");
    r.selection=head.selection;r.storage=fs.storage_info();r.namespace_sequence=fs.sequence();
    r.file=fs.stat(path);
    require(!r.file.directory&&r.file.path==path&&r.file.logical_bytes<=maximum_logical,
        "projection selected file");
    r.logical_digest=entire(r.file.logical_bytes,[&](std::uint64_t offset,std::uint32_t count){
      return fs.read_inode(r.file.inode,offset,count);
    });
  } // destroy the core audit owner's pins; the external source stays retained.
  require(!source->core_owner_present()&&row_admitted(r)&&source->extent()==r.source_extent&&physical(*source)==r.physical_digest,
      "projection audit repeat");
  return r;
}
}
Row admit(const std::shared_ptr<BoundedSource>& source,std::string_view path,
    const StoreIdentity& expected_volume,const Birth& birth) {
  require(source&&path_admitted(path)&&nonzero(expected_volume)&&nonzero(birth)&&
      source->claim(SourceUse::audit),"projection audit role");
  return audit_core(source,path,expected_volume,birth);
}
Reader::Reader(std::shared_ptr<BoundedSource> source,NativeVolumeFile::RecoveryFile file,Row row)
  :source_(std::move(source)),recover_(std::move(file)),row_(std::move(row)) {}
std::unique_ptr<Reader> Reader::open(std::shared_ptr<BoundedSource> source,const Row& expected) {
  require(source&&row_admitted(expected)&&source->claim(SourceUse::reader),"projection expected row or reader role");
  auto actual=audit_core(source,expected.file.path,expected.selection.volume_identity,expected.birth);
  require(same_row(actual,expected),"projection source mismatch");
  auto file=NativeVolumeFile::open_recovery_file(source,expected.file.path,
      NativeRecoveryScope::whole_image,expected.selection.volume_identity);
  require(source->core_owner_present()&&!file.empty()&&same_entry(file.entry(),expected.file),"projection native entry");
  file.verify_source();
  require(entire(expected.file.logical_bytes,[&](std::uint64_t offset,std::uint32_t count){
      return file.read(offset,count);
    })==expected.logical_digest,"projection recovery digest");
  file.verify_source();
  require(source->extent()==expected.source_extent&&physical(*source)==expected.physical_digest,
      "projection recovery physical repeat");
  return std::unique_ptr<Reader>(new Reader(std::move(source),std::move(file),std::move(actual)));
}
bool Reader::verify() {
  if(fenced_||retired_)return false;
  try {
    source_->verify_backing();recover_.verify_source();
    require(source_->extent()==row_.source_extent&&same_entry(recover_.entry(),row_.file),"projection reader changed");
    source_->verify_backing();return true;
  }catch(...){fenced_=true;return false;}
}
std::vector<std::byte> Reader::read(std::span<const std::byte> supplied,
    std::uint64_t offset,std::uint32_t count) {
  require(!fenced_&&!retired_&&matches_identity(row_,supplied)&&count>0&&count<=maximum_piece&&
      offset<=row_.file.logical_bytes&&count<=row_.file.logical_bytes-offset,"projection read admission");
  try {
    require(verify(),"projection reader precheck");
    auto result=recover_.read(offset,count);
    require(result.size()==count&&verify(),"projection reader repeat");
    return result;
  }catch(...){fenced_=true;throw;}
}
bool Reader::retire() noexcept {
  if(fenced_||retired_)return false;
  if(!verify())return false;
  recover_=NativeVolumeFile::RecoveryFile{};
  if(source_->core_owner_present()){fenced_=true;return false;}
  // The actual provider file owner stays outside P1. This is only core release.
  source_.reset();retired_=true;return true;
}
} // namespace flitzfs::detail::projection
