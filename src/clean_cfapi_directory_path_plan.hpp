#pragma once
// Original portable CFAPI directory path/metadata geometry only. The numeric
// values are documented Windows SDK values; the native adapter separately
// statically rejoins each constant to its actual SDK. No OS, filesystem,
// placeholder registration, owner, API call or physical path contact.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace flitz::clean_cfapi::directory_path {

inline constexpr std::size_t directory_handle_cap=32;
inline constexpr std::uint32_t file_type_disk=0x00000001u;
// Exact observed non-pinned state for the original disposable clean
// placeholder fixture. An unpin request is not proof of dehydration;
// hydration/range/content/USN/retirement authority remains separate.
inline constexpr std::uint32_t pin_unspecified=0u;
inline constexpr std::uint32_t pin_pinned=1u;
inline constexpr std::uint32_t pin_unpinned=2u;
inline constexpr std::uint32_t pin_excluded=3u;
inline constexpr std::uint32_t pin_inherit=4u;
[[nodiscard]] constexpr bool known_nonpinned_fixture_state(std::uint32_t state) noexcept {
    return state==pin_unspecified||state==pin_unpinned;
}
// Positive per-file USN relation only. A floor permits normal journal
// advancement across handle close/registration transitions; it is not an
// equality substitute within one held read or a change-journal epoch proof.
enum class FixtureUsnRelation : std::uint8_t { exact, at_least };
inline constexpr std::uint64_t fixture_usn_max=0x7fffffffffffffffULL;
[[nodiscard]] constexpr bool fixture_usn_matches(std::uint64_t prior,std::uint64_t observed,
    FixtureUsnRelation relation) noexcept {
    if(prior==0||observed==0||prior>fixture_usn_max||observed>fixture_usn_max)return false;
    switch(relation) {
    case FixtureUsnRelation::exact:return prior==observed;
    case FixtureUsnRelation::at_least:return prior<=observed;
    }
    return false;
}
inline constexpr std::uint32_t attr_directory=0x00000010u;
inline constexpr std::uint32_t attr_device=0x00000040u;
inline constexpr std::uint32_t attr_normal=0x00000080u;
inline constexpr std::uint32_t attr_reparse=0x00000400u;
inline constexpr std::uint32_t attr_offline=0x00001000u;
inline constexpr std::uint32_t attr_encrypted=0x00004000u;
inline constexpr std::uint32_t attr_recall_open_or_ea=0x00040000u;
inline constexpr std::uint32_t attr_recall_data=0x00400000u;
inline constexpr std::uint32_t bad_ordinary_attributes=attr_reparse|attr_offline|
    attr_device|attr_encrypted|attr_recall_open_or_ea|attr_recall_data;
inline constexpr std::uint32_t bad_directory_attributes=bad_ordinary_attributes|attr_normal;

// Only the documented disk-file type may proceed to ordinary metadata.
// A disk directory handle can proceed too; character, pipe, remote/unknown
// type codes cannot. This is not a standalone device/path/identity proof.
[[nodiscard]] constexpr bool ordinary_disk_type(std::uint32_t type) noexcept {
    return type==file_type_disk;
}
[[nodiscard]] constexpr bool classify_ordinary_metadata(std::uint32_t type,
        std::uint32_t attrs,bool standard_directory,bool requested_directory) noexcept {
    return ordinary_disk_type(type)&&standard_directory==requested_directory&&
        ((attrs&attr_directory)!=0)==requested_directory&&
        (attrs&bad_ordinary_attributes)==0&&
        ((attrs&attr_normal)==0||attrs==attr_normal);
}

inline constexpr std::uint32_t state_placeholder=0x00000001u;
inline constexpr std::uint32_t state_sync_root=0x00000002u;
inline constexpr std::uint32_t state_essential_property=0x00000004u;
inline constexpr std::uint32_t state_in_sync=0x00000008u;
inline constexpr std::uint32_t state_partial=0x00000010u;
inline constexpr std::uint32_t state_partially_on_disk=0x00000020u;
inline constexpr std::uint32_t state_invalid=0xffffffffu;
inline constexpr std::uint32_t required_cloud_root_state=state_placeholder|state_sync_root;
inline constexpr std::uint32_t permitted_cloud_root_state=required_cloud_root_state|
    state_essential_property|state_in_sync;

inline constexpr std::array<std::uint32_t,16> cloud_tags{
    0x9000001Au,0x9000101Au,0x9000201Au,0x9000301Au,
    0x9000401Au,0x9000501Au,0x9000601Au,0x9000701Au,
    0x9000801Au,0x9000901Au,0x9000A01Au,0x9000B01Au,
    0x9000C01Au,0x9000D01Au,0x9000E01Au,0x9000F01Au
};

enum class DirectoryKind : std::uint8_t { refused, ordinary, cloud_root_candidate };
[[nodiscard]] constexpr bool cloud_directory_tag(std::uint32_t tag) noexcept {
    for(const auto candidate:cloud_tags)if(candidate==tag)return true;
    return false;
}
[[nodiscard]] constexpr DirectoryKind classify_directory_metadata(
        std::uint32_t attrs,std::uint32_t tag,std::uint32_t state,bool allow_cloud) noexcept {
    if((attrs&attr_directory)==0||(attrs&(bad_directory_attributes&~attr_reparse))!=0)
        return DirectoryKind::refused;
    // Without the reparse attribute the raw tag is not defined and no Cloud
    // Files state was observed. This is only an ordinary path candidate.
    if((attrs&attr_reparse)==0)return DirectoryKind::ordinary;
    if(!allow_cloud||!cloud_directory_tag(tag)||
        (state&required_cloud_root_state)!=required_cloud_root_state||
        (state&~permitted_cloud_root_state)!=0)
        return DirectoryKind::refused;
    return DirectoryKind::cloud_root_candidate;
}

[[nodiscard]] inline bool local_drive_prefix(std::wstring_view p) noexcept {
    return p.size()>=3&&p[1]==L':'&&p[2]==L'\\'&&
        ((p[0]>=L'A'&&p[0]<=L'Z')||(p[0]>=L'a'&&p[0]<=L'z'));
}
[[nodiscard]] inline bool reserved_dos_component(std::wstring_view component) noexcept {
    auto stem=component.substr(0,component.find(L'.'));
    // Conservatively reject reserved ASCII bases even with surrounding
    // spaces before an extension; no generic Win32 normalization is claimed.
    while(!stem.empty()&&stem.front()==L' ')stem.remove_prefix(1);
    while(!stem.empty()&&stem.back()==L' ')stem.remove_suffix(1);
    if(stem.size()!=3&&stem.size()!=4)return false;
    std::array<wchar_t,4> upper{};
    for(std::size_t i=0;i<stem.size();++i)
        upper[i]=stem[i]>=L'a'&&stem[i]<=L'z'?static_cast<wchar_t>(stem[i]-L'a'+L'A'):stem[i];
    const std::wstring_view name(upper.data(),stem.size());
    return name==L"CON"||name==L"PRN"||name==L"AUX"||name==L"NUL"||
        (name.size()==4&&(name.substr(0,3)==L"COM"||name.substr(0,3)==L"LPT")&&
         name[3]>=L'1'&&name[3]<=L'9');
}
[[nodiscard]] inline bool local_name(std::wstring_view p) noexcept {
    if(p.size()<4||p.size()>180||!local_drive_prefix(p))return false;
    std::size_t begin=3,depth=0;
    while(begin<p.size()){
        auto end=p.find(L'\\',begin);if(end==std::wstring_view::npos)end=p.size();
        if(end==begin||p[end-1]==L'.'||p[end-1]==L' '||++depth>31)return false;
        for(auto j=begin;j<end;++j){
            wchar_t c=p[j];if(!((c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z')||
                (c>=L'0'&&c<=L'9')||c==L'_'||c==L'-'||c==L'.'||c==L' '))return false;
        }
        if(reserved_dos_component(std::wstring_view(p).substr(begin,end-begin)))return false;
        begin=end+1;
    }
    return p.back()!=L'\\';
}

// Exact finite lexical prefix walk. False means no callback was contacted.
// A caller's throwing prior-name/held-owner rejoin or append is propagated
// without any successor; no native authority or cleanup is synthesized.
template<class Repeat,class Append>
[[nodiscard]] bool walk_local_directory_prefixes(const std::wstring& path,Repeat& rejoin,Append& append) {
    if(!local_name(path))return false;
    std::size_t at=3;
    while(at<path.size()){
        auto end=path.find(L'\\',at);if(end==std::wstring::npos)end=path.size();
        rejoin();
        append(path.substr(0,end));
        rejoin();
        at=end+1;
    }
    return true;
}

// Checked one-shot retirement evidence; only the caller's independently
// acquired, still-owned slots can be submitted. Unknown retirement is sticky.
struct RetirementEvidence {
    std::size_t unknown_attempts{};
    std::size_t known_owned_residual{};
};

// The action cannot retire or transfer the slot until its final successful
// result. On refusal, retire once; a retirement exception supersedes a
// previously known qualification refusal. Successful transfer/checked close
// is explicit, never a silent exception-swallowing destructor.
template<class Action,class Retire>
decltype(auto) qualify_owned_or_retire(Action& action,Retire& retire) {
    try{return action();}
    catch(...){retire();throw;}
}

// Call only inside the catch of an active local prefix owner. That owner has
// already bounded its distinct independently acquired slots to directory_handle_cap.
// Close each original slot at most once, reverse acquisition order. A checked
// close must invalidate its slot before contact. Stop on the first additional
// failure, retaining the first earlier unknown and the untouched known residual.
// This is cleanup only: no path, body, callback, or borrowed handle contact.
template<class Failure,class Slots,class Retire>
[[noreturn]] void retire_owned_prefix_after_failure(Slots& owned,Retire& retire) {
    const auto cleanup=[&](const Failure* prior){
        std::size_t remaining=owned.size();
        try{while(remaining!=0)retire(owned[--remaining]);}
        catch(const Failure& failure){
            Failure terminal=failure;
            terminal.retirement.known_owned_residual+=remaining;
            if(prior&&prior->retirement.unknown_attempts!=0){
                Failure first=*prior;
                first.retirement.unknown_attempts+=terminal.retirement.unknown_attempts;
                first.retirement.known_owned_residual+=terminal.retirement.known_owned_residual;
                throw first;
            }
            throw terminal;
        }
    };
    try{throw;}
    catch(const Failure& original){cleanup(&original);throw;}
    catch(...){cleanup(nullptr);throw;}
}

} // namespace flitz::clean_cfapi::directory_path
