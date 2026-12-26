#pragma once

// Internal local fixed-carrier engine. One separately owned ordinary local
// stage, one accepted backing, one stock Dokany v2 provider and one stock
// nonpermanent VHD connection. This is not a GUI/CLI or shipping driver
// entry point. The caller must own the stage and all guest handles; no
// drive enumeration, format, raw physical storage or legacy fallback.
// Provider seam: the private Attempt's callback/options/operations and
// start/running/drain/close calls are the stock v2 implementation. A future
// signed provider ABI needs a separate reviewed backend at this boundary;
// it cannot substitute native VHD/storage identities or retirement proof.
#include "fixed_carrier_dokan.hpp"
#include "fixed_carrier_vhd.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace flitzfs::detail {

enum class FixedCarrierLocalRole : std::uint8_t { rw, cold, fault, post_fault, compacted };
enum class FixedCarrierLocalState : std::uint8_t {
  fresh, provider_published, namespace_ready, native_attached, native_bound,
  native_retired, provider_retired, healthy_sealed, fault_sealed, unknown
};
constexpr std::wstring_view fixed_carrier_local_directory(FixedCarrierLocalRole role) noexcept {
  switch(role){
    case FixedCarrierLocalRole::rw:return L"mount-rw";
    case FixedCarrierLocalRole::cold:return L"mount-cold";
    case FixedCarrierLocalRole::fault:return L"mount-fault";
    case FixedCarrierLocalRole::post_fault:return L"mount-post-fault";
    case FixedCarrierLocalRole::compacted:return L"mount-compacted";
  }
  return {};
}
constexpr bool fixed_carrier_local_read_only(FixedCarrierLocalRole role) noexcept {
  return role==FixedCarrierLocalRole::cold||role==FixedCarrierLocalRole::post_fault||
         role==FixedCarrierLocalRole::compacted;
}
constexpr bool fixed_carrier_local_sealed(FixedCarrierLocalState state) noexcept {
  return state==FixedCarrierLocalState::healthy_sealed||state==FixedCarrierLocalState::fault_sealed;
}
constexpr DWORD fixed_carrier_local_volume_flags(bool read_only) noexcept {
  return (FILE_CASE_PRESERVED_NAMES|FILE_UNICODE_ON_DISK)|(read_only?FILE_READ_ONLY_VOLUME:0U);
}
constexpr bool fixed_carrier_local_volume_flags_match(DWORD observed,bool read_only) noexcept {
  return observed==fixed_carrier_local_volume_flags(read_only);
}
static_assert(fixed_carrier_local_volume_flags(false)==6U);
static_assert(fixed_carrier_local_volume_flags(true)==524294U);
static_assert(fixed_carrier_local_volume_flags_match(6U,false)&&
              fixed_carrier_local_volume_flags_match(524294U,true));
static_assert(!fixed_carrier_local_volume_flags_match(6U,true)&&
              !fixed_carrier_local_volume_flags_match(524294U,false));
static_assert(!fixed_carrier_local_volume_flags_match(7U,false)&&
              !fixed_carrier_local_volume_flags_match(524295U,true));
static_assert(!fixed_carrier_local_volume_flags_match(0U,false)&&
              !fixed_carrier_local_volume_flags_match(0U,true));
static_assert(!fixed_carrier_local_read_only(FixedCarrierLocalRole::rw)&&
              !fixed_carrier_local_read_only(FixedCarrierLocalRole::fault));
static_assert(fixed_carrier_local_read_only(FixedCarrierLocalRole::cold)&&
              fixed_carrier_local_read_only(FixedCarrierLocalRole::post_fault)&&
              fixed_carrier_local_read_only(FixedCarrierLocalRole::compacted));
static_assert(!fixed_carrier_local_sealed(FixedCarrierLocalState::native_retired)&&
              !fixed_carrier_local_sealed(FixedCarrierLocalState::provider_retired)&&
              !fixed_carrier_local_sealed(FixedCarrierLocalState::unknown));

struct FixedCarrierLocalVolumeObservation {
  unsigned attempt=0;
  bool ready=false,path_ok=false,root_exact=false,info_ok=false;
  DWORD path_error=0,info_error=0,flags=0,expected_flags=0,maximum=0,drive=0;
  const char* filesystem="UNASSESSED";
};
struct FixedCarrierLocalReadyObservation {
  DokanFixedCarrier::OpenAuditSummary before{},after{};
  bool ready=false;
  const char* cause="metadata-not-ready";
  unsigned attempts=0;
  std::int64_t elapsed_ms=0;
};
struct FixedCarrierLocalLowerObservation {
  DWORD drive=0,volume_flags=0,expected_flags=0,attributes=0,expected_attributes=0,file_type=0;
  DWORD open_error=0,identity_error=0,close_error=0;
  bool root_exact=false,volume_observed=false,carrier_filesystem=false,role_flags_exact=false;
  bool open_attempted=false,handle_opened=false,attributes_observed=false,attributes_exact=false;
  bool identity_exact=false,handle_retired=false,admitted=false;
};
struct FixedCarrierLocalDrainObservation {
  const char* result="HOLD";
  const char* cause="unassessed";
  std::uint32_t attempts=0;
  std::int64_t elapsed_ms=0;
  DokanFixedCarrier::DrainSnapshot snapshot{};
};

// Read-only observation of the current process token, not elevation,
// authorization of an attach, adjustment, or a request to change policy.
struct FixedCarrierLocalPrivilege {
  bool observed=false,present=false,enabled=false;
};
// A selected local root is only an ASCII D: through Z: root, not a path,
// device name, arbitrary mount point, network mapping or fallback chooser.
// It represents a caller's intent; actual availability/identity is checked
// separately in the same serialized logon/device namespace as assignment.
class FixedCarrierLocalRoot final {
 public:
  static constexpr std::optional<FixedCarrierLocalRoot> parse(std::wstring_view root) noexcept {
    if(root.size()!=3||root[0]<L'D'||root[0]>L'Z'||root[1]!=L':'||root[2]!=L'\\')return {};
    return FixedCarrierLocalRoot(root[0]);
  }
  static constexpr FixedCarrierLocalRoot fixture()noexcept{return FixedCarrierLocalRoot(L'R');}
  constexpr wchar_t letter()const noexcept{return dos_[0];}
  constexpr const wchar_t* dos()const noexcept{return dos_.data();}
  constexpr const wchar_t* root()const noexcept{return root_.data();}
  // Refuse malformed roots, not merely a matching drive. Accept only the
  // conventional local drive form here; the separate held ordinary parent
  // and backing checks establish actual fixed local path identity.
  constexpr bool distinct_path(std::wstring_view path)const noexcept {
    if(path.size()<4||path.size()>=511||path.find(L'\0')!=std::wstring_view::npos||
        path[1]!=L':'||path[2]!=L'\\')return false;
    auto drive=path[0];
    if(drive>=L'a'&&drive<=L'z')drive=static_cast<wchar_t>(drive-L'a'+L'A');
    return drive>=L'A'&&drive<=L'Z'&&drive!=letter();
  }
 private:
  constexpr explicit FixedCarrierLocalRoot(wchar_t letter)noexcept
      :dos_{letter,L':',L'\0'},root_{letter,L':',L'\\',L'\0'}{}
  std::array<wchar_t,3> dos_{};
  std::array<wchar_t,4> root_{};
};
static_assert(FixedCarrierLocalRoot::parse(L"D:\\")&&FixedCarrierLocalRoot::parse(L"Z:\\"));
static_assert(!FixedCarrierLocalRoot::parse(L"C:\\")&&!FixedCarrierLocalRoot::parse(L"r:\\")&&
              !FixedCarrierLocalRoot::parse(L"R:")&&!FixedCarrierLocalRoot::parse(L"R:\\file"));
static_assert(FixedCarrierLocalRoot::fixture().distinct_path(L"C:\\stage")&&
              !FixedCarrierLocalRoot::fixture().distinct_path(L"r:\\stage")&&
              !FixedCarrierLocalRoot::fixture().distinct_path(L"\\\\host\\share"));
enum class FixedCarrierLocalLetter : std::uint8_t { unused, mapped, retired, unknown };
struct FixedCarrierLocalLetterObservation {
  const char* operation="unassessed";
  DWORD drive=0,dos_chars=0,dos_error=0,volume_error=0,operation_error=0;
  bool api_called=false,api_success=false,volume_named=false,volume_exact=false,sole_target=false,exact=false;
};
inline FixedCarrierLocalPrivilege fixed_carrier_manage_volume_privilege() noexcept {
  HANDLE token=nullptr;
  if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)) return {};
  FixedCarrierLocalPrivilege result{};
  LUID wanted{};
  alignas(TOKEN_PRIVILEGES) std::array<std::byte,4096> raw{};
  DWORD bytes=0;
  if(token&&LookupPrivilegeValueW(nullptr,L"SeManageVolumePrivilege",&wanted)&&
     GetTokenInformation(token,TokenPrivileges,raw.data(),static_cast<DWORD>(raw.size()),&bytes)&&
     bytes>=offsetof(TOKEN_PRIVILEGES,Privileges)&&bytes<=raw.size()){
    // Copy fields out of the byte buffer, avoiding an unaligned or
    // unconstructed TOKEN_PRIVILEGES array view.
    DWORD count=0;
    std::memcpy(&count,raw.data(),sizeof(count));
    const auto offset=offsetof(TOKEN_PRIVILEGES,Privileges);
    if(count<=(bytes-offset)/sizeof(LUID_AND_ATTRIBUTES)){
      result.observed=true;
      for(DWORD i=0;i<count;++i){
        LUID_AND_ATTRIBUTES row{};
        std::memcpy(&row,raw.data()+offset+static_cast<std::size_t>(i)*sizeof(row),sizeof(row));
        if(row.Luid.LowPart==wanted.LowPart&&row.Luid.HighPart==wanted.HighPart){
          if(result.present){result={};break;}
          result.present=true;result.enabled=(row.Attributes&SE_PRIVILEGE_ENABLED)!=0;
        }
      }
    }
  }
  if(!token||!CloseHandle(token)) return {};
  return result;
}

class FixedCarrierLocalBridge final {
 public:
  // All calls and destruction are serialized on the one owner/supervisor
  // thread. The admitted backing implements both interfaces as the same
  // actual object. Keep it strongly owned before the carrier is resumed.
  template<class Backing>
    requires std::derived_from<Backing,StoreByteIo>&&
             std::derived_from<Backing,FixedCarrierFlushObservation>
  FixedCarrierLocalBridge(std::shared_ptr<Backing> backing,FixedCarrierBinding accepted,
                          PagedStoreLimits limits,StoreCompressionOptions encoding,
                          std::filesystem::path directory,FixedCarrierLocalRole role)
      :attempt_(admit(std::move(backing),accepted,limits,encoding,std::move(directory),role)){}
  // Explicit selected-root route only for real read/write local carrier
  // admission. The independently held backing path is supplied by its
  // owner, not inferred from a raw/shared provider pointer.
  template<class Backing>
    requires std::derived_from<Backing,StoreByteIo>&&
             std::derived_from<Backing,FixedCarrierFlushObservation>
  FixedCarrierLocalBridge(std::shared_ptr<Backing> backing,FixedCarrierBinding accepted,
                          PagedStoreLimits limits,StoreCompressionOptions encoding,
                          std::filesystem::path directory,FixedCarrierLocalRole role,
                          FixedCarrierLocalRoot selected,const std::filesystem::path& backing_path)
      :attempt_(admit(std::move(backing),accepted,limits,encoding,std::move(directory),role,
                      &selected,&backing_path)){}
  FixedCarrierLocalBridge(const FixedCarrierLocalBridge&)=delete;
  FixedCarrierLocalBridge& operator=(const FixedCarrierLocalBridge&)=delete;
  FixedCarrierLocalBridge(FixedCarrierLocalBridge&&)=delete;
  FixedCarrierLocalBridge& operator=(FixedCarrierLocalBridge&&)=delete;

  // Unknown retirement cannot safely destroy a live callback, VHD handle,
  // backing lease or owner. The single preallocated attempt is retained
  // for the process lifetime, without a new allocation, OS call, retry or
  // termination here. Production callers must put this owner in a dedicated
  // one-attempt worker and preserve its supervisor's HOLD; creating another
  // attempt in the same uncertain process is not an admitted operation.
  ~FixedCarrierLocalBridge(){
    if(requires_retention()) (void)attempt_.release();
  }

  FixedCarrierLocalState state()const noexcept{return attempt_->state;}
  FixedCarrierLocalRole role()const noexcept{return attempt_->role;}
  bool requires_retention()const noexcept{
    return attempt_->provider_attempted&&!fixed_carrier_local_sealed(attempt_->state);
  }
  std::filesystem::path file()const {return attempt_->directory/L"carrier.vhd";}
  DokanFixedCarrier::Counters counters()const{return attempt_->callback.counters();}
  std::size_t active_contexts()const{return attempt_->callback.active_contexts();}
  auto trace()const{return attempt_->callback.trace();}
  bool fenced()const{return attempt_->carrier->fenced();}
  template<class Observer>
  DokanFixedCarrier::OpenAuditSummary observe_open_audit(Observer&& observe)const {
    return attempt_->callback.observe_open_audit(std::forward<Observer>(observe));
  }

  void start_provider(){
    expect(FixedCarrierLocalState::fresh);
    auto& a=*attempt_;
    // The independently admitted ordinary parent remains held. Repeat
    // its identity, fixed root, ancestor classes and absent leaf before
    // creating the one new directory; never delete or choose a fallback.
    a.state=FixedCarrierLocalState::unknown;
    a.parent->verify(a.directory);
    if(a.explicit_root)
      check(letter_absence(a.root,"provider-preflight").exact,"selected local root still absent");
    check(std::filesystem::create_directory(a.directory)&&std::filesystem::is_empty(a.directory),
          "fresh mount directory");
    const auto attr=GetFileAttributesW(a.directory.c_str());
    check(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY)&&
          !(attr&FILE_ATTRIBUTE_REPARSE_POINT),"ordinary fresh mount directory");
    a.provider_attempted=true;
    const auto rc=DokanCreateFileSystem(&a.options,&a.operations,&a.instance);
    check(rc==DOKAN_SUCCESS&&a.instance&&running(),"normal Dokan mount");
    const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(10);
    while(!a.callback.counters().mounted){
      check(std::chrono::steady_clock::now()<until&&running(),"mount callback publication");
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    check(!a.callback.counters().lifecycle_fault,"exact mount role");
    a.state=FixedCarrierLocalState::provider_published;
  }

  template<class SampleObserver,class ReadyObserver>
  void prepare_namespace(SampleObserver&& sample,ReadyObserver&& report){
    expect(FixedCarrierLocalState::provider_published);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
    // Keep the exact previously qualified ARM64 metadata readiness, one
    // root and a single later native open. No alternate path or retry.
    check(a.role!=FixedCarrierLocalRole::compacted,"exact ARM64 carrier metadata role");
    FixedCarrierLocalReadyObservation result{};
    result.before=a.callback.observe_open_audit([](std::size_t,const DokanFixedCarrier::OpenTrace&){});
    const auto start=std::chrono::steady_clock::now(),until=start+std::chrono::seconds(2);
    while(result.attempts<20&&std::chrono::steady_clock::now()<until){
      if(!running()||a.callback.counters().lifecycle_fault){result.cause="provider-lifetime";break;}
      ++result.attempts;
      const auto observed=observe_volume(result.attempts);
      sample(observed);
      const auto now=std::chrono::steady_clock::now();
      if(!running()||a.callback.counters().lifecycle_fault){result.cause="provider-lifetime";break;}
      if(now>=until){result.cause="deadline";break;}
      if(observed.ready){result.ready=true;result.cause="exact-volume";break;}
      if(result.attempts<20)
        std::this_thread::sleep_until((std::min)(until,now+std::chrono::milliseconds(100)));
    }
    result.after=a.callback.observe_open_audit([](std::size_t,const DokanFixedCarrier::OpenTrace&){});
    if(result.before.limit||result.after.limit){result.ready=false;result.cause="audit-limit";}
    if(!running()||a.callback.counters().lifecycle_fault){result.ready=false;result.cause="provider-lifetime";}
    const auto finished=std::chrono::steady_clock::now();
    if(finished>=until){result.ready=false;result.cause="deadline";}
    result.elapsed_ms=std::chrono::duration_cast<std::chrono::milliseconds>(finished-start).count();
    report(result);
    check(result.ready&&running()&&!a.callback.counters().lifecycle_fault,
          "exact ARM64 carrier volume ready before native open");
#else
    (void)sample;(void)report;
    check(running()&&!a.callback.counters().lifecycle_fault,"exact published provider");
#endif
    a.state=FixedCarrierLocalState::namespace_ready;
  }

  template<class LowerObserver>
  void attach_native(FixedVhdGeometry geometry,FixedVhdObserver observe,LowerObserver&& lower_report){
    expect(FixedCarrierLocalState::namespace_ready);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
    check(running()&&!a.callback.counters().lifecycle_fault&&geometry.bytes==a.carrier->data_bytes()&&
          geometry.logical_sector==512,"exact carrier native geometry");
    const auto lower=observe_lower_native();
    lower_report(lower);
    check(lower.admitted&&running()&&!a.callback.counters().lifecycle_fault,
          "exact local ordinary uncompressed carrier before native open");
    a.native=std::make_unique<FixedVhdConnection>(file(),FixedVhdRole::carrier,geometry,a.read_only,observe);
    a.native->open();
    a.native->attach();
    check(a.native->state()==FixedVhdState::attached,"exact stock VHD attachment");
    a.state=FixedCarrierLocalState::native_attached;
  }

  void bind_native(std::wstring_view volume,std::uint64_t offset,std::uint64_t length,
                   std::wstring_view label){
    expect(FixedCarrierLocalState::native_attached);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
    check(running()&&a.native&&a.native->state()==FixedVhdState::attached,"exact carrier attachment");
    a.native->bind_ntfs(volume,offset,length,label);
    check(a.native->state()==FixedVhdState::attached,"exact bound stock VHD attachment");
    a.bound_volume.assign(volume);
    a.state=FixedCarrierLocalState::native_bound;
  }

  // One admitted local drive witness only. The caller has admitted and
  // bound the exact local NTFS volume on its owned VHD. The explicitly
  // selected root (or prior fixed synthetic R: route) must be wholly unused,
  // not remapped or borrowed. The caller serializes all namespace operations
  // in the same logon/device namespace; this is not an atomic comparison
  // against an arbitrary concurrent administrator changing mount points.
  template<class Observer>
  void assign_fixture_letter(Observer&& report){
    expect(FixedCarrierLocalState::native_bound);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
    check(a.role==FixedCarrierLocalRole::rw&&a.letter==FixedCarrierLocalLetter::unused&&
          a.native&&a.native->state()==FixedVhdState::attached&&!a.bound_volume.empty(),
          "exact local drive witness role");
    // All three absence observations must agree before the sole assign.
    const auto preflight=letter_absence(a.root,"assign-preflight");
    report(preflight);
    check(preflight.exact,"exact unused local drive letter");
    a.letter=FixedCarrierLocalLetter::unknown;
    const auto assigned=SetVolumeMountPointW(a.root.root(),a.bound_volume.c_str())!=FALSE;
    const auto error=assigned?ERROR_SUCCESS:GetLastError();
    FixedCarrierLocalLetterObservation result{};
    if(assigned)result=letter_current("assign",a.letter_target,a.letter_target_chars);
    result.operation="assign";result.api_called=true;result.api_success=assigned;result.operation_error=error;
    report(result);
    check(assigned&&result.exact,"exact local drive assignment and identity");
    a.letter=FixedCarrierLocalLetter::mapped;
    a.state=FixedCarrierLocalState::native_bound;
  }

  // Check again immediately before the authored file operation and before
  // removal. No arbitrary path or mapping is returned by this owner.
  bool fixture_letter_exact()const {
    const auto& a=*attempt_;
    if(a.state!=FixedCarrierLocalState::native_bound||a.letter!=FixedCarrierLocalLetter::mapped)
      return false;
    std::array<wchar_t,1024> target{};
    DWORD chars=0;
    return letter_current("file-repeat",target,chars).exact&&chars==a.letter_target_chars&&target==a.letter_target;
  }
  template<class Observer>
  void remove_fixture_letter(Observer&& report){
    expect(FixedCarrierLocalState::native_bound);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
    std::array<wchar_t,1024> target{};
    DWORD chars=0;
    auto preflight=letter_current("remove-preflight",target,chars);
    preflight.exact=preflight.exact&&a.letter==FixedCarrierLocalLetter::mapped&&
        chars==a.letter_target_chars&&target==a.letter_target;
    report(preflight);
    a.letter=FixedCarrierLocalLetter::unknown;
    check(preflight.exact,"exact owned local drive removal identity");
    const auto removed=DeleteVolumeMountPointW(a.root.root())!=FALSE;
    const auto error=removed?ERROR_SUCCESS:GetLastError();
    FixedCarrierLocalLetterObservation result{};
    if(removed)result=letter_absence(a.root,"remove");
    result.operation="remove";result.api_called=true;result.api_success=removed;result.operation_error=error;
    report(result);
    check(removed&&result.exact,"exact owned drive removal and absence");
    a.letter=FixedCarrierLocalLetter::retired;
    a.state=FixedCarrierLocalState::native_bound;
  }

  // The enclosing owner has closed every guest handle/mapping first. Do
  // not detach by guessing this from a GUI close or an unverified receipt.
  void detach_native(){
    expect(FixedCarrierLocalState::native_bound);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
    check(a.native&&a.native->state()==FixedVhdState::attached&&
          (a.letter==FixedCarrierLocalLetter::unused||a.letter==FixedCarrierLocalLetter::retired),
          "exact bound native connection without live drive mapping");
    a.native->detach();
    check(a.native->state()==FixedVhdState::retired,"exact explicit stock VHD retirement");
    a.state=FixedCarrierLocalState::native_retired;
  }

  template<class DrainObserver>
  void retire_provider(DrainObserver&& report){
    expect(FixedCarrierLocalState::native_retired);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
    check(a.native&&a.native->state()==FixedVhdState::retired,"known native retirement");
    await_callback_drain(std::forward<DrainObserver>(report));
    check(a.instance&&DokanRemoveMountPoint(a.directory.c_str()),"normal exact outer unmount");
    check(DokanWaitForFileSystemClosed(a.instance,30000)==WAIT_OBJECT_0&&!running(),
          "known outer retirement");
    DokanCloseHandle(a.instance);a.instance=nullptr;
    const auto census=a.callback.observe_open_audit([](std::size_t,const DokanFixedCarrier::OpenTrace&){});
    const auto c=a.callback.counters();
    check(!census.limit&&census.complete==census.reserved,"complete bounded create census");
    check(c.mounted&&c.unmounted&&!c.lifecycle_fault&&a.callback.active_contexts()==0&&
          c.cleanup==c.close,"known callback lifetime");
    for(const auto& t:a.callback.trace()){
      if(t.operation=='W'&&t.status==STATUS_SUCCESS){
        const auto limit=a.carrier->data_bytes();
        check(t.offset>=0&&t.transferred==t.requested&&
              static_cast<std::uint64_t>(t.offset)<=limit&&t.requested<=limit-static_cast<std::uint64_t>(t.offset),
              "actual admitted write geometry");
        if(t.requested)check((static_cast<std::uint64_t>(t.offset)+t.requested-1)/kNativeExtentBytes-
            static_cast<std::uint64_t>(t.offset)/kNativeExtentBytes+1<=kNativeMaxDirtyExtents,
            "actual dirty extent admission");
      }
    }
    a.state=FixedCarrierLocalState::provider_retired;
  }

  FixedCarrierReceipt seal_healthy(){
    expect(FixedCarrierLocalState::provider_retired);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
    check(a.role!=FixedCarrierLocalRole::fault&&!a.carrier->fenced()&&
          a.callback.counters().failed_flush==0,"healthy carrier seal");
    const auto receipt=a.carrier->close();
    check(receipt.inode==a.accepted.inode&&receipt.sequence>=a.accepted.sequence&&
          receipt.generation>=a.accepted.generation,"exact retired carrier receipt");
    a.parent->retire();
    a.state=FixedCarrierLocalState::healthy_sealed;
    return receipt;
  }

  // Only for the existing deliberate named-barrier fault arm. The accepted
  // source identity was admitted by resume_retired_healthy in this owner;
  // no externally substituted checkpoint or successful close is invented.
  FixedCarrierBinding seal_fault_checkpoint(){
    expect(FixedCarrierLocalState::provider_retired);
    auto& a=*attempt_;
    a.state=FixedCarrierLocalState::unknown;
    const auto c=a.callback.counters();
    check(a.role==FixedCarrierLocalRole::fault&&a.carrier->fenced()&&!a.instance&&c.mounted&&c.unmounted&&
          !c.lifecycle_fault&&c.failed_flush==1&&a.callback.active_contexts()==0&&c.cleanup==c.close,
          "known retired fault authority");
    auto accepted=a.accepted;
    bool failed=false,wrote=false;
    for(const auto& t:a.callback.trace()){
      if(t.operation!='W'&&t.operation!='F')continue;
      if(t.status!=STATUS_SUCCESS){
        check(t.operation=='F'&&!failed&&t.status==STATUS_IO_DEVICE_ERROR&&t.sequence==0&&t.generation==0,
              "only the intended failed named barrier");
        failed=true;continue;
      }
      check(!failed&&t.sequence>=accepted.sequence&&t.generation>=accepted.generation&&
            t.transferred==t.requested,"ordered exact prior carrier receipt");
      if(t.operation=='W'&&t.requested)wrote=true;
      accepted.sequence=t.sequence;accepted.generation=t.generation;
    }
    check(failed&&wrote&&accepted.sequence>a.accepted.sequence&&accepted.generation>a.accepted.generation,
          "prior successful patch checkpoint before failed barrier");
    a.parent->retire();
    a.state=FixedCarrierLocalState::fault_sealed;
    return accepted;
  }

 private:
  // This is a private ordinary caller-owned stage, not a generic path
  // acceptance interface. Reject mapped/network roots and reparse
  // ancestors, and hold the exact canonical parent without delete sharing
  // throughout provider/native lifetime. No claim against a hostile
  // concurrent administrator or a surviving external writable mapping.
  class ParentAuthority final {
   public:
    explicit ParentAuthority(const std::filesystem::path& directory):parent_(directory.parent_path()){
      verify_path(directory);
      const auto h=CreateFileW(parent_.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
          OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
      check(h&&h!=INVALID_HANDLE_VALUE,"exact bridge parent handle");
      handle_=h;
      try{
        stamp_=stamp();
        verify(directory);
      }catch(...){
        CloseHandle(std::exchange(handle_,INVALID_HANDLE_VALUE));
        throw;
      }
    }
    ParentAuthority(const ParentAuthority&)=delete;
    ParentAuthority& operator=(const ParentAuthority&)=delete;
    ~ParentAuthority(){
      // Only pre-provider failure may reach this fallback. The retained
      // unknown provider Attempt is not destroyed; known seals retire()
      // explicitly. No close retry and no parent deletion.
      if(handle_&&handle_!=INVALID_HANDLE_VALUE)(void)CloseHandle(handle_);
    }
    void verify(const std::filesystem::path& directory)const {
      check(directory.parent_path()==parent_,"same exact bridge parent path");
      verify_path(directory);
      const auto current=stamp();
      check(current.VolumeSerialNumber==stamp_.VolumeSerialNumber&&
            std::memcmp(&current.FileId,&stamp_.FileId,sizeof(current.FileId))==0,"same exact bridge parent identity");
    }
    void retire(){
      check(handle_&&handle_!=INVALID_HANDLE_VALUE,"known bridge parent handle");
      const auto h=std::exchange(handle_,INVALID_HANDLE_VALUE);
      check(CloseHandle(h)!=FALSE,"known bridge parent retirement");
    }
   private:
    static void verify_path(const std::filesystem::path& directory){
      const auto root=directory.root_path();
      const auto root_text=root.native();
      check(root_text.size()==3&&root_text[1]==L':'&&root_text[2]==L'\\'&&
            GetDriveTypeW(root.c_str())==DRIVE_FIXED,"exact bridge local fixed root");
      for(const auto& component:directory.relative_path()){
        const auto text=component.native();
        check(!text.empty()&&text.size()<=255&&text!=L"."&&text!=L".."&&
              text.back()!=L'.'&&text.back()!=L' '&&
              std::ranges::all_of(text,[](wchar_t c){
                return c>=32&&c!=L':'&&c!=L'*'&&c!=L'?'&&c!=L'"'&&c!=L'<'&&c!=L'>'&&c!=L'|';
              }),"exact bridge ordinary path component");
      }
      auto ancestor=directory.parent_path();
      bool reached=false;
      for(unsigned depth=0;depth<32;++depth){
        const auto attributes=GetFileAttributesW(ancestor.c_str());
        check(attributes!=INVALID_FILE_ATTRIBUTES&&(attributes&FILE_ATTRIBUTE_DIRECTORY)&&
              !(attributes&FILE_ATTRIBUTE_REPARSE_POINT),"exact bridge ordinary parent ancestors");
        if(ancestor==root){reached=true;break;}
        const auto previous=ancestor;
        ancestor=ancestor.parent_path();
        check(!ancestor.empty()&&ancestor!=previous,"exact bridge ancestor path");
      }
      check(reached,"bounded bridge parent depth");
      SetLastError(ERROR_SUCCESS);
      const auto attributes=GetFileAttributesW(directory.c_str());
      const auto error=attributes==INVALID_FILE_ATTRIBUTES?GetLastError():ERROR_SUCCESS;
      check(attributes==INVALID_FILE_ATTRIBUTES&&error==ERROR_FILE_NOT_FOUND,"fresh bridge leaf required");
    }
    FILE_ID_INFO stamp()const {
      check(handle_&&handle_!=INVALID_HANDLE_VALUE,"known bridge parent handle");
      std::array<wchar_t,1024> final{};
      FILE_ATTRIBUTE_TAG_INFO attributes{};
      FILE_ID_INFO identity{};
      const auto size=GetFinalPathNameByHandleW(handle_,final.data(),static_cast<DWORD>(final.size()),
          FILE_NAME_OPENED|VOLUME_NAME_DOS);
      const auto expected=L"\\\\?\\"+parent_.native();
      check(size>0&&size<final.size()&&equal_path(std::wstring_view(final.data(),size),expected)&&
            GetFileType(handle_)==FILE_TYPE_DISK&&
            GetFileInformationByHandleEx(handle_,FileAttributeTagInfo,&attributes,static_cast<DWORD>(sizeof(attributes)))&&
            (attributes.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&
            !(attributes.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
            GetFileInformationByHandleEx(handle_,FileIdInfo,&identity,static_cast<DWORD>(sizeof(identity)))&&
            !std::ranges::all_of(identity.FileId.Identifier,[](BYTE value){return value==0;}),
            "exact held ordinary bridge parent");
      return identity;
    }
    const std::filesystem::path parent_;
    HANDLE handle_=INVALID_HANDLE_VALUE;
    FILE_ID_INFO stamp_{};
  };

  struct Attempt {
    Attempt(std::unique_ptr<ParentAuthority> authority,std::shared_ptr<StoreByteIo> io,
            std::shared_ptr<FixedCarrierFlushObservation> observe,
            FixedCarrierBinding binding,PagedStoreLimits limits,StoreCompressionOptions encoding,
            std::filesystem::path mount,FixedCarrierLocalRole mount_role,
            FixedCarrierLocalRoot admitted_root,bool explicit_selection)
        :parent(std::move(authority)),backing(std::move(io)),observation(std::move(observe)),
         accepted(binding),directory(std::move(mount)),
         role(mount_role),read_only(fixed_carrier_local_read_only(role)),
         root(admitted_root),explicit_root(explicit_selection),
         carrier(FixedFileCarrier::resume_retired_healthy(backing,"carrier.vhd",accepted,limits,encoding)),
         callback(*carrier,directory.native(),*observation,read_only),
         options(callback.options()),operations(callback.operations()){}
    // No address may change after the callback/options are published.
    const std::unique_ptr<ParentAuthority> parent;
    const std::shared_ptr<StoreByteIo> backing;
    const std::shared_ptr<FixedCarrierFlushObservation> observation;
    const FixedCarrierBinding accepted;
    const std::filesystem::path directory;
    const FixedCarrierLocalRole role;
    const bool read_only;
    const FixedCarrierLocalRoot root;
    const bool explicit_root;
    const std::unique_ptr<FixedFileCarrier> carrier;
    DokanFixedCarrier callback;
    DOKAN_OPTIONS options;
    DOKAN_OPERATIONS operations;
    DOKAN_HANDLE instance=nullptr;
    std::unique_ptr<FixedVhdConnection> native;
    HANDLE metadata_handle=INVALID_HANDLE_VALUE; // only retained on uncertain single close
    std::wstring bound_volume;
    std::array<wchar_t,1024> letter_target{};
    DWORD letter_target_chars=0;
    FixedCarrierLocalLetter letter=FixedCarrierLocalLetter::unused;
    FixedCarrierLocalState state=FixedCarrierLocalState::fresh;
    bool provider_attempted=false;
  };

  template<class Backing>
  static std::unique_ptr<Attempt> admit(std::shared_ptr<Backing> backing,FixedCarrierBinding binding,
         PagedStoreLimits limits,StoreCompressionOptions encoding,std::filesystem::path directory,
         FixedCarrierLocalRole role,const FixedCarrierLocalRoot* selected=nullptr,
         const std::filesystem::path* backing_path=nullptr){
    const auto name=fixed_carrier_local_directory(role);
    const auto text=directory.native();
    check(backing&&!name.empty()&&text.size()>3&&text.size()<511&&
          ((text[0]>=L'A'&&text[0]<=L'Z')||(text[0]>=L'a'&&text[0]<=L'z'))&&text[1]==L':'&&text[2]==L'\\'&&
          text.find(L'\0')==std::wstring::npos&&directory.is_absolute()&&
          directory.lexically_normal()==directory&&directory.filename().native()==name,
          "exact owned bridge directory role");
    const auto root=selected?*selected:FixedCarrierLocalRoot::fixture();
    if(selected){
      check(role==FixedCarrierLocalRole::rw&&backing_path&&backing_path->is_absolute()&&
          backing_path->lexically_normal()==*backing_path&&
          root.distinct_path(backing_path->native())&&root.distinct_path(directory.native())&&
          GetDriveTypeW(backing_path->root_path().c_str())==DRIVE_FIXED&&
          letter_absence(root,"admission-preflight").exact,"admissible unused selected local root");
    }
    auto parent=std::make_unique<ParentAuthority>(directory);
    auto io=std::static_pointer_cast<StoreByteIo>(backing);
    auto observe=std::static_pointer_cast<FixedCarrierFlushObservation>(std::move(backing));
    return std::make_unique<Attempt>(std::move(parent),std::move(io),std::move(observe),binding,limits,encoding,
                                     std::move(directory),role,root,selected!=nullptr);
  }
  static void check(bool accepted,const char* message){
    if(!accepted)throw std::runtime_error(message);
  }
  void expect(FixedCarrierLocalState expected){
    if(attempt_->state!=expected){
      attempt_->state=FixedCarrierLocalState::unknown;
      throw std::logic_error("fixed carrier bridge state");
    }
  }
  bool running()const noexcept{
    return attempt_->instance&&DokanIsFileSystemRunning(attempt_->instance);
  }
  static bool equal_path(std::wstring_view a,std::wstring_view b) noexcept {
    return CompareStringOrdinal(a.data(),static_cast<int>(a.size()),b.data(),
                                static_cast<int>(b.size()),TRUE)==CSTR_EQUAL;
  }
  static FixedCarrierLocalLetterObservation letter_absence(const FixedCarrierLocalRoot& root,
                                                            const char* operation)noexcept {
    FixedCarrierLocalLetterObservation result{};
    result.operation=operation;
    std::array<wchar_t,1024> device{};
    SetLastError(ERROR_SUCCESS);
    result.dos_chars=QueryDosDeviceW(root.dos(),device.data(),static_cast<DWORD>(device.size()));
    result.dos_error=result.dos_chars?ERROR_SUCCESS:GetLastError();
    std::array<wchar_t,128> volume{};
    SetLastError(ERROR_SUCCESS);
    result.volume_named=GetVolumeNameForVolumeMountPointW(root.root(),volume.data(),static_cast<DWORD>(volume.size()))!=FALSE;
    result.volume_error=result.volume_named?ERROR_SUCCESS:GetLastError();
    result.drive=GetDriveTypeW(root.root());
    result.exact=!result.dos_chars&&result.dos_error==ERROR_FILE_NOT_FOUND&&!result.volume_named&&
           (result.volume_error==ERROR_FILE_NOT_FOUND||result.volume_error==ERROR_PATH_NOT_FOUND)&&
           result.drive==DRIVE_NO_ROOT_DIR;
    return result;
  }
  FixedCarrierLocalLetterObservation letter_current(const char* operation,
      std::array<wchar_t,1024>& target,DWORD& chars)const noexcept {
    FixedCarrierLocalLetterObservation result{};
    result.operation=operation;
    const auto& expected=attempt_->bound_volume;
    std::array<wchar_t,128> volume{};
    if(expected.empty()||expected.size()>=volume.size())return result;
    result.drive=GetDriveTypeW(attempt_->root.root());
    result.volume_named=GetVolumeNameForVolumeMountPointW(attempt_->root.root(),volume.data(),
        static_cast<DWORD>(volume.size()))!=FALSE;
    result.volume_error=result.volume_named?ERROR_SUCCESS:GetLastError();
    const auto end=std::find(volume.begin(),volume.end(),L'\0');
    result.volume_exact=result.volume_named&&end!=volume.end()&&equal_path(expected,
       std::wstring_view(volume.data(),static_cast<std::size_t>(end-volume.begin())));
    chars=QueryDosDeviceW(attempt_->root.dos(),target.data(),static_cast<DWORD>(target.size()));
    result.dos_chars=chars;
    result.dos_error=chars?ERROR_SUCCESS:GetLastError();
    if(chars>=3&&chars<=target.size()){
      const auto first=std::find(target.begin(),target.begin()+chars,L'\0');
      // Exactly one nonempty DOS target followed by the terminating empty
      // entry. No extra previous mapping, device selection or raw-disk open.
      result.sole_target=first!=target.begin()&&first==target.begin()+chars-2&&target[chars-1]==L'\0';
    }
    result.exact=result.drive==DRIVE_FIXED&&result.volume_exact&&result.sole_target;
    return result;
  }
  FixedCarrierLocalVolumeObservation observe_volume(unsigned attempt)const {
    const auto& a=*attempt_;
    const auto root=a.directory.native()+L"\\";
    check(attempt>0&&attempt<=20&&root.size()<512,"carrier metadata path bound");
    FixedCarrierLocalVolumeObservation result{};
    result.attempt=attempt;
    std::array<wchar_t,512> observed{};
    result.path_ok=GetVolumePathNameW(root.c_str(),observed.data(),static_cast<DWORD>(observed.size()))!=FALSE;
    result.path_error=result.path_ok?ERROR_SUCCESS:GetLastError();
    const auto path_end=std::find(observed.begin(),observed.end(),L'\0');
    result.root_exact=result.path_ok&&path_end!=observed.end()&&equal_path(root,
       std::wstring_view(observed.data(),static_cast<std::size_t>(path_end-observed.begin())));
    std::array<wchar_t,MAX_PATH+1> filesystem{};
    DWORD maximum=0,flags=0;
    result.info_ok=GetVolumeInformationW(root.c_str(),nullptr,0,nullptr,&maximum,&flags,
          filesystem.data(),static_cast<DWORD>(filesystem.size()))!=FALSE;
    result.info_error=result.info_ok?ERROR_SUCCESS:GetLastError();
    const auto fs_end=std::find(filesystem.begin(),filesystem.end(),L'\0');
    const auto fs_name=std::wstring_view(filesystem.data(),static_cast<std::size_t>(fs_end-filesystem.begin()));
    result.filesystem=!result.info_ok||fs_end==filesystem.end()?"UNASSESSED":
        equal_path(fs_name,L"FlitzCarrier")?"FLITZ_CARRIER":
        equal_path(fs_name,L"NTFS")?"NTFS":equal_path(fs_name,L"ReFS")?"REFS":"OTHER";
    result.drive=GetDriveTypeW(root.c_str());
    result.ready=result.root_exact&&result.info_ok&&fs_end!=filesystem.end()&&equal_path(fs_name,L"FlitzCarrier")&&
        fixed_carrier_local_volume_flags_match(flags,a.read_only)&&maximum==255&&result.drive==DRIVE_FIXED;
    result.flags=result.info_ok?flags:0;
    result.expected_flags=fixed_carrier_local_volume_flags(a.read_only);
    result.maximum=result.info_ok?maximum:0;
    return result;
  }

  FixedCarrierLocalLowerObservation observe_lower_native(){
    auto& a=*attempt_;
    FixedCarrierLocalLowerObservation r{};
    const auto volume=observe_volume(1);
    r.drive=volume.drive;r.volume_flags=volume.flags;r.expected_flags=volume.expected_flags;
    r.root_exact=volume.root_exact;r.volume_observed=volume.info_ok;
    r.carrier_filesystem=std::string_view(volume.filesystem)=="FLITZ_CARRIER";
    r.role_flags_exact=r.volume_observed&&fixed_carrier_local_volume_flags_match(r.volume_flags,a.read_only);
    if(!r.root_exact||!r.volume_observed||!r.carrier_filesystem||!r.role_flags_exact||volume.maximum!=255||
       r.drive!=DRIVE_FIXED||(r.volume_flags&FILE_VOLUME_IS_COMPRESSED))
      return r;
    const auto path=file();
    constexpr DWORD forbidden=FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|
                              FILE_ATTRIBUTE_COMPRESSED|FILE_ATTRIBUTE_ENCRYPTED;
    r.expected_attributes=a.read_only?FILE_ATTRIBUTE_READONLY:FILE_ATTRIBUTE_NORMAL;
    // The stock GetFileAttributesW path probe was observed to request
    // FILE_OPEN_REPARSE_POINT, which this exact adapter deliberately denies.
    // Its owned namespace has only one ordinary carrier file, no reparse
    // or links. Observe attributes and identity on the same single admitted
    // attributes-only handle. Do not broaden options, access, sharing, or
    // retry with another path if this held observation cannot be completed.
    r.open_attempted=true;
    const auto h=CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    r.handle_opened=h&&h!=INVALID_HANDLE_VALUE;
    r.open_error=r.handle_opened?ERROR_SUCCESS:GetLastError();
    if(!r.handle_opened)return r;
    a.metadata_handle=h;
    BY_HANDLE_FILE_INFORMATION info{};
    const auto observed=GetFileInformationByHandle(h,&info)!=FALSE;
    r.identity_error=observed?ERROR_SUCCESS:GetLastError();
    r.attributes_observed=observed;
    r.attributes=observed?info.dwFileAttributes:0;
    r.attributes_exact=observed&&!(r.attributes&forbidden)&&r.attributes==r.expected_attributes;
    r.file_type=GetFileType(h);
    const auto length=(static_cast<std::uint64_t>(info.nFileSizeHigh)<<32U)|info.nFileSizeLow;
    r.identity_exact=r.attributes_exact&&r.file_type==FILE_TYPE_DISK&&
        info.dwVolumeSerialNumber==0x46534c54U&&info.nFileIndexHigh==0&&info.nFileIndexLow==2&&
        info.nNumberOfLinks==1&&length==a.carrier->size();
    r.handle_retired=CloseHandle(h)!=FALSE;
    r.close_error=r.handle_retired?ERROR_SUCCESS:GetLastError();
    if(r.handle_retired)a.metadata_handle=INVALID_HANDLE_VALUE;
    r.admitted=r.identity_exact&&r.handle_retired;
    return r;
  }

  template<class DrainObserver>
  void await_callback_drain(DrainObserver&& observer){
    auto& a=*attempt_;
    check(a.instance!=nullptr,"known mount handle for retirement");
    using State=DokanFixedCarrier::DrainState;
    const auto start=std::chrono::steady_clock::now(),until=start+std::chrono::seconds(30);
    FixedCarrierLocalDrainObservation result{};
    const auto report=[&](const char* status,const char* cause){
      result.result=status;result.cause=cause;
      result.elapsed_ms=std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now()-start).count();
      observer(result);
    };
    const auto retirement_unknown=[&](const char* cause){
      report("HOLD",cause);
      throw std::runtime_error("fixed carrier callback retirement unknown");
    };
    while(result.attempts<601){
      if(std::chrono::steady_clock::now()>=until)retirement_unknown("deadline");
      if(!running())retirement_unknown("provider-not-running");
      ++result.attempts;
      result.snapshot=a.callback.begin_or_poll_retirement();
      if(result.attempts==1)report("OBSERVED","initial");
      if(result.snapshot.state==State::refused)retirement_unknown("lifecycle");
      if(std::chrono::steady_clock::now()>=until)retirement_unknown("deadline");
      if(result.snapshot.state==State::complete){
        if(!running())retirement_unknown("provider-not-running");
        report("PASS","all-contexts-closed");
        return;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    retirement_unknown("attempt-limit");
  }

  std::unique_ptr<Attempt> attempt_;
};

} // namespace flitzfs::detail
