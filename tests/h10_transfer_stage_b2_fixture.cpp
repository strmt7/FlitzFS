// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
// Private H10 B2: one same-privilege hosted worker, one stock synthetic seed,
// one compressed backing object transfer, one actual local R guest mutation,
// explicit retirement, independent cold and free raw export. Never a normal
// GUI/CLI/provider activation, owner disk, retail distribution or rights gate.
#include "windows/fixed_carrier_dokan.hpp"
#include <objbase.h>
#include <initguid.h>
#include <virtdisk.h>
#undef INITGUID
#include <guiddef.h>
#include <winioctl.h>
#include "h10_transfer_stage_b2_backing.hpp"
#include "h10_transfer_stage_b2_trace_controls.hpp"
#include <iostream>
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
#include "h10_c4c_controller_transport.hpp"
#include "windows/volume_controller.hpp"
#include <cstdio>
#include <io.h>
#include <sstream>
static_assert(FLITZFS_H10_C4C_DURABLE_APP==1);
#endif
#if defined(FLITZFS_H10_C2_APP_PROBE)
#if !defined(FLITZFS_H10_C1_CONTROLLER)
#error H10 C2 requires the exact C1 controller branch
#endif
#include <cstdio>
#include <io.h>
static_assert(FLITZFS_H10_C2_APP_PROBE==1);
#endif
#if defined(FLITZFS_H10_C1_CONTROLLER)
#include "h10_transfer_stage_c1_controls.hpp"
#include "windows/volume_controller.hpp"
#include <sstream>
static_assert(FLITZFS_H10_C1_CONTROLLER==1);
#endif

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
namespace a=h10_a;
namespace b=h10_b1;
namespace c=h10_b2;
namespace w=worker_transport;
namespace fs=std::filesystem;
constexpr int hold=78;
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
namespace c4c=h10_c4c;
namespace cp=h10_c4c::ipc;
namespace cc=h10_c4c::ctl;
constexpr std::wstring_view parent_role=L"--h10-stage-c4c";
constexpr std::wstring_view child_role=L"--h10-stage-c4c-worker";
constexpr auto carrier_leaf=L"carrier.flfc";
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
constexpr std::wstring_view parent_role=L"--h10-stage-c3";
constexpr std::wstring_view child_role=L"--h10-stage-c3-worker";
constexpr auto carrier_leaf=L"backing.flfc";
#elif defined(FLITZFS_H10_C1_CONTROLLER)
namespace c1=h10_c1;
constexpr std::wstring_view parent_role=L"--h10-stage-c1";
constexpr std::wstring_view child_role=L"--h10-stage-c1-worker";
constexpr auto carrier_leaf=L"backing.flfc";
#else
constexpr std::wstring_view parent_role=L"--h10-stage-b2";
constexpr std::wstring_view child_role=L"--h10-stage-b2-child";
constexpr auto carrier_leaf=L"backing.bin";
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
constexpr std::wstring_view controls_role=L"--h10-stage-c4c-controls";
constexpr std::wstring_view stock_role=L"--h10-c4c-stock-guest-id";
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
constexpr std::wstring_view controls_role=L"--h10-stage-c3-controls";
constexpr std::wstring_view stock_role=L"--h10-c3-stock-guest-id";
#else
constexpr std::wstring_view controls_role=L"--h10-stage-b2-controls";
constexpr std::wstring_view stock_role=L"--h10-b2-stock-guest-id";
#endif
const char* parent_phase="host";
enum class ChildCut:unsigned {
  context=1,handles,image,hello,authority,adopt,provider,namespace_ready,attach,bind,letter,
  guest_initial,ready,stop,guest_final,remove,detach,drain,seal,trace,output_retire,terminal,close
};
ChildCut child_cut=ChildCut::context;
int child_hold()noexcept{return static_cast<int>(80U+static_cast<unsigned>(child_cut));}
bool host(){
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"ARM64";
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml@refs/heads/main";
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml@refs/heads/main";
#elif defined(FLITZFS_H10_C2_APP_PROBE)
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml@refs/heads/main";
#elif defined(FLITZFS_H10_C1_CONTROLLER)
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml@refs/heads/main";
#else
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml@refs/heads/main";
#endif
#elif defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"X64";
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml@refs/heads/main";
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c3-x64.yml@refs/heads/main";
#elif defined(FLITZFS_H10_C2_APP_PROBE)
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c2-x64.yml@refs/heads/main";
#elif defined(FLITZFS_H10_C1_CONTROLLER)
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-c1-x64.yml@refs/heads/main";
#else
  constexpr auto workflow=L"strmt7/FlitzFS/.github/workflows/p0-h10-local-bridge-stage-b2-x64.yml@refs/heads/main";
#endif
#else
#error Stage B2 requires native Windows x64 or ARM64, not ARM64EC
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  constexpr auto suite=L"c4c";
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
  constexpr auto suite=L"c3";
#elif defined(FLITZFS_H10_C2_APP_PROBE)
  constexpr auto suite=L"c2";
#elif defined(FLITZFS_H10_C1_CONTROLLER)
  constexpr auto suite=L"c1";
#else
  constexpr auto suite=L"b2";
#endif
  const auto head=a::environment(L"FLITZ_EXPECTED_HEAD");
  const auto equal=[](const wchar_t* name,std::wstring_view value){
    const auto actual=a::environment(name);return actual&&*actual==value;
  };
  return head&&head->size()==40&&std::ranges::all_of(*head,[](wchar_t x){
      return (x>=L'0'&&x<=L'9')||(x>=L'a'&&x<=L'f');})&&
    equal(L"GITHUB_ACTIONS",L"true")&&equal(L"GITHUB_REPOSITORY",L"strmt7/FlitzFS")&&
    equal(L"GITHUB_REF",L"refs/heads/main")&&equal(L"GITHUB_EVENT_NAME",L"push")&&
    equal(L"GITHUB_ACTOR",L"strmt7")&&equal(L"GITHUB_TRIGGERING_ACTOR",L"strmt7")&&
    equal(L"GITHUB_SHA",*head)&&equal(L"GITHUB_WORKFLOW_SHA",*head)&&equal(L"GITHUB_WORKFLOW_REF",workflow)&&
    equal(L"GITHUB_RUN_ATTEMPT",L"1")&&equal(L"RUNNER_ENVIRONMENT",L"github-hosted")&&
    equal(L"RUNNER_OS",L"Windows")&&equal(L"RUNNER_ARCH",arch)&&
    equal(L"FLITZ_PUBLIC_REPO",L"false")&&equal(L"FLITZ_P0_SUITE",suite)&&sizeof(void*)==8;
}
bool fixed_stage(const fs::path& stage,const fs::path& root) {
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
#if defined(_M_ARM64)
  constexpr std::wstring_view prefix=L"flitz-p0-h10-c4c-arm64-";
#else
  constexpr std::wstring_view prefix=L"flitz-p0-h10-c4c-x64-";
#endif
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
#if defined(_M_ARM64)
  constexpr std::wstring_view prefix=L"flitz-p0-h10-c3-arm64-";
#else
  constexpr std::wstring_view prefix=L"flitz-p0-h10-c3-x64-";
#endif
#elif defined(FLITZFS_H10_C2_APP_PROBE)
#if defined(_M_ARM64)
  constexpr std::wstring_view prefix=L"flitz-p0-h10-c2-arm64-";
#else
  constexpr std::wstring_view prefix=L"flitz-p0-h10-c2-x64-";
#endif
#elif defined(FLITZFS_H10_C1_CONTROLLER)
#if defined(_M_ARM64)
  constexpr std::wstring_view prefix=L"flitz-p0-h10-c1-arm64-";
#else
  constexpr std::wstring_view prefix=L"flitz-p0-h10-c1-x64-";
#endif
#else
#if defined(_M_ARM64)
  constexpr std::wstring_view prefix=L"flitz-p0-h10-b2-arm64-";
#else
  constexpr std::wstring_view prefix=L"flitz-p0-h10-b2-x64-";
#endif
#endif
  const auto leaf=stage.filename().native();
  return a::ordinary_local(root)&&a::ordinary_local(stage)&&stage.parent_path()==root&&
      leaf.starts_with(prefix)&&leaf.size()==prefix.size()+32&&
      std::ranges::all_of(std::wstring_view(leaf).substr(prefix.size()),[](wchar_t x){
          return (x>=L'0'&&x<=L'9')||(x>=L'a'&&x<=L'f');});
}
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
std::optional<FixedCarrierLocalRoot> fixture_root(std::uint8_t wire)noexcept {
  if(wire!=c::fixture_selected_root)return {};
  const std::array chars{static_cast<wchar_t>(wire),L':',L'\\'};
  return FixedCarrierLocalRoot::parse(std::wstring_view(chars.data(),chars.size()));
}
// Hold each ordinary ancestor above RUNNER_TEMP without delete sharing.
// RUNNER_TEMP and the exact stage itself have their own distinct held
// Directory owners below. No arbitrary concurrent administrator claim.
class HeldAncestors final {
 public:
  bool open(const fs::path& root){
    if(entered_)return false;
    entered_=true;
    if(!a::ordinary_local(root))return false;
    auto path=root.root_path();
    if(path==root||!one(path))return false;
    for(const auto& part:root.relative_path()){
      path/=part;
      if(path==root)break;
      if(!one(path))return false;
    }
    complete_=path==root;
    return repeat();
  }
  bool repeat()const {
    if(!complete_||closing_||!count_)return false;
    for(std::size_t i=0;i<count_;++i)if(!owners_[i].repeat())return false;
    return true;
  }
  bool close(){
    if(!repeat())return false;
    closing_=true;
    for(auto count=count_;count;--count)if(!owners_[count-1].close())return false;
    return true;
  }
 private:
  bool one(const fs::path& path){
    if(count_==owners_.size()||!owners_[count_].open(path))return false;
    ++count_;return true;
  }
  std::array<a::Directory,32> owners_{};
  std::size_t count_=0;
  bool entered_=false,complete_=false,closing_=false;
};
#endif
bool fixed_paths(const c::Envelope& admission,const fs::path& root) {
  const fs::path stage(admission.stage_path),backing(admission.backing_path);
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  const auto selected=fixture_root(admission.selected_root);
  if(!selected||!selected->distinct_path(stage.native())||!selected->distinct_path(backing.native()))return false;
#endif
  return fixed_stage(stage,root)&&a::ordinary_local(backing)&&backing==stage/carrier_leaf;
}
bool live_peer(HANDLE h,w::Birth expected)noexcept {
  return w::wait_exact(h,0,WAIT_TIMEOUT)&&w::process_birth(h)==std::optional<w::Birth>{expected};
}
template<std::size_t N> std::string hex(const std::array<std::byte,N>& bytes){
  constexpr std::string_view chars="0123456789abcdef";
  std::string s;for(auto v:bytes){const auto n=std::to_integer<unsigned>(v);s+=chars[n>>4U];s+=chars[n&15U];}
  return s;
}
template<std::size_t N> std::optional<std::array<std::byte,N>> parse_hex(std::wstring_view s)noexcept {
  if(s.size()!=2*N)return {};
  std::array<std::byte,N> out{};
  const auto digit=[](wchar_t v)->unsigned {
    if(v>=L'0'&&v<=L'9')return static_cast<unsigned>(v-L'0');
    if(v>=L'a'&&v<=L'f')return static_cast<unsigned>(v-L'a')+10;
    return 16;
  };
  for(std::size_t i=0;i<N;++i){
    const auto hi=digit(s[2*i]),lo=digit(s[2*i+1]);
    if(hi>15||lo>15)return {};
    out[i]=static_cast<std::byte>((hi<<4U)|lo);
  }
  return out;
}
std::optional<std::uint64_t> decimal(std::wstring_view s)noexcept {
  if(s.empty()||s.size()>12||s.front()==L'0')return {};
  std::uint64_t out=0;
  for(auto x:s){if(x<L'0'||x>L'9')return {};out=10*out+static_cast<unsigned>(x-L'0');}
  return out;
}
std::optional<a::Id> parse_guid(std::wstring_view text) {
  if(text.size()!=38||text.front()!=L'{'||text.back()!=L'}')return {};
  GUID value{};const std::wstring copy(text);
  if(CLSIDFromString(copy.c_str(),&value)!=S_OK)return {};
  const auto result=c::pack_guid(value);
  return w::nonzero(result)?std::optional<a::Id>{result}:std::nullopt;
}
std::optional<a::Id> parse_volume(std::wstring_view path) {
  if(path.size()!=49||!path.starts_with(L"\\\\?\\Volume{")||!path.ends_with(L"}\\"))return {};
  const auto result=parse_guid(path.substr(10,38));
  const auto canonical=result?c::volume_path(*result):std::nullopt;
  return canonical&&a::ordinal(*canonical,path)?result:std::nullopt;
}
std::array<std::byte,24> encode_guest(const a::Identity& id)noexcept {
  std::array<std::byte,24> q{};a::write_le(q,0,8,id.volume);a::copy_bytes(q,8,id.id);return q;
}
std::optional<a::Identity> parse_guest(std::wstring_view text)noexcept {
  const auto bytes=parse_hex<24>(text);
  if(!bytes)return {};
  a::Identity id{a::read_le(*bytes,0,8),a::bytes_at<16>(*bytes,8)};
  return id.valid()?std::optional<a::Identity>{id}:std::nullopt;
}
bool sharing_refused(const fs::path& path)noexcept {
  SetLastError(ERROR_SUCCESS);
  const auto h=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                    FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
  if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_SHARING_VIOLATION;
  a::ExplicitHandle unexpected;
  if(unexpected.take(h))(void)unexpected.close();
  return false;
}
int stock(int argc,wchar_t** argv){
  parent_phase="stock-id-probe";
  if(argc!=7||std::wstring_view(argv[1])!=stock_role||!host())return hold;
  c::Deadline limit;
  const auto root_path=a::environment(L"RUNNER_TEMP");
  const fs::path path(argv[2]);
  const auto volume=parse_volume(argv[3]);
  const auto disk=decimal(argv[4]),offset=decimal(argv[5]),length=decimal(argv[6]);
  if(!root_path||!fixed_stage(path,fs::path(*root_path))||!volume||!disk||!*disk||
      *disk>(std::numeric_limits<DWORD>::max)()||!offset||!length||
      *offset>=c::image_data||*offset%512||!*length||*length%512||*length>c::image_data-*offset)return hold;
  a::Directory root,stage;
  if(!root.open(fs::path(*root_path))||!stage.open(path)||!root.repeat()||!stage.repeat()||
      !c::guest_model_sha(false)||!limit.live())return hold;
  const auto exact=c::volume_path(*volume);
  if(!exact)return hold;
  // Only the already bound synthetic stock volume, no raw-device open,
  // format, roaming search, attach, policy adjustment or alternate path.
  wait_fixed_vhd_ntfs({*exact,static_cast<DWORD>(*disk),*offset,*length,c::image_data,L"FLITZP0"});
  const auto proof=c::guest(*exact,false,false,false,nullptr,limit);
  if(!proof||proof->reads!=18||proof->writes||proof->flushes||!stage.repeat()||!root.repeat()||
      !stage.close()||!root.close())return hold;
  std::cout<<"FLITZ_H10_B2_STOCK_GUEST state=PASS synthetic_identity="<<hex(encode_guest(proof->identity))<<
    " bytes="<<c::guest_bytes<<" sha256="<<hex(c::guest_initial_sha)<<" read_calls=18 closed=YES"<<std::endl;
  return 0;
}
std::vector<c::Operation> operations(const FixedCarrierLocalBridge& bridge) {
  const auto source=bridge.trace();std::vector<c::Operation> out;
  if(source.empty()||source.size()>c::trace_limit)throw std::runtime_error("B2 actual trace count");
  out.reserve(source.size());
  for(const auto& row:source){
    if(row.offset<0)throw std::runtime_error("B2 negative trace range");
    out.push_back({row.operation,row.flags,static_cast<std::uint32_t>(row.status),row.requested,
        row.transferred,static_cast<std::uint64_t>(row.offset),row.sequence,row.generation});
  }
  return out;
}
bool prefix(const std::vector<c::Operation>& prior,const std::vector<c::Operation>& all)noexcept {
  return prior.size()<=all.size()&&std::equal(prior.begin(),prior.end(),all.begin(),
    [](const c::Operation& x,const c::Operation& y){
      return x.op==y.op&&x.flags==y.flags&&x.status==y.status&&x.requested==y.requested&&
        x.transferred==y.transferred&&x.offset==y.offset&&x.sequence==y.sequence&&x.generation==y.generation;
    });
}
std::uint64_t named(const std::vector<c::Operation>& rows)noexcept {
  return static_cast<std::uint64_t>(std::ranges::count_if(rows,[](const c::Operation& row){
    return row.op=='F'&&!row.status;
  }));
}
struct ChildOwner {
  FixedCarrierOutputTransfer output;
  std::unique_ptr<FixedCarrierLocalBridge> bridge;
  // No release of an uncertain carrier/session/provider on failure. The
  // separately scoped synthetic process may naturally end without a success
  // receipt; this does not certify persistent custody after process exit.
  ~ChildOwner(){if(bridge&&!fixed_carrier_local_sealed(bridge->state()))(void)bridge.release();}
};
int child(int argc,wchar_t** argv) {
  child_cut=ChildCut::context;
  if(argc!=11||std::wstring_view(argv[1])!=child_role||!host())return child_hold();
  c::Deadline deadline;
  child_cut=ChildCut::handles;
  std::array<HANDLE,9> handles{};
  for(std::size_t i=0;i<handles.size();++i){
    const auto parsed=w::parse_handle(argv[2+i]);
    if(!parsed||!w::flag_exact(*parsed,true))return child_hold();
    handles[i]=*parsed;
  }
  if(!c::inherited_shape(handles))return child_hold();
  std::array<w::Handle,7> ipc{};
  for(std::size_t i=0;i<ipc.size();++i){
    ipc[i]=w::Handle(handles[i]);
    if(!SetHandleInformation(handles[i],HANDLE_FLAG_INHERIT,0)||!w::flag_exact(handles[i],false))return child_hold();
  }
  w::Handle trace_handle(handles[8]);
  if(!SetHandleInformation(trace_handle.get(),HANDLE_FLAG_INHERIT,0)||!w::flag_exact(trace_handle.get(),false))return child_hold();
  child_cut=ChildCut::image;
  c::HeldExecutable image;c::PageView commands,receipts;c::TraceView trace;
  const auto supervisor=w::process_birth(ipc[6].get()),worker=w::process_birth(GetCurrentProcess());
  if(!supervisor||!worker||*supervisor==*worker||!image.open()||!image.child_image(ipc[6].get())||
      !live_peer(ipc[6].get(),*supervisor)||!commands.map(ipc[0].get(),FILE_MAP_READ)||
      !receipts.map(ipc[1].get(),FILE_MAP_WRITE)||w::nonzero(receipts.snapshot())||
      !trace.map(trace_handle.get(),FILE_MAP_WRITE)||!trace.empty()||!trace_handle.close())return child_hold();
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  const auto session=c4c::d::ipc::self_session(*worker);
  if(!session||!c4c::d::ipc::exact_session(*supervisor,*worker,*session))return child_hold();
#endif
  child_cut=ChildCut::hello;
  if(!deadline.live()||!w::wait_exact(ipc[2].get(),deadline.left(),WAIT_OBJECT_0)||!deadline.live()||
      !live_peer(ipc[6].get(),*supervisor))return child_hold();
  const auto command_page=commands.snapshot();
  const auto authority=a::bytes_at<sizeof(c::Packet)>(command_page,a::side_at);
  const auto admitted=c::decode(authority);
  child_cut=ChildCut::authority;
  if(!admitted||admitted->role!=c::Role::authority||admitted->peer!=*supervisor||
      !a::page_exact(command_page,c::hello(*admitted,authority),w::Frame{},authority))return child_hold();
  const auto temp=a::environment(L"RUNNER_TEMP"),volume=c::volume_path(admitted->volume);
  if(!temp||!volume||!fixed_paths(*admitted,fs::path(*temp)))return child_hold();
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  const auto selected=fixture_root(admitted->selected_root);
  if(!selected||!c::fixed_letter_absent(*selected))return child_hold();
#endif
  a::Directory stage;ChildOwner ownership;
  auto inherited=handles[7];handles[7]=INVALID_HANDLE_VALUE;
  child_cut=ChildCut::adopt;
  if(!stage.open(fs::path(admitted->stage_path))||!b::identity_match(stage.id(),admitted->seal.file.parent)||
      !stage.repeat()||!SetHandleInformation(inherited,HANDLE_FLAG_INHERIT,0)||!w::flag_exact(inherited,false)||
      !ownership.output.adopt(inherited,fs::path(admitted->backing_path),admitted->seal)||
      inherited!=INVALID_HANDLE_VALUE||ownership.output.state()!=TransferOutputState::active||
      !stage.repeat()||!image.repeat()||!live_peer(ipc[6].get(),*supervisor)||!deadline.live())return child_hold();
  auto provider=ownership.output.active_provider();
  if(!provider||ownership.output.active_provider())return child_hold();
  auto observed=std::make_shared<c::ObservedBacking>(std::move(provider));
  if(provider)return child_hold();
  child_cut=ChildCut::provider;
  if(!c::stock_dokan())return child_hold();
  const auto start_privilege=fixed_carrier_manage_volume_privilege();
  if(!start_privilege.observed)return child_hold(); // query only; no privilege adjustment
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  ownership.bridge=std::make_unique<FixedCarrierLocalBridge>(observed,admitted->seal.checkpoint.accepted,
      c::limits,c::encoding,stage.path()/L"mount-rw",FixedCarrierLocalRole::rw,*selected,
      fs::path(admitted->backing_path));
#else
  ownership.bridge=std::make_unique<FixedCarrierLocalBridge>(observed,admitted->seal.checkpoint.accepted,
      c::limits,c::encoding,stage.path()/L"mount-rw",FixedCarrierLocalRole::rw);
#endif
  auto& bridge=*ownership.bridge;
  bridge.start_provider();
  if(!deadline.live())return child_hold();
  child_cut=ChildCut::namespace_ready;
  bridge.prepare_namespace([](const FixedCarrierLocalVolumeObservation&){},[](const FixedCarrierLocalReadyObservation&){});
  if(!deadline.live())return child_hold();
  child_cut=ChildCut::attach;
  FixedCarrierLocalLowerObservation lower{};
  bridge.attach_native({c::unpack_guid(admitted->disk),c::image_data,512},nullptr,
                       [&](const FixedCarrierLocalLowerObservation& value){lower=value;});
  if(!lower.admitted||!lower.handle_retired||!lower.role_flags_exact||lower.drive!=DRIVE_FIXED||
     !deadline.live())return child_hold();
  child_cut=ChildCut::bind;
  bridge.bind_native(*volume,admitted->partition_at,admitted->partition_bytes,L"FLITZP0");
  if(!deadline.live())return child_hold();
  child_cut=ChildCut::letter;
  unsigned letter_pass=0;
  bridge.assign_fixture_letter([&](const FixedCarrierLocalLetterObservation& v){if(v.exact)++letter_pass;});
  if(letter_pass!=2||!bridge.fixture_letter_exact()||!deadline.live())return child_hold();
  child_cut=ChildCut::guest_initial;
  const auto before=c::guest(*volume,false,false,false,&admitted->guest,deadline);
  if(!before||before->reads!=18||before->writes||before->flushes||!bridge.fixture_letter_exact())return child_hold();
  const auto ready_prefix=operations(bridge);const auto lower_before=observed->successful();
  const auto ready=c::ready(*admitted,authority,*worker);
  child_cut=ChildCut::ready;
  if(!w::nonzero(ready)||!trace.empty()||!stage.repeat()||!live_peer(ipc[6].get(),*supervisor)||
      !receipts.publish(0,ready)||!SetEvent(ipc[3].get())||!deadline.live())return child_hold();
  child_cut=ChildCut::stop;
  const auto stop=c::stop(*admitted,authority);
  if(!w::nonzero(stop)||!w::wait_exact(ipc[4].get(),deadline.left(),WAIT_OBJECT_0)||!deadline.live()||
      !live_peer(ipc[6].get(),*supervisor)||
      !a::page_exact(commands.snapshot(),c::hello(*admitted,authority),stop,authority)||
      !stage.repeat()||!bridge.fixture_letter_exact())return child_hold();
  const auto stop_prefix=operations(bridge);const auto lower_after=observed->successful();
  if(!prefix(ready_prefix,stop_prefix)||ready_prefix.size()>=stop_prefix.size()||
      named(ready_prefix)>=named(stop_prefix)||lower_before>=lower_after)return child_hold();
  child_cut=ChildCut::guest_final;
  const auto after=c::guest(*volume,false,false,true,&admitted->guest,deadline);
  if(!after||after->reads!=18||after->writes||after->flushes||!bridge.fixture_letter_exact())return child_hold();
  child_cut=ChildCut::remove;
  bridge.remove_fixture_letter([&](const FixedCarrierLocalLetterObservation& v){if(v.exact)++letter_pass;});
  if(letter_pass!=4||!deadline.live())return child_hold();
  child_cut=ChildCut::detach;
  bridge.detach_native();
  if(bridge.state()!=FixedCarrierLocalState::native_retired||!deadline.live())return child_hold();
  child_cut=ChildCut::drain;
  unsigned drain_pass=0;
  bridge.retire_provider([&](const FixedCarrierLocalDrainObservation& v){
    if(std::string_view(v.result)=="PASS"&&v.snapshot.state==DokanFixedCarrier::DrainState::complete&&
       !v.snapshot.active&&!v.snapshot.cleaned&&
       v.snapshot.cleanup==v.snapshot.close&&!v.snapshot.fault)++drain_pass;
  });
  if(drain_pass!=1||bridge.state()!=FixedCarrierLocalState::provider_retired||!deadline.live())return child_hold();
  child_cut=ChildCut::seal;
  const auto closed=bridge.seal_healthy();
  if(bridge.state()!=FixedCarrierLocalState::healthy_sealed||bridge.fenced()||bridge.active_contexts()||
      closed.transferred||!deadline.live())return child_hold();
  const auto all=operations(bridge);const auto counters=bridge.counters();
  if(!prefix(ready_prefix,all)||!prefix(stop_prefix,all)||!counters.mounted||!counters.unmounted||
      counters.lifecycle_fault||counters.failed_flush||counters.cleanup!=counters.close||observed->refused())
    return child_hold();
  std::vector<c::Audit> audit;audit.reserve(c::audit_limit);
  const auto census=bridge.observe_open_audit([&](std::size_t index,const DokanFixedCarrier::OpenTrace& v){
    if(index!=audit.size()||audit.size()>=c::audit_limit)throw std::runtime_error("B2 actual audit range");
    c::Audit row{};
    row.value={v.kind,v.access,v.mapped,v.options,v.share,v.disposition,v.flags,
      static_cast<std::uint32_t>(v.requestor),static_cast<std::uint32_t>(v.reason),static_cast<std::uint32_t>(v.status)};
    row.mapped_valid=v.mapped_valid;audit.push_back(row);
  });
  if(census.limit||census.complete!=census.reserved||census.complete!=audit.size())return child_hold();
  const auto last_privilege=fixed_carrier_manage_volume_privilege();
  if(!last_privilege.observed||last_privilege.present!=start_privilege.present||
      last_privilege.enabled!=start_privilege.enabled)return child_hold();
  const auto& original=admitted->seal.checkpoint.accepted;
  c::TraceMeta meta{};
  meta.attempt=admitted->attempt;meta.initial_sequence=original.sequence;meta.initial_generation=original.generation;
  meta.final_sequence=closed.sequence;meta.final_generation=closed.generation;
  meta.reads=counters.reads;meta.writes=counters.writes;meta.written=counters.written;
  meta.named=counters.named_flush;meta.committed=counters.committed_flush;meta.failed=counters.failed_flush;
  meta.cleanup=counters.cleanup;meta.close=counters.close;
  meta.lower_success=observed->successful();meta.lower_refused=observed->refused();
  meta.named_before=named(ready_prefix);meta.named_after=named(stop_prefix);
  meta.lower_before=lower_before;meta.lower_after=lower_after;meta.active=0;meta.cleaned=0;
  meta.ready_rows=static_cast<std::uint32_t>(ready_prefix.size());meta.stop_rows=static_cast<std::uint32_t>(stop_prefix.size());
  // Parent STOP is published only after the parent has verified and closed
  // its known exact guest operation, and worker independently checks the
  // intended guest bytes via the held exact GUID route before removal.
  meta.phases=c::phase_mask;meta.authority=c::digest(authority);
  const c::TraceExpected wanted{meta.attempt,meta.initial_sequence,meta.initial_generation,
      meta.final_sequence,meta.final_generation,meta.authority};
  child_cut=ChildCut::trace;
  std::vector<std::byte> page(c::trace_section_bytes);
  std::vector<c::Interval> scratch(c::trace_limit);
  const auto checked=c::encode_trace(page,meta,all,audit,wanted,scratch);
  if(!checked||!deadline.live())return child_hold();
  auto final=original;final.sequence=closed.sequence;final.generation=closed.generation;
  // Sealed bridge has retired its native, callback, parent and carrier
  // authority. Destroy it and the sole issued wrapper before Output checks
  // that the remaining underlying strong owner is its one transfer control.
  ownership.bridge.reset();observed.reset();DokanShutdown();
  child_cut=ChildCut::output_retire;
  TransferObservedOutputSeal sealed{};
  const TransferObservedRetirement observed_final{final,closed,checked->digest,c::capacity,checked->nonempty_writes};
  if(!deadline.live()||!stage.repeat()||
      !ownership.output.retire_observed_after_bridge(observed_final,sealed)||
      ownership.output.state()!=TransferOutputState::retired||sealed.trace_digest!=checked->digest||
      !sealed.observed.backing_closed||!sealed.observed.parent_closed||
      !stage.repeat()||!image.repeat()||!live_peer(ipc[6].get(),*supervisor)||!deadline.live()||!stage.close())
    return child_hold();
  auto report=*admitted;report.role=c::Role::terminal;report.peer=*worker;report.seal=sealed.observed;
  report.initial_authority=c::digest(authority);report.trace=checked->digest;report.trace_writes=checked->nonempty_writes;
  report.phases=meta.phases;
  const auto reply=c::encode(report);
  child_cut=ChildCut::terminal;
  if(!reply||!c::final_matches(report,*admitted,authority,*worker,*checked)||!trace.publish(page)||!trace.close())
    return child_hold();
  const auto terminal=c::terminal(*admitted,*reply,*worker);
  if(!w::nonzero(terminal)||!receipts.side(*reply)||!receipts.publish(1,terminal)||
      !SetEvent(ipc[5].get())||!deadline.live()||!commands.close()||!receipts.close())return child_hold();
  child_cut=ChildCut::close;
  for(auto& h:ipc)if(!h.close())return child_hold();
  return image.close()?0:child_hold();
}

struct ColdNativeOwner {
  std::unique_ptr<FixedVhdConnection> connection;
  ~ColdNativeOwner(){
    if(connection&&connection->state()!=FixedVhdState::retired)(void)connection.release();
  }
};
struct ExportProof {
  a::Stamp file{};
  std::uint64_t writes=0,native_writes=0,raw_pieces=0,guest_reads=0;
};
std::optional<ExportProof> recovery_export(const std::shared_ptr<c::HeldRead>& seed,
    const std::shared_ptr<c::HeldRead>& cold,a::Directory& stage,const c::Envelope& observed,
    const c::ColdComparison& compared,const std::wstring& volume,const c::Deadline& limit,
    FixedCarrierLocalRoot selected=FixedCarrierLocalRoot::fixture()) {
  const auto dir=stage.path()/L"cold-export";
  const auto path=dir/L"carrier.vhd";
  if(!a::ordinary_local(dir)||!a::ordinary_local(path)||!stage.repeat()||!a::absent(dir)||
      !CreateDirectoryW(dir.c_str(),nullptr)||!stage.repeat()||!a::absent(path)||!limit.live())return {};
  a::Directory parent;if(!parent.open(dir)||!parent.repeat())return {};
  auto target=std::make_shared<c::RawTarget>();
  if(!target->create(path,parent,limit)||target->identity()==cold->admitted().file||
      target->identity()==seed->admitted().file||
      parent.id().volume!=cold->admitted().file.volume||
      target->identity().volume!=cold->admitted().file.volume)return {};
  const auto src=c::backing_token(cold->admitted().file),dst=c::backing_token(target->identity());
  const auto source_owner=c::owner_token(src),target_owner=c::owner_token(dst);
  if(!w::nonzero(src)||!w::nonzero(dst)||src==dst||!w::nonzero(source_owner)||
      !w::nonzero(target_owner)||source_owner==target_owner||
      !seed->repeat()||!cold->repeat()||!parent.repeat())return {};
  const auto& accepted=observed.seal.checkpoint.accepted;
  const FixedCarrierSeedExportAuthority authority{source_owner,target_owner,src,dst,cold->extent(),
      cold->content_revision(),c::logical_extent,compared.logical};
  ExportProof proof{};
  std::shared_ptr<c::HeldRead> target_cold;
  {
    FixedFileCarrier::SeedExport export_once(cold,accepted,authority,c::export_limits);
    export_once.stage(target);
    if(export_once.state()!=FixedCarrierSeedExportState::pending_cold||
       export_once.failure()!=FixedCarrierSeedExportFailure::none||target.use_count()!=1||
       !parent.repeat()||!cold->repeat()||!seed->repeat())return {};
    proof.writes=target->writes();proof.native_writes=target->native_writes();
    if(proof.writes!=65||proof.native_writes!=1025||!target->close(proof.file))return {};
    target.reset(); // known native close, sole writer strong owner expired
    target_cold=std::make_shared<c::HeldRead>();
    if(!target_cold->open(path,parent,limit,nullptr,&proof.file)||
       c::backing_token(target_cold->admitted().file)!=dst||!target_cold->repeat())return {};
    export_once.verify_cold(target_cold,target_owner,dst,target_cold->content_revision(),true);
    if(export_once.state()!=FixedCarrierSeedExportState::verified||
       export_once.failure()!=FixedCarrierSeedExportFailure::none)return {};
    const auto receipt=export_once.take_verified();
    if(!receipt||export_once.take_verified()||receipt->accepted.image!=accepted.image||
       receipt->accepted.inode!=accepted.inode||receipt->accepted.sequence!=accepted.sequence||
       receipt->accepted.generation!=accepted.generation||receipt->accepted.data_bytes!=accepted.data_bytes||
       receipt->accepted.trailer!=accepted.trailer||receipt->source_backing_digest!=compared.raw||
       receipt->target_extent!=c::logical_extent||receipt->cold_revision!=1||
       receipt->authority.source_owner!=source_owner||receipt->authority.target_owner!=target_owner||
       receipt->authority.source_backing!=src||receipt->authority.target_backing!=dst||
       receipt->authority.source_extent!=cold->extent()||receipt->authority.source_revision!=1||
       receipt->authority.target_capacity!=c::logical_extent||receipt->authority.logical_digest!=compared.logical)
      return {};
  }
  if(!target_cold||target_cold.use_count()!=1||!seed->repeat()||!cold->repeat()||!parent.repeat())return {};
  const auto pre=c::observe_whole(target_cold,true);
  if(!pre||pre->raw_blake3!=compared.logical||pre->sha256!=compared.sha256||
      pre->footer!=accepted.trailer||!target_cold->close()||!c::fixed_letter_absent(selected)||!limit.live())return {};
  proof.raw_pieces=pre->pieces;target_cold.reset();
  // Independently cold verified ordinary raw copy only. Neither original
  // seed nor compressed backing is attached or selected. One read-only
  // stock API connection, no drive-letter assignment and no fallback.
  parent_phase="read-only-export-native-open";
  ColdNativeOwner native;
  native.connection=std::make_unique<FixedVhdConnection>(path,FixedVhdRole::carrier,
      FixedVhdGeometry{c::unpack_guid(observed.disk),c::image_data,512},true);
  native.connection->open();native.connection->attach();
  if(native.connection->state()!=FixedVhdState::attached||!limit.live())return {};
  native.connection->bind_ntfs(volume,observed.partition_at,observed.partition_bytes,L"FLITZP0");
  if(native.connection->state()!=FixedVhdState::attached||!c::fixed_letter_absent(selected)||!limit.live())return {};
  parent_phase="read-only-export-guest";
  const auto proof_guest=c::guest(volume,false,false,true,&observed.guest,limit);
  if(!proof_guest||proof_guest->reads!=18||proof_guest->writes||proof_guest->flushes)return {};
  proof.guest_reads=proof_guest->reads;
  parent_phase="read-only-export-retire";
  native.connection->detach();
  if(native.connection->state()!=FixedVhdState::retired||!limit.live())return {};
  native.connection.reset();
  // A new read-only held raw object after known read-only VHD detach;
  // repeat complete bytes, not just unchanged metadata before attachment.
  auto check=std::make_shared<c::HeldRead>();
  if(!check->open(path,parent,limit,nullptr,&proof.file))return {};
  const auto post=c::observe_whole(check,true);
  if(!post||post->raw_blake3!=pre->raw_blake3||post->sha256!=pre->sha256||
      post->footer!=pre->footer||post->pieces!=pre->pieces||!check->close()||
      !parent.repeat()||!parent.close()||!stage.repeat()||!seed->repeat()||!cold->repeat()||
      !c::fixed_letter_absent(selected))return {};
  return proof;
}
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
} // namespace
int flitzfs::detail::h10_c4c::MountedSupervisor::run(int argc,wchar_t** argv,ctl::SupervisorGate* controller_gate) {
  if(!controller_gate||!controller_gate->prepared())return hold;
#else
int parent(int argc,wchar_t** argv
#if defined(FLITZFS_H10_C1_CONTROLLER)
    ,c1::SupervisorGate* controller_gate
#endif
) {
#if defined(FLITZFS_H10_C1_CONTROLLER)
  if(!controller_gate)return hold;
#endif
#endif
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  if(argc!=9||!host())return hold;
  const auto selected_arg=std::wstring_view(argv[8]);
  if(selected_arg.size()!=1||selected_arg[0]!=static_cast<wchar_t>(c::fixture_selected_root))return hold;
  const auto selected=fixture_root(static_cast<std::uint8_t>(selected_arg[0]));
  if(!selected)return hold;
  const auto selected_root=*selected;
#else
  if(argc!=8||!host())return hold;
  const auto selected_root=FixedCarrierLocalRoot::fixture();
#endif
  parent_phase="stage-admission";
  // A separate cooperative preparation/cold deadline is allowed; the
  // resident worker has one absolute lifecycle deadline, never reset at
  // READY, STOP or a failed observation.
  c::Deadline preparation;
  const auto temp=a::environment(L"RUNNER_TEMP"),seed_hex=a::environment(L"FLITZ_H2_SEED_SHA256");
  if(!temp||!seed_hex)return hold;
  const auto seed_sha=parse_hex<32>(*seed_hex);
  const auto volume_id=parse_volume(argv[3]),disk=parse_guid(argv[4]);
  const auto offset=decimal(argv[5]),length=decimal(argv[6]);
  const auto guest=parse_guest(argv[7]);
  const fs::path path(argv[2]),backing_path=path/carrier_leaf,seed_path=path/L"authored-empty-fixed.vhd";
  if(!seed_sha||!w::nonzero(*seed_sha)||!volume_id||!disk||!offset||!length||!*offset||
      *offset%512||*offset>=c::image_data||!*length||*length%512||*length>c::image_data-*offset||
      !guest||!fixed_stage(path,fs::path(*temp))||!a::ordinary_local(backing_path)||
      !a::ordinary_local(seed_path))return hold;
  const auto volume=c::volume_path(*volume_id);
  if(!volume)return hold;
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  if(!selected_root.distinct_path(path.native())||!selected_root.distinct_path(backing_path.native())||
      !c::fixed_letter_absent(selected_root))return hold;
  HeldAncestors ancestry;
  if(!ancestry.open(fs::path(*temp)))return hold;
#endif
  a::Directory root,stage;
  c::HeldExecutable image;
  w::Attempt attempt{};
  const auto self=w::process_birth(GetCurrentProcess());
  if(!self||!w::exact_random(attempt)||!root.open(fs::path(*temp))||!stage.open(path)||
      !root.repeat()||!stage.repeat()||!image.open()||
#if !defined(FLITZFS_H10_C4C_DURABLE_APP)
      !a::absent(backing_path)||
#endif
      !a::absent(path/L"mount-rw")||!a::absent(path/L"cold-export")||!preparation.live())return hold;
  parent_phase="maintained-stock-seed";
  // Stock producer already detached the exact authorised fixed VHD. Hold
  // that same read-only ordinary share0 source throughout preparation,
  // transfer and independent cold/export. Distinct from the worker image.
  // Source lifetime has an absolute fixture-wide separate cooperative cap.
  c::Deadline source_limit(3*c::stage_ms);
  auto source=std::make_shared<c::HeldRead>();
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  const auto trusted=controller_gate->prepared();
  if(!trusted||!prepared_receipt(*trusted)||!b::identity_match(stage.id(),trusted->closed.file.parent)||
     !source->open(seed_path,stage,source_limit,nullptr,&trusted->seed_stamp)||
     source->admitted()!=trusted->seed_stamp||source->extent()!=c::logical_extent)return hold;
#else
  if(!source->open(seed_path,stage,source_limit)||source->extent()!=c::logical_extent)return hold;
#endif
  const auto initial_seed=c::observe_whole(source,true);
  if(!initial_seed||initial_seed->sha256!=*seed_sha||initial_seed->pieces!=65||
      !c::guest_model_sha(false)||!c::guest_model_sha(true))return hold;
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  if(initial_seed->sha256!=trusted->seed.sha256||initial_seed->raw_blake3!=trusted->seed.raw_blake3||
     initial_seed->footer!=trusted->seed.footer||initial_seed->pieces!=trusted->seed.pieces||
     source->calls()!=65||!source->repeat()||!root.repeat()||!stage.repeat()||!ancestry.repeat())return hold;
  struct JournalOwner {
    std::unique_ptr<MountedJournal> value=std::make_unique<MountedJournal>();
    bool closed=false;
    ~JournalOwner(){if(!closed&&value){value->hold();(void)value.release();}}
  } journal;
  std::shared_ptr<StoreByteIo> output; // never a supervisor creator/writer alias
  FixedCarrierOutputTransfer transfer_owner;
  HANDLE extracted=INVALID_HANDLE_VALUE;
  TransferOutputSeal initial{};
  parent_phase="durable-live-intent";
  if(!journal.value->begin(backing_path,stage,*trusted,attempt,selected_root,preparation)||
     !ancestry.repeat()||!root.repeat()||!stage.repeat()||!source->repeat()||!preparation.live())return hold;
  parent_phase="durable-exclusive-reopen";
  if(!journal.value->reopen(transfer_owner,stage,extracted,initial,preparation)||
     !ancestry.repeat()||!root.repeat()||!stage.repeat()||!source->repeat()||!preparation.live())return hold;
#else
  const auto source_id=c::owner_token(c::backing_token(source->admitted().file));
  StoreIdentity target_id=attempt;
  if(!w::nonzero(source_id)||source_id==target_id)return hold;
  const auto destination=volume_file_destination(backing_path);
  if(destination.available_growth<c::capacity||destination.geometry.maximum_extent<c::capacity||
      !stage.repeat()||!source->repeat())return hold;
  auto output=new_volume_file(backing_path,b::contract,c::capacity,destination.volume_root);
  const FixedCarrierSeedBinding seed{source_id,source->content_revision(),c::image_data,
      initial_seed->footer,initial_seed->raw_blake3};
  const auto prior_calls=source->calls();
  const auto admitted=FixedFileCarrier::provision_verified_seed(source,output,seed,target_id,c::limits,c::encoding);
  if(source->calls()-prior_calls!=195||source->content_revision()!=1||admitted.seed_digest!=initial_seed->raw_blake3||
      admitted.accepted.image!=target_id||admitted.accepted.data_bytes!=c::image_data||
      admitted.accepted.trailer!=initial_seed->footer||output.use_count()!=1||!source->repeat()||
      !stage.repeat()||!root.repeat()||!preparation.live())return hold;
  parent_phase="exact-output-extract";
  FixedCarrierOutputTransfer transfer_owner;
  HANDLE extracted=INVALID_HANDLE_VALUE;
  TransferOutputSeal initial{};
  const TransferCheckpoint checkpoint{admitted.accepted,initial_seed->raw_blake3,c::capacity};
#if defined(FLITZFS_H10_C3_EXISTING_ROOT)
  // Seed the synthetic disposable carrier once, close its exact healthy
  // creator file object, then treat it as an EXISTING admitted carrier.
  // Never claim uninterrupted same-file-object continuity across the last
  // close; the independently held stage and complete trusted closed seal
  // are the authority for the sole new OPEN_EXISTING share0 file object.
  parent_phase="existing-creator-retire";
  FixedCarrierOutputTransfer creator;
  TransferOutputSeal closed{};
  if(!ancestry.repeat()||!root.repeat()||!stage.repeat()||!source->repeat()||
      !c::fixed_letter_absent(selected_root)||!preparation.live()||
      !creator.retire_prepared(output,backing_path,checkpoint,closed)||output||
      creator.state()!=TransferOutputState::retired||!closed.parent_closed||!closed.backing_closed||
      !b::identity_match(stage.id(),closed.file.parent)||!ancestry.repeat()||
      !root.repeat()||!stage.repeat()||!source->repeat()||!preparation.live())return hold;
  parent_phase="existing-exclusive-reopen";
  if(!c::fixed_letter_absent(selected_root)||
      !transfer_owner.reopen_existing(backing_path,closed,extracted,initial)||
      initial.file!=closed.file||initial.profile!=closed.profile||initial.raw!=closed.raw||
      initial.checkpoint.logical!=closed.checkpoint.logical||
      !ancestry.repeat()||!root.repeat()||!stage.repeat()||!source->repeat()||
      !preparation.live())return hold;
#else
  if(!transfer_owner.extract(output,backing_path,checkpoint,extracted,initial))return hold;
#endif
#endif
  if(output||transfer_owner.state()!=TransferOutputState::transferred||extracted==INVALID_HANDLE_VALUE||
      !w::flag_exact(extracted,false)||!initial.parent_closed||initial.backing_closed||
      !b::identity_match(stage.id(),initial.file.parent)||!stage.repeat()||!root.repeat())return hold;
  a::ExplicitHandle local;a::Stamp before{};
  if(!local.take(extracted)||!a::ordinary_stamp(local.get(),backing_path,before)||
      !b::same_preclose(before,initial.file,true)||!sharing_refused(backing_path)||
      before.file==source->admitted().file||before.file.volume!=source->admitted().file.volume)return hold;
  extracted=INVALID_HANDLE_VALUE;
  c::Envelope authority_value{};
  authority_value.attempt=attempt;authority_value.peer=*self;authority_value.seal=initial;
  authority_value.backing_path=backing_path.native();authority_value.stage_path=path.native();
  authority_value.disk=*disk;authority_value.partition_at=*offset;authority_value.partition_bytes=*length;
  authority_value.volume=*volume_id;authority_value.guest=*guest;
  authority_value.guest_before=c::guest_initial_sha;authority_value.guest_after=c::guest_final_sha;
  authority_value.seed_sha=*seed_sha;
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  authority_value.selected_root=static_cast<std::uint8_t>(selected_root.letter());
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  const auto authority=journal.value->worker_authority(authority_value,stage,preparation);
#else
  const auto authority=c::encode(authority_value);
#endif
  if(!authority||!fixed_paths(authority_value,root.path())||!preparation.live())return hold;
  parent_phase="child-command-section";
  c::PageView commands,receipts;c::TraceView trace;
  std::array<w::Handle,7> inherited_ipc{};w::Handle trace_child;
  w::Handle begin,ready_event,stop_event,terminal_event;
  if(!c::section(commands,inherited_ipc[0],FILE_MAP_WRITE,FILE_MAP_READ))return hold;
  parent_phase="child-receipt-section";
  if(!c::section(receipts,inherited_ipc[1],FILE_MAP_READ,FILE_MAP_WRITE))return hold;
  parent_phase="child-begin-event";
  if(!w::make_event(begin,inherited_ipc[2],EVENT_MODIFY_STATE,SYNCHRONIZE))return hold;
  parent_phase="child-ready-event";
  if(!w::make_event(ready_event,inherited_ipc[3],SYNCHRONIZE,EVENT_MODIFY_STATE))return hold;
  parent_phase="child-stop-event";
  if(!w::make_event(stop_event,inherited_ipc[4],EVENT_MODIFY_STATE,SYNCHRONIZE))return hold;
  parent_phase="child-terminal-event";
  if(!w::make_event(terminal_event,inherited_ipc[5],SYNCHRONIZE,EVENT_MODIFY_STATE))return hold;
  if(!c::trace_section(trace,trace_child,parent_phase))return hold;
  parent_phase="child-supervisor-reference";
  inherited_ipc[6]=w::duplicate(GetCurrentProcess(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,true);
  a::ExplicitHandle inherited_backing;
  HANDLE duplicate=nullptr;
  if(!inherited_ipc[6].valid())return hold;
  parent_phase="child-backing-duplicate";
  if(!DuplicateHandle(GetCurrentProcess(),local.get(),GetCurrentProcess(),&duplicate,0,TRUE,DUPLICATE_SAME_ACCESS))return hold;
  parent_phase="child-backing-owner";
  if(!inherited_backing.take(duplicate))return hold;
  parent_phase="child-backing-inheritance";
  if(!w::flag_exact(duplicate,true))return hold;
  std::array<HANDLE,9> inheritance{};
  for(std::size_t i=0;i<inherited_ipc.size();++i)inheritance[i]=inherited_ipc[i].get();
  inheritance[7]=inherited_backing.get();inheritance[8]=trace_child.get();
  c::Attributes9 attributes;
  parent_phase="child-attribute-list";
  if(!attributes.create(inheritance))return hold;
  parent_phase="child-admission-image-repeat";
  if(!image.repeat())return hold;
  parent_phase="child-preparation-deadline";
  if(!preparation.live())return hold;
  parent_phase="child-arguments";
  auto args=L"\""+image.path().native()+L"\" "+std::wstring(child_role);
  for(auto h:inheritance)args+=L" "+std::to_wstring(reinterpret_cast<std::uintptr_t>(h));
  if(args.size()>4096)return hold;
  STARTUPINFOEXW startup{};
  startup.StartupInfo.cb=static_cast<DWORD>(sizeof(startup));startup.lpAttributeList=attributes.get();
  PROCESS_INFORMATION process_info{};
  const auto image_parent=image.path().parent_path();
  c::Deadline lifecycle;
  parent_phase="child-process-create";
  if(!CreateProcessW(image.path().c_str(),args.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT,
                      nullptr,image_parent.c_str(),&startup.StartupInfo,&process_info))return hold;
  w::Handle process(process_info.hProcess),thread(process_info.hThread);
  parent_phase="child-process-handle";
  if(!process.valid())return hold;
  parent_phase="child-thread-handle";
  if(!thread.valid())return hold;
  parent_phase="child-thread-close";
  if(!thread.close())return hold;
  parent_phase="child-process-birth";
  const auto worker=w::process_birth(process.get());
  if(!worker||worker->pid!=process_info.dwProcessId||*worker==*self)return hold;
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  const auto session=d::ipc::self_session(*self);
  if(!session||!d::ipc::exact_session(*self,*worker,*session))return hold;
#endif
  parent_phase="child-process-live";
  if(!live_peer(process.get(),*worker))return hold;
  parent_phase="child-process-image";
  if(!image.child_image(process.get()))return hold;
  parent_phase="child-process-restrict";
  auto restricted=w::duplicate(process.get(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,false);
  if(!restricted.valid())return hold;
  parent_phase="child-restricted-birth";
  if(w::process_birth(restricted.get())!=worker)return hold;
  parent_phase="child-original-process-close";
  if(!process.close())return hold;
  process=std::move(restricted);
  constexpr std::array<const char*,7> close_phases{"child-command-copy-close","child-receipt-copy-close",
      "child-begin-copy-close","child-ready-copy-close","child-stop-copy-close","child-terminal-copy-close",
      "child-supervisor-copy-close"};
  for(std::size_t i=0;i<inherited_ipc.size();++i){
    parent_phase=close_phases[i];
    if(!inherited_ipc[i].close())return hold;
  }
  parent_phase="child-trace-copy-close";
  if(!trace_child.close())return hold;
  parent_phase="parent-backing-retirement";
  if(!local.close()||!inherited_backing.close()||!stage.repeat()||!root.repeat()||
      !image.repeat()||!source->repeat()||!live_peer(process.get(),*worker)||!lifecycle.live())return hold;
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  if(!ancestry.repeat()||!c::fixed_letter_absent(selected_root))return hold;
#endif
  parent_phase="hello-ready";
  const auto hello=c::hello(authority_value,*authority),ready=c::ready(authority_value,*authority,*worker);
  if(!w::nonzero(hello)||!w::nonzero(ready)||!commands.side(*authority)||
      !commands.publish(0,hello)||!SetEvent(begin.get())||!lifecycle.live())return hold;
  const std::array wait_handles{ready_event.get(),process.get()};
  const auto observed=WaitForMultipleObjects(static_cast<DWORD>(wait_handles.size()),
      wait_handles.data(),FALSE,lifecycle.left());
  if(observed==WAIT_OBJECT_0+1){
    DWORD child_exit=0;
    if(w::exited_birth(process.get(),*worker,child_exit))
      std::cout<<"H10_B2_CHILD_HOLD phase=before-ready natural_exit="<<child_exit<<std::endl;
    return hold;
  }
  if(observed!=WAIT_OBJECT_0||!lifecycle.live()||!live_peer(process.get(),*worker)||
      !w::wait_exact(terminal_event.get(),0,WAIT_TIMEOUT)||
      !a::page_exact(receipts.snapshot(),ready,w::Frame{},c::Packet{})||!trace.empty()||
      !live_peer(process.get(),*worker)||!w::wait_exact(terminal_event.get(),0,WAIT_TIMEOUT))return hold;
#if defined(FLITZFS_H10_C1_CONTROLLER) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  parent_phase="controller-ready-patch-gate";
  if(!controller_gate->ready_for_patch(*volume,lifecycle)||!lifecycle.live())return hold;
#endif
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  if(!ancestry.repeat()||!root.repeat()||!stage.repeat()||!c::fixed_letter(*volume,selected_root))return hold;
  parent_phase="actual-local-selected-guest-write";
#else
  parent_phase="actual-local-r-guest-write";
#endif
  // Exact existing file via the one held DRIVE_FIXED letter, not a path
  // fallback. Independently trusted volume/file identity and complete
  // before/after model; one actual authored patch, one actual flush, and
  // known guest close before a STOP can be written.
  const auto changed=c::guest(*volume,true,true,false,&authority_value.guest,lifecycle,selected_root);
  if(!changed||changed->reads!=36||changed->writes!=1||changed->flushes!=1||
      changed->identity!=authority_value.guest||!live_peer(process.get(),*worker)||
      !w::wait_exact(terminal_event.get(),0,WAIT_TIMEOUT)||
      !a::page_exact(receipts.snapshot(),ready,w::Frame{},c::Packet{})||!trace.empty()||
      !source->repeat()||!stage.repeat()||!c::fixed_letter(*volume,selected_root)||!lifecycle.live())return hold;
#if defined(FLITZFS_H10_C1_CONTROLLER) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  parent_phase="controller-patch-complete-stop-gate";
  if(!controller_gate->patched_wait_stop(lifecycle)||!lifecycle.live())return hold;
#endif
  parent_phase="stop-and-held-natural-exit";
  const auto stop=c::stop(authority_value,*authority);
  if(!w::nonzero(stop)||!commands.publish(1,stop)||!SetEvent(stop_event.get())||!lifecycle.live()||
      !w::wait_exact(process.get(),lifecycle.left(),WAIT_OBJECT_0)||!lifecycle.live())return hold;
  DWORD exit=0;
  if(!w::exited_birth(process.get(),*worker,exit))return hold;
  if(exit!=0){
    std::cout<<"H10_B2_CHILD_HOLD phase=after-stop natural_exit="<<exit<<std::endl;return hold;
  }
  if(!w::wait_exact(terminal_event.get(),0,WAIT_OBJECT_0)||!c::fixed_letter_absent(selected_root))return hold;
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  if(!ancestry.repeat())return hold;
#endif
  parent_phase="terminal-and-independent-trace";
  const auto page=receipts.snapshot(),repeat=receipts.snapshot();
  const auto packet=a::bytes_at<sizeof(c::Packet)>(page,a::side_at);
  const auto verified=c::decode(packet);
  if(page!=repeat||!verified||verified->role!=c::Role::terminal||
      !w::nonzero(c::terminal(authority_value,packet,*worker))||
      !a::page_exact(page,ready,c::terminal(authority_value,packet,*worker),packet)||
      !a::page_exact(commands.snapshot(),hello,stop,*authority)||
      !stage.repeat()||!root.repeat()||!image.repeat()||!source->repeat()||!lifecycle.live())return hold;
  std::vector<std::byte> trace_page(c::trace_section_bytes),trace_repeat(c::trace_section_bytes);
  std::vector<c::Interval> scratch(c::trace_limit);
  if(!trace.snapshot(trace_page)||!trace.snapshot(trace_repeat)||trace_page!=trace_repeat||!trace.close())return hold;
  const auto& first=authority_value.seal.checkpoint.accepted;const auto& last=verified->seal.checkpoint.accepted;
  const c::TraceExpected expected{attempt,first.sequence,first.generation,last.sequence,last.generation,c::digest(*authority)};
  const auto trace_result=c::decode_trace(trace_page,expected,scratch);
  if(!trace_result||!c::final_matches(*verified,authority_value,*authority,*worker,*trace_result)||
      !source->repeat()||!stage.repeat()||!root.repeat())return hold;
  // No accepted worker ownership remains; only now reopen a distinct
  // cold read-only object and independently observe accepted geometry.
  parent_phase="independent-cold";
  c::Deadline cold_limit;
  auto cold=std::make_shared<c::HeldRead>();
  if(!b::identity_match(stage.id(),verified->seal.file.parent)||
      !cold->open(backing_path,stage,cold_limit,&verified->seal.file)||
      !cold->repeat()||!source->repeat())return hold;
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  if(!b::same_preclose(cold->admitted(),verified->seal.file,true))return hold;
#endif
  const auto compared=c::compare_cold(source,cold,verified->seal,
      std::span<const c::Interval>(scratch).first(trace_result->intervals));
  if(!compared||cold.use_count()!=1||compared->raw!=verified->seal.raw||
      compared->logical!=verified->seal.checkpoint.logical||!compared->changed||
      !source->repeat()||!cold->repeat()||!stage.repeat()||!root.repeat()||!cold_limit.live())return hold;
  parent_phase="free-detached-recovery-export";
  const auto recovered=recovery_export(source,cold,stage,*verified,*compared,*volume,cold_limit,selected_root);
  if(!recovered||cold.use_count()!=1||!source->repeat()||!cold->repeat()||!stage.repeat()||
      !root.repeat()||!cold_limit.live())return hold;
  parent_phase="final-retained-source";
  const auto final_source=c::observe_whole(source,true);
  if(!final_source||final_source->raw_blake3!=initial_seed->raw_blake3||
      final_source->sha256!=initial_seed->sha256||final_source->footer!=initial_seed->footer||
      final_source->pieces!=65||
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
      source->calls()!=195||
#else
      source->calls()!=390||
#endif
      source.use_count()!=1||
      !cold->repeat()||!stage.repeat()||!root.repeat()||!cold_limit.live())return hold;
  const auto cold_calls=cold->calls(),cold_bytes=cold->bytes(),cold_native_reads=cold->native_reads();
  const auto seed_calls=source->calls(),seed_total=source->bytes();
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  if(!cold->close()||!source->close()||!commands.close()||!receipts.close()||
      !begin.close()||!ready_event.close()||!stop_event.close()||!terminal_event.close()||
      !process.close()||!image.repeat()||!image.close())return hold;
  cold.reset();source.reset();
  parent_phase="durable-known-retirement-clean";
  RetiredReceipt durable_retired{};
  if(!ancestry.repeat()||!root.repeat()||!stage.repeat()||!c::fixed_letter_absent(selected_root)||
     !journal.value->complete_after_verified_mount(stage,verified->seal,*trace_result,*compared,durable_retired,cold_limit)||
     journal.value->state()!=MountedJournal::State::retired_closed)return hold;
  journal.closed=true;
  if(!stage.repeat()||!stage.close()||!root.repeat()||!root.close()||
     !c::fixed_letter_absent(selected_root)||!ancestry.close()||!cold_limit.live())return hold;
#else
  if(!cold->close()||!source->close()||!commands.close()||!receipts.close()||
      !begin.close()||!ready_event.close()||!stop_event.close()||!terminal_event.close()||
      !process.close()||!image.repeat()||!image.close()||!stage.close()||!root.close())return hold;
  cold.reset();source.reset();
#if defined(FLITZFS_H10_C3_EXISTING_ROOT)
  if(!c::fixed_letter_absent(selected_root)||!ancestry.close()||!cold_limit.live())return hold;
#endif
#endif
  parent_phase="complete";
  const auto& t=trace_result->meta;
#if defined(FLITZFS_H10_C1_CONTROLLER) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  std::ostringstream rendered;
  auto& report=rendered;
#else
  auto& report=std::cout;
#endif
  report<<"FLITZ_H10_STAGE_B2 state=PASS synthetic_only=YES seed_retained=YES seed_bytes="<<c::logical_extent<<
      " seed_read_calls="<<seed_calls<<" seed_read_bytes="<<seed_total<<
      " inherited=9 share_conflict=1 provider_alias_refusal=1 trace_rights_denials=3 natural_worker_exit=0"
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
      " local_drive="<<static_cast<char>(selected_root.letter())<<
      " drive_type=FIXED exact_volume=YES exact_guest=YES parent_reads="<<changed->reads<<
#else
      " local_drive=R drive_type=FIXED exact_volume=YES exact_guest=YES parent_reads="<<changed->reads<<
#endif
      " patch_at="<<c::guest_patch_at<<" patch_bytes="<<c::guest_patch_bytes<<
      " parent_write_calls="<<changed->writes<<" parent_flush="<<changed->flushes<<
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
      " letter_removed=YES independent_root_absence=YES native_retired=YES provider_retired=YES carrier_closed=YES bridge_parent_closed=YES"
      " known_backing_closes=5 observed_checkpoint=EXACT independent_cold=YES trace_rows="<<trace_result->operations<<
#else
      " letter_removed=YES independent_r_absence=YES native_retired=YES provider_retired=YES carrier_closed=YES bridge_parent_closed=YES"
      " known_backing_closes=4 observed_checkpoint=EXACT independent_cold=YES trace_rows="<<trace_result->operations<<
#endif
      " audit_rows="<<trace_result->audits<<" ready_rows="<<t.ready_rows<<" stop_rows="<<t.stop_rows<<
      " nonempty_writes="<<trace_result->nonempty_writes<<" sequence_delta="<<last.sequence-first.sequence<<
      " generation_delta="<<last.generation-first.generation<<" named_before="<<t.named_before<<
      " named_after="<<t.named_after<<" named_final="<<t.named<<" lower_before="<<t.lower_before<<
      " lower_after="<<t.lower_after<<" lower_final="<<t.lower_success<<" cleanup="<<t.cleanup<<" close="<<t.close<<
      " union_intervals="<<trace_result->intervals<<" changed_bytes="<<compared->changed<<
      " init_raw_bytes="<<initial.file.extent<<" final_raw_bytes="<<verified->seal.file.extent<<
      " cold_read_calls="<<cold_calls<<" cold_read_bytes="<<cold_bytes<<" cold_native_reads="<<cold_native_reads<<
      " cold_pieces="<<compared->pieces<<" free_export=YES export_writes="<<recovered->writes<<
      " export_native_writes="<<recovered->native_writes<<" export_pieces="<<recovered->raw_pieces<<
      " export_guest_reads="<<recovered->guest_reads<<" export_readonly_attach_retired=YES"
      " trace_sha256="<<hex(trace_result->digest)<<" seed_sha256="<<hex(initial_seed->sha256)<<
      " final_raw_blake3="<<hex(compared->raw)<<" final_logical_blake3="<<hex(compared->logical)<<
      " export_sha256="<<hex(compared->sha256)<<" guest_sha256="<<hex(c::guest_final_sha)<<
      " backing_delete=NO provider=STOCK_DOKAN mount=LOCAL product=NO physical=UNASSESSED retail=UNASSESSED"<<std::endl;
#if defined(FLITZFS_H10_C3_EXISTING_ROOT)
  report<<"FLITZ_H10_STAGE_C3 state=PASS synthetic_only=YES existing_healthy=YES creator_backing_closed=YES"
      " reopen_existing=YES reopen_no_create=YES reopen_share0=YES reopened_new_object=YES pre_read_identity=EXACT"
      " raw_logical_match=YES selected_root="<<static_cast<char>(selected_root.letter())<<
      " wire_root=EXACT backing_root_distinct=YES stage_root_distinct=YES local_drive=FIXED exact_guid=YES"
      " own_removal=YES independent_absence=YES known_backing_closes=5 cold=YES free_export=YES retired=YES"
      " product=NO owner_data=NO physical=UNASSESSED retail=UNASSESSED"<<std::endl;
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  parent_phase="controller-supervisor-terminal";
  if(!controller_gate->complete(rendered.str(),attempt,durable_retired))return hold;
#elif defined(FLITZFS_H10_C1_CONTROLLER)
  parent_phase="controller-supervisor-terminal";
  if(!controller_gate->complete(rendered.str()))return hold;
#endif
  return 0;
}
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
namespace {
#endif
int controls() {
  parent_phase="pure-controls";
  c::Envelope initial{};
  initial.attempt[0]=std::byte{1};initial.peer={5,11};
  auto& seal=initial.seal;
  seal.file.identity.volume=7;seal.file.identity.file[0]=std::byte{2};
  seal.file.parent.volume=7;seal.file.parent.file[0]=std::byte{3};
  seal.file.created=12;seal.file.written=13;seal.file.changed=14;seal.file.extent=131075;
  seal.file.attributes=FILE_ATTRIBUTE_ARCHIVE;
  seal.profile={c::capacity*2,4096,512,4096,4096,4096,0,4096,false,false};
  seal.contract=b::contract;
  StoreIdentity identity{};identity[0]=std::byte{4};
  std::array<std::byte,512> footer{};footer[0]=std::byte{1};
  Digest body{};body[0]=std::byte{4};
  seal.checkpoint={{identity,2,8,13,c::image_data,footer},body,c::capacity};
  seal.raw[0]=std::byte{5};seal.read_calls=13;seal.read_bytes=131075;seal.raw_pieces=3;seal.logical_pieces=65;
  seal.event_closes=1;seal.parent_closed=true;
  initial.stage_path=L"C:\\synthetic\\stage";initial.backing_path=initial.stage_path+L"\\backing.bin";
  initial.disk[0]=std::byte{4};initial.volume[0]=std::byte{5};
  initial.partition_at=1048576;initial.partition_bytes=c::image_data-initial.partition_at;
  initial.guest.volume=9;initial.guest.id[0]=std::byte{6};
  initial.guest_before=c::guest_initial_sha;initial.guest_after=c::guest_final_sha;
  initial.seed_sha[0]=std::byte{7};
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  initial.durable_intent[0]=std::byte{11};initial.durable_prior[0]=std::byte{12};initial.durable_generation=2;
#endif
  const auto packet=c::encode(initial);
  if(!packet||!c::guest_model_sha(false)||!c::guest_model_sha(true)||
     c::pack_guid(c::unpack_guid(initial.disk))!=initial.disk)return hold;
  const auto decoded=c::decode(*packet);
  if(!decoded||!c::same_authority(initial,*decoded)||c::encode(*decoded)!=packet)return hold;
  const auto volume=c::volume_path(initial.volume);
  if(!volume||parse_volume(*volume)!=std::optional<a::Id>{initial.volume})return hold;
  unsigned malformed=0;
  for(auto off:std::array<std::size_t,15>{0,8,16,20,44,189,857,872,2152,2156,2192,2200,3807,c::digest_at,3839}){
    auto bad=*packet;bad[off]^=std::byte{1};
    if(off<c::digest_at)a::copy_bytes(bad,c::digest_at,c::sha_domain(c::authority_domain,
      std::span<const std::byte>(bad).first(c::digest_at)));
    if(c::decode(bad))return hold;
    ++malformed;
  }
  const w::Birth worker{6,15};
  auto report=initial;report.role=c::Role::terminal;report.peer=worker;report.initial_authority=c::digest(*packet);
  report.seal.backing_closed=true;report.seal.file.extent+=65536;report.seal.raw[0]=std::byte{6};
  ++report.seal.raw_pieces;report.seal.read_bytes+=65536;
  report.seal.checkpoint.accepted.sequence+=2;report.seal.checkpoint.accepted.generation+=4;
  report.seal.checkpoint.logical[0]=std::byte{8};
  report.trace[0]=std::byte{9};report.trace_writes=2;report.phases=c::phase_mask;
  c::TraceVerified trace{};
  trace.meta.attempt=initial.attempt;trace.meta.authority=c::digest(*packet);trace.meta.initial_sequence=8;
  trace.meta.initial_generation=13;trace.meta.final_sequence=10;trace.meta.final_generation=17;
  trace.meta.phases=c::phase_mask;trace.digest=report.trace;trace.nonempty_writes=2;
  const auto reply=c::encode(report);
  if(!reply||!c::decode(*reply)||!c::final_matches(report,initial,*packet,worker,trace))return hold;
  unsigned mismatched=0;
  for(unsigned defect=0;defect<25;++defect){
    auto bad=report;
    if(defect==0)bad.seal.file.identity.file[0]^=std::byte{1};
    if(defect==1)bad.seal.file.parent.file[0]^=std::byte{1};
    if(defect==2)++bad.seal.file.created;
    if(defect==3)++bad.seal.checkpoint.accepted.sequence;
    if(defect==4)++bad.seal.checkpoint.accepted.generation;
    if(defect==5)bad.seal.checkpoint.logical=seal.checkpoint.logical;
    if(defect==6)bad.initial_authority[0]^=std::byte{1};
    if(defect==7)bad.seal.raw=seal.raw;
    if(defect==8)bad.seal.backing_closed=false;
    if(defect==9)bad.seal.parent_closed=false;
    if(defect==10)bad.attempt[0]^=std::byte{1};
    if(defect==11)++bad.peer.creation;
    if(defect==12)bad.backing_path+=L"x";
    if(defect==13)bad.disk[1]^=std::byte{1};
    if(defect==14)bad.volume[1]^=std::byte{1};
    if(defect==15)bad.partition_at+=512;
    if(defect==16)bad.partition_bytes-=512;
    if(defect==17)bad.guest.id[1]^=std::byte{1};
    if(defect==18)++bad.guest.volume;
    if(defect==19)bad.guest_before[1]^=std::byte{1};
    if(defect==20)bad.guest_after[1]^=std::byte{1};
    if(defect==21)bad.trace[1]^=std::byte{1};
    if(defect==22)++bad.trace_writes;
    if(defect==23)bad.seed_sha[1]^=std::byte{1};
    if(defect==24)bad.phases^=1;
    if(c::final_matches(bad,initial,*packet,worker,trace))return hold;
    ++mismatched;
  }
  w::Page page{};const auto ready=c::ready(initial,*packet,worker);
  if(!w::nonzero(ready))return hold;
  a::copy_bytes(page,0,ready);
  if(!a::page_exact(page,ready,w::Frame{},c::Packet{}))return hold;
  unsigned early=0;
  for(auto off:std::array<std::size_t,3>{w::frame_bytes,a::side_at,w::section_bytes-1}){
    auto bad=page;bad[off]^=std::byte{1};
    if(a::page_exact(bad,ready,w::Frame{},c::Packet{}))return hold;
    ++early;
  }
  const auto trace_refusals=c::trace_controls();
  if(malformed!=15||mismatched!=25||early!=3||trace_refusals!=64)return hold;
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C4C_DURABLE_APP)
  unsigned roots=0,malformed_roots=0,path_refusals=0,wire_refusals=0,owner_refusals=0;
  for(wchar_t drive=L'D';drive<=L'Z';++drive){
    const std::array chars{drive,L':',L'\\'};
    const auto selected=FixedCarrierLocalRoot::parse(std::wstring_view(chars.data(),chars.size()));
    if(!selected||selected->letter()!=drive||
        std::wstring_view(selected->dos())!=std::wstring_view(chars.data(),2)||
        std::wstring_view(selected->root())!=std::wstring_view(chars.data(),3))return hold;
    ++roots;
  }
  constexpr std::array<std::wstring_view,9> refused_roots{
      L"",L"C:\\",L"r:\\",L"R:",L"R:/",L"R:\\\\",L"R:\\file",L"\\\\host\\share",L"U:\\.."};
  for(auto value:refused_roots){
    if(FixedCarrierLocalRoot::parse(value))return hold;
    ++malformed_roots;
  }
  const auto fixed=FixedCarrierLocalRoot::fixture();
  if(!fixed.distinct_path(L"C:\\stage")||!fixed.distinct_path(L"c:\\stage")||
      !fixed.distinct_path(L"U:\\stage"))return hold;
  const std::array<wchar_t,8> nul_path{L'C',L':',L'\\',L'a',L'\0',L'b',L'c',L'd'};
  std::array<wchar_t,511> long_path{};long_path.fill(L'a');
  long_path[0]=L'C';long_path[1]=L':';long_path[2]=L'\\';
  const std::array<std::wstring_view,7> refused_paths{
      L"R:\\stage",L"r:\\stage",L"R:\\",L"\\\\host\\share",L"relative",
      std::wstring_view(nul_path.data(),nul_path.size()),std::wstring_view(long_path.data(),long_path.size())};
  for(auto path:refused_paths){
    if(fixed.distinct_path(path))return hold;
    ++path_refusals;
  }
  auto invalid=initial;invalid.selected_root=static_cast<std::uint8_t>('X');
  if(c::encode(invalid))return hold;
  ++wire_refusals;
  auto bad_root=*packet;a::write_le(bad_root,c::selected_root_at,1,invalid.selected_root);
  a::copy_bytes(bad_root,c::digest_at,c::sha_domain(c::authority_domain,
      std::span<const std::byte>(bad_root).first(c::digest_at)));
  if(c::decode(bad_root))return hold;
  ++wire_refusals;
  auto changed_root=report;
  changed_root.selected_root=static_cast<std::uint8_t>(report.selected_root=='R'?'U':'R');
  if(!c::encode(changed_root)||c::same_authority(initial,changed_root)||
      c::final_matches(changed_root,initial,*packet,worker,trace))return hold;
  ++wire_refusals;
  // Pure precondition and sticky no-successor controls: no path open,
  // native I/O, backing creation, provider or local mapping.
  std::shared_ptr<StoreByteIo> none;
  FixedCarrierOutputTransfer creator,existing;
  TransferOutputSeal unused{};HANDLE output=INVALID_HANDLE_VALUE;
  if(creator.retire_prepared(none,{},seal.checkpoint,unused)||
      creator.state()!=TransferOutputState::unknown)return hold;
  ++owner_refusals;
  if(creator.retire_prepared(none,{},seal.checkpoint,unused))return hold;
  ++owner_refusals;
  if(existing.reopen_existing({},seal,output,unused)||
      existing.state()!=TransferOutputState::unknown||output!=INVALID_HANDLE_VALUE)return hold;
  ++owner_refusals;
  if(existing.reopen_existing({},seal,output,unused)||output!=INVALID_HANDLE_VALUE)return hold;
  ++owner_refusals;
  if(roots!=23||malformed_roots!=9||path_refusals!=7||wire_refusals!=3||owner_refusals!=4)return hold;
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  unsigned durable_refusals=0;
  for(unsigned defect=0;defect<5;++defect){
    auto bad=initial;
    if(defect==0)bad.durable_intent={};
    if(defect==1)bad.durable_prior={};
    if(defect==2)bad.durable_prior=bad.durable_intent;
    if(defect==3)bad.durable_generation=1;
    if(defect==4)bad.durable_generation=4;
    if(c::encode(bad))return hold;
    ++durable_refusals;
  }
  for(unsigned defect=0;defect<3;++defect){
    auto bad=report;
    if(defect==0)bad.durable_intent[0]^=std::byte{1};
    if(defect==1)bad.durable_prior[0]^=std::byte{1};
    if(defect==2)bad.durable_generation=4;
    if(c::same_authority(initial,bad)||c::final_matches(bad,initial,*packet,worker,trace))return hold;
    ++durable_refusals;
  }
  for(auto off:std::array<std::size_t,3>{2209,2239,2312}){
    auto bad=*packet;bad[off]^=std::byte{1};
    a::copy_bytes(bad,c::digest_at,c::sha_domain(c::authority_domain,
      std::span<const std::byte>(bad).first(c::digest_at)));
    if(c::decode(bad))return hold;
    ++durable_refusals;
  }
  if(durable_refusals!=11)return hold;
#endif
#endif
  std::cout<<"FLITZ_H10_B2_CONTROLS state=PASS envelope_refusals=15 terminal_refusals=25 early_occupancy=3"
    " trace_refusals=64 trace_union=3 guest_sha_kat=2 synthetic_only=YES provider=NO mount=NO"<<std::endl;
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  std::cout<<"FLITZ_H10_C4C_ROOT_CONTROLS state=PASS roots=23 malformed_roots=9 path_refusals=7"
    " wire_refusals=3 owner_refusals=4 durable_refusals=11 synthetic_only=YES provider=NO mount=NO"<<std::endl;
#elif defined(FLITZFS_H10_C3_EXISTING_ROOT)
  std::cout<<"FLITZ_H10_C3_CONTROLS state=PASS roots=23 malformed_roots=9 path_refusals=7"
    " wire_refusals=3 owner_refusals=4 synthetic_only=YES provider=NO mount=NO"<<std::endl;
#endif
  return 0;
}
#if defined(FLITZFS_H10_C1_CONTROLLER)
constexpr std::array<std::string_view,77> supervisor_failure_phases={
    "actual-local-r-guest-write", "child-admission-image-repeat", "child-arguments", "child-attribute-list",
    "child-backing-duplicate", "child-backing-inheritance", "child-backing-owner", "child-begin-copy-close",
    "child-begin-event", "child-command-copy-close", "child-command-section", "child-original-process-close",
    "child-preparation-deadline", "child-process-birth", "child-process-create", "child-process-handle",
    "child-process-image", "child-process-live", "child-process-restrict", "child-ready-copy-close",
    "child-ready-event", "child-receipt-copy-close", "child-receipt-section", "child-restricted-birth",
    "child-stop-copy-close", "child-stop-event", "child-supervisor-copy-close", "child-supervisor-reference",
    "child-terminal-copy-close", "child-terminal-event", "child-thread-close", "child-thread-handle",
    "child-trace-copy-close", "child-trace-create", "child-trace-full-close", "child-trace-full-flags",
    "child-trace-parent-empty", "child-trace-parent-exec-denial", "child-trace-parent-exec-invalid-parameter", "child-trace-parent-exec-other-error",
    "child-trace-parent-exec-unexpected-map", "child-trace-parent-map", "child-trace-parent-write-denial", "child-trace-read-close",
    "child-trace-read-duplicate", "child-trace-read-owner", "child-trace-worker-exec-denial", "child-trace-write-duplicate",
    "child-trace-write-owner", "complete", "controller-complete", "controller-patch-observation",
    "controller-ready", "controller-retired", "controller-retiring", "controller-held-supervisor-prepare",
    "controller-outer-admission", "controller-patch-complete-stop-gate", "controller-pure-controls", "controller-ready-patch-gate",
    "controller-supervisor-terminal", "exact-output-extract", "final-retained-source", "free-detached-recovery-export",
    "hello-ready", "host", "independent-cold", "maintained-stock-seed",
    "parent-backing-retirement", "pure-controls", "read-only-export-guest", "read-only-export-native-open",
    "read-only-export-retire", "stage-admission", "stock-id-probe", "stop-and-held-natural-exit",
    "terminal-and-independent-trace"
  };
int supervisor_hold_code()noexcept {
  for(std::size_t i=0;i<supervisor_failure_phases.size();++i)
    if(supervisor_failure_phases[i]==parent_phase)return static_cast<int>(100+i);
  return 99;
}
const char* held_supervisor_cut(DWORD code)noexcept {
  if(code==0)return "controller-supervisor-zero-unaccepted";
  if(code==90)return "controller-supervisor-admission";
  if(code==98)return "controller-supervisor-internal";
  if(code>=100&&code-100<supervisor_failure_phases.size())return supervisor_failure_phases[code-100].data();
  return "controller-supervisor-other-hold";
}
std::optional<c1::Inputs> c1_inputs(int argc,wchar_t** argv,int expected){
  if(argc!=expected||!host())return {};
  const auto temp=a::environment(L"RUNNER_TEMP"),seed_hex=a::environment(L"FLITZ_H2_SEED_SHA256");
  if(!temp||!seed_hex)return {};
  const auto seed=parse_hex<32>(*seed_hex);
  const auto volume_id=parse_volume(argv[3]),disk=parse_guid(argv[4]);
  const auto offset=decimal(argv[5]),length=decimal(argv[6]);
  const auto guest=parse_guest(argv[7]);
  const fs::path stage(argv[2]),backing=stage/carrier_leaf;
  if(!seed||!w::nonzero(*seed)||!volume_id||!disk||!offset||!length||!*offset||
      *offset%512||*offset>=c::image_data||!*length||*length%512||*length>c::image_data-*offset||
      !guest||!fixed_stage(stage,fs::path(*temp))||!a::ordinary_local(backing)||
      !a::ordinary_local(stage/L"authored-empty-fixed.vhd"))return {};
  const auto volume=c::volume_path(*volume_id);
  if(!volume)return {};
  c1::Inputs value{};
  for(std::size_t i=0;i<value.args.size();++i)value.args[i]=argv[i+2];
  value.volume=*volume;value.seed_hex=*seed_hex;
  return c1::hash_authority(value)?std::optional<c1::Inputs>{std::move(value)}:std::nullopt;
}
int c1_supervisor(int argc,wchar_t** argv)noexcept {
  struct GateOwner {
    std::unique_ptr<c1::SupervisorGate> value;
    bool closed=false;
    ~GateOwner(){if(!closed&&value)(void)value.release();}
  } gate;
  try {
    const auto input=c1_inputs(argc,argv,8+static_cast<int>(c1::control_handles));
    if(!input)return 90;
    gate.value=std::make_unique<c1::SupervisorGate>();
    if(!gate.value->admit(*input,std::span<wchar_t* const>(argv+8,c1::control_handles)))return 90;
    // The existing fully checked B2 parent retains sole compressed backing
    // and worker ownership. The only optional C1 gates surround its already
    // validated READY, known guest mutation, STOP and fully cold terminal.
    const auto result=parent(8,argv,gate.value.get());
    if(result!=0)return supervisor_hold_code();
    gate.closed=true;return 0;
  }catch(...){return 98;}
}
int c1_outer(int argc,wchar_t** argv) {
  parent_phase="controller-outer-admission";
  const auto input=c1_inputs(argc,argv,8);
  if(!input||!c::fixed_letter_absent())return hold;
  const auto selected_path=fs::path(input->args[0])/carrier_leaf;
  const auto guest_id=parse_guest(input->args[5]);
  if(!guest_id||!a::absent(selected_path))return hold;
  const auto channel=c1::Channel::create_fixture(input->volume);
  if(!channel)return hold;
  struct SessionOwner {
    std::unique_ptr<c1::ControllerSession> value;
    bool closed=false;
    ~SessionOwner(){
      if(!closed&&value){
        if(const auto code=value->observed_exit())parent_phase=held_supervisor_cut(*code);
        (void)value.release(); // unknown worker/process is never force-retired
      }
    }
  } session{std::make_unique<c1::ControllerSession>(channel)};
  c::Deadline limit(c1::control_ms);
  parent_phase="controller-held-supervisor-prepare";
  if(!session.value->prepare(*input)||!session.value->start_relay()||!limit.live())return hold;
  struct Window {
    HWND h=CreateWindowExW(0,L"STATIC",L"FlitzFS C1 synthetic controller",0,
        0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    ~Window(){if(h)(void)DestroyWindow(h);}
  } window;
  if(!window.h)return hold;
  std::atomic<unsigned> factory_calls{};
  VolumeController controller(window.h,{},{},[&](const VolumeFileRequest& request)
        ->std::unique_ptr<FixedCarrierObserver> {
    if(request.kind!=VolumeFileKind::fixed_carrier||request.action!=VolumeFileAction::create_new||
       request.path!=selected_path||factory_calls.fetch_add(1)!=0)return {};
    return std::make_unique<FixedCarrierResidentObserver>(channel);
  });
  const auto selection=VolumeCommand{VolumeCommandKind::attach_file,{},{},
      VolumeFileRequest{VolumeFileAction::create_new,selected_path,VolumeFileKind::fixed_carrier}};
  const auto wait_view=[&](auto predicate){
    while(limit.live()){
      MSG message{};
      while(PeekMessageW(&message,window.h,VolumeController::completion_message,
                        VolumeController::completion_message,PM_REMOVE)){
        if(!limit.live()||message.wParam||message.lParam)return false;
        controller.acknowledge_notification();
      }
      const auto view=controller.view();
      if(view.notification_failed||channel->stage()==c1::Stage::unknown||
          (view.attachment.state==VolumeAttachmentState::blocked&&view.attachment.status==-1))return false;
      if(predicate(view))return limit.live();
      if(view.stopped)return false;
      Sleep(10);
    }
    return false;
  };
  const auto attached=[&](const VolumeControllerView& view){
    return !view.busy&&view.attachment.fixed_carrier&&view.attachment.persistent&&
      view.attachment.state==VolumeAttachmentState::attached&&view.attachment.location==L"R:\\"&&
      view.attachment.fixed_volume_guid==input->volume&&view.attachment.backing_path==selected_path.native()&&
      !view.attachment.mount_path_check_available&&!view.can_select_fixed_file()&&!view.can_select_file();
  };
  parent_phase="controller-ready";
  if(!controller.view().can_select_fixed_file()||controller.view().can_select_file()||
      !controller.submit(selection)||!wait_view(attached)||factory_calls.load()!=1||
      !c::fixed_letter(input->volume)||!limit.live())return hold;
  // Independently read the exact prepatch guest via the actual controller
  // root, with the original stock file identity, and close before the
  // existing B2 supervisor is allowed its one synthetic named mutation.
  const auto before=c::guest(input->volume,true,false,false,&*guest_id,limit);
  if(!before||before->reads!=18||before->writes||before->flushes||
      before->identity!=*guest_id||!attached(controller.view())||!channel->request_fixture_patch())return hold;
  parent_phase="controller-patch-observation";
  if(!wait_view([&](const VolumeControllerView& view){
      return attached(view)&&channel->stage()==c1::Stage::patch_complete;})||
      !c::fixed_letter(input->volume)||!limit.live())return hold;
  const auto after=c::guest(input->volume,true,false,true,&*guest_id,limit);
  if(!after||after->reads!=18||after->writes||after->flushes||after->identity!=*guest_id||
      !attached(controller.view())||!c::fixed_letter(input->volume))return hold;
  parent_phase="controller-retiring";
  if(!controller.submit({VolumeCommandKind::detach,{},{}})||
      !wait_view([&](const VolumeControllerView& view){
        return !view.busy&&view.attachment.fixed_carrier&&view.attachment.retained()&&
          view.attachment.state==VolumeAttachmentState::blocked&&view.attachment.status==0&&
          view.attachment.location.empty()&&view.attachment.fixed_volume_guid.empty()&&
          channel->stage()==c1::Stage::retiring;})||
      controller.submit({VolumeCommandKind::detach,{},{}})||controller.submit(selection)||
      controller.stop(false)||!channel->acknowledge_fixture_retiring())return hold;
  parent_phase="controller-retired";
  if(!wait_view([&](const VolumeControllerView& view){
        return !view.busy&&view.attachment.fixed_carrier&&view.attachment.persistent&&
          view.attachment.state==VolumeAttachmentState::detached&&view.attachment.status==0&&
          view.attachment.location.empty()&&view.attachment.fixed_volume_guid.empty()&&
          view.can_exit_without_discard()&&channel->stage()==c1::Stage::retired;})||
      !session.value->join_retired()||!c::fixed_letter_absent()||!limit.live()||
      !controller.stop(false)||!wait_view([](const VolumeControllerView& view){return view.stopped;}))return hold;
  if(controller.view().message!="Local fixed carrier observer retired. Backing retained."||
      !channel->retire_local()||!c1::report_valid(session.value->report(),input->seed_hex)||
      !c::fixed_letter_absent()||!limit.live())return hold;
  session.closed=true;parent_phase="controller-complete";
  std::cout<<session.value->report();
  std::cout<<"FLITZ_H10_STAGE_C1 state=PASS synthetic_only=YES controller=MAINTAINED observer=HELD_SUPERVISOR"
      " process_chain=3 control_inherited=9 control_rights_denials=9 held_image=YES held_birth=YES session_exact=YES"
      " local_root=R exact_guid=YES outer_guest_reads=36 outer_guest_writes=0 patch_gate=1 patch_done=1"
      " stop_requests=1 duplicate_stop_refused=YES retiring_observed=YES natural_supervisor_exit=0"
      " terminal_integrity=YES cold=YES free_export=YES retired=YES observer_disconnect=YES notification_close=YES"
      " local_event_closes=4 backing_delete=NO gui_visible=NO legacy_fallback=NO product=NO owner_data=NO"
      " physical=UNASSESSED retail=UNASSESSED"<<std::endl;
  return 0;
}
int c1_controls() {
  parent_phase="controller-pure-controls";
  if(!c1::control_cases())return hold;
  std::cout<<"FLITZ_H10_STAGE_C1_CONTROLS state=PASS authority_changes=8 authority_refusals=4"
      " key_refusals=70 fixed_refusals=43 numeric_refusals=22 digest_refusals=6 relational_refusals=12"
      " framing_refusals=4 side_refusals=9 page_refusals=3 local_refusals=16 active_disconnect=1"
      " native_mount=NO provider=NO"<<std::endl;
  return 0;
}
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
constexpr std::array<std::string_view,83> c4c_supervisor_phases={"actual-local-r-guest-write","actual-local-selected-guest-write","child-admission-image-repeat","child-arguments","child-attribute-list","child-backing-duplicate","child-backing-inheritance","child-backing-owner","child-begin-copy-close","child-begin-event","child-command-copy-close","child-command-section","child-original-process-close","child-preparation-deadline","child-process-birth","child-process-create","child-process-handle","child-process-image","child-process-live","child-process-restrict","child-ready-copy-close","child-ready-event","child-receipt-copy-close","child-receipt-section","child-restricted-birth","child-stop-copy-close","child-stop-event","child-supervisor-copy-close","child-supervisor-reference","child-terminal-copy-close","child-terminal-event","child-thread-close","child-thread-handle","child-trace-copy-close","child-trace-create","child-trace-full-close","child-trace-full-flags","child-trace-parent-empty","child-trace-parent-exec-denial","child-trace-parent-exec-invalid-parameter","child-trace-parent-exec-other-error","child-trace-parent-exec-unexpected-map","child-trace-parent-map","child-trace-parent-write-denial","child-trace-read-close","child-trace-read-duplicate","child-trace-read-owner","child-trace-worker-exec-denial","child-trace-write-duplicate","child-trace-write-owner","complete","controller-complete","controller-held-supervisor-prepare","controller-outer-admission","controller-patch-complete-stop-gate","controller-patch-observation","controller-pure-controls","controller-ready","controller-ready-patch-gate","controller-retired","controller-retiring","controller-supervisor-terminal","durable-exclusive-reopen","durable-known-retirement-clean","durable-live-intent","exact-output-extract","existing-creator-retire","existing-exclusive-reopen","final-retained-source","free-detached-recovery-export","hello-ready","host","independent-cold","maintained-stock-seed","parent-backing-retirement","pure-controls","read-only-export-guest","read-only-export-native-open","read-only-export-retire","stage-admission","stock-id-probe","stop-and-held-natural-exit","terminal-and-independent-trace"};
int c4c_supervisor_hold()noexcept {
  for(std::size_t i=0;i<c4c_supervisor_phases.size();++i)
    if(c4c_supervisor_phases[i]==parent_phase)return static_cast<int>(100+i);
  return 99;
}
const char* c4c_supervisor_cut(DWORD code)noexcept {
  if(code==0)return "controller-supervisor-zero-unaccepted";
  if(code==90)return "controller-supervisor-admission";
  if(code==98)return "controller-supervisor-internal";
  if(code>=100&&code-100<c4c_supervisor_phases.size())return c4c_supervisor_phases[code-100].data();
  return "controller-supervisor-other-hold";
}
std::optional<cp::Inputs> c4c_inputs(int argc,wchar_t** argv,int expected){
  if(argc!=expected||!host())return {};
  const auto temp=a::environment(L"RUNNER_TEMP"),seed_hex=a::environment(L"FLITZ_H2_SEED_SHA256");
  if(!temp||!seed_hex)return {};
  const auto seed=parse_hex<32>(*seed_hex);
  const auto volume_id=parse_volume(argv[3]),disk=parse_guid(argv[4]);
  const auto offset=decimal(argv[5]),length=decimal(argv[6]);
  const auto guest=parse_guest(argv[7]);const auto root_arg=std::wstring_view(argv[8]);
  const fs::path stage(argv[2]),backing=stage/carrier_leaf;
  if(!seed||!w::nonzero(*seed)||!volume_id||!disk||!offset||!length||!*offset||
     *offset%512||*offset>=c::image_data||!*length||*length%512||*length>c::image_data-*offset||
     !guest||root_arg.size()!=1||root_arg[0]!=static_cast<wchar_t>(c::fixture_selected_root)||
     !fixed_stage(stage,fs::path(*temp))||!a::ordinary_local(backing)||
     !a::ordinary_local(stage/L"authored-empty-fixed.vhd"))return {};
  const auto selected=fixture_root(static_cast<std::uint8_t>(root_arg[0]));
  const auto volume=c::volume_path(*volume_id);
  if(!selected||!selected->distinct_path(stage.native())||!selected->distinct_path(backing.native())||!volume)return {};
  cp::Inputs value{};
  for(std::size_t i=0;i<value.args.size();++i)value.args[i]=argv[i+2];
  value.volume=*volume;value.seed_hex=*seed_hex;
  return cp::hash_inputs(value)&&cp::seed_text_matches(value.seed_hex,*seed)?
      std::optional<cp::Inputs>{std::move(value)}:std::nullopt;
}
int c4c_supervisor(int argc,wchar_t** argv)noexcept {
  struct GateOwner {
    std::unique_ptr<cc::SupervisorGate> value;
    bool closed=false;
    ~GateOwner(){if(!closed&&value)(void)value.release();}
  } gate;
  try {
    const auto input=c4c_inputs(argc,argv,9+static_cast<int>(cc::control_handles));
    if(!input)return 90;
    const auto seed=parse_hex<32>(input->seed_hex);const auto root=fixture_root(c::fixture_selected_root);
    if(!seed||!root)return 90;
    gate.value=std::make_unique<cc::SupervisorGate>();
    if(!gate.value->admit(*input,*seed,*root,std::span<wchar_t* const>(argv+9,cc::control_handles)))return 90;
    const auto result=c4c::MountedSupervisor::run(9,argv,gate.value.get());
    if(result!=0)return c4c_supervisor_hold();
    gate.closed=true;return 0;
  }catch(...){return 98;}
}
int c4c_journal_child(int argc,wchar_t** argv){
  const auto input=c4c_inputs(argc,argv,9+static_cast<int>(c4c::journal_child_handles));
  if(!input)return hold;
  const auto seed=parse_hex<32>(input->seed_hex);const auto root=fixture_root(c::fixture_selected_root);
  if(!seed||!root)return hold;
  return c4c::journal_process_child(*input,*seed,*root,std::span<wchar_t* const>(argv+9,c4c::journal_child_handles));
}

struct SeedCopyProof {a::Stamp positive{},negative{};std::uint64_t reads=0,writes=0,native_writes=0;};
std::optional<SeedCopyProof> c4c_seed_copy(a::Directory& positive,a::Directory& negative,
    const Digest& expected,const FixedCarrierLocalRoot& root,const c::Deadline& limit){
  struct Owner {
    std::shared_ptr<c::HeldRead> source=std::make_shared<c::HeldRead>(),verify=std::make_shared<c::HeldRead>();
    a::ExplicitHandle output;
  };
  auto owner=std::make_unique<Owner>();
  auto refuse=[&]()->std::optional<SeedCopyProof>{
    if(owner->source)owner->source->hold();if(owner->verify)owner->verify->hold();
    owner->output.unknown();(void)owner.release();return {};
  };
  try{
    const auto source_path=positive.path()/L"authored-empty-fixed.vhd";
    const auto target_path=negative.path()/L"authored-empty-fixed.vhd";
    if(positive.id()==negative.id()||positive.id().volume!=negative.id().volume||
       !positive.repeat()||!negative.repeat()||!root.distinct_path(source_path.native())||
       !root.distinct_path(target_path.native())||!c::fixed_letter_absent(root)||
       !owner->source->open(source_path,positive,limit)||!a::absent(target_path)||
       !c4c::seed_stamp_admitted(owner->source->admitted()))return refuse();
    const auto first=c::observe_whole(owner->source,true);
    if(!first||first->sha256!=expected||first->pieces!=65||owner->source->calls()!=65||
       !owner->source->repeat()||!positive.repeat()||!negative.repeat()||!limit.live())return refuse();
    const auto destination=volume_file_destination(target_path);
    if(destination.available_growth<c::logical_extent||destination.geometry.maximum_extent<c::logical_extent)return refuse();
    a::Stamp initial{},stamp{};
    if(!owner->output.take(CreateFileW(target_path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr))||!w::flag_exact(owner->output.get(),false)||
       !a::ordinary_stamp(owner->output.get(),target_path,initial)||initial.extent||
       initial.file.volume!=negative.id().volume||initial.file==negative.id()||initial.file==positive.id()||
       initial.file==owner->source->admitted().file||initial.attrs&c::forbidden_regular||
       !positive.repeat()||!negative.repeat()||!limit.live())return refuse();
    std::uint64_t at=0,writes=0,native=0;
    std::vector<std::byte> buffer(FixedFileCarrier::seed_piece_bytes);
    const auto exact=[&](std::uint64_t extent){
      return owner->output.owned()&&positive.repeat()&&negative.repeat()&&owner->source->repeat()&&
         a::ordinary_stamp(owner->output.get(),target_path,stamp)&&stamp.file==initial.file&&
         stamp.creation==initial.creation&&!(stamp.attrs&c::forbidden_regular)&&stamp.links==1&&stamp.extent==extent&&limit.live();
    };
    for(;at<c::logical_extent;){
      const auto n=static_cast<std::size_t>((std::min)(c::logical_extent-at,std::uint64_t{buffer.size()}));
      auto bytes=std::span(buffer).first(n);owner->source->read_exact(at,bytes);
      if(!exact(at)||!c::write_at(owner->output.get(),at,bytes,limit,native))return refuse();
      at+=n;++writes;if(!exact(at))return refuse();
    }
    if(writes!=65||native!=1025||owner->source->calls()!=130||!exact(at)||
       !FlushFileBuffers(owner->output.get())||!exact(at)||!c::fixed_letter_absent(root))return refuse();
    const auto target_stamp=stamp;
    // New read-only object after the known writer close, as in the
    // maintained raw export. Birth/identity/extent/attrs/link exact before
    // content; acquire the full post-close stamp only after exact bytes.
    if(!owner->output.close()||!owner->verify->open(target_path,negative,limit,nullptr,&target_stamp)||
       !a::same_file(owner->verify->admitted(),target_stamp)||!owner->verify->repeat())return refuse();
    const auto other=c::observe_whole(owner->verify,true);
    const auto final=c::observe_whole(owner->source,true);
    if(!other||!final||other->raw_blake3!=first->raw_blake3||other->sha256!=first->sha256||
       other->footer!=first->footer||other->pieces!=65||final->raw_blake3!=first->raw_blake3||
       final->sha256!=first->sha256||final->footer!=first->footer||final->pieces!=65||
       owner->source->calls()!=195||owner->verify->calls()!=65||!owner->source->repeat()||
       !owner->verify->repeat()||!positive.repeat()||!negative.repeat()||!limit.live())return refuse();
    SeedCopyProof result{owner->source->admitted(),owner->verify->admitted(),195,65,1025};
    if(!c4c::seed_stamp_admitted(result.positive)||!c4c::seed_stamp_admitted(result.negative)||
       result.positive.file==result.negative.file||!owner->verify->close()||!owner->source->close())return refuse();
    owner->verify.reset();owner->source.reset();
    if(!positive.repeat()||!negative.repeat()||!c::fixed_letter_absent(root)||!limit.live())return refuse();
    return result;
  }catch(...){return refuse();}
}
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
int c4c_outer(int argc,wchar_t** argv){
  parent_phase="controller-outer-admission";
  const auto input=c4c_inputs(argc,argv,10);
  const auto temp=a::environment(L"RUNNER_TEMP");
  const auto root=fixture_root(c::fixture_selected_root);
  if(!input||!temp||!root||!c::fixed_letter_absent(*root))return hold;
  const auto seed_sha=parse_hex<32>(input->seed_hex);
  const auto guest_id=parse_guest(input->args[5]);
  const fs::path positive(input->args[0]),negative(argv[9]),selected_path=positive/carrier_leaf;
  if(!seed_sha||!guest_id||positive==negative||!fixed_stage(negative,fs::path(*temp))||
     !root->distinct_path(negative.native())||!a::ordinary_local(negative/carrier_leaf))return hold;
  auto negative_input=*input;negative_input.args[0]=negative.native();
  struct OuterOwner {
    HeldAncestors ancestry;a::Directory root,positive,negative;c::HeldExecutable image;
    std::array<w::Attempt,6> invocations{};unsigned children=0;
    std::uint64_t reads=0,writes=0,flushes=0,events=0,known_slot_closes=0;
  };
  struct OuterGuard {
    std::unique_ptr<OuterOwner> value=std::make_unique<OuterOwner>();
    bool closed=false;
    ~OuterGuard(){if(!closed&&value)(void)value.release();}
  } guard;
  auto& owner=*guard.value;
  c::Deadline preparation;
  const auto self=w::process_birth(GetCurrentProcess());
  const auto logon=self?c4c::d::ipc::self_session(*self):std::nullopt;
  if(!self||!logon||!owner.ancestry.open(fs::path(*temp))||!owner.root.open(fs::path(*temp))||
     !owner.positive.open(positive)||!owner.negative.open(negative)||
     owner.positive.id()==owner.negative.id()||owner.positive.id().volume!=owner.negative.id().volume||
     !owner.image.open()||!owner.ancestry.repeat()||!owner.root.repeat()||
     !owner.positive.repeat()||!owner.negative.repeat()||!preparation.live())return hold;
  parent_phase="durable-negative-seed-copy";
  const auto copied=c4c_seed_copy(owner.positive,owner.negative,*seed_sha,*root,preparation);
  if(!copied||!owner.ancestry.repeat()||!owner.root.repeat()||!owner.positive.repeat()||
     !owner.negative.repeat()||!preparation.live())return hold;
  const auto journal_process=[&](const cp::Inputs& args,const a::Stamp& seed,cp::Role role,
      const std::array<c4::RecordBytes,2>& pair,const Digest& trace,const Digest& decoded,
      cp::Envelope& result){
    if(owner.children>=owner.invocations.size()||!owner.ancestry.repeat()||!owner.root.repeat()||
       !owner.positive.repeat()||!owner.negative.repeat()||!owner.image.repeat()||!c::fixed_letter_absent(*root))return false;
    cp::Envelope command{};command.role=role;command.seed_sha=*seed_sha;command.seed_stamp=seed;
    command.trace=trace;command.decoded_sha=decoded;
    const auto hash=cp::hash_inputs(args);
    if(!hash||!w::exact_random(command.invocation))return false;
    for(unsigned i=0;i<owner.children;++i)if(owner.invocations[i]==command.invocation)return false;
    command.input=*hash;command.root=static_cast<std::uint8_t>(root->letter());
    if(role!=cp::Role::prepare){command.records=2;command.pair=pair;}
    auto session=std::make_unique<c4c::JournalProcess>();c::Deadline lifecycle;
    try{
      if(!session->run(owner.image,args,*seed_sha,*self,*logon,command,result,lifecycle)){
        parent_phase=session->phase();(void)session.release();return false;
      }
    }catch(...){parent_phase=session->phase();(void)session.release();return false;}
    owner.invocations[owner.children++]=command.invocation;
    for(const auto& row:result.counts){owner.reads+=row.reads;owner.writes+=row.writes;
      owner.flushes+=row.flushes;owner.events+=row.event_closes;}
    if(role!=cp::Role::refuse_writable)owner.known_slot_closes+=2;
    return owner.ancestry.repeat()&&owner.root.repeat()&&owner.positive.repeat()&&owner.negative.repeat()&&
        owner.image.repeat()&&c::fixed_letter_absent(*root)&&lifecycle.live();
  };
  const std::array<c4::RecordBytes,2> no_pair{};
  cp::Envelope positive_report{},negative_report{};
  parent_phase="durable-positive-prepare";
  if(!journal_process(*input,copied->positive,cp::Role::prepare,no_pair,Digest{},*seed_sha,positive_report))return hold;
  const auto prepared=cp::prepared(positive_report);
  if(!prepared||prepared->seed_stamp!=copied->positive||
     !b::identity_match(owner.positive.id(),prepared->closed.file.parent))return hold;
  parent_phase="durable-negative-prepare";
  if(!journal_process(negative_input,copied->negative,cp::Role::prepare,no_pair,Digest{},*seed_sha,negative_report))return hold;
  const auto negative_prepared=cp::prepared(negative_report);
  if(!negative_prepared||negative_prepared->seed_stamp!=copied->negative||
     !b::identity_match(owner.negative.id(),negative_prepared->closed.file.parent)||
     negative_prepared->anchor.journal==prepared->anchor.journal||negative_prepared->anchor.carrier==prepared->anchor.carrier||
     negative_prepared->anchor.parent==prepared->anchor.parent||negative_prepared->anchor.directory==prepared->anchor.directory||
     negative_prepared->anchor.slot0==prepared->anchor.slot0||negative_prepared->anchor.slot1==prepared->anchor.slot1||
     !owner.ancestry.repeat()||!owner.positive.repeat()||!owner.negative.repeat()||!c::fixed_letter_absent(*root))return hold;
  const auto channel=cc::Channel::create_selected_fixture(input->volume,root->root());
  if(!channel)return hold;
  struct SessionOwner {
    std::unique_ptr<cc::ControllerSession> value;
    bool closed=false;
    ~SessionOwner(){
      if(!closed&&value){
        if(const auto code=value->observed_exit())parent_phase=c4c_supervisor_cut(*code);
        (void)value.release(); // unknown worker/process is never force-retired
      }
    }
  } session{std::make_unique<cc::ControllerSession>(channel)};
  c::Deadline limit(cc::control_ms);
  parent_phase="controller-held-supervisor-prepare";
  if(!session.value->prepare(*input,*prepared,*root)||!session.value->start_relay()||!limit.live())return hold;
  struct Window {
    HWND h=CreateWindowExW(0,L"STATIC",L"FlitzFS C4c synthetic controller",0,
        0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    ~Window(){if(h)(void)DestroyWindow(h);}
  } window;
  if(!window.h)return hold;
  std::atomic<unsigned> factory_calls{};
  VolumeController controller(window.h,{},{},[&](const VolumeFileRequest& request)
        ->std::unique_ptr<FixedCarrierObserver> {
    if(request.kind!=VolumeFileKind::fixed_carrier||request.action!=VolumeFileAction::open_existing||
       request.path!=selected_path||factory_calls.fetch_add(1)!=0)return {};
    return std::make_unique<FixedCarrierResidentObserver>(channel);
  });
  const auto selection=VolumeCommand{VolumeCommandKind::attach_file,{},{},
      VolumeFileRequest{VolumeFileAction::open_existing,selected_path,VolumeFileKind::fixed_carrier}};
  const auto wait_view=[&](auto predicate){
    while(limit.live()){
      MSG message{};
      while(PeekMessageW(&message,window.h,VolumeController::completion_message,
                        VolumeController::completion_message,PM_REMOVE)){
        if(!limit.live()||message.wParam||message.lParam)return false;
        controller.acknowledge_notification();
      }
      const auto view=controller.view();
      if(view.notification_failed||channel->stage()==cc::Stage::unknown||
          (view.attachment.state==VolumeAttachmentState::blocked&&view.attachment.status==-1))return false;
      if(predicate(view))return limit.live();
      if(view.stopped)return false;
      Sleep(10);
    }
    return false;
  };
  const auto attached=[&](const VolumeControllerView& view){
    return !view.busy&&view.attachment.fixed_carrier&&view.attachment.persistent&&
      view.attachment.state==VolumeAttachmentState::attached&&view.attachment.location==root->root()&&
      view.attachment.fixed_volume_guid==input->volume&&view.attachment.backing_path==selected_path.native()&&
      !view.attachment.mount_path_check_available&&!view.can_select_fixed_file()&&!view.can_select_file();
  };
  parent_phase="controller-ready";
  if(!controller.view().can_select_fixed_file()||controller.view().can_select_file()||
      !controller.submit(selection)||!wait_view(attached)||factory_calls.load()!=1||
      !c::fixed_letter(input->volume,*root)||!limit.live())return hold;
  // Independently read the exact prepatch guest via the actual controller
  // root, with the original stock file identity, and close before the
  // existing B2 supervisor is allowed its one synthetic named mutation.
  const auto before=c::guest(input->volume,true,false,false,&*guest_id,limit,*root);
  if(!before||before->reads!=18||before->writes||before->flushes||
      before->identity!=*guest_id||!attached(controller.view())||!channel->request_fixture_patch())return hold;
  parent_phase="controller-patch-observation";
  if(!wait_view([&](const VolumeControllerView& view){
      return attached(view)&&channel->stage()==cc::Stage::patch_complete;})||
      !c::fixed_letter(input->volume,*root)||!limit.live())return hold;
  const auto after=c::guest(input->volume,true,false,true,&*guest_id,limit,*root);
  if(!after||after->reads!=18||after->writes||after->flushes||after->identity!=*guest_id||
      !attached(controller.view())||!c::fixed_letter(input->volume,*root))return hold;
  parent_phase="controller-retiring";
  if(!controller.submit({VolumeCommandKind::detach,{},{}})||
      !wait_view([&](const VolumeControllerView& view){
        return !view.busy&&view.attachment.fixed_carrier&&view.attachment.retained()&&
          view.attachment.state==VolumeAttachmentState::blocked&&view.attachment.status==0&&
          view.attachment.location.empty()&&view.attachment.fixed_volume_guid.empty()&&
          channel->stage()==cc::Stage::retiring;})||
      controller.submit({VolumeCommandKind::detach,{},{}})||controller.submit(selection)||
      controller.stop(false)||!channel->acknowledge_fixture_retiring())return hold;
  parent_phase="controller-retired";
  if(!wait_view([&](const VolumeControllerView& view){
        return !view.busy&&view.attachment.fixed_carrier&&view.attachment.persistent&&
          view.attachment.state==VolumeAttachmentState::detached&&view.attachment.status==0&&
          view.attachment.location.empty()&&view.attachment.fixed_volume_guid.empty()&&
          view.can_exit_without_discard()&&channel->stage()==cc::Stage::retired;})||
      !session.value->join_retired()||!c::fixed_letter_absent(*root)||!limit.live()||
      !controller.stop(false)||!wait_view([](const VolumeControllerView& view){return view.stopped;}))return hold;
  if(controller.view().message!="Local fixed carrier observer retired. Backing retained."||
      !channel->retire_local()||!session.value->report()||
      !c::fixed_letter_absent(*root)||!limit.live())return hold;
  const auto terminal=session.value->report();
  if(!terminal)return hold;
  session.closed=true;
  const std::array<c4::RecordBytes,2> clean_pair{terminal->retired.intent,terminal->retired.clean};
  cp::Envelope clean{},left{},recovery{},refused{};
  parent_phase="durable-independent-clean-restart";
  if(!journal_process(*input,copied->positive,cp::Role::verify_clean,clean_pair,terminal->retired.trace,
      terminal->retired.decoded_sha,clean))return hold;
  parent_phase="durable-negative-intent";
  if(!journal_process(negative_input,copied->negative,cp::Role::leave_intent,negative_prepared->pair,
      Digest{},*seed_sha,left))return hold;
  parent_phase="durable-independent-recovery";
  if(!journal_process(negative_input,copied->negative,cp::Role::verify_recovery,left.pair,
      Digest{},*seed_sha,recovery))return hold;
  parent_phase="durable-active-writable-refusal";
  if(!journal_process(negative_input,copied->negative,cp::Role::refuse_writable,left.pair,
      Digest{},*seed_sha,refused))return hold;
  // Six child processes plus held controller supervisor and its native
  // worker. The mounted supervisor independently checked its exact 4/2/2/6
  // journal I/O and two known closes before terminal, separate from children.
  if(owner.children!=6||owner.reads!=13||owner.writes!=5||owner.flushes!=5||owner.events!=18||
     owner.known_slot_closes!=10||!owner.ancestry.repeat()||!owner.root.repeat()||
     !owner.positive.repeat()||!owner.negative.repeat()||!owner.image.repeat()||!c::fixed_letter_absent(*root)||
     !owner.negative.close()||!owner.positive.close()||!owner.root.close()||!owner.ancestry.close()||
     !owner.image.close()||!c::fixed_letter_absent(*root))return hold;
  guard.closed=true;parent_phase="controller-complete";
  std::cout<<terminal->line;
  std::cout<<"FLITZ_H10_STAGE_C4C state=PASS synthetic_only=YES app_entry=WINMAIN app_image=MAINTAINED_VOLUME_APP"
      " engineering_opt_in=YES role_dispatch=CLOSED controller=MAINTAINED supervisor=HELD process_chain=9"
      " journal_children=6 natural_journal=6 journal_inherited=4 control_inherited=9 control_rights_denials=9"
      " local_root="<<static_cast<char>(root->letter())<<" exact_guid=YES outer_guest_reads=36 outer_guest_writes=0"
      " patch_gate=1 patch_done=1 stop_requests=1 duplicate_stop_refused=YES retiring_observed=YES natural_supervisor_exit=0"
      " terminal_integrity=YES durable_before_reopen=YES durable_clean_after_retirement=YES independent_clean_restart=1"
      " negative_intent=1 recovery_only=1 active_writable_refused=1 active_refusal_reads=2 active_refusal_writes=0"
      " active_refusal_retirement=UNASSESSED slot_reads=17 slot_writes=7 slot_flushes=7 io_event_closes=24 known_slot_closes=12"
      " seed_copy_reads=195 seed_copy_writes=65 seed_copy_native_writes=1025 prep_creators=2 prep_seed_reads=780"
      " supervisor_seed_reads=195 cold=YES free_export=YES retired=YES local_event_closes=4 backing_delete=NO gui_visible=NO"
      " legacy_fallback=NO product=NO owner_data=NO physical=UNASSESSED retail=UNASSESSED"<<std::endl;
  return 0;
}
#endif
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
bool c4c_role(std::wstring_view role)noexcept{
  return role==controls_role||role==stock_role||role==parent_role||
      role==cc::supervisor_role||role==child_role||role==c4c::journal_child_role;
}
bool c4c_output_pipes()noexcept{
  const HANDLE output=GetStdHandle(STD_OUTPUT_HANDLE),errors=GetStdHandle(STD_ERROR_HANDLE);
  if(!output||output==INVALID_HANDLE_VALUE||!errors||errors==INVALID_HANDLE_VALUE||output==errors||
     GetFileType(output)!=FILE_TYPE_PIPE||GetFileType(errors)!=FILE_TYPE_PIPE)return false;
  const auto out_fd=_fileno(stdout),err_fd=_fileno(stderr);
  return out_fd>=0&&err_fd>=0&&out_fd!=err_fd&&
      reinterpret_cast<HANDLE>(_get_osfhandle(out_fd))==output&&
      reinterpret_cast<HANDLE>(_get_osfhandle(err_fd))==errors;
}
int c4c_controls(){
  parent_phase="durable-pure-controls";
  const c::Deadline ordinary_deadline,retained_deadline(3*c::stage_ms),invalid_deadline(0);
  const auto exact_deadline=[](const c::Deadline& source,DWORD expected_cap){
    const c4c::d::JournalDeadline first(source),again(source);
    const auto born=source.born;
    if(source.cap!=expected_cap||!born||
       born>(std::numeric_limits<ULONGLONG>::max)()-b::stage_ms||
       first.born()!=born||again.born()!=born||
       first.cap()!=b::stage_ms||again.cap()!=b::stage_ms||
       first.remaining_at(born)!=b::stage_ms||
       first.remaining_at(born+b::stage_ms-1)!=1||
       first.remaining_at(born+b::stage_ms)!=0||again.remaining_at(born-1)!=0)return false;
    const auto source_before=source.left(),capped=first.left(),repeated=again.left(),source_after=source.left();
    return source_before&&capped&&repeated&&source_after&&capped<=source_before&&
        repeated<=capped&&source_after<=source_before;
  };
  const c4c::d::JournalDeadline refused_deadline(invalid_deadline);
  parent_phase="durable-pure-deadline-ordinary";
  if(!exact_deadline(ordinary_deadline,c::stage_ms))return hold;
  parent_phase="durable-pure-deadline-retained";
  if(!exact_deadline(retained_deadline,3*c::stage_ms))return hold;
  parent_phase="durable-pure-deadline-zero";
  if(refused_deadline.born()!=invalid_deadline.born||refused_deadline.cap()!=0||
     refused_deadline.remaining_at(invalid_deadline.born)!=0||refused_deadline.left()!=0||
     refused_deadline.live()||invalid_deadline.live())return hold;
  constexpr std::array allowed{controls_role,stock_role,parent_role,cc::supervisor_role,child_role,c4c::journal_child_role};
  constexpr std::array<std::wstring_view,9> refused{
      L"",L"--check-installation",L"--h10-stage-b2",L"--h10-stage-c3",L"--h10-stage-c4cx",
      L"--H10-stage-c4c",L" --h10-stage-c4c",L"--h10-stage-c4c ",L"--other"};
  parent_phase="durable-pure-role-accept";
  for(auto role:allowed)if(!c4c_role(role))return hold;
  parent_phase="durable-pure-role-refuse";
  for(auto role:refused)if(c4c_role(role))return hold;
  TransferOutputSeal initial{};
  initial.file.identity.volume=7;initial.file.identity.file[0]=std::byte{2};
  initial.file.parent.volume=7;initial.file.parent.file[0]=std::byte{3};
  initial.file.created=12;initial.file.written=13;initial.file.changed=14;initial.file.extent=131075;
  initial.file.attributes=FILE_ATTRIBUTE_ARCHIVE;
  initial.profile={c::capacity*2,4096,512,4096,4096,4096,0,4096,false,false};
  initial.contract=b::contract;
  StoreIdentity identity{};identity[0]=std::byte{4};
  std::array<std::byte,512> footer{};footer[0]=std::byte{1};Digest body{};body[0]=std::byte{4};
  initial.checkpoint={{identity,2,8,13,c::image_data,footer},body,c::capacity};
  initial.raw[0]=std::byte{5};initial.read_calls=13;initial.read_bytes=131075;initial.raw_pieces=3;initial.logical_pieces=65;
  initial.event_closes=1;initial.parent_closed=initial.backing_closed=true;
  parent_phase="durable-pure-initial-seal";
  const auto sealed=c4c::d::convert(initial);
  if(!sealed)return hold;
  c4::Anchor anchor{};anchor.journal[0]=8;anchor.carrier=c4c::d::convert(initial.file.identity);
  anchor.parent=c4c::d::convert(initial.file.parent);
  anchor.directory.volume=anchor.slot0.volume=anchor.slot1.volume=7;
  anchor.directory.file[0]=9;anchor.slot0.file[0]=10;anchor.slot1.file[0]=11;
  anchor.directory_created=16;anchor.slot0_created=17;anchor.slot1_created=18;anchor.carrier_created=12;
  c4::Record boot{};boot.anchor=anchor;
  parent_phase="durable-pure-bootstrap-encode";
  const auto boot_bytes=c4::encode(boot);
  if(!boot_bytes)return hold;
  auto clean=boot;clean.phase=c4::Phase::clean;clean.slot=1;clean.journal_generation=1;
  clean.previous=c4::full_link(*boot_bytes);clean.seal=*sealed;
  parent_phase="durable-pure-initial-clean-encode";
  const auto clean_bytes=c4::encode(clean);
  if(!clean_bytes)return hold;
  c4c::PreparedReceipt prepared{};prepared.closed=initial;prepared.anchor=anchor;
  prepared.pair={*boot_bytes,*clean_bytes};prepared.seed={body,Digest{},footer,65};prepared.seed.sha256[0]=std::byte{7};
  prepared.seed_stamp.file.volume=7;prepared.seed_stamp.file.id[0]=std::byte{12};
  prepared.seed_stamp.extent=c::logical_extent;prepared.seed_stamp.creation=20;prepared.seed_stamp.write=21;
  prepared.seed_stamp.change=22;prepared.seed_stamp.attrs=FILE_ATTRIBUTE_ARCHIVE;prepared.seed_stamp.links=1;
  parent_phase="durable-pure-prepared-receipt";
  if(!c4c::prepared_receipt(prepared))return hold;
  cp::Envelope command{};command.role=cp::Role::controller;command.parent={5,11};command.child={6,15};
  command.session=1;command.invocation[0]=std::byte{13};command.input[0]=std::byte{14};
  command.seed_sha=prepared.seed.sha256;command.seed_stamp=prepared.seed_stamp;
  command.decoded_sha=command.seed_sha;command.records=2;command.pair=prepared.pair;
  parent_phase="durable-pure-controller-encode";
  const auto packet=cp::encode(command);
  if(!packet)return hold;
  parent_phase="durable-pure-controller-decode";
  if(!cp::decode(*packet))return hold;
  parent_phase="durable-pure-controller-prepared";
  if(!cp::prepared(*cp::decode(*packet)))return hold;
  unsigned malformed=0;
  constexpr std::array<const char*,12> capsule_phases{
      "durable-pure-capsule-magic",
      "durable-pure-capsule-version",
      "durable-pure-capsule-direction",
      "durable-pure-capsule-role",
      "durable-pure-capsule-root",
      "durable-pure-capsule-records",
      "durable-pure-capsule-reserved-first",
      "durable-pure-capsule-seed-extent",
      "durable-pure-capsule-reserved-seed-tail",
      "durable-pure-capsule-bootstrap-hash",
      "durable-pure-capsule-clean-link",
      "durable-pure-capsule-reserved-tail"};
  for(auto off:std::array<std::size_t,12>{0,8,12,16,168,169,170,304,344,384+1008,1456+1040,3807}){
    parent_phase=capsule_phases[malformed];
    auto bad=*packet;bad[off]^=std::byte{0x80};
    a::copy_bytes(bad,cp::digest_at,c::sha_domain(cp::packet_domain,
        std::span<const std::byte>(bad).first(cp::digest_at)));
    if(cp::decode(bad))return hold;
    ++malformed;
  }
  w::Attempt worker{};worker[0]=std::byte{15};
  parent_phase="durable-pure-intent-encode";
  const auto prior=c4::evaluate(prepared.pair[0],prepared.pair[1],anchor);
  const auto intent=c4::proposed_intent(prior,command.root,c4c::d::octets(worker));
  const auto intent_bytes=intent?c4::encode(*intent):std::nullopt;
  if(!intent_bytes)return hold;
  auto final=initial;final.file.extent+=65536;final.raw[0]=std::byte{6};
  ++final.raw_pieces;final.read_bytes+=65536;final.checkpoint.accepted.sequence+=2;
  final.checkpoint.accepted.generation+=4;final.checkpoint.logical[0]=std::byte{8};
  parent_phase="durable-pure-final-seal";
  const auto final_seal=c4c::d::convert(final);
  parent_phase="durable-pure-successor-clean";
  const auto active=c4::evaluate(*intent_bytes,prepared.pair[1],anchor);
  const auto next=final_seal?c4::proposed_clean(active,*final_seal):std::nullopt;
  const auto next_bytes=next?c4::encode(*next):std::nullopt;
  if(!next_bytes)return hold;
  c4c::RetiredReceipt retired{};retired.closed=final;retired.intent=*intent_bytes;retired.clean=*next_bytes;
  retired.trace[0]=std::byte{9};retired.decoded_sha[0]=std::byte{10};retired.writes=2;
  std::ostringstream rendered;
  rendered<<"FLITZ_H10_STAGE_B2 state=PASS synthetic_only=YES seed_retained=YES seed_bytes=67109376 seed_read_calls=195"
      " seed_read_bytes=201328128 inherited=9 share_conflict=1 provider_alias_refusal=1 trace_rights_denials=3"
      " natural_worker_exit=0 local_drive="<<static_cast<char>(c::fixture_selected_root)<<" drive_type=FIXED exact_volume=YES exact_guest=YES"
      " parent_reads=36 patch_at=65520 patch_bytes=4096 parent_write_calls=1 parent_flush=1"
      " letter_removed=YES independent_root_absence=YES native_retired=YES provider_retired=YES carrier_closed=YES"
      " bridge_parent_closed=YES known_backing_closes=5 observed_checkpoint=EXACT independent_cold=YES trace_rows=40"
      " audit_rows=8 ready_rows=10 stop_rows=20 nonempty_writes=2 sequence_delta=2 generation_delta=4"
      " named_before=2 named_after=3 named_final=7 lower_before=4 lower_after=5 lower_final=12"
      " cleanup=3 close=3 union_intervals=1 changed_bytes=4096 init_raw_bytes=131075 final_raw_bytes=196611"
      " cold_read_calls=20 cold_read_bytes=393222 cold_native_reads=25 cold_pieces=65 free_export=YES export_writes=65"
      " export_native_writes=1025 export_pieces=65 export_guest_reads=18 export_readonly_attach_retired=YES"
      " trace_sha256="<<hex(retired.trace)<<" seed_sha256="<<hex(command.seed_sha)
      <<" final_raw_blake3="<<hex(final.raw)<<" final_logical_blake3="<<hex(final.checkpoint.logical)
      <<" export_sha256="<<hex(retired.decoded_sha)<<" guest_sha256="<<hex(c::guest_final_sha)
      <<" backing_delete=NO provider=STOCK_DOKAN mount=LOCAL product=NO physical=UNASSESSED retail=UNASSESSED\n";
  const auto report=rendered.str();
  unsigned report_refusals=0;
  constexpr std::array<std::array<std::string_view,2>,4> wrong_report_fields{{
      {{" seed_read_calls=195 "," seed_read_calls=390 "}},
      {{" seed_read_bytes=201328128 "," seed_read_bytes=402656256 "}},
      {{" seed_read_bytes=201328128 "," seed_read_bytes=195 "}},
      {{" inherited=9 "," inherited=201328128 "}}}};
  constexpr std::array<const char*,4> report_phases{
      "durable-pure-report-old-seed-calls","durable-pure-report-old-seed-bytes",
      "durable-pure-report-swapped-seed-bytes","durable-pure-report-wrong-inherited"};
  for(const auto& change:wrong_report_fields){
    parent_phase=report_phases[report_refusals];
    auto bad=report;
    const auto at=bad.find(change[0]);
    if(at==std::string::npos||bad.find(change[0],at+change[0].size())!=std::string::npos)return hold;
    bad.replace(at,change[0].size(),change[1]);
    if(cc::report_proof(bad))return hold;
    ++report_refusals;
  }
  parent_phase="durable-pure-terminal-side-encode";
  const auto side=cc::encode_report(report,command,*packet,prepared,worker,retired);
  if(!side)return hold;
  parent_phase="durable-pure-terminal-side-decode";
  if(!cc::decode_report(*side,command,*packet,prepared))return hold;
  parent_phase="durable-pure-terminal-payload";
  if(!w::nonzero(cc::terminal_payload(*side,*packet)))return hold;
  unsigned side_refusals=0;
  constexpr std::array<const char*,11> side_phases{
      "durable-pure-side-magic",
      "durable-pure-side-version",
      "durable-pure-side-length",
      "durable-pure-side-authority",
      "durable-pure-side-worker",
      "durable-pure-side-trace",
      "durable-pure-side-decoded",
      "durable-pure-side-intent",
      "durable-pure-side-clean-link",
      "durable-pure-side-reserved",
      "durable-pure-side-report"};
  for(auto off:std::array<std::size_t,11>{0,8,12,16,48,64,96,128,160+1040,1232,1280}){
    parent_phase=side_phases[side_refusals];
    auto bad=*side;bad[off]^=std::byte{0x80};
    if(cc::decode_report(bad,command,*packet,prepared))return hold;
    ++side_refusals;
  }
  auto prepare=command;prepare.role=cp::Role::prepare;prepare.records=0;prepare.pair={};
  auto leave=command;leave.role=cp::Role::leave_intent;leave.invocation=worker;
  parent_phase="durable-pure-role-command-encode";
  const auto prepare_packet=cp::encode(prepare),leave_packet=cp::encode(leave);
  parent_phase="durable-pure-prepare-command";
  if(!prepare_packet)return hold;
  parent_phase="durable-pure-leave-command";
  if(!leave_packet)return hold;
  auto report_prepare=c4c::process_report(prepare,*prepare_packet);report_prepare.records=2;
  report_prepare.pair=prepared.pair;report_prepare.counts=cp::expected_counts(prepare.role,cp::Direction::terminal);
  auto report_leave=c4c::process_report(leave,*leave_packet);report_leave.pair={*intent_bytes,*clean_bytes};
  report_leave.counts=cp::expected_counts(leave.role,cp::Direction::terminal);
  parent_phase="durable-pure-prepare-report-encode";
  if(!cp::encode(report_prepare))return hold;
  parent_phase="durable-pure-prepare-report-join";
  if(!cp::joined(prepare,*prepare_packet,report_prepare))return hold;
  parent_phase="durable-pure-leave-report-encode";
  if(!cp::encode(report_leave))return hold;
  parent_phase="durable-pure-leave-report-join";
  if(!cp::joined(leave,*leave_packet,report_leave))return hold;
  unsigned command_refusals=0;
  auto changed=report_leave;changed.pair[1]=*next_bytes;
  parent_phase="durable-pure-leave-wrong-pair";
  if(cp::joined(leave,*leave_packet,changed))return hold;++command_refusals;
  parent_phase="durable-pure-leave-wrong-count";
  changed=report_leave;changed.counts[0].writes=0;
  if(cp::encode(changed))return hold;++command_refusals;
  auto recovery=command;recovery.role=cp::Role::verify_recovery;recovery.pair=report_leave.pair;
  parent_phase="durable-pure-recovery-command";
  const auto recovery_packet=cp::encode(recovery);
  if(!recovery_packet)return hold;
  auto report_recovery=c4c::process_report(recovery,*recovery_packet);
  report_recovery.counts=cp::expected_counts(recovery.role,cp::Direction::terminal);
  parent_phase="durable-pure-recovery-report";
  if(!cp::joined(recovery,*recovery_packet,report_recovery))return hold;
  auto refusal=recovery;refusal.role=cp::Role::refuse_writable;
  parent_phase="durable-pure-refusal-command";
  const auto refusal_packet=cp::encode(refusal);
  if(!refusal_packet)return hold;
  auto report_refusal=c4c::process_report(refusal,*refusal_packet);
  report_refusal.counts=cp::expected_counts(refusal.role,cp::Direction::terminal);
  parent_phase="durable-pure-refusal-report";
  if(!cp::joined(refusal,*refusal_packet,report_refusal))return hold;
  parent_phase="durable-pure-refusal-wrong-flags";
  changed=report_refusal;changed.flags=1;
  if(cp::encode(changed))return hold;++command_refusals;
  auto verify=command;verify.role=cp::Role::verify_clean;verify.pair={retired.intent,retired.clean};
  verify.trace=retired.trace;verify.decoded_sha=retired.decoded_sha;
  parent_phase="durable-pure-verify-command";
  const auto verify_packet=cp::encode(verify);
  if(!verify_packet)return hold;
  auto report_verify=c4c::process_report(verify,*verify_packet);
  report_verify.counts=cp::expected_counts(verify.role,cp::Direction::terminal);
  parent_phase="durable-pure-verify-report";
  if(!cp::joined(verify,*verify_packet,report_verify))return hold;
  parent_phase="durable-pure-verify-wrong-decoded";
  changed=report_verify;changed.decoded_sha=command.seed_sha;
  if(cp::encode(changed))return hold;++command_refusals;
  parent_phase="durable-pure-fixture-root";
  const auto root=fixture_root(c::fixture_selected_root);
  if(!root)return hold;
  a::Directory unopened;c::Deadline pure_limit;
  parent_phase="durable-pure-prepare-mismatched-roles";
  if(c4c::MountedPreparation::run(prepare,*packet,unopened,*root,pure_limit))return hold;
  parent_phase="durable-pure-recovery-mismatched-roles";
  if(c4c::MountedRecovery::run(leave,*packet,unopened,*root,pure_limit))return hold;
  command_refusals+=2;
  parent_phase="durable-pure-final-counts";
  if(malformed!=12||side_refusals!=11||command_refusals!=6||report_refusals!=4)return hold;
  std::cout<<"FLITZ_H10_STAGE_C4C_CONTROLS state=PASS app_entry=WINMAIN role_dispatch=CLOSED role_accepts=6 role_refusals=9"
      " journal_capsule_refusals=12 terminal_side_refusals=11 command_refusals=6"
      " report_refusals=4 deadline_capped=2 deadline_expiry_refusals=4 deadline_zero_refused=1 native_mount=NO provider=NO gui_visible=NO"<<std::endl;
  return 0;
}
#endif
#if defined(FLITZFS_H10_C2_APP_PROBE)
bool c2_role(std::wstring_view role)noexcept {
  return role==controls_role||role==stock_role||role==parent_role||
      role==c1::supervisor_role||role==child_role;
}
bool c2_output_pipes()noexcept {
  // GUI-subsystem app launches use the existing bounded direct capture.
  // Never allocate/attach a console, reopen or duplicate a stream handle.
  const HANDLE output=GetStdHandle(STD_OUTPUT_HANDLE),errors=GetStdHandle(STD_ERROR_HANDLE);
  if(!output||output==INVALID_HANDLE_VALUE||!errors||errors==INVALID_HANDLE_VALUE||output==errors||
     GetFileType(output)!=FILE_TYPE_PIPE||GetFileType(errors)!=FILE_TYPE_PIPE)return false;
  const auto out_fd=_fileno(stdout),err_fd=_fileno(stderr);
  return out_fd>=0&&err_fd>=0&&out_fd!=err_fd&&
      reinterpret_cast<HANDLE>(_get_osfhandle(out_fd))==output&&
      reinterpret_cast<HANDLE>(_get_osfhandle(err_fd))==errors;
}
int c2_controls() {
  constexpr std::array allowed{controls_role,stock_role,parent_role,c1::supervisor_role,child_role};
  constexpr std::array<std::wstring_view,8> refused{
      L"",L"--check-installation",L"--h10-stage-b2",L"--h10-stage-c1x",
      L"--H10-stage-c1",L" --h10-stage-c1",L"--h10-stage-c1 ",L"--other"};
  for(auto role:allowed)if(!c2_role(role))return hold;
  for(auto role:refused)if(c2_role(role))return hold;
  std::cout<<"FLITZ_H10_STAGE_C2_CONTROLS state=PASS app_entry=WINMAIN role_dispatch=CLOSED"
      " role_accepts=5 role_refusals=8 gui_visible=NO native_mount=NO"<<std::endl;
  return 0;
}
#endif
} // namespace
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
namespace {
int c4c_dispatch_impl(int argc,wchar_t** argv) {
  if(argc<2||!argv||!argv[1]||!c4c_role(argv[1]))return hold;
  const auto role=std::wstring_view(argv[1]);
  if((role==controls_role||role==stock_role||role==parent_role)&&!c4c_output_pipes())return hold;
  try {
    if(role==child_role)return child(argc,argv);
    if(role==cc::supervisor_role)return c4c_supervisor(argc,argv);
    if(role==c4c::journal_child_role)return c4c_journal_child(argc,argv);
    if(!host())return hold;
    int result=hold;
    if(role==stock_role)result=stock(argc,argv);
    else if(role==controls_role&&argc==2){result=controls();if(result==0)result=c4c_controls();}
    else if(role==parent_role)result=c4c_outer(argc,argv);
    if(result==hold)std::cerr<<"FLITZ_H10_STAGE_C4C state=HOLD phase="<<parent_phase<<" retirement=UNKNOWN\n";
    return result;
  }catch(...){
    if(role==child_role)return child_hold();
    std::cerr<<"FLITZ_H10_STAGE_C4C state=HOLD phase="<<parent_phase<<" retirement=UNKNOWN\n";
    return hold;
  }
}
} // namespace
namespace flitzfs::detail {
bool h10_c4c_app_role(std::wstring_view role)noexcept{return c4c_role(role);}
int h10_c4c_app_dispatch(int argc,wchar_t** argv){return c4c_dispatch_impl(argc,argv);}
} // namespace flitzfs::detail
#else
#if defined(FLITZFS_H10_C2_APP_PROBE)
namespace {
int c2_dispatch_impl(int argc,wchar_t** argv) {
  if(argc<2||!argv||!argv[1]||!c2_role(argv[1]))return hold;
  const auto app_role=std::wstring_view(argv[1]);
  if((app_role==controls_role||app_role==stock_role||app_role==parent_role)&&
     !c2_output_pipes())return hold;
#else
int wmain(int argc,wchar_t** argv) {
#endif
  const bool child_mode=argc>=2&&std::wstring_view(argv[1])==child_role;
#if defined(FLITZFS_H10_C1_CONTROLLER)
  const bool outer_mode=argc>=2&&std::wstring_view(argv[1])==parent_role;
#endif
  try {
    if(child_mode)return child(argc,argv);
    if(!host()||argc<2)return hold;
    const auto role=std::wstring_view(argv[1]);
    int result=hold;
    if(role==stock_role)result=stock(argc,argv);
    else if(role==controls_role&&argc==2){
      result=controls();
#if defined(FLITZFS_H10_C1_CONTROLLER)
      if(result==0)result=c1_controls();
#endif
#if defined(FLITZFS_H10_C2_APP_PROBE)
      if(result==0)result=c2_controls();
#endif
    }
#if defined(FLITZFS_H10_C1_CONTROLLER)
    else if(role==parent_role)result=c1_outer(argc,argv);
    else if(role==c1::supervisor_role)return c1_supervisor(argc,argv);
    if(result==hold && outer_mode)std::cerr<<"FLITZ_H10_STAGE_C1 state=HOLD phase="<<parent_phase<<" retirement=UNKNOWN\n";
    else
#else
    else if(role==parent_role)result=parent(argc,argv);
#endif
    if(result==hold)std::cerr<<"FLITZ_H10_STAGE_B2 state=HOLD phase="<<parent_phase<<" retirement=UNKNOWN\n";
#if defined(FLITZFS_H10_C2_APP_PROBE)
    if(result==0&&outer_mode)
      std::cout<<"FLITZ_H10_STAGE_C2 state=PASS synthetic_only=YES app_entry=WINMAIN"
          " app_image=MAINTAINED_VOLUME_APP engineering_opt_in=YES role_dispatch=CLOSED"
          " controller=MAINTAINED supervisor=HELD process_chain=3 local_root=R exact_guid=YES"
          " cold=YES free_export=YES retired=YES gui_visible=NO legacy_fallback=NO product=NO"
          " owner_data=NO physical=UNASSESSED retail=UNASSESSED"<<std::endl;
#endif
    return result;
  }catch(...){
    if(child_mode)return child_hold();
#if defined(FLITZFS_H10_C1_CONTROLLER)
    if(outer_mode)std::cerr<<"FLITZ_H10_STAGE_C1 state=HOLD phase="<<parent_phase<<" retirement=UNKNOWN\n";
    else
#endif
    std::cerr<<"FLITZ_H10_STAGE_B2 state=HOLD phase="<<parent_phase<<" retirement=UNKNOWN\n";
    return hold;
  }
}
#if defined(FLITZFS_H10_C2_APP_PROBE)
} // namespace
namespace flitzfs::detail {
bool h10_c2_app_role(std::wstring_view role)noexcept {return c2_role(role);}
int h10_c2_app_dispatch(int argc,wchar_t** argv) {return c2_dispatch_impl(argc,argv);}
} // namespace flitzfs::detail
#endif
#endif // distinct C4c engineering app dispatch
