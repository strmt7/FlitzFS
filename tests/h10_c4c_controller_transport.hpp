#pragma once
// Private synthetic H10 C4c maintained controller relay. Exact C1 held
// process/rights-minimal relay lifecycle derivative, new selected root and
// complete durable preparation command/retired terminal joins. No public
// provider/backing alias, user file or default app activation.
// Original owned expression only under the existing Flitz-NC notice.
#include "h10_c4c_controller_side.hpp"

namespace flitzfs::detail::h10_c4c::ctl {
using Channel=c1::Channel;
using Stage=c1::Stage;
constexpr unsigned control_handles=c1::control_handles;
constexpr DWORD control_ms=c1::control_ms;
constexpr std::wstring_view supervisor_role=L"--h10-stage-c4c-supervisor";
class SupervisorGate final {
 public:
  SupervisorGate()=default;
  SupervisorGate(const SupervisorGate&)=delete;
  SupervisorGate& operator=(const SupervisorGate&)=delete;
  bool admit(const ipc::Inputs& inputs,const Digest& seed_sha,const FixedCarrierLocalRoot& root,
      std::span<wchar_t* const> encoded){
    if(entered_||encoded.size()!=control_handles)return false;
    entered_=true;inputs_=inputs;root_=root;
    const auto input=ipc::hash_inputs(inputs_);
    if(!input||!ipc::seed_text_matches(inputs_.seed_hex,seed_sha)||root.letter()!=static_cast<wchar_t>(c::fixture_selected_root))return false;
    std::array<HANDLE,control_handles> handles{};
    for(std::size_t i=0;i<handles.size();++i){
      const auto h=w::parse_handle(encoded[i]);
      if(!h||!w::flag_exact(*h,true))return false;
      handles[i]=*h;
    }
    if(!w::distinct(handles))return false;
    for(std::size_t i=0;i<handles.size();++i){
      ipc_[i]=w::Handle(handles[i]);
      if(!SetHandleInformation(handles[i],HANDLE_FLAG_INHERIT,0)||!w::flag_exact(handles[i],false))return false;
    }
    const auto self=w::process_birth(GetCurrentProcess());
    const auto outer=w::process_birth(ipc_[8].get());
    if(!self||!outer||*self==*outer||!image_.open()||!image_.child_image(ipc_[8].get())||
       !c1::live(ipc_[8].get(),*outer)||!commands_.map(ipc_[0].get(),FILE_MAP_READ)||
       !receipts_.map(ipc_[1].get(),FILE_MAP_WRITE)||w::nonzero(receipts_.snapshot())||!ipc_[0].close()||!ipc_[1].close()||
       !deadline_.live())return false;
    self_=*self;outer_=*outer;
    if(!c1::wait_live(ipc_[2].get(),ipc_[8].get(),outer_,deadline_.left())||
       !deadline_.live()||!w::wait_exact(ipc_[4].get(),0,WAIT_TIMEOUT)||
       !w::wait_exact(ipc_[6].get(),0,WAIT_TIMEOUT))return false;
    const auto page=commands_.snapshot();
    const auto packet=a::bytes_at<sizeof(ipc::Packet)>(page,a::side_at);
    const auto command=ipc::decode(packet);
    if(!command||command->role!=ipc::Role::controller||command->direction!=ipc::Direction::command||
       command->parent!=outer_||command->child!=self_||command->input!=*input||command->seed_sha!=seed_sha||
       command->root!=static_cast<std::uint8_t>(root_->letter())||
       !d::ipc::exact_session(outer_,self_,command->session))return false;
    const auto prepared=ipc::prepared(*command);
    if(!prepared)return false;
    hello_=ipc::hello(*command,packet);ready_=ipc::ready(*command,packet);stop_=ipc::stop(*command,packet);
    if(!w::nonzero(hello_)||!w::nonzero(ready_)||!w::nonzero(stop_)||
       !a::page_exact(page,hello_,w::Frame{},packet)||!image_.repeat()||
       !c1::live(ipc_[8].get(),outer_)||!deadline_.live())return false;
    authority_=packet;command_=*command;prepared_=*prepared;state_=1;return true;
  }
  const PreparedReceipt* prepared()const noexcept{return state_==1?&prepared_:nullptr;}
  bool ready_for_patch(std::wstring_view volume,const c::Deadline& lifecycle)noexcept {
    if(state_!=1)return false;
    state_=7; // sticky unknown until complete exact phase
    if(!root_||volume!=inputs_.volume||!c::fixed_letter(volume,*root_)||
       !c1::live(ipc_[8].get(),outer_)||!deadline_.live()||!lifecycle.live()||
       !w::wait_exact(ipc_[4].get(),0,WAIT_TIMEOUT)||!w::wait_exact(ipc_[6].get(),0,WAIT_TIMEOUT)||
       !a::page_exact(commands_.snapshot(),hello_,w::Frame{},authority_)||w::nonzero(receipts_.snapshot())||
       !receipts_.publish(0,ready_)||!SetEvent(ipc_[3].get()))return false;
    if(!c1::wait_live(ipc_[4].get(),ipc_[8].get(),outer_,(std::min)(lifecycle.left(),deadline_.left()))||
       !deadline_.live()||!lifecycle.live()||!w::wait_exact(ipc_[6].get(),0,WAIT_TIMEOUT)||
       !a::page_exact(commands_.snapshot(),hello_,w::Frame{},authority_))return false;
    state_=3;return true;
  }
  // Called only after the existing B2 supervisor has independently completed
  // its exact named guest patch/flush/read and known guest close.
  bool patched_wait_stop(const c::Deadline& lifecycle)noexcept {
    if(state_!=3)return false;
    state_=7;
    if(!deadline_.live()||!lifecycle.live()||!c1::live(ipc_[8].get(),outer_)||
       !w::wait_exact(ipc_[6].get(),0,WAIT_TIMEOUT)||
       !a::page_exact(commands_.snapshot(),hello_,w::Frame{},authority_)||
       !w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||!SetEvent(ipc_[5].get()))return false;
    if(!c1::wait_live(ipc_[6].get(),ipc_[8].get(),outer_,(std::min)(lifecycle.left(),deadline_.left()))||
       !deadline_.live()||!lifecycle.live()||!a::page_exact(commands_.snapshot(),hello_,stop_,authority_))return false;
    state_=5;return true;
  }
  bool complete(std::string_view report,const w::Attempt& worker,const RetiredReceipt& retired)noexcept {
    // All actual C4c worker/native/provider/backing/source/cold/export and
    // durable CLEAN/known journal retirement are complete before this call.
    // Outer accepts only after held natural zero.
    if(state_!=5)return false;
    state_=7;
    if(!root_||!c::fixed_letter_absent(*root_)||!deadline_.live()||!c1::live(ipc_[8].get(),outer_)||
       !a::page_exact(commands_.snapshot(),hello_,stop_,authority_)||
       !w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||!image_.repeat())return false;
    const auto side=encode_report(report,command_,authority_,prepared_,worker,retired);
    if(!side)return false;
    const auto payload=terminal_payload(*side,authority_);
    if(!w::nonzero(payload))return false;
    const auto terminal=w::frame(w::Kind::terminal,command_.invocation,self_,payload);
    if(!receipts_.side(*side)||!receipts_.publish(1,terminal)||!SetEvent(ipc_[7].get())||
       !deadline_.live()||!commands_.close()||!receipts_.close())return false;
    for(std::size_t i=2;i<ipc_.size();++i)if(!ipc_[i].close())return false;
    if(!image_.repeat()||!image_.close()||!c::fixed_letter_absent(*root_)||!deadline_.live())return false;
    state_=6;return true;
  }
 private:
  bool entered_=false;unsigned state_=0;
  ipc::Inputs inputs_;
  c::Deadline deadline_{control_ms};
  ipc::Packet authority_{};ipc::Envelope command_{};PreparedReceipt prepared_{};
  std::optional<FixedCarrierLocalRoot> root_;
  w::Birth self_{},outer_{};
  w::Frame hello_{},ready_{},stop_{};
  c::HeldExecutable image_;
  c::PageView commands_,receipts_;
  std::array<w::Handle,control_handles> ipc_{};
};
class ControllerSession final {
 public:
  explicit ControllerSession(std::shared_ptr<Channel> channel):
      channel_(std::move(channel)),port_(channel_?channel_->take_relay():nullptr){}
  ControllerSession(const ControllerSession&)=delete;
  ControllerSession& operator=(const ControllerSession&)=delete;
  // An admitted failed or running session is retained by its caller, not
  // destructed to infer retirement. Only known success joins/closes here.
  bool prepare(const ipc::Inputs& inputs,const PreparedReceipt& initial,const FixedCarrierLocalRoot& root){
    if(entered_||!port_)return false;
    entered_=true;inputs_=inputs;root_=root;initial_=initial;
    const auto digest=ipc::hash_inputs(inputs_);
    const auto birth=w::process_birth(GetCurrentProcess());
    const auto session=birth?d::ipc::self_session(*birth):std::nullopt;
    if(!digest||!birth||!session||!prepared_receipt(initial_)||
       !ipc::seed_text_matches(inputs_.seed_hex,initial_.seed.sha256)||
       root_->letter()!=static_cast<wchar_t>(c::fixture_selected_root)||
       !c::fixed_letter_absent(*root_)||!w::exact_random(attempt_)||!image_.open()||!image_.repeat()||
       !c::section(commands_,inherit_[0],FILE_MAP_WRITE,FILE_MAP_READ)||
       !c::section(receipts_,inherit_[1],FILE_MAP_READ,FILE_MAP_WRITE))return false;
    self_=*birth;
    if(!w::make_event(begin_,inherit_[2],EVENT_MODIFY_STATE,SYNCHRONIZE)||
       !w::make_event(ready_event_,inherit_[3],SYNCHRONIZE,EVENT_MODIFY_STATE)||
       !w::make_event(patch_,inherit_[4],EVENT_MODIFY_STATE,SYNCHRONIZE)||
       !w::make_event(patch_done_,inherit_[5],SYNCHRONIZE,EVENT_MODIFY_STATE)||
       !w::make_event(stop_event_,inherit_[6],EVENT_MODIFY_STATE,SYNCHRONIZE)||
       !w::make_event(terminal_event_,inherit_[7],SYNCHRONIZE,EVENT_MODIFY_STATE))return false;
    inherit_[8]=w::duplicate(GetCurrentProcess(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,true);
    if(!inherit_[8].valid()||!c1::directed_rights(inherit_))return false;
    std::array<HANDLE,control_handles> handles{};
    for(std::size_t i=0;i<handles.size();++i)handles[i]=inherit_[i].get();
    c::Attributes9 attributes;
    if(!attributes.create(handles)||!image_.repeat()||!deadline_.live())return false;
    std::wstring command;
    if(!c1::append_arg(command,image_.path().native())||!c1::append_arg(command,supervisor_role))return false;
    for(const auto& arg:inputs_.args)if(!c1::append_arg(command,arg))return false;
    for(auto h:handles)if(!c1::append_arg(command,std::to_wstring(reinterpret_cast<std::uintptr_t>(h))))return false;
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb=static_cast<DWORD>(sizeof(startup));startup.lpAttributeList=attributes.get();
    PROCESS_INFORMATION process_info{};
    const auto directory=image_.path().parent_path();
    if(!CreateProcessW(image_.path().c_str(),command.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT,
                       nullptr,directory.c_str(),&startup.StartupInfo,&process_info))return false;
    process_=w::Handle(process_info.hProcess);thread_=w::Handle(process_info.hThread);
    if(!process_.valid()||!thread_.valid())return false;
    const auto peer=w::process_birth(process_.get());
    if(!peer||peer->pid!=process_info.dwProcessId||*peer==self_||
       !thread_.close()||!c1::live(process_.get(),*peer)||!image_.child_image(process_.get())||
       !d::ipc::exact_session(self_,*peer,*session))return false;
    supervisor_=*peer;
    auto restricted=w::duplicate(process_.get(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,false);
    if(!restricted.valid()||w::process_birth(restricted.get())!=peer||!process_.close())return false;
    process_=std::move(restricted);
    for(auto& h:inherit_)if(!h.close())return false;
    if(!image_.repeat()||!c1::live(process_.get(),supervisor_)||
       !d::ipc::exact_session(self_,supervisor_,*session)||!deadline_.live())return false;
    command_.role=ipc::Role::controller;command_.session=*session;command_.invocation=attempt_;
    command_.parent=self_;command_.child=supervisor_;command_.input=*digest;
    command_.seed_sha=initial_.seed.sha256;command_.seed_stamp=initial_.seed_stamp;
    command_.decoded_sha=initial_.seed.sha256;command_.records=2;command_.pair=initial_.pair;
    const auto packet=ipc::encode(command_);
    if(!packet)return false;
    authority_=*packet;hello_=ipc::hello(command_,authority_);
    ready_=ipc::ready(command_,authority_);stop_=ipc::stop(command_,authority_);
    if(!w::nonzero(hello_)||!w::nonzero(ready_)||!w::nonzero(stop_)||!deadline_.live())return false;
    prepared_=true;return true;
  }
  bool start_relay(){
    if(!c1::relay_gate(entered_,prepared_,relay_started_,relay_.joinable(),process_.valid(),
                   bool(port_),deadline_.live()))return false;
    relay_started_=true;
    relay_=std::thread([this]{
      try {if(run()) {retired_=true;return;}}catch(...) {}
      // Diagnostic only from the same held process after an actual signal;
      // a nonzero natural exit is never native/backing retirement authority.
      DWORD code=0;
      if(process_.valid()&&w::wait_exact(process_.get(),0,WAIT_OBJECT_0)&&
          w::exited_birth(process_.get(),supervisor_,code)){
        exit_code_.store(code,std::memory_order_relaxed);
        exit_known_.store(true,std::memory_order_release);
      }
      port_->hold();
    });return true;
  }
  bool join_retired(){
    if(!relay_.joinable()||channel_->stage()!=Stage::retired)return false;
    relay_.join();
    if(!retired_)return false;
    port_.reset();joined_=true;return true;
  }
  const Report* report()const noexcept{return joined_?&report_:nullptr;}
  std::optional<DWORD> observed_exit()const noexcept {
    if(!exit_known_.load(std::memory_order_acquire))return {};
    return exit_code_.load(std::memory_order_relaxed);
  }
 private:
  bool run(){
    if(!c1::wait_live(port_->begin_event(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),w::Frame{},w::Frame{})||
       !w::wait_exact(ready_event_.get(),0,WAIT_TIMEOUT)||!w::wait_exact(patch_done_.get(),0,WAIT_TIMEOUT)||
       !w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !commands_.side(authority_)||!commands_.publish(0,hello_)||!SetEvent(begin_.get())||
       !c1::wait_live(ready_event_.get(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(patch_done_.get(),0,WAIT_TIMEOUT)||!w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !image_.repeat()||!c1::live(process_.get(),supervisor_)||(!root_||!c::fixed_letter(inputs_.volume,*root_))||
       !port_->advance(Stage::starting,Stage::attached))return false;
    if(!c1::wait_live(port_->patch_event(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(patch_done_.get(),0,WAIT_TIMEOUT)||!w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !SetEvent(patch_.get())||!c1::wait_live(patch_done_.get(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||(!root_||!c::fixed_letter(inputs_.volume,*root_))||
       !port_->advance(Stage::attached,Stage::patch_complete))return false;
    if(!c1::wait_live(port_->stop_event(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !port_->advance(Stage::patch_complete,Stage::retiring)||
       !c1::wait_live(port_->retire_ack_event(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !commands_.publish(1,stop_)||!SetEvent(stop_event_.get())||
       !w::wait_exact(process_.get(),deadline_.left(),WAIT_OBJECT_0)||!deadline_.live())return false;
    DWORD code=0;
    if(!w::exited_birth(process_.get(),supervisor_,code)||code||
       !w::wait_exact(terminal_event_.get(),0,WAIT_OBJECT_0)||!root_||!c::fixed_letter_absent(*root_))return false;
    const auto page=receipts_.snapshot(),repeat=receipts_.snapshot();
    const auto side=a::bytes_at<Side{}.size()>(page,a::side_at);
    const auto payload=terminal_payload(side,authority_);
    const auto report=decode_report(side,command_,authority_,initial_);
    if(page!=repeat||!w::nonzero(payload)||!report||!a::page_exact(page,ready_,
         w::frame(w::Kind::terminal,attempt_,supervisor_,payload),side)||
       !a::page_exact(commands_.snapshot(),hello_,stop_,authority_)||
       !image_.repeat()||!deadline_.live())return false;
    report_=*report;
    if(!commands_.close()||!receipts_.close()||!begin_.close()||!ready_event_.close()||
       !patch_.close()||!patch_done_.close()||!stop_event_.close()||!terminal_event_.close()||
       !process_.close()||!image_.repeat()||!image_.close()||!root_||!c::fixed_letter_absent(*root_)||!deadline_.live())return false;
    return port_->advance(Stage::retiring,Stage::retired);
  }
  std::shared_ptr<Channel> channel_;
  std::unique_ptr<Channel::RelayPort> port_;
  ipc::Inputs inputs_;
  std::optional<FixedCarrierLocalRoot> root_;PreparedReceipt initial_{};
  bool entered_=false,prepared_=false,relay_started_=false,retired_=false,joined_=false;
  std::atomic<bool> exit_known_{};
  std::atomic<DWORD> exit_code_{};
  c::Deadline deadline_{control_ms};
  ipc::Packet authority_{};ipc::Envelope command_{};w::Attempt attempt_{};
  w::Birth self_{},supervisor_{};
  w::Frame hello_{},ready_{},stop_{};
  c::HeldExecutable image_;
  c::PageView commands_,receipts_;
  std::array<w::Handle,control_handles> inherit_{};
  w::Handle process_,thread_,begin_,ready_event_,patch_,patch_done_,stop_event_,terminal_event_;
  std::thread relay_;
  Report report_{};
};
} // namespace flitzfs::detail::h10_c4c::ctl

namespace flitzfs::detail::h10_c4c {
class MountedSupervisor final {
 public:
  static int run(int argc,wchar_t** argv,ctl::SupervisorGate* controller_gate);
};
} // namespace flitzfs::detail::h10_c4c
