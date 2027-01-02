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

inline constexpr std::uint32_t attr_directory=0x00000010u;
inline constexpr std::uint32_t attr_device=0x00000040u;
inline constexpr std::uint32_t attr_normal=0x00000080u;
inline constexpr std::uint32_t attr_reparse=0x00000400u;
inline constexpr std::uint32_t attr_offline=0x00001000u;
inline constexpr std::uint32_t attr_encrypted=0x00004000u;
inline constexpr std::uint32_t attr_recall_open_or_ea=0x00040000u;
inline constexpr std::uint32_t attr_recall_data=0x00400000u;
inline constexpr std::uint32_t bad_directory_attributes=attr_reparse|attr_offline|
    attr_device|attr_normal|attr_encrypted|attr_recall_open_or_ea|attr_recall_data;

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

} // namespace flitz::clean_cfapi::directory_path
