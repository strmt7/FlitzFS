// Private H10 C4d hosted native protected-witness synthetic restart.
// Copyrightable newly authored original expression owned by Efstratios
// Mitridis is designated under LICENSES/Flitz-Noncommercial-1.0.txt.
// Existing/derived C4b held image/process, Stage A transport, standard
// interfaces, dependencies and historical grants remain unaffected.
// No provider, mount, owner data or actual compressed backing.
#include "h10_c4d_protected_witness_transport.hpp"
#include <iostream>

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
namespace q=h10_c4d;
namespace a=h10_a;namespace b=h10_b1;namespace c=c4;namespace d=c4d;
namespace n=h10_c4b;namespace w=worker_transport;namespace p=q::ipc;
namespace fs=std::filesystem;
constexpr int hold=78;
constexpr std::wstring_view parent_role=L"--h10-stage-c4d-protected",child_role=L"--h10-stage-c4d-protected-child";
const char* parent_phase="host";
const char* child_phase="none";
enum class ChildFault:DWORD { admission=80,envelope=81,ancestry=82,scenario=83,observation=84,
    known_retire=85,terminal=86 };
const char* fault_name(DWORD code)noexcept{
  switch(static_cast<ChildFault>(code)){
    case ChildFault::admission:return "admission";
    case ChildFault::envelope:return "envelope";
    case ChildFault::ancestry:return "ancestry";
    case ChildFault::scenario:return "scenario";
    case ChildFault::observation:return "observation";
    case ChildFault::known_retire:return "known-retire";
    case ChildFault::terminal:return "terminal";
  }
  return "other";
}
bool host(){
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"ARM64";
#elif defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"X64";
#else
#error C4d requires native Windows x64 or ARM64, not ARM64EC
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
    equal(L"GITHUB_SHA",*head)&&equal(L"GITHUB_WORKFLOW_SHA",*head)&&
    equal(L"GITHUB_WORKFLOW_REF",L"strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml@refs/heads/main")&&
    equal(L"GITHUB_RUN_ATTEMPT",L"1")&&equal(L"RUNNER_ENVIRONMENT",L"github-hosted")&&
    equal(L"RUNNER_OS",L"Windows")&&equal(L"RUNNER_ARCH",arch)&&
    equal(L"FLITZ_PUBLIC_REPO",L"false")&&sizeof(void*)==8;
}
bool live_peer(HANDLE h,w::Birth expected)noexcept{
  return w::wait_exact(h,0,WAIT_TIMEOUT)&&w::process_birth(h)==std::optional<w::Birth>{expected};
}
class HeldImage final {
 public:
  bool open(){
    if(file_.state()!=a::Ownership::empty)return false;
    std::array<wchar_t,1024> name{};
    const auto size=GetModuleFileNameW(nullptr,name.data(),static_cast<DWORD>(name.size()));
    if(!size||size>=name.size())return false;
    path_=fs::path(std::wstring_view(name.data(),size));
    if(!a::ordinary_local(path_)||path_.filename()!=L"flitzfs_h10_c4d_native_protected_witness.exe"||
        !a::ancestors(path_.parent_path()))return false;
    if(!file_.take(CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr))||!w::flag_exact(file_.get(),false)||
        !w::image_stamp(file_.get(),stamp_)||!a::final_path(file_.get(),path_)||
        !w::hash_image(file_.get(),stamp_,digest_)){file_.unknown();return false;}
    return true;
  }
  bool repeat()noexcept{
    w::ImageStamp actual{};Digest now{};
    if(file_.owned()&&a::final_path(file_.get(),path_)&&w::image_stamp(file_.get(),actual)&&
       w::same_stamp(stamp_,actual)&&w::hash_image(file_.get(),stamp_,now)&&now==digest_)return true;
    file_.unknown();return false;
  }
  bool peer_image(HANDLE process)const noexcept{
    std::array<wchar_t,1024> name{};DWORD size=static_cast<DWORD>(name.size());
    return file_.owned()&&QueryFullProcessImageNameW(process,0,name.data(),&size)&&
       size>0&&size<name.size()&&a::ordinal(std::wstring_view(name.data(),size),path_.native());
  }
  bool close()noexcept{if(!repeat())return false;return file_.close();}
  const fs::path& path()const noexcept{return path_;}
 private:
  a::ExplicitHandle file_;fs::path path_;w::ImageStamp stamp_{};Digest digest_{};
};
bool duplicate(HANDLE source,a::ExplicitHandle& out,DWORD access,bool inherit)noexcept{
  if(!source||out.state()!=a::Ownership::empty)return false;
  HANDLE result=nullptr;
  if(!DuplicateHandle(GetCurrentProcess(),source,GetCurrentProcess(),&result,access,inherit?TRUE:FALSE,0)||
      !out.take(result)||!w::flag_exact(result,inherit)){out.unknown();return false;}
  return true;
}
class Attributes4 final {
 public:
  Attributes4()=default;Attributes4(const Attributes4&)=delete;Attributes4& operator=(const Attributes4&)=delete;
  ~Attributes4(){if(list_)DeleteProcThreadAttributeList(list_);}
  bool create(std::array<HANDLE,4>& handles){
    if(list_||!w::distinct(handles)||std::ranges::any_of(handles,[](HANDLE h){return !w::flag_exact(h,true);}))return false;
    SIZE_T size=0;SetLastError(ERROR_SUCCESS);
    if(InitializeProcThreadAttributeList(nullptr,1,0,&size)||GetLastError()!=ERROR_INSUFFICIENT_BUFFER||
        !size||size>65536)return false;
    bytes_.resize(size);auto* list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes_.data());
    if(!InitializeProcThreadAttributeList(list,1,0,&size))return false;
    list_=list;
    return UpdateProcThreadAttribute(list_,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles.data(),
                                    handles.size()*sizeof(HANDLE),nullptr,nullptr)!=FALSE;
  }
  LPPROC_THREAD_ATTRIBUTE_LIST get()const noexcept{return list_;}
 private:
  std::vector<std::byte> bytes_;LPPROC_THREAD_ATTRIBUTE_LIST list_=nullptr;
};
class Session final {
 public:
  bool run(HeldImage& image,w::Birth self,DWORD session,p::Envelope command,p::Envelope& result,
      const b::Deadline& lifecycle){
    if(entered_)return false;entered_=true;
    if(!section(raw_commands_,commands_,local_[0],FILE_MAP_WRITE,FILE_MAP_READ)||
       !section(raw_receipts_,receipts_,local_[1],FILE_MAP_READ,FILE_MAP_WRITE)||
       !raw_begin_.take(CreateEventW(nullptr,TRUE,FALSE,nullptr))||!w::flag_exact(raw_begin_.get(),false)||
       !duplicate(raw_begin_.get(),begin_,EVENT_MODIFY_STATE,false)||
       !duplicate(raw_begin_.get(),local_[2],SYNCHRONIZE,true)||!raw_begin_.close()||
       !duplicate(GetCurrentProcess(),local_[3],PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,true)||
       !image.repeat()||!lifecycle.live())return false;
    std::array<HANDLE,4> inheritance{};
    for(std::size_t i=0;i<inheritance.size();++i)inheritance[i]=local_[i].get();
    if(!attributes_.create(inheritance))return false;
    auto args=L"\""+image.path().native()+L"\" "+std::wstring(child_role);
    for(auto h:inheritance)args+=L" "+std::to_wstring(reinterpret_cast<std::uintptr_t>(h));
    if(args.size()>4096)return false;
    STARTUPINFOEXW info{};info.StartupInfo.cb=static_cast<DWORD>(sizeof(info));info.lpAttributeList=attributes_.get();
    const auto cwd=image.path().parent_path();
    if(!lifecycle.live()||!image.repeat()||!CreateProcessW(image.path().c_str(),args.data(),nullptr,nullptr,TRUE,
        EXTENDED_STARTUPINFO_PRESENT,nullptr,cwd.c_str(),&info.StartupInfo,&created_))return false;
    if(!full_process_.take(created_.hProcess))return false;
    created_.hProcess=nullptr;
    if(!thread_.take(created_.hThread))return false;
    created_.hThread=nullptr;
    if(!thread_.close())return false;
    const auto child=w::process_birth(full_process_.get());
    if(!child||child->pid!=created_.dwProcessId||*child==self||!live_peer(full_process_.get(),*child)||
       !image.peer_image(full_process_.get())||!p::exact_session(self,*child,session)||
       !duplicate(full_process_.get(),process_,PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,false)||
       w::process_birth(process_.get())!=child||!full_process_.close())return false;
    for(auto& h:local_)if(!h.close())return false;
    command.parent=self;command.child=*child;command.session=session;
    const auto packet=p::encode(command);
    if(!packet||!commands_.side(*packet)||!commands_.publish(0,p::hello(command,*packet))||
        !image.repeat()||!live_peer(process_.get(),*child)||!p::exact_session(self,*child,session)||
        !lifecycle.live()||!SetEvent(begin_.get())||!lifecycle.live()||
        !w::wait_exact(process_.get(),lifecycle.left(),WAIT_OBJECT_0)||!lifecycle.live())return false;
    DWORD code=0;
    if(!w::exited_birth(process_.get(),*child,code))return false;
    if(code!=0){child_phase=fault_name(code);return false;}
    if(!image.repeat())return false;
    // No terminal page interpretation before exact held natural child exit.
    const auto page=receipts_.snapshot(),repeat=receipts_.snapshot();
    const auto report_packet=a::bytes_at<sizeof(p::Packet)>(page,a::side_at);
    const auto report=p::decode(report_packet);
    if(page!=repeat||!report||!p::joined(command,*packet,*report)||
       !a::page_exact(page,w::Frame{},p::terminal(*report,report_packet),report_packet)||
       !a::page_exact(commands_.snapshot(),p::hello(command,*packet),w::Frame{},*packet)||
       !image.repeat()||!lifecycle.live())return false;
    if(!commands_.close()||!receipts_.close()||!begin_.close()||!process_.close()||!lifecycle.live())return false;
    result=*report;return true;
  }
 private:
  static bool section(a::ExplicitHandle& raw,a::PageView& parent,a::ExplicitHandle& child,
       DWORD parent_access,DWORD child_access)noexcept{
    return raw.take(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,
          static_cast<DWORD>(w::section_bytes),nullptr))&&w::flag_exact(raw.get(),false)&&
          parent.map(raw.get(),parent_access)&&!w::nonzero(parent.snapshot())&&
          duplicate(raw.get(),child,child_access,true)&&raw.close();
  }
  a::ExplicitHandle raw_commands_,raw_receipts_,raw_begin_,begin_,full_process_,thread_,process_;
  std::array<a::ExplicitHandle,4> local_{};
  a::PageView commands_,receipts_;Attributes4 attributes_;PROCESS_INFORMATION created_{};
  bool entered_=false;
};
struct ChildOwner {
  std::array<a::ExplicitHandle,4> handles{};
  a::PageView commands,receipts;HeldImage image;
  std::unique_ptr<q::Scenario> scenario=std::make_unique<q::Scenario>();
};
int child(int argc,wchar_t** argv){
  if(argc!=6||std::wstring_view(argv[1])!=child_role||!host())return hold;
  auto owner=std::make_unique<ChildOwner>();
  auto phase=ChildFault::admission;
  auto refuse=[&](){(void)owner.release();return static_cast<int>(phase);};
  q::Deadline limit;
  try{
    std::array<HANDLE,4> raw{};
    for(std::size_t i=0;i<raw.size();++i){
      const auto x=w::parse_handle(argv[2+i]);if(!x||!w::flag_exact(*x,true))return refuse();raw[i]=*x;
    }
    if(!w::distinct(raw))return refuse();
    for(std::size_t i=0;i<raw.size();++i){
      if(!owner->handles[i].take(raw[i])||!SetHandleInformation(raw[i],HANDLE_FLAG_INHERIT,0)||
          !w::flag_exact(raw[i],false))return refuse();
    }
    raw.fill(nullptr);
    const auto supervisor=w::process_birth(owner->handles[3].get()),self=w::process_birth(GetCurrentProcess());
    if(!supervisor||!self||*supervisor==*self||!owner->image.open()||
        !owner->image.peer_image(owner->handles[3].get())||!live_peer(owner->handles[3].get(),*supervisor)||
        !owner->commands.map(owner->handles[0].get(),FILE_MAP_READ)||
        !owner->receipts.map(owner->handles[1].get(),FILE_MAP_WRITE)||w::nonzero(owner->receipts.snapshot())||
        !limit.live()||!w::wait_exact(owner->handles[2].get(),limit.left(),WAIT_OBJECT_0)||!limit.live()||
        !live_peer(owner->handles[3].get(),*supervisor))return refuse();
    phase=ChildFault::envelope;
    const auto page=owner->commands.snapshot();
    const auto authority=a::bytes_at<sizeof(p::Packet)>(page,a::side_at);
    const auto request=p::decode(authority);
    if(!request||request->direction!=p::Direction::command||request->parent!=*supervisor||
        request->child!=*self||!p::exact_session(*supervisor,*self,request->session)||
        !a::page_exact(page,p::hello(*request,authority),w::Frame{},authority))return refuse();
    const auto temp=a::environment(L"RUNNER_TEMP");
    if(!temp)return refuse();
    phase=ChildFault::ancestry;
    const auto stage=q::scenario_path(fs::path(*temp),request->scenario);
    if(!stage||!owner->image.repeat()||!live_peer(owner->handles[3].get(),*supervisor)||
        !p::exact_session(*supervisor,*self,request->session)||!limit.live())return refuse();
    phase=ChildFault::scenario;
    if(!owner->scenario->open_existing(*stage,request->authority,request->kind,
           request->model_attempt,request->links,limit))return refuse();
    phase=ChildFault::observation;
    if(owner->scenario->observed()!=q::observation(request->kind)||
       owner->scenario->generation()!=p::terminal_generation(request->kind)||
       !p::crypto_equal(owner->scenario->protection_counts(),p::terminal_crypto(request->kind)))return refuse();
    if(request->kind==q::ScenarioKind::wrong_slot){
      if(owner->scenario->state()!=q::ScenarioState::metadata_refused||
         owner->scenario->counts()!=q::Counts{})return refuse();
    }else{
      phase=ChildFault::known_retire;
      if(owner->scenario->state()!=q::ScenarioState::held||!owner->scenario->close(limit)||
         owner->scenario->state()!=q::ScenarioState::known_retired)return refuse();
    }
    if(owner->scenario->counts()!=p::terminal_counts(request->kind))return refuse();
    p::Envelope report=*request;report.direction=p::Direction::terminal;
    report.command_join=a::bytes_at<32>(authority,p::digest_at);
    report.counts=owner->scenario->counts();report.crypto=owner->scenario->protection_counts();
    report.observed=owner->scenario->observed();report.generation=owner->scenario->generation();
    if(request->kind==q::ScenarioKind::wrong_slot){
      // Do not admit a close, perform another read or allow a successor in
      // this scenario merely because process exit later retires the image.
      (void)owner->scenario.release();
    }else owner->scenario.reset();
    phase=ChildFault::terminal;
    if(!owner->image.repeat()||!live_peer(owner->handles[3].get(),*supervisor)||
       !p::exact_session(*supervisor,*self,request->session)||!limit.live()||
       !a::page_exact(owner->commands.snapshot(),p::hello(*request,authority),w::Frame{},authority))return refuse();
    const auto packet=p::encode(report);
    if(!packet||!owner->receipts.side(*packet)||!owner->receipts.publish(1,p::terminal(report,*packet))||
        !limit.live()||!owner->commands.close()||!owner->receipts.close())return refuse();
    for(auto& handle:owner->handles)if(!handle.close())return refuse();
    if(!owner->image.close()||!limit.live())return refuse();
    return 0;
  }catch(...){return refuse();}
}
struct ParentScenario {
  w::Attempt scenario{};c::Id model_attempt{};fs::path path;n::Ancestors stage;
  d::WitnessAuthority authority{};q::PairLinks links{};
  q::Scenario creator;
};
struct ParentOwner {
  fs::path root_path;HeldImage image;n::Ancestors root;
  c::Digest owner_scope{};
  std::array<ParentScenario,3> scenarios{};
  std::array<w::Attempt,16> ids{};std::size_t id_count=0,children=0;
  q::Counts counts{};q::CryptoCounts crypto{};
  std::uint32_t outer_refusals=0,dpapi_refusals=0,negative_frees=0,owner_refusals=0,wire_refusals=0,
      sid_refusals=0,kats=0,parent_stage_closes=0;
};
void add(q::Counts& all,q::Counts item)noexcept{
  all.reads+=item.reads;all.writes+=item.writes;all.flushes+=item.flushes;all.events+=item.events;
  all.closed+=item.closed;all.share_conflicts+=item.share_conflicts;
}
void add(q::CryptoCounts& all,q::CryptoCounts item)noexcept{
  all.owner_queries+=item.owner_queries;all.protect_calls+=item.protect_calls;
  all.unprotect_calls+=item.unprotect_calls;all.known_frees+=item.known_frees;
}
std::optional<w::Attempt> next_id(ParentOwner& owner)noexcept{
  if(owner.id_count==owner.ids.size())return {};
  w::Attempt value{};
  if(!w::exact_random(value)||!w::nonzero(value))return {};
  for(std::size_t i=0;i<owner.id_count;++i)if(value==owner.ids[i])return {};
  owner.ids[owner.id_count++]=value;return value;
}
bool owner_repeat(const ParentOwner& owner,const q::Deadline& limit)noexcept{
  return q::current_owner(limit)==std::optional<c::Digest>{owner.owner_scope};
}
bool stage_repeat(ParentScenario& s)noexcept{
  return s.stage.repeat()&&s.stage.stage().id==s.authority.carrier.parent&&
      s.stage.stage().creation==s.authority.carrier_parent_created;
}
bool initialize(ParentOwner& owner,ParentScenario& s,q::ScenarioKind kind,const q::Deadline& limit){
  const auto scenario=next_id(owner),journal=next_id(owner),authority=next_id(owner),attempt=next_id(owner);
  if(!scenario||!journal||!authority||!attempt||!owner.root.repeat()||!owner.image.repeat()||
     !owner_repeat(owner,limit))return false;
  const auto path=q::scenario_path(owner.root_path,*scenario);
  if(!path)return false;
  s.scenario=*scenario;s.model_attempt=n::octets(*attempt);s.path=*path;
  if(!s.creator.create(s.path,kind,n::octets(*journal),n::octets(*authority),s.model_attempt,
        owner.owner_scope,limit)||s.creator.state()!=q::ScenarioState::held||
     s.creator.observed()!=q::observation(kind)||s.creator.generation()!=p::terminal_generation(kind)||
     s.creator.counts()!=q::Counts{4,4,4,8,0,2}||
     !p::crypto_equal(s.creator.protection_counts(),q::CryptoCounts{9,2,2,4}))return false;
  s.authority=s.creator.authority();s.links=s.creator.expected();
  if(!q::expected_links(s.authority,kind,s.model_attempt,s.links)||
     !s.creator.close(limit)||s.creator.state()!=q::ScenarioState::known_retired||
     s.creator.counts()!=q::Counts{4,4,4,8,5,2}||!owner_repeat(owner,limit)||
     !owner.root.repeat()||!s.stage.open(s.path)||!stage_repeat(s)||!owner.image.repeat())return false;
  add(owner.counts,s.creator.counts());add(owner.crypto,s.creator.protection_counts());
  return true;
}
constexpr c::Digest from_hex(std::string_view text)noexcept{
  c::Digest result{};
  if(text.size()!=64)return result;
  const auto nibble=[](char x)->unsigned{
    if(x>='0'&&x<='9')return static_cast<unsigned>(x-'0');
    if(x>='a'&&x<='f')return static_cast<unsigned>(x-'a'+10);
    return 16;
  };
  for(std::size_t i=0;i<result.size();++i){
    const auto hi=nibble(text[2*i]),lo=nibble(text[2*i+1]);
    if(hi>15||lo>15)return {};
    result[i]=static_cast<c::Byte>((hi<<4)|lo);
  }
  return result;
}
bool known_answers(ParentOwner& owner){
  // Synthetic public SID byte vector only, not the current user's SID.
  constexpr std::array<unsigned char,12> sid{1,1,0,0,0,0,0,5,21,0,0,0};
  if(q::owner_scope_sid(sid)!=from_hex("ae69e9d1e6e33dbb5d086ab609336fd9fa9ef1e9fce71bd8b23e4a8c92dd02c6"))return false;
  ++owner.kats;
  auto bad=sid;bad[0]=2;if(c::nonzero(q::owner_scope_sid(bad)))return false;++owner.sid_refusals;
  bad=sid;bad[1]=2;if(c::nonzero(q::owner_scope_sid(bad)))return false;++owner.sid_refusals;
  if(c::nonzero(q::owner_scope_sid(std::span<const unsigned char>(sid).first(11))))return false;++owner.sid_refusals;
  d::WitnessAuthority expected{};
  expected.carrier.journal=q::pattern<16>(17);
  expected.carrier.directory={7,q::pattern<16>(33)};expected.carrier.slot0={7,q::pattern<16>(49)};
  expected.carrier.slot1={7,q::pattern<16>(65)};expected.carrier.carrier={7,q::pattern<16>(81)};
  expected.carrier.parent={7,q::pattern<16>(97)};
  expected.carrier.directory_created=1011;expected.carrier.slot0_created=1012;
  expected.carrier.slot1_created=1013;expected.carrier.carrier_created=1014;
  expected.authority=q::pattern<16>(161);expected.owner_scope=q::pattern<32>(177);
  expected.directory={11,q::pattern<16>(113)};expected.slot0={11,q::pattern<16>(129)};
  expected.slot1={11,q::pattern<16>(145)};
  expected.directory_created=2011;expected.slot0_created=2012;expected.slot1_created=2013;
  expected.carrier_parent_created=1015;
  if(q::entropy(expected,0)!=from_hex("95c51c44a2fec62f5c3426b3fa8b97653a4fd5c1a9f384ccad040a0742320760"))return false;
  ++owner.kats;
  if(q::entropy(expected,1)!=from_hex("f43f057d6641f2b9c652accde99f7782cfa14f53b2d561b1adb0db3d88896cc5"))return false;
  ++owner.kats;
  return owner.kats==3&&owner.sid_refusals==3;
}
bool protection_controls(ParentOwner& owner,const ParentScenario& s,const q::Deadline& limit){
  const auto& original=s.creator.protected_snapshot()[0];
  const auto parsed=q::outer_extent(original,0);
  if(parsed.status!=q::OuterStatus::valid||parsed.bytes>=q::cipher_cap)return false;
  q::Protection lexical; c::RecordBytes decoded{};
  const auto refuse_outer=[&](const q::Protected& altered,std::uint32_t slot){
    if(q::outer_extent(altered,slot).status!=q::OuterStatus::refused||
       lexical.open(s.authority,slot,altered,decoded,limit)!=q::CryptoStatus::refused||
       !p::crypto_equal(lexical.counts(),q::CryptoCounts{}))return false;
    ++owner.outer_refusals;return true;
  };
  for(auto at:{0U,8U,12U,16U,24U,56U,static_cast<unsigned>(q::protected_bytes-1)}){
    auto bad=original;bad[at]^=c::Byte{0x80};if(!refuse_outer(bad,0))return false;
  }
  auto bad=original;q::put32(bad,20,0);if(!refuse_outer(bad,0))return false;
  bad=original;q::put32(bad,20,static_cast<std::uint32_t>(q::cipher_cap+1));if(!refuse_outer(bad,0))return false;
  if(!refuse_outer(original,1))return false;
  if(owner.outer_refusals!=10||!limit.live())return false;

  // Separate in-memory negative objects, no persisted mutation. A selected
  // ciphertext alteration with its unkeyed outer hash repaired, wrong
  // authority entropy, and wrong slot entropy must each yield no accepted
  // record. The exact Win32 error and whether a malformed plaintext was
  // returned are not assumed or exported. This is not exhaustive tamper,
  // authentication, different-user or physical storage evidence.
  q::Protection negative;std::array<c::Byte,q::cipher_cap> cipher{};
  std::copy_n(original.begin()+q::header_bytes,parsed.bytes,cipher.begin());
  const auto span=std::span<const c::Byte>(cipher).first(parsed.bytes);
  cipher[parsed.bytes/2]^=c::Byte{0x80};
  const auto repaired=q::outer(0,span);
  if(!repaired||*repaired==original||q::outer_extent(*repaired,0).status!=q::OuterStatus::valid||
     negative.open(s.authority,0,*repaired,decoded,limit)!=q::CryptoStatus::refused)return false;
  ++owner.dpapi_refusals;
  cipher[parsed.bytes/2]^=c::Byte{0x80};
  auto wrong_authority=s.authority;wrong_authority.authority[0]^=c::Byte{0x80};
  if(!d::authority_admitted(wrong_authority)||wrong_authority==s.authority||
     !c::nonzero(q::entropy(wrong_authority,0))||q::entropy(wrong_authority,0)==q::entropy(s.authority,0)||
     negative.open(wrong_authority,0,original,decoded,limit)!=q::CryptoStatus::refused)return false;
  ++owner.dpapi_refusals;
  const auto wrong_slot=q::outer(1,span);
  if(!wrong_slot||q::outer_extent(*wrong_slot,1).status!=q::OuterStatus::valid||
     !c::nonzero(q::entropy(s.authority,1))||q::entropy(s.authority,1)==q::entropy(s.authority,0)||
     negative.open(s.authority,1,*wrong_slot,decoded,limit)!=q::CryptoStatus::refused)return false;
  ++owner.dpapi_refusals;
  const auto count=negative.counts();
  if(count.owner_queries!=6||count.protect_calls||count.unprotect_calls!=3||count.known_frees>3)return false;
  owner.negative_frees=count.known_frees;

  // Intentionally wrong expected context digest, not a different user,
  // impersonation, token modification or DPAPI attempt. Fresh sticky
  // refused owner with exact observed digest mismatch, no successor.
  q::Protection wrong;auto wrong_context=s.authority;wrong_context.owner_scope[0]^=c::Byte{0x80};
  if(!d::authority_admitted(wrong_context)||wrong_context==s.authority||
     wrong.open(wrong_context,0,original,decoded,limit)!=q::CryptoStatus::unknown||
     !wrong.exact_owner_mismatch()||!p::crypto_equal(wrong.counts(),q::CryptoCounts{1,0,0,0}))return false;
  ++owner.owner_refusals;
  return owner.dpapi_refusals==3&&owner.owner_refusals==1&&limit.live();
}
bool wire_controls(ParentOwner& owner,const ParentScenario& s){
  p::Envelope command{};command.kind=q::ScenarioKind::clean;command.scenario=s.scenario;
  command.invocation[0]=std::byte{1};if(command.invocation==command.scenario)command.invocation[1]=std::byte{2};
  command.parent={11,101};command.child={12,102};command.session=3;
  command.authority=s.authority;command.links=s.links;command.model_attempt=s.model_attempt;
  const auto initial=p::encode(command);if(!initial)return false;
  const auto decoded=p::decode(*initial);
  if(!decoded||p::encode(*decoded)!=initial)return false;
  const auto refuse_packet=[&](p::Packet candidate,std::size_t at,std::byte delta){
    candidate[at]^=delta;
    const auto digest=p::digest(candidate);if(!w::nonzero(digest))return false;
    a::copy_bytes(candidate,p::digest_at,digest);
    if(p::decode(candidate))return false;
    ++owner.wire_refusals;return true;
  };
  for(auto at:{0U,8U,12U,16U,60U,76U,88U,120U,352U,384U,576U,720U,744U,760U,764U,768U,2015U})
    if(!refuse_packet(*initial,at,std::byte{0x80}))return false;
  for(std::size_t i=0;i<6;++i){
    auto changed=command;
    switch(i){
      case 0:changed.invocation=changed.scenario;break;
      case 1:changed.child=changed.parent;break;
      case 2:changed.kind=q::ScenarioKind::active;break;
      case 3:changed.counts.reads=1;break;
      case 4:changed.crypto.owner_queries=1;break;
      case 5:changed.authority.slot1=changed.authority.slot0;break;
      default:return false;
    }
    if(p::encode(changed))return false;++owner.wire_refusals;
  }
  auto report=command;report.direction=p::Direction::terminal;
  report.command_join=a::bytes_at<32>(*initial,p::digest_at);
  report.counts=p::terminal_counts(report.kind);report.crypto=p::terminal_crypto(report.kind);
  report.observed=q::observation(report.kind);report.generation=p::terminal_generation(report.kind);
  const auto terminal=p::encode(report);
  const auto received=terminal?p::decode(*terminal):std::nullopt;
  if(!terminal||!received||!p::joined(command,*initial,*received))return false;
  for(auto at:{720U,736U,744U,752U,760U,768U})
    if(!refuse_packet(*terminal,at,std::byte{0x40}))return false;
  for(std::size_t i=0;i<5;++i){
    auto foreign=report;
    if(i==0)++foreign.session;
    if(i==1)++foreign.child.creation;
    if(i==2)foreign.invocation[2]^=std::byte{1};
    if(i==3)foreign.command_join[0]^=std::byte{1};
    if(i==4)foreign.authority.authority[2]^=c::Byte{1};
    const auto valid=p::encode(foreign);if(!valid||!p::decode(*valid)||p::joined(command,*initial,foreign))return false;
    ++owner.wire_refusals;
  }
  return owner.wire_refusals==34;
}
bool one_child(ParentOwner& owner,ParentScenario& s,q::ScenarioKind kind,w::Birth self,DWORD session,
               const q::Deadline& limit){
  if(owner.children>=4||!owner.root.repeat()||!stage_repeat(s)||!owner.image.repeat()||
     !owner_repeat(owner,limit)||s.creator.state()!=q::ScenarioState::known_retired)return false;
  const auto invocation=next_id(owner);if(!invocation)return false;
  p::Envelope command{};command.kind=kind;command.scenario=s.scenario;command.invocation=*invocation;
  command.authority=s.authority;command.model_attempt=s.model_attempt;command.links=s.links;
  if(kind==q::ScenarioKind::wrong_slot)command.authority.slot0.file.back()^=c::Byte{0x80};
  auto call=std::make_unique<Session>();p::Envelope report{};
  // Same held image and restricted IPC, separately held process birth and
  // natural exit. A synchronous DPAPI/flush call cannot be interrupted by
  // the child's cooperative deadline; the bounded outer wait makes an
  // uncertainty sticky, retains all sessions, and never starts a successor.
  try{
    if(!call->run(owner.image,self,session,command,report,limit)){(void)call.release();return false;}
  }catch(...){(void)call.release();return false;}
  if(!owner.root.repeat()||!stage_repeat(s)||!owner.image.repeat()||!owner_repeat(owner,limit)||
     report.kind!=kind||report.authority!=command.authority||report.links!=s.links||
     report.model_attempt!=s.model_attempt||report.counts!=p::terminal_counts(kind)||
     !p::crypto_equal(report.crypto,p::terminal_crypto(kind))||report.observed!=q::observation(kind)||
     report.generation!=p::terminal_generation(kind))return false;
  add(owner.counts,report.counts);add(owner.crypto,report.crypto);++owner.children;
  return true;
}
int parent(){
  if(!host())return hold;
  auto owner=std::make_unique<ParentOwner>();auto refuse=[&](){(void)owner.release();return hold;};
  try{
    const auto temp=a::environment(L"RUNNER_TEMP");const auto self=w::process_birth(GetCurrentProcess());
    if(!temp||!self)return refuse();
    const auto session=p::self_session(*self);if(!session)return refuse();
    owner->root_path=fs::path(*temp);
    q::Deadline initial;
    const auto scope=q::current_owner(initial);if(!scope)return refuse();owner->owner_scope=*scope;
    if(!owner->root.open(owner->root_path)||!owner->image.open()||!initial.live())return refuse();
    parent_phase="known-answers";
    if(!known_answers(*owner))return refuse();
    constexpr std::array kinds{q::ScenarioKind::clean,q::ScenarioKind::active,q::ScenarioKind::mismatch};
    for(std::size_t i=0;i<kinds.size();++i){
      parent_phase="create-distinct-synthetic-state";q::Deadline create;
      if(!initialize(*owner,owner->scenarios[i],kinds[i],create))return refuse();
      for(std::size_t j=0;j<i;++j){
        const auto& a0=owner->scenarios[i].authority;const auto& b0=owner->scenarios[j].authority;
        const std::array left{a0.carrier.directory,a0.carrier.slot0,a0.carrier.slot1,a0.carrier.carrier,
          a0.carrier.parent,a0.directory,a0.slot0,a0.slot1};
        const std::array right{b0.carrier.directory,b0.carrier.slot0,b0.carrier.slot1,b0.carrier.carrier,
          b0.carrier.parent,b0.directory,b0.slot0,b0.slot1};
        for(const auto& l:left)for(const auto& r:right)if(l==r)return refuse();
      }
    }
    parent_phase="directed-protection-controls";q::Deadline controls;
    if(!protection_controls(*owner,owner->scenarios[0],controls)||
       !wire_controls(*owner,owner->scenarios[0])||!controls.live())return refuse();
    for(std::size_t i=0;i<kinds.size();++i){
      parent_phase="independent-protected-restart";q::Deadline read;
      if(!one_child(*owner,owner->scenarios[i],kinds[i],*self,*session,read))return refuse();
    }
    parent_phase="wrong-trusted-identity-before-read";q::Deadline wrong;
    if(!one_child(*owner,owner->scenarios[0],q::ScenarioKind::wrong_slot,*self,*session,wrong))return refuse();
    // Deliberate last metadata refusal; never reopen that scenario or
    // treat natural child exit as a known release of its retained slots.
    parent_phase="known-parent-local-retirement";q::Deadline retire;
    if(owner->children!=4||owner->id_count!=16||owner->counts!=q::Counts{24,12,12,36,30,6}||
       !p::crypto_equal(owner->crypto,q::CryptoCounts{43,6,12,18})||
       owner->outer_refusals!=10||owner->dpapi_refusals!=3||owner->negative_frees>3||
       owner->owner_refusals!=1||owner->wire_refusals!=34||owner->sid_refusals!=3||owner->kats!=3)return refuse();
    for(auto& s:owner->scenarios){
      if(!stage_repeat(s)||!s.stage.close())return refuse();++owner->parent_stage_closes;
    }
    if(owner->parent_stage_closes!=3||!owner->root.close()||!owner->image.close()||
       !owner_repeat(*owner,retire)||!retire.live())return refuse();
    std::cout<<"FLITZ_H10_C4D_PROTECTED state=PASS synthetic_only=YES primary_context=YES current_user_dpapi=YES "
      "machine_scope=NO scenarios=3 dummy_anchors=3 create_new_slots=12 exclusive_share_refusals=6 "
      "child_processes=4 natural_exit=4 inherited_per_child=4 matched_clean=1 matched_active_recovery_only=1 "
      "valid_mismatch_review_only=1 writable_admission=NO wrong_slot=1 wrong_slot_reads=0 wrong_slot_retirement=UNASSESSED "
      "slot_reads=24 slot_writes=12 slot_flushes=12 io_event_closes=36 known_slot_closes=24 known_dummy_closes=6 "
      "known_parent_stage_closes=3 protect=6 positive_unprotect=12 positive_known_frees=18 "
      "outer_refusals=10 selected_dpapi_refusals=3 negative_known_frees="<<owner->negative_frees
      <<" wrong_expected_owner_refused=1 wire_refusals=34 sid_refusals=3 known_answers=3 "
      "raw_sid_export=NO plaintext_export=NO ciphertext_export=NO retained=YES provider=NO mount=NO "
      "owner_data=NO actual_backing=NO live_publication=NO physical=UNASSESSED rollback=UNASSESSED retail=UNASSESSED\n";
    return 0;
  }catch(...){return refuse();}
}
} // namespace
int wmain(int argc,wchar_t** argv){
  if(argc==6&&std::wstring_view(argv[1])==child_role){try{return child(argc,argv);}catch(...){return hold;}}
  if(argc!=2||std::wstring_view(argv[1])!=parent_role)return hold;
  int result=hold;try{result=parent();}catch(...){}
  if(result!=0)std::cout<<"FLITZ_H10_C4D_PROTECTED state=HOLD phase="<<parent_phase<<" child_phase="<<child_phase
      <<" retirement=UNKNOWN provider=NO mount=NO\n";
  return result;
}
