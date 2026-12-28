// Original read-only current-caller hosted token metadata observation.
// No account, explicit caller token creation/modification or impersonation, child, mapping or CFAPI action.
// CheckTokenMembership(NULL) may use its documented temporary duplicate internally.
#include "../src/cfapi_standalone_transport.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {
namespace st = flitz::standalone_cfapi;
constexpr std::size_t sid_cap = 128;
constexpr std::size_t group_cap = 128;
constexpr std::size_t privilege_cap = 128;
constexpr std::size_t group_bytes = 32768;
constexpr std::size_t privilege_bytes = 4096;

bool luid_equal(const LUID& a, const LUID& b) {
    return a.HighPart == b.HighPart && a.LowPart == b.LowPart;
}
bool luid_nonzero(const LUID& a) {
    return a.HighPart != 0 || a.LowPart != 0;
}
bool stats_equal(const TOKEN_STATISTICS& a, const TOKEN_STATISTICS& b) {
    // ImpersonationLevel is not meaningful for the required primary token.
    return luid_equal(a.TokenId,b.TokenId) &&
        luid_equal(a.AuthenticationId,b.AuthenticationId) &&
        luid_equal(a.ModifiedId,b.ModifiedId) &&
        a.TokenType == b.TokenType && a.GroupCount == b.GroupCount &&
        a.PrivilegeCount == b.PrivilegeCount;
}
template<class T> T scalar(HANDLE h,TOKEN_INFORMATION_CLASS k,const char* why) {
    T out{};
    DWORD n = 0;
    st::win(GetTokenInformation(h,k,&out,static_cast<DWORD>(sizeof(out)),&n),why);
    st::need(n == sizeof(out),"TOKEN_SCALAR_EXTENT");
    return out;
}
template<std::size_t N> DWORD query(HANDLE h,TOKEN_INFORMATION_CLASS k,
        std::array<unsigned char,N>& data,const char* why) {
    data.fill(0);
    DWORD n = 0;
    st::win(GetTokenInformation(h,k,data.data(),static_cast<DWORD>(data.size()),&n),why);
    st::need(n > 0 && n <= data.size(),"TOKEN_QUERY_EXTENT");
    return n;
}
bool inside_sid(PSID sid,const unsigned char* b,DWORD n,std::size_t minimum) {
    const auto at = reinterpret_cast<std::uintptr_t>(sid);
    const auto begin = reinterpret_cast<std::uintptr_t>(b);
    if (!sid || at%alignof(DWORD)!=0 || at < begin || at-begin > n || at-begin < minimum ||
        n-(at-begin) < 8) return false;
    const auto* raw = reinterpret_cast<const unsigned char*>(sid);
    const auto bytes = std::size_t{8}+std::size_t{4}*raw[1];
    return raw[1] <= SID_MAX_SUB_AUTHORITIES && bytes <= sid_cap &&
        bytes <= n-(at-begin) && IsValidSid(sid) && GetLengthSid(sid) == bytes;
}
struct Owner {
    HANDLE h = INVALID_HANDLE_VALUE;
    bool attempted = false, acquired = false, absent = false;
    bool close_attempted = false, closed = false, unknown = false;
};
struct Owners { Owner pre_thread{}, process{}, post_thread{}; };
bool valid(HANDLE h) { return h != INVALID_HANDLE_VALUE && h != nullptr; }
bool retire(Owner& o) noexcept {
    if (!o.acquired || o.unknown || o.close_attempted || !valid(o.h)) return false;
    o.close_attempted=true;
    const HANDLE old=o.h;
    o.h=INVALID_HANDLE_VALUE;
    if (CloseHandle(old)==FALSE) { o.unknown=true; return false; }
    o.closed=true;
    return true;
}
void retire_known_on_hold(Owners& q) noexcept {
    // All slots preallocated; retire only a proven owned live token, once.
    // Unknown acquisition/retirement is sticky; never guess or retry.
    for(Owner* o : {&q.post_thread,&q.process,&q.pre_thread})
        if (o->acquired && !o->unknown && !o->close_attempted)
            (void)retire(*o);
}
bool all_known(const Owners& q) {
    for(const Owner* o : {&q.pre_thread,&q.process,&q.post_thread})
        if (o->attempted && (o->unknown || !(o->absent ||
            (o->acquired&&o->closed&&o->close_attempted)))) return false;
    return true;
}
void absent_thread(Owner& o) {
    st::need(!o.attempted&&!valid(o.h),"TOKEN_OWNER_STATE");
    o.attempted=true;
    const BOOL success=OpenThreadToken(GetCurrentThread(),TOKEN_QUERY,TRUE,&o.h);
    const DWORD error=success?ERROR_SUCCESS:GetLastError();
    if (success) {
        if (!valid(o.h)) {o.unknown=true;st::stop("TOKEN_THREAD_HANDLE");}
        o.acquired=true;
        st::need(retire(o),"TOKEN_THREAD_CLOSE");
        st::stop("TOKEN_THREAD_PRESENT");
    }
    if (valid(o.h)) {o.unknown=true;st::stop("TOKEN_THREAD_ACQUIRE_UNKNOWN");}
    if (error!=ERROR_NO_TOKEN) {o.unknown=true;st::stop("TOKEN_THREAD_UNKNOWN",error);}
    o.absent=true;
}
HANDLE open_process(Owner& o) {
    st::need(!o.attempted&&!valid(o.h),"TOKEN_OWNER_STATE");
    o.attempted=true;
    const BOOL success=OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&o.h);
    const DWORD error=success?ERROR_SUCCESS:GetLastError();
    if (!success || !valid(o.h)) {
        o.unknown=true;
        st::stop("TOKEN_OPEN",error);
    }
    o.acquired=true;
    return o.h;
}
enum class Admin : unsigned { absent, deny_only, enabled, disabled };
const char* admin_name(Admin a) {
    switch (a) {
      case Admin::absent: return "ABSENT";
      case Admin::deny_only: return "DENY_ONLY";
      case Admin::enabled: return "ENABLED";
      case Admin::disabled: return "DISABLED";
    }
    return "UNKNOWN";
}
struct GroupSummary { DWORD count = 0; Admin admin = Admin::absent; };
GroupSummary groups(HANDLE h,TOKEN_INFORMATION_CLASS k,PSID admin) {
    // Fixed bounded capacity; never allocate using a kernel-reported extent.
    alignas(TOKEN_GROUPS) std::array<unsigned char,group_bytes> buffer{};
    const DWORD n = query(h,k,buffer,"TOKEN_GROUPS_QUERY");
    st::need(n >= sizeof(DWORD),"TOKEN_GROUP_COUNT_EXTENT");
    DWORD count = 0;
    std::memcpy(&count,buffer.data(),sizeof(count));
    st::need(count <= group_cap,"TOKEN_GROUP_COUNT");
    GroupSummary out{count,Admin::absent};
    if (count == 0) {
        st::need(k == TokenRestrictedSids &&
            (n == sizeof(DWORD) || n == offsetof(TOKEN_GROUPS,Groups)),
            "TOKEN_EMPTY_GROUP_SHAPE");
        return out;
    }
    constexpr std::size_t base = offsetof(TOKEN_GROUPS,Groups);
    const auto table = base + static_cast<std::size_t>(count)*sizeof(SID_AND_ATTRIBUTES);
    st::need(table <= n,"TOKEN_GROUP_TABLE");
    std::array<PSID,group_cap> prior{};
    for (DWORD i=0;i<count;++i) {
        SID_AND_ATTRIBUTES row{};
        std::memcpy(&row,buffer.data()+base+
            static_cast<std::size_t>(i)*sizeof(row),sizeof(row));
        st::need(inside_sid(row.Sid,buffer.data(),n,table),"TOKEN_GROUP_SID");
        for (DWORD j=0;j<i;++j)
            st::need(!EqualSid(row.Sid,prior[j]),"TOKEN_GROUP_DUPLICATE");
        prior[i] = row.Sid;
        const bool deny = (row.Attributes&SE_GROUP_USE_FOR_DENY_ONLY) != 0;
        const bool enabled = (row.Attributes&SE_GROUP_ENABLED) != 0;
        st::need(!(deny&&enabled),"TOKEN_GROUP_FLAGS");
        if (EqualSid(row.Sid,admin)) {
            st::need(out.admin == Admin::absent,"TOKEN_ADMIN_DUPLICATE");
            out.admin = deny ? Admin::deny_only :
                enabled ? Admin::enabled : Admin::disabled;
        }
    }
    return out;
}
struct Privileges {
    DWORD count = 0, enabled = 0, enabled_notify = 0, high_assigned = 0, high_enabled = 0;
};
constexpr std::array<const wchar_t*,16> high_names{
    L"SeAssignPrimaryTokenPrivilege",L"SeTcbPrivilege",L"SeBackupPrivilege",
    L"SeRestorePrivilege",L"SeTakeOwnershipPrivilege",L"SeDebugPrivilege",
    L"SeLoadDriverPrivilege",L"SeImpersonatePrivilege",L"SeCreateTokenPrivilege",
    L"SeSecurityPrivilege",L"SeManageVolumePrivilege",L"SeRelabelPrivilege",
    L"SeTrustedCredManAccessPrivilege",L"SeSyncAgentPrivilege",
    L"SeSystemEnvironmentPrivilege",L"SeEnableDelegationPrivilege"
};
Privileges privileges(HANDLE h) {
    // Lookup only fixed privilege identifiers on the local system, not account names/SIDs.
    LUID notify{};
    st::win(LookupPrivilegeValueW(nullptr,L"SeChangeNotifyPrivilege",&notify),
        "TOKEN_NOTIFY_LUID");
    st::need(luid_nonzero(notify),"TOKEN_NOTIFY_ZERO");
    std::array<LUID,high_names.size()> high{};
    for (std::size_t i=0;i<high.size();++i) {
        st::win(LookupPrivilegeValueW(nullptr,high_names[i],&high[i]),
            "TOKEN_PRIVILEGE_LUID");
        st::need(luid_nonzero(high[i])&&!luid_equal(high[i],notify),"TOKEN_PRIVILEGE_ID");
        for (std::size_t j=0;j<i;++j)
            st::need(!luid_equal(high[i],high[j]),"TOKEN_PRIVILEGE_ALIAS");
    }
    alignas(TOKEN_PRIVILEGES) std::array<unsigned char,privilege_bytes> b{};
    const DWORD n = query(h,TokenPrivileges,b,"TOKEN_PRIVILEGES_QUERY");
    constexpr std::size_t base = offsetof(TOKEN_PRIVILEGES,Privileges);
    st::need(n >= base,"TOKEN_PRIVILEGES_EXTENT");
    Privileges out{};
    std::memcpy(&out.count,b.data(),sizeof(out.count));
    st::need(out.count <= privilege_cap &&
        base+static_cast<std::size_t>(out.count)*sizeof(LUID_AND_ATTRIBUTES) <= n,
        "TOKEN_PRIVILEGES_COUNT");
    std::array<LUID,privilege_cap> seen{};
    for (DWORD i=0;i<out.count;++i) {
        LUID_AND_ATTRIBUTES row{};
        std::memcpy(&row,b.data()+base+
            static_cast<std::size_t>(i)*sizeof(row),sizeof(row));
        st::need(luid_nonzero(row.Luid),"TOKEN_PRIVILEGE_ZERO");
        for (DWORD j=0;j<i;++j)
            st::need(!luid_equal(row.Luid,seen[j]),"TOKEN_PRIVILEGE_DUPLICATE");
        seen[i] = row.Luid;
        constexpr DWORD flags = SE_PRIVILEGE_ENABLED_BY_DEFAULT |
            SE_PRIVILEGE_ENABLED | SE_PRIVILEGE_REMOVED | SE_PRIVILEGE_USED_FOR_ACCESS;
        st::need((row.Attributes&~flags)==0,"TOKEN_PRIVILEGE_FLAGS");
        const bool active = (row.Attributes&SE_PRIVILEGE_ENABLED)!=0;
        st::need(!(active&&(row.Attributes&SE_PRIVILEGE_REMOVED)!=0),
            "TOKEN_PRIVILEGE_ACTIVE_REMOVED");
        if (active) ++out.enabled;
        if (active&&luid_equal(row.Luid,notify)) ++out.enabled_notify;
        if (std::any_of(high.begin(),high.end(),[&](const LUID& a){
            return luid_equal(a,row.Luid);})) {
            ++out.high_assigned;
            if (active) ++out.high_enabled;
        }
    }
    return out;
}
struct RestrictionShape { DWORD extent = 0; bool filtered = false; };
RestrictionShape restrictions(HANDLE h,unsigned char sentinel) {
    // Public docs still say DWORD; current Microsoft maintainer guidance says
    // BOOLEAN at DWORD-aligned pointer. This is diagnostic only, never a new
    // alias admission. Two different guards verify exactly the returned extent.
    alignas(DWORD) std::array<unsigned char,12> b{};
    b.fill(sentinel);
    DWORD n = 0;
    st::win(GetTokenInformation(h,TokenHasRestrictions,b.data()+4,4,&n),
        "TOKEN_FILTERED_QUERY");
    st::need(n==1||n==4,"TOKEN_FILTERED_EXTENT");
    for (std::size_t i=0;i<b.size();++i)
        if (i<4||i>=4+static_cast<std::size_t>(n))
            st::need(b[i]==sentinel,"TOKEN_FILTERED_GUARD");
    DWORD value = 0;
    if (n==1) value = b[4]; // never interpret unreturned bytes
    else std::memcpy(&value,b.data()+4,sizeof(value));
    st::need(value<=1,"TOKEN_FILTERED_VALUE");
    return {n,value!=0};
}
struct Identity { bool service = false; bool owner_is_user = false; };
Identity identity(HANDLE h) {
    alignas(TOKEN_USER) std::array<unsigned char,512> user{};
    DWORD n = query(h,TokenUser,user,"TOKEN_USER_QUERY");
    st::need(n >= sizeof(TOKEN_USER),"TOKEN_USER_EXTENT");
    TOKEN_USER u{};
    std::memcpy(&u,user.data(),sizeof(u));
    st::need(inside_sid(u.User.Sid,user.data(),n,sizeof(u)),"TOKEN_USER_SID");
    alignas(TOKEN_OWNER) std::array<unsigned char,512> owner{};
    n = query(h,TokenOwner,owner,"TOKEN_OWNER_QUERY");
    st::need(n >= sizeof(TOKEN_OWNER),"TOKEN_OWNER_EXTENT");
    TOKEN_OWNER o{};
    std::memcpy(&o,owner.data(),sizeof(o));
    st::need(inside_sid(o.Owner,owner.data(),n,sizeof(o)),"TOKEN_OWNER_SID");
    return {IsWellKnownSid(u.User.Sid,WinLocalSystemSid) ||
        IsWellKnownSid(u.User.Sid,WinLocalServiceSid) ||
        IsWellKnownSid(u.User.Sid,WinNetworkServiceSid),
        EqualSid(u.User.Sid,o.Owner)!=FALSE};
}
DWORD integrity(HANDLE h) {
    alignas(TOKEN_MANDATORY_LABEL) std::array<unsigned char,512> b{};
    const DWORD n = query(h,TokenIntegrityLevel,b,"TOKEN_INTEGRITY_QUERY");
    st::need(n >= sizeof(TOKEN_MANDATORY_LABEL),"TOKEN_INTEGRITY_EXTENT");
    TOKEN_MANDATORY_LABEL row{};
    std::memcpy(&row,b.data(),sizeof(row));
    st::need(inside_sid(row.Label.Sid,b.data(),n,sizeof(row))&&
        *GetSidSubAuthorityCount(row.Label.Sid)==1,"TOKEN_INTEGRITY_SID");
    const SID_IDENTIFIER_AUTHORITY authority=SECURITY_MANDATORY_LABEL_AUTHORITY;
    st::need(std::memcmp(GetSidIdentifierAuthority(row.Label.Sid),&authority,
        sizeof(authority))==0,"TOKEN_INTEGRITY_AUTHORITY");
    return *GetSidSubAuthority(row.Label.Sid,0);
}
const char* integrity_class(DWORD level) {
    if (level==SECURITY_MANDATORY_MEDIUM_RID) return "MEDIUM";
    if (level<SECURITY_MANDATORY_MEDIUM_RID) return "BELOW_MEDIUM";
    if (level>=SECURITY_MANDATORY_HIGH_RID) return "HIGH_OR_ABOVE";
    return "MEDIUM_OTHER";
}
int observe(int argc,Owners& owners) {
    st::need(argc==1,"TOKEN_ARGC");
    st::need(st::env(L"GITHUB_ACTIONS")==L"true" &&
        st::env(L"RUNNER_ENVIRONMENT")==L"github-hosted" &&
        st::env(L"GITHUB_REPOSITORY")==L"strmt7/FlitzFS" &&
        st::env(L"RUNNER_OS")==L"Windows" &&
        st::env(L"RUNNER_ARCH")==L"X64","TOKEN_HOSTED_SCOPE");
    absent_thread(owners.pre_thread);
    const HANDLE h=open_process(owners.process);
    const auto first=scalar<TOKEN_STATISTICS>(h,TokenStatistics,"TOKEN_STATS_FIRST");
    st::need(first.TokenType==TokenPrimary&&luid_nonzero(first.AuthenticationId)&&
        luid_nonzero(first.TokenId)&&luid_nonzero(first.ModifiedId),"TOKEN_STATS_SHAPE");
    const auto id=identity(h);
    const DWORD level=integrity(h);
    const DWORD session=scalar<DWORD>(h,TokenSessionId,"TOKEN_SESSION");
    const auto elev=scalar<TOKEN_ELEVATION>(h,TokenElevation,"TOKEN_ELEVATION");
    const auto type=scalar<TOKEN_ELEVATION_TYPE>(h,TokenElevationType,"TOKEN_TYPE");
    const DWORD ui=scalar<DWORD>(h,TokenUIAccess,"TOKEN_UI");
    const DWORD container=scalar<DWORD>(h,TokenIsAppContainer,"TOKEN_CONTAINER");
    const auto mandatory=scalar<TOKEN_MANDATORY_POLICY>(h,TokenMandatoryPolicy,"TOKEN_POLICY");
    st::need(elev.TokenIsElevated<=1&&type>=TokenElevationTypeDefault&&
        type<=TokenElevationTypeLimited&&ui<=1&&container<=1,"TOKEN_BOOLEAN_SHAPE");
    st::need((mandatory.Policy&~(TOKEN_MANDATORY_POLICY_NO_WRITE_UP|
        TOKEN_MANDATORY_POLICY_NEW_PROCESS_MIN))==0,"TOKEN_POLICY_SHAPE");
    alignas(DWORD) std::array<unsigned char,SECURITY_MAX_SID_SIZE> admin{};
    DWORD admin_size=static_cast<DWORD>(admin.size());
    st::win(CreateWellKnownSid(WinBuiltinAdministratorsSid,nullptr,
        admin.data(),&admin_size),"TOKEN_ADMIN_SID");
    st::need(admin_size<=admin.size()&&inside_sid(admin.data(),admin.data(),
        admin_size,0)&&GetLengthSid(admin.data())==admin_size,"TOKEN_ADMIN_SID_SHAPE");
    const auto main_groups=groups(h,TokenGroups,admin.data());
    const auto restricted=groups(h,TokenRestrictedSids,admin.data());
    BOOL effective=FALSE;
    // Documented NULL form can internally duplicate the primary token for the membership test.
    // The caller neither creates nor impersonates a token explicitly.
    st::win(CheckTokenMembership(nullptr,admin.data(),&effective),"TOKEN_ADMIN_EFFECTIVE");
    st::need(effective==TRUE||effective==FALSE,"TOKEN_ADMIN_EFFECTIVE_SHAPE");
    const auto rights=privileges(h);
    const auto a=restrictions(h,0xa5);
    const auto b=restrictions(h,0x5a);
    st::need(a.extent==b.extent&&a.filtered==b.filtered,"TOKEN_FILTERED_REPEAT");
    const auto last=scalar<TOKEN_STATISTICS>(h,TokenStatistics,"TOKEN_STATS_LAST");
    st::need(stats_equal(first,last)&&first.GroupCount==main_groups.count&&
        first.PrivilegeCount==rights.count&&rights.enabled_notify<=rights.enabled,
        "TOKEN_STATS_REPEAT");
    st::need(retire(owners.process),"TOKEN_PROCESS_CLOSE");
    absent_thread(owners.post_thread);
    st::need(all_known(owners),"TOKEN_OWNER_RETIRE");
    const bool common=!id.service&&session!=0&&elev.TokenIsElevated==0&&
        level==SECURITY_MANDATORY_MEDIUM_RID&&ui==0&&container==0&&!effective&&
        (mandatory.Policy&TOKEN_MANDATORY_POLICY_NO_WRITE_UP)!=0&&rights.high_enabled==0&&
        rights.enabled==rights.enabled_notify;
    const bool ordinary=common&&type==TokenElevationTypeDefault&&
        main_groups.admin==Admin::absent&&!a.filtered&&restricted.count==0&&
        rights.high_assigned==0;
    const bool filtered=common&&type==TokenElevationTypeLimited&&
        main_groups.admin==Admin::deny_only&&a.filtered;
    const char* cls=ordinary?"PREEXISTING_ORDINARY_SHAPE":
        filtered?"PREEXISTING_FILTERED_ADMIN_SHAPE":"ADMIN_OR_OTHER_SHAPE";
    std::printf("FLITZ_CFAPI_CALLER_TOKEN_METADATA_R1 OBSERVED class=%s "
        "type=%u elevated=%u integrity=%s nonzero_session=%u service=%u "
        "user_default_owner=%u groups=%u admin_group=%s effective_admin=%u "
        "restricted_groups=%u filtered=%u filtered_extent=%u ui_access=%u appcontainer=%u "
        "policy_no_write_up=%u privilege_count=%u enabled=%u enabled_notify=%u "
        "high_assigned=%u high_enabled=%u stats_same=1 thread_absent=1 known_token_close=1 "
        "account_provenance=UNASSESSED alias_authority=NO mapping=NO cfapi=NO child=NO mutation=NO explicit_token_create=NO explicit_impersonation=NO owner_data=NO\n",
        cls,static_cast<unsigned>(type),static_cast<unsigned>(elev.TokenIsElevated),
        integrity_class(level),session?1u:0u,id.service?1u:0u,id.owner_is_user?1u:0u,
        static_cast<unsigned>(main_groups.count),admin_name(main_groups.admin),effective?1u:0u,
        static_cast<unsigned>(restricted.count),a.filtered?1u:0u,static_cast<unsigned>(a.extent),
        static_cast<unsigned>(ui),static_cast<unsigned>(container),
        (mandatory.Policy&TOKEN_MANDATORY_POLICY_NO_WRITE_UP)?1u:0u,
        static_cast<unsigned>(rights.count),static_cast<unsigned>(rights.enabled),
        static_cast<unsigned>(rights.enabled_notify),static_cast<unsigned>(rights.high_assigned),
        static_cast<unsigned>(rights.high_enabled));
    return 0;
}
} // namespace
int main(int argc,char**) {
    Owners owners{}; // owns every token slot before any acquisition
    try { return observe(argc,owners); }
    catch (const st::Failure& e) {
        retire_known_on_hold(owners);
        std::printf("FLITZ_CFAPI_CALLER_TOKEN_METADATA_R1 HOLD phase=%s code=0x%08lx "
            "alias_authority=NO mapping=NO cfapi=NO child=NO mutation=NO explicit_token_create=NO explicit_impersonation=NO no_successor=1 "
            "owner_retire_known=%u\n",e.phase,static_cast<unsigned long>(e.code),
            all_known(owners)?1u:0u);
        return 78;
    } catch (...) {
        retire_known_on_hold(owners);
        std::printf("FLITZ_CFAPI_CALLER_TOKEN_METADATA_R1 HOLD phase=UNEXPECTED "
            "alias_authority=NO mapping=NO cfapi=NO child=NO mutation=NO explicit_token_create=NO explicit_impersonation=NO no_successor=1 "
            "owner_retire_known=%u\n",all_known(owners)?1u:0u);
        return 78;
    }
}
