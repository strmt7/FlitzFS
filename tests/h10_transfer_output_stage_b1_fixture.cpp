// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
// Original private hosted Stage B1. One actual maintained compressed
// backing and exact process ownership transfer; no stock VHD or provider,
// driver/service/install, app/default behavior, user storage or owner host.
#include "h10_transfer_output_stage_b1.hpp"
#include "windows/maintenance_backing.hpp"
#include <iostream>

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
namespace a=h10_a;
namespace b=h10_b1;
namespace w=worker_transport;
namespace fs=std::filesystem;
constexpr int hold=78;
constexpr std::wstring_view parent_role=L"--h10-stage-b1";
constexpr std::wstring_view child_role=L"--h10-stage-b1-child";
constexpr std::wstring_view controls_role=L"--h10-stage-b1-controls";
constexpr std::wstring_view negative_role=L"--h10-stage-b1-negative";
const char* parent_phase="host";
bool host(){
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"ARM64";
#elif defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
  constexpr auto arch=L"X64";
#else
#error Stage B1 requires native Windows x64 or ARM64, not ARM64EC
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
    equal(L"GITHUB_WORKFLOW_REF",L"strmt7/FlitzFS/.github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml@refs/heads/main")&&
    equal(L"GITHUB_RUN_ATTEMPT",L"1")&&equal(L"RUNNER_ENVIRONMENT",L"github-hosted")&&
    equal(L"RUNNER_OS",L"Windows")&&equal(L"RUNNER_ARCH",arch)&&
    equal(L"FLITZ_PUBLIC_REPO",L"false")&&sizeof(void*)==8;
}

bool fixed_paths(const b::Envelope& admission,const fs::path& root) {
  const auto stage=root/(L"flitz-h10-output-b1-"+a::hex_attempt(admission.attempt));
  const auto backing=stage/L"backing.bin";
  return a::ordinary_local(root)&&a::ordinary_local(stage)&&a::ordinary_local(backing)&&
      a::ordinal(stage.native(),admission.stage_path)&&a::ordinal(backing.native(),admission.backing_path);
}
bool live_peer(HANDLE h,w::Birth expected)noexcept {
  return w::wait_exact(h,0,WAIT_TIMEOUT)&&w::process_birth(h)==std::optional<w::Birth>{expected};
}
std::string hex(const Digest& digest){
  constexpr std::string_view chars="0123456789abcdef";
  std::string s;for(auto v:digest){const auto n=std::to_integer<unsigned>(v);s+=chars[n>>4U];s+=chars[n&15U];}
  return s;
}
bool same_receipt(const FixedCarrierReceipt& r,const TransferCheckpoint& wanted,std::uint32_t count)noexcept {
  const auto& a0=wanted.accepted;
  return r.inode==a0.inode&&r.sequence==a0.sequence&&r.generation==a0.generation&&
      r.checkpoint_generation==a0.generation-1&&r.transferred==count;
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
struct ChildOwner {
  FixedCarrierOutputTransfer output;
  std::unique_ptr<FixedFileCarrier> carrier;
  // No release of an uncertain carrier/session lease on failure. The
  // separately scoped synthetic process may end without a success receipt.
  ~ChildOwner(){if(carrier)(void)carrier.release();}
};
int child(int argc,wchar_t** argv) {
  if(argc!=10||std::wstring_view(argv[1])!=child_role||!host())return hold;
  b::Deadline deadline;
  std::array<HANDLE,8> handles{};
  for(std::size_t i=0;i<handles.size();++i){
    const auto parsed=w::parse_handle(argv[2+i]);
    if(!parsed||!w::flag_exact(*parsed,true))return hold;
    handles[i]=*parsed;
  }
  if(!a::inherited_shape(handles))return hold;
  std::array<w::Handle,7> ipc{};
  for(std::size_t i=0;i<ipc.size();++i){
    ipc[i]=w::Handle(handles[i]);
    if(!SetHandleInformation(handles[i],HANDLE_FLAG_INHERIT,0)||!w::flag_exact(handles[i],false))return hold;
  }
  b::HeldExecutable image;
  a::PageView commands,receipts;
  const auto supervisor=w::process_birth(ipc[6].get()),worker=w::process_birth(GetCurrentProcess());
  if(!supervisor||!worker||*supervisor==*worker||!image.open()||!image.child_image(ipc[6].get())||
      !live_peer(ipc[6].get(),*supervisor)||!commands.map(ipc[0].get(),FILE_MAP_READ)||
      !receipts.map(ipc[1].get(),FILE_MAP_WRITE)||w::nonzero(receipts.snapshot())||
      !deadline.live()||!w::wait_exact(ipc[2].get(),deadline.left(),WAIT_OBJECT_0)||!deadline.live()||
      !live_peer(ipc[6].get(),*supervisor))return hold;
  const auto command_page=commands.snapshot();
  const auto authority=a::bytes_at<sizeof(b::Packet)>(command_page,a::side_at);
  const auto admitted=b::decode(authority);
  if(!admitted||admitted->role!=b::Role::authority||admitted->peer!=*supervisor||
      !a::page_exact(command_page,b::hello(*admitted,authority),w::Frame{},authority))return hold;
  const auto temp=a::environment(L"RUNNER_TEMP");
  if(!temp||!fixed_paths(*admitted,fs::path(*temp)))return hold;
  a::Directory stage;
  ChildOwner ownership;
  const auto final=b::expected_final(admitted->seal.checkpoint);
  auto inherited=handles[7];
  if(!final||!stage.open(fs::path(admitted->stage_path))||
      !b::identity_match(stage.id(),admitted->seal.file.parent)||!stage.repeat()||
      !SetHandleInformation(inherited,HANDLE_FLAG_INHERIT,0)||!w::flag_exact(inherited,false)||
      !ownership.output.adopt(inherited,fs::path(admitted->backing_path),admitted->seal)||
      inherited!=INVALID_HANDLE_VALUE||ownership.output.state()!=TransferOutputState::active||
      !stage.repeat()||!image.repeat()||!live_peer(ipc[6].get(),*supervisor)||!deadline.live())return hold;
  const auto ready=b::ready(*admitted,authority,*worker);
  if(!receipts.publish(0,ready)||!SetEvent(ipc[3].get())||!deadline.live()||
      !w::wait_exact(ipc[4].get(),deadline.left(),WAIT_OBJECT_0)||!deadline.live()||
      !live_peer(ipc[6].get(),*supervisor)||
      !a::page_exact(commands.snapshot(),b::hello(*admitted,authority),b::stop(*admitted,authority),authority)||
      !stage.repeat())return hold;
  // One explicit carrier control owner, no provider or path reopen. The
  // authored cross-extent patch is the only logical mutation. Verify
  // arithmetic against the independent expected prior sequence/generation.
  auto provider=ownership.output.active_provider();
  if(!provider||ownership.output.active_provider())return hold;
  ownership.carrier=FixedFileCarrier::resume_retired_healthy(std::move(provider),
      FixedFileCarrier::seed_file_name,admitted->seal.checkpoint.accepted,b::limits);
  if(!ownership.carrier||ownership.carrier->fenced()||
      ownership.carrier->read(b::patch_at,static_cast<std::uint32_t>(b::patch.size()))!=
          std::vector<std::byte>(b::patch.size(),std::byte{}))return hold;
  const auto footer=ownership.carrier->read(b::data_bytes,512);
  if(!std::ranges::equal(footer,b::footer())||!deadline.live()||!stage.repeat())return hold;
  const auto written=ownership.carrier->write(b::patch_at,b::patch);
  if(!same_receipt(written,*final,static_cast<std::uint32_t>(b::patch.size()))||!deadline.live()||
      !std::ranges::equal(ownership.carrier->read(b::patch_at,static_cast<std::uint32_t>(b::patch.size())),b::patch))
    return hold;
  const auto flushed=ownership.carrier->flush();
  if(!same_receipt(flushed,*final,0)||!deadline.live()||ownership.carrier->fenced())return hold;
  const auto closed=ownership.carrier->close();
  if(closed!=flushed||ownership.carrier->fenced())return hold;
  ownership.carrier.reset(); // known explicit carrier lease retirement
  TransferOutputSeal sealed{};
  if(!deadline.live()||!stage.repeat()||!ownership.output.retire(*final,sealed)||
      ownership.output.state()!=TransferOutputState::retired||!sealed.backing_closed||!sealed.parent_closed||
      !stage.repeat()||!image.repeat()||!live_peer(ipc[6].get(),*supervisor)||!deadline.live()||
      !stage.close())return hold;
  const b::Envelope report{b::Role::terminal,admitted->attempt,*worker,sealed,b::digest(authority),
      admitted->backing_path,admitted->stage_path};
  const auto reply=b::encode(report);
  if(!reply||!b::final_matches(report,*admitted,authority,*worker,*final)||
      !receipts.side(*reply)||!receipts.publish(1,b::terminal(*admitted,*reply,*worker))||
      !SetEvent(ipc[5].get())||!deadline.live()||!commands.close()||!receipts.close())return hold;
  for(auto& h:ipc)if(!h.close())return hold;
  return image.close()?0:hold;
}
int parent() {
  if(!host())return hold;
  parent_phase="stage-admission";
  b::Deadline preparation;
  const auto temp=a::environment(L"RUNNER_TEMP");
  if(!temp)return hold;
  a::Directory root,stage;
  b::HeldExecutable image;
  w::Attempt attempt{};
  const auto self=w::process_birth(GetCurrentProcess());
  if(!self||!w::exact_random(attempt)||!root.open(fs::path(*temp))||!image.open())return hold;
  const auto path=root.path()/(L"flitz-h10-output-b1-"+a::hex_attempt(attempt));
  const auto backing_path=path/L"backing.bin";
  if(!a::ordinary_local(path)||!a::ordinary_local(backing_path)||!root.repeat()||
      !a::absent(path)||!CreateDirectoryW(path.c_str(),nullptr)||!root.repeat()||
      !stage.open(path)||!stage.repeat()||!a::absent(backing_path)||!preparation.live())return hold;
  parent_phase="maintained-seed";
  if(!b::model_sha_control(false))return hold;
  const auto expected=b::model_digest(false);
  StoreIdentity source_id{},target_id=attempt;
  source_id[0]=std::byte{1};
  if(target_id==source_id)return hold;
  const auto source=std::make_shared<b::ModelSeed>();
  auto output=new_volume_file(backing_path,b::contract,b::capacity);
  const FixedCarrierSeedBinding seed{source_id,1,b::data_bytes,b::footer(),expected};
  const auto admitted=FixedFileCarrier::provision_verified_seed(source,output,seed,target_id,b::limits);
  if(source->reads()!=15||source->content_revision()!=1||admitted.seed_digest!=expected||
      admitted.accepted.image!=target_id||admitted.accepted.data_bytes!=b::data_bytes||
      admitted.accepted.trailer!=b::footer()||output.use_count()!=1||!stage.repeat()||!root.repeat()||
      !preparation.live())return hold;
  parent_phase="exact-output-extract";
  FixedCarrierOutputTransfer transfer_owner;
  HANDLE extracted=INVALID_HANDLE_VALUE;
  TransferOutputSeal initial{};
  const TransferCheckpoint checkpoint{admitted.accepted,expected,b::capacity};
  if(!transfer_owner.extract(output,backing_path,checkpoint,extracted,initial)||output||
      transfer_owner.state()!=TransferOutputState::transferred||extracted==INVALID_HANDLE_VALUE||
      !w::flag_exact(extracted,false)||!initial.parent_closed||initial.backing_closed||
      !b::identity_match(stage.id(),initial.file.parent)||!stage.repeat()||!root.repeat())return hold;
  a::ExplicitHandle local;
  a::Stamp before{};
  if(!local.take(extracted)||!a::ordinary_stamp(local.get(),backing_path,before)||
      !b::same_preclose(before,initial.file,true)||!sharing_refused(backing_path))return hold;
  extracted=INVALID_HANDLE_VALUE; // the only local backing owner is now local
  const b::Envelope authority_value{b::Role::authority,attempt,*self,initial,{},backing_path.native(),path.native()};
  const auto authority=b::encode(authority_value);
  const auto final=b::expected_final(checkpoint);
  if(!authority||!final||!fixed_paths(authority_value,root.path())||!preparation.live())return hold;
  parent_phase="exact-child-admission";
  a::PageView commands,receipts;
  std::array<w::Handle,7> inherited_ipc{};
  w::Handle begin,ready_event,stop_event,terminal_event;
  if(!a::section(commands,inherited_ipc[0],FILE_MAP_WRITE,FILE_MAP_READ)||
      !a::section(receipts,inherited_ipc[1],FILE_MAP_READ,FILE_MAP_WRITE)||
      !w::make_event(begin,inherited_ipc[2],EVENT_MODIFY_STATE,SYNCHRONIZE)||
      !w::make_event(ready_event,inherited_ipc[3],SYNCHRONIZE,EVENT_MODIFY_STATE)||
      !w::make_event(stop_event,inherited_ipc[4],EVENT_MODIFY_STATE,SYNCHRONIZE)||
      !w::make_event(terminal_event,inherited_ipc[5],SYNCHRONIZE,EVENT_MODIFY_STATE))return hold;
  inherited_ipc[6]=w::duplicate(GetCurrentProcess(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,true);
  a::ExplicitHandle inherited_backing;
  HANDLE duplicate=nullptr;
  if(!inherited_ipc[6].valid()||
      !DuplicateHandle(GetCurrentProcess(),local.get(),GetCurrentProcess(),&duplicate,0,TRUE,DUPLICATE_SAME_ACCESS)||
      !inherited_backing.take(duplicate)||!w::flag_exact(duplicate,true))return hold;
  std::array<HANDLE,8> inheritance{};
  for(std::size_t i=0;i<inherited_ipc.size();++i)inheritance[i]=inherited_ipc[i].get();
  inheritance[7]=inherited_backing.get();
  a::Attributes8 attributes;
  if(!attributes.create(inheritance)||!image.repeat()||!preparation.live())return hold;
  auto args=L"\""+image.path().native()+L"\" "+std::wstring(child_role);
  for(auto h:inheritance)args+=L" "+std::to_wstring(reinterpret_cast<std::uintptr_t>(h));
  if(args.size()>4096)return hold;
  STARTUPINFOEXW startup{};
  startup.StartupInfo.cb=static_cast<DWORD>(sizeof(startup));startup.lpAttributeList=attributes.get();
  PROCESS_INFORMATION process_info{};
  const auto image_parent=image.path().parent_path();
  b::Deadline lifecycle;
  if(!CreateProcessW(image.path().c_str(),args.data(),nullptr,nullptr,TRUE,EXTENDED_STARTUPINFO_PRESENT,
                      nullptr,image_parent.c_str(),&startup.StartupInfo,&process_info))return hold;
  w::Handle process(process_info.hProcess),thread(process_info.hThread);
  if(!process.valid()||!thread.valid()||!thread.close())return hold;
  const auto worker=w::process_birth(process.get());
  if(!worker||worker->pid!=process_info.dwProcessId||*worker==*self||
      !live_peer(process.get(),*worker)||!image.child_image(process.get()))return hold;
  auto restricted=w::duplicate(process.get(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,false);
  if(!restricted.valid()||w::process_birth(restricted.get())!=worker||!process.close())return hold;
  process=std::move(restricted);
  for(auto& h:inherited_ipc)if(!h.close())return hold;
  parent_phase="parent-backing-retirement";
  // All original Output positioned events/owners are already retired.
  // Stop after the first uncertain close; never publish HELLO with a parent
  // backing handle still admitted or a failed close being interpreted as ACK.
  if(!local.close()||!inherited_backing.close()||!stage.repeat()||!root.repeat()||
      !image.repeat()||!live_peer(process.get(),*worker)||!lifecycle.live())return hold;
  parent_phase="hello-ready";
  const auto hello=b::hello(authority_value,*authority),ready=b::ready(authority_value,*authority,*worker);
  if(!commands.side(*authority)||!commands.publish(0,hello)||!SetEvent(begin.get())||!lifecycle.live())return hold;
  const std::array wait_handles{ready_event.get(),process.get()};
  const auto observed=WaitForMultipleObjects(static_cast<DWORD>(wait_handles.size()),
      wait_handles.data(),FALSE,lifecycle.left());
  if(observed==WAIT_OBJECT_0+1){
    DWORD child_exit=0;
    parent_phase=w::exited_birth(process.get(),*worker,child_exit)?
        "known-child-exit-before-ready":"unknown-child-exit-before-ready";
    return hold;
  }
  if(observed!=WAIT_OBJECT_0||!lifecycle.live()||!live_peer(process.get(),*worker)||
      !w::wait_exact(terminal_event.get(),0,WAIT_TIMEOUT)||
      !a::page_exact(receipts.snapshot(),ready,w::Frame{},b::Packet{})||
      !live_peer(process.get(),*worker)||!w::wait_exact(terminal_event.get(),0,WAIT_TIMEOUT))return hold;
  parent_phase="stop-and-held-natural-exit";
  const auto stop=b::stop(authority_value,*authority);
  if(!commands.publish(1,stop)||!SetEvent(stop_event.get())||!lifecycle.live()||
      !w::wait_exact(process.get(),lifecycle.left(),WAIT_OBJECT_0)||!lifecycle.live())return hold;
  DWORD exit=0;
  if(!w::wait_exact(terminal_event.get(),0,WAIT_OBJECT_0)||!w::exited_birth(process.get(),*worker,exit)||exit!=0)
    return hold;
  parent_phase="terminal-and-independent-cold";
  const auto page=receipts.snapshot(),repeat=receipts.snapshot();
  const auto packet=a::bytes_at<sizeof(b::Packet)>(page,a::side_at);
  const auto verified=b::decode(packet);
  if(page!=repeat||!verified||!b::final_matches(*verified,authority_value,*authority,*worker,*final)||
      !a::page_exact(page,ready,b::terminal(authority_value,packet,*worker),packet)||
      !a::page_exact(commands.snapshot(),hello,stop,*authority)||
      !stage.repeat()||!root.repeat()||!image.repeat()||!lifecycle.live())return hold;
  b::Deadline cold_limit;
  auto cold=std::make_shared<b::ColdInput>();
  if(!b::identity_match(stage.id(),verified->seal.file.parent)||
      !cold->open(backing_path,verified->seal.file,cold_limit)||
      !b::cold_verify(cold,verified->seal)||cold.use_count()!=1||!cold->repeat()||
      !stage.repeat()||!root.repeat()){cold->hold();return hold;}
  const auto cold_calls=cold->calls(),cold_bytes=cold->bytes(),cold_native_reads=cold->native_reads();
  if(!cold->close()||!cold_limit.live()||!commands.close()||!receipts.close()||
      !begin.close()||!ready_event.close()||!stop_event.close()||!terminal_event.close()||
      !process.close()||!image.repeat()||!image.close()||!stage.close()||!root.close())return hold;
  cold.reset();
  parent_phase="complete";
  std::cout<<"FLITZ_H10_STAGE_B1 state=PASS synthetic_only=YES seed_bytes="<<b::data_bytes+512<<
      " source_reads="<<source->reads()<<" patch_at="<<b::patch_at<<" patch_bytes="<<b::patch.size()<<
      " sequence_delta=1 generation_delta=2 inherited=8 share_conflict=1 provider_alias_refusal=1 "
      "known_backing_closes=4 natural_worker_exit=0 independent_cold=YES "
      "parent_raw_bytes="<<initial.file.extent<<" child_raw_bytes="<<verified->seal.file.extent<<
      " parent_raw_pieces="<<initial.raw_pieces<<" child_raw_pieces="<<verified->seal.raw_pieces<<
      " parent_read_calls="<<initial.read_calls<<" parent_read_bytes="<<initial.read_bytes<<
      " child_read_calls="<<verified->seal.read_calls<<" child_read_bytes="<<verified->seal.read_bytes<<
      " cold_read_calls="<<cold_calls<<" cold_read_bytes="<<cold_bytes<<" cold_native_reads="<<cold_native_reads<<
      " parent_event_closes="<<initial.event_closes<<" child_event_closes="<<verified->seal.event_closes<<
      " raw_initial_blake3="<<hex(initial.raw)<<" raw_final_blake3="<<hex(verified->seal.raw)<<
      " logical_final_sha256="<<hex(b::neutral_final_sha256)<<
      " accepted_checkpoint=EXACT backing_unlinked=NO provider=NO mount=NO product=NO"<<std::endl;
  return 0;
}

int negative() {
  if(!host())return hold;
  parent_phase="negative-borrowed-admission";
  // A distinct protected synthetic tiny file, never the successful fixture.
  // Its explicit ordinary setup write is before observed adoption refusal.
  b::Deadline deadline;
  const auto temp=a::environment(L"RUNNER_TEMP");
  if(!temp)return hold;
  a::Directory root,stage;
  w::Attempt attempt{};
  if(!w::exact_random(attempt)||!root.open(fs::path(*temp)))return hold;
  const auto path=root.path()/(L"flitz-h10-output-b1-negative-"+a::hex_attempt(attempt));
  const auto file_path=path/L"wrong.bin";
  if(!a::ordinary_local(path)||!a::ordinary_local(file_path)||!root.repeat()||
      !a::absent(path)||!CreateDirectoryW(path.c_str(),nullptr)||!root.repeat()||
      !stage.open(path)||!stage.repeat()||!a::absent(file_path))return hold;
  a::ExplicitHandle backing;
  if(!backing.take(CreateFileW(file_path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OVERLAPPED|FILE_FLAG_OPEN_REPARSE_POINT,nullptr))||
      !w::flag_exact(backing.get(),false))return hold;
  auto cell=std::unique_ptr<a::IoCell>(new(std::nothrow) a::IoCell);
  if(!cell)return hold;
  cell->operation.hEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
  if(!cell->operation.hEvent)return hold;
  cell->data[0]=0xa7U;
  const auto issued=WriteFile(backing.get(),cell->data.data(),1,nullptr,&cell->operation);
  const DWORD error=issued?ERROR_SUCCESS:GetLastError();
  DWORD done=0;
  if((!issued&&error!=ERROR_IO_PENDING)||!deadline.live()||
      !GetOverlappedResultEx(backing.get(),&cell->operation,&done,deadline.left(),FALSE)||done!=1){
    backing.unknown();(void)cell.release();return hold;
  }
  if(!CloseHandle(cell->operation.hEvent)){backing.unknown();(void)cell.release();return hold;}
  cell.reset();
  if(!FlushFileBuffers(backing.get())||!deadline.live())return hold;
  a::Stamp actual{};
  if(!a::ordinary_stamp(backing.get(),file_path,actual)||actual.extent!=1||!stage.repeat())return hold;
  FILE_STORAGE_INFO disk{};
  std::array<wchar_t,32> filesystem{};DWORD flags=0;
  if(!GetFileInformationByHandleEx(backing.get(),FileStorageInfo,&disk,sizeof(disk))||
      disk.ByteOffsetForSectorAlignment||disk.ByteOffsetForPartitionAlignment||
      !GetVolumeInformationByHandleW(backing.get(),nullptr,0,nullptr,nullptr,&flags,filesystem.data(),
                                     static_cast<DWORD>(filesystem.size())))return hold;
  std::uint64_t cluster_bytes=0;
  if(std::wstring_view(filesystem.data())==L"NTFS"){
    DWORD sectors=0,bytes=0,free=0,total=0;
    if(!GetDiskFreeSpaceW(file_path.root_path().c_str(),&sectors,&bytes,&free,&total))return hold;
    cluster_bytes=static_cast<std::uint64_t>(sectors)*bytes;
  }
  const auto geometry=volume_file_geometry(filesystem.data(),(flags&FILE_SUPPORTS_SPARSE_FILES)!=0,cluster_bytes);
  constexpr auto alignment=STORAGE_INFO_FLAGS_ALIGNED_DEVICE|STORAGE_INFO_FLAGS_PARTITION_ALIGNED_ON_DEVICE;
  TransferOutputSeal wrong{};
  wrong.file={{actual.file.volume,actual.file.id},{stage.id().volume,stage.id().id},
      static_cast<std::int64_t>(actual.creation),static_cast<std::int64_t>(actual.write),
      static_cast<std::int64_t>(actual.change),actual.extent,actual.attrs};
  // Every metadata field is the actual separately observed local ordinary
  // object except this single nonzero incorrect file identity.
  wrong.file.identity.file[0]^=std::byte{1};
  if(!b::nonzero_identity(wrong.file.identity))return hold;
  wrong.profile={geometry.maximum_extent,geometry.allocation_unit_bytes,disk.LogicalBytesPerSector,
      disk.PhysicalBytesPerSectorForAtomicity,disk.PhysicalBytesPerSectorForPerformance,
      disk.FileSystemEffectivePhysicalBytesPerSectorForAtomicity,disk.Flags&alignment,
      b::contract.write_failure_unit_bytes,false,false};
  wrong.contract=b::contract;
  StoreIdentity image{};image[0]=std::byte{3};
  wrong.checkpoint={{image,2,1,3,b::data_bytes,b::footer()},b::model_digest(false),b::capacity};
  b::DigestBuilder raw;
  const std::array sentinel{std::byte{0xa7}};
  raw.add(sentinel);wrong.raw=raw.finish();
  wrong.read_calls=1;wrong.read_bytes=1;wrong.raw_pieces=1;wrong.logical_pieces=5;
  wrong.event_closes=1;wrong.parent_closed=true;
  if(!b::seal_admitted(wrong,b::Role::authority))return hold;
  FixedCarrierOutputTransfer blocked;
  auto borrowed=backing.get();
  MaintenanceBackingUse use{};
  {
    MaintenanceBackingScope observed(use);
    if(blocked.adopt(borrowed,file_path,wrong)||borrowed!=backing.get()||
        blocked.state()!=TransferOutputState::unknown||blocked.active_provider()||
        blocked.adopt(borrowed,file_path,wrong))return hold;
  }
  const auto zero=[&](MaintenanceBackingOperation kind){
    const auto& c=use[kind];
    return c.attempts==0&&c.completed==0&&c.attempted_bytes==0&&c.completed_bytes==0;
  };
  const auto& control=use[MaintenanceBackingOperation::control];
  a::Stamp repeated{};
  if(control.attempts!=1||control.completed!=1||control.attempted_bytes||control.completed_bytes||
      !zero(MaintenanceBackingOperation::read)||
      !zero(MaintenanceBackingOperation::write)||!zero(MaintenanceBackingOperation::flush)||
      !a::ordinary_stamp(backing.get(),file_path,repeated)||repeated!=actual||!root.repeat()||
      !stage.repeat()||!deadline.live())return hold;
  // The rejected attempt remains unknown with its retained borrowed
  // reference, event and parent. Do not retry or report explicit retirement
  // of ANY affected handle; this isolated synthetic process ends naturally.
  std::cout<<"FLITZ_H10_STAGE_B1_NEGATIVE state=PASS synthetic_only=YES wrong_identity=1 "
      "setup_write=1 setup_flush=1 exact_metadata_control=1 lower_reads=0 lower_writes=0 lower_flushes=0 "
      "borrowed_consumed=NO sticky_unknown=YES successor=NO retirement=UNASSESSED provider=NO mount=NO"<<std::endl;
  return 0;
}
int controls() {
  parent_phase="pure-controls";
  // Pure authored packet/state and neutral known answers; no backing
  // provider, real file, process launch, mount or driver.
  b::Envelope initial{};
  initial.attempt[0]=std::byte{1};initial.peer={5,11};
  auto& seal=initial.seal;
  seal.file.identity.volume=7;seal.file.identity.file[0]=std::byte{2};
  seal.file.parent.volume=7;seal.file.parent.file[0]=std::byte{3};
  seal.file.created=12;seal.file.written=13;seal.file.changed=14;seal.file.extent=131075;
  seal.file.attributes=FILE_ATTRIBUTE_ARCHIVE;
  seal.profile={b::capacity*2,4096,512,4096,4096,4096,0,4096,false,false};
  seal.contract=b::contract;
  StoreIdentity identity{};identity[0]=std::byte{4};
  seal.checkpoint={{identity,2,8,13,b::data_bytes,b::footer()},b::model_digest(false),b::capacity};
  seal.raw[0]=std::byte{5};seal.read_calls=13;seal.read_bytes=131075;seal.raw_pieces=3;seal.logical_pieces=5;
  seal.event_closes=1;seal.parent_closed=true;
  initial.stage_path=L"C:\\synthetic\\stage";initial.backing_path=initial.stage_path+L"\\backing.bin";
  const auto packet=b::encode(initial);
  const auto final=b::expected_final(seal.checkpoint);
  if(!packet||!final)return hold;
  const auto decoded=b::decode(*packet);
  if(!decoded||!b::authority_equal(initial,*decoded)||
      !b::model_sha_control(false)||!b::model_sha_control(true)||
      final->accepted.sequence!=9||final->accepted.generation!=15||
      final->logical==seal.checkpoint.logical)return hold;
  // Rehash exact malformed packets (not merely corrupt digest) and separate
  // valid-looking changed identities/stamps. A canonical changed packet is
  // not authentication; the independently expected complete authority differs.
  unsigned malformed=0,mismatched=0;
  const auto changed_packet=[&](std::size_t off){
    auto changed=*packet;changed[off]^=std::byte{1};
    if(off!=b::digest_at)a::copy_bytes(changed,b::digest_at,a::domain("FLTZ-H10-STAGE-B1-AUTHORITY-v1",
      std::span<const std::byte>(changed).first(b::digest_at)));
    return changed;
  };
  for(auto off:std::array<std::size_t,12>{0,8,16,20,44,189,248,856,857,872,1984,b::digest_at}){
    if(b::decode(changed_packet(off)))return hold;
    ++malformed;
  }
  for(auto off:std::array<std::size_t,8>{25,40,65,89,104,128,200,760}){
    const auto changed=b::decode(changed_packet(off));
    if(!changed||b::authority_equal(initial,*changed))return hold;
    ++mismatched;
  }
  const w::Birth worker{6,15};
  b::Envelope report{b::Role::terminal,initial.attempt,worker,seal,b::digest(*packet),
      initial.backing_path,initial.stage_path};
  report.seal.backing_closed=true;report.seal.file.extent+=65536;
  report.seal.raw[0]=std::byte{6};++report.seal.raw_pieces;report.seal.read_bytes+=65536;
  report.seal.checkpoint=*final;
  const auto reply=b::encode(report);
  if(!reply||!b::decode(*reply)||!b::final_matches(report,initial,*packet,worker,*final))return hold;
  unsigned refused_final=0;
  for(unsigned defect=0;defect<13;++defect){
    auto wrong=report;
    if(defect==0)wrong.seal.file.identity.file[0]^=std::byte{1};
    if(defect==1)wrong.seal.file.parent.file[0]^=std::byte{1};
    if(defect==2)++wrong.seal.file.created;
    if(defect==3)++wrong.seal.checkpoint.accepted.sequence;
    if(defect==4)++wrong.seal.checkpoint.accepted.generation;
    if(defect==5)wrong.seal.checkpoint.logical[0]^=std::byte{1};
    if(defect==6)wrong.initial_authority[0]^=std::byte{1};
    if(defect==7)wrong.seal.raw=seal.raw;
    if(defect==8)wrong.seal.backing_closed=false;
    if(defect==9)wrong.seal.parent_closed=false;
    if(defect==10)wrong.attempt[0]^=std::byte{1};
    if(defect==11)++wrong.peer.creation;
    if(defect==12)wrong.backing_path+=L"x";
    if(b::final_matches(wrong,initial,*packet,worker,*final))return hold;
    ++refused_final;
  }
  w::Page page{};const auto ready=b::ready(initial,*packet,worker);
  a::copy_bytes(page,0,ready);
  if(!a::page_exact(page,ready,w::Frame{},b::Packet{}))return hold;
  unsigned early=0;
  for(auto off:std::array<std::size_t,3>{w::frame_bytes,a::side_at,w::section_bytes-1}){
    auto changed=page;changed[off]^=std::byte{1};
    if(a::page_exact(changed,ready,w::Frame{},b::Packet{}))return hold;
    ++early;
  }
  unsigned state_refusals=0;
  const auto model=std::make_shared<b::ModelSeed>();
  std::shared_ptr<StoreByteIo> alias=model;
  HANDLE none=INVALID_HANDLE_VALUE;
  TransferOutputSeal untouched{};
  FixedCarrierOutputTransfer wrong_owner;
  if(wrong_owner.extract(alias,{},seal.checkpoint,none,untouched)||!alias||
      wrong_owner.state()!=TransferOutputState::unknown||model->reads()!=0||wrong_owner.active_provider())return hold;
  ++state_refusals;
  std::shared_ptr<StoreByteIo> wrong_type=std::make_shared<b::ModelSeed>();
  FixedCarrierOutputTransfer wrong_kind;
  if(wrong_kind.extract(wrong_type,{},seal.checkpoint,none,untouched)||!wrong_type||
      wrong_kind.state()!=TransferOutputState::unknown||wrong_kind.active_provider())return hold;
  ++state_refusals;
  FixedCarrierOutputTransfer no_handle;
  if(no_handle.adopt(none,{},seal)||no_handle.state()!=TransferOutputState::unknown||
      no_handle.adopt(none,{},seal)||no_handle.active_provider())return hold;
  ++state_refusals;
  FixedCarrierOutputTransfer fresh;
  if(fresh.retire(seal.checkpoint,untouched)||fresh.state()!=TransferOutputState::fresh||fresh.active_provider())return hold;
  ++state_refusals;
  if(malformed!=12||mismatched!=8||refused_final!=13||early!=3||state_refusals!=4)return hold;
  std::cout<<"FLITZ_H10_STAGE_B1_CONTROLS state=PASS malformed=12 authority_mismatch=8 final_join=13 ready_occupancy=3 "
      "owner_state=4 neutral_sha256=2 synthetic_only=YES backing_io=NO provider=NO mount=NO"<<std::endl;
  return 0;
}
} // namespace

int wmain(int argc,wchar_t** argv) {
  const auto child_mode=argc==10&&std::wstring_view(argv[1])==child_role;
  const auto report=[](){
    std::cout<<"FLITZ_H10_STAGE_B1 state=HOLD phase="<<parent_phase<<
        " retirement=UNASSESSED provider=NO mount=NO"<<std::endl;
  };
  try {
    if(child_mode)return child(argc,argv);
    int result=hold;
    if(argc==2&&std::wstring_view(argv[1])==controls_role)result=controls();
    if(argc==2&&std::wstring_view(argv[1])==negative_role)result=negative();
    if(argc==2&&std::wstring_view(argv[1])==parent_role)result=parent();
    if(result!=0)report();
    return result;
  }catch(const std::exception&){
    // No uncontrolled path, identity, raw data or exception text; a child
    // failure is not an accepted natural terminal or a backing receipt.
    if(!child_mode)report();
    return hold;
  }
}
