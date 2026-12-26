#pragma once
// Private synthetic H10 C4c one-shot same-image prep/recovery process.
// Exact four inherited roles and held natural child retirement; existing
// B2/Stage A bounded page/handle primitives, C4b lifecycle pattern retained.
// Original owned expression only under the existing Flitz-NC notice.
#include "h10_c4c_journal_roles.hpp"
#include "h10_transfer_stage_c1_transport.hpp"

namespace flitzfs::detail::h10_c4c {
namespace c1=h10_c1;
constexpr std::wstring_view journal_child_role=L"--h10-stage-c4c-journal-child";
constexpr unsigned journal_child_handles=4;
enum class JournalCut:DWORD { admission=80,authority=81,ancestry=82,prepare=83,
    leave_intent=84,verify_clean=85,verify_recovery=86,refuse_writable=87,terminal=88,retire=89 };
inline const char* journal_cut(DWORD code)noexcept{
  switch(static_cast<JournalCut>(code)){
    case JournalCut::admission:return "journal-child-admission";
    case JournalCut::authority:return "journal-child-authority";
    case JournalCut::ancestry:return "journal-child-ancestry";
    case JournalCut::prepare:return "journal-child-prepare";
    case JournalCut::leave_intent:return "journal-child-leave-intent";
    case JournalCut::verify_clean:return "journal-child-clean-cold";
    case JournalCut::verify_recovery:return "journal-child-recovery-cold";
    case JournalCut::refuse_writable:return "journal-child-active-refusal";
    case JournalCut::terminal:return "journal-child-terminal";
    case JournalCut::retire:return "journal-child-retire";
  }
  return "journal-child-other";
}
inline bool duplicate_explicit(HANDLE source,a::ExplicitHandle& out,DWORD access,bool inherit)noexcept{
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
  bool create(std::array<HANDLE,journal_child_handles>& handles){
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
class JournalProcess final {
 public:
  JournalProcess()=default;JournalProcess(const JournalProcess&)=delete;JournalProcess& operator=(const JournalProcess&)=delete;
  const char* phase()const noexcept{return phase_;}
  // Exact private caller keeps this owner (and held image) for process
  // lifetime on any failure. No force, wait retry, or destructor cleanup.
  bool run(c::HeldExecutable& image,const ipc::Inputs& inputs,const Digest& seed_sha,
      w::Birth self,DWORD session,ipc::Envelope command,ipc::Envelope& result,
      const c::Deadline& lifecycle){
    if(entered_)return false;entered_=true;
    const auto input=ipc::hash_inputs(inputs);
    if(!input||command.direction!=ipc::Direction::command||command.role==ipc::Role::controller||
       command.parent.pid||command.parent.creation||command.child.pid||command.child.creation||
       command.session||command.input!=*input||command.seed_sha!=seed_sha||
       !ipc::seed_text_matches(inputs.seed_hex,seed_sha)||
       !seed_stamp_admitted(command.seed_stamp)||!w::nonzero(command.invocation)||
       command.root!=c::fixture_selected_root||!image.repeat()||!lifecycle.live())return false;
    if(!section(raw_commands_,commands_,local_[0],FILE_MAP_WRITE,FILE_MAP_READ)||
       !section(raw_receipts_,receipts_,local_[1],FILE_MAP_READ,FILE_MAP_WRITE)||
       !raw_begin_.take(CreateEventW(nullptr,TRUE,FALSE,nullptr))||!w::flag_exact(raw_begin_.get(),false)||
       !duplicate_explicit(raw_begin_.get(),begin_,EVENT_MODIFY_STATE,false)||
       !duplicate_explicit(raw_begin_.get(),local_[2],SYNCHRONIZE,true)||!raw_begin_.close()||
       !duplicate_explicit(GetCurrentProcess(),local_[3],PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,true)||
       !image.repeat()||!lifecycle.live())return false;
    std::array<HANDLE,journal_child_handles> inheritance{};
    for(std::size_t i=0;i<inheritance.size();++i)inheritance[i]=local_[i].get();
    if(!attributes_.create(inheritance))return false;
    std::wstring args;
    if(!c1::append_arg(args,image.path().native())||!c1::append_arg(args,journal_child_role))return false;
    for(const auto& v:inputs.args)if(!c1::append_arg(args,v))return false;
    for(auto h:inheritance)if(!c1::append_arg(args,std::to_wstring(reinterpret_cast<std::uintptr_t>(h))))return false;
    if(args.size()>8192)return false;
    STARTUPINFOEXW info{};info.StartupInfo.cb=static_cast<DWORD>(sizeof(info));info.lpAttributeList=attributes_.get();
    const auto cwd=image.path().parent_path();phase_="journal-child-process-create";
    if(!lifecycle.live()||!image.repeat()||!CreateProcessW(image.path().c_str(),args.data(),nullptr,nullptr,TRUE,
        EXTENDED_STARTUPINFO_PRESENT,nullptr,cwd.c_str(),&info.StartupInfo,&created_))return false;
    if(!full_process_.take(created_.hProcess))return false;
    created_.hProcess=nullptr;
    if(!thread_.take(created_.hThread))return false;
    created_.hThread=nullptr;
    if(!thread_.close())return false;
    const auto child=w::process_birth(full_process_.get());
    if(!child||child->pid!=created_.dwProcessId||*child==self||!c1::live(full_process_.get(),*child)||
       !image.child_image(full_process_.get())||!d::ipc::exact_session(self,*child,session)||
       !duplicate_explicit(full_process_.get(),process_,PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,false)||
       w::process_birth(process_.get())!=child||!full_process_.close())return false;
    for(auto& h:local_)if(!h.close())return false;
    phase_="journal-child-command";
    command.parent=self;command.child=*child;command.session=session;
    const auto packet=ipc::encode(command);
    if(!packet||!commands_.side(*packet)||!commands_.publish(0,ipc::hello(command,*packet))||
        !image.repeat()||!c1::live(process_.get(),*child)||!d::ipc::exact_session(self,*child,session)||
        !lifecycle.live()||!SetEvent(begin_.get())||!lifecycle.live()||
        !w::wait_exact(process_.get(),lifecycle.left(),WAIT_OBJECT_0)||!lifecycle.live())return false;
    DWORD code=0;
    if(!w::exited_birth(process_.get(),*child,code))return false;
    if(code!=0){phase_=journal_cut(code);return false;}
    phase_="journal-child-terminal";
    if(!image.repeat())return false;
    const auto page=receipts_.snapshot(),repeat=receipts_.snapshot();
    const auto report_packet=a::bytes_at<sizeof(ipc::Packet)>(page,a::side_at);
    const auto report=ipc::decode(report_packet);
    if(page!=repeat||!report||!ipc::joined(command,*packet,*report)||
       !a::page_exact(page,w::Frame{},ipc::terminal(*report,report_packet),report_packet)||
       !a::page_exact(commands_.snapshot(),ipc::hello(command,*packet),w::Frame{},*packet)||
       !image.repeat()||!lifecycle.live())return false;
    if(!commands_.close()||!receipts_.close()||!begin_.close()||!process_.close()||!lifecycle.live())return false;
    result=*report;phase_="journal-child-retired";return true;
  }
 private:
  static bool section(a::ExplicitHandle& raw,c::PageView& parent,a::ExplicitHandle& child,
       DWORD parent_access,DWORD child_access)noexcept{
    return raw.take(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,
          static_cast<DWORD>(w::section_bytes),nullptr))&&w::flag_exact(raw.get(),false)&&
          parent.map(raw.get(),parent_access)&&!w::nonzero(parent.snapshot())&&
          duplicate_explicit(raw.get(),child,child_access,true)&&raw.close();
  }
  a::ExplicitHandle raw_commands_,raw_receipts_,raw_begin_,begin_,full_process_,thread_,process_;
  std::array<a::ExplicitHandle,journal_child_handles> local_{};
  c::PageView commands_,receipts_;Attributes4 attributes_;PROCESS_INFORMATION created_{};
  bool entered_=false;const char* phase_="journal-child-admission";
};

// Caller independently admitted the exact hosted role and argv Inputs
// grammar before this helper. The held command digest still independently
// joins those same Inputs, actual parent/child births and session.
inline int journal_process_child(const ipc::Inputs& inputs,const Digest& expected_seed,
    const FixedCarrierLocalRoot& root,std::span<wchar_t* const> encoded){
  struct ChildOwner {
    std::array<a::ExplicitHandle,journal_child_handles> handles{};
    c::PageView commands,receipts;c::HeldExecutable image;d::Ancestors ancestors;a::Directory stage;
  };
  auto owner=std::make_unique<ChildOwner>();
  auto phase=JournalCut::admission;
  auto refuse=[&](){(void)owner.release();return static_cast<int>(phase);};
  c::Deadline limit;
  try{
    if(encoded.size()!=journal_child_handles)return refuse();
    const auto input=ipc::hash_inputs(inputs);
    if(!input||!ipc::seed_text_matches(inputs.seed_hex,expected_seed)||root.letter()!=static_cast<wchar_t>(c::fixture_selected_root))return refuse();
    std::array<HANDLE,journal_child_handles> raw{};
    for(std::size_t i=0;i<raw.size();++i){
      const auto x=w::parse_handle(encoded[i]);if(!x||!w::flag_exact(*x,true))return refuse();raw[i]=*x;
    }
    if(!w::distinct(raw))return refuse();
    for(std::size_t i=0;i<raw.size();++i){
      if(!owner->handles[i].take(raw[i])||!SetHandleInformation(raw[i],HANDLE_FLAG_INHERIT,0)||
          !w::flag_exact(raw[i],false))return refuse();
    }
    raw.fill(nullptr);
    const auto supervisor=w::process_birth(owner->handles[3].get()),self=w::process_birth(GetCurrentProcess());
    if(!supervisor||!self||*supervisor==*self||!owner->image.open()||
        !owner->image.child_image(owner->handles[3].get())||!c1::live(owner->handles[3].get(),*supervisor)||
        !owner->commands.map(owner->handles[0].get(),FILE_MAP_READ)||
        !owner->receipts.map(owner->handles[1].get(),FILE_MAP_WRITE)||w::nonzero(owner->receipts.snapshot())||
        !limit.live()||!w::wait_exact(owner->handles[2].get(),limit.left(),WAIT_OBJECT_0)||!limit.live()||
        !c1::live(owner->handles[3].get(),*supervisor))return refuse();
    phase=JournalCut::authority;
    const auto page=owner->commands.snapshot();
    const auto authority=a::bytes_at<sizeof(ipc::Packet)>(page,a::side_at);
    const auto accepted=ipc::decode(authority);
    if(!accepted||accepted->direction!=ipc::Direction::command||accepted->role==ipc::Role::controller||
       accepted->parent!=*supervisor||accepted->child!=*self||accepted->input!=*input||
       accepted->seed_sha!=expected_seed||accepted->root!=static_cast<std::uint8_t>(root.letter())||
       !d::ipc::exact_session(*supervisor,*self,accepted->session)||
       !a::page_exact(page,ipc::hello(*accepted,authority),w::Frame{},authority))return refuse();
    phase=JournalCut::ancestry;
    const fs::path stage(inputs.args[0]);
    if(!a::ordinary_local(stage)||!root.distinct_path(stage.native())||!c::fixed_letter_absent(root)||
       !owner->ancestors.open(stage)||!owner->stage.open(stage)||
       owner->ancestors.stage().id!=d::convert(owner->stage.id())||!owner->ancestors.repeat()||
       !owner->stage.repeat()||!owner->image.repeat()||!c1::live(owner->handles[3].get(),*supervisor)||
       !limit.live())return refuse();
    std::optional<ipc::Envelope> report;
    switch(accepted->role){
      case ipc::Role::prepare:phase=JournalCut::prepare;
        report=MountedPreparation::run(*accepted,authority,owner->stage,root,limit);break;
      case ipc::Role::leave_intent:phase=JournalCut::leave_intent;
        report=MountedRecovery::run(*accepted,authority,owner->stage,root,limit);break;
      case ipc::Role::verify_clean:phase=JournalCut::verify_clean;
        report=MountedRecovery::run(*accepted,authority,owner->stage,root,limit);break;
      case ipc::Role::verify_recovery:phase=JournalCut::verify_recovery;
        report=MountedRecovery::run(*accepted,authority,owner->stage,root,limit);break;
      case ipc::Role::refuse_writable:phase=JournalCut::refuse_writable;
        report=MountedRecovery::run(*accepted,authority,owner->stage,root,limit);break;
      case ipc::Role::controller:return refuse();
    }
    if(!report)return refuse();
    phase=JournalCut::terminal;
    if(!ipc::joined(*accepted,authority,*report)||!owner->ancestors.repeat()||!owner->stage.repeat()||
       !owner->image.repeat()||!c1::live(owner->handles[3].get(),*supervisor)||
       !d::ipc::exact_session(*supervisor,*self,accepted->session)||!limit.live()||
       !a::page_exact(owner->commands.snapshot(),ipc::hello(*accepted,authority),w::Frame{},authority)||
       w::nonzero(owner->receipts.snapshot())||!c::fixed_letter_absent(root)||
       !owner->stage.close()||!owner->ancestors.close()||!c::fixed_letter_absent(root))return refuse();
    const auto packet=ipc::encode(*report);
    if(!packet||!owner->receipts.side(*packet)||!owner->receipts.publish(1,ipc::terminal(*report,*packet))||
        !limit.live()||!owner->commands.close()||!owner->receipts.close())return refuse();
    phase=JournalCut::retire;
    for(auto& handle:owner->handles)if(!handle.close())return refuse();
    if(!owner->image.repeat()||!owner->image.close()||!limit.live())return refuse();
    return 0;
  }catch(...){return refuse();}
}

} // namespace flitzfs::detail::h10_c4c
