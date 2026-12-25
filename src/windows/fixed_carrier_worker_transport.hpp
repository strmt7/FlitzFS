#pragma once

// Original internal resident-worker transport substrate. This first proof
// launches only the current maintained synthetic application-test executable.
// No backing, native provider, volume mount, recovery, GUI or retail authority.
#ifndef _WIN32
#error Resident worker transport is Windows only
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include "../record_digest.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace flitzfs::detail::worker_transport {
constexpr std::size_t section_bytes=4096,frame_bytes=128,payload_bytes=32,digest_offset=96;
using Attempt=std::array<std::byte,16>;
using Payload=std::array<std::byte,payload_bytes>;
using Frame=std::array<std::byte,frame_bytes>;
using Page=std::array<std::byte,section_bytes>;
struct Birth {
  DWORD pid=0;
  std::uint64_t creation=0;
  bool operator==(const Birth&)const=default;
};
enum class Kind:std::uint32_t { hello=1,ready=2,stop=3,terminal=4 };
enum class State:std::uint8_t { fresh,waiting_ready,ready,waiting_terminal,retired,unknown };
enum class Refusal:std::uint8_t {
  none,admission,launch,identity,signal,wait,deadline,early_terminal,early_exit,
  ready_frame,terminal_event,exit_code,terminal_frame,held_image
};
enum class Trial:std::uint8_t {
  ordinary=1,late_exit,bad_ready_attempt,bad_ready_birth,bad_ready_digest,
  early_terminal,bad_terminal_sequence,bad_terminal_extent,bad_terminal_digest,
  missing_terminal,nonzero_exit,changed_ready,extra_padding,deadline
};
constexpr std::array trial_roles{
    Trial::ordinary,Trial::late_exit,Trial::bad_ready_attempt,Trial::bad_ready_birth,Trial::bad_ready_digest,
    Trial::early_terminal,Trial::bad_terminal_sequence,Trial::bad_terminal_extent,Trial::bad_terminal_digest,
    Trial::missing_terminal,Trial::nonzero_exit,Trial::changed_ready,Trial::extra_padding,Trial::deadline};
constexpr std::wstring_view role_name(Trial t)noexcept {
  switch(t){
    case Trial::ordinary:return L"ordinary";
    case Trial::late_exit:return L"late-exit";
    case Trial::bad_ready_attempt:return L"bad-ready-attempt";
    case Trial::bad_ready_birth:return L"bad-ready-birth";
    case Trial::bad_ready_digest:return L"bad-ready-digest";
    case Trial::early_terminal:return L"early-terminal";
    case Trial::bad_terminal_sequence:return L"bad-terminal-sequence";
    case Trial::bad_terminal_extent:return L"bad-terminal-extent";
    case Trial::bad_terminal_digest:return L"bad-terminal-digest";
    case Trial::missing_terminal:return L"missing-terminal";
    case Trial::nonzero_exit:return L"nonzero-exit";
    case Trial::changed_ready:return L"changed-ready";
    case Trial::extra_padding:return L"extra-padding";
    case Trial::deadline:return L"deadline";
  }
  return {};
}
constexpr Payload fixture_payload(Trial t,Kind k)noexcept {
  Payload result{};
  for(std::size_t i=0;i<result.size();++i)
    result[i]=std::byte((static_cast<unsigned>(t)*17U+static_cast<unsigned>(k)*23U+
                        static_cast<unsigned>(i)*11U)&255U);
  return result;
}
template<std::size_t N> constexpr bool nonzero(const std::array<std::byte,N>& v)noexcept {
  return std::ranges::any_of(v,[](std::byte b){return b!=std::byte{};});
}
template<std::size_t At,std::size_t Width> constexpr void put(Frame& f,std::uint64_t v)noexcept {
  static_assert(Width>0&&Width<=8&&At+Width<=digest_offset);
  for(std::size_t i=0;i<Width;++i)f[At+i]=std::byte((v>>(i*8U))&255U);
}
constexpr std::uint64_t sequence(Kind k)noexcept {
  return (k==Kind::hello||k==Kind::ready)?1U:2U;
}
inline void seal(Frame& f)noexcept {
  // Standard unkeyed record integrity; not a cryptographic authentication
  // primitive. Authority is the exclusive inherited handle set and held peers.
  const auto digest=record_digest(std::span<const std::byte>(f).first(digest_offset));
  std::ranges::copy(digest,f.begin()+digest_offset);
}
inline Frame frame(Kind k,const Attempt& attempt,Birth peer,const Payload& payload)noexcept {
  Frame f{};
  constexpr std::array<unsigned char,8> magic{'F','L','T','Z','I','P','C','1'};
  for(std::size_t i=0;i<magic.size();++i)f[i]=std::byte(magic[i]);
  put<8,4>(f,1U);put<12,4>(f,static_cast<std::uint32_t>(k));put<16,8>(f,sequence(k));
  std::ranges::copy(attempt,f.begin()+24);
  put<40,4>(f,peer.pid); // status at 44 stays exactly zero
  put<48,8>(f,peer.creation);put<56,4>(f,payload_bytes);
  put<60,4>(f,1U); // single-use page generation, bound by the fresh attempt
  std::ranges::copy(payload,f.begin()+64);
  seal(f);return f;
}
inline Attempt frame_attempt(const Frame& f)noexcept {
  Attempt a{};std::copy_n(f.begin()+24,a.size(),a.begin());return a;
}
inline bool exact(const Frame& actual,Kind k,const Attempt& a,Birth b,const Payload& p)noexcept {
  return nonzero(a)&&b.pid&&b.creation&&
         (k==Kind::hello||k==Kind::ready||k==Kind::stop||k==Kind::terminal)&&
         actual==frame(k,a,b,p);
}
static_assert(frame_bytes*2<section_bytes&&digest_offset+32==frame_bytes);
static_assert(sequence(Kind::hello)==1U&&sequence(Kind::ready)==1U&&
              sequence(Kind::stop)==2U&&sequence(Kind::terminal)==2U);

// All raw handles in this scope are from exact owned objects or the fixed
// inherited list. No PID reopen, named rendezvous or external process access.
class Handle final {
 public:
  Handle()=default;
  explicit Handle(HANDLE h)noexcept:h_(h){}
  Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
  Handle(Handle&& o)noexcept:h_(std::exchange(o.h_,nullptr)){}
  Handle& operator=(Handle&& o)noexcept {
    if(this!=&o){if(valid())(void)CloseHandle(h_);h_=std::exchange(o.h_,nullptr);}
    return *this;
  }
  ~Handle(){if(valid())(void)CloseHandle(h_);}
  HANDLE get()const noexcept{return h_;}
  bool valid()const noexcept{return h_&&h_!=INVALID_HANDLE_VALUE;}
  bool close()noexcept {
    if(!valid())return false;
    const auto h=std::exchange(h_,nullptr);return CloseHandle(h)!=FALSE;
  }
 private:HANDLE h_=nullptr;
};
class View final {
 public:
  View()=default;View(const View&)=delete;View& operator=(const View&)=delete;
  ~View(){if(p_)(void)UnmapViewOfFile(p_);}
  bool map(HANDLE h,DWORD access)noexcept {
    if(p_||(access!=FILE_MAP_READ&&access!=FILE_MAP_WRITE))return false;
    p_=MapViewOfFile(h,access,0,0,section_bytes);
    if(!p_)return false;
    MEMORY_BASIC_INFORMATION memory{};
    const DWORD expected=access==FILE_MAP_WRITE?PAGE_READWRITE:PAGE_READONLY;
    if(VirtualQuery(p_,&memory,sizeof(memory))!=sizeof(memory)||memory.BaseAddress!=p_||
       memory.RegionSize<section_bytes||memory.State!=MEM_COMMIT||memory.Type!=MEM_MAPPED||memory.Protect!=expected){
      (void)UnmapViewOfFile(p_);p_=nullptr;return false;
    }
    writable_=access==FILE_MAP_WRITE;return true;
  }
  bool valid()const noexcept{return p_!=nullptr;}
  // Callers read a slot only after its dedicated publication event, never
  // while the peer may write it. Read-only views never use interlocked RMW.
  Frame slot(unsigned index)const noexcept {
    Frame f{};if(p_&&index<2U)
      std::memcpy(f.data(),static_cast<const std::byte*>(p_)+index*frame_bytes,f.size());
    return f;
  }
  Page snapshot()const noexcept {
    Page page{};if(p_)std::memcpy(page.data(),p_,page.size());return page;
  }
  bool publish(unsigned index,const Frame& f)noexcept {
    if(!p_||!writable_||index>=2U||nonzero(slot(index)))return false;
    std::memcpy(static_cast<std::byte*>(p_)+index*frame_bytes,f.data(),f.size());return true;
  }
 private:
  friend class FixtureWorker;
  // The following deliberately invalid mutation is available only through the
  // authored test peer below, and is never part of normal transport.
  bool authored_fixture_corrupt(unsigned index,std::byte x)noexcept {
    if(!p_||!writable_||index>=section_bytes)return false;
    static_cast<std::byte*>(p_)[index]^=x;return true;
  }
  void* p_=nullptr;bool writable_=false;
};
inline bool page_exact(const Page& page,const Frame& first,const Frame& second)noexcept {
  return std::equal(first.begin(),first.end(),page.begin())&&
    std::equal(second.begin(),second.end(),page.begin()+frame_bytes)&&
    std::all_of(page.begin()+2*frame_bytes,page.end(),[](std::byte b){return b==std::byte{};});
}
inline bool wait_exact(HANDLE h,DWORD milliseconds,DWORD expected)noexcept {
  return WaitForSingleObject(h,milliseconds)==expected;
}
inline std::uint64_t ticks(FILETIME t)noexcept {
  return (std::uint64_t(t.dwHighDateTime)<<32U)|t.dwLowDateTime;
}
inline std::optional<Birth> process_birth(HANDLE process)noexcept {
  FILETIME born{},exited{},kernel{},user{};
  const auto pid=GetProcessId(process);
  if(!pid||!GetProcessTimes(process,&born,&exited,&kernel,&user)||!ticks(born))return {};
  return Birth{pid,ticks(born)};
}
inline bool exited_birth(HANDLE process,Birth expected,DWORD& code)noexcept {
  FILETIME born{},exited{},kernel{},user{};
  return wait_exact(process,0,WAIT_OBJECT_0)&&GetProcessId(process)==expected.pid&&
    GetProcessTimes(process,&born,&exited,&kernel,&user)&&ticks(born)==expected.creation&&
    ticks(exited)>=expected.creation&&GetExitCodeProcess(process,&code);
}
inline bool flag_exact(HANDLE h,bool inherit)noexcept {
  DWORD flags=0;return GetHandleInformation(h,&flags)&&
    !(flags&HANDLE_FLAG_PROTECT_FROM_CLOSE)&&
    ((flags&HANDLE_FLAG_INHERIT)!=0)==inherit;
}
inline Handle duplicate(HANDLE source,DWORD access,bool inherit)noexcept {
  HANDLE out=nullptr;
  if(!DuplicateHandle(GetCurrentProcess(),source,GetCurrentProcess(),&out,access,
                      inherit?TRUE:FALSE,0))return Handle{};
  Handle result(out);
  if(!result.valid()||!flag_exact(result.get(),inherit))return Handle{};
  return result;
}
inline Handle new_event()noexcept {
  Handle h(CreateEventW(nullptr,TRUE,FALSE,nullptr));
  if(!h.valid()||!flag_exact(h.get(),false))return Handle{};
  return h;
}
inline Handle new_section()noexcept {
  Handle h(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,
                             static_cast<DWORD>(section_bytes),nullptr));
  if(!h.valid()||!flag_exact(h.get(),false))return Handle{};
  return h;
}
inline bool make_event(Handle& parent,Handle& child,DWORD parent_access,DWORD child_access)noexcept {
  auto h=new_event();if(!h.valid())return false;
  parent=duplicate(h.get(),parent_access,false);child=duplicate(h.get(),child_access,true);
  return parent.valid()&&child.valid()&&h.close();
}
inline bool make_section(View& parent,Handle& child,DWORD parent_access,DWORD child_access)noexcept {
  auto h=new_section();if(!h.valid()||!parent.map(h.get(),parent_access)||nonzero(parent.snapshot()))return false;
  child=duplicate(h.get(),child_access,true);return child.valid()&&h.close();
}
inline bool distinct(std::span<const HANDLE> values)noexcept {
  for(std::size_t i=0;i<values.size();++i){
    if(!values[i]||values[i]==INVALID_HANDLE_VALUE)return false;
    for(std::size_t j=0;j<i;++j)if(values[i]==values[j])return false;
  }
  return true;
}
inline bool exact_random(Attempt& a)noexcept {
  return BCryptGenRandom(nullptr,reinterpret_cast<PUCHAR>(a.data()),static_cast<ULONG>(a.size()),
                         BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0&&nonzero(a);
}
inline std::optional<HANDLE> parse_handle(std::wstring_view s)noexcept {
  if(s.empty()||s.size()>20||s.front()==L'0')return {};
  std::uintptr_t value=0;
  for(wchar_t c:s){
    if(c<L'0'||c>L'9')return {};
    const auto n=static_cast<std::uintptr_t>(c-L'0');
    if(value>((std::numeric_limits<std::uintptr_t>::max)()-n)/10U)return {};
    value=value*10U+n;
  }
  if(!value||value>(std::numeric_limits<std::uintptr_t>::max)()-16U)return {};
  return reinterpret_cast<HANDLE>(value);
}
class Attributes final {
 public:
  Attributes()=default;Attributes(const Attributes&)=delete;Attributes& operator=(const Attributes&)=delete;
  ~Attributes(){if(list_)DeleteProcThreadAttributeList(list_);}
  bool create(std::span<HANDLE> values){
    if(list_||values.size()!=7U||!distinct(values))return false;
    SIZE_T size=0;SetLastError(ERROR_SUCCESS);
    if(InitializeProcThreadAttributeList(nullptr,1,0,&size)||
       GetLastError()!=ERROR_INSUFFICIENT_BUFFER||!size||size>65536U)return false;
    bytes_.resize(size);
    auto* list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes_.data());
    if(!InitializeProcThreadAttributeList(list,1,0,&size))return false;
    list_=list;
    return UpdateProcThreadAttribute(list_,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,values.data(),
                                     values.size_bytes(),nullptr,nullptr)!=FALSE;
  }
  LPPROC_THREAD_ATTRIBUTE_LIST get()const noexcept{return list_;}
 private:std::vector<std::byte> bytes_;LPPROC_THREAD_ATTRIBUTE_LIST list_=nullptr;
};

// The isolated fixture starts only its own held exact ordinary image,
// not a user-selected executable. Parent/ancestor namespace is trusted
// within the isolated build cohort; not a claim against arbitrary hostile
// same-user process/path replacement, nor signature/publisher admission.
struct ImageStamp {
  FILE_ID_INFO id{};
  FILE_STANDARD_INFO standard{};
  FILE_BASIC_INFO basic{};
};
inline bool same_stamp(const ImageStamp& a,const ImageStamp& b)noexcept {
  return a.id.VolumeSerialNumber==b.id.VolumeSerialNumber&&
    std::memcmp(&a.id.FileId,&b.id.FileId,sizeof(a.id.FileId))==0&&
    a.standard.EndOfFile.QuadPart==b.standard.EndOfFile.QuadPart&&
    a.standard.AllocationSize.QuadPart==b.standard.AllocationSize.QuadPart&&
    a.standard.NumberOfLinks==b.standard.NumberOfLinks&&
    a.standard.DeletePending==b.standard.DeletePending&&a.standard.Directory==b.standard.Directory&&
    a.basic.CreationTime.QuadPart==b.basic.CreationTime.QuadPart&&
    a.basic.LastWriteTime.QuadPart==b.basic.LastWriteTime.QuadPart&&
    a.basic.ChangeTime.QuadPart==b.basic.ChangeTime.QuadPart&&
    a.basic.FileAttributes==b.basic.FileAttributes;
}
constexpr std::uint64_t max_image_bytes=32ULL*1024U*1024U;
inline bool image_stamp(HANDLE h,ImageStamp& out)noexcept {
  FILE_ATTRIBUTE_TAG_INFO tag{};
  return GetFileType(h)==FILE_TYPE_DISK&&
    GetFileInformationByHandleEx(h,FileAttributeTagInfo,&tag,static_cast<DWORD>(sizeof(tag)))&&
    !(tag.FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
    GetFileInformationByHandleEx(h,FileStandardInfo,&out.standard,static_cast<DWORD>(sizeof(out.standard)))&&
    GetFileInformationByHandleEx(h,FileBasicInfo,&out.basic,static_cast<DWORD>(sizeof(out.basic)))&&
    GetFileInformationByHandleEx(h,FileIdInfo,&out.id,static_cast<DWORD>(sizeof(out.id)))&&
    !out.standard.Directory&&!out.standard.DeletePending&&out.standard.NumberOfLinks==1&&
    out.standard.EndOfFile.QuadPart>0&&
    static_cast<std::uint64_t>(out.standard.EndOfFile.QuadPart)<=max_image_bytes&&
    out.standard.AllocationSize.QuadPart>=0;
}
// Stock Windows 10+ fixed SHA-256 pseudo handle. CNG owns the hash
// object; there is no caller buffer to release on uncertain destruction.
// This test runs serially in one linked image. A failed own destroy is
// sticky; no next hash begins, no repeated destroy or provider close.
class Sha256 final {
 public:
  Sha256()=default;Sha256(const Sha256&)=delete;Sha256& operator=(const Sha256&)=delete;
  ~Sha256()noexcept{if(!retire_attempted_)(void)retire();}
  bool start()noexcept {
    if(started_||retire_attempted_||retirement_hold_.load(std::memory_order_acquire))return false;
    started_=true;
    DWORD object_length=0,hash_length=0,returned=0;
    if(BCryptGetProperty(BCRYPT_SHA256_ALG_HANDLE,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&object_length),
         static_cast<ULONG>(sizeof(object_length)),&returned,0)!=0||returned!=sizeof(object_length)||
       !object_length||object_length>65536U)return false;
    returned=0;
    if(BCryptGetProperty(BCRYPT_SHA256_ALG_HANDLE,BCRYPT_HASH_LENGTH,reinterpret_cast<PUCHAR>(&hash_length),
         static_cast<ULONG>(sizeof(hash_length)),&returned,0)!=0||returned!=sizeof(hash_length)||
       hash_length!=Digest{}.size())return false;
    BCRYPT_HASH_HANDLE acquired=nullptr;
    const auto status=BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&acquired,nullptr,0,nullptr,0,0);
    if(status!=0||!acquired){
      // A malformed acquisition output is not an admitted own handle.
      // Keep CNG's unknown object internal; never destroy an unconfirmed
      // output or begin a successor in this image.
      retire_attempted_=true;
      if(acquired||status==0)retirement_hold_.store(true,std::memory_order_release);
      return false;
    }
    hash_=acquired;ready_=true;
    return true;
  }
  bool add(std::span<unsigned char> bytes)noexcept {
    if(!ready_||retire_attempted_||bytes.size()>65536U)return false;
    if(BCryptHashData(hash_,bytes.data(),static_cast<ULONG>(bytes.size()),0)!=0){ready_=false;return false;}
    return true;
  }
  bool finish(Digest& result)noexcept {
    if(!ready_||retire_attempted_)return false;
    ready_=false;Digest observed{};
    const auto status=BCryptFinishHash(hash_,reinterpret_cast<PUCHAR>(observed.data()),
                                       static_cast<ULONG>(observed.size()),0);
    const bool retired=retire();
    if(status!=0||!retired)return false;
    result=observed;return true;
  }
 private:
  bool retire()noexcept {
    if(retire_attempted_)return retired_;
    retire_attempted_=true;ready_=false;
    if(!hash_)return retired_=true;
    const auto held=std::exchange(hash_,nullptr);
    retired_=BCryptDestroyHash(held)==0;
    if(!retired_)retirement_hold_.store(true,std::memory_order_release);
    return retired_;
  }
  inline static std::atomic<bool> retirement_hold_{false};
  BCRYPT_HASH_HANDLE hash_=nullptr;
  bool started_=false,ready_=false,retire_attempted_=false,retired_=false;
};
inline bool hash_image(HANDLE h,const ImageStamp& stamp,Digest& result)noexcept {
  LARGE_INTEGER zero{};if(!SetFilePointerEx(h,zero,nullptr,FILE_BEGIN))return false;
  Sha256 sha;if(!sha.start())return false;
  std::array<unsigned char,65536> bytes{};
  auto remaining=static_cast<std::uint64_t>(stamp.standard.EndOfFile.QuadPart);
  while(remaining){
    DWORD got=0;const auto want=static_cast<DWORD>((std::min)(remaining,std::uint64_t(bytes.size())));
    if(!ReadFile(h,bytes.data(),want,&got,nullptr)||got!=want||
       !sha.add(std::span<unsigned char>(bytes).first(got)))return false;
    remaining-=got;
  }
  DWORD got=0;ImageStamp after{};
  return ReadFile(h,bytes.data(),1,&got,nullptr)&&!got&&sha.finish(result)&&
    image_stamp(h,after)&&same_stamp(stamp,after);
}
class HeldImage final {
 public:
  HeldImage()=default;HeldImage(const HeldImage&)=delete;HeldImage& operator=(const HeldImage&)=delete;
  bool open(){
    std::array<wchar_t,2048> text{};
    const auto n=GetModuleFileNameW(nullptr,text.data(),static_cast<DWORD>(text.size()));
    if(!n||n>=text.size())return false;
    path_=std::filesystem::path(std::wstring_view(text.data(),n));
    const auto name=path_.native();
    if(name.size()<=3||name.size()>=text.size()||
       !((name[0]>=L'A'&&name[0]<=L'Z')||(name[0]>=L'a'&&name[0]<=L'z'))||
       name[1]!=L':'||name[2]!=L'\\'||name.find_first_of(L"\"<>|?*")!=std::wstring::npos||
       name.find(L':',2)!=std::wstring::npos||name.find(L'/')!=std::wstring::npos||
       std::ranges::any_of(name,[](wchar_t c){return c<32;})||
       !path_.is_absolute()||path_.lexically_normal()!=path_||
       path_.filename()!=L"flitzfs_volume_app_tests.exe"||GetDriveTypeW(name.substr(0,3).c_str())!=DRIVE_FIXED)
      return false;
    file_=Handle(CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    return file_.valid()&&image_stamp(file_.get(),stamp_)&&path_same()&&hash_image(file_.get(),stamp_,digest_);
  }
  bool repeat()const noexcept {
    ImageStamp now{};Digest digest{};
    return file_.valid()&&image_stamp(file_.get(),now)&&same_stamp(stamp_,now)&&path_same()&&
      hash_image(file_.get(),now,digest)&&digest==digest_;
  }
  const std::filesystem::path& path()const noexcept{return path_;}
  std::uint64_t extent()const noexcept{return static_cast<std::uint64_t>(stamp_.standard.EndOfFile.QuadPart);}
  const Digest& digest()const noexcept{return digest_;}
  bool process_image(HANDLE process)const noexcept {
    std::array<wchar_t,2048> text{};DWORD n=static_cast<DWORD>(text.size());
    return QueryFullProcessImageNameW(process,0,text.data(),&n)&&n>0&&n<text.size()&&
      std::wstring_view(text.data(),n)==path_.native();
  }
 private:
  bool path_same()const noexcept {
    std::array<wchar_t,2052> text{};
    const auto n=GetFinalPathNameByHandleW(file_.get(),text.data(),static_cast<DWORD>(text.size()),
                                         FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
    constexpr std::wstring_view prefix=L"\\\\?\\";
    const auto& path=path_.native();
    return n==prefix.size()+path.size()&&n<text.size()&&
      std::wstring_view(text.data(),prefix.size())==prefix&&
      std::wstring_view(text.data()+prefix.size(),path.size())==path;
  }
  Handle file_;std::filesystem::path path_;ImageStamp stamp_{};Digest digest_{};
};

struct TerminalObservation {
  Attempt attempt{};
  Birth worker{};
  Digest final_page{};
  DWORD exit_code=0;
};

// One separately retained supervisor object, single owner thread. Waits in
// poll are zero-time only; start and final image custody may perform bounded
// ordinary OS/file operations and are not GUI observer calls. No process
// termination, backing, native detach, automatic successor or reuse here.
// A future storage-owning supervisor must retain this entire object and its
// external backing custody while UNKNOWN. This synthetic fixture has no backing;
// it observes its own child retirement before destroying the transport.
class Supervisor final {
 public:
  Supervisor()=default;Supervisor(const Supervisor&)=delete;Supervisor& operator=(const Supervisor&)=delete;
  Supervisor(Supervisor&&)=delete;Supervisor& operator=(Supervisor&&)=delete;
  State state()const noexcept{return state_;}
  Refusal refusal()const noexcept{return refusal_;}
  bool terminal_pending_seen()const noexcept{return terminal_pending_seen_;}
  const Attempt& attempt()const noexcept{return attempt_;}
  std::uint64_t image_extent()const noexcept{return image_.extent();}
  const Digest& image_digest()const noexcept{return image_.digest();}

  bool start(Trial role)noexcept {
    if(state_!=State::fresh)return false;
    try{
      role_=role;
      if(role_name(role).empty()||!exact_random(attempt_)||!image_.open())return hold(Refusal::admission);
      const auto self=process_birth(GetCurrentProcess());
      if(!self)return hold(Refusal::identity);
      supervisor_=*self;
      std::array<Handle,7> child{};
      if(!make_section(command_,child[0],FILE_MAP_WRITE,FILE_MAP_READ)||
         !make_section(receipt_,child[1],FILE_MAP_READ,FILE_MAP_WRITE)||
         !make_event(begin_,child[2],EVENT_MODIFY_STATE,SYNCHRONIZE)||
         !make_event(ready_,child[3],SYNCHRONIZE,EVENT_MODIFY_STATE)||
         !make_event(stop_,child[4],EVENT_MODIFY_STATE,SYNCHRONIZE)||
         !make_event(terminal_,child[5],SYNCHRONIZE,EVENT_MODIFY_STATE))
        return hold(Refusal::admission);
      // Duplicate the supervisor pseudo-handle into one real restricted
      // inheritable handle. The child never reopens a PID.
      child[6]=duplicate(GetCurrentProcess(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,true);
      if(!child[6].valid())return hold(Refusal::admission);
      std::array<HANDLE,7> inherited{};
      std::wstring arguments=L"\""+image_.path().native()+L"\" --fixed-worker-transport-child ";
      arguments+=role_name(role);
      for(std::size_t i=0;i<child.size();++i){
        inherited[i]=child[i].get();
        if(!flag_exact(inherited[i],true))return hold(Refusal::admission);
        arguments+=L" "+std::to_wstring(reinterpret_cast<std::uintptr_t>(inherited[i]));
      }
      Attributes attributes;
      if(!attributes.create(inherited)||arguments.size()>4096U)return hold(Refusal::admission);
      STARTUPINFOEXW startup{};startup.StartupInfo.cb=static_cast<DWORD>(sizeof(startup));
      startup.lpAttributeList=attributes.get();
      PROCESS_INFORMATION process{};
      const auto directory=image_.path().parent_path();
      // Exact self image, one explicit handle list, no shell, named objects,
      // elevation, alternate executable, job breakaway or fallback.
      if(!CreateProcessW(image_.path().c_str(),arguments.data(),nullptr,nullptr,TRUE,
                         EXTENDED_STARTUPINFO_PRESENT,nullptr,directory.c_str(),&startup.StartupInfo,&process))
        return hold(Refusal::launch);
      process_=Handle(process.hProcess);thread_=Handle(process.hThread);
      bool closed=true;
      for(auto& h:child)if(!h.close())closed=false;
      if(!closed||!process_.valid()||!thread_.valid()||!thread_.close())return hold(Refusal::identity);
      const auto worker=process_birth(process_.get());
      if(!worker||worker->pid!=process.dwProcessId||worker->pid==supervisor_.pid||
         !wait_exact(process_.get(),0,WAIT_TIMEOUT)||!image_.process_image(process_.get()))
        return hold(Refusal::identity);
      worker_=*worker;
      auto reduced=duplicate(process_.get(),PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,false);
      if(!reduced.valid()||process_birth(reduced.get())!=worker)return hold(Refusal::identity);
      auto original=std::move(process_);process_=std::move(reduced);
      if(!original.close())return hold(Refusal::identity);
      if(!image_.repeat()||!wait_exact(process_.get(),0,WAIT_TIMEOUT))return hold(Refusal::held_image);
      hello_=frame(Kind::hello,attempt_,supervisor_,fixture_payload(role_,Kind::hello));
      expected_ready_=frame(Kind::ready,attempt_,worker_,fixture_payload(role_,Kind::ready));
      expected_terminal_=frame(Kind::terminal,attempt_,worker_,fixture_payload(role_,Kind::terminal));
      if(!command_.publish(0,hello_)||!SetEvent(begin_.get()))return hold(Refusal::signal);
      began_=GetTickCount64();state_=State::waiting_ready;return true;
    }catch(...){return hold(Refusal::admission);}
  }

  State poll()noexcept {
    switch(state_){
      case State::waiting_ready:poll_ready(false);break;
      case State::ready:poll_ready(true);break;
      case State::waiting_terminal:poll_terminal();break;
      default:break;
    }
    return state_;
  }

  // Exactly one explicit cooperative stop. A duplicate request does not
  // signal an event, modify a slot, or create a successor.
  bool request_stop()noexcept {
    if(state_!=State::ready||poll()!=State::ready)return false;
    stop_frame_=frame(Kind::stop,attempt_,supervisor_,fixture_payload(role_,Kind::stop));
    if(!command_.publish(1,stop_frame_)||!SetEvent(stop_.get()))return hold(Refusal::signal);
    stopped_=GetTickCount64();state_=State::waiting_terminal;return true;
  }
  std::optional<TerminalObservation> take_terminal()noexcept {
    if(state_!=State::retired||consumed_)return {};
    consumed_=true;return result_;
  }

  // Fixture-only custody after a refusal: observe this exact held process
  // without signalling or changing the sticky transport state. A later exit
  // does not repair the missing transport proof or authorize native retirement.
  bool fixture_running()const noexcept {
    return process_.valid()&&worker_.pid&&wait_exact(process_.get(),0,WAIT_TIMEOUT)&&peer_same();
  }
  std::optional<DWORD> fixture_exit(DWORD milliseconds=5000U)const noexcept {
    if(!process_.valid()||milliseconds>5000U||!worker_.pid||
       !wait_exact(process_.get(),milliseconds,WAIT_OBJECT_0))return {};
    DWORD code=0;if(!exited_birth(process_.get(),worker_,code)||!image_.repeat())return {};
    return code;
  }
 private:
  bool hold(Refusal cause)noexcept {
    if(state_!=State::retired&&state_!=State::unknown){state_=State::unknown;refusal_=cause;}
    return false;
  }
  bool peer_same()const noexcept{return process_birth(process_.get())==std::optional<Birth>{worker_};}
  void hold_pre_stop_exit()noexcept {
    // The peer may have signalled terminal and exited between two zero-time
    // observations. Re-observe the event before assigning the first cause.
    const auto terminal=WaitForSingleObject(terminal_.get(),0);
    if(terminal==WAIT_OBJECT_0)(void)hold(Refusal::early_terminal);
    else if(terminal==WAIT_TIMEOUT)(void)hold(Refusal::early_exit);
    else (void)hold(Refusal::wait);
  }
  void poll_ready(bool was_ready)noexcept {
    if(!was_ready&&GetTickCount64()-began_>=5000U){(void)hold(Refusal::deadline);return;}
    const auto terminal=WaitForSingleObject(terminal_.get(),0);
    if(terminal==WAIT_OBJECT_0){(void)hold(Refusal::early_terminal);return;}
    if(terminal!=WAIT_TIMEOUT){(void)hold(Refusal::wait);return;}
    const auto alive=WaitForSingleObject(process_.get(),0);
    if(alive==WAIT_OBJECT_0){hold_pre_stop_exit();return;}
    if(alive!=WAIT_TIMEOUT){(void)hold(Refusal::wait);return;}
    if(!peer_same()){(void)hold(Refusal::identity);return;}
    const auto ready=WaitForSingleObject(ready_.get(),0);
    if(ready==WAIT_TIMEOUT){
      if(was_ready){(void)hold(Refusal::ready_frame);return;}
      return;
    }
    if(ready!=WAIT_OBJECT_0){(void)hold(Refusal::wait);return;}
    // Dedicated immutable publication: Windows signal/wait memory-order
    // barriers and same local mapping views. No reading the terminal slot
    // while the peer could be writing it, nor any reset/reuse of an event.
    if(receipt_.slot(0)!=expected_ready_){(void)hold(Refusal::ready_frame);return;}
    const auto terminal_again=WaitForSingleObject(terminal_.get(),0);
    if(terminal_again==WAIT_OBJECT_0){(void)hold(Refusal::early_terminal);return;}
    if(terminal_again!=WAIT_TIMEOUT){(void)hold(Refusal::wait);return;}
    const auto alive_again=WaitForSingleObject(process_.get(),0);
    if(alive_again==WAIT_OBJECT_0){hold_pre_stop_exit();return;}
    if(alive_again!=WAIT_TIMEOUT){(void)hold(Refusal::wait);return;}
    state_=State::ready;
  }
  void poll_terminal()noexcept {
    const auto limit=role_==Trial::deadline?60U:5000U;
    if(GetTickCount64()-stopped_>=limit){(void)hold(Refusal::deadline);return;}
    const auto alive=WaitForSingleObject(process_.get(),0);
    if(alive==WAIT_TIMEOUT){
      if(!peer_same()){(void)hold(Refusal::identity);return;}
      const auto terminal=WaitForSingleObject(terminal_.get(),0);
      if(terminal==WAIT_OBJECT_0){
        // Observe an actually still-running exact process AFTER the event;
        // an exit in the intervening window is not a pending observation.
        const auto still=WaitForSingleObject(process_.get(),0);
        if(still==WAIT_TIMEOUT){
          if(!peer_same()){(void)hold(Refusal::identity);return;}
          terminal_pending_seen_=true;
        }else if(still!=WAIT_OBJECT_0){(void)hold(Refusal::wait);return;}
      }else if(terminal!=WAIT_TIMEOUT){(void)hold(Refusal::wait);return;}
      return;
    }
    if(alive!=WAIT_OBJECT_0){(void)hold(Refusal::wait);return;}
    if(!wait_exact(terminal_.get(),0,WAIT_OBJECT_0)){(void)hold(Refusal::terminal_event);return;}
    DWORD code=0;
    if(!exited_birth(process_.get(),worker_,code)){(void)hold(Refusal::identity);return;}
    if(code!=0){(void)hold(Refusal::exit_code);return;}
    // No writer remains in this separately observed authored process.
    // Re-read the complete fixed page, not a stream EOF or a sample.
    const auto first=receipt_.snapshot(),second=receipt_.snapshot();
    if(first!=second||!page_exact(first,expected_ready_,expected_terminal_)||
       !page_exact(command_.snapshot(),hello_,stop_frame_)){
      (void)hold(Refusal::terminal_frame);return;
    }
    if(!image_.repeat()){(void)hold(Refusal::held_image);return;}
    result_={attempt_,worker_,record_digest(first),code};
    state_=State::retired;
  }
  Trial role_=Trial::ordinary;State state_=State::fresh;Refusal refusal_=Refusal::none;
  bool consumed_=false,terminal_pending_seen_=false;
  ULONGLONG began_=0,stopped_=0;
  Attempt attempt_{};Birth supervisor_{},worker_{};
  Frame hello_{},stop_frame_{},expected_ready_{},expected_terminal_{};
  TerminalObservation result_{};
  HeldImage image_;View command_,receipt_;
  Handle begin_,ready_,stop_,terminal_,process_,thread_;
};

// A separate authored child for the maintained application test only.
// It has no provider, backing, external process launch or native IO. On a
// refusal it exits through its own finite control flow, never a parent
// forced termination. The deliberately malformed cases exercise transport
// evidence, not a real storage failure or a product fault switch.
class FixtureWorker final {
 public:
  static constexpr int bad=78,nonzero_code=79;
  static int run(int argc,wchar_t** argv)noexcept {
    try{return execute(argc,argv);}catch(...){return bad;}
  }
 private:
  static bool signal_denied(HANDLE h)noexcept {
    SetLastError(ERROR_SUCCESS);return !SetEvent(h)&&GetLastError()==ERROR_ACCESS_DENIED;
  }
  static bool wait_denied(HANDLE h)noexcept {
    SetLastError(ERROR_SUCCESS);return WaitForSingleObject(h,0)==WAIT_FAILED&&GetLastError()==ERROR_ACCESS_DENIED;
  }
  static bool write_denied(HANDLE command)noexcept {
    SetLastError(ERROR_SUCCESS);
    auto* p=MapViewOfFile(command,FILE_MAP_WRITE,0,0,section_bytes);
    if(p){(void)UnmapViewOfFile(p);return false;}
    return GetLastError()==ERROR_ACCESS_DENIED;
  }
  static bool wait_command(HANDLE event,HANDLE supervisor,DWORD milliseconds)noexcept {
    const std::array values{event,supervisor};
    return WaitForMultipleObjects(static_cast<DWORD>(values.size()),values.data(),FALSE,milliseconds)==WAIT_OBJECT_0&&
      wait_exact(supervisor,0,WAIT_TIMEOUT);
  }
  static int execute(int argc,wchar_t** argv){
    if(argc!=10||std::wstring_view(argv[1])!=L"--fixed-worker-transport-child")return bad;
    const auto requested=std::wstring_view(argv[2]);
    const auto found=std::ranges::find_if(trial_roles,[&](Trial t){return role_name(t)==requested;});
    if(found==trial_roles.end())return bad;
    const auto role=*found;
    std::array<HANDLE,7> raw{};
    for(std::size_t i=0;i<raw.size();++i){
      const auto value=parse_handle(argv[3+i]);
      if(!value||!flag_exact(*value,true))return bad;
      raw[i]=*value;
    }
    if(!distinct(raw))return bad;
    std::array<Handle,7> owned{};
    for(std::size_t i=0;i<raw.size();++i)owned[i]=Handle(raw[i]);
    for(auto h:raw)if(!SetHandleInformation(h,HANDLE_FLAG_INHERIT,0)||!flag_exact(h,false))return bad;
    View command,receipt;
    if(!command.map(raw[0],FILE_MAP_READ)||!receipt.map(raw[1],FILE_MAP_WRITE)||
       !write_denied(raw[0])||!signal_denied(raw[2])||!signal_denied(raw[4])||
       !wait_denied(raw[3])||!wait_denied(raw[5])||nonzero(receipt.snapshot()))return bad;
    // The parent publishes HELLO only after checking this process birth.
    // This dedicated event makes the mapping publication ordering explicit.
    if(!wait_command(raw[2],raw[6],5000U))return bad;
    const auto parent=process_birth(raw[6]),self=process_birth(GetCurrentProcess());
    if(!parent||!self||parent->pid==self->pid)return bad;
    const auto hello=command.slot(0);const auto attempt=frame_attempt(hello);
    if(!exact(hello,Kind::hello,attempt,*parent,fixture_payload(role,Kind::hello))||
       !page_exact(command.snapshot(),hello,Frame{}))return bad;
    auto ready=frame(Kind::ready,attempt,*self,fixture_payload(role,Kind::ready));
    if(role==Trial::bad_ready_attempt){auto wrong=attempt;wrong[0]^=std::byte{1};
      ready=frame(Kind::ready,wrong,*self,fixture_payload(role,Kind::ready));}
    if(role==Trial::bad_ready_birth){auto wrong=*self;wrong.creation^=1U;
      ready=frame(Kind::ready,attempt,wrong,fixture_payload(role,Kind::ready));}
    if(role==Trial::bad_ready_digest)ready[digest_offset]^=std::byte{1};
    if(!receipt.publish(0,ready))return bad;
    auto terminal=frame(Kind::terminal,attempt,*self,fixture_payload(role,Kind::terminal));
    if(role==Trial::early_terminal){
      // Signal terminal before READY, so the first parent observation must
      // reject the impossible ordering regardless of process scheduling.
      return receipt.publish(1,terminal)&&SetEvent(raw[5])&&SetEvent(raw[3])?0:bad;
    }
    if(!SetEvent(raw[3]))return bad;
    if(role==Trial::bad_ready_attempt||role==Trial::bad_ready_birth||role==Trial::bad_ready_digest){
      // No cooperative stop follows an unadmitted READY. This synthetic
      // worker has no backing, so its independent finite deadline exits.
      (void)wait_command(raw[4],raw[6],3000U);return bad;
    }
    if(!wait_command(raw[4],raw[6],5000U))return bad;
    const auto stop=command.slot(1);
    if(process_birth(raw[6])!=parent||!exact(stop,Kind::stop,attempt,*parent,fixture_payload(role,Kind::stop))||
       !page_exact(command.snapshot(),hello,stop))return bad;
    if(role==Trial::missing_terminal)return 0;
    if(role==Trial::bad_terminal_sequence){put<16,8>(terminal,1U);seal(terminal);}
    if(role==Trial::bad_terminal_extent){put<56,4>(terminal,payload_bytes+1U);seal(terminal);}
    if(role==Trial::bad_terminal_digest)terminal[digest_offset]^=std::byte{1};
    if(role==Trial::changed_ready&&!receipt.authored_fixture_corrupt(64U,std::byte{1}))return bad;
    if(role==Trial::extra_padding&&!receipt.authored_fixture_corrupt(2U*frame_bytes,std::byte{1}))return bad;
    if(!receipt.publish(1,terminal)||!SetEvent(raw[5]))return bad;
    // Only the authored finite cases delay the natural return. The parent
    // must not infer process retirement from a signalled terminal event.
    if(role==Trial::late_exit||role==Trial::deadline)Sleep(1500U);
    return role==Trial::nonzero_exit?nonzero_code:0;
  }
};

} // namespace flitzfs::detail::worker_transport
