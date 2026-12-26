#include "store_file.hpp"
#include "flitzfs/read_only_file.hpp"
#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/windows_path.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#ifdef _WIN32
#include "windows/maintenance_backing.hpp"
#define NOMINMAX
#include "windows/positioned_file_io.hpp"
#include "windows/fixed_carrier_output_transfer.hpp"
#include "blake3.h"
#include <cstring>
#include "windows/volume_file_lifetime.hpp"
#include <winioctl.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/statvfs.h>
#include <unistd.h>
#endif

namespace flitzfs::detail {
namespace {
[[noreturn]] void fail(const char* message) { throw std::runtime_error(std::string("FlitzFS store file: ")+message); }
constexpr std::uint64_t kReserve=1024ULL*1024*1024;
constexpr std::uint64_t kMemory=640ULL*1024*1024; // 512 MiB reserve + 64 MiB cache + 64 MiB staging allowance.
constexpr auto maximum_windows_file_bytes=static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
void memory_headroom() {
#ifdef _WIN32
  MEMORYSTATUSEX m{};m.dwLength=sizeof(m);
  if(!GlobalMemoryStatusEx(&m) || m.ullAvailPhys<kMemory || m.ullAvailPageFile<kMemory)
    fail("unavailable physical/commit memory headroom");
#elif defined(__linux__)
  std::ifstream input("/proc/meminfo",std::ios::binary);
  std::array<char,16384> raw{};
  input.read(raw.data(),static_cast<std::streamsize>(raw.size()));
  if(!input.eof() || input.bad()) fail("cannot bound memory telemetry");
  std::istringstream lines(std::string(raw.data(),static_cast<std::size_t>(input.gcount())));
  std::string line;std::uint64_t available=0,limit=0,committed=0;
  bool have_available=false,have_limit=false,have_committed=false;
  while(std::getline(lines,line)) {
    std::istringstream row(line);std::string key,unit;std::uint64_t value=0;
    if(!(row>>key>>value>>unit)) continue;
    if(unit!="kB" || value>(std::numeric_limits<std::uint64_t>::max)()/1024) continue;
    if(key=="MemAvailable:") {available=value*1024;have_available=true;}
    if(key=="CommitLimit:") {limit=value*1024;have_limit=true;}
    if(key=="Committed_AS:") {committed=value*1024;have_committed=true;}
  }
  if(!have_available || !have_limit || !have_committed || available<kMemory ||
      committed>limit || limit-committed<kMemory) fail("unavailable physical/commit memory headroom");
#else
  fail("file backend resource telemetry not qualified on this platform");
#endif
}
void path_policy(const std::filesystem::path& p) {
  if(p.empty() || p.filename().empty() || p==p.root_path()) fail("specific ordinary file required");
#ifdef _WIN32
  if(!ordinary_windows_file_path(p.native())) fail("unsafe Windows output path");
#else
  if(p.native().find(char{0})!=std::string::npos) fail("embedded NUL");
  const auto normal=p.lexically_normal().string();
  for(const auto* prefix:{"/dev","/proc","/sys"}) {
    const std::string base(prefix);
    if(normal==base || normal.rfind(base+"/",0)==0) fail("device/system output forbidden");
  }
#endif
}
#ifdef _WIN32
struct PinnedDirectory {
  HANDLE handle=INVALID_HANDLE_VALUE;
  std::wstring volume_path,volume_root;
  UINT drive_type=DRIVE_UNKNOWN;
  PinnedDirectory()=default;
  PinnedDirectory(const PinnedDirectory&)=delete;
  PinnedDirectory& operator=(const PinnedDirectory&)=delete;
  ~PinnedDirectory(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
};
std::wstring opened_path(HANDLE handle,DWORD volume_name) {
  const auto flags=FILE_NAME_NORMALIZED|volume_name;
  const auto required=GetFinalPathNameByHandleW(handle,nullptr,0,flags);
  if(!required || required>32768)fail("cannot resolve the opened volume-file path");
  std::wstring actual(required,L'\0');
  const auto length=GetFinalPathNameByHandleW(handle,actual.data(),required,flags);
  if(!length || length>=required)fail("cannot resolve the opened volume-file path");
  actual.resize(length);
  return actual;
}
bool same_windows_path(std::wstring_view left,std::wstring_view right) noexcept {
  return CompareStringOrdinal(left.data(),static_cast<int>(left.size()),
      right.data(),static_cast<int>(right.size()),TRUE)==CSTR_EQUAL;
}
void require_opened_path(HANDLE handle,std::filesystem::path path) {
  path.make_preferred();
  if(!same_windows_path(opened_path(handle,VOLUME_NAME_DOS),L"\\\\?\\"+path.native()))
    fail("the opened volume-file path is redirected");
}
std::wstring volume_root_from_path(std::wstring_view actual) {
  const std::wstring_view prefix=L"\\\\?\\Volume{";
  const auto end=actual.find(L'\\',prefix.size());
  if(!actual.starts_with(prefix) || end==std::wstring::npos || end<=prefix.size() || actual[end-1]!=L'}')
    fail("cannot identify the opened local volume");
  return std::wstring(actual.substr(0,end+1));
}
bool local_volume_drive(UINT type) noexcept {
  return type==DRIVE_FIXED || type==DRIVE_REMOVABLE;
}
std::optional<std::uint64_t> available_volume_growth(const std::wstring& volume,
    const VolumeFileLifetime* lifetime=nullptr) {
  if(lifetime)lifetime->check();
  ULARGE_INTEGER available{},capacity{};
  const auto queried=GetDiskFreeSpaceExW(volume.c_str(),&available,&capacity,nullptr);
  if(lifetime)lifetime->check(queried?ERROR_SUCCESS:GetLastError());
  if(!queried || !capacity.QuadPart || available.QuadPart>capacity.QuadPart)
    fail("cannot verify space on the opened volume");
  // Small removable media need a reserve related to their capacity. Protect
  // larger volumes with the same reserve used by the file adapter.
  const auto reserve=(std::min)(kReserve,capacity.QuadPart/16+(capacity.QuadPart%16!=0));
  if(available.QuadPart<reserve)return {};
  return available.QuadPart-reserve;
}
std::uint64_t admit_volume_space(const std::wstring& volume,std::uint64_t growth,const VolumeFileLifetime& lifetime) {
  const auto available=available_volume_growth(volume,&lifetime);
  if(!available || growth>*available)fail("insufficient verified volume reserve");
  return *available;
}
void pin_volume_directory(PinnedDirectory& pinned,std::filesystem::path file) {
  file.make_preferred();
  if(!file.is_absolute() || file!=file.lexically_normal() || !local_volume_drive(GetDriveTypeW(file.root_path().c_str())))
    fail("volume file requires an absolute path on a local fixed or removable drive");
  const auto path=file.parent_path();
  pinned.handle=CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
      nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
  FILE_ATTRIBUTE_TAG_INFO info{};
  if(pinned.handle==INVALID_HANDLE_VALUE ||
      !GetFileInformationByHandleEx(pinned.handle,FileAttributeTagInfo,&info,sizeof(info)) ||
      !(info.FileAttributes&FILE_ATTRIBUTE_DIRECTORY) || (info.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))
    fail("cannot pin the volume-file directory");
  require_opened_path(pinned.handle,path);
  pinned.volume_path=opened_path(pinned.handle,VOLUME_NAME_GUID);
  pinned.volume_root=volume_root_from_path(pinned.volume_path);
  pinned.drive_type=GetDriveTypeW(pinned.volume_root.c_str());
  if(!local_volume_drive(pinned.drive_type))
    fail("the opened parent has no supported local volume");
}
FILE_STORAGE_INFO validate_volume_storage(HANDLE file,StoreIoContract qualified) {
  FILE_STORAGE_INFO disk{};
  if(!GetFileInformationByHandleEx(file,FileStorageInfo,&disk,sizeof(disk)) ||
      disk.ByteOffsetForSectorAlignment || disk.ByteOffsetForPartitionAlignment)
    fail("volume storage alignment is unavailable or incompatible");
  for(auto unit:{disk.LogicalBytesPerSector,disk.PhysicalBytesPerSectorForAtomicity,
      disk.FileSystemEffectivePhysicalBytesPerSectorForAtomicity}) {
    if(!unit || (unit&(unit-1)) || unit>qualified.write_failure_unit_bytes)
      fail("live storage geometry exceeds the qualified failure unit");
  }
  return disk;
}
VolumeFileGeometry query_volume_file_geometry(HANDLE file,const std::wstring& volume) {
  wchar_t filesystem[32]{};
  DWORD flags=0;
  if(!GetVolumeInformationByHandleW(file,nullptr,0,nullptr,nullptr,&flags,filesystem,static_cast<DWORD>(std::size(filesystem))))
    return volume_file_geometry({},false,0);
  std::uint64_t cluster_bytes=0;
  if(std::wstring_view(filesystem)==L"NTFS") {
    DWORD sectors=0,sector_bytes=0,free_clusters=0,total_clusters=0;
    if(GetDiskFreeSpaceW(volume.c_str(),&sectors,&sector_bytes,&free_clusters,&total_clusters))
      cluster_bytes=static_cast<std::uint64_t>(sectors)*sector_bytes;
  }
  return volume_file_geometry(filesystem,(flags&FILE_SUPPORTS_SPARSE_FILES)!=0,cluster_bytes);
}
// Internal same-file-object transfer observations; no arbitrary handle-mask
// inference, no attempt to reopen the inherited backing or change its path.
TransferFileIdentity transfer_identity(HANDLE h) {
  FILE_ID_INFO id{};
  if(h==INVALID_HANDLE_VALUE||!h||GetFileType(h)!=FILE_TYPE_DISK||
      !GetFileInformationByHandleEx(h,FileIdInfo,&id,sizeof(id))||!id.VolumeSerialNumber)
    fail("transfer held file identity");
  TransferFileIdentity out{};out.volume=id.VolumeSerialNumber;
  static_assert(sizeof(id.FileId.Identifier)==sizeof(out.file));
  std::memcpy(out.file.data(),id.FileId.Identifier,out.file.size());
  if(std::ranges::all_of(out.file,[](std::byte b){return b==std::byte{};}))
    fail("transfer zero file identity");
  return out;
}
bool transfer_contract_equal(StoreIoContract a,StoreIoContract b) noexcept {
  return a.write_failure_unit_bytes==b.write_failure_unit_bytes&&
      a.successful_flush_persists==b.successful_flush_persists&&
      a.isolated_range_reclamation==b.isolated_range_reclamation&&
      a.isolated_tail_truncation==b.isolated_tail_truncation;
}
bool transfer_contract_admitted(StoreIoContract c) noexcept {
  // Stage B preserves the actual C9 ordinary dense provider contract.
  return c.write_failure_unit_bytes==4096&&c.successful_flush_persists&&
      !c.isolated_range_reclamation&&!c.isolated_tail_truncation;
}
bool transfer_digest_nonzero(const Digest& digest) noexcept {
  return std::ranges::any_of(digest,[](std::byte b){return b!=std::byte{};});
}
bool transfer_binding_admitted(const FixedCarrierBinding& a,std::uint64_t capacity) noexcept {
  return capacity>0&&capacity<=2ULL*1024*1024*1024&&
      std::ranges::any_of(a.image,[](std::byte b){return b!=std::byte{};})&&
      a.inode&&a.sequence&&a.generation>1&&a.data_bytes>=FixedFileCarrier::minimum_data_bytes&&
      a.data_bytes<=FixedCarrierOutputTransfer::maximum_logical_bytes&&
      a.data_bytes%FixedFileCarrier::trailer_bytes==0&&
      std::ranges::any_of(a.trailer,[](std::byte b){return b!=std::byte{};});
}
bool transfer_checkpoint_admitted(const TransferCheckpoint& c) noexcept {
  return transfer_binding_admitted(c.accepted,c.capacity)&&transfer_digest_nonzero(c.logical);
}
std::wstring transfer_target(const PinnedDirectory& parent,const std::filesystem::path& path) {
  auto target=parent.volume_path;
  if(target.empty())fail("transfer empty parent");
  if(target.back()!=L'\\')target+=L'\\';
  target+=path.filename().native();
  return target;
}
TransferFileStamp transfer_stamp(HANDLE file,const PinnedDirectory& parent,
                                  const std::filesystem::path& path) {
  if(parent.drive_type!=DRIVE_FIXED||GetDriveTypeW(parent.volume_root.c_str())!=DRIVE_FIXED||
      !same_windows_path(opened_path(parent.handle,VOLUME_NAME_GUID),parent.volume_path)||
      !same_windows_path(opened_path(file,VOLUME_NAME_GUID),transfer_target(parent,path)))
    fail("transfer fixed local parent/path identity");
  FILE_ATTRIBUTE_TAG_INFO pa{},fa{};FILE_STANDARD_INFO info{};FILE_BASIC_INFO basic{};
  // Private dense local stage only: conservatively refuse the recall-on-open
  // bit even where this metadata class may report its overlapping EA bit.
  constexpr DWORD nonlocal=FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|
      FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_DEVICE|FILE_ATTRIBUTE_VIRTUAL;
  if(!GetFileInformationByHandleEx(parent.handle,FileAttributeTagInfo,&pa,sizeof(pa))||
      !(pa.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(pa.FileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|nonlocal))||
      !GetFileInformationByHandleEx(file,FileAttributeTagInfo,&fa,sizeof(fa))||
      (fa.FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|
          FILE_ATTRIBUTE_COMPRESSED|FILE_ATTRIBUTE_ENCRYPTED|FILE_ATTRIBUTE_SPARSE_FILE|FILE_ATTRIBUTE_READONLY|
          nonlocal))||
      !GetFileInformationByHandleEx(file,FileStandardInfo,&info,sizeof(info))||info.Directory||
      info.DeletePending||info.NumberOfLinks!=1||info.EndOfFile.QuadPart<=0||info.AllocationSize.QuadPart<0||
      !GetFileInformationByHandleEx(file,FileBasicInfo,&basic,sizeof(basic))||
      basic.FileAttributes!=fa.FileAttributes)
    fail("transfer exact ordinary held backing properties");
  const auto id=transfer_identity(file),parent_id=transfer_identity(parent.handle);
  if(id.volume!=parent_id.volume||id==parent_id)fail("transfer parent/file identity");
  return {id,parent_id,basic.CreationTime.QuadPart,basic.LastWriteTime.QuadPart,
          basic.ChangeTime.QuadPart,static_cast<std::uint64_t>(info.EndOfFile.QuadPart),fa.FileAttributes};
}
#endif
class Input final:public StoreByteIo {
  mutable std::mutex mutex_;
  ReadOnlyFile file_;
 public:
  Input(ReadOnlyFile file,std::uint64_t limit):file_(std::move(file)) {
    file_.verify_shared_pin();
    if(!limit || file_.size()>limit)fail("physical input cap");
  }
  std::uint64_t extent() const override { return file_.size(); }
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
    std::lock_guard lock(mutex_);file_.read_exact_at(at,out.data(),out.size());
  }
  void verify_backing() const override {
    std::lock_guard lock(mutex_);file_.verify_shared_pin();
  }
  void write_exact(std::uint64_t,std::span<const std::byte>) override { fail("read-only backing"); }
  void flush() override { fail("read-only backing"); }
  void admit_write(std::uint64_t) override { fail("read-only backing"); }
  StoreIoContract contract() const noexcept override { return {}; }
};
class Output final:public NativeVolumeRangeIo
#ifdef _WIN32
    ,public DenseFileTailIo
#endif
{
  mutable std::mutex mutex_;
  StoreIoContract contract_;
  mutable std::uint64_t extent_=0;
  std::filesystem::path parent_path_;
  std::uint64_t capacity_; // Clamped by the opened backing before the provider is shared.
#ifdef _WIN32
  const bool volume_file_;
  bool transfer_borrowed_=false,transfer_stopping_=false;
  bool sparse_=false;
  std::uint64_t admitted_extent_=0;
  PinnedDirectory parent_pin_;
  HANDLE handle_=INVALID_HANDLE_VALUE;
  VolumeFileLifetime volume_lifetime_;
  std::optional<VolumeFileProfile> volume_profile_;
  std::optional<PositionedFileIo> demand_io_;
  mutable std::mutex capture_mutex_;
  mutable std::optional<PositionedFileIo> capture_io_;
  mutable std::atomic<std::uint64_t> published_extent_{0};
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
  std::shared_ptr<VolumeFileObserver> volume_observer_;
#endif
  bool has_allocations(std::uint64_t begin,std::uint64_t end) const {
    volume_lifetime_.check();
    MaintenanceBackingCall observed(MaintenanceBackingOperation::control);
    FILE_ALLOCATED_RANGE_BUFFER query{},range{};
    query.FileOffset.QuadPart=static_cast<LONGLONG>(begin);
    query.Length.QuadPart=static_cast<LONGLONG>(end-begin);
    const auto control=demand_io_->control(handle_,FSCTL_QUERY_ALLOCATED_RANGES,
        &query,sizeof(query),&range,sizeof(range));
    volume_lifetime_.check(control.error);
    if(control.error!=ERROR_SUCCESS && (control.error!=ERROR_MORE_DATA || control.bytes!=sizeof(range)))
      fail("cannot independently query sparse allocations");
    if(!control.bytes){observed.complete();return false;}
    if(control.bytes!=sizeof(range) || range.FileOffset.QuadPart<0 || range.Length.QuadPart<=0)
      fail("invalid sparse allocation range");
    const auto at=static_cast<std::uint64_t>(range.FileOffset.QuadPart);
    const auto length=static_cast<std::uint64_t>(range.Length.QuadPart);
    if(at>=end || (at<begin && length<=begin-at))fail("sparse allocation range does not intersect query");
    observed.complete();
    return true;
  }
  void read_positioned(std::uint64_t at,std::span<std::byte> out,std::uint64_t extent,
      const PositionedFileIo& request,const StoreCaptureReadScope* capture=nullptr) const {
    if(at>extent || out.size()>extent-at)fail("read outside backing extent");
    volume_lifetime_.check();
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    if(volume_observer_ && !out.empty())volume_observer_->before_read();
#endif
    MaintenanceBackingCall observed(MaintenanceBackingOperation::read,out.size(),!out.empty());
    while(!out.empty()) {
      const auto bytes=static_cast<DWORD>((std::min)(out.size(),std::size_t{0x7ffff000}));
      const auto result=request.read(handle_,at,out.data(),bytes,capture);
      volume_lifetime_.check(result.error);
      if(capture && result.error==ERROR_OPERATION_ABORTED)throw StoreCaptureInterrupted{};
      if(result.error!=ERROR_SUCCESS || !result.bytes || result.bytes>bytes)fail("short/failed backing read");
      at+=result.bytes;
      out=out.subspan(result.bytes);
    }
    observed.complete();
  }
  void constrain_volume_extent(VolumeFileGeometry geometry,bool reopen) {
    if(contract_.isolated_range_reclamation && geometry.sparse_range_refusal)
      fail(geometry.sparse_range_refusal);
    if(!reopen && capacity_>geometry.maximum_extent)
      fail("the requested volume exceeds the backing filesystem's maximum file size");
    capacity_=(std::min)(capacity_,geometry.maximum_extent);
  }
  void admit_windows_growth(std::uint64_t projected,std::uint64_t growth) {
    if(projected<extent_ || projected>capacity_ || growth>capacity_)fail("projected extent outside budget");
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    if(!sparse_ && volume_observer_) {
      const auto ceiling=volume_observer_->growth_ceiling();
      const bool refused=ceiling && projected>*ceiling;
      volume_observer_->before_growth_admission(refused);
      if(refused)fail("mounted fixture provider ceiling");
    }
#endif
    memory_headroom();
    if(volume_file_) {
      MaintenanceBackingCall observed(MaintenanceBackingOperation::control);
      [[maybe_unused]] const auto available=admit_volume_space(parent_pin_.volume_root,growth,volume_lifetime_);
      observed.complete();
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
      if(!sparse_ && volume_observer_)volume_observer_->after_growth_admission({extent_,projected,available});
#endif
    }else {
      std::error_code ec;const auto free=std::filesystem::space(parent_path_,ec);
      if(ec || free.available==static_cast<std::uintmax_t>(-1) || free.available<kReserve || growth>free.available-kReserve)
        fail("insufficient verified disk reserve");
    }
    admitted_extent_=projected;
  }
#else
  int fd_=-1,parent_=-1;
  bool parent_synced_=false;
#endif
  void refresh_extent() const {
#ifdef _WIN32
    MaintenanceBackingCall observed(MaintenanceBackingOperation::control,0,volume_file_);
    if(volume_file_)volume_lifetime_.check();
    LARGE_INTEGER size{};
    const auto sized=GetFileSizeEx(handle_,&size);
    if(volume_file_)volume_lifetime_.check(sized?ERROR_SUCCESS:GetLastError());
    if(!sized || size.QuadPart<0 ||
        static_cast<std::uint64_t>(size.QuadPart)>capacity_) fail("cannot qualify current file extent");
    extent_=static_cast<std::uint64_t>(size.QuadPart);
    if(volume_file_)published_extent_.store(extent_,std::memory_order_release);
    observed.complete();
#else
    struct stat st{};
    if(::fstat(fd_,&st)!=0 || !S_ISREG(st.st_mode) || st.st_size<0 ||
        static_cast<std::uint64_t>(st.st_size)>capacity_) fail("cannot qualify current file extent");
    extent_=static_cast<std::uint64_t>(st.st_size);
#endif
  }
#ifdef _WIN32
  std::optional<std::uint64_t> ordinary_file_allocation(std::uint64_t expected) const {
    if(!volume_file_ || sparse_)return std::nullopt;
    volume_lifetime_.check();
    MaintenanceBackingCall observed(MaintenanceBackingOperation::control);
    FILE_STANDARD_INFO info{};
    const auto sampled=GetFileInformationByHandleEx(handle_,FileStandardInfo,&info,sizeof(info));
    volume_lifetime_.check(sampled?ERROR_SUCCESS:GetLastError());
    if(!sampled || info.Directory || info.DeletePending || info.NumberOfLinks!=1 ||
        info.EndOfFile.QuadPart<0 || static_cast<std::uint64_t>(info.EndOfFile.QuadPart)!=expected ||
        info.AllocationSize.QuadPart<0)return std::nullopt;
    observed.complete();
    return static_cast<std::uint64_t>(info.AllocationSize.QuadPart);
  }
#endif
 public:
  Output(const std::filesystem::path& p,StoreIoContract c,bool reopen=false,
      std::optional<std::uint64_t> volume_limit=std::nullopt,
      [[maybe_unused]] std::wstring_view expected_volume={})
      :contract_(c),capacity_(volume_limit.value_or(kStoreMaxPhysicalBytes))
#ifdef _WIN32
       ,volume_file_(volume_limit.has_value())
#endif
  {
    path_policy(p);memory_headroom();
    const auto parent=p.parent_path().empty() ? std::filesystem::path(".") : p.parent_path();
    parent_path_=parent;
#ifdef _WIN32
    if(volume_file_) {
      if(!capacity_ || capacity_>maximum_windows_file_bytes || !valid_store_io_contract(c))
        fail("invalid persistent-file qualification");
      pin_volume_directory(parent_pin_,p);
      if(!expected_volume.empty() && !same_windows_path(parent_pin_.volume_root,expected_volume))
        fail("the selected backing volume has changed");
      admit_volume_space(parent_pin_.volume_root,0,volume_lifetime_);
      constrain_volume_extent(query_volume_file_geometry(parent_pin_.handle,parent_pin_.volume_root),reopen);
      demand_io_.emplace();
    }else {
      std::error_code ec;const auto space=std::filesystem::space(parent,ec);
      if(ec || space.available==static_cast<std::uintmax_t>(-1) || space.available<kReserve+kStoreMaxPhysicalBytes)
        fail("insufficient verified disk reserve");
    }
    auto target=p.native();
    if(volume_file_) {
      target=parent_pin_.volume_path;
      if(target.back()!=L'\\')target+=L'\\';
      target+=p.filename().native();
    }
    const auto flags=FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT|(volume_file_?FILE_FLAG_OVERLAPPED:0);
    handle_=CreateFileW(target.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,
        reopen?OPEN_EXISTING:CREATE_NEW,flags,nullptr);
    if(handle_==INVALID_HANDLE_VALUE) fail("exclusive creation failed");
    try {
      FILE_ATTRIBUTE_TAG_INFO attr{};FILE_STANDARD_INFO info{};LARGE_INTEGER size{};
      if(GetFileType(handle_)!=FILE_TYPE_DISK ||
          !GetFileInformationByHandleEx(handle_,FileAttributeTagInfo,&attr,sizeof(attr)) ||
          (attr.FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) ||
          !GetFileInformationByHandleEx(handle_,FileStandardInfo,&info,sizeof(info)) || info.NumberOfLinks!=1 ||
          !GetFileSizeEx(handle_,&size) || size.QuadPart<0 ||
          static_cast<std::uint64_t>(size.QuadPart)>capacity_ || (!reopen && size.QuadPart!=0))
        fail("backing is not an admissible single-link ordinary file");
      if(volume_file_) {
        if(attr.FileAttributes&(FILE_ATTRIBUTE_COMPRESSED|FILE_ATTRIBUTE_ENCRYPTED))
          fail("volume-file storage requires ordinary caching semantics");
        if(!same_windows_path(opened_path(handle_,VOLUME_NAME_GUID),target))
          fail("the opened file is redirected from the selected backing path");
        const auto disk=validate_volume_storage(handle_,c);
        const auto geometry=query_volume_file_geometry(handle_,parent_pin_.volume_root);
        constrain_volume_extent(geometry,reopen);
        if(static_cast<std::uint64_t>(size.QuadPart)>capacity_)fail("the backing file exceeds the live extent limit");
        sparse_=(attr.FileAttributes&FILE_ATTRIBUTE_SPARSE_FILE)!=0;
        if(sparse_ && !c.isolated_range_reclamation)
          fail("sparse volume file needs an isolated range contract");
        if(c.isolated_range_reclamation) {
          if(!reopen && !sparse_) {
            if(demand_io_->control(handle_,FSCTL_SET_SPARSE,nullptr,0).error!=ERROR_SUCCESS ||
                !GetFileInformationByHandleEx(handle_,FileAttributeTagInfo,&attr,sizeof(attr)) ||
                !(attr.FileAttributes&FILE_ATTRIBUTE_SPARSE_FILE))
              fail("cannot create the qualified sparse volume backing");
            sparse_=true;
          }
        }
        // A reopen can admit either storage profile. Bind the capabilities
        // exposed to the engine to the actual exclusively opened file.
        if(sparse_)contract_.isolated_tail_truncation=false;
        else contract_.isolated_range_reclamation=false;
        constexpr auto alignment_flags=STORAGE_INFO_FLAGS_ALIGNED_DEVICE|STORAGE_INFO_FLAGS_PARTITION_ALIGNED_ON_DEVICE;
        volume_profile_=VolumeFileProfile{geometry.maximum_extent,geometry.allocation_unit_bytes,
            disk.LogicalBytesPerSector,disk.PhysicalBytesPerSectorForAtomicity,disk.PhysicalBytesPerSectorForPerformance,
            disk.FileSystemEffectivePhysicalBytesPerSectorForAtomicity,disk.Flags&alignment_flags,c.write_failure_unit_bytes,
            parent_pin_.drive_type==DRIVE_REMOVABLE,sparse_};
      }
      extent_=admitted_extent_=static_cast<std::uint64_t>(size.QuadPart);
      if(volume_file_)published_extent_.store(extent_,std::memory_order_release);
    }catch(...) {CloseHandle(handle_);handle_=INVALID_HANDLE_VALUE;throw;}
#else
    parent_=::open(parent.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if(parent_<0) fail("cannot pin ordinary parent directory");
    struct statvfs space{};
    if(::fstatvfs(parent_,&space)!=0 || !space.f_frsize ||
        space.f_bavail<(kStoreMaxPhysicalBytes+kReserve+space.f_frsize-1)/space.f_frsize) {
      ::close(parent_);parent_=-1;fail("insufficient verified disk reserve");
    }
    const int flags=O_RDWR|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW|(reopen?0:(O_CREAT|O_EXCL));
    fd_=::openat(parent_,p.filename().c_str(),flags,0600);
    if(fd_<0) {::close(parent_);parent_=-1;fail("exclusive creation failed");}
    struct stat st{};
    if(::fstat(fd_,&st)!=0 || !S_ISREG(st.st_mode) || st.st_nlink!=1 || st.st_size<0 ||
        static_cast<std::uint64_t>(st.st_size)>kStoreMaxPhysicalBytes || (!reopen && st.st_size!=0) ||
        ::flock(fd_,LOCK_EX|LOCK_NB)!=0) {
      ::close(fd_);::close(parent_);fd_=parent_=-1;fail("backing is not an exclusively locked single-link regular file");
    }
    extent_=static_cast<std::uint64_t>(st.st_size);
#endif
  }
  ~Output() override {
#ifdef _WIN32
    if(!transfer_borrowed_&&handle_!=INVALID_HANDLE_VALUE) CloseHandle(handle_);
#else
    if(fd_>=0) ::close(fd_);
    if(parent_>=0) ::close(parent_);
#endif
  }
#if defined(_WIN32) && defined(FLITZFS_OBSERVE_VOLUME_PUBLICATION)
  void observe_volume(std::shared_ptr<VolumeFileObserver> observer) {
    if(!observer || volume_observer_)fail("invalid volume observer");
    volume_observer_=std::move(observer);
  }
#endif
  StoreIoContract contract() const noexcept override { return contract_; }
#ifdef _WIN32
 protected:
  bool allows_writer() const noexcept override {
    return !transfer_borrowed_&&!transfer_stopping_&&volume_lifetime_.current();
  }
 public:
  std::optional<VolumeFileProfile> volume_profile() const noexcept {
    return volume_lifetime_.current()?volume_profile_:std::nullopt;
  }
  std::optional<std::uint64_t> allocated_file_bytes(std::uint64_t expected) const override {
    std::lock_guard lock(mutex_);
    return ordinary_file_allocation(expected);
  }
  std::optional<std::uint64_t> observe_growth_end(std::uint64_t expected) const override {
    std::lock_guard lock(mutex_);
    if(!has_writer() || expected>capacity_ || !ordinary_file_allocation(expected))return {};
    MaintenanceBackingCall observed(MaintenanceBackingOperation::control);
    const auto growth=available_volume_growth(parent_pin_.volume_root,&volume_lifetime_);
    observed.complete();
    if(!growth)return {};
    const auto physical_ceiling=expected+(std::min)(*growth,capacity_-expected);
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    if(volume_observer_) {
      if(const auto ceiling=volume_observer_->growth_ceiling()) {
        if(*ceiling<expected)return {};
        return (std::min)(*ceiling,physical_ceiling);
      }
    }
#endif
    return physical_ceiling;
  }
  void shorten_file(std::uint64_t expected,std::uint64_t retained) override {
    std::lock_guard lock(mutex_);
    if(!has_writer() || !contract_.isolated_tail_truncation || retained<kStoreCommitUnit ||
        retained>=expected || expected>capacity_ || !ordinary_file_allocation(expected))
      fail("dense shortening requires the qualified exclusive ordinary file and matching extent");
    FILE_END_OF_FILE_INFO end{};
    end.EndOfFile.QuadPart=static_cast<LONGLONG>(retained);
    {
      MaintenanceBackingCall observed(MaintenanceBackingOperation::control);
      const auto shortened=SetFileInformationByHandle(handle_,FileEndOfFileInfo,&end,sizeof(end));
      volume_lifetime_.check(shortened?ERROR_SUCCESS:GetLastError());
      if(!shortened)fail("ordinary backing could not release its retired suffix");
      observed.complete();
    }
    const auto allocation=ordinary_file_allocation(retained);
    if(!allocation)fail("cannot confirm the shortened ordinary file");
    if(*allocation>retained) {
      // NTFS can retain preallocation until close. Request the already
      // verified EOF as the allocation, which the OS rounds to its unit.
      FILE_ALLOCATION_INFO release{};
      release.AllocationSize.QuadPart=static_cast<LONGLONG>(retained);
      MaintenanceBackingCall observed(MaintenanceBackingOperation::control);
      const auto reduced=SetFileInformationByHandle(handle_,FileAllocationInfo,&release,sizeof(release));
      volume_lifetime_.check(reduced?ERROR_SUCCESS:GetLastError());
      if(!reduced)fail("ordinary backing could not release allocation beyond its confirmed EOF");
      observed.complete();
    }
    refresh_extent();
    if(extent_!=retained)fail("shortened backing extent differs from the requested boundary");
    admitted_extent_=retained;
  }
#endif
  bool concurrent_reads_supported() const noexcept override {
#ifdef _WIN32
    return volume_file_;
#else
    return false;
#endif
  }
  bool supports_reclaimable_ranges() const noexcept override {
#ifdef _WIN32
    return sparse_;
#else
    return false;
#endif
  }
  std::uint64_t allocated_extent(std::uint64_t offset,std::uint64_t bytes) const override {
#ifdef _WIN32
    std::lock_guard lock(mutex_);
    if(!sparse_ || offset>capacity_ || bytes>capacity_-offset || offset%kStoreCommitUnit || bytes%kStoreCommitUnit)
      fail("invalid sparse allocation query");
    refresh_extent();
    if(offset>=extent_ || !bytes)return 0;
    const auto end=(std::min)(offset+bytes,extent_);
    // A one-entry suffix query answers presence. Binary search bounds work
    // independently of the number of fragments in the selected range.
    std::uint64_t first=0,last=(end-offset+kStoreCommitUnit-1)/kStoreCommitUnit;
    while(first<last) {
      const auto middle=first+(last-first)/2;
      if(has_allocations(offset+middle*kStoreCommitUnit,end))first=middle+1;
      else last=middle;
    }
    return first*kStoreCommitUnit;
#else
    (void)offset;(void)bytes;fail("range allocation query requires Windows");
#endif
  }
  void admit_range_write(std::uint64_t projected,std::uint64_t growth) override {
#ifdef _WIN32
    std::lock_guard lock(mutex_);refresh_extent();
    if(!sparse_ || !has_writer())fail("range growth needs an exclusive sparse volume owner");
    admit_windows_growth(projected,growth);
#else
    (void)projected;(void)growth;fail("range admission requires Windows");
#endif
  }
  void reclaim_range(std::uint64_t offset,std::uint64_t bytes) override {
#ifdef _WIN32
    std::lock_guard lock(mutex_);
    if(!sparse_ || !has_writer() || offset<kNativeVolumeFileImageOffset || offset>capacity_ ||
        !bytes || bytes>capacity_-offset || offset%kStoreCommitUnit || bytes%kStoreCommitUnit)
      fail("invalid sparse range retirement");
    refresh_extent();
    if(offset>=extent_)return;
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    if(volume_observer_)volume_observer_->before_reclaim(offset,bytes);
#endif
    FILE_ZERO_DATA_INFORMATION request{};
    request.FileOffset.QuadPart=static_cast<LONGLONG>(offset);
    request.BeyondFinalZero.QuadPart=static_cast<LONGLONG>((std::min)(offset+bytes,extent_));
    volume_lifetime_.check();
    MaintenanceBackingCall observed(MaintenanceBackingOperation::control);
    const auto result=demand_io_->control(handle_,FSCTL_SET_ZERO_DATA,&request,sizeof(request));
    volume_lifetime_.check(result.error);
    if(result.error!=ERROR_SUCCESS)
      fail("sparse range retirement failed");
    observed.complete();
#else
    (void)offset;(void)bytes;fail("range reclamation requires Windows");
#endif
  }
  std::uint64_t extent() const override {
#ifdef _WIN32
    if(volume_file_ && StoreCaptureReadScope::current()) {
      volume_lifetime_.check();
      return published_extent_.load(std::memory_order_acquire);
    }
#endif
    std::lock_guard lock(mutex_);
    refresh_extent();
    return extent_;
  }
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
#ifdef _WIN32
    const auto* capture=StoreCaptureReadScope::current();
    if(volume_file_ && capture) {
      volume_lifetime_.check();
      std::unique_lock access(capture_mutex_,std::try_to_lock);
      if(!access)throw StoreCaptureInterrupted{};
      if(!capture_io_) {
        try{capture_io_.emplace();}
        catch(const std::runtime_error&){throw StoreCaptureInterrupted{};}
      }
      read_positioned(at,out,published_extent_.load(std::memory_order_acquire),*capture_io_,capture);
      return;
    }
#endif
    std::lock_guard lock(mutex_);
    refresh_extent();
#ifdef _WIN32
    if(volume_file_) {
      read_positioned(at,out,extent_,*demand_io_);
      return;
    }
#endif
    if(at>extent_ || out.size()>extent_-at) fail("read outside backing extent");
    std::size_t done=0;
    while(done<out.size()) {
#ifdef _WIN32
      LARGE_INTEGER pos{};pos.QuadPart=static_cast<LONGLONG>(at+done);
      if(!SetFilePointerEx(handle_,pos,nullptr,FILE_BEGIN)) fail("seek failed");
      DWORD n=0;
      const auto request=static_cast<DWORD>((std::min)(out.size()-done,std::size_t{0x7ffff000}));
      if(!ReadFile(handle_,out.data()+done,request,&n,nullptr) || !n) fail("short/failed backing read");
#else
      const auto n=::pread(fd_,out.data()+done,out.size()-done,static_cast<off_t>(at+done));
      if(n<0 && errno==EINTR) continue;
      if(n<=0) fail("short/failed backing read");
#endif
      done+=static_cast<std::size_t>(n);
    }
  }
  void write_exact(std::uint64_t at,std::span<const std::byte> bytes) override {
    std::lock_guard lock(mutex_);
    if(at>capacity_ || bytes.size()>capacity_-at)fail("physical output budget");
#ifdef _WIN32
    if(volume_file_ && !bytes.empty() && at+bytes.size()>admitted_extent_)
      fail("volume-file growth was not admitted");
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    if(volume_observer_ && !bytes.empty())volume_observer_->before_write(at,bytes.size());
#endif
    MaintenanceBackingCall observed(MaintenanceBackingOperation::write,bytes.size(),volume_file_ && !bytes.empty());
#endif
    std::size_t done=0;
    while(done<bytes.size()) {
#ifdef _WIN32
      DWORD n=0;
      const auto request=static_cast<DWORD>((std::min)(bytes.size()-done,std::size_t{0x7ffff000}));
      if(volume_file_) {
        volume_lifetime_.check();
        const auto result=demand_io_->write(handle_,at+done,bytes.data()+done,request);
        volume_lifetime_.check(result.error);
        if(result.error!=ERROR_SUCCESS || !result.bytes || result.bytes>request)fail("short/failed backing write");
        n=result.bytes;
      } else {
        LARGE_INTEGER pos{};pos.QuadPart=static_cast<LONGLONG>(at+done);
        if(!SetFilePointerEx(handle_,pos,nullptr,FILE_BEGIN)) fail("seek failed");
        if(!WriteFile(handle_,bytes.data()+done,request,&n,nullptr) || !n)fail("short/failed backing write");
      }
#else
      const auto n=::pwrite(fd_,bytes.data()+done,bytes.size()-done,static_cast<off_t>(at+done));
      if(n<0 && errno==EINTR) continue;
      if(n<=0) fail("short/failed backing write");
#endif
      done+=static_cast<std::size_t>(n);
      extent_=(std::max)(extent_,at+done);
    }
#ifdef _WIN32
    if(volume_file_)published_extent_.store(extent_,std::memory_order_release);
    observed.complete();
#endif
  }
  void admit_write(std::uint64_t projected) override {
    std::lock_guard lock(mutex_);
    refresh_extent();
    if(projected<extent_ || projected>capacity_)fail("projected extent outside budget");
#ifdef _WIN32
    if(sparse_)fail("sparse volume writes require range-based admission");
    admit_windows_growth(projected,projected-extent_);
#else
    memory_headroom();
    const auto needed=projected-extent_+kReserve;
    struct statvfs free{};
    if(::fstatvfs(parent_,&free)!=0 || !free.f_frsize ||
        free.f_bavail<(needed+free.f_frsize-1)/free.f_frsize) fail("insufficient verified disk reserve");
#endif
  }
  void flush() override {
    std::lock_guard lock(mutex_);
#ifdef _WIN32
    {
      if(volume_file_)volume_lifetime_.check();
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
      if(volume_observer_)volume_observer_->before_flush();
#endif
      MaintenanceBackingCall observed(MaintenanceBackingOperation::flush,0,volume_file_);
      const auto flushed=FlushFileBuffers(handle_);
      if(volume_file_)volume_lifetime_.check(flushed?ERROR_SUCCESS:GetLastError());
      if(!flushed)fail("file flush failed");
      observed.complete();
    }
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    if(volume_observer_)volume_observer_->after_flush();
#endif
#else
    int result;
    do {result=::fsync(fd_);} while(result!=0 && errno==EINTR);
    if(result!=0) fail("file flush failed");
    if(!parent_synced_) {
      do {result=::fsync(parent_);} while(result!=0 && errno==EINTR);
      if(result!=0) fail("directory creation flush failed");
      parent_synced_=true;
    }
#endif
  }

#ifdef _WIN32
  // Only FixedCarrierOutputTransfer uses this initially unowned object. All
  // allocation and read-only admission take place before the final commit.
  struct TransferBorrowTag {};
  Output(TransferBorrowTag,StoreIoContract c,std::uint64_t capacity)
      :contract_(c),capacity_(capacity),volume_file_(true),transfer_borrowed_(true) {}
  void prepare_transfer_borrow(HANDLE borrowed,const std::filesystem::path& path) {
    if(!transfer_borrowed_||handle_!=INVALID_HANDLE_VALUE||borrowed==INVALID_HANDLE_VALUE||!borrowed||
        !transfer_contract_admitted(contract_)||!capacity_||capacity_>maximum_windows_file_bytes)
      fail("transfer borrowed precondition");
    // No pathname file open. The parent pin is independently held, and the
    // supervisor's exact expected parent/file observation must match later.
    prepare_transfer_parent(path);
    prepare_transfer_handle(borrowed,path);
  }
  void prepare_transfer_existing(HANDLE& owner,const std::filesystem::path& path,
                                 const TransferFileIdentity& expected_parent) {
    if(!transfer_borrowed_||handle_!=INVALID_HANDLE_VALUE||owner!=INVALID_HANDLE_VALUE||
        !transfer_contract_admitted(contract_)||!capacity_||capacity_>maximum_windows_file_bytes)
      fail("transfer existing precondition");
    // Pin and bind the independently expected ordinary fixed local parent
    // BEFORE the sole pathname open. Resolve through its actual volume
    // path, never a new drive choice or alternate file name.
    prepare_transfer_parent(path);
    FILE_ATTRIBUTE_TAG_INFO parent_attributes{};
    constexpr DWORD nonlocal=FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|
        FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_DEVICE|FILE_ATTRIBUTE_VIRTUAL;
    if(transfer_identity(parent_pin_.handle)!=expected_parent||
        !GetFileInformationByHandleEx(parent_pin_.handle,FileAttributeTagInfo,&parent_attributes,
                                      sizeof(parent_attributes))||
        !(parent_attributes.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||
        (parent_attributes.FileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|nonlocal)))
      fail("transfer existing parent identity and ordinary class");
    const auto target=transfer_target(parent_pin_,path);
    owner=CreateFileW(target.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OVERLAPPED,nullptr);
    if(!owner||owner==INVALID_HANDLE_VALUE)fail("transfer existing exclusive open");
    prepare_transfer_handle(owner,path);
  }
  void prepare_transfer_parent(const std::filesystem::path& path) {
    path_policy(path);memory_headroom();parent_path_=path.parent_path();
    if(!path.is_absolute()||path.lexically_normal()!=path||GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)
      fail("transfer fixed ordinary path");
    pin_volume_directory(parent_pin_,path);
    if(parent_pin_.drive_type!=DRIVE_FIXED)fail("transfer fixed parent");
    admit_volume_space(parent_pin_.volume_root,0,volume_lifetime_);
  }
  void prepare_transfer_handle(HANDLE borrowed,const std::filesystem::path& path) {
    handle_=borrowed; // non-owning until commit_transfer_borrow()
    const auto stamp=transfer_stamp(handle_,parent_pin_,path);
    if(stamp.extent>capacity_)fail("transfer backing exceeds capacity");
    const auto disk=validate_volume_storage(handle_,contract_);
    const auto geometry=query_volume_file_geometry(handle_,parent_pin_.volume_root);
    constrain_volume_extent(geometry,true);
    if(stamp.extent>capacity_)fail("transfer backing exceeds geometry");
    constexpr auto alignment_flags=STORAGE_INFO_FLAGS_ALIGNED_DEVICE|STORAGE_INFO_FLAGS_PARTITION_ALIGNED_ON_DEVICE;
    volume_profile_=VolumeFileProfile{geometry.maximum_extent,geometry.allocation_unit_bytes,
        disk.LogicalBytesPerSector,disk.PhysicalBytesPerSectorForAtomicity,disk.PhysicalBytesPerSectorForPerformance,
        disk.FileSystemEffectivePhysicalBytesPerSectorForAtomicity,disk.Flags&alignment_flags,
        contract_.write_failure_unit_bytes,false,false};
    demand_io_.emplace();
    extent_=admitted_extent_=stamp.extent;
    published_extent_.store(extent_,std::memory_order_release);
  }
  void commit_transfer_borrow(HANDLE& owner) noexcept {
    // All values were already bound against this same serialized handle.
    transfer_borrowed_=false;
    owner=INVALID_HANDLE_VALUE;
  }
  TransferOutputSeal observe_transfer(const std::filesystem::path& path,const TransferCheckpoint& checkpoint) {
    std::unique_lock demand(mutex_,std::try_to_lock);
    std::unique_lock capture(capture_mutex_,std::try_to_lock);
    if(!demand||!capture||has_writer()||!volume_file_||sparse_||transfer_stopping_||
        !demand_io_||!volume_profile_||!transfer_contract_admitted(contract_)||
        path.parent_path()!=parent_path_||capacity_!=checkpoint.capacity)
      fail("transfer retired exclusive volume owner");
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    if(volume_observer_)fail("transfer no live provider observation callback");
#endif
    volume_lifetime_.check();
    const auto stamp=transfer_stamp(handle_,parent_pin_,path);
    const auto disk=validate_volume_storage(handle_,contract_);
    const auto geometry=query_volume_file_geometry(handle_,parent_pin_.volume_root);
    constexpr auto alignment_flags=STORAGE_INFO_FLAGS_ALIGNED_DEVICE|STORAGE_INFO_FLAGS_PARTITION_ALIGNED_ON_DEVICE;
    const VolumeFileProfile now{geometry.maximum_extent,geometry.allocation_unit_bytes,
        disk.LogicalBytesPerSector,disk.PhysicalBytesPerSectorForAtomicity,disk.PhysicalBytesPerSectorForPerformance,
        disk.FileSystemEffectivePhysicalBytesPerSectorForAtomicity,disk.Flags&alignment_flags,
        contract_.write_failure_unit_bytes,parent_pin_.drive_type==DRIVE_REMOVABLE,false};
    if(now!=*volume_profile_||stamp.extent>capacity_||
        stamp.extent>FixedCarrierOutputTransfer::maximum_raw_bytes)
      fail("transfer exact live geometry/extent");
    refresh_extent();
    if(stamp.extent!=extent_)fail("transfer extent changed");
    TransferOutputSeal result{};
    result.file=stamp;result.profile=now;result.contract=contract_;result.checkpoint=checkpoint;
    return result;
  }
  bool finish_transfer(HANDLE* extracted,TransferOutputSeal& receipt) {
    std::unique_lock demand(mutex_,std::try_to_lock);
    std::unique_lock capture(capture_mutex_,std::try_to_lock);
    if(!demand||!capture||has_writer()||transfer_borrowed_||transfer_stopping_||
        !demand_io_||handle_==INVALID_HANDLE_VALUE||(extracted&&*extracted!=INVALID_HANDLE_VALUE))
      return false;
    // The trusted controller has already retired all aliases and previous
    // operations. After this one-way point there can be no new writer.
    transfer_stopping_=true;
    if(!demand_io_->retire_known_once())return false;
    ++receipt.event_closes;
    if(capture_io_){
      if(!capture_io_->retire_known_once())return false;
      ++receipt.event_closes;
    }
    if(!extracted){
      const auto ending=handle_;handle_=INVALID_HANDLE_VALUE;
      if(!CloseHandle(ending))return false;
      receipt.backing_closed=true;
    }
    if(parent_pin_.handle==INVALID_HANDLE_VALUE)return false;
    const auto parent=parent_pin_.handle;parent_pin_.handle=INVALID_HANDLE_VALUE;
    if(!CloseHandle(parent))return false;
    receipt.parent_closed=true;
    if(extracted){*extracted=handle_;handle_=INVALID_HANDLE_VALUE;}
    return true;
  }
#endif
};
}
std::shared_ptr<StoreByteIo> new_store_file(const std::filesystem::path& path,StoreIoContract c) {
  return std::make_shared<Output>(path,c);
}
std::shared_ptr<StoreByteIo> reopen_store_file_for_hosted_test(const std::filesystem::path& path,StoreIoContract c) {
  return std::make_shared<Output>(path,c,true);
}
std::shared_ptr<StoreByteIo> read_store_file(const std::filesystem::path& path,std::uint64_t limit) {
  auto file=ReadOnlyFile::open(path);
  file.lock_shared_nonblocking();
  return read_pinned_store_file(std::move(file),limit);
}
std::shared_ptr<StoreByteIo> read_pinned_store_file(ReadOnlyFile file,std::uint64_t limit) {
  return std::make_shared<Input>(std::move(file),limit);
}
VolumeFileGeometry volume_file_geometry(std::wstring_view filesystem,bool supports_sparse_files,
    std::uint64_t cluster_bytes) noexcept {
  if(filesystem.empty())
    return {maximum_windows_file_bytes,0,"cannot identify the volume filesystem for isolated sparse ranges"};
  if(filesystem!=L"NTFS") {
    const auto maximum=filesystem==L"FAT32"?(std::numeric_limits<std::uint32_t>::max)():maximum_windows_file_bytes;
    return {maximum,0,"isolated sparse ranges require an NTFS volume"};
  }
  constexpr std::uint64_t ntfs_cluster_limit=1ULL<<32;
  constexpr std::uint64_t ntfs_reserved_tail=65536;
  if(!std::has_single_bit(cluster_bytes) ||
      cluster_bytes>maximum_windows_file_bytes/ntfs_cluster_limit)
    return {maximum_windows_file_bytes,0,"cannot qualify the NTFS allocation unit for isolated sparse ranges"};
  // The current Windows NTFS maximum is (2^32 * cluster size) - 64 KiB.
  const auto maximum=ntfs_cluster_limit*cluster_bytes-ntfs_reserved_tail;
  if(!supports_sparse_files)
    return {maximum,cluster_bytes,"the NTFS volume does not support sparse files"};
  if(kStoreCommitUnit%cluster_bytes)
    return {maximum,cluster_bytes,"the NTFS allocation unit is incompatible with isolated sparse ranges"};
  return {maximum,cluster_bytes,nullptr};
}
#ifdef _WIN32
namespace {
// The read-only verifier never lends out the actual Output. Charge attempted
// provider reads before each dispatch; this is not a native syscall count
// (an individual exact read may require more than one completed request).
class TransferReadBudget final:public StoreByteIo {
 public:
  TransferReadBudget(std::shared_ptr<Output> exact,std::uint64_t extent)
      :exact_(std::move(exact)),extent_(extent){}
  std::uint64_t extent()const override {
    if(denied_)fail("transfer verifier read already refused");
    try {
      if(exact_->extent()!=extent_)fail("transfer verifier backing extent changed");
      return extent_;
    }catch(...){denied_=true;throw;}
  }
  void read_exact(std::uint64_t at,std::span<std::byte> out)const override {
    if(denied_)fail("transfer verifier read already refused");
    try {
      const auto n=static_cast<std::uint64_t>(out.size());
      if(at>extent_||n>extent_-at)fail("transfer exact read range");
      if(!n)return;
      if(calls_>=FixedCarrierOutputTransfer::maximum_read_calls||
          n>FixedCarrierOutputTransfer::maximum_read_bytes-bytes_)
        fail("transfer exact read budget");
      ++calls_;bytes_+=n;
      exact_->read_exact(at,out);
    }catch(...){denied_=true;throw;}
  }
  StoreIoContract contract()const noexcept override{return {};}
  void verify_backing()const override{(void)extent();}
  void write_exact(std::uint64_t,std::span<const std::byte>)override{deny();}
  void admit_write(std::uint64_t)override{deny();}
  void flush()override{deny();}
  std::uint64_t calls()const noexcept{return calls_;}
  std::uint64_t bytes()const noexcept{return bytes_;}
 protected:
  bool allows_writer()const noexcept override{return false;}
 private:
  [[noreturn]] static void deny(){fail("transfer read-only verifier");}
  const std::shared_ptr<Output> exact_;
  const std::uint64_t extent_;
  mutable std::uint64_t calls_=0,bytes_=0;
  mutable bool denied_=false;
};

class TransferDigest final {
 public:
  TransferDigest()noexcept{blake3_hasher_init(&state_);}
  void add(std::span<const std::byte> bytes)noexcept{
    blake3_hasher_update(&state_,bytes.data(),bytes.size());
  }
  Digest finish()const noexcept{
    Digest result{};
    static_assert(BLAKE3_OUT_LEN==32);
    blake3_hasher_finalize(&state_,reinterpret_cast<std::uint8_t*>(result.data()),result.size());
    return result;
  }
 private:
  blake3_hasher state_{};
};

bool transfer_closed_stamp_admitted(const TransferFileStamp& s)noexcept {
  constexpr DWORD forbidden=FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|
      FILE_ATTRIBUTE_COMPRESSED|FILE_ATTRIBUTE_ENCRYPTED|FILE_ATTRIBUTE_SPARSE_FILE|
      FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|
      FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_DEVICE|FILE_ATTRIBUTE_VIRTUAL;
  const auto identity=[](const TransferFileIdentity& id){
    return id.volume&&std::ranges::any_of(id.file,[](std::byte value){return value!=std::byte{};});
  };
  return identity(s.identity)&&identity(s.parent)&&s.identity!=s.parent&&
      s.identity.volume==s.parent.volume&&s.created>0&&s.written>0&&s.changed>0&&
      s.extent&&s.extent<=FixedCarrierOutputTransfer::maximum_raw_bytes&&s.attributes&&
      !(s.attributes&forbidden);
}
bool same_transfer_owner(const TransferOutputSeal& a,const TransferOutputSeal& b)noexcept {
  return a.file.identity==b.file.identity&&a.file.parent==b.file.parent&&
      a.file.created==b.file.created&&a.profile==b.profile&&transfer_contract_equal(a.contract,b.contract);
}
enum class TransferLogicalProof { exact_expected, observed_after_bridge };
TransferOutputSeal verify_transfer_output(const std::shared_ptr<Output>& output,
      const std::filesystem::path& path,const TransferCheckpoint& checkpoint,
      const TransferOutputSeal* trusted=nullptr,bool exact_initial_stamp=true,
      TransferLogicalProof proof=TransferLogicalProof::exact_expected) {
  if(!output)fail("transfer trusted checkpoint");
  // No fallback from the exact B1 route. The sole observed caller provides
  // an exact previous owner and trace-final binding, with no claimed
  // expected logical digest. It may observe a changed post-write stamp.
  switch(proof){
    case TransferLogicalProof::exact_expected:
      if(!transfer_checkpoint_admitted(checkpoint))fail("transfer trusted checkpoint");
      break;
    case TransferLogicalProof::observed_after_bridge:
      if(!trusted||exact_initial_stamp||!transfer_binding_admitted(checkpoint.accepted,checkpoint.capacity)||
          transfer_digest_nonzero(checkpoint.logical))
        fail("transfer exact observed bridge binding");
      break;
    default:fail("transfer logical proof role");
  }
  // Compare the independently admitted owner before issuing ANY backing
  // content read; a changed post-write stamp is allowed only at retirement.
  auto seal=output->observe_transfer(path,checkpoint);
  if(trusted&&(!same_transfer_owner(seal,*trusted)||(exact_initial_stamp&&seal.file!=trusted->file)))
    fail("transfer pre-read exact held authority");
  auto read=std::make_shared<TransferReadBudget>(output,seal.file.extent);
  TransferDigest raw,logical;
  std::vector<std::byte> buffer(65536);
  for(std::uint64_t at=0;at<seal.file.extent;){
    const auto n=static_cast<std::size_t>((std::min)(std::uint64_t{buffer.size()},seal.file.extent-at));
    auto piece=std::span(buffer).first(n);
    read->read_exact(at,piece);raw.add(piece);at+=n;++seal.raw_pieces;
  }
  seal.raw=raw.finish();
  {
    const auto& binding=checkpoint.accepted;
    auto objects=PagedObjectStoreSnapshot::open(read,PagedStoreLimits{checkpoint.capacity});
    objects.verify_all();
    const auto mirror=objects.info();
    if(!mirror.mirrored_payloads||mirror.degraded_roots||mirror.degraded_metadata||
        mirror.degraded_payloads||mirror.generation!=binding.generation)
      fail("transfer accepted mirror");
    const auto image=NativeFilesystemSnapshot::open(std::move(objects));
    image.verify_all();
    const auto info=image.storage_info();
    if(image.image_storage().kind!=NativeImageKind::indexed_paged||image.identity()!=binding.image||
        image.sequence()!=binding.sequence||info.generation!=binding.generation||
        !info.replicated_checkpoint||info.degraded_root||info.degraded_checkpoint||
        info.checkpoint_generation!=binding.generation-1||image.needs_session_recovery())
      fail("transfer exact retired checkpoint");
    const auto root=image.stat("");
    if(!root.directory||!root.inode)fail("transfer exact singleton root");
    const auto entries=image.list_inode_page(root.inode,{},2);
    const auto file=image.stat(FixedFileCarrier::seed_file_name);
    if(entries.next||entries.entries.size()!=1||
        entries.entries.front().path!=FixedFileCarrier::seed_file_name||
        entries.entries.front().inode!=binding.inode||entries.entries.front().directory||
        file.directory||file.inode!=binding.inode||file.path!=FixedFileCarrier::seed_file_name||
        file.logical_bytes!=binding.data_bytes+FixedFileCarrier::trailer_bytes)
      fail("transfer exact singleton carrier");
    for(std::uint64_t at=0;at<binding.data_bytes;){
      const auto n=static_cast<std::uint32_t>((std::min)(
          std::uint64_t{FixedFileCarrier::seed_piece_bytes},binding.data_bytes-at));
      const auto piece=image.read(FixedFileCarrier::seed_file_name,at,n);
      if(piece.size()!=n)fail("transfer complete logical read");
      logical.add(piece);at+=n;++seal.logical_pieces;
    }
    const auto footer=image.read(FixedFileCarrier::seed_file_name,binding.data_bytes,
          static_cast<std::uint32_t>(FixedFileCarrier::trailer_bytes));
    if(!std::ranges::equal(footer,binding.trailer))fail("transfer accepted exact trailer");
    logical.add(footer);++seal.logical_pieces;
    const auto complete_logical=logical.finish();
    if(proof==TransferLogicalProof::exact_expected){
      if(complete_logical!=checkpoint.logical)fail("transfer complete expected logical digest");
    }else{
      if(!transfer_digest_nonzero(complete_logical))fail("transfer observed logical digest");
      seal.checkpoint.logical=complete_logical; // observed, not independently expected
    }
  }
  seal.read_calls=read->calls();seal.read_bytes=read->bytes();(void)read->extent();
  const auto repeated=output->observe_transfer(path,checkpoint);
  if(repeated.file!=seal.file||repeated.profile!=seal.profile||
      !transfer_contract_equal(repeated.contract,seal.contract))
    fail("transfer same held backing changed");
  return seal;
}
} // namespace

struct FixedCarrierOutputTransfer::Attempt {
  TransferOutputState state=TransferOutputState::fresh;
  std::shared_ptr<Output> output;
  std::filesystem::path path;
  TransferOutputSeal initial{};
  HANDLE reopened=INVALID_HANDLE_VALUE; // retained on an uncertain borrowed preparation
  bool provider_given=false;
};
FixedCarrierOutputTransfer::FixedCarrierOutputTransfer():attempt_(std::make_unique<Attempt>()){}
FixedCarrierOutputTransfer::~FixedCarrierOutputTransfer(){
  // Active or uncertain ownership must stay alive. An unrelated GUI/window
  // teardown or failed close is not permission to release this attempt.
  if(attempt_&&attempt_->output&&
      (attempt_->state==TransferOutputState::active||attempt_->state==TransferOutputState::unknown))
    (void)attempt_.release();
}
TransferOutputState FixedCarrierOutputTransfer::state()const noexcept{return attempt_->state;}

bool FixedCarrierOutputTransfer::extract(std::shared_ptr<StoreByteIo>& sole_output,
    const std::filesystem::path& path,const TransferCheckpoint& checkpoint,
    HANDLE& outgoing,TransferOutputSeal& receipt)noexcept {
  auto& a=*attempt_;
  if(a.state!=TransferOutputState::fresh)return false;
  a.state=TransferOutputState::unknown;
  if(!sole_output||sole_output.use_count()!=1||outgoing!=INVALID_HANDLE_VALUE||
      !transfer_checkpoint_admitted(checkpoint))return false;
  try {
    a.path=path;
    a.output=std::dynamic_pointer_cast<Output>(sole_output);
    if(!a.output)return false;
    sole_output.reset(); // the exact provider now belongs to this attempt
    if(a.output.use_count()!=1)return false;
    auto checked=verify_transfer_output(a.output,a.path,checkpoint);
    if(a.output.use_count()!=1||!a.output->finish_transfer(&outgoing,checked))return false;
    receipt=checked;
    a.state=TransferOutputState::transferred;
    a.output.reset(); // backing extracted; both local events and parent retired
    return true;
  }catch(...){return false;}
}
bool FixedCarrierOutputTransfer::retire_prepared(std::shared_ptr<StoreByteIo>& sole_output,
    const std::filesystem::path& path,const TransferCheckpoint& checkpoint,
    TransferOutputSeal& receipt)noexcept {
  auto& a=*attempt_;
  if(a.state!=TransferOutputState::fresh)return false;
  a.state=TransferOutputState::unknown;
  if(!sole_output||sole_output.use_count()!=1||!transfer_checkpoint_admitted(checkpoint))return false;
  try {
    a.path=path;
    a.output=std::dynamic_pointer_cast<Output>(sole_output);
    if(!a.output)return false;
    sole_output.reset();
    if(a.output.use_count()!=1)return false;
    auto checked=verify_transfer_output(a.output,a.path,checkpoint);
    if(a.output.use_count()!=1||!a.output->finish_transfer(nullptr,checked))return false;
    receipt=checked;
    a.state=TransferOutputState::retired;
    a.output.reset();
    return true;
  }catch(...){return false;}
}
bool FixedCarrierOutputTransfer::reopen_existing(const std::filesystem::path& path,
    const TransferOutputSeal& closed,HANDLE& outgoing,TransferOutputSeal& receipt)noexcept {
  auto& a=*attempt_;
  if(a.state!=TransferOutputState::fresh)return false;
  a.state=TransferOutputState::unknown;
  if(outgoing!=INVALID_HANDLE_VALUE||!closed.parent_closed||!closed.backing_closed||
      closed.event_closes<1||closed.event_closes>2||
      !transfer_checkpoint_admitted(closed.checkpoint)||
      !transfer_contract_admitted(closed.contract)||!transfer_digest_nonzero(closed.raw)||
      !transfer_closed_stamp_admitted(closed.file)||
      closed.raw_pieces!=(closed.file.extent/65536+(closed.file.extent%65536!=0))||
      closed.logical_pieces!=(closed.checkpoint.accepted.data_bytes/FixedFileCarrier::seed_piece_bytes+
          (closed.checkpoint.accepted.data_bytes%FixedFileCarrier::seed_piece_bytes!=0)+1)||
      closed.read_calls<closed.raw_pieces||closed.read_calls>maximum_read_calls||
      closed.read_bytes<closed.file.extent||closed.read_bytes>maximum_read_bytes)return false;
  try {
    a.path=path;
    // Allocate before the exclusive ordinary OPEN_EXISTING. If an open or
    // subsequent preparation is uncertain, this sole Attempt owns the
    // parent and the raw newly opened handle; it must never retry or close
    // an uncertain file object through a destructor.
    a.output=std::make_shared<Output>(Output::TransferBorrowTag{},closed.contract,closed.checkpoint.capacity);
    a.output->prepare_transfer_existing(a.reopened,a.path,closed.file.parent);
    auto checked=verify_transfer_output(a.output,a.path,closed.checkpoint,&closed);
    if(a.output.use_count()!=1||checked.file!=closed.file||checked.profile!=closed.profile||
        !transfer_contract_equal(checked.contract,closed.contract)||checked.raw!=closed.raw)
      return false;
    a.output->commit_transfer_borrow(a.reopened);
    if(a.reopened!=INVALID_HANDLE_VALUE||
        !a.output->finish_transfer(&outgoing,checked))return false;
    receipt=checked;
    a.state=TransferOutputState::transferred;
    a.output.reset();
    return true;
  }catch(...){return false;}
}
bool FixedCarrierOutputTransfer::adopt(HANDLE& inherited,const std::filesystem::path& path,
    const TransferOutputSeal& expected)noexcept {
  auto& a=*attempt_;
  if(a.state!=TransferOutputState::fresh)return false;
  a.state=TransferOutputState::unknown;
  if(!inherited||inherited==INVALID_HANDLE_VALUE||!expected.parent_closed||expected.backing_closed||
      expected.event_closes<1||expected.event_closes>2||
      !transfer_checkpoint_admitted(expected.checkpoint)||
      !transfer_contract_admitted(expected.contract)||!transfer_digest_nonzero(expected.raw)||
      !expected.file.extent||expected.file.extent>maximum_raw_bytes||
      expected.raw_pieces!=(expected.file.extent/65536+(expected.file.extent%65536!=0))||
      expected.logical_pieces!=(expected.checkpoint.accepted.data_bytes/FixedFileCarrier::seed_piece_bytes+
          (expected.checkpoint.accepted.data_bytes%FixedFileCarrier::seed_piece_bytes!=0)+1)||
      expected.read_calls<expected.raw_pieces||expected.read_calls>maximum_read_calls||
      expected.read_bytes<expected.file.extent||expected.read_bytes>maximum_read_bytes)return false;
  try {
    a.path=path;
    // Control block and Output exist before any native allocation/borrow.
    a.output=std::make_shared<Output>(Output::TransferBorrowTag{},expected.contract,expected.checkpoint.capacity);
    a.output->prepare_transfer_borrow(inherited,a.path);
    const auto checked=verify_transfer_output(a.output,a.path,expected.checkpoint,&expected);
    if(a.output.use_count()!=1||checked.file!=expected.file||checked.profile!=expected.profile||
        !transfer_contract_equal(checked.contract,expected.contract)||checked.raw!=expected.raw)
      return false;
    a.initial=checked;
    a.output->commit_transfer_borrow(inherited);
    a.state=TransferOutputState::active;
    return true;
  }catch(...){return false;}
}
std::shared_ptr<StoreByteIo> FixedCarrierOutputTransfer::active_provider()noexcept {
  auto& a=*attempt_;
  if(a.state!=TransferOutputState::active||!a.output||a.provider_given)return {};
  a.provider_given=true;
  return a.output;
}
bool FixedCarrierOutputTransfer::retire(const TransferCheckpoint& checkpoint,
    TransferOutputSeal& receipt)noexcept {
  auto& a=*attempt_;
  if(a.state!=TransferOutputState::active)return false;
  a.state=TransferOutputState::unknown;
  if(!a.output||a.output.use_count()!=1||!transfer_checkpoint_admitted(checkpoint))return false;
  const auto& original=a.initial.checkpoint.accepted;
  const auto& final=checkpoint.accepted;
  if(checkpoint.capacity!=a.initial.checkpoint.capacity||final.image!=original.image||
      final.inode!=original.inode||final.data_bytes!=original.data_bytes||final.trailer!=original.trailer||
      final.sequence<original.sequence||final.generation<original.generation)return false;
  try {
    auto checked=verify_transfer_output(a.output,a.path,checkpoint,&a.initial,false);
    if(a.output.use_count()!=1||!same_transfer_owner(checked,a.initial)||
        !a.output->finish_transfer(nullptr,checked))return false;
    receipt=checked;
    a.state=TransferOutputState::retired;
    a.output.reset();
    return true;
  }catch(...){return false;}
}
bool FixedCarrierOutputTransfer::retire_observed_after_bridge(const TransferObservedRetirement& authority,
    TransferObservedOutputSeal& receipt)noexcept {
  auto& a=*attempt_;
  if(a.state!=TransferOutputState::active)return false;
  a.state=TransferOutputState::unknown;
  const auto& original=a.initial.checkpoint.accepted;
  const auto& final=authority.accepted;
  const auto& closed=authority.closed;
  const auto writes=static_cast<std::uint64_t>(authority.trace_nonempty_writes);
  // One previously issued provider owner, now fully retired. The exact
  // caller-side bounded trace independently joins this healthy close to
  // its previously admitted initial binding. Never ask for latest.
  if(!a.output||a.output.use_count()!=1||!a.provider_given||
      !transfer_binding_admitted(final,authority.capacity)||
      authority.capacity!=a.initial.checkpoint.capacity||final.image!=original.image||
      final.inode!=original.inode||final.data_bytes!=original.data_bytes||final.trailer!=original.trailer||
      !transfer_digest_nonzero(authority.trace_digest)||!writes||writes>8192||
      final.sequence<original.sequence||final.sequence-original.sequence!=writes||
      final.generation<original.generation||final.generation-original.generation!=2*writes||
      closed.inode!=final.inode||closed.sequence!=final.sequence||closed.generation!=final.generation||
      closed.checkpoint_generation!=final.generation-1||closed.transferred)
    return false;
  try {
    const TransferCheckpoint observation{final,{},authority.capacity};
    auto checked=verify_transfer_output(a.output,a.path,observation,&a.initial,false,
                                        TransferLogicalProof::observed_after_bridge);
    if(a.output.use_count()!=1||!same_transfer_owner(checked,a.initial)||
        !a.output->finish_transfer(nullptr,checked))return false;
    receipt.observed=checked;
    receipt.trace_digest=authority.trace_digest;
    a.state=TransferOutputState::retired;
    a.output.reset();
    return true;
  }catch(...){return false;}
}
std::optional<VolumeFileProfile> volume_file_profile(const StoreByteIo* backing) noexcept {
  const auto* file=dynamic_cast<const Output*>(backing);
  return file?file->volume_profile():std::nullopt;
}
VolumeFileDestination volume_file_destination(const std::filesystem::path& path) {
  path_policy(path);
  PinnedDirectory pinned;
  pin_volume_directory(pinned,path);
  const auto available=available_volume_growth(pinned.volume_root);
  if(!available)fail("insufficient verified volume reserve");
  const auto geometry=query_volume_file_geometry(pinned.handle,pinned.volume_root);
  return {std::move(pinned.volume_root),*available,geometry};
}
std::shared_ptr<StoreByteIo> new_volume_file(const std::filesystem::path& path,StoreIoContract c,std::uint64_t limit,
    std::wstring_view expected_volume) {
  return std::make_shared<Output>(path,c,false,limit,expected_volume);
}
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
std::shared_ptr<StoreByteIo> new_observed_volume_file(const std::filesystem::path& path,StoreIoContract c,
    std::uint64_t limit,std::shared_ptr<VolumeFileObserver> observer) {
  auto output=std::make_shared<Output>(path,c,false,limit);
  output->observe_volume(std::move(observer));
  return output;
}
#endif
std::shared_ptr<StoreByteIo> reopen_volume_file(const std::filesystem::path& path,StoreIoContract c,std::uint64_t limit,
    std::wstring_view expected_volume) {
  return std::make_shared<Output>(path,c,true,limit,expected_volume);
}
#endif
} // namespace flitzfs::detail
