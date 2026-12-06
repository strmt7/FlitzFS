#include "winfsp_native.hpp"
#include "../native_capture.hpp"
#include "../native_lz4_decode_wire.hpp"
#include "memory_volume_factory.hpp"
#include "../native_maintenance_source.hpp"
#include "../native_volume_file_reclaimer.hpp"
#include "../indexed_names.hpp"
#include "../store_file.hpp"
#include "../store_codec.hpp"
#include "native_cleanup.hpp"
#include "native_amd_write_policy.hpp"
#include "native_close.hpp"
#include "native_windows_boundary.hpp"
#include "flitzfs/directory_order.hpp"
#include "flitzfs/gpu_lz4_verify.hpp"
#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/optimization_state.hpp"
#include <sddl.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
namespace flitzfs {
namespace {
constexpr auto legacy_file_info=NativeFileInfoAllocation::native_reserved_cache;
constexpr auto indexed_file_info=NativeFileInfoAllocation::indexed_reserved_cache;
constexpr auto indexed_transaction_scratch=8ULL*kStoreMaxTransactionBytes;
class LockedSealScratch final:public detail::NativeSealScratch {
 public:
  LockedSealScratch(std::uint64_t bytes,StoreIoContract storage):
      domain_(MemoryVolumeDomain::create(bytes)),store_(domain_.create_store(bytes,storage.write_failure_unit_bytes)) {
    // Verify commit and locking admission before charging a persistent attempt.
    store_->admit_write(kStoreCommitUnit);
  }
  const std::shared_ptr<StoreByteIo>& store() const noexcept override {return store_;}
  bool retire_step() override {return domain_.retire_store(store_)==MemoryStoreRetirement::released;}
 private:
  MemoryVolumeDomain domain_;
  std::shared_ptr<StoreByteIo> store_;
};
std::unique_ptr<detail::NativeSealScratch> try_locked_seal_scratch(std::uint64_t bytes,StoreIoContract storage) noexcept {
  try {
    if(bytes>usable_memory_volume_headroom(observe_memory_volume_headroom()))return {};
    return std::make_unique<LockedSealScratch>(bytes,storage);
  }catch(const std::exception&){return {};}
}
std::uint64_t paired_seal_memory_allowance(const NativeMaintenanceObservation& observed) noexcept {
  if(!MemoryVolumeDomain::lease_available())return 0;
  const auto allowance=detail::maintenance_memory_allowance(observed,NativeMaintenancePolicy{});
  if(!allowance || *allowance<=indexed_transaction_scratch)return 0;
  try {
    const auto usable=usable_memory_volume_headroom({observed.physical_total,
        observed.physical_available,observed.commit_limit,observed.commit_available});
    return (std::min)(*allowance-indexed_transaction_scratch,usable);
  }catch(const std::exception&){return 0;}
}
NativeFileInfoAllocation file_info_policy(NativeImageKind kind) noexcept {
  return kind==NativeImageKind::indexed_paged?indexed_file_info:legacy_file_info;
}
bool sdk_hint(UINT64& hint) noexcept{
  const auto* context=FspFileSystemGetOperationContext();
  if(!context||!context->Request||context->Request->Kind!=FspFsctlTransactWriteKind)return false;
  hint=context->Request->Hint;return true; // opaque, including all 64 bits
}
void sdk_response(FSP_FILE_SYSTEM* fs,FSP_FSCTL_TRANSACT_RSP& response) noexcept{
  FspFileSystemSendResponse(fs,&response);
}
struct Handle {HANDLE value=nullptr;~Handle(){if(value)CloseHandle(value);}};
struct Local {void* value=nullptr;~Local(){if(value)LocalFree(value);}};
// Owns the SAME new-file backend and its lease/barriers. The smaller cap never
// replaces its free-space/memory/identity admission or physical-failure contract.
class CappedFile final:public StoreByteIo {
 public:
  CappedFile(std::shared_ptr<StoreByteIo> file,std::uint64_t cap):file_(std::move(file)),cap_(cap){}
  std::uint64_t extent() const override {
    const auto n=file_->extent();if(n>cap_)throw std::runtime_error("native image exceeded history cap");return n;
  }
  StoreIoContract contract() const noexcept override{return file_->contract();}
  void admit_write(std::uint64_t projected) override {
    if(projected>cap_)throw std::runtime_error("native image history cap");
    file_->admit_write(projected);
  }
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
    bounds(at,out.size());file_->read_exact(at,out);
  }
  void write_exact(std::uint64_t at,std::span<const std::byte> in) override {
    bounds(at,in.size());file_->write_exact(at,in);
  }
  void flush() override{file_->flush();}
 private:
  void bounds(std::uint64_t at,std::size_t n) const {
    if(at>cap_||n>cap_-at)throw std::runtime_error("native image bounded range");
  }
  std::shared_ptr<StoreByteIo> file_;std::uint64_t cap_;
};
DWORD descriptor_bytes(PSECURITY_DESCRIPTOR value) {
  SECURITY_DESCRIPTOR_CONTROL control=0;DWORD revision=0;
  if(!value||!IsValidSecurityDescriptor(value)||!GetSecurityDescriptorControl(value,&control,&revision)||
      !(control&SE_SELF_RELATIVE))throw NativeFsError(NativeFsErrorCode::invalid_operation,"invalid relative Windows descriptor");
  const auto bytes=GetSecurityDescriptorLength(value);
  if(!bytes||bytes>kNativeMaxSecurityBytes||bytes>FSP_FSCTL_TRANSACT_RSP_BUFFER_SIZEMAX)
    throw NativeFsError(NativeFsErrorCode::limit,"descriptor transport budget");
  return bytes;
}
std::vector<std::byte> descriptor(PSECURITY_DESCRIPTOR value) {
  const auto bytes=descriptor_bytes(value);
  const auto* start=reinterpret_cast<const std::byte*>(value);return {start,start+bytes};
}
std::vector<std::byte> owner_security() {
  Handle token;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token.value))throw std::runtime_error("owner token");
  DWORD bytes=0;GetTokenInformation(token.value,TokenUser,nullptr,0,&bytes);
  if(GetLastError()!=ERROR_INSUFFICIENT_BUFFER||!bytes||bytes>16384)throw std::runtime_error("owner token bounds");
  std::vector<std::byte> data(bytes);
  if(!GetTokenInformation(token.value,TokenUser,data.data(),bytes,&bytes))throw std::runtime_error("owner token read");
  LPWSTR text=nullptr;
  if(!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(data.data())->User.Sid,&text))throw std::runtime_error("owner SID");
  Local sid{text};const std::wstring identity(text);
  const auto sddl=L"O:"+identity+L"G:"+identity+L"D:P(A;OICI;FA;;;"+identity+L")";
  Local result;
  if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(),SDDL_REVISION_1,&result.value,&bytes))
    throw std::runtime_error("owner descriptor");
  return descriptor(result.value);
}
void admit_windows_inode(const NativeInodeAllocationInfo& state,
    const std::optional<NativeSecurityDescriptor>& security,NativeFileInfoAllocation mode,UINT64& created) {
  FSP_FSCTL_FILE_INFO info{};
  if(!encode_native_file_info(state,mode,info))
    throw NativeFsError(NativeFsErrorCode::invalid_operation,"unqualified restart FileInfo/reservation");
  if(!security)throw NativeFsError(NativeFsErrorCode::invalid_operation,"missing restart descriptor");
  (void)descriptor_bytes(const_cast<std::byte*>(security->data()));
  if(state.info.inode==1) {
    if(!info.CreationTime)throw NativeFsError(NativeFsErrorCode::invalid_operation,"missing original volume creation time");
    created=info.CreationTime;
  }
}
UINT64 admit_windows_snapshot(const NativeFilesystemSnapshot& view) {
  if(view.needs_session_recovery())
    throw std::runtime_error("restart requires resolved old-session state");
  const auto mode=file_info_policy(view.image_storage().kind);
  UINT64 created=0;
  const auto inspect=[&](auto&& self,std::uint64_t inode,unsigned depth)->void {
    if(depth>16)throw std::runtime_error("restart namespace depth");
    const auto state=view.allocation_info(inode);
    admit_windows_inode(state,view.security_descriptor(inode),mode,created);
    if(!state.info.directory)return;
    std::optional<NativeDirectoryCursor> cursor;
    do {
      const auto page=view.list_inode_page(inode,cursor.value_or(NativeDirectoryCursor{}),64);
      for(const auto& child:page.entries)self(self,child.inode,depth+1);
      cursor=page.next;
    }while(cursor);
  };
  inspect(inspect,1,0);
  return created;
}
std::wstring_view bounded(PCWSTR value,std::size_t maximum=241) {
  if(!value)throw NativeFsError(NativeFsErrorCode::invalid_path,"null Windows name");
  for(std::size_t i=0;i<=maximum;++i)if(!value[i])return {value,i};
  throw NativeFsError(NativeFsErrorCode::invalid_path,"Windows name bounds");
}
static_assert(detail::kIndexedPathUnits+2<=FSP_FSCTL_TRANSACT_PATH_SIZEMAX/sizeof(wchar_t));
std::string indexed_utf8(std::wstring_view text) {
  if(text.empty())return {};
  std::string result(text.size()*3,'\0');
  const auto bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),
      result.data(),static_cast<int>(result.size()),nullptr,nullptr);
  if(!bytes)throw NativeFsError(NativeFsErrorCode::invalid_path,"invalid UTF-16 name");
  result.resize(static_cast<std::size_t>(bytes));
  return result;
}
std::string path(PCWSTR value,bool indexed) {
  auto text=bounded(value,indexed?detail::kIndexedPathUnits+1:241);
  if(!text.empty()) {
    if(text.front()!=L'\\')throw NativeFsError(NativeFsErrorCode::invalid_path,"root-relative Windows name required");
    text.remove_prefix(1);
  }
  if(indexed) {
    auto result=indexed_utf8(text);
    std::ranges::replace(result,'\\','/');
    return result;
  }
  std::string result;result.reserve(text.size());
  for(auto c:text) {
    if(c<0x20||c>0x7e)throw NativeFsError(NativeFsErrorCode::invalid_path,"native ASCII name profile");
    result.push_back(c==L'\\'?'/':static_cast<char>(c));
  }
  return result;
}
bool indexed_windows_names_match() {
  const auto compare=[](wchar_t left,wchar_t right) {
    const auto order=CompareStringOrdinal(&left,1,&right,1,TRUE);
    if(!order)throw std::runtime_error("Windows ordinal name comparison failed");
    return order;
  };
  std::vector<wchar_t> names;
  names.reserve(0xffff-0x800);
  for(unsigned value=1;value<=0xffff;++value) {
    if(value>=0xd800 && value<=0xdfff)continue;
    const auto original=static_cast<wchar_t>(value);
    const auto canonical=static_cast<wchar_t>(detail::indexed_ordinal_key(value));
    if(original!=canonical && compare(original,canonical)!=CSTR_EQUAL)return false;
    names.push_back(original);
  }
  std::ranges::sort(names,[&](wchar_t left,wchar_t right){return compare(left,right)==CSTR_LESS_THAN;});
  for(std::size_t i=1;i<names.size();++i)
    if(compare(names[i-1],names[i])==CSTR_EQUAL &&
        detail::indexed_ordinal_key(names[i-1])!=detail::indexed_ordinal_key(names[i]))return false;
  // The measured Windows profile compares supplementary casing ordinally.
  return CompareStringOrdinal(L"\U00010400",2,L"\U00010428",2,TRUE)==CSTR_LESS_THAN;
}
UINT32 attributes(UINT32 value,bool directory) {
  value&=~UINT32(FILE_ATTRIBUTE_NORMAL);
  if(value&~kNativeBasicAttributeMask)throw NativeFsError(NativeFsErrorCode::invalid_operation,"unsupported native attributes");
  return (value&~UINT32(FILE_ATTRIBUTE_DIRECTORY))|(directory?FILE_ATTRIBUTE_DIRECTORY:0);
}
NativeWindowsIoOutcome success() noexcept{return {STATUS_SUCCESS,false};}
struct LaterReadWindow {
  std::uint64_t skip_frames,lead_ms;
};
std::optional<LaterReadWindow> later_read_window(const WinFspReadAheadWork& work,
    std::uint64_t history,std::uint64_t minimum,std::uint64_t interval_ms,
    std::uint64_t required_ms,std::uint64_t now_ms) noexcept {
  const auto request=work.bytes/kNativeExtentBytes;
  if(!request || !interval_ms || minimum>history || !work.hint_created_ms || now_ms<work.hint_created_ms)return {};
  const auto maximum=(std::numeric_limits<std::uint64_t>::max)();
  const auto spent=now_ms-work.hint_created_ms;
  if(required_ms>maximum-spent)return {};
  // A partial read can arrive sooner than the next aligned boundary.
  const auto immediate=(std::min)(work.observed_lead_ms,interval_ms);
  const auto required=spent+required_ms;
  if(required<=immediate)return {};
  const auto shifts=1+(required-immediate-1)/interval_ms;
  if(shifts>(history-minimum)/request || shifts>(maximum-immediate)/interval_ms)return {};
  return LaterReadWindow{shifts*request,immediate+shifts*interval_ms};
}
}
void detail::plan_group_read_window(WinFspReadAheadWork& work,WinFspGroupReadWindow window,
    std::uint64_t observed_frames,std::uint64_t available_frames,
    std::uint64_t aligned_group_gap_ms,std::uint64_t now_ms) noexcept {
  const auto maximum=(std::numeric_limits<std::uint64_t>::max)();
  const auto history=(std::min)(observed_frames,(maximum-work.offset)/kNativeExtentBytes);
  const auto limit=(std::min)({history,available_frames,std::uint64_t{window.maximum_frames},
      std::uint64_t{kNativeMaxReadBytes}/kNativeExtentBytes});
  const auto request=work.bytes/kNativeExtentBytes;
  if(!limit || !request)return;
  if(work.has_read_lead(window.required_lead_ms,now_ms)) {
    if(limit>request) {
      work.bytes=static_cast<std::uint32_t>(limit*kNativeExtentBytes);
      work.expanded_group_window=true;
    }
    return;
  }
  const auto minimum=(std::max)(request,window.minimum_frames);
  if(!window.minimum_frames || limit<minimum)return;
  const auto later=later_read_window(work,history,minimum,aligned_group_gap_ms,window.required_lead_ms,now_ms);
  if(!later)return;
  const auto frames=(std::min)(limit,history-later->skip_frames);
  work.offset+=later->skip_frames*kNativeExtentBytes;
  work.bytes=static_cast<std::uint32_t>(frames*kNativeExtentBytes);
  work.observed_lead_ms=later->lead_ms;
  work.expanded_group_window=frames>request;
}

void detail::plan_lz4_read_window(WinFspReadAheadWork& work,WinFspLz4ReadWindow window,
    std::uint64_t observed_frames,std::uint64_t available_frames,
    std::uint64_t aligned_gap_ms,std::uint64_t now_ms) noexcept {
  const auto addressable=((std::numeric_limits<std::uint64_t>::max)()-work.offset)/kNativeExtentBytes;
  const auto history=(std::min)({observed_frames,addressable,std::uint64_t{kNativeMaxReadBytes}/kNativeExtentBytes});
  const auto minimum=window.minimum_frames;
  if(!minimum || !window.required_lead_ms || minimum>history || minimum>available_frames)return;
  const auto maximum=(std::min)({std::uint64_t{(std::max)(minimum,window.maximum_frames)},history,available_frames});
  if(work.has_read_lead(window.required_lead_ms,now_ms)) {
    if(work.bytes/kNativeExtentBytes<maximum) {
      work.lz4_prefix.bytes=work.bytes;
      work.bytes=static_cast<std::uint32_t>(maximum*kNativeExtentBytes);
    }
    return;
  }
  if(!window.allow_later_range || !work.has_read_lead(1,now_ms))return;
  const auto later=later_read_window(work,history,minimum,aligned_gap_ms,window.required_lead_ms,now_ms);
  if(!later)return;
  work.offset+=later->skip_frames*kNativeExtentBytes;
  work.bytes=static_cast<std::uint32_t>((std::min)(maximum,history-later->skip_frames)*kNativeExtentBytes);
  work.observed_lead_ms=later->lead_ms;
  work.later_lz4_range=true;
}

struct WinFspNativeWritable::Impl {
  struct ReadHistory {
    std::uint64_t end=0,completed_ms=0,idle_before_ms=0,group_idle_before_ms=0;
    std::uint32_t bytes=0,consecutive_group_bytes=0,consecutive_aligned_bytes=0;
    std::uint64_t sequential_since=0;
    std::uint64_t group_boundary=0,group_boundary_ms=0,group_interval_ms=0;
  };
  struct Slot {
    std::uintptr_t token=0;
    NativeFileHandle handle;
    bool provisional=false,awaiting_overwrite=false;
    UINT32 security_access=0;
    ReadHistory last_read{};
    std::uint64_t read_revision=0;
  };
  struct ReadAhead {
    std::uintptr_t token=0;
    std::uint64_t offset=0;
    std::uint32_t bytes=0;
    std::uint64_t created_ms=0,observed_lead_ms=0,demand_cost_ns=0;
    bool tiled=false;
    std::uint32_t consecutive_group_bytes=0;
    std::uint64_t aligned_group_gap_ms=0;
    std::uint32_t consecutive_aligned_bytes=0;
    bool overlaps(std::uint64_t start,std::uint32_t length) const noexcept {
      return length && (start<=offset?offset-start<length:start-offset<bytes);
    }
  };
  struct Lz4DemandObservation final:detail::NativeLz4ReadRoute {
    bool verified_input=false;
    std::optional<std::vector<std::byte>> try_ready(const detail::NativeLz4ReadKey&,
        std::span<const std::byte>) noexcept override {
      verified_input=true;
      return {};
    }
    void reject(const detail::NativeLz4ReadKey&) noexcept override {}
  };
  struct PreparedRead {
    ReadAhead target;
    std::unique_ptr<detail::NativeLz4ReadyReads> lz4;
    std::unique_ptr<detail::NativeGroupReadyReads> groups;
    std::pair<StoreIdentity,std::uint64_t> checkpoint;
    bool device_groups=false;
    bool pending() const noexcept{return groups?groups->pending():lz4 && lz4->pending();}
    std::size_t consumed() const noexcept{return groups?groups->consumed():lz4?lz4->consumed():0;}
  };
  struct DemandSample {
    std::uintptr_t token=0;
    std::uint64_t cost_ns=0;
  };
  struct AmdWriteDemand {
    static constexpr auto sizes=kStoreMaxTransactionBytes/kNativeExtentBytes;
    std::array<NativeAmdWriteDemand,sizes> by_size{};
    std::uint64_t sequence=0,source_sequence=0;
    std::size_t latest=0,latest_arrival=0,next_source=0;
    struct Source {
      detail::NativeCommittedWriteRange range;
      NativeAmdCpuWriteSample timing;
    };
    // Calibration history only. No backing pin, handle, payload or allocation
    // on the write path. The shape table supplies its bounded metadata size.
    std::array<Source,sizes> sources{};
    NativeManagedForeground source_storage;
  };
  struct ActivitySignal final:detail::NativeVolumeRangeWake {
    Handle event;
    std::atomic<bool> failed{false};
    void signal() noexcept override {
      if(!SetEvent(event.value))failed.store(true,std::memory_order_release);
    }
  };
  WinFspOriginGuard origin;
  NativeFileSession session;
  std::unique_ptr<detail::NativeLz4ReadyReads> native_lz4_reads;
  bool read_ahead_enabled=false;
  std::atomic<bool> read_ahead_active{false};
  std::optional<ReadAhead> read_ahead;
  std::optional<ReadAhead> read_ahead_sample_target;
  std::optional<DemandSample> recovery_demand_sample;
  bool file_read_ahead_seeded=false;
  PreparedRead prepared_read;
  WinFspGroupReadDelivery group_delivery;
  std::uint64_t read_ahead_hits=0,last_read_ahead_observation=0;
  std::array<Slot,NativeFileSession::max_contexts> slots{};
  std::uintptr_t next_token=1;
  mutable std::mutex control;
  std::atomic<unsigned> foreground{0};
  std::atomic<std::uint64_t> foreground_epoch{0};
  std::atomic<bool> anchor_pending{false};
  std::atomic<bool> offline{false};
  std::atomic<unsigned> stopped{0};
  std::shared_ptr<ActivitySignal> maintenance_event;
  // The service joins before the control lock, session and signal handle retire.
  std::unique_ptr<NativeDeferredWriteService> deferred;
  std::atomic<bool> deferred_installed{false};
  std::unique_ptr<AmdWriteDemand> amd_write_demand;
  std::atomic<bool> amd_write_demand_pending{false},amd_write_arrival_pending{false};
  bool deferred_admission_closed=false;
  std::unique_ptr<NativeGroupMaintenance> groups;
  NativeMaintenancePolicy group_policy;
  MemoryVolumeBacking* memory_backing=nullptr;
  std::optional<detail::VolumeFileProfile> file_profile;
  std::optional<PagedStoreAppendDemand> refused_append_demand;
  bool capture_dense_append_refusals=false;
  struct ReaperCapacity {
    std::pair<StoreIdentity,std::uint64_t> checkpoint;
    PagedStoreAppendDemand demand;
  };
  std::optional<ReaperCapacity> reaper_capacity;
  std::uint64_t last_indexed_observation=0,last_indexed_capture=0;
  std::uint64_t range_retirement_capture=0,packed_tail_retirement_capture=0;
  std::optional<std::uint64_t> refused_private_seal_input;
  bool maintenance_cancelled=false,scrub_yield=false,directory_backfill_yield=false,paired_seal_memory=false;
  std::atomic<bool> callbacks_bound{false};
  StoreIdentity identity{};UINT64 created=0;UINT32 serial=0;
  const NativeFileInfoAllocation info_policy;
  Impl(NativeFileSession s,StoreIdentity id,UINT64 stamp,NativeFileInfoAllocation mode=legacy_file_info)
      :session(std::move(s)),identity(id),created(stamp),info_policy(mode) {
    static_assert(std::is_nothrow_copy_assignable_v<NativeFileHandle>);
    for(std::size_t i=0;i<id.size();++i)serial^=UINT32(std::to_integer<unsigned>(id[i]))<<((i%4)*8);
    if(!serial)serial=1;
  }
  struct ForegroundCall {
    Impl& owner;
    explicit ForegroundCall(Impl& active) noexcept:owner(active) {
      owner.foreground.fetch_add(1,std::memory_order_acq_rel);
      owner.foreground_epoch.fetch_add(1,std::memory_order_release);
      if(owner.anchor_pending.load(std::memory_order_acquire))owner.signal_maintenance();
    }
    ~ForegroundCall(){owner.foreground.fetch_sub(1,std::memory_order_acq_rel);owner.signal_maintenance();}
  };
  void signal_maintenance() noexcept {
    if(maintenance_event)maintenance_event->signal();
  }
  void refresh_amd_write_revisions(const detail::NativeCleanupRevision& cleanup) noexcept {
    if(!amd_write_demand || !cleanup.inode)return;
    for(auto& source:amd_write_demand->sources)
      if(source.range.inode==cleanup.inode && source.range.revision==cleanup.before)
        source.range.revision=cleanup.after;
  }
  void record_amd_write_demand(ULONG length,std::uint64_t elapsed_ns,
      const NativeInodeCommitInfo& written,std::uint64_t offset) noexcept {
    const auto selected=session.managed_foreground();
    if(!selected || !elapsed_ns || amd_write_demand->source_sequence==UINT64_MAX)return;
    auto& demand=*amd_write_demand;
    const auto index=length/kNativeExtentBytes-1;
    auto& band=demand.by_size[index];
    if(band.shape.storage!=*selected) {
      band={};
      band.shape={length,*selected};
    }
    std::move(band.samples.begin()+1,band.samples.end(),band.samples.begin());
    band.samples.back()={elapsed_ns,GetTickCount64()};
    if(demand.source_storage!=*selected) {
      demand.sources={};
      demand.next_source=0;
      demand.source_storage=*selected;
    }
    const auto sequence=++demand.source_sequence;
    if(written.inode && written.modified_sequence && !written.directory && !written.unlinked && !written.delete_pending) {
      demand.sources[demand.next_source]={{sequence,written.inode,written.modified_sequence,offset,length},
          band.samples.back()};
      demand.next_source=(demand.next_source+1)%demand.sources.size();
    }
    demand.latest_arrival=index;
    amd_write_arrival_pending.store(true,std::memory_order_release);
    if(!band.samples.front().elapsed_ns)return;
    band.sequence=++demand.sequence;
    band.source_sequence=sequence;
    demand.latest=index;
    amd_write_demand_pending.store(true,std::memory_order_release);
  }
  void install_deferred_locked(NativeDeferredWriteOptions options) {
    if(!options.hint_query)options.hint_query=sdk_hint;
    if(!options.response_sink)options.response_sink=sdk_response;
    deferred=std::make_unique<NativeDeferredWriteService>(session,control,offline,
        std::move(options),info_policy);
    deferred->bind_activity_event_locked(maintenance_event?maintenance_event->event.value:nullptr);
    deferred_installed.store(true,std::memory_order_release);
  }
  WinFspMaintenanceResult advance_groups(const NativeMaintenanceObservation& observed,std::uint64_t now,
      NativeGroupSearchOpportunity search) {
    using State=WinFspMaintenanceState;
    if(!groups)return {State::unchanged};
    if(!groups->pending())return {State::unchanged,groups->progress()};
    const auto progress=groups->advance(observed,now,search);
    WinFspMaintenanceResult result{State::advanced,progress};
    result.continuation=WinFspMaintenanceContinuation::group;
    result.group_members=groups->active_group_members();
    if(progress.search_window_ready || search.reply)result.search_window=groups->search_window();
    if(progress.search_batch_ready)result.search_batch=groups->search_batch();
    if(!search.replies.empty())result.retained_search=groups->has_retained_search();
    if(progress.phase==NativeMaintenancePhase::failed) {
      if(session.poisoned())offline.store(true,std::memory_order_release);
      groups.reset();
    }
    return result;
  }
  bool capacity_repair_pending() const {
    return session.indexed_capacity_repair_generation() &&
        (memory_backing?memory_backing->compaction_pending(session):session.persistent_reclamation_pending());
  }
  bool cold_compaction_allowed(bool scrub) const {
    return !scrub && !session.directory_backfill_pending() && (!groups || !groups->pending());
  }
  static NativeVolumeReclaimMode file_reclaim_mode(bool allow_cold) noexcept {
    return allow_cold?NativeVolumeReclaimMode::include_cold:NativeVolumeReclaimMode::release_backing;
  }
  std::optional<std::uint64_t> private_seal_candidate(NativeVolumeReclaimMode mode) const {
    if(!paired_seal_memory || mode!=NativeVolumeReclaimMode::include_cold ||
        !MemoryVolumeDomain::lease_available())return {};
    const auto input=session.workload_info().committed_input_bytes;
    if(!input || refused_private_seal_input==input)return {};
    return input;
  }
  bool private_seal_pending(NativeVolumeReclaimMode mode) const {
    if(!private_seal_candidate(mode))return false;
    try {
      const auto available=observe_memory_volume_headroom();
      const NativeMaintenanceObservation observed{.physical_total=available.physical_total,
          .physical_available=available.physical_available,.commit_limit=available.commit_total,
          .commit_available=available.commit_available};
      const auto memory=paired_seal_memory_allowance(observed);
      return memory && session.persistent_reclamation_pending(mode,memory);
    }catch(const std::exception&){return false;}
  }
  struct IndexedAdmission {
    NativeMaintenanceDeferral deferral;
    std::optional<std::uint64_t> memory;
  };
  IndexedAdmission admit_indexed_opportunity(const NativeMaintenanceObservation& observed,std::uint64_t now) {
    using Deferral=NativeMaintenanceDeferral;
    if(!observed.sequence || observed.sequence<=last_indexed_observation)return {Deferral::observation,{}};
    last_indexed_observation=observed.sequence;
    // The owned memory factory admits its storage and group work with the
    // supplied policy. Other adapters configure group admission separately.
    const auto policy=memory_backing?group_policy:NativeMaintenancePolicy{};
    const auto resources=detail::maintenance_resources(observed,now,policy);
    const bool admitted_capture=observed.continued
        ?last_indexed_capture && observed.captured_ms==last_indexed_capture
        :observed.captured_ms>last_indexed_capture;
    if(!resources || !admitted_capture) {
      // The storage owner may take precedence before the group controller
      // receives this new resource observation. Never act on a replay.
      if(!resources && admitted_capture && groups)groups->release_optional_discovery_hints();
      return {Deferral::observation,{}};
    }
    last_indexed_capture=observed.captured_ms;
    const auto memory=resources->memory_allowance;
    if(memory<indexed_transaction_scratch && groups)groups->release_optional_discovery_hints();
    if(observed.foreground_pending)return {Deferral::foreground,memory};
    if(resources->cpu_busy)return {Deferral::cpu,memory};
    return {memory<indexed_transaction_scratch?Deferral::memory:Deferral::none,memory};
  }
  WinFspMaintenanceResult advance_dense_interior_observation(const NativeMaintenanceObservation& observed,
      std::uint64_t now,const NativeDenseInteriorOpportunity& opportunity) {
    using State=WinFspMaintenanceState;
    using Phase=NativeMaintenancePhase;
    using Deferral=NativeMaintenanceDeferral;
    const auto defer=[&](Deferral reason) -> WinFspMaintenanceResult {
      opportunity.scan={};
      return {State::advanced,{Phase::deferred,reason}};
    };
    const auto admission=admit_indexed_opportunity(observed,now);
    if(admission.deferral!=Deferral::none)return defer(admission.deferral);
    if(foreground.load(std::memory_order_acquire))return defer(Deferral::foreground);
    // Charge a conservative allowance for each protected tree node and its
    // candidate vector entry after reserving the existing indexed scratch.
    constexpr std::uint64_t bytes_per_interval=128;
    const auto intervals=(std::min<std::uint64_t>)(opportunity.maximum_intervals,
        (*admission.memory-indexed_transaction_scratch)/bytes_per_interval);
    if(opportunity.maximum_intervals && !intervals)return defer(Deferral::memory);
    try {
      WinFspMaintenanceResult result{State::advanced,{Phase::idle}};
      if(opportunity.maximum_retired_units) {
        using Retirement=NativeDenseInteriorRetirementProgress;
        const auto retired=session.advance_dense_interior_retirement(opportunity.scan,opportunity.maximum_work,
            static_cast<std::size_t>(intervals),opportunity.expected,*opportunity.maximum_retired_units);
        result.dense_interior_retirement=retired;
        if(retired.progress==Retirement::pending)result.progress.phase=Phase::scanning;
        if(retired.progress==Retirement::failed) {
          offline.store(true,std::memory_order_release);
          signal_maintenance();
        }
        return result;
      }
      result.dense_interior_quote=session.advance_dense_interior_reclaim(opportunity.scan,opportunity.maximum_work,
          static_cast<std::size_t>(intervals),opportunity.expected);
      if(result.dense_interior_quote->progress==NativeDenseInteriorProgress::pending)
        result.progress.phase=Phase::scanning;
      return result;
    } catch(const std::bad_alloc&) {
      return defer(Deferral::memory);
    }
  }
  bool current_reaper_refusal() const noexcept {
    return reaper_capacity && session.retirement_pending() &&
        reaper_capacity->checkpoint==session.read_ahead_checkpoint();
  }
  WinFspMaintenanceResult observe_refused_dense_append(const NativeMaintenanceObservation& observed,std::uint64_t now) {
    using State=WinFspMaintenanceState;
    using Phase=NativeMaintenancePhase;
    using Deferral=NativeMaintenanceDeferral;
    const bool reaper=observed.dense_reaper_backlog_inodes!=0;
    if(!capture_dense_append_refusals || observed.dense_refused_append_runs<2)return {State::unavailable};
    if(reaper ? !current_reaper_refusal() : !refused_append_demand)return {State::unchanged};
    const auto admission=admit_indexed_opportunity(observed,now);
    if(admission.deferral!=Deferral::none)return {State::advanced,{Phase::deferred,admission.deferral}};
    if(foreground.load(std::memory_order_acquire))return {State::advanced,{Phase::deferred,Deferral::foreground}};
    const auto runs=observed.dense_refused_append_runs/2;
    const auto demand=reaper?std::optional{reaper_capacity->demand}:std::exchange(refused_append_demand,{});
    WinFspMaintenanceResult result{State::advanced,{Phase::idle}};
    try {
      bool yielded=false;
      const auto append=session.observe_refused_dense_append(*demand,runs,[&] {
        yielded=foreground.load(std::memory_order_acquire)!=0;
        return !yielded;
      });
      if(yielded) {
        if(!reaper)refused_append_demand=demand;
        return {State::advanced,{Phase::deferred,Deferral::foreground}};
      }
      if(append) {
        result.dense_provider_space=append->provider;
        result.dense_refused_append=append->estimate;
      }
      if(reaper && result.dense_refused_append) {
        const auto yield_to_foreground=[&]() noexcept {
          if(!foreground.load(std::memory_order_acquire))return false;
          result.progress.phase=Phase::deferred;
          result.progress.deferral=Deferral::foreground;
          return true;
        };
        result.dense_reaper_backlog=session.retirement_backlog(observed.dense_reaper_backlog_inodes,yield_to_foreground);
      }
    }catch(const std::exception&) {
      // The observation can return without a complete forecast.
    }
    return result;
  }
  WinFspMaintenanceResult advance_payload_scrub(const NativeMaintenanceObservation& observed,std::uint64_t now) {
    using S=PagedPayloadScrubState;
    using Phase=NativeMaintenancePhase;
    using Deferral=NativeMaintenanceDeferral;
    auto progress=groups?groups->progress():NativeMaintenanceProgress{};
    progress.phase=Phase::preparing;
    progress.deferral=admit_indexed_opportunity(observed,now).deferral;
    WinFspMaintenanceResult result{WinFspMaintenanceState::advanced,progress};
    if(progress.deferral!=Deferral::none) {
      result.progress.phase=Phase::deferred;
      return result;
    }
    try {
      const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(2);
      const PagedPayloadScrubBudget budget{static_cast<std::uint32_t>(kStoreMaxObjects),kPagedScrubRecordWorkBytes,
          [&](std::uint32_t examined) noexcept {
            return foreground.load(std::memory_order_acquire) ||
                (examined && std::chrono::steady_clock::now()>=deadline);
          }};
      result.payload_scrub=session.scrub_indexed_payload(native_cleanup_utc(),budget);
    }catch(const std::bad_alloc&) {
      result.progress.phase=Phase::deferred;
      result.progress.deferral=Deferral::memory;
      return result;
    }
    if(!foreground.load(std::memory_order_acquire)) {
      const bool reserved=session.optimization_info().deferred_materialization;
      if(session.checkpoint_indexed_payload_scrub() && reserved)result.deferred_advice=session.optimization_info();
    }else if(result.payload_scrub.state==S::idle) {
      result.progress.phase=Phase::deferred;
      result.progress.deferral=Deferral::foreground;
      return result;
    }
    scrub_yield=true;
    if(result.payload_scrub.state==S::checked)
      result.continuation=WinFspMaintenanceContinuation::payload_scrub;
    else result.progress.phase=Phase::idle;
    return result;
  }
  WinFspMaintenanceResult advance_indexed_maintenance(const NativeMaintenanceObservation& observed,std::uint64_t now,
      bool repair_rotation,bool allow_cold,WinFspMaintenanceContinuation continuation) {
    using State=WinFspMaintenanceState;
    using Phase=NativeMaintenancePhase;
    using Deferral=NativeMaintenanceDeferral;
    const auto defer=[](Deferral reason) {
      return WinFspMaintenanceResult{State::advanced,{Phase::deferred,reason}};
    };
    const bool repair=session.indexed_payload_repair_pending();
    const bool reap=session.retirement_pending();
    const bool discard_catalog=memory_backing && memory_backing->coherence_retirement_pending();
    const auto preparing=[&] {
      return memory_backing?memory_backing->compaction_preparation_pending(session):session.idle_compaction_preparation_pending();
    };
    using Continuation=WinFspMaintenanceContinuation;
    constexpr auto shorten=NativeVolumeReclaimMode::shorten_packed_tail;
    const bool retiring_range=session.inactive_image_retirement_ready();
    const auto retirement_capture=std::exchange(range_retirement_capture,0);
    const auto tail_capture=std::exchange(packed_tail_retirement_capture,0);
    const bool shortening=(!observed.continued || continuation==Continuation::packed_tail_retirement) &&
        session.persistent_reclamation_pending(shorten);
    if(observed.continued) {
      bool same_work=false;
      switch(continuation) {
        case Continuation::range_retirement:
          same_work=retiring_range && retirement_capture==observed.captured_ms && retirement_capture;
          break;
        case Continuation::packed_tail_retirement:
          same_work=shortening && tail_capture==observed.captured_ms && tail_capture;
          break;
        case Continuation::compaction:same_work=preparing();break;
        default:break;
      }
      if(repair || repair_rotation || reap || discard_catalog || !same_work)return defer(Deferral::observation);
    }
    const auto file_mode=shortening?shorten:file_reclaim_mode(allow_cold);
    const bool persistent=shortening || session.persistent_reclamation_pending(file_mode);
    const auto allowance=paired_seal_memory && file_mode==NativeVolumeReclaimMode::include_cold?
        paired_seal_memory_allowance(observed):0;
    const auto private_input=!persistent && allowance && session.persistent_reclamation_pending(file_mode,allowance)?
        private_seal_candidate(file_mode):std::nullopt;
    const bool memory=memory_backing && memory_backing->compaction_pending(session,allow_cold);
    if(!repair && !reap && !discard_catalog && !persistent && !private_input && !memory)return {State::unchanged};
    const auto admission=admit_indexed_opportunity(observed,now);
    if(persistent && paired_seal_memory && admission.memory && !observed.foreground_pending) {
      const auto retained=*admission.memory>=indexed_transaction_scratch?*admission.memory:0;
      if(session.shed_persistent_seal_scratch(retained))return {State::advanced,{Phase::preparing}};
    }
    if(admission.deferral!=Deferral::none)return defer(admission.deferral);
    try {
      if(repair) {
        const auto repaired=session.repair_indexed_payload();
        if(repaired==PagedPayloadRepairProgress::capacity)return defer(Deferral::capacity);
        WinFspMaintenanceResult result{State::advanced,{Phase::idle}};
        result.payload_repaired=repaired==PagedPayloadRepairProgress::repaired;
        return result;
      }
      if(reap) {
        reaper_capacity.reset();
        try {
          if(!session.reclaim_retired_inode())return {State::unchanged};
        }catch(const NativeFsError& error) {
          if(!session.poisoned() && error.code()==NativeFsErrorCode::limit && error.append_demand() &&
              !error.append_shortfall_bytes()) {
            reaper_capacity=ReaperCapacity{session.read_ahead_checkpoint(),*error.append_demand()};
            return defer(Deferral::capacity);
          }
          throw;
        }
        return {State::advanced,{session.retirement_pending()?Phase::publishing:Phase::idle},true};
      }
      if(discard_catalog) {
        memory_backing->advance_coherence_retirement();
        return {State::advanced,{memory_backing->coherence_retirement_pending()?Phase::preparing:Phase::idle}};
      }
      const auto progress=[&]<class Step>(Step step)->WinFspMaintenanceResult {
        switch(step) {
          case Step::idle:return {State::unchanged};
          case Step::copying: {
            WinFspMaintenanceResult result{State::advanced,{Phase::preparing}};
            if(preparing())
              result.continuation=WinFspMaintenanceContinuation::compaction;
            return result;
          }
          case Step::ready:return {State::advanced,{Phase::publishing}};
          case Step::published:return {State::advanced,{Phase::idle},false,true};
          case Step::retiring:return {State::advanced,{Phase::preparing}};
          case Step::pinned:{
            auto waiting=defer(Deferral::other_maintenance);
            waiting.progress.next_opportunity_delay_ms=2000;
            return waiting;
          }
          case Step::failed:return {State::advanced,{Phase::idle},false,false,true};
        }
        return {State::unchanged};
      };
      if(repair_rotation && groups)groups->release_staged_groups();
      if(persistent || private_input) {
        const detail::NativeSealScratchOffer scratch{allowance,allowance?try_locked_seal_scratch:nullptr};
        const auto rebuild=session.idle_compaction_progress();
        std::optional<NativeDenseReclaimAdvice> advice;
        std::optional<NativeDenseProviderSpace> provider_space;
        if(observed.dense_reclaim_query && !observed.continued && !repair_rotation && !shortening && !private_input && !rebuild) {
          advice.emplace();
          try {
            auto query=*observed.dense_reclaim_query;
            if(!query.provider_file_end && query.maximum_run_visits && query.growth_before_release<=query.protected_growth) {
              provider_space=session.observe_dense_provider_space();
              if(provider_space)query.provider_file_end=provider_space->provider_file_end;
            }
            *advice=session.advise_dense_reclaim(query);
          }
          catch(const std::exception&) {} // The ordinary step owns storage fault handling.
        }
        const auto step=session.advance_persistent_reclamation(fresh_volume_identity,file_mode,scratch);
        // A lock refusal with an otherwise funded quote must not keep the
        // controller awake. New input can fund another attempt.
        if(private_input && step==NativeVolumeReclaimProgress::idle && MemoryVolumeDomain::lease_available())
          refused_private_seal_input=private_input;
        auto result=progress(step);
        result.file_reclamation=step;
        result.file_rebuild_entry=rebuild;
        result.dense_reclaim_advice=advice;
        result.dense_provider_space=provider_space;
        if(step==NativeVolumeReclaimProgress::retiring) {
          if(retiring_range && session.inactive_image_retirement_ready()) {
            range_retirement_capture=observed.captured_ms;
            result.continuation=Continuation::range_retirement;
          } else if(session.persistent_reclamation_pending(shorten)) {
            // Settled retirement or relocation can expose a truncate-only
            // step. Recheck it under the remaining budget and foreground guard.
            packed_tail_retirement_capture=observed.captured_ms;
            result.continuation=Continuation::packed_tail_retirement;
          }
        }
        result.sealed_image=result.compacted && session.volume_info().selection.sealed_range.has_value();
        return result;
      }
      if(memory) {
        auto result=progress(memory_backing->advance_compaction(session,allow_cold));
        result.sealed_image=result.compacted && memory_backing->selected_image_sealed();
        return result;
      }
    }catch(...) {
      if(session.poisoned())offline.store(true,std::memory_order_release);
      throw;
    }
    return {State::unchanged};
  }
  WinFspMaintenanceResult advance_deferred_advice(const NativeMaintenanceObservation& observed,std::uint64_t now) {
    using State=WinFspMaintenanceState;
    using Phase=NativeMaintenancePhase;
    using Deferral=NativeMaintenanceDeferral;
    if(foreground.load(std::memory_order_acquire))return {State::busy};
    const auto admission=admit_indexed_opportunity(observed,now);
    if(admission.deferral!=Deferral::none)return {State::advanced,{Phase::deferred,admission.deferral}};
    if(foreground.load(std::memory_order_acquire))return {State::advanced,{Phase::deferred,Deferral::foreground}};
    try {
      (void)session.advance_deferred_advice();
      WinFspMaintenanceResult result{State::advanced,{Phase::idle}};
      result.deferred_advice=session.optimization_info();
      return result;
    }catch(const std::bad_alloc&) {return {State::advanced,{Phase::deferred,Deferral::memory}};}
    catch(...) {
      if(session.poisoned())offline.store(true,std::memory_order_release);
      throw;
    }
  }
  WinFspMaintenanceResult advance_directory_backfill(const NativeMaintenanceObservation& observed,std::uint64_t now) {
    using State=WinFspMaintenanceState;
    using Phase=NativeMaintenancePhase;
    using Deferral=NativeMaintenanceDeferral;
    using Step=NativeDirectoryBackfillStep;
    const auto defer=[](Deferral reason) {
      return WinFspMaintenanceResult{State::advanced,{Phase::deferred,reason}};
    };
    if(foreground.load(std::memory_order_acquire))return {State::busy};
    directory_backfill_yield=true;
    if(const auto refusal=admit_indexed_opportunity(observed,now).deferral;refusal!=Deferral::none)return defer(refusal);
    try {
      switch(session.advance_directory_backfill()) {
        case Step::idle:return {State::unchanged};
        case Step::scanning:return {State::advanced,{Phase::scanning}};
        case Step::published:return {State::advanced,{session.directory_backfill_pending()?Phase::publishing:Phase::idle}};
        case Step::capacity:return defer(Deferral::capacity);
      }
    }catch(const NativeFsError& error) {
      if(session.poisoned())offline.store(true,std::memory_order_release);
      else if(error.code()==NativeFsErrorCode::replica_repair_pending)return defer(Deferral::other_maintenance);
      else if(error.code()==NativeFsErrorCode::limit)return defer(Deferral::memory);
      throw;
    }
    return {State::unchanged};
  }
  template<class F>HostedIdleMaintenanceResult idle(F&& fn) {
    std::unique_lock guard(control,std::try_to_lock);
    if(!guard || foreground.load(std::memory_order_acquire)!=0 || (deferred&&deferred->publication_pending_locked()))
      return {HostedIdleMaintenanceState::busy};
    if(offline.load(std::memory_order_acquire) || stopped.load(std::memory_order_acquire)!=0)
      throw std::runtime_error("mounted session is unavailable for idle maintenance");
    try{return fn();}
    catch(...) {
      if(!session.poisoned())throw;
      try{return {HostedIdleMaintenanceState::recovered,session.recover_volume()};}
      catch(...){offline.store(true,std::memory_order_release);throw;}
    }
  }
  template<class F>NTSTATUS invoke(F&& fn,bool void_call=false) noexcept {
    const ForegroundCall active(*this);
    NativeWindowsIoOutcome result{STATUS_IO_DEVICE_ERROR,true};
    try {
      std::unique_lock guard(control);
      if(deferred)deferred->drain_locked(guard);
      if(offline.load(std::memory_order_acquire))result=win_detail::failure(session,STATUS_IO_DEVICE_ERROR,true);
      else {
        result=win_detail::boundary(session,std::forward<F>(fn));
        if(void_call&&!NT_SUCCESS(result.status))result=win_detail::failure(session,result.status,true);
      }
    }catch(...){result={STATUS_IO_DEVICE_ERROR,true};}
    if(result.offline_required)offline.store(true,std::memory_order_release);
    return result.status;
  }
  template<class F>static NTSTATUS run(FSP_FILE_SYSTEM* fs,F&& fn,bool void_call=false) noexcept {
    if(!fs||!fs->UserContext)return STATUS_INVALID_PARAMETER;
    auto& self=*static_cast<Impl*>(fs->UserContext);
    return self.invoke([&]{return fn(self);},void_call);
  }
  Slot& available() {
    if(next_token==(std::numeric_limits<std::uintptr_t>::max)())throw NativeSessionError(NativeSessionErrorCode::limit,"adapter token budget");
    for(auto& slot:slots)if(!slot.token)return slot;
    throw NativeSessionError(NativeSessionErrorCode::limit,"adapter context budget");
  }
  Slot& resolve(PVOID context) {
    const auto token=reinterpret_cast<std::uintptr_t>(context);
    if(token)for(auto& slot:slots)if(slot.token==token)return slot;
    throw NativeSessionError(NativeSessionErrorCode::invalid_handle,"stale adapter context");
  }
  Slot& adopt(PVOID context) {
    auto& slot=resolve(context);
    if(slot.provisional) {
      session.adopt_prepared(slot.handle);slot.provisional=false;
    }
    return slot;
  }
  void install(Slot& slot,const NativeFileHandle& handle,bool overwrite,UINT32 access) noexcept {
    slot={next_token,handle,true,overwrite,access&(READ_CONTROL|WRITE_DAC|WRITE_OWNER|ACCESS_SYSTEM_SECURITY)};++next_token;
  }
  void invalidate_read_ahead(Slot& slot) noexcept {
    slot.last_read={};
    if(read_ahead && read_ahead->token==slot.token)read_ahead.reset();
    if(read_ahead_sample_target && read_ahead_sample_target->token==slot.token)read_ahead_sample_target.reset();
    if(recovery_demand_sample && recovery_demand_sample->token==slot.token)recovery_demand_sample.reset();
    if(prepared_read.target.token==slot.token)prepared_read={};
  }
  bool read_ahead_pending() const noexcept {
    return read_ahead && (!native_lz4_reads || !native_lz4_reads->pending());
  }
  bool may_prepare_read() const noexcept {
    return !maintenance_cancelled && !session.poisoned() && !offline.load(std::memory_order_acquire) &&
        !stopped.load(std::memory_order_acquire) && !foreground.load(std::memory_order_acquire) &&
        (!deferred || (!deferred->publication_pending_locked() && !deferred->stats_locked().worker_busy));
  }
  bool read_checkpoint_matches(const std::pair<StoreIdentity,std::uint64_t>& captured,bool grouped) const noexcept {
    const auto active=session.read_ahead_checkpoint();
    return captured.second && captured.first==active.first &&
        (active.second==captured.second || (grouped && active.second>captured.second));
  }
  const Slot* current_read_target(const WinFspReadAheadWork& work,bool* demand_served=nullptr) const noexcept {
    if(maintenance_cancelled || !work.token || !work.stream_revision ||
        !read_checkpoint_matches(work.checkpoint,static_cast<bool>(work.groups)))return nullptr;
    const auto slot=std::ranges::find(slots,work.token,&Slot::token);
    if(slot==slots.end() || slot->provisional || slot->awaiting_overwrite || !slot->last_read.bytes)return nullptr;
    if(slot->read_revision==work.stream_revision)return &*slot;
    // A completed CPU read can pass the start of an in-flight group window.
    // Keep the capture only while that stream still needs some of its bytes.
    if(slot->read_revision<=work.stream_revision)return nullptr;
    if(work.groups &&
        slot->last_read.sequential_since<=work.stream_revision) {
      if(work.groups->has_data_after(slot->last_read.end))return &*slot;
      if(demand_served)*demand_served=true;
    } else if(!work.groups && work.sequential_since==slot->last_read.sequential_since) {
      // Independent LZ4 captures pin an exact checkpoint and must arrive
      // before any bytes of their selected range have been read by demand.
      if(work.later_lz4_range && slot->last_read.end<=work.offset)return &*slot;
      if(slot->last_read.end>work.offset && demand_served)*demand_served=true;
    }
    return nullptr;
  }
  std::vector<std::byte> read_with_demand_sample(const Slot& slot,std::uint64_t offset,std::uint32_t length,
      detail::NativeLz4ReadyReads* ready,detail::NativeGroupReadRoute& groups,bool seed_file_cost,
      std::uint64_t& demand_cost) {
    const auto& target=read_ahead_sample_target;
    if(!length || (ready && ready->pending()) || groups.ready)
      return session.read(slot.handle,offset,length,ready,&groups);
    const bool matching=target && target->token==slot.token && (target->bytes==kNativeExtentBytes?
        length<=target->bytes && offset>=target->offset && offset-target->offset<=target->bytes-length:
        offset<=target->offset && target->offset-offset<=length && length-(target->offset-offset)>=target->bytes);
    if(!matching && !seed_file_cost)return session.read(slot.handle,offset,length,ready,&groups);
    if(matching)read_ahead_sample_target.reset();
    Lz4DemandObservation observation;
    const auto start=std::chrono::steady_clock::now();
    auto bytes=session.read(slot.handle,offset,length,&observation,&groups);
    if((observation.verified_input || groups.decoded_tiled) && bytes.size()==length) {
      // Complete demand service includes backing calls and CPU verification.
      const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now()-start).count();
      const auto cost=elapsed>0?static_cast<std::uint64_t>(elapsed):1;
      if(matching)recovery_demand_sample=DemandSample{slot.token,cost};
      else demand_cost=cost;
    }
    return bytes;
  }
  std::vector<std::byte> read_data(Slot& slot,std::uint64_t offset,std::uint32_t length) {
    if(!read_ahead_enabled || maintenance_cancelled)return session.read(slot.handle,offset,length,native_lz4_reads.get());
    if(slot.read_revision==(std::numeric_limits<std::uint64_t>::max)()) {
      invalidate_read_ahead(slot);
      return session.read(slot.handle,offset,length,native_lz4_reads.get());
    }
    ++slot.read_revision;
    const auto previous=std::exchange(slot.last_read,ReadHistory{});
    if(read_ahead && read_ahead->token==slot.token)read_ahead.reset();
    if(prepared_read.pending() &&
        !read_checkpoint_matches(prepared_read.checkpoint,static_cast<bool>(prepared_read.groups)))prepared_read={};
    auto prepared=prepared_read.target.token==slot.token?std::exchange(prepared_read,PreparedRead{}):PreparedRead{};
    const auto start_ms=GetTickCount64();
    const bool adjacent=previous.bytes && previous.end==offset;
    const auto idle=adjacent && previous.completed_ms && start_ms>previous.completed_ms?
        start_ms-previous.completed_ms:0;
    const bool has_prepared=adjacent && prepared.pending() && prepared.target.token==slot.token;
    const auto prior_hits=has_prepared?prepared.consumed():0;
    auto* ready=native_lz4_reads.get();
    detail::NativeGroupReadRoute groups;
    if((!ready || !ready->pending()) && has_prepared && prepared.target.overlaps(offset,length)) {
      ready=prepared.lz4.get();
      groups.ready=prepared.groups.get();
    }
    const bool adjacent_window=adjacent && std::uint64_t(previous.bytes)+length>=kNativeExtentBytes;
    const auto prior_group_bytes=adjacent?previous.consecutive_group_bytes:0;
    const bool group_window_due=prior_group_bytes && std::uint64_t{prior_group_bytes}+length>=kNativeExtentBytes;
    const bool seed_file_cost=file_profile && !file_read_ahead_seeded && (adjacent_window || group_window_due);
    std::uint64_t demand_cost=0;
    auto bytes=read_with_demand_sample(slot,offset,length,ready,groups,seed_file_cost,demand_cost);
    if(groups.ready_bytes) {
      auto& usage=prepared.device_groups?group_delivery.amd:group_delivery.cpu;
      usage.delivered_bytes+=(std::min)(std::uint64_t{groups.ready_bytes},
          (std::numeric_limits<std::uint64_t>::max)()-usage.delivered_bytes);
    }
    if(has_prepared && prepared.consumed()>prior_hits)read_ahead_hits+=prepared.consumed()-prior_hits;
    const auto maximum=(std::numeric_limits<std::uint64_t>::max)();
    if(!length || bytes.size()!=length || offset>maximum-length)return bytes;
    const auto end=offset+length;
    if(has_prepared && prepared.groups)prepared.groups->discard_before(end);
    const auto completed_ms=GetTickCount64();
    const bool continues_group=prior_group_bytes && groups.tiled_suffix_bytes==length;
    const auto group_bytes=static_cast<std::uint32_t>((std::min)(std::uint64_t{kNativeMaxReadBytes},
        std::uint64_t{continues_group?prior_group_bytes:0}+groups.tiled_suffix_bytes));
    const auto same_width_idle=previous.bytes==length?idle:0;
    // Keep samples from adjacent grouped reads even when the width changes.
    const auto group_idle=continues_group?idle:0;
    const auto sequential_since=adjacent?previous.sequential_since:slot.read_revision;
    std::uint32_t aligned_bytes=0;
    if(offset%kNativeExtentBytes==0 && length%kNativeExtentBytes==0) {
      const auto prior=adjacent && previous.bytes==length?previous.consecutive_aligned_bytes:0;
      aligned_bytes=static_cast<std::uint32_t>((std::min)(std::uint64_t{kNativeMaxReadBytes},std::uint64_t{prior}+length));
    }
    slot.last_read={end,completed_ms,same_width_idle,group_idle,length,group_bytes,aligned_bytes,sequential_since};
    const auto gap=(kNativeExtentBytes-end%kNativeExtentBytes)%kNativeExtentBytes;
    std::uint64_t partial_group_gap=0;
    if(length<kNativeExtentBytes) {
      auto& history=slot.last_read;
      if(continues_group && previous.bytes<kNativeExtentBytes && previous.group_boundary &&
          previous.group_boundary<=offset && end-previous.group_boundary<=kNativeExtentBytes) {
        history.group_boundary=previous.group_boundary;
        history.group_boundary_ms=previous.group_boundary_ms;
        history.group_interval_ms=previous.group_interval_ms;
      }
      if(!gap && group_bytes>=kNativeExtentBytes) {
        const auto interval=history.group_boundary && end-history.group_boundary==kNativeExtentBytes &&
            completed_ms>=history.group_boundary_ms?completed_ms-history.group_boundary_ms:0;
        partial_group_gap=(std::min)(interval,history.group_interval_ms);
        history.group_boundary=end;
        history.group_boundary_ms=completed_ms;
        history.group_interval_ms=interval;
      }
    }
    if(has_prepared && prepared.pending() &&
        (end<=prepared.target.offset || end-prepared.target.offset<prepared.target.bytes)) {
      prepared_read=std::move(prepared);
      return bytes;
    }
    if((adjacent_window || (adjacent && group_bytes>=kNativeExtentBytes)) && gap<length && gap<=maximum-end) {
      const auto remaining=length-gap;
      const auto frames=(remaining+kNativeExtentBytes-1)/kNativeExtentBytes;
      const auto window=static_cast<std::uint32_t>(frames*kNativeExtentBytes);
      const auto width_lead=(std::min)(same_width_idle,previous.idle_before_ms);
      const auto group_lead=(std::min)(group_idle,previous.group_idle_before_ms);
      const auto lead=(std::max)(width_lead,group_lead);
      const auto aligned_group_gap=!gap && length%kNativeExtentBytes==0?(std::min)(width_lead,group_lead):partial_group_gap;
      // A new stream's first forecast has no measured gap. Keep an observed
      // grouped opportunity while its preceding request cadence still applies.
      const bool retain_group=read_ahead && read_ahead->tiled && read_ahead->consecutive_group_bytes>=kNativeExtentBytes &&
          completed_ms>=read_ahead->created_ms && completed_ms-read_ahead->created_ms<read_ahead->observed_lead_ms;
      if(window<=maximum-end-gap && (lead || !retain_group))read_ahead=ReadAhead{slot.token,end+gap,window,completed_ms,
          lead,demand_cost,group_bytes!=0,group_bytes,aligned_group_gap,aligned_bytes};
    }
    return bytes;
  }
  static NTSTATUS security_copy(const std::vector<std::byte>& value,PSECURITY_DESCRIPTOR destination,SIZE_T* size) noexcept {
    if(!size)return destination?STATUS_INVALID_PARAMETER:STATUS_SUCCESS;
    const auto capacity=*size;*size=value.size();
    if(!destination||capacity<value.size())return STATUS_BUFFER_OVERFLOW;
    std::memcpy(destination,value.data(),value.size());return STATUS_SUCCESS;
  }
  static NTSTATUS volume(FSP_FILE_SYSTEM* fs,FSP_FSCTL_VOLUME_INFO* info) noexcept {
    if(info)*info={};if(!info)return STATUS_INVALID_PARAMETER;
    return run(fs,[&](Impl& s) {
      std::wstring_view label;
      if(s.info_policy==indexed_file_info) {
        const auto space=s.session.indexed_volume_space();
        info->TotalSize=space.total_bytes;info->FreeSize=space.free_bytes;
        label=L"FlitzFS";
      }else {
        const auto usage=s.session.allocation_usage();
        if(usage.charged_extents>kNativeMaxExtents)
          return win_detail::failure(s.session,STATUS_FILE_CORRUPT_ERROR,true);
        info->TotalSize=kNativeAllocationCapacity;
        info->FreeSize=(kNativeMaxExtents-usage.charged_extents)*std::uint64_t(kNativeExtentBytes);
        label=L"FlitzFS native quota";
      }
      const auto label_bytes=label.size()*sizeof(wchar_t);
      info->VolumeLabelLength=static_cast<UINT16>(label_bytes);
      std::memcpy(info->VolumeLabel,label.data(),label_bytes);
      return success();
    });
  }
  static NTSTATUS security_by_name(FSP_FILE_SYSTEM* fs,PWSTR name,PUINT32 attrs,PSECURITY_DESCRIPTOR value,SIZE_T* size) noexcept {
    if(attrs)*attrs=0;
    return run(fs,[&](Impl& s) {
      const auto found=s.session.lookup(path(name,s.info_policy==indexed_file_info));
      if(found.state.info.delete_pending)return win_detail::failure(s.session,STATUS_DELETE_PENDING);
      if(!found.state.info.basic||!found.security)return win_detail::failure(s.session,STATUS_FILE_CORRUPT_ERROR,true);
      if(attrs)*attrs=found.state.info.basic->attributes;
      return NativeWindowsIoOutcome{security_copy(*found.security,value,size),false};
    });
  }
  static NativeFileAccess grants(UINT32 access) noexcept {
    return {(access&FILE_READ_DATA)!=0,(access&(FILE_WRITE_DATA|FILE_APPEND_DATA))!=0,(access&DELETE)!=0};
  }
  static NativeBasicAccess basic_grant(UINT32 access) noexcept{return {(access&FILE_WRITE_ATTRIBUTES)!=0};}
  static NativeSecurityAccess security_grant(UINT32 access) noexcept{return {(access&(READ_CONTROL|ACCESS_SYSTEM_SECURITY))!=0,(access&(WRITE_DAC|ACCESS_SYSTEM_SECURITY))!=0};}
  static NTSTATUS admit_open(FSP_FILE_SYSTEM* fs) noexcept {
    if(!fs||!fs->UserContext)return STATUS_INVALID_PARAMETER;
    return static_cast<Impl*>(fs->UserContext)->origin.allows_open()?STATUS_SUCCESS:STATUS_ACCESS_DENIED;
  }
  static NTSTATUS create(FSP_FILE_SYSTEM* fs,PWSTR name,UINT32 options,UINT32 access,UINT32 attrs,
      PSECURITY_DESCRIPTOR security,UINT64 allocation,PVOID* context,FSP_FSCTL_FILE_INFO* info) noexcept {
    if(context)*context=nullptr;if(info)*info={};if(!context||!info)return STATUS_INVALID_PARAMETER;
    const auto origin=admit_open(fs);if(!NT_SUCCESS(origin))return origin;
    return run(fs,[&](Impl& s) {
      auto& slot=s.available();const bool directory=(options&FILE_DIRECTORY_FILE)!=0;
      if((options&FILE_DIRECTORY_FILE)&&(options&FILE_NON_DIRECTORY_FILE))return win_detail::failure(s.session,STATUS_INVALID_PARAMETER);
      if(!directory && (allocation%kNativeAllocationUnit || allocation>native_windows_allocation_limit(s.info_policy)))
        return win_detail::failure(s.session,STATUS_INVALID_PARAMETER);
      const auto stamp=native_cleanup_utc();const auto data=descriptor(security);
      const NativeBasicMetadata basic{stamp,stamp,stamp,stamp,attributes(attrs,directory)|(directory?0U:FILE_ATTRIBUTE_ARCHIVE)};
      NativePreparedCreateOptions initial;initial.access=grants(access);initial.basic_access=basic_grant(access);
      initial.security_access=security_grant(access);initial.initial_delete={(options&FILE_DELETE_ON_CLOSE)!=0};
      auto made=s.session.create_prepared_storage(path(name,s.info_policy==indexed_file_info),directory,basic,data,
          directory?std::optional<std::uint64_t>{}:std::optional<std::uint64_t>{allocation},initial);
      s.install(slot,made.handle,false,access);
      if(!encode_native_file_info(made.state,s.info_policy,*info))return win_detail::failure(s.session,STATUS_IO_DEVICE_ERROR,true);
      *context=reinterpret_cast<PVOID>(slot.token);return success();
    });
  }
  static NTSTATUS open(FSP_FILE_SYSTEM* fs,PWSTR name,UINT32 options,UINT32 access,PVOID* context,FSP_FSCTL_FILE_INFO* info) noexcept {
    if(context)*context=nullptr;if(info)*info={};if(!context||!info)return STATUS_INVALID_PARAMETER;
    const auto origin=admit_open(fs);if(!NT_SUCCESS(origin))return origin;
    return run(fs,[&](Impl& s) {
      auto& slot=s.available();
      const auto relative=path(name,s.info_policy==indexed_file_info);
      const auto found=s.session.lookup(relative);
      if((options&FILE_DIRECTORY_FILE)&&!found.state.info.directory)return win_detail::failure(s.session,STATUS_NOT_A_DIRECTORY);
      if((options&FILE_NON_DIRECTORY_FILE)&&found.state.info.directory)return win_detail::failure(s.session,STATUS_FILE_IS_A_DIRECTORY);
      FSP_FSCTL_FILE_INFO prepared{};
      if(!encode_native_file_info(found.state,s.info_policy,prepared)||!found.security)
        return win_detail::failure(s.session,STATUS_FILE_CORRUPT_ERROR,true);
      const auto disposition=options>>24;
      const bool overwrite=!found.state.info.directory&&(disposition==0||disposition==4||disposition==5);
      const NativeInitialDeleteAccess initial{(options&FILE_DELETE_ON_CLOSE)!=0};
      const auto kind=found.state.info.directory?NativeOpenKind::directory:NativeOpenKind::file;
      const NativeOverwriteAccess overwrite_access{overwrite && disposition!=0,overwrite && disposition==0};
      const auto handle=s.session.open_impl(relative,grants(access),kind,basic_grant(access),security_grant(access),
          overwrite_access,true,overwrite,initial,&found.state.info);
      s.install(slot,handle,overwrite,access);*info=prepared;*context=reinterpret_cast<PVOID>(slot.token);return success();
    });
  }
  static NTSTATUS overwrite(FSP_FILE_SYSTEM* fs,PVOID context,UINT32 attrs,BOOLEAN replace,UINT64 allocation,FSP_FSCTL_FILE_INFO* info) noexcept {
    if(info)*info={};if(!info)return STATUS_INVALID_PARAMETER;
    return run(fs,[&](Impl& s) {
      auto& slot=s.resolve(context);
      if(!slot.provisional||!slot.awaiting_overwrite)return win_detail::failure(s.session,STATUS_INVALID_DEVICE_STATE);
      if(allocation%kNativeAllocationUnit || allocation>native_windows_allocation_limit(s.info_policy))
        return win_detail::failure(s.session,STATUS_INVALID_PARAMETER);
      const NativeOverwriteMetadata effect{native_cleanup_utc(),attributes(attrs,false),replace!=FALSE};
      auto made=s.session.overwrite_prepared_storage_result(slot.handle,effect,allocation);
      slot.awaiting_overwrite=false;
      if(!encode_native_file_info(made.state,s.info_policy,*info))return win_detail::failure(s.session,STATUS_IO_DEVICE_ERROR,true);
      return success();
    });
  }
  static VOID cleanup(FSP_FILE_SYSTEM* fs,PVOID context,PWSTR,ULONG flags) noexcept {
    (void)run(fs,[&](Impl& s) {
      auto& slot=s.adopt(context);
      if(s.read_ahead_enabled)s.invalidate_read_ahead(slot);
      detail::NativeCleanupRevision revision;
      const auto outcome=dispatch_native_allocated_cleanup(s.session,slot.handle,flags,native_cleanup_utc,
          s.amd_write_demand?&revision:nullptr);
      if(outcome!=NativeCleanupOutcome::applied)return win_detail::failure(s.session,STATUS_IO_DEVICE_ERROR,true);
      s.refresh_amd_write_revisions(revision);
      return success();
    },true);
  }
  static VOID close(FSP_FILE_SYSTEM* fs,PVOID context) noexcept {
    (void)run(fs,[&](Impl& s) {
      auto& slot=s.resolve(context);
      if(s.read_ahead_enabled)s.invalidate_read_ahead(slot);
      if(dispatch_native_close(s.session,slot.handle)!=NativeCloseOutcome::retired)
        return win_detail::failure(s.session,STATUS_IO_DEVICE_ERROR,true);
      slot={};return success();
    },true);
  }
  static NTSTATUS get_info(FSP_FILE_SYSTEM* fs,PVOID context,FSP_FSCTL_FILE_INFO* info) noexcept {
    if(info)*info={};if(!info)return STATUS_INVALID_PARAMETER;
    return run(fs,[&](Impl& s){return dispatch_native_file_info(s.session,s.resolve(context).handle,s.info_policy,info);});
  }
  static NTSTATUS read(FSP_FILE_SYSTEM* fs,PVOID context,PVOID buffer,UINT64 offset,ULONG length,PULONG count) noexcept {
    if(count)*count=0;if(!count||(!buffer&&length)||length>kNativeMaxReadBytes)return STATUS_INVALID_PARAMETER;
    return run(fs,[&](Impl& s) {
      auto& slot=s.adopt(context);const auto bytes=s.read_data(slot,offset,length);
      if(bytes.empty()&&length)return win_detail::failure(s.session,STATUS_END_OF_FILE);
      if(!bytes.empty())std::memcpy(buffer,bytes.data(),bytes.size());*count=static_cast<ULONG>(bytes.size());return success();
    });
  }
  static NTSTATUS write(FSP_FILE_SYSTEM* fs,PVOID context,PVOID buffer,UINT64 offset,ULONG length,
      BOOLEAN append,BOOLEAN constrained,PULONG count,FSP_FSCTL_FILE_INFO* info) noexcept {
    if(count)*count=0;if(info)*info={};
    if(!count||!info||(!buffer&&length)||length>kStoreMaxTransactionBytes)return STATUS_INVALID_PARAMETER;
    return run(fs,[&](Impl& s) {
      if(length>native_windows_write_limit(s.info_policy))return win_detail::failure(s.session,STATUS_INVALID_PARAMETER);
      auto& slot=s.adopt(context);
      if(s.read_ahead_enabled)s.invalidate_read_ahead(slot);
      if(s.deferred && s.deferred->enqueue_locked(fs,slot.handle,
          {static_cast<const std::byte*>(buffer),length},offset,append!=FALSE,constrained!=FALSE)) {
        s.refused_append_demand.reset();
        return NativeWindowsIoOutcome{STATUS_PENDING,false};
      }
      const auto write_cpu=[&](NativeInodeCommitInfo* receipt=nullptr) {
        return dispatch_native_write(s.session,slot.handle,buffer,offset,length,
            append!=FALSE,constrained!=FALSE,{},s.info_policy,count,info,receipt,
            s.capture_dense_append_refusals?&s.refused_append_demand:nullptr);
      };
      const bool measure=s.amd_write_demand &&
          native_amd_write_geometry(s.info_policy,offset,length,append!=FALSE,constrained!=FALSE);
      NativeInodeCommitInfo receipt;
      const auto start=measure?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
      const auto written=write_cpu(measure?&receipt:nullptr);
      if(written.status==STATUS_SUCCESS && !written.offline_required && *count==length) {
        if(measure) {
          const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
          if(elapsed>0)s.record_amd_write_demand(length,static_cast<std::uint64_t>(elapsed),receipt,offset);
        }
        if(s.deferred)s.deferred->note_cpu_write_locked(length,offset,append!=FALSE,constrained!=FALSE);
      }
      return written;
    });
  }
  static NTSTATUS size(FSP_FILE_SYSTEM* fs,PVOID context,UINT64 bytes,BOOLEAN allocation,FSP_FSCTL_FILE_INFO* info) noexcept {
    if(info)*info={};if(!info)return STATUS_INVALID_PARAMETER;
    return run(fs,[&](Impl& s) {
      auto& slot=s.adopt(context);
      if(s.read_ahead_enabled)s.invalidate_read_ahead(slot);
      return dispatch_native_set_size(s.session,slot.handle,bytes,allocation!=FALSE,{},s.info_policy,info);
    });
  }
  static NTSTATUS flush(FSP_FILE_SYSTEM* fs,PVOID context,FSP_FSCTL_FILE_INFO* info) noexcept {
    if(info)*info={};if(!info)return STATUS_INVALID_PARAMETER;
    return run(fs,[&](Impl& s) {
      if(!context)return dispatch_native_flush(s.session,nullptr,s.info_policy,info);
      auto& slot=s.adopt(context);return dispatch_native_flush(s.session,&slot.handle,s.info_policy,info);
    });
  }
  static NTSTATUS set_delete(FSP_FILE_SYSTEM* fs,PVOID context,PWSTR,BOOLEAN deleting) noexcept {
    return run(fs,[&](Impl& s){auto& slot=s.adopt(context);s.session.set_delete(slot.handle,deleting!=FALSE);return success();});
  }
  static NTSTATUS basic(FSP_FILE_SYSTEM* fs,PVOID context,UINT32 attrs,UINT64 creation,UINT64 access,
      UINT64 write_time,UINT64 change,FSP_FSCTL_FILE_INFO* info) noexcept {
    if(info)*info={};if(!info)return STATUS_INVALID_PARAMETER;
    return run(fs,[&](Impl& s) {
      auto& slot=s.adopt(context);auto state=s.session.allocation_info(slot.handle);
      if(!state.info.basic)return win_detail::failure(s.session,STATUS_FILE_CORRUPT_ERROR,true);
      auto value=*state.info.basic;
      if(attrs!=INVALID_FILE_ATTRIBUTES)value.attributes=attributes(attrs,state.info.directory);
      if(creation)value.creation_time=creation;if(access)value.last_access_time=access;
      if(write_time)value.last_write_time=write_time;if(change)value.change_time=change;
      state.info.basic=value;FSP_FSCTL_FILE_INFO prepared{};
      if(!encode_native_file_info(state,s.info_policy,prepared))return win_detail::failure(s.session,STATUS_INVALID_PARAMETER);
      s.session.set_basic_metadata(slot.handle,value);*info=prepared;return success();
    });
  }
  static NTSTATUS rename(FSP_FILE_SYSTEM* fs,PVOID context,PWSTR,PWSTR destination,BOOLEAN replace) noexcept {
    return run(fs,[&](Impl& s) {
      auto& slot=s.adopt(context);const auto target=path(destination,s.info_policy==indexed_file_info);
      if(replace)try {
        const auto found=s.session.lookup(target);
        if(found.state.info.directory&&found.state.info.inode!=s.session.info(slot.handle).info.inode)
          return win_detail::failure(s.session,STATUS_ACCESS_DENIED);
      }catch(const NativeFsError& e){if(e.code()!=NativeFsErrorCode::not_found)throw;}
      s.session.rename(slot.handle,target,replace!=FALSE);return success();
    });
  }
  static NTSTATUS get_security(FSP_FILE_SYSTEM* fs,PVOID context,PSECURITY_DESCRIPTOR value,SIZE_T* size) noexcept {
    return run(fs,[&](Impl& s) {
      const auto security=s.session.security_descriptor(s.resolve(context).handle);
      if(!security)return win_detail::failure(s.session,STATUS_FILE_CORRUPT_ERROR,true);
      return NativeWindowsIoOutcome{security_copy(*security,value,size),false};
    });
  }
  static NTSTATUS set_security(FSP_FILE_SYSTEM* fs,PVOID context,SECURITY_INFORMATION parts,
      PSECURITY_DESCRIPTOR modification) noexcept {
    return run(fs,[&](Impl& s) {
      // Kernel-originated granted access is captured at Create/Open. A partial
      // Windows right NEVER becomes an unrestricted public replacement API.
      constexpr SECURITY_INFORMATION dacl_flags=PROTECTED_DACL_SECURITY_INFORMATION|UNPROTECTED_DACL_SECURITY_INFORMATION;
      constexpr SECURITY_INFORMATION sacl_flags=PROTECTED_SACL_SECURITY_INFORMATION|UNPROTECTED_SACL_SECURITY_INFORMATION;
      constexpr SECURITY_INFORMATION supported=OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION|
          DACL_SECURITY_INFORMATION|SACL_SECURITY_INFORMATION|dacl_flags|sacl_flags;
      if(!parts||(parts&~supported)||(parts&dacl_flags)==dacl_flags||(parts&sacl_flags)==sacl_flags||
          ((parts&dacl_flags)&&!(parts&DACL_SECURITY_INFORMATION))||
          ((parts&sacl_flags)&&!(parts&SACL_SECURITY_INFORMATION)))
        return win_detail::failure(s.session,STATUS_INVALID_PARAMETER);
      auto& selected=s.resolve(context);const auto access=selected.security_access;
      if(((parts&(DACL_SECURITY_INFORMATION|dacl_flags))&&!(access&WRITE_DAC))||
          ((parts&(OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION))&&!(access&WRITE_OWNER))||
          ((parts&(SACL_SECURITY_INFORMATION|sacl_flags))&&!(access&ACCESS_SYSTEM_SECURITY)))
        return win_detail::failure(s.session,STATUS_ACCESS_DENIED);
      // The selected WinFsp SetSecurity frame has no requesting client token.
      // WRITE_OWNER is not proof that a supplied owner SID is assignable.
      // Never rely on the token-less merge helper to enforce that policy.
      // Reject the WHOLE mixed request before adoption, descriptor merge or I/O.
      if(parts&OWNER_SECURITY_INFORMATION)
        return win_detail::failure(s.session,STATUS_INVALID_OWNER);
      if(parts&GROUP_SECURITY_INFORMATION)
        return win_detail::failure(s.session,STATUS_INVALID_PRIMARY_GROUP);
      // Reject malformed/oversized trusted transport input before any I/O.
      const auto input=descriptor(modification);
      auto& slot=s.adopt(context);
      auto original=s.session.security_descriptor_for_update(slot.handle);
      if(!original)return win_detail::failure(s.session,STATUS_FILE_CORRUPT_ERROR,true);
      struct Merged {
        PSECURITY_DESCRIPTOR value=nullptr;
        ~Merged(){if(value)FspDeleteSecurityDescriptor(value,(NTSTATUS (*)())FspSetSecurityDescriptor);}
      } merged;
      const auto status=FspSetSecurityDescriptor(original->data(),parts,
          const_cast<std::byte*>(input.data()),&merged.value);
      if(!NT_SUCCESS(status))return win_detail::failure(s.session,status);
      const auto replacement=descriptor(merged.value);
      s.session.set_security_descriptor(slot.handle,replacement);
      return success(); // No backing read, clock or allocation after publication.
    });
  }
  static NTSTATUS directory(FSP_FILE_SYSTEM* fs,PVOID context,PWSTR,PWSTR marker,PVOID buffer,ULONG length,PULONG count) noexcept {
    if(count)*count=0;if(!count||(!buffer&&length)||length>kNativeMaxReadBytes)return STATUS_INVALID_PARAMETER;
    const auto status=run(fs,[&](Impl& s) {
      auto& slot=s.adopt(context);const auto current=s.session.info(slot.handle);
      if(!current.info.directory)return win_detail::failure(s.session,STATUS_NOT_A_DIRECTORY);
      if(current.unlinked)return win_detail::failure(s.session,STATUS_DELETE_PENDING);
      std::string after;
      const bool indexed=s.info_policy==indexed_file_info;
      if(marker) {
        const auto text=bounded(marker,indexed?detail::kIndexedNameUnits:100);
        if(indexed)after=indexed_utf8(text);
        else for(auto c:text) {
          if(c<0x20||c>0x7e||c==L'\\'||c==L'/')return win_detail::failure(s.session,STATUS_OBJECT_NAME_INVALID);
          after.push_back(static_cast<char>(c));
        }
      }
      auto append=[&](const NativeInodeAllocationInfo& state,std::string_view name) {
        alignas(FSP_FSCTL_DIR_INFO) std::array<std::byte,
            sizeof(FSP_FSCTL_DIR_INFO)+detail::kIndexedNameUnits*sizeof(wchar_t)> raw{};
        auto* item=reinterpret_cast<FSP_FSCTL_DIR_INFO*>(raw.data());
        const auto characters=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),static_cast<int>(name.size()),
            item->FileNameBuf,static_cast<int>(detail::kIndexedNameUnits));
        if(!characters)throw NativeFsError(NativeFsErrorCode::corrupt,"invalid stored UTF-8 directory name");
        item->Size=static_cast<UINT16>(sizeof(FSP_FSCTL_DIR_INFO)+static_cast<std::size_t>(characters)*sizeof(wchar_t));
        if(!encode_native_file_info(state,s.info_policy,item->FileInfo))
          throw NativeFsError(NativeFsErrorCode::corrupt,"directory FileInfo prerequisites");
        return FspFileSystemAddDirInfo(item,buffer,length,count)!=FALSE;
      };
      const auto full=[&]{return win_detail::failure(s.session,*count?STATUS_SUCCESS:STATUS_BUFFER_OVERFLOW);};
      if(current.info.inode!=1) {
        if((!marker || directory_name_after(".",after)) && !append(s.session.allocation_info(slot.handle),"."))return full();
        if(!marker || directory_name_after("..",after)) {
          const auto slash=current.info.path.rfind('/');
          const auto parent=s.session.lookup(slash==std::string::npos?
              std::string_view{}:std::string_view(current.info.path).substr(0,slash));
          if(!append(parent.state,".."))return full();
        }
      }
      const auto page_limit=[&] {
        const auto remaining=static_cast<std::size_t>(length-*count);
        return (std::min)(std::size_t{32},remaining/sizeof(FSP_FSCTL_DIR_INFO)+1);
      };
      const auto complete=s.session.visit_directory_pages(slot.handle,after,page_limit(),
          [&](const NativeDirectoryRecordPage& page) {
            for(const auto& entry:page.entries)if(!append(entry.state,entry.name))return std::size_t{0};
            return page_limit();
          });
      if(!complete)return full();
      if(!FspFileSystemAddDirInfo(nullptr,buffer,length,count))return full();return success();
    });
    if(!NT_SUCCESS(status))*count=0;return status;
  }
};
WinFspNativeWritable::WinFspNativeWritable(std::unique_ptr<Impl> impl) noexcept:impl_(std::move(impl)){}
WinFspNativeWritable::~WinFspNativeWritable()=default;
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::create_new_hosted(
    const std::filesystem::path& file,StoreIdentity id,StoreCompressionOptions compression) {
  return create_new_hosted(file,id,compression,kStoreMaxPhysicalBytes);
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::create_new_hosted(
    const std::filesystem::path& file,StoreIdentity id,StoreCompressionOptions compression,std::uint64_t cap) {

  if(cap<4U*1024*1024||cap>kStoreMaxPhysicalBytes||cap%65536)
    throw std::invalid_argument("native image cap must be aligned and 4..64 MiB");
  if(std::all_of(id.begin(),id.end(),[](auto b){return b==std::byte{0};}))
    throw std::invalid_argument("native image identity must be nonzero");
  detail::validate_store_compression(compression);
  const auto security=owner_security();const auto stamp=native_cleanup_utc();
  auto io=std::make_shared<CappedFile>(detail::new_store_file(file,{65536,true}),cap);
  auto writer=NativeFilesystemWriter::initialize(ObjectStoreWriter::create(std::move(io),id,compression));
  const NativeBasicMutation basic{1,0,{stamp,stamp,stamp,stamp,FILE_ATTRIBUTE_DIRECTORY}};
  const NativeSecurityMutation descriptor{1,0,security};
  writer.apply_with_metadata({},{&basic,1},{&descriptor,1});
  auto session=NativeFileSession::create(std::move(writer),NativeDispositionPolicy::windows_global);
  return std::unique_ptr<WinFspNativeWritable>(new WinFspNativeWritable(std::make_unique<Impl>(std::move(session),id,stamp)));
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::resume_retired_hosted(
    const std::filesystem::path& file,StoreIdentity id,std::uint64_t generation,
    StoreCompressionOptions compression,std::uint64_t cap) {

  if(cap<4U*1024*1024||cap>kStoreMaxPhysicalBytes||cap%65536||!generation||
      std::all_of(id.begin(),id.end(),[](auto b){return b==std::byte{0};}))
    throw std::invalid_argument("invalid hosted restart lease");
  detail::validate_store_compression(compression);
  // OS-exclusive existing-file lease, single-link/regular identity and all
  // original headroom/barrier checks remain in the owned-fixture backend.
  auto io=std::make_shared<CappedFile>(detail::reopen_store_file_for_hosted_test(file,{65536,true}),cap);
  UINT64 created=0;
  {
    auto objects=ObjectStoreSnapshot::open(io);
    if(objects.identity()!=id||objects.info().generation!=generation)
      throw std::runtime_error("hosted restart identity/generation mismatch");
    auto view=NativeFilesystemSnapshot::open(std::move(objects));view.verify_all();
    // Admit the complete Windows profile BEFORE resume can repair a root.
    created=admit_windows_snapshot(view);
  }
  auto objects=ObjectStoreWriter::resume(io,id,generation,compression);
  auto writer=NativeFilesystemWriter::resume(std::move(objects)); // Never fabricate old Cleanup.
  auto session=NativeFileSession::create(std::move(writer),NativeDispositionPolicy::windows_global);
  return std::unique_ptr<WinFspNativeWritable>(new WinFspNativeWritable(
      std::make_unique<Impl>(std::move(session),id,created)));
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::create_managed_hosted(
    std::shared_ptr<StoreByteIo> head,StoreIdentity volume,
    std::shared_ptr<StoreByteIo> image,StoreIdentity image_id,StoreCompressionOptions foreground) {

  const auto security=owner_security();const auto stamp=native_cleanup_utc();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,FILE_ATTRIBUTE_DIRECTORY},security};
  auto session=NativeFileSession::create_volume(std::move(head),volume,std::move(image),image_id,
      foreground,{},NativeDispositionPolicy::windows_global,root);
  return std::unique_ptr<WinFspNativeWritable>(new WinFspNativeWritable(
      std::make_unique<Impl>(std::move(session),volume,stamp)));
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::create_managed_paged(
    std::shared_ptr<StoreByteIo> head,StoreIdentity volume,std::shared_ptr<StoreByteIo> image,
    StoreIdentity image_id,PagedStoreLimits limits,StoreCompressionOptions foreground,
    std::shared_ptr<StoreByteIo> advice) {
  const auto security=owner_security();const auto stamp=native_cleanup_utc();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,FILE_ATTRIBUTE_DIRECTORY},security};
  auto session=NativeFileSession::create_paged_volume(std::move(head),volume,std::move(image),image_id,
      limits,foreground,NativeDispositionPolicy::windows_global,root);
  session.enable_workload_accounting();
  if(advice)session.create_budgeted_optimization_area(std::move(advice),1);
  auto impl=std::make_unique<Impl>(std::move(session),volume,stamp);
  impl->groups=std::make_unique<NativeGroupMaintenance>(impl->session);
  return std::unique_ptr<WinFspNativeWritable>(new WinFspNativeWritable(std::move(impl)));
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::create_managed_indexed(
    std::shared_ptr<StoreByteIo> head,StoreIdentity volume,std::shared_ptr<StoreByteIo> image,
    StoreIdentity image_id,PagedStoreLimits limits,StoreCompressionOptions foreground,
    std::shared_ptr<StoreByteIo> advice,NativeMaintenancePolicy group_policy,NativeIndexedDataLayout data_layout,
    NativeVolumeHeadLayout head_layout,PagedStoreBankLayout image_layout) {
  const auto security=owner_security();const auto stamp=native_cleanup_utc();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,FILE_ATTRIBUTE_DIRECTORY},security};
  auto session=NativeFileSession::create_indexed_volume(std::move(head),volume,std::move(image),image_id,
      limits,foreground,NativeDispositionPolicy::windows_global,root,NativeVolumePlacement::external,data_layout,
      head_layout,image_layout);
  if(advice)session.create_budgeted_optimization_area(std::move(advice),1);
  return from_indexed_session(std::move(session),volume,stamp,group_policy);
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::from_indexed_session(
    NativeFileSession session,StoreIdentity volume,std::uint64_t stamp,NativeMaintenancePolicy group_policy,
    std::optional<detail::VolumeFileProfile> profile) {
  auto impl=std::make_unique<Impl>(std::move(session),volume,stamp,indexed_file_info);
  impl->groups=std::make_unique<NativeGroupMaintenance>(impl->session,group_policy);
  impl->group_policy=group_policy;
  impl->file_profile=profile;
  return std::unique_ptr<WinFspNativeWritable>(new WinFspNativeWritable(std::move(impl)));
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::create_indexed_memory(
    MemoryVolumeBacking& backing,StoreCompressionOptions foreground,NativeMaintenancePolicy group_policy) {
  if(!backing.domain || !backing.head || !backing.image || !backing.advice ||
      !backing.domain->owns(*backing.head) || !backing.domain->owns(*backing.image) ||
      !backing.domain->owns(*backing.advice))
    throw std::invalid_argument("Indexed initialization requires privately owned memory backing");
  auto adapter=create_managed_indexed(backing.head,backing.volume_identity,backing.image,backing.image_identity,
      {backing.layout.image_capacity},foreground,backing.advice,group_policy,
      NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  adapter->configure_memory_maintenance(backing);
  return adapter;
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::create_file_volume(std::shared_ptr<StoreByteIo> empty,
    StoreIdentity volume,StoreIdentity image,PagedStoreLimits limits,StoreCompressionOptions foreground,
    std::optional<std::uint64_t> dense_physical_limit,NativeDenseAdvicePolicy advice) {
  const auto profile=detail::volume_file_profile(empty.get());
  const auto security=owner_security();const auto stamp=native_cleanup_utc();
  const NativeVolumeRootMetadata root{{stamp,stamp,stamp,stamp,FILE_ATTRIBUTE_DIRECTORY},security};
  auto regions=NativeVolumeFile::new_regions(std::move(empty),volume,limits,dense_physical_limit);
  auto session=NativeVolumeFile::create_regions(std::move(regions),volume,image,limits,foreground,
      NativeDispositionPolicy::windows_global,root,advice);
  return from_indexed_session(std::move(session),volume,stamp,{},profile);
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::resume_file_volume(std::shared_ptr<StoreByteIo> existing,
    std::optional<StoreIdentity> expected,StoreCompressionOptions foreground,
    const std::function<void(StoreIdentity)>& retain_verified,NativeDenseAdvicePolicy advice) {
  const auto profile=detail::volume_file_profile(existing.get());
  auto regions=NativeVolumeFile::open_regions(std::move(existing),true,expected);
  const auto volume=regions.selection.volume_identity;
  UINT64 created=0;
  const auto admit=[&](const auto& state,const auto& security) {
    admit_windows_inode(state,security,indexed_file_info,created);
  };
  auto session=NativeVolumeFile::resume_regions(std::move(regions),foreground,
      NativeDispositionPolicy::windows_global,fresh_volume_identity,admit,retain_verified,advice);
  return from_indexed_session(std::move(session),volume,created,{},profile);
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::create_file_volume(const std::filesystem::path& path,
    StoreIoContract contract,StoreIdentity volume,StoreIdentity image,PagedStoreLimits limits,
    StoreCompressionOptions foreground,std::optional<std::uint64_t> dense_physical_limit,NativeDenseAdvicePolicy advice) {
  return create_file_volume(NativeVolumeFile::create_backing(path,contract,limits,{},dense_physical_limit),
      volume,image,limits,foreground,dense_physical_limit,advice);
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::resume_file_volume(const std::filesystem::path& path,
    StoreIoContract contract,std::optional<StoreIdentity> expected,StoreCompressionOptions foreground,NativeDenseAdvicePolicy advice) {
  return resume_file_volume(NativeVolumeFile::reopen_backing(path,contract),expected,foreground,{},advice);
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::resume_indexed_retired(
    std::shared_ptr<StoreByteIo> head,StoreIdentity volume,std::uint64_t epoch,
    const NativeVolumeImageResolver& resolver,StoreCompressionOptions foreground,
    std::shared_ptr<StoreByteIo> advice,std::uint64_t advice_sequence,NativeMaintenancePolicy group_policy) {
  return resume_managed_impl(std::move(head),volume,epoch,resolver,foreground,std::move(advice),advice_sequence,true,
      nullptr,group_policy);
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::resume_managed_retired(
    std::shared_ptr<StoreByteIo> head,StoreIdentity volume,std::uint64_t epoch,
    const NativeVolumeImageResolver& resolver,StoreCompressionOptions foreground,
    std::shared_ptr<StoreByteIo> advice,std::uint64_t advice_sequence) {
  return resume_managed_impl(std::move(head),volume,epoch,resolver,foreground,std::move(advice),advice_sequence,false);
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::resume_memory_volume(
    MemoryVolumeBacking& backing,NativeImageKind kind,StoreCompressionOptions foreground,NativeMaintenancePolicy group_policy) {
  if(!backing.domain || !backing.head || !backing.image || !backing.advice ||
      !backing.domain->owns(*backing.head) || !backing.domain->owns_image(*backing.image) ||
      !backing.domain->owns(*backing.advice))
    throw std::invalid_argument("Memory reopen requires privately owned backing");
  backing.domain->verify_resident();
  const auto advice=read_optimization_state(*backing.advice,backing.volume_identity);
  const auto sequence=advice.code==OptimizationReadCode::available?advice.sequence:0;
  const NativeVolumeImageResolver resolve=[&](const auto& identity){return backing.resolve_image(identity);};
  auto adapter=resume_managed_impl(backing.head,backing.volume_identity,{},resolve,foreground,
      sequence?backing.advice:nullptr,sequence,kind==NativeImageKind::indexed_paged,&backing,group_policy);
  if(kind==NativeImageKind::indexed_paged)adapter->configure_memory_maintenance(backing);
  return adapter;
}
std::unique_ptr<WinFspNativeWritable> WinFspNativeWritable::resume_managed_impl(
    std::shared_ptr<StoreByteIo> head,StoreIdentity volume,std::optional<std::uint64_t> expected_epoch,
    const NativeVolumeImageResolver& resolver,StoreCompressionOptions foreground,
    std::shared_ptr<StoreByteIo> advice,std::uint64_t advice_sequence,bool closed_indexed,MemoryVolumeBacking* memory,
    NativeMaintenancePolicy group_policy) {
  if(bool(advice)!=bool(advice_sequence))throw std::invalid_argument("exact advisory sequence required");
  std::shared_ptr<StoreByteIo> selected;StoreIdentity selected_id{};
  const NativeVolumeImageResolver pinned=[&](const StoreIdentity& id){
    if(!selected){selected=resolver(id);selected_id=id;}
    else if(id!=selected_id)throw std::invalid_argument("restart image mapping changed");
    return selected;
  };
  constexpr auto disposition=NativeDispositionPolicy::windows_global;
  UINT64 created=0;
  auto kind=NativeImageKind::indexed_paged;
  bool grouped=true;
  auto session=[&] {
    if(closed_indexed) {
      if(!head)throw std::invalid_argument("missing indexed volume head");
      const auto epoch=NativeVolumeHeadView::inspect_selector(*head,volume).selection.epoch;
      if(expected_epoch && *expected_epoch!=epoch)throw std::invalid_argument("exact head epoch required");
      NativeStartupRepairProvider repair_target;
      if(memory)repair_target=[memory](const auto& authority){return memory->startup_repair_image(authority);};
      const auto admit=[&](const auto& state,const auto& security) {
        admit_windows_inode(state,security,indexed_file_info,created);
      };
      return NativeFileSession::resume_volume_impl(std::move(head),volume,epoch,pinned,foreground,disposition,
          true,repair_target,admit);
    }
    const auto view=NativeVolumeHeadView::open(head,volume,pinned);
    const auto epoch=view.info().selection.epoch;
    if(expected_epoch && *expected_epoch!=epoch)throw std::invalid_argument("exact head epoch required");
    created=admit_windows_snapshot(view.filesystem());
    kind=view.filesystem().image_storage().kind;
    grouped=kind==NativeImageKind::indexed_paged ||
        (kind==NativeImageKind::paged && view.filesystem().shared_base_info().enabled);
    return NativeFileSession::resume_volume(std::move(head),volume,epoch,pinned,foreground,disposition);
  }();
  if(memory)memory->settle_retained_selection(session.volume_info().selection.image_identity);
  if(advice)session.resume_budgeted_optimization_area(std::move(advice),advice_sequence,1);
  auto impl=std::make_unique<Impl>(std::move(session),volume,created,file_info_policy(kind));
  if(grouped) {
    impl->group_policy=group_policy;
    impl->groups=std::make_unique<NativeGroupMaintenance>(impl->session,group_policy);
  }
  return std::unique_ptr<WinFspNativeWritable>(new WinFspNativeWritable(std::move(impl)));
}
void WinFspNativeWritable::configure_memory_maintenance(MemoryVolumeBacking& backing) noexcept {
  impl_->memory_backing=&backing;
  impl_->session.bind_memory_idle_compaction();
  backing.configure_coherence(impl_->session);
}
void WinFspNativeWritable::enable_paired_seal_memory() noexcept {
  if(!impl_->callbacks_bound)impl_->paired_seal_memory=true;
}
bool WinFspNativeWritable::enable_dense_append_observation() {
  if(impl_->callbacks_bound || impl_->info_policy!=indexed_file_info || impl_->memory_backing ||
      !paired_volume_file(impl_->session.volume_info().selection.placement))return false;
  impl_->capture_dense_append_refusals=true;
  return true;
}
bool WinFspNativeWritable::background_maintenance_pending(bool scrub_due) const {
  std::unique_lock guard(impl_->control,std::try_to_lock);
  // A busy control is not proof of quiescence. This query performs no storage
  // I/O and also sees publications by the deferred service thread.
  if(!guard)return true;
  if(impl_->maintenance_cancelled || requires_offline() || dispatcher_stopped() || impl_->session.poisoned())
    return false;
  const bool allow_cold=impl_->cold_compaction_allowed(scrub_due && impl_->session.indexed_payload_scrub_eligible());
  const auto file_mode=Impl::file_reclaim_mode(allow_cold);
  return impl_->read_ahead_pending() || impl_->session.indexed_payload_repair_pending() ||
      (scrub_due && impl_->session.indexed_payload_scrub_eligible()) ||
      impl_->session.retirement_pending() || impl_->session.persistent_reclamation_pending(file_mode) ||
      impl_->private_seal_pending(file_mode) ||
      impl_->session.directory_backfill_pending() || impl_->session.deferred_advice_pending() ||
      (impl_->memory_backing && (impl_->memory_backing->coherence_retirement_pending() ||
      impl_->memory_backing->compaction_pending(impl_->session,allow_cold))) ||
      (impl_->groups && (impl_->groups->pending() ||
      (impl_->deferred && (impl_->deferred->publication_pending_locked() || impl_->deferred->stats_locked().worker_busy))));
}
void WinFspNativeWritable::set_maintenance_event(HANDLE event) {
  std::lock_guard guard(impl_->control);
  if(!event || impl_->callbacks_bound || impl_->maintenance_event)
    throw std::invalid_argument("Maintenance event requires an unbound adapter and one valid event");
  auto signal=std::make_shared<Impl::ActivitySignal>();
  if(!DuplicateHandle(GetCurrentProcess(),event,GetCurrentProcess(),&signal->event.value,
      EVENT_MODIFY_STATE,FALSE,0))throw std::runtime_error("Maintenance event duplication failed");
  impl_->session.bind_persistent_reclamation_wake(signal);
  impl_->maintenance_event=std::move(signal);
  if(impl_->deferred)impl_->deferred->bind_activity_event_locked(impl_->maintenance_event->event.value);
}
std::optional<NativeGpuBudgetTask> WinFspNativeWritable::gpu_budget_task() const {
  if(!impl_->deferred_installed.load(std::memory_order_acquire) ||
      !impl_->deferred->budget_demand_pending())return {};
  std::lock_guard guard(impl_->control);
  return impl_->deferred->budget_task_locked();
}
bool WinFspNativeWritable::complete_gpu_budget_task(const NativeGpuBudgetTask& task,
    const GpuMemorySnapshot& snapshot,std::uint64_t now,std::int64_t capture_counter) {
  std::lock_guard guard(impl_->control);
  return impl_->deferred && impl_->deferred->accept_budget_locked(task,snapshot,now,capture_counter);
}
bool WinFspNativeWritable::maintenance_event_failed() const noexcept {
  return impl_->maintenance_event && impl_->maintenance_event->failed.load(std::memory_order_acquire);
}
std::uint64_t WinFspNativeWritable::foreground_activity() const noexcept {
  return impl_->foreground_epoch.load(std::memory_order_acquire);
}
bool WinFspNativeWritable::foreground_pending() const noexcept {
  return impl_->foreground.load(std::memory_order_acquire)!=0;
}
void WinFspNativeWritable::signal_foreground_for_anchor(bool pending) noexcept {
  impl_->anchor_pending.store(pending,std::memory_order_release);
}
NativeMaintenancePolicy WinFspNativeWritable::group_maintenance_policy() const noexcept {
  return impl_->group_policy;
}
bool WinFspNativeWritable::supports_anchor_search() const noexcept {
  return impl_->info_policy==indexed_file_info;
}
std::optional<NativeManagedForeground> WinFspNativeWritable::managed_foreground() const noexcept {
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(guard)return impl_->session.managed_foreground();
  }catch(...) {}
  return {};
}
bool WinFspNativeWritable::enable_amd_write_demand() noexcept {
  try {
    std::lock_guard guard(impl_->control);
    if(impl_->callbacks_bound || impl_->info_policy!=indexed_file_info ||
        !gpu_lz4_cpu_verification_available())return false;
    const auto selected=impl_->session.managed_foreground();
    if(!selected || !valid_store_io_contract({selected->layout.isolation_unit,true}) ||
        (selected->compression.mode!=StoreCompressionMode::automatic &&
         selected->compression.mode!=StoreCompressionMode::fast) ||
        selected->compression.zstd_level<1 || selected->compression.zstd_level>9)return false;
    if(!impl_->amd_write_demand)impl_->amd_write_demand=std::make_unique<Impl::AmdWriteDemand>();
    return true;
  }catch(...) {return false;}
}
std::optional<NativeAmdWriteDemand> WinFspNativeWritable::take_amd_write_demand(bool from_arrival) noexcept {
  auto& pending=from_arrival?impl_->amd_write_arrival_pending:impl_->amd_write_demand_pending;
  if(!pending.load(std::memory_order_acquire) || foreground_pending())return {};
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(!guard || foreground_pending() || requires_offline() ||
        !pending.exchange(false,std::memory_order_acq_rel))return {};
    const auto& demand=*impl_->amd_write_demand;
    auto observed=demand.by_size[from_arrival?demand.latest_arrival:demand.latest];
    // Arrivals have a source receipt even if this size has too little history
    // to start a worker. Preserve the separate calibrated demand numbering.
    if(from_arrival)observed.sequence=observed.source_sequence=demand.source_sequence;
    if(!impl_->session.matches_managed_foreground(observed.shape.storage))return {};
    const auto first=std::ranges::find_if(demand.sources,[&](const auto& source) {
      return source.range.sequence==observed.source_sequence;
    });
    if(first!=demand.sources.end())
      observed.grouped_candidate=std::ranges::any_of(demand.sources,[&](const auto& source) {
        return source.range.sequence && source.range.sequence<observed.source_sequence &&
            source.range.inode!=first->range.inode;
      });
    return observed;
  }catch(...) {return {};}
}
std::vector<detail::NativeCapturedWrite> WinFspNativeWritable::capture_amd_write_group(
    const NativeAmdWriteDemand& observed,const NativeMaintenanceObservation& resources,
    std::uint64_t now,std::uint64_t epoch,const std::atomic<bool>& stop,NativeWriteCaptureSelection selection,
    std::uint64_t maximum_input_bytes,bool from_arrival) noexcept {
  try {
    const auto& policy=impl_->group_policy;
    const auto allowance=detail::maintenance_resources(resources,now,policy);
    if(!allowance || allowance->cpu_busy || resources.foreground_pending ||
        observed.shape.input_bytes>maximum_input_bytes ||
        !native_amd_cpu_replay_fits(observed.shape.input_bytes,1,allowance->memory_allowance))return {};
    const auto interrupted=[&] {
      return foreground_pending() || foreground_activity()!=epoch || requires_offline() ||
          dispatcher_stopped() || stop.load(std::memory_order_acquire);
    };
    if(interrupted())return {};
    std::array<detail::NativeCommittedWriteRange,Impl::AmdWriteDemand::sizes> ranges{};
    std::array<std::uint64_t,Impl::AmdWriteDemand::sizes> service_times{};
    std::size_t count=0;
    std::unique_ptr<detail::NativeWriteCaptureLease> lease;
    {
      std::unique_lock guard(impl_->control,std::try_to_lock);
      if(!guard || interrupted() || !impl_->may_prepare_read() || !impl_->amd_write_demand)return {};
      auto& demand=*impl_->amd_write_demand;
      const auto& latest=demand.by_size[from_arrival?demand.latest_arrival:demand.latest];
      const auto sequence=from_arrival?demand.source_sequence:latest.sequence;
      const auto source_sequence=from_arrival?demand.source_sequence:latest.source_sequence;
      if(!observed.sequence || sequence!=observed.sequence || source_sequence!=observed.source_sequence ||
          latest.shape!=observed.shape || demand.source_storage!=observed.shape.storage ||
          !impl_->session.matches_managed_foreground(observed.shape.storage))return {};
      const auto fresh=[&](const auto& source) {
        return source.timing.completed_ms<=now && now-source.timing.completed_ms<=2ULL*policy.maximum_cpu_window_ms;
      };
      const auto first=std::ranges::find_if(demand.sources,[&](const auto& source) {
        return source.range.sequence==observed.source_sequence && source.range.bytes==observed.shape.input_bytes && fresh(source);
      });
      if(first==demand.sources.end())return {};
      ranges[0]=first->range;
      service_times[count++]=first->timing.elapsed_ns;
      const bool matching_size=selection==NativeWriteCaptureSelection::matching_size;
      const auto maximum_count=selection==NativeWriteCaptureSelection::single?1:ranges.size();
      for(std::size_t distance=1;distance<=demand.sources.size() && count<maximum_count;++distance) {
        if(interrupted())return {};
        const auto index=(demand.next_source+demand.sources.size()-distance)%demand.sources.size();
        const auto& candidate=demand.sources[index];
        const auto& range=candidate.range;
        if(!range.sequence || range.sequence>=observed.source_sequence || !fresh(candidate) ||
            (matching_size && range.bytes!=observed.shape.input_bytes) ||
            std::ranges::any_of(std::span(ranges).first(count),[&](const auto& chosen) {
              return chosen.inode==range.inode;
            }))continue;
        ranges[count]=range;
        service_times[count++]=candidate.timing.elapsed_ns;
      }
      lease=impl_->session.lease_committed_write_capture();
      if(!lease || interrupted())return {};
      // A fresh attempt consumes its selected receipts. It cannot replay an
      // obsolete observation after failure or foreground cancellation.
      for(auto& source:demand.sources)
        if(std::ranges::any_of(std::span(ranges).first(count),[&](const auto& chosen) {
          return chosen.sequence==source.range.sequence;
        }))source={};
    }
    // Check freshness in the pinned backing before spending the actual grant.
    // The previous CPU service is an estimate. The full quantum is paced.
    const auto budget=(std::max)(service_times.front(),resources.cpu_window_ms*policy.work_share_ppm);
    std::uint64_t bytes=0,service=0;
    std::size_t admitted=0;
    const auto fund=[&](std::size_t index) {
      const auto length=ranges[index].bytes;
      const auto time=service_times[index];
      if(length>maximum_input_bytes-bytes || time>budget-service ||
          !native_amd_cpu_replay_fits(bytes+length,admitted+1,allowance->memory_allowance))return false;
      bytes+=length;
      service+=time;
      ++admitted;
      return true;
    };
    if(!interrupted())return lease->read(std::span(ranges).first(count),fund,interrupted);
  }catch(...) {}
  return {};
}
std::vector<std::byte> WinFspNativeWritable::capture_amd_write_source(
    const NativeAmdWriteDemand& observed,const NativeMaintenanceObservation& resources,
    std::uint64_t now,std::uint64_t epoch,const std::atomic<bool>& stop) noexcept {
  auto result=capture_amd_write_group(observed,resources,now,epoch,stop,NativeWriteCaptureSelection::single);
  if(result.size()==1)return std::move(result.front().bytes);
  return {};
}
void WinFspNativeWritable::cancel_background_maintenance() {
  std::lock_guard guard(impl_->control);
  impl_->maintenance_cancelled=true;
  impl_->capture_dense_append_refusals=false;
  impl_->refused_append_demand.reset();
  impl_->reaper_capacity.reset();
  impl_->read_ahead.reset();
  impl_->read_ahead_sample_target.reset();
  impl_->recovery_demand_sample.reset();
  impl_->prepared_read={};
  impl_->groups.reset();
  if(impl_->memory_backing)impl_->memory_backing->cancel_compaction(impl_->session);
  impl_->session.cancel_persistent_reclamation();
  impl_->session.cancel_directory_backfill();
}
WinFspMaintenanceResult WinFspNativeWritable::advance_background_maintenance(
    const NativeMaintenanceObservation& observed,std::uint64_t now,NativeGroupSearchOpportunity search,
    WinFspMaintenanceContinuation continuation,bool scrub_due) {
  std::unique_lock guard(impl_->control,std::try_to_lock);
  if(!guard || impl_->foreground.load(std::memory_order_acquire)!=0 ||
      (impl_->deferred&&(impl_->deferred->publication_pending_locked() || impl_->deferred->stats_locked().worker_busy)))
    return {WinFspMaintenanceState::busy};
  if((impl_->deferred && !impl_->deferred->stats_locked().retirement_confirmed) ||
      impl_->maintenance_cancelled || requires_offline() || dispatcher_stopped() || impl_->session.poisoned()) {
    impl_->maintenance_cancelled=true;
    impl_->groups.reset();
    if(observed.dense_interior_opportunity)observed.dense_interior_opportunity->scan={};
    return {WinFspMaintenanceState::unavailable};
  }
  const bool indexed=impl_->info_policy==indexed_file_info;
  const auto* interior=observed.dense_interior_opportunity;
  const bool retire_interior=interior && interior->maximum_retired_units.has_value();
  if(observed.dense_refused_append_runs || observed.dense_reaper_backlog_inodes) {
    if(observed.continued || continuation!=WinFspMaintenanceContinuation::none || interior ||
        observed.dense_reclaim_query || search.collect_batch || search.reply || !search.replies.empty() ||
        !search.pending_prefix.empty())return {WinFspMaintenanceState::unavailable};
    return impl_->observe_refused_dense_append(observed,now);
  }
  if(retire_interior && (observed.continued || !search.pending_prefix.empty())) {
    interior->scan={};
    return {WinFspMaintenanceState::unavailable};
  }
  const bool rotation=indexed && impl_->capacity_repair_pending();
  const bool repair=indexed && (rotation || impl_->session.indexed_payload_repair_pending());
  if(!search.pending_prefix.empty()) {
    if(!indexed || repair || impl_->session.retirement_pending() || !impl_->groups || !impl_->groups->active_group() ||
        (observed.continued && continuation!=WinFspMaintenanceContinuation::group))
      return {WinFspMaintenanceState::busy};
    return impl_->advance_groups(observed,now,search);
  }
  const bool scrub=scrub_due && indexed && impl_->session.indexed_payload_scrub_eligible();
  if(interior && !observed.continued) {
    const bool reaping=impl_->session.retirement_pending();
    // A classified refusal lets one explicit offer fund work at the same checkpoint.
    const bool funding_reaper=retire_interior && impl_->current_reaper_refusal();
    if(indexed && !impl_->memory_backing && !repair && !scrub && (!reaping || funding_reaper) &&
        !impl_->session.inactive_image_retirement_ready() &&
        !impl_->session.idle_compaction_preparation_pending() && !impl_->session.idle_compaction_progress() &&
        !impl_->session.persistent_reclamation_pending(NativeVolumeReclaimMode::shorten_packed_tail) &&
        (!impl_->groups || !impl_->groups->active_group()) && !search.collect_batch && !search.reply &&
        search.replies.empty() && !observed.dense_reclaim_query) {
      auto result=impl_->advance_dense_interior_observation(observed,now,*interior);
      if(funding_reaper && result.dense_interior_retirement &&
          result.dense_interior_retirement->progress!=NativeDenseInteriorRetirementProgress::pending)
        impl_->reaper_capacity.reset();
      return result;
    }
    interior->scan={};
    if(retire_interior)return {WinFspMaintenanceState::unavailable};
  }
  if(observed.continued) {
    if(continuation==WinFspMaintenanceContinuation::payload_scrub && scrub && !repair && !impl_->session.retirement_pending())
      return impl_->advance_payload_scrub(observed,now);
    if(continuation==WinFspMaintenanceContinuation::group && !repair && !impl_->session.retirement_pending())
      return impl_->advance_groups(observed,now,search);
    if(!indexed || (continuation!=WinFspMaintenanceContinuation::compaction &&
        continuation!=WinFspMaintenanceContinuation::range_retirement &&
        continuation!=WinFspMaintenanceContinuation::packed_tail_retirement))
      return {WinFspMaintenanceState::busy};
  }
  if(indexed) {
    // An admitted group pins its source image. Complete or retire it before
    // a compaction handoff. Detached-inode reclamation can still invalidate it.
    if(!observed.continued && !repair && !impl_->session.retirement_pending() && impl_->groups && impl_->groups->active_group())
      return impl_->advance_groups(observed,now,search);
    auto storage=impl_->advance_indexed_maintenance(observed,now,rotation,impl_->cold_compaction_allowed(scrub),continuation);
    const auto report_advice=[&](WinFspMaintenanceResult outcome) {
      outcome.dense_reclaim_advice=storage.dense_reclaim_advice;
      outcome.dense_provider_space=storage.dense_provider_space;
      return outcome;
    };
    if(!observed.continued && storage.state==WinFspMaintenanceState::unchanged && !search.reply && search.replies.empty()) {
      const bool backfill=impl_->session.directory_backfill_pending();
      const bool group_pending=impl_->groups && impl_->groups->pending();
      const auto offer_group=[&](WinFspMaintenanceResult result) {
        // A CPU refusal from an optional scan did no backing I/O. Preserve
        // its limit and check the independent budget for pending group work.
        if(group_pending && result.progress.deferral==NativeMaintenanceDeferral::cpu)
          return impl_->advance_groups(observed,now,search);
        return result;
      };
      if(scrub) {
        if(!impl_->scrub_yield || (!group_pending && !backfill))
          return report_advice(offer_group(impl_->advance_payload_scrub(observed,now)));
        impl_->scrub_yield=false;
      }
      if(backfill) {
        if(!impl_->directory_backfill_yield || !group_pending)
          return report_advice(offer_group(impl_->advance_directory_backfill(observed,now)));
        impl_->directory_backfill_yield=false;
      }
      if(impl_->session.deferred_advice_pending() && !search.collect_batch && !search.maximum_members &&
          search.pending_prefix.empty())
        return report_advice(impl_->advance_deferred_advice(observed,now));
    }
    if(observed.continued || (storage.state!=WinFspMaintenanceState::unchanged &&
        (storage.progress.deferral!=NativeMaintenanceDeferral::other_maintenance || !impl_->groups || !impl_->groups->pending()))) {
      if(impl_->groups) {
        auto progress=impl_->groups->progress();
        progress.phase=storage.progress.phase;progress.deferral=storage.progress.deferral;
        progress.next_opportunity_delay_ms=storage.progress.next_opportunity_delay_ms;
        storage.progress=progress;
      }
      return storage;
    }
    return report_advice(impl_->advance_groups(observed,now,search));
  }
  return impl_->advance_groups(observed,now,search);
}
HostedVolumeMaintenanceResult WinFspNativeWritable::recompress_managed_hosted(
    std::shared_ptr<StoreByteIo> target,StoreIdentity next,StoreCompressionOptions candidate) {

  std::lock_guard guard(impl_->control);
  if(requires_offline() || dispatcher_stopped() || (impl_->deferred&&impl_->deferred->publication_pending_locked()))
    throw std::runtime_error("mounted session is unavailable for maintenance");
  try {
    return {impl_->session.recompress_volume(std::move(target),next,candidate),false};
  }catch(...) {
    if(!impl_->session.poisoned())throw;
    // The callback guard stays held. No callback sees an unverified image or
    // loses its open context while the one explicit CPU recovery is attempted.
    try{return {impl_->session.recover_volume(),true};}
    catch(...){impl_->offline.store(true,std::memory_order_release);throw;}
  }
}
HostedIdleMaintenanceResult WinFspNativeWritable::begin_idle_recompression_hosted(
    std::shared_ptr<StoreByteIo> target,StoreIdentity next,StoreCompressionOptions candidate) {

  return impl_->idle([&]{
    return HostedIdleMaintenanceResult{impl_->session.begin_idle_recompression(std::move(target),next,candidate)?
        HostedIdleMaintenanceState::begun:HostedIdleMaintenanceState::suppressed};
  });
}
HostedIdleMaintenanceResult WinFspNativeWritable::idle_recompression_hosted(HostedIdleMaintenanceAction action) {

  return impl_->idle([&]() -> HostedIdleMaintenanceResult {
    using State=HostedIdleMaintenanceState;
    using Progress=NativeFileSession::RecompressionProgress;
    switch(action) {
      case HostedIdleMaintenanceAction::copy:
        switch(impl_->session.advance_recompression()) {
          case Progress::copying:return {State::copying};
          case Progress::ready:return {State::ready};
          case Progress::stale:return {State::stale};
          case Progress::declined:return {State::unchanged};
        }
        break;
      case HostedIdleMaintenanceAction::publish:
        if(auto next=impl_->session.publish_idle_recompression())return {State::published,*next};
        return {State::unchanged};
    }
    throw std::invalid_argument("unknown idle maintenance action");
  });
}
void WinFspNativeWritable::enable_deferred_writes_hosted(NativeDeferredWriteOptions options){
  std::lock_guard guard(impl_->control);
  if(impl_->callbacks_bound || impl_->deferred || impl_->deferred_admission_closed ||
      impl_->foreground.load(std::memory_order_acquire))
    throw std::runtime_error("deferred writes require an unbound, unconfigured adapter");
  impl_->install_deferred_locked(std::move(options));
}
NativeDeferredActivation WinFspNativeWritable::activate_qualified_deferred_writes(
    NativeDeferredWriteOptions& options) noexcept {
  using Result=NativeDeferredActivation;
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(!guard || impl_->foreground.load(std::memory_order_acquire))return Result::busy;
    if(!impl_->callbacks_bound || !impl_->maintenance_event || maintenance_event_failed() ||
        impl_->deferred || impl_->deferred_admission_closed || requires_offline() || dispatcher_stopped() ||
        !options.measured_shape || !options.allow_gpu || !options.workload_qualified ||
        !options.helper_independent || options.expected!=WorkerExecution::hip || !options.cost.qualified ||
        !options.matches_controller_route() || !valid_process_budget(options.budget) ||
        !options.deadline_ms || options.deadline_ms>options.budget.timeout_ms ||
        !gpu_lz4_cpu_verification_available())return Result::refused;
    const auto& shape=*options.measured_shape;
    const auto& health=*options.controller_health;
    if(impl_->info_policy!=indexed_file_info || shape.input_bytes<kNativeExtentBytes ||
        shape.input_bytes%kNativeExtentBytes || shape.input_bytes>native_windows_write_limit(impl_->info_policy) ||
        !impl_->session.matches_managed_foreground(shape.storage) ||
        !health.supervisor_quiescent || options.cost.configuration!=health.configuration ||
        options.cost.recovery_generation!=health.recovery_generation ||
        !NativeDeferredWriteService::measured_write_funded(options,health,health.memory.captured_ms))
      return Result::refused;
    impl_->install_deferred_locked(std::move(options));
    return Result::active;
  }catch(...) {return Result::refused;}
}
void WinFspNativeWritable::publish_deferred_health_hosted(const GpuHealthEvidence& health){
  std::lock_guard guard(impl_->control);
  if(!impl_->deferred)throw std::runtime_error("deferred writes are not configured");
  impl_->deferred->publish_locked(health);
}
NativeDeferredWriteStats WinFspNativeWritable::deferred_write_stats() const{
  std::lock_guard guard(impl_->control);
  return impl_->deferred?impl_->deferred->stats_locked():NativeDeferredWriteStats{};
}
std::optional<NativeUniformWriteResult> WinFspNativeWritable::deferred_write_receipt() const {
  std::lock_guard guard(impl_->control);
  return impl_->deferred?impl_->deferred->completion_receipt_locked():std::nullopt;
}
NativeDeferredStop WinFspNativeWritable::stop_deferred_writes_hosted(){
  // Owned-resource cleanup must not depend on mutable environment flags.
  NativeDeferredWriteService* service;
  {
    std::lock_guard guard(impl_->control);
    impl_->deferred_admission_closed=true;
    service=impl_->deferred.get();
  }
  return service?service->stop():NativeDeferredStop::quiescent;
}
bool WinFspNativeWritable::capture_native_lz4_read(PVOID context,std::uint64_t offset,
    std::size_t maximum_encoded,detail::NativeLz4CapturedFrame& out) noexcept {
  out={};
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(!guard || !maximum_encoded || impl_->info_policy!=indexed_file_info || !impl_->may_prepare_read())return false;
    const auto& slot=impl_->resolve(context);
    return !slot.provisional && !slot.awaiting_overwrite &&
        impl_->session.capture_native_lz4(slot.handle,offset,maximum_encoded,out);
  }catch(...) {return false;}
}
bool WinFspNativeWritable::publish_native_lz4_reads(std::unique_ptr<detail::NativeLz4ReadyReads>& results) noexcept {
  try {
    std::unique_ptr<detail::NativeLz4ReadyReads> retired;
    {
      std::unique_lock guard(impl_->control,std::try_to_lock);
      if(!guard || !results || impl_->info_policy!=indexed_file_info || requires_offline() || dispatcher_stopped())
        return false;
      retired=std::exchange(impl_->native_lz4_reads,std::move(results));
    }
    return true;
  }catch(...) {return false;}
}
std::size_t WinFspNativeWritable::native_lz4_read_hits() const {
  std::lock_guard guard(impl_->control);
  return impl_->native_lz4_reads?impl_->native_lz4_reads->consumed():0;
}
bool WinFspNativeWritable::enable_native_lz4_read_ahead() {
  std::lock_guard guard(impl_->control);
  if(impl_->callbacks_bound || impl_->maintenance_cancelled || impl_->info_policy!=indexed_file_info ||
      !impl_->session.supports_leased_lz4_capture())return false;
  impl_->read_ahead_enabled=true;
  return true;
}
bool WinFspNativeWritable::native_lz4_read_ahead_pending() const noexcept {
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    return guard && impl_->read_ahead_pending() && impl_->may_prepare_read();
  }catch(...) {return false;}
}
std::optional<std::uint64_t> WinFspNativeWritable::take_native_lz4_read_ahead_sample(std::uint64_t epoch) noexcept {
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(guard && impl_->may_prepare_read() && foreground_activity()==epoch && impl_->read_ahead_pending()) {
      auto cost=std::exchange(impl_->read_ahead->demand_cost_ns,std::uint64_t{0});
      const auto& recovery=impl_->recovery_demand_sample;
      if(recovery && recovery->token==impl_->read_ahead->token) {
        cost=(std::max)(cost,recovery->cost_ns);
        impl_->recovery_demand_sample.reset();
      }
      if(cost && impl_->file_profile)impl_->file_read_ahead_seeded=true;
      return cost;
    }
  }catch(...) {}
  return {};
}
std::optional<detail::VolumeFileProfile> WinFspNativeWritable::attached_file_profile() const noexcept {
  return impl_->file_profile;
}
bool WinFspNativeWritable::advance_native_lz4_read_ahead(
    const NativeMaintenanceObservation& observed,std::uint64_t now,std::uint64_t epoch,
    const std::atomic<bool>* stop_requested) noexcept {
  const std::atomic<bool> running{false};
  const auto& stopped=stop_requested?*stop_requested:running;
  auto work=capture_native_lz4_read_ahead(observed,now,epoch,stopped);
  return work && prepare_captured_native_lz4_read(*work,stopped);
}

std::optional<WinFspReadAheadWork> WinFspNativeWritable::capture_native_lz4_read_ahead(
    const NativeMaintenanceObservation& observed,std::uint64_t now,std::uint64_t epoch,
    const std::atomic<bool>& stop_requested,
    const std::function<void(const WinFspReadAheadWork&)>& before_group_capture,
    WinFspGroupReadWindow group_window,WinFspLz4ReadWindow lz4_window) noexcept {
  try {
    const auto resources=detail::maintenance_resources(observed,now,impl_->group_policy);
    constexpr auto frame_bytes=kNativeExtentBytes+detail::kIndexedExtentHeaderBytes;
    // Charge the pinned query scratch and both versions of each admitted frame.
    constexpr auto scratch_bytes=4ULL*kStoreCommitUnit+detail::kStoreDecoderMemoryCap;
    constexpr auto bytes_per_frame=2ULL*frame_bytes+2ULL*sizeof(detail::NativeLz4CapturedFrame);
    if(!resources || resources->cpu_busy || resources->memory_allowance<scratch_bytes+bytes_per_frame ||
        observed.foreground_pending || stop_requested.load(std::memory_order_acquire))return {};
    const auto available_frames=(resources->memory_allowance-scratch_bytes)/bytes_per_frame;
    if(impl_->read_ahead_active.exchange(true,std::memory_order_acq_rel))return {};
    struct ReleaseCapture {
      std::atomic<bool>& active;
      ~ReleaseCapture(){active.store(false,std::memory_order_release);}
    } release{impl_->read_ahead_active};
    std::unique_ptr<detail::NativeLz4CaptureLease> lease;
    std::unique_ptr<detail::NativeGroupCaptureLease> group_lease;
    WinFspReadAheadWork work;
    {
      std::unique_lock guard(impl_->control,std::try_to_lock);
      if(!guard || !impl_->may_prepare_read() || foreground_activity()!=epoch || !impl_->read_ahead_pending() ||
          observed.sequence<=impl_->last_read_ahead_observation)return {};
      impl_->last_read_ahead_observation=observed.sequence;
      const auto target=*std::exchange(impl_->read_ahead,std::nullopt);
      const auto& slot=impl_->resolve(reinterpret_cast<PVOID>(target.token));
      if(slot.provisional || slot.awaiting_overwrite)return {};
      const auto immediate_frames=(std::min)(std::uint64_t{target.bytes}/kNativeExtentBytes,available_frames);
      work={this,target.token,target.offset,epoch,static_cast<std::uint32_t>(immediate_frames*kNativeExtentBytes)};
      work.hint_created_ms=target.created_ms;
      work.observed_lead_ms=target.observed_lead_ms;
      work.stream_revision=slot.read_revision;
      work.sequential_since=slot.last_read.sequential_since;
      work.checkpoint=impl_->session.read_ahead_checkpoint();
      if(!work.stream_revision || !work.checkpoint.second)return {};
      if(target.tiled) {
        detail::plan_group_read_window(work,group_window,target.consecutive_group_bytes/kNativeExtentBytes,
            available_frames,work.bytes==target.bytes?target.aligned_group_gap_ms:0,now);
        group_lease=impl_->session.lease_native_group_capture(slot.handle,work.offset);
      }
      else {
        detail::plan_lz4_read_window(work,lz4_window,target.consecutive_aligned_bytes/kNativeExtentBytes,
            available_frames,work.bytes==target.bytes?target.observed_lead_ms:0,now);
        lease=impl_->session.lease_native_lz4_capture(slot.handle,work.offset,frame_bytes);
      }
    }
    const auto interrupted=[&]{
      return foreground_pending() || foreground_activity()!=epoch ||
          impl_->stopped.load(std::memory_order_acquire) || impl_->offline.load(std::memory_order_acquire) ||
          stop_requested.load(std::memory_order_acquire);
    };
    if((!lease && !group_lease) || interrupted())return {};
    if(group_lease) {
      if(before_group_capture)before_group_capture(work);
      const auto grant=(std::min<std::uint64_t>)(resources->memory_allowance-scratch_bytes,
          std::uint64_t{4}*kNativeMaxReadBytes);
      work.groups=group_lease->capture(work.bytes,static_cast<std::size_t>(grant),interrupted);
    }else {
      const auto frame_grant=static_cast<std::size_t>(work.bytes/kNativeExtentBytes)*2*frame_bytes;
      work.frames=lease->capture_range(work.bytes,frame_grant,interrupted,&work.metadata,
          work.lz4_prefix.bytes?&work.lz4_prefix:nullptr);
    }
    if((work.frames.empty() && !work.groups) || interrupted())return {};
    return work;
  }catch(...) {return {};}
}

WinFspReadAheadState WinFspNativeWritable::read_ahead_state(const WinFspReadAheadWork& work) const noexcept {
  using State=WinFspReadAheadState;
  if(work.owner!=this || requires_offline() || dispatcher_stopped())return State::superseded;
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(!guard || foreground_pending())return State::busy;
    bool demand_served=false;
    if(!impl_->current_read_target(work,&demand_served))
      return demand_served?State::demand_served:State::superseded;
    return impl_->may_prepare_read()?State::current:State::busy;
  }catch(...) {return State::superseded;}
}

WinFspReadAheadState WinFspNativeWritable::group_preparation_state(const WinFspReadAheadWork& work,
    std::uint64_t now) const noexcept {
  using State=WinFspReadAheadState;
  if(work.owner!=this || !work.sequential_since || requires_offline() || dispatcher_stopped())return State::superseded;
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(!guard || foreground_pending())return work.has_read_lead(1,now)?State::busy:State::superseded;
    const auto& hint=impl_->read_ahead;
    if(!impl_->may_prepare_read() || !impl_->read_ahead_pending() || !hint->tiled || hint->token!=work.token ||
        work.checkpoint!=impl_->session.read_ahead_checkpoint() || now<hint->created_ms ||
        now-hint->created_ms>=hint->observed_lead_ms)return State::superseded;
    const auto slot=std::ranges::find(impl_->slots,work.token,&Impl::Slot::token);
    if(slot==impl_->slots.end() || slot->provisional || slot->awaiting_overwrite ||
        slot->last_read.sequential_since!=work.sequential_since || slot->read_revision<=work.stream_revision)
      return State::superseded;
    return State::current;
  }catch(...) {return State::superseded;}
}

bool WinFspNativeWritable::publish_read_ahead(WinFspReadAheadWork& work,
    std::unique_ptr<detail::NativeLz4ReadyReads>&& lz4,std::unique_ptr<detail::NativeGroupReadyReads>&& groups,
    const std::atomic<bool>& stop_requested,bool device_groups) noexcept {
  try {
    if(work.owner!=this || (groups?lz4 || !groups->pending():!lz4 || !lz4->pending()))return false;
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(!guard || !impl_->may_prepare_read() ||
        stop_requested.load(std::memory_order_acquire) ||
        (impl_->native_lz4_reads && impl_->native_lz4_reads->pending()))return false;
    const auto* slot=impl_->current_read_target(work);
    if(!slot)return false;
    if(slot->read_revision!=work.stream_revision) {
      if(groups) {
        groups->discard_before(slot->last_read.end);
        if(!groups->pending())return false;
      }
      if(impl_->read_ahead && impl_->read_ahead->token==work.token)impl_->read_ahead.reset();
    }
    if(lz4)lz4->keep_metadata(std::move(work.metadata));
    if(groups) {
      auto& usage=device_groups?impl_->group_delivery.amd:impl_->group_delivery.cpu;
      usage.published_bytes+=(std::min)(groups->pending_bytes(),
          (std::numeric_limits<std::uint64_t>::max)()-usage.published_bytes);
    }
    impl_->prepared_read={{work.token,work.offset,work.bytes},std::move(lz4),std::move(groups),work.checkpoint,device_groups};
    return true;
  }catch(...) {return false;}
}

bool WinFspNativeWritable::prepare_captured_native_lz4_read(WinFspReadAheadWork& work,
    const std::atomic<bool>& stop_requested) noexcept {
  try {
    const auto interrupted=[&]{
      return foreground_pending() || foreground_activity()!=work.foreground_epoch ||
          impl_->stopped.load(std::memory_order_acquire) || impl_->offline.load(std::memory_order_acquire) ||
          stop_requested.load(std::memory_order_acquire);
    };
    if(work.owner!=this || work.later_lz4_range || interrupted())return false;
    if(work.groups)
      return publish_read_ahead(work,{},detail::NativeGroupReadyReads::decode_captured(*work.groups,interrupted),stop_requested);
    auto frames=std::span<const detail::NativeLz4CapturedFrame>(work.frames);
    if(work.lz4_prefix.bytes) {
      // A refused GPU batch must not widen background CPU decoding.
      work.bytes=work.lz4_prefix.bytes;
      frames=frames.first((std::min)(frames.size(),work.lz4_prefix.frames));
    }
    return publish_read_ahead(work,detail::NativeLz4ReadyReads::decode_captured(frames,interrupted),{},stop_requested);
  }catch(...) {return false;}
}
void WinFspNativeWritable::discard_native_lz4_read_ahead(std::uint64_t epoch,bool measure_demand) noexcept {
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(!guard || foreground_pending() || foreground_activity()!=epoch || !impl_->read_ahead)return;
    if(measure_demand)impl_->read_ahead_sample_target=impl_->read_ahead;
    impl_->read_ahead.reset();
  }catch(...) {}
}
std::optional<WinFspGroupReadDelivery> WinFspNativeWritable::group_read_delivery() const noexcept {
  try {
    std::unique_lock guard(impl_->control,std::try_to_lock);
    if(!guard || !impl_->read_ahead_enabled)return {};
    auto result=impl_->group_delivery;
    const auto& prepared=impl_->prepared_read;
    if(prepared.groups && impl_->read_checkpoint_matches(prepared.checkpoint,true)) {
      auto& usage=prepared.device_groups?result.amd:result.cpu;
      usage.pending_bytes=prepared.groups->pending_bytes();
    }
    return result;
  }catch(...) {return {};}
}
std::uint64_t WinFspNativeWritable::native_lz4_read_ahead_hits() const {
  std::lock_guard guard(impl_->control);
  return impl_->read_ahead_hits;
}
void WinFspNativeWritable::bind_callbacks(FSP_FILE_SYSTEM& fs,WinFspOriginQuery query) noexcept{
  impl_->origin.bind(query);fs.UserContext=impl_.get();
  impl_->callbacks_bound.store(true,std::memory_order_release);
}
bool WinFspNativeWritable::self_origin_rejected() const noexcept{return impl_->origin.self_rejected();}
bool WinFspNativeWritable::requires_offline() const noexcept{return impl_->offline.load(std::memory_order_acquire);}
bool WinFspNativeWritable::dispatcher_stopped() const noexcept{return impl_->stopped.load(std::memory_order_acquire)!=0;}
bool WinFspNativeWritable::dispatcher_stopped_unexpectedly() const noexcept{return impl_->stopped.load(std::memory_order_acquire)==2;}
NativeSessionStats WinFspNativeWritable::stats() const{std::lock_guard guard(impl_->control);return impl_->session.stats();}
NativeFilesystemSnapshot WinFspNativeWritable::snapshot() const{std::lock_guard guard(impl_->control);return impl_->session.snapshot();}
bool WinFspNativeWritable::mount_names_supported() const {
  if(impl_->info_policy!=indexed_file_info)return true;
  static const bool supported=indexed_windows_names_match();
  return supported;
}
FSP_FSCTL_VOLUME_PARAMS WinFspNativeWritable::parameters() const noexcept {
  FSP_FSCTL_VOLUME_PARAMS p{};p.Version=sizeof(p);p.SectorSize=512;p.SectorsPerAllocationUnit=8;
  p.MaxComponentLength=impl_->info_policy==indexed_file_info?static_cast<UINT16>(detail::kIndexedNameUnits):100;
  p.VolumeCreationTime=impl_->created;p.VolumeSerialNumber=impl_->serial;p.IrpCapacity=100;
  p.FileInfoTimeout=0;p.PostCleanupWhenModifiedOnly=0;p.PostDispositionWhenNecessaryOnly=0;
  p.FlushAndPurgeOnCleanup=1;p.SupportsPosixUnlinkRename=0;p.CasePreservedNames=1;p.PersistentAcls=1;
  p.UmFileContextIsUserContext2=1;p.ReadOnlyVolume=0;
  constexpr wchar_t name[]=L"FlitzFS";std::memcpy(p.FileSystemName,name,sizeof(name));return p;
}
const FSP_FILE_SYSTEM_INTERFACE& WinFspNativeWritable::callbacks() noexcept {
  static const auto table=[] {
    FSP_FILE_SYSTEM_INTERFACE t{};t.GetVolumeInfo=Impl::volume;t.GetSecurityByName=Impl::security_by_name;
    t.Create=Impl::create;t.Open=Impl::open;t.Overwrite=Impl::overwrite;t.Cleanup=Impl::cleanup;t.Close=Impl::close;
    t.Read=Impl::read;t.Write=Impl::write;t.GetFileInfo=Impl::get_info;t.SetFileSize=Impl::size;t.Flush=Impl::flush;
    t.SetDelete=Impl::set_delete;t.SetBasicInfo=Impl::basic;t.Rename=Impl::rename;t.GetSecurity=Impl::get_security;
    t.ReadDirectory=Impl::directory;
    t.DispatcherStopped=[](FSP_FILE_SYSTEM* fs,BOOLEAN normal) {
      if(fs&&fs->UserContext){auto& self=*static_cast<Impl*>(fs->UserContext);unsigned expected=0;
        self.stopped.compare_exchange_strong(expected,normal?1U:2U,std::memory_order_acq_rel);self.signal_maintenance();}
    };
    t.SetVolumeLabel=[](FSP_FILE_SYSTEM*,PWSTR,FSP_FSCTL_VOLUME_INFO*)->NTSTATUS{return STATUS_INVALID_DEVICE_REQUEST;};
    t.SetSecurity=Impl::set_security;
    return t;
  }();return table;
}
}
