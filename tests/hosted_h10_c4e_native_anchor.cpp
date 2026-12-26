// Private H10 C4e hosted native independent protected-anchor synthetic restart.
// Copyrightable newly authored original expression owned by Efstratios
// Mitridis is designated under LICENSES/Flitz-Noncommercial-1.0.txt.
// Existing/derived C4b/C4d held image/process, Stage A transport, standard
// interfaces, dependencies and historical grants remain unaffected.
// No provider, mount, owner data or actual compressed backing.
#include "h10_c4e_anchor_transport.hpp"
#include <iostream>

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
namespace q=h10_c4e;namespace e=c4e;
namespace a=h10_a;namespace b=h10_b1;namespace c=c4;namespace d=c4d;
namespace n=h10_c4b;namespace w=worker_transport;namespace p=q::ipc;
namespace fs=std::filesystem;
constexpr int hold=78;
constexpr std::wstring_view parent_role=L"--h10-stage-c4e-anchor",child_role=L"--h10-stage-c4e-anchor-child";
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
#error C4e requires native Windows x64 or ARM64, not ARM64EC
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
    equal(L"GITHUB_WORKFLOW_REF",L"strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-independent-anchor-stage-c4e.yml@refs/heads/main")&&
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
    if(!a::ordinary_local(path_)||path_.filename()!=L"flitzfs_h10_c4e_native_anchor.exe"||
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
    const auto canonical=request?p::encode(*request):std::nullopt;
    if(!request||!canonical||*canonical!=authority||request->direction!=p::Direction::command||
        request->parent!=*supervisor||request->child!=*self||
        !p::exact_session(*supervisor,*self,request->session)||
        !a::page_exact(page,p::hello(*request,authority),w::Frame{},authority))return refuse();
    const auto temp=a::environment(L"RUNNER_TEMP");
    if(!temp)return refuse();
    phase=ChildFault::ancestry;
    const auto root=fs::path(*temp);
    if(!q::selected_path(root)||!owner->image.repeat()||!live_peer(owner->handles[3].get(),*supervisor)||
        !p::exact_session(*supervisor,*self,request->session)||!limit.live())return refuse();
    phase=ChildFault::scenario;
    const bool observed=request->kind==q::Kind::wrong_acl?
        owner->scenario->wrong_acl(root,request->scenario,request->expected_holder.owner_scope,limit):
        owner->scenario->open_existing(root,request->scenario,request->kind,request->expected_holder,
            request->expected_anchor_hash,limit);
    if(!observed)return refuse();
    phase=ChildFault::observation;
    p::Envelope report=*request;report.direction=p::Direction::terminal;
    report.command_join=a::bytes_at<32>(authority,p::digest_at);
    report.report=owner->scenario->receipt();
    if(!p::admitted(report)||report.report.observation!=q::expected_observation(request->kind))return refuse();
    phase=ChildFault::known_retire;
    if(request->kind==q::Kind::clean){
      if(owner->scenario->state()!=q::State::known_retired||!report.report.retired)return refuse();
      owner->scenario.reset();
    }else{
      // Dedicated negative owner only, no accepted close or successor.
      // Natural process exit later does not turn its private retained
      // handles into explicitly corroborated object retirement.
      if(owner->scenario->state()!=q::State::refused||report.report.retired)return refuse();
      (void)owner->scenario.release();
    }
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
  w::Attempt scenario{};q::Scenario creator;
};
struct ParentOwner {
  fs::path root_path;HeldImage image;q::HeldAncestors root;
  c::Digest owner_scope{};
  std::array<ParentScenario,4> scenarios{};
  std::array<w::Attempt,24> ids{};std::size_t id_count=0,children=0;
  q::Counts counts{};q::CryptoCounts anchor_crypto{};h10_c4d::CryptoCounts witness_crypto{};
  q::SecurityCounts security{};
  std::uint32_t negatives=0,security_geometry_controls=0,wire_controls=0;
  const ULONGLONG born=GetTickCount64();
  static constexpr DWORD cap=600000;
  DWORD left()const noexcept{
    const auto now=GetTickCount64();
    if(now<born||now-born>=cap)return 0;
    return static_cast<DWORD>(cap-(now-born));
  }
};
void add(q::Counts& all,q::Counts item)noexcept{
  all.reads+=item.reads;all.writes+=item.writes;all.flushes+=item.flushes;all.events+=item.events;
  all.files_closed+=item.files_closed;all.dirs_closed+=item.dirs_closed;all.share_conflicts+=item.share_conflicts;
}
void add(q::CryptoCounts& all,q::CryptoCounts item)noexcept{
  all.protect+=item.protect;all.unprotect+=item.unprotect;all.known_frees+=item.known_frees;
}
void add(h10_c4d::CryptoCounts& all,h10_c4d::CryptoCounts item)noexcept{
  all.owner_queries+=item.owner_queries;all.protect_calls+=item.protect_calls;
  all.unprotect_calls+=item.unprotect_calls;all.known_frees+=item.known_frees;
}
void add(q::SecurityCounts& all,q::SecurityCounts item)noexcept{
  all.owners+=item.owners;all.descriptors+=item.descriptors;all.known_frees+=item.known_frees;
}
void add(ParentOwner& owner,const q::Receipt& r)noexcept{
  add(owner.counts,r.io);add(owner.anchor_crypto,r.anchor_crypto);add(owner.witness_crypto,r.witness_crypto);add(owner.security,r.security);
}
std::optional<w::Attempt> next_id(ParentOwner& owner)noexcept{
  if(owner.id_count==owner.ids.size())return {};
  w::Attempt value{};
  if(!w::exact_random(value)||!w::nonzero(value))return {};
  for(std::size_t i=0;i<owner.id_count;++i)if(value==owner.ids[i])return {};
  owner.ids[owner.id_count++]=value;return value;
}
bool owner_repeat(const ParentOwner& owner,const q::Deadline& limit)noexcept{
  return q::v::current_owner(limit)==std::optional<c::Digest>{owner.owner_scope};
}
bool initialize(ParentOwner& owner,ParentScenario& s,const q::Deadline& limit){
  const auto scenario=next_id(owner),journal=next_id(owner),witness=next_id(owner),anchor=next_id(owner);
  if(!scenario||!journal||!witness||!anchor||!owner.root.repeat(limit)||!owner.image.repeat()||
     !owner_repeat(owner,limit))return false;
  s.scenario=*scenario;
  if(!s.creator.create(owner.root_path,*scenario,n::octets(*journal),n::octets(*witness),n::octets(*anchor),
       owner.owner_scope,limit)||s.creator.state()!=q::State::known_retired)return false;
  const auto& r=s.creator.receipt();
  if(!r.prior_creator_closed||!r.retired||r.observation!=q::Observed::clean_candidate||r.generation!=1||
     !e::holder_admitted(s.creator.holder())||s.creator.holder().owner_scope!=owner.owner_scope||
     !c::nonzero(r.anchor_hash)||!c::nonzero(r.latest_link)||r.io!=q::Counts{5,5,5,10,6,5,3}||
     !q::security_known(r.security)||!q::anchor_crypto_exact(r.anchor_crypto,1,1,2)||
     !q::witness_crypto_exact(r.witness_crypto,2,2,4)||!owner.root.repeat(limit)||!owner.image.repeat()||
     !owner_repeat(owner,limit))return false;
  add(owner,r);return true;
}
bool one_child(ParentOwner& owner,ParentScenario* scenario,q::Kind kind,w::Birth self,DWORD session,
    const q::Deadline& limit){
  const auto invocation=next_id(owner);
  if(!invocation||!owner.root.repeat(limit)||!owner.image.repeat()||!owner_repeat(owner,limit))return false;
  p::Envelope command{};command.kind=kind;command.invocation=*invocation;
  if(kind==q::Kind::wrong_acl){
    if(scenario)return false;
    const auto id=next_id(owner);if(!id)return false;
    command.scenario=*id;command.expected_holder.owner_scope=owner.owner_scope;
  }else{
    if(!scenario||scenario->creator.state()!=q::State::known_retired||
       !scenario->creator.receipt().prior_creator_closed||!scenario->creator.receipt().retired)return false;
    command.scenario=scenario->scenario;command.expected_holder=scenario->creator.holder();
    command.expected_anchor_hash=scenario->creator.receipt().anchor_hash;
    if(kind==q::Kind::wrong_holder)command.expected_holder.file.file.back()^=c::Byte{0x80};
    if(kind==q::Kind::wrong_owner)command.expected_holder.owner_scope.back()^=c::Byte{0x80};
  }
  auto process=std::make_unique<Session>();
  p::Envelope terminal{};
  if(!process->run(owner.image,self,session,command,terminal,limit)){
    (void)process.release();return false;
  }
  const auto& r=terminal.report;
  if(kind==q::Kind::clean){
    if(!scenario||r.latest_link!=scenario->creator.receipt().latest_link||!r.retired)return false;
  }else{if(r.retired)return false;++owner.negatives;}
  if(!owner.root.repeat(limit)||!owner.image.repeat()||!owner_repeat(owner,limit))return false;
  add(owner,r);++owner.children;return true;
}

// Pure bounded returned-security-descriptor geometry controls. No native
// descriptor from these bytes is installed or passed to a native validator.
bool geometry_controls(ParentOwner& owner){
  std::array<unsigned char,12> sid{1,1,0,0,0,0,0,5,21,0,0,0};
  std::array<unsigned char,60> raw{};
  const auto le=[&](std::size_t at,std::size_t width,std::uint32_t value){
    for(std::size_t i=0;i<width;++i)raw[at+i]=static_cast<unsigned char>(value>>(i*8));
  };
  raw[0]=SECURITY_DESCRIPTOR_REVISION;le(2,2,SE_SELF_RELATIVE|SE_DACL_PRESENT|SE_DACL_PROTECTED);
  le(4,4,20);le(16,4,32);std::copy(sid.begin(),sid.end(),raw.begin()+20);
  raw[32]=ACL_REVISION;le(34,2,28);le(36,2,1);raw[40]=ACCESS_ALLOWED_ACE_TYPE;le(42,2,20);
  le(44,4,q::access_mask(q::ObjectRole::file));std::copy(sid.begin(),sid.end(),raw.begin()+48);
  const auto good=q::security_geometry(raw,sid,q::ObjectRole::file);
  if(!good||good->owner!=20||good->owner_bytes!=12||good->acl!=32||good->acl_bytes!=28||
     good->ace!=40||good->ace_bytes!=20||good->sid!=48||good->sid_bytes!=12||
     q::security_geometry(raw,sid,q::ObjectRole::directory))return false;
  owner.security_geometry_controls+=2;
  for(std::size_t at:{0U,1U,2U,3U,4U,7U,8U,12U,16U,19U,20U,21U,31U,32U,33U,34U,35U,
      36U,37U,38U,39U,40U,41U,42U,43U,44U,47U,48U,49U,59U}){
    auto bad=raw;
    // Control bytes 2 and 3 need a specifically required bit removed.
    bad[at]^=static_cast<unsigned char>(at==2?SE_DACL_PRESENT:at==3?(SE_DACL_PROTECTED>>8):1U);
    if(q::security_geometry(bad,sid,q::ObjectRole::file))return false;
    ++owner.security_geometry_controls;
  }
  auto wrong=raw;wrong[4]=32;
  if(q::security_geometry(wrong,sid,q::ObjectRole::file)||
     q::security_geometry(std::span<const unsigned char>(raw).first(59),sid,q::ObjectRole::file))return false;
  owner.security_geometry_controls+=2;
  le(44,4,q::access_mask(q::ObjectRole::directory));
  if(!q::security_geometry(raw,sid,q::ObjectRole::directory)||q::security_geometry(raw,sid,q::ObjectRole::file))return false;
  owner.security_geometry_controls+=2;
  return owner.security_geometry_controls==36;
}

bool wire_controls(ParentOwner& owner){
  const auto value=[](unsigned first){c::Id id{};for(std::size_t i=0;i<id.size();++i)id[i]=static_cast<c::Byte>(first+i);return id;};
  for(auto kind:{q::Kind::clean,q::Kind::wrong_holder,q::Kind::wrong_carrier,q::Kind::wrong_owner,q::Kind::wrong_acl}){
    p::Envelope command{};command.kind=kind;command.session=7;command.scenario=n::ipc::native(value(11));
    command.invocation=n::ipc::native(value(37));command.parent={9,1001};command.child={10,2002};
    command.expected_holder.owner_scope.fill(0x54);
    if(kind!=q::Kind::wrong_acl){
      command.expected_holder.file={7,value(51)};command.expected_holder.parent={7,value(81)};
      command.expected_holder.created=3011;command.expected_holder.parent_created=3012;
      command.expected_anchor_hash.fill(0x78);
    }
    const auto packet=p::encode(command);if(!packet||!p::decode(*packet))return false;++owner.wire_controls;
    p::Envelope terminal=command;terminal.direction=p::Direction::terminal;
    terminal.command_join=a::bytes_at<32>(*packet,p::digest_at);
    terminal.report.observation=q::expected_observation(kind);
    if(kind!=q::Kind::wrong_owner)terminal.report.security={10,4,4};
    if(kind==q::Kind::clean){
      terminal.report.io={5,0,0,5,6,5,0};terminal.report.anchor_crypto={0,1,1};
      terminal.report.witness_crypto={4,0,2,2};terminal.report.generation=1;terminal.report.retired=true;
      terminal.report.latest_link.fill(0x90);terminal.report.anchor_hash=command.expected_anchor_hash;
    }
    if(kind==q::Kind::wrong_carrier){
      terminal.report.io={1,0,0,1,0,0,0};terminal.report.anchor_crypto={0,1,1};
    }
    const auto response=p::encode(terminal);const auto decoded=response?p::decode(*response):std::nullopt;
    if(!decoded||!p::joined(command,*packet,*decoded))return false;++owner.wire_controls;
    auto wrong=terminal;wrong.command_join[0]^=std::byte{1};
    if(p::joined(command,*packet,wrong))return false;++owner.wire_controls;
    wrong=terminal;wrong.report.io.writes=1;if(p::encode(wrong))return false;++owner.wire_controls;
    wrong=terminal;wrong.report.prior_creator_closed=true;if(p::encode(wrong))return false;++owner.wire_controls;
    for(std::size_t at:{0U,8U,12U,16U,60U,76U,364U,2015U,2016U}){
      auto bad=*packet;bad[at]^=std::byte{1};
      if(p::decode(bad))return false;++owner.wire_controls;
    }
    for(std::size_t at:{60U,76U,364U,2015U}){
      auto bad=*packet;bad[at]=std::byte{1};const auto hash=p::digest(bad);
      if(!w::nonzero(hash))return false;a::copy_bytes(bad,p::digest_at,hash);
      if(p::decode(bad))return false;++owner.wire_controls;
    }
  }
  return owner.wire_controls==90;
}
int parent(){
  if(!host())return hold;
  auto owner=std::make_unique<ParentOwner>();
  auto refuse=[&](){(void)owner.release();return hold;};
  try{
    const auto temp=a::environment(L"RUNNER_TEMP");
    const auto self=w::process_birth(GetCurrentProcess());
    if(!temp||!self)return refuse();
    const auto session=p::self_session(*self);
    q::Deadline initial;
    const auto primary=q::v::current_owner(initial);
    if(!session||!primary)return refuse();
    owner->root_path=fs::path(*temp);owner->owner_scope=*primary;
    parent_phase="host";
    if(!q::ordinary_selected(owner->root_path)||!owner->root.open(owner->root_path,initial)||
       !owner->image.open()||!owner_repeat(*owner,initial))return refuse();
    parent_phase="geometry-controls";
    if(!geometry_controls(*owner)||!wire_controls(*owner))return refuse();
    constexpr std::array<q::Kind,4> kinds{q::Kind::clean,q::Kind::wrong_holder,q::Kind::wrong_carrier,q::Kind::wrong_owner};
    for(std::size_t i=0;i<kinds.size();++i){
      if(owner->left()<b::stage_ms)return refuse();
      q::Deadline creator_limit;
      parent_phase="creator";
      if(!initialize(*owner,owner->scenarios[i],creator_limit)||owner->left()<b::stage_ms)return refuse();
      q::Deadline child_limit;
      parent_phase="child";
      if(!one_child(*owner,&owner->scenarios[i],kinds[i],*self,*session,child_limit))return refuse();
    }
    {
      if(owner->left()<b::stage_ms)return refuse();
      q::Deadline child_limit;parent_phase="wrong-acl-child";
      if(!one_child(*owner,nullptr,q::Kind::wrong_acl,*self,*session,child_limit))return refuse();
    }
    parent_phase="total-retirement";
    q::Deadline finish;
    if(!owner->left()||owner->children!=5||owner->negatives!=4||owner->id_count!=22||
       owner->counts!=q::Counts{26,20,20,46,30,25,12}||
       !q::anchor_crypto_exact(owner->anchor_crypto,4,6,10)||
       !q::witness_crypto_exact(owner->witness_crypto,8,10,18)||
       !owner->security.descriptors||owner->security.known_frees!=owner->security.descriptors||
       owner->security.owners<2*owner->security.descriptors||
       owner->security.owners>9U*2048U||owner->security.descriptors>9U*1024U||
       !owner->root.repeat(finish)||!owner->image.repeat()||!owner_repeat(*owner,finish)||
       !owner->root.close(finish)||!owner->image.close()||!finish.live()||!owner->left())return refuse();
    std::cout<<"FLITZ_H10_C4E_NATIVE_ANCHOR state=PASS protected_bytes=32768 anchor_plaintext=4096 "
        "created_synthetic=4 known_creator_retirements=4 independently_selected_anchor=YES "
        "read_only_child=1 natural_children=5 inherited_handles=4 wrong_holder=1 wrong_carrier=1 wrong_owner=1 wrong_acl=1 "
        "negative_retirement=UNASSESSED marker_clean_candidate=YES journal_witness_from_anchor=YES "
        "anchor_last=YES owner_only_creation_acl=YES protected_dacl=YES descriptor_frees_known=YES "
        "reads=26 writes=20 flushes=20 event_closes=46 file_closes=30 directory_closes=25 share_conflicts=12 "
        "anchor_protect=4 anchor_unprotect=6 anchor_known_frees=10 witness_protect=8 witness_unprotect=10 witness_known_frees=18 "
        "security_geometry_controls=36 wire_controls=90 dummy_data_io=0 synthetic_seal=YES prior_native_retirement=NO "
        "writable_admission=NO profile_changes=NO acl_repair=NO coherent_rollback=UNASSESSED provider=NO mount=NO physical=NO\n";
    return 0;
  }catch(...){return refuse();}
}
} // namespace
int wmain(int argc,wchar_t** argv){
  if(argc==6&&std::wstring_view(argv[1])==child_role)return child(argc,argv);
  if(argc!=2||std::wstring_view(argv[1])!=parent_role||!host())return hold;
  const auto rc=parent();
  if(rc!=0)std::cerr<<"FLITZ_H10_C4E_NATIVE_ANCHOR state=HOLD phase="<<parent_phase
      <<" child_phase="<<child_phase<<" retirement=UNKNOWN\n";
  return rc;
}
