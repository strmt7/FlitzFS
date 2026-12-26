#pragma once
// Private H10 C4e nonprovider hosted native anchor custody. Only newly
// authored copyrightable original expression owned by Efstratios Mitridis
// is designated under LICENSES/Flitz-Noncommercial-1.0.txt. Existing and
// derived C4/C4d material, standard algorithms/interfaces, dependencies,
// third-party rights and historical grants remain unaffected.
//
// No owner path/credentials, profile load, ACL repair, driver, provider,
// mount, actual backing data, writable restart or physical/rollback claim.
#include "h10_c4e_anchor_model.hpp"
#include "h10_c4d_native_protected_witness.hpp"
#include <aclapi.h>
#include <cstddef>
#include <cstring>
#include <memory>
#include <type_traits>
#include <utility>

namespace flitzfs::detail::h10_c4e {
namespace c=c4;namespace d=c4d;namespace e=c4e;namespace v=h10_c4d;
namespace a=h10_a;namespace n=h10_c4b;namespace w=worker_transport;namespace fs=std::filesystem;
using Deadline=v::Deadline;
static_assert(sizeof(wchar_t)==sizeof(char16_t)&&sizeof(DWORD)==4&&sizeof(WORD)==2);
static_assert(sizeof(SECURITY_DESCRIPTOR_RELATIVE)==20&&sizeof(ACL)==8&&offsetof(ACCESS_ALLOWED_ACE,SidStart)==8);
constexpr std::size_t sd_cap=4096,relative_header=20,sid_cap=SECURITY_MAX_SID_SIZE;
enum class ObjectRole { file,directory };
constexpr DWORD access_mask(ObjectRole role)noexcept{
  return FILE_GENERIC_READ|FILE_GENERIC_WRITE|(role==ObjectRole::directory?FILE_TRAVERSE:0U);
}
constexpr bool role_valid(ObjectRole role)noexcept{return role==ObjectRole::file||role==ObjectRole::directory;}
static_assert((access_mask(ObjectRole::file)&(DELETE|WRITE_DAC|WRITE_OWNER|FILE_EXECUTE))==0);
static_assert((access_mask(ObjectRole::directory)&(DELETE|WRITE_DAC|WRITE_OWNER))==0);

// Current primary SID only, queried with the same bounded admission as C4d.
// Raw SID never leaves the private object except as native security-descriptor
// argument or exact bounded equality comparison. No token impersonation,
// account lookup, privilege adjustment, SACL or profile API.
class PrimarySid final {
 public:
  PrimarySid()=default;PrimarySid(const PrimarySid&)=delete;PrimarySid& operator=(const PrimarySid&)=delete;
  bool query(const c::Digest& expected,const Deadline& limit)noexcept{
    if(entered_)return false;entered_=true;
    if(!c::nonzero(expected)||!limit.live())return false;
    HANDLE thread=nullptr;SetLastError(ERROR_SUCCESS);
    if(OpenThreadToken(GetCurrentThread(),TOKEN_QUERY,TRUE,&thread)){
      a::ExplicitHandle unexpected;if(unexpected.take(thread))(void)unexpected.close();return false;
    }
    if(GetLastError()!=ERROR_NO_TOKEN)return false;
    a::ExplicitHandle token;HANDLE raw=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw)||!token.take(raw)||
       !w::flag_exact(token.get(),false))return false;
    TOKEN_TYPE type{};DWORD type_extent=0;
    const bool primary=GetTokenInformation(token.get(),TokenType,&type,static_cast<DWORD>(sizeof(type)),&type_extent)&&
        type_extent==sizeof(type)&&type==TokenPrimary;
    DWORD extent=0;SetLastError(ERROR_SUCCESS);
    const bool sized=primary&&GetTokenInformation(token.get(),TokenUser,nullptr,0,&extent)==FALSE&&
        GetLastError()==ERROR_INSUFFICIENT_BUFFER&&extent>=sizeof(TOKEN_USER)&&extent<=sd_cap;
    alignas(TOKEN_USER) v::Scratch<std::array<unsigned char,sd_cap>> storage;
    bool verified=false;
    if(sized&&limit.live()){
      DWORD actual=0;
      if(GetTokenInformation(token.get(),TokenUser,storage.value.data(),extent,&actual)&&
         actual>=sizeof(TOKEN_USER)&&actual<=extent){
        TOKEN_USER user{};std::memcpy(&user,storage.value.data(),sizeof(user));
        const auto base=reinterpret_cast<std::uintptr_t>(storage.value.data());
        const auto sid=reinterpret_cast<std::uintptr_t>(user.User.Sid);
        if(sid>=base&&sid-base>=sizeof(TOKEN_USER)&&sid-base<=actual&&
           sid%alignof(DWORD)==0&&actual-(sid-base)>=8){
          const auto offset=static_cast<std::size_t>(sid-base);
          const auto sub=storage.value[offset+1];
          const auto length=8U+4U*static_cast<unsigned>(sub);
          if(sub<=SID_MAX_SUB_AUTHORITIES&&length<=actual-offset&&length<=sid_cap&&
             IsValidSid(user.User.Sid)&&GetLengthSid(user.User.Sid)==length){
            const auto body=std::span<const unsigned char>(storage.value).subspan(offset,length);
            if(v::owner_scope_sid(body)==expected){
              std::copy(body.begin(),body.end(),sid_.value.begin());length_=length;
              verified=true;
            }
          }
        }
        SecureZeroMemory(&user,sizeof(user));
      }
    }
    if(!token.close()||!limit.live()||!verified)return false;
    scope_=expected;known_=true;return true;
  }
  std::span<const unsigned char> bytes()const noexcept{
    return known_?std::span<const unsigned char>(sid_.value).first(length_):std::span<const unsigned char>{};
  }
  PSID pointer()noexcept{return known_?sid_.value.data():nullptr;}
  const c::Digest& scope()const noexcept{return scope_;}
  bool known()const noexcept{return known_;}
 private:
  alignas(DWORD) v::Scratch<std::array<unsigned char,sid_cap>> sid_;
  std::uint32_t length_=0;c::Digest scope_{};bool entered_=false,known_=false;
};
// A supplied creation-time descriptor, not post-hoc ACL editing. The sole
// exact non-inherited ACE names the current primary user; the returned
// file/directory handle still requires its independently observed DACL.
class CreationDescriptor final {
 public:
  CreationDescriptor()=default;CreationDescriptor(const CreationDescriptor&)=delete;
  CreationDescriptor& operator=(const CreationDescriptor&)=delete;
  bool initialize(PrimarySid& sid,ObjectRole role)noexcept{
    if(entered_)return false;entered_=true;
    if(!role_valid(role)||!sid.known()||sid.bytes().size()>sid_cap||
       sid.bytes().size()<8||!sid.pointer())return false;
    const auto extent=sizeof(ACL)+offsetof(ACCESS_ALLOWED_ACE,SidStart)+sid.bytes().size();
    auto acl=reinterpret_cast<PACL>(acl_.value.data());
    if(extent>acl_.value.size()||!InitializeSecurityDescriptor(&descriptor_,SECURITY_DESCRIPTOR_REVISION)||
       !SetSecurityDescriptorOwner(&descriptor_,sid.pointer(),FALSE)||
       !InitializeAcl(acl,static_cast<DWORD>(extent),ACL_REVISION)||
       !AddAccessAllowedAceEx(acl,ACL_REVISION,0,access_mask(role),sid.pointer())||
       !SetSecurityDescriptorDacl(&descriptor_,TRUE,acl,FALSE)||
       !SetSecurityDescriptorControl(&descriptor_,SE_DACL_PROTECTED,SE_DACL_PROTECTED)||
       !IsValidSecurityDescriptor(&descriptor_))return false;
    attributes_={static_cast<DWORD>(sizeof(SECURITY_ATTRIBUTES)),&descriptor_,FALSE};
    known_=true;return true;
  }
  SECURITY_ATTRIBUTES* attributes()noexcept{return known_?&attributes_:nullptr;}
 private:
  alignas(DWORD) v::Scratch<std::array<unsigned char,sizeof(ACL)+offsetof(ACCESS_ALLOWED_ACE,SidStart)+sid_cap>> acl_;
  SECURITY_DESCRIPTOR descriptor_{};SECURITY_ATTRIBUTES attributes_{};
  bool entered_=false,known_=false;
};

constexpr bool within(std::size_t offset,std::size_t count,std::size_t extent)noexcept{
  return offset<=extent&&count<=extent-offset;
}
inline std::uint32_t little(std::span<const unsigned char> raw,std::size_t offset,std::size_t width)noexcept{
  if(!within(offset,width,raw.size())||!width||width>4)return 0;
  std::uint32_t value=0;
  for(std::size_t i=0;i<width;++i)value|=static_cast<std::uint32_t>(raw[offset+i])<<(8*i);
  return value;
}
inline std::optional<std::size_t> sid_extent(std::span<const unsigned char> raw,std::size_t pos)noexcept{
  if(pos%alignof(DWORD)||!within(pos,8,raw.size())||raw[pos]!=SID_REVISION||raw[pos+1]>SID_MAX_SUB_AUTHORITIES)return {};
  const auto size=8U+4U*static_cast<std::size_t>(raw[pos+1]);
  return size<=sid_cap&&within(pos,size,raw.size())?std::optional<std::size_t>{size}:std::nullopt;
}
struct Geometry {std::size_t owner=0,owner_bytes=0,acl=0,acl_bytes=0,ace=0,ace_bytes=0,sid=0,sid_bytes=0;};
// Before calling native descriptor/ACL validators on a returned local
// allocation, establish every offset and extent in the selected self-
// relative profile. Nonzero group/SACL offsets are outside this exact
// OWNER|DACL query projection. Fail closed without traversing those roles.
inline std::optional<Geometry> security_geometry(std::span<const unsigned char> raw,
    std::span<const unsigned char> primary,ObjectRole role)noexcept{
  if(!role_valid(role)||raw.size()<relative_header||raw.size()>sd_cap||
     raw[0]!=SECURITY_DESCRIPTOR_REVISION||raw[1]||primary.size()<8||primary.size()>sid_cap)return {};
  const auto control=little(raw,2,2);
  constexpr DWORD required=SE_SELF_RELATIVE|SE_DACL_PRESENT|SE_DACL_PROTECTED;
  constexpr DWORD denied=SE_DACL_DEFAULTED|SE_OWNER_DEFAULTED|SE_SACL_PRESENT;
  if((control&required)!=required||(control&denied)||little(raw,8,4)||little(raw,12,4))return {};
  Geometry g{};g.owner=little(raw,4,4);g.acl=little(raw,16,4);
  if(g.owner<relative_header||g.acl<relative_header||g.acl%alignof(DWORD)||
     !within(g.acl,sizeof(ACL),raw.size()))return {};
  const auto owner_bytes=sid_extent(raw,g.owner);
  if(!owner_bytes||*owner_bytes!=primary.size())return {};
  g.owner_bytes=*owner_bytes;
  if(!std::equal(primary.begin(),primary.end(),raw.begin()+static_cast<std::ptrdiff_t>(g.owner)))return {};
  if(raw[g.acl]!=ACL_REVISION||raw[g.acl+1]||little(raw,g.acl+4,2)!=1||little(raw,g.acl+6,2))return {};
  g.acl_bytes=little(raw,g.acl+2,2);
  if(g.acl_bytes<sizeof(ACL)+offsetof(ACCESS_ALLOWED_ACE,SidStart)+8||
     g.acl_bytes%alignof(DWORD)||!within(g.acl,g.acl_bytes,raw.size()))return {};
  if(!(g.owner+g.owner_bytes<=g.acl||g.acl+g.acl_bytes<=g.owner))return {};
  g.ace=g.acl+sizeof(ACL);g.sid=g.ace+offsetof(ACCESS_ALLOWED_ACE,SidStart);
  if(raw[g.ace]!=ACCESS_ALLOWED_ACE_TYPE||raw[g.ace+1]||little(raw,g.ace+4,4)!=access_mask(role))return {};
  g.ace_bytes=little(raw,g.ace+2,2);
  if(g.ace_bytes!=offsetof(ACCESS_ALLOWED_ACE,SidStart)+primary.size()||
     g.ace_bytes>g.acl_bytes-sizeof(ACL))return {};
  const auto ace_sid=sid_extent(raw,g.sid);
  if(!ace_sid||*ace_sid!=primary.size()||
     !std::equal(primary.begin(),primary.end(),raw.begin()+static_cast<std::ptrdiff_t>(g.sid)))return {};
  g.sid_bytes=*ace_sid;
  return g;
}

struct SecurityCounts {std::uint32_t owners=0,descriptors=0,known_frees=0;};
// A one-owner context. All methods require explicit live deadline; unknown
// context/descriptor/free is sticky, no second query or successor. It does
// not establish the availability of the user's DPAPI profile/master key.
class PrivateContext final {
 public:
  bool initialize(const c::Digest& expected,const Deadline& limit)noexcept{
    if(entered_)return fail();entered_=true;
    if(!sid_.query(expected,limit))return fail();
    expected_=expected;return repeat_owner(limit);
  }
  bool repeat_owner(const Deadline& limit)noexcept{
    if(unknown_||!sid_.known()||!limit.live()||counts_.owners>=2048)return fail();
    ++counts_.owners;
    const auto current=v::current_owner(limit);
    return current&&*current==expected_&&limit.live()?true:fail();
  }
  bool creation(CreationDescriptor& result,ObjectRole role,const Deadline& limit)noexcept{
    if(!repeat_owner(limit)||!result.initialize(sid_,role)||!limit.live())return fail();
    return true;
  }
  bool verify(HANDLE held,ObjectRole role,const Deadline& limit)noexcept{
    return observe_descriptor(held,role,false,limit);
  }
  // Dedicated empty directory negative, created atomically with the
  // narrower owner-only FILE mask (missing traversal). Corroborate that
  // exact real alternate mask and reject the directory profile from the
  // same returned descriptor. No generic fallback or later context action.
  bool wrong_directory_mask(HANDLE held,const Deadline& limit)noexcept{
    if(!observe_descriptor(held,ObjectRole::file,true,limit))return false;
    unknown_=true;return true;
  }
  const c::Digest& scope()const noexcept{return expected_;}
  SecurityCounts counts()const noexcept{return counts_;}
 private:
  bool observe_descriptor(HANDLE held,ObjectRole role,bool deliberate_wrong,const Deadline& limit)noexcept{
    if(!held||!role_valid(role)||counts_.descriptors>=1024||!repeat_owner(limit)||
       (deliberate_wrong&&role!=ObjectRole::file))return fail();
    PSID observed_owner=nullptr;PACL dacl=nullptr;PSECURITY_DESCRIPTOR descriptor=nullptr;
    ++counts_.descriptors;
    const auto result=GetSecurityInfo(held,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
        &observed_owner,nullptr,&dacl,nullptr,&descriptor);
    // Only the API's actual known allocation is accepted. An unexpected
    // return or unbounded allocation remains unknown; no speculative free.
    if(result!=ERROR_SUCCESS||!descriptor)return fail();
    const auto extent=LocalSize(descriptor);
    if(extent<relative_header||extent>sd_cap)return fail();
    auto raw=std::span<unsigned char>(static_cast<unsigned char*>(descriptor),extent);
    const auto geometry=security_geometry(raw,sid_.bytes(),role);
    bool exact=false;
    if(geometry&&observed_owner==raw.data()+geometry->owner&&dacl==reinterpret_cast<const ACL*>(raw.data()+geometry->acl)&&
       IsValidSecurityDescriptor(descriptor)){
      SECURITY_DESCRIPTOR_CONTROL control{};DWORD revision=0;BOOL owner_defaulted=TRUE,dacl_defaulted=TRUE,present=FALSE;
      PSID checked_owner=nullptr;PACL checked_acl=nullptr;ACL_SIZE_INFORMATION info{};void* ace=nullptr;
      const auto length=static_cast<std::size_t>(GetSecurityDescriptorLength(descriptor));
      exact=length>=relative_header&&length<=extent&&within(geometry->owner,geometry->owner_bytes,length)&&
          within(geometry->acl,geometry->acl_bytes,length)&&
          GetSecurityDescriptorControl(descriptor,&control,&revision)&&revision==SECURITY_DESCRIPTOR_REVISION&&
          control==little(raw,2,2)&&GetSecurityDescriptorOwner(descriptor,&checked_owner,&owner_defaulted)&&
          !owner_defaulted&&checked_owner==observed_owner&&GetSecurityDescriptorDacl(descriptor,&present,&checked_acl,&dacl_defaulted)&&
          present&&!dacl_defaulted&&checked_acl==dacl&&IsValidAcl(dacl)&&
          GetAclInformation(dacl,&info,static_cast<DWORD>(sizeof(info)),AclSizeInformation)&&info.AceCount==1&&
          info.AclBytesInUse==sizeof(ACL)+geometry->ace_bytes&&info.AclBytesInUse<=geometry->acl_bytes&&
          info.AclBytesFree==geometry->acl_bytes-info.AclBytesInUse&&
          GetAce(dacl,0,&ace)&&ace==raw.data()+geometry->ace&&
          IsValidSid(observed_owner)&&GetLengthSid(observed_owner)==geometry->owner_bytes&&EqualSid(observed_owner,sid_.pointer());
      if(exact){
        auto* ace_sid=raw.data()+geometry->sid;
        exact=IsValidSid(ace_sid)&&GetLengthSid(ace_sid)==geometry->sid_bytes&&EqualSid(ace_sid,sid_.pointer());
      }
    }
    if(exact&&deliberate_wrong)
      exact=!security_geometry(raw,sid_.bytes(),ObjectRole::directory).has_value();
    // Same allocation known bounded even if profile is not the selected
    // one. No raw SD or SID output. Free exactly once before reporting.
    SecureZeroMemory(descriptor,extent);
    if(LocalFree(descriptor)!=nullptr)return fail();
    ++counts_.known_frees;
    return exact&&repeat_owner(limit)?true:fail();
  }
  bool fail()noexcept{unknown_=true;return false;}
  PrimarySid sid_;c::Digest expected_{};SecurityCounts counts_{};bool entered_=false,unknown_=false;
};

inline std::optional<e::Path> selected_path(const fs::path& path)noexcept{
  const auto& text=path.native();
  if(text.empty()||text.size()>e::path_units)return {};
  e::Path result{};result.length=static_cast<std::uint16_t>(text.size());
  for(std::size_t i=0;i<text.size();++i)result.units[i]=static_cast<char16_t>(text[i]);
  return e::path_admitted(result)?std::optional<e::Path>{result}:std::nullopt;
}
inline bool ordinary_selected(const fs::path& path){
  return selected_path(path).has_value()&&a::ordinary_local(path);
}
inline bool ordinary_directory(const fs::path& path){
  const auto& value=path.native();
  const bool root=value.size()==3&&value[0]>=L'A'&&value[0]<=L'Z'&&value[1]==L':'&&value[2]==L'\\';
  return (root||selected_path(path).has_value())&&a::ordinary_local(path);
}
inline bool exact_final(HANDLE h,const fs::path& expected)noexcept{
  std::array<wchar_t,1024> text{};
  const auto length=GetFinalPathNameByHandleW(h,text.data(),static_cast<DWORD>(text.size()),
      FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
  constexpr std::wstring_view prefix=L"\\\\?\\";
  return length>prefix.size()&&length<text.size()&&std::wstring_view(text.data(),prefix.size())==prefix&&
      std::wstring_view(text.data()+prefix.size(),length-prefix.size())==expected.native();
}
inline bool native_disjoint(std::wstring_view first,std::wstring_view second)noexcept{
  if(first.empty()||second.empty()||first.size()>e::path_units||second.size()>e::path_units)return false;
  if(first.size()>second.size())std::swap(first,second);
  const auto size=static_cast<int>(first.size());
  const auto compared=CompareStringOrdinal(first.data(),size,second.data(),size,TRUE);
  if(compared==CSTR_LESS_THAN||compared==CSTR_GREATER_THAN)return true;
  if(compared!=CSTR_EQUAL)return false;
  return first.size()!=second.size()&&first.back()!=L'\\'&&second[first.size()]!=L'\\';
}
inline bool paths_disjoint(const std::array<fs::path,4>& selected){
  e::Paths values{};
  for(std::size_t i=0;i<values.size();++i){
    const auto value=selected_path(selected[i]);if(!value)return false;
    values[i]=*value;
  }
  if(!e::paths_admitted(values))return false;
  const auto& carrier=selected[0];const auto& journal=selected[1];const auto& external=selected[2];const auto& anchor=selected[3];
  const auto cp=carrier.parent_path(),ap=anchor.parent_path();
  const bool disjoint=native_disjoint(carrier.native(),journal.native())&&native_disjoint(carrier.native(),external.native())&&
      native_disjoint(carrier.native(),anchor.native())&&native_disjoint(external.native(),cp.native())&&
      native_disjoint(external.native(),journal.native())&&native_disjoint(ap.native(),cp.native())&&
      native_disjoint(ap.native(),journal.native())&&native_disjoint(ap.native(),external.native());
  if(!disjoint)return false;
  for(const auto& path:selected)if(!a::ordinary_local(path))return false;
  return true;
}

// New private directories are created with the explicit descriptor, then
// held without delete sharing and independently checked before any child or
// content. Existing higher ancestors are read-only metadata custody, not ACL
// changes or claims about a previously existing object's permissions.
class Directory final {
 public:
  bool open(const fs::path& path,bool create,PrivateContext* context,const Deadline& limit){
    if(entered_)return fail();entered_=true;
    if(!ordinary_directory(path)||!limit.live()||(create&&!context))return fail();
    path_=path;private_=context!=nullptr;
    if(context){scope_=context->scope();if(!c::nonzero(scope_)||!context->repeat_owner(limit))return fail();}
    CreationDescriptor descriptor;
    if(create&&(!ordinary_selected(path)||!context->creation(descriptor,ObjectRole::directory,limit)||
       !CreateDirectoryW(path.c_str(),descriptor.attributes())||!limit.live()))return fail();
    const DWORD access=FILE_READ_ATTRIBUTES|SYNCHRONIZE|(private_?READ_CONTROL:0U);
    if(!owner_.take(CreateFileW(path.c_str(),access,n::directory_share,nullptr,OPEN_EXISTING,
        n::directory_flags,nullptr))||!w::flag_exact(owner_.get(),false)||
       !observe(stamp_)||!repeat(context,limit))return fail();
    return true;
  }
  bool repeat(PrivateContext* context,const Deadline& limit)noexcept{
    n::DirectoryStamp before{},after{};
    if(!owner_.owned()||!limit.live()||private_!=(context!=nullptr)||
       !observe(before)||before!=stamp_)return fail();
    if(context&&(context->scope()!=scope_||!context->verify(owner_.get(),ObjectRole::directory,limit)))return fail();
    if(!observe(after)||after!=before||!limit.live())return fail();
    return true;
  }
  bool close(PrivateContext* context,const Deadline& limit)noexcept{
    if(!repeat(context,limit))return false;return owner_.close();
  }
  const n::DirectoryStamp& stamp()const noexcept{return stamp_;}
 private:
  bool observe(n::DirectoryStamp& result)const noexcept{
    FILE_ATTRIBUTE_TAG_INFO tag{};FILE_BASIC_INFO basic{};FILE_STANDARD_INFO standard{};a::Identity id{};
    const auto h=owner_.get();
    if(!h||GetFileType(h)!=FILE_TYPE_DISK||!exact_final(h,path_)||
       !GetFileInformationByHandleEx(h,FileAttributeTagInfo,&tag,static_cast<DWORD>(sizeof(tag)))||
       !(tag.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(tag.FileAttributes&(c::forbidden_attributes&~FILE_ATTRIBUTE_DIRECTORY))||
       !GetFileInformationByHandleEx(h,FileBasicInfo,&basic,static_cast<DWORD>(sizeof(basic)))||
       basic.CreationTime.QuadPart<=0||basic.FileAttributes!=tag.FileAttributes||
       !GetFileInformationByHandleEx(h,FileStandardInfo,&standard,static_cast<DWORD>(sizeof(standard)))||
       !standard.Directory||standard.DeletePending||!a::identity(h,id))return false;
    result={n::convert(id),static_cast<std::uint64_t>(basic.CreationTime.QuadPart),tag.FileAttributes};return true;
  }
  bool fail()noexcept{owner_.unknown();return false;}
  a::ExplicitHandle owner_;fs::path path_;n::DirectoryStamp stamp_{};
  c::Digest scope_{};bool entered_=false,private_=false;
};
class HeldAncestors final {
 public:
  bool open(const fs::path& parent,const Deadline& limit){
    if(entered_)return fail();entered_=true;
    if(!ordinary_selected(parent)||!limit.live())return fail();
    auto current=parent.root_path();
    if(!one(current,limit))return fail();
    for(const auto& item:parent.relative_path()){current/=item;if(!one(current,limit))return fail();}
    complete_=current==parent;
    return repeat(limit);
  }
  bool repeat(const Deadline& limit)noexcept{
    if(!complete_||closing_||!count_||!limit.live())return fail();
    for(std::size_t i=0;i<count_;++i)if(!owners_[i].repeat(nullptr,limit))return fail();
    return true;
  }
  bool contains(const c::Identity& id)const noexcept{
    if(!complete_||closing_)return true;
    for(std::size_t i=0;i<count_;++i)if(owners_[i].stamp().id==id)return true;
    return false;
  }
  bool close(const Deadline& limit)noexcept{
    if(!repeat(limit))return false;closing_=true;
    for(std::size_t count=count_;count;--count)if(!owners_[count-1].close(nullptr,limit))return fail();
    return true;
  }
  const n::DirectoryStamp* parent()const noexcept{
    return complete_&&!closing_&&count_?&owners_[count_-1].stamp():nullptr;
  }
 private:
  bool one(const fs::path& path,const Deadline& limit){
    if(count_==owners_.size()||!owners_[count_].open(path,false,nullptr,limit))return false;
    const auto id=owners_[count_].stamp().id;
    for(std::size_t i=0;i<count_;++i)if(owners_[i].stamp().id==id)return false;
    ++count_;return true;
  }
  bool fail()noexcept{complete_=false;return false;}
  std::array<Directory,33> owners_{};
  std::size_t count_=0;bool entered_=false,complete_=false,closing_=false;
};

// CREATE_NEW share0 with exact owner-only descriptor, or read-only
// OPEN_EXISTING share0. Zero-byte dummy has no callable data operations.
// PrivateContext and ancestry must independently remain live in caller.
template<std::size_t N> class File final {
  static_assert(N==0||N==sizeof(c::RecordBytes)||N==e::protected_bytes);
 public:
  using Body=std::array<c::Byte,N>;
  bool open(const fs::path& path,bool create,PrivateContext& context,const Deadline& limit){
    if(entered_)return fail();entered_=true;
    if(!ordinary_selected(path)||!limit.live()||!context.repeat_owner(limit))return fail();
    path_=path;created_=create;scope_=context.scope();
    CreationDescriptor descriptor;
    if(create&&!context.creation(descriptor,ObjectRole::file,limit))return fail();
    const DWORD access=N==0?(FILE_READ_ATTRIBUTES|READ_CONTROL|SYNCHRONIZE):
        (create?(GENERIC_READ|GENERIC_WRITE):GENERIC_READ);
    if(!owner_.take(CreateFileW(path.c_str(),access,0,create?descriptor.attributes():nullptr,
        create?CREATE_NEW:OPEN_EXISTING,n::regular_flags,nullptr))||
       !w::flag_exact(owner_.get(),false)||!observe(stamp_)||stamp_.extent!=(create?0:N)||
       !repeat(context,limit))return fail();
    return true;
  }
  bool repeat(PrivateContext& context,const Deadline& limit)noexcept{
    a::Stamp before{},after{};
    if(!owner_.owned()||pending_||!limit.live()||context.scope()!=scope_||!observe(before)||
       before!=stamp_||!context.verify(owner_.get(),ObjectRole::file,limit)||
       !observe(after)||after!=before||!limit.live())return fail();
    return true;
  }
  bool repeat_identity(PrivateContext& context,const Deadline& limit)noexcept{
    a::Stamp before{},after{};
    if(!owner_.owned()||pending_||!limit.live()||context.scope()!=scope_||!observe(before)||
       before.file!=stamp_.file||before.creation!=stamp_.creation||before.attrs!=stamp_.attrs||
       before.links!=stamp_.links||before.extent!=(created_&&counts_.writes?N:stamp_.extent)||
       !context.verify(owner_.get(),ObjectRole::file,limit)||!observe(after)||after!=before||
       !limit.live())return fail();
    return true;
  }
  bool read(Body& out,PrivateContext& context,const Deadline& limit)noexcept requires (N!=0){
    if(stamp_.extent!=N||counts_.reads||!repeat(context,limit))return fail();
    Body result{};
    if(!operation(false,result,limit)||!repeat(context,limit))return fail();
    out=result;return true;
  }
  template<class Authority> requires (N!=0&&std::is_nothrow_invocable_r_v<bool,Authority&>)
  bool publish(const Body& body,PrivateContext& context,const Deadline& limit,Authority authority)noexcept{
    if(!created_||counts_.writes||counts_.flushes||stamp_.extent||
       !repeat(context,limit)||!authority())return fail();
    const auto old=stamp_;auto copy=body;
    if(!operation(true,copy,limit)||!repeat_identity(context,limit)||!authority())return fail();
    ++counts_.flushes;
    if(!owner_.owned()||pending_||!limit.live()||!FlushFileBuffers(owner_.get())||
       !repeat_identity(context,limit)||!authority())return fail();
    a::Stamp next{};
    if(!observe(next)||next.file!=old.file||next.creation!=old.creation||next.attrs!=old.attrs||
       next.links!=old.links||next.extent!=N)return fail();
    stamp_=next;
    Body repeated{};
    return authority()&&read(repeated,context,limit)&&repeated==body&&authority()&&repeat(context,limit)?true:fail();
  }
  bool share_refused(PrivateContext& context,const Deadline& limit)noexcept requires (N!=0){
    if(conflict_probed_||!repeat(context,limit))return fail();conflict_probed_=true;
    SetLastError(ERROR_SUCCESS);
    const auto h=CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_SHARING_VIOLATION&&repeat(context,limit)?true:fail();
    a::ExplicitHandle unexpected;if(unexpected.take(h))(void)unexpected.close();return fail();
  }
  bool close(PrivateContext& context,const Deadline& limit)noexcept{
    if(!repeat(context,limit))return false;return owner_.close();
  }
  const a::Stamp& stamp()const noexcept{return stamp_;}
  n::NativeCounts counts()const noexcept{return counts_;}
 private:
  struct Cell {OVERLAPPED operation{};Body body{};a::ExplicitHandle event;};
  bool observe(a::Stamp& now)const noexcept{
    return owner_.owned()&&exact_final(owner_.get(),path_)&&a::ordinary_stamp(owner_.get(),path_,now)&&
        now.attrs&&!(now.attrs&c::forbidden_attributes)&&now.links==1&&(now.extent==0||now.extent==N);
  }
  bool operation(bool write,Body& body,const Deadline& limit)noexcept requires (N!=0){
    if(!owner_.owned()||pending_||!limit.live()||(write&&!created_))return fail();
    auto cell=std::unique_ptr<Cell>(new(std::nothrow) Cell);
    if(!cell)return fail();
    if(!cell->event.take(CreateEventW(nullptr,TRUE,FALSE,nullptr)))return fail();
    if(!w::flag_exact(cell->event.get(),false)){(void)cell.release();return fail();}
    cell->operation.hEvent=cell->event.get();if(write)cell->body=body;
    pending_=true;if(write)++counts_.writes;else ++counts_.reads;
    constexpr auto wanted=static_cast<DWORD>(N);
    const auto ok=write?WriteFile(owner_.get(),cell->body.data(),wanted,nullptr,&cell->operation):
                        ReadFile(owner_.get(),cell->body.data(),wanted,nullptr,&cell->operation);
    const auto first=ok?ERROR_SUCCESS:GetLastError();DWORD complete=0;const auto left=limit.left();
    if((!ok&&first!=ERROR_IO_PENDING)||!left||
        !GetOverlappedResultEx(owner_.get(),&cell->operation,&complete,left,FALSE)||complete!=wanted){
      (void)cell.release();return fail();
    }
    pending_=false;
    if(!cell->event.close()){(void)cell.release();return fail();}
    ++counts_.event_closes;
    if(!limit.live())return fail();
    if(!write)body=cell->body;
    return true;
  }
  bool fail()noexcept{owner_.unknown();return false;}
  a::ExplicitHandle owner_;fs::path path_;a::Stamp stamp_{};n::NativeCounts counts_{};
  c::Digest scope_{};bool entered_=false,created_=false,pending_=false,conflict_probed_=false;
};

enum class CryptoStatus { accepted,refused,carrier_refused,unknown };
struct CryptoCounts {std::uint32_t protect=0,unprotect=0,known_frees=0;};
// Distinct C4e immutable anchor domain/outer format. Caller has already
// separately established exact held anchor file+parent/current owner and
// private DACL. No fallback, profile change, key export, or extra native
// operation on any unconfirmed returned data.
class AnchorProtection final {
 public:
  bool protect(const e::AnchorBytes& exact,const e::Expected& expected,PrivateContext& context,
      e::Protected& result,const Deadline& limit)noexcept{
    if(unknown_||open_entered_||counts_.protect||expected.holder.owner_scope!=context.scope()||
       !e::decode_bound(exact,expected)||!context.repeat_owner(limit))return fail();
    const auto ent=e::entropy(expected.holder);if(!c::nonzero(ent)||!limit.live())return fail();
    v::Scratch<e::AnchorBytes> plaintext;plaintext.value=exact;
    v::Scratch<c::Digest> salt;salt.value=ent;
    DATA_BLOB input{static_cast<DWORD>(plaintext.value.size()),plaintext.value.data()};
    DATA_BLOB optional{static_cast<DWORD>(salt.value.size()),salt.value.data()};
    v::LocalOutput output;++counts_.protect;
    if(!CryptProtectData(&input,nullptr,&optional,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,output.target()))return fail();
    const auto bytes=output.span();if(!bytes)return fail();
    const auto outer=e::outer(*bytes);
    if(!output.close())return fail();++counts_.known_frees;
    if(!outer||!context.repeat_owner(limit))return fail();
    sealed_.value=*outer;bound_=expected;result=sealed_.value;return true;
  }
  CryptoStatus open(const e::Protected& protected_anchor,const e::Expected& expected,
      PrivateContext& context,e::Anchor& value,const Deadline& limit)noexcept{
    return open_once(protected_anchor,expected,context,value,nullptr,nullptr,limit);
  }
  // The closed fixture negative must not confuse a DPAPI/profile failure
  // with the intended selected-carrier mismatch. A single native result
  // must be the exact known canonical anchor under the correct independent
  // locator/holder and fail only under the deliberately different carrier.
  CryptoStatus wrong_carrier_control(const e::Protected& protected_anchor,const e::Expected& wrong,
      const e::Expected& correct,const c::Digest& exact_anchor_hash,
      PrivateContext& context,const Deadline& limit)noexcept{
    if(wrong.holder!=correct.holder||wrong.locator!=correct.locator||wrong.carrier==correct.carrier||
       !e::expected_admitted(wrong)||!e::expected_admitted(correct)||!c::nonzero(exact_anchor_hash))return bad();
    e::Anchor unused{};
    return open_once(protected_anchor,wrong,context,unused,&correct,&exact_anchor_hash,limit);
  }
  CryptoCounts counts()const noexcept{return counts_;}
 private:
  CryptoStatus open_once(const e::Protected& protected_anchor,const e::Expected& expected,
      PrivateContext& context,e::Anchor& value,const e::Expected* positive_control,
      const c::Digest* positive_hash,const Deadline& limit)noexcept{
    if(unknown_||open_entered_)return bad();
    open_entered_=true;
    if(counts_.protect&&(expected!=bound_||protected_anchor!=sealed_.value))return bad();
    const auto extent=e::outer_extent(protected_anchor);
    if(!extent||!e::expected_admitted(expected))return CryptoStatus::refused;
    if(expected.holder.owner_scope!=context.scope()||!context.repeat_owner(limit))return bad();
    const auto ent=e::entropy(expected.holder);
    if(!c::nonzero(ent)||!limit.live())return bad();
    v::Scratch<std::array<c::Byte,e::cipher_cap>> cipher;
    std::copy_n(protected_anchor.begin()+e::outer_header,*extent,cipher.value.begin());
    v::Scratch<c::Digest> salt;salt.value=ent;
    DATA_BLOB input{static_cast<DWORD>(*extent),cipher.value.data()};
    DATA_BLOB optional{static_cast<DWORD>(salt.value.size()),salt.value.data()};
    v::LocalOutput output;++counts_.unprotect;
    if(!CryptUnprotectData(&input,nullptr,&optional,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,output.target())){
      if(!output.empty()||!context.repeat_owner(limit))return bad();
      return CryptoStatus::refused;
    }
    const auto bytes=output.span();if(!bytes)return bad();
    std::optional<e::Anchor> decoded;
    bool exact_negative=false;
    if(bytes->size()==e::anchor_bytes){
      v::Scratch<e::AnchorBytes> plaintext;
      std::copy(bytes->begin(),bytes->end(),plaintext.value.begin());
      decoded=e::decode_bound(plaintext.value,expected);
      if(positive_control&&positive_hash)
        exact_negative=!decoded&&e::decode_bound(plaintext.value,*positive_control).has_value()&&
            e::hash(e::HashRole::opaque_cipher,plaintext.value)==*positive_hash;
    }
    if(!output.close())return bad();++counts_.known_frees;
    if(!context.repeat_owner(limit))return bad();
    if(positive_control||positive_hash)return exact_negative?CryptoStatus::carrier_refused:CryptoStatus::refused;
    if(!decoded)return CryptoStatus::refused;
    value=*decoded;return CryptoStatus::accepted;
  }
  bool fail()noexcept{unknown_=true;return false;}
  CryptoStatus bad()noexcept{unknown_=true;return CryptoStatus::unknown;}
  v::Scratch<e::Protected> sealed_;e::Expected bound_{};
  CryptoCounts counts_{};bool unknown_=false,open_entered_=false;
};
static_assert(!std::is_copy_constructible_v<PrimarySid>&&!std::is_copy_constructible_v<PrivateContext>);
static_assert(!std::is_copy_constructible_v<File<0>>&&!std::is_copy_constructible_v<File<e::protected_bytes>>);
} // namespace flitzfs::detail::h10_c4e
