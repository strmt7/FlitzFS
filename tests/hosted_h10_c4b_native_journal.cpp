// Private H10 C4b nonprovider native journal restart. Original expression
// owned by Efstratios Mitridis is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt; existing/derived/standard interfaces,
// dependencies, historical grants and combined products retain applicable
// terms. Synthetic hosted source only; no driver, mount or owner data.
#include "h10_c4b_journal_transport.hpp"
#include <iostream>

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
namespace n=h10_c4b;
namespace a=h10_a;
namespace b=h10_b1;
namespace c=c4;
namespace w=worker_transport;
namespace p=n::ipc;
namespace fs=std::filesystem;
constexpr int hold=78;
constexpr std::wstring_view parent_role=L"--h10-stage-c4b",child_role=L"--h10-stage-c4b-child";
const char* parent_phase="host";
const char* child_phase="none";
enum class ChildFault:DWORD { admission=80,envelope=81,ancestry=82,journal_open=83,
    intent=84,carrier_retire=85,verify_clean=86,verify_recovery=87,wrong_anchor=88,
    journal_retire=89,terminal=90,wrong_checkpoint=91 };
const char* fault_name(DWORD code)noexcept{
  switch(static_cast<ChildFault>(code)){
    case ChildFault::admission:return "admission";
    case ChildFault::envelope:return "envelope";
    case ChildFault::ancestry:return "ancestry";
    case ChildFault::journal_open:return "journal-open";
    case ChildFault::intent:return "intent";
    case ChildFault::carrier_retire:return "carrier-retire";
    case ChildFault::verify_clean:return "verify-clean";
    case ChildFault::verify_recovery:return "verify-recovery";
    case ChildFault::wrong_anchor:return "wrong-anchor";
    case ChildFault::journal_retire:return "journal-retire";
    case ChildFault::terminal:return "terminal";
    case ChildFault::wrong_checkpoint:return "wrong-checkpoint";
  }
  return "other";
}
bool host(){
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"ARM64";
#elif defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"X64";
#else
#error C4b requires native Windows x64 or ARM64, not ARM64EC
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
    equal(L"GITHUB_WORKFLOW_REF",L"strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml@refs/heads/main")&&
    equal(L"GITHUB_RUN_ATTEMPT",L"1")&&equal(L"RUNNER_ENVIRONMENT",L"github-hosted")&&
    equal(L"RUNNER_OS",L"Windows")&&equal(L"RUNNER_ARCH",arch)&&
    equal(L"FLITZ_PUBLIC_REPO",L"false")&&sizeof(void*)==8;
}
constexpr c::Byte selected_root()noexcept {
#if defined(_M_ARM64)
  return 'U';
#else
  return 'R';
#endif
}
bool live_peer(HANDLE h,w::Birth expected)noexcept{
  return w::wait_exact(h,0,WAIT_TIMEOUT)&&w::process_birth(h)==std::optional<w::Birth>{expected};
}
std::optional<fs::path> stage_path(const fs::path& root,const w::Attempt& scenario){
  if(!a::ordinary_local(root)||!w::nonzero(scenario))return {};
  auto stage=root/(L"flitz-h10-c4b-"+a::hex_attempt(scenario));
  if(!a::ordinary_local(stage)||!a::ordinary_local(stage/fs::path(n::backing_leaf)))return {};
  return stage;
}
class HeldImage final {
 public:
  bool open(){
    if(file_.state()!=a::Ownership::empty)return false;
    std::array<wchar_t,1024> name{};
    const auto size=GetModuleFileNameW(nullptr,name.data(),static_cast<DWORD>(name.size()));
    if(!size||size>=name.size())return false;
    path_=fs::path(std::wstring_view(name.data(),size));
    if(!a::ordinary_local(path_)||path_.filename()!=L"flitzfs_h10_c4b_native_journal.exe"||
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
  a::PageView commands,receipts;HeldImage image;n::Ancestors stage;
  std::unique_ptr<n::Journal> journal=std::make_unique<n::Journal>();
};
int child(int argc,wchar_t** argv){
  if(argc!=6||std::wstring_view(argv[1])!=child_role||!host())return hold;
  auto owner=std::make_unique<ChildOwner>();
  auto phase=ChildFault::admission;
  auto refuse=[&](){(void)owner.release();return static_cast<int>(phase);};
  b::Deadline limit;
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
    const auto accepted=p::decode(authority);
    if(!accepted||accepted->direction!=p::Direction::command||accepted->parent!=*supervisor||
        accepted->child!=*self||!p::exact_session(*supervisor,*self,accepted->session)||
        !a::page_exact(page,p::hello(*accepted,authority),w::Frame{},authority))return refuse();
    const auto latest=c::decode(accepted->latest);const auto temp=a::environment(L"RUNNER_TEMP");
    if(!latest||!temp)return refuse();
    phase=ChildFault::ancestry;
    const auto stage=stage_path(fs::path(*temp),accepted->scenario);
    const auto sealed=p::restore(*latest);
    if(!stage||!sealed||!owner->stage.open(*stage)||owner->stage.stage().id!=latest->anchor.parent||
        !owner->stage.repeat()||!owner->image.repeat()||!live_peer(owner->handles[3].get(),*supervisor)||
        !limit.live())return refuse();
    const auto backing=*stage/fs::path(n::backing_leaf);
    auto observed=accepted->latest;
    std::uint32_t flags=0;std::array<n::NativeCounts,2> counts{};
    if(accepted->role==p::Role::wrong_anchor){
      phase=ChildFault::wrong_anchor;
      auto wrong=latest->anchor;wrong.slot0.file.back()=static_cast<c::Byte>(wrong.slot0.file.back()^0x80U);
      if(!c::anchor_admitted(wrong)||wrong==latest->anchor||
         owner->journal->open_existing(*stage,wrong,n::Access::read_only,limit)||
         !owner->journal->wrong_slot0_observed(latest->anchor))return refuse();
      counts=owner->journal->counts();flags=8;
      // Deliberate unknown control: no data reads, no close acceptance,
      // no native successor on this scenario. Retain the actual owner.
      (void)owner->journal.release();
    }else if(accepted->role==p::Role::wrong_checkpoint){
      phase=ChildFault::wrong_checkpoint;
      if(!owner->journal->open_existing(*stage,latest->anchor,n::Access::read_write,limit)||
          !owner->journal->matches(accepted->latest,limit)||!owner->journal->intent_candidate()||
          !owner->stage.repeat()||sealed->checkpoint.accepted.generation==c::max_generation)return refuse();
      auto wrong=*sealed;++wrong.checkpoint.accepted.generation;
      if(owner->journal->start_intent(selected_root(),n::octets(accepted->invocation),wrong,limit)||
          !owner->journal->wrong_checkpoint_observed(*sealed,wrong))return refuse();
      counts=owner->journal->counts();flags=16;
      // Exact wrong trusted checkpoint only. No journal write or backing
      // reopen, no accepted retirement, no successor on this scenario.
      (void)owner->journal.release();
    }else{
      phase=ChildFault::journal_open;
      const bool writable=accepted->role==p::Role::advance||accepted->role==p::Role::leave_intent;
      if(!owner->journal->open_existing(*stage,latest->anchor,writable?n::Access::read_write:n::Access::read_only,limit)||
          !owner->journal->matches(accepted->latest,limit)||!owner->stage.repeat())return refuse();
      switch(accepted->role){
        case p::Role::advance:{
          TransferOutputSeal retired{};phase=ChildFault::intent;
          if(!owner->journal->intent_candidate()||
              !owner->journal->start_intent(selected_root(),n::octets(accepted->invocation),*sealed,limit))return refuse();
          phase=ChildFault::carrier_retire;
          if(!owner->journal->complete_no_provider(backing,*sealed,retired,limit)||
             !owner->journal->clean_matches(retired,limit))return refuse();
          flags=7;break;
        }
        case p::Role::leave_intent:
          phase=ChildFault::intent;
          if(!owner->journal->intent_candidate()||!owner->journal->start_intent(selected_root(),n::octets(accepted->invocation),*sealed,limit)||
              !owner->journal->live_clean_candidate())return refuse();
          // Deliberate known active publication and no carrier open or write.
          flags=1;break;
        case p::Role::verify_clean:
          phase=ChildFault::verify_clean;
          if(owner->journal->intent_candidate()||owner->journal->live_clean_candidate()||
             !owner->journal->clean_matches(*sealed,limit)||
             !n::cold_closed_initial(backing,latest->anchor,*sealed,limit)||!owner->stage.repeat()||
             !owner->journal->clean_matches(*sealed,limit))return refuse();
          flags=5;break;
        case p::Role::verify_recovery:
          phase=ChildFault::verify_recovery;
          if(owner->journal->pair_state()!=c::PairState::recovery_only||owner->journal->intent_candidate()||
            owner->journal->live_clean_candidate()||
            !n::cold_closed_initial(backing,latest->anchor,*sealed,limit)||!owner->stage.repeat()||
            !owner->journal->matches(accepted->latest,limit))return refuse();
          flags=5;break;
        default:return refuse();
      }
      phase=ChildFault::journal_retire;
      const auto& candidate=owner->journal->candidate();
      if(!candidate.latest())return refuse();
      const auto current=c::encode(*candidate.latest());
      if(!current||!owner->journal->matches(*current,limit)||!owner->stage.repeat())return refuse();
      observed=*current;counts=owner->journal->counts();
      if(!owner->journal->close(limit)||owner->journal->state()!=n::JournalState::closed)return refuse();
      owner->journal.reset();
    }
    phase=ChildFault::terminal;
    if(!owner->stage.repeat()||!owner->image.repeat()||!live_peer(owner->handles[3].get(),*supervisor)||
       !p::exact_session(*supervisor,*self,accepted->session)||!limit.live()||
       !a::page_exact(owner->commands.snapshot(),p::hello(*accepted,authority),w::Frame{},authority)||
       !owner->stage.close())return refuse();
    p::Envelope report=*accepted;report.direction=p::Direction::terminal;
    report.command_join=a::bytes_at<32>(authority,p::digest_at);report.latest=observed;report.counts=counts;report.flags=flags;
    const auto packet=p::encode(report);
    if(!packet||!owner->receipts.side(*packet)||!owner->receipts.publish(1,p::terminal(report,*packet))||
        !limit.live()||!owner->commands.close()||!owner->receipts.close())return refuse();
    for(auto& handle:owner->handles)if(!handle.close())return refuse();
    if(!owner->image.close()||!limit.live())return refuse();
    return 0;
  }catch(...){return refuse();}
}
struct Scenario {
  w::Attempt id{};fs::path path,backing;n::Ancestors stage;
  std::shared_ptr<StoreByteIo> output;
  FixedCarrierOutputTransfer creator;
  n::Journal journal;
  TransferOutputSeal initial{};c::Anchor anchor{};
  std::array<c::RecordBytes,2> records{};
};
struct ParentOwner {
  fs::path root_path;HeldImage image;n::Ancestors root;
  Scenario positive,recovery;
  std::array<w::Attempt,6> invocations{};std::size_t children=0;
  std::uint32_t reads=0,writes=0,flushes=0,events=0,known_slot_closes=0,wire_refusals=0;
};
bool initialize(ParentOwner& owner,Scenario& s,const b::Deadline& limit){
  w::Attempt journal_id{};
  if(!w::exact_random(s.id)||!w::exact_random(journal_id)||s.id==journal_id||
      (&s!=&owner.positive&&(s.id==owner.positive.id||n::octets(journal_id)==owner.positive.anchor.journal)))return false;
  const auto path=stage_path(owner.root_path,s.id);if(!path)return false;
  s.path=*path;s.backing=s.path/fs::path(n::backing_leaf);
  if(!owner.root.repeat()||!CreateDirectoryW(s.path.c_str(),nullptr)||!owner.root.repeat()||
      !s.stage.open(s.path)||!s.stage.repeat()||!a::absent(s.backing)||!limit.live()||
      !b::model_sha_control(false))return false;
  const auto expected=b::model_digest(false);StoreIdentity source_id{},target_id=s.id;
  source_id[0]=std::byte{1};if(source_id==target_id)return false;
  const auto source=std::make_shared<b::ModelSeed>();
  s.output=new_volume_file(s.backing,b::contract,b::capacity);
  const FixedCarrierSeedBinding seed{source_id,1,b::data_bytes,b::footer(),expected};
  const auto accepted=FixedFileCarrier::provision_verified_seed(source,s.output,seed,target_id,b::limits);
  const TransferCheckpoint checkpoint{accepted.accepted,expected,b::capacity};
  if(source->reads()!=15||source->content_revision()!=1||accepted.seed_digest!=expected||
      accepted.accepted.image!=target_id||accepted.accepted.data_bytes!=b::data_bytes||
      accepted.accepted.trailer!=b::footer()||s.output.use_count()!=1||!s.stage.repeat()||
      !owner.root.repeat()||!limit.live()||
      !s.creator.retire_prepared(s.output,s.backing,checkpoint,s.initial)||s.output||
      s.creator.state()!=TransferOutputState::retired||!s.initial.backing_closed||!s.initial.parent_closed||
      n::convert(s.initial.file.parent)!=s.stage.stage().id||!s.stage.repeat()||!owner.root.repeat()||
      !s.journal.create(s.path,s.initial,n::octets(journal_id),limit)||
      !s.journal.clean_matches(s.initial,limit)||!s.journal.existing_directory_refused(limit)||
      !s.journal.sharing_refused(limit)||!s.journal.pair_bytes(s.records,limit))return false;
  s.anchor=s.journal.anchor();
  const auto pair=c::evaluate(s.records[0],s.records[1],s.anchor);
  if(pair.state()!=c::PairState::clean_candidate||!pair.latest()||pair.latest()->journal_generation!=1||
      s.journal.intent_candidate()||s.journal.live_clean_candidate())return false;
  const n::NativeCounts expected_counts{1,1,1,2};
  for(const auto& counts:s.journal.counts()){
    if(!p::count_equal(counts,expected_counts))return false;
    owner.reads+=counts.reads;owner.writes+=counts.writes;owner.flushes+=counts.flushes;owner.events+=counts.event_closes;
  }
  if(!s.journal.close(limit)||s.journal.state()!=n::JournalState::closed||!s.stage.repeat()||!owner.root.repeat())return false;
  owner.known_slot_closes+=2;return true;
}
bool wire_controls(ParentOwner& owner){
  const auto& s=owner.positive;
  p::Envelope command{};command.role=p::Role::leave_intent;command.scenario=s.id;
  command.invocation[0]=std::byte{1};if(command.invocation==command.scenario)command.invocation[1]=std::byte{2};
  command.parent={11,101};command.child={12,102};command.session=3;command.latest=s.records[1];
  const auto initial=p::encode(command);if(!initial)return false;
  const auto decoded=p::decode(*initial);
  if(!decoded||p::encode(*decoded)!=initial)return false;
  auto reject_packet=[&](p::Packet candidate,std::size_t offset,std::byte delta){
    candidate[offset]^=delta;
    const auto hash=p::digest(candidate);if(!w::nonzero(hash))return false;
    a::copy_bytes(candidate,p::digest_at,hash);
    if(p::decode(candidate))return false;
    ++owner.wire_refusals;return true;
  };
  // Exact header, role, reserved, record, digest and command count controls.
  for(auto at:{0U,8U,12U,16U,60U,76U,88U,1128U,1160U,1192U,1224U,1228U,2015U})
    if(!reject_packet(*initial,at,std::byte{0x80}))return false;
  for(std::size_t i=0;i<5;++i){
    auto changed=command;
    switch(i){
      case 0:changed.invocation=changed.scenario;break;
      case 1:changed.child=changed.parent;break;
      case 2:changed.role=p::Role::verify_clean;break;
      case 3:changed.counts[0].reads=1;break;
      case 4:changed.flags=1;break;
      default:return false;
    }
    if(p::encode(changed))return false;
    ++owner.wire_refusals;
  }
  const auto pair=c::evaluate(s.records[0],s.records[1],s.anchor);
  const auto intent=c::proposed_intent(pair,selected_root(),n::octets(command.invocation));
  const auto active=intent?c::encode(*intent):std::nullopt;if(!active)return false;
  p::Envelope report=command;report.direction=p::Direction::terminal;report.latest=*active;
  report.command_join=a::bytes_at<32>(*initial,p::digest_at);report.counts=p::expected_counts(report.role);
  report.flags=p::expected_flags(report.role);
  const auto terminal=p::encode(report);if(!terminal)return false;
  const auto received=p::decode(*terminal);if(!received||!p::joined(command,*initial,*received))return false;
  for(auto at:{1128U,1192U,1208U,1224U})if(!reject_packet(*terminal,at,std::byte{0x40}))return false;
  for(std::size_t i=0;i<4;++i){
    auto foreign=report;
    if(i==0)++foreign.session;
    if(i==1)++foreign.child.creation;
    if(i==2)foreign.invocation[2]^=std::byte{1};
    if(i==3)foreign.command_join[0]^=std::byte{1};
    const auto valid=p::encode(foreign);if(!valid||!p::decode(*valid)||p::joined(command,*initial,foreign))return false;
    ++owner.wire_refusals;
  }
  return owner.wire_refusals==26;
}
bool one_child(ParentOwner& owner,Scenario& s,p::Role role,w::Birth self,DWORD session,const b::Deadline& limit){
  if(owner.children>=owner.invocations.size()||!owner.root.repeat()||!s.stage.repeat()||!owner.image.repeat())return false;
  auto prior=c::evaluate(s.records[0],s.records[1],s.anchor);
  if(!prior.latest())return false;
  const auto latest=c::encode(*prior.latest());
  if(!latest)return false;
  auto& invocation=owner.invocations[owner.children];
  if(!w::exact_random(invocation)||invocation==s.id||invocation==owner.positive.id||invocation==owner.recovery.id)return false;
  for(std::size_t i=0;i<owner.children;++i)if(invocation==owner.invocations[i])return false;
  p::Envelope command{};command.role=role;command.scenario=s.id;command.invocation=invocation;command.latest=*latest;
  auto call=std::make_unique<Session>();
  p::Envelope reply{};
  // On uncertainty retain exact child process, image outer and all IPC
  // owners; no process termination, replacement or next scenario.
  try{
    if(!call->run(owner.image,self,session,command,reply,limit)){(void)call.release();return false;}
  }catch(...){(void)call.release();return false;}
  if(!owner.root.repeat()||!s.stage.repeat()||!owner.image.repeat()||!limit.live())return false;
  const auto returned=c::decode(reply.latest);
  if(!returned||returned->anchor!=s.anchor)return false;
  if(role==p::Role::advance||role==p::Role::leave_intent){
    const auto pending=c::proposed_intent(prior,selected_root(),n::octets(invocation));
    const auto intended=pending?c::encode(*pending):std::nullopt;
    if(!intended)return false;
    if(role==p::Role::leave_intent){
      if(reply.latest!=*intended||returned->phase!=c::Phase::intent)return false;
      s.records[0]=reply.latest;
      if(c::evaluate(s.records[0],s.records[1],s.anchor).state()!=c::PairState::recovery_only)return false;
    }else{
      const auto intermediate=c::evaluate(*intended,s.records[1],s.anchor);
      const auto after=c::proposed_clean(intermediate,returned->seal);
      const auto expected=after?c::encode(*after):std::nullopt;
      if(!expected||reply.latest!=*expected||returned->seal.sequence!=prior.latest()->seal.sequence||
          returned->seal.generation!=prior.latest()->seal.generation||
          returned->seal.raw!=prior.latest()->seal.raw||returned->seal.logical!=prior.latest()->seal.logical)return false;
      s.records={*intended,reply.latest};
      if(c::evaluate(s.records[0],s.records[1],s.anchor).state()!=c::PairState::clean_candidate)return false;
    }
  }else if(reply.latest!=*latest)return false;
  for(const auto& counts:reply.counts){
    owner.reads+=counts.reads;owner.writes+=counts.writes;owner.flushes+=counts.flushes;owner.events+=counts.event_closes;
  }
  if(role!=p::Role::wrong_anchor&&role!=p::Role::wrong_checkpoint)owner.known_slot_closes+=2;
  ++owner.children;return true;
}
int parent(){
  if(!host())return hold;
  auto owner=std::make_unique<ParentOwner>();
  auto refuse=[&](){(void)owner.release();return hold;};
  try{
    const auto temp=a::environment(L"RUNNER_TEMP");const auto self=w::process_birth(GetCurrentProcess());
    if(!temp||!self)return refuse();
    const auto session=p::self_session(*self);if(!session)return refuse();
    owner->root_path=fs::path(*temp);
    if(!owner->root.open(owner->root_path)||!owner->image.open())return refuse();
    parent_phase="positive-initialization";b::Deadline first;
    if(!initialize(*owner,owner->positive,first))return refuse();
    parent_phase="pure-wire-controls";
    if(!wire_controls(*owner))return refuse();
    parent_phase="positive-new-process";b::Deadline advance;
    if(!one_child(*owner,owner->positive,p::Role::advance,*self,*session,advance))return refuse();
    parent_phase="positive-independent-restart";b::Deadline verify;
    if(!one_child(*owner,owner->positive,p::Role::verify_clean,*self,*session,verify))return refuse();
    parent_phase="recovery-initialization";b::Deadline second;
    if(!initialize(*owner,owner->recovery,second)||owner->positive.anchor.journal==owner->recovery.anchor.journal)return refuse();
    parent_phase="known-intent-without-carrier";b::Deadline intent;
    if(!one_child(*owner,owner->recovery,p::Role::leave_intent,*self,*session,intent))return refuse();
    parent_phase="independent-recovery-only";b::Deadline recovery;
    if(!one_child(*owner,owner->recovery,p::Role::verify_recovery,*self,*session,recovery))return refuse();
    parent_phase="wrong-external-anchor";b::Deadline wrong;
    if(!one_child(*owner,owner->recovery,p::Role::wrong_anchor,*self,*session,wrong))return refuse();
    // No further data access to the recovery scenario. The disjoint positive
    // scenario now gets its own last, wrong expected checkpoint control.
    parent_phase="wrong-trusted-checkpoint";b::Deadline mismatch;
    if(!one_child(*owner,owner->positive,p::Role::wrong_checkpoint,*self,*session,mismatch))return refuse();
    parent_phase="known-parent-local-retirement";
    if(owner->children!=6||owner->reads!=17||owner->writes!=7||owner->flushes!=7||owner->events!=24||
       owner->known_slot_closes!=12||!owner->positive.stage.close()||!owner->recovery.stage.close()||
       !owner->root.close()||!owner->image.close())return refuse();
    std::cout<<"FLITZ_H10_C4B state=PASS synthetic_only=YES scenarios=2 creator_closed=2 seed_reads=30 "
      "slot_create_new=4 dir_create_new=2 dir_existing_refused=2 share_conflicts=2 "
      "child_processes=6 natural_exit=6 inherited_per_child=4 wire_refusals=26 initial_clean=2 "
      "positive_intent=1 no_provider_reopen=1 strict_no_write_retire=1 positive_clean=1 independent_clean_restart=1 "
      "negative_intent=1 independent_recovery_only=1 wrong_anchor=1 wrong_anchor_reads=0 wrong_anchor_retirement=UNASSESSED "
      "wrong_checkpoint=1 wrong_checkpoint_reads=2 wrong_checkpoint_writes=0 wrong_checkpoint_retirement=UNASSESSED "
      "independent_cold=5 slot_reads=17 slot_writes=7 slot_flushes=7 io_event_closes=24 known_slot_closes=12 "
      "retained=YES provider=NO mount=NO owner_data=NO physical=UNASSESSED retail=UNASSESSED\n";
    return 0;
  }catch(...){return refuse();}
}
} // namespace
int wmain(int argc,wchar_t** argv){
  if(argc==6&&std::wstring_view(argv[1])==child_role){try{return child(argc,argv);}catch(...){return hold;}}
  if(argc!=2||std::wstring_view(argv[1])!=parent_role)return hold;
  int result=hold;try{result=parent();}catch(...){}
  if(result!=0)std::cout<<"FLITZ_H10_C4B state=HOLD phase="<<parent_phase<<" child_phase="<<child_phase<<" retirement=UNKNOWN provider=NO mount=NO\n";
  return result;
}
