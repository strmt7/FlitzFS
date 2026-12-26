#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
// C1 private app/controller-to-resident-supervisor transport. Exactly one
// outer fixture, one held supervisor, one existing B2 held worker. No named
// rendezvous, arbitrary commands, user files, or authentication claim.
#include "h10_transfer_stage_b2_backing.hpp"
#include "windows/fixed_carrier_controller_observer.hpp"
#include <charconv>
#include <thread>
#include <string_view>
namespace flitzfs::detail::h10_c1 {
namespace a=h10_a;
namespace b=h10_b2;
namespace w=worker_transport;
namespace fs=std::filesystem;
using Channel=FixedCarrierControllerChannel;
using Stage=Channel::Stage;
constexpr std::wstring_view supervisor_role=L"--h10-stage-c1-supervisor";
constexpr DWORD control_ms=3*b::stage_ms;
constexpr unsigned control_handles=9,control_denials=9;
struct Inputs {
  std::array<std::wstring,6> args; // exact stage, volume, disk, partition, length, guest
  std::wstring volume,seed_hex;
};
inline std::optional<Digest> hash_authority(const Inputs& in)noexcept {
  w::Sha256 sha;
  constexpr std::string_view domain="FlitzFS H10 C1 controller authority v1";
  if(!sha.start()||!h10_b1::sha_add(sha,std::as_bytes(std::span(domain.data(),domain.size()))))return {};
  const auto add=[&](std::wstring_view v) {
    if(v.empty()||v.size()>1024)return false;
    std::array<std::byte,4> count{};
    const auto n=static_cast<std::uint32_t>(v.size());
    for(unsigned i=0;i<4;++i)count[i]=std::byte((n>>(8U*i))&255U);
    std::array<std::byte,2048> bytes{};
    for(std::size_t i=0;i<v.size();++i){
      const auto ch=static_cast<std::uint32_t>(v[i]);
      if(ch<L' '||ch==L'"'||ch>65535)return false;
      bytes[2*i]=std::byte(ch&255U);bytes[2*i+1]=std::byte(ch>>8U);
    }
    return h10_b1::sha_add(sha,count)&&h10_b1::sha_add(sha,std::span<const std::byte>(bytes).first(2*v.size()));
  };
  for(const auto& arg:in.args)if(!add(arg))return {};
  if(!add(in.volume)||!add(in.seed_hex)||!add(L"R:\\"))return {};
  Digest result{};return sha.finish(result)&&w::nonzero(result)?std::optional<Digest>{result}:std::nullopt;
}
inline bool append_arg(std::wstring& command,std::wstring_view v) {
  // Exact Windows CRT quoting for a nonempty string without embedded quote;
  // double only trailing backslashes before the closing double quote.
  if(v.empty()||v.size()>1024||std::ranges::any_of(v,[](wchar_t ch){return ch<L' '||ch==L'"';}))return false;
  std::size_t trailing=0;
  while(trailing<v.size()&&v[v.size()-1-trailing]==L'\\')++trailing;
  if(command.size()>8192-v.size()-trailing-3)return false;
  if(!command.empty())command.push_back(L' ');
  command.push_back(L'"');command.append(v);command.append(trailing,L'\\');command.push_back(L'"');
  return true;
}
inline bool live(HANDLE h,w::Birth expected)noexcept {
  return w::wait_exact(h,0,WAIT_TIMEOUT)&&w::process_birth(h)==std::optional<w::Birth>{expected};
}
inline bool wait_live(HANDLE event,HANDLE peer,w::Birth birth,DWORD maximum)noexcept {
  if(!maximum||!live(peer,birth))return false;
  const std::array handles{event,peer};
  return WaitForMultipleObjects(static_cast<DWORD>(handles.size()),handles.data(),FALSE,maximum)==WAIT_OBJECT_0&&live(peer,birth);
}
inline bool unexecuted_mapping_denial(HANDLE h,DWORD access)noexcept {
  SetLastError(ERROR_SUCCESS);
  auto* view=MapViewOfFile(h,access,0,0,w::section_bytes);
  if(!view)return GetLastError()==ERROR_ACCESS_DENIED;
  (void)UnmapViewOfFile(view);return false;
}
inline bool signal_denial(HANDLE h)noexcept {
  SetLastError(ERROR_SUCCESS);
  return !SetEvent(h)&&GetLastError()==ERROR_ACCESS_DENIED;
}
inline bool wait_denial(HANDLE h)noexcept {
  SetLastError(ERROR_SUCCESS);
  return WaitForSingleObject(h,0)==WAIT_FAILED&&GetLastError()==ERROR_ACCESS_DENIED;
}
inline bool directed_rights(const std::array<w::Handle,control_handles>& h)noexcept {
  // Three map plus six event refusals on the same restricted inherited
  // objects, before supervisor launch. No executable section or code.
  if(!unexecuted_mapping_denial(h[0].get(),FILE_MAP_WRITE)||
     !unexecuted_mapping_denial(h[0].get(),FILE_MAP_READ|FILE_MAP_EXECUTE)||
     !unexecuted_mapping_denial(h[1].get(),FILE_MAP_WRITE|FILE_MAP_EXECUTE))return false;
  for(unsigned i:{2u,4u,6u})if(!signal_denial(h[i].get()))return false;
  for(unsigned i:{3u,5u,7u})if(!wait_denial(h[i].get()))return false;
  return true;
}
using Side=std::array<std::byte,3840>;
constexpr std::size_t report_at=48,report_cap=3000;
constexpr std::array<unsigned char,8> side_magic{'F','L','T','Z','C','1','R','1'};
constexpr std::string_view prefix="FLITZ_H10_STAGE_B2 ";
constexpr std::array<std::string_view,70> report_keys={
    "state", "synthetic_only", "seed_retained", "seed_bytes", "seed_read_calls", "seed_read_bytes",
    "inherited", "share_conflict", "provider_alias_refusal", "trace_rights_denials", "natural_worker_exit", "local_drive",
    "drive_type", "exact_volume", "exact_guest", "parent_reads", "patch_at", "patch_bytes",
    "parent_write_calls", "parent_flush", "letter_removed", "independent_r_absence", "native_retired", "provider_retired",
    "carrier_closed", "bridge_parent_closed", "known_backing_closes", "observed_checkpoint", "independent_cold", "trace_rows",
    "audit_rows", "ready_rows", "stop_rows", "nonempty_writes", "sequence_delta", "generation_delta",
    "named_before", "named_after", "named_final", "lower_before", "lower_after", "lower_final",
    "cleanup", "close", "union_intervals", "changed_bytes", "init_raw_bytes", "final_raw_bytes",
    "cold_read_calls", "cold_read_bytes", "cold_native_reads", "cold_pieces", "free_export", "export_writes",
    "export_native_writes", "export_pieces", "export_guest_reads", "export_readonly_attach_retired", "trace_sha256", "seed_sha256",
    "final_raw_blake3", "final_logical_blake3", "export_sha256", "guest_sha256", "backing_delete", "provider",
    "mount", "product", "physical", "retail"
  };
constexpr std::array<std::string_view,70> report_fixed={
    "PASS", "YES", "YES", "67109376", "390", "402656256",
    "9", "1", "1", "3", "0", "R",
    "FIXED", "YES", "YES", "36", "65520", "4096",
    "1", "1", "YES", "YES", "YES", "YES",
    "YES", "YES", "4", "EXACT", "YES", "",
    "", "", "", "", "", "",
    "", "", "", "", "", "",
    "", "", "", "", "", "",
    "", "", "", "65", "YES", "65",
    "1025", "65", "18", "YES", "", "",
    "", "", "", "192ec98fe8e76f0e128709bbc7c3241db4b8c8af8a01c5a6dbd8e93c7241d350", "NO", "STOCK_DOKAN",
    "LOCAL", "NO", "UNASSESSED", "UNASSESSED"
  };
static_assert(report_at+report_cap<Side{}.size());
static_assert(a::side_at+Side{}.size()==w::section_bytes);
inline bool digest_text(std::string_view s)noexcept {
  return s.size()==64&&std::ranges::all_of(s,[](char x){
    return (x>='0'&&x<='9')||(x>='a'&&x<='f');})&&
    std::ranges::any_of(s,[](char x){return x!='0';});
}
inline bool report_valid(std::string_view line,std::wstring_view seed)noexcept {
  if(line.size()>report_cap||!line.starts_with(prefix)||!line.ends_with('\n')||
     seed.size()!=64)return false;
  line.remove_prefix(prefix.size());line.remove_suffix(1);
  std::array<std::string_view,70> values{};
  for(std::size_t i=0;i<values.size();++i){
    const auto at=line.find(' ');
    if((i+1==values.size())!=(at==line.npos))return false;
    const auto field=line.substr(0,at);
    const auto e=field.find('=');
    if(e==field.npos||field.substr(0,e)!=report_keys[i])return false;
    const auto value=field.substr(e+1);
    if(value.empty()||!std::ranges::all_of(value,[](char x){
        return (x>='a'&&x<='z')||(x>='A'&&x<='Z')||(x>='0'&&x<='9')||x=='_';}))return false;
    if(!report_fixed[i].empty()&&value!=report_fixed[i])return false;
    values[i]=value;
    if(at!=line.npos)line.remove_prefix(at+1);
  }
  for(unsigned i=58;i<=63;++i)if(!digest_text(values[i]))return false;
  for(std::size_t i=0;i<seed.size();++i)if(static_cast<unsigned char>(values[59][i])!=static_cast<unsigned>(seed[i]))return false;
  std::array<std::uint64_t,22> nums{};
  for(unsigned i=29;i<=50;++i){
    const auto v=values[i];
    if(v.size()>10||(v.size()>1&&v.front()=='0')||
       !std::ranges::all_of(v,[](char x){return x>='0'&&x<='9';}))return false;
    auto& n=nums[i-29];
    const auto result=std::from_chars(v.data(),v.data()+v.size(),n);
    if(result.ec!=std::errc{}||result.ptr!=v.data()+v.size())return false;
  }
  const auto n=[&](unsigned i){return nums[i-29];};
  return n(29)>0&&n(29)<=8192&&n(30)>0&&n(30)<=256&&n(31)<n(32)&&n(32)<=n(29)&&
    n(33)>0&&n(33)<=n(29)&&n(34)==n(33)&&n(35)==2*n(33)&&
    n(36)<n(37)&&n(37)<=n(38)&&n(39)<n(40)&&n(40)<=n(41)&&
    n(42)>0&&n(42)==n(43)&&n(43)<=n(30)&&n(44)>0&&n(44)<=n(33)&&
    n(45)>0&&n(45)<=67108864&&n(46)>0&&n(46)<=128ULL*1024*1024&&
    n(47)>0&&n(47)<=128ULL*1024*1024&&n(48)>0&&n(48)<=65536&&
    n(49)>=n(47)&&n(49)<=768ULL*1024*1024&&n(50)>0&&n(50)<=65536;
}
inline void put32(Side& side,std::size_t at,std::uint32_t v)noexcept {
  for(unsigned i=0;i<4;++i)side[at+i]=std::byte((v>>(i*8U))&255U);
}
inline std::uint32_t get32(const Side& side,std::size_t at)noexcept {
  std::uint32_t v=0;
  for(unsigned i=0;i<4;++i)v|=std::to_integer<std::uint32_t>(side[at+i])<<(i*8U);
  return v;
}
inline std::optional<Side> encode_report(std::string_view line,const Digest& authority,
                                        std::wstring_view seed)noexcept {
  if(!w::nonzero(authority)||!report_valid(line,seed))return {};
  Side side{};
  for(std::size_t i=0;i<side_magic.size();++i)side[i]=std::byte(side_magic[i]);
  put32(side,8,1);put32(side,12,static_cast<std::uint32_t>(line.size()));
  std::ranges::copy(authority,side.begin()+16);
  for(std::size_t i=0;i<line.size();++i)side[report_at+i]=std::byte(static_cast<unsigned char>(line[i]));
  return side;
}
inline std::optional<std::string> decode_report(const Side& side,const Digest& authority,
                                               std::wstring_view seed) {
  const auto n=get32(side,12);
  if(!n||n>report_cap||get32(side,8)!=1)return {};
  std::string line(n,'\0');
  for(std::size_t i=0;i<n;++i)line[i]=static_cast<char>(std::to_integer<unsigned char>(side[report_at+i]));
  const auto canonical=encode_report(line,authority,seed);
  if(!canonical||*canonical!=side)return {};
  return line;
}
inline std::optional<Digest> terminal_payload(const Side& side,const Digest& authority)noexcept {
  w::Sha256 sha;Digest digest{};
  constexpr std::string_view domain="FlitzFS H10 C1 supervisor terminal v1";
  if(!w::nonzero(authority)||!sha.start()||!h10_b1::sha_add(sha,std::as_bytes(std::span(domain.data(),domain.size())))||
     !h10_b1::sha_add(sha,authority)||!h10_b1::sha_add(sha,side)||!sha.finish(digest)||!w::nonzero(digest))return {};
  return digest;
}
class SupervisorGate final {
 public:
  SupervisorGate()=default;
  SupervisorGate(const SupervisorGate&)=delete;
  SupervisorGate& operator=(const SupervisorGate&)=delete;
  bool admit(const Inputs& inputs,std::span<wchar_t* const> encoded){
    if(entered_||encoded.size()!=control_handles)return false;
    entered_=true;inputs_=inputs;
    const auto digest=hash_authority(inputs_);
    if(!digest)return false;
    authority_=*digest;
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
       !live(ipc_[8].get(),*outer)||!commands_.map(ipc_[0].get(),FILE_MAP_READ)||
       !receipts_.map(ipc_[1].get(),FILE_MAP_WRITE)||w::nonzero(receipts_.snapshot())||!ipc_[0].close()||!ipc_[1].close()||
       !deadline_.live())return false;
    self_=*self;outer_=*outer;
    if(!wait_live(ipc_[2].get(),ipc_[8].get(),outer_,deadline_.left())||
       !deadline_.live()||!w::wait_exact(ipc_[4].get(),0,WAIT_TIMEOUT)||
       !w::wait_exact(ipc_[6].get(),0,WAIT_TIMEOUT))return false;
    const auto page=commands_.snapshot();
    const auto first=a::bytes_at<w::frame_bytes>(page,0);
    attempt_=w::frame_attempt(first);
    hello_=w::frame(w::Kind::hello,attempt_,outer_,authority_);
    ready_=w::frame(w::Kind::ready,attempt_,self_,authority_);
    stop_=w::frame(w::Kind::stop,attempt_,outer_,authority_);
    if(!w::nonzero(attempt_)||!w::exact(first,w::Kind::hello,attempt_,outer_,authority_)||
       !w::page_exact(page,hello_,w::Frame{})||!image_.repeat()||
       !live(ipc_[8].get(),outer_)||!deadline_.live())return false;
    state_=1;return true;
  }
  bool ready_for_patch(std::wstring_view volume,const b::Deadline& lifecycle)noexcept {
    if(state_!=1)return false;
    state_=7; // sticky unknown until complete exact phase
    if(volume!=inputs_.volume||!b::fixed_letter(volume)||
       !live(ipc_[8].get(),outer_)||!deadline_.live()||!lifecycle.live()||
       !w::wait_exact(ipc_[4].get(),0,WAIT_TIMEOUT)||!w::wait_exact(ipc_[6].get(),0,WAIT_TIMEOUT)||
       !w::page_exact(commands_.snapshot(),hello_,w::Frame{})||w::nonzero(receipts_.snapshot())||
       !receipts_.publish(0,ready_)||!SetEvent(ipc_[3].get()))return false;
    if(!wait_live(ipc_[4].get(),ipc_[8].get(),outer_,(std::min)(lifecycle.left(),deadline_.left()))||
       !deadline_.live()||!lifecycle.live()||!w::wait_exact(ipc_[6].get(),0,WAIT_TIMEOUT)||
       !w::page_exact(commands_.snapshot(),hello_,w::Frame{}))return false;
    state_=3;return true;
  }
  // Called only after the existing B2 supervisor has independently completed
  // its exact named guest patch/flush/read and known guest close.
  bool patched_wait_stop(const b::Deadline& lifecycle)noexcept {
    if(state_!=3)return false;
    state_=7;
    if(!deadline_.live()||!lifecycle.live()||!live(ipc_[8].get(),outer_)||
       !w::wait_exact(ipc_[6].get(),0,WAIT_TIMEOUT)||
       !w::page_exact(commands_.snapshot(),hello_,w::Frame{})||
       !w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||!SetEvent(ipc_[5].get()))return false;
    if(!wait_live(ipc_[6].get(),ipc_[8].get(),outer_,(std::min)(lifecycle.left(),deadline_.left()))||
       !deadline_.live()||!lifecycle.live()||!w::page_exact(commands_.snapshot(),hello_,stop_))return false;
    state_=5;return true;
  }
  bool complete(std::string_view report)noexcept {
    // All B2 worker/native/provider/backing/source/cold/export proof is
    // complete before this call. Parent accepts only after our natural zero.
    if(state_!=5)return false;
    state_=7;
    if(!deadline_.live()||!live(ipc_[8].get(),outer_)||
       !w::page_exact(commands_.snapshot(),hello_,stop_)||
       !w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||!image_.repeat())return false;
    const auto side=encode_report(report,authority_,inputs_.seed_hex);
    if(!side)return false;
    const auto payload=terminal_payload(*side,authority_);
    if(!payload)return false;
    const auto terminal=w::frame(w::Kind::terminal,attempt_,self_,*payload);
    if(!receipts_.side(*side)||!receipts_.publish(1,terminal)||!SetEvent(ipc_[7].get())||
       !deadline_.live()||!commands_.close()||!receipts_.close())return false;
    for(std::size_t i=2;i<ipc_.size();++i)if(!ipc_[i].close())return false;
    if(!image_.close())return false;
    state_=6;return true;
  }
 private:
  bool entered_=false;unsigned state_=0;
  Inputs inputs_;
  b::Deadline deadline_{control_ms};
  Digest authority_{};w::Attempt attempt_{};
  w::Birth self_{},outer_{};
  w::Frame hello_{},ready_{},stop_{};
  b::HeldExecutable image_;
  b::PageView commands_,receipts_;
  std::array<w::Handle,control_handles> ipc_{};
};
constexpr bool relay_gate(bool entered,bool prepared,bool started,bool joinable,
                          bool process_valid,bool port_valid,bool time_live)noexcept {
  return entered&&prepared&&!started&&!joinable&&process_valid&&port_valid&&time_live;
}
class ControllerSession final {
 public:
  explicit ControllerSession(std::shared_ptr<Channel> channel):
      channel_(std::move(channel)),port_(channel_?channel_->take_relay():nullptr){}
  ControllerSession(const ControllerSession&)=delete;
  ControllerSession& operator=(const ControllerSession&)=delete;
  // An admitted failed or running session is retained by its caller, not
  // destructed to infer retirement. Only known success joins/closes here.
  bool prepare(const Inputs& inputs){
    if(entered_||!port_)return false;
    entered_=true;inputs_=inputs;
    const auto digest=hash_authority(inputs_);
    const auto birth=w::process_birth(GetCurrentProcess());
    if(!digest||!birth||!w::exact_random(attempt_)||!image_.open()||!image_.repeat()||
       !b::section(commands_,inherit_[0],FILE_MAP_WRITE,FILE_MAP_READ)||
       !b::section(receipts_,inherit_[1],FILE_MAP_READ,FILE_MAP_WRITE))return false;
    authority_=*digest;self_=*birth;
    if(!w::make_event(begin_,inherit_[2],EVENT_MODIFY_STATE,SYNCHRONIZE)||
       !w::make_event(ready_event_,inherit_[3],SYNCHRONIZE,EVENT_MODIFY_STATE)||
       !w::make_event(patch_,inherit_[4],EVENT_MODIFY_STATE,SYNCHRONIZE)||
       !w::make_event(patch_done_,inherit_[5],SYNCHRONIZE,EVENT_MODIFY_STATE)||
       !w::make_event(stop_event_,inherit_[6],EVENT_MODIFY_STATE,SYNCHRONIZE)||
       !w::make_event(terminal_event_,inherit_[7],SYNCHRONIZE,EVENT_MODIFY_STATE))return false;
    inherit_[8]=w::duplicate(GetCurrentProcess(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,true);
    if(!inherit_[8].valid()||!directed_rights(inherit_))return false;
    std::array<HANDLE,control_handles> handles{};
    for(std::size_t i=0;i<handles.size();++i)handles[i]=inherit_[i].get();
    b::Attributes9 attributes;
    if(!attributes.create(handles)||!image_.repeat()||!deadline_.live())return false;
    std::wstring command;
    if(!append_arg(command,image_.path().native())||!append_arg(command,supervisor_role))return false;
    for(const auto& arg:inputs_.args)if(!append_arg(command,arg))return false;
    for(auto h:handles)if(!append_arg(command,std::to_wstring(reinterpret_cast<std::uintptr_t>(h))))return false;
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
       !thread_.close()||!live(process_.get(),*peer)||!image_.child_image(process_.get()))return false;
    supervisor_=*peer;
    auto restricted=w::duplicate(process_.get(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,false);
    if(!restricted.valid()||w::process_birth(restricted.get())!=peer||!process_.close())return false;
    process_=std::move(restricted);
    for(auto& h:inherit_)if(!h.close())return false;
    if(!image_.repeat()||!live(process_.get(),supervisor_)||!deadline_.live())return false;
    hello_=w::frame(w::Kind::hello,attempt_,self_,authority_);
    ready_=w::frame(w::Kind::ready,attempt_,supervisor_,authority_);
    stop_=w::frame(w::Kind::stop,attempt_,self_,authority_);
    prepared_=true;return true;
  }
  bool start_relay(){
    if(!relay_gate(entered_,prepared_,relay_started_,relay_.joinable(),process_.valid(),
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
    port_.reset();return true;
  }
  const std::string& report()const noexcept{return report_;}
  std::optional<DWORD> observed_exit()const noexcept {
    if(!exit_known_.load(std::memory_order_acquire))return {};
    return exit_code_.load(std::memory_order_relaxed);
  }
 private:
  bool run(){
    if(!wait_live(port_->begin_event(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),w::Frame{},w::Frame{})||
       !w::wait_exact(ready_event_.get(),0,WAIT_TIMEOUT)||!w::wait_exact(patch_done_.get(),0,WAIT_TIMEOUT)||
       !w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !commands_.publish(0,hello_)||!SetEvent(begin_.get())||
       !wait_live(ready_event_.get(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(patch_done_.get(),0,WAIT_TIMEOUT)||!w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !image_.repeat()||!live(process_.get(),supervisor_)||!b::fixed_letter(inputs_.volume)||
       !port_->advance(Stage::starting,Stage::attached))return false;
    if(!wait_live(port_->patch_event(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(patch_done_.get(),0,WAIT_TIMEOUT)||!w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !SetEvent(patch_.get())||!wait_live(patch_done_.get(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||!b::fixed_letter(inputs_.volume)||
       !port_->advance(Stage::attached,Stage::patch_complete))return false;
    if(!wait_live(port_->stop_event(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !port_->advance(Stage::patch_complete,Stage::retiring)||
       !wait_live(port_->retire_ack_event(),process_.get(),supervisor_,deadline_.left())||
       !deadline_.live()||!w::page_exact(receipts_.snapshot(),ready_,w::Frame{})||
       !w::wait_exact(terminal_event_.get(),0,WAIT_TIMEOUT)||
       !commands_.publish(1,stop_)||!SetEvent(stop_event_.get())||
       !w::wait_exact(process_.get(),deadline_.left(),WAIT_OBJECT_0)||!deadline_.live())return false;
    DWORD code=0;
    if(!w::exited_birth(process_.get(),supervisor_,code)||code||
       !w::wait_exact(terminal_event_.get(),0,WAIT_OBJECT_0)||!b::fixed_letter_absent())return false;
    const auto page=receipts_.snapshot(),repeat=receipts_.snapshot();
    const auto side=a::bytes_at<Side{}.size()>(page,a::side_at);
    const auto payload=terminal_payload(side,authority_);
    const auto report=decode_report(side,authority_,inputs_.seed_hex);
    if(page!=repeat||!payload||!report||!a::page_exact(page,ready_,
         w::frame(w::Kind::terminal,attempt_,supervisor_,*payload),side)||
       !image_.repeat()||!deadline_.live())return false;
    report_=*report;
    if(!commands_.close()||!receipts_.close()||!begin_.close()||!ready_event_.close()||
       !patch_.close()||!patch_done_.close()||!stop_event_.close()||!terminal_event_.close()||
       !process_.close()||!image_.close()||!deadline_.live())return false;
    return port_->advance(Stage::retiring,Stage::retired);
  }
  std::shared_ptr<Channel> channel_;
  std::unique_ptr<Channel::RelayPort> port_;
  Inputs inputs_;
  bool entered_=false,prepared_=false,relay_started_=false,retired_=false;
  std::atomic<bool> exit_known_{};
  std::atomic<DWORD> exit_code_{};
  b::Deadline deadline_{control_ms};
  Digest authority_{};w::Attempt attempt_{};
  w::Birth self_{},supervisor_{};
  w::Frame hello_{},ready_{},stop_{};
  b::HeldExecutable image_;
  b::PageView commands_,receipts_;
  std::array<w::Handle,control_handles> inherit_{};
  w::Handle process_,thread_,begin_,ready_event_,patch_,patch_done_,stop_event_,terminal_event_;
  std::thread relay_;
  std::string report_;
};
} // namespace flitzfs::detail::h10_c1
