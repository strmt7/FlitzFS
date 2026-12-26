// Original private synthetic Stage A fixture. No provider/driver/mount,
// product GUI, user file or persistent worker integration.
#include "h10_transfer_stage_a.hpp"
#include <iostream>
namespace {
using namespace flitzfs::detail;
namespace a=h10_a;
namespace w=worker_transport;
namespace fs=std::filesystem;
constexpr int hold=78;
constexpr std::wstring_view parent_role=L"--h10-stage-a";
constexpr std::wstring_view child_role=L"--h10-stage-a-child";
constexpr std::wstring_view pure_role=L"--h10-stage-a-controls";
const char* parent_phase="host";
bool host(){
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"ARM64";
#elif defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"X64";
#else
#error Stage A requires native Windows x64 or ARM64, not ARM64EC
#endif
  const auto head=a::environment(L"FLITZ_EXPECTED_HEAD");
  const auto equal=[](const wchar_t* name,std::wstring_view value){
    const auto actual=a::environment(name);return actual&&*actual==value;
  };
  return head&&head->size()==40&&std::ranges::all_of(*head,[](wchar_t c){
      return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f');})&&
    equal(L"GITHUB_ACTIONS",L"true")&&equal(L"GITHUB_REPOSITORY",L"strmt7/FlitzFS")&&
    equal(L"GITHUB_REF",L"refs/heads/main")&&equal(L"GITHUB_EVENT_NAME",L"push")&&
    equal(L"GITHUB_ACTOR",L"strmt7")&&equal(L"GITHUB_TRIGGERING_ACTOR",L"strmt7")&&
    equal(L"GITHUB_SHA",*head)&&equal(L"GITHUB_WORKFLOW_SHA",*head)&&
    equal(L"GITHUB_WORKFLOW_REF",L"strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-transfer-stage-a.yml@refs/heads/main")&&
    equal(L"GITHUB_RUN_ATTEMPT",L"1")&&equal(L"RUNNER_ENVIRONMENT",L"github-hosted")&&
    equal(L"RUNNER_OS",L"Windows")&&equal(L"RUNNER_ARCH",arch)&&
    equal(L"FLITZ_PUBLIC_REPO",L"false")&&sizeof(void*)==8;
}
bool fixed_paths(const a::Admission& admission,const fs::path& root) {
  const auto expected=root/(L"flitz-h10-transfer-"+a::hex_attempt(admission.attempt));
  const auto backing=expected/L"backing.bin";
  return a::ordinary_local(root)&&a::ordinary_local(expected)&&a::ordinary_local(backing)&&
    a::ordinal(expected.native(),admission.stage_path)&&a::ordinal(backing.native(),admission.backing_path);
}
bool authority_matches(const a::Admission& admitted,const a::Identity& parent,const a::Stamp& backing,
                       const Digest& digest)noexcept {
  return admitted.parent==parent&&admitted.backing==backing&&admitted.initial==digest;
}
bool peer_live(HANDLE h,w::Birth expected)noexcept {
  return w::wait_exact(h,0,WAIT_TIMEOUT)&&w::process_birth(h)==std::optional<w::Birth>{expected};
}
bool known_terminal(bool event,bool exact_exit,DWORD code)noexcept {
  return event&&exact_exit&&code==0;
}
std::string digest_hex(const Digest& digest) {
  constexpr std::string_view hex="0123456789abcdef";
  std::string s;
  for(auto b:digest){const auto v=std::to_integer<unsigned>(b);s+=hex[v>>4U];s+=hex[v&15U];}
  return s;
}
int child(int argc,wchar_t** argv) {
  if(argc!=10||std::wstring_view(argv[1])!=child_role||!host())return hold;
  a::Deadline d;
  std::array<HANDLE,8> raw{};
  for(std::size_t i=0;i<raw.size();++i){
    const auto h=w::parse_handle(argv[2+i]);
    if(!h||!w::flag_exact(*h,true))return hold;
    raw[i]=*h;
  }
  if(!a::inherited_shape(raw))return hold;
  std::array<w::Handle,7> ipc{};
  for(std::size_t i=0;i<ipc.size();++i){
    ipc[i]=w::Handle(raw[i]);
    if(!SetHandleInformation(raw[i],HANDLE_FLAG_INHERIT,0)||!w::flag_exact(raw[i],false))return hold;
  }
  a::HeldExecutable image;
  a::PageView commands,receipts;
  const auto supervisor=w::process_birth(ipc[6].get()),worker=w::process_birth(GetCurrentProcess());
  if(!supervisor||!worker||*supervisor==*worker||!image.open()||!image.child_image(ipc[6].get())||
     !peer_live(ipc[6].get(),*supervisor)||
     !commands.map(ipc[0].get(),FILE_MAP_READ)||!receipts.map(ipc[1].get(),FILE_MAP_WRITE)||
     w::nonzero(receipts.snapshot())||!d.live()||
     !w::wait_exact(ipc[2].get(),d.left(),WAIT_OBJECT_0)||!d.live()||
     !peer_live(ipc[6].get(),*supervisor))return hold;
  const auto commands_first=commands.snapshot();
  const auto authority=a::bytes_at<a::authority_bytes>(commands_first,a::side_at);
  const auto admitted=a::decode(authority);
  if(!admitted||admitted->supervisor!=*supervisor||
     !a::page_exact(commands_first,a::hello_frame(*admitted,authority),w::Frame{},authority))return hold;
  const auto temp=a::environment(L"RUNNER_TEMP");
  if(!temp||!fixed_paths(*admitted,fs::path(*temp)))return hold;
  a::Directory stage;
  a::Backing backing;
  a::Stamp pre{};
  Digest initial{},expected_initial{},expected_final{};
  if(!stage.open(fs::path(admitted->stage_path))||stage.id()!=admitted->parent||!stage.repeat()||
     !backing.adopt(raw[7],fs::path(admitted->backing_path))||
     !backing.stamp(pre)||pre!=admitted->backing||
     !a::complete_raw(backing,false,pre,initial,d)||
     !a::expected_digest(false,expected_initial)||!a::expected_digest(true,expected_final)||
     initial!=expected_initial||!authority_matches(*admitted,stage.id(),pre,initial)||
     !stage.repeat()||!peer_live(ipc[6].get(),*supervisor)||!d.live())return hold;
  const auto ready=a::ready_frame(*admitted,authority,*worker);
  if(!receipts.publish(0,ready)||!SetEvent(ipc[3].get())||
     !d.live()||!w::wait_exact(ipc[4].get(),d.left(),WAIT_OBJECT_0)||!d.live()||
     !peer_live(ipc[6].get(),*supervisor))return hold;
  if(!a::page_exact(commands.snapshot(),a::hello_frame(*admitted,authority),
                    a::stop_frame(*admitted,authority),authority)||
     !stage.repeat()||!backing.stamp(pre)||pre!=admitted->backing||!d.live())return hold;
  // This is the one authored mutation of the fixture, not a filesystem
  // checkpoint or mount. The parent cannot independently open a writer.
  a::Stamp final_stamp{};Digest final{};
  if(!a::changed_bytes(backing,d)||!backing.stamp(final_stamp)||
     !a::same_file(pre,final_stamp)||!a::complete_raw(backing,true,final_stamp,final,d)||
     final!=expected_final||!stage.repeat()||!image.repeat()||!d.live()||
     !peer_live(ipc[6].get(),*supervisor))return hold;
  const auto counts=backing.counts();
  if(counts.read!=6||counts.write!=1||counts.flush!=1||
     !backing.close()||!backing.closed()||!stage.close())return hold;
  // Receipt time fields describe the exact pre-close stamp. Windows may
  // finalize write/change timestamps when the last write handle closes;
  // the supervisor independently captures its new cold file-object stamp.
  const auto response=a::response(*admitted,authority,*worker,final_stamp,final,counts);
  if(!receipts.side(response)||!receipts.publish(1,a::terminal_frame(*admitted,response,*worker))||
     !SetEvent(ipc[5].get())||!d.live())return hold;
  if(!commands.close()||!receipts.close())return hold;
  for(auto& h:ipc)if(!h.close())return hold;
  return image.close()?0:hold;
}
int parent() {
  if(!host())return hold;
  parent_phase="stage-admission";
  a::Deadline preparation;
  const auto temp=a::environment(L"RUNNER_TEMP");
  if(!temp)return hold;
  a::Directory root,stage;
  a::Backing backing;
  a::HeldExecutable image;
  w::Attempt attempt{};
  const auto self=w::process_birth(GetCurrentProcess());
  if(!self||!w::exact_random(attempt)||!root.open(fs::path(*temp))||!image.open())return hold;
  const auto path=root.path()/(L"flitz-h10-transfer-"+a::hex_attempt(attempt));
  const auto backing_path=path/L"backing.bin";
  if(!a::ordinary_local(path)||!a::ordinary_local(backing_path)||!root.repeat()||
     !a::absent(path)||!CreateDirectoryW(path.c_str(),nullptr)||!root.repeat()||
     !stage.open(path)||!stage.repeat()||!a::absent(backing_path)||
     !backing.create(backing_path)||!backing.competing_open_refused())return hold;
  parent_phase="initial-writer";
  std::array<unsigned char,1> no_writer{42};
  if(backing.write_at(0,no_writer,preparation)||backing.counts().write||
     !a::initial_bytes(backing,preparation))return hold;
  parent_phase="initial-independent-bytes";
  a::Stamp initial_stamp{};Digest initial{},model_initial{},model_final{};
  if(!backing.stamp(initial_stamp)||!a::valid_stamp(initial_stamp)||
     !a::complete_raw(backing,false,initial_stamp,initial,preparation)||
     !a::expected_digest(false,model_initial)||!a::expected_digest(true,model_final)||
     initial!=model_initial||initial==model_final||!stage.repeat()||!root.repeat()||
     !preparation.live())return hold;
  const a::Admission admitted{attempt,*self,initial_stamp,stage.id(),initial,backing_path.native(),path.native()};
  const auto authority=a::encode(admitted);
  if(!authority||!fixed_paths(admitted,root.path()))return hold;
  parent_phase="ipc-admission";
  a::PageView commands,receipts;
  std::array<w::Handle,7> inherited_ipc{};
  w::Handle begin,ready,stop,terminal;
  if(!a::section(commands,inherited_ipc[0],FILE_MAP_WRITE,FILE_MAP_READ)||
     !a::section(receipts,inherited_ipc[1],FILE_MAP_READ,FILE_MAP_WRITE)||
     !w::make_event(begin,inherited_ipc[2],EVENT_MODIFY_STATE,SYNCHRONIZE)||
     !w::make_event(ready,inherited_ipc[3],SYNCHRONIZE,EVENT_MODIFY_STATE)||
     !w::make_event(stop,inherited_ipc[4],EVENT_MODIFY_STATE,SYNCHRONIZE)||
     !w::make_event(terminal,inherited_ipc[5],SYNCHRONIZE,EVENT_MODIFY_STATE))return hold;
  inherited_ipc[6]=w::duplicate(GetCurrentProcess(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,true);
  parent_phase="exclusive-duplicate";
  a::ExplicitHandle inherited_backing,forbidden_successor;
  if(!inherited_ipc[6].valid()||!backing.duplicate_for_child(inherited_backing)||
     backing.duplicate_for_child(forbidden_successor))return hold;
  std::array<HANDLE,8> inherited{};
  for(std::size_t i=0;i<inherited_ipc.size();++i)inherited[i]=inherited_ipc[i].get();
  inherited[7]=inherited_backing.get();
  a::Attributes8 attributes;
  if(!attributes.create(inherited)||!image.repeat()||!preparation.live())return hold;
  auto args=L"\""+image.path().native()+L"\" "+std::wstring(child_role);
  for(auto h:inherited)args+=L" "+std::to_wstring(reinterpret_cast<std::uintptr_t>(h));
  if(args.size()>4096)return hold;
  STARTUPINFOEXW startup{};
  startup.StartupInfo.cb=static_cast<DWORD>(sizeof(startup));startup.lpAttributeList=attributes.get();
  PROCESS_INFORMATION process_info{};
  const auto image_parent=image.path().parent_path();
  // One dedicated controller thread, no unrelated process creation during
  // the exact inheritable-handle window. The eighth is a same-granted-access
  // duplicate of our exclusive file object, not a reopened path.
  parent_phase="exact-child-launch";
  a::Deadline transfer;
  if(!CreateProcessW(image.path().c_str(),args.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT,
                     nullptr,image_parent.c_str(),&startup.StartupInfo,&process_info))return hold;
  w::Handle process(process_info.hProcess),thread(process_info.hThread);
  if(!process.valid()||!thread.valid()||!thread.close())return hold;
  const auto worker=w::process_birth(process.get());
  if(!worker||worker->pid!=process_info.dwProcessId||*worker==*self||
     !peer_live(process.get(),*worker)||!image.child_image(process.get()))return hold;
  auto restricted=w::duplicate(process.get(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,false);
  if(!restricted.valid()||w::process_birth(restricted.get())!=worker||!process.close())return hold;
  process=std::move(restricted);
  for(auto& h:inherited_ipc)if(!h.close())return hold;
  // Every parent per-operation event/OVERLAPPED is already known retired.
  // Stop after first uncertain close; never publish HELLO if either local
  // backing handle did not have an individually known single close.
  parent_phase="parent-backing-retirement";
  if(!backing.close()||!backing.closed()||!inherited_backing.close()||
     inherited_backing.state()!=a::Ownership::closed||!stage.repeat()||!root.repeat()||
     !image.repeat()||!peer_live(process.get(),*worker)||!transfer.live())return hold;
  parent_phase="hello-ready";
  const auto hello=a::hello_frame(admitted,*authority);
  if(!commands.side(*authority)||!commands.publish(0,hello)||!SetEvent(begin.get())||
     !transfer.live()||!w::wait_exact(ready.get(),transfer.left(),WAIT_OBJECT_0)||
     !transfer.live()||!peer_live(process.get(),*worker)||
     !w::wait_exact(terminal.get(),0,WAIT_TIMEOUT)||
     // The authored child is waiting on STOP. This observation checks only
     // immutable READY and zero occupancy of every remaining byte; it does
     // not interpret or authorize an early terminal/response. The full
     // terminal receipt is inspected only after exact held natural exit.
     !a::page_exact(receipts.snapshot(),a::ready_frame(admitted,*authority,*worker),w::Frame{},a::Response{})||
     !peer_live(process.get(),*worker)||!w::wait_exact(terminal.get(),0,WAIT_TIMEOUT))return hold;
  parent_phase="stop-natural-exit";
  const auto stopped=a::stop_frame(admitted,*authority);
  if(!commands.publish(1,stopped)||!SetEvent(stop.get())||!transfer.live()||
     !w::wait_exact(process.get(),transfer.left(),WAIT_OBJECT_0)||!transfer.live())return hold;
  // A terminal event alone is not retirement. No response-sideband read
  // until the exact held process has signaled and exited naturally.
  DWORD exit=0;
  const bool event=w::wait_exact(terminal.get(),0,WAIT_OBJECT_0);
  const bool exited=w::exited_birth(process.get(),*worker,exit);
  if(!known_terminal(event,exited,exit))return hold;
  parent_phase="complete-terminal";
  const auto response_page=receipts.snapshot(),second=receipts.snapshot();
  const auto response=a::bytes_at<a::response_bytes>(response_page,a::side_at);
  a::Stamp preclose{};
  if(response_page!=second||!a::valid_response(response,admitted,*authority,*worker,model_final,preclose)||
     !a::page_exact(response_page,a::ready_frame(admitted,*authority,*worker),
       a::terminal_frame(admitted,response,*worker),response)||
     !a::page_exact(commands.snapshot(),hello,stopped,*authority)||
     !stage.repeat()||!root.repeat()||!image.repeat()||!transfer.live())return hold;
  // This is a new cold file object, not uninterrupted file-object continuity
  // across last close. The exact private parent remains held. Observe stable
  // cold metadata independently; do not require pre-close write/change time.
  parent_phase="independent-cold";
  a::Deadline cold_limit;
  a::Backing cold;
  a::Stamp cold_stamp{};Digest restored{};
  if(!cold.cold(backing_path)||!cold.stamp(cold_stamp)||!a::same_file(preclose,cold_stamp)||
     !a::complete_raw(cold,true,cold_stamp,restored,cold_limit)||restored!=model_final||
     cold.counts().read!=3||cold.counts().write||cold.counts().flush||
     !stage.repeat()||!root.repeat()||!cold.close()||!cold.closed()||
     !commands.close()||!receipts.close()||!begin.close()||!ready.close()||
     !stop.close()||!terminal.close()||!process.close()||!image.repeat()||!image.close()||
     !stage.close()||!root.close()||!cold_limit.live())return hold;
  parent_phase="complete";
  std::cout<<"FLITZ_H10_STAGE_A state=PASS synthetic_only=YES raw_bytes=131075 "
    "parent_reads=3 child_reads=6 cold_reads=3 parent_writes=3 child_writes=1 "
    "flushes=2 inherited=8 share_conflict=1 writer_refusals=4 duplicate_refusal=1 "
    "known_backing_closes=4 natural_worker_exit=0 independent_cold=YES "
    "raw_initial_sha256="<<digest_hex(initial)<<" raw_final_sha256="<<digest_hex(restored)<<
    " synthetic_backing_unlinked=NO provider=NO mount=NO checkpoint=UNASSESSED"<<std::endl;
  return 0;
}
int controls() {
  // Pure authored packet and predicate controls. No file, mapping, process
  // launch, provider, volume or physical data is used here.
  a::Admission admitted{};
  admitted.attempt[0]=std::byte{1};admitted.supervisor={5,11};
  admitted.backing.file.volume=7;admitted.backing.file.id[0]=std::byte{2};
  admitted.backing.extent=a::fixture_bytes;admitted.backing.creation=12;
  admitted.backing.write=13;admitted.backing.change=14;
  admitted.backing.attrs=FILE_ATTRIBUTE_NORMAL;admitted.backing.links=1;
  admitted.parent.volume=7;admitted.parent.id[0]=std::byte{3};
  admitted.initial[0]=std::byte{4};
  admitted.stage_path=L"C:\\synthetic\\stage";admitted.backing_path=admitted.stage_path+L"\\backing.bin";
  const auto encoded=a::encode(admitted);
  if(!encoded||!a::decode(*encoded)||!authority_matches(*a::decode(*encoded),admitted.parent,
      admitted.backing,admitted.initial))return hold;
  unsigned malformed=0;
  constexpr std::array<std::size_t,15> offsets{0,8,12,16,20,24,40,48,56,104,144,184,792,1000,2016};
  for(auto offset:offsets){
    auto changed=*encoded;changed[offset]^=std::byte{1};
    if(offset!=2016)a::copy_bytes(changed,2016,a::domain("FLTZ-H10-STAGE-A-AUTHORITY-v1",
      std::span<const std::byte>(changed).first(2016)));
    // Mutations of valid-looking scalar identities may re-encode. Require
    // either refusal or independent exact held authority mismatch.
    const auto got=a::decode(changed);
    if(got&&got->attempt==admitted.attempt&&got->supervisor==admitted.supervisor&&
       got->backing_path==admitted.backing_path&&got->stage_path==admitted.stage_path&&
       authority_matches(*got,admitted.parent,admitted.backing,admitted.initial))return hold;
    ++malformed;
  }
  unsigned mismatches=0;
  auto wrong=admitted;wrong.parent.id[0]^=std::byte{1};
  if(authority_matches(wrong,admitted.parent,admitted.backing,admitted.initial))return hold;
  ++mismatches;
  wrong=admitted;wrong.backing.file.id[0]^=std::byte{1};
  if(authority_matches(wrong,admitted.parent,admitted.backing,admitted.initial))return hold;
  ++mismatches;
  wrong=admitted;--wrong.backing.extent;
  if(authority_matches(wrong,admitted.parent,admitted.backing,admitted.initial))return hold;
  ++mismatches;
  wrong=admitted;wrong.initial[0]^=std::byte{1};
  if(authority_matches(wrong,admitted.parent,admitted.backing,admitted.initial))return hold;
  ++mismatches;
  const w::Birth worker{6,15};Digest final{};final[0]=std::byte{5};
  const auto reply=a::response(admitted,*encoded,worker,admitted.backing,final,{6,1,1});
  a::Stamp returned{};
  if(!a::valid_response(reply,admitted,*encoded,worker,final,returned)||returned!=admitted.backing)return hold;
  unsigned rejected_responses=0;
  for(auto offset:std::array<std::size_t,8>{0,20,24,40,80,144,208,224}){
    auto changed=reply;changed[offset]^=std::byte{1};
    if(offset!=224)a::copy_bytes(changed,224,a::domain("FLTZ-H10-STAGE-A-RESPONSE-v1",
      std::span<const std::byte>(changed).first(224)));
    if(a::valid_response(changed,admitted,*encoded,worker,final,returned))return hold;
    ++rejected_responses;
  }
  w::Page page{};const auto first=a::hello_frame(admitted,*encoded),last=a::stop_frame(admitted,*encoded);
  a::copy_bytes(page,0,first);a::copy_bytes(page,w::frame_bytes,last);a::copy_bytes(page,a::side_at,*encoded);
  if(!a::page_exact(page,first,last,*encoded))return hold;
  unsigned rejected_pages=0;
  for(auto offset:std::array<std::size_t,4>{0,w::frame_bytes,a::side_at,w::section_bytes-1}){
    auto changed=page;changed[offset]^=std::byte{1};
    if(a::page_exact(changed,first,last,*encoded))return hold;
  ++rejected_pages;
  }
  w::Page ready_page{};
  const auto ready=a::ready_frame(admitted,*encoded,worker);
  a::copy_bytes(ready_page,0,ready);
  if(!a::page_exact(ready_page,ready,w::Frame{},a::Response{}))return hold;
  unsigned rejected_early_occupancy=0;
  for(auto offset:std::array<std::size_t,3>{w::frame_bytes,a::side_at,w::section_bytes-1}){
    auto changed=ready_page;changed[offset]=std::byte{1};
    if(a::page_exact(changed,ready,w::Frame{},a::Response{}))return hold;
    ++rejected_early_occupancy;
  }
  unsigned rejected_terminal=0;
  for(unsigned mask=0;mask<8;++mask){
    const bool success=known_terminal((mask&1)!=0,(mask&2)!=0,(mask&4)?0U:78U);
    if(success!=(mask==7))return hold;
    if(!success)++rejected_terminal;
  }
  std::array<HANDLE,8> handles{};
  for(std::size_t i=0;i<handles.size();++i)
    handles[i]=reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(i+1));
  if(!a::inherited_shape(handles))return hold;
  unsigned rejected_handles=0;
  if(a::inherited_shape(std::span<const HANDLE>(handles).first(7)))return hold;
  ++rejected_handles;
  std::array<HANDLE,9> excessive{};
  std::copy(handles.begin(),handles.end(),excessive.begin());
  excessive.back()=reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(9));
  if(a::inherited_shape(excessive))return hold;
  ++rejected_handles;
  for(HANDLE invalid:{handles[0],static_cast<HANDLE>(nullptr),INVALID_HANDLE_VALUE}){
    auto changed=handles;changed.back()=invalid;
    if(a::inherited_shape(changed))return hold;
    ++rejected_handles;
  }
  if(!w::nonzero(admitted.attempt)||malformed!=15||mismatches!=4||
     rejected_responses!=8||rejected_pages!=4||rejected_early_occupancy!=3||
     rejected_terminal!=7||rejected_handles!=5)return hold;
  std::cout<<"FLITZ_H10_STAGE_A_CONTROLS state=PASS authority=15 held_mismatch=4 response=8 "
    "page=4 ready_occupancy=3 terminal_model=7 inherited_shape=5 synthetic_only=YES native_io=NO"<<std::endl;
  return 0;
}
} // namespace
int wmain(int argc,wchar_t** argv) {
  try{
    if(argc==2&&std::wstring_view(argv[1])==pure_role)return controls();
    if(argc==2&&std::wstring_view(argv[1])==parent_role){
      int code=hold;
      try{code=parent();}catch(...){/* exact parent phase only; no recovery inference */}
      if(code!=0)std::cout<<"FLITZ_H10_STAGE_A state=HOLD phase="<<parent_phase<<
        " retirement=UNASSESSED provider=NO mount=NO"<<std::endl;
      return code;
    }
    if(argc==10&&std::wstring_view(argv[1])==child_role)return child(argc,argv);
  }catch(...){return hold;}
  return hold;
}
