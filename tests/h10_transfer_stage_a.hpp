#pragma once
// Original private H10 Stage A experiment. Only one authored ordinary local
// synthetic file; never a StoreByteIo adoption, VHD, provider or owner drive.
// One dedicated serialized process controller. No IOCP, threadpool I/O,
// writable mapping, unrelated process creation or second owner.
#include "windows/fixed_carrier_worker_transport.hpp"
#include <new>
#include <memory>
namespace flitzfs::detail::h10_a {
namespace wt=worker_transport;
namespace fs=std::filesystem;
constexpr std::uint64_t fixture_bytes=131075, raw_cap=128ULL*1024U*1024U;
constexpr std::uint64_t patch_at=65534;
constexpr std::size_t io_bytes=65536, authority_bytes=2048, response_bytes=256;
constexpr std::size_t side_at=2*wt::frame_bytes;
constexpr DWORD stage_ms=30000;
static_assert(raw_cap/io_bytes==2048&&fixture_bytes==2*io_bytes+3);
static_assert(side_at+authority_bytes+1792==wt::section_bytes);
static_assert(side_at+response_bytes+3584==wt::section_bytes);
static_assert(sizeof(wchar_t)==2);
using Authority=std::array<std::byte,authority_bytes>;
using Response=std::array<std::byte,response_bytes>;
using Id=std::array<std::byte,16>;
struct Deadline {
  ULONGLONG born=GetTickCount64();
  DWORD left()const noexcept {
    const auto elapsed=GetTickCount64()-born;
    return elapsed>=stage_ms?0:static_cast<DWORD>(stage_ms-elapsed);
  }
  bool live()const noexcept {return left()!=0;}
};
enum class Ownership {empty,owned,closed,unknown};
// No implicit backing close or retry. A failed close is unknown, not a
// statement that its numeric HANDLE remains valid. The dedicated synthetic
// process may exit after HOLD; product persistent custody is not asserted.
class ExplicitHandle final {
 public:
  ExplicitHandle()=default;
  ExplicitHandle(const ExplicitHandle&)=delete;
  ExplicitHandle& operator=(const ExplicitHandle&)=delete;
  bool take(HANDLE h)noexcept {
    if(state_!=Ownership::empty||!h||h==INVALID_HANDLE_VALUE)return false;
    h_=h;state_=Ownership::owned;return true;
  }
  bool owned()const noexcept{return state_==Ownership::owned;}
  HANDLE get()const noexcept{return owned()?h_:nullptr;}
  Ownership state()const noexcept{return state_;}
  void unknown()noexcept{if(state_!=Ownership::closed)state_=Ownership::unknown;}
  bool close()noexcept {
    if(!owned())return false;
    const auto h=std::exchange(h_,nullptr);
    state_=Ownership::unknown;
    if(!CloseHandle(h))return false;
    state_=Ownership::closed;return true;
  }
 private:
  HANDLE h_=nullptr;
  Ownership state_=Ownership::empty;
};
struct Identity {
  std::uint64_t volume=0;
  Id id{};
  bool operator==(const Identity&)const=default;
  bool valid()const noexcept{return volume!=0&&wt::nonzero(id);}
};
inline bool identity(HANDLE h,Identity& out)noexcept {
  FILE_ID_INFO value{};
  if(!GetFileInformationByHandleEx(h,FileIdInfo,&value,static_cast<DWORD>(sizeof(value))))return false;
  Identity candidate{value.VolumeSerialNumber,{}};
  std::memcpy(candidate.id.data(),value.FileId.Identifier,candidate.id.size());
  if(!candidate.valid())return false;
  out=candidate;return true;
}
inline bool ordinal(std::wstring_view a,std::wstring_view b)noexcept {
  return a.size()==b.size()&&a.size()<1024&&
    CompareStringOrdinal(a.data(),static_cast<int>(a.size()),b.data(),static_cast<int>(b.size()),TRUE)==CSTR_EQUAL;
}
inline bool ordinary_local(const fs::path& path) {
  const auto& s=path.native();
  if(s.size()<3||s.size()>255||
     !((s[0]>=L'A'&&s[0]<=L'Z')||(s[0]>=L'a'&&s[0]<=L'z'))||
     s[1]!=L':'||s[2]!=L'\\'||s.find_first_of(L"\"<>|?*")!=std::wstring::npos||
     s.find(L':',2)!=std::wstring::npos||s.find(L'/')!=std::wstring::npos||
     std::ranges::any_of(s,[](wchar_t c){return c<32;})||!path.is_absolute()||
     path.lexically_normal()!=path||GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)return false;
  unsigned count=0;
  for(const auto& part:path.relative_path()){
    const auto& p=part.native();
    if(++count>32||p.empty()||p==L"."||p==L".."||p.back()==L' '||p.back()==L'.')return false;
  }
  return true;
}
inline bool final_path(HANDLE h,const fs::path& expected)noexcept {
  std::array<wchar_t,1024> text{};
  const auto n=GetFinalPathNameByHandleW(h,text.data(),static_cast<DWORD>(text.size()),
                                      FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
  constexpr std::wstring_view prefix=L"\\\\?\\";
  return n>prefix.size()&&n<text.size()&&
    std::wstring_view(text.data(),prefix.size())==prefix&&
    ordinal(std::wstring_view(text.data()+prefix.size(),n-prefix.size()),expected.native());
}
inline constexpr DWORD forbidden=FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_COMPRESSED|
  FILE_ATTRIBUTE_ENCRYPTED|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE;
inline bool ancestors(const fs::path& p) {
  if(!ordinary_local(p))return false;
  auto current=p.root_path();
  auto ordinary=[](const fs::path& path){
    const auto flags=GetFileAttributesW(path.c_str());
    return flags!=INVALID_FILE_ATTRIBUTES&&(flags&FILE_ATTRIBUTE_DIRECTORY)&&!(flags&forbidden);
  };
  if(!ordinary(current))return false;
  for(const auto& part:p.relative_path()){
    current/=part;
    if(!ordinary(current))return false;
  }
  return true;
}
class Directory final {
 public:
  bool open(const fs::path& path) {
    if(file_.state()!=Ownership::empty||!ancestors(path))return false;
    path_=path;
    if(!file_.take(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES|SYNCHRONIZE,
        FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)))return false;
    return wt::flag_exact(file_.get(),false)&&observation(id_);
  }
  bool repeat()const {
    Identity latest{};
    return file_.owned()&&ancestors(path_)&&observation(latest)&&latest==id_;
  }
  bool close()noexcept{return file_.close();}
  const Identity& id()const noexcept{return id_;}
  const fs::path& path()const noexcept{return path_;}
 private:
  bool observation(Identity& out)const noexcept {
    FILE_ATTRIBUTE_TAG_INFO tag{};
    FILE_STANDARD_INFO info{};
    return GetFileType(file_.get())==FILE_TYPE_DISK&&
      GetFileInformationByHandleEx(file_.get(),FileAttributeTagInfo,&tag,static_cast<DWORD>(sizeof(tag)))&&
      (tag.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!(tag.FileAttributes&forbidden)&&
      GetFileInformationByHandleEx(file_.get(),FileStandardInfo,&info,static_cast<DWORD>(sizeof(info)))&&
      info.Directory&&!info.DeletePending&&identity(file_.get(),out)&&final_path(file_.get(),path_);
  }
  ExplicitHandle file_;
  fs::path path_;
  Identity id_{};
};
struct Stamp {
  Identity file{};
  std::uint64_t extent=0,creation=0,write=0,change=0;
  DWORD attrs=0,links=0;
  bool operator==(const Stamp&)const=default;
};
inline bool ordinary_stamp(HANDLE h,const fs::path& path,Stamp& out)noexcept {
  FILE_ATTRIBUTE_TAG_INFO tag{};
  FILE_STANDARD_INFO size{};
  FILE_BASIC_INFO basic{};
  Stamp s{};
  if(GetFileType(h)!=FILE_TYPE_DISK||!final_path(h,path)||
     !GetFileInformationByHandleEx(h,FileAttributeTagInfo,&tag,static_cast<DWORD>(sizeof(tag)))||
     tag.FileAttributes&(forbidden|FILE_ATTRIBUTE_DIRECTORY)||
     !GetFileInformationByHandleEx(h,FileStandardInfo,&size,static_cast<DWORD>(sizeof(size)))||
     size.Directory||size.DeletePending||size.NumberOfLinks!=1||size.EndOfFile.QuadPart<0||
     static_cast<std::uint64_t>(size.EndOfFile.QuadPart)>raw_cap||
     !GetFileInformationByHandleEx(h,FileBasicInfo,&basic,static_cast<DWORD>(sizeof(basic)))||
     basic.FileAttributes!=tag.FileAttributes||basic.CreationTime.QuadPart<=0||
     basic.LastWriteTime.QuadPart<=0||basic.ChangeTime.QuadPart<=0||!identity(h,s.file))return false;
  s.extent=static_cast<std::uint64_t>(size.EndOfFile.QuadPart);
  s.creation=static_cast<std::uint64_t>(basic.CreationTime.QuadPart);
  s.write=static_cast<std::uint64_t>(basic.LastWriteTime.QuadPart);
  s.change=static_cast<std::uint64_t>(basic.ChangeTime.QuadPart);
  s.attrs=basic.FileAttributes;s.links=size.NumberOfLinks;
  out=s;return true;
}
inline bool same_file(const Stamp& a,const Stamp& b)noexcept {
  return a.file==b.file&&a.extent==b.extent&&a.creation==b.creation&&
         a.attrs==b.attrs&&a.links==b.links;
}
constexpr std::array<unsigned char,8> patch{0xa1,0x33,0x5e,0x07,0xf2,0x4c,0x90,0x18};
inline unsigned char expected_byte(std::uint64_t at,bool after)noexcept {
  if(after&&at>=patch_at&&at-patch_at<patch.size())return patch[static_cast<std::size_t>(at-patch_at)];
  return static_cast<unsigned char>(((at*73U)^((at>>9U)*29U)^0x63U)&255U);
}
// Every issued OVERLAPPED has its own new unnamed event and heap cell. A
// failed or ambiguous operation makes the entire owner sticky HOLD and
// retains the cell (including OVERLAPPED and buffer) without cancellation,
// new I/O, retry, or close. No IOCP/threadpool association exists in this
// private fixture. No parent I/O survives an admitted handle transfer.
struct IoCell {
  OVERLAPPED operation{};
  std::array<unsigned char,io_bytes> data{};
};
struct IoCounts {unsigned read=0,write=0,flush=0;};
class Backing final {
 public:
  bool create(const fs::path& path) {
    if(!ordinary_local(path)||owner_.state()!=Ownership::empty)return false;
    path_=path;
    return owner_.take(CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,
      FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OVERLAPPED|FILE_FLAG_OPEN_REPARSE_POINT,nullptr))&&
      wt::flag_exact(owner_.get(),false)&&ordinary_stamp(owner_.get(),path_,initial_)&&initial_.extent==0;
  }
  bool adopt(HANDLE inherited,const fs::path& path) {
    if(!ordinary_local(path)||owner_.state()!=Ownership::empty||
       !wt::flag_exact(inherited,true)||!owner_.take(inherited))return false;
    path_=path;
    return SetHandleInformation(inherited,HANDLE_FLAG_INHERIT,0)&&
      wt::flag_exact(inherited,false)&&ordinary_stamp(inherited,path_,initial_);
  }
  bool cold(const fs::path& path) {
    if(!ordinary_local(path)||owner_.state()!=Ownership::empty)return false;
    path_=path;cold_=true;
    return owner_.take(CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,
      FILE_FLAG_OVERLAPPED|FILE_FLAG_OPEN_REPARSE_POINT,nullptr))&&
      wt::flag_exact(owner_.get(),false)&&ordinary_stamp(owner_.get(),path_,initial_);
  }
  bool begin_writer()noexcept {
    if(!owner_.owned()||writer_||writer_used_||cold_||pending_)return false;
    writer_=writer_used_=true;return true;
  }
  bool end_writer()noexcept {
    if(!owner_.owned()||!writer_||pending_)return false;
    writer_=false;return true;
  }
  bool stamp(Stamp& value)const noexcept {
    return owner_.owned()&&!pending_&&ordinary_stamp(owner_.get(),path_,value);
  }
  bool write_at(std::uint64_t offset,std::span<unsigned char> body,const Deadline& limit)noexcept {
    return writer_&&operation(true,offset,body,limit);
  }
  bool read_at(std::uint64_t offset,std::span<unsigned char> body,const Deadline& limit)noexcept {
    return !writer_&&operation(false,offset,body,limit);
  }
  bool flush(const Deadline& limit)noexcept {
    if(!owner_.owned()||!writer_||pending_||!limit.live()||counts_.flush!=0)return false;
    ++counts_.flush;
    if(!FlushFileBuffers(owner_.get())||!limit.live()){owner_.unknown();return false;}
    return true;
  }
  // Conflict is tested once against the same controlled path. Unexpected
  // success never authorizes continued transfer and is closed at most once.
  bool competing_open_refused()noexcept {
    if(!owner_.owned()||writer_||pending_)return false;
    SetLastError(ERROR_SUCCESS);
    auto h=CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                      FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_SHARING_VIOLATION;
    ExplicitHandle unexpected;
    if(unexpected.take(h))(void)unexpected.close();
    owner_.unknown();return false;
  }
  bool duplicate_for_child(ExplicitHandle& out)noexcept {
    if(!owner_.owned()||writer_||pending_||duplicated_||cold_||!writer_used_||!counts_.flush||
       out.state()!=Ownership::empty)return false;
    duplicated_=true;
    HANDLE h=nullptr;
    if(!DuplicateHandle(GetCurrentProcess(),owner_.get(),GetCurrentProcess(),&h,0,TRUE,DUPLICATE_SAME_ACCESS)||
       !out.take(h)||!wt::flag_exact(h,true)){owner_.unknown();return false;}
    return true;
  }
  bool close()noexcept {
    if(!owner_.owned()||writer_||pending_)return false;
    return owner_.close();
  }
  bool closed()const noexcept{return owner_.state()==Ownership::closed;}
  IoCounts counts()const noexcept{return counts_;}
 private:
  bool operation(bool write,std::uint64_t offset,std::span<unsigned char> body,const Deadline& limit)noexcept {
    if(!owner_.owned()||pending_||body.empty()||body.size()>io_bytes||
       offset>=fixture_bytes||body.size()>fixture_bytes-offset||!limit.live())return false;
    unsigned& count=write?counts_.write:counts_.read;
    if(count==2048)return false;
    auto cell=std::unique_ptr<IoCell>(new(std::nothrow) IoCell);
    if(!cell)return false;
    cell->operation.Offset=static_cast<DWORD>(offset&0xffffffffU);
    cell->operation.OffsetHigh=static_cast<DWORD>(offset>>32U);
    cell->operation.hEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!cell->operation.hEvent)return false;
    if(write)std::ranges::copy(body,cell->data.begin());
    pending_=true;++count;
    const auto wanted=static_cast<DWORD>(body.size());
    const auto ok=write?WriteFile(owner_.get(),cell->data.data(),wanted,nullptr,&cell->operation):
                        ReadFile(owner_.get(),cell->data.data(),wanted,nullptr,&cell->operation);
    const auto initial_error=ok?ERROR_SUCCESS:GetLastError();
    DWORD done=0;
    const auto remaining=limit.left();
    if((!ok&&initial_error!=ERROR_IO_PENDING)||!remaining||
       !GetOverlappedResultEx(owner_.get(),&cell->operation,&done,remaining,FALSE)||done!=wanted){
      owner_.unknown();(void)cell.release();return false;
    }
    pending_=false;
    if(!CloseHandle(cell->operation.hEvent)){
      owner_.unknown();(void)cell.release();return false;
    }
    if(!limit.live()){owner_.unknown();return false;}
    if(!write)std::copy_n(cell->data.begin(),body.size(),body.begin());
    return true;
  }
  ExplicitHandle owner_;
  fs::path path_;
  Stamp initial_{};
  IoCounts counts_{};
  bool writer_=false,writer_used_=false,pending_=false,cold_=false,duplicated_=false;
};
inline bool complete_raw(Backing& b,bool after,const Stamp& expected,Digest& result,const Deadline& d)noexcept {
  Stamp before{},end{};
  if(!b.stamp(before)||before!=expected||before.extent!=fixture_bytes)return false;
  wt::Sha256 sha;if(!sha.start())return false;
  std::array<unsigned char,io_bytes> data{};
  const auto initial=b.counts().read;
  for(std::uint64_t offset=0;offset<fixture_bytes;){
    const auto n=static_cast<std::size_t>((std::min)(fixture_bytes-offset,std::uint64_t(data.size())));
    auto part=std::span<unsigned char>(data).first(n);
    if(!b.read_at(offset,part,d))return false;
    for(std::size_t i=0;i<n;++i)if(part[i]!=expected_byte(offset+i,after))return false;
    if(!sha.add(part))return false;
    offset+=n;
  }
  return b.counts().read-initial==3U&&d.live()&&sha.finish(result)&&b.stamp(end)&&end==before;
}
inline bool initial_bytes(Backing& b,const Deadline& d)noexcept {
  if(!b.begin_writer())return false;
  std::array<unsigned char,io_bytes> data{};
  if(b.close())return false; // directed active-writer close refusal
  for(std::uint64_t offset=0;offset<fixture_bytes;){
    const auto n=static_cast<std::size_t>((std::min)(fixture_bytes-offset,std::uint64_t(data.size())));
    for(std::size_t i=0;i<n;++i)data[i]=expected_byte(offset+i,false);
    if(!b.write_at(offset,std::span<unsigned char>(data).first(n),d))return false;
    offset+=n;
  }
  return b.flush(d)&&b.end_writer()&&b.counts().write==3U&&b.counts().flush==1U;
}
inline bool changed_bytes(Backing& b,const Deadline& d)noexcept {
  auto data=patch;
  const auto count=b.counts().write;
  if(b.write_at(patch_at,data,d)||b.counts().write!=count)return false; // no writer
  return b.begin_writer()&&!b.close()&&b.write_at(patch_at,data,d)&&b.flush(d)&&b.end_writer()&&
    b.counts().write==1U&&b.counts().flush==1U;
}
// Distinct Stage A synthetic-only authority. The future accepted store,
// footer, disk/partition and volume-label fields are all zero in this mode.
// No decoded checkpoint or provider authority is asserted by this fixture.
constexpr std::array<unsigned char,8> authority_magic{'F','L','T','Z','H','1','0','A'};
constexpr std::array<unsigned char,8> response_magic{'F','L','T','Z','H','1','0','R'};
constexpr std::uint32_t version=1, synthetic_mode=1;
template<class Packet>
void write_le(Packet& p,std::size_t at,std::size_t n,std::uint64_t value)noexcept {
  for(std::size_t i=0;i<n;++i)p[at+i]=std::byte((value>>(8U*i))&255U);
}
template<class Packet>
std::uint64_t read_le(const Packet& p,std::size_t at,std::size_t n)noexcept {
  std::uint64_t v=0;
  for(std::size_t i=0;i<n;++i)v|=std::uint64_t(std::to_integer<unsigned char>(p[at+i]))<<(8U*i);
  return v;
}
template<class Packet,std::size_t N>
void copy_bytes(Packet& p,std::size_t at,const std::array<std::byte,N>& x)noexcept {
  std::copy(x.begin(),x.end(),p.begin()+static_cast<std::ptrdiff_t>(at));
}
template<std::size_t N,class Packet>
std::array<std::byte,N> bytes_at(const Packet& p,std::size_t at)noexcept {
  std::array<std::byte,N> result{};
  std::copy_n(p.begin()+static_cast<std::ptrdiff_t>(at),N,result.begin());
  return result;
}
inline Digest domain(std::string_view name,std::span<const std::byte> bytes)noexcept {
  return record_digest(std::as_bytes(std::span(name.data(),name.size())),bytes);
}
inline bool valid_text(std::wstring_view s)noexcept {
  return !s.empty()&&s.size()<=255&&std::ranges::none_of(s,[](wchar_t x){return x==L'\0';});
}
inline void put_text(Authority& p,std::size_t base,std::wstring_view value)noexcept {
  for(std::size_t i=0;i<value.size();++i)write_le(p,base+2*i,2,static_cast<std::uint16_t>(value[i]));
}
inline std::optional<std::wstring> get_text(const Authority& p,std::size_t base,std::uint64_t size) {
  if(!size||size>255)return {};
  std::wstring out;out.reserve(static_cast<std::size_t>(size));
  for(std::size_t i=0;i<static_cast<std::size_t>(size);++i)
    out.push_back(static_cast<wchar_t>(read_le(p,base+2*i,2)));
  if(!valid_text(out))return {};
  return out;
}
inline void stamp_put(auto& p,const Stamp& s)noexcept {
  write_le(p,56,8,s.file.volume);copy_bytes(p,64,s.file.id);
  write_le(p,104,8,s.extent);write_le(p,112,8,s.creation);
  write_le(p,120,8,s.write);write_le(p,128,8,s.change);
  write_le(p,136,4,s.attrs);write_le(p,140,4,s.links);
}
inline Stamp stamp_get(const auto& p)noexcept {
  return {{read_le(p,56,8),bytes_at<16>(p,64)},read_le(p,104,8),
    read_le(p,112,8),read_le(p,120,8),read_le(p,128,8),
    static_cast<DWORD>(read_le(p,136,4)),static_cast<DWORD>(read_le(p,140,4))};
}
inline bool valid_stamp(const Stamp& s)noexcept {
  return s.file.valid()&&s.extent==fixture_bytes&&s.creation&&s.write&&s.change&&s.links==1&&s.attrs&&
    !(s.attrs&(forbidden|FILE_ATTRIBUTE_DIRECTORY));
}
struct Admission {
  wt::Attempt attempt{};
  wt::Birth supervisor{};
  Stamp backing{};
  Identity parent{};
  Digest initial{};
  std::wstring backing_path,stage_path;
};
inline std::optional<Authority> encode(const Admission& a)noexcept {
  if(!wt::nonzero(a.attempt)||!a.supervisor.pid||!a.supervisor.creation||
     !valid_stamp(a.backing)||!a.parent.valid()||a.backing.file.volume!=a.parent.volume||
     a.backing.file.id==a.parent.id||!wt::nonzero(a.initial)||
     !valid_text(a.backing_path)||!valid_text(a.stage_path))return {};
  Authority p{};
  for(std::size_t i=0;i<authority_magic.size();++i)p[i]=std::byte(authority_magic[i]);
  write_le(p,8,4,version);write_le(p,12,4,synthetic_mode);
  write_le(p,16,4,authority_bytes);write_le(p,20,4,1); // exclusive share0, synthetic
  copy_bytes(p,24,a.attempt);write_le(p,40,4,a.supervisor.pid);write_le(p,48,8,a.supervisor.creation);
  stamp_put(p,a.backing);
  write_le(p,80,8,a.parent.volume);copy_bytes(p,88,a.parent.id);
  write_le(p,144,8,raw_cap);copy_bytes(p,152,a.initial);
  write_le(p,792,4,a.backing_path.size());write_le(p,796,4,a.stage_path.size());
  put_text(p,960,a.backing_path);put_text(p,1472,a.stage_path);
  copy_bytes(p,2016,domain("FLTZ-H10-STAGE-A-AUTHORITY-v1",std::span<const std::byte>(p).first(2016)));
  return p;
}
inline std::optional<Admission> decode(const Authority& p) {
  if(read_le(p,8,4)!=version||read_le(p,12,4)!=synthetic_mode||
     read_le(p,16,4)!=authority_bytes||read_le(p,20,4)!=1||read_le(p,144,8)!=raw_cap)return {};
  auto backing=get_text(p,960,read_le(p,792,4)),stage=get_text(p,1472,read_le(p,796,4));
  if(!backing||!stage)return {};
  Admission a{bytes_at<16>(p,24),{static_cast<DWORD>(read_le(p,40,4)),read_le(p,48,8)},
    stamp_get(p),{read_le(p,80,8),bytes_at<16>(p,88)},bytes_at<32>(p,152),
    std::move(*backing),std::move(*stage)};
  const auto canonical=encode(a);
  // Whole-packet reconstruction also validates all reserved bytes, text
  // tails, unused real-checkpoint fields and the unkeyed integrity digest.
  if(!canonical||*canonical!=p)return {};
  return a;
}
inline Digest authority_digest(const Authority& p)noexcept{return bytes_at<32>(p,2016);}
inline Digest phase_payload(std::string_view phase,const Authority& p)noexcept {
  return domain(phase,authority_digest(p));
}
inline wt::Frame hello_frame(const Admission& a,const Authority& p)noexcept {
  return wt::frame(wt::Kind::hello,a.attempt,a.supervisor,authority_digest(p));
}
inline wt::Frame ready_frame(const Admission& a,const Authority& p,wt::Birth worker)noexcept {
  return wt::frame(wt::Kind::ready,a.attempt,worker,phase_payload("FLTZ-H10-STAGE-A-READY-v1",p));
}
inline wt::Frame stop_frame(const Admission& a,const Authority& p)noexcept {
  return wt::frame(wt::Kind::stop,a.attempt,a.supervisor,phase_payload("FLTZ-H10-STAGE-A-STOP-v1",p));
}
inline Response response(const Admission& a,const Authority& p,wt::Birth worker,const Stamp& s,
                         const Digest& final,IoCounts c)noexcept {
  Response q{};
  for(std::size_t i=0;i<response_magic.size();++i)q[i]=std::byte(response_magic[i]);
  write_le(q,8,4,version);write_le(q,12,4,synthetic_mode);write_le(q,16,4,response_bytes);
  write_le(q,20,4,1); // known explicit worker backing close; not worker exit
  copy_bytes(q,24,a.attempt);write_le(q,40,4,worker.pid);write_le(q,48,8,worker.creation);
  stamp_put(q,s);write_le(q,80,8,a.parent.volume);copy_bytes(q,88,a.parent.id);
  copy_bytes(q,144,final);copy_bytes(q,176,authority_digest(p));
  write_le(q,208,4,c.write);write_le(q,212,4,c.flush);write_le(q,216,4,c.read);
  copy_bytes(q,224,domain("FLTZ-H10-STAGE-A-RESPONSE-v1",std::span<const std::byte>(q).first(224)));
  return q;
}
inline wt::Frame terminal_frame(const Admission& a,const Response& r,wt::Birth worker)noexcept {
  return wt::frame(wt::Kind::terminal,a.attempt,worker,
                   domain("FLTZ-H10-STAGE-A-TERMINAL-v1",r));
}
inline bool valid_response(const Response& r,const Admission& a,const Authority& p,
                           wt::Birth worker,const Digest& final,Stamp& preclose)noexcept {
  const auto observed=stamp_get(r);
  if(!valid_stamp(observed)||!same_file(observed,a.backing)||!wt::nonzero(final)||
     r!=response(a,p,worker,observed,final,{6,1,1}))return false;
  preclose=observed;return true;
}
inline bool zero_tail(std::span<const std::byte> x)noexcept {
  return std::ranges::all_of(x,[](std::byte b){return b==std::byte{};});
}
template<class Side>
bool page_exact(const wt::Page& p,const wt::Frame& one,const wt::Frame& two,const Side& side)noexcept {
  return std::equal(one.begin(),one.end(),p.begin())&&
    std::equal(two.begin(),two.end(),p.begin()+wt::frame_bytes)&&
    std::equal(side.begin(),side.end(),p.begin()+side_at)&&
    zero_tail(std::span<const std::byte>(p).subspan(side_at+side.size()));
}
class PageView final {
 public:
  PageView()=default;
  PageView(const PageView&)=delete;
  PageView& operator=(const PageView&)=delete;
  bool map(HANDLE h,DWORD access)noexcept {
    if(data_||(access!=FILE_MAP_READ&&access!=FILE_MAP_WRITE))return false;
    data_=MapViewOfFile(h,access,0,0,wt::section_bytes);
    MEMORY_BASIC_INFORMATION memory{};
    if(!data_||VirtualQuery(data_,&memory,sizeof(memory))!=sizeof(memory)||
       memory.BaseAddress!=data_||memory.RegionSize<wt::section_bytes||
       memory.State!=MEM_COMMIT||memory.Type!=MEM_MAPPED||
       memory.Protect!=static_cast<DWORD>(access==FILE_MAP_WRITE?PAGE_READWRITE:PAGE_READONLY))return false;
    writable_=access==FILE_MAP_WRITE;admitted_=true;return true;
  }
  wt::Page snapshot()const noexcept {
    wt::Page p{};if(admitted_)std::memcpy(p.data(),data_,p.size());return p;
  }
  wt::Frame slot(unsigned index)const noexcept {
    wt::Frame f{};
    if(admitted_&&index<2)std::memcpy(f.data(),static_cast<const std::byte*>(data_)+index*wt::frame_bytes,f.size());
    return f;
  }
  template<class Side>
  bool side(const Side& side)noexcept {
    if(!admitted_||!writable_||side.size()>authority_bytes||!zero_tail(
       std::span<const std::byte>(static_cast<const std::byte*>(data_)+side_at,wt::section_bytes-side_at)))return false;
    std::memcpy(static_cast<std::byte*>(data_)+side_at,side.data(),side.size());return true;
  }
  bool publish(unsigned index,const wt::Frame& f)noexcept {
    if(!admitted_||!writable_||index>=2||wt::nonzero(slot(index)))return false;
    std::memcpy(static_cast<std::byte*>(data_)+index*wt::frame_bytes,f.data(),f.size());return true;
  }
  bool close()noexcept {
    if(!admitted_)return false;
    admitted_=false;const auto view=std::exchange(data_,nullptr);
    return UnmapViewOfFile(view)!=FALSE;
  }
 private:
  void* data_=nullptr;
  bool writable_=false,admitted_=false;
};
inline bool section(PageView& parent,wt::Handle& child,DWORD pa,DWORD ca)noexcept {
  auto h=wt::new_section();
  if(!h.valid()||!parent.map(h.get(),pa)||wt::nonzero(parent.snapshot()))return false;
  child=wt::duplicate(h.get(),ca,true);
  return child.valid()&&h.close();
}
inline bool inherited_shape(std::span<const HANDLE> handles)noexcept {
  return handles.size()==8&&wt::distinct(handles);
}
class Attributes8 final {
 public:
  Attributes8()=default;
  Attributes8(const Attributes8&)=delete;
  Attributes8& operator=(const Attributes8&)=delete;
  ~Attributes8(){if(list_)DeleteProcThreadAttributeList(list_);}
  bool create(std::array<HANDLE,8>& handles){
    if(list_||!inherited_shape(handles)||std::ranges::any_of(handles,[](HANDLE h){return !wt::flag_exact(h,true);}))return false;
    SIZE_T size=0;SetLastError(ERROR_SUCCESS);
    if(InitializeProcThreadAttributeList(nullptr,1,0,&size)||GetLastError()!=ERROR_INSUFFICIENT_BUFFER||
       !size||size>65536)return false;
    bytes_.resize(size);
    auto* list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes_.data());
    if(!InitializeProcThreadAttributeList(list,1,0,&size))return false;
    list_=list;
    return UpdateProcThreadAttribute(list_,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles.data(),
                                    handles.size()*sizeof(HANDLE),nullptr,nullptr)!=FALSE;
  }
  LPPROC_THREAD_ATTRIBUTE_LIST get()const noexcept{return list_;}
 private:
  std::vector<std::byte> bytes_;
  LPPROC_THREAD_ATTRIBUTE_LIST list_=nullptr;
};
class HeldExecutable final {
 public:
  bool open(){
    std::array<wchar_t,1024> name{};
    const auto n=GetModuleFileNameW(nullptr,name.data(),static_cast<DWORD>(name.size()));
    if(!n||n>=name.size())return false;
    path_=fs::path(std::wstring_view(name.data(),n));
    if(!ordinary_local(path_)||path_.filename()!=L"flitzfs_h10_transfer_fixture.exe"||
       !ancestors(path_.parent_path()))return false;
    file_=wt::Handle(CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                    FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    return file_.valid()&&wt::flag_exact(file_.get(),false)&&wt::image_stamp(file_.get(),stamp_)&&
      final_path(file_.get(),path_)&&wt::hash_image(file_.get(),stamp_,digest_);
  }
  bool repeat()const noexcept {
    wt::ImageStamp stamp{};Digest now{};
    return file_.valid()&&final_path(file_.get(),path_)&&wt::image_stamp(file_.get(),stamp)&&
      wt::same_stamp(stamp_,stamp)&&wt::hash_image(file_.get(),stamp,now)&&now==digest_;
  }
  bool child_image(HANDLE process)const noexcept {
    std::array<wchar_t,1024> name{};DWORD n=static_cast<DWORD>(name.size());
    return QueryFullProcessImageNameW(process,0,name.data(),&n)&&n>0&&n<name.size()&&
      ordinal(std::wstring_view(name.data(),n),path_.native());
  }
  bool close()noexcept{return file_.close();}
  const fs::path& path()const noexcept{return path_;}
 private:
  wt::Handle file_;
  fs::path path_;
  wt::ImageStamp stamp_{};
  Digest digest_{};
};
inline bool expected_digest(bool after,Digest& result)noexcept {
  wt::Sha256 sha;if(!sha.start())return false;
  std::array<unsigned char,io_bytes> data{};
  for(std::uint64_t offset=0;offset<fixture_bytes;){
    const auto n=static_cast<std::size_t>((std::min)(fixture_bytes-offset,std::uint64_t(data.size())));
    for(std::size_t i=0;i<n;++i)data[i]=expected_byte(offset+i,after);
    if(!sha.add(std::span<unsigned char>(data).first(n)))return false;
    offset+=n;
  }
  return sha.finish(result);
}
inline std::optional<std::wstring> environment(const wchar_t* name) {
  std::array<wchar_t,256> value{};
  const auto n=GetEnvironmentVariableW(name,value.data(),static_cast<DWORD>(value.size()));
  if(!n||n>=value.size())return {};
  return std::wstring(value.data(),n);
}
inline std::wstring hex_attempt(const wt::Attempt& attempt) {
  constexpr std::wstring_view hex=L"0123456789abcdef";
  std::wstring s;
  for(auto b:attempt){const auto v=std::to_integer<unsigned>(b);s+=hex[v>>4U];s+=hex[v&15U];}
  return s;
}
inline bool absent(const fs::path& p)noexcept {
  SetLastError(ERROR_SUCCESS);
  return GetFileAttributesW(p.c_str())==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND;
}
} // namespace flitzfs::detail::h10_a
