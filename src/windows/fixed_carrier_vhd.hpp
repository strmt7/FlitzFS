#pragma once

// Original internal fixed-carrier VHD control. This is not a shipping mount
// entry point: the caller must already own the exact ordinary carrier path,
// provider lifetime, expected disk identity, geometry and target volume.
#ifndef _WIN32
#error Fixed carrier VHD control is Windows only
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <virtdisk.h>
#include <winioctl.h>

#include "../fixed_file_carrier.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace flitzfs::detail {

enum class FixedVhdRole : std::uint8_t { carrier, detached_stock_probe };
enum class FixedVhdState : std::uint8_t { fresh, open, attached, retired, unknown };
enum class FixedVhdOperation : std::uint8_t {
  open, identifier, geometry, attach, physical_path, detach, close_attachment, close_probe, volume
};
enum class FixedVhdRefusal : std::uint8_t {
  none, api, state, path, identity, geometry, device_path, volume_identity, volume_extent,
  volume_filesystem, volume_deadline, handle
};
constexpr const char* fixed_vhd_operation_name(FixedVhdOperation operation) noexcept {
  switch(operation){
    case FixedVhdOperation::open:return "OpenVirtualDisk";
    case FixedVhdOperation::identifier:return "GetVirtualDiskInformation-identifier";
    case FixedVhdOperation::geometry:return "GetVirtualDiskInformation-size";
    case FixedVhdOperation::attach:return "AttachVirtualDisk";
    case FixedVhdOperation::physical_path:return "GetVirtualDiskPhysicalPath";
    case FixedVhdOperation::detach:return "DetachVirtualDisk";
    case FixedVhdOperation::close_attachment:return "CloseHandle-attachment";
    case FixedVhdOperation::close_probe:return "CloseHandle-stock-probe";
    case FixedVhdOperation::volume:return "BindExpectedVolume";
  }
  return "unknown";
}
using FixedVhdObserver=void(*)(FixedVhdOperation,DWORD,FixedVhdRefusal) noexcept;
class FixedVhdError final:public std::runtime_error {
 public:
  FixedVhdError(FixedVhdOperation operation,DWORD code,FixedVhdRefusal reason)
      :std::runtime_error("fixed VHD operation refused"),operation_(operation),code_(code),reason_(reason){}
  FixedVhdOperation operation()const noexcept{return operation_;}
  DWORD code()const noexcept{return code_;}
  FixedVhdRefusal reason()const noexcept{return reason_;}
 private:
  FixedVhdOperation operation_;
  DWORD code_;
  FixedVhdRefusal reason_;
};

// Parse only the OS-returned device label; this code never opens it.
constexpr std::optional<DWORD> fixed_vhd_disk_number(std::wstring_view path) noexcept {
  constexpr std::wstring_view prefix=L"\\\\.\\PhysicalDrive";
  if(!path.starts_with(prefix)||path.size()<=prefix.size()||path.size()>prefix.size()+10)return {};
  const auto digits=path.substr(prefix.size());
  if(digits.front()==L'0')return {};
  std::uint64_t value=0;
  for(const auto c:digits){
    if(c<L'0'||c>L'9')return {};
    value=value*10+static_cast<unsigned>(c-L'0');
    if(value>(std::numeric_limits<DWORD>::max)())return {};
  }
  if(!value)return {};
  return static_cast<DWORD>(value);
}
static_assert(fixed_vhd_disk_number(L"\\\\.\\PhysicalDrive1")==1U);
static_assert(fixed_vhd_disk_number(L"\\\\.\\PhysicalDrive4294967295")==4294967295UL);
static_assert(!fixed_vhd_disk_number(L"\\\\.\\PhysicalDrive0"));
static_assert(!fixed_vhd_disk_number(L"\\\\.\\PhysicalDrive01"));
static_assert(!fixed_vhd_disk_number(L"\\\\.\\PhysicalDrive4294967296"));
static_assert(!fixed_vhd_disk_number(L"\\\\.\\PhysicalDrive1\\suffix"));
static_assert(!fixed_vhd_disk_number(L"\\\\?\\PhysicalDrive1"));

struct FixedVhdGeometry {
  GUID identifier{};
  std::uint64_t bytes=0;
  DWORD logical_sector=512;
};

struct FixedVhdVolumeBinding;
inline void wait_fixed_vhd_ntfs(const FixedVhdVolumeBinding&,FixedVhdObserver);

// A fixed resident connection has one explicit open, at most one attach,
// at most one successful explicit detach. No permanent attachment, drive
// letter, policy override, raw disk access or fallback. A failed operation
// latches unknown and never authorizes a successor. Destructor performs
// only ordinary nonpermanent handle release, not a retirement ACK.
class FixedVhdConnection final {
 public:
  FixedVhdConnection(const std::filesystem::path& path,FixedVhdRole role,
                     FixedVhdGeometry geometry,bool read_only,FixedVhdObserver observe=nullptr)
      :path_(path),role_(role),geometry_(geometry),read_only_(read_only),observe_(observe){}
  FixedVhdConnection(const FixedVhdConnection&)=delete;
  FixedVhdConnection& operator=(const FixedVhdConnection&)=delete;
  FixedVhdConnection(FixedVhdConnection&&)=delete;
  FixedVhdConnection& operator=(FixedVhdConnection&&)=delete;
  ~FixedVhdConnection(){if(valid_handle())(void)CloseHandle(handle_);}
  FixedVhdState state()const noexcept{return state_;}

  void open(){
    require(FixedVhdOperation::open,state_==FixedVhdState::fresh,FixedVhdRefusal::state);
    const auto text=path_.native();
    const auto local_absolute=text.size()>3&&text.size()<2048&&
        ((text[0]>=L'A'&&text[0]<=L'Z')||(text[0]>=L'a'&&text[0]<=L'z'))&&
        text[1]==L':'&&text[2]==L'\\'&&text.find(L'\0')==std::wstring::npos&&
        path_.is_absolute()&&path_.lexically_normal()==path_;
    const auto role_name=role_==FixedVhdRole::carrier?L"carrier.vhd":L"authored-empty-fixed.vhd";
    require(FixedVhdOperation::open,local_absolute&&path_.filename()==role_name&&
            (role_==FixedVhdRole::carrier||role_==FixedVhdRole::detached_stock_probe),FixedVhdRefusal::path);
    require(FixedVhdOperation::identifier,!IsEqualGUID(geometry_.identifier,GUID_NULL),FixedVhdRefusal::identity);
    require(FixedVhdOperation::geometry,geometry_.logical_sector==512&&geometry_.bytes>0&&
            geometry_.bytes%geometry_.logical_sector==0&&
            geometry_.bytes<=static_cast<std::uint64_t>((std::numeric_limits<LONGLONG>::max)()),
            FixedVhdRefusal::geometry);

    VIRTUAL_STORAGE_TYPE type{VIRTUAL_STORAGE_TYPE_DEVICE_VHD,VIRTUAL_STORAGE_TYPE_VENDOR_MICROSOFT};
    OPEN_VIRTUAL_DISK_PARAMETERS args{};args.Version=OPEN_VIRTUAL_DISK_VERSION_1;
    args.Version1.RWDepth=OPEN_VIRTUAL_DISK_RW_DEPTH_DEFAULT;
    HANDLE h=INVALID_HANDLE_VALUE;
    const auto access=static_cast<VIRTUAL_DISK_ACCESS_MASK>(VIRTUAL_DISK_ACCESS_GET_INFO|VIRTUAL_DISK_ACCESS_DETACH|
         (read_only_?VIRTUAL_DISK_ACCESS_ATTACH_RO:VIRTUAL_DISK_ACCESS_ATTACH_RW));
    const auto code=OpenVirtualDisk(&type,path_.c_str(),access,OPEN_VIRTUAL_DISK_FLAG_NONE,&args,&h);
    if(code==ERROR_SUCCESS&&h&&h!=INVALID_HANDLE_VALUE)handle_=h;
    checked(FixedVhdOperation::open,code);
    require(FixedVhdOperation::open,valid_handle(),FixedVhdRefusal::handle);
    GET_VIRTUAL_DISK_INFO info{};info.Version=GET_VIRTUAL_DISK_INFO_IDENTIFIER;
    ULONG extent=sizeof(info);
    checked(FixedVhdOperation::identifier,GetVirtualDiskInformation(handle_,&extent,&info,nullptr));
    require(FixedVhdOperation::identifier,IsEqualGUID(geometry_.identifier,info.Identifier),FixedVhdRefusal::identity);
    info={};info.Version=GET_VIRTUAL_DISK_INFO_SIZE;extent=sizeof(info);
    checked(FixedVhdOperation::geometry,GetVirtualDiskInformation(handle_,&extent,&info,nullptr));
    require(FixedVhdOperation::geometry,info.Size.VirtualSize==geometry_.bytes&&
            info.Size.SectorSize==geometry_.logical_sector,FixedVhdRefusal::geometry);
    state_=FixedVhdState::open;
  }
  void attach(){
    require(FixedVhdOperation::attach,state_==FixedVhdState::open&&role_==FixedVhdRole::carrier,
            FixedVhdRefusal::state);
    ATTACH_VIRTUAL_DISK_PARAMETERS args{};args.Version=ATTACH_VIRTUAL_DISK_VERSION_1;
    const auto flags=static_cast<ATTACH_VIRTUAL_DISK_FLAG>(ATTACH_VIRTUAL_DISK_FLAG_NO_DRIVE_LETTER|
         (read_only_?ATTACH_VIRTUAL_DISK_FLAG_READ_ONLY:0));
    checked(FixedVhdOperation::attach,AttachVirtualDisk(handle_,nullptr,flags,0,&args,nullptr));
    std::array<wchar_t,256> path_buffer{};
    ULONG bytes=sizeof(path_buffer);
    checked(FixedVhdOperation::physical_path,GetVirtualDiskPhysicalPath(handle_,&bytes,path_buffer.data()));
    const auto end=std::find(path_buffer.begin(),path_buffer.end(),L'\0');
    require(FixedVhdOperation::physical_path,bytes>=sizeof(wchar_t)&&bytes<=sizeof(path_buffer)&&
            end!=path_buffer.end(),FixedVhdRefusal::device_path);
    const auto number=fixed_vhd_disk_number(std::wstring_view(path_buffer.data(),
                                   static_cast<std::size_t>(end-path_buffer.begin())));
    require(FixedVhdOperation::physical_path,bool(number),FixedVhdRefusal::device_path);
    disk_=*number;
    state_=FixedVhdState::attached;
  }
  void bind_ntfs(std::wstring_view path,std::uint64_t offset,std::uint64_t length,std::wstring_view label);
  void detach(){
    require(FixedVhdOperation::detach,state_==FixedVhdState::attached&&disk_!=0,FixedVhdRefusal::state);
    checked(FixedVhdOperation::detach,DetachVirtualDisk(handle_,DETACH_VIRTUAL_DISK_FLAG_NONE,0));
    close_exact(FixedVhdOperation::close_attachment);
  }
  void close_probe(){
    require(FixedVhdOperation::close_probe,state_==FixedVhdState::open&&role_==FixedVhdRole::detached_stock_probe,
            FixedVhdRefusal::state);
    close_exact(FixedVhdOperation::close_probe);
  }
 private:
  bool valid_handle()const noexcept{return handle_&&handle_!=INVALID_HANDLE_VALUE;}
  void notify(FixedVhdOperation operation,DWORD code,FixedVhdRefusal reason)const noexcept{
    if(observe_)observe_(operation,code,reason);
  }
  [[noreturn]] void refuse(FixedVhdOperation operation,DWORD code,FixedVhdRefusal reason){
    state_=FixedVhdState::unknown;
    notify(operation,code,reason);
    throw FixedVhdError(operation,code,reason);
  }
  void require(FixedVhdOperation operation,bool ok,FixedVhdRefusal reason){
    if(!ok)refuse(operation,ERROR_INVALID_DATA,reason);
  }
  void checked(FixedVhdOperation operation,DWORD code){
    if(code!=ERROR_SUCCESS)refuse(operation,code,FixedVhdRefusal::api);
    notify(operation,code,FixedVhdRefusal::none);
  }
  void close_exact(FixedVhdOperation operation){
    require(operation,valid_handle(),FixedVhdRefusal::handle);
    const auto h=handle_;handle_=INVALID_HANDLE_VALUE;
    const auto ok=CloseHandle(h)!=FALSE;
    checked(operation,ok?ERROR_SUCCESS:GetLastError());
    disk_=0;state_=FixedVhdState::retired;
  }
  const std::filesystem::path path_;
  const FixedVhdRole role_;
  const FixedVhdGeometry geometry_;
  const bool read_only_;
  const FixedVhdObserver observe_;
  HANDLE handle_=INVALID_HANDLE_VALUE;
  DWORD disk_=0;
  bool volume_bound_=false;
  FixedVhdState state_=FixedVhdState::fresh;
};

struct FixedVhdVolumeBinding {
  std::wstring_view path;
  DWORD disk=0;
  std::uint64_t offset=0,length=0,image_bytes=0;
  std::wstring_view label;
};
constexpr bool fixed_vhd_volume_geometry(const FixedVhdVolumeBinding& expected) noexcept {
  return expected.disk!=0&&expected.offset>0&&expected.offset<expected.image_bytes&&
         expected.length>0&&expected.length<=expected.image_bytes-expected.offset;
}
static_assert(fixed_vhd_volume_geometry({L"",1,512,512,1024,L""}));
static_assert(!fixed_vhd_volume_geometry({L"",0,512,512,1024,L""}));
static_assert(!fixed_vhd_volume_geometry({L"",1,512,513,1024,L""}));
static_assert(!fixed_vhd_volume_geometry({L"",1,1024,1,1024,L""}));

// One already known canonical volume GUID only. Never enumerate drives,
// select an alternate volume, initialize, format or open a raw physical disk.
inline void wait_fixed_vhd_ntfs(const FixedVhdVolumeBinding& expected,FixedVhdObserver observe=nullptr){
  const auto fail=[&](FixedVhdRefusal reason,DWORD code=ERROR_INVALID_DATA){
    if(observe)observe(FixedVhdOperation::volume,code,reason);
    throw FixedVhdError(FixedVhdOperation::volume,code,reason);
  };
  if(!fixed_vhd_volume_geometry(expected))fail(FixedVhdRefusal::volume_extent);
  if(!expected.path.starts_with(L"\\\\?\\Volume{")||expected.path.size()!=49||
     expected.path.substr(expected.path.size()-2)!=L"}\\"||
     expected.path.find(L'\0')!=std::wstring_view::npos||
     expected.label.empty()||expected.label.size()>32||expected.label.find(L'\0')!=std::wstring_view::npos)
    fail(FixedVhdRefusal::volume_identity);
  const auto path=std::wstring(expected.path);
  GUID volume_id{};
  if(CLSIDFromString(path.substr(10,38).c_str(),&volume_id)!=S_OK||IsEqualGUID(volume_id,GUID_NULL))
    fail(FixedVhdRefusal::volume_identity);
  const auto no_slash=path.substr(0,path.size()-1);
  const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(15);
  for(unsigned attempt=0;attempt<76;++attempt){
    if(std::chrono::steady_clock::now()>=until)break;
    const auto h=CreateFileW(no_slash.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE,
                            nullptr,OPEN_EXISTING,0,nullptr);
    if(h&&h!=INVALID_HANDLE_VALUE){
      // Close only this exact read-metadata volume handle, even on refusal.
      struct Guard {
        HANDLE handle;
        ~Guard(){if(handle&&handle!=INVALID_HANDLE_VALUE)(void)CloseHandle(handle);}
      } volume{h};
      enum class Extent : std::uint8_t { unavailable, exact, wrong };
      const auto extent=[&]{
        VOLUME_DISK_EXTENTS x{};DWORD got=0;
        if(!DeviceIoControl(volume.handle,IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,nullptr,0,
                            &x,sizeof(x),&got,nullptr))return Extent::unavailable;
        return got>=sizeof(x)&&x.NumberOfDiskExtents==1&&x.Extents[0].DiskNumber==expected.disk&&
               x.Extents[0].StartingOffset.QuadPart>=0&&x.Extents[0].ExtentLength.QuadPart>0&&
               static_cast<std::uint64_t>(x.Extents[0].StartingOffset.QuadPart)==expected.offset&&
               static_cast<std::uint64_t>(x.Extents[0].ExtentLength.QuadPart)==expected.length?
               Extent::exact:Extent::wrong;
      };
      const auto initial=extent();
      if(initial==Extent::wrong)fail(FixedVhdRefusal::volume_extent);
      if(initial==Extent::exact){
        std::array<wchar_t,128> label{},filesystem{};
        const auto info_ok=GetVolumeInformationW(path.c_str(),label.data(),static_cast<DWORD>(label.size()),
                                    nullptr,nullptr,nullptr,filesystem.data(),static_cast<DWORD>(filesystem.size()));
        const auto label_end=std::find(label.begin(),label.end(),L'\0');
        const auto fs_end=std::find(filesystem.begin(),filesystem.end(),L'\0');
        if(!info_ok||label_end==label.end()||fs_end==filesystem.end()||
           std::wstring_view(label.data(),static_cast<std::size_t>(label_end-label.begin()))!=expected.label||
           std::wstring_view(filesystem.data(),static_cast<std::size_t>(fs_end-filesystem.begin()))!=L"NTFS")
          fail(FixedVhdRefusal::volume_filesystem);
        if(extent()!=Extent::exact)fail(FixedVhdRefusal::volume_extent);
        const auto held=volume.handle;volume.handle=INVALID_HANDLE_VALUE;
        if(!CloseHandle(held))fail(FixedVhdRefusal::handle,GetLastError());
        if(observe)observe(FixedVhdOperation::volume,ERROR_SUCCESS,FixedVhdRefusal::none);
        return;
      }
    }
    const auto now=std::chrono::steady_clock::now();
    if(now>=until)break;
    std::this_thread::sleep_until((std::min)(until,now+std::chrono::milliseconds(200)));
  }
  fail(FixedVhdRefusal::volume_deadline,ERROR_TIMEOUT);
}

inline void FixedVhdConnection::bind_ntfs(std::wstring_view path,std::uint64_t offset,
                                          std::uint64_t length,std::wstring_view label){
  require(FixedVhdOperation::volume,state_==FixedVhdState::attached&&disk_&&!volume_bound_,
          FixedVhdRefusal::state);
  try{
    wait_fixed_vhd_ntfs({path,disk_,offset,length,geometry_.bytes,label},observe_);
    volume_bound_=true;
  }catch(...){
    state_=FixedVhdState::unknown;
    throw;
  }
}

// A maintained, inert receipt gate for a separately owned resident carrier
// worker. It never opens or signals a process, mounts, writes, releases a
// reservation, or authenticates an observation. The enclosing supervisor
// must bind all opaque lease tags to the same independently held objects.
// In particular: a numeric PID, GUI lifetime, timeout, or receipt alone is
// not an ownership proof. The actual worker process/transport is separate.
enum class FixedCarrierRetirementPhase : std::uint8_t {
  admitted, attached, stop_requested, vhd_retired, drained, provider_retired,
  sealed, worker_retired, cold_verified, unknown
};
enum class FixedCarrierRetirementResult : std::uint8_t { advanced, pending, refused };
enum class FixedCarrierRetirementMode : std::uint8_t { read_write, read_only };
enum class FixedCarrierRetirementFault : std::uint8_t { none, named_lower_refusal };
enum class FixedCarrierWorkerExit : std::uint8_t { natural, forced, cancelled, unknown };
enum class FixedCarrierRetirementDrain : std::uint8_t { busy, pending, complete, refused };

struct FixedCarrierWorkerLease {
  StoreIdentity attempt{};
  std::uint64_t worker=0, supervisor=0, backing=0;
  bool operator==(const FixedCarrierWorkerLease&) const = default;
};
struct FixedCarrierRetirementBinding {
  FixedCarrierWorkerLease lease;
  FixedCarrierBinding initial;
  FixedVhdGeometry disk;
  FixedCarrierRetirementMode mode=FixedCarrierRetirementMode::read_write;
};
struct FixedCarrierRetirementFrontier {
  FixedCarrierBinding accepted;
  Digest digest{};
};
struct FixedCarrierDrainEvidence {
  FixedCarrierRetirementDrain state=FixedCarrierRetirementDrain::busy;
  std::uint64_t active=0, cleaned=0, cleanup=0, close=0;
  bool mounted=false, unmounted=false, fault=false;
};
struct FixedCarrierProviderRetirementEvidence {
  bool remove_accepted=false, wait_signalled=false, no_running=false, close_confirmed=false;
  bool mounted=false, unmounted=false, lifecycle_fault=false, audit_limit=false;
  std::uint64_t active=0, cleanup=0, close=0, audit_reserved=0, audit_complete=0;
};
struct FixedCarrierWorkerExitEvidence {
  FixedCarrierWorkerExit kind=FixedCarrierWorkerExit::unknown;
  std::uint32_t exit_code=0;
  bool same_held_worker=false, supervisor_retired=false, complete_transport=false;
  Digest final_receipt_digest{};
};
struct FixedCarrierColdEvidence {
  FixedCarrierRetirementFrontier exact;
  bool independent=false, mirrored_healthy=false, no_pending_session=false, all_bytes=false;
};
struct FixedCarrierRetiredCheckpoint {
  FixedCarrierWorkerLease lease;
  FixedCarrierRetirementFrontier exact;
  FixedCarrierRetirementFault fault=FixedCarrierRetirementFault::none;
  Digest final_receipt_digest{};
};

// No automatic cleanup and no successor in this attempt. Even a later
// good observation cannot turn UNKNOWN into a retirement acknowledgement.
// The external owner retains worker/backing custody unless retirement is
// established independently; this object never itself releases custody.
class FixedCarrierWorkerRetirement final {
 public:
  static constexpr std::uint32_t maximum_drain_observations=76;
  explicit FixedCarrierWorkerRetirement(FixedCarrierRetirementBinding binding)
      :binding_(std::move(binding)){
    if(!valid(binding_.initial)||!nonzero(binding_.lease.attempt)||
       !binding_.lease.worker||!binding_.lease.supervisor||!binding_.lease.backing||
       binding_.lease.worker==binding_.lease.supervisor||
       binding_.lease.worker==binding_.lease.backing||
       binding_.lease.supervisor==binding_.lease.backing||
       IsEqualGUID(binding_.disk.identifier,GUID_NULL)||
       binding_.disk.bytes!=binding_.initial.data_bytes||binding_.disk.logical_sector!=512||
       (binding_.mode!=FixedCarrierRetirementMode::read_write&&
        binding_.mode!=FixedCarrierRetirementMode::read_only)) {
      phase_=FixedCarrierRetirementPhase::unknown;
    }
  }
  FixedCarrierWorkerRetirement(const FixedCarrierWorkerRetirement&)=delete;
  FixedCarrierWorkerRetirement& operator=(const FixedCarrierWorkerRetirement&)=delete;
  FixedCarrierWorkerRetirement(FixedCarrierWorkerRetirement&&)=delete;
  FixedCarrierWorkerRetirement& operator=(FixedCarrierWorkerRetirement&&)=delete;

  FixedCarrierRetirementPhase phase()const noexcept{return phase_;}
  // Explicit uncertainty signal from the external supervisor (deadline,
  // failed transport, authority loss, or other unknown observation).
  FixedCarrierRetirementResult hold()noexcept{return refuse();}

  FixedCarrierRetirementResult attached(const FixedCarrierWorkerLease& lease,
      const FixedVhdGeometry& disk,FixedVhdState state,bool volume_bound,
      bool provider_mounted,bool provider_unmounted,bool lifecycle_fault)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::admitted)||!same_disk(disk)||
       state!=FixedVhdState::attached||!volume_bound||!provider_mounted||
       provider_unmounted||lifecycle_fault)return refuse();
    return advance(FixedCarrierRetirementPhase::attached);
  }

  FixedCarrierRetirementResult request_stop(const FixedCarrierWorkerLease& lease,
      const FixedCarrierRetirementFrontier& accepted,bool external_guest_quiesced,
      FixedCarrierRetirementFault fault=FixedCarrierRetirementFault::none)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::attached)||!external_guest_quiesced||
       !valid(accepted.accepted)||!nonzero(accepted.digest)||
       !same_image(accepted.accepted,binding_.initial)||
       accepted.accepted.sequence<binding_.initial.sequence||
       accepted.accepted.generation<binding_.initial.generation||
       ((accepted.accepted.sequence==binding_.initial.sequence)!=
        (accepted.accepted.generation==binding_.initial.generation))||
       (fault!=FixedCarrierRetirementFault::none&&fault!=FixedCarrierRetirementFault::named_lower_refusal)||
       (binding_.mode==FixedCarrierRetirementMode::read_only&&
        (fault!=FixedCarrierRetirementFault::none||!same(accepted.accepted,binding_.initial))))return refuse();
    expected_=accepted;fault_=fault;
    return advance(FixedCarrierRetirementPhase::stop_requested);
  }

  FixedCarrierRetirementResult native_retired(const FixedCarrierWorkerLease& lease,
      const FixedVhdGeometry& disk,FixedVhdState state,bool checked_handle_close)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::stop_requested)||!same_disk(disk)||
       state!=FixedVhdState::retired||!checked_handle_close)return refuse();
    return advance(FixedCarrierRetirementPhase::vhd_retired);
  }

  FixedCarrierRetirementResult drain(const FixedCarrierWorkerLease& lease,
      const FixedCarrierDrainEvidence& evidence)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::vhd_retired)||
       observations_>=maximum_drain_observations)return refuse();
    ++observations_;
    if(evidence.state==FixedCarrierRetirementDrain::busy){
      if(evidence.active||evidence.cleaned||evidence.cleanup||evidence.close||
         evidence.mounted||evidence.unmounted||evidence.fault)return refuse();
      return FixedCarrierRetirementResult::pending;
    }
    if(!evidence.mounted||evidence.unmounted||evidence.fault||
       evidence.active>128||evidence.cleaned>evidence.active||
       evidence.close>evidence.cleanup||evidence.cleanup-evidence.close!=evidence.cleaned)
      return refuse();
    if(evidence.state==FixedCarrierRetirementDrain::pending){
      if(!evidence.active||evidence.cleanup<drain_cleanup_||evidence.close<drain_close_)
        return refuse();
      drain_cleanup_=evidence.cleanup;drain_close_=evidence.close;
      return FixedCarrierRetirementResult::pending;
    }
    if(evidence.state!=FixedCarrierRetirementDrain::complete||evidence.active||evidence.cleaned||
       evidence.cleanup!=evidence.close||evidence.cleanup<drain_cleanup_||
       evidence.close<drain_close_)return refuse();
    drain_cleanup_=evidence.cleanup;drain_close_=evidence.close;
    return advance(FixedCarrierRetirementPhase::drained);
  }

  FixedCarrierRetirementResult provider_retired(const FixedCarrierWorkerLease& lease,
      const FixedCarrierProviderRetirementEvidence& evidence)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::drained)||
       !evidence.remove_accepted||!evidence.wait_signalled||!evidence.no_running||
       !evidence.close_confirmed||!evidence.mounted||!evidence.unmounted||
       evidence.lifecycle_fault||evidence.active||evidence.cleanup!=drain_cleanup_||
       evidence.close!=drain_close_||!evidence.cleanup||evidence.audit_limit||
       !evidence.audit_reserved||evidence.audit_reserved>256||evidence.audit_reserved!=evidence.audit_complete)
      return refuse();
    return advance(FixedCarrierRetirementPhase::provider_retired);
  }

  // Healthy mode needs the exact real close barrier. A failed named lower
  // flush has no newly acknowledged close: the fault route binds only the
  // previously accepted frontier and still requires independent cold proof.
  FixedCarrierRetirementResult seal_healthy(const FixedCarrierWorkerLease& lease,
      const FixedCarrierReceipt& receipt,bool carrier_fenced,const Digest& immutable_receipt)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::provider_retired)||
       fault_!=FixedCarrierRetirementFault::none||carrier_fenced||receipt.transferred||
       !checkpoint(receipt)||!nonzero(immutable_receipt))return refuse();
    terminal_digest_=immutable_receipt;
    return advance(FixedCarrierRetirementPhase::sealed);
  }
  FixedCarrierRetirementResult seal_fault(const FixedCarrierWorkerLease& lease,
      const FixedCarrierReceipt& previously_accepted,bool carrier_fenced,
      bool named_lower_refusal_observed,const Digest& immutable_receipt)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::provider_retired)||
       fault_!=FixedCarrierRetirementFault::named_lower_refusal||!carrier_fenced||
       !named_lower_refusal_observed||previously_accepted.transferred>FixedFileCarrier::maximum_write_bytes||
       !checkpoint(previously_accepted)||
       !nonzero(immutable_receipt))return refuse();
    terminal_digest_=immutable_receipt;
    return advance(FixedCarrierRetirementPhase::sealed);
  }

  FixedCarrierRetirementResult worker_retired(const FixedCarrierWorkerLease& lease,
      const FixedCarrierWorkerExitEvidence& evidence)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::sealed)||
       evidence.kind!=FixedCarrierWorkerExit::natural||evidence.exit_code||
       !evidence.same_held_worker||!evidence.supervisor_retired||!evidence.complete_transport||
       evidence.final_receipt_digest!=terminal_digest_)return refuse();
    return advance(FixedCarrierRetirementPhase::worker_retired);
  }

  FixedCarrierRetirementResult cold(const FixedCarrierWorkerLease& lease,
      const FixedCarrierColdEvidence& evidence)noexcept {
    if(!at(lease,FixedCarrierRetirementPhase::worker_retired)||!evidence.independent||
       !evidence.mirrored_healthy||!evidence.no_pending_session||!evidence.all_bytes||
       !same(evidence.exact.accepted,expected_.accepted)||
       evidence.exact.digest!=expected_.digest)return refuse();
    return advance(FixedCarrierRetirementPhase::cold_verified);
  }

  // Consume the verified result once. This typed receipt is not a new
  // launch authority; a later selection needs a separate external admission.
  std::optional<FixedCarrierRetiredCheckpoint> take_result()noexcept {
    if(phase_!=FixedCarrierRetirementPhase::cold_verified||consumed_)return {};
    consumed_=true;
    return FixedCarrierRetiredCheckpoint{binding_.lease,expected_,fault_,terminal_digest_};
  }

 private:
  template<class T> static bool nonzero(const T& bytes)noexcept {
    return std::ranges::any_of(bytes,[](std::byte value){return value!=std::byte{};});
  }
  static bool valid(const FixedCarrierBinding& x)noexcept {
    return nonzero(x.image)&&x.inode&&x.sequence&&x.generation>1&&
       x.data_bytes>=FixedFileCarrier::minimum_data_bytes&&
       x.data_bytes%FixedFileCarrier::trailer_bytes==0&&
       x.data_bytes<=kNativeMaxFileBytes-FixedFileCarrier::trailer_bytes&&nonzero(x.trailer);
  }
  static bool same_image(const FixedCarrierBinding& a,const FixedCarrierBinding& b)noexcept {
    return a.image==b.image&&a.inode==b.inode&&a.data_bytes==b.data_bytes&&a.trailer==b.trailer;
  }
  static bool same(const FixedCarrierBinding& a,const FixedCarrierBinding& b)noexcept {
    return same_image(a,b)&&a.sequence==b.sequence&&a.generation==b.generation;
  }
  bool same_disk(const FixedVhdGeometry& disk)const noexcept {
    return IsEqualGUID(disk.identifier,binding_.disk.identifier)&&
        disk.bytes==binding_.disk.bytes&&disk.logical_sector==binding_.disk.logical_sector;
  }
  bool checkpoint(const FixedCarrierReceipt& x)const noexcept {
    return x.inode==expected_.accepted.inode&&x.sequence==expected_.accepted.sequence&&
        x.generation==expected_.accepted.generation&&x.checkpoint_generation&&
        x.checkpoint_generation<(std::numeric_limits<std::uint64_t>::max)()&&
        x.generation==x.checkpoint_generation+1;
  }
  bool at(const FixedCarrierWorkerLease& lease,FixedCarrierRetirementPhase phase)const noexcept {
    return phase_==phase&&lease==binding_.lease;
  }
  FixedCarrierRetirementResult advance(FixedCarrierRetirementPhase phase)noexcept {
    phase_=phase;return FixedCarrierRetirementResult::advanced;
  }
  FixedCarrierRetirementResult refuse()noexcept {
    // Once a final successful receipt has been obtained it remains a
    // historical fact, but any further transition is refused permanently.
    if(phase_!=FixedCarrierRetirementPhase::cold_verified)phase_=FixedCarrierRetirementPhase::unknown;
    return FixedCarrierRetirementResult::refused;
  }

  const FixedCarrierRetirementBinding binding_;
  FixedCarrierRetirementPhase phase_=FixedCarrierRetirementPhase::admitted;
  FixedCarrierRetirementFrontier expected_{};
  FixedCarrierRetirementFault fault_=FixedCarrierRetirementFault::none;
  Digest terminal_digest_{};
  std::uint32_t observations_=0;
  std::uint64_t drain_cleanup_=0,drain_close_=0;
  bool consumed_=false;
};

} // namespace flitzfs::detail
