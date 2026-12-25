// Hosted H2/H3/H5/H6/H7 only: real stock fixed VHD attachment over the fixed carrier.
// Never a normal CLI/storage or owner-host mount path.
#include "windows/fixed_carrier_dokan.hpp"
#include "store_file.hpp"
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
#include "blake3.h"
#endif
#include <bcrypt.h>
#include <objbase.h>
// This sole hosted fixture TU instantiates the SDK's named vendor GUID.
#include <initguid.h>
#include <virtdisk.h>
#undef INITGUID
#include <guiddef.h>
#include <winioctl.h>
#include <aclapi.h>
#include "windows/fixed_carrier_vhd.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <exception>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
namespace fs=std::filesystem;
using Bytes=std::vector<std::byte>;

constexpr std::uint64_t image_bytes=64ULL*1024*1024;
constexpr std::uint64_t backing_limit=2ULL*1024*1024*1024;
constexpr std::uint64_t seed_bytes=image_bytes+512;
constexpr std::uint32_t piece=1024*1024;
// Explicit test-only failure contract. Faults below are injected before an
// ordinary backing operation. Real successful Win32 flushes are observed;
// this is NOT a qualification of the physical medium's power-loss unit.
constexpr StoreIoContract fixture_contract{4096,true,false,false};
constexpr PagedStoreLimits limits{backing_limit};
constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,6,true};
constexpr std::string_view internal_name="carrier.vhd";
constexpr std::wstring_view guest_name=L"flitz-owned-baseline.bin";
const char* phase="host";
bool matrix_suite=false;
bool compaction_suite=false;
bool seed_suite=false;
bool h7_suite=false;
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
std::wstring h6_volume_root;
#endif
const char* suite_tag() noexcept {
  return h7_suite?"H7":seed_suite?"H6":compaction_suite?"H5":matrix_suite?"H3":"H2";
}

void need(bool good,const char* why) {
  if(!good){
    // Fixed call-site reasons only; never paths, token identity or exception text.
    if(matrix_suite)std::cerr<<"H3_CHECK_REFUSED phase="<<phase<<" check=\""<<why<<"\""<<std::endl;
    throw std::runtime_error(why);
  }
}
// The maintained controller reports fixed operation and refusal enums only.
// Existing successful Win32 observations retain their exact prior grammar.
void vhd_observer(FixedVhdOperation operation,DWORD code,FixedVhdRefusal reason) noexcept {
  try{
    const auto name=fixed_vhd_operation_name(operation);
    if(reason==FixedVhdRefusal::none||reason==FixedVhdRefusal::api){
      std::cout<<"H2_VIRTUAL_DISK phase="<<phase<<" operation="<<name<<" code="<<code<<std::endl;
      if(code!=ERROR_SUCCESS)
        std::cerr<<"H2_WIN32_REFUSAL phase="<<phase<<" operation="<<name<<" code="<<code<<"\n";
    }else{
      std::cerr<<"H8_VHD_REFUSAL phase="<<phase<<" operation="<<name<<" code="<<code
               <<" reason="<<static_cast<unsigned>(reason)<<std::endl;
    }
  }catch(...){}
}
// Hosted inert directed controls. All prospective paths are absent under the
// exact owned stage, and every refusal is expected before a stock VHD call.
enum class H8Attempt { open, attach, detach, close_probe, bind };
struct H8InertRow {
  FixedVhdOperation operation{};
  DWORD code=0;
  FixedVhdRefusal reason{};
};
struct H8InertAudit {
  std::array<H8InertRow,2> rows{};
  std::size_t count=0;
  unsigned stock_api_observations=0;
  bool overflow=false;
};
thread_local H8InertAudit* h8_inert_audit=nullptr;
void h8_inert_observer(FixedVhdOperation operation,DWORD code,FixedVhdRefusal reason) noexcept {
  auto* audit=h8_inert_audit;
  if(!audit)return;
  if(reason==FixedVhdRefusal::none||reason==FixedVhdRefusal::api)++audit->stock_api_observations;
  if(audit->count==audit->rows.size()){audit->overflow=true;return;}
  audit->rows[audit->count++]={operation,code,reason};
}
void h8_preflight_refusals(const fs::path& stage,const GUID& id,std::wstring_view volume,
                          std::uint64_t offset,std::uint64_t length) {
  using Role=FixedVhdRole;
  using Op=FixedVhdOperation;
  using Why=FixedVhdRefusal;
  const auto absent=stage/L"mount-rw";
  const auto carrier=absent/L"carrier.vhd";
  const auto stock=absent/L"authored-empty-fixed.vhd";
  const FixedVhdGeometry expected{id,image_bytes,512};
  struct Trial {
    fs::path path;
    Role role;
    FixedVhdGeometry geometry;
    H8Attempt attempt;
    Op operation;
    Why reason;
  };
  const std::array<Trial,9> trials{{
    {carrier,Role::carrier,expected,H8Attempt::attach,Op::attach,Why::state},
    {carrier,Role::carrier,expected,H8Attempt::detach,Op::detach,Why::state},
    {stock,Role::detached_stock_probe,expected,H8Attempt::close_probe,Op::close_probe,Why::state},
    {carrier,Role::carrier,expected,H8Attempt::bind,Op::volume,Why::state},
    {absent/L"not-carrier.vhd",Role::carrier,expected,H8Attempt::open,Op::open,Why::path},
    {carrier,Role::carrier,{GUID_NULL,image_bytes,512},H8Attempt::open,Op::identifier,Why::identity},
    {carrier,Role::carrier,{id,image_bytes,4096},H8Attempt::open,Op::geometry,Why::geometry},
    {carrier,Role::carrier,{id,image_bytes+1,512},H8Attempt::open,Op::geometry,Why::geometry},
    {stock,static_cast<Role>(255),expected,H8Attempt::open,Op::open,Why::path}
  }};
  for(const auto& trial:trials){
    H8InertAudit audit;
    need(h8_inert_audit==nullptr,"H8 isolated inert observer");
    struct ResetAudit { ~ResetAudit(){h8_inert_audit=nullptr;} } reset_audit;
    h8_inert_audit=&audit;
    FixedVhdConnection connection(trial.path,trial.role,trial.geometry,true,h8_inert_observer);
    need(connection.state()==FixedVhdState::fresh,"H8 initial fresh state");
    const auto refusal=[&](auto&& operation,Op expected_op,Why expected_reason){
      bool exact=false;
      try{operation();}
      catch(const FixedVhdError& e){
        exact=e.operation()==expected_op&&e.reason()==expected_reason&&e.code()==ERROR_INVALID_DATA;
      }
      need(exact&&connection.state()==FixedVhdState::unknown,"H8 exact sticky refusal");
    };
    refusal([&]{
      switch(trial.attempt){
        case H8Attempt::open:connection.open();break;
        case H8Attempt::attach:connection.attach();break;
        case H8Attempt::detach:connection.detach();break;
        case H8Attempt::close_probe:connection.close_probe();break;
        case H8Attempt::bind:connection.bind_ntfs(volume,offset,length,L"FLITZP0");break;
      }
    },trial.operation,trial.reason);
    refusal([&]{connection.open();},Op::open,Why::state);
    need(!audit.overflow&&audit.count==2&&audit.stock_api_observations==0&&
         audit.rows[0].operation==trial.operation&&audit.rows[0].code==ERROR_INVALID_DATA&&
         audit.rows[0].reason==trial.reason&&audit.rows[1].operation==Op::open&&
         audit.rows[1].code==ERROR_INVALID_DATA&&audit.rows[1].reason==Why::state,
         "H8 exact two semantic refusal rows with no stock API observation");
  }
  std::cout<<"H8_INERT_ADMISSION state=PASS cases=9 attempts=18 stock_api_observations=0"
           <<" sticky_unknown=YES mount=NO"<<std::endl;
}
// All observations below are authored values; none performs a native API,
// process, transport, mount or storage operation. Only the exact state and
// receipt admission logic is exercised. Native H8A arms remain separate.
void h8b_inert_worker_retirement() {
  using Phase=FixedCarrierRetirementPhase;
  using Result=FixedCarrierRetirementResult;
  using Mode=FixedCarrierRetirementMode;
  using Fault=FixedCarrierRetirementFault;
  using Drain=FixedCarrierRetirementDrain;
  using Exit=FixedCarrierWorkerExit;
  FixedCarrierRetirementBinding binding;
  binding.lease.attempt[0]=std::byte{1};
  binding.lease.worker=101;binding.lease.supervisor=102;binding.lease.backing=103;
  binding.initial.image[0]=std::byte{2};binding.initial.inode=3;
  binding.initial.sequence=7;binding.initial.generation=14;binding.initial.data_bytes=image_bytes;
  binding.initial.trailer[0]=std::byte{3};
  binding.disk.identifier=GUID{0x81724311U,0x5221U,0x3713U,{1,2,3,4,5,6,7,8}};
  binding.disk.bytes=image_bytes;
  Digest digest{},terminal{};digest[0]=std::byte{4};terminal[0]=std::byte{5};

  // Each negative advances only the same preceding sequence of valid
  // authored observations. It then verifies the exact sticky UNKNOWN
  // result and refusal of a later otherwise-correct transition.
  enum class Defect {
    none, bad_lease, bad_geometry, bad_binding, bad_mode,
    wrong_order, foreign_attach, wrong_attach_state, wrong_attach_disk, unbound_volume,
    external_hold, duplicate_attach,
    guest_live, wrong_frontier, rolled_frontier, half_advance, wrong_readonly, unknown_fault,
    active_vhd, unclosed_vhd, bad_busy, bad_pending, bad_cleaned, bad_close,
    drain_fault, drain_regression, drain_ceiling,
    unconfirmed_remove, unconfirmed_wait, provider_running, unclosed_provider, still_mounted,
    lifecycle_fault, cross_context, incomplete_audit, audit_limit,
    nonzero_close, bad_checkpoint, fenced_healthy, wrong_receipt, fault_as_healthy,
    missing_fault, wrong_fault_receipt, empty_receipt,
    early_exit, forced_exit, cancelled_exit, bad_exit, foreign_worker, supervisor_live,
    incomplete_transport, wrong_final_receipt, cold_not_independent, cold_unhealthy,
    cold_pending, cold_partial, cold_future, cold_wrong_image, cold_wrong_footer, cold_wrong_digest
  };
  constexpr std::array negatives{
    Defect::bad_lease,Defect::bad_geometry,Defect::bad_binding,Defect::bad_mode,
    Defect::wrong_order,Defect::foreign_attach,Defect::wrong_attach_state,Defect::wrong_attach_disk,
    Defect::unbound_volume,Defect::external_hold,Defect::duplicate_attach,Defect::guest_live,
    Defect::wrong_frontier,Defect::rolled_frontier,
    Defect::half_advance,Defect::wrong_readonly,Defect::unknown_fault,Defect::active_vhd,
    Defect::unclosed_vhd,Defect::bad_busy,Defect::bad_pending,Defect::bad_cleaned,
    Defect::bad_close,Defect::drain_fault,Defect::drain_regression,Defect::drain_ceiling,
    Defect::unconfirmed_remove,Defect::unconfirmed_wait,Defect::provider_running,
    Defect::unclosed_provider,Defect::still_mounted,Defect::lifecycle_fault,
    Defect::cross_context,Defect::incomplete_audit,Defect::audit_limit,Defect::nonzero_close,
    Defect::bad_checkpoint,Defect::fenced_healthy,Defect::wrong_receipt,Defect::fault_as_healthy,
    Defect::missing_fault,Defect::wrong_fault_receipt,Defect::empty_receipt,Defect::early_exit,
    Defect::forced_exit,Defect::cancelled_exit,Defect::bad_exit,Defect::foreign_worker,
    Defect::supervisor_live,Defect::incomplete_transport,Defect::wrong_final_receipt,
    Defect::cold_not_independent,Defect::cold_unhealthy,Defect::cold_pending,Defect::cold_partial,
    Defect::cold_future,Defect::cold_wrong_image,Defect::cold_wrong_footer,Defect::cold_wrong_digest};
  static_assert(negatives.size()==59);
  const auto exercise=[&](Mode mode,Fault fault,Defect defect) {
    auto admitted=binding;admitted.mode=mode;
    if(defect==Defect::bad_lease)admitted.lease.supervisor=admitted.lease.worker;
    if(defect==Defect::bad_geometry)admitted.disk.logical_sector=4096;
    if(defect==Defect::bad_binding)admitted.initial.inode=0;
    if(defect==Defect::bad_mode)admitted.mode=static_cast<Mode>(255);
    FixedCarrierWorkerRetirement trial(admitted);
    const auto lease=binding.lease;
    const auto expect_unknown=[&] {
      need(trial.phase()==Phase::unknown&&!trial.take_result(),"H8B unknown must retain custody");
      need(trial.attached(lease,binding.disk,FixedVhdState::attached,true,true,false,false)==
               Result::refused&&trial.phase()==Phase::unknown&&!trial.take_result(),
           "H8B unknown cannot become successor");
    };
    if(trial.phase()==Phase::unknown){expect_unknown();return;}
    const auto expected_refusal=[&] {
      switch(defect){
        case Defect::foreign_attach:case Defect::wrong_attach_state:case Defect::wrong_attach_disk:
        case Defect::unbound_volume:return Phase::attached;
        case Defect::guest_live:case Defect::wrong_frontier:case Defect::rolled_frontier:
        case Defect::half_advance:case Defect::wrong_readonly:case Defect::unknown_fault:
          return Phase::stop_requested;
        case Defect::active_vhd:case Defect::unclosed_vhd:return Phase::vhd_retired;
        case Defect::drain_regression:return Phase::drained;
        case Defect::unconfirmed_remove:case Defect::unconfirmed_wait:case Defect::provider_running:
        case Defect::unclosed_provider:case Defect::still_mounted:case Defect::lifecycle_fault:
        case Defect::cross_context:case Defect::incomplete_audit:case Defect::audit_limit:
          return Phase::provider_retired;
        case Defect::nonzero_close:case Defect::bad_checkpoint:case Defect::fenced_healthy:
        case Defect::wrong_receipt:case Defect::fault_as_healthy:case Defect::missing_fault:
        case Defect::wrong_fault_receipt:case Defect::empty_receipt:return Phase::sealed;
        case Defect::forced_exit:case Defect::cancelled_exit:case Defect::bad_exit:
        case Defect::foreign_worker:case Defect::supervisor_live:case Defect::incomplete_transport:
        case Defect::wrong_final_receipt:return Phase::worker_retired;
        case Defect::cold_not_independent:case Defect::cold_unhealthy:case Defect::cold_pending:
        case Defect::cold_partial:case Defect::cold_future:case Defect::cold_wrong_image:
        case Defect::cold_wrong_footer:case Defect::cold_wrong_digest:return Phase::cold_verified;
        default:return Phase::unknown;
      }
    };
    const auto advanced=[&](Result value,Phase phase) {
      if(value==Result::refused){
        need(defect!=Defect::none&&expected_refusal()==phase,"H8B wrong negative stage or positive rejected");
        expect_unknown();return false;
      }
      need(expected_refusal()!=phase,"H8B malformed observation advanced");
      need(value==Result::advanced&&trial.phase()==phase,"H8B exact phase advancement");
      if(phase!=Phase::cold_verified)need(!trial.take_result(),"H8B premature receipt");
      return true;
    };
    FixedCarrierRetirementFrontier frontier{binding.initial,digest};
    if(mode==Mode::read_write){frontier.accepted.sequence+=2;frontier.accepted.generation+=4;}
    FixedCarrierWorkerExitEvidence exit{Exit::natural,0,true,true,true,terminal};
    if(defect==Defect::wrong_order){
      need(trial.native_retired(lease,binding.disk,FixedVhdState::retired,true)==Result::refused,
           "H8B wrong order admitted");expect_unknown();return;
    }
    auto attached_lease=lease;
    auto attached_disk=binding.disk;
    if(defect==Defect::foreign_attach)++attached_lease.worker;
    if(defect==Defect::wrong_attach_disk)++attached_disk.identifier.Data1;
    if(!advanced(trial.attached(attached_lease,attached_disk,
       defect==Defect::wrong_attach_state?FixedVhdState::open:FixedVhdState::attached,
       defect!=Defect::unbound_volume,true,false,false),Phase::attached))return;
    if(defect==Defect::external_hold){
      need(trial.hold()==Result::refused,"H8B explicit external HOLD");
      expect_unknown();return;
    }
    if(defect==Defect::duplicate_attach){
      need(trial.attached(lease,binding.disk,FixedVhdState::attached,true,true,false,false)==
           Result::refused,"H8B duplicate attach admitted");
      expect_unknown();return;
    }
    auto proposed=frontier;
    auto proposed_fault=fault;
    if(defect==Defect::wrong_frontier)++proposed.accepted.inode;
    if(defect==Defect::rolled_frontier)proposed.accepted.sequence=1;
    if(defect==Defect::half_advance)proposed.accepted.generation=binding.initial.generation;
    if(defect==Defect::wrong_readonly){++proposed.accepted.sequence;proposed.accepted.generation+=2;}
    if(defect==Defect::unknown_fault)proposed_fault=static_cast<Fault>(255);
    if(!advanced(trial.request_stop(lease,proposed,defect!=Defect::guest_live,proposed_fault),
                 Phase::stop_requested))return;
    if(!advanced(trial.native_retired(lease,binding.disk,
       defect==Defect::active_vhd?FixedVhdState::attached:FixedVhdState::retired,
       defect!=Defect::unclosed_vhd),Phase::vhd_retired))return;
    if(defect==Defect::early_exit){
      need(trial.worker_retired(lease,exit)==Result::refused,"H8B early natural exit admitted");
      expect_unknown();return;
    }

    FixedCarrierDrainEvidence busy{};
    if(defect==Defect::bad_busy)busy.active=1;
    const auto busy_result=trial.drain(lease,busy);
    if(busy_result==Result::refused){need(defect==Defect::bad_busy,"H8B unexpected busy refusal");expect_unknown();return;}
    need(busy_result==Result::pending&&trial.phase()==Phase::vhd_retired,"H8B busy is not retirement");
    if(defect==Defect::drain_ceiling) {
      for(std::uint32_t i=1;i<FixedCarrierWorkerRetirement::maximum_drain_observations;++i)
        need(trial.drain(lease,busy)==Result::pending,"H8B exact bounded pending");
      need(trial.drain(lease,busy)==Result::refused,"H8B drain ceiling admitted");
      expect_unknown();return;
    }
    FixedCarrierDrainEvidence waiting{Drain::pending,1,1,7,6,true,false,false};
    if(defect==Defect::bad_pending){waiting.active=0;waiting.cleaned=0;waiting.cleanup=6;}
    if(defect==Defect::bad_cleaned)waiting.cleaned=2;
    if(defect==Defect::bad_close)waiting.close=8;
    if(defect==Defect::drain_fault)waiting.fault=true;
    const auto pending=trial.drain(lease,waiting);
    const bool pending_defect=defect==Defect::bad_pending||defect==Defect::bad_cleaned||
        defect==Defect::bad_close||defect==Defect::drain_fault;
    if(pending==Result::refused){need(pending_defect,"H8B unexpected pending refusal");expect_unknown();return;}
    need(!pending_defect,"H8B malformed pending advanced");
    need(pending==Result::pending&&trial.phase()==Phase::vhd_retired&&!trial.take_result(),
         "H8B pending cannot retire");
    FixedCarrierDrainEvidence done{Drain::complete,0,0,7,7,true,false,false};
    if(defect==Defect::drain_regression)done.cleanup=done.close=6;
    if(!advanced(trial.drain(lease,done),Phase::drained))return;

    FixedCarrierProviderRetirementEvidence stopped{true,true,true,true,true,true,false,false,0,7,7,7,7};
    if(defect==Defect::unconfirmed_remove)stopped.remove_accepted=false;
    if(defect==Defect::unconfirmed_wait)stopped.wait_signalled=false;
    if(defect==Defect::provider_running)stopped.no_running=false;
    if(defect==Defect::unclosed_provider)stopped.close_confirmed=false;
    if(defect==Defect::still_mounted)stopped.unmounted=false;
    if(defect==Defect::lifecycle_fault)stopped.lifecycle_fault=true;
    if(defect==Defect::cross_context)++stopped.cleanup;
    if(defect==Defect::incomplete_audit)--stopped.audit_complete;
    if(defect==Defect::audit_limit)stopped.audit_limit=true;
    if(!advanced(trial.provider_retired(lease,stopped),Phase::provider_retired))return;

    FixedCarrierReceipt receipt{frontier.accepted.inode,frontier.accepted.sequence,
        frontier.accepted.generation,frontier.accepted.generation-1,
        fault==Fault::named_lower_refusal?4096U:0U};
    if(defect==Defect::nonzero_close)receipt.transferred=1;
    if(defect==Defect::bad_checkpoint)--receipt.checkpoint_generation;
    if(defect==Defect::wrong_receipt||defect==Defect::wrong_fault_receipt)++receipt.sequence;
    const auto terminal_digest=defect==Defect::empty_receipt?Digest{}:terminal;
    const auto sealed=fault==Fault::named_lower_refusal&&defect!=Defect::fault_as_healthy?
        trial.seal_fault(lease,receipt,true,defect!=Defect::missing_fault,terminal_digest):
        trial.seal_healthy(lease,receipt,defect==Defect::fenced_healthy,terminal_digest);
    if(!advanced(sealed,Phase::sealed))return;
    if(defect==Defect::forced_exit)exit.kind=Exit::forced;
    if(defect==Defect::cancelled_exit)exit.kind=Exit::cancelled;
    if(defect==Defect::bad_exit)exit.exit_code=1;
    if(defect==Defect::foreign_worker)exit.same_held_worker=false;
    if(defect==Defect::supervisor_live)exit.supervisor_retired=false;
    if(defect==Defect::incomplete_transport)exit.complete_transport=false;
    if(defect==Defect::wrong_final_receipt)exit.final_receipt_digest[0]^=std::byte{1};
    if(!advanced(trial.worker_retired(lease,exit),Phase::worker_retired))return;
    FixedCarrierColdEvidence cold{frontier,true,true,true,true};
    if(defect==Defect::cold_not_independent)cold.independent=false;
    if(defect==Defect::cold_unhealthy)cold.mirrored_healthy=false;
    if(defect==Defect::cold_pending)cold.no_pending_session=false;
    if(defect==Defect::cold_partial)cold.all_bytes=false;
    if(defect==Defect::cold_future)++cold.exact.accepted.generation;
    if(defect==Defect::cold_wrong_image)cold.exact.accepted.image[0]^=std::byte{1};
    if(defect==Defect::cold_wrong_footer)cold.exact.accepted.trailer[0]^=std::byte{1};
    if(defect==Defect::cold_wrong_digest)cold.exact.digest[0]^=std::byte{1};
    if(!advanced(trial.cold(lease,cold),Phase::cold_verified))return;
    need(defect==Defect::none,"H8B negative reached a retired receipt");
    const auto accepted=trial.take_result();
    need(accepted&&accepted->lease==lease&&accepted->exact.digest==digest&&
        accepted->exact.accepted.inode==frontier.accepted.inode&&
        accepted->exact.accepted.sequence==frontier.accepted.sequence&&
        accepted->exact.accepted.generation==frontier.accepted.generation&&
        accepted->fault==fault&&accepted->final_receipt_digest==terminal&&
        !trial.take_result()&&trial.worker_retired(lease,exit)==Result::refused&&
        !trial.take_result(),"H8B exact one-shot retirement receipt, no replay");
  };
  exercise(Mode::read_write,Fault::none,Defect::none);
  exercise(Mode::read_only,Fault::none,Defect::none);
  exercise(Mode::read_write,Fault::named_lower_refusal,Defect::none);
  for(const auto defect:negatives) {
    const auto mode=defect==Defect::wrong_readonly?Mode::read_only:Mode::read_write;
    const auto fault=(defect==Defect::fault_as_healthy||defect==Defect::missing_fault||
                      defect==Defect::wrong_fault_receipt)?Fault::named_lower_refusal:Fault::none;
    exercise(mode,fault,defect);
  }
  std::cout<<"H8B_INERT_WORKER_RETIREMENT state=PASS positive=3 refused="<<negatives.size()
           <<" drain_cap="<<FixedCarrierWorkerRetirement::maximum_drain_observations
           <<" sticky_unknown=YES one_shot=YES native_api=NO worker=NO storage=NO"
             " auto_switch=NO"<<std::endl;
}
class Handle final {
 public:
  explicit Handle(HANDLE value=INVALID_HANDLE_VALUE):value_(value){}
  Handle(const Handle&)=delete;
  Handle& operator=(const Handle&)=delete;
  Handle(Handle&& other) noexcept:value_(std::exchange(other.value_,INVALID_HANDLE_VALUE)){}
  ~Handle(){if(valid()) CloseHandle(value_);}
  bool valid()const noexcept{return value_ && value_!=INVALID_HANDLE_VALUE;}
  HANDLE get()const noexcept{return value_;}
  void reset(HANDLE value=INVALID_HANDLE_VALUE) noexcept {
    if (valid()) CloseHandle(value_);
    value_=value;
  }
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
  void close_probe() {
    need(valid(),"stock probe held handle");
    const auto value=std::exchange(value_,INVALID_HANDLE_VALUE);
    const auto closed=CloseHandle(value)!=FALSE;
    const auto code=closed?ERROR_SUCCESS:GetLastError();
    vhd_observer(FixedVhdOperation::close_probe,code,closed?FixedVhdRefusal::none:FixedVhdRefusal::api);
    need(closed,"exact stock probe held file close");
  }
#endif
 private: HANDLE value_;
};

class Sha256 final {
 public:
  Sha256() {
    check(BCryptOpenAlgorithmProvider(&algorithm_,BCRYPT_SHA256_ALGORITHM,nullptr,0));
    try {
      DWORD n=0,actual=0;
      check(BCryptGetProperty(algorithm_,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&n),sizeof(n),&actual,0));
      need(actual==sizeof(n)&&n&&n<=65536,"sha object bound");
      object_.resize(n);
      check(BCryptCreateHash(algorithm_,&hash_,reinterpret_cast<PUCHAR>(object_.data()),n,nullptr,0,0));
    } catch (...) { BCryptCloseAlgorithmProvider(algorithm_,0); algorithm_=nullptr; throw; }
  }
  Sha256(const Sha256&)=delete;
  Sha256& operator=(const Sha256&)=delete;
  ~Sha256(){if(hash_)BCryptDestroyHash(hash_);if(algorithm_)BCryptCloseAlgorithmProvider(algorithm_,0);}
  void add(std::span<const std::byte> bytes){
    need(bytes.size()<=piece,"hash chunk bound");
    if(!bytes.empty())check(BCryptHashData(hash_,reinterpret_cast<PUCHAR>(const_cast<std::byte*>(bytes.data())),
          static_cast<ULONG>(bytes.size()),0));
  }
  std::string final(){
    std::array<unsigned char,32> bytes{};
    check(BCryptFinishHash(hash_,bytes.data(),static_cast<ULONG>(bytes.size()),0));
    constexpr char hex[]="0123456789abcdef";
    std::string result;result.reserve(64);
    for(auto byte:bytes){result.push_back(hex[byte>>4]);result.push_back(hex[byte&15]);}
    return result;
  }
 private:
  static void check(NTSTATUS code){need(code>=0,"SHA256 unavailable");}
  BCRYPT_ALG_HANDLE algorithm_=nullptr;
  BCRYPT_HASH_HANDLE hash_=nullptr;
  Bytes object_;
};

std::wstring environment(const wchar_t* name) {
  std::array<wchar_t,2048> value{};
  const auto n=GetEnvironmentVariableW(name,value.data(),static_cast<DWORD>(value.size()));
  need(n && n<value.size(),"host environment role");
  return std::wstring(value.data(),n);
}
bool equal_path(std::wstring_view a,std::wstring_view b) {
  return CompareStringOrdinal(a.data(),static_cast<int>(a.size()),b.data(),static_cast<int>(b.size()),TRUE)==CSTR_EQUAL;
}
bool lowercase_digest(std::wstring_view s,std::size_t n) {
  return s.size()==n && std::ranges::all_of(s,[](wchar_t c){return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f');});
}
std::string ascii(std::wstring_view s) {
  std::string result;result.reserve(s.size());
  for(auto c:s){need(c>0&&c<128,"ASCII bound");result.push_back(static_cast<char>(c));}
  return result;
}
void ordinary_dir(const fs::path& path) {
  need(path.is_absolute()&&equal_path(path.native(),fs::canonical(path).native()),"canonical ordinary directory");
  auto p=path;
  unsigned levels=0;
  for(;;){
    const DWORD a=GetFileAttributesW(p.c_str());
    need(a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT),"directory containment");
    need(++levels<=24,"directory depth");
    const auto parent=p.parent_path();
    if(parent==p)break;
    need(!parent.empty(),"directory parent");
    p=parent;
  }
}
void read_exact(HANDLE h,std::uint64_t at,std::span<std::byte> bytes) {
  need(at<=static_cast<std::uint64_t>((std::numeric_limits<LONGLONG>::max)())&&bytes.size()<=piece,"read extent");
  LARGE_INTEGER pos{};pos.QuadPart=static_cast<LONGLONG>(at);
  need(SetFilePointerEx(h,pos,nullptr,FILE_BEGIN)!=FALSE,"read position");
  DWORD n=0;
  need(ReadFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&n,nullptr)&&n==bytes.size(),"exact read");
}
void write_exact(HANDLE h,std::uint64_t at,std::span<const std::byte> bytes) {
  need(at<=image_bytes&&bytes.size()<=piece,"write extent");
  LARGE_INTEGER pos{};pos.QuadPart=static_cast<LONGLONG>(at);
  need(SetFilePointerEx(h,pos,nullptr,FILE_BEGIN)!=FALSE,"write position");
  DWORD n=0;need(WriteFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&n,nullptr)&&n==bytes.size(),"exact write");
}

struct SeedStamp {
  BY_HANDLE_FILE_INFORMATION b{};
  FILE_BASIC_INFO basic{};
};
SeedStamp stamp(HANDLE h) {
  SeedStamp s;
  need(GetFileType(h)==FILE_TYPE_DISK&&GetFileInformationByHandle(h,&s.b)&&
       GetFileInformationByHandleEx(h,FileBasicInfo,&s.basic,sizeof(s.basic)),
       "seed held metadata");
  need(!(s.b.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
      s.b.nNumberOfLinks==1&&((std::uint64_t(s.b.nFileSizeHigh)<<32U)|s.b.nFileSizeLow)==seed_bytes,
      "seed held extent/identity");
  return s;
}
bool same(const SeedStamp& a,const SeedStamp& b) {
  return a.b.dwVolumeSerialNumber==b.b.dwVolumeSerialNumber&&a.b.nFileIndexHigh==b.b.nFileIndexHigh&&
      a.b.nFileIndexLow==b.b.nFileIndexLow&&a.b.nFileSizeHigh==b.b.nFileSizeHigh&&
      a.b.nFileSizeLow==b.b.nFileSizeLow&&a.b.nNumberOfLinks==b.b.nNumberOfLinks&&
      a.b.dwFileAttributes==b.b.dwFileAttributes&&a.basic.CreationTime.QuadPart==b.basic.CreationTime.QuadPart&&
      a.basic.LastWriteTime.QuadPart==b.basic.LastWriteTime.QuadPart&&a.basic.ChangeTime.QuadPart==b.basic.ChangeTime.QuadPart;
}

class ObservedBacking final : public StoreByteIo,public FixedCarrierFlushObservation {
 public:
  explicit ObservedBacking(std::shared_ptr<StoreByteIo> owned):owned_(std::move(owned)) {
    need(bool(owned_),"owned backing");
  }
  std::uint64_t extent()const override{return owned_->extent();}
  void read_exact(std::uint64_t at,std::span<std::byte> out)const override{owned_->read_exact(at,out);}
  void write_exact(std::uint64_t at,std::span<const std::byte> in)override{
    need(at<=backing_limit&&in.size()<=backing_limit-at,"fixture write capacity");
    owned_->write_exact(at,in);
  }
  void admit_write(std::uint64_t end)override{
    need(end<=backing_limit,"fixture physical capacity");
    owned_->admit_write(end);
  }
  StoreIoContract contract()const noexcept override{return owned_->contract();}
  void verify_backing()const override{owned_->verify_backing();}
  std::uint64_t content_revision()const override{return owned_->content_revision();}
  bool backing_degraded()const noexcept override{return owned_->backing_degraded();}
  void flush()override{
    if(inject_.exchange(false)){
      refused_.fetch_add(1);throw std::runtime_error("controlled lower named barrier refusal before I/O");
    }
    owned_->flush();
    successful_.fetch_add(1);
  }
  void before_named_flush()noexcept override{
    if(pending_.exchange(false))inject_.store(true);
  }
  void arm_named_failure(){need(!pending_.exchange(true)&&!inject_.load(),"one controlled fault");}
  std::uint64_t successful()const noexcept{return successful_.load();}
  std::uint64_t refused()const noexcept{return refused_.load();}
  bool fault_pending()const noexcept{return pending_.load()||inject_.load();}
 private:
  std::shared_ptr<StoreByteIo> owned_;
  std::atomic<bool> pending_{false},inject_{false};
  std::atomic<std::uint64_t> successful_{0},refused_{0};
};

NativeFileMutation create_file(){
  NativeFileMutation op;op.operation=NativeFileOperation::create_file;op.path=internal_name;return op;
}
NativeFileMutation truncate_file(){
  NativeFileMutation op;op.operation=NativeFileOperation::truncate;op.path=internal_name;op.size=seed_bytes;return op;
}
NativeFileMutation write_file(std::uint64_t at,Bytes bytes){
  NativeFileMutation op;op.operation=NativeFileOperation::write;op.path=internal_name;op.offset=at;op.data=std::move(bytes);return op;
}
StoreIdentity identity(){
  StoreIdentity id{};
  need(BCryptGenRandom(nullptr,reinterpret_cast<PUCHAR>(id.data()),static_cast<ULONG>(id.size()),
      BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0&&!std::ranges::all_of(id,[](auto b){return b==std::byte{};}),"image identity");
  return id;
}
FixedCarrierBinding binding(const NativeFilesystemSnapshot& snapshot,const std::array<std::byte,512>& footer) {
  const auto file=snapshot.stat(internal_name);
  need(!file.directory&&file.logical_bytes==seed_bytes,"carrier file identity");
  return {snapshot.identity(),file.inode,snapshot.sequence(),snapshot.storage_info().generation,image_bytes,footer};
}
std::string complete_hash(const NativeFilesystemSnapshot& s) {
  Sha256 h;
  for(std::uint64_t at=0;at<seed_bytes;){
    const auto amount=static_cast<std::uint32_t>((std::min)(std::uint64_t(piece),seed_bytes-at));
    const auto raw=s.read(internal_name,at,amount);need(raw.size()==amount,"whole carrier read");
    h.add(raw);at+=amount;
  }
  return h.final();
}
struct Seed {
  FixedCarrierBinding identity;
  std::string hash;
};
Seed import_seed(const fs::path& path,const fs::path& backing,const std::string& expected
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
                 ,const SeedStamp& proven
#endif
) {
  // The actual stock producer created the exact named synthetic file in this
  // fresh owned directory and fully detached it before this fixture runs.
  Handle source(CreateFileW(path.c_str(),GENERIC_READ|DELETE,0,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
  need(source.valid(),"held synthetic seed");
  const auto pre=stamp(source.get());
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
  need(same(pre,proven),"exact stock probe seed identity before import");
#endif
  auto io=std::make_shared<ObservedBacking>(new_store_file(backing,fixture_contract));
  auto writer=NativeFilesystemWriter::initialize_indexed(PagedObjectStoreWriter::create_mirrored(
          io,identity(),limits,encoding,PagedStoreBankLayout::compact));
  const std::array initial{create_file(),truncate_file()};
  writer.apply(initial);
  Sha256 h;
  for(std::uint64_t at=0;at<image_bytes;at+=piece){
    Bytes bytes(piece);read_exact(source.get(),at,bytes);h.add(bytes);
    if(!std::ranges::all_of(bytes,[](auto v){return v==std::byte{};})){
      const std::array op{write_file(at,std::move(bytes))};writer.apply(op);
    }
  }
  std::array<std::byte,512> footer{};
  read_exact(source.get(),image_bytes,footer);h.add(footer);
  const std::array tail{write_file(image_bytes,Bytes(footer.begin(),footer.end()))};writer.apply(tail);
  auto snapshot=writer.snapshot();snapshot.verify_all();
  const auto result=Seed{binding(snapshot,footer),complete_hash(snapshot)};
  need(result.hash==expected&&h.final()==expected&&same(pre,stamp(source.get())),"seed full bytes");
  // Only the same held, singleton synthetic seed may be deleted. No pathname
  // deletion race and no retained uncompressed backing in the mounted arm.
  FILE_DISPOSITION_INFO removal{TRUE};
  need(SetFileInformationByHandle(source.get(),FileDispositionInfo,&removal,sizeof(removal))!=FALSE,"owned seed retirement");
  source.reset();
  need(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND,
      "seed absent before mounting");
  return result;
}

FixedCarrierBinding cold_binding(const fs::path& backing,const FixedCarrierBinding& previous,
                                const std::string* expected=nullptr) {
  auto s=PagedObjectStoreSnapshot::open(read_store_file(backing,backing_limit),limits);
  auto info=s.info();
  need(info.mirrored_payloads&&!info.degraded_roots&&!info.degraded_metadata&&!info.degraded_payloads,"mirrored cold health");
  s.verify_all();
  auto snapshot=NativeFilesystemSnapshot::open(std::move(s));snapshot.verify_all();
  const auto b=binding(snapshot,previous.trailer);
  need(b.image==previous.image&&b.inode==previous.inode&&b.sequence>=previous.sequence&&
       b.generation>=previous.generation&&!snapshot.needs_session_recovery(),"cold authority");
  need(std::ranges::equal(snapshot.read(internal_name,image_bytes,512),previous.trailer),"cold trailer");
  if(expected)need(complete_hash(snapshot)==*expected,"cold whole carrier bytes");
  return b;
}

#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
// An open-only control on the exact already-detached ordinary seed file.
// Never AttachVirtualDisk, write, or rename the stock seed here.
SeedStamp observe_stock_seed(const fs::path& path,const std::string& expected) {
  Handle source(CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
  need(source.valid(),"held stock probe seed");
  const auto pre=stamp(source.get());
  Sha256 h;
  for(std::uint64_t at=0;at<seed_bytes;){
    const auto amount=static_cast<std::uint32_t>((std::min)(std::uint64_t(piece),seed_bytes-at));
    Bytes bytes(amount);read_exact(source.get(),at,bytes);h.add(bytes);at+=amount;
  }
  need(h.final()==expected&&same(pre,stamp(source.get())),"exact full stock probe seed");
  source.close_probe();
  return pre;
}
SeedStamp probe_ordinary_stock_vhd(const fs::path& path,const GUID& id,const std::string& expected) {
  phase="arm64-stock-seed-before-open";
  const auto before=observe_stock_seed(path,expected);
  phase="arm64-stock-seed-open-only";
  FixedVhdConnection stock(path,FixedVhdRole::detached_stock_probe,{id,image_bytes,512},false,vhd_observer);
  stock.open();stock.close_probe();
  need(stock.state()==FixedVhdState::retired,"exact stock probe connection retired");
  phase="arm64-stock-seed-after-open";
  const auto after=observe_stock_seed(path,expected);
  need(same(before,after),"unchanged ordinary stock VHD after open-only");
  std::cout<<"H4_STOCK_SEED_OPEN state=PASS bytes="<<seed_bytes
           <<" id_geometry=EXACT sha256="<<expected
           <<" handle_retired=YES unchanged=YES attach=NO"<<std::endl;
  return after;
}

// The stock kernel appends the write-protection attribute to the exact
// provider's base flags for a read-only mount. Require the exact role,
// never an arbitrary allowed-mask or a mutable mount policy.
constexpr DWORD carrier_volume_flags(bool read_only) noexcept {
  return (FILE_CASE_PRESERVED_NAMES|FILE_UNICODE_ON_DISK)|
      (read_only?FILE_READ_ONLY_VOLUME:0U);
}
constexpr bool carrier_volume_flags_match(DWORD observed,bool read_only) noexcept {
  return observed==carrier_volume_flags(read_only);
}
static_assert(carrier_volume_flags(false)==6U);
static_assert(carrier_volume_flags(true)==524294U);
static_assert(carrier_volume_flags_match(6U,false)&&carrier_volume_flags_match(524294U,true));
static_assert(!carrier_volume_flags_match(6U,true)&&!carrier_volume_flags_match(524294U,false));
static_assert(!carrier_volume_flags_match(7U,false)&&!carrier_volume_flags_match(524295U,true));
static_assert(!carrier_volume_flags_match(0U,false)&&!carrier_volume_flags_match(0U,true));

// Metadata only on the exact owned mounted carrier root. Results do not
// authorize a different path, flags, filesystem identity, or provider.
bool observe_carrier_volume(const fs::path& carrier,bool read_only,unsigned attempt) {
  const auto parent=carrier.parent_path();
  const auto arm=std::string_view(phase);
  const auto expected=
      arm=="h3-carrier-rw"&&!read_only?L"mount-rw":
      arm=="h3-carrier-cold"&&read_only?L"mount-cold":
      arm=="h3-guest-visible-lower-refusal"&&!read_only?L"mount-fault":
      arm=="h3-cold-after-fault"&&read_only?L"mount-post-fault":L"";
  need(*expected&&attempt>0&&attempt<=20&&carrier.filename()==L"carrier.vhd"&&carrier.is_absolute()&&
       parent.filename()==expected,"exact ARM64 carrier metadata role");
  const auto root=parent.native()+L"\\";
  need(root.size()<512,"carrier metadata path bound");
  std::array<wchar_t,512> observed{};
  const auto path_ok=GetVolumePathNameW(root.c_str(),observed.data(),static_cast<DWORD>(observed.size()))!=FALSE;
  const auto path_error=path_ok?ERROR_SUCCESS:GetLastError();
  const auto path_end=std::find(observed.begin(),observed.end(),L'\0');
  const auto root_exact=path_ok&&path_end!=observed.end()&&equal_path(root,
       std::wstring_view(observed.data(),static_cast<std::size_t>(path_end-observed.begin())));
  std::array<wchar_t,MAX_PATH+1> filesystem{};
  DWORD maximum=0,flags=0;
  const auto info_ok=GetVolumeInformationW(root.c_str(),nullptr,0,nullptr,&maximum,&flags,
      filesystem.data(),static_cast<DWORD>(filesystem.size()))!=FALSE;
  const auto info_error=info_ok?ERROR_SUCCESS:GetLastError();
  const auto fs_end=std::find(filesystem.begin(),filesystem.end(),L'\0');
  const auto fs_name=std::wstring_view(filesystem.data(),static_cast<std::size_t>(fs_end-filesystem.begin()));
  const auto fs_kind=!info_ok||fs_end==filesystem.end()?"UNASSESSED":
      equal_path(fs_name,L"FlitzCarrier")?"FLITZ_CARRIER":
      equal_path(fs_name,L"NTFS")?"NTFS":equal_path(fs_name,L"ReFS")?"REFS":"OTHER";
  const auto drive=GetDriveTypeW(root.c_str());
  // Exact observed, real carrier volume declarations only. Never change
  // the provider's filesystem name/flags or use a different pathname.
  const auto ready=root_exact&&info_ok&&fs_end!=filesystem.end()&&equal_path(fs_name,L"FlitzCarrier")&&
      carrier_volume_flags_match(flags,read_only)&&maximum==255&&drive==DRIVE_FIXED;
  std::cout<<"H4_CARRIER_VOLUME phase="<<phase<<" attempt="<<attempt<<" ready="<<(ready?1:0)
           <<" path_ok="<<(path_ok?1:0)<<" path_error="<<path_error
           <<" root_exact="<<(root_exact?1:0)<<" info_ok="<<(info_ok?1:0)
           <<" info_error="<<info_error<<" filesystem="<<fs_kind
           <<" flags="<<(info_ok?flags:0)<<" expected_flags="<<carrier_volume_flags(read_only)
           <<" max_component="<<(info_ok?maximum:0)
           <<" drive_type="<<drive<<std::endl;
  return ready;
}
#endif

// The original hosted actor keeps ownership of the exact provider
// mount/callback lifetime. The maintained internal control owns only the
// stock nonpermanent VHD handle and bound volume, with no raw disk access.
class ConnectedDisk final {
 public:
  ConnectedDisk(const fs::path& path,const GUID& id,bool read_only)
      :connection_(path,FixedVhdRole::carrier,{id,image_bytes,512},read_only,vhd_observer){
    connection_.open();connection_.attach();
    need(connection_.state()==FixedVhdState::attached,"exact stock VHD attachment");
  }
  ConnectedDisk(const ConnectedDisk&)=delete;
  ConnectedDisk& operator=(const ConnectedDisk&)=delete;
  ~ConnectedDisk()=default;
  void bind(const std::wstring& path,std::uint64_t offset,std::uint64_t length){
    connection_.bind_ntfs(path,offset,length,L"FLITZP0");
    need(connection_.state()==FixedVhdState::attached,"exact bound stock VHD attachment");
  }
  void detach(){
    connection_.detach();
    need(connection_.state()==FixedVhdState::retired,"exact explicit stock VHD retirement");
  }
 private: FixedVhdConnection connection_;
};

Bytes initial_payload(){
  Bytes b(69633);
  for(std::size_t i=0;i<b.size();++i)b[i]=static_cast<std::byte>((i*73+19)&255U);
  for(std::size_t i=0;i<4097;++i)b[65529+i]=static_cast<std::byte>((i*11+57)&255U);
  return b;
}
void verify_guest(HANDLE h,const Bytes& expected){
  LARGE_INTEGER size{};need(GetFileSizeEx(h,&size)&&size.QuadPart==static_cast<LONGLONG>(expected.size()),"guest exact extent");
  Bytes bytes(expected.size());read_exact(h,0,bytes);need(bytes==expected,"guest complete readback");
}
Handle guest_open(const std::wstring& volume,bool write){
  const auto path=volume+std::wstring(guest_name);
  // Handle is address-bound to the exact volume already admitted. No file
  // creation, truncation, arbitrary name, raw disk write, or path fallback.
  Handle file(CreateFileW(path.c_str(),GENERIC_READ|(write?GENERIC_WRITE:0),FILE_SHARE_READ,
      nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|(write?FILE_FLAG_WRITE_THROUGH:0),nullptr));
  if(!file.valid())return file;
  std::array<wchar_t,256> final_name{};
  const auto n=GetFinalPathNameByHandleW(file.get(),final_name.data(),static_cast<DWORD>(final_name.size()),
                                        FILE_NAME_NORMALIZED|VOLUME_NAME_GUID);
  BY_HANDLE_FILE_INFORMATION info{};
  need(n&&n<final_name.size()&&equal_path(std::wstring_view(final_name.data(),n),path)&&
       GetFileType(file.get())==FILE_TYPE_DISK&&GetFileInformationByHandle(file.get(),&info)&&
       info.nNumberOfLinks==1&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),
       "exact held guest file");
  return file;
}

class Mount final {
 public:
  Mount(FixedFileCarrier& carrier,ObservedBacking& backing,const fs::path& directory,bool read_only=false)
      : callback_(carrier,directory.native(),backing,read_only),options_(callback_.options()),operations_(callback_.operations()),
        directory_(directory) {
    need(fs::create_directory(directory)&&fs::is_empty(directory),"fresh mount directory");
    const auto rc=DokanCreateFileSystem(&options_,&operations_,&instance_);
    try {
      need(rc==DOKAN_SUCCESS&&instance_&&DokanIsFileSystemRunning(instance_),"normal Dokan mount");
      const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(10);
      while(!callback_.counters().mounted){
        need(std::chrono::steady_clock::now()<until&&DokanIsFileSystemRunning(instance_),"mount callback publication");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
      need(!callback_.counters().lifecycle_fault,"exact mount role");
      std::cout<<"H2_PROVIDER_MOUNT phase="<<phase<<" state=PASS"<<std::endl;
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
      {
        const auto census=[&]{
          return callback_.observe_open_audit([](std::size_t,const DokanFixedCarrier::OpenTrace&){});
        };
        const auto before=census();
        // Mount callback publication by itself did not prove that the
        // native volume namespace was ready for the fourth ARM64 open.
        // Observe only the exact existing mount root; one ordinary
        // OpenVirtualDisk follows in ConnectedDisk, never a retry.
        const auto start=std::chrono::steady_clock::now(),until=start+std::chrono::seconds(2);
        unsigned attempts=0;bool ready=false;
        const char* cause="metadata-not-ready";
        while(attempts<20&&std::chrono::steady_clock::now()<until){
          if(!DokanIsFileSystemRunning(instance_)||callback_.counters().lifecycle_fault){
            cause="provider-lifetime";break;
          }
          ++attempts;
          const auto observed=observe_carrier_volume(file(),read_only,attempts);
          const auto now=std::chrono::steady_clock::now();
          if(!DokanIsFileSystemRunning(instance_)||callback_.counters().lifecycle_fault){
            cause="provider-lifetime";break;
          }
          if(now>=until){cause="deadline";break;}
          if(observed){ready=true;cause="exact-volume";break;}
          if(attempts<20)
            std::this_thread::sleep_until((std::min)(until,now+std::chrono::milliseconds(100)));
        }
        const auto after=census();
        // These are bounded snapshots, not attribution of a later
        // asynchronous callback to one particular native request.
        std::cout<<"H4_METADATA_CREATE_CENSUS phase="<<phase<<" before_reserved="<<before.reserved
                 <<" before_complete="<<before.complete<<" before_limit="<<(before.limit?1:0)
                 <<" after_reserved="<<after.reserved<<" after_complete="<<after.complete
                 <<" after_limit="<<(after.limit?1:0)<<std::endl;
        if(before.limit||after.limit){ready=false;cause="audit-limit";}
        if(!DokanIsFileSystemRunning(instance_)||callback_.counters().lifecycle_fault){
          ready=false;cause="provider-lifetime";
        }
        const auto finished=std::chrono::steady_clock::now();
        if(finished>=until){ready=false;cause="deadline";}
        const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(finished-start).count();
        std::cout<<"H4_CARRIER_VOLUME_READY phase="<<phase<<" state="<<(ready?"PASS":"HOLD")
                 <<" cause="<<cause<<" attempts="<<attempts<<" elapsed_ms="<<elapsed<<std::endl;
        need(ready&&DokanIsFileSystemRunning(instance_)&&!callback_.counters().lifecycle_fault,
             "exact ARM64 carrier volume ready before native open");
      }
#endif
    } catch (...) {
      if(instance_) unknown_retirement();
      throw;
    }
  }
  Mount(const Mount&)=delete;
  Mount& operator=(const Mount&)=delete;
  ~Mount() { if(instance_) unknown_retirement(); } // Unknown lifetime: no callback object release.
  fs::path file()const {return directory_/L"carrier.vhd";}
  DokanFixedCarrier::Counters counters()const{return callback_.counters();}
  // Select an exact previously acknowledged checkpoint, not whatever
  // happens to be cold-readable after the sole controlled named failure.
  // Call only after known detach and callback retirement. The trace is
  // serialized with all carrier write/flush operations.
  FixedCarrierBinding retired_fault_checkpoint(FixedCarrierBinding accepted) const {
    const auto c=callback_.counters();
    need(!instance_&&c.mounted&&c.unmounted&&!c.lifecycle_fault&&c.failed_flush==1&&
         callback_.active_contexts()==0&&c.cleanup==c.close,"known retired fault authority");
    const auto original=accepted;
    bool failed=false, wrote=false;
    for (const auto& t:callback_.trace()) {
      if (t.operation!='W'&&t.operation!='F') continue;
      if (t.status!=STATUS_SUCCESS) {
        need(t.operation=='F'&&!failed&&t.status==STATUS_IO_DEVICE_ERROR&&
             t.sequence==0&&t.generation==0,"only the intended failed named barrier");
        failed=true;
        continue;
      }
      need(!failed&&t.sequence>=accepted.sequence&&t.generation>=accepted.generation&&
           t.transferred==t.requested,"ordered exact prior carrier receipt");
      if (t.operation=='W'&&t.requested) wrote=true;
      accepted.sequence=t.sequence;
      accepted.generation=t.generation;
    }
    need(failed&&wrote&&accepted.sequence>original.sequence&&accepted.generation>original.generation,
         "prior successful patch checkpoint before failed barrier");
    std::cout<<"H2_FAULT_ACCEPTED sequence="<<accepted.sequence<<" generation="<<accepted.generation
             <<" prior_receipt=YES failed_named_barrier=YES"<<std::endl;
    return accepted;
  }
  void retire(const char* role){
    await_callback_drain(role);
    need(instance_&&DokanRemoveMountPoint(directory_.c_str()),"normal exact outer unmount");
    need(DokanWaitForFileSystemClosed(instance_,30000)==WAIT_OBJECT_0&&!DokanIsFileSystemRunning(instance_),
        "known outer retirement");
    DokanCloseHandle(instance_);instance_=nullptr;
    const auto open_audit=report_open_audit(role);
    need(!open_audit.limit&&open_audit.complete==open_audit.reserved,"complete bounded create census");
    const auto c=callback_.counters();
    if(matrix_suite){
      const auto& f=c.first_lifecycle_fault;
      std::cout<<"H3_LIFETIME arm="<<role<<" mounted="<<(c.mounted?1:0)<<" unmounted="<<(c.unmounted?1:0)
               <<" fault="<<(c.lifecycle_fault?1:0)<<" fault_count="<<c.lifecycle_fault_count
               <<" active="<<callback_.active_contexts()<<" cleanup="<<c.cleanup<<" close="<<c.close
               <<" first_site="<<static_cast<std::uint32_t>(f.site)
               <<" first_reason="<<static_cast<std::uint32_t>(f.reason)
               <<" context_present="<<(f.context_present?1:0)<<" known_context="<<(f.known_context?1:0)
               <<" admitted_context="<<f.admitted_context<<" path_kind="<<f.path_kind
               <<" stored_kind="<<f.stored_kind<<" cleaned="<<(f.cleaned?1:0)
               <<" flags="<<f.flags<<std::endl;
    }
    need(c.mounted&&c.unmounted&&!c.lifecycle_fault&&callback_.active_contexts()==0&&c.cleanup==c.close,
         "known callback lifetime");
    for(const auto& t:callback_.trace()){
      if(t.operation=='W'&&t.status==STATUS_SUCCESS){
        need(t.offset>=0&&t.transferred==t.requested&&
             static_cast<std::uint64_t>(t.offset)<=image_bytes&&t.requested<=image_bytes-static_cast<std::uint64_t>(t.offset),
             "actual admitted write geometry");
        if(t.requested)need((static_cast<std::uint64_t>(t.offset)+t.requested-1)/kNativeExtentBytes-
            static_cast<std::uint64_t>(t.offset)/kNativeExtentBytes+1<=kNativeMaxDirtyExtents,"actual dirty extent admission");
      }
      std::cout<<"H2_TRACE arm="<<role<<" op="<<t.operation<<" offset="<<t.offset<<" length="<<t.requested
               <<" flags="<<t.flags<<" status="<<static_cast<std::uint32_t>(t.status)
               <<" transferred="<<t.transferred<<" sequence="<<t.sequence<<" generation="<<t.generation<<"\n";
    }
    std::cout<<"H2_RETIRED arm="<<role<<" read="<<c.reads<<" write="<<c.writes<<" bytes="<<c.written
             <<" named="<<c.named_flush<<" committed="<<c.committed_flush<<" failed="<<c.failed_flush
             <<" cleanup="<<c.cleanup<<" close="<<c.close<<"\n";
  }
 private:
  // DetachVirtualDisk and our virtual disk handle close have returned before
  // each caller reaches this method. The tagged stock Dokany CloseFile is
  // deferred until its context references and events end, so device unmount
  // alone cannot establish that all admitted contexts received CloseFile.
  // Leave the provider running for those callbacks and refuse new grants.
  void await_callback_drain(const char* role){
    need(instance_!=nullptr,"known mount handle for retirement");
    using State=DokanFixedCarrier::DrainState;
    const auto start=std::chrono::steady_clock::now();
    const auto until=start+std::chrono::seconds(30);
    DokanFixedCarrier::DrainSnapshot last{};
    std::uint32_t attempts=0;
    const auto report=[&](const char* result,const char* cause){
      const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now()-start).count();
      std::cout<<(matrix_suite?"H3_DRAIN":"H2_DRAIN")<<" arm="<<role
               <<" result="<<result<<" cause="<<cause<<" attempts="<<attempts
               <<" elapsed_ms="<<elapsed<<" sample_valid="<<(last.state!=State::busy?1:0)
               <<" sample_state="<<static_cast<std::uint32_t>(last.state)
               <<" active="<<last.active<<" cleaned="<<last.cleaned
               <<" cleanup="<<last.cleanup<<" close="<<last.close
               <<" mounted="<<(last.mounted?1:0)<<" unmounted="<<(last.unmounted?1:0)
               <<" fault="<<(last.fault?1:0)<<std::endl;
    };
    const auto hold=[&](const char* cause){
      report("HOLD",cause);
      unknown_retirement(); // No callback object destruction or successor.
    };
    while(attempts<601){
      if(std::chrono::steady_clock::now()>=until) hold("deadline");
      if(!DokanIsFileSystemRunning(instance_)) hold("provider-not-running");
      ++attempts;
      last=callback_.begin_or_poll_retirement();
      if(attempts==1) report("OBSERVED","initial");
      if(last.state==State::refused) hold("lifecycle");
      if(std::chrono::steady_clock::now()>=until) hold("deadline");
      if(last.state==State::complete){
        if(!DokanIsFileSystemRunning(instance_)) hold("provider-not-running");
        report("PASS","all-contexts-closed");
        return;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    hold("attempt-limit");
  }

  // Only release-published immutable rows are copied. The unknown branch
  // cannot wait on a callback, dereference a caller token, or claim completeness.
  // Complete retirement still requires every allocated row and no overflow.
  DokanFixedCarrier::OpenAuditSummary report_open_audit(const char* role) const {
    const auto audit=callback_.observe_open_audit([&](std::size_t i,const DokanFixedCarrier::OpenTrace& t){
      std::cout<<"H2_OPEN_AUDIT arm="<<role<<" index="<<i<<" kind="<<t.kind
               <<" access="<<t.access<<" mapped="<<t.mapped<<" mapped_valid="<<(t.mapped_valid?1:0)
               <<" options="<<t.options<<" share="<<t.share<<" disposition="<<t.disposition
               <<" flags="<<t.flags<<" requestor="<<static_cast<std::uint32_t>(t.requestor)
               <<" reason="<<static_cast<std::uint32_t>(t.reason)
               <<" status="<<static_cast<std::uint32_t>(t.status)<<"\n";
    });
    std::cout<<"H2_OPEN_CENSUS arm="<<role<<" reserved="<<audit.reserved
             <<" complete="<<audit.complete<<" limit="<<(audit.limit?1:0)<<std::endl;
    return audit;
  }
  [[noreturn]] void unknown_retirement() noexcept {
    try { (void)report_open_audit("unknown"); }
    catch (...) { std::cerr<<"H2_OPEN_CENSUS arm=unknown state=UNASSESSED\n"; }
    std::cerr<<"FLITZ_P0_DOKAN_FIXED_VHD_"<<suite_tag()
             <<" state=HOLD stage="<<phase<<" retirement=UNKNOWN\n";
    std::cerr.flush();std::cout.flush();
    ExitProcess(78);
  }
  DokanFixedCarrier callback_;
  DOKAN_OPTIONS options_;
  DOKAN_OPERATIONS operations_;
  const fs::path directory_;
  DOKAN_HANDLE instance_=nullptr;
};
struct Resumed {
  std::shared_ptr<ObservedBacking> backing;
  std::unique_ptr<FixedFileCarrier> carrier;
};
Resumed resume(const fs::path& p,const FixedCarrierBinding& bind){
  std::shared_ptr<StoreByteIo> lower;
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
  if(seed_suite){
    need(!h6_volume_root.empty(),"H6 exact admitted backing volume");
    lower=reopen_volume_file(p,fixture_contract,backing_limit,h6_volume_root);
  }else
#endif
    lower=reopen_store_file_for_hosted_test(p,fixture_contract);
  auto backing=std::make_shared<ObservedBacking>(std::move(lower));
  // Use the independently qualified exact retired-checkpoint admission. It
  // verifies the indexed native identity/sequence/inode/footer under the
  // exclusive writer lease before any general native resume; no repair.
  auto carrier=FixedFileCarrier::resume_retired_healthy(backing,internal_name,bind,limits,encoding);
  return {std::move(backing),std::move(carrier)};
}
std::uint64_t number(std::wstring_view v){
  need(!v.empty()&&v.size()<=12,"geometry decimal");
  std::uint64_t result=0;
  for(auto c:v){need(c>=L'0'&&c<=L'9',"geometry decimal");result=result*10+static_cast<unsigned>(c-L'0');}
  return result;
}
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
class H6Progress;
void h7_begin(H6Progress*,std::size_t);
std::uint64_t h7_seed_allocation(H6Progress*);
void h7_distinct_seed(H6Progress*,const FILE_ID_INFO&);
#endif
#include "hosted_fixed_vhd_matrix.hpp"

#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
// H6 is a separate hosted-only route through the maintained seed API.
// The private receipt contains fixed role names only; it is not a mount
// retirement acknowledgement, storage barrier or exported raw diagnostic.
constexpr std::array<std::string_view,7> h6_phases{
  "source-preflight","target-admission","seed-api","independent-cold",
  "seed-retirement","matrix","complete"};
constexpr std::array<std::string_view,13> h7_phases{
  "source-preflight","target-admission","seed-api","independent-cold",
  "seed-held","matrix","compaction-source","compaction-target-admission",
  "compaction-copy","compaction-cold","compaction-guest","compaction-final","complete"};
class H6Progress final {
 public:
  explicit H6Progress(const fs::path& stage,bool h7):stage_(stage),
      path_(stage/(h7?L"h7-phase-receipt.txt":L"h6-phase-receipt.txt")),h7_(h7),
      parent_(CreateFileW(stage.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
                          nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)){
    need(parent_.valid(),"H6 held exact synthetic parent");
    parent_id_=h5_directory_stamp(parent_.get(),stage_);
    need(parent_id_.VolumeSerialNumber&&std::ranges::any_of(parent_id_.FileId.Identifier,[](auto b){return b!=0;}),
         "H6 full ordinary parent identity");
    file_.reset(CreateFileW(path_.c_str(),GENERIC_WRITE|FILE_READ_ATTRIBUTES,0,nullptr,CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    need(file_.valid()&&GetFileInformationByHandleEx(file_.get(),FileIdInfo,&file_id_,
                            static_cast<DWORD>(sizeof(file_id_)))&&
         file_id_.VolumeSerialNumber&&std::ranges::any_of(file_id_.FileId.Identifier,[](auto b){return b!=0;}),
         "H6 fresh receipt identity");
    verify();
  }
  void parent_exact()const {
    need(parent_.valid()&&h5_same_id(parent_id_,h5_directory_stamp(parent_.get(),stage_)),
         "H6 same held synthetic parent");
  }
  void begin(std::size_t next) {
    const auto names=h7_?std::span<const std::string_view>(h7_phases):
                         std::span<const std::string_view>(h6_phases);
    need(!terminal_&&next==next_&&next<names.size(),"ordered maintained seed phase");
    const auto row=std::string(h7_?"H7_PHASE ":"H6_PHASE ")+std::string(names[next])+"\n";
    append(row);
    ++next_;
    std::cout<<(h7_?"H7_PHASE begin=":"H6_PHASE begin=")<<names[next]<<std::endl;
  }
  void result(bool pass) {
    need(!terminal_&&(!pass||next_==(h7_?h7_phases.size():h6_phases.size())),"exact maintained seed terminal phase");
    const auto row=h7_?(pass?"H7_RESULT pass\n":"H7_RESULT hold\n"):
                        (pass?"H6_RESULT pass\n":"H6_RESULT hold\n");
    append(row);
    terminal_=true;
  }
  bool terminal()const noexcept{return terminal_;}
  bool is_h7()const noexcept{return h7_;}
  void retain_seed(Handle source,const fs::path& path,const H5BackingStamp& stamp,
                   const std::string& expected) {
    need(h7_&&!seed_hold_&&source.valid()&&path==stage_/L"authored-empty-fixed.vhd"&&
         stamp.extent==seed_bytes&&h5_same_stamp(stamp,h5_stamp(source.get(),path)),
         "H7 exact retained read-only stock seed");
    seed_stamp_=stamp;seed_hash_=expected;
    seed_hold_.emplace(std::move(source));
    (void)seed_allocation();
  }
  std::uint64_t seed_allocation()const {
    need(h7_&&seed_hold_&&seed_hold_->valid(),"H7 exact retained seed lifetime");
    parent_exact();
    return h7_file_allocation(seed_hold_->get(),stage_/L"authored-empty-fixed.vhd",seed_stamp_);
  }
  void distinct_seed(const FILE_ID_INFO& other)const {
    need(h7_&&seed_hold_&&seed_hold_->valid()&&
         other.VolumeSerialNumber==seed_stamp_.id.VolumeSerialNumber&&
         !h5_same_id(seed_stamp_.id,other),"H7 exact distinct seed and other ordinary file");
    (void)seed_allocation();
  }
  void verify_seed_final()const {
    const auto allocated=seed_allocation();
    need(h5_handle_hash(seed_hold_->get(),stage_/L"authored-empty-fixed.vhd",seed_stamp_)==seed_hash_,
         "H7 exact complete unchanged stock seed");
    parent_exact();
    std::cout<<"H7_STOCK_SEED_FINAL state=PASS logical_bytes="<<seed_stamp_.extent
             <<" allocated_bytes="<<allocated<<" sha256="<<seed_hash_
             <<" retained=YES seed_delete=NO"<<std::endl;
  }
 private:
  void verify()const {
    parent_exact();
    FILE_ID_INFO id{};FILE_STANDARD_INFO standard{};FILE_ATTRIBUTE_TAG_INFO attr{};
    std::array<wchar_t,2048> name{};
    const auto n=GetFinalPathNameByHandleW(file_.get(),name.data(),static_cast<DWORD>(name.size()),
        FILE_NAME_OPENED|VOLUME_NAME_DOS);
    const auto wanted=L"\\\\?\\"+path_.native();
    need(n&&n<name.size()&&equal_path(std::wstring_view(name.data(),n),wanted)&&
         GetFileType(file_.get())==FILE_TYPE_DISK&&
         GetFileInformationByHandleEx(file_.get(),FileIdInfo,&id,static_cast<DWORD>(sizeof(id)))&&
         GetFileInformationByHandleEx(file_.get(),FileStandardInfo,&standard,static_cast<DWORD>(sizeof(standard)))&&
         GetFileInformationByHandleEx(file_.get(),FileAttributeTagInfo,&attr,static_cast<DWORD>(sizeof(attr)))&&
         h5_same_id(file_id_,id)&&id.VolumeSerialNumber==parent_id_.VolumeSerialNumber&&
         !standard.Directory&&!standard.DeletePending&&standard.NumberOfLinks==1&&
         !(attr.FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
         standard.EndOfFile.QuadPart>=0&&static_cast<std::uint64_t>(standard.EndOfFile.QuadPart)==extent_,
         "H6 exact private receipt continuity");
  }
  void append(std::string_view row) {
    need(!row.empty()&&row.size()<=128&&extent_<=1024&&row.size()<=1024-extent_,
         "H6 bounded private receipt");
    verify();
    DWORD n=0;
    need(WriteFile(file_.get(),row.data(),static_cast<DWORD>(row.size()),&n,nullptr)&&
         n==row.size()&&FlushFileBuffers(file_.get()),"H6 local typed receipt");
    extent_+=row.size();
    verify();
  }
  const fs::path stage_,path_;
  const bool h7_;
  Handle parent_,file_;
  FILE_ID_INFO parent_id_{},file_id_{};
  std::optional<Handle> seed_hold_;
  H5BackingStamp seed_stamp_{};
  std::string seed_hash_;
  std::uint64_t extent_=0;
  std::size_t next_=0;
  bool terminal_=false;
};
void h7_begin(H6Progress* progress,std::size_t next) {
  need(progress&&progress->is_h7(),"H7 exact local progress role");
  progress->begin(next);
}
std::uint64_t h7_seed_allocation(H6Progress* progress) {
  need(progress&&progress->is_h7(),"H7 exact stock seed role");
  return progress->seed_allocation();
}
void h7_distinct_seed(H6Progress* progress,const FILE_ID_INFO& other) {
  need(progress&&progress->is_h7(),"H7 exact stock seed role");
  progress->distinct_seed(other);
}

H5BackingStamp h6_stamp(HANDLE h,const fs::path& path) {
  const auto current=h5_stamp(h,path);
  need(current.extent==seed_bytes&&current.id.VolumeSerialNumber&&
       std::ranges::any_of(current.id.FileId.Identifier,[](auto b){return b!=0;}),
       "H6 full ordinary seed identity");
  return current;
}

void h6_read_held(HANDLE h,std::uint64_t at,std::span<std::byte> bytes){read_exact(h,at,bytes);}

// A read-only adapter for one caller-owned, non-shared exact source handle.
// Token 1 identifies this admitted lifetime, not a general Windows revision.
// Every call re-observes the complete held stamp; no successor after drift.
class H6HeldSeed final : public StoreByteIo {
 public:
  H6HeldSeed(HANDLE handle,fs::path path,H5BackingStamp stamp)
      :handle_(handle),path_(std::move(path)),stamp_(stamp){verify_backing();}
  std::uint64_t extent()const override{verify_backing();return stamp_.extent;}
  std::uint64_t content_revision()const override{verify_backing();return 1;}
  StoreIoContract contract()const noexcept override{return {};}
  void verify_backing()const override{
    need(h5_same_stamp(stamp_,h6_stamp(handle_,path_)),"H6 unchanged held seed");
  }
  void read_exact(std::uint64_t at,std::span<std::byte> bytes)const override{
    need(!bytes.empty()&&bytes.size()<=piece&&at<=seed_bytes&&bytes.size()<=seed_bytes-at&&
         reads_<expected_reads&&read_bytes_<=expected_bytes&&bytes.size()<=expected_bytes-read_bytes_,
         "H6 fixed source read bound");
    verify_backing();
    h6_read_held(handle_,at,bytes);
    verify_backing();
    ++reads_;read_bytes_+=bytes.size();
  }
  void write_exact(std::uint64_t,std::span<const std::byte>)override{
    throw std::runtime_error("H6 held seed is read-only");
  }
  void admit_write(std::uint64_t)override{throw std::runtime_error("H6 held seed is read-only");}
  void flush()override{throw std::runtime_error("H6 held seed is read-only");}
  std::uint64_t reads()const noexcept{return reads_;}
  std::uint64_t read_bytes()const noexcept{return read_bytes_;}
  static constexpr std::uint64_t expected_reads=3*(image_bytes/piece+1);
  static constexpr std::uint64_t expected_bytes=3*seed_bytes;
 protected:
  bool allows_writer()const noexcept override{return false;}
 private:
  const HANDLE handle_;
  const fs::path path_;
  const H5BackingStamp stamp_;
  mutable std::uint64_t reads_=0,read_bytes_=0;
};
static_assert(H6HeldSeed::expected_reads==195&&H6HeldSeed::expected_bytes==201328128);

Digest h6_seed_digest(HANDLE h,const fs::path& path,const H5BackingStamp& admitted,
                      const std::string& expected,std::array<std::byte,512>& footer) {
  need(h5_same_stamp(admitted,h6_stamp(h,path)),"H6 same held seed before prehash");
  Sha256 sha;blake3_hasher b3{};
  blake3_hasher_init(&b3);
  Bytes bytes(piece);
  for(std::uint64_t at=0;at<image_bytes;at+=piece){
    need(h5_same_stamp(admitted,h6_stamp(h,path)),"H6 same held seed before chunk");
    read_exact(h,at,bytes);sha.add(bytes);
    blake3_hasher_update(&b3,bytes.data(),bytes.size());
    need(h5_same_stamp(admitted,h6_stamp(h,path)),"H6 same held seed after chunk");
  }
  read_exact(h,image_bytes,footer);sha.add(footer);
  blake3_hasher_update(&b3,footer.data(),footer.size());
  need(h5_same_stamp(admitted,h6_stamp(h,path))&&sha.final()==expected&&
       std::ranges::any_of(footer,[](auto b){return b!=std::byte{};}),"H6 exact stock seed SHA and trailer");
  Digest digest{};
  static_assert(BLAKE3_OUT_LEN==32);
  blake3_hasher_finalize(&b3,reinterpret_cast<std::uint8_t*>(digest.data()),digest.size());
  return digest;
}
StoreIdentity h6_source_identity(const FILE_ID_INFO& id) {
  // Domain-separate the full ordinary Windows file identity; no raw identity
  // is printed. The full held ID and stamp, not this token alone, are checked.
  constexpr std::array<std::byte,8> domain{
    std::byte{0x46},std::byte{0x4c},std::byte{0x54},std::byte{0x5a},
    std::byte{0x48},std::byte{0x36},std::byte{0x53},std::byte{0x31}};
  std::array<std::byte,24> data{};
  for(unsigned i=0;i<8;++i)data[i]=static_cast<std::byte>((id.VolumeSerialNumber>>(i*8U))&255U);
  for(std::size_t i=0;i<16;++i)data[i+8]=static_cast<std::byte>(id.FileId.Identifier[i]);
  const auto digest=record_digest(domain,data);
  StoreIdentity out{};std::copy_n(digest.begin(),out.size(),out.begin());
  need(std::ranges::any_of(out,[](auto b){return b!=std::byte{};}),"H6 source token");
  return out;
}
Seed h6_import_seed(const fs::path& path,const fs::path& backing,const std::string& expected,
                    H6Progress& progress) {
  phase="h6-seed-held-preflight";progress.begin(0);
  // H7 never obtains DELETE authority to the retained stock seed.
  Handle source(CreateFileW(path.c_str(),h7_suite?GENERIC_READ:(GENERIC_READ|DELETE),0,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
  need(source.valid(),"H6 exclusive held synthetic seed");
  const auto pre=h6_stamp(source.get(),path);
  std::array<std::byte,512> footer{};
  const auto digest=h6_seed_digest(source.get(),path,pre,expected,footer);
  const auto seed_id=h6_source_identity(pre.id),target_id=identity();
  need(seed_id!=target_id,"H6 distinct source and target identity");
  auto exact=std::make_shared<H6HeldSeed>(source.get(),path,pre);
  const FixedCarrierSeedBinding seed{seed_id,exact->content_revision(),image_bytes,footer,digest};
  progress.parent_exact();exact->verify_backing();
  std::cout<<"H6_SEED_PREFLIGHT state=PASS bytes="<<seed_bytes
           <<" source_sha256="<<expected<<" standard_blake3=YES exact_held=YES"<<std::endl;

  phase="h6-seed-target-admission";progress.begin(1);
  const auto destination=volume_file_destination(backing);
  need(!destination.volume_root.empty()&&destination.available_growth>=backing_limit&&
       destination.geometry.maximum_extent>=backing_limit,"H6 explicit persistent backing capacity");
  h6_volume_root=destination.volume_root;
  progress.parent_exact();exact->verify_backing();
  auto lower=new_volume_file(backing,fixture_contract,backing_limit,h6_volume_root);
  const auto profile=volume_file_profile(lower.get());
  need(lower&&lower->extent()==0&&profile&&profile->maximum_extent>=backing_limit&&
       profile->qualified_failure_unit_bytes==fixture_contract.write_failure_unit_bytes&&
       !profile->isolated_sparse_ranges,"H6 qualified new exclusive volume backing");
  auto target=std::make_shared<ObservedBacking>(std::move(lower));
  std::cout<<"H6_TARGET_ADMISSION state=PASS cap="<<backing_limit
           <<" logical_sector="<<profile->logical_sector_bytes
           <<" atomicity_sector="<<profile->physical_atomicity_bytes
           <<" effective_atomicity_sector="<<profile->effective_atomicity_bytes
           <<" physical_power_loss=UNASSESSED"<<std::endl;

  phase="h6-seed-maintained-api";progress.begin(2);
  const auto receipt=FixedFileCarrier::provision_verified_seed(exact,target,seed,target_id,limits,encoding);
  need(receipt.accepted.image==target_id&&receipt.accepted.inode&&receipt.accepted.sequence&&
       receipt.accepted.generation&&receipt.accepted.data_bytes==image_bytes&&receipt.accepted.trailer==footer&&
       receipt.source==seed.source&&receipt.source_revision==seed.revision&&receipt.seed_digest==digest&&exact->reads()==H6HeldSeed::expected_reads&&
       exact->read_bytes()==H6HeldSeed::expected_bytes&&target.use_count()==1&&exact.use_count()==1,
       "H6 exact maintained provision receipt");
  const auto target_extent=target->extent();
  need(target_extent&&target_extent<seed_bytes&&target_extent<=backing_limit,
       "H6 bounded compressed logical target");
  exact->verify_backing();target.reset();
  std::cout<<"H6_SEED_API state=PASS source_passes=3 reads="<<exact->reads()
           <<" read_bytes="<<exact->read_bytes()<<" target_logical_bytes="<<target_extent
           <<" source_unchanged=YES auto_switch=NO physical_allocation=UNASSESSED"<<std::endl;

  phase="h6-seed-independent-cold";progress.begin(3);
  const auto cold=cold_binding(backing,receipt.accepted,&expected);
  need(cold.image==receipt.accepted.image&&cold.inode==receipt.accepted.inode&&
       cold.sequence==receipt.accepted.sequence&&cold.generation==receipt.accepted.generation&&
       cold.data_bytes==receipt.accepted.data_bytes&&cold.trailer==receipt.accepted.trailer,
       "H6 exact independent retired carrier");
  exact->verify_backing();progress.parent_exact();
  std::cout<<"H6_SEED_COLD state=PASS source_sha256="<<expected
           <<" independent=YES exact_checkpoint=YES"<<std::endl;

  phase=h7_suite?"h7-seed-retention":"h6-seed-retirement";progress.begin(4);
  exact->verify_backing();exact.reset();
  need(h5_same_stamp(pre,h6_stamp(source.get(),path)),"H6 same held singleton before synthetic retirement or retention");
  if(h7_suite){
    progress.retain_seed(std::move(source),path,pre,expected);
    progress.parent_exact();
    std::cout<<"H7_SEED_RETENTION state=PASS logical_bytes="<<seed_bytes
             <<" allocated_bytes="<<progress.seed_allocation()<<" retained=YES seed_delete=NO"<<std::endl;
  }else{
    FILE_DISPOSITION_INFO removal{TRUE};
    need(SetFileInformationByHandle(source.get(),FileDispositionInfo,&removal,sizeof(removal))!=FALSE,
         "H6 exact owned synthetic seed retirement");
    source.reset();
    need(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND,
         "H6 seed absent before mounting");
    progress.parent_exact();
    std::cout<<"H6_SEED_RETIREMENT state=PASS synthetic_only=YES"<<std::endl;
  }
  return {cold,expected};
}
#endif
} // namespace

int wmain(int argc,wchar_t** argv){
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
  std::unique_ptr<H6Progress> h6_progress;
#endif
  try{
    need(argc==7,"exact hosted argument count");
    const auto suite=std::wstring_view(argv[1]);
    need(suite==L"--hosted-owned-h2"||suite==L"--hosted-owned-h3"||
         suite==L"--hosted-owned-h5"||suite==L"--hosted-owned-h6"||
         suite==L"--hosted-owned-h7","exact hosted qualification suite");
    h7_suite=suite==L"--hosted-owned-h7";
    compaction_suite=suite==L"--hosted-owned-h5"||h7_suite;
    seed_suite=suite==L"--hosted-owned-h6"||h7_suite;
    matrix_suite=suite==L"--hosted-owned-h3"||compaction_suite||seed_suite;
    need(environment(L"FLITZ_P0_SUITE")== (h7_suite?L"h7":seed_suite?L"h6":compaction_suite?L"h5":matrix_suite?L"h3":L"h2"),
         "exact dispatched qualification suite");
#if defined(_M_ARM64EC)
#error Hosted fixed carrier qualification excludes ARM64EC
#elif defined(_M_ARM64) && !defined(_M_X64)
    need(matrix_suite&&!compaction_suite&&!seed_suite,"native ARM64 hosted qualification is H3 only");
    constexpr auto hosted_workflow=L"strmt7/FlitzFS/.github/workflows/p0-dokan-fixed-vhd-arm64.yml@refs/heads/main";
    constexpr auto hosted_arch=L"ARM64";
#elif defined(_M_X64) && !defined(_M_ARM64)
    constexpr auto hosted_workflow=L"strmt7/FlitzFS/.github/workflows/p0-dokan-fixed-vhd.yml@refs/heads/main";
    constexpr auto hosted_arch=L"X64";
#else
#error Hosted fixed carrier qualification requires native MSVC x64 or ARM64
#endif
    const auto head=environment(L"FLITZ_EXPECTED_HEAD");
    need(lowercase_digest(head,40)&&environment(L"GITHUB_SHA")==head&&environment(L"GITHUB_WORKFLOW_SHA")==head&&
         environment(L"GITHUB_ACTIONS")==L"true"&&environment(L"GITHUB_REPOSITORY")==L"strmt7/FlitzFS"&&
         environment(L"GITHUB_REF")==L"refs/heads/main"&&environment(L"GITHUB_EVENT_NAME")==L"workflow_dispatch"&&
         environment(L"GITHUB_WORKFLOW_REF")==hosted_workflow&&
         environment(L"RUNNER_OS")==L"Windows"&&environment(L"RUNNER_ARCH")==hosted_arch&&
         environment(L"RUNNER_ENVIRONMENT")==L"github-hosted"&&environment(L"GITHUB_RUN_ATTEMPT")==L"1"&&
         environment(L"FLITZ_PUBLIC_REPO")==L"false"&&sizeof(void*)==8,"exact free hosted context");
    const fs::path stage(argv[2]),temp(environment(L"RUNNER_TEMP"));
    ordinary_dir(temp);ordinary_dir(stage);
    need(equal_path(stage.parent_path().native(),temp.native())&&stage.filename().native().starts_with(L"flitz-p0-dokan-"),
        "exact fresh synthetic stage");
    const std::wstring volume(argv[3]),id_text(argv[4]);
    GUID id{};
    need(CLSIDFromString(id_text.c_str(),&id)==S_OK&&!IsEqualGUID(id,GUID_NULL),"stock VHD ID");
    const auto offset=number(argv[5]);const auto length=number(argv[6]);
    need(offset>0&&offset<image_bytes&&length>0&&length<=image_bytes-offset,"partition bounds");
    const auto hashtext=environment(L"FLITZ_H2_SEED_SHA256");
    need(lowercase_digest(hashtext,64),"seed identity");
    const auto seed=stage/L"authored-empty-fixed.vhd",backing=stage/L"carrier.flfs";
    need(!fs::exists(backing)&&!fs::exists(stage/L"mount-rw")&&!fs::exists(stage/L"mount-cold")&&
         !fs::exists(stage/L"mount-fault")&&!fs::exists(stage/L"mount-post-fault"),"no old backing or mount");
    if(compaction_suite)
      need(!fs::exists(stage/L"compacted.flfs")&&!fs::exists(stage/L"mount-compacted"),
           "no old compaction target or mount");
    ULARGE_INTEGER available{};
    need(GetDiskFreeSpaceExW(stage.c_str(),&available,nullptr,nullptr)&&available.QuadPart>=3ULL*1024*1024*1024,
         "bounded physical fixture reserve");
    need(store_zstd_available()&&store_zstd_version()==10600&&store_lz4_available(),"same qualified current codecs");
    phase="h8-inert-admission";
    h8_preflight_refusals(stage,id,volume,offset,length);
    h8b_inert_worker_retirement();
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
    const auto proven_seed=probe_ordinary_stock_vhd(seed,id,ascii(hashtext));
#endif
    phase="import-stock-seed";
    Seed seeded;
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
    if(seed_suite){
      h6_progress=std::make_unique<H6Progress>(stage,h7_suite);
      seeded=h6_import_seed(seed,backing,ascii(hashtext),*h6_progress);
    }else
#endif
      seeded=import_seed(seed,backing,ascii(hashtext)
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
                            ,proven_seed
#endif
      );
    auto bind=cold_binding(backing,seeded.identity,&seeded.hash);
    need(bind.sequence==seeded.identity.sequence&&bind.generation==seeded.identity.generation,"exact initial cold");
    auto expected=initial_payload();
    // SDK library API and kernel wire protocol have independent versions.
    // These are exact release compile-time constants, not a version range.
    static_assert(DOKAN_VERSION==231);
    static_assert(DOKAN_DRIVER_VERSION==0x0000190);
    phase="ordinary-stock-dokan-api-path";
    const auto dll=GetModuleHandleW(L"dokan2.dll");
    std::array<wchar_t,256> dll_path{};
    const auto dll_len=dll?GetModuleFileNameW(dll,dll_path.data(),static_cast<DWORD>(dll_path.size())):0;
    const auto exact_dll=dll_len&&dll_len<dll_path.size()&&equal_path(
        std::wstring_view(dll_path.data(),dll_len),L"C:\\Windows\\System32\\dokan2.dll");
    std::cout<<"H2_DOKAN_LOADED role=stock-dokan2-dll observed="<<(dll?1:0)
             <<" path_exact="<<(exact_dll?1:0)<<" path_chars="<<dll_len<<std::endl;
    need(exact_dll,"exact normally loaded stock Dokan DLL");
    phase="ordinary-stock-dokan-api-dll-version";
    const auto dll_version=DokanVersion();
    std::cout<<"H2_DOKAN_DLL_API actual="<<dll_version<<" expected="<<DOKAN_VERSION<<std::endl;
    need(dll_version==DOKAN_VERSION,"exact stock Dokan DLL API");
    phase="ordinary-stock-dokan-api-driver-init";
    DokanInit();
    phase="ordinary-stock-dokan-api-driver-protocol";
    const auto driver_protocol=DokanDriverVersion();
    std::cout<<"H2_DOKAN_DRIVER_PROTOCOL actual="<<driver_protocol
             <<" expected="<<DOKAN_DRIVER_VERSION<<std::endl;
    need(driver_protocol==DOKAN_DRIVER_VERSION,"exact running stock Dokan driver protocol");
    if(matrix_suite){
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
      if(seed_suite){
        need(bool(h6_progress),"H6 exact local progress role");
        h6_progress->begin(5);
      }
#endif
      const auto result=run_matrix(stage,backing,volume,id,offset,length,bind
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
                                   ,h6_progress.get()
#endif
      );
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
      if(seed_suite&&result==0){
        h6_progress->begin(h7_suite?12:6);
        if(h7_suite)h6_progress->verify_seed_final();
        h6_progress->result(true);
        if(h7_suite)
          std::cout<<"FLITZ_P0_DOKAN_FIXED_VHD_H7 state=PASS maintained_seed=YES native_guest_matrix=YES"
                   <<" retired_compaction=YES stock_seed_retained=YES backing_delete=NO no_autoswitch=YES"
                   <<" physical_power_loss=UNASSESSED retail=UNASSESSED"<<std::endl;
        else
          std::cout<<"FLITZ_P0_DOKAN_FIXED_VHD_H6 state=PASS maintained_seed=YES native_guest_matrix=YES"
                   <<" no_autoswitch=YES physical_power_loss=UNASSESSED retail=UNASSESSED"<<std::endl;
      }
#endif
      return result;
    }
    phase="carrier-rw";
    {
      auto r=resume(backing,bind);
      auto& carrier=*r.carrier;
      Mount mount(carrier,*r.backing,stage/L"mount-rw");
      ConnectedDisk disk(mount.file(),id,false);
      disk.bind(volume,offset,length);
      {
        auto file=guest_open(volume,true);need(file.valid(),"owned guest open");
        verify_guest(file.get(),expected);
        const auto guest_flush=[&](unsigned index) {
          const auto before=mount.counters();
          const auto lower_before=r.backing->successful();
          const auto ok=FlushFileBuffers(file.get())!=FALSE;
          const auto error=ok?ERROR_SUCCESS:GetLastError();
          const auto after=mount.counters();
          const auto lower_after=r.backing->successful();
          std::cout<<"H2_GUEST_FLUSH index="<<index<<" guest="<<(ok?1:0)<<" error="<<error
                   <<" named_before="<<before.committed_flush<<" named_after="<<after.committed_flush
                   <<" lower_before="<<lower_before<<" lower_after="<<lower_after<<"\n";
          need(ok&&after.committed_flush>before.committed_flush&&lower_after>lower_before&&
               after.failed_flush==before.failed_flush,"explicit guest flush must reach a successful named lower barrier");
        };
        Bytes patch(4096,std::byte{0x61});
        write_exact(file.get(),17,patch);
        guest_flush(1);
        std::ranges::copy(patch,expected.begin()+17);
        std::fill(patch.begin(),patch.end(),std::byte{0x83});
        write_exact(file.get(),65520,patch);
        guest_flush(2);
        std::ranges::copy(patch,expected.begin()+65520);
        verify_guest(file.get(),expected);
      }
      disk.detach();
      mount.retire("rw");
      const auto counts=mount.counters();
      need(counts.writes>0&&counts.committed_flush>0&&!counts.failed_flush&&r.backing->successful()>0,"actual named lower barrier");
      const auto closed=carrier.close();bind.sequence=closed.sequence;bind.generation=closed.generation;
    }
    phase="cold-compressed-reopen";
    const auto cold=cold_binding(backing,bind);
    need(cold.sequence==bind.sequence&&cold.generation==bind.generation,"exact retired generation");
    {
      auto r=resume(backing,cold);
      auto& carrier=*r.carrier;
      Mount mount(carrier,*r.backing,stage/L"mount-cold",true);
      ConnectedDisk disk(mount.file(),id,true);
      disk.bind(volume,offset,length);
      {auto file=guest_open(volume,false);need(file.valid(),"cold guest open");verify_guest(file.get(),expected);}
      disk.detach();mount.retire("cold");
      need(mount.counters().writes==0&&mount.counters().failed_flush==0,"read-only guest did not mutate");
      const auto closed=carrier.close();bind.sequence=closed.sequence;bind.generation=closed.generation;
    }
    phase="guest-visible-lower-refusal";
    auto fault_accepted=bind;
    {
      auto r=resume(backing,bind);
      auto& carrier=*r.carrier;
      Mount mount(carrier,*r.backing,stage/L"mount-fault");
      ConnectedDisk disk(mount.file(),id,false);
      disk.bind(volume,offset,length);
      bool guest_refused=false;
      {
        auto file=guest_open(volume,true);need(file.valid(),"fault guest open");verify_guest(file.get(),expected);
        Bytes patch(4096,std::byte{0x49});
        write_exact(file.get(),32761,patch);
        std::ranges::copy(patch,expected.begin()+32761);
        verify_guest(file.get(),expected);
        r.backing->arm_named_failure();
        // An explicit guest flush with a real controlled failure at the
        // next named outer callback must fail. Success/absence is HOLD.
        guest_refused=FlushFileBuffers(file.get())==FALSE;
      }
      need(guest_refused&&r.backing->refused()==1&&!r.backing->fault_pending()&&carrier.fenced()&&
          mount.counters().failed_flush==1,"failed lower named flush must reach guest");
      disk.detach();mount.retire("fault");
      fault_accepted=mount.retired_fault_checkpoint(bind);
      // Fenced carrier cannot issue a close acknowledgement.
    }
    phase="cold-after-fault";
    const auto recovered=cold_binding(backing,fault_accepted);
    need(recovered.image==fault_accepted.image&&recovered.inode==fault_accepted.inode&&
         recovered.sequence==fault_accepted.sequence&&recovered.generation==fault_accepted.generation,
         "exact post-fault previously acknowledged cold checkpoint");
    {
      auto r=resume(backing,recovered);
      auto& carrier=*r.carrier;
      Mount mount(carrier,*r.backing,stage/L"mount-post-fault",true);
      ConnectedDisk disk(mount.file(),id,true);
      disk.bind(volume,offset,length);
      {auto file=guest_open(volume,false);need(file.valid(),"post-fault guest open");verify_guest(file.get(),expected);}
      disk.detach();mount.retire("post-fault");
      need(mount.counters().writes==0&&mount.counters().failed_flush==0,"read-only post-fault");
      (void)carrier.close();
    }
    DokanShutdown();
    Sha256 payload_hash;payload_hash.add(expected);
    std::cout<<"FLITZ_P0_DOKAN_FIXED_VHD_H2 state=PASS fixed_bytes="<<image_bytes
             <<" guest_payload_sha256="<<payload_hash.final()<<" guest_flush=2 cold=YES lower_refusal=YES post_fault_cold=YES"
             <<" seed_retired=YES codecs=ZSTD160_LZ41120 physical_power_loss=UNASSESSED retail=UNASSESSED\n";
    return 0;
  }catch(const std::exception&){
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
    if(h6_progress&&!h6_progress->terminal()){
      try{h6_progress->result(false);}catch(const std::exception&){}
    }
#endif
    std::cerr<<"FLITZ_P0_DOKAN_FIXED_VHD_"<<suite_tag()<<" state=HOLD stage="<<phase<<"\n";
    return 78;
  }
}
