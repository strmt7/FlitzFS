// Original native transport, independently reusable inside a closed local fixture.
#include "cfapi_standalone_transport.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <utility>
#include <type_traits>

namespace flitz::standalone_cfapi {
[[noreturn]] void stop(const char* phase, DWORD code) {
    throw Failure{phase, code};
}
void need(bool good, const char* phase) { if (!good) stop(phase); }
void win(BOOL good, const char* phase) { if (!good) stop(phase, GetLastError()); }
void cf(HRESULT hr, const char* phase) { if (hr != S_OK) stop(phase, static_cast<DWORD>(hr)); }
LARGE_INTEGER li(LONGLONG n) { LARGE_INTEGER x{}; x.QuadPart = n; return x; }

Digest sha(const unsigned char* data, DWORD extent) {
    need(extent<=body_extent_cap,"HASH_INPUT_CAP");
    need(extent==0||data!=nullptr,"HASH_INPUT_POINTER");
    const unsigned char empty=0;
    if(extent==0)data=&empty;
    BCRYPT_ALG_HANDLE alg=nullptr;
    NTSTATUS st=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0);
    if(st!=0) stop("HASH_OPEN",static_cast<DWORD>(st));
    Digest d{};
    // BCryptHash is one bounded single-shot operation; inputs are exact named extents.
    st=BCryptHash(alg,nullptr,0,const_cast<PUCHAR>(data),extent,d.data(),static_cast<ULONG>(d.size()));
    const NTSTATUS retired=BCryptCloseAlgorithmProvider(alg,0);
    if(retired!=0) stop("HASH_CLOSE",static_cast<DWORD>(retired));
    if(st!=0) stop("HASH_DATA",static_cast<DWORD>(st));
    return d;
}
std::string hex(const Digest& d) {
    constexpr char alphabet[]="0123456789abcdef";
    std::string s; s.reserve(64);
    for(auto x:d){s.push_back(alphabet[x>>4]);s.push_back(alphabet[x&15]);}
    return s;
}
void close(HANDLE& h) {
    need(h!=INVALID_HANDLE_VALUE && h!=nullptr,"HANDLE_STATE");
    HANDLE old=h; h=INVALID_HANDLE_VALUE;
    if(!CloseHandle(old))throw Failure{"HANDLE_CLOSE",GetLastError(),{1,0}};
}
HANDLE opened(const std::wstring& p,DWORD rights,DWORD share,DWORD mode,DWORD flags,
              SECURITY_ATTRIBUTES* sa) {
    HANDLE h=CreateFileW(p.c_str(),rights,share,sa,mode,flags,nullptr);
    if(h==INVALID_HANDLE_VALUE) stop("FILE_OPEN",GetLastError());
    return h;
}
FILE_ID_INFO id(HANDLE h) {
    FILE_ID_INFO x{}; win(GetFileInformationByHandleEx(h,FileIdInfo,&x,sizeof(x)),"ID_QUERY");
    unsigned char nonzero=0; for(auto v:x.FileId.Identifier) nonzero|=v;
    need(nonzero!=0,"ID_ZERO"); return x;
}
bool same(const FILE_ID_INFO& a,const FILE_ID_INFO& b) {
    return a.VolumeSerialNumber==b.VolumeSerialNumber &&
        std::memcmp(a.FileId.Identifier,b.FileId.Identifier,sizeof(a.FileId.Identifier))==0;
}
FILE_STANDARD_INFO standard(HANDLE h) {
    FILE_STANDARD_INFO s{}; win(GetFileInformationByHandleEx(h,FileStandardInfo,&s,sizeof(s)),"STANDARD");
    need(!s.DeletePending && s.AllocationSize.QuadPart>=0,"FILE_STANDARD_STATE"); return s;
}
FILE_BASIC_INFO basic(HANDLE h) {
    FILE_BASIC_INFO b{}; win(GetFileInformationByHandleEx(h,FileBasicInfo,&b,sizeof(b)),"BASIC");return b;
}
Mark ordinary(HANDLE h,bool directory,DWORD extent) {
    const auto type=static_cast<std::uint32_t>(GetFileType(h));
    need(directory_path::ordinary_disk_type(type),"ORDINARY_FILE_TYPE");
    Mark m{id(h),basic(h)};const auto s=standard(h);
    need(directory_path::classify_ordinary_metadata(type,static_cast<std::uint32_t>(m.b.FileAttributes),
        s.Directory!=FALSE,directory),"ORDINARY");
    if(!directory) need(s.EndOfFile.QuadPart==extent && s.NumberOfLinks==1,"EXTENT");
    return m;
}
bool stable(const Mark& a,const Mark& b) {
    return same(a.key,b.key) && a.b.CreationTime.QuadPart==b.b.CreationTime.QuadPart &&
        a.b.LastWriteTime.QuadPart==b.b.LastWriteTime.QuadPart &&
        a.b.ChangeTime.QuadPart==b.b.ChangeTime.QuadPart && a.b.FileAttributes==b.b.FileAttributes;
}
std::wstring env(const wchar_t* name) {
    std::array<wchar_t,256> b{};DWORD n=GetEnvironmentVariableW(name,b.data(),static_cast<DWORD>(b.size()));
    need(n>0&&n<b.size(),"ENV_VALUE");return {b.data(),n};
}
bool local_name(const std::wstring& p) {
    return directory_path::local_name(p);
}
namespace {
struct DirectoryObservation {
    FILE_ID_INFO key{};
    DWORD attrs{},tag{},state{};
    DirectoryKind kind{DirectoryKind::refused};
};
DirectoryObservation observe_directory(HANDLE h,bool cloud) {
    need(GetFileType(h)==FILE_TYPE_DISK,"DIR_FILE_TYPE");
    const auto key=id(h);
    const auto s=standard(h);
    FILE_ATTRIBUTE_TAG_INFO tag{};
    win(GetFileInformationByHandleEx(h,FileAttributeTagInfo,&tag,sizeof(tag)),"DIR_ATTRIBUTE_TAG");
    const auto b=basic(h);
    need(s.Directory!=FALSE&&b.FileAttributes==tag.FileAttributes,"DIR_TYPE");
    const bool reparse=(tag.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0;
    const DWORD actual_tag=reparse?tag.ReparseTag:0;
    DWORD state=0;
    if(cloud&&reparse&&cloud_directory_tag(actual_tag))
        state=static_cast<DWORD>(CfGetPlaceholderStateFromAttributeTag(tag.FileAttributes,actual_tag));
    const auto kind=classify_directory_metadata(tag.FileAttributes,actual_tag,state,cloud);
    need(kind!=DirectoryKind::refused,"DIR_ATTR");
    need(same(id(h),key),"DIR_ID_REPEAT");
    return {key,tag.FileAttributes,actual_tag,state,kind};
}
bool same_directory_observation(const DirectoryObservation& a,const DirectoryObservation& b) {
    return same(a.key,b.key)&&a.attrs==b.attrs&&a.tag==b.tag&&a.state==b.state&&a.kind==b.kind;
}
}
Dir hold_dir(const std::wstring& p,bool cloud) {
    need((p.size()==3&&directory_path::local_drive_prefix(p))||local_name(p),"DIR_PATH_LEXICAL");
    HANDLE h=opened(p,FILE_READ_ATTRIBUTES|READ_CONTROL|FILE_LIST_DIRECTORY,
        FILE_SHARE_READ|FILE_SHARE_WRITE,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT);
    static_assert(std::is_nothrow_move_constructible_v<Dir>);
    auto qualify=[&](){
        const auto first=observe_directory(h,cloud);
        need(same_directory_observation(first,observe_directory(h,cloud)),"DIR_OPEN_REPEAT");
        Dir accepted{h,first.key,p};
        h=INVALID_HANDLE_VALUE; // explicit one-way transfer after qualification
        return accepted;
    };
    auto retire=[&](){close(h);};
    return directory_path::qualify_owned_or_retire(qualify,retire);
}
void repeat_dir(const Dir& d,bool cloud) {
    const auto original=observe_directory(d.h,cloud);
    need(same(original.key,d.key),"DIR_HELD");
    Dir again=hold_dir(d.name,cloud);
    need(again.h!=d.h,"DIR_NAMED_HANDLE_ALIAS");
    auto qualify=[&](){
        need(same(again.key,d.key)&&same_directory_observation(original,observe_directory(again.h,cloud)),"DIR_NAMED");
    };
    auto retire=[&](){close(again.h);};
    directory_path::qualify_owned_or_retire(qualify,retire);
    close(again.h);
    need(same_directory_observation(original,observe_directory(d.h,cloud)),"DIR_CLOSE_REPEAT");
}
std::vector<Dir> hold_chain(const std::wstring& p) {
    need(local_name(p),"ROOT_LEXICAL");
    const std::wstring drive=p.substr(0,3);
    need(GetDriveTypeW(drive.c_str())==DRIVE_FIXED,"LOCAL_FIXED");
    std::array<wchar_t,256> vol{};
    // Only the literal drive root can be contacted before original held names.
    win(GetVolumePathNameW(drive.c_str(),vol.data(),static_cast<DWORD>(vol.size())),"VOLUME_ROOT");
    need(_wcsicmp(vol.data(),drive.c_str())==0,"LOCAL_FIXED");
    std::array<wchar_t,32> fs{};
    win(GetVolumeInformationW(drive.c_str(),nullptr,0,nullptr,nullptr,nullptr,fs.data(),static_cast<DWORD>(fs.size())),"VOLUME_FS");
    need(std::wcscmp(fs.data(),L"NTFS")==0,"NTFS_ONLY");
    std::vector<Dir> ds;
    ds.reserve(directory_path::directory_handle_cap);
    try{
        auto rejoin=[&](){for(const auto& parent:ds)repeat_dir(parent);};
        auto append=[&](const std::wstring& name){
            need(ds.size()<directory_path::directory_handle_cap,"DIR_CAP");
            auto child=hold_dir(name);
            // No second independent ownership is claimed for a numeric alias.
            for(const auto& parent:ds)need(parent.h!=child.h,"DIR_HANDLE_ALIAS");
            auto qualify=[&](){
                for(const auto& parent:ds)
                    need(parent.key.VolumeSerialNumber==child.key.VolumeSerialNumber&&!same(parent.key,child.key),"DIR_DISTINCT");
                ds.push_back(std::move(child));
                child.h=INVALID_HANDLE_VALUE; // vector now owns the original slot
            };
            auto retire=[&](){close(child.h);};
            directory_path::qualify_owned_or_retire(qualify,retire);
        };
        append(drive);
        walk_local_directory_prefixes(p,rejoin,append);
        // Preserve the original full volume-path relation, but only after every
        // component has been accepted and its original held/name identity joined.
        rejoin();
        vol.fill(0);
        win(GetVolumePathNameW(p.c_str(),vol.data(),static_cast<DWORD>(vol.size())),"VOLUME_ROOT");
        need(_wcsicmp(vol.data(),drive.c_str())==0&&GetDriveTypeW(drive.c_str())==DRIVE_FIXED,"LOCAL_FIXED");
        rejoin();
        return ds;
    }catch(...){
        auto retire=[](Dir& owned){close(owned.h);};
        directory_path::retire_owned_prefix_after_failure<Failure>(ds,retire);
    }
}
void members(const std::wstring& p,const wchar_t* expected_leaf) {
    need(local_name(p),"MEMBER_PATH_LEXICAL");
    WIN32_FIND_DATAW f{};HANDLE search=FindFirstFileW((p+L"\\*").c_str(),&f);
    if(search==INVALID_HANDLE_VALUE){
        const DWORD e=GetLastError();
        need(!expected_leaf && e==ERROR_FILE_NOT_FOUND,"MEMBER_OPEN");return;
    }
    DWORD n=0;bool ok=true;
    for(;;){
        if(std::wcscmp(f.cFileName,L".")!=0&&std::wcscmp(f.cFileName,L"..")!=0){
            ++n;if(n>1||!expected_leaf||std::wcscmp(f.cFileName,expected_leaf)!=0||
                (f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))ok=false;
            if(n>1)break;
        }
        if(!FindNextFileW(search,&f)){if(GetLastError()!=ERROR_NO_MORE_FILES)ok=false;break;}
    }
    win(FindClose(search),"MEMBER_CLOSE");need(ok&&n==(expected_leaf?1u:0u),"MEMBER_ROSTER");
}

Token token() {
    HANDLE h=INVALID_HANDLE_VALUE;win(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&h),"TOKEN_OPEN");
    auto qualify=[&](){
        Token t{};DWORD n=0;TOKEN_ELEVATION elev{};
        win(GetTokenInformation(h,TokenElevation,&elev,sizeof(elev),&n),"TOKEN_ELEVATION");need(n==sizeof(elev)&&elev.TokenIsElevated<=1,"TOKEN_ELEVATION_SHAPE");t.elevation=elev.TokenIsElevated;
        win(GetTokenInformation(h,TokenElevationType,&t.type,sizeof(t.type),&n),"TOKEN_TYPE");
        need(n==sizeof(t.type)&&t.type>=TokenElevationTypeDefault&&t.type<=TokenElevationTypeLimited,"TOKEN_TYPE_SHAPE");
        alignas(TOKEN_MANDATORY_LABEL) std::array<unsigned char,512> b{};
        win(GetTokenInformation(h,TokenIntegrityLevel,b.data(),static_cast<DWORD>(b.size()),&n),"TOKEN_LEVEL");
        auto bounded_sid=[&](PSID sid,DWORD extent){
            auto start=reinterpret_cast<std::uintptr_t>(b.data());
            auto q=reinterpret_cast<std::uintptr_t>(sid);
            if(extent>b.size()||q<start||q-start>extent||extent-(q-start)<8)return false;
            auto raw=reinterpret_cast<const unsigned char*>(sid);
            DWORD len=8u+4u*raw[1];
            return len<=extent-(q-start)&&IsValidSid(sid)&&GetLengthSid(sid)==len;
        };
        need(n>=sizeof(TOKEN_MANDATORY_LABEL),"TOKEN_LEVEL_EXTENT");
        auto lab=reinterpret_cast<const TOKEN_MANDATORY_LABEL*>(b.data());
        need(bounded_sid(lab->Label.Sid,n),"TOKEN_LEVEL_SID");
        auto count=*GetSidSubAuthorityCount(lab->Label.Sid);
        const SID_IDENTIFIER_AUTHORITY mandatory=SECURITY_MANDATORY_LABEL_AUTHORITY;
        need(count==1&&std::memcmp(GetSidIdentifierAuthority(lab->Label.Sid),&mandatory,sizeof(mandatory))==0,"TOKEN_LEVEL_RID");
        t.integrity=*GetSidSubAuthority(lab->Label.Sid,0);
        b.fill(0);win(GetTokenInformation(h,TokenUser,b.data(),static_cast<DWORD>(b.size()),&n),"TOKEN_USER");
        need(n>=sizeof(TOKEN_USER),"TOKEN_USER_EXTENT");auto u=reinterpret_cast<const TOKEN_USER*>(b.data());
        need(bounded_sid(u->User.Sid,n),"TOKEN_USER_SID");t.user_size=GetLengthSid(u->User.Sid);
        need(t.user_size<=t.user.size(),"TOKEN_USER_CAP");std::memcpy(t.user.data(),u->User.Sid,t.user_size);
        b.fill(0);win(GetTokenInformation(h,TokenOwner,b.data(),static_cast<DWORD>(b.size()),&n),"TOKEN_OWNER");
        need(n>=sizeof(TOKEN_OWNER),"TOKEN_OWNER_EXTENT");auto o=reinterpret_cast<const TOKEN_OWNER*>(b.data());
        need(bounded_sid(o->Owner,n)&&GetLengthSid(o->Owner)<=t.default_owner.size(),"TOKEN_OWNER_SID");
        std::memcpy(t.default_owner.data(),o->Owner,GetLengthSid(o->Owner));
        return t;
    };
    auto retire=[&](){close(h);};
    auto t=directory_path::qualify_owned_or_retire(qualify,retire);
    close(h);return t;
}
PSECURITY_DESCRIPTOR descriptor(Token& t,bool directory) {
    LPWSTR sid=nullptr;win(ConvertSidToStringSidW(t.user.data(),&sid),"SID_TEXT");
    std::wstring s=L"O:";s+=sid;s+=L"D:P";
    s+=directory?L"(A;OICI;FA;;;":L"(A;;FA;;;";s+=sid;s+=L")";
    s+=directory?L"(A;OICI;FA;;;SY)":L"(A;;FA;;;SY)";
    need(LocalFree(sid)==nullptr,"SID_FREE");
    PSECURITY_DESCRIPTOR d=nullptr;win(ConvertStringSecurityDescriptorToSecurityDescriptorW(s.c_str(),SDDL_REVISION_1,&d,nullptr),"DESCRIPTOR");
    return d;
}
void own_acl(HANDLE h,Token& t,bool directory,bool inherited) {
    PSID owner=nullptr;PACL acl=nullptr;PSECURITY_DESCRIPTOR d=nullptr;
    DWORD rc=GetSecurityInfo(h,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,&owner,nullptr,&acl,nullptr,&d);
    if(rc!=ERROR_SUCCESS)stop("ACL_READ",rc);
    SECURITY_DESCRIPTOR_CONTROL ctrl{};DWORD rev=0;
    bool ok=d&&LocalSize(d)>0&&LocalSize(d)<=65536&&IsValidSecurityDescriptor(d)&&owner&&
        IsValidSid(owner)&&acl&&IsValidAcl(acl)&&GetSecurityDescriptorControl(d,&ctrl,&rev)&&
        (ctrl&SE_DACL_PRESENT)&&acl->AceCount==2;
    if(ok)ok=EqualSid(owner,t.user.data())&&(inherited||(ctrl&SE_DACL_PROTECTED));
    bool user=false,system=false;
    for(DWORD i=0;ok&&i<2;++i){
        void* p=nullptr;if(!GetAce(acl,i,&p)||!p){ok=false;break;}
        auto a=static_cast<ACCESS_ALLOWED_ACE*>(p);PSID sid=&a->SidStart;
        const BYTE flags=directory?static_cast<BYTE>(OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE):static_cast<BYTE>(inherited?INHERITED_ACE:0);
        if(a->Header.AceType!=ACCESS_ALLOWED_ACE_TYPE||a->Header.AceFlags!=flags||
            a->Header.AceSize<offsetof(ACCESS_ALLOWED_ACE,SidStart)+8||a->Mask!=FILE_ALL_ACCESS){ok=false;break;}
        const auto* raw=static_cast<const unsigned char*>(sid);
        if(8u+4u*raw[1]>a->Header.AceSize-static_cast<DWORD>(offsetof(ACCESS_ALLOWED_ACE,SidStart))||!IsValidSid(sid)){ok=false;break;}
        if(EqualSid(sid,t.user.data())){if(user)ok=false;user=true;}
        else if(IsWellKnownSid(sid,WinLocalSystemSid)){if(system)ok=false;system=true;}
        else ok=false;
    }
    need(LocalFree(d)==nullptr,"ACL_FREE");need(ok&&user&&system,"ACL_SCOPE");
}
AclProof placeholder_acl(HANDLE h,Token& t) {
    PSID owner=nullptr;PACL acl=nullptr;PSECURITY_DESCRIPTOR d=nullptr;
    DWORD rc=GetSecurityInfo(h,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,&owner,nullptr,&acl,nullptr,&d);
    if(rc!=ERROR_SUCCESS)stop("INITIAL_ACL_READ",rc);
    AclProof result{};DWORD rev=0;
    const SIZE_T extent=d?LocalSize(d):0;
    const auto base=reinterpret_cast<std::uintptr_t>(d);
    auto within=[&](const void* p,SIZE_T length) {
        const auto pos=reinterpret_cast<std::uintptr_t>(p);
        return p&&extent>0&&extent<=65536&&pos>=base&&pos-base<=extent&&length<=extent-(pos-base);
    };
    auto sid_ok=[&](PSID p) {
        if(!within(p,8))return false;
        const auto* raw=static_cast<const unsigned char*>(p);
        const DWORD length=8u+4u*raw[1];
        return within(p,length)&&IsValidSid(p)&&GetLengthSid(p)==length;
    };
    bool shape=extent>=SECURITY_DESCRIPTOR_MIN_LENGTH&&extent<=65536&&IsValidSecurityDescriptor(d)&&
        GetSecurityDescriptorControl(d,&result.control,&rev)&&sid_ok(owner)&&within(acl,sizeof(ACL))&&
        acl->AclSize>=sizeof(ACL)&&within(acl,acl->AclSize)&&IsValidAcl(acl)&&(result.control&SE_DACL_PRESENT);
    const char* owner_class="INVALID";
    bool user=false,system=false;
    unsigned count=0;
    if(shape){
        result.user_owner=EqualSid(owner,t.user.data())!=FALSE;
        result.default_owner=EqualSid(owner,t.default_owner.data())!=FALSE;
        owner_class=result.user_owner?"USER":IsWellKnownSid(owner,WinBuiltinAdministratorsSid)?"ADMINISTRATORS":
            IsWellKnownSid(owner,WinLocalSystemSid)?"SYSTEM":result.default_owner?"TOKEN_DEFAULT_OTHER":"OTHER";
        count=acl->AceCount;
        bool exact=count==2&&acl->AclSize<=4096;
        for(DWORD i=0;i<count&&i<8;++i){
            void* p=nullptr;
            const auto* a=(GetAce(acl,i,&p)&&within(p,sizeof(ACE_HEADER)))?static_cast<const ACCESS_ALLOWED_ACE*>(p):nullptr;
            const char* type="INVALID";const char* flags="INVALID";const char* mask="INVALID";const char* sid_class="INVALID";
            if(a&&a->Header.AceSize>=sizeof(ACE_HEADER)&&within(a,a->Header.AceSize)){
                type=a->Header.AceType==ACCESS_ALLOWED_ACE_TYPE?"ALLOW":"OTHER";
                flags=a->Header.AceFlags==INHERITED_ACE?"INHERITED_ONLY":a->Header.AceFlags==0?"NONE":"OTHER";
                if(a->Header.AceType==ACCESS_ALLOWED_ACE_TYPE&&a->Header.AceSize>=offsetof(ACCESS_ALLOWED_ACE,SidStart)+8){
                    mask=a->Mask==FILE_ALL_ACCESS?"FILE_ALL":"OTHER";
                    PSID sid=const_cast<DWORD*>(&a->SidStart);
                    const auto* raw=static_cast<const unsigned char*>(sid);
                    if(8u+4u*raw[1]<=a->Header.AceSize-static_cast<DWORD>(offsetof(ACCESS_ALLOWED_ACE,SidStart))&&sid_ok(sid)){
                        if(EqualSid(sid,t.user.data())){sid_class="USER";if(user)exact=false;user=true;}
                        else if(IsWellKnownSid(sid,WinLocalSystemSid)){sid_class="SYSTEM";if(system)exact=false;system=true;}
                        else {sid_class="OTHER";exact=false;}
                        if(a->Header.AceFlags!=INHERITED_ACE||a->Mask!=FILE_ALL_ACCESS)exact=false;
                    }else exact=false;
                }else exact=false;
            }else exact=false;
            std::printf("CFAPI_ACL_ACE ordinal=%lu type=%s flags=%s mask=%s sid=%s\n",static_cast<unsigned long>(i),type,flags,mask,sid_class);
        }
        result.exact=exact&&user&&system;
        if(result.exact){
            const auto* raw=reinterpret_cast<const unsigned char*>(acl);
            result.dacl.assign(raw,raw+acl->AclSize);
        }
    }
    std::printf("CFAPI_ACL_INITIAL shape=%u owner=%s owner_is_token_default=%u dacl_protected=%u ace_count_class=%s exact_two_acl=%u\n",
        shape?1u:0u,owner_class,result.default_owner?1u:0u,(result.control&SE_DACL_PROTECTED)?1u:0u,
        !shape?"INVALID":count==2?"TWO":count<=8?"OTHER_BOUNDED":"OVER_CAP",result.exact?1u:0u);
    need(LocalFree(d)==nullptr,"INITIAL_ACL_FREE");return result;
}
void repeat_owned_dir(const Dir& d,Token& t,bool cloud) {
    own_acl(d.h,t,true);repeat_dir(d,cloud);
    Dir named=hold_dir(d.name,cloud);
    need(named.h!=d.h,"OWN_DIR_HANDLE_ALIAS");
    auto qualify=[&](){need(same(named.key,d.key),"OWN_DIR_NAMED");own_acl(named.h,t,true);};
    auto retire=[&](){close(named.h);};
    directory_path::qualify_owned_or_retire(qualify,retire);
    close(named.h);
}
Dir create_dir(const std::wstring& p,Token& t) {
    need(local_name(p),"DIR_PATH_LEXICAL");
    auto d=descriptor(t,true);SECURITY_ATTRIBUTES sa{sizeof(sa),d,FALSE};
    const BOOL good=CreateDirectoryW(p.c_str(),&sa);DWORD failure=good?ERROR_SUCCESS:GetLastError();
    need(LocalFree(d)==nullptr,"DESCRIPTOR_FREE");if(!good)stop("DIR_CREATE",failure);
    Dir result=hold_dir(p);
    auto qualify=[&](){
        own_acl(result.h,t,true);
        Dir accepted=std::move(result);
        result.h=INVALID_HANDLE_VALUE;
        return accepted;
    };
    auto retire=[&](){close(result.h);};
    return directory_path::qualify_owned_or_retire(qualify,retire);
}

bool exact_read(HANDLE h,unsigned char* p,DWORD n) {
    DWORD got=0;if(!ReadFile(h,p,n,&got,nullptr)||got!=n)return false;
    unsigned char extra=0;got=1;return ReadFile(h,&extra,1,&got,nullptr)&&got==0;
}
bool requested(const CF_CALLBACK_PARAMETERS* p,Range& r) {
    if(!p||p->ParamSize<offsetof(CF_CALLBACK_PARAMETERS,FetchData)+offsetof(decltype(p->FetchData),RequiredLength)+sizeof(p->FetchData.RequiredLength))return false;
    const LONGLONG size=logical;
    auto off=p->FetchData.RequiredFileOffset.QuadPart;auto len=p->FetchData.RequiredLength.QuadPart;
    if(off<0||off>=size)return false;
    if(len==-1)len=size-off;
    if(len<=0||len>size-off)return false;
    r.off=(off/4096)*4096;r.len=((off+len+4095)/4096)*4096-r.off;
    return r.off>=0&&r.len>0&&r.len<=size-r.off;
}
HRESULT transfer(const CF_CALLBACK_INFO& i,const Body* b,const Range& r) {
    const LONGLONG size=logical;
    if(r.off<0||r.off>=size||r.len<=0||r.len>size-r.off||r.off%4096!=0||r.len%4096!=0)
        return E_INVALIDARG;
    CF_OPERATION_INFO op{};op.StructSize=sizeof(op);op.Type=CF_OPERATION_TYPE_TRANSFER_DATA;
    op.ConnectionKey=i.ConnectionKey;op.TransferKey=i.TransferKey;op.CorrelationVector=i.CorrelationVector;op.RequestKey=i.RequestKey;
    CF_OPERATION_PARAMETERS p{};
    p.ParamSize=static_cast<ULONG>(offsetof(CF_OPERATION_PARAMETERS,TransferData)+sizeof(p.TransferData));
    p.TransferData.Flags=CF_OPERATION_TRANSFER_DATA_FLAG_NONE;
    p.TransferData.CompletionStatus=b?STATUS_SUCCESS:STATUS_CLOUD_FILE_UNSUCCESSFUL;
    p.TransferData.Buffer=b?b->data()+static_cast<std::size_t>(r.off):nullptr;
    p.TransferData.Offset=li(r.off);p.TransferData.Length=li(r.len);
    return CfExecute(&op,&p);
}

namespace {
constexpr DWORD io_chunk=65536;
const unsigned char empty_byte=0;
DWORD admitted_extent(std::size_t n) {
    need(n<=body_extent_cap,"GENERATION_EXTENT_CAP");
    return static_cast<DWORD>(n);
}
void seek_start(HANDLE held) {
    win(SetFilePointerEx(held,li(0),nullptr,FILE_BEGIN),"GENERATION_SEEK");
}
void expect_eof(HANDLE held) {
    unsigned char extra=0;
    DWORD got=1;
    win(ReadFile(held,&extra,1,&got,nullptr),"GENERATION_EOF_READ");
    need(got==0,"GENERATION_EOF");
}
}

Mark persist_new_held(HANDLE writer,Token& t,const Mark& birth,
                      std::span<const unsigned char> body) {
    const DWORD extent=admitted_extent(body.size());
    need(extent==0||body.data()!=nullptr,"GENERATION_WRITE_BUFFER");
    need(writer!=INVALID_HANDLE_VALUE&&writer!=nullptr&&GetFileType(writer)==FILE_TYPE_DISK,"GENERATION_WRITE_HANDLE");
    own_acl(writer,t,false);
    need(stable(birth,ordinary(writer,false,0)),"GENERATION_BIRTH");
    seek_start(writer);
    DWORD at=0;
    while(at<extent){
        const DWORD count=(std::min)(io_chunk,extent-at);
        DWORD wrote=0;
        win(WriteFile(writer,body.data()+at,count,&wrote,nullptr),"GENERATION_WRITE");
        need(wrote==count,"GENERATION_WRITE_EXTENT");
        at+=count;
    }
    win(FlushFileBuffers(writer),"GENERATION_FLUSH");
    const auto written=ordinary(writer,false,extent);
    need(same(birth.key,written.key),"GENERATION_CREATOR_ID");
    own_acl(writer,t,false);
    seek_start(writer);
    std::array<unsigned char,io_chunk> scratch{};
    at=0;
    while(at<extent){
        const DWORD count=(std::min)(io_chunk,extent-at);
        DWORD got=0;
        win(ReadFile(writer,scratch.data(),count,&got,nullptr),"GENERATION_REPEAT_READ");
        need(got==count&&std::memcmp(scratch.data(),body.data()+at,count)==0,"GENERATION_REPEAT_BYTES");
        at+=count;
    }
    expect_eof(writer);
    own_acl(writer,t,false);
    need(stable(written,ordinary(writer,false,extent)),"GENERATION_REPEAT_MARK");
    return written;
}

void read_verified_held(HANDLE held,Token& t,const Mark& mark,
                        std::span<unsigned char> private_scratch,const Digest& digest) {
    const DWORD extent=admitted_extent(private_scratch.size());
    need(extent==0||private_scratch.data()!=nullptr,"GENERATION_READ_BUFFER");
    need(held!=INVALID_HANDLE_VALUE&&held!=nullptr&&GetFileType(held)==FILE_TYPE_DISK,"GENERATION_READ_HANDLE");
    own_acl(held,t,false);
    need(stable(mark,ordinary(held,false,extent)),"GENERATION_READ_MARK");
    seek_start(held);
    DWORD at=0;
    while(at<extent){
        const DWORD count=(std::min)(io_chunk,extent-at);
        DWORD got=0;
        win(ReadFile(held,private_scratch.data()+at,count,&got,nullptr),"GENERATION_READ");
        need(got==count,"GENERATION_READ_EXTENT");
        at+=count;
    }
    expect_eof(held);
    const auto* bytes=extent?private_scratch.data():&empty_byte;
    need(sha(bytes,extent)==digest,"GENERATION_READ_DIGEST");
    own_acl(held,t,false);
    need(stable(mark,ordinary(held,false,extent)),"GENERATION_READ_REPEAT");
}
}
