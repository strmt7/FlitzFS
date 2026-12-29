#pragma once
// Original private native Cloud Files hosted scratch-owner layer, R0.
// Compile-shaped only: there is no constructor authority available to arbitrary
// callers, no wmain, no product mount or desktop access. The eventual qualified
// hosted carrier must retain this entire object (including unknown owners) and
// all borrowed ancestor/token handles until its independent terminal join.
#if !defined(FLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY) || FLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY != 1
#error "private hosted CFAPI clean generation R0 only"
#endif
#include "p1_cfapi_local_projection_r0_callback.hpp"
#include "clean_generation_recovery.hpp"
#include <initializer_list>
#include <aclapi.h>
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace flitz::clean_local_cfapi_r0 {
namespace rc = cg::recovery;
enum class Stage : std::uint8_t {
    cold, scratch, bodies, commit, retained, registered, connected, placeholder,
    initial_cold, first_hydrated, pre_reclaim, reclaimed, rehydrated, disconnected,
    unregistered, survivor, cleanup, complete
};
enum class Fault : std::uint8_t {
    none, authority, path, owner, identity, security, shape, io, roster, digest,
    storage, sync_api, callback, deadline, retire, reentry, internal
};
struct Stop final { Fault fault; };
struct Marker {
    FILE_ID_INFO id{};
    FILE_BASIC_INFO basic{};
    FILE_STANDARD_INFO standard{};
    FILE_ATTRIBUTE_TAG_INFO tag{};
    std::uint64_t legacy_id{};
    DWORD serial{};
};

[[nodiscard]] inline bool same_id(const FILE_ID_INFO& a, const FILE_ID_INFO& b) noexcept {
    return a.VolumeSerialNumber == b.VolumeSerialNumber &&
        std::memcmp(a.FileId.Identifier,b.FileId.Identifier,sizeof(a.FileId.Identifier)) == 0;
}
[[nodiscard]] inline bool nonzero_id(const FILE_ID_INFO& a) noexcept {
    if (a.VolumeSerialNumber == 0) return false;
    for (auto v : a.FileId.Identifier) if (v != 0) return true;
    return false;
}
[[nodiscard]] inline bool same_marker(const Marker& a,const Marker& b) noexcept {
    return same_id(a.id,b.id) && a.legacy_id == b.legacy_id && a.serial == b.serial &&
        a.basic.CreationTime.QuadPart == b.basic.CreationTime.QuadPart &&
        a.basic.LastWriteTime.QuadPart == b.basic.LastWriteTime.QuadPart &&
        a.basic.ChangeTime.QuadPart == b.basic.ChangeTime.QuadPart &&
        a.basic.FileAttributes == b.basic.FileAttributes &&
        a.standard.Directory == b.standard.Directory &&
        a.standard.NumberOfLinks == b.standard.NumberOfLinks &&
        a.standard.DeletePending == b.standard.DeletePending &&
        a.standard.EndOfFile.QuadPart == b.standard.EndOfFile.QuadPart &&
        a.standard.AllocationSize.QuadPart == b.standard.AllocationSize.QuadPart &&
        a.tag.FileAttributes == b.tag.FileAttributes && a.tag.ReparseTag == b.tag.ReparseTag;
}
[[nodiscard]] inline bool same_path(std::wstring_view a,std::wstring_view b) noexcept {
    if (a.empty() || a.size() != b.size() || a.size() >= native_path_cap) return false;
    return CompareStringOrdinal(a.data(),static_cast<int>(a.size()),
                                b.data(),static_cast<int>(b.size()),TRUE) == CSTR_EQUAL;
}
[[nodiscard]] inline bool dos_path(std::wstring_view p,bool allow_volume = false) noexcept {
    if (p.size() < 3 || p.size() >= native_path_cap - 4 || p[0] < L'A' || p[0] > L'Z' ||
        p[1] != L':' || p[2] != L'\\' || (!allow_volume && p.size() == 3)) return false;
    for (std::size_t at=3; at<p.size();) {
        const auto sep=p.find(L'\\',at);
        const auto end=sep==std::wstring_view::npos?p.size():sep;
        const auto part=p.substr(at,end-at);
        if (part.empty() || part.size()>100 || part==L"." || part==L".." ||
            part.back()==L'.' || part.back()==L' ') return false;
        for (auto c:part) if (!((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||
            (c>=L'0'&&c<=L'9')||c==L'.'||c==L'_'||c==L'-'||c==L' ')) return false;
        if (end == p.size()) break;
        at=end+1;
        if (at==p.size()) return false;
    }
    return true;
}
[[nodiscard]] inline bool fixture_leaf(std::wstring_view p) noexcept {
    constexpr std::wstring_view prefix=L"flitz-cfapi-clean-r0-";
    if (!p.starts_with(prefix) || p.size()!=prefix.size()+32) return false;
    for (auto c:p.substr(prefix.size())) if (!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f'))) return false;
    return true;
}
struct Ancestor {
    HANDLE raw{INVALID_HANDLE_VALUE};
    FILE_ID_INFO id{};
    std::wstring name{};
};

// A root qualification is intentionally not synthesized from caller strings,
// booleans or copied IDs. Its private future carrier owns the native parent
// chain with no-delete shares, a live exact process token, and the same-event
// one-shot authority. None can be acquired by this header.
class QualifiedScratch final {
    QualifiedScratch() = default;
    QualifiedScratch(const QualifiedScratch&) = delete;
    QualifiedScratch& operator=(const QualifiedScratch&) = delete;
    friend class R0HostedFixture;
    friend class HeldScratch;
    friend class FutureQualifiedHostedCarrier;
    std::array<Ancestor,16> parents_{};
    std::size_t parent_count_{};
    std::wstring temp_{};
    std::wstring event_leaf_{};
    std::wstring volume_guid_{};
    std::wstring volume_dos_{};
    DWORD volume_serial_{};
    FILE_ID_INFO volume_id_{};
    HANDLE token_{INVALID_HANDLE_VALUE};
    alignas(DWORD) std::array<BYTE,SECURITY_MAX_SID_SIZE> user_{};
    DWORD user_bytes_{};
    std::array<cg::Byte,root_identity_bytes> root_identity_{};
    DWORD process_id_{};
    CF_PLATFORM_INFO expected_platform_{};
    TOKEN_STATISTICS token_statistics_{};
    bool consumed_{};
};

enum class OwnState : std::uint8_t { unused,reserved,live,known_absent,retired,unknown };
enum class Shape : std::uint8_t { ordinary_dir,plain_file,root_after_register,placeholder };
struct OwnSlot {
    HANDLE raw{INVALID_HANDLE_VALUE};
    OwnState state{OwnState::unused};
    std::wstring name{};
    FILE_ID_INFO id{};
    std::uint64_t legacy_id{};
    Shape shape{Shape::plain_file};
    DWORD immediate_error{};
    bool bound{};
};
struct ReadWitness {
    std::size_t owner{};
    FILE_ID_INFO id{};
    std::uint64_t legacy_id{};
    Marker mark{};
    cg::Bytes body{};
};
struct VaultBody {
    std::wstring name{};
    FILE_ID_INFO id{};
    std::uint64_t legacy_id{};
    rc::Witness witness{};
    cg::Bytes cold{};
    LONGLONG allocation{};
};
struct LocalCounts {
    std::size_t reservations{},acquired{},known_absent{},retired{},reads{},flushes{},
        descriptors{},descriptor_closes{},rosters{},sync_queries{},mutations{};
};

class R0HostedFixture;
class HeldScratch final {
    friend class R0HostedFixture;
    using Clock=std::chrono::steady_clock;
    static constexpr DWORD share_all=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
    static constexpr DWORD dir_access=FILE_LIST_DIRECTORY|FILE_READ_ATTRIBUTES|FILE_TRAVERSE|READ_CONTROL;
    static constexpr DWORD writer_access=GENERIC_READ|GENERIC_WRITE|READ_CONTROL|DELETE;
    static constexpr DWORD reader_access=GENERIC_READ|READ_CONTROL;

    explicit HeldScratch(Clock::time_point deadline) noexcept : deadline_(deadline) {}
    HeldScratch(const HeldScratch&)=delete;
    HeldScratch& operator=(const HeldScratch&)=delete;
    ~HeldScratch()=default; // never fabricates CloseHandle/LocalFree success
    [[noreturn]] void stop(Fault fault) {
        if (first_==Fault::none) first_=fault;
        stopped_=true;
        throw Stop{fault};
    }
    void need(bool ok,Fault fault) { if (!ok) stop(fault); }
    void tick() {
        need(!stopped_&&!unknown_&&Clock::now()<deadline_,Fault::deadline);
    }
    [[noreturn]] void unknown(Fault fault,std::size_t i=(std::numeric_limits<std::size_t>::max)()) {
        unknown_=true;
        if (i<used_) slots_[i].state=OwnState::unknown;
        stop(fault);
    }
    std::wstring child(std::wstring_view parent,std::wstring_view leaf) {
        need(dos_path(parent)&&!leaf.empty()&&leaf.find(L'\\')==std::wstring_view::npos,Fault::path);
        std::wstring p(parent);
        p+=L'\\';p+=leaf;
        need(dos_path(p),Fault::path);return p;
    }
    std::size_t reserve(std::wstring_view p,Shape shape) {
        tick();
        need(dos_path(p)&&used_<slots_.size(),Fault::owner);
        const auto i=used_++;
        slots_[i].state=OwnState::reserved;
        slots_[i].name=p;
        slots_[i].shape=shape;
        ++counts_.reservations;
        return i;
    }
    void bind(std::size_t i,HANDLE raw,DWORD immediate_error,bool may_be_absent) {
        auto& slot=slots_[i];
        slot.raw=raw;slot.immediate_error=immediate_error;
        slot.state=OwnState::unknown;  // raw retained before interpreting result
        if (raw==INVALID_HANDLE_VALUE&&may_be_absent&&immediate_error==ERROR_FILE_NOT_FOUND) {
            slot.state=OwnState::known_absent;++counts_.known_absent;return;
        }
        if (raw==nullptr||raw==INVALID_HANDLE_VALUE) unknown(Fault::owner,i);
        for (std::size_t j=0;j<used_;++j)
            if (j!=i&&slots_[j].state==OwnState::live&&slots_[j].raw==raw) unknown(Fault::owner,i);
        for (std::size_t j=0;j<q_->parent_count_;++j)
            if (q_->parents_[j].raw==raw) unknown(Fault::owner,i);
        if (q_->token_==raw) unknown(Fault::owner,i);
        slot.state=OwnState::live;++counts_.acquired;
    }
    HANDLE get(std::size_t i) {
        tick();need(i<used_&&slots_[i].state==OwnState::live,Fault::owner);
        return slots_[i].raw;
    }
    [[nodiscard]] bool cloud_tag(const Marker& m) const noexcept {
        return (m.tag.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0 &&
            (m.tag.ReparseTag&0xffff0fffUL)==IO_REPARSE_TAG_CLOUD;
    }
    [[nodiscard]] static std::uint64_t id64(const BY_HANDLE_FILE_INFORMATION& b) noexcept {
        return (static_cast<std::uint64_t>(b.nFileIndexHigh)<<32U)|b.nFileIndexLow;
    }
    Marker raw_mark(HANDLE raw,std::wstring_view name,Shape shape) {
        tick();
        Marker m{};
        BY_HANDLE_FILE_INFORMATION legacy{};
        std::array<wchar_t,native_path_cap> actual{};
        const DWORD name_size=GetFinalPathNameByHandleW(raw,actual.data(),
            static_cast<DWORD>(actual.size()),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
        std::wstring expected=L"\\\\?\\";
        expected+=name;
        if (!name_size||name_size>=actual.size()||
            !same_path(std::wstring_view(actual.data(),name_size),expected)||
            !GetFileInformationByHandleEx(raw,FileIdInfo,&m.id,sizeof(m.id))||
            !GetFileInformationByHandleEx(raw,FileBasicInfo,&m.basic,sizeof(m.basic))||
            !GetFileInformationByHandleEx(raw,FileStandardInfo,&m.standard,sizeof(m.standard))||
            !GetFileInformationByHandleEx(raw,FileAttributeTagInfo,&m.tag,sizeof(m.tag))||
            !GetFileInformationByHandle(raw,&legacy)) unknown(Fault::identity);
        m.legacy_id=id64(legacy);m.serial=legacy.dwVolumeSerialNumber;
        const bool directory=shape==Shape::ordinary_dir||shape==Shape::root_after_register;
        const bool placeholder_shape=shape==Shape::placeholder||shape==Shape::root_after_register;
        const bool reparse=(m.tag.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)!=0;
        if (!nonzero_id(m.id)||!m.legacy_id||m.serial!=q_->volume_serial_||
            m.id.VolumeSerialNumber!=q_->volume_id_.VolumeSerialNumber||
            (m.standard.Directory!=FALSE)!=directory||m.standard.DeletePending||
            (!directory&&m.standard.NumberOfLinks!=1)||
            (m.basic.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=(m.tag.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||
            (m.tag.FileAttributes&(FILE_ATTRIBUTE_DEVICE|FILE_ATTRIBUTE_ENCRYPTED|FILE_ATTRIBUTE_COMPRESSED))!=0||
            (placeholder_shape ? !cloud_tag(m) : reparse||m.tag.ReparseTag!=0)||
            m.standard.EndOfFile.QuadPart<0||m.standard.AllocationSize.QuadPart<0)
            unknown(Fault::identity);
        return m;
    }
    Marker mark(std::size_t i) {
        const auto raw=get(i);
        try {
            auto m=raw_mark(raw,slots_[i].name,slots_[i].shape);
            if (slots_[i].bound&&(!same_id(slots_[i].id,m.id)||slots_[i].legacy_id!=m.legacy_id))
                unknown(Fault::identity,i);
            return m;
        } catch (...) {unknown(Fault::identity,i);}
    }
    void bind_id(std::size_t i,const Marker& m,bool fresh,const FILE_ID_INFO* prior=nullptr,
                 std::uint64_t prior64=0) {
        auto& slot=slots_[i];
        if (slot.bound||slot.state!=OwnState::live) unknown(Fault::identity,i);
        if (prior&&(!same_id(*prior,m.id)||prior64!=m.legacy_id)) unknown(Fault::identity,i);
        if (fresh) {
            for (std::size_t j=0;j<used_;++j)
                if (j!=i&&slots_[j].bound&&same_id(slots_[j].id,m.id)) unknown(Fault::identity,i);
            for (std::size_t j=0;j<q_->parent_count_;++j)
                if (same_id(q_->parents_[j].id,m.id)) unknown(Fault::identity,i);
        }
        slot.id=m.id;slot.legacy_id=m.legacy_id;slot.bound=true;
    }
    void repeat_parents() {
        tick();
        for (std::size_t j=0;j<q_->parent_count_;++j) {
            const auto& parent=q_->parents_[j];
            const auto m=raw_mark(parent.raw,parent.name,Shape::ordinary_dir);
            if (!same_id(parent.id,m.id)) unknown(Fault::authority);
        }
    }
    void attach(QualifiedScratch& q) {
        need(q_==nullptr&&!q.consumed_&&q.parent_count_>1&&q.parent_count_<=q.parents_.size()&&
            dos_path(q.temp_)&&fixture_leaf(q.event_leaf_)&&q.volume_dos_.size()==2&&
            q.volume_dos_==q.temp_.substr(0,2)&&q.volume_guid_.size()>12&&
            q.volume_guid_.size()<native_path_cap&&q.volume_serial_!=0&&
            nonzero_id(q.volume_id_)&&q.token_!=nullptr&&q.token_!=INVALID_HANDLE_VALUE&&
            q.user_bytes_>=8&&q.user_bytes_<=q.user_.size()&&IsValidSid(q.user_.data())!=FALSE&&
            GetLengthSid(q.user_.data())==q.user_bytes_&&q.process_id_==GetCurrentProcessId()&&
            q.parents_[0].name==q.temp_.substr(0,3)&&same_path(q.parents_[q.parent_count_-1].name,q.temp_),
            Fault::authority);
        // The 32 ASCII lowercase-hex event suffix is the exact root identity,
        // not an opaque caller-controlled or self-derived hash authority.
        for (std::size_t j=0;j<q.root_identity_.size();++j)
            need(q.root_identity_[j]==static_cast<cg::Byte>(
                q.event_leaf_[q.event_leaf_.size()-q.root_identity_.size()+j]),Fault::authority);
        q_=&q;q.consumed_=true;
        for (std::size_t j=0;j<q.parent_count_;++j) {
            const auto& p=q.parents_[j];
            need(p.raw!=nullptr&&p.raw!=INVALID_HANDLE_VALUE&&p.raw!=q.token_&&
                dos_path(p.name,true)&&nonzero_id(p.id),Fault::authority);
            if (j) {
                const auto& prev=q.parents_[j-1].name;
                const auto actual_parent=p.name.substr(0,p.name.find_last_of(L'\\')+(j==1?1U:0U));
                need(same_path(prev,actual_parent),Fault::authority);
            }
            for (std::size_t k=0;k<j;++k)
                need(p.raw!=q.parents_[k].raw&&!same_id(p.id,q.parents_[k].id),Fault::authority);
        }
        need(same_id(q.parents_[0].id,q.volume_id_),Fault::authority);
        // Reobserve exact borrowed local volume and live token projections.
        const auto drive=q.temp_.substr(0,3);
        std::array<wchar_t,native_path_cap> volume_path{},volume_guid{};
        std::array<wchar_t,32> fs{},held_fs{};
        DWORD serial{},held_serial{};
        need(GetDriveTypeW(drive.c_str())==DRIVE_FIXED&&
            GetVolumePathNameW(q.temp_.c_str(),volume_path.data(),static_cast<DWORD>(volume_path.size()))&&
            same_path(volume_path.data(),drive)&&
            GetVolumeNameForVolumeMountPointW(drive.c_str(),volume_guid.data(),static_cast<DWORD>(volume_guid.size()))&&
            GetVolumeInformationW(drive.c_str(),nullptr,0,&serial,nullptr,nullptr,fs.data(),static_cast<DWORD>(fs.size()))&&
            GetVolumeInformationByHandleW(q.parents_[0].raw,nullptr,0,&held_serial,nullptr,nullptr,
                held_fs.data(),static_cast<DWORD>(held_fs.size()))&&
            serial==q.volume_serial_&&held_serial==serial&&
            same_path(fs.data(),L"NTFS")&&same_path(held_fs.data(),L"NTFS"),Fault::authority);
        std::wstring guid(volume_guid.data());
        need(!guid.empty()&&guid.back()==L'\\',Fault::authority);guid.pop_back();
        need(same_path(guid,q.volume_guid_),Fault::authority);
        alignas(TOKEN_USER) std::array<std::byte,256> token_user{};
        DWORD bytes{};
        TOKEN_STATISTICS statistics{};
        need(GetTokenInformation(q.token_,TokenUser,token_user.data(),static_cast<DWORD>(token_user.size()),&bytes)&&
            bytes>=sizeof(TOKEN_USER)&&bytes<=token_user.size(),Fault::authority);
        TOKEN_USER user{};std::memcpy(&user,token_user.data(),sizeof(user));
        need(bounded_sid(token_user.data(),bytes,user.User.Sid)&&EqualSid(user.User.Sid,q.user_.data())&&
            GetTokenInformation(q.token_,TokenStatistics,&statistics,sizeof(statistics),&bytes)&&
            bytes==sizeof(statistics)&&statistics.TokenType==TokenPrimary&&
            q.token_statistics_.TokenType==TokenPrimary&&
            statistics.TokenId.LowPart==q.token_statistics_.TokenId.LowPart&&
            statistics.TokenId.HighPart==q.token_statistics_.TokenId.HighPart&&
            statistics.AuthenticationId.LowPart==q.token_statistics_.AuthenticationId.LowPart&&
            statistics.AuthenticationId.HighPart==q.token_statistics_.AuthenticationId.HighPart&&
            statistics.ModifiedId.LowPart==q.token_statistics_.ModifiedId.LowPart&&
            statistics.ModifiedId.HighPart==q.token_statistics_.ModifiedId.HighPart,Fault::authority);
        repeat_parents();
        for (std::size_t j=0;j<q.parent_count_;++j) not_under_root(q.parents_[j].raw);
    }
    // Read-only, exact NOT_UNDER_SYNC_ROOT, not a generic failed HRESULT.
    void not_under_root(HANDLE raw) {
        tick();
        std::array<std::byte,512> info{};
        DWORD wrote{};
        not_under_result_=CfGetSyncRootInfoByHandle(raw,CF_SYNC_ROOT_INFO_BASIC,
            info.data(),static_cast<DWORD>(info.size()),&wrote);
        ++counts_.sync_queries;
        need(not_under_result_==HRESULT_FROM_WIN32(ERROR_CLOUD_FILE_NOT_UNDER_SYNC_ROOT),Fault::sync_api);
    }
    void stream(std::size_t i,LONGLONG extent) {
        auto h=get(i);
        alignas(FILE_STREAM_INFO) std::array<std::byte,4096> raw{};
        if (!GetFileInformationByHandleEx(h,FileStreamInfo,raw.data(),static_cast<DWORD>(raw.size())))
            unknown(Fault::identity,i);
        FILE_STREAM_INFO row{};
        constexpr auto off=offsetof(FILE_STREAM_INFO,StreamName);
        constexpr wchar_t name[]=L"::$DATA";
        std::memcpy(&row,raw.data(),off);
        need(row.NextEntryOffset==0&&row.StreamNameLength==sizeof(name)-sizeof(wchar_t)&&
            row.StreamSize.QuadPart==extent&&
            std::memcmp(raw.data()+off,name,sizeof(name)-sizeof(wchar_t))==0,Fault::shape);
    }
    struct Security {
        SECURITY_DESCRIPTOR sd{};
        alignas(DWORD) std::array<BYTE,512> acl{};
        SECURITY_ATTRIBUTES sa{};
    };
    void make_security(Security& sec,bool directory) {
        tick();
        DWORD system_bytes=static_cast<DWORD>(system_.size());
        need(CreateWellKnownSid(WinLocalSystemSid,nullptr,system_.data(),&system_bytes)!=FALSE&&
            IsValidSid(system_.data())&&system_bytes==GetLengthSid(system_.data())&&
            !EqualSid(q_->user_.data(),system_.data()),Fault::security);
        const DWORD inherit=directory?(OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE):0;
        auto acl=reinterpret_cast<PACL>(sec.acl.data());
        need(InitializeAcl(acl,static_cast<DWORD>(sec.acl.size()),ACL_REVISION)&&
            AddAccessAllowedAceEx(acl,ACL_REVISION,inherit,FILE_ALL_ACCESS,q_->user_.data())&&
            AddAccessAllowedAceEx(acl,ACL_REVISION,inherit,FILE_ALL_ACCESS,system_.data())&&
            InitializeSecurityDescriptor(&sec.sd,SECURITY_DESCRIPTOR_REVISION)&&
            SetSecurityDescriptorOwner(&sec.sd,q_->user_.data(),FALSE)&&
            SetSecurityDescriptorDacl(&sec.sd,TRUE,acl,FALSE)&&
            SetSecurityDescriptorControl(&sec.sd,SE_DACL_PROTECTED,SE_DACL_PROTECTED),Fault::security);
        sec.sa={sizeof(SECURITY_ATTRIBUTES),&sec.sd,FALSE};
    }
    [[nodiscard]] static bool within(const void* outer,std::size_t extent,const void* ptr,std::size_t n) noexcept {
        const auto a=reinterpret_cast<std::uintptr_t>(outer), b=reinterpret_cast<std::uintptr_t>(ptr);
        return outer&&ptr&&b>=a&&n<=extent&&b-a<=extent-n;
    }
    [[nodiscard]] static bool bounded_sid(const void* outer,std::size_t extent,PSID ptr) noexcept {
        if (!within(outer,extent,ptr,8)) return false;
        const auto* sid=static_cast<const SID*>(ptr);
        if (sid->SubAuthorityCount>SID_MAX_SUB_AUTHORITIES) return false;
        const auto size=8U+sizeof(DWORD)*sid->SubAuthorityCount;
        return within(outer,extent,ptr,size)&&IsValidSid(ptr)&&GetLengthSid(ptr)==size;
    }
    // Verify exact user/SYSTEM allow-only access. Newly created placeholder
    // inherits these ACEs; an inherited ACL is accepted only for that role.
    // No ACL repair, privileges or settings changes.
    void acl(std::size_t i,bool directory,bool inherited=false) {
        const auto h=get(i);
        need(descriptor_==nullptr,Fault::owner);
        PSID owner{};PACL acl_ptr{};PSECURITY_DESCRIPTOR raw{};
        ++counts_.descriptors;
        descriptor_result_=GetSecurityInfo(h,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
            &owner,nullptr,&acl_ptr,nullptr,&raw);
        descriptor_=raw;
        if (descriptor_result_!=ERROR_SUCCESS||!descriptor_) unknown(Fault::security,i);
        SECURITY_DESCRIPTOR_CONTROL control{};DWORD version{};
        if (!IsValidSecurityDescriptor(descriptor_)||
            !GetSecurityDescriptorControl(descriptor_,&control,&version)) unknown(Fault::security,i);
        const auto n=GetSecurityDescriptorLength(descriptor_);
        if (n<sizeof(SECURITY_DESCRIPTOR_RELATIVE)||n>4096||
            (control&SE_SELF_RELATIVE)==0||!bounded_sid(descriptor_,n,owner)||
            !within(descriptor_,n,acl_ptr,sizeof(ACL))||acl_ptr->AclSize<sizeof(ACL)||
            !within(descriptor_,n,acl_ptr,acl_ptr->AclSize)||!IsValidAcl(acl_ptr)) unknown(Fault::security,i);
        bool good=EqualSid(owner,q_->user_.data())&&acl_ptr->AceCount==2&&
            (inherited?((control&SE_DACL_PROTECTED)==0):((control&SE_DACL_PROTECTED)!=0));
        bool seen_user=false,seen_system=false;
        for (DWORD k=0;k<acl_ptr->AceCount&&k<3;++k) {
            void* p{};
            if (!GetAce(acl_ptr,k,&p)||!within(acl_ptr,acl_ptr->AclSize,p,sizeof(ACE_HEADER)))
                unknown(Fault::security,i);
            const auto* header=static_cast<const ACE_HEADER*>(p);
            if (header->AceType!=ACCESS_ALLOWED_ACE_TYPE||
                header->AceSize<offsetof(ACCESS_ALLOWED_ACE,SidStart)+8||
                !within(acl_ptr,acl_ptr->AclSize,p,header->AceSize)) {good=false;break;}
            auto* a=static_cast<ACCESS_ALLOWED_ACE*>(p);
            auto sid=static_cast<PSID>(&a->SidStart);
            if (!bounded_sid(a,header->AceSize,sid))
                unknown(Fault::security,i);
            const BYTE flags=static_cast<BYTE>((directory?(OBJECT_INHERIT_ACE|CONTAINER_INHERIT_ACE):0)|
                                              (inherited?INHERITED_ACE:0));
            good=good&&header->AceFlags==flags&&a->Mask==FILE_ALL_ACCESS;
            if (EqualSid(sid,q_->user_.data())&&!seen_user) seen_user=true;
            else if (EqualSid(sid,system_.data())&&!seen_system) seen_system=true;
            else good=false;
        }
        // Retire descriptor only if its structure and raw owner were exact.
        descriptor_close_=LocalFree(descriptor_);
        if (descriptor_close_!=nullptr) unknown(Fault::retire,i);
        descriptor_=nullptr;++counts_.descriptor_closes;
        need(good&&seen_user&&seen_system,Fault::security);
    }
    std::size_t open(std::wstring_view p,Shape shape,DWORD access,DWORD share,
                     DWORD disposition,Security* security,bool no_data_reparse,bool absent=false) {
        const auto i=reserve(p,shape);
        CREATEFILE3_EXTENDED_PARAMETERS ex{};
        ex.dwSize=sizeof(ex);ex.dwFileAttributes=FILE_ATTRIBUTE_NORMAL;
        ex.dwFileFlags=FILE_FLAG_DISALLOW_PATH_REDIRECTS;
        if (no_data_reparse) ex.dwFileFlags|=FILE_FLAG_OPEN_REPARSE_POINT;
        if (shape==Shape::ordinary_dir||shape==Shape::root_after_register) ex.dwFileFlags|=FILE_FLAG_BACKUP_SEMANTICS;
        ex.lpSecurityAttributes=security?&security->sa:nullptr;
        const auto h=CreateFile3(slots_[i].name.c_str(),access,share,disposition,&ex);
        const DWORD e=h==INVALID_HANDLE_VALUE?GetLastError():ERROR_SUCCESS;
        bind(i,h,e,absent);return i;
    }
    void absent(std::wstring_view p,Shape shape) {
        const auto i=open(p,shape,FILE_READ_ATTRIBUTES,share_all,OPEN_EXISTING,nullptr,true,true);
        if (slots_[i].state!=OwnState::known_absent) unknown(Fault::identity,i);
    }
    std::size_t new_dir(std::wstring_view p) {
        repeat_parents();absent(p,Shape::ordinary_dir);
        Security security{};make_security(security,true);
        const auto i=reserve(p,Shape::ordinary_dir);
        const auto h=CreateDirectory2W(slots_[i].name.c_str(),dir_access,
            FILE_SHARE_READ|FILE_SHARE_WRITE,DIRECTORY_FLAGS_DISALLOW_PATH_REDIRECTS,&security.sa);
        const DWORD e=(h==INVALID_HANDLE_VALUE||h==nullptr)?GetLastError():ERROR_SUCCESS;
        bind(i,h,e,false);
        const auto m=mark(i);bind_id(i,m,true);acl(i,true);
        ++counts_.mutations;not_under_root(h);return i;
    }
    std::size_t reopen(std::wstring_view p,Shape shape,DWORD access,DWORD share,bool reparse,
                       const FILE_ID_INFO& prior,std::uint64_t prior64) {
        const auto i=open(p,shape,access,share,OPEN_EXISTING,nullptr,reparse);
        const auto m=mark(i);bind_id(i,m,false,&prior,prior64);return i;
    }
    void close(std::size_t i) {
        const auto raw=get(i);
        if (!slots_[i].bound) unknown(Fault::identity,i);
        static_cast<void>(mark(i));
        // Reserve retire before calling. Any uncertain return preserves raw.
        slots_[i].state=OwnState::unknown;
        if (!CloseHandle(raw)) unknown(Fault::retire,i);
        slots_[i].state=OwnState::retired;++counts_.retired;
    }
    // Exactly fixed expected filenames, no wildcard path or recursive scan.
    // Restart then continue one held directory view; stop at documented EOF.
    void roster(std::size_t i,std::initializer_list<std::wstring_view> expected) {
        static_cast<void>(mark(i));const auto raw=get(i);
        if (expected.size()>3) stop(Fault::roster);
        std::array<std::wstring_view,3> list{};std::copy(expected.begin(),expected.end(),list.begin());
        std::array<bool,3> seen{};bool dot=false,dotdot=false,done=false;
        alignas(FILE_ID_BOTH_DIR_INFO) std::array<std::byte,4096> buffer{};
        for (std::size_t call=0;call<4;++call) {
            buffer.fill(std::byte{});
            const auto cls=call==0?FileIdBothDirectoryRestartInfo:FileIdBothDirectoryInfo;
            const BOOL ok=GetFileInformationByHandleEx(raw,cls,buffer.data(),static_cast<DWORD>(buffer.size()));
            const DWORD err=ok?ERROR_SUCCESS:GetLastError();
            if (!ok) {need(err==ERROR_NO_MORE_FILES,Fault::roster);done=true;break;}
            std::size_t offset=0;
            for (std::size_t row=0;row<8;++row) {
                constexpr auto prefix=offsetof(FILE_ID_BOTH_DIR_INFO,FileName);
                need(offset<=buffer.size()-prefix,Fault::roster);
                FILE_ID_BOTH_DIR_INFO info{};std::memcpy(&info,buffer.data()+offset,prefix);
                need(info.FileNameLength>0&&info.FileNameLength%sizeof(wchar_t)==0&&
                    info.FileNameLength<=200*sizeof(wchar_t)&&
                    info.FileNameLength<=buffer.size()-offset-prefix,Fault::roster);
                std::array<wchar_t,201> chars{};
                std::memcpy(chars.data(),buffer.data()+offset+prefix,info.FileNameLength);
                const std::wstring_view name(chars.data(),info.FileNameLength/sizeof(wchar_t));
                if (name==L".") {need(!dot,Fault::roster);dot=true;}
                else if(name==L".."){need(!dotdot,Fault::roster);dotdot=true;}
                else {
                    std::size_t k=0;while(k<expected.size()&&name!=list[k])++k;
                    need(k<expected.size()&&!seen[k],Fault::roster);seen[k]=true;
                }
                if (!info.NextEntryOffset) break;
                need(info.NextEntryOffset>=prefix+info.FileNameLength&&info.NextEntryOffset%8==0&&
                    info.NextEntryOffset<=buffer.size()-offset-prefix&&row<7,Fault::roster);
                offset+=info.NextEntryOffset;
            }
        }
        need(done,Fault::roster);
        for (std::size_t k=0;k<expected.size();++k) need(seen[k],Fault::roster);
        static_cast<void>(mark(i));++counts_.rosters;
    }
    void seek(std::size_t i,std::size_t at) {
        LARGE_INTEGER off{},actual{};off.QuadPart=static_cast<LONGLONG>(at);
        if (!SetFilePointerEx(get(i),off,&actual,FILE_BEGIN)||actual.QuadPart!=off.QuadPart)
            unknown(Fault::io,i);
    }
    cg::Bytes read(std::size_t i,std::size_t offset,std::size_t length,bool eof) {
        need(length<=logical&&offset<=logical&&length<=logical-offset,Fault::shape);
        cg::Bytes out(length);
        seek(i,offset);DWORD n{};
        if (!ReadFile(get(i),out.data(),static_cast<DWORD>(out.size()),&n,nullptr)||n!=out.size())
            unknown(Fault::io,i);
        if (eof) {
            cg::Byte sentinel=17;DWORD last{};
            if (!ReadFile(get(i),&sentinel,1,&last,nullptr)||last!=0) unknown(Fault::io,i);
        }
        ++counts_.reads;return out;
    }
    ReadWitness read_twice(std::size_t i,std::size_t length,const cg::Digest& expected) {
        const auto m=mark(i);need(m.standard.EndOfFile.QuadPart==static_cast<LONGLONG>(length),Fault::shape);
        auto a=read(i,0,length,true),b=read(i,0,length,true);
        const auto after=mark(i);
        need(same_marker(m,after)&&a==b&&cg::sha256(cg::View(a))==expected,Fault::digest);
        return {i,m.id,m.legacy_id,m,std::move(a)};
    }
    VaultBody write_new(std::wstring_view path,cg::View body,const cg::Digest& expected) {
        need(body.size()>0&&body.size()<=logical&&cg::sha256(body)==expected,Fault::digest);
        repeat_parents();absent(path,Shape::plain_file);
        Security sec{};make_security(sec,false);
        const auto i=open(path,Shape::plain_file,writer_access,FILE_SHARE_READ,CREATE_NEW,&sec,true);
        auto m=mark(i);bind_id(i,m,true);
        need(m.standard.EndOfFile.QuadPart==0,Fault::shape);stream(i,0);acl(i,false);
        DWORD n{};++counts_.mutations;
        if (!WriteFile(get(i),body.data(),static_cast<DWORD>(body.size()),&n,nullptr)||n!=body.size())
            unknown(Fault::io,i);
        if (!FlushFileBuffers(get(i))) unknown(Fault::io,i);
        ++counts_.flushes;
        static_cast<void>(mark(i));stream(i,static_cast<LONGLONG>(body.size()));acl(i,false);
        const auto writer=read_twice(i,body.size(),expected);
        need(std::equal(body.begin(),body.end(),writer.body.begin()),Fault::digest);
        close(i);
        const auto c=reopen(path,Shape::plain_file,reader_access,FILE_SHARE_READ,true,m.id,m.legacy_id);
        stream(c,static_cast<LONGLONG>(body.size()));acl(c,false);
        auto cold=read_twice(c,body.size(),expected);
        need(writer.body==cold.body&&same_id(writer.id,cold.id)&&writer.legacy_id==cold.legacy_id,Fault::digest);
        close(c);
        return {std::wstring(path),m.id,m.legacy_id,
            {body.size(),expected,true,true,true,true,true,true},std::move(cold.body),cold.mark.standard.AllocationSize.QuadPart};
    }
    cg::Bytes repeat_vault(const VaultBody& v) {
        repeat_parents();
        const auto i=reopen(v.name,Shape::plain_file,reader_access,FILE_SHARE_READ,true,v.id,v.legacy_id);
        stream(i,static_cast<LONGLONG>(v.witness.extent));acl(i,false);
        auto fresh=read_twice(i,v.witness.extent,v.witness.sha);
        need(fresh.body==v.cold,Fault::digest);close(i);return std::move(fresh.body);
    }
    void dispose(std::size_t i) {
        // Only a known exact successful fixture may call this, never a HOLD.
        const auto h=get(i);static_cast<void>(mark(i));
        FILE_DISPOSITION_INFO disposition{};disposition.DeleteFile=TRUE;
        ++counts_.mutations;
        if (!SetFileInformationByHandle(h,FileDispositionInfo,&disposition,sizeof(disposition)))
            unknown(Fault::retire,i);
        // Deletion-pending is expected now; exact known raw close only, no
        // mark requiring NOT delete-pending after setting disposition.
        slots_[i].state=OwnState::unknown;
        if (!CloseHandle(h)) unknown(Fault::retire,i);
        slots_[i].state=OwnState::retired;++counts_.retired;
        absent(slots_[i].name,slots_[i].shape);
    }
    QualifiedScratch* q_{};
    const Clock::time_point deadline_;
    std::array<OwnSlot,64> slots_{};
    std::size_t used_{};
    alignas(DWORD) std::array<BYTE,SECURITY_MAX_SID_SIZE> system_{};
    PSECURITY_DESCRIPTOR descriptor_{};
    DWORD descriptor_result_{};
    HRESULT not_under_result_{E_UNEXPECTED};
    HLOCAL descriptor_close_{};
    bool unknown_{},stopped_{};
    Fault first_{Fault::none};
    LocalCounts counts_{};
};
} // namespace flitz::clean_local_cfapi_r0
