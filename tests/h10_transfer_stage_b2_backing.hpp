#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
// Private fixed synthetic backing + guest observations. One serialized
// controller; all I/O synchronous/non-overlapped and positioned on the
// independently held file object. No owner file, physical disk or path retry.
#include "h10_transfer_stage_b2_transport.hpp"
#include "windows/fixed_carrier_bridge.hpp"
#include "windows/maintenance_backing.hpp"
#include <atomic>
namespace flitzfs::detail::h10_b2 {
constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,6,true};
constexpr PagedStoreLimits export_limits{FixedFileCarrier::maximum_seed_export_backing_bytes};
constexpr DWORD forbidden_regular=a::forbidden|FILE_ATTRIBUTE_SPARSE_FILE|FILE_ATTRIBUTE_READONLY|
    FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_VIRTUAL;
inline bool seek(HANDLE h,std::uint64_t at)noexcept {
  if(at>static_cast<std::uint64_t>((std::numeric_limits<LONGLONG>::max)()))return false;
  LARGE_INTEGER position{};position.QuadPart=static_cast<LONGLONG>(at);
  return SetFilePointerEx(h,position,nullptr,FILE_BEGIN)!=FALSE;
}
inline bool read_at(HANDLE h,std::uint64_t at,std::span<std::byte> bytes,const Deadline& limit,
                    std::uint64_t& native_reads)noexcept {
  const auto max=static_cast<std::uint64_t>((std::numeric_limits<LONGLONG>::max)());
  if(bytes.empty()||at>max||bytes.size()>max-at||!limit.live()||!seek(h,at))return false;
  while(!bytes.empty()){
    if(!limit.live()||native_reads>=FixedCarrierOutputTransfer::maximum_read_calls)return false;
    const auto n=static_cast<DWORD>((std::min)(bytes.size(),std::size_t{65536}));
    DWORD done=0;++native_reads;
    if(!ReadFile(h,bytes.data(),n,&done,nullptr)||done!=n||!limit.live())return false;
    bytes=bytes.subspan(n);
  }
  return true;
}
inline bool write_at(HANDLE h,std::uint64_t at,std::span<const std::byte> bytes,const Deadline& limit,
                     std::uint64_t& native_writes)noexcept {
  const auto max=static_cast<std::uint64_t>((std::numeric_limits<LONGLONG>::max)());
  if(bytes.empty()||at>max||bytes.size()>max-at||!limit.live()||!seek(h,at))return false;
  while(!bytes.empty()){
    if(!limit.live()||native_writes>=FixedCarrierOutputTransfer::maximum_read_calls)return false;
    const auto n=static_cast<DWORD>((std::min)(bytes.size(),std::size_t{65536}));
    DWORD done=0;++native_writes;
    if(!WriteFile(h,bytes.data(),n,&done,nullptr)||done!=n||!limit.live())return false;
    bytes=bytes.subspan(n);
  }
  return true;
}
// New, read-only share0 object. Exact full stamp and held parent are
// independent of immutable revision token 1, which denotes this lifetime
// only. Failed range/budget or OS read latches HOLD (including metadata)
// even if an intermediate decoder catches the error to try a mirror.
class HeldRead final:public StoreByteIo {
 public:
  bool open(const fs::path& path,a::Directory& parent,const Deadline& limit,
            const TransferFileStamp* prior=nullptr,const a::Stamp* other=nullptr) {
    if(!a::ordinary_local(path)||path.parent_path()!=parent.path()||!parent.repeat()||
       owner_.state()!=a::Ownership::empty||!limit.live())return false;
    path_=path;parent_=&parent;limit_=&limit;
    if(!owner_.take(CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr))||
       !w::flag_exact(owner_.get(),false)||!a::ordinary_stamp(owner_.get(),path_,stamp_)||
       !stamp_.extent||stamp_.attrs&forbidden_regular||
       stamp_.file.volume!=parent.id().volume||stamp_.file==parent.id()||
       (prior&&(!b::identity_match(parent.id(),prior->parent)||!b::same_preclose(stamp_,*prior,false)))||
       (other&&!a::same_file(stamp_,*other))){
      owner_.unknown();return false;
    }
    return repeat();
  }
  std::uint64_t extent()const override{if(!repeat())deny();return stamp_.extent;}
  std::uint64_t content_revision()const override{if(!repeat())deny();return 1;}
  StoreIoContract contract()const noexcept override{return {};}
  void verify_backing()const override{(void)extent();}
  void read_exact(std::uint64_t at,std::span<std::byte> out)const override {
    if(!repeat()||at>stamp_.extent||out.size()>stamp_.extent-at)deny();
    if(out.empty())return;
    if(calls_>=FixedCarrierOutputTransfer::maximum_read_calls||
        out.size()>FixedCarrierOutputTransfer::maximum_read_bytes-bytes_)deny();
    ++calls_;bytes_+=out.size();
    if(!read_at(owner_.get(),at,out,*limit_,native_reads_)||!repeat())deny();
  }
  void write_exact(std::uint64_t,std::span<const std::byte>)override{deny();}
  void admit_write(std::uint64_t)override{deny();}
  void flush()override{deny();}
  bool backing_degraded()const noexcept override{return !owner_.owned();}
  bool repeat()const noexcept {
    if(!owner_.owned())return false;
    try {
      a::Stamp current{};
      if(limit_&&limit_->live()&&parent_&&parent_->repeat()&&
         a::ordinary_stamp(owner_.get(),path_,current)&&current==stamp_)return true;
    }catch(...){}
    owner_.unknown();return false;
  }
  bool close()noexcept {
    if(!repeat()){owner_.unknown();return false;}
    return owner_.close();
  }
  void hold()noexcept{owner_.unknown();}
  const a::Stamp& admitted()const noexcept{return stamp_;}
  bool exact_parent(const TransferFileIdentity& expected)const{return parent_&&repeat()&&b::identity_match(parent_->id(),expected);}
  std::uint64_t calls()const noexcept{return calls_;}
  std::uint64_t bytes()const noexcept{return bytes_;}
  std::uint64_t native_reads()const noexcept{return native_reads_;}
 protected:
  bool allows_writer()const noexcept override{return false;}
 private:
  [[noreturn]]void deny()const{
    owner_.unknown();throw std::runtime_error("B2 held read refused");
  }
  mutable a::ExplicitHandle owner_;
  fs::path path_;
  a::Directory* parent_=nullptr;
  const Deadline* limit_=nullptr;
  a::Stamp stamp_{};
  mutable std::uint64_t calls_=0,bytes_=0,native_reads_=0;
};
struct WholeObservation {
  Digest raw_blake3{},sha256{};
  std::array<std::byte,512> footer{};
  std::uint64_t pieces=0;
};
inline std::optional<WholeObservation> observe_whole(const std::shared_ptr<HeldRead>& file,
    bool fixed_image) {
  if(!file||!file->repeat()||(fixed_image&&file->extent()!=logical_extent))return {};
  WholeObservation out{};b::DigestBuilder digest;w::Sha256 sha;
  if(!sha.start())return {};
  const auto length=file->extent();
  std::vector<std::byte> buffer(fixed_image?FixedFileCarrier::seed_piece_bytes:65536U);
  for(std::uint64_t at=0;at<length;){
    const auto count=static_cast<std::size_t>((std::min)(length-at,std::uint64_t{buffer.size()}));
    auto chunk=std::span(buffer).first(count);
    file->read_exact(at,chunk);digest.add(chunk);
    if(!b::sha_add(sha,chunk))return {};
    if(fixed_image&&at==image_data&&count==out.footer.size())
      std::ranges::copy(chunk,out.footer.begin());
    at+=count;++out.pieces;
  }
  out.raw_blake3=digest.finish();
  if(!sha.finish(out.sha256)||!w::nonzero(out.sha256)||!w::nonzero(out.raw_blake3)||
      (fixed_image&&(!w::nonzero(out.footer)||out.pieces!=image_data/FixedFileCarrier::seed_piece_bytes+1))||
      !file->repeat())return {};
  return out;
}
inline Digest backing_token(const a::Identity& id)noexcept {
  std::array<std::byte,24> data{};
  a::write_le(data,0,8,id.volume);a::copy_bytes(data,8,id.id);
  return id.valid()?sha_domain("FLTZ-H10-STAGE-B2-HELD-BACKING-v1",data):Digest{};
}
inline StoreIdentity owner_token(const Digest& token)noexcept {
  StoreIdentity id{};std::copy_n(token.begin(),id.size(),id.begin());return id;
}
// One separate raw export target, exact CREATE_NEW share0, no truncate,
// delete, reuse, or arbitrary target. The maintained SeedExport borrows the
// existing StoreByteIo writer lease; the only caller invoking close() does
// so after successful stage() and exclusive ownership/flush. Synchronous
// known operations; ambiguous status ends this one target's custody.
class RawTarget final:public StoreByteIo {
 public:
  bool create(const fs::path& path,a::Directory& parent,const Deadline& limit) {
    if(!a::ordinary_local(path)||path.parent_path()!=parent.path()||path.filename()!=L"carrier.vhd"||
       !parent.repeat()||!a::absent(path)||!limit.live()||owner_.state()!=a::Ownership::empty)return false;
    const auto destination=volume_file_destination(path);
    if(destination.available_growth<logical_extent||destination.geometry.maximum_extent<logical_extent)return false;
    path_=path;parent_=&parent;limit_=&limit;
    if(!owner_.take(CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr))||
       !w::flag_exact(owner_.get(),false)||!a::ordinary_stamp(owner_.get(),path_,initial_)||
       initial_.extent||initial_.attrs&forbidden_regular||initial_.file.volume!=parent.id().volume||
       initial_.file==parent.id()){owner_.unknown();return false;}
    return repeat();
  }
  std::uint64_t extent()const override{if(!repeat())deny();return frontier_;}
  StoreIoContract contract()const noexcept override{return b::contract;}
  bool backing_degraded()const noexcept override{return !owner_.owned();}
  void verify_backing()const override{(void)extent();}
  void read_exact(std::uint64_t,std::span<std::byte>)const override{deny();}
  void admit_write(std::uint64_t extent)override {
    if(admitted_||extent!=logical_extent||frontier_||!repeat())deny();
    admitted_=true;
  }
  void write_exact(std::uint64_t at,std::span<const std::byte> bytes)override {
    if(!admitted_||flushed_||at!=frontier_||bytes.empty()||bytes.size()>FixedFileCarrier::seed_piece_bytes||
       frontier_>logical_extent||bytes.size()>logical_extent-frontier_||!repeat()||
       writes_>=image_data/FixedFileCarrier::seed_piece_bytes+1)deny();
    ++writes_;
    if(!write_at(owner_.get(),at,bytes,*limit_,native_writes_))deny();
    frontier_+=bytes.size();if(!repeat())deny();
  }
  void flush()override {
    if(!admitted_||flushed_||frontier_!=logical_extent||!repeat()||
       writes_!=image_data/FixedFileCarrier::seed_piece_bytes+1)deny();
    if(!FlushFileBuffers(owner_.get())||!limit_->live()||!repeat())deny();
    flushed_=true;
  }
  bool repeat()const noexcept {
    if(!owner_.owned())return false;
    try {
      a::Stamp now{};
      if(parent_&&parent_->repeat()&&limit_&&limit_->live()&&
         a::ordinary_stamp(owner_.get(),path_,now)&&now.file==initial_.file&&now.creation==initial_.creation&&
         now.extent==frontier_&&!(now.attrs&forbidden_regular)&&now.links==1)return true;
    }catch(...){}
    owner_.unknown();return false;
  }
  bool close(a::Stamp& preclose)noexcept {
    if(!flushed_||frontier_!=logical_extent||!repeat()||
       !a::ordinary_stamp(owner_.get(),path_,preclose)){owner_.unknown();return false;}
    return owner_.close();
  }
  const a::Identity& identity()const noexcept{return initial_.file;}
  std::uint64_t writes()const noexcept{return writes_;}
  std::uint64_t native_writes()const noexcept{return native_writes_;}
 protected:
  bool allows_writer()const noexcept override{return owner_.owned()&&!admitted_&&!flushed_;}
 private:
  [[noreturn]]void deny()const{
    owner_.unknown();throw std::runtime_error("B2 raw export target held");
  }
  mutable a::ExplicitHandle owner_;
  fs::path path_;
  a::Directory* parent_=nullptr;
  const Deadline* limit_=nullptr;
  a::Stamp initial_{};
  std::uint64_t frontier_=0,writes_=0,native_writes_=0;
  bool admitted_=false,flushed_=false;
};
// Same object is both the sole issued StoreByteIo owner and the actual
// healthy flush observer; no alias escapes it or reopens the backing.
class ObservedBacking final:public StoreByteIo,public FixedCarrierFlushObservation {
 public:
  explicit ObservedBacking(std::shared_ptr<StoreByteIo> source):source_(std::move(source)){
    if(!source_)throw std::invalid_argument("B2 sole issued backing");
  }
  std::uint64_t extent()const override{return source_->extent();}
  void read_exact(std::uint64_t at,std::span<std::byte> out)const override{source_->read_exact(at,out);}
  void write_exact(std::uint64_t at,std::span<const std::byte> in)override {
    if(at>capacity||in.size()>capacity-at)throw std::runtime_error("B2 backing cap");
    source_->write_exact(at,in);
  }
  void admit_write(std::uint64_t end)override{
    if(end>capacity)throw std::runtime_error("B2 backing cap");
    source_->admit_write(end);
  }
  StoreIoContract contract()const noexcept override{return source_->contract();}
  void verify_backing()const override{source_->verify_backing();}
  std::uint64_t content_revision()const override{return source_->content_revision();}
  bool backing_degraded()const noexcept override{return source_->backing_degraded();}
  void flush()override {
    try{source_->flush();successful_.fetch_add(1);}
    catch(...){refused_.fetch_add(1);throw;}
  }
  std::uint64_t successful()const noexcept{return successful_.load();}
  std::uint64_t refused()const noexcept{return refused_.load();}
 private:
  std::shared_ptr<StoreByteIo> source_;
  std::atomic<std::uint64_t> successful_{0},refused_{0};
};
struct GuestStamp {
  a::Identity id{};
  std::int64_t created=0,write=0,change=0;
  DWORD attrs=0;
  bool operator==(const GuestStamp&)const=default;
};
inline bool guest_observe(HANDLE h,std::wstring_view guid_path,GuestStamp& out)noexcept {
  std::array<wchar_t,256> path{};
  const auto n=GetFinalPathNameByHandleW(h,path.data(),static_cast<DWORD>(path.size()),
      FILE_NAME_NORMALIZED|VOLUME_NAME_GUID);
  FILE_STANDARD_INFO info{};FILE_ATTRIBUTE_TAG_INFO tag{};FILE_BASIC_INFO basic{};GuestStamp s{};
  if(!n||n>=path.size()||!a::ordinal(std::wstring_view(path.data(),n),guid_path)||
     GetFileType(h)!=FILE_TYPE_DISK||!a::identity(h,s.id)||
     !GetFileInformationByHandleEx(h,FileStandardInfo,&info,static_cast<DWORD>(sizeof(info)))||
     info.Directory||info.DeletePending||info.NumberOfLinks!=1||info.EndOfFile.QuadPart!=static_cast<LONGLONG>(guest_bytes)||
     !GetFileInformationByHandleEx(h,FileAttributeTagInfo,&tag,static_cast<DWORD>(sizeof(tag)))||
     tag.FileAttributes&(forbidden_regular|FILE_ATTRIBUTE_DIRECTORY)||
     !GetFileInformationByHandleEx(h,FileBasicInfo,&basic,static_cast<DWORD>(sizeof(basic)))||
     basic.FileAttributes!=tag.FileAttributes||basic.CreationTime.QuadPart<=0||
     basic.LastWriteTime.QuadPart<=0||basic.ChangeTime.QuadPart<=0)return false;
  s.created=basic.CreationTime.QuadPart;s.write=basic.LastWriteTime.QuadPart;
  s.change=basic.ChangeTime.QuadPart;s.attrs=basic.FileAttributes;out=s;return true;
}
inline bool fixed_letter(std::wstring_view volume,
                         FixedCarrierLocalRoot selected=FixedCarrierLocalRoot::fixture())noexcept {
  std::array<wchar_t,64> name{};std::array<wchar_t,1024> target{};
  const auto n=QueryDosDeviceW(selected.dos(),target.data(),static_cast<DWORD>(target.size()));
  if(GetDriveTypeW(selected.root())!=DRIVE_FIXED||
      !GetVolumeNameForVolumeMountPointW(selected.root(),name.data(),static_cast<DWORD>(name.size())))return false;
  const auto end=std::ranges::find(name,L'\0');
  return end!=name.end()&&a::ordinal(std::wstring_view(name.data(),static_cast<std::size_t>(end-name.begin())),volume)&&
    n>2&&n<target.size()&&target[n-1]==L'\0'&&target[n-2]==L'\0'&&
    std::ranges::find(std::span(target).first(n-2),L'\0')==std::span(target).first(n-2).end();
}
// Independent supervisor observation of the same three current bridge
// absence predicates. Never remove a foreign or unexpected mapping.
inline bool fixed_letter_absent(FixedCarrierLocalRoot selected=FixedCarrierLocalRoot::fixture())noexcept {
  std::array<wchar_t,1024> target{};std::array<wchar_t,128> volume{};
  SetLastError(ERROR_SUCCESS);
  const auto n=QueryDosDeviceW(selected.dos(),target.data(),static_cast<DWORD>(target.size()));
  const auto dos_error=n?ERROR_SUCCESS:GetLastError();
  SetLastError(ERROR_SUCCESS);
  const auto named=GetVolumeNameForVolumeMountPointW(selected.root(),volume.data(),static_cast<DWORD>(volume.size()))!=FALSE;
  const auto volume_error=named?ERROR_SUCCESS:GetLastError();
  return !n&&dos_error==ERROR_FILE_NOT_FOUND&&!named&&
      (volume_error==ERROR_FILE_NOT_FOUND||volume_error==ERROR_PATH_NOT_FOUND)&&
      GetDriveTypeW(selected.root())==DRIVE_NO_ROOT_DIR;
}
inline bool guest_read(HANDLE h,std::wstring_view exact_path,const GuestStamp& expected,
                       bool after,const Deadline& limit,std::uint64_t& calls)noexcept {
  GuestStamp current{};w::Sha256 sha;Digest actual{};
  if(!guest_observe(h,exact_path,current)||current!=expected||!sha.start())return false;
  std::array<std::byte,4096> piece{};
  for(std::uint64_t at=0;at<guest_bytes;){
    const auto n=static_cast<std::size_t>((std::min)(guest_bytes-at,std::uint64_t{piece.size()}));
    auto chunk=std::span(piece).first(n);
    if(!read_at(h,at,chunk,limit,calls))return false;
    for(std::size_t i=0;i<n;++i)if(chunk[i]!=guest_byte(at+i,after))return false;
    if(!b::sha_add(sha,chunk))return false;
    at+=n;
  }
  return sha.finish(actual)&&actual==(after?guest_final_sha:guest_initial_sha)&&
      guest_observe(h,exact_path,current)&&current==expected&&limit.live();
}
struct GuestProof {
  a::Identity identity{};
  std::uint64_t reads=0,writes=0,flushes=0;
};
// Stock preprobe (no expected id), worker GUID read, or parent's exact
// admitted local-root write. The original seed guest identity is separately obtained while
// attached and then pinned into trusted authority. One OPEN_EXISTING and
// one explicit known close. A mismatch never authorizes a successor.
inline std::optional<GuestProof> guest(std::wstring_view volume,bool letter,bool change,
    bool after,const a::Identity* expected,const Deadline& limit,
    FixedCarrierLocalRoot selected=FixedCarrierLocalRoot::fixture()) {
  if(volume.size()!=49||!volume.starts_with(L"\\\\?\\Volume{")||!volume.ends_with(L"}\\")||
     (change&&(!letter||after||!expected))||(letter&&!fixed_letter(volume,selected))||!limit.live())return {};
  const auto wanted=std::wstring(volume)+std::wstring(guest_name);
  const auto path=letter?std::wstring(selected.root())+std::wstring(guest_name):wanted;
  a::ExplicitHandle file;
  if(!file.take(CreateFileW(path.c_str(),GENERIC_READ|(change?GENERIC_WRITE:0),FILE_SHARE_READ,
      nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|(change?FILE_FLAG_WRITE_THROUGH:0),nullptr))||
      !w::flag_exact(file.get(),false))return {};
  GuestStamp pre{},post{};GuestProof proof{};
  if(!guest_observe(file.get(),wanted,pre)||(expected&&pre.id!=*expected)||
     !guest_read(file.get(),wanted,pre,after,limit,proof.reads))return {};
  proof.identity=pre.id;
  if(change){
    std::array<std::byte,guest_patch_bytes> bytes{};
    for(std::size_t i=0;i<bytes.size();++i)bytes[i]=guest_byte(guest_patch_at+i,true);
    if(!fixed_letter(volume,selected)||!guest_observe(file.get(),wanted,post)||post!=pre||
       !write_at(file.get(),guest_patch_at,bytes,limit,proof.writes)||
       !FlushFileBuffers(file.get())||!limit.live())return {};
    ++proof.flushes;
    if(!guest_observe(file.get(),wanted,post)||post.id!=pre.id||post.created!=pre.created||
       !guest_read(file.get(),wanted,post,true,limit,proof.reads)||!fixed_letter(volume,selected))return {};
  }
  if(!file.close()||!limit.live()||(letter&&!fixed_letter(volume,selected)))return {};
  return proof;
}
inline bool stock_dokan()noexcept {
  static_assert(DOKAN_VERSION==231&&DOKAN_DRIVER_VERSION==0x0000190);
  const auto dll=GetModuleHandleW(L"dokan2.dll");
  std::array<wchar_t,256> text{};
  const auto n=dll?GetModuleFileNameW(dll,text.data(),static_cast<DWORD>(text.size())):0;
  if(!n||n>=text.size()||
      !a::ordinal(std::wstring_view(text.data(),n),L"C:\\Windows\\System32\\dokan2.dll")||
      DokanVersion()!=DOKAN_VERSION)return false;
  DokanInit();return DokanDriverVersion()==DOKAN_DRIVER_VERSION;
}
struct ColdComparison {Digest raw{},logical{},sha256{};std::uint64_t changed=0,pieces=0;};
inline std::optional<ColdComparison> compare_cold(const std::shared_ptr<HeldRead>& seed,
    const std::shared_ptr<HeldRead>& cold,const TransferOutputSeal& terminal,std::span<const Interval> intervals) {
  if(!seed||!cold||!seed->repeat()||!cold->repeat()||seed->extent()!=logical_extent||
     cold->extent()!=terminal.file.extent||!b::same_preclose(cold->admitted(),terminal.file,false)||
     !cold->exact_parent(terminal.file.parent)||!terminal.checkpoint.accepted.generation||
     seed->admitted().file==cold->admitted().file)return {};
  const auto raw=observe_whole(cold,false);
  if(!raw||raw->raw_blake3!=terminal.raw||raw->pieces!=terminal.raw_pieces)return {};
  const auto& accepted=terminal.checkpoint.accepted;
  auto objects=PagedObjectStoreSnapshot::open(cold,limits);
  objects.verify_all();const auto mirror=objects.info();
  if(!mirror.mirrored_payloads||mirror.degraded_roots||mirror.degraded_metadata||
     mirror.degraded_payloads||mirror.generation!=accepted.generation)return {};
  auto image=NativeFilesystemSnapshot::open(std::move(objects));
  image.verify_all();const auto store=image.storage_info();
  if(image.identity()!=accepted.image||image.sequence()!=accepted.sequence||
     image.image_storage().kind!=NativeImageKind::indexed_paged||image.needs_session_recovery()||
     store.generation!=accepted.generation||store.checkpoint_generation!=accepted.generation-1||
     !store.replicated_checkpoint||store.degraded_root||store.degraded_checkpoint)return {};
  const auto root=image.stat("");
  if(!root.directory||!root.inode)return {};
  const auto children=image.list_inode_page(root.inode,{},2);
  const auto file=image.stat(FixedFileCarrier::seed_file_name);
  if(children.next||children.entries.size()!=1||children.entries.front().path!=FixedFileCarrier::seed_file_name||
     children.entries.front().inode!=accepted.inode||children.entries.front().directory||file.directory||
     file.inode!=accepted.inode||file.path!=FixedFileCarrier::seed_file_name||file.logical_bytes!=logical_extent)return {};
  UnionComparison comparison(intervals);b::DigestBuilder logical;w::Sha256 sha;
  if(!sha.start())return {};
  std::vector<std::byte> buffer(FixedFileCarrier::seed_piece_bytes);
  ColdComparison out{};out.raw=raw->raw_blake3;
  for(std::uint64_t at=0;at<logical_extent;){
    const auto n=static_cast<std::uint32_t>((std::min)(logical_extent-at,
        std::uint64_t{FixedFileCarrier::seed_piece_bytes}));
    auto before=std::span(buffer).first(n);seed->read_exact(at,before);
    const auto after=image.read(FixedFileCarrier::seed_file_name,at,n);
    if(after.size()!=n||!comparison.piece(before,after)||
       (at==image_data&&(!std::ranges::equal(after,accepted.trailer)||!std::ranges::equal(before,accepted.trailer))))return {};
    logical.add(after);if(!b::sha_add(sha,after))return {};
    ++out.pieces;at+=n;
  }
  out.logical=logical.finish();out.changed=comparison.changed();
  if(!comparison.finish()||!sha.finish(out.sha256)||!w::nonzero(out.sha256)||
      out.logical!=terminal.checkpoint.logical||out.pieces!=image_data/FixedFileCarrier::seed_piece_bytes+1||
      !seed->repeat()||!cold->repeat())return {};
  return out;
}
} // namespace flitzfs::detail::h10_b2
