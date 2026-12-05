// Experimental disposable-VM writable qualification. Never a product mount CLI.
#include "winfsp_session.hpp"
#include "winfsp_native.hpp"
#include "bounded_process.hpp"
#include "maintenance_host.hpp"
#include "maintenance_backing.hpp"
#include "native_cleanup.hpp"
#include "supervised_source_fixture.hpp"
#include "ram_client_channel.hpp"
#include "locked_ram_fixture.hpp"
#include "flitzfs/native_filesystem.hpp"
#include "flitzfs/native_hybrid_backing.hpp"
#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/read_only_file.hpp"
#include "../src/record_digest.hpp"
#include "../src/store_file.hpp"
#include "../src/store_codec.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <functional>
#include <iostream>
#include <locale>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>
namespace {
namespace fs = std::filesystem;
unsigned stage = 1;
std::uint32_t source_client_process=0;
// Independent writable fixture: image <=4 MiB, two reports <=2048 bytes each.
constexpr std::uint64_t image_cap=4U*1024*1024;
constexpr std::uint64_t reaper_image_cap=64ULL*1024*1024;
constexpr std::size_t report_cap=2048;
void require(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}
void checked(BOOL ok, const char* message) {
  if (!ok) throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), message);
}
struct Handle {
  HANDLE value = INVALID_HANDLE_VALUE;
  explicit Handle(HANDLE handle = INVALID_HANDLE_VALUE) : value(handle) {}
  ~Handle() { reset(); }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  Handle(Handle&& other) noexcept : value(other.value) { other.value = INVALID_HANDLE_VALUE; }
  void reset() noexcept {
    if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value);
    value = INVALID_HANDLE_VALUE;
  }
};
std::wstring environment(const wchar_t* name) {
  wchar_t value[512]{};
  const auto n = GetEnvironmentVariableW(name, value, 512);
  require(n > 0 && n < 512, "missing or oversized probe environment value");
  return {value, n};
}
void require_hosted_opt_in() {
  require(environment(L"FLITZFS_ALLOW_DISPOSABLE_MOUNT") == L"1" &&
      environment(L"FLITZFS_ALLOW_DISPOSABLE_WRITE") == L"1",
      "probe requires explicit qualified disposable mount/write fixture opt-in");
}
// Pin each existing ancestor without delete sharing and reject reparse points.
// Only a trusted qualified fixture directory is accepted, not arbitrary paths.
enum class FixtureKind {
  ordinary,dense_retirement,dense_retirement_load,dense_retirement_mixed,dense_retirement_write,dense_retirement_pressure,
  dense_reaper_pressure
};
struct Fixture {
  fs::path root;
  std::vector<Handle> pins;
  void pin(const std::wstring& path) {
    require(pins.size() < 24, "fixture ancestor budget");
    Handle handle(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    checked(handle.value != INVALID_HANDLE_VALUE, "pin fixture ancestor");
    FILE_ATTRIBUTE_TAG_INFO info{};
    checked(GetFileInformationByHandleEx(handle.value, FileAttributeTagInfo, &info, sizeof(info)),
        "inspect fixture ancestor");
    require((info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
        !(info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
        GetFileType(handle.value) == FILE_TYPE_DISK, "unsafe fixture ancestor");
    pins.push_back(std::move(handle));
  }
  explicit Fixture(std::uint32_t previous_process=0,FixtureKind kind=FixtureKind::ordinary) {
    const auto base = environment(L"RUNNER_TEMP");
    require(flitzfs::valid_mount_plan({base + L"\\probe", 15, true}), "invalid runner temporary path");
    pin(base.substr(0, 3));
    for (std::size_t end = base.find(L'\\', 3); end != base.npos; end = base.find(L'\\', end + 1))
      pin(base.substr(0, end));
    pin(base);
    ULARGE_INTEGER available{};
    checked(GetDiskFreeSpaceExW(base.c_str(), &available, nullptr, nullptr), "fixture free space");
    const auto volume_budget=kind==FixtureKind::dense_reaper_pressure?reaper_image_cap:image_cap;
    require(available.QuadPart >= flitzfs::kFreeSpaceReserveBytes+volume_budget,
        "fixture storage reserve unavailable");
    auto prefix=L"flitzfs-write-probe-";
    if(kind==FixtureKind::dense_retirement)prefix=L"flitzfs-retirement-probe-";
    if(kind==FixtureKind::dense_retirement_load)prefix=L"flitzfs-retirement-load-";
    if(kind==FixtureKind::dense_retirement_mixed)prefix=L"flitzfs-retirement-mixed-";
    if(kind==FixtureKind::dense_retirement_write)prefix=L"flitzfs-retirement-write-";
    if(kind==FixtureKind::dense_retirement_pressure)prefix=L"flitzfs-retirement-pressure-";
    if(kind==FixtureKind::dense_reaper_pressure)prefix=L"flitzfs-reaper-pressure-";
    root = fs::path(base) / (prefix +
        std::to_wstring(previous_process ? previous_process : GetCurrentProcessId()));
    require(flitzfs::valid_mount_plan({(root / L"mount").native(), 15, true}), "fixture path too long");
    if (!previous_process)
      checked(CreateDirectoryW(root.c_str(), nullptr), "exclusive fixture directory creation");
    pin(root.native());
  }
  // Leave fixture files for VM disposal; never recursively remove anything.
};
void write_new(const fs::path& path, const std::vector<std::byte>& bytes) {
  Handle file(CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
      FILE_ATTRIBUTE_NORMAL, nullptr));
  checked(file.value != INVALID_HANDLE_VALUE, "exclusive synthetic file creation");
  DWORD written = 0;
  if (!bytes.empty()) {
    checked(WriteFile(file.value, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr),
        "synthetic file write");
    require(written == bytes.size(), "short fixture write");
  }
}
std::size_t owned_report_size(HANDLE file) {
  FILE_ATTRIBUTE_TAG_INFO attributes{};
  FILE_STANDARD_INFO info{};
  checked(GetFileInformationByHandleEx(file,FileAttributeTagInfo,&attributes,sizeof(attributes)),"report attributes");
  checked(GetFileInformationByHandleEx(file,FileStandardInfo,&info,sizeof(info)),"report size");
  require(GetFileType(file)==FILE_TYPE_DISK && info.NumberOfLinks==1 &&
      !(attributes.FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
      info.EndOfFile.QuadPart>0 && info.EndOfFile.QuadPart<=static_cast<LONGLONG>(report_cap),
      "unsafe or oversized report");
  return static_cast<std::size_t>(info.EndOfFile.QuadPart);
}
std::string read_report_text(HANDLE file,std::size_t size) {
  std::string text(size,'\0');
  DWORD got=0;
  checked(ReadFile(file,text.data(),static_cast<DWORD>(size),&got,nullptr),"read owned report");
  require(got==size && text.find('\0')==text.npos,"incomplete report");
  return text;
}
Handle open_owned_report(const fs::path& path) {
  Handle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  checked(file.value!=INVALID_HANDLE_VALUE,"open owned report");
  return file;
}
std::string read_state(const fs::path& root) {
  const auto file=open_owned_report(root/L"state.json");
  return read_report_text(file.value,owned_report_size(file.value));
}
std::vector<std::byte> read_all(const fs::path& path, std::size_t expected) {
  Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
  checked(file.value != INVALID_HANDLE_VALUE, "mounted file open");
  LARGE_INTEGER size{};
  checked(GetFileSizeEx(file.value, &size), "mounted file size");
  require(size.QuadPart == static_cast<LONGLONG>(expected), "unexpected file length");
  std::vector<std::byte> result(expected + 37);
  DWORD got = 0;
  checked(ReadFile(file.value, result.data(), static_cast<DWORD>(result.size()), &got, nullptr),
      "mounted file read");
  require(got == expected, "short/full read mismatch");
  DWORD eof = 99;
  std::byte extra{};
  checked(ReadFile(file.value, &extra, 1, &eof, nullptr), "read at EOF");
  require(eof == 0, "EOF did not return zero bytes");
  result.resize(expected);
  return result;
}
// This guard is specific to the forced-termination source, not a replacement
// for the native callback authorization/adoption/rollback checks.
struct SourceGuard {
  const FSP_FILE_SYSTEM_INTERFACE* original=nullptr;
  FSP_FILE_SYSTEM_INTERFACE callbacks{};
  decltype(FSP_FILE_SYSTEM_INTERFACE::Write) write_hook=nullptr;
  decltype(FSP_FILE_SYSTEM_INTERFACE::Read) read_hook=nullptr;
  std::atomic<DWORD> expected{0},observed{0},self_denied{0},flush_succeeded{0};
  std::atomic<bool> armed{false};
} source_guard;
bool source_origin_allowed() noexcept {
  if(!source_guard.armed.load(std::memory_order_acquire))return true;
  // The pinned SDK permits this query ONLY in Create/Open (or eligible Rename).
  const auto origin=FspFileSystemOperationProcessId();
  if(origin==GetCurrentProcessId())return true; // Product adapter must refuse this request.
  const auto expected=source_guard.expected.load(std::memory_order_acquire);
  if(origin==expected&&origin){source_guard.observed.store(origin,std::memory_order_release);return true;}
  return origin==0; // Kernel-origin operations do not fabricate a user actor.
}
NTSTATUS source_create(FSP_FILE_SYSTEM* fs,PWSTR name,UINT32 options,UINT32 granted,UINT32 attributes,
    PSECURITY_DESCRIPTOR security,UINT64 allocation,PVOID* context,FSP_FSCTL_FILE_INFO* info) noexcept {
  if(!source_origin_allowed())return STATUS_ACCESS_DENIED;
  const auto status=source_guard.original->Create(fs,name,options,granted,attributes,security,allocation,context,info);
  if(status==STATUS_ACCESS_DENIED&&source_guard.armed.load(std::memory_order_acquire)&&
      FspFileSystemOperationProcessId()==GetCurrentProcessId())source_guard.self_denied.fetch_add(1);
  return status;
}
NTSTATUS source_open(FSP_FILE_SYSTEM* fs,PWSTR name,UINT32 options,UINT32 granted,
    PVOID* context,FSP_FSCTL_FILE_INFO* info) noexcept {
  if(!source_origin_allowed())return STATUS_ACCESS_DENIED;
  const auto status=source_guard.original->Open(fs,name,options,granted,context,info);
  if(status==STATUS_ACCESS_DENIED&&source_guard.armed.load(std::memory_order_acquire)&&
      FspFileSystemOperationProcessId()==GetCurrentProcessId())source_guard.self_denied.fetch_add(1);
  return status;
}
NTSTATUS source_flush(FSP_FILE_SYSTEM* fs,PVOID context,FSP_FSCTL_FILE_INFO* info) noexcept {
  const auto status=source_guard.original->Flush(fs,context,info);
  if(status==STATUS_SUCCESS&&source_guard.armed.load(std::memory_order_acquire))
    source_guard.flush_succeeded.fetch_add(1,std::memory_order_release);
  return status;
}
NTSTATUS create_source_filesystem(PWSTR device,const FSP_FSCTL_VOLUME_PARAMS* params,
    const FSP_FILE_SYSTEM_INTERFACE* callbacks,FSP_FILE_SYSTEM** output) noexcept {
  if(source_guard.original||!callbacks||!callbacks->Create||!callbacks->Open||
      !callbacks->Flush||callbacks->CreateEx||!source_guard.expected.load()||
      (source_guard.write_hook && !callbacks->Write)||(source_guard.read_hook && !callbacks->Read))return STATUS_INVALID_PARAMETER;
  source_guard.original=callbacks;source_guard.callbacks=*callbacks;
  source_guard.callbacks.Create=source_create;source_guard.callbacks.Open=source_open;
  source_guard.callbacks.Flush=source_flush;
  if(source_guard.write_hook)source_guard.callbacks.Write=source_guard.write_hook;
  if(source_guard.read_hook)source_guard.callbacks.Read=source_guard.read_hook;
  return FspFileSystemCreate(device,params,&source_guard.callbacks,output);
}
flitzfs::WinFspSessionApi source_api() {
  auto api=flitzfs::linked_winfsp_session_api();api.create=create_source_filesystem;return api;
}
void require_probe_job() {
  stage = 2;
  BOOL in_job = FALSE;
  checked(IsProcessInJob(GetCurrentProcess(), nullptr, &in_job), "probe job membership");
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  JOBOBJECT_CPU_RATE_CONTROL_INFORMATION cpu{};
  checked(QueryInformationJobObject(nullptr, JobObjectExtendedLimitInformation, &limits, sizeof(limits), nullptr),
      "probe memory job limits");
  checked(QueryInformationJobObject(nullptr, JobObjectCpuRateControlInformation, &cpu, sizeof(cpu), nullptr),
      "probe CPU job limits");
  require(in_job && limits.ProcessMemoryLimit == 128ULL * 1024 * 1024 &&
      limits.JobMemoryLimit == limits.ProcessMemoryLimit &&
      limits.BasicLimitInformation.ActiveProcessLimit == 1 &&
      (limits.BasicLimitInformation.LimitFlags & JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE) &&
      cpu.ControlFlags == (JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP) &&
      cpu.CpuRate == 2000 && GetPriorityClass(GetCurrentProcess())==BELOW_NORMAL_PRIORITY_CLASS, "probe launched outside required job limits");
}

flitzfs::StoreIdentity identity() {
  flitzfs::StoreIdentity id{};id[0]=std::byte{0x57};id[1]=std::byte{0x52};id[15]=std::byte{0x58};return id;
}
std::vector<std::byte> expected_data() {
  std::vector<std::byte> bytes(7001);
  for(std::size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<std::byte>((i/31+i%251)%256);
  return bytes;
}
std::string commit() {
  const auto text=environment(L"GITHUB_SHA");
  require(text.size()==40&&std::all_of(text.begin(),text.end(),[](wchar_t c){
    return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f');}),"invalid source commit");
  std::string result;result.reserve(text.size());
  for(auto c:text)result.push_back(static_cast<char>(c));return result;
}
bool mount_absent(const fs::path& mount) {
  if(GetFileAttributesW(mount.c_str())!=INVALID_FILE_ATTRIBUTES)return false;
  const auto error=GetLastError();
  require(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND,"mount absence inspection failed");
  return true;
}
void require_removed(const fs::path& mount) {
  const auto deadline=GetTickCount64()+2000;
  while(!mount_absent(mount)&&GetTickCount64()<deadline)Sleep(10);
  require(mount_absent(mount),"owned writable mount remained after stop"); // Never remove a stale junction.
}
void report(const Fixture& fixture,std::string_view phase,std::uint32_t source_process,
    const flitzfs::NativeFilesystemSnapshot& view,bool stopped) {
  const auto image=fixture.root/L"native.fltx";const auto info=view.storage_info();
  const auto inode=view.stat("sample.bin").inode;const auto basic=view.basic_metadata(inode);
  const auto security=view.security_descriptor(inode);const auto allocation=view.allocation_info(inode);
  require(view.identity()==identity()&&view.list().size()==1&&inode==2&&!view.needs_session_recovery()&&
      view.read("sample.bin",0,10000)==expected_data(),"independent native bytes/namespace/identity");
  require(basic&&basic->creation_time&&security&&IsValidSecurityDescriptor(
      const_cast<std::byte*>(security->data()))&&allocation.reserved_bytes&&
      *allocation.reserved_bytes>=expected_data().size(),"persisted metadata/security/reservation");
  require(info.replicated_checkpoint&&!info.degraded_checkpoint&&
      info.physical_end<=image_cap&&fs::file_size(image)<=image_cap,"native checkpoint/image cap");
  std::ostringstream out;out.imbue(std::locale::classic());
  out<<"{\"schema\":1,\"phase\":\""<<phase<<"\",\"commit\":\""<<commit()
      <<"\",\"source_process\":"<<source_process<<",\"observer_process\":"<<GetCurrentProcessId()
      <<",\"user_bytes\":7001,\"inode\":"<<inode<<",\"namespace_sequence\":"<<view.sequence()
      <<",\"generation\":"<<info.generation<<",\"image_bytes\":"<<fs::file_size(image)
      <<",\"image_cap\":"<<image_cap<<",\"contexts\":0,\"explicit_flush_observed\":"
      <<(phase=="write"?"true":"false")<<",\"cpu_verified\":true"
      <<",\"dispatcher_stopped\":"<<(stopped?"true":"false")<<",\"gpu\":false";
  if(source_client_process)out<<",\"source_protocol\":\"external-client\",\"client_process\":"<<source_client_process
      <<",\"host_self_io_rejected\":"<<(phase=="write"?"true":"false")
      <<",\"client_flush_callback_observed\":"<<(phase=="write"?"true":"false");
  out<<'}';
  const auto text=out.str();require(text.size()<=report_cap,"writable report budget");
  const auto* first=reinterpret_cast<const std::byte*>(text.data());
  write_new(fixture.root/(phase=="write"?L"write.json":L"verify.json"),{first,first+text.size()});
}
void prepare_external_actor(std::uint32_t client) {
  require(client&&client!=GetCurrentProcessId(),"external client/source identity");
  source_client_process=client;source_guard.expected.store(client,std::memory_order_release);
}
void self_open_probe(flitzfs::WinFspNativeSession& session,
    const flitzfs::WinFspNativeWritable* observer,const fs::path& mount,bool empty=true) {
  require(session.stats().contexts==0,"source setup retained namespace handles");
  source_guard.armed.store(true,std::memory_order_release);
  // Prove the guard using the actual SDK/driver. This attempt MUST NOT acquire
  // a namespace handle or mutate the newly created native filesystem.
  {
    const auto before=observer->snapshot();
    const auto denied_path=mount/L"host-self-io-probe.bin";
    const auto attempted=CreateFileW(denied_path.c_str(),GENERIC_READ|GENERIC_WRITE,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    const auto error=GetLastError();Handle denied(attempted);
    require(denied.value==INVALID_HANDLE_VALUE&&error==ERROR_ACCESS_DENIED&&
        source_guard.self_denied.load()>0&&session.self_origin_rejected(),
        "filesystem host self-I/O was not refused by product adapter");
    const auto after=observer->snapshot();
    require(before.storage_info().generation==after.storage_info().generation&&
        before.storage_info().physical_end==after.storage_info().physical_end&&
        (empty?after.list().empty():after.list().size()==before.list().size())&&
        session.stats().contexts==0,"self-I/O guard changed native state");
  }
}
void external_origin_proof(const flitzfs::WinFspNativeSession& session) {
  require(source_guard.observed.load(std::memory_order_acquire)==source_client_process&&
      source_guard.flush_succeeded.load(std::memory_order_acquire)>0&&
      !session.requires_offline()&&!session.dispatcher_stopped_unexpectedly(),
      "external client/flush proof missing");
}
void basic_client(const fs::path& mount) {
  wchar_t filesystem[32]{};DWORD flags=0,serial=0;
  checked(GetVolumeInformationW((mount.native()+L"\\").c_str(),nullptr,0,&serial,nullptr,&flags,filesystem,32),
      "writable volume identity");
  require(std::wstring_view(filesystem)==L"FlitzFS"&&serial&&!(flags&FILE_READ_ONLY_VOLUME),
      "wrong/read-only mounted target");
  stage=5;
  const auto expected=expected_data();const auto target=mount/L"sample.bin";
  {
    Handle file(CreateFileW(target.c_str(),GENERIC_READ|GENERIC_WRITE,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"create mounted synthetic file");
    DWORD accepted=0;checked(WriteFile(file.value,expected.data(),static_cast<DWORD>(expected.size()),&accepted,nullptr),
        "mounted cached WriteFile");
    require(accepted==expected.size(),"mounted accepted byte count");
    stage=6;
    // Plain cached WriteFile return alone is NOT our persistence oracle.
    checked(FlushFileBuffers(file.value),"mounted explicit FlushFileBuffers");
    FILE_STANDARD_INFO standard{};FILE_BASIC_INFO basic{};BY_HANDLE_FILE_INFORMATION id{};
    checked(GetFileInformationByHandleEx(file.value,FileStandardInfo,&standard,sizeof(standard)),"mounted file size");
    checked(GetFileInformationByHandleEx(file.value,FileBasicInfo,&basic,sizeof(basic)),"mounted basic metadata");
    checked(GetFileInformationByHandle(file.value,&id),"mounted persistent identity");
    require(standard.EndOfFile.QuadPart==7001&&standard.AllocationSize.QuadPart>=7001&&
        standard.AllocationSize.QuadPart%4096==0&&basic.CreationTime.QuadPart>0&&
        id.nFileIndexHigh==0&&id.nFileIndexLow==2,"mounted metadata/cache reservation/identity");
    LARGE_INTEGER zero{};checked(SetFilePointerEx(file.value,zero,nullptr,FILE_BEGIN),"mounted seek");
    std::vector<std::byte> got(expected.size()+37);DWORD count=0;
    checked(ReadFile(file.value,got.data(),static_cast<DWORD>(got.size()),&count,nullptr),"mounted same-handle readback");
    require(count==expected.size()&&std::equal(expected.begin(),expected.end(),got.begin()),"mounted byte parity");
  }
  stage=7;
  require(read_all(target,expected.size())==expected,"mounted close/reopen parity");
}
void write_probe(std::wstring_view token,std::uint32_t client) {
  require_probe_job();stage=3;Fixture fixture;
  const auto image=fixture.root/L"native.fltx",mount=fixture.root/L"mount";
  prepare_external_actor(client);
  source_fixture::Events protocol(false,std::wstring(token));
  auto adapter=flitzfs::WinFspNativeWritable::create_new_hosted(
      image,identity(),{flitzfs::StoreCompressionMode::automatic,6,true},image_cap);
  const auto* observer=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  stage=4;
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"writable mount startup");
  self_open_probe(session,observer,mount);
  stage=5;protocol.signal(source_fixture::Phase::ready);protocol.wait_written();
  external_origin_proof(session);
  const auto deadline=GetTickCount64()+2000;
  while(session.stats().contexts&&GetTickCount64()<deadline&&!session.requires_offline()&&
      !session.dispatcher_stopped_unexpectedly())Sleep(10);
  require(!session.requires_offline()&&!session.dispatcher_stopped_unexpectedly()&&!session.stats().contexts,
      "writable contexts did not retire cleanly");
  stage=8;session.stop();session.stop();
  require(session.state()==flitzfs::SessionState::stopped&&session.dispatcher_stopped()&&
      !session.dispatcher_stopped_unexpectedly()&&!session.requires_offline()&&!session.stats().contexts,
      "writable dispatcher/writer shutdown");
  require_removed(mount);stage=9;
  auto view=flitzfs::NativeFilesystemSnapshot::open(flitzfs::ObjectStoreSnapshot::open_file(image));view.verify_all();
  report(fixture,"write",GetCurrentProcessId(),view,true);
}
std::uint32_t process_number(std::wstring_view text) {
  require(!text.empty()&&text.size()<=10,"invalid verifier source identity");std::uint64_t n=0;
  for(auto c:text){require(c>=L'0'&&c<=L'9',"invalid verifier digit");n=n*10+static_cast<unsigned>(c-L'0');
    require(n<=UINT32_MAX,"verifier identity overflow");}
  require(n!=0,"zero verifier identity");return static_cast<std::uint32_t>(n);
}
void verify_probe(std::uint32_t source_process) {
  require_probe_job();stage=10;Fixture fixture(source_process);require_removed(fixture.root/L"mount");
  auto view=flitzfs::NativeFilesystemSnapshot::open(
      flitzfs::ObjectStoreSnapshot::open_file(fixture.root/L"native.fltx"));view.verify_all();
  report(fixture,"verify",source_process,view,false); // No dispatcher in the independent CPU verifier.
}
void emit(std::uint32_t source_process,std::string_view phase) {
  Fixture fixture(source_process);const auto leaf=phase=="ram-handoff"?L"ram-handoff.json":phase=="write"?L"write.json":L"verify.json";
  const auto file=open_owned_report(fixture.root/leaf);
  const auto text=read_report_text(file.value,owned_report_size(file.value));
  require(text.find("\"phase\":\""+std::string(phase)+"\"")!=text.npos&&
      text.find("\"commit\":\""+commit()+"\"")!=text.npos,"incomplete/wrong-source report");
  if(phase=="ram-handoff") {
    require(mount_absent(fixture.root/L"mount"),"RAM mount remained after child exit");
    std::cout<<"Windows RAM handoff evidence: "<<text<<"\n";
    return;
  }
  require(fs::file_size(fixture.root/L"native.fltx")+fs::file_size(fixture.root/L"write.json")+
      (phase=="verify"?fs::file_size(fixture.root/L"verify.json"):0)<=image_cap+2*report_cap,
      "writable aggregate fixture cap");
  std::cout<<"Windows writable mount evidence: "<<text<<"\n";
}

bool restart_profile(std::string_view profile){return profile=="restart"||profile=="crash-restart";}
std::vector<std::byte> continuation_data() {
  std::vector<std::byte> data(3073);
  for(std::size_t i=0;i<data.size();++i)data[i]=static_cast<std::byte>((i*17+i/7)%256);
  return data;
}
std::vector<std::byte> profile_data(std::string_view profile) {
  if(profile=="crash"||restart_profile(profile))return expected_data();
  if(profile=="delete")return std::vector<std::byte>(37,std::byte{0x4b});
  auto bytes=expected_data();bytes.resize(17);bytes.resize(89,std::byte{0});return bytes;
}
std::string hex_digest(std::span<const std::byte> bytes) {
  const auto digest=flitzfs::detail::record_digest(bytes);
  constexpr char digits[]="0123456789abcdef";std::string result;result.reserve(64);
  for(auto byte:digest){const auto n=std::to_integer<unsigned>(byte);result.push_back(digits[n>>4]);result.push_back(digits[n&15]);}
  return result;
}
void missing(const flitzfs::NativeFilesystemSnapshot& view,std::string_view path) {
  bool absent=false;try{(void)view.stat(path);}catch(const flitzfs::NativeFsError& e){
    absent=e.code()==flitzfs::NativeFsErrorCode::not_found;}
  require(absent,"removed/renamed native path remained");
}
std::string extended_text(std::string_view profile,std::string_view phase,std::uint32_t source_process,
    std::uint32_t observer_process,const flitzfs::NativeFilesystemSnapshot& view,std::uint32_t contexts) {
  const auto expected=profile_data(profile);const auto path=profile=="mutations"?"renamed.bin":
      profile=="delete"?"keep.bin":"sample.bin";
  const auto inode=view.stat(path).inode;const auto info=view.storage_info();
  const auto basic=view.basic_metadata(inode);const auto allocation=view.allocation_info(inode).reserved_bytes;
  const auto security=view.security_descriptor(inode);const auto bytes=view.read(path,0,10000);
  const std::vector<std::byte> kept(37,std::byte{0x4b});
  require(view.identity()==identity()&&!view.needs_session_recovery()&&bytes==expected&&
      view.list().size()==(profile=="mutations"||(restart_profile(profile)&&phase=="verify")?2U:1U)&&inode==(profile=="delete"?3U:2U),
      "extended native namespace/data/identity");
  if(profile=="mutations"){
    require(view.read("keep.bin",0,100)==kept,"EOF/rename lost unrelated acknowledged file");
    missing(view,"sample.bin");
  }else if(profile=="delete"){missing(view,"sample.bin");missing(view,"renamed.bin");}
  if(restart_profile(profile)&&phase=="verify")
    require(view.stat("continued.bin").inode==3&&view.read("continued.bin",0,10000)==continuation_data(),
        "restart lost continued bytes/inode");
  require(basic&&basic->creation_time&&security&&IsValidSecurityDescriptor(
      const_cast<std::byte*>(security->data()))&&allocation&&*allocation>=bytes.size()&&
      info.replicated_checkpoint&&!info.degraded_checkpoint&&info.physical_end<=image_cap,
      "extended metadata/security/reservation/checkpoint");
  require((phase=="ack"&&contexts>0&&contexts<=256)||(phase!="ack"&&contexts==0),"extended context phase");
  std::ostringstream out;out.imbue(std::locale::classic());
  out<<"{\"schema\":2,\"profile\":\""<<profile<<"\",\"phase\":\""<<phase<<"\",\"commit\":\""<<commit()
      <<"\",\"source_process\":"<<source_process<<",\"observer_process\":"<<observer_process
      <<",\"user_bytes\":"<<bytes.size()<<",\"inode\":"<<inode<<",\"file_count\":"<<view.list().size()
      <<",\"namespace_sequence\":"<<view.sequence()<<",\"generation\":"<<info.generation
      <<",\"image_bytes\":"<<info.physical_end<<",\"image_cap\":"<<image_cap<<",\"contexts\":"<<contexts
      <<",\"creation_time\":"<<basic->creation_time<<",\"last_access_time\":"<<basic->last_access_time
      <<",\"last_write_time\":"<<basic->last_write_time<<",\"change_time\":"<<basic->change_time
      <<",\"attributes\":"<<basic->attributes
      <<",\"reservation\":"<<*allocation<<",\"data_digest\":\""<<hex_digest(bytes)
      <<"\",\"security_digest\":\""<<hex_digest(*security)<<"\",\"keep_digest\":\""
      <<(profile=="mutations"?hex_digest(kept):restart_profile(profile)&&phase=="verify"?hex_digest(continuation_data()):std::string(64,'0'))
      <<"\",\"explicit_flush_observed\":"<<(phase=="verify"?"false":"true")
      <<",\"cpu_verified\":true,\"dispatcher_stopped\":"<<(phase=="state"?"true":"false")<<",\"gpu\":false";
  if(source_client_process) {
    require(((profile=="crash"||profile=="crash-restart")&&(phase=="ack"||phase=="verify"))||
        ((profile=="mutations"||profile=="delete"||profile=="restart")&&(phase=="state"||phase=="verify")),
        "external client on wrong evidence phase");
    out<<",\"source_protocol\":\"external-client\",\"client_process\":"<<source_client_process
        <<",\"host_self_io_rejected\":"<<(phase!="verify"?"true":"false")
        <<",\"client_flush_callback_observed\":"<<(phase!="verify"?"true":"false");
  }
  out<<'}';
  return out.str();
}
void extended_report(const Fixture& fixture,std::string_view profile,std::string_view phase,
    std::uint32_t source_process,const flitzfs::NativeFilesystemSnapshot& view,std::uint32_t contexts,
    std::uint32_t resumer_process=0) {
  auto text=extended_text(profile,phase,source_process,GetCurrentProcessId(),view,contexts);
  if(restart_profile(profile)&&phase=="verify") {
    const auto canonical=extended_text(profile,phase,source_process,0,view,contexts);
    const auto* first=reinterpret_cast<const std::byte*>(canonical.data());
    const auto state_digest=hex_digest({first,canonical.size()});
    const auto source=read_state(fixture.root);const auto end=source.find('\n');
    require(end!=source.npos&&end>0,"missing continuation acknowledgement boundary");
    const auto* ack=reinterpret_cast<const std::byte*>(source.data());
    require(resumer_process!=0,"missing actual resumer identity");
    text.pop_back();text+=",\"state_digest\":\""+state_digest+"\",\"source_ack_digest\":\""+
        hex_digest({ack,end})+"\",\"resumer_process\":"+std::to_string(resumer_process)+"}";
  }
  require(text.size()<=report_cap,"extended report cap");
  Handle file(CreateFileW((fixture.root/(phase=="verify"?L"state-verify.json":L"state.json")).c_str(),
      GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
  checked(file.value!=INVALID_HANDLE_VALUE,"exclusive extended report");DWORD accepted=0;
  checked(WriteFile(file.value,text.data(),static_cast<DWORD>(text.size()),&accepted,nullptr),"extended report write");
  require(accepted==text.size(),"short extended report");
  checked(FlushFileBuffers(file.value),"extended acknowledgement report flush");
}
void mounted_identity(const fs::path& mount) {
  wchar_t name[32]{};DWORD flags=0,serial=0;
  checked(GetVolumeInformationW((mount.native()+L"\\").c_str(),nullptr,0,&serial,nullptr,&flags,name,32),
      "extended volume identity");
  require(std::wstring_view(name)==L"FlitzFS"&&serial&&!(flags&FILE_READ_ONLY_VOLUME),"wrong extended volume");
}
void write_bytes(HANDLE file,const std::vector<std::byte>& bytes) {
  DWORD count=0;checked(WriteFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&count,nullptr),"extended mounted write");
  require(count==bytes.size(),"short extended mounted write");checked(FlushFileBuffers(file),"extended mounted explicit flush");
}
void read_handle(HANDLE file,const std::vector<std::byte>& expected) {
  LARGE_INTEGER zero{};checked(SetFilePointerEx(file,zero,nullptr,FILE_BEGIN),"extended mounted seek");
  std::vector<std::byte> bytes(expected.size()+1);DWORD got=0;
  checked(ReadFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&got,nullptr),"extended mounted read");
  require(got==expected.size()&&std::equal(expected.begin(),expected.end(),bytes.begin()),"extended mounted byte/zero-tail parity");
}
void finish_session(flitzfs::WinFspNativeSession& session,const fs::path& mount) {
  const auto deadline=GetTickCount64()+2000;
  while(session.stats().contexts&&GetTickCount64()<deadline&&!session.requires_offline()&&
      !session.dispatcher_stopped_unexpectedly())Sleep(10);
  require(!session.stats().contexts&&!session.requires_offline()&&!session.dispatcher_stopped_unexpectedly(),
      "extended contexts did not retire");
  session.stop();session.stop();
  require(session.state()==flitzfs::SessionState::stopped&&session.dispatcher_stopped()&&
      !session.requires_offline()&&!session.dispatcher_stopped_unexpectedly(),"extended normal shutdown");
  require_removed(mount);
}
struct RamClient {
  const fs::path mount;
  Handle writer,reader;
  const std::vector<std::byte> original=std::vector<std::byte>(65536,std::byte{81});
  BY_HANDLE_FILE_INFORMATION before{};
  bool finished=false;
  explicit RamClient(fs::path path):mount(std::move(path)){}
  void perform(ram_client_fixture::Step step) {
    using Step=ram_client_fixture::Step;
    switch(step) {
      case Step::initial: {
        mounted_identity(mount);
        constexpr DWORD share=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
        const auto path=mount/L"sample.bin";
        writer.value=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,share,nullptr,
            CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        checked(writer.value!=INVALID_HANDLE_VALUE,"external RAM create");
        write_bytes(writer.value,original);
        reader.value=CreateFileW(path.c_str(),GENERIC_READ,share,nullptr,
            OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        checked(reader.value!=INVALID_HANDLE_VALUE,"external RAM peer open");
        read_handle(reader.value,original);
        checked(GetFileInformationByHandle(writer.value,&before),"external RAM initial identity");
        // Exact serial of this fixture's fixed UUID, not host hardware/configuration.
        require(before.dwVolumeSerialNumber==0x58005257U&&
            (before.nFileIndexHigh||before.nFileIndexLow),"external RAM volume/file ID");
        break;
      }
      case Step::recovered:case Step::copy_read:
        read_handle(reader.value,original);break;
      case Step::rewrite: {
        LARGE_INTEGER start{};
        checked(SetFilePointerEx(writer.value,start,nullptr,FILE_BEGIN),"external RAM intervening seek");
        write_bytes(writer.value,original);break;
      }
      case Step::published: {
        BY_HANDLE_FILE_INFORMATION after{};
        checked(GetFileInformationByHandle(writer.value,&after),"external RAM retained identity");
        require(after.dwVolumeSerialNumber==before.dwVolumeSerialNumber&&
            after.nFileIndexHigh==before.nFileIndexHigh&&after.nFileIndexLow==before.nFileIndexLow,
            "external RAM published identity changed");
        read_handle(reader.value,original);break;
      }
      case Step::finish: {
        LARGE_INTEGER end{};
        checked(SetFilePointerEx(writer.value,end,nullptr,FILE_END),"external RAM continuation seek");
        const std::vector<std::byte> tail(73,std::byte{0x3d});write_bytes(writer.value,tail);
        auto final=original;final.insert(final.end(),tail.begin(),tail.end());
        read_handle(reader.value,final);writer.reset();reader.reset();finished=true;break;
      }
      default:throw std::runtime_error("foreign RAM client step");
    }
  }
};
void ram_handoff_probe(std::wstring_view token,std::uint32_t client) {
  require_probe_job();prepare_external_actor(client);
  ram_client_fixture::Channel channel(false,std::wstring(token));
  using Step=ram_client_fixture::Step;
  stage=70;
  Fixture fixture;
  const auto mount=fixture.root/L"mount";
  auto volume_id=identity();
  auto source_id=volume_id;
  auto target_id=volume_id;
  auto rejected_id=volume_id;
  auto stale_id=volume_id;
  source_id[0]=std::byte{1};
  target_id[0]=std::byte{2};
  rejected_id[0]=std::byte{3};
  stale_id[0]=std::byte{4};
  std::uint64_t raw_payload=0,compressed_payload=0,final_generation=0;
  DWORD serial=0;
  std::size_t copy_steps=0;
  {
    locked_ram_fixture::WorkingSet working;
    {
      auto head=std::make_shared<locked_ram_fixture::Store>(flitzfs::kVolumeHeadBytes);
      auto source=std::make_shared<locked_ram_fixture::Store>(image_cap);
      auto target=std::make_shared<locked_ram_fixture::Store>(image_cap);
      auto adapter=flitzfs::WinFspNativeWritable::create_managed_hosted(
          head,volume_id,source,source_id,{flitzfs::StoreCompressionMode::raw,6,false});
      // Real SDK TLS request hints and real FSD responses, still CPU-only.
      // Default factories and the other mount profiles remain unchanged.
      adapter->enable_deferred_writes_hosted(flitzfs::NativeDeferredWriteOptions{});
      const auto* observer=adapter.get();
      serial=observer->parameters().VolumeSerialNumber;
      flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
      require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"locked-RAM mount startup");
      self_open_probe(session,observer,mount);
      stage=71;channel.request(Step::initial);external_origin_proof(session);
      const std::vector<std::byte> original(65536,std::byte{81});
      require(session.stats().contexts==2,"RAM live context count");
      auto pinned=observer->snapshot();
      raw_payload=pinned.storage_info().stored_payload_bytes;
      stage=72;
      {
        auto undersized_candidate=std::make_shared<locked_ram_fixture::Store>(flitzfs::kVolumeHeadBytes);
        auto recovered=session.recompress_managed_hosted(undersized_candidate,rejected_id);
        require(recovered.recovered&&recovered.head.selection.epoch==1&&
            recovered.head.selection.image_identity==source_id&&undersized_candidate->extent()==0,
            "RAM capacity failure did not recover original authority");
      }
      channel.request(Step::recovered);
      require(session.stats().contexts==2,"RAM recovery lost mounted contexts");
      stage=73;
      using Action=flitzfs::HostedIdleMaintenanceAction;
      using State=flitzfs::HostedIdleMaintenanceState;
      const flitzfs::StoreCompressionOptions compression{flitzfs::StoreCompressionMode::automatic,6,true};
      require(session.begin_idle_recompression_hosted(target,stale_id,compression).state==State::begun&&
          session.idle_recompression_hosted(Action::copy).state==State::copying,
          "RAM idle candidate did not begin");
      // An actual acknowledged write advances the source while an unpublished
      // candidate exists. Reuse the bytes to keep the independent oracle fixed.
      channel.request(Step::rewrite);
      require(session.idle_recompression_hosted(Action::copy).state==State::stale,
          "RAM idle candidate ignored a foreground write");
      target.reset();
      target=std::make_shared<locked_ram_fixture::Store>(image_cap);
      require(session.begin_idle_recompression_hosted(target,target_id,compression).state==State::begun,
          "RAM later idle opportunity did not begin");
      const auto objects=observer->snapshot().storage_info().objects;
      require(objects>0&&objects<=ram_client_fixture::Sequence::max_copy_rounds,"RAM copy round bound");
      for(std::size_t step=1;step<=objects;++step) {
        require(session.idle_recompression_hosted(Action::copy).state==
            (step==objects?State::ready:State::copying),"RAM idle copy progress");
        ++copy_steps;
        channel.request(Step::copy_read);
      }
      const auto handoff=session.idle_recompression_hosted(Action::publish);
      require(handoff.state==State::published&&handoff.head.selection.epoch==2&&
          handoff.head.selection.volume_identity==volume_id&&handoff.head.selection.image_identity==target_id,
          "RAM mounted handoff did not select verified candidate");
      require(session.begin_idle_recompression_hosted({},stale_id,compression).state==State::suppressed,
          "RAM idle policy reconsidered the image it just published");
      compressed_payload=observer->snapshot().storage_info().stored_payload_bytes;
      require(compressed_payload<raw_payload,"RAM mounted recompression did not reduce payload");
      channel.request(Step::published);
      require(session.stats().contexts==2,"RAM handoff lost contexts");
      stage=74;
      channel.request(Step::finish);
      require(channel.complete()&&channel.copy_rounds()==copy_steps,"RAM source protocol completion");
      auto final=original;const std::vector<std::byte> tail(73,std::byte{0x3d});
      final.insert(final.end(),tail.begin(),tail.end());
      stage=75;
      finish_session(session,mount);
      stage=76;
      const auto deferred=session.deferred_write_stats();
      require(deferred.queued>0&&deferred.completed==deferred.queued&&
          deferred.response_attempts==deferred.queued&&deferred.thread_exited&&deferred.retirement_confirmed&&
          !deferred.native_pending&&!deferred.worker_busy&&!deferred.disabled&&
          !deferred.worker_submitted&&!deferred.advised,"RAM deferred CPU write lifecycle");
      stage=77;
      auto selected=flitzfs::NativeVolumeHeadView::open(head,volume_id,
          [&](const auto& id)->std::shared_ptr<flitzfs::StoreByteIo>{
            require(id==target_id,"RAM CPU reader selected wrong image");
            return target;
          });
      const auto& view=selected.filesystem();
      require(view.read("sample.bin",0,65609)==final&&
          pinned.read("sample.bin",0,65536)==original&&view.stat("sample.bin").inode==2,
          "RAM independent final or pinned bytes");
      require(view.basic_metadata(1)==pinned.basic_metadata(1)&&
          view.security_descriptor(1)==pinned.security_descriptor(1),
          "RAM root metadata changed");
      final_generation=view.storage_info().generation;
      source->verify();
      target->verify();
      head->verify();
    }
    stage=78;
    working.restore();
  }
  stage=79;
  require(locked_ram_fixture::locked_bytes.load()==0,"RAM mounted storage retained locked bytes");
  stage=80;
  require(locked_ram_fixture::cleanup_ok.load(),"RAM mounted storage release failed");
  stage=81;
  std::ostringstream report;
  report<<"{\"schema\":1,\"phase\":\"ram-handoff\",\"commit\":\""<<commit()
      <<"\",\"source_process\":"<<GetCurrentProcessId()<<",\"volume_serial\":"<<serial
      <<",\"idle_copy_steps\":"<<copy_steps<<",\"stale_candidate_rejected\":true,\"repeat_suppressed\":true"
      <<",\"epoch\":2,\"user_bytes\":65609,\"raw_payload\":"<<raw_payload
      <<",\"compressed_payload\":"<<compressed_payload<<",\"generation\":"<<final_generation
      <<",\"locked_peak\":"<<locked_ram_fixture::peak_locked_bytes.load()
      <<",\"locked_after\":0,\"contexts\":0,\"cpu_verified\":true,\"mounted\":true"
      <<",\"unmounted\":true,\"recovered_capacity_failure\":true,\"gpu\":false,\"complete\":true"
      <<",\"source_protocol\":\"external-client\",\"client_process\":"<<source_client_process
      <<",\"host_self_io_rejected\":true,\"client_flush_callback_observed\":true}";
  const auto body=report.str();
  require(body.size()<=report_cap,"RAM handoff report cap");
  const auto* first=reinterpret_cast<const std::byte*>(body.data());
  write_new(fixture.root/L"ram-handoff.json",std::vector<std::byte>(first,first+body.size()));
}
void namespace_client(const fs::path& mount,bool deleting) {
  const std::string_view profile=deleting?"delete":"mutations";
  mounted_identity(mount);
  stage=21;
  {
    Handle file(CreateFileW((mount/L"sample.bin").c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"extended target create");
    auto original=expected_data();original.resize(73);write_bytes(file.value,original);
    {
      Handle keep(CreateFileW((mount/L"keep.bin").c_str(),GENERIC_READ|GENERIC_WRITE,
          FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
      checked(keep.value!=INVALID_HANDLE_VALUE,"unrelated acknowledged file create");
      write_bytes(keep.value,std::vector<std::byte>(37,std::byte{0x4b}));
    }
    stage=22;
    if(deleting) {
      checked(DeleteFileW((mount/L"sample.bin").c_str()),"delete while original handle remains open");
      read_handle(file.value,original); // Pending/unlinked names must not redirect an owned inode.
    }else {
      LARGE_INTEGER offset{};offset.QuadPart=17;
      checked(SetFilePointerEx(file.value,offset,nullptr,FILE_BEGIN),"EOF shrink seek");
      checked(SetEndOfFile(file.value),"mounted EOF shrink");
      offset.QuadPart=89;checked(SetFilePointerEx(file.value,offset,nullptr,FILE_BEGIN),"EOF growth seek");
      checked(SetEndOfFile(file.value),"mounted EOF growth");
      checked(FlushFileBuffers(file.value),"mounted EOF explicit flush");
      read_handle(file.value,profile_data(profile));
      checked(MoveFileExW((mount/L"sample.bin").c_str(),(mount/L"renamed.bin").c_str(),0),"rename with held stable inode");
      BY_HANDLE_FILE_INFORMATION info{};checked(GetFileInformationByHandle(file.value,&info),"renamed stable identity");
      require(info.nFileIndexHigh==0&&info.nFileIndexLow==2,"rename changed owned inode");
      read_handle(file.value,profile_data(profile));
    }
  }
}
void namespace_probe(bool deleting,std::wstring_view token,std::uint32_t client) {
  require_probe_job();stage=20;Fixture fixture;const auto mount=fixture.root/L"mount",image=fixture.root/L"native.fltx";
  const std::string_view profile=deleting?"delete":"mutations";
  prepare_external_actor(client);
  source_fixture::Events protocol(false,std::wstring(token));
  auto adapter=flitzfs::WinFspNativeWritable::create_new_hosted(
      image,identity(),{flitzfs::StoreCompressionMode::automatic,6,true},image_cap);
  const auto* observer=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"extended namespace mount");
  self_open_probe(session,observer,mount);
  stage=21;protocol.signal(source_fixture::Phase::ready);protocol.wait_written();
  external_origin_proof(session);
  stage=23;finish_session(session,mount);
  auto view=flitzfs::NativeFilesystemSnapshot::open(flitzfs::ObjectStoreSnapshot::open_file(image));view.verify_all();
  extended_report(fixture,profile,"state",GetCurrentProcessId(),view,0);
}

void wait_for_supervised_termination(flitzfs::WinFspNativeSession& session) {
  const auto deadline=GetTickCount64()+30000;
  while(GetTickCount64()<deadline) {
    require(!session.requires_offline()&&!session.dispatcher_stopped(),
        "source dispatcher failed before supervised termination");
    Sleep(20); // Atomic health only: no storage/GPU/probing work after acknowledgement.
  }
  throw std::runtime_error("supervisor did not terminate acknowledged helper");
}
void restart_client(const fs::path& mount) {
  mounted_identity(mount);
  {
    Handle file(CreateFileW((mount/L"sample.bin").c_str(),GENERIC_READ|GENERIC_WRITE,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"restart source create");
    write_bytes(file.value,expected_data());read_handle(file.value,expected_data());stage=51;
  }
}
void restart_source(std::wstring_view token,std::uint32_t client) {
  require_probe_job();stage=50;Fixture fixture;const auto mount=fixture.root/L"mount",image=fixture.root/L"native.fltx";
  prepare_external_actor(client);
  source_fixture::Events protocol(false,std::wstring(token));
  auto adapter=flitzfs::WinFspNativeWritable::create_new_hosted(
      image,identity(),{flitzfs::StoreCompressionMode::automatic,6,true},image_cap);
  const auto* observer=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"restart source mount");
  self_open_probe(session,observer,mount);
  protocol.signal(source_fixture::Phase::ready);protocol.wait_written();external_origin_proof(session);
  finish_session(session,mount);
  auto view=flitzfs::NativeFilesystemSnapshot::open(flitzfs::ObjectStoreSnapshot::open_file(image));view.verify_all();
  extended_report(fixture,"restart","state",GetCurrentProcessId(),view,0);
}
void append_continuation(const Fixture& fixture,const std::string& original,std::string_view profile,
    std::uint32_t source_process,const flitzfs::NativeFilesystemSnapshot& view) {
  const auto canonical=extended_text(profile,"verify",source_process,0,view,0);
  const auto* data=reinterpret_cast<const std::byte*>(canonical.data());
  const auto* ack=reinterpret_cast<const std::byte*>(original.data());
  std::ostringstream out;out.imbue(std::locale::classic());
  out<<"\n{\"schema\":1,\"profile\":\""<<profile<<"\",\"phase\":\"continued\",\"commit\":\""<<commit()
      <<"\",\"source_process\":"<<source_process<<",\"observer_process\":"<<GetCurrentProcessId()
      <<",\"source_ack_digest\":\""<<hex_digest({ack,original.size()})
      <<"\",\"continued_state_digest\":\""<<hex_digest({data,canonical.size()})
      <<"\",\"generation\":"<<view.storage_info().generation<<",\"namespace_sequence\":"<<view.sequence()
      <<",\"image_bytes\":"<<view.storage_info().physical_end<<"}\n";
  const auto extra=out.str();require(original.size()+extra.size()<=report_cap,"continuation report budget");
  Handle file(CreateFileW((fixture.root/L"state.json").c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,
      OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));checked(file.value!=INVALID_HANDLE_VALUE,"exclusive continuation receipt");
  require(owned_report_size(file.value)==original.size(),"continuation receipt size changed");
  require(read_report_text(file.value,original.size())==original,"source acknowledgement changed");
  DWORD wrote=0;checked(WriteFile(file.value,extra.data(),static_cast<DWORD>(extra.size()),&wrote,nullptr),"append continuation receipt");
  require(wrote==extra.size(),"short continuation receipt");checked(FlushFileBuffers(file.value),"continuation receipt flush");
}
void continuation_client(const fs::path& mount) {
  mounted_identity(mount);
  require(read_all(mount/L"sample.bin",expected_data().size())==expected_data(),"remounted original bytes");
  {
    Handle file(CreateFileW((mount/L"continued.bin").c_str(),GENERIC_READ|GENERIC_WRITE,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"new continuation file");
    write_bytes(file.value,continuation_data());read_handle(file.value,continuation_data());
  }
}
void restart_resume(std::uint32_t source_process,bool killed,std::wstring_view token,std::uint32_t client) {
  require_probe_job();prepare_external_actor(client);
  source_fixture::Events protocol(false,std::wstring(token));
  stage=52;Fixture fixture(source_process);const auto image=fixture.root/L"native.fltx";
  require_removed(fixture.root/L"mount");const std::string_view profile=killed?"crash-restart":"restart";
  const auto original=read_state(fixture.root);std::uint64_t generation=0;
  {
    auto view=flitzfs::NativeFilesystemSnapshot::open(flitzfs::ObjectStoreSnapshot::open_file(image));view.verify_all();
    const auto expected=extended_text(profile,killed?"ack":"state",source_process,source_process,view,killed?1U:0U);
    require(original==expected,"restart source checkpoint differs from exact acknowledgement");
    generation=view.storage_info().generation;
  } // Drop the read-only handle BEFORE acquiring the exclusive writer lease.
  auto adapter=flitzfs::WinFspNativeWritable::resume_retired_hosted(
      image,identity(),generation,{flitzfs::StoreCompressionMode::automatic,6,true},image_cap);
  stage=53;const auto mount=fixture.root/L"remount";
  const auto* observer=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"persisted writable remount");
  self_open_probe(session,observer,mount,false);
  protocol.signal(source_fixture::Phase::ready);protocol.wait_written();external_origin_proof(session);
  stage=54;finish_session(session,mount);
  auto view=flitzfs::NativeFilesystemSnapshot::open(flitzfs::ObjectStoreSnapshot::open_file(image));view.verify_all();
  require(view.storage_info().generation>generation,"continuation did not publish a new checkpoint");
  append_continuation(fixture,original,profile,source_process,view);
}
void crash_source(std::wstring_view token,std::uint32_t client_process,std::string_view profile) {
  require_probe_job();stage=30;
  require(client_process&&client_process!=GetCurrentProcessId()&&
      (profile=="crash"||profile=="crash-restart"),"external source identity/profile");
  source_client_process=client_process;source_guard.expected.store(client_process,std::memory_order_release);
  source_fixture::Events protocol(false,std::wstring(token));
  Fixture fixture;const auto mount=fixture.root/L"mount",image=fixture.root/L"native.fltx";
  auto adapter=flitzfs::WinFspNativeWritable::create_new_hosted(
      image,identity(),{flitzfs::StoreCompressionMode::automatic,6,true},image_cap);
  auto* observer=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"external source mount");
  self_open_probe(session,observer,mount);
  stage=31;protocol.signal(source_fixture::Phase::ready);protocol.wait_written();
  require(source_guard.observed.load(std::memory_order_acquire)==client_process&&
      source_guard.flush_succeeded.load(std::memory_order_acquire)>0&&
      session.stats().contexts==1&&!session.requires_offline()&&!session.dispatcher_stopped(),
      "external client/flush/context proof missing");
  {
    auto view=observer->snapshot();view.verify_all();
    extended_report(fixture,profile,"ack",GetCurrentProcessId(),view,session.stats().contexts);
  }
  stage=32;protocol.signal(source_fixture::Phase::ack);
  // No source process ever holds the mounted client file. The controller keeps
  // that file open until this exact host AND its supervisor have retired.
  wait_for_supervised_termination(session);
}
void extended_verify(std::uint32_t source_process,std::string_view profile,std::uint32_t resumer_process=0) {
  require_probe_job();stage=40;Fixture fixture(source_process);require_removed(fixture.root/L"mount");
  if(restart_profile(profile))require_removed(fixture.root/L"remount");
  auto view=flitzfs::NativeFilesystemSnapshot::open(
      flitzfs::ObjectStoreSnapshot::open_file(fixture.root/L"native.fltx"));view.verify_all();
  require(fs::file_size(fixture.root/L"native.fltx")<=image_cap,"recovered extended image cap");
  extended_report(fixture,profile,"verify",source_process,view,0,resumer_process);
}
void emit_extended(std::uint32_t source_process,std::string_view profile,std::string_view phase) {
  Fixture fixture(source_process);const auto path=fixture.root/(phase=="verify"?L"state-verify.json":L"state.json");
  const auto file=open_owned_report(path);
  const auto text=read_report_text(file.value,owned_report_size(file.value));
  require(text.find("\"commit\":\""+commit()+"\"")!=text.npos&&
      text.find("\"profile\":\""+std::string(profile)+"\"")!=text.npos&&
      text.find("\"phase\":\""+std::string(phase)+"\"")!=text.npos,"extended evidence source/phase");
  require(fs::file_size(fixture.root/L"native.fltx")+fs::file_size(fixture.root/L"state.json")+
      (phase=="verify"?fs::file_size(fixture.root/L"state-verify.json"):0)<=image_cap+2*report_cap,
      "extended aggregate fixture cap");
  std::cout<<"Windows writable extended evidence: "<<text<<"\n";
}
struct ExternalRam {
  ram_client_fixture::Channel channel{true};
  std::unique_ptr<source_fixture::Child> child;
  flitzfs::ProcessResult result;
  explicit ExternalRam(const fs::path& executable) {
    child=std::make_unique<source_fixture::Child>(executable,
        std::vector<std::wstring>{L"--ram-handoff-child",channel.token(),std::to_wstring(GetCurrentProcessId())},
        flitzfs::ProcessBudget{128,2000,30000});
    // The first actual request also proves host readiness; no synthetic data
    // operation starts until the exact child has created its fresh mount.
    const auto first=channel.next(child->result_event());
    require(first==ram_client_fixture::Step::initial&&child->process_id()&&
        child->process_id()!=GetCurrentProcessId(),"RAM source/client readiness or alias");
    Fixture fixture(child->process_id());RamClient client(fixture.root/L"mount");
    client.perform(first);channel.acknowledge(first);
    while(!channel.complete()) {
      const auto step=channel.next(child->result_event());
      client.perform(step);channel.acknowledge(step);
    }
    require(client.finished&&channel.copy_rounds()>0,"RAM client did not close before completion");
    result=child->result();
    if(result.process_id!=child->process_id()||!result.exit_confirmed||result.timed_out||
        result.cancelled||result.exit_code||!child->retirement_confirmed()) {
      throw std::runtime_error("RAM exact source/supervisor exit="+std::to_string(result.exit_code)+
          " stage="+std::to_string(result.exit_code>>16U)+" detail="+std::to_string(result.exit_code&0xffffU)+
          " confirmed="+std::to_string(result.exit_confirmed)+" timed_out="+std::to_string(result.timed_out)+
          " cancelled="+std::to_string(result.cancelled)+" retired="+std::to_string(child->retirement_confirmed())+
          " peak_commit="+std::to_string(result.peak_committed_bytes));
    }
    require(source_fixture::cleanup_ok.load(),"RAM client protocol cleanup");
    std::cout<<"ram_client source="<<child->process_id()<<" client="<<GetCurrentProcessId()
        <<" copy_reads="<<channel.copy_rounds()<<" exit_confirmed="<<result.exit_confirmed<<"\n";
  }
};
void dense_admission_client(const fs::path& mount);
struct ExternalOrderedSource {
  source_fixture::Events protocol{true};
  std::unique_ptr<source_fixture::Child> child;
  flitzfs::ProcessResult written;
  ExternalOrderedSource(const fs::path& executable,std::string_view profile) {
    require(profile=="basic"||profile=="mutations"||profile=="delete"||profile=="restart"||
        profile=="dense-admission","ordered external profile");
    const auto client=GetCurrentProcessId();
    const auto mode=profile=="basic"?L"--write-child":profile=="delete"?L"--delete-child":
        profile=="restart"?L"--restart-source-child":profile=="dense-admission"?L"--dense-admission-child":L"--mutations-child";
    child=std::make_unique<source_fixture::Child>(executable,
        std::vector<std::wstring>{mode,protocol.token(),std::to_wstring(client)},
        flitzfs::ProcessBudget{128,2000,30000});
    child->await(protocol,source_fixture::Phase::ready);
    require(child->process_id()&&child->process_id()!=client,"ordered source/client alias");
    Fixture fixture(child->process_id());const auto mount=fixture.root/L"mount";
    if(profile=="basic")basic_client(mount);
    else if(profile=="restart")restart_client(mount);
    else if(profile=="dense-admission")dense_admission_client(mount);
    else namespace_client(mount,profile=="delete");
    // All actual client handles are closed before authorizing ordered stop.
    protocol.signal(source_fixture::Phase::written);
    written=child->result();
    require(written.process_id==child->process_id()&&written.exit_confirmed&&
        !written.timed_out&&!written.cancelled&&written.exit_code==0&&child->retirement_confirmed(),
        "ordered external source exact retirement failed");
    require(source_fixture::cleanup_ok.load(),"ordered external protocol cleanup");
  }
};
struct ExternalResumer {
  source_fixture::Events protocol{true};
  std::unique_ptr<source_fixture::Child> child;
  flitzfs::ProcessResult resumed;
  ExternalResumer(const fs::path& executable,std::uint32_t source,bool killed) {
    child=std::make_unique<source_fixture::Child>(executable,
        std::vector<std::wstring>{killed?L"--crash-resume-child":L"--resume-child",
            std::to_wstring(source),protocol.token(),std::to_wstring(GetCurrentProcessId())},
        flitzfs::ProcessBudget{128,2000,30000});
    child->await(protocol,source_fixture::Phase::ready);
    require(child->process_id()&&child->process_id()!=source&&
        child->process_id()!=GetCurrentProcessId(),"resumer actor alias");
    Fixture fixture(source);continuation_client(fixture.root/L"remount");
    protocol.signal(source_fixture::Phase::written);
    resumed=child->result();
    require(resumed.process_id==child->process_id()&&resumed.exit_confirmed&&
        !resumed.timed_out&&!resumed.cancelled&&resumed.exit_code==0&&child->retirement_confirmed(),
        "external resumer exact retirement failed");
    require(source_fixture::cleanup_ok.load(),"external resumer protocol cleanup");
  }
};
struct ExternalSource {
  source_fixture::Events protocol{true};
  std::unique_ptr<source_fixture::Child> child;
  flitzfs::ProcessResult written;
  ExternalSource(const fs::path& executable,std::string_view profile) {
    stage=60;const auto client=GetCurrentProcessId();
    const auto mode=profile=="crash-restart"?L"--crash-restart-source-child":L"--crash-child";
    child=std::make_unique<source_fixture::Child>(executable,
        std::vector<std::wstring>{mode,protocol.token(),std::to_wstring(client)},
        flitzfs::ProcessBudget{128,2000,15000});
    child->await(protocol,source_fixture::Phase::ready);
    require(child->process_id()&&child->process_id()!=client,"source/client process alias");
    Fixture fixture(child->process_id());const auto mount=fixture.root/L"mount";mounted_identity(mount);
    const auto client_path=mount/L"sample.bin";
    source_fixture::Handle file(CreateFileW(client_path.c_str(),GENERIC_READ|GENERIC_WRITE,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
    checked(file.value&&file.value!=INVALID_HANDLE_VALUE,"external client create");
    write_bytes(file.value,expected_data());read_handle(file.value,expected_data());
    protocol.signal(source_fixture::Phase::written);
    child->await(protocol,source_fixture::Phase::ack);
    written=child->result();
    require(written.process_id==child->process_id()&&written.exit_confirmed&&
        written.timed_out&&!written.cancelled&&written.exit_code==ERROR_TIMEOUT&&
        child->retirement_confirmed(),"external source exact retirement failed");
    require(file.close(),"external client handle retirement failed");
    require(source_fixture::cleanup_ok.load(),"source protocol cleanup failed");
  }
};
void run_extended(const fs::path& executable,std::string_view profile) {
  const bool crash=profile=="crash"||profile=="crash-restart";flitzfs::ProcessBudget budget;budget.timeout_ms=crash?15000:30000;
  const std::wstring child=profile=="crash-restart"?L"--crash-restart-source-child":profile=="restart"?L"--restart-source-child":
      crash?L"--crash-child":profile=="delete"?L"--delete-child":L"--mutations-child";
  std::unique_ptr<ExternalSource> external;
  std::unique_ptr<ExternalOrderedSource> ordered;
  flitzfs::ProcessResult written;
  if(crash){external=std::make_unique<ExternalSource>(executable,profile);written=external->written;}
  else if(profile=="mutations"||profile=="delete"||profile=="restart") {
    ordered=std::make_unique<ExternalOrderedSource>(executable,profile);written=ordered->written;
  } else written=flitzfs::run_bounded_process(executable,{child},budget);
  std::cout<<"extended_writer profile="<<profile<<" exit="<<written.exit_code<<" stage="<<(written.exit_code>>16U)
      <<" detail="<<(written.exit_code&0xffffU)<<" timed_out="<<written.timed_out<<" cancelled="<<written.cancelled
      <<" exit_confirmed="<<written.exit_confirmed<<" peak_commit_bytes="<<written.peak_committed_bytes<<"\n";
  require(written.process_id&&written.exit_confirmed&&!written.cancelled&&
      (crash?(written.timed_out&&written.exit_code==ERROR_TIMEOUT):(!written.timed_out&&written.exit_code==0)),
      "extended writer/termination proof failed");emit_extended(written.process_id,profile,crash?"ack":"state");
  budget.timeout_ms=30000;std::uint32_t resumer_process=0;
  std::unique_ptr<ExternalResumer> resumer;
  if(restart_profile(profile)) {
    resumer=std::make_unique<ExternalResumer>(executable,written.process_id,crash);
    const auto resumed=resumer->resumed;
    std::cout<<"extended_resumer profile="<<profile<<" exit="<<resumed.exit_code
        <<" stage="<<(resumed.exit_code>>16U)<<" detail="<<(resumed.exit_code&0xffffU)
        <<" timed_out="<<resumed.timed_out<<" cancelled="<<resumed.cancelled
        <<" exit_confirmed="<<resumed.exit_confirmed<<" peak_commit_bytes="<<resumed.peak_committed_bytes<<"\n";
    require(resumed.process_id&&resumed.exit_confirmed&&!resumed.timed_out&&!resumed.cancelled&&resumed.exit_code==0,
        "supervised persisted writable continuation failed");
    resumer_process=resumed.process_id;
  }
  const std::wstring verifier=profile=="crash-restart"?L"--crash-restart-verify-child":profile=="restart"?L"--restart-verify-child":crash?L"--crash-verify-child":profile=="delete"?L"--delete-verify-child":L"--mutations-verify-child";
  std::vector<std::wstring> verify_arguments{verifier,std::to_wstring(written.process_id)};
  if(restart_profile(profile))verify_arguments.push_back(std::to_wstring(resumer_process));
  if(crash||ordered)verify_arguments.push_back(std::to_wstring(GetCurrentProcessId()));
  const auto verified=flitzfs::run_bounded_process(executable,verify_arguments,budget);
  std::cout<<"extended_verifier profile="<<profile<<" exit="<<verified.exit_code<<" stage="<<(verified.exit_code>>16U)
      <<" detail="<<(verified.exit_code&0xffffU)<<" timed_out="<<verified.timed_out<<" cancelled="<<verified.cancelled
      <<" exit_confirmed="<<verified.exit_confirmed<<" peak_commit_bytes="<<verified.peak_committed_bytes<<"\n";
  require(verified.process_id&&verified.exit_confirmed&&!verified.timed_out&&!verified.cancelled&&verified.exit_code==0,
      "independent extended CPU verification failed");emit_extended(written.process_id,profile,"verify");
}

// These modes are admitted only inside the disposable Windows Sandbox fixture.
// The normal probe and the application never arm this byte-I/O wrapper.
void require_cut_guest() {
  DWORD type=0,size=sizeof(type);
  require(RegGetValueW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Control",L"ContainerType",
      RRF_RT_REG_DWORD,nullptr,&type,&size)==ERROR_SUCCESS && type==4,"Publication cuts require Windows Sandbox");
  const auto nonce=environment(L"FLITZFS_DISPOSABLE_GUEST_MOUNT");
  require(source_fixture::valid_token(nonce),"Publication cut guest nonce");
  const auto parent=L"C:\\FlitzFS-guest-"+nonce+L"\\mount-parent";
  require(environment(L"RUNNER_TEMP")==parent,"Publication cut runner directory is outside the guest fixture");
  wchar_t temp[MAX_PATH]{};
  const auto length=GetTempPath2W(static_cast<DWORD>(std::size(temp)),temp);
  require(length<std::size(temp) && std::wstring_view(temp,length)==parent+L"\\","Publication cut temporary directory differs");
}

enum class PublicationCut {before_commit,after_first_copy,after_second_copy};
enum class PublicationOperation {write,shrink,rename,image_switch,mapped_write};
constexpr std::array cut_points{PublicationCut::before_commit,PublicationCut::after_first_copy,
    PublicationCut::after_second_copy};
constexpr std::array<std::wstring_view,3> cut_names{L"before-payload-flush",L"after-first-root",L"after-second-root"};
constexpr std::array<std::wstring_view,5> operation_names{L"write",L"eof-shrink",L"rename",L"image-switch",L"mapped-write"};
constexpr std::array<std::wstring_view,3> selector_cut_names{
    L"before-first-selector-write",L"after-first-selector-flush",L"after-second-selector-flush"};
enum class SealedBoundary {
  before_workspace_reclaim,after_workspace_flush,before_candidate_flush,
  before_first_write,before_first_flush,after_first_flush,before_second_write,before_second_flush,after_second_flush,
  live,stale
};
constexpr std::array<std::wstring_view,11> sealed_boundaries{
    L"before-workspace-reclaim",L"after-workspace-flush",L"before-candidate-flush",
    L"before-first-selector-write",L"before-first-selector-flush",L"after-first-selector-flush",
    L"before-second-selector-write",L"before-second-selector-flush",L"after-second-selector-flush",
    L"live-handoff",L"stale-candidate"};
constexpr auto cut_bytes=8192U;
constexpr auto cut_shrunk_bytes=3751U;
constexpr auto cut_mapped_offset=1536U;
constexpr auto cut_mapped_bytes=512U;
constexpr unsigned cut_neighbors=32;
constexpr unsigned cut_recreated_neighbor=7;
constexpr flitzfs::PagedStoreLimits cut_write_limits{8ULL*1024*1024};
// Create, write and cleanup each leave append history in the isolated fixture.
constexpr flitzfs::PagedStoreLimits cut_metadata_limits{
    cut_write_limits.maximum_physical_bytes+cut_neighbors*16*flitzfs::kStoreCommitUnit};
constexpr flitzfs::StoreIoContract cut_contract{static_cast<std::uint32_t>(flitzfs::kStoreCommitUnit),true};
constexpr flitzfs::StoreIoContract selector_contract{cut_contract.write_failure_unit_bytes,true,true};
constexpr flitzfs::PagedStoreLimits selector_limits{16ULL*1024*1024};
constexpr auto selector_alternate_offset=flitzfs::kNativeVolumeFileImageOffset+selector_limits.maximum_physical_bytes;
constexpr flitzfs::StoreCompressionOptions cut_compression{flitzfs::StoreCompressionMode::raw,1,false};
std::vector<std::byte> cut_data(unsigned salt) {
  std::vector<std::byte> bytes(cut_bytes);
  for(std::size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<std::byte>((i/31+i%251+salt)%256);
  return bytes;
}
std::array<std::byte,cut_mapped_bytes> mapped_patch(unsigned salt) noexcept {
  std::array<std::byte,cut_mapped_bytes> bytes{};
  for(std::size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<std::byte>((i*29+salt)%256);
  return bytes;
}
std::vector<std::byte> cut_mapped_data(unsigned original,unsigned salt) {
  auto bytes=cut_data(original);
  const auto patch=mapped_patch(salt);
  std::copy(patch.begin(),patch.end(),bytes.begin()+cut_mapped_offset);
  return bytes;
}
flitzfs::StoreIdentity cut_volume_identity(DWORD owner) {
  auto volume=identity();
  for(unsigned i=0;i<4;++i)volume[4+i]=static_cast<std::byte>((owner>>(8*i))&0xffU);
  return volume;
}

constexpr unsigned dense_admission_salt=205;
using GrowthAdmission=flitzfs::detail::VolumeFileGrowthAdmission;
using DenseAdmissionRecord=std::array<std::uint64_t,3>;

// Attribute admissions to the exact Write callback. Other requests can admit
// growth on the same backing even during an isolated client trace.
class DenseAdmissionObserver final:public flitzfs::detail::VolumeFileObserver {
 public:
  static thread_local DenseAdmissionObserver* active;
  bool matches(PVOID data,UINT64 offset,ULONG bytes,BOOLEAN append,BOOLEAN constrained) const noexcept {
    return !offset && !append && !constrained && data && bytes==expected_.size() &&
        std::ranges::equal(expected_,std::span(static_cast<const std::byte*>(data),bytes));
  }
  bool claim() noexcept {return !claimed_.exchange(true,std::memory_order_acq_rel);}
  void after_growth_admission(GrowthAdmission value) noexcept override {
    if(active==this && (!peak_ || value.admitted_end>peak_->admitted_end))peak_=value;
  }
  void before_write(std::uint64_t,std::size_t) override {}
  void after_flush() override {}
  void before_reclaim(std::uint64_t,std::uint64_t) override {}
  void complete(NTSTATUS status,const ULONG* written) noexcept {
    completed_.store(status==STATUS_SUCCESS && written && *written==expected_.size(),std::memory_order_release);
  }
  std::optional<GrowthAdmission> acknowledged() const noexcept {
    return completed_.load(std::memory_order_acquire)?peak_:std::nullopt;
  }
 private:
  const std::vector<std::byte> expected_=cut_data(dense_admission_salt);
  std::atomic<bool> claimed_{false},completed_{false};
  std::optional<GrowthAdmission> peak_;
};
thread_local DenseAdmissionObserver* DenseAdmissionObserver::active=nullptr;
DenseAdmissionObserver* dense_admission_observer=nullptr;

NTSTATUS dense_admission_write(FSP_FILE_SYSTEM* fs,PVOID context,PVOID buffer,UINT64 offset,ULONG length,
    BOOLEAN append,BOOLEAN constrained,PULONG written,FSP_FSCTL_FILE_INFO* info) noexcept {
  const auto write=source_guard.original->Write;
  auto& observed=*dense_admission_observer;
  if(!observed.matches(buffer,offset,length,append,constrained))
    return write(fs,context,buffer,offset,length,append,constrained,written,info);
  if(!observed.claim())return STATUS_INVALID_DEVICE_STATE;
  DenseAdmissionObserver::active=&observed;
  const auto status=write(fs,context,buffer,offset,length,append,constrained,written,info);
  DenseAdmissionObserver::active=nullptr;
  observed.complete(status,written);
  return status;
}

void dense_admission_source(std::wstring_view token,std::uint32_t client) {
  require_probe_job();
  Fixture fixture;
  const auto mount=fixture.root/L"mount",path=fixture.root/L"dense-admission.flfs";
  prepare_external_actor(client);
  source_fixture::Events protocol(false,std::wstring(token));
  const auto capture=std::make_shared<DenseAdmissionObserver>();
  dense_admission_observer=capture.get();
  source_guard.write_hook=dense_admission_write;
  const auto volume=cut_volume_identity(GetCurrentProcessId());
  auto image=volume;
  image.back()^=std::byte{1};
  auto backing=flitzfs::detail::new_observed_volume_file(path,cut_contract,image_cap,capture);
  auto adapter=flitzfs::WinFspNativeWritable::create_file_volume(std::move(backing),volume,image,cut_write_limits,
      cut_compression,image_cap);
  const auto* view=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"Dense admission fixture mount");
  self_open_probe(session,view,mount);
  protocol.signal(source_fixture::Phase::ready);
  protocol.wait_written();
  external_origin_proof(session);
  finish_session(session,mount);
  const auto admitted=capture->acknowledged();
  require(admitted.has_value(),"No provider admission for the acknowledged Write callback");
  const DenseAdmissionRecord receipt{admitted->current_end,admitted->admitted_end,admitted->available_growth};
  const auto bytes=std::as_bytes(std::span(receipt));
  write_new(fixture.root/L"dense-admission.bin",{bytes.begin(),bytes.end()});
}

void dense_admission_client(const fs::path& mount) {
  mounted_identity(mount);
  const auto expected=cut_data(dense_admission_salt);
  const auto target=mount/L"payload.bin";
  {
    Handle file(CreateFileW(target.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,
        FILE_FLAG_NO_BUFFERING|FILE_FLAG_WRITE_THROUGH,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"Create unbuffered dense admission payload");
    alignas(4096) std::array<std::byte,cut_bytes> bytes{};
    std::ranges::copy(expected,bytes.begin());
    DWORD accepted=0;
    checked(WriteFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&accepted,nullptr),"Dense admission WriteFile");
    require(accepted==bytes.size(),"Dense admission client acknowledgement length");
    checked(FlushFileBuffers(file.value),"Dense admission client FlushFileBuffers");
  }
  require(read_all(target,expected.size())==expected,"Acknowledged dense admission payload differed on client reopen");
}

void run_dense_admission(const fs::path& executable) {
  const ExternalOrderedSource source(executable,"dense-admission");
  const auto process=source.written.process_id;
  const Fixture fixture(process);
  const auto receipt=open_owned_report(fixture.root/L"dense-admission.bin");
  DenseAdmissionRecord record{};
  require(owned_report_size(receipt.value)==sizeof(record),"Unexpected dense admission report size");
  DWORD transferred=0;
  checked(ReadFile(receipt.value,record.data(),static_cast<DWORD>(sizeof(record)),&transferred,nullptr),"Read dense admission report");
  require(transferred==sizeof(record),"Incomplete dense admission report");
  const auto [file_end,admitted_end,growth]=record;
  require(file_end<admitted_end && admitted_end<=image_cap && admitted_end-file_end<=growth,
      "Acknowledged write disagreed with provider reserve or fixture capacity");
  const auto path=fixture.root/L"dense-admission.flfs";
  require_removed(fixture.root/L"mount");
  const auto final_end=fs::file_size(path);
  require(file_end<final_end && final_end<=admitted_end,"Retired file EOF disagreed with the observed admission peak");
  const auto independent=flitzfs::NativeVolumeFile::inspect(path,cut_volume_identity(process));
  const auto& reader=independent.filesystem();
  reader.verify_all();
  require(reader.list().size()==1 && reader.read("payload.bin",0,cut_bytes+1)==cut_data(dense_admission_salt),
      "Independent CPU reopen changed the acknowledged dense payload");
  std::cout<<"mounted_dense_admission commit="<<commit()<<" source="<<process<<" client="<<GetCurrentProcessId()
      <<" admission_eof="<<file_end<<" admitted_end="<<admitted_end<<" final_eof="<<final_end<<" available_growth="<<growth
      <<" acknowledged_bytes="<<cut_bytes<<" flush=1 independent_cpu=exact retired=1\n";
}

using RetirementClock=std::chrono::steady_clock;
constexpr unsigned retirement_total_units=2,retirement_seed_writes=12,retirement_seed_salt=221;
constexpr std::size_t retirement_load_reads=128;
constexpr auto retirement_load_schedule=L"retirement-load-schedule.bin";
constexpr auto retirement_load_owner=L"retirement-load-owner.bin";
constexpr auto retirement_load_client=L"retirement-load-client.bin";
constexpr auto retirement_mixed_client=L"retirement-mixed-client.bin";
constexpr auto retirement_write_owner=L"retirement-write-owner.bin";
constexpr auto retirement_write_client=L"retirement-write-client.bin";
constexpr auto retirement_pressure_owner=L"retirement-pressure-owner.bin";
constexpr auto retirement_pressure_client=L"retirement-pressure-client.bin";
constexpr auto retirement_pressure_close_owner=L"retirement-pressure-close-owner.bin";
constexpr auto retirement_pressure_close_client=L"retirement-pressure-close-client.bin";
constexpr unsigned retirement_data_units=2,retirement_cleanup_units=4;
constexpr unsigned retirement_mixed_epochs=3;
constexpr std::size_t retirement_mixed_read_split=retirement_load_reads/2;
constexpr std::size_t retirement_write_bytes=cut_bytes/2;
std::uint64_t retirement_ns(RetirementClock::time_point begin,RetirementClock::time_point end=RetirementClock::now()) {
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(end-begin).count());
}
std::uint64_t retirement_tick() {
  LARGE_INTEGER count{};
  checked(QueryPerformanceCounter(&count),"query mounted retirement counter");
  require(count.QuadPart>0,"invalid mounted retirement counter");
  return static_cast<std::uint64_t>(count.QuadPart);
}
std::uint64_t retirement_frequency() {
  LARGE_INTEGER frequency{};
  checked(QueryPerformanceFrequency(&frequency),"query mounted retirement frequency");
  require(frequency.QuadPart>=1000&&frequency.QuadPart<=1'000'000'000,"unsupported retirement timer frequency");
  return static_cast<std::uint64_t>(frequency.QuadPart);
}
class RetirementLoadTimer final {
 public:
  RetirementLoadTimer():timer_(CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
      TIMER_MODIFY_STATE|SYNCHRONIZE)),frequency_(retirement_frequency()) {
    checked(timer_.value!=nullptr,"create mounted retirement timer");
  }
  std::uint64_t frequency() const noexcept {return frequency_;}
  void wait_until(std::uint64_t deadline) const {
    for(auto now=retirement_tick();now<deadline;now=retirement_tick()) {
      const auto remaining=deadline-now;
      require(remaining<=5*frequency_,"mounted retirement deadline exceeds timer budget");
      const auto hundred_ns=(remaining*10'000'000+frequency_-1)/frequency_;
      LARGE_INTEGER due{};
      due.QuadPart=-static_cast<LONGLONG>(hundred_ns);
      checked(SetWaitableTimer(timer_.value,&due,0,nullptr,nullptr,FALSE),"arm mounted retirement timer");
      require(WaitForSingleObject(timer_.value,5000)==WAIT_OBJECT_0,"mounted retirement timer deadline");
    }
  }
 private:
  Handle timer_;
  std::uint64_t frequency_=0;
};
struct RetirementLoadInterval {std::uint64_t begin=0,end=0;};
struct RetirementLoadSchedule {std::uint64_t origin=0,frequency=0;};
struct RetirementLoadOwnerTurn {
  RetirementLoadInterval turn;
  std::array<RetirementLoadInterval,2> flushes{};
};
struct RetirementLoadOwnerReceipt {
  std::array<char,40> source_commit{};
  std::uint64_t schema=1,source=0,client=0,units=0,retired=0,image_end=0,scan_turns=0,scan_work=0,busy_turns=0;
  RetirementLoadSchedule schedule;
  std::array<RetirementLoadOwnerTurn,retirement_total_units> turns{};
};
struct RetirementLoadRead {
  std::uint64_t offset=0;
  RetirementLoadInterval read;
};
struct RetirementLoadClientReceipt {
  std::array<char,40> source_commit{};
  std::array<char,64> payload_digest{};
  std::uint64_t schema=1,source=0,client=0,units=0,image_end=0;
  RetirementLoadSchedule schedule;
  std::array<RetirementLoadRead,retirement_load_reads> reads{};
};
struct RetirementLoadWrite {
  std::uint64_t offset=0;
  RetirementLoadInterval write,flush;
};
struct RetirementMixedReceipt {
  std::uint64_t schema=1,epoch=0,position=0,recovered_checkpoint=0,recovered_sequence=0;
  std::array<RetirementLoadWrite,2> writes{};
};
struct RetirementWriteOwnerReceipt {
  std::array<char,40> source_commit{};
  std::uint64_t schema=1,source=0,client=0,units=0,retired=0,image_before=0,frequency=0,fences=0,flush_callbacks=0;
  RetirementLoadOwnerTurn final_turn;
  std::uint64_t released=0,queued=0,callback_begin=0,callback_end=0;
};
struct RetirementWriteClientReceipt {
  std::array<char,40> source_commit{};
  std::array<char,64> payload_digest{};
  std::uint64_t schema=1,source=0,client=0,units=0,frequency=0,image_end=0,checkpoint=0,sequence=0,offset=0,bytes=0;
  RetirementLoadInterval write,flush;
};
static_assert(sizeof(RetirementLoadOwnerReceipt)==40+23*sizeof(std::uint64_t));
static_assert(sizeof(RetirementLoadClientReceipt)==104+(7+3*retirement_load_reads)*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<RetirementLoadSchedule>);
static_assert(std::has_unique_object_representations_v<RetirementLoadOwnerReceipt>);
static_assert(std::has_unique_object_representations_v<RetirementLoadClientReceipt>);
static_assert(sizeof(RetirementMixedReceipt)==15*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<RetirementMixedReceipt>);
static_assert(sizeof(RetirementWriteOwnerReceipt)==40+19*sizeof(std::uint64_t));
static_assert(sizeof(RetirementWriteClientReceipt)==104+14*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<RetirementWriteOwnerReceipt>);
static_assert(std::has_unique_object_representations_v<RetirementWriteClientReceipt>);

template<class Record> void write_retirement_record(const fs::path& path,const Record& receipt) {
  const auto bytes=std::as_bytes(std::span(&receipt,1));
  write_new(path,{bytes.begin(),bytes.end()});
}
template<class Record> Record read_retirement_record(const fs::path& path) {
  Record receipt{};
  const auto file=open_owned_report(path);
  require(owned_report_size(file.value)==sizeof(receipt),"mounted retirement receipt size");
  DWORD received=0;
  checked(ReadFile(file.value,&receipt,static_cast<DWORD>(sizeof(receipt)),&received,nullptr),
      "read mounted retirement receipt");
  require(received==sizeof(receipt),"incomplete mounted retirement receipt");
  return receipt;
}
class RetirementExchange final {
 public:
  RetirementExchange(bool client,std::wstring_view base) {
    require(source_fixture::valid_token(base),"retirement foreground protocol token");
    source_fixture::Local acl;
    if(client)source_fixture::owner_security(acl);
    SECURITY_ATTRIBUTES security{sizeof(security),acl.value,FALSE};
    for(std::size_t i=0;i<events_.size();++i) {
      const auto name=L"Local\\FlitzFS.retirement."+std::wstring(base)+(i?L".complete":L".request");
      if(client) {
        SetLastError(ERROR_SUCCESS);
        events_[i].value=CreateEventW(&security,FALSE,FALSE,name.c_str());
        const auto error=GetLastError();
        checked(events_[i].value!=nullptr,"create retirement foreground event");
        require(error!=ERROR_ALREADY_EXISTS,"retirement foreground event collision");
      } else {
        events_[i].value=OpenEventW(i?SYNCHRONIZE:EVENT_MODIFY_STATE,FALSE,name.c_str());
        checked(events_[i].value!=nullptr,"open retirement foreground event");
      }
    }
  }
  void request() const {checked(SetEvent(events_[0].value),"release mounted retirement request");}
  void wait_for_request(source_fixture::Child& child) const {
    const HANDLE waits[]{child.result_event(),events_[0].value};
    const auto waited=WaitForMultipleObjects(2,waits,FALSE,5000);
    if(waited==WAIT_OBJECT_0+1)return;
    if(waited!=WAIT_OBJECT_0)child.request_cancel();
    const auto ended=child.result();
    throw std::runtime_error("mounted retirement request wait="+std::to_string(waited)+
        " source_exit="+std::to_string(ended.exit_code)+" source_stage="+std::to_string(ended.exit_code>>16U));
  }
  void acknowledge() const {checked(SetEvent(events_[1].value),"acknowledge mounted retirement request");}
  void wait_for_acknowledgement() const {
    require(WaitForSingleObject(events_[1].value,5000)==WAIT_OBJECT_0,"mounted retirement request completion deadline");
  }
 private:
  std::array<source_fixture::Handle,2> events_;
};

class MountedPressureObserver final:public flitzfs::detail::VolumeFileObserver {
 public:
  struct Calls {
    std::uint64_t reads=0,writes=0,admissions=0,fences=0,refusals=0;
    bool operator==(const Calls&) const=default;
  };
  explicit MountedPressureObserver(std::function<void()> before_ceiling={})
      :before_ceiling_(std::move(before_ceiling)){}
  void cap_growth(std::uint64_t end) {
    std::uint64_t open=UINT64_MAX;
    require(end && cap_.compare_exchange_strong(open,end),"pressure ceiling was already applied");
  }
  void restore_growth() {
    require(cap_.exchange(UINT64_MAX)!=UINT64_MAX,"pressure ceiling was never applied");
  }
  Calls calls() const noexcept {
    return {reads_.load(),writes_.load(),admissions_.load(),fences_.load(),refusals_.load()};
  }
  std::optional<std::uint64_t> growth_ceiling() const noexcept override {
    if(before_ceiling_)before_ceiling_();
    const auto cap=cap_.load();
    if(cap==UINT64_MAX)return {};
    return cap;
  }
  void before_growth_admission(bool refused) noexcept override {
    ++admissions_;
    if(refused)++refusals_;
  }
  void before_read() noexcept override {++reads_;}
  void before_write(std::uint64_t offset,std::size_t bytes) override {
    const auto cap=cap_.load();
    require(offset<=cap && bytes<=cap-offset,"write exceeded the mounted fixture ceiling");
    ++writes_;
  }
  void after_flush() noexcept override {++fences_;}
  void before_reclaim(std::uint64_t,std::uint64_t) override {throw std::runtime_error("unexpected sparse reclamation");}
 private:
  const std::function<void()> before_ceiling_;
  std::atomic<std::uint64_t> cap_{UINT64_MAX},reads_{0},writes_{0},admissions_{0},fences_{0},refusals_{0};
};

struct MountedPressureOwnerReceipt {
  std::array<char,40> commit{};
  std::uint64_t source=0,client=0,units=0,ceiling=0,before=0,retired=0,fences=0,remaining=0,
      refusals=0,sequence=0,flush_callbacks=0;
};
struct MountedPressureClientReceipt {
  std::array<char,40> commit{};
  std::array<char,64> digest{};
  std::uint64_t source=0,client=0,units=0,eof=0,checkpoint=0,sequence=0,first_error=0,second_error=0,acknowledged=0;
};
struct MountedPressureCloseOwnerReceipt {
  std::array<char,40> commit{};
  std::uint64_t source=0,client=0,before_write=0,before_change=0,after_write=0,after_change=0;
};
struct MountedPressureCloseClientReceipt {
  std::array<char,40> commit{};
  std::uint64_t source=0,client=0,write=0,change=0;
};
constexpr std::array<std::wstring_view,3> mounted_reaper_names{L"large.bin",L"small-a.bin",L"small-b.bin"};
constexpr std::array<std::string_view,3> native_reaper_names{"large.bin","small-a.bin","small-b.bin"};
constexpr std::array<unsigned,3> mounted_reaper_extents{129,65,65};
constexpr std::uint64_t mounted_reaper_batches=7;
constexpr std::array reaper_arrival_owner_names{L"reaper-pressure-arrival-owner.bin",L"reaper-pressure-repeat-owner.bin"};
constexpr std::array reaper_arrival_client_names{L"reaper-pressure-arrival-client.bin",L"reaper-pressure-repeat-client.bin"};
constexpr DWORD mounted_reaper_seed_ms=25000;
constexpr flitzfs::ProcessBudget mounted_reaper_process_budget{128,2000,40000};
static_assert(mounted_reaper_seed_ms<mounted_reaper_process_budget.timeout_ms);
struct MountedReaperReceipt {
  std::array<char,40> source_commit{};
  std::uint64_t source=0,client=0,ceiling=0,queued=0,batches=0,initial_shortfall=0,
      retired=0,retirement_fences=0,pinned_refusal=0,provider_refusals=0,sequence=0;
};
struct MountedReaperClientReceipt {
  std::array<char,40> source_commit{};
  std::array<char,64> payload_digest{};
  std::uint64_t source=0,client=0,file_end=0,checkpoint=0,sequence=0;
};
struct MountedReaperArrivalOwnerReceipt {
  std::array<char,40> source_commit{};
  std::uint64_t source=0,client=0,frequency=0,released=0,queued=0,sample_end=0,quote_return=0,
      queued_inodes=0,inspected_inodes=0,minimum_batches=0;
};
struct MountedReaperArrivalClientReceipt {
  std::array<char,40> source_commit{};
  std::uint64_t source=0,client=0,frequency=0;
  RetirementLoadInterval read;
  std::uint64_t offset=0,bytes=0;
};
static_assert(sizeof(MountedReaperReceipt)==40+11*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<MountedReaperReceipt>);
static_assert(sizeof(MountedReaperClientReceipt)==104+5*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<MountedReaperClientReceipt>);
static_assert(sizeof(MountedReaperArrivalOwnerReceipt)==40+10*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<MountedReaperArrivalOwnerReceipt>);
static_assert(sizeof(MountedReaperArrivalClientReceipt)==40+7*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<MountedReaperArrivalClientReceipt>);
static_assert(sizeof(MountedPressureOwnerReceipt)==40+11*sizeof(std::uint64_t));
static_assert(sizeof(MountedPressureClientReceipt)==104+9*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<MountedPressureOwnerReceipt>);
static_assert(std::has_unique_object_representations_v<MountedPressureClientReceipt>);
static_assert(sizeof(MountedPressureCloseOwnerReceipt)==40+6*sizeof(std::uint64_t));
static_assert(sizeof(MountedPressureCloseClientReceipt)==40+4*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<MountedPressureCloseOwnerReceipt>);
static_assert(std::has_unique_object_representations_v<MountedPressureCloseClientReceipt>);

enum class RetirementAlignment {none,read,write};
class MountedRetirementFences final:public flitzfs::detail::VolumeFileObserver {
 public:
  struct Sample {
    std::array<std::uint64_t,2> flush_ns{};
    std::array<RetirementLoadInterval,2> flush_windows{};
    std::uint64_t count=0,wait_lower_bound_ns=0,released=0,queued=0;
  };
  explicit MountedRetirementFences(const RetirementExchange& exchange):exchange_(exchange) {}
  void start(const flitzfs::WinFspNativeWritable& view,RetirementAlignment alignment) noexcept {
    sample_={};view_=&view;alignment_=alignment;
    observed_read_.store(false,std::memory_order_release);
  }
  Sample finish() noexcept {view_=nullptr;return sample_;}
  void observe_read(UINT64 offset,ULONG length) noexcept {
    if(!offset && length && length<=cut_bytes)observed_read_.store(true,std::memory_order_release);
  }
  void arm_write() noexcept {watch_write_.store(true,std::memory_order_release);}
  bool begin_write(UINT64 offset,ULONG length) noexcept {
    if(offset || length!=retirement_write_bytes || !watch_write_.load(std::memory_order_acquire))return false;
    const auto now=callback_tick();
    std::uint64_t unused=0;
    return now && write_begin_.compare_exchange_strong(unused,now,std::memory_order_release);
  }
  void finish_write() noexcept {write_end_.store(callback_tick(),std::memory_order_release);}
  RetirementLoadInterval write_callback() const noexcept {
    return {write_begin_.load(std::memory_order_acquire),write_end_.load(std::memory_order_acquire)};
  }
  void before_write(std::uint64_t,std::size_t) override {}
  void before_reclaim(std::uint64_t,std::uint64_t) override {}
  void before_flush() override {
    if(GetCurrentThreadId()!=owner_ || !view_)return;
    if(alignment_!=RetirementAlignment::none && !sample_.count) {
      sample_.released=retirement_tick();
      exchange_.request();
      const auto deadline=RetirementClock::now()+std::chrono::seconds(2);
      const auto queued=[&] {
        const auto callback=write_callback();
        const auto observed=alignment_==RetirementAlignment::write?callback.begin&&!callback.end:
            observed_read_.load(std::memory_order_acquire);
        return observed && view_->foreground_pending();
      };
      while(!queued() && RetirementClock::now()<deadline)std::this_thread::yield();
      require(queued(),"external mounted callback did not reach retirement contention");
      queued_at_=RetirementClock::now();
      sample_.queued=retirement_tick();
    }
    flush_started_=RetirementClock::now();
    if(alignment_!=RetirementAlignment::none && sample_.count==1)
      sample_.wait_lower_bound_ns=retirement_ns(queued_at_,flush_started_);
    require(sample_.count<sample_.flush_windows.size(),"retirement issued an extra provider flush");
    sample_.flush_windows[static_cast<std::size_t>(sample_.count)].begin=retirement_tick();
  }
  void after_flush() override {
    if(GetCurrentThreadId()!=owner_ || !view_)return;
    require(sample_.count<sample_.flush_ns.size(),"retirement issued an extra provider flush");
    sample_.flush_windows[static_cast<std::size_t>(sample_.count)].end=retirement_tick();
    sample_.flush_ns[static_cast<std::size_t>(sample_.count)]=retirement_ns(flush_started_);
    ++sample_.count;
  }
 private:
  static std::uint64_t callback_tick() noexcept {
    LARGE_INTEGER count{};
    return QueryPerformanceCounter(&count) && count.QuadPart>0?static_cast<std::uint64_t>(count.QuadPart):0;
  }
  const DWORD owner_=GetCurrentThreadId();
  const RetirementExchange& exchange_;
  RetirementAlignment alignment_=RetirementAlignment::none;
  const flitzfs::WinFspNativeWritable* view_=nullptr;
  RetirementClock::time_point queued_at_,flush_started_;
  std::atomic<bool> observed_read_{false};
  std::atomic<bool> watch_write_{false};
  std::atomic<std::uint64_t> write_begin_{0},write_end_{0};
  Sample sample_;
};

MountedRetirementFences* retirement_fence_observer=nullptr;
NTSTATUS retirement_read_hook(FSP_FILE_SYSTEM* fs,PVOID context,PVOID buffer,UINT64 offset,ULONG length,
    PULONG transferred) noexcept {
  retirement_fence_observer->observe_read(offset,length);
  return source_guard.original->Read(fs,context,buffer,offset,length,transferred);
}
NTSTATUS retirement_write_hook(FSP_FILE_SYSTEM* fs,PVOID context,PVOID buffer,UINT64 offset,ULONG length,
    BOOLEAN append,BOOLEAN constrained,PULONG count,FSP_FSCTL_FILE_INFO* info) noexcept {
  const bool track=retirement_fence_observer->begin_write(offset,length);
  const auto status=source_guard.original->Write(fs,context,buffer,offset,length,append,constrained,count,info);
  if(track && status==STATUS_SUCCESS && count && *count==length)retirement_fence_observer->finish_write();
  return status;
}

struct MountedRetirementTurn {
  std::array<std::uint64_t,2> flush_ns{};
  std::uint64_t owner_turn_ns=0,wait_lower_bound_ns=0;
};
struct MountedRetirementReceipt {
  std::uint64_t units=0,retired=0,fences=0,file_end=0;
  std::array<MountedRetirementTurn,retirement_total_units> turns{};
};
static_assert(sizeof(MountedRetirementReceipt)==12*sizeof(std::uint64_t));
static_assert(std::has_unique_object_representations_v<MountedRetirementReceipt>);
void dense_retirement_mounted_source(std::wstring_view token,std::uint32_t client,unsigned units,FixtureKind kind) {
  require_probe_job();
  stage=111;
  const bool mixed=kind==FixtureKind::dense_retirement_mixed;
  const bool scheduled=mixed || kind==FixtureKind::dense_retirement_load;
  const bool aligned_write=kind==FixtureKind::dense_retirement_write;
  const Fixture fixture(0,kind);
  const auto mount=fixture.root/L"mount",path=fixture.root/L"dense-retirement.flfs";
  prepare_external_actor(client);
  source_fixture::Events protocol(false,std::wstring(token));
  const RetirementExchange exchange(false,token);
  auto observer=std::make_shared<MountedRetirementFences>(exchange);
  retirement_fence_observer=observer.get();
  if(aligned_write)source_guard.write_hook=retirement_write_hook;
  else if(!scheduled)source_guard.read_hook=retirement_read_hook;
  const auto volume=cut_volume_identity(GetCurrentProcessId());
  auto image=volume;
  image.back()^=std::byte{1};
  auto backing=flitzfs::detail::new_observed_volume_file(path,cut_contract,image_cap,observer);
  auto adapter=flitzfs::WinFspNativeWritable::create_file_volume(backing,volume,image,cut_write_limits,
      cut_compression,image_cap);
  const auto* view=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"mounted retirement fixture start");
  self_open_probe(session,view,mount);
  protocol.signal(source_fixture::Phase::ready);
  protocol.wait_written();
  stage=112;
  external_origin_proof(session);
  auto retained=std::optional{view->snapshot()};
  const auto initial_end=backing->extent();
  const auto seed_flushes=source_guard.flush_succeeded.load(std::memory_order_acquire);
  if(aligned_write)observer->arm_write();
  flitzfs::NativeMaintenanceObservation observed{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true,false};
  flitzfs::NativeDenseInteriorScan scan;
  flitzfs::NativeDenseInteriorOpportunity offer{scan,8,256,{},units};
  observed.dense_interior_opportunity=&offer;
  MountedRetirementReceipt receipt{units,0,0,initial_end,{}};
  RetirementLoadOwnerReceipt load{};
  RetirementWriteOwnerReceipt write{};
  if(scheduled) {
    std::ranges::copy(commit(),load.source_commit.begin());
    load.source=GetCurrentProcessId();load.client=client;load.units=units;load.image_end=initial_end;
    const auto schedule=open_owned_report(fixture.root/retirement_load_schedule);
    require(owned_report_size(schedule.value)==sizeof(load.schedule),"mounted retirement schedule size");
    DWORD transferred=0;
    checked(ReadFile(schedule.value,&load.schedule,sizeof(load.schedule),&transferred,nullptr),"read retirement schedule");
    require(transferred==sizeof(load.schedule),"incomplete mounted retirement schedule");
    const RetirementLoadTimer timer;
    const auto now=retirement_tick();
    require(load.schedule.origin&&load.schedule.frequency==timer.frequency()&&
        (load.schedule.origin>=now||now-load.schedule.origin<=timer.frequency()),"mounted retirement schedule binding");
    timer.wait_until(load.schedule.origin);
  }
  const auto advance=[&](RetirementClock::time_point deadline,RetirementLoadInterval* window=nullptr) {
    for(;;) {
      ++observed.sequence;
      observed.captured_ms+=1000;
      const auto started=RetirementClock::now();
      if(window)window->begin=retirement_tick();
      auto result=session.advance_background_maintenance(observed,observed.captured_ms);
      if(result.state!=flitzfs::WinFspMaintenanceState::busy) {
        if(window)window->end=retirement_tick();
        return std::pair{result,retirement_ns(started)};
      }
      ++load.busy_turns;
      require(RetirementClock::now()<deadline,"mounted retirement owner did not admit a fresh turn");
      Sleep(1);
    }
  };
  const auto foreground_deferred=[&](const flitzfs::WinFspMaintenanceResult& result) {
    if((!scheduled && !aligned_write) || result.progress.deferral!=flitzfs::NativeMaintenanceDeferral::foreground)return false;
    ++load.busy_turns;
    Sleep(1);
    return true;
  };
  const auto batches=units?retirement_total_units/units:0;
  for(unsigned batch=0;batch<batches;++batch) {
    using Progress=flitzfs::NativeDenseInteriorRetirementProgress;
    const bool final_write=aligned_write && batch+1==batches;
    const auto alignment=final_write?RetirementAlignment::write:
        (scheduled || aligned_write?RetirementAlignment::none:RetirementAlignment::read);
    auto* owner_turn=scheduled?&load.turns[batch]:final_write?&write.final_turn:nullptr;
    const auto deadline=RetirementClock::now()+std::chrono::seconds(2);
    bool committed=false;
    for(unsigned turn=0;turn<64 && RetirementClock::now()<deadline;++turn) {
      stage=112;
      offer.maximum_work=8;
      const auto census=advance(deadline).first;
      if(foreground_deferred(census))continue;
      const auto& scanned=census.dense_interior_retirement;
      require(scanned && scanned->progress==Progress::pending,"mounted retirement census was refused");
      ++load.scan_turns;
      load.scan_work+=scanned->work_used;
      if(scanned->work_used)continue;
      offer.maximum_work=9;
      stage=113;
      observer->start(*view,alignment);
      std::pair<flitzfs::WinFspMaintenanceResult,std::uint64_t> outcome;
      try {outcome=advance(deadline,owner_turn?&owner_turn->turn:nullptr);}
      catch(...) {observer->finish();throw;}
      const auto& [result,elapsed]=outcome;
      const auto timed=observer->finish();
      if(foreground_deferred(result)) {
        // Admission can observe a read after taking the owner lock. It
        // clears the census, so the next offer must start the census afresh.
        require(!timed.count,"foreground retirement deferral followed a provider fence");
        continue;
      }
      const auto& step=result.dense_interior_retirement;
      require(step && step->progress==Progress::complete && step->retired_mapped_bytes==units*flitzfs::kStoreCommitUnit &&
          timed.count==2 && timed.flush_ns[0] && timed.flush_ns[1],
          "mounted retirement did not publish its matched directory batch");
      stage=114;
      if(owner_turn)owner_turn->flushes=timed.flush_windows;
      if(final_write) {
        write.released=timed.released;
        write.queued=timed.queued;
      }
      if(alignment==RetirementAlignment::read)exchange.wait_for_acknowledgement();
      receipt.retired+=step->retired_mapped_bytes;
      receipt.fences+=timed.count;
      receipt.turns[batch]={timed.flush_ns,elapsed,timed.wait_lower_bound_ns};
      committed=true;
      break;
    }
    require(committed,"mounted retirement batch census or admission deadline");
  }
  if(!aligned_write)require(backing->extent()==initial_end,"mounted retirement changed the provider EOF");
  const auto pre_edit_flushes=source_guard.flush_succeeded.load(std::memory_order_acquire);
  if(mixed)protocol.signal(source_fixture::Phase::ack);
  if(aligned_write && !units) {
    write.released=retirement_tick();
    exchange.request();
  }
  if(scheduled || aligned_write)exchange.wait_for_acknowledgement();
  external_origin_proof(session);
  if(mixed)require(source_guard.flush_succeeded.load(std::memory_order_acquire)-pre_edit_flushes>=2,
      "mounted retirement write burst missed its flush callbacks");
  if(aligned_write) {
    const auto callback=observer->write_callback();
    write.flush_callbacks=source_guard.flush_succeeded.load(std::memory_order_acquire)-seed_flushes;
    require(write.flush_callbacks && callback.begin && callback.begin<callback.end,
        "aligned mounted write or explicit flush callback was not confirmed");
    write.callback_begin=callback.begin;write.callback_end=callback.end;
  }
  require(retained->read("payload.bin",0,cut_bytes+1)==cut_data(retirement_seed_salt+retirement_seed_writes-1),
      "mounted retirement changed a retained reader's bytes");
  retained.reset();
  if(!mixed && !aligned_write)require(backing->extent()==initial_end,"mounted retirement client changed the provider EOF");
  stage=115;
  finish_session(session,mount);
  if(scheduled) {
    load.retired=receipt.retired;
    write_retirement_record(fixture.root/retirement_load_owner,load);
  } else if(aligned_write) {
    std::ranges::copy(commit(),write.source_commit.begin());
    write.source=GetCurrentProcessId();write.client=client;write.units=units;
    write.retired=receipt.retired;write.image_before=initial_end;write.frequency=retirement_frequency();
    write.fences=receipt.fences;
    write_retirement_record(fixture.root/retirement_write_owner,write);
  } else write_retirement_record(fixture.root/L"dense-retirement.bin",receipt);
}
void seed_mounted_retirement(const fs::path& path) {
  const Handle file(CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,
      FILE_FLAG_WRITE_THROUGH,nullptr));
  checked(file.value!=INVALID_HANDLE_VALUE,"create mounted retirement seed");
  LARGE_INTEGER start{};
  for(unsigned i=0;i<retirement_seed_writes;++i) {
    checked(SetFilePointerEx(file.value,start,nullptr,FILE_BEGIN),"rewind retirement seed");
    write_bytes(file.value,cut_data(retirement_seed_salt+i));
  }
}
void run_dense_retirement_mounted(const fs::path& executable) {
  std::optional<std::uint64_t> seed_end;
  for(const auto units:{1U,retirement_total_units}) {
    source_fixture::Events protocol(true);
    const RetirementExchange reads(true,protocol.token());
    const auto client=GetCurrentProcessId();
    source_fixture::Child source(executable,{
        L"--dense-retirement-timing-child",protocol.token(),std::to_wstring(client),std::to_wstring(units)},
        flitzfs::ProcessBudget{128,2000,30000});
    source.await(protocol,source_fixture::Phase::ready);
    const auto process=source.process_id();
    require(process&&process!=client,"mounted retirement source/client alias");
    const Fixture fixture(process,FixtureKind::dense_retirement);
    const auto mount=fixture.root/L"mount",path=mount/L"payload.bin";
    mounted_identity(mount);
    seed_mounted_retirement(path);
    Handle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_NO_BUFFERING,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"open uncached mounted retirement reader");
    const auto expected=cut_data(retirement_seed_salt+retirement_seed_writes-1);
    const auto read=[&] {
      alignas(4096) std::array<std::byte,cut_bytes> output{};
      LARGE_INTEGER start{};
      checked(SetFilePointerEx(file.value,start,nullptr,FILE_BEGIN),"rewind mounted retirement reader");
      DWORD transferred=0;
      const auto entered=RetirementClock::now();
      checked(ReadFile(file.value,output.data(),static_cast<DWORD>(output.size()),&transferred,nullptr),
          "uncached mounted retirement read");
      const auto duration=retirement_ns(entered);
      require(transferred==output.size() && std::ranges::equal(output,expected),"mounted retirement reader bytes differ");
      return duration;
    };
    const auto uncontended_ns=read();
    protocol.signal(source_fixture::Phase::written);
    std::array<std::uint64_t,retirement_total_units> client_read_ns{};
    for(unsigned batch=0;batch<retirement_total_units/units;++batch) {
      reads.wait_for_request(source);
      client_read_ns[batch]=read();
      if(batch+1==retirement_total_units/units)file.reset();
      reads.acknowledge();
    }
    const auto ended=source.result();
    require(ended.process_id==process&&ended.exit_confirmed&&!ended.timed_out&&!ended.cancelled&&!ended.exit_code&&
        source.retirement_confirmed()&&source_fixture::cleanup_ok.load(),"mounted retirement source failed to retire");
    require_removed(mount);
    const auto report=open_owned_report(fixture.root/L"dense-retirement.bin");
    MountedRetirementReceipt receipt{};
    require(owned_report_size(report.value)==sizeof(receipt),"mounted retirement receipt size");
    DWORD transferred=0;
    checked(ReadFile(report.value,&receipt,static_cast<DWORD>(sizeof(receipt)),&transferred,nullptr),
        "read mounted retirement receipt");
    const auto image=fixture.root/L"dense-retirement.flfs";
    require(transferred==sizeof(receipt)&&receipt.units==units&&receipt.retired==retirement_total_units*flitzfs::kStoreCommitUnit&&
        receipt.fences==2*retirement_total_units/units&&receipt.file_end<=image_cap&&
        fs::file_size(image)==receipt.file_end&&(!seed_end||*seed_end==receipt.file_end),
        "mounted retirement capacity or directory fences did not reconcile");
    seed_end=receipt.file_end;
    const auto recovered=flitzfs::NativeVolumeFile::inspect(image,cut_volume_identity(process));
    const auto& view=recovered.filesystem();
    view.verify_all();
    const auto verified_payload=view.read("payload.bin",0,cut_bytes+1);
    require(view.list().size()==1&&verified_payload==expected,
        "independent CPU reopen changed the mounted retirement payload");
    std::ostringstream result;result.imbue(std::locale::classic());
    result<<"{\"schema\":1,\"commit\":\""<<commit()<<"\",\"source_process\":"<<process<<",\"client_process\":"<<client
        <<",\"units_per_batch\":"<<units<<",\"retired_bytes\":"<<receipt.retired<<",\"fences\":"<<receipt.fences
        <<",\"image_bytes\":"<<receipt.file_end<<",\"uncontended_client_read_ns\":"<<uncontended_ns
        <<",\"payload_digest\":\""<<hex_digest(verified_payload)<<'"'
        <<",\"admission\":\"fixture\",\"cpu_verified\":true,\"source_retired\":true,\"turns\":[";
    for(unsigned batch=0;batch<retirement_total_units/units;++batch) {
      const auto& turn=receipt.turns[batch];
      require(turn.flush_ns[0] && turn.flush_ns[1] && turn.wait_lower_bound_ns>=turn.flush_ns[0] &&
          turn.wait_lower_bound_ns<=client_read_ns[batch] && turn.wait_lower_bound_ns<=turn.owner_turn_ns,
          "mounted retirement callback did not reconcile with its directory fences");
      if(batch)result<<',';
      result<<"{\"first_flush_ns\":"<<turn.flush_ns[0]<<",\"second_flush_ns\":"<<turn.flush_ns[1]
          <<",\"owner_turn_ns\":"<<turn.owner_turn_ns<<",\"wait_lower_bound_ns\":"<<turn.wait_lower_bound_ns
          <<",\"client_read_ns\":"<<client_read_ns[batch]<<'}';
    }
    result<<"]}";
    const auto text=result.str();
    require(text.size()<=report_cap,"mounted retirement report budget");
    const auto* start=reinterpret_cast<const std::byte*>(text.data());
    write_new(fixture.root/L"dense-retirement.json",{start,start+text.size()});
    std::cout<<"mounted_dense_retirement "<<text<<'\n';
  }
}

struct RetirementRecovery {
  std::uint64_t image_end=0,checkpoint=0,sequence=0,last_write=0,change=0;
  std::string digest;
};
RetirementRecovery verify_retirement_reopen(const fs::path& image,DWORD process,std::span<const std::byte> expected,
    bool writable,bool check_cleanup=false) {
  RetirementRecovery result;
  result.image_end=fs::file_size(image);
  const auto identity=cut_volume_identity(process);
  {
    const auto recovered=flitzfs::NativeVolumeFile::inspect(image,identity);
    const auto& view=recovered.filesystem();
    view.verify_all();
    const auto verified=view.read("payload.bin",0,cut_bytes+1);
    require(view.list().size()==1&&std::ranges::equal(verified,expected),
        "independent CPU reopen changed the mounted retirement payload");
    result.digest=hex_digest(verified);
    result.checkpoint=view.storage_info().checkpoint_generation;
    result.sequence=view.sequence();
    if(check_cleanup) {
      const auto metadata=view.basic_metadata(view.stat("payload.bin").inode);
      require(metadata && metadata->last_write_time && metadata->change_time,"CPU reopen lost the Cleanup timestamps");
      result.last_write=metadata->last_write_time;
      result.change=metadata->change_time;
    }
  }
  if(writable) {
    {
      const auto reopened=flitzfs::NativeVolumeFile::resume(image,cut_contract,identity,cut_compression);
      const auto view=reopened.snapshot();
      require(view.storage_info().checkpoint_generation==result.checkpoint && view.sequence()==result.sequence &&
          std::ranges::equal(view.read("payload.bin",0,cut_bytes+1),expected),
          "fresh writable reopen changed the flushed retirement payload");
      if(check_cleanup) {
        const auto metadata=view.basic_metadata(view.stat("payload.bin").inode);
        require(metadata && metadata->last_write_time==result.last_write && metadata->change_time==result.change,
            "fresh writable reopen changed the Cleanup timestamps");
      }
    }
    require(fs::file_size(image)==result.image_end,"fresh writable reopen changed the retirement file extent");
  }
  return result;
}
[[noreturn]] void fail_retirement_io(Handle& file,source_fixture::Child& source,DWORD error,const std::string& message) {
  file.reset();
  const auto source_wait=WaitForSingleObject(source.result_event(),100);
  if(source_wait!=WAIT_OBJECT_0)source.request_cancel();
  const auto ended=source.result();
  throw std::system_error(static_cast<int>(error),std::system_category(),message+
      " source_wait="+std::to_string(source_wait)+" source_stage="+std::to_string(ended.exit_code>>16U)+
      " source_detail="+std::to_string(ended.exit_code&0xffffU)+" source_confirmed="+std::to_string(ended.exit_confirmed));
}
RetirementLoadWrite flush_mounted_retirement_write(Handle& file,source_fixture::Child& source,unsigned units,
    std::uint64_t offset,std::span<const std::byte,retirement_write_bytes> bytes) {
  RetirementLoadWrite receipt;
  receipt.offset=offset;
  DWORD transferred=0;
  receipt.write.begin=retirement_tick();
  if(!WriteFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&transferred,nullptr)) {
    const auto error=GetLastError();
    fail_retirement_io(file,source,error,"mounted retirement WriteFile units="+std::to_string(units));
  }
  receipt.write.end=retirement_tick();
  require(transferred==bytes.size(),"short mounted retirement write");
  receipt.flush.begin=retirement_tick();
  if(!FlushFileBuffers(file.value)) {
    const auto error=GetLastError();
    fail_retirement_io(file,source,error,"mounted retirement explicit flush units="+std::to_string(units));
  }
  receipt.flush.end=retirement_tick();
  return receipt;
}
void run_dense_retirement_write(const fs::path& executable) {
  auto expected=cut_data(retirement_seed_salt+retirement_seed_writes-1);
  const auto edited=cut_data(retirement_seed_salt+retirement_seed_writes);
  alignas(4096) std::array<std::byte,retirement_write_bytes> input{};
  std::ranges::copy(std::span(edited).first(input.size()),input.begin());
  std::ranges::copy(input,expected.begin());
  for(unsigned units=0;units<=retirement_total_units;++units) {
    source_fixture::Events protocol(true);
    const RetirementExchange exchange(true,protocol.token());
    const auto client=GetCurrentProcessId();
    source_fixture::Child source(executable,{
        L"--dense-retirement-write-child",protocol.token(),std::to_wstring(client),std::to_wstring(units)},
        flitzfs::ProcessBudget{128,2000,30000});
    source.await(protocol,source_fixture::Phase::ready);
    const auto process=source.process_id();
    require(process&&process!=client,"mounted retirement write source/client alias");
    const Fixture fixture(process,FixtureKind::dense_retirement_write);
    const auto mount=fixture.root/L"mount",path=mount/L"payload.bin";
    mounted_identity(mount);
    seed_mounted_retirement(path);
    Handle file(CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_NO_BUFFERING|FILE_FLAG_WRITE_THROUGH,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"open uncached mounted retirement writer");
    protocol.signal(source_fixture::Phase::written);
    exchange.wait_for_request(source);
    const auto timing=flush_mounted_retirement_write(file,source,units,0,input);
    file.reset();
    exchange.acknowledge();
    const auto ended=source.result();
    require(ended.process_id==process&&ended.exit_confirmed&&!ended.timed_out&&!ended.cancelled&&!ended.exit_code&&
        source.retirement_confirmed()&&source_fixture::cleanup_ok.load(),"mounted retirement write source failed to retire");
    require_removed(mount);
    const auto verified=verify_retirement_reopen(fixture.root/L"dense-retirement.flfs",process,expected,true);
    RetirementWriteClientReceipt receipt{};
    std::ranges::copy(commit(),receipt.source_commit.begin());
    std::ranges::copy(verified.digest,receipt.payload_digest.begin());
    receipt.source=process;receipt.client=client;receipt.units=units;receipt.frequency=retirement_frequency();
    receipt.image_end=verified.image_end;receipt.checkpoint=verified.checkpoint;receipt.sequence=verified.sequence;
    receipt.offset=timing.offset;receipt.bytes=input.size();receipt.write=timing.write;receipt.flush=timing.flush;
    write_retirement_record(fixture.root/retirement_write_client,receipt);
    std::cout<<"mounted_dense_retirement_write source="<<process<<" client="<<client<<" units="<<units
        <<" independent_cpu=exact writable_reopen=exact retired=1\n";
  }
}

flitzfs::WinFspMaintenanceResult advance_mounted_pressure(flitzfs::WinFspNativeSession& session,
    flitzfs::NativeMaintenanceObservation& observed,bool report_foreground=false) {
  const auto deadline=RetirementClock::now()+std::chrono::seconds(2);
  for(;;) {
    ++observed.sequence;
    observed.captured_ms+=1000;
    auto result=session.advance_background_maintenance(observed,observed.captured_ms);
    if(result.state!=flitzfs::WinFspMaintenanceState::busy &&
        (report_foreground || result.progress.deferral!=flitzfs::NativeMaintenanceDeferral::foreground))return result;
    require(RetirementClock::now()<deadline,"mounted pressure idle admission deadline");
    Sleep(1);
  }
}

void dense_retirement_pressure_source(std::wstring_view token,std::uint32_t client,unsigned units) {
  require_probe_job();
  const bool funded=units>=retirement_data_units;
  const bool keep_ceiling=units==retirement_cleanup_units;
  stage=120;
  const Fixture fixture(0,FixtureKind::dense_retirement_pressure);
  const auto mount=fixture.root/L"mount",path=fixture.root/L"dense-retirement.flfs";
  prepare_external_actor(client);
  source_fixture::Events protocol(false,std::wstring(token));
  const RetirementExchange exchange(false,token);
  const auto volume=cut_volume_identity(GetCurrentProcessId());
  auto image=volume;
  image.back()^=std::byte{1};
  const auto observer=std::make_shared<MountedPressureObserver>();
  auto backing=flitzfs::detail::new_observed_volume_file(path,cut_contract,image_cap,observer);
  auto* tail=dynamic_cast<flitzfs::detail::DenseFileTailIo*>(backing.get());
  require(tail && !tail->observe_growth_end(backing->extent()),"pressure observation requires an active file owner");
  auto adapter=flitzfs::WinFspNativeWritable::create_file_volume(backing,volume,image,cut_write_limits,
      cut_compression,image_cap);
  require(adapter->enable_dense_append_observation(),"mounted pressure observation opt-in");
  const auto* view=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"mounted pressure fixture start");
  self_open_probe(session,view,mount);
  protocol.signal(source_fixture::Phase::ready);
  protocol.wait_written();
  external_origin_proof(session);
  auto retained=std::optional{view->snapshot()};
  const auto seed=cut_data(retirement_seed_salt+retirement_seed_writes-1);
  const auto primer=cut_data(retirement_seed_salt+retirement_seed_writes);
  const auto input=cut_data(retirement_seed_salt+retirement_seed_writes+1);
  auto expected=seed;
  std::ranges::copy(std::span(primer).first(retirement_write_bytes),expected.begin()+retirement_write_bytes);
  const auto initial_flushes=source_guard.flush_succeeded.load(std::memory_order_acquire);
  exchange.request();
  exchange.wait_for_acknowledgement();
  const auto sequence=view->snapshot().sequence();
  require(sequence>retained->sequence() && view->snapshot().read("payload.bin",0,cut_bytes+1)==expected,
      "mounted pressure primer did not supersede the retained snapshot");
  stage=124;
  const auto ceiling=backing->extent();
  const auto available=tail->observe_growth_end(ceiling);
  require(available && *available>=ceiling+retirement_data_units*flitzfs::kStoreCommitUnit,
      "original provider must fund the measured append");
  observer->cap_growth(ceiling);
  require(tail->observe_growth_end(ceiling)==ceiling,"active ordinary provider did not report its fixture ceiling");
  stage=121;
  exchange.request();
  exchange.wait_for_acknowledgement();
  constexpr auto unit=flitzfs::kStoreCommitUnit;
  flitzfs::NativeMaintenanceObservation observed{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true,false};
  const auto advance=[&]{return advance_mounted_pressure(session,observed);};
  const auto price=[&](std::uint64_t minimum) {
    observed.dense_refused_append_runs=128;
    const auto prior=observer->calls();
    const auto result=advance();
    observed.dense_refused_append_runs=0;
    const auto request_stage=stage;
    stage=125;
    require(result.dense_provider_space && result.dense_provider_space->file_end==ceiling &&
        result.dense_provider_space->provider_file_end==ceiling,"mounted pressure observation lost its provider ceiling");
    stage=126;
    require(result.dense_refused_append && result.dense_refused_append->minimum_retirement_bytes==minimum &&
        observer->calls()==prior,"mounted pressure observation did not match the expected shortfall without data I/O");
    stage=request_stage;
  };
  price(retirement_data_units*unit);
  require(observer->calls().refusals==1 && view->snapshot().sequence()==sequence &&
      retained->read("payload.bin",0,cut_bytes+1)==seed,"first mounted refusal changed acknowledged bytes");
  if(units)retained.reset();
  flitzfs::NativeDenseInteriorScan scan;
  flitzfs::NativeDenseInteriorOpportunity offer{scan,4096,256,{},units?units:retirement_data_units};
  observed.dense_interior_opportunity=&offer;
  const auto prior=observer->calls();
  stage=122;
  const auto result=advance();
  const auto after=observer->calls();
  observed.dense_interior_opportunity=nullptr;
  using Progress=flitzfs::NativeDenseInteriorRetirementProgress;
  require(result.dense_interior_retirement && result.dense_interior_retirement->retired_mapped_bytes==units*unit &&
      (units?(result.dense_interior_retirement->progress==Progress::complete && after.fences-prior.fences==2):
          (result.dense_interior_retirement->progress==Progress::unavailable && after==prior)) &&
      backing->extent()==ceiling,"mounted retirement did not respect the pinned or funded control");
  stage=123;
  exchange.request();
  exchange.wait_for_acknowledgement();
  const auto remaining=funded?0:(retirement_data_units-units)*unit;
  if(funded)std::ranges::copy(std::span(input).first(retirement_write_bytes),expected.begin());
  else price(remaining);
  MountedPressureCloseOwnerReceipt cleanup{};
  {
    const auto final=view->snapshot();
    require(final.sequence()==sequence+funded && final.read("payload.bin",0,cut_bytes+1)==expected &&
        observer->calls().refusals==(funded?1U:2U) && backing->extent()==ceiling,
        "mounted pressure retry changed authority or exceeded its original ceiling");
    if(keep_ceiling) {
      const auto metadata=final.basic_metadata(final.stat("payload.bin").inode);
      require(metadata && metadata->last_write_time && metadata->change_time,"mounted Cleanup lacks a stale timestamp control");
      cleanup.before_write=metadata->last_write_time;cleanup.before_change=metadata->change_time;
    }
  }
  const auto flush_callbacks=source_guard.flush_succeeded.load(std::memory_order_acquire)-initial_flushes;
  require(flush_callbacks>=(funded?2U:1U),"mounted pressure primer or retry missed explicit flush");
  if(retained)require(retained->read("payload.bin",0,cut_bytes+1)==seed,"mounted pressure changed the held reader");
  retained.reset();
  if(keep_ceiling) {
    stage=127;
    const auto deadline=RetirementClock::now()+std::chrono::milliseconds(250);
    while(flitzfs::native_cleanup_utc()<=(std::max)(cleanup.before_write,cleanup.before_change)) {
      require(RetirementClock::now()<deadline,"mounted Cleanup clock did not move past the reference timestamps");
      Sleep(1);
    }
  } else observer->restore_growth();
  exchange.request();
  exchange.wait_for_acknowledgement();
  require(!session.requires_offline(),"mounted pressure Cleanup fenced the owner");
  std::uint64_t closed_sequence=0;
  {
    const auto closed=view->snapshot();
    closed_sequence=closed.sequence();
    if(keep_ceiling) {
      const auto metadata=closed.basic_metadata(closed.stat("payload.bin").inode);
      require(metadata && metadata->last_write_time>cleanup.before_write && metadata->change_time>cleanup.before_change &&
          observer->calls().refusals==1 && backing->extent()==ceiling && closed_sequence==sequence+2,
          "mounted Cleanup did not publish its timestamps under the original ceiling");
      cleanup.after_write=metadata->last_write_time;cleanup.after_change=metadata->change_time;
    }
  }
  external_origin_proof(session);
  finish_session(session,mount);
  MountedPressureOwnerReceipt receipt{};
  std::ranges::copy(commit(),receipt.commit.begin());
  receipt.source=GetCurrentProcessId();receipt.client=client;receipt.units=units;receipt.ceiling=ceiling;
  receipt.before=retirement_data_units*unit;receipt.retired=units*unit;receipt.fences=after.fences-prior.fences;
  receipt.remaining=remaining;receipt.refusals=observer->calls().refusals;
  receipt.sequence=closed_sequence;receipt.flush_callbacks=flush_callbacks;
  write_retirement_record(fixture.root/retirement_pressure_owner,receipt);
  if(keep_ceiling) {
    cleanup.commit=receipt.commit;cleanup.source=receipt.source;cleanup.client=receipt.client;
    write_retirement_record(fixture.root/retirement_pressure_close_owner,cleanup);
  }
}

void run_dense_retirement_pressure(const fs::path& executable) {
  alignas(4096) std::array<std::byte,retirement_write_bytes> input{};
  const auto primer=cut_data(retirement_seed_salt+retirement_seed_writes);
  const auto retry=cut_data(retirement_seed_salt+retirement_seed_writes+1);
  for(const auto units:{0U,1U,retirement_data_units,retirement_cleanup_units}) {
    const bool funded=units>=retirement_data_units;
    const bool keep_ceiling=units==retirement_cleanup_units;
    source_fixture::Events protocol(true);
    const RetirementExchange exchange(true,protocol.token());
    const auto client=GetCurrentProcessId();
    source_fixture::Child source(executable,{
        L"--dense-retirement-pressure-child",protocol.token(),std::to_wstring(client),std::to_wstring(units)},
        flitzfs::ProcessBudget{128,2000,30000});
    source.await(protocol,source_fixture::Phase::ready);
    const auto process=source.process_id();
    require(process&&process!=client,"mounted pressure source/client alias");
    const Fixture fixture(process,FixtureKind::dense_retirement_pressure);
    const auto mount=fixture.root/L"mount",path=mount/L"payload.bin";
    mounted_identity(mount);
    seed_mounted_retirement(path);
    Handle file(CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_NO_BUFFERING|FILE_FLAG_WRITE_THROUGH,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"open uncached mounted pressure writer");
    const auto request=[&](std::uint64_t offset) {
      exchange.wait_for_request(source);
      LARGE_INTEGER position{};
      position.QuadPart=static_cast<LONGLONG>(offset);
      checked(SetFilePointerEx(file.value,position,nullptr,FILE_BEGIN),"seek mounted pressure write");
    };
    const auto refused=[&] {
      DWORD written=99;
      SetLastError(ERROR_SUCCESS);
      const auto accepted=WriteFile(file.value,input.data(),static_cast<DWORD>(input.size()),&written,nullptr);
      const auto error=GetLastError();
      require(!accepted && !written && error!=ERROR_SUCCESS,"mounted pressure write did not report a zero-byte refusal");
      return error;
    };
    protocol.signal(source_fixture::Phase::written);
    request(retirement_write_bytes);
    std::ranges::copy(std::span(primer).first(input.size()),input.begin());
    (void)flush_mounted_retirement_write(file,source,units,retirement_write_bytes,input);
    exchange.acknowledge();
    request(0);
    std::ranges::copy(std::span(retry).first(input.size()),input.begin());
    const auto first=refused();
    exchange.acknowledge();
    request(0);
    DWORD second=ERROR_SUCCESS;
    if(funded)(void)flush_mounted_retirement_write(file,source,units,0,input);
    else second=refused();
    exchange.acknowledge();
    exchange.wait_for_request(source);
    checked(CloseHandle(file.value),"close mounted pressure writer");
    file.value=INVALID_HANDLE_VALUE;
    exchange.acknowledge();
    const auto ended=source.result();
    require(ended.process_id==process&&ended.exit_confirmed&&!ended.timed_out&&!ended.cancelled&&!ended.exit_code&&
        source.retirement_confirmed()&&source_fixture::cleanup_ok.load(),"mounted pressure source failed to retire");
    require_removed(mount);
    auto expected=cut_data(retirement_seed_salt+retirement_seed_writes-1);
    std::ranges::copy(std::span(primer).first(input.size()),expected.begin()+input.size());
    if(funded)std::ranges::copy(input,expected.begin());
    const auto verified=verify_retirement_reopen(fixture.root/L"dense-retirement.flfs",process,expected,true,keep_ceiling);
    MountedPressureClientReceipt receipt{};
    std::ranges::copy(commit(),receipt.commit.begin());
    std::ranges::copy(verified.digest,receipt.digest.begin());
    receipt.source=process;receipt.client=client;receipt.units=units;receipt.eof=verified.image_end;
    receipt.checkpoint=verified.checkpoint;receipt.sequence=verified.sequence;receipt.first_error=first;
    receipt.second_error=second;receipt.acknowledged=funded?input.size():0;
    write_retirement_record(fixture.root/retirement_pressure_client,receipt);
    if(keep_ceiling) {
      const MountedPressureCloseClientReceipt cleanup{receipt.commit,process,client,verified.last_write,verified.change};
      write_retirement_record(fixture.root/retirement_pressure_close_client,cleanup);
    }
    std::cout<<"mounted_dense_retirement_pressure source="<<process<<" units="<<units
        <<" reopened_eof="<<verified.image_end<<" first_error="<<first<<" second_error="<<second
        <<" acknowledged="<<receipt.acknowledged<<" independent_cpu=exact writable_reopen=exact retired=1\n";
  }
}

std::vector<std::byte> mounted_reaper_input(std::size_t file,unsigned extent) {
  std::vector<std::byte> result(17);
  for(std::size_t n=0;n<result.size();++n)result[n]=static_cast<std::byte>((n+extent+file*41)%251);
  return result;
}

void dense_reaper_pressure_source(std::wstring_view token,std::uint32_t client) {
  require_probe_job();
  stage=128;
  const Fixture fixture(0,FixtureKind::dense_reaper_pressure);
  const auto mount=fixture.root/L"mount",path=fixture.root/L"dense-retirement.flfs";
  prepare_external_actor(client);
  source_fixture::Events protocol(false,std::wstring(token));
  const RetirementExchange exchange(false,token);
  const auto volume=cut_volume_identity(GetCurrentProcessId());
  auto image=volume;
  image.back()^=std::byte{1};
  std::array<MountedReaperArrivalOwnerReceipt,reaper_arrival_owner_names.size()> arrivals{};
  const flitzfs::WinFspNativeWritable* view=nullptr;
  std::atomic<MountedReaperArrivalOwnerReceipt*> armed_arrival=nullptr,captured_arrival=nullptr;
  const auto observer=std::make_shared<MountedPressureObserver>([&]() noexcept {
    const auto arrival=armed_arrival.exchange(nullptr,std::memory_order_acq_rel);
    if(!arrival)return;
    try {
      arrival->released=retirement_tick();
      exchange.request();
      const auto deadline=RetirementClock::now()+std::chrono::seconds(2);
      while(!view->foreground_pending() && RetirementClock::now()<deadline)Sleep(1);
      if(!view->foreground_pending())return;
      arrival->queued=retirement_tick();
      arrival->sample_end=retirement_tick();
      captured_arrival.store(arrival,std::memory_order_release);
    }catch(const std::exception&) {
      // The owner rejects an incomplete observation after the provider releases its lock.
    }
  });
  const auto backing=flitzfs::detail::new_observed_volume_file(path,cut_contract,reaper_image_cap,observer);
  auto adapter=flitzfs::WinFspNativeWritable::create_file_volume(backing,volume,image,{reaper_image_cap},
      cut_compression,reaper_image_cap);
  require(adapter->enable_dense_append_observation(),"mounted reaper observation opt-in");
  view=adapter.get();
  flitzfs::WinFspNativeSession session(std::move(adapter),source_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"mounted reaper fixture start");
  self_open_probe(session,view,mount);
  protocol.signal(source_fixture::Phase::ready);
  protocol.wait_written(mounted_reaper_seed_ms);
  external_origin_proof(session);
  auto retained=std::optional{view->snapshot()};
  require(retained->list().size()==mounted_reaper_names.size()+1 &&
      retained->retirement_backlog(0)==flitzfs::NativeRetirementBacklog{},"mounted reaper seed is incomplete");
  exchange.request();
  exchange.wait_for_acknowledgement();

  stage=129;
  const auto checkpoint=[&] {
    const auto deadline=RetirementClock::now()+std::chrono::seconds(2);
    for(;;) {
      {
        const auto detached=view->snapshot();
        const auto pending=detached.retirement_backlog(0);
        if(pending && pending->queued_inodes==mounted_reaper_names.size()) {
          require(detached.list().size()==1 && detached.sequence()>retained->sequence() &&
              detached.retirement_backlog(mounted_reaper_names.size())==
                  flitzfs::NativeRetirementBacklog{mounted_reaper_names.size(),mounted_reaper_names.size(),mounted_reaper_batches},
              "mounted deletes did not queue the expected extent work");
          return detached.sequence();
        }
      }
      require(RetirementClock::now()<deadline,"mounted delete close did not queue three detached inodes");
      Sleep(1);
    }
  }();
  const auto ceiling=backing->extent();
  observer->cap_growth(ceiling);
  flitzfs::NativeMaintenanceObservation observed{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true,false};
  const auto advance=[&]{return advance_mounted_pressure(session,observed);};
  const auto prior=observer->calls();
  const auto declined=advance();
  const auto refused=observer->calls();
  require(declined.progress.deferral==flitzfs::NativeMaintenanceDeferral::capacity &&
      refused.refusals==prior.refusals+1 && refused.writes==prior.writes && refused.fences==prior.fences &&
      backing->extent()==ceiling && !session.requires_offline(),"mounted reaper did not preserve its refused checkpoint");
  const auto quote=[&](bool arrange_arrival) {
    observed.dense_refused_append_runs=256;
    observed.dense_reaper_backlog_inodes=mounted_reaper_names.size();
    const auto before=observer->calls();
    const auto result=advance_mounted_pressure(session,observed,arrange_arrival);
    observed.dense_refused_append_runs=0;
    observed.dense_reaper_backlog_inodes=0;
    const auto after=observer->calls();
    require(result.dense_provider_space && result.dense_provider_space->provider_file_end==ceiling &&
        result.dense_refused_append && result.dense_refused_append->minimum_retirement_bytes &&
        *result.dense_refused_append->minimum_retirement_bytes &&
        *result.dense_refused_append->minimum_retirement_bytes%flitzfs::kStoreCommitUnit==0 &&
        before.writes==after.writes && before.fences==after.fences && before.admissions==after.admissions,
        "mounted reaper quote changed provider state or missed the pressure");
    return result;
  };
  const auto interrupted_price=[&](MountedReaperArrivalOwnerReceipt& arrival) {
    arrival.frequency=retirement_frequency();
    armed_arrival.store(&arrival,std::memory_order_release);
    const auto interrupted=quote(true);
    arrival.quote_return=retirement_tick();
    require(captured_arrival.load(std::memory_order_acquire)==&arrival && arrival.released<=arrival.queued &&
        arrival.queued<=arrival.sample_end && arrival.sample_end<=arrival.quote_return &&
        interrupted.progress.phase==flitzfs::NativeMaintenancePhase::deferred &&
        interrupted.progress.deferral==flitzfs::NativeMaintenanceDeferral::foreground &&
        interrupted.dense_reaper_backlog==
            flitzfs::NativeRetirementBacklog{mounted_reaper_names.size(),0,mounted_reaper_names.size()},
        "mounted quote did not yield to the client queued during provider sampling");
    arrival.queued_inodes=interrupted.dense_reaper_backlog->queued_inodes;
    arrival.inspected_inodes=interrupted.dense_reaper_backlog->inspected_inodes;
    arrival.minimum_batches=interrupted.dense_reaper_backlog->minimum_batches;
    exchange.wait_for_acknowledgement();
    return *interrupted.dense_refused_append->minimum_retirement_bytes;
  };
  const auto interrupted=interrupted_price(arrivals[0]);
  const auto price=[&] {
    const auto result=quote(false);
    require(result.dense_reaper_backlog==
        flitzfs::NativeRetirementBacklog{mounted_reaper_names.size(),mounted_reaper_names.size(),mounted_reaper_batches},
        "mounted reaper full quote mispriced the queue");
    return *result.dense_refused_append->minimum_retirement_bytes;
  };
  const auto shortfall=price();
  require(shortfall==interrupted,
      "mounted foreground turn changed the refused reaper append");
  const auto after_quote=observer->calls();
  const auto units=(shortfall/flitzfs::kStoreCommitUnit)*mounted_reaper_batches;
  flitzfs::NativeDenseInteriorScan scan;
  flitzfs::NativeDenseInteriorOpportunity offer{scan,8192,1024,{},units};
  observed.dense_interior_opportunity=&offer;
  using Progress=flitzfs::NativeDenseInteriorRetirementProgress;
  const auto pinned=advance().dense_interior_retirement;
  require(pinned && pinned->progress==Progress::unavailable && observer->calls()==after_quote,
      "mounted reaper reclaimed the retained generation");
  for(std::size_t i=0;i<mounted_reaper_names.size();++i) {
    const auto last=mounted_reaper_extents[i]-1;
    const auto expected=mounted_reaper_input(i,last);
    require(retained->read(native_reaper_names[i],std::uint64_t{last}*flitzfs::kNativeExtentBytes,
        static_cast<std::uint32_t>(expected.size()))==expected,"mounted retirement changed a retained inode");
  }
  retained.reset();

  stage=130;
  observed.dense_interior_opportunity=nullptr;
  const auto retry=advance();
  require(retry.progress.deferral==flitzfs::NativeMaintenanceDeferral::capacity &&
      observer->calls().refusals==prior.refusals+2 && backing->extent()==ceiling,
      "releasing the retained reader changed the next refusal");
  const auto repeated_shortfall=interrupted_price(arrivals[1]);
  const auto complete_shortfall=price();
  require(repeated_shortfall==shortfall && complete_shortfall==shortfall,
      "the second foreground turn changed the refused reaper append");
  observed.dense_interior_opportunity=&offer;
  const auto fences=observer->calls().fences;
  const auto funded=advance().dense_interior_retirement;
  const auto retirement_fences=observer->calls().fences-fences;
  observed.dense_interior_opportunity=nullptr;
  require(funded && funded->progress==Progress::complete && funded->retired_mapped_bytes==units*flitzfs::kStoreCommitUnit &&
      retirement_fences==2 && backing->extent()==ceiling,"the original EOF could not fund the mounted reaper queue");
  for(std::uint64_t id=0;id<mounted_reaper_batches;++id) {
    const auto work=advance();
    const auto phase=id+1==mounted_reaper_batches?flitzfs::NativeMaintenancePhase::idle:
        flitzfs::NativeMaintenancePhase::publishing;
    require(work.reclaimed && work.progress.phase==phase && backing->extent()==ceiling,
        "funded mounted reaper did not complete its priced batch");
  }
  const auto sequence=[&] {
    const auto selected=view->snapshot();
    require(selected.sequence()==checkpoint+mounted_reaper_batches && !selected.needs_session_recovery() &&
        selected.list().size()==1 && selected.retirement_backlog(0)==flitzfs::NativeRetirementBacklog{},
        "mounted reaper did not leave an empty durable queue");
    return selected.sequence();
  }();
  external_origin_proof(session);
  finish_session(session,mount);
  MountedReaperReceipt receipt{};
  std::ranges::copy(commit(),receipt.source_commit.begin());
  receipt.source=GetCurrentProcessId();receipt.client=client;receipt.ceiling=ceiling;
  receipt.queued=mounted_reaper_names.size();receipt.batches=mounted_reaper_batches;receipt.initial_shortfall=shortfall;
  receipt.retired=funded->retired_mapped_bytes;receipt.retirement_fences=retirement_fences;
  receipt.pinned_refusal=1;receipt.provider_refusals=observer->calls().refusals;receipt.sequence=sequence;
  write_retirement_record(fixture.root/L"reaper-pressure-owner.bin",receipt);
  for(std::size_t i=0;i<arrivals.size();++i) {
    auto& arrival=arrivals[i];
    arrival.source_commit=receipt.source_commit;arrival.source=receipt.source;arrival.client=receipt.client;
    write_retirement_record(fixture.root/reaper_arrival_owner_names[i],arrival);
  }
}

void run_dense_reaper_pressure(const fs::path& executable) {
  source_fixture::Events protocol(true);
  const RetirementExchange exchange(true,protocol.token());
  const auto client=GetCurrentProcessId();
  source_fixture::Child source(executable,{L"--dense-reaper-pressure-child",protocol.token(),std::to_wstring(client)},
      mounted_reaper_process_budget);
  source.await(protocol,source_fixture::Phase::ready);
  const auto process=source.process_id();
  require(process&&process!=client,"mounted reaper source/client alias");
  const Fixture fixture(process,FixtureKind::dense_reaper_pressure);
  const auto mount=fixture.root/L"mount",path=mount/L"payload.bin";
  mounted_identity(mount);
  seed_mounted_retirement(path);
  for(std::size_t i=0;i<mounted_reaper_names.size();++i) {
    const auto name=mount/mounted_reaper_names[i];
    const Handle file(CreateFileW(name.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,
        FILE_FLAG_WRITE_THROUGH,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"create mounted reaper input");
    for(unsigned extent=0;extent<mounted_reaper_extents[i];++extent) {
      LARGE_INTEGER offset{};
      offset.QuadPart=static_cast<LONGLONG>(extent)*flitzfs::kNativeExtentBytes;
      checked(SetFilePointerEx(file.value,offset,nullptr,FILE_BEGIN),"seek mounted reaper input");
      write_bytes(file.value,mounted_reaper_input(i,extent));
    }
    checked(FlushFileBuffers(file.value),"flush mounted reaper input");
  }
  const auto open_read=[&](std::uint64_t offset) {
    Handle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_NO_BUFFERING,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"open mounted reaper foreground reader");
    LARGE_INTEGER position{};
    position.QuadPart=static_cast<LONGLONG>(offset);
    checked(SetFilePointerEx(file.value,position,nullptr,FILE_BEGIN),"position mounted reaper foreground reader");
    return file;
  };
  constexpr auto read_bytes=cut_bytes/2;
  std::array files{open_read(0),open_read(read_bytes)};
  require(files[0].value!=files[1].value,"mounted reaper foreground handles alias");
  protocol.signal(source_fixture::Phase::written);
  exchange.wait_for_request(source);
  for(const auto name:mounted_reaper_names)checked(DeleteFileW((mount/name).c_str()),"detach mounted reaper input");
  exchange.acknowledge();
  const auto expected=cut_data(retirement_seed_salt+retirement_seed_writes-1);
  const auto frequency=retirement_frequency();
  std::array<RetirementLoadInterval,reaper_arrival_client_names.size()> reads{};
  for(std::size_t i=0;i<reads.size();++i) {
    exchange.wait_for_request(source);
    alignas(4096) std::array<std::byte,read_bytes> output{};
    DWORD received=0;
    reads[i].begin=retirement_tick();
    checked(ReadFile(files[i].value,output.data(),static_cast<DWORD>(output.size()),&received,nullptr),
        "read uncached mounted reaper foreground bytes");
    reads[i].end=retirement_tick();
    require(received==output.size() && std::ranges::equal(output,std::span(expected).subspan(i*read_bytes,read_bytes)),
        "mounted reaper refusal changed the foreground payload");
    if(i+1==reads.size()) {
      for(auto& file:files)file.reset();
    }
    exchange.acknowledge();
  }
  const auto ended=source.result();
  require(ended.process_id==process && ended.exit_confirmed && !ended.timed_out && !ended.cancelled && !ended.exit_code &&
      source.retirement_confirmed() && source_fixture::cleanup_ok.load(),"mounted reaper source failed to retire");
  require_removed(mount);
  const auto verified=verify_retirement_reopen(fixture.root/L"dense-retirement.flfs",process,expected,true);
  const auto receipt=read_retirement_record<MountedReaperReceipt>(fixture.root/L"reaper-pressure-owner.bin");
  require(std::string_view(receipt.source_commit.data(),receipt.source_commit.size())==commit() &&
      receipt.source==process && receipt.client==client && receipt.ceiling==verified.image_end &&
      receipt.sequence==verified.sequence && receipt.queued==mounted_reaper_names.size() &&
      receipt.batches==mounted_reaper_batches && receipt.retired==receipt.initial_shortfall*receipt.batches &&
      receipt.retirement_fences==2 && receipt.pinned_refusal==1 && receipt.provider_refusals==2,
      "mounted reaper report differs from independent recovery");
  MountedReaperClientReceipt client_report{receipt.source_commit,{},process,client,verified.image_end,
      verified.checkpoint,verified.sequence};
  std::ranges::copy(verified.digest,client_report.payload_digest.begin());
  write_retirement_record(fixture.root/L"reaper-pressure-client.bin",client_report);
  for(std::size_t i=0;i<reads.size();++i) {
    const auto arrival=read_retirement_record<MountedReaperArrivalOwnerReceipt>(fixture.root/reaper_arrival_owner_names[i]);
    const auto read=reads[i];
    require(arrival.source_commit==receipt.source_commit && arrival.source==process && arrival.client==client &&
        arrival.frequency==frequency && arrival.released<=read.begin && read.begin<=arrival.queued &&
        arrival.queued<=arrival.sample_end && arrival.sample_end<=read.end && arrival.sample_end<=arrival.quote_return &&
        (!i || reads[i-1].end<=arrival.released) && arrival.queued_inodes==receipt.queued &&
        !arrival.inspected_inodes && arrival.minimum_batches==receipt.queued,
        "mounted foreground interval did not overlap the yielded reaper quote");
    const MountedReaperArrivalClientReceipt client_arrival{receipt.source_commit,process,client,frequency,read,
        i*read_bytes,read_bytes};
    write_retirement_record(fixture.root/reaper_arrival_client_names[i],client_arrival);
  }
  std::cout<<"mounted_dense_reaper_pressure source="<<process<<" client="<<client<<" ceiling="<<receipt.ceiling
      <<" queued="<<receipt.queued<<" batches="<<receipt.batches<<" retired="<<receipt.retired
      <<" retirement_fences="<<receipt.retirement_fences<<" checkpoint="<<verified.checkpoint
      <<" sequence="<<verified.sequence<<" digest="<<verified.digest
      <<" queued_during_sample="<<reads.size()<<" checked_after_yield=0 foreground_exact=1 writable_reopen=1\n";
}

void run_dense_retirement_load_arm(const fs::path& executable,unsigned units,RetirementMixedReceipt* mixed=nullptr) {
  const RetirementLoadTimer timer;
  auto expected=cut_data(retirement_seed_salt+retirement_seed_writes-1);
  constexpr auto read_bytes=cut_bytes/2;
  source_fixture::Events protocol(true);
  const RetirementExchange exchange(true,protocol.token());
  const auto client=GetCurrentProcessId();
  source_fixture::Child source(executable,{
      mixed?L"--dense-retirement-mixed-child":L"--dense-retirement-load-child",
      protocol.token(),std::to_wstring(client),std::to_wstring(units)},
      flitzfs::ProcessBudget{128,2000,30000});
  source.await(protocol,source_fixture::Phase::ready);
  const auto process=source.process_id();
  require(process&&process!=client,"mounted retirement load source/client alias");
  const Fixture fixture(process,mixed?FixtureKind::dense_retirement_mixed:FixtureKind::dense_retirement_load);
  const auto mount=fixture.root/L"mount",path=mount/L"payload.bin";
  mounted_identity(mount);
  seed_mounted_retirement(path);
  const DWORD access=GENERIC_READ|(mixed?GENERIC_WRITE:0);
  const DWORD flags=FILE_FLAG_NO_BUFFERING|(mixed?FILE_FLAG_WRITE_THROUGH:0);
  Handle file(CreateFileW(path.c_str(),access,FILE_SHARE_READ,nullptr,OPEN_EXISTING,flags,nullptr));
  checked(file.value!=INVALID_HANDLE_VALUE,"open uncached mounted retirement load reader");
  RetirementLoadClientReceipt receipt{};
  std::ranges::copy(commit(),receipt.source_commit.begin());
  receipt.source=process;receipt.client=client;receipt.units=units;
  receipt.schedule={retirement_tick()+timer.frequency()/20,timer.frequency()};
  write_retirement_record(fixture.root/retirement_load_schedule,receipt.schedule);
  protocol.signal(source_fixture::Phase::written);
  alignas(4096) std::array<std::byte,read_bytes> output{};
  for(std::size_t i=0;i<receipt.reads.size();++i) {
    auto& sample=receipt.reads[i];
    sample.offset=(i%2)*read_bytes;
    timer.wait_until(receipt.schedule.origin+i*(timer.frequency()/1000));
    if(mixed && i==retirement_mixed_read_split) {
      // The owner signals after its committed turns. Later reads keep their
      // planned times, so a delayed write burst stays visible as backlog.
      source.await(protocol,source_fixture::Phase::ack);
      expected=cut_data(retirement_seed_salt+retirement_seed_writes+static_cast<unsigned>(mixed->epoch));
      for(std::size_t j=0;j<mixed->writes.size();++j) {
        auto& write=mixed->writes[j];
        const auto offset=j*read_bytes;
        LARGE_INTEGER target{};target.QuadPart=static_cast<LONGLONG>(offset);
        checked(SetFilePointerEx(file.value,target,nullptr,FILE_BEGIN),"seek scheduled mounted write");
        std::ranges::copy(std::span(expected).subspan(offset,read_bytes),output.begin());
        write=flush_mounted_retirement_write(file,source,units,offset,output);
      }
    }
    LARGE_INTEGER start{};start.QuadPart=static_cast<LONGLONG>(sample.offset);
    checked(SetFilePointerEx(file.value,start,nullptr,FILE_BEGIN),"seek scheduled mounted read");
    DWORD transferred=0;
    sample.read.begin=retirement_tick();
    if(!ReadFile(file.value,output.data(),read_bytes,&transferred,nullptr)) {
      const auto error=GetLastError();
      fail_retirement_io(file,source,error,"scheduled mounted ReadFile index="+std::to_string(i)+
          " units="+std::to_string(units));
    }
    sample.read.end=retirement_tick();
    require(transferred==output.size()&&std::ranges::equal(output,std::span(expected).subspan(sample.offset,read_bytes)),
        "scheduled mounted read changed requested bytes");
  }
  file.reset();
  exchange.acknowledge();
  const auto ended=source.result();
  require(ended.process_id==process&&ended.exit_confirmed&&!ended.timed_out&&!ended.cancelled&&!ended.exit_code&&
      source.retirement_confirmed()&&source_fixture::cleanup_ok.load(),"mounted retirement load source failed to retire");
  require_removed(mount);
  const auto verified=verify_retirement_reopen(fixture.root/L"dense-retirement.flfs",process,expected,mixed!=nullptr);
  receipt.image_end=verified.image_end;
  std::ranges::copy(verified.digest,receipt.payload_digest.begin());
  if(mixed) {
    mixed->recovered_checkpoint=verified.checkpoint;mixed->recovered_sequence=verified.sequence;
    write_retirement_record(fixture.root/retirement_mixed_client,*mixed);
  }
  write_retirement_record(fixture.root/retirement_load_client,receipt);
  std::cout<<(mixed?"mounted_dense_retirement_mixed":"mounted_dense_retirement_load")
      <<" source="<<process<<" client="<<client<<" units="<<units
      <<" scheduled_reads="<<receipt.reads.size()<<" independent_cpu=exact retired=1\n";
}
void run_dense_retirement_load(const fs::path& executable,bool mixed) {
  constexpr auto arms=retirement_total_units+1;
  if(mixed) {
    for(unsigned epoch=0;epoch<retirement_mixed_epochs;++epoch)
      for(unsigned position=0;position<arms;++position) {
        RetirementMixedReceipt receipt;
        receipt.epoch=epoch;
        receipt.position=position;
        run_dense_retirement_load_arm(executable,(epoch+position)%arms,&receipt);
      }
  } else {
    for(unsigned units=0;units<arms;++units)run_dense_retirement_load_arm(executable,units);
  }
}

[[noreturn]] void park_publication(const source_fixture::Events& protocol) {
  protocol.signal(source_fixture::Phase::ack);
  Sleep(15000);
  throw std::runtime_error("Supervisor did not retire the paused publication");
}
class PublicationIo final:public flitzfs::StoreByteIo {
 public:
  PublicationIo(std::shared_ptr<flitzfs::StoreByteIo> backing,PublicationCut cut,PublicationOperation operation,
      const source_fixture::Events& protocol):
      backing_(std::move(backing)),cut_(cut),operation_(operation),protocol_(protocol),
      replacement_(operation==PublicationOperation::mapped_write?cut_mapped_data(7,119):cut_data(119)) {}
  std::uint64_t extent() const override{return backing_->extent();}
  flitzfs::StoreIoContract contract() const noexcept override{return backing_->contract();}
  void admit_write(std::uint64_t end) override{backing_->admit_write(end);}
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override{backing_->read_exact(at,out);}
  void write_exact(std::uint64_t at,std::span<const std::byte> bytes) override {
    if(active==this) {
      constexpr auto image=flitzfs::kNativeVolumeFileImageOffset;
      constexpr auto unit=flitzfs::kStoreCommitUnit;
      require(at>=image,"Armed write reached the volume selector or advisory area");
      const auto relative=at-image;
      if(relative<2*unit) {
        // The paged root is 4 KiB at the start of its isolated commit unit.
        require(barriers_==roots_+1 && (relative==0 || relative==unit) && bytes.size()==4096,
            "Armed write did not publish the expected image root after its preceding barrier");
        const auto slot=1U<<static_cast<unsigned>(relative/unit);
        require(!(root_slots_&slot),"Armed write reused an image root slot");
        root_slots_|=slot;++roots_;
      } else {
        require(!barriers_ && !roots_,"Armed write appended data after root publication began");
        ++payload_writes_;
      }
    }
    backing_->write_exact(at,bytes);
  }
  void flush() override {
    if(active!=this){backing_->flush();return;}
    require(payload_writes_ && roots_==barriers_ && roots_<=2,"Unexpected armed image flush boundary");
    if(cut_==PublicationCut::before_commit && roots_==0)park_publication(protocol_);
    backing_->flush();
    ++barriers_;
    if((cut_==PublicationCut::after_first_copy && roots_==1) ||
        (cut_==PublicationCut::after_second_copy && roots_==2))park_publication(protocol_);
  }
  bool armed_for(PublicationOperation operation) const noexcept {
    return operation==operation_ && WaitForSingleObject(protocol_.get(source_fixture::Phase::written),0)==WAIT_OBJECT_0;
  }
  bool matches_write(PVOID data,UINT64 offset,ULONG length,BOOLEAN constrained) const noexcept {
    if(!data)return false;
    auto bytes=std::span<const std::byte>(static_cast<const std::byte*>(data),length);
    if(armed_for(PublicationOperation::write))
      return offset==0 && std::ranges::equal(replacement_,bytes);
    if(!armed_for(PublicationOperation::mapped_write) || offset>cut_mapped_offset ||
        length<cut_mapped_offset+cut_mapped_bytes-offset)return false;
    const auto expected=std::span(replacement_).subspan(static_cast<std::size_t>(offset));
    // A paging write can include bytes past EOF, which must be constrained.
    if(constrained && bytes.size()>expected.size())bytes=bytes.first(expected.size());
    return bytes.size()<=expected.size() && std::ranges::equal(expected.first(bytes.size()),bytes);
  }
  bool claim() noexcept{return !claimed_.exchange(true,std::memory_order_acq_rel);}
  static thread_local PublicationIo* active;
 private:
  std::shared_ptr<flitzfs::StoreByteIo> backing_;
  const PublicationCut cut_;
  const PublicationOperation operation_;
  const source_fixture::Events& protocol_;
  const std::vector<std::byte> replacement_;
  std::atomic<bool> claimed_{false};
  unsigned payload_writes_=0,roots_=0,root_slots_=0,barriers_=0;
};
thread_local PublicationIo* PublicationIo::active=nullptr;
PublicationIo* cut_backing=nullptr;
const FSP_FILE_SYSTEM_INTERFACE* cut_original=nullptr;
FSP_FILE_SYSTEM_INTERFACE cut_callbacks{};
template<class Invoke>
NTSTATUS publication_callback(bool matches,Invoke&& invoke) noexcept {
  if(!matches)return invoke();
  if(!cut_backing->claim())return STATUS_INVALID_DEVICE_STATE;
  PublicationIo::active=cut_backing;
  const auto status=invoke();
  PublicationIo::active=nullptr;
  return status;
}
NTSTATUS cut_write(FSP_FILE_SYSTEM* fs,PVOID context,PVOID buffer,UINT64 offset,ULONG length,
    BOOLEAN append,BOOLEAN constrained,PULONG written,FSP_FSCTL_FILE_INFO* info) noexcept {
  return publication_callback(cut_backing->matches_write(buffer,offset,length,constrained),[&] {
    return cut_original->Write(fs,context,buffer,offset,length,append,constrained,written,info);
  });
}
NTSTATUS cut_shrink(FSP_FILE_SYSTEM* fs,PVOID context,UINT64 size,BOOLEAN allocation,
    FSP_FSCTL_FILE_INFO* info) noexcept {
  const bool matches=cut_backing->armed_for(PublicationOperation::shrink) && !allocation && size==cut_shrunk_bytes;
  return publication_callback(matches,[&] {return cut_original->SetFileSize(fs,context,size,allocation,info);});
}
NTSTATUS cut_rename(FSP_FILE_SYSTEM* fs,PVOID context,PWSTR path,PWSTR destination,BOOLEAN replace) noexcept {
  // WinFsp can supply a normalized source name and a caller-spelled destination.
  const bool matches=cut_backing->armed_for(PublicationOperation::rename) && path && destination &&
      CompareStringOrdinal(path,-1,L"\\payload.bin",-1,TRUE)==CSTR_EQUAL &&
      CompareStringOrdinal(destination,-1,L"\\renamed.bin",-1,TRUE)==CSTR_EQUAL;
  return publication_callback(matches,[&] {return cut_original->Rename(fs,context,path,destination,replace);});
}
NTSTATUS create_cut_filesystem(PWSTR device,const FSP_FSCTL_VOLUME_PARAMS* params,
    const FSP_FILE_SYSTEM_INTERFACE* callbacks,FSP_FILE_SYSTEM** output) noexcept {
  if(!cut_backing || cut_original || !callbacks || !callbacks->Write || !callbacks->SetFileSize || !callbacks->Rename)
    return STATUS_INVALID_PARAMETER;
  cut_original=callbacks;
  cut_callbacks=*callbacks;
  cut_callbacks.Write=cut_write;
  cut_callbacks.SetFileSize=cut_shrink;
  cut_callbacks.Rename=cut_rename;
  return FspFileSystemCreate(device,params,&cut_callbacks,output);
}


class SelectorPublicationObserver final:public flitzfs::detail::VolumeFileObserver {
 public:
  SelectorPublicationObserver(PublicationCut cut,const source_fixture::Events& protocol,
      std::optional<SealedBoundary> sealed={},bool volatile_workspace=false):
      cut_(cut),protocol_(protocol),sealed_(sealed),volatile_workspace_(volatile_workspace) {}
  static thread_local const SelectorPublicationObserver* active;
  void prepare_publication(bool ready) noexcept {publication_ready_=ready;}
  bool workspace_complete() const noexcept {
    return alternate_written_ && (volatile_workspace_ || workspace_retired_);
  }
  std::string describe() const {
    return " candidate_written="+std::to_string(alternate_bytes_)+
        " workspace_reclaimed="+std::to_string(workspace_retired_)+
        " candidate_flushed="+std::to_string(candidate_flushed_)+" selector_writes="+std::to_string(roots_);
  }
  void before_write(std::uint64_t at,std::size_t bytes) override {
    if(active!=this)return;
    constexpr auto unit=flitzfs::kStoreCommitUnit;
    constexpr auto image=flitzfs::kNativeVolumeFileImageOffset;
    if(at<flitzfs::kVolumeHeadBytes) {
      require(alternate_flushed_ && roots_==barriers_ && roots_<2 && (at==0 || at==unit) && bytes==unit,
          "Unqualified selector write or unflushed replacement");
      const auto mask=1U<<static_cast<unsigned>(at/unit);
      require(!(root_slots_&mask),"Selector wrote the same slot twice");
      if(sealed_) {
        require(*sealed_!=SealedBoundary::stale && candidate_flushed_ && workspace_complete(),
            "Sealed selector reached publication without its candidate fence or after invalidation");
        stop_at(roots_?SealedBoundary::before_second_write:SealedBoundary::before_first_write);
      } else if(roots_==0 && cut_==PublicationCut::before_commit)park_publication(protocol_);
      root_slots_|=mask;++roots_;
    } else if(at>=selector_alternate_offset && at-selector_alternate_offset<selector_limits.maximum_physical_bytes) {
      alternate_bytes_+=bytes;
      alternate_written_=true;
      alternate_flushed_=false;
    } else if(at>=image && at<selector_alternate_offset) {
      throw std::runtime_error("Mounted reclamation attempted to write the retained source");
    }
  }
  void before_flush() override {
    if(active!=this || !sealed_)return;
    if(roots_!=barriers_) {
      stop_at(roots_==1?SealedBoundary::before_first_flush:SealedBoundary::before_second_flush);
    } else if(publication_ready_ && roots_==0) {
      require(alternate_flushed_ && workspace_complete() && !candidate_flushed_,
          "Sealed candidate fence was not the first operation after verification");
      candidate_flushing_=true;
      stop_at(SealedBoundary::before_candidate_flush);
    }
  }
  void after_flush() override {
    if(active!=this)return;
    if(alternate_written_)alternate_flushed_=true;
    if(workspace_reclaiming_) {
      workspace_reclaiming_=false;
      workspace_retired_=true;
      stop_at(SealedBoundary::after_workspace_flush);
    }
    if(candidate_flushing_) {
      candidate_flushing_=false;
      candidate_flushed_=true;
    }
    if(roots_==barriers_)return;
    require(roots_==barriers_+1,"Selector slots advanced without ordered flushes");
    ++barriers_;
    if(sealed_)stop_at(roots_==1?SealedBoundary::after_first_flush:SealedBoundary::after_second_flush);
    else if((cut_==PublicationCut::after_first_copy && roots_==1) ||
        (cut_==PublicationCut::after_second_copy && roots_==2))park_publication(protocol_);
  }
  void before_reclaim(std::uint64_t at,std::uint64_t bytes) override {
    if(active!=this)return;
    constexpr auto image=flitzfs::kNativeVolumeFileImageOffset;
    require(at>=selector_alternate_offset || (at<=image && bytes<=image-at),
        "Mounted reclamation attempted to retire the selected source before publication");
    if(sealed_ && at>=selector_alternate_offset &&
        at-selector_alternate_offset<selector_limits.maximum_physical_bytes) {
      require(!volatile_workspace_,"A volatile probe fell back to writing a private file workspace");
      require(bytes<=selector_limits.maximum_physical_bytes-(at-selector_alternate_offset),
          "Workspace retirement crossed the inactive image range");
      workspace_reclaiming_=true;
      stop_at(SealedBoundary::before_workspace_reclaim);
    }
  }
 private:
  void stop_at(SealedBoundary boundary) const {
    if(sealed_==boundary)park_publication(protocol_);
  }
  const PublicationCut cut_;
  const source_fixture::Events& protocol_;
  const std::optional<SealedBoundary> sealed_;
  const bool volatile_workspace_;
  std::uint64_t alternate_bytes_=0;
  unsigned roots_=0,root_slots_=0,barriers_=0;
  bool alternate_written_=false,alternate_flushed_=false;
  bool publication_ready_=false,candidate_flushing_=false,candidate_flushed_=false;
  bool workspace_reclaiming_=false,workspace_retired_=false;
};
thread_local const SelectorPublicationObserver* SelectorPublicationObserver::active=nullptr;

template<class Complete>
void advance_selector_work(flitzfs::WinFspNativeSession& session,flitzfs::WindowsMaintenanceHost& host,
    SelectorPublicationObserver* observer,
    std::uint64_t timeout_ms,Complete&& complete) {
  const auto deadline=GetTickCount64()+timeout_ms;
  auto continuation=flitzfs::WinFspMaintenanceContinuation::none;
  flitzfs::NativeMaintenanceProgress last;
  unsigned opportunities=0,continued=0;
  struct ActivePublication {
    explicit ActivePublication(const SelectorPublicationObserver* observer){SelectorPublicationObserver::active=observer;}
    ~ActivePublication(){SelectorPublicationObserver::active=nullptr;}
  } active(observer);
  const auto consume=[&](const flitzfs::WinFspMaintenanceResult& result) {
    require(!result.compaction_failed && result.state!=flitzfs::WinFspMaintenanceState::unavailable,
        "Mounted selector maintenance failed");
    last=result.progress;
    continuation=result.continuation;
    return complete(result);
  };
  while(GetTickCount64()<deadline) {
    const auto observed=host.observe(false);
    if(observed.valid) {
      flitzfs::MaintenanceThreadScope priority;
      require(priority.active(),"Selector fixture could not lower maintenance priority");
      ++opportunities;
      bool done=consume(session.advance_background_maintenance(observed,GetTickCount64(),{},continuation,false));
      while(!done && continuation!=flitzfs::WinFspMaintenanceContinuation::none &&
          flitzfs::can_continue_preparation(last) && GetTickCount64()<deadline) {
        const auto fresh=host.continue_preparation(250);
        if(!fresh)break;
        ++continued;
        done=consume(session.advance_background_maintenance(*fresh,GetTickCount64(),{},continuation,false));
      }
      require(priority.finish(),"Selector fixture could not restore maintenance priority");
      if(done)return;
    }
    require(host.status()!=flitzfs::MaintenanceHostStatus::unavailable,"Selector fixture could not read guest resources");
    Sleep(40);
  }
  throw std::runtime_error("Mounted maintenance did not reach the boundary, phase="+
      std::to_string(static_cast<unsigned>(last.phase))+" deferral="+
      std::to_string(static_cast<unsigned>(last.deferral))+" opportunities="+std::to_string(opportunities)+
      " continuations="+std::to_string(continued)+" sampled="+std::to_string(last.sampled_extents)+
      (observer?observer->describe():std::string{}));
}
void retire_selector_range(flitzfs::WinFspNativeSession& session,flitzfs::WindowsMaintenanceHost& host,
    const flitzfs::NativeVolumeRangeIo& ranges,std::uint64_t offset) {
  const auto retired=[&]{return ranges.allocated_extent(offset,selector_limits.maximum_physical_bytes)==0;};
  if(retired())return;
  advance_selector_work(session,host,nullptr,8000,[&](const auto& progress) {
    require(!progress.compacted,"Range retirement started another image handoff");
    return retired();
  });
}
void publication_source(std::wstring_view token,PublicationCut cut,PublicationOperation operation,
    std::optional<SealedBoundary> sealed={},std::wstring_view continued={},bool volatile_workspace=false) {
  require_probe_job();stage=70;
  source_fixture::Events protocol(false,std::wstring(token));
  Fixture fixture;
  try {
    const auto mount=fixture.root/L"mount",path=fixture.root/L"inflight.flfs";
    const bool selector=operation==PublicationOperation::image_switch;
    const auto limits=selector?selector_limits:(operation==PublicationOperation::write?cut_write_limits:cut_metadata_limits);
    auto api=flitzfs::linked_winfsp_session_api();
    std::shared_ptr<SelectorPublicationObserver> selector_observer;
    std::shared_ptr<flitzfs::StoreByteIo> backing;
    if(selector) {
      selector_observer=std::make_shared<SelectorPublicationObserver>(cut,protocol,sealed,volatile_workspace);
      backing=flitzfs::detail::new_observed_volume_file(path,selector_contract,
          flitzfs::kNativeVolumeFileImageOffset+3*limits.maximum_physical_bytes,selector_observer);
    } else {
      auto provider=flitzfs::detail::new_volume_file(path,cut_contract,
          flitzfs::kNativeVolumeFileImageOffset+limits.maximum_physical_bytes);
      auto tap=std::make_shared<PublicationIo>(std::move(provider),cut,operation,protocol);
      cut_backing=tap.get();
      backing=std::move(tap);
      api.create=create_cut_filesystem;
    }
    const auto volume=cut_volume_identity(GetCurrentProcessId());
    auto image=volume;image.back()^=std::byte{1};
    auto adapter=flitzfs::WinFspNativeWritable::create_file_volume(backing,volume,image,limits,cut_compression);
    if(volatile_workspace)adapter->enable_paired_seal_memory();
    flitzfs::WinFspNativeSession session(std::move(adapter),api);
    require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"Publication-cut source mount");
    protocol.signal(source_fixture::Phase::ready);
    if(operation==PublicationOperation::write)protocol.wait_written();
    else require(WaitForSingleObject(protocol.get(source_fixture::Phase::written),15000)==WAIT_OBJECT_0,
        "Mounted population exceeded its preparation deadline");
    if(selector_observer) {
      const auto* ranges=dynamic_cast<const flitzfs::NativeVolumeRangeIo*>(backing.get());
      require(ranges && ranges->supports_reclaimable_ranges(),"Selector fixture needs NTFS sparse ranges");
      const bool live=sealed==SealedBoundary::live;
      const bool stale=sealed==SealedBoundary::stale;
      std::optional<source_fixture::Events> completion;
      if(live || stale)completion.emplace(false,std::wstring(continued));
      flitzfs::WindowsMaintenanceHost host; // Keep observations monotonic throughout this session.
      bool changed=false;
      advance_selector_work(session,host,selector_observer.get(),sealed?78000:15000,[&](const auto& progress) {
        const bool ready=selector_observer->workspace_complete() &&
            progress.progress.phase==flitzfs::NativeMaintenancePhase::publishing;
        if(stale && ready && !changed) {
          protocol.signal(source_fixture::Phase::ack);
          completion->wait_written();
          changed=true;
        }
        selector_observer->prepare_publication(ready && !changed);
        if(progress.compacted) {
          require(live && progress.sealed_image,"Mounted maintenance passed the intended cut or selected a mirror");
          return true;
        }
        return stale && changed &&
            !ranges->allocated_extent(selector_alternate_offset,selector_limits.maximum_physical_bytes);
      });
      if(live) {
        protocol.signal(source_fixture::Phase::ack);
        completion->wait_written();
        retire_selector_range(session,host,*ranges,flitzfs::kNativeVolumeFileImageOffset);
      }
      finish_session(session,mount);
      return;
    }
    Sleep(20000);
    throw std::runtime_error("Publication-cut source was not retired");
  }catch(const std::exception& failure) {
    try {
      const auto message=std::string_view(failure.what()).substr(0,1024);
      const auto* data=reinterpret_cast<const std::byte*>(message.data());
      write_new(fixture.root/L"publication-source-error.txt",std::vector<std::byte>(data,data+message.size()));
    }catch(...) {}
    throw;
  }
}
void publication_resumer(std::wstring_view token,DWORD source,flitzfs::StoreIoContract contract,
    bool retire_pair=false) {
  require_probe_job();stage=71;
  source_fixture::Events protocol(false,std::wstring(token));
  Fixture fixture(source);
  require_removed(fixture.root/L"mount");
  const auto mount=fixture.root/L"resume-mount";
  const auto path=fixture.root/L"inflight.flfs";
  const auto volume=cut_volume_identity(source);
  const auto epoch=retire_pair?flitzfs::NativeVolumeFile::inspect(path,volume).info().selection.epoch:0;
  auto backing=retire_pair?flitzfs::detail::reopen_volume_file(path,contract,
      flitzfs::kNativeVolumeFileImageOffset+3*selector_limits.maximum_physical_bytes):nullptr;
  auto adapter=backing?flitzfs::WinFspNativeWritable::resume_file_volume(backing,volume,cut_compression):
      flitzfs::WinFspNativeWritable::resume_file_volume(path,contract,volume,cut_compression);
  flitzfs::WinFspNativeSession session(std::move(adapter),flitzfs::linked_winfsp_session_api());
  require(session.start({mount.native(),true,true})==STATUS_SUCCESS,"Publication-cut continuation mount");
  protocol.signal(source_fixture::Phase::ready);
  protocol.wait_written();
  if(retire_pair) {
    const auto* ranges=dynamic_cast<const flitzfs::NativeVolumeRangeIo*>(backing.get());
    require(ranges,"Recovery fixture lost its sparse provider");
    flitzfs::WindowsMaintenanceHost host;
    retire_selector_range(session,host,*ranges,
        epoch%2?selector_alternate_offset:flitzfs::kNativeVolumeFileImageOffset);
  }
  finish_session(session,mount);
}
std::uint64_t mounted_cut_inode(HANDLE file) {
  BY_HANDLE_FILE_INFORMATION info{};
  checked(GetFileInformationByHandle(file,&info),"Inspect pending publication inode");
  return (static_cast<std::uint64_t>(info.nFileIndexHigh)<<32)|info.nFileIndexLow;
}
class PendingMountedWrite final {
 public:
  explicit PendingMountedWrite(const fs::path& path):
      done_(CreateEventW(nullptr,TRUE,FALSE,nullptr)),
      file_(CreateFileW(path.c_str(),GENERIC_WRITE|FILE_READ_ATTRIBUTES,
          FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
          FILE_FLAG_OVERLAPPED|FILE_FLAG_NO_BUFFERING|FILE_FLAG_WRITE_THROUGH,nullptr)) {
    checked(file_.value!=INVALID_HANDLE_VALUE,"Open existing file for pending publication");
    checked(done_.value!=nullptr,"Pending publication event");
    const auto replacement=cut_data(119);
    std::copy(replacement.begin(),replacement.end(),bytes_.begin());
    operation_.hEvent=done_.value;
  }
  ~PendingMountedWrite() {
    if(!pending_)return;
    (void)CancelIoEx(file_.value,&operation_);
    if(WaitForSingleObject(done_.value,5000)!=WAIT_OBJECT_0)std::terminate();
    DWORD transferred=0;
    if(!GetOverlappedResult(file_.value,&operation_,&transferred,FALSE) && GetLastError()==ERROR_IO_INCOMPLETE)
      std::terminate(); // The kernel still owns the request and buffer. Keep both until process exit.
  }
  std::uint64_t inode() const {return mounted_cut_inode(file_.value);}
  void submit() {
    const auto accepted=WriteFile(file_.value,bytes_.data(),static_cast<DWORD>(bytes_.size()),nullptr,&operation_);
    pending_=!accepted && GetLastError()==ERROR_IO_PENDING;
    require(pending_,"Publication write did not enter the pending state");
  }
  void verify_pending() {
    DWORD transferred=0;
    require(!GetOverlappedResult(file_.value,&operation_,&transferred,FALSE) &&
        GetLastError()==ERROR_IO_INCOMPLETE,"Windows replied before the publication cut");
  }
  DWORD retire_after_owner() {
    require(WaitForSingleObject(done_.value,5000)==WAIT_OBJECT_0,"Pending write did not complete after owner retirement");
    DWORD transferred=0;
    const auto accepted=GetOverlappedResult(file_.value,&operation_,&transferred,FALSE);
    const auto error=accepted?ERROR_SUCCESS:GetLastError();
    pending_=error==ERROR_IO_INCOMPLETE;
    require(!pending_ && error,"Interrupted write was acknowledged or remained pending");
    checked(file_.close(),"Close interrupted publication handle");
    return error;
  }
 private:
  source_fixture::Handle done_,file_;
  OVERLAPPED operation_{};
  alignas(4096) std::array<std::byte,cut_bytes> bytes_{};
  bool pending_=false;
};
enum class MappedWriteStage {create_mapping,map_view,flush_view,flush_file,unmap,complete};
constexpr std::array<std::wstring_view,6> mapped_stages{
    L"create-mapping",L"map-view",L"flush-view",L"flush-file",L"unmap",L"complete"};
struct MappedWriteResult {
  DWORD error=ERROR_SUCCESS;
  MappedWriteStage stage=MappedWriteStage::complete;
};
MappedWriteResult write_mapped(HANDLE file,unsigned salt) noexcept {
  Handle mapping(CreateFileMappingW(file,nullptr,PAGE_READWRITE,0,0,nullptr));
  if(!mapping.value)return {GetLastError(),MappedWriteStage::create_mapping};
  auto* const view=static_cast<std::byte*>(MapViewOfFile(mapping.value,FILE_MAP_WRITE,0,0,cut_bytes));
  if(!view)return {GetLastError(),MappedWriteStage::map_view};
  const auto patch=mapped_patch(salt);
  std::copy(patch.begin(),patch.end(),view+cut_mapped_offset);
  MappedWriteResult result;
  if(!FlushViewOfFile(view,cut_bytes))result={GetLastError(),MappedWriteStage::flush_view};
  else if(!FlushFileBuffers(file))result={GetLastError(),MappedWriteStage::flush_file};
  if(!UnmapViewOfFile(view) && !result.error)result={GetLastError(),MappedWriteStage::unmap};
  return result;
}

// These synchronous client operations retain the handle and thread through
// owner retirement, including any mapped view with outstanding I/O.
class PendingMountedOperation final {
 public:
  PendingMountedOperation(const fs::path& path,PublicationOperation operation):
      path_(path),destination_(path.parent_path()/L"renamed.bin"),operation_(operation),
      file_(CreateFileW(path.c_str(),operation==PublicationOperation::mapped_write?
          (GENERIC_READ|GENERIC_WRITE):(GENERIC_WRITE|DELETE|FILE_READ_ATTRIBUTES),
          FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
          operation==PublicationOperation::mapped_write?0:FILE_FLAG_WRITE_THROUGH,nullptr)) {
    checked(file_.value!=INVALID_HANDLE_VALUE,"Open existing file for pending publication");
  }
  ~PendingMountedOperation() {
    if(!thread_.joinable())return;
    (void)CancelSynchronousIo(thread_.native_handle());
    if(WaitForSingleObject(thread_.native_handle(),5000)!=WAIT_OBJECT_0)std::terminate();
    thread_.join();
  }
  std::uint64_t inode() const {return mounted_cut_inode(file_.value);}
  void submit() {
    thread_=std::thread([this] {
      if(operation_==PublicationOperation::mapped_write) {
        mapped_=write_mapped(file_.value,119);result_=mapped_.error;
      } else {
        FILE_END_OF_FILE_INFO eof{};
        eof.EndOfFile.QuadPart=cut_shrunk_bytes;
        const BOOL success=operation_==PublicationOperation::shrink?
            SetFileInformationByHandle(file_.value,FileEndOfFileInfo,&eof,sizeof(eof)):
            MoveFileExW(path_.c_str(),destination_.c_str(),0);
        result_=success?ERROR_SUCCESS:GetLastError();
      }
      responded_.store(true,std::memory_order_release);
    });
  }
  std::wstring_view mapped_stage() const noexcept {return mapped_stages[static_cast<std::size_t>(mapped_.stage)];}
  void await_cut(source_fixture::Child& source,source_fixture::Events& protocol) {
    const HANDLE waits[]{protocol.get(source_fixture::Phase::ack),thread_.native_handle(),source.result_event()};
    const auto wait=WaitForMultipleObjects(static_cast<DWORD>(std::size(waits)),waits,FALSE,5000);
    if(wait==WAIT_OBJECT_0) {
      require(!responded_.load(std::memory_order_acquire),"Windows replied before the synchronous publication cut");
      return;
    }
    if(wait==WAIT_OBJECT_0+1) {
      thread_.join();
      throw std::runtime_error("Windows completed the synchronous operation before a publication cut, status="+
          std::to_string(result_)+" mapped_stage="+std::to_string(static_cast<unsigned>(mapped_.stage)));
    }
    if(wait==WAIT_TIMEOUT)source.request_cancel();
    if(wait==WAIT_TIMEOUT || wait==WAIT_OBJECT_0+2) {
      const auto ended=source.result();
      throw std::runtime_error("Synchronous operation did not reach the publication cut, wait="+std::to_string(wait)+
          " exit="+std::to_string(ended.exit_code)+" confirmed="+std::to_string(ended.exit_confirmed));
    }
    checked(FALSE,"Synchronous publication wait");
  }
  DWORD retire_after_owner() {
    require(WaitForSingleObject(thread_.native_handle(),5000)==WAIT_OBJECT_0,
        "Synchronous operation did not complete after owner retirement");
    thread_.join();
    require(responded_.load(std::memory_order_acquire) && result_!=ERROR_SUCCESS,
        "Interrupted synchronous operation was acknowledged");
    if(operation_==PublicationOperation::mapped_write)
      require(mapped_.stage==MappedWriteStage::flush_view || mapped_.stage==MappedWriteStage::flush_file,
          "Mapped operation did not reach an explicit flush");
    checked(file_.close(),"Close interrupted synchronous handle");
    return result_;
  }
 private:
  const fs::path path_,destination_;
  const PublicationOperation operation_;
  source_fixture::Handle file_;
  std::thread thread_;
  std::atomic<bool> responded_{false};
  DWORD result_=ERROR_SUCCESS;
  MappedWriteResult mapped_;
};
void seed_cut_file(const fs::path& path,const std::vector<std::byte>& bytes) {
  Handle file(CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
  if(file.value==INVALID_HANDLE_VALUE) {
    const auto error=GetLastError();
    std::wcerr<<L"publication_fixture_create_failed name="<<path.filename().native()<<L" error="<<error<<L'\n';
    throw std::system_error(static_cast<int>(error),std::system_category(),"Create new publication fixture file");
  }
  write_bytes(file.value,bytes);
}
std::string cut_neighbor_name(unsigned index) {return "neighbor-"+std::to_string(index)+".bin";}
std::vector<std::byte> cut_neighbor_data(unsigned index,bool recreated=false) {
  auto bytes=cut_data((recreated?221:151)+index);
  bytes.resize(257+index*11);
  return bytes;
}
std::uint64_t mounted_inode_at(const fs::path& path) {
  const Handle file(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
      nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
  checked(file.value!=INVALID_HANDLE_VALUE,"Open existing publication neighbor for inode verification");
  return mounted_cut_inode(file.value);
}

void run_publication_continuation(const fs::path& executable,const Fixture& fixture,DWORD source_id,
    const std::string& target,const std::vector<std::byte>& expected,bool paired,bool retire_pair=false) {
  constexpr flitzfs::ProcessBudget budget{128,2000,30000};
  source_fixture::Events continuation(true);
  source_fixture::Child resumer(executable,
      {retire_pair?L"--publication-sealed-resumer":(paired?L"--publication-selector-resumer":L"--publication-cut-resumer"),
       continuation.token(),std::to_wstring(source_id)},budget);
  resumer.await(continuation,source_fixture::Phase::ready);
  const auto mount=fixture.root/L"resume-mount";
  mounted_identity(mount);
  require(read_all(mount/target,expected.size())==expected,"Fresh mount read different recovered bytes");
  seed_cut_file(mount/L"continuation.bin",cut_data(61));
  continuation.signal(source_fixture::Phase::written);
  const auto ended=resumer.result();
  require(ended.process_id && ended.process_id!=source_id && ended.exit_code==0 && ended.exit_confirmed &&
      !ended.cancelled && !ended.timed_out && resumer.retirement_confirmed(),"Publication continuation retirement unconfirmed");
  require_removed(mount);
}
void run_publication_cut(const fs::path& executable,PublicationCut point,PublicationOperation operation) {
  stage=72;
  const auto name=cut_names[static_cast<std::size_t>(point)];
  const auto operation_name=operation_names[static_cast<std::size_t>(operation)];
  const bool synchronous=operation!=PublicationOperation::write;
  const bool mapped=operation==PublicationOperation::mapped_write;
  source_fixture::Events protocol(true);
  constexpr flitzfs::ProcessBudget budget{128,2000,30000};
  // On exception the source supervisor retires before either client's buffer or handle can be released.
  std::optional<PendingMountedWrite> pending_write;
  std::optional<PendingMountedOperation> pending_sync;
  source_fixture::Child source(executable,{L"--publication-cut-source",protocol.token(),std::wstring(name),
      std::wstring(operation_name)},budget);
  source.await(protocol,source_fixture::Phase::ready);
  const auto source_id=source.process_id();
  require(source_id && source_id!=GetCurrentProcessId(),"Publication owner and client alias");
  Fixture fixture(source_id);
  const auto mount=fixture.root/L"mount",path=fixture.root/L"inflight.flfs";
  mounted_identity(mount);
  seed_cut_file(mount/L"payload.bin",cut_data(7));
  seed_cut_file(mount/L"witness.bin",cut_data(29));
  if(mapped) {
    const Handle witness(CreateFileW((mount/L"witness.bin").c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    checked(witness.value!=INVALID_HANDLE_VALUE,"Open mapped publication witness");
    const auto result=write_mapped(witness.value,211);
    if(result.error)throw std::runtime_error("Acknowledged witness mapping failed, status="+
        std::to_string(result.error)+" stage="+std::to_string(static_cast<unsigned>(result.stage)));
  }
  const std::string population=mapped?"rotated-population":"population";
  std::uint64_t recreated_inode=0;
  if(synchronous) {
    const auto folder=mount/L"population";
    checked(CreateDirectoryW(folder.c_str(),nullptr),"Create mounted population directory");
    for(unsigned i=0;i<cut_neighbors;++i)seed_cut_file(folder/cut_neighbor_name(i),cut_neighbor_data(i));
    if(mapped) {
      const auto recreated=folder/cut_neighbor_name(cut_recreated_neighbor);
      const auto previous_inode=mounted_inode_at(recreated);
      checked(DeleteFileW(recreated.c_str()),"Delete acknowledged publication neighbor");
      seed_cut_file(recreated,cut_neighbor_data(cut_recreated_neighbor,true));
      recreated_inode=mounted_inode_at(recreated);
      require(recreated_inode && recreated_inode!=previous_inode,"Recreated neighbor reused its retired inode");
      checked(MoveFileExW(folder.c_str(),(mount/population).c_str(),0),"Rename mounted publication population");
    }
    pending_sync.emplace(mount/L"payload.bin",operation);
  } else pending_write.emplace(mount/L"payload.bin");
  const auto inode=synchronous?pending_sync->inode():pending_write->inode();
  require(inode!=0,"Publication trial lacked a stable file index");
  protocol.signal(source_fixture::Phase::written);
  if(synchronous)pending_sync->submit();
  else pending_write->submit();
  if(synchronous)pending_sync->await_cut(source,protocol);
  else {
    source.await(protocol,source_fixture::Phase::ack);
    pending_write->verify_pending();
  }
  require(source.request_cancel(),"Publication source cancellation was not admitted");
  const auto retired=source.result();
  require(retired.process_id==source_id && retired.cancelled && !retired.timed_out && retired.exit_confirmed &&
      retired.exit_code==ERROR_CANCELLED && source.retirement_confirmed(),"Publication source retirement unconfirmed");
  const auto error=synchronous?pending_sync->retire_after_owner():pending_write->retire_after_owner();
  const auto mapped_stage=mapped?pending_sync->mapped_stage():std::wstring_view{};
  pending_sync.reset();
  pending_write.reset();
  require_removed(mount);
  const bool expects_new=point!=PublicationCut::before_commit;
  const bool renamed=expects_new && operation==PublicationOperation::rename;
  const std::string name_on_disk=renamed?"renamed.bin":"payload.bin";
  auto expected=cut_data(expects_new && operation==PublicationOperation::write?119:7);
  if(expects_new && operation==PublicationOperation::shrink)expected.resize(cut_shrunk_bytes);
  if(expects_new && mapped)expected=cut_mapped_data(7,119);
  const auto witness=mapped?cut_mapped_data(29,211):cut_data(29);
  const auto verify=[&](bool continued) {
    const auto view=flitzfs::NativeVolumeFile::inspect(path,cut_volume_identity(source_id));
    const auto& snapshot=view.filesystem();snapshot.verify_all();
    const auto target=snapshot.stat(name_on_disk);
    const auto entries=snapshot.list();
    require(target.inode==inode && target.logical_bytes==expected.size() && !target.directory &&
        entries.size()==2U+static_cast<unsigned>(synchronous)+static_cast<unsigned>(continued) &&
        snapshot.read(name_on_disk,0,cut_bytes+1)==expected &&
        snapshot.read("witness.bin",0,cut_bytes+1)==witness,
        "Independent CPU recovery did not select the complete expected checkpoint");
    const std::string_view absent=renamed?"payload.bin":"renamed.bin";
    require(std::ranges::any_of(entries,[&](const auto& entry){return entry.path==name_on_disk;}) &&
        std::ranges::none_of(entries,[&](const auto& entry){return entry.path==absent;}),
        "Recovered directory does not contain exactly the expected target spelling");
    if(synchronous) {
      require(snapshot.list(population).size()==cut_neighbors,"Independently recovered population size differs");
      for(unsigned i=0;i<cut_neighbors;++i) {
        const auto name=population+"/"+cut_neighbor_name(i);
        const auto recreated=mapped && i==cut_recreated_neighbor;
        require(snapshot.read(name,0,cut_bytes+1)==cut_neighbor_data(i,recreated),
            "A neighboring acknowledged file changed");
        if(recreated)require(snapshot.stat(name).inode==recreated_inode,"Recreated neighbor's inode changed on recovery");
      }
      if(mapped)require(std::ranges::none_of(entries,[](const auto& entry){return entry.path=="population";}),
          "The retired population name survived its acknowledged rename");
    }
    if(continued)require(snapshot.read("continuation.bin",0,cut_bytes+1)==cut_data(61),
        "Independent CPU readback of the fresh mounted write differs");
    return snapshot.storage_info().generation;
  };
  const auto recovered=verify(false);
  const auto recovered_extent=fs::file_size(path);
  run_publication_continuation(executable,fixture,source_id,name_on_disk,expected,false);
  const auto continued=verify(true);
  require(continued>recovered,"Writable continuation did not advance the image");
  std::wcout<<L"mounted_publication_cut boundary="<<name<<L" pending_before_exit=1 client_error="<<error
      <<L" recovered="<<(expects_new?L"next":L"previous")<<L" generation="<<recovered
      <<L" continuation_generation="<<continued<<L" cpu_readback=1 retired=1 operation="<<operation_name
      <<L" neighbors="<<(synchronous?cut_neighbors:0)<<L" recovered_extent="<<recovered_extent
      <<L" continued_extent="<<fs::file_size(path);
  if(mapped)std::wcout<<L" mapped_stage="<<mapped_stage
      <<L" acknowledged_witness=1 recreated_neighbor=1 renamed_population=1";
  std::wcout<<L'\n';
}


// Read both reserved image regions only after the writer's process has exited.
class SelectorImageReader final:public flitzfs::StoreByteIo {
 public:
  SelectorImageReader(std::shared_ptr<const flitzfs::ReadOnlyFile> file,std::uint64_t offset,
      std::uint64_t maximum=selector_limits.maximum_physical_bytes):
      file_(std::move(file)),offset_(offset),maximum_(maximum) {
    require(maximum_ && file_->size()>offset_,"Reclamation did not retain the requested image range");
  }
  std::uint64_t extent() const override {
    return (std::min)(maximum_,file_->size()-offset_);
  }
  void read_exact(std::uint64_t at,std::span<std::byte> output) const override {
    require(at<=extent() && output.size()<=extent()-at,"Selector image read range");
    file_->read_exact_at(offset_+at,output.data(),output.size());
  }
  void write_exact(std::uint64_t,std::span<const std::byte>) override {read_only();}
  void flush() override {read_only();}
  void admit_write(std::uint64_t) override {read_only();}
  flitzfs::StoreIoContract contract() const noexcept override{return {};}
 protected:
  bool allows_writer() const noexcept override{return false;}
 private:
  [[noreturn]] static void read_only(){throw std::runtime_error("Selector image verification is read only");}
  const std::shared_ptr<const flitzfs::ReadOnlyFile> file_;
  const std::uint64_t offset_,maximum_;
};
void run_selector_cut(const fs::path& executable,PublicationCut point) {
  stage=73;
  const auto index=static_cast<std::size_t>(point);
  source_fixture::Events protocol(true);
  constexpr flitzfs::ProcessBudget budget{128,2000,30000};
  source_fixture::Child source(executable,{L"--publication-cut-source",protocol.token(),
      std::wstring(cut_names[index]),L"image-switch"},budget);
  source.await(protocol,source_fixture::Phase::ready);
  const auto source_id=source.process_id();
  require(source_id && source_id!=GetCurrentProcessId(),"Selector source and client alias");
  Fixture fixture(source_id);
  const auto mount=fixture.root/L"mount",path=fixture.root/L"inflight.flfs";
  mounted_identity(mount);
  seed_cut_file(mount/L"payload.bin",cut_data(7));
  seed_cut_file(mount/L"witness.bin",cut_data(29));
  auto expected=cut_data(7);
  std::uint64_t inode=0;
  {
    Handle file(CreateFileW((mount/L"payload.bin").c_str(),GENERIC_WRITE|FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_WRITE_THROUGH,nullptr));
    checked(file.value!=INVALID_HANDLE_VALUE,"Open selector history workload");
    inode=mounted_cut_inode(file.value);
    for(unsigned i=0;i<12;++i) {
      expected=cut_data(181+i);
      LARGE_INTEGER zero{};
      checked(SetFilePointerEx(file.value,zero,nullptr,FILE_BEGIN),"Selector history seek");
      write_bytes(file.value,expected);
    }
  }
  protocol.signal(source_fixture::Phase::written);
  const HANDLE waits[]{protocol.get(source_fixture::Phase::ack),source.result_event()};
  const auto reached=WaitForMultipleObjects(static_cast<DWORD>(std::size(waits)),waits,FALSE,18000);
  if(reached!=WAIT_OBJECT_0) {
    if(reached==WAIT_TIMEOUT)source.request_cancel();
    const auto no_cut=source.result();
    throw std::runtime_error("Selector cut was not observed, wait="+std::to_string(reached)+
        " source_exit="+std::to_string(no_cut.exit_code));
  }
  require(source.request_cancel(),"Selector source cancellation was not admitted");
  const auto retired=source.result();
  require(retired.process_id==source_id && retired.cancelled && !retired.timed_out && retired.exit_confirmed &&
      retired.exit_code==ERROR_CANCELLED && source.retirement_confirmed(),"Selector source retirement unconfirmed");
  require_removed(mount);
  auto initial=cut_volume_identity(source_id);
  initial.back()^=std::byte{1};
  const bool selected_next=point!=PublicationCut::before_commit;
  const auto inspect_payload=[&](const flitzfs::NativeFilesystemSnapshot& image,bool continued) {
    image.verify_all();
    require(image.stat("payload.bin").inode==inode && image.list().size()==(continued?3U:2U) &&
        image.read("payload.bin",0,cut_bytes+1)==expected &&
        image.read("witness.bin",0,cut_bytes+1)==cut_data(29),
        "Selector recovery did not preserve the acknowledged namespace and bytes");
    if(continued)require(image.read("continuation.bin",0,cut_bytes+1)==cut_data(61),
        "Recovered selector did not support a fresh acknowledged write");
  };
  flitzfs::StoreIdentity next{};
  std::uint64_t old_end=0,next_end=0;
  {
    const auto selected=flitzfs::NativeVolumeFile::inspect(path,cut_volume_identity(source_id));
    const auto info=selected.info();
    require(flitzfs::paired_volume_file(info.selection.placement) &&
        info.selection.epoch==(selected_next?2U:1U) && info.degraded==(point==PublicationCut::after_first_copy),
        "Selector recovery chose the wrong epoch or peer state");
    inspect_payload(selected.filesystem(),false);
    const auto file=std::make_shared<flitzfs::ReadOnlyFile>(flitzfs::ReadOnlyFile::open(path));
    const auto original=flitzfs::NativeFilesystemSnapshot::open_image(
        std::make_shared<SelectorImageReader>(file,flitzfs::kNativeVolumeFileImageOffset),info.selection.storage);
    const auto alternate=flitzfs::NativeFilesystemSnapshot::open_image(
        std::make_shared<SelectorImageReader>(file,selector_alternate_offset),info.selection.storage);
    inspect_payload(original,false);inspect_payload(alternate,false);
    next=alternate.identity();
    old_end=original.storage_info().physical_end;next_end=alternate.storage_info().physical_end;
    require(original.identity()==initial && next!=initial && next_end<old_end &&
        info.selection.image_identity==(selected_next?next:initial) &&
        (!selected_next || info.selection.parent_identity==initial),
        "Mounted handoff did not retain the old image and bind the compacted successor");
  }
  run_publication_continuation(executable,fixture,source_id,"payload.bin",expected,true);
  const auto recovered=flitzfs::NativeVolumeFile::inspect(path,cut_volume_identity(source_id));
  inspect_payload(recovered.filesystem(),true);
  require(!recovered.info().degraded && recovered.info().selection.image_identity==(selected_next?next:initial),
      "Writable continuation changed the selected image or left a damaged selector peer");
  std::wcout<<L"mounted_selector_cut boundary="<<selector_cut_names[index]<<L" epoch="<<(selected_next?2:1)
      <<L" source_end="<<old_end<<L" successor_end="<<next_end<<L" bytes_verified=1 retired=1\n";
}

SealedBoundary sealed_boundary(std::wstring_view name) {
  const auto at=std::ranges::find(sealed_boundaries,name);
  require(at!=sealed_boundaries.end(),"Unknown paired sealed interruption boundary");
  return static_cast<SealedBoundary>(at-sealed_boundaries.begin());
}
auto open_sealed_candidate(const std::shared_ptr<const flitzfs::ReadOnlyFile>& file,
    flitzfs::NativeImageStorage storage) {
  std::array<std::byte,64> outer{};
  file->read_exact_at(selector_alternate_offset,outer.data(),outer.size());
  const auto has_magic=[](std::span<const std::byte> bytes,std::string_view magic) {
    return std::ranges::equal(bytes.first(magic.size()),std::as_bytes(std::span(magic)));
  };
  const auto get64=[](std::span<const std::byte> bytes,std::size_t offset) {
    std::uint64_t value=0;
    for(unsigned byte=0;byte<8;++byte)
      value|=std::to_integer<std::uint64_t>(bytes[offset+byte])<<(8*byte);
    return value;
  };
  require(has_magic(outer,"FLTXSP01") || has_magic(outer,"FLTXSP02"),
      "Inactive range did not contain the prepared protected base");
  const auto base_bytes=get64(outer,24);
  const auto capacity=storage.maximum_physical_bytes;
  require(base_bytes>flitzfs::kVolumeHeadBytes && base_bytes<capacity && capacity-base_bytes>=64,
      "Prepared base length is outside the inactive range");
  std::array<std::byte,64> binding{};
  file->read_exact_at(selector_alternate_offset+base_bytes,binding.data(),binding.size());
  const bool compact=has_magic(binding,"FLTXHB02");
  require(compact || has_magic(binding,"FLTXHB01"),"Prepared tail binding is unavailable");
  const auto slot=compact?get64(binding,8):flitzfs::kStoreCommitUnit;
  require(slot>=4096 && slot<=flitzfs::kStoreCommitUnit && !(slot&(slot-1)) &&
      4*slot<=capacity-base_bytes,"Prepared tail control spacing differs");
  flitzfs::StoreIdentity id{};
  std::copy_n(outer.begin()+32,id.size(),id.begin());
  auto base=std::make_shared<SelectorImageReader>(file,selector_alternate_offset,base_bytes);
  auto tail=std::make_shared<SelectorImageReader>(file,selector_alternate_offset+base_bytes,4*slot);
  auto backing=flitzfs::NativeHybridBacking::open(std::move(base),std::move(tail),id,capacity,capacity);
  auto result=flitzfs::NativeFilesystemSnapshot::open_image(backing,storage);
  result.verify_all();
  return std::pair{std::move(result),backing->occupied()};
}
std::vector<std::byte> sealed_payload() {
  std::vector<std::byte> bytes(2'861'348);
  std::uint32_t state=167;
  for(auto& byte:bytes) {
    state^=state<<13;
    state^=state>>17;
    state^=state<<5;
    byte=static_cast<std::byte>(state&0xffU);
  }
  return bytes;
}
bool supported_volatile_boundary(SealedBoundary point) noexcept {
  return point==SealedBoundary::live || point==SealedBoundary::before_candidate_flush ||
      point==SealedBoundary::after_first_flush;
}
constexpr std::wstring_view volatile_prefix=L"volatile-";
void run_sealed_selector(const fs::path& executable,SealedBoundary point,bool volatile_workspace) {
  stage=74;
  const bool live=point==SealedBoundary::live,stale=point==SealedBoundary::stale;
  const bool uninterrupted=live || stale;
  const auto name=sealed_boundaries[static_cast<std::size_t>(point)];
  source_fixture::Events protocol(true);
  std::optional<source_fixture::Events> completion;
  if(uninterrupted)completion.emplace(true);
  std::wstring source_name=volatile_workspace?std::wstring(volatile_prefix):std::wstring{};
  source_name+=name;
  std::vector<std::wstring> arguments{L"--sealed-selector-source",protocol.token(),std::move(source_name)};
  if(completion)arguments.push_back(completion->token());
  constexpr flitzfs::ProcessBudget budget{128,2000,40000};
  source_fixture::Child source(executable,std::move(arguments),budget,flitzfs::run_bounded_publication_probe);
  source.await(protocol,source_fixture::Phase::ready);
  const auto source_id=source.process_id();
  require(source_id && source_id!=GetCurrentProcessId(),"Sealed source and client alias");
  Fixture fixture(source_id);
  const auto mount=fixture.root/L"mount",path=fixture.root/L"inflight.flfs";
  mounted_identity(mount);
  auto expected=sealed_payload();
  constexpr auto sparse_bytes=4U*1024*1024;
  seed_cut_file(mount/L"payload.bin",expected);
  seed_cut_file(mount/L"witness.bin",cut_data(29));
  seed_cut_file(mount/L"sparse.bin",std::vector<std::byte>(sparse_bytes));
  source_fixture::Handle client(CreateFileW((mount/L"payload.bin").c_str(),GENERIC_READ|GENERIC_WRITE,
      FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_WRITE_THROUGH,nullptr));
  checked(client.value!=INVALID_HANDLE_VALUE,"Open held sealed client");
  const auto inode=mounted_cut_inode(client.value);
  read_handle(client.value,expected); // Adopt the ordinary Open before handoff.
  protocol.signal(source_fixture::Phase::written);
  const HANDLE waits[]{protocol.get(source_fixture::Phase::ack),source.result_event()};
  const auto reached=WaitForMultipleObjects(static_cast<DWORD>(std::size(waits)),waits,FALSE,81000);
  if(reached!=WAIT_OBJECT_0) {
    if(reached==WAIT_TIMEOUT)source.request_cancel();
    const auto failed=source.result();
    throw std::runtime_error("Sealed boundary was not observed, wait="+std::to_string(reached)+
        " source_exit="+std::to_string(failed.exit_code));
  }
  if(uninterrupted) {
    read_handle(client.value,expected);
    require(mounted_cut_inode(client.value)==inode,"Open inode changed during sealed work");
    auto edit=cut_data(127);edit.resize(3001);
    constexpr auto at=flitzfs::kNativeExtentBytes-17;
    LARGE_INTEGER offset{};offset.QuadPart=at;
    checked(SetFilePointerEx(client.value,offset,nullptr,FILE_BEGIN),"Sealed mounted edit seek");
    write_bytes(client.value,edit);
    std::ranges::copy(edit,expected.begin()+at);
    read_handle(client.value,expected);
    checked(client.close(),"Close verified held Win32 handle");
    completion->signal(source_fixture::Phase::written);
  }else require(source.request_cancel(),"Sealed source cancellation was not admitted");
  const auto ended=source.result();
  require(ended.process_id==source_id && ended.exit_confirmed && !ended.timed_out && source.retirement_confirmed() &&
      ended.cancelled==!uninterrupted && ended.exit_code==(uninterrupted?ERROR_SUCCESS:ERROR_CANCELLED),
      "Sealed source retirement unconfirmed");
  if(!uninterrupted)checked(client.close(),"Close interrupted held Win32 handle");
  require_removed(mount);
  const auto volume=cut_volume_identity(source_id);
  const auto verify=[&](const flitzfs::NativeFilesystemSnapshot& image,bool continued) {
    require(image.stat("payload.bin").inode==inode && image.list().size()==(continued?4U:3U) &&
        image.read("payload.bin",0,static_cast<std::uint32_t>(expected.size()+1))==expected &&
        image.read("witness.bin",0,cut_bytes+1)==cut_data(29) &&
        image.stat("sparse.bin").logical_bytes==sparse_bytes &&
        image.read("sparse.bin",sparse_bytes-4096,4096)==std::vector<std::byte>(4096),
        "Sealed file recovery lost acknowledged data or changed the namespace");
    if(continued)require(image.read("continuation.bin",0,cut_bytes+1)==cut_data(61),
        "Recovered sealed file did not persist a continuation");
  };
  flitzfs::NativeVolumeHeadInfo selected;
  bool verified_candidate=false;
  {
    const auto view=flitzfs::NativeVolumeFile::inspect(path,volume);
    selected=view.info();
    const bool new_required=point>=SealedBoundary::after_first_flush && !stale;
    const auto epoch=selected.selection.epoch;
    require(flitzfs::paired_volume_file(selected.selection.placement) &&
        (epoch==(new_required?2U:1U) || (point==SealedBoundary::before_first_flush && epoch==2)) &&
        selected.selection.sealed_range.has_value()==(epoch==2),"Sealed recovery chose an unexpected layout");
    if(point==SealedBoundary::after_first_flush || point==SealedBoundary::before_second_write)
      require(selected.degraded,"Only the first selector record should be durable");
    if(live || stale || point==SealedBoundary::after_second_flush)
      require(!selected.degraded,"Completed selector records disagreed");
    verify(view.filesystem(),false);
    if(!uninterrupted) {
      const auto file=std::make_shared<flitzfs::ReadOnlyFile>(flitzfs::ReadOnlyFile::open(path));
      const auto old=flitzfs::NativeFilesystemSnapshot::open_image(
          std::make_shared<SelectorImageReader>(file,flitzfs::kNativeVolumeFileImageOffset),
          selected.selection.storage);
      old.verify_all();
      verify(old,false);
      if(point>=SealedBoundary::before_candidate_flush) {
        const auto [candidate,occupied]=open_sealed_candidate(file,selected.selection.storage);
        verify(candidate,false);
        require(candidate.identity()!=old.identity() && occupied<old.storage_info().physical_end &&
            selected.selection.image_identity==(epoch==2?candidate.identity():old.identity()),
            "The independently checked selector did not bind the complete prepared image");
        verified_candidate=true;
      }
    }
  }
  run_publication_continuation(executable,fixture,source_id,"payload.bin",expected,true,true);
  const auto recovered=flitzfs::NativeVolumeFile::inspect(path,volume);
  verify(recovered.filesystem(),true);
  require(!recovered.info().degraded && recovered.info().selection==selected.selection,
      "Writable continuation changed the selected paired layout");
  std::wcout<<L"mounted_paired_seal boundary="<<name<<L" epoch="<<selected.selection.epoch
      <<L" held_client=1 bytes_verified=1 candidate_verified="<<static_cast<unsigned>(verified_candidate)
      <<L" range_reclaimed=1 retired=1 volatile_workspace="<<static_cast<unsigned>(volatile_workspace)<<L'\n';
}

void run_attached_file_profile() {
  stage=75;
  const source_fixture::ControllerBudget budget;
  Fixture fixture;
  const auto path=fixture.root/L"inflight.flfs";
  constexpr flitzfs::StoreCompressionOptions fast{flitzfs::StoreCompressionMode::fast,1,false};
  constexpr auto extent=flitzfs::kNativeExtentBytes;
  std::vector<std::byte> content(4*extent);
  const auto motif=cut_data(197);
  for(std::size_t at=0;at<content.size();++at)content[at]=motif[at%4096];
  require(flitzfs::store_lz4_available(),"Attached file seed needs the independent LZ4 decoder");
  const auto volume=cut_volume_identity(GetCurrentProcessId());
  std::optional<flitzfs::detail::VolumeFileProfile> profile;
  for(const bool reopen:{false,true}) {
    auto adapter=reopen?flitzfs::WinFspNativeWritable::resume_file_volume(path,selector_contract,volume,fast):
        flitzfs::WinFspNativeWritable::create_file_volume(path,selector_contract,volume,cut_volume_identity(GetCurrentProcessId()+1),
            selector_limits,fast);
    const auto got=adapter->attached_file_profile();
    require(got && got->isolated_sparse_ranges && got->allocation_unit_bytes &&
        got->qualified_failure_unit_bytes==selector_contract.write_failure_unit_bytes,
        "Opened Windows backing did not publish its qualified profile");
    if(reopen)require(got==profile,"Fresh file reopen did not bind the same backing geometry");
    else profile=got;
    require(adapter->enable_native_lz4_read_ahead(),"Attached file refused LZ4 demand observation");
    FSP_FILE_SYSTEM file_system{};
    file_system.Version=static_cast<UINT16>(sizeof(file_system));
    file_system.UmFileContextIsUserContext2=TRUE;
    file_system.Interface=&flitzfs::WinFspNativeWritable::callbacks();
    adapter->bind_callbacks(file_system,[]()->UINT32{return 0;});
    const auto& callbacks=*file_system.Interface;
    wchar_t name[]=L"\\sample.bin";
    PVOID context=nullptr;
    FSP_FSCTL_FILE_INFO info{};
    if(reopen) {
      require(callbacks.Open(&file_system,name,FILE_NON_DIRECTORY_FILE|(1U<<24),FILE_READ_DATA,
          &context,&info)==STATUS_SUCCESS && info.FileSize==content.size(),"Reopen profiled file through callbacks");
    } else {
      wchar_t root[]=L"\\";
      SIZE_T length=0;
      UINT32 attributes=0;
      require(callbacks.GetSecurityByName(&file_system,root,&attributes,nullptr,&length)==STATUS_BUFFER_OVERFLOW,
          "Profile fixture root security size");
      std::vector<std::byte> security(length);
      require(callbacks.GetSecurityByName(&file_system,root,&attributes,security.data(),&length)==STATUS_SUCCESS &&
          callbacks.Create(&file_system,name,FILE_NON_DIRECTORY_FILE,FILE_ALL_ACCESS,FILE_ATTRIBUTE_NORMAL,
              security.data(),0,&context,&info)==STATUS_SUCCESS,"Create profiled file through callbacks");
      ULONG moved=0;
      require(callbacks.Write(&file_system,context,content.data(),0,static_cast<ULONG>(content.size()),FALSE,FALSE,
          &moved,&info)==STATUS_SUCCESS && moved==content.size() &&
          callbacks.Flush(&file_system,context,&info)==STATUS_SUCCESS,"Persist exact LZ4 fixture");
    }
    require(context,"Attached file callback did not own a context");
    const auto demand=[&](std::uint32_t slot) {
      std::vector<std::byte> bytes(extent);
      ULONG moved=0;
      const auto offset=slot*extent;
      require(callbacks.Read(&file_system,context,bytes.data(),offset,extent,&moved)==STATUS_SUCCESS &&
          moved==extent && std::equal(bytes.begin(),bytes.end(),content.begin()+offset),"Profiled demand bytes changed");
    };
    demand(0);demand(1);
    require(adapter->native_lz4_read_ahead_pending(),"Adjacent demand did not forecast the next read");
    demand(3);
    require(!adapter->take_native_lz4_read_ahead_sample(adapter->foreground_activity()),
        "Nonadjacent demand retained the stale forecast");
    demand(0);demand(1);
    const auto epoch=adapter->foreground_activity();
    const auto sample=adapter->take_native_lz4_read_ahead_sample(epoch);
    require(sample && *sample>1 && adapter->take_native_lz4_read_ahead_sample(epoch)==0,
        "The first verified demand did not seed one read-ahead forecast");
    flitzfs::detail::MaintenanceBackingTiming timing;
    timing.observe(*sample);
    using Decision=flitzfs::detail::MaintenanceFollowup;
    require(flitzfs::detail::maintenance_followup(*sample,1,0,timing.predicted_ns())==Decision::backing &&
        flitzfs::detail::maintenance_followup(*sample+1,1,0,timing.predicted_ns())==Decision::admit,
        "Initial demand observation did not constrain the existing backing budget");
    adapter->discard_native_lz4_read_ahead(epoch,true);
    demand(2);
    const auto original=context;
    require(callbacks.Open(&file_system,name,FILE_NON_DIRECTORY_FILE|(1U<<24),FILE_READ_DATA,
        &context,&info)==STATUS_SUCCESS && context && context!=original,"A second open context was unavailable");
    demand(0);demand(1);
    require(adapter->take_native_lz4_read_ahead_sample(adapter->foreground_activity())==0,
        "A different open context received the matched demand measurement");
    callbacks.Cleanup(&file_system,context,name,0);
    callbacks.Close(&file_system,context);
    context=original;
    demand(0);demand(1);
    const auto recovery=adapter->take_native_lz4_read_ahead_sample(adapter->foreground_activity());
    require(recovery && *recovery>0,"Matching demand observation did not survive a new forecast on the same handle");
    callbacks.Cleanup(&file_system,context,name,0);
    callbacks.Close(&file_system,context);
    require(adapter->stats().contexts==0,"Profiled callback context did not retire");
  }
  {
    source_fixture::Handle file(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    FILE_STORAGE_INFO disk{};
    require(file.value!=INVALID_HANDLE_VALUE &&
        GetFileInformationByHandleEx(file.value,FileStorageInfo,&disk,sizeof(disk)), "Independent file geometry query");
    constexpr auto aligned=STORAGE_INFO_FLAGS_ALIGNED_DEVICE|STORAGE_INFO_FLAGS_PARTITION_ALIGNED_ON_DEVICE;
    require(profile->logical_sector_bytes==disk.LogicalBytesPerSector &&
        profile->physical_atomicity_bytes==disk.PhysicalBytesPerSectorForAtomicity &&
        profile->physical_performance_bytes==disk.PhysicalBytesPerSectorForPerformance &&
        profile->effective_atomicity_bytes==disk.FileSystemEffectivePhysicalBytesPerSectorForAtomicity &&
        profile->alignment_flags==(disk.Flags&aligned),"File profile differed from the independent OS query");
  }
  const auto cpu=flitzfs::NativeVolumeFile::inspect(path,volume);
  require(cpu.filesystem().read("sample.bin",0,static_cast<std::uint32_t>(content.size()))==content,
      "Independent CPU reopen changed the profiled volume");
  std::wcout<<L"attached_file_profile same_handle=1 geometry_verified=1 seek_cache_unknown=1"
      <<L" first_sample=1 stale_forecast_discarded=1 budget_checked=1 reopened_sample=1"
      <<L" matched_demand_retained=1 sample_context_isolated=1 independent_cpu_reopen=1 retired=1\n";
}

} // namespace
int wmain(int argc,wchar_t** argv) {try {
  require_hosted_opt_in();require(argc>=2&&argc<=5,"explicit writable probe mode required");
  const std::wstring_view mode(argv[1]);
  if(mode==L"--run-dense-retirement-timing-ci"||mode==L"--run-dense-retirement-load-ci"||
      mode==L"--run-dense-retirement-mixed-ci"||mode==L"--run-dense-retirement-write-ci"||
      mode==L"--run-dense-retirement-pressure-ci"||mode==L"--run-dense-reaper-pressure-ci") {
    require(argc==2,"mounted retirement fixture arguments");
    (void)commit();
    const source_fixture::ControllerBudget controller_budget;
    wchar_t path[512]{};const auto n=GetModuleFileNameW(nullptr,path,512);
    require(n && n<512,"mounted retirement executable identity");
    const fs::path executable(std::wstring(path,n));
    if(mode==L"--run-dense-retirement-timing-ci")run_dense_retirement_mounted(executable);
    else if(mode==L"--run-dense-retirement-write-ci")run_dense_retirement_write(executable);
    else if(mode==L"--run-dense-retirement-pressure-ci")run_dense_retirement_pressure(executable);
    else if(mode==L"--run-dense-reaper-pressure-ci")run_dense_reaper_pressure(executable);
    else run_dense_retirement_load(executable,mode==L"--run-dense-retirement-mixed-ci");
    return 0;
  }
  if(mode==L"--dense-reaper-pressure-child") {
    require(argc==4,"mounted reaper source arguments");
    dense_reaper_pressure_source(argv[2],process_number(argv[3]));
    return 0;
  }
  if(mode==L"--dense-retirement-timing-child"||mode==L"--dense-retirement-load-child"||mode==L"--dense-retirement-mixed-child"||
      mode==L"--dense-retirement-write-child"||mode==L"--dense-retirement-pressure-child") {
    require(argc==5,"mounted retirement source arguments");
    auto kind=FixtureKind::dense_retirement;
    if(mode==L"--dense-retirement-load-child")kind=FixtureKind::dense_retirement_load;
    if(mode==L"--dense-retirement-mixed-child")kind=FixtureKind::dense_retirement_mixed;
    if(mode==L"--dense-retirement-write-child")kind=FixtureKind::dense_retirement_write;
    if(mode==L"--dense-retirement-pressure-child")kind=FixtureKind::dense_retirement_pressure;
    const bool control_allowed=kind!=FixtureKind::dense_retirement;
    const auto units=(control_allowed&&std::wstring_view(argv[4])==L"0")?0:process_number(argv[4]);
    require((control_allowed&&!units)||units==1||units==retirement_total_units||
        (kind==FixtureKind::dense_retirement_pressure&&units==retirement_cleanup_units),"mounted retirement batch limit");
    if(kind==FixtureKind::dense_retirement_pressure)dense_retirement_pressure_source(argv[2],process_number(argv[3]),units);
    else dense_retirement_mounted_source(argv[2],process_number(argv[3]),units,kind);
    return 0;
  }
  if(mode==L"--run-dense-admission-sandbox") {
    require_cut_guest();require(argc==2,"Dense admission fixture arguments");
    (void)commit();
    const source_fixture::ControllerBudget controller_budget;
    wchar_t path[512]{};const auto n=GetModuleFileNameW(nullptr,path,512);
    require(n && n<512,"Dense admission executable identity");
    run_dense_admission(fs::path(std::wstring(path,n)));
    return 0;
  }
  if(mode==L"--dense-admission-child") {
    require_cut_guest();require(argc==4,"Dense admission source arguments");
    dense_admission_source(argv[2],process_number(argv[3]));
    return 0;
  }
  if(mode==L"--run-attached-file-profile") {
    require_cut_guest();require(argc==2,"Attached backing profile fixture arguments");
    run_attached_file_profile();
    return 0;
  }
  if(mode==L"--publication-cut-source") {
    require_cut_guest();require(argc==5,"Publication-cut source arguments");
    const auto cut=std::ranges::find(cut_names,std::wstring_view(argv[3]));
    const auto operation=std::ranges::find(operation_names,std::wstring_view(argv[4]));
    require(cut!=cut_names.end() && operation!=operation_names.end(),"Unknown publication-cut operation or boundary");
    publication_source(argv[2],cut_points[static_cast<std::size_t>(cut-cut_names.begin())],
        static_cast<PublicationOperation>(operation-operation_names.begin()));return 0;
  }
  if(mode==L"--sealed-selector-source") {
    require_cut_guest();require(argc==4 || argc==5,"Sealed selector source arguments");
    std::wstring_view name(argv[3]);
    const bool volatile_workspace=name.starts_with(volatile_prefix);
    if(volatile_workspace)name.remove_prefix(volatile_prefix.size());
    const auto point=sealed_boundary(name);
    require(!volatile_workspace || supported_volatile_boundary(point),"Volatile selector source boundary");
    require((argc==5)==(point==SealedBoundary::live || point==SealedBoundary::stale),
        "Sealed client completion binding");
    publication_source(argv[2],PublicationCut::before_commit,PublicationOperation::image_switch,
        point,argc==5?argv[4]:L"",volatile_workspace);return 0;
  }
  if(mode==L"--run-sealed-selector" || mode==L"--run-volatile-sealed-selector") {
    require_cut_guest();require(argc==3,"One mounted sealed case required");
    const source_fixture::ControllerBudget controller_budget;
    wchar_t path[512]{};const auto n=GetModuleFileNameW(nullptr,path,512);
    require(n && n<512,"Sealed selector executable identity");
    const auto point=sealed_boundary(argv[2]);
    const bool volatile_workspace=mode==L"--run-volatile-sealed-selector";
    require(!volatile_workspace || supported_volatile_boundary(point),"Volatile selector boundary");
    run_sealed_selector(fs::path(std::wstring(path,n)),point,volatile_workspace);
    require(source_fixture::cleanup_ok.load() && !source_fixture::source_busy.load(),"Sealed selector final cleanup");
    return 0;
  }
  if(mode==L"--publication-cut-resumer" || mode==L"--publication-selector-resumer" ||
      mode==L"--publication-sealed-resumer") {
    require_cut_guest();require(argc==4,"Publication-cut resumer arguments");
    publication_resumer(argv[2],process_number(argv[3]),
        mode==L"--publication-cut-resumer"?cut_contract:selector_contract,
        mode==L"--publication-sealed-resumer");return 0;
  }
  if(mode==L"--run-publication-cuts" || mode==L"--run-metadata-publication-cuts" ||
      mode==L"--run-mapped-publication-cuts" || mode==L"--run-selector-publication-cuts") {
    require_cut_guest();require(argc==2,"Publication-cut controller arguments");
    const source_fixture::ControllerBudget controller_budget;
    wchar_t path[512]{};const auto n=GetModuleFileNameW(nullptr,path,512);
    require(n&&n<512,"Publication-cut executable identity");
    const fs::path executable(std::wstring(path,n));
    if(mode==L"--run-publication-cuts") {
      for(const auto point:cut_points)run_publication_cut(executable,point,PublicationOperation::write);
    } else if(mode==L"--run-metadata-publication-cuts") {
      for(const auto operation:{PublicationOperation::shrink,PublicationOperation::rename})
        for(const auto point:cut_points)run_publication_cut(executable,point,operation);
    } else if(mode==L"--run-mapped-publication-cuts") {
      for(const auto point:cut_points)run_publication_cut(executable,point,PublicationOperation::mapped_write);
    } else {
      for(const auto point:cut_points)run_selector_cut(executable,point);
    }
    require(source_fixture::cleanup_ok.load()&&!source_fixture::source_busy.load(),"Publication-cut final cleanup");
    return 0;
  }
  if(mode==L"--ram-handoff-child"){require(argc==4,"missing RAM protocol/client identity");ram_handoff_probe(argv[2],process_number(argv[3]));return 0;}
  if(mode==L"--write-child"){require(argc==4,"missing external writer identity");write_probe(argv[2],process_number(argv[3]));return 0;}
  if(mode==L"--verify-child"){require(argc==4,"missing source/client identities");source_client_process=process_number(argv[3]);verify_probe(process_number(argv[2]));return 0;}
  if(mode==L"--restart-source-child") {
    require(argc==4,"missing restart source client identity");restart_source(argv[2],process_number(argv[3]));return 0;
  }
  if(mode==L"--crash-restart-source-child"||mode==L"--crash-child") {
    require(argc==4,"missing external source handshake/identity");
    crash_source(argv[2],process_number(argv[3]),mode==L"--crash-child"?"crash":"crash-restart");return 0;
  }
  if(mode==L"--resume-child"||mode==L"--crash-resume-child") {
    const bool killed=mode==L"--crash-resume-child";
    require(argc==5,"missing restart source/token/client identities");
    restart_resume(process_number(argv[2]),killed,argv[3],process_number(argv[4]));return 0;
  }
  if(mode==L"--restart-verify-child"||mode==L"--crash-restart-verify-child") {
    const bool killed=mode==L"--crash-restart-verify-child";
    require(argc==5,"missing restart verifier/client identities");
    source_client_process=process_number(argv[4]);
    extended_verify(process_number(argv[2]),killed?"crash-restart":"restart",process_number(argv[3]));return 0;
  }
  if(mode==L"--mutations-child"||mode==L"--delete-child") {
    require(argc==4,"missing external namespace identity");namespace_probe(mode==L"--delete-child",argv[2],process_number(argv[3]));return 0;
  }
  if(mode==L"--mutations-verify-child"||mode==L"--delete-verify-child"||mode==L"--crash-verify-child") {
    require(argc==4,"missing extended source/client identity");
    source_client_process=process_number(argv[3]);
    extended_verify(process_number(argv[2]),mode==L"--crash-verify-child"?"crash":
        mode==L"--delete-verify-child"?"delete":"mutations");return 0;
  }
  require(argc==2&&(mode==L"--run-disposable-ci"||mode==L"--run-mutations-ci"||
      mode==L"--run-delete-ci"||mode==L"--run-crash-ci"||mode==L"--run-restart-ci"||mode==L"--run-crash-restart-ci"||mode==L"--run-ram-handoff-ci"),"unknown writable probe mode");
  (void)commit(); // Report-producing modes require the source binding before starting a child.
  const source_fixture::ControllerBudget controller_budget;
  wchar_t path[512]{};const auto n=GetModuleFileNameW(nullptr,path,512);require(n&&n<512,"probe executable identity");
  const fs::path executable(std::wstring(path,n));
  if(mode==L"--run-ram-handoff-ci") {
    const ExternalRam ram(executable);const auto result=ram.result;
    std::cout<<"ram_handoff exit="<<result.exit_code<<" exit_confirmed="<<result.exit_confirmed
        <<" peak_commit_bytes="<<result.peak_committed_bytes<<"\n";
    require(result.process_id&&result.exit_confirmed&&!result.timed_out&&!result.cancelled&&
        result.exit_code==0,"supervised RAM handoff failed");
    emit(result.process_id,"ram-handoff");
    return 0;
  }
  if(mode!=L"--run-disposable-ci") {
    run_extended(executable,mode==L"--run-restart-ci"?"restart":mode==L"--run-crash-restart-ci"?"crash-restart":
        mode==L"--run-crash-ci"?"crash":mode==L"--run-delete-ci"?"delete":"mutations");
    require(source_fixture::cleanup_ok.load()&&!source_fixture::source_busy.load(),"source final cleanup");return 0;
  }
  flitzfs::ProcessBudget budget;budget.timeout_ms=30000;
  const ExternalOrderedSource ordered(executable,"basic");
  const auto written=ordered.written;
  std::cout<<"writable_probe exit="<<written.exit_code<<" stage="<<(written.exit_code>>16U)
      <<" detail="<<(written.exit_code&0xffffU)<<" timed_out="<<written.timed_out<<" cancelled="<<written.cancelled
      <<" exit_confirmed="<<written.exit_confirmed<<" peak_commit_bytes="<<written.peak_committed_bytes<<"\n";
  require(written.process_id&&written.exit_confirmed&&!written.timed_out&&!written.cancelled&&written.exit_code==0,
      "supervised writable helper failed");emit(written.process_id,"write");
  const auto verified=flitzfs::run_bounded_process(executable,{L"--verify-child",std::to_wstring(written.process_id),std::to_wstring(GetCurrentProcessId())},budget);
  std::cout<<"writable_verify exit="<<verified.exit_code<<" stage="<<(verified.exit_code>>16U)
      <<" detail="<<(verified.exit_code&0xffffU)<<" timed_out="<<verified.timed_out<<" cancelled="<<verified.cancelled
      <<" exit_confirmed="<<verified.exit_confirmed<<" peak_commit_bytes="<<verified.peak_committed_bytes<<"\n";
  require(verified.process_id&&verified.exit_confirmed&&!verified.timed_out&&!verified.cancelled&&verified.exit_code==0,
      "independent bounded writable-image verification failed");emit(written.process_id,"verify");
  return 0;
}catch(const std::system_error& e){
  std::cerr<<"writable stage="<<stage<<" "<<e.what()<<"\n";
  return static_cast<int>((stage<<16U)|(static_cast<unsigned>(e.code().value())&0xffffU));
}catch(const std::exception& e){
  std::cerr<<"writable stage="<<stage<<" "<<e.what()<<"\n";return static_cast<int>((stage<<16U)|1U);
}}
