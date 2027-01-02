// Original disposable hosted CFAPI writeback/recovery proof, not a product mount.
// No remote service, supplied path, shell integration, driver install or volume creation.
#include "cfapi_standalone_transport.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <string>
#include <vector>

namespace {
using namespace flitz::standalone_cfapi;
constexpr DWORD runs = 64;
constexpr DWORD run_length = logical / runs;
constexpr DWORD encoded = 8 + 3 * runs;
constexpr wchar_t file_name[] = L"payload.bin";
constexpr wchar_t owner_name[] = L"FlitzFS disposable hosted CFAPI writeback proof";
constexpr wchar_t provider_version[] = L"1";
constexpr std::array<unsigned char, 8> magic{70,76,73,84,90,82,76,49};
using Packed = std::array<unsigned char, encoded>;
using Identity = std::array<unsigned char,64>;
using ObjectId = std::array<unsigned char,16>;
unsigned char value(DWORD i,unsigned generation=0) {
    return static_cast<unsigned char>(((37u*i + 19u + 11u*(i % 7u)) & 255u)^
        ((generation==1&&i>=8&&i<12)?165u:0u));
}
Packed pack(unsigned generation=0) {
    need(generation<=1,"CODEC_GENERATION");
    Packed p{};
    std::copy(magic.begin(), magic.end(), p.begin());
    for (DWORD i=0; i<runs; ++i) {
        const DWORD at=8+3*i;
        p[at]=static_cast<unsigned char>(run_length & 255u);
        p[at+1]=static_cast<unsigned char>(run_length >> 8u);
        p[at+2]=value(i,generation);
    }
    return p;
}
bool decode(const Packed& p, Body& b,unsigned generation=0) {
    if(generation>1||!std::equal(magic.begin(),magic.end(),p.begin())) return false;
    DWORD out=0;
    for (DWORD i=0; i<runs; ++i) {
        const DWORD at=8+3*i;
        const DWORD n=static_cast<DWORD>(p[at]) | (static_cast<DWORD>(p[at+1])<<8u);
        if(n!=run_length||n>logical-out||p[at+2]!=value(i,generation))return false;
        std::fill_n(b.begin()+out,n,p[at+2]);out+=n;
    }
    return out==logical;
}
bool expected(const Body& b,unsigned generation=0) {
    if(generation>1)return false;
    for(DWORD i=0;i<logical;++i)if(b[i]!=value(i/run_length,generation))return false;
    return true;
}
enum class FetchReason : unsigned {
    pending=0,accepted,identity,range,active_cap,cap,deadline,bad,phase,process_missing,process_extent,process_pid,backing,
    post_read_bad,post_read_deadline,transfer,post_transfer_bad,post_transfer_deadline,exception
};
struct FetchDiagnostic {
    std::atomic<unsigned> entered{0},done{0},phase{0},generation{0},active{0},owns{0},bounded{0};
    std::atomic<unsigned> reason{0},data_attempt{0},negative_attempt{0};
    std::atomic<LONGLONG> off{0},len{0};
    std::atomic<DWORD> data_hr{0},negative_hr{0};
};
const char* fetch_reason(unsigned code) {
    switch(static_cast<FetchReason>(code)){
        case FetchReason::pending:return "PENDING";
        case FetchReason::accepted:return "ACCEPTED";
        case FetchReason::identity:return "IDENTITY";
        case FetchReason::range:return "RANGE";
        case FetchReason::active_cap:return "ACTIVE_CAP";
        case FetchReason::cap:return "CAP";
        case FetchReason::deadline:return "DEADLINE";
        case FetchReason::bad:return "PRIOR_BAD";
        case FetchReason::phase:return "PHASE";
        case FetchReason::process_missing:return "PROCESS_INFO_MISSING";
        case FetchReason::process_extent:return "PROCESS_INFO_EXTENT";
        case FetchReason::process_pid:return "PROCESS_PID";
        case FetchReason::backing:return "BACKING";
        case FetchReason::post_read_bad:return "POST_READ_BAD";
        case FetchReason::post_read_deadline:return "POST_READ_DEADLINE";
        case FetchReason::transfer:return "TRANSFER";
        case FetchReason::post_transfer_bad:return "POST_TRANSFER_BAD";
        case FetchReason::post_transfer_deadline:return "POST_TRANSFER_DEADLINE";
        case FetchReason::exception:return "EXCEPTION";
        default:return "INVALID";
    }
}
struct State {
    const ULONGLONG born=GetTickCount64();
    const DWORD pid=GetCurrentProcessId();
    std::atomic<unsigned> active{0},calls{0},accepted{0},cancelled{0},phase{0};
    std::atomic<bool> bad{false};
    std::atomic<LONGLONG> fileid{0},rootid{0};
    std::atomic<bool> connection_ready{false};
    std::atomic<DWORD> callback_hr{0};
    std::array<FetchDiagnostic,8> fetch_diagnostics{};
    std::array<unsigned char,32> root_identity{};
    ObjectId object_id{};
    std::array<Identity,2> identities{};
    std::atomic<unsigned> generation{0};std::atomic<bool> next_ready{false};
    HANDLE backing=INVALID_HANDLE_VALUE,next_backing=INVALID_HANDLE_VALUE;
    std::array<HANDLE,8> callback_backings{},next_callback_backings{};
    Mark backing_mark{},next_mark{};Digest backing_hash{},next_hash{};
    bool dirty_written=false,vault_committed=false,identity_update_attempted=false,identity_switched=false,clean_confirmed=false,reclaim_attempted=false;
    bool registered=false,connected=false,unregistered=false;
    // Separate synthetic metadata control; no durable authority or exclusion claim.
    bool metadata_attempted=false,metadata_created=false,metadata_natural=false;
    bool metadata_process_owners_closed=false,metadata_image_closed=false,metadata_child_done=false;
    unsigned metadata_child_class=0,metadata_checks=0;
    CF_CONNECTION_KEY key{};
    bool time() const {const auto now=GetTickCount64();return now>=born&&now-born<120000;}
};
void tick(const State& q){need(q.time()&&!q.bad.load(),"DEADLINE_OR_CALLBACK");}
bool read_packed_on(const State& q,HANDLE held,Packed& p,Body& b,unsigned g=0) {
    if(g>1||held==INVALID_HANDLE_VALUE||held==nullptr)return false;
    const Mark& mark=g==0?q.backing_mark:q.next_mark;
    if(!stable(mark,ordinary(held,false,encoded)))return false;
    if(!SetFilePointerEx(held,li(0),nullptr,FILE_BEGIN)||
        !exact_read(held,p.data(),encoded))return false;
    return p==pack(g)&&decode(p,b,g)&&expected(b,g)&&stable(mark,ordinary(held,false,encoded));
}
bool read_packed(State& q,Packed& p,Body& b) {
    return read_packed_on(q,q.backing,p,b);
}
bool request_identity(const State& q,const CF_CALLBACK_INFO* i,unsigned g) {
    return g<=1&&i&&i->StructSize>=sizeof(CF_CALLBACK_INFO)&&i->CallbackContext==&q&&
        q.connection_ready.load()&&(g==0||q.next_ready.load())&&std::memcmp(&i->ConnectionKey,&q.key,sizeof(q.key))==0&&
        i->FileId.QuadPart!=0&&i->FileId.QuadPart==q.fileid.load()&&
        i->SyncRootFileId.QuadPart!=0&&i->SyncRootFileId.QuadPart==q.rootid.load()&&
        i->FileSize.QuadPart==logical&&i->FileIdentity&&i->FileIdentityLength==q.identities[g].size()&&
        std::memcmp(i->FileIdentity,q.identities[g].data(),q.identities[g].size())==0&&
        i->SyncRootIdentity&&i->SyncRootIdentityLength==q.root_identity.size()&&
        std::memcmp(i->SyncRootIdentity,q.root_identity.data(),q.root_identity.size())==0;
}
void CALLBACK fetch(const CF_CALLBACK_INFO* i,const CF_CALLBACK_PARAMETERS* p) {
    if(!i||i->StructSize<sizeof(CF_CALLBACK_INFO)||!i->CallbackContext)return;
    auto& q=*static_cast<State*>(i->CallbackContext);
    const auto active=q.active.fetch_add(1);const auto count=q.calls.fetch_add(1);
    auto* diagnostic=count<q.fetch_diagnostics.size()?&q.fetch_diagnostics[count]:nullptr;
    const unsigned g=q.generation.load();
    bool owns=request_identity(q,i,g),ok=false,sent=false;Range r{};
    const bool bounded=requested(p,r);
    FetchReason cause=FetchReason::pending;
    try {
        // Preserve the exact old admission ordering, with at most eight separate backing readers.
        // Each atomic ordinal owns one fixed holder for its sole read; no shared offset or lock through CfExecute.
        // No callback logs until the owner observes atomics. Do not retain native callback pointers.
        // Cancel stays sticky; a race at the last check/transfer is not a no-transfer guarantee.
        const auto phase=q.phase.load();
        if(diagnostic){
            diagnostic->phase.store(phase);diagnostic->generation.store(g);diagnostic->active.store(std::min(active,8u));
            diagnostic->owns.store(owns?1u:0u);diagnostic->bounded.store(bounded?1u:0u);
            if(bounded){diagnostic->off.store(r.off);diagnostic->len.store(r.len);}
            diagnostic->entered.store(1);
        }
        if(!owns)cause=FetchReason::identity;
        else if(!bounded)cause=FetchReason::range;
        else if(active>=8)cause=FetchReason::active_cap;
        else if(count>=8)cause=FetchReason::cap;
        else if(!q.time())cause=FetchReason::deadline;
        else if(q.bad.load())cause=FetchReason::bad;
        else if(phase<1||phase>3)cause=FetchReason::phase;
        else if(!i->ProcessInfo)cause=FetchReason::process_missing;
        else if(i->ProcessInfo->StructSize<offsetof(CF_PROCESS_INFO,ProcessId)+sizeof(i->ProcessInfo->ProcessId))cause=FetchReason::process_extent;
        else if(i->ProcessInfo->ProcessId!=q.pid)cause=FetchReason::process_pid;
        else {
            Packed z{};Body body{};
            const HANDLE reader=g==0?q.callback_backings[count]:q.next_callback_backings[count];
            if(!read_packed_on(q,reader,z,body,g))cause=FetchReason::backing;
            else if(q.bad.load()||q.generation.load()!=g)cause=FetchReason::post_read_bad;
            else if(!q.time())cause=FetchReason::post_read_deadline;
            else {
                sent=true;if(diagnostic)diagnostic->data_attempt.store(1);
                const HRESULT hr=transfer(*i,&body,r);q.callback_hr.store(static_cast<DWORD>(hr));
                if(diagnostic)diagnostic->data_hr.store(static_cast<DWORD>(hr));
                if(hr!=S_OK)cause=FetchReason::transfer;
                else if(q.bad.load())cause=FetchReason::post_transfer_bad;
                else if(!q.time())cause=FetchReason::post_transfer_deadline;
                else {ok=true;cause=FetchReason::accepted;q.accepted.fetch_add(1);}
            }
        }
    }catch(...){cause=FetchReason::exception;q.bad.store(true);}
    if(!ok){q.bad.store(true);if(owns&&bounded&&!sent){
        if(diagnostic)diagnostic->negative_attempt.store(1);
        const auto hr=static_cast<DWORD>(transfer(*i,nullptr,r));q.callback_hr.store(hr);
        if(diagnostic)diagnostic->negative_hr.store(hr);
    }}
    if(diagnostic){diagnostic->reason.store(static_cast<unsigned>(cause));diagnostic->done.store(1);}
    q.active.fetch_sub(1);
}
void CALLBACK cancel(const CF_CALLBACK_INFO* i,const CF_CALLBACK_PARAMETERS*) {
    if(i&&i->StructSize>=sizeof(CF_CALLBACK_INFO)&&i->CallbackContext){
        auto& q=*static_cast<State*>(i->CallbackContext);
        q.active.fetch_add(1);q.cancelled.fetch_add(1);q.bad.store(true);q.active.fetch_sub(1);
    }
}
const CF_CALLBACK_REGISTRATION callbacks[]{
    {CF_CALLBACK_TYPE_FETCH_DATA,fetch},{CF_CALLBACK_TYPE_CANCEL_FETCH_DATA,cancel},CF_CALLBACK_REGISTRATION_END
};
void quiet(State& q) {
    while(q.active.load()!=0&&q.time())Sleep(1);
    tick(q);need(q.active.load()==0&&q.cancelled.load()==0,"CALLBACK_RETIRE");
}
struct Observed {
    FILE_ID_INFO key{};LONGLONG fileid=0,rootid=0,disk=0,allocation=0;
    DWORD ranges=0,modified_ranges=0;LONGLONG range_bytes=0,probe_cover=0,modified=0,modified_cover=0;
};
LONGLONG range_bytes(HANDLE h,CF_PLACEHOLDER_RANGE_INFO_CLASS kind,DWORD& count,LONGLONG* first_cover=nullptr) {
    std::array<CF_FILE_RANGE,32> r{};DWORD n=0;
    cf(CfGetPlaceholderRangeInfo(h,kind,li(0),li(logical),r.data(),static_cast<DWORD>(sizeof(r)),&n),"RANGE_QUERY");
    need(n<=sizeof(r)&&n%sizeof(CF_FILE_RANGE)==0,"RANGE_EXTENT");count=n/sizeof(CF_FILE_RANGE);
    LONGLONG end=0,total=0,cover=0;
    for(DWORD j=0;j<count;++j){
        auto a=r[j].StartingOffset.QuadPart;auto len=r[j].Length.QuadPart;
        need(a>=end&&a<=logical&&len>0&&len<=logical-a&&total<=logical-len,"RANGE_GEOMETRY");
        end=a+len;total+=len;
        if(first_cover)cover+=std::max<LONGLONG>(0,std::min<LONGLONG>(end,12288)-std::max<LONGLONG>(a,8192));
    }
    if(first_cover)*first_cover=cover;
    return total;
}
Observed observe_for(HANDLE h,State& q,unsigned g,bool clean) {
    need(g<=1,"OBSERVE_GENERATION");
    Observed o{};o.key=id(h);auto s=standard(h);
    need(!s.Directory&&s.NumberOfLinks==1&&s.EndOfFile.QuadPart==logical,"PLACEHOLDER_EXTENT");
    o.allocation=s.AllocationSize.QuadPart;
    alignas(CF_PLACEHOLDER_STANDARD_INFO) std::array<unsigned char,512> b{};DWORD n=0;
    cf(CfGetPlaceholderInfo(h,CF_PLACEHOLDER_INFO_STANDARD,b.data(),static_cast<DWORD>(b.size()),&n),"PLACEHOLDER_INFO");
    constexpr auto off=offsetof(CF_PLACEHOLDER_STANDARD_INFO,FileIdentity);
    const auto& ident=q.identities[g];
    need(n>=off&&n<=b.size()&&n-off>=ident.size(),"PLACEHOLDER_INFO_EXTENT");
    CF_PLACEHOLDER_STANDARD_INFO info{};std::memcpy(&info,b.data(),off);
    need(info.FileIdentityLength==ident.size()&&
        std::memcmp(b.data()+off,ident.data(),ident.size())==0&&
        info.FileId.QuadPart!=0&&info.SyncRootFileId.QuadPart!=0&&
        info.InSyncState==(clean?CF_IN_SYNC_STATE_IN_SYNC:CF_IN_SYNC_STATE_NOT_IN_SYNC)&&
        known_nonpinned_fixture_state(info.PinState),"PLACEHOLDER_IDENTITY");
    o.fileid=info.FileId.QuadPart;o.rootid=info.SyncRootFileId.QuadPart;o.disk=info.OnDiskDataSize.QuadPart;
    o.range_bytes=range_bytes(h,CF_PLACEHOLDER_RANGE_INFO_ONDISK,o.ranges,&o.probe_cover);
    o.modified=range_bytes(h,CF_PLACEHOLDER_RANGE_INFO_MODIFIED,o.modified_ranges,&o.modified_cover);
    need(o.disk>=0&&o.disk<=logical&&o.disk==o.range_bytes&&o.modified==info.ModifiedDataSize.QuadPart,"PLACEHOLDER_RANGES");
    if(clean)need(o.modified==0&&o.modified_ranges==0,"PLACEHOLDER_CLEAN");
    else need(o.disk==logical&&o.modified>=4096&&o.modified<=logical&&o.modified_cover==4096,"PLACEHOLDER_DIRTY");
    return o;
}
Observed observe(HANDLE h,State& q) {
    return observe_for(h,q,q.generation.load(),true);
}
struct MetadataTimes {LONGLONG creation=0,last_write=0;};
// Fixed synthetic UTC values, no claim of preserving arbitrary timestamps.
constexpr MetadataTimes chosen_metadata{132537600000000000ll,132537601234567890ll};
MetadataTimes metadata_values(HANDLE h) {
    const auto b=basic(h);return {b.CreationTime.QuadPart,b.LastWriteTime.QuadPart};
}
bool metadata_equal(MetadataTimes a,MetadataTimes b) {
    return a.creation==b.creation&&a.last_write==b.last_write;
}
void metadata_held(HANDLE h,const FILE_ID_INFO& key,State& q,Token& t,const char* stage) {
    need(q.metadata_child_done&&q.metadata_checks<15,"META_CHECK_ORDER");
    own_acl(h,t,false,true);need(same(id(h),key)&&metadata_equal(metadata_values(h),chosen_metadata),stage);
    ++q.metadata_checks;
}
Observed snapshot(const std::wstring& path,State& q,Token& t,
                  const FILE_ID_INFO* metadata_key=nullptr,const char* metadata_stage=nullptr) {
    HANDLE h=opened(path,FILE_READ_ATTRIBUTES|READ_CONTROL,FILE_SHARE_READ|FILE_SHARE_WRITE,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(h,t,false,true);
    auto o=observe(h,q);
    if(metadata_key){need(metadata_stage!=nullptr&&same(o.key,*metadata_key),"META_SNAPSHOT_ID");
        metadata_held(h,*metadata_key,q,t,metadata_stage);}
    close(h);return o;
}
bool same_observed(const Observed& a,const Observed& b) {
    return same(a.key,b.key)&&a.fileid==b.fileid&&a.rootid==b.rootid;
}
void print_fetch_diagnostics(const State& q) {
    const unsigned count=q.calls.load(),n=std::min(count,8u);
    for(unsigned j=0;j<n;++j){
        const auto& d=q.fetch_diagnostics[j];
        const unsigned done=d.done.load();
        std::printf("CFAPI_FETCH_DIAG ordinal=%u entered=%u done=%u phase=%u generation=%u active_class=%u owns=%u bounded=%u off=%lld len=%lld reason=%s data_attempt=%u data_hr=0x%08lx negative_attempt=%u negative_hr=0x%08lx\n",
            j,d.entered.load(),done,d.phase.load(),d.generation.load(),d.active.load(),d.owns.load(),d.bounded.load(),d.off.load(),d.len.load(),
            done?fetch_reason(d.reason.load()):"PENDING",d.data_attempt.load(),static_cast<unsigned long>(d.data_hr.load()),
            d.negative_attempt.load(),static_cast<unsigned long>(d.negative_hr.load()));
    }
    std::printf("CFAPI_FETCH_DIAG_TOTAL observed=%u slots=%u overflow=%u active_now=%u\n",count,n,count>8?1u:0u,std::min(q.active.load(),8u));
}
bool exact_view_read(HANDLE h,Body& b,unsigned phase,unsigned g) {
    DWORD got=0;const BOOL first=ReadFile(h,b.data(),logical,&got,nullptr);
    const DWORD first_error=first?ERROR_SUCCESS:GetLastError();
    BOOL eof=FALSE;DWORD extra_count=0,eof_error=ERROR_SUCCESS;bool attempted=false,match=false;
    if(first&&got==logical){
        unsigned char extra=0;extra_count=1;attempted=true;eof=ReadFile(h,&extra,1,&extra_count,nullptr);
        eof_error=eof?ERROR_SUCCESS:GetLastError();
        if(eof&&extra_count==0)match=expected(b,g);
    }
    std::printf("CFAPI_FULL_READ_DIAG phase=%u generation=%u first_ok=%u first_bytes=%lu first_error=0x%08lx eof_attempt=%u eof_ok=%u eof_bytes=%lu eof_error=0x%08lx exact_plain=%u\n",
        phase,g,first?1u:0u,static_cast<unsigned long>(std::min(got,logical+1u)),static_cast<unsigned long>(first_error),
        attempted?1u:0u,eof?1u:0u,static_cast<unsigned long>(std::min(extra_count,DWORD{2})),static_cast<unsigned long>(eof_error),match?1u:0u);
    return first&&got==logical&&attempted&&eof&&extra_count==0&&match;
}
void view_read(const std::wstring& path,const Observed& base,State& q,unsigned phase,bool callback_required) {
    tick(q);need(q.active.load()==0,"READ_ENTRY");const unsigned previous=q.accepted.load();
    q.phase.store(phase);
    HANDLE h=opened(path,GENERIC_READ,FILE_SHARE_READ,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL);
    need(same(id(h),base.key),"READ_ID");Body b{};
    const unsigned g=q.generation.load();
    need(exact_view_read(h,b,phase,g)&&q.generation.load()==g,"READ_BYTES");need(same(id(h),base.key),"READ_ID_REPEAT");
    close(h);q.phase.store(0);quiet(q);tick(q);
    need(callback_required?q.accepted.load()>previous:q.accepted.load()==previous,"READ_CALLBACK_RELATION");
}
void first_partial(const std::wstring& path,const Observed& base,State& q) {
    tick(q);need(q.active.load()==0&&q.accepted.load()==0,"PARTIAL_ENTRY");q.phase.store(1);
    HANDLE h=opened(path,GENERIC_READ,FILE_SHARE_READ,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL);
    need(same(id(h),base.key),"PARTIAL_ID");std::array<unsigned char,4096> b{};DWORD got=0;
    win(SetFilePointerEx(h,li(8192),nullptr,FILE_BEGIN),"PARTIAL_SEEK");
    win(ReadFile(h,b.data(),static_cast<DWORD>(b.size()),&got,nullptr),"PARTIAL_READ");need(got==b.size(),"PARTIAL_EXTENT");
    for(DWORD j=0;j<got;++j)need(b[j]==value((8192+j)/run_length),"PARTIAL_BYTES");
    need(same(id(h),base.key),"PARTIAL_ID_REPEAT");close(h);q.phase.store(0);quiet(q);tick(q);
    need(q.accepted.load()>0,"PARTIAL_CALLBACK");
}
void print_observed(const char* stage,const Observed& o) {
    std::printf("CFAPI_RANGE stage=%s ondisk=%lld range_bytes=%lld ranges=%lu allocation=%lld probe_coverage=%lld modified=0\n",
        stage,o.disk,o.range_bytes,static_cast<unsigned long>(o.ranges),o.allocation,o.probe_cover);
}
void root_registration(const Dir& view,State& q,Token& t) {
    repeat_owned_dir(view,t,true);Dir held=hold_dir(view.name,true);need(same(held.key,view.key),"ROOT_NAMED_ID");
    alignas(CF_SYNC_ROOT_STANDARD_INFO) std::array<unsigned char,4096> b{};DWORD n=0;
    cf(CfGetSyncRootInfoByHandle(held.h,CF_SYNC_ROOT_INFO_STANDARD,b.data(),static_cast<DWORD>(b.size()),&n),"ROOT_REGISTRATION");
    constexpr auto off=offsetof(CF_SYNC_ROOT_STANDARD_INFO,SyncRootIdentity);
    need(n>=off&&n<=b.size()&&n-off>=q.root_identity.size(),"ROOT_REGISTRATION_EXTENT");
    CF_SYNC_ROOT_STANDARD_INFO x{};std::memcpy(&x,b.data(),off);
    need(x.SyncRootFileId.QuadPart==q.rootid.load()&&x.SyncRootIdentityLength==q.root_identity.size()&&
        std::memcmp(b.data()+off,q.root_identity.data(),q.root_identity.size())==0&&
        x.HydrationPolicy.Primary==CF_HYDRATION_POLICY_PARTIAL&&x.HydrationPolicy.Modifier==CF_HYDRATION_POLICY_MODIFIER_NONE&&
        x.PopulationPolicy.Primary==CF_POPULATION_POLICY_ALWAYS_FULL&&x.InSyncPolicy==CF_INSYNC_POLICY_NONE&&
        x.HardLinkPolicy==CF_HARDLINK_POLICY_NONE,"ROOT_REGISTRATION_ID");
    close(held.h);
}
template<std::size_t N>
void add_bytes(std::array<unsigned char,N>& out,std::size_t& at,const void* bytes,std::size_t count) {
    need(at<=N&&count<=N-at&&bytes!=nullptr,"MANIFEST_BOUND");
    std::memcpy(out.data()+at,bytes,count);at+=count;
}
template<std::size_t N>
void add_u64(std::array<unsigned char,N>& out,std::size_t& at,ULONGLONG value64) {
    std::array<unsigned char,8> wire{};
    for(unsigned j=0;j<8;++j)wire[j]=static_cast<unsigned char>(value64>>(8u*j));
    add_bytes(out,at,wire.data(),wire.size());
}
Identity file_identity(const ObjectId& obj,unsigned g,const Digest& digest) {
    need(g<=1&&std::any_of(obj.begin(),obj.end(),[](auto n){return n!=0;}),"FILE_IDENTITY_INPUT");
    Identity out{};std::size_t at=0;const std::array<unsigned char,8> tag{70,76,67,49,0,0,0,0};
    add_bytes(out,at,tag.data(),tag.size());add_bytes(out,at,obj.data(),obj.size());
    add_u64(out,at,g);add_bytes(out,at,digest.data(),digest.size());need(at==out.size(),"FILE_IDENTITY_EXTENT");
    return out;
}
constexpr std::array<const wchar_t*,4> vault_names{L"packed.rle",L"manifest-g0.bin",L"packed-g1.rle",L"manifest-g1.bin"};
void vault_members(const Dir& store,unsigned expected_count) {
    need(expected_count<=vault_names.size(),"VAULT_ROSTER_CAP");
    WIN32_FIND_DATAW f{};HANDLE search=FindFirstFileW((store.name+L"\\*").c_str(),&f);
    if(search==INVALID_HANDLE_VALUE){need(expected_count==0&&GetLastError()==ERROR_FILE_NOT_FOUND,"VAULT_MEMBER_OPEN");return;}
    std::array<bool,4> found{};unsigned total=0;bool ok=true;
    for(;;){
        if(std::wcscmp(f.cFileName,L".")!=0&&std::wcscmp(f.cFileName,L"..")!=0){
            ++total;bool known=false;
            for(unsigned j=0;j<expected_count;++j)if(std::wcscmp(f.cFileName,vault_names[j])==0&&!found[j]){
                found[j]=true;known=true;break;
            }
            if(!known||(f.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|bad_attrs))||total>expected_count){ok=false;break;}
        }
        if(!FindNextFileW(search,&f)){if(GetLastError()!=ERROR_NO_MORE_FILES)ok=false;break;}
    }
    win(FindClose(search),"VAULT_MEMBER_CLOSE");need(ok&&total==expected_count,"VAULT_MEMBER_ROSTER");
}
template<std::size_t N>
void distinct_role(const FILE_ID_INFO& role,const Dir& outer,const std::vector<Dir>& chain,const std::array<FILE_ID_INFO,N>& prior) {
    need(role.VolumeSerialNumber==outer.key.VolumeSerialNumber&&!same(role,outer.key),"VAULT_ROLE_VOLUME");
    for(const auto& ancestor:chain)need(!same(role,ancestor.key),"VAULT_ROLE_ANCESTRY");
    for(const auto& previous:prior)need(!same(role,previous),"VAULT_ROLE_ALIAS");
}
template<std::size_t N>
struct VaultRecord {
    HANDLE held=INVALID_HANDLE_VALUE;
    Mark mark{};
    std::array<unsigned char,N> body{};
};
template<std::size_t N>
void record_read(HANDLE held,const VaultRecord<N>& record,Token& t) {
    own_acl(held,t,false);need(stable(record.mark,ordinary(held,false,static_cast<DWORD>(N))),"MANIFEST_MARK");
    std::array<unsigned char,N> cold{};
    win(SetFilePointerEx(held,li(0),nullptr,FILE_BEGIN),"MANIFEST_SEEK");
    need(exact_read(held,cold.data(),static_cast<DWORD>(N))&&cold==record.body,"MANIFEST_COLD");
    own_acl(held,t,false);need(stable(record.mark,ordinary(held,false,static_cast<DWORD>(N))),"MANIFEST_REPEAT");
}
template<std::size_t N,typename Builder>
void create_record(VaultRecord<N>& record,const std::wstring& path,Token& t,Builder build) {
    auto sd=descriptor(t,false);SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
    HANDLE writer=opened(path,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,&sa);
    need(LocalFree(sd)==nullptr,"RECORD_DESCRIPTOR_FREE");own_acl(writer,t,false);
    const auto birth=ordinary(writer,false,0);
    record.body=build(birth.key);
    DWORD wrote=0;win(WriteFile(writer,record.body.data(),static_cast<DWORD>(N),&wrote,nullptr),"MANIFEST_WRITE");
    need(wrote==N,"MANIFEST_EXTENT");win(FlushFileBuffers(writer),"MANIFEST_FLUSH");
    const auto written=ordinary(writer,false,static_cast<DWORD>(N));need(same(birth.key,written.key),"MANIFEST_CREATOR_ID");
    own_acl(writer,t,false);close(writer);
    record.held=opened(path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    record.mark=ordinary(record.held,false,static_cast<DWORD>(N));need(same(record.mark.key,written.key),"MANIFEST_REOPEN");
    record_read(record.held,record,t);
}
template<std::size_t N>
void post_record(const VaultRecord<N>& record,const std::wstring& path,Token& t) {
    HANDLE independent=opened(path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    need(independent!=record.held,"MANIFEST_POST_ALIAS");record_read(independent,record,t);close(independent);
}
template<std::size_t N>
void add_file_id(std::array<unsigned char,N>& out,std::size_t& at,const FILE_ID_INFO& k) {
    add_bytes(out,at,k.FileId.Identifier,sizeof(k.FileId.Identifier));
}
std::array<unsigned char,176> manifest0(const State& q,const Dir& view,const FILE_ID_INFO& file_key,
                                       const FILE_ID_INFO& own_key,const Digest& digest0) {
    std::array<unsigned char,176> out{};std::size_t at=0;const char magic0[]="FLTZWB00";
    add_bytes(out,at,magic0,8);add_u64(out,at,file_key.VolumeSerialNumber);
    add_file_id(out,at,view.key);add_file_id(out,at,file_key);add_bytes(out,at,q.object_id.data(),q.object_id.size());
    add_file_id(out,at,q.backing_mark.key);add_file_id(out,at,own_key);
    add_bytes(out,at,digest0.data(),digest0.size());add_bytes(out,at,q.backing_hash.data(),q.backing_hash.size());
    add_u64(out,at,logical);add_u64(out,at,encoded);need(at==out.size(),"MANIFEST_G0_EXTENT");return out;
}
std::array<unsigned char,232> manifest1(const State& q,const Dir& view,const FILE_ID_INFO& file_key,
                                       const FILE_ID_INFO& old_record,USN observed,const Digest& digest0,const Digest& digest1) {
    need(observed>0,"MANIFEST_USN");std::array<unsigned char,232> out{};std::size_t at=0;const char magic1[]="FLTZLE01";
    add_bytes(out,at,magic1,8);add_u64(out,at,file_key.VolumeSerialNumber);
    add_file_id(out,at,view.key);add_file_id(out,at,file_key);add_bytes(out,at,q.object_id.data(),q.object_id.size());
    add_file_id(out,at,q.backing_mark.key);add_file_id(out,at,old_record);add_file_id(out,at,q.next_mark.key);
    add_u64(out,at,static_cast<ULONGLONG>(observed));
    add_bytes(out,at,digest0.data(),digest0.size());add_bytes(out,at,digest1.data(),digest1.size());
    add_bytes(out,at,q.next_hash.data(),q.next_hash.size());add_u64(out,at,logical);add_u64(out,at,encoded);
    need(at==out.size(),"MANIFEST_G1_EXTENT");return out;
}
// B is an independently admitted data-custody protocol, not an A/USN fallback.
constexpr DWORD lease_access=GENERIC_READ|GENERIC_WRITE|READ_CONTROL;
constexpr DWORD share_all=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
constexpr std::array<DWORD,3> competing_access{GENERIC_READ,GENERIC_WRITE,DELETE};
void sharing_denied(const std::wstring& file,DWORD rights,DWORD share) {
    HANDLE denied=CreateFileW(file.c_str(),rights,share,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    const DWORD error=denied==INVALID_HANDLE_VALUE?GetLastError():ERROR_SUCCESS;
    // Unexpected own handle stays unresolved until the disposable process exits.
    if(denied!=INVALID_HANDLE_VALUE||error!=ERROR_SHARING_VIOLATION)
        stop("WB_LEASE_SHARING_CONTROL",error);
}
void existing_contention(const std::wstring& file,const Observed& expected_file,State& q,Token& t,unsigned calls) {
    // All competitor actions are OPEN_EXISTING only; no data or namespace mutation.
    for(const DWORD access:competing_access){
        tick(q);HANDLE blocker=opened(file,access|FILE_READ_ATTRIBUTES|READ_CONTROL,
            share_all,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL);
        own_acl(blocker,t,false,true);
        const auto before=observe_for(blocker,q,0,false);
        need(same_observed(expected_file,before)&&before.disk==logical&&before.modified==4096&&
            before.modified_ranges==1&&before.modified_cover==4096,"WB_LEASE_BLOCKER_SCOPE");
        sharing_denied(file,lease_access,0);
        own_acl(blocker,t,false,true);
        const auto after=observe_for(blocker,q,0,false);
        need(same_observed(before,after)&&after.disk==logical&&after.modified==4096&&
            after.modified_ranges==1&&after.modified_cover==4096,"WB_LEASE_BLOCKER_REPEAT");
        close(blocker);quiet(q);need(q.calls.load()==calls,"WB_LEASE_BLOCKER_CALLBACK");
    }
    // A real writable view, not a mapped byte access or an extent change.
    HANDLE mapped_file=opened(file,lease_access,share_all,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL);
    own_acl(mapped_file,t,false,true);
    const auto mapped_before=observe_for(mapped_file,q,0,false);
    need(same_observed(expected_file,mapped_before)&&mapped_before.disk==logical&&
        mapped_before.allocation==logical&&mapped_before.modified==4096&&mapped_before.modified_ranges==1&&
        mapped_before.modified_cover==4096,"WB_LEASE_MAP_SCOPE");
    HANDLE mapping=CreateFileMappingW(mapped_file,nullptr,PAGE_READWRITE,0,0,nullptr);
    if(mapping==nullptr)stop("WB_LEASE_MAP_CREATE",GetLastError());
    void* mapped_view=MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,static_cast<SIZE_T>(logical));
    if(mapped_view==nullptr)stop("WB_LEASE_MAP_VIEW",GetLastError());
    own_acl(mapped_file,t,false,true);
    const auto mapped_after=observe_for(mapped_file,q,0,false);
    // Finite diagnostic only, before the exact existing gate. No mapped bytes accessed.
    std::printf("CFAPI_WB_LEASE_MAP_DIAG same_physical=%u same_cf_file=%u same_cf_root=%u before_disk=%lld after_disk=%lld before_allocation=%lld after_allocation=%lld before_modified=%lld after_modified=%lld before_ranges=%lu after_ranges=%lu before_cover=%lld after_cover=%lld calls_before=%u calls_now=%u active=%u no_map_access=1\n",
        same(mapped_before.key,mapped_after.key)?1u:0u,mapped_before.fileid==mapped_after.fileid?1u:0u,
        mapped_before.rootid==mapped_after.rootid?1u:0u,mapped_before.disk,mapped_after.disk,
        mapped_before.allocation,mapped_after.allocation,mapped_before.modified,mapped_after.modified,
        static_cast<unsigned long>(mapped_before.modified_ranges),static_cast<unsigned long>(mapped_after.modified_ranges),
        mapped_before.modified_cover,mapped_after.modified_cover,std::min(calls,9u),std::min(q.calls.load(),9u),std::min(q.active.load(),9u));
    // Measured exact full dirty accounting from writable mapping; no byte access.
    // The later exclusive capture independently proves G1 bytes, never infers them here.
    need(same_observed(mapped_before,mapped_after)&&mapped_after.disk==logical&&
        mapped_after.allocation==mapped_before.allocation&&mapped_after.modified==logical&&
        mapped_after.modified_ranges==1&&mapped_after.modified_cover==4096,"WB_LEASE_MAP_FULL_DIRTY");
    // The view alone retains the underlying mapping reference. No dereference.
    close(mapped_file);close(mapping);tick(q);
    sharing_denied(file,lease_access,0);
    win(UnmapViewOfFile(mapped_view),"WB_LEASE_MAP_UNMAP");
    quiet(q);need(q.calls.load()==calls,"WB_LEASE_MAP_CALLBACK");
    std::puts("CFAPI_WB_LEASE_EXISTING handles_read_write_delete=3 denied_exclusive=3 known_handle_close=3 writable_view_only=1 denied_mapping_exclusive=1 known_unmap=1 no_map_access=1 mapped_dirty_full=1");
}
void later_contention(const std::wstring& file,HANDLE held,const Observed& expected_file,
                      State& q,Token& t,unsigned calls,const char* stage) {
    // These probes do not claim metadata/security-only opens are excluded.
    own_acl(held,t,false,true);need(same(id(held),expected_file.key),"WB_LEASE_HELD_ID");
    for(const DWORD access:competing_access){
        tick(q);sharing_denied(file,access|FILE_READ_ATTRIBUTES|READ_CONTROL,share_all);
    }
    own_acl(held,t,false,true);need(same(id(held),expected_file.key),"WB_LEASE_HELD_REPEAT");
    quiet(q);need(q.calls.load()==calls,"WB_LEASE_LATER_CALLBACK");
    std::printf("CFAPI_WB_LEASE_LATER stage=%s denied_read=1 denied_write=1 denied_delete=1 same_held_id_acl=1\n",stage);
}
USN file_usn(HANDLE held,const Observed& expected_file) {
    need(same(id(held),expected_file.key),"USN_FILE_ID");
    READ_FILE_USN_DATA input{2,3};alignas(USN_RECORD_V3) std::array<unsigned char,1024> body{};DWORD n=0;
    win(DeviceIoControl(held,FSCTL_READ_FILE_USN_DATA,&input,static_cast<DWORD>(sizeof(input)),body.data(),static_cast<DWORD>(body.size()),&n,nullptr),"USN_READ");
    need(n>=sizeof(USN_RECORD_COMMON_HEADER)&&n<=body.size(),"USN_EXTENT");
    USN_RECORD_COMMON_HEADER header{};std::memcpy(&header,body.data(),sizeof(header));
    need(header.RecordLength==n&&header.RecordLength%8==0&&header.MinorVersion==0,"USN_RECORD");
    USN value_usn=0;WORD length=0,offset=0;std::size_t min_offset=0;
    if(header.MajorVersion==2){
        min_offset=offsetof(USN_RECORD_V2,FileName);need(n>=min_offset,"USN_V2_EXTENT");
        USN_RECORD_V2 record{};std::memcpy(&record,body.data(),min_offset);
        need(record.FileReferenceNumber==static_cast<DWORDLONG>(expected_file.fileid),"USN_V2_FILE_ID");
        value_usn=record.Usn;length=record.FileNameLength;offset=record.FileNameOffset;
    }else if(header.MajorVersion==3){
        min_offset=offsetof(USN_RECORD_V3,FileName);need(n>=min_offset,"USN_V3_EXTENT");
        USN_RECORD_V3 record{};std::memcpy(&record,body.data(),min_offset);
        need(std::memcmp(record.FileReferenceNumber.Identifier,expected_file.key.FileId.Identifier,sizeof(record.FileReferenceNumber.Identifier))==0,"USN_V3_FILE_ID");
        value_usn=record.Usn;length=record.FileNameLength;offset=record.FileNameOffset;
    }else stop("USN_VERSION");
    need(offset>=min_offset&&offset<=n&&length>0&&length%2==0&&length<=n-offset&&value_usn>0&&
        same(id(held),expected_file.key),"USN_BOUND");
    return value_usn;
}
void next_slots(State& q,const std::wstring& path,Token& t,Body& scratch) {
    for(unsigned slot=0;slot<q.next_callback_backings.size();++slot){
        auto& held=q.next_callback_backings[slot];
        held=opened(path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
        need(held!=q.next_backing&&held!=q.backing,"G1_SLOT_ALIAS");
        for(auto old:q.callback_backings)need(held!=old,"G1_OLD_SLOT_ALIAS");
        for(unsigned earlier=0;earlier<slot;++earlier)need(held!=q.next_callback_backings[earlier],"G1_SLOT_ALIAS");
        own_acl(held,t,false);need(stable(q.next_mark,ordinary(held,false,encoded)),"G1_SLOT_MARK");
        Packed slot_cold{};need(read_packed_on(q,held,slot_cold,scratch,1)&&sha(slot_cold.data(),encoded)==q.next_hash,"G1_SLOT_COLD");
        own_acl(held,t,false);need(stable(q.next_mark,ordinary(held,false,encoded)),"G1_SLOT_REPEAT");tick(q);
    }
    win(SetFilePointerEx(q.next_backing,li(0),nullptr,FILE_BEGIN),"G1_MAIN_REWIND");
    for(auto held:q.next_callback_backings){
        LARGE_INTEGER pos{};win(SetFilePointerEx(held,li(0),&pos,FILE_CURRENT),"G1_SLOT_POSITION");
        need(pos.QuadPart==encoded,"G1_SLOT_INDEPENDENT_POSITION");
    }
}
void retire_slots(State& q,Token& t,Body& scratch,unsigned g) {
    need(g<=1&&!q.connected&&q.active.load()==0,"WB_SLOT_RETIRE_GATE");
    auto& slots=g==0?q.callback_backings:q.next_callback_backings;
    const Mark& mark=g==0?q.backing_mark:q.next_mark;const Digest& hash=g==0?q.backing_hash:q.next_hash;
    for(auto held:slots){
        own_acl(held,t,false);need(stable(mark,ordinary(held,false,encoded)),"WB_SLOT_FINAL_MARK");
        Packed slot_cold{};need(read_packed_on(q,held,slot_cold,scratch,g)&&sha(slot_cold.data(),encoded)==hash,"WB_SLOT_FINAL_COLD");
        own_acl(held,t,false);need(stable(mark,ordinary(held,false,encoded)),"WB_SLOT_FINAL_REPEAT");tick(q);
    }
    for(auto position=slots.rbegin();position!=slots.rend();++position)close(*position);
    tick(q);
}
void post_payload(State& q,const std::wstring& path,Token& t,Body& scratch,unsigned g) {
    need(g<=1&&!q.connected&&q.active.load()==0,"POST_PAYLOAD_GATE");
    HANDLE independent=opened(path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    need(independent!=q.backing&&independent!=q.next_backing,"POST_PAYLOAD_ALIAS");own_acl(independent,t,false);
    const Mark& mark=g==0?q.backing_mark:q.next_mark;const Digest& hash=g==0?q.backing_hash:q.next_hash;
    need(stable(mark,ordinary(independent,false,encoded)),"POST_PAYLOAD_MARK");
    Packed data{};need(read_packed_on(q,independent,data,scratch,g)&&sha(data.data(),encoded)==hash,"POST_PAYLOAD_COLD");
    own_acl(independent,t,false);need(stable(mark,ordinary(independent,false,encoded)),"POST_PAYLOAD_REPEAT");close(independent);
}
// One synthetic metadata-only child. No SID, path, authority or command line is printed.
// The fixed private token is a relation witness, not authentication or a durable record.
constexpr wchar_t metadata_root[]=L"flitz-cfapi-writeback-lease-b-metadata";
constexpr wchar_t metadata_image[]=L"cfapi-writeback-metadata.exe";
constexpr std::array<unsigned char,8> metadata_magic{70,76,84,90,77,69,84,49};
constexpr std::size_t metadata_wire_size=248;
using MetadataWire=std::array<unsigned char,metadata_wire_size>;
struct MetadataAuthority {
    DWORD parent=0;
    ULONGLONG parent_birth=0;
    FILE_ID_INFO image{},outer{},view{},file{};
    LONGLONG cf_file=0,cf_root=0;
    std::array<unsigned char,32> root_identity{};
    Identity file_identity_g0{};
    MetadataTimes before{};
};
bool metadata_id_valid(const FILE_ID_INFO& key) {
    return key.VolumeSerialNumber!=0&&std::any_of(std::begin(key.FileId.Identifier),
        std::end(key.FileId.Identifier),[](unsigned char v){return v!=0;});
}
void metadata_key_add(MetadataWire& wire,std::size_t& at,const FILE_ID_INFO& key) {
    add_u64(wire,at,key.VolumeSerialNumber);
    add_bytes(wire,at,key.FileId.Identifier,sizeof(key.FileId.Identifier));
}
void metadata_take(const MetadataWire& wire,std::size_t& at,void* out,std::size_t n) {
    need(at<=wire.size()&&n<=wire.size()-at&&out!=nullptr,"META_WIRE_BOUND");
    std::memcpy(out,wire.data()+at,n);at+=n;
}
ULONGLONG metadata_u64(const MetadataWire& wire,std::size_t& at) {
    std::array<unsigned char,8> b{};metadata_take(wire,at,b.data(),b.size());ULONGLONG v=0;
    for(unsigned j=0;j<8;++j)v|=static_cast<ULONGLONG>(b[j])<<(8u*j);
    return v;
}
LONGLONG metadata_positive(const MetadataWire& wire,std::size_t& at) {
    const auto decoded_ticks=metadata_u64(wire,at);need(decoded_ticks>0&&decoded_ticks<=0x7fffffffffffffffull,"META_POSITIVE");
    return static_cast<LONGLONG>(decoded_ticks);
}
FILE_ID_INFO metadata_key_take(const MetadataWire& wire,std::size_t& at) {
    FILE_ID_INFO k{};k.VolumeSerialNumber=metadata_u64(wire,at);
    metadata_take(wire,at,k.FileId.Identifier,sizeof(k.FileId.Identifier));return k;
}
void metadata_authority_shape(const MetadataAuthority& a) {
    need(a.parent!=0&&a.parent_birth>0&&a.cf_file>0&&a.cf_root>0&&a.cf_file!=a.cf_root&&
        a.before.creation>0&&a.before.last_write>0&&a.before.creation!=chosen_metadata.creation&&
        a.before.last_write!=chosen_metadata.last_write,"META_AUTH_NUMBERS");
    const std::array<FILE_ID_INFO,4> keys{a.image,a.outer,a.view,a.file};
    for(std::size_t j=0;j<keys.size();++j){
        need(metadata_id_valid(keys[j])&&keys[j].VolumeSerialNumber==a.outer.VolumeSerialNumber,"META_AUTH_KEY");
        for(std::size_t i=0;i<j;++i)need(!same(keys[i],keys[j]),"META_AUTH_ALIAS");
    }
    need(std::any_of(a.root_identity.begin(),a.root_identity.end(),[](auto n){return n!=0;}),"META_AUTH_ROOT");
    // The dirty placeholder retains G0 identity, not a new identity proposed by the child.
    ObjectId obj{};std::copy_n(a.file_identity_g0.begin()+8,obj.size(),obj.begin());
    Body synthetic{};need(decode(pack(0),synthetic,0)&&
        file_identity(obj,0,sha(synthetic.data(),logical))==a.file_identity_g0,"META_AUTH_G0");
}
MetadataWire metadata_wire(const MetadataAuthority& a) {
    metadata_authority_shape(a);MetadataWire wire{};std::size_t at=0;
    add_bytes(wire,at,metadata_magic.data(),metadata_magic.size());
    add_u64(wire,at,a.parent);add_u64(wire,at,a.parent_birth);
    metadata_key_add(wire,at,a.image);metadata_key_add(wire,at,a.outer);
    metadata_key_add(wire,at,a.view);metadata_key_add(wire,at,a.file);
    add_u64(wire,at,static_cast<ULONGLONG>(a.cf_file));add_u64(wire,at,static_cast<ULONGLONG>(a.cf_root));
    add_bytes(wire,at,a.root_identity.data(),a.root_identity.size());
    add_bytes(wire,at,a.file_identity_g0.data(),a.file_identity_g0.size());
    add_u64(wire,at,static_cast<ULONGLONG>(a.before.creation));add_u64(wire,at,static_cast<ULONGLONG>(a.before.last_write));
    need(at==wire.size(),"META_WIRE_EXTENT");return wire;
}
std::wstring metadata_hex(const MetadataWire& wire) {
    constexpr wchar_t alphabet[]=L"0123456789abcdef";std::wstring result;result.reserve(2*wire.size());
    for(const auto b:wire){result.push_back(alphabet[b>>4u]);result.push_back(alphabet[b&15u]);}
    return result;
}
MetadataAuthority metadata_parse(const std::wstring& text) {
    need(text.size()==2*metadata_wire_size,"META_TEXT_EXTENT");MetadataWire wire{};
    auto nibble=[](wchar_t c)->unsigned {
        if(c>=L'0'&&c<=L'9')return static_cast<unsigned>(c-L'0');
        if(c>=L'a'&&c<=L'f')return 10u+static_cast<unsigned>(c-L'a');
        stop("META_TEXT_CHAR");
    };
    for(std::size_t j=0;j<wire.size();++j)wire[j]=static_cast<unsigned char>((nibble(text[j*2])<<4u)|nibble(text[j*2+1]));
    need(std::equal(metadata_magic.begin(),metadata_magic.end(),wire.begin()),"META_TEXT_MAGIC");
    std::size_t at=metadata_magic.size();
    MetadataAuthority a{};const auto pid=metadata_u64(wire,at);
    need(pid>0&&pid<=MAXDWORD,"META_PID");a.parent=static_cast<DWORD>(pid);
    a.parent_birth=metadata_u64(wire,at);
    a.image=metadata_key_take(wire,at);a.outer=metadata_key_take(wire,at);
    a.view=metadata_key_take(wire,at);a.file=metadata_key_take(wire,at);
    a.cf_file=metadata_positive(wire,at);a.cf_root=metadata_positive(wire,at);
    metadata_take(wire,at,a.root_identity.data(),a.root_identity.size());
    metadata_take(wire,at,a.file_identity_g0.data(),a.file_identity_g0.size());
    a.before.creation=metadata_positive(wire,at);a.before.last_write=metadata_positive(wire,at);
    need(at==wire.size()&&metadata_wire(a)==wire,"META_AUTH_CANONICAL");return a;
}
void metadata_kat() {
    // Exact independent authored synthetic relation, with no host/path/process ID lookup.
    const std::wstring text=L"464c545a4d455431341200000000000001005af64cf5d40188776655443322110102030405060708090a0b0c0d0e0f1088776655443322111112131415161718191a1b1c1d1e1f2088776655443322112122232425262728292a2b2c2d2e2f3088776655443322113132333435363738393a3b3c3d3e3f400100010000000000020001000000000065666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f8081828384464c433100000000c9cacbcccdcecfd0d1d2d3d4d5d6d7d8000000000000000091421ddc434954065ee25c14556ee6e12b2f179d641f4c09b6249886939db3530140d4064050d5010240d4064050d501";
    const auto a=metadata_parse(text);const auto wire=metadata_wire(a);
    need(metadata_hex(wire)==text&&hex(sha(wire.data(),static_cast<DWORD>(wire.size())))==
        "ab19960fba554c9e98b6b2f3575f0ebc95ae5cda3b4ec270ee3f2d10a35f2b61"&&a.parent==0x1234&&a.cf_file==0x10001&&a.cf_root==0x10002,
        "META_KAT_WIRE");
    unsigned refused=0;
    auto reject=[&](const std::wstring& bad){
        bool failed=false;try{static_cast<void>(metadata_parse(bad));}catch(const Failure&){failed=true;}
        need(failed,"META_KAT_ADMISSION");++refused;
    };
    auto changed=[&](auto modify){auto b=wire;modify(b);reject(metadata_hex(b));};
    auto set_u64=[](MetadataWire& b,std::size_t offset,ULONGLONG v){add_u64(b,offset,v);};
    changed([](auto& b){b[0]=static_cast<unsigned char>(b[0]^1u);});
    changed([&](auto& b){set_u64(b,8,0);});
    changed([&](auto& b){set_u64(b,8,0x100000000ull);});
    changed([&](auto& b){set_u64(b,16,0);});
    changed([](auto& b){std::fill_n(b.begin()+32,16,static_cast<unsigned char>(0));});
    changed([&](auto& b){set_u64(b,24,0);});
    changed([&](auto& b){set_u64(b,72,0x1122334455667789ull);});
    changed([](auto& b){std::copy_n(b.begin()+56,16,b.begin()+80);});
    changed([](auto& b){std::copy_n(b.begin()+32,16,b.begin()+104);});
    changed([&](auto& b){set_u64(b,120,0);});
    changed([&](auto& b){set_u64(b,128,0x8000000000000000ull);});
    changed([&](auto& b){set_u64(b,128,0x10001);});
    changed([](auto& b){std::fill_n(b.begin()+136,32,static_cast<unsigned char>(0));});
    changed([](auto& b){b[168]=static_cast<unsigned char>(b[168]^1u);});
    changed([](auto& b){std::fill_n(b.begin()+176,16,static_cast<unsigned char>(0));});
    changed([&](auto& b){set_u64(b,192,1);});
    changed([](auto& b){b[200]=static_cast<unsigned char>(b[200]^1u);});
    changed([&](auto& b){set_u64(b,232,0);});
    changed([&](auto& b){set_u64(b,232,static_cast<ULONGLONG>(chosen_metadata.creation));});
    changed([&](auto& b){set_u64(b,240,static_cast<ULONGLONG>(chosen_metadata.last_write));});
    auto uppercase=text;uppercase[2]=L'C';reject(uppercase);
    reject(text.substr(0,text.size()-1));reject(text+L"0");
    auto bad_char=text;bad_char[23]=L'z';reject(bad_char);
    need(refused==24,"META_KAT_COUNT");
    std::puts("CFAPI_WB_METADATA_KAT wire=248 text=496 exact=1 refused=24 authentication=0");
}
ULONGLONG metadata_filetime(FILETIME x) {
    return (static_cast<ULONGLONG>(x.dwHighDateTime)<<32u)|x.dwLowDateTime;
}
FILETIME metadata_as_filetime(LONGLONG ticks) {
    need(ticks>0,"META_TIME_POSITIVE");const auto unsigned_ticks=static_cast<ULONGLONG>(ticks);
    return {static_cast<DWORD>(unsigned_ticks&0xffffffffull),static_cast<DWORD>(unsigned_ticks>>32u)};
}
ULONGLONG metadata_process_birth(HANDLE p) {
    FILETIME creation{},exit_time{},kernel{},user{};
    win(GetProcessTimes(p,&creation,&exit_time,&kernel,&user),"META_PROCESS_TIME");
    const auto born=metadata_filetime(creation);need(born!=0,"META_PROCESS_BIRTH");return born;
}
void metadata_host_scope() {
    need(env(L"GITHUB_ACTIONS")==L"true"&&env(L"RUNNER_ENVIRONMENT")==L"github-hosted"&&
        env(L"GITHUB_REPOSITORY")==L"strmt7/FlitzFS"&&env(L"RUNNER_OS")==L"Windows"&&
        env(L"RUNNER_ARCH")==L"X64","META_HOSTED_SCOPE");
}
std::wstring metadata_module_name() {
    std::array<wchar_t,256> path{};const DWORD n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
    need(n>0&&n<path.size(),"META_MODULE_EXTENT");const std::wstring name(path.data(),n);
    const auto slash=name.find_last_of(L'\\');const auto temp=env(L"RUNNER_TEMP");
    need(local_name(temp)&&local_name(name)&&slash!=std::wstring::npos&&
        name.starts_with(temp+L"\\")&&name.substr(slash+1)==metadata_image,"META_IMAGE_SCOPE");
    return name;
}
struct MetadataImageHold {
    std::wstring path;
    std::vector<Dir> chain;
    HANDLE h=INVALID_HANDLE_VALUE;
    Mark mark{};
    DWORD extent=0;
};
MetadataImageHold metadata_open_image() {
    MetadataImageHold image{};image.path=metadata_module_name();
    image.chain=hold_chain(image.path.substr(0,image.path.find_last_of(L'\\')));
    for(const auto& d:image.chain)repeat_dir(d);
    image.h=opened(image.path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    const auto extent=standard(image.h).EndOfFile.QuadPart;
    need(extent>0&&extent<=body_extent_cap,"META_IMAGE_EXTENT");image.extent=static_cast<DWORD>(extent);
    image.mark=ordinary(image.h,false,image.extent);
    need(image.mark.key.VolumeSerialNumber==image.chain.back().key.VolumeSerialNumber,"META_IMAGE_VOLUME");
    for(const auto& d:image.chain)need(!same(d.key,image.mark.key),"META_IMAGE_ALIAS");
    return image;
}
void metadata_repeat_image(const MetadataImageHold& image) {
    for(const auto& d:image.chain)repeat_dir(d);
    need(stable(image.mark,ordinary(image.h,false,image.extent))&&metadata_module_name()==image.path,"META_IMAGE_HELD");
    HANDLE named=opened(image.path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    need(named!=image.h&&stable(image.mark,ordinary(named,false,image.extent)),"META_IMAGE_NAMED");
    close(named);
}
void metadata_close_image(MetadataImageHold& image) {
    close(image.h);for(auto it=image.chain.rbegin();it!=image.chain.rend();++it)close(it->h);
}
void metadata_parent_relation(HANDLE parent,const MetadataAuthority& a,const MetadataImageHold& image,Token& t) {
    need(GetProcessId(parent)==a.parent&&WaitForSingleObject(parent,0)==WAIT_TIMEOUT&&
        metadata_process_birth(parent)==a.parent_birth,"META_PARENT_ALIVE");
    std::array<wchar_t,256> path{};DWORD n=static_cast<DWORD>(path.size());
    win(QueryFullProcessImageNameW(parent,0,path.data(),&n),"META_PARENT_IMAGE");
    need(n>0&&n<path.size()&&std::wstring(path.data(),n)==image.path&&same(image.mark.key,a.image),"META_PARENT_IMAGE_ID");
    HANDLE parent_token=INVALID_HANDLE_VALUE,self_token=INVALID_HANDLE_VALUE;
    win(OpenProcessToken(parent,TOKEN_QUERY,&parent_token),"META_PARENT_TOKEN");
    win(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&self_token),"META_SELF_TOKEN");
    TOKEN_STATISTICS p{},s{};DWORD bytes=0;
    win(GetTokenInformation(parent_token,TokenStatistics,&p,sizeof(p),&bytes),"META_PARENT_STAT");
    need(bytes==sizeof(p),"META_PARENT_STAT_EXTENT");
    win(GetTokenInformation(self_token,TokenStatistics,&s,sizeof(s),&bytes),"META_SELF_STAT");
    need(bytes==sizeof(s)&&p.TokenType==TokenPrimary&&s.TokenType==TokenPrimary&&
        p.AuthenticationId.LowPart==s.AuthenticationId.LowPart&&p.AuthenticationId.HighPart==s.AuthenticationId.HighPart,
        "META_AUTH_SESSION");
    alignas(TOKEN_USER) std::array<unsigned char,512> data{};
    win(GetTokenInformation(parent_token,TokenUser,data.data(),static_cast<DWORD>(data.size()),&bytes),"META_PARENT_USER");
    need(bytes>=sizeof(TOKEN_USER)&&bytes<=data.size(),"META_PARENT_USER_EXTENT");
    const auto* u=reinterpret_cast<const TOKEN_USER*>(data.data());
    const auto base=reinterpret_cast<std::uintptr_t>(data.data()),address=reinterpret_cast<std::uintptr_t>(u->User.Sid);
    need(address>=base&&address-base<=bytes&&bytes-(address-base)>=8,"META_PARENT_USER_PTR");
    const auto* raw=reinterpret_cast<const unsigned char*>(u->User.Sid);const DWORD sid_bytes=8u+4u*raw[1];
    need(sid_bytes<=bytes-(address-base)&&sid_bytes==t.user_size&&IsValidSid(u->User.Sid)&&
        GetLengthSid(u->User.Sid)==sid_bytes&&EqualSid(u->User.Sid,t.user.data()),"META_PARENT_USER_ID");
    TOKEN_ELEVATION p_elev{};TOKEN_ELEVATION_TYPE p_type{};
    win(GetTokenInformation(parent_token,TokenElevation,&p_elev,sizeof(p_elev),&bytes),"META_PARENT_ELEVATION");
    need(bytes==sizeof(p_elev)&&p_elev.TokenIsElevated==t.elevation,"META_PARENT_ELEVATION_VALUE");
    win(GetTokenInformation(parent_token,TokenElevationType,&p_type,sizeof(p_type),&bytes),"META_PARENT_TYPE");
    need(bytes==sizeof(p_type)&&p_type==t.type,"META_PARENT_TYPE_VALUE");
    alignas(TOKEN_MANDATORY_LABEL) std::array<unsigned char,512> level{};
    win(GetTokenInformation(parent_token,TokenIntegrityLevel,level.data(),static_cast<DWORD>(level.size()),&bytes),"META_PARENT_LEVEL");
    need(bytes>=sizeof(TOKEN_MANDATORY_LABEL)&&bytes<=level.size(),"META_PARENT_LEVEL_EXTENT");
    const auto* label=reinterpret_cast<const TOKEN_MANDATORY_LABEL*>(level.data());
    const auto level_base=reinterpret_cast<std::uintptr_t>(level.data());
    const auto level_ptr=reinterpret_cast<std::uintptr_t>(label->Label.Sid);
    need(level_ptr>=level_base&&level_ptr-level_base<=bytes&&bytes-(level_ptr-level_base)>=12,"META_PARENT_LEVEL_PTR");
    const auto* level_raw=reinterpret_cast<const unsigned char*>(label->Label.Sid);
    const SID_IDENTIFIER_AUTHORITY mandatory=SECURITY_MANDATORY_LABEL_AUTHORITY;
    need(level_raw[1]==1&&IsValidSid(label->Label.Sid)&&GetLengthSid(label->Label.Sid)==12&&
        std::memcmp(GetSidIdentifierAuthority(label->Label.Sid),&mandatory,sizeof(mandatory))==0&&
        *GetSidSubAuthority(label->Label.Sid,0)==t.integrity,"META_PARENT_LEVEL_VALUE");
    close(self_token);close(parent_token);
}
void metadata_repeat_dirs(const std::vector<Dir>& chain,const Dir& outer,const Dir& view,State& q,Token& t) {
    for(const auto& d:chain)repeat_dir(d);
    repeat_owned_dir(outer,t);root_registration(view,q,t);members(view.name,file_name);
}
void metadata_dirty_exact(HANDLE h,const MetadataAuthority& a,State& q,Token& t,MetadataTimes times) {
    own_acl(h,t,false,true);const auto dirty=observe_for(h,q,0,false);
    need(same(dirty.key,a.file)&&dirty.fileid==a.cf_file&&dirty.rootid==a.cf_root&&dirty.disk==logical&&
        dirty.modified==logical&&dirty.modified_ranges==1&&dirty.modified_cover==4096,"META_CHILD_DIRTY");
    need(metadata_equal(metadata_values(h),times),"META_CHILD_TIMES");
}
int metadata_child(const std::wstring& token_text) {
    // This mode cannot choose a path, executable, timestamp, access mask or mutation.
    metadata_host_scope();const auto a=metadata_parse(token_text);Token t=token();
    need(a.parent!=GetCurrentProcessId(),"META_PARENT_SELF");
    HANDLE parent=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,a.parent);
    need(parent!=nullptr,"META_PARENT_OPEN");
    auto image=metadata_open_image();metadata_parent_relation(parent,a,image,t);
    const auto temp=env(L"RUNNER_TEMP");auto chain=hold_chain(temp);
    for(const auto& d:chain)repeat_dir(d);
    Dir outer=hold_dir(temp+L"\\"+metadata_root);Dir view=hold_dir(outer.name+L"\\view",true);
    need(same(outer.key,a.outer)&&same(view.key,a.view),"META_CHILD_DIR_IDS");
    for(const auto& d:chain)need(!same(d.key,outer.key)&&!same(d.key,view.key)&&!same(d.key,a.file),"META_CHILD_ANCESTRY");
    State q{};q.root_identity=a.root_identity;q.identities[0]=a.file_identity_g0;
    q.fileid.store(a.cf_file);q.rootid.store(a.cf_root);
    metadata_repeat_dirs(chain,outer,view,q,t);
    const auto file=view.name+L"\\"+file_name;
    constexpr DWORD access=FILE_READ_ATTRIBUTES|FILE_WRITE_ATTRIBUTES|READ_CONTROL;
    HANDLE held=CreateFileW(file.c_str(),access,share_all,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(held==INVALID_HANDLE_VALUE){
        const DWORD error=GetLastError();
        need(error==ERROR_SHARING_VIOLATION||error==ERROR_ACCESS_DENIED,"META_CHILD_OPEN_UNKNOWN");
        close(view.h);close(outer.h);for(auto it=chain.rbegin();it!=chain.rend();++it)close(it->h);
        metadata_repeat_image(image);metadata_close_image(image);close(parent);return 77;
    }
    metadata_dirty_exact(held,a,q,t,a.before);
    metadata_repeat_dirs(chain,outer,view,q,t);
    metadata_parent_relation(parent,a,image,t);metadata_repeat_image(image);
    metadata_dirty_exact(held,a,q,t,a.before);
    const auto creation=metadata_as_filetime(chosen_metadata.creation),last_write=metadata_as_filetime(chosen_metadata.last_write);
    win(SetFileTime(held,&creation,nullptr,&last_write),"META_CHILD_SET_ONCE");
    metadata_dirty_exact(held,a,q,t,chosen_metadata);
    metadata_repeat_dirs(chain,outer,view,q,t);metadata_parent_relation(parent,a,image,t);
    metadata_dirty_exact(held,a,q,t,chosen_metadata);close(held);
    close(view.h);close(outer.h);for(auto it=chain.rbegin();it!=chain.rend();++it)close(it->h);
    metadata_repeat_image(image);metadata_close_image(image);close(parent);return 0;
}
void metadata_mutate_child(HANDLE capture,const Observed& dirty,const Dir& outer,const Dir& view,
                           const std::vector<Dir>& chain,State& q,Token& t,unsigned callbacks_before) {
    tick(q);need(!q.metadata_attempted&&q.dirty_written&&!q.identity_update_attempted&&!q.vault_committed,
        "META_PARENT_PHASE");
    metadata_repeat_dirs(chain,outer,view,q,t);
    auto image=metadata_open_image();metadata_repeat_image(image);
    MetadataAuthority a{};a.parent=GetCurrentProcessId();a.parent_birth=metadata_process_birth(GetCurrentProcess());
    a.image=image.mark.key;a.outer=outer.key;a.view=view.key;a.file=dirty.key;a.cf_file=dirty.fileid;a.cf_root=dirty.rootid;
    a.root_identity=q.root_identity;a.file_identity_g0=q.identities[0];a.before=metadata_values(capture);
    const auto wire=metadata_wire(a);const auto authority=metadata_hex(wire);
    need(metadata_wire(metadata_parse(authority))==wire,"META_PARENT_ROUNDTRIP");
    metadata_dirty_exact(capture,a,q,t,a.before);
    std::wstring command=L"\""+image.path+L"\" --metadata-child "+authority;
    need(command.size()<1024,"META_COMMAND_EXTENT");
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION pi{};
    // No inherited handles, shell, elevation, alternate executable or user input. Child has the same fixed environment.
    q.metadata_attempted=true;
    win(CreateProcessW(image.path.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
        nullptr,image.chain.back().name.c_str(),&startup,&pi),"META_CREATE_CHILD");
    q.metadata_created=true;need(pi.hProcess!=nullptr&&pi.hThread!=nullptr&&pi.dwProcessId!=0&&pi.dwProcessId!=a.parent,
        "META_CHILD_CREATED");
    tick(q);const auto now=GetTickCount64();
    need(now>=q.born&&now-q.born<119999,"META_CHILD_DEADLINE");
    const auto millis=static_cast<DWORD>(std::min<ULONGLONG>(10000,119999-(now-q.born)));
    need(millis>0&&WaitForSingleObject(pi.hProcess,millis)==WAIT_OBJECT_0,"META_CHILD_WAIT_UNKNOWN");
    q.metadata_natural=true;DWORD code=0;win(GetExitCodeProcess(pi.hProcess,&code),"META_CHILD_EXIT");
    q.metadata_child_class=code==0?1u:(code==77?2u:(code==78?3u:4u));
    bool thread_close=true,process_close=true;
    try{close(pi.hThread);}catch(...){thread_close=false;}
    try{close(pi.hProcess);}catch(...){process_close=false;}
    need(thread_close&&process_close,"META_CHILD_CLOSE_UNKNOWN");q.metadata_process_owners_closed=true;
    metadata_repeat_image(image);metadata_close_image(image);q.metadata_image_closed=true;
    tick(q);need(code==0,"META_CHILD_NOT_SUCCESS");q.metadata_child_done=true;
    metadata_repeat_dirs(chain,outer,view,q,t);
    metadata_dirty_exact(capture,a,q,t,chosen_metadata);
    quiet(q);need(q.calls.load()==callbacks_before,"META_CHILD_CALLBACK");tick(q);
}
int run(State& q) {
    need(env(L"GITHUB_ACTIONS")==L"true"&&env(L"RUNNER_ENVIRONMENT")==L"github-hosted"&&
        env(L"GITHUB_REPOSITORY")==L"strmt7/FlitzFS"&&env(L"RUNNER_OS")==L"Windows"&&env(L"RUNNER_ARCH")==L"X64","HOSTED_SCOPE");
    Token t=token();
    const bool medium=t.elevation==0&&t.integrity>=SECURITY_MANDATORY_MEDIUM_RID&&t.integrity<SECURITY_MANDATORY_HIGH_RID;
    std::printf("CFAPI_TOKEN type=%u elevated=%lu integrity_rid=%lu medium_non_elevated=%u\n",
        static_cast<unsigned>(t.type),static_cast<unsigned long>(t.elevation),static_cast<unsigned long>(t.integrity),medium?1u:0u);
    CF_PLATFORM_INFO platform{};cf(CfGetPlatformInfo(&platform),"PLATFORM");
    std::printf("CFAPI_PLATFORM build=%lu revision=%lu integration=%lu\n",
        static_cast<unsigned long>(platform.BuildNumber),static_cast<unsigned long>(platform.RevisionNumber),static_cast<unsigned long>(platform.IntegrationNumber));
    metadata_kat();
    const auto temp=env(L"RUNNER_TEMP");auto chain=hold_chain(temp);
    Dir outer=create_dir(temp+L"\\"+metadata_root,t);
    Dir store=create_dir(outer.name+L"\\store",t);Dir view=create_dir(outer.name+L"\\view",t);
    need(!same(outer.key,store.key)&&!same(outer.key,view.key)&&!same(store.key,view.key)&&
        outer.key.VolumeSerialNumber==chain.back().key.VolumeSerialNumber&&
        store.key.VolumeSerialNumber==outer.key.VolumeSerialNumber&&view.key.VolumeSerialNumber==outer.key.VolumeSerialNumber,"PRIVATE_DIRS");
    for(const auto& d:chain)need(!same(d.key,outer.key)&&!same(d.key,store.key)&&!same(d.key,view.key),"ANCESTRY");
    members(store.name,nullptr);members(view.name,nullptr);
    const auto backing=store.name+L"\\packed.rle",file=view.name+L"\\"+file_name;
    const auto record0_path=store.name+L"\\manifest-g0.bin",next_path=store.name+L"\\packed-g1.rle",record1_path=store.name+L"\\manifest-g1.bin";
    const auto p=pack();Body plain{};need(decode(p,plain)&&expected(plain),"CODEC");
    const auto p1=pack(1);Body plain1{};need(decode(p1,plain1,1)&&expected(plain1,1),"CODEC_G1");
    Range control{};CF_CALLBACK_PARAMETERS cp{};cp.ParamSize=static_cast<ULONG>(sizeof(cp));
    cp.FetchData.RequiredFileOffset=li(8193);cp.FetchData.RequiredLength=li(1);
    need(requested(&cp,control)&&control.off==8192&&control.len==4096,"RANGE_ALIGNED_CONTROL");
    cp.FetchData.RequiredFileOffset=li(65535);cp.FetchData.RequiredLength=li(-1);
    need(requested(&cp,control)&&control.off==61440&&control.len==4096,"RANGE_EOF_CONTROL");
    cp.FetchData.RequiredLength=li(2);need(!requested(&cp,control),"RANGE_OVERRUN_CONTROL");
    cp.FetchData.RequiredFileOffset=li(-1);need(!requested(&cp,control),"RANGE_NEGATIVE_CONTROL");
    cp.FetchData.RequiredFileOffset=li(0);cp.FetchData.RequiredLength=li(0);need(!requested(&cp,control),"RANGE_ZERO_CONTROL");
    Packed wrong=p;wrong[0]^=1;Body scratch{};need(!decode(wrong,scratch),"CODEC_MAGIC_CONTROL");
    wrong=p;wrong[8]=1;need(!decode(wrong,scratch),"CODEC_LENGTH_CONTROL");
    wrong=p;wrong[10]^=1;need(!decode(wrong,scratch),"CODEC_VALUE_CONTROL");
    q.backing_hash=sha(p.data(),encoded);const auto digest=sha(plain.data(),logical);
    need(hex(q.backing_hash)=="0383fdf28153aa213ccc37ee5f0b1d8c528f9f53de5e8eba0a1e921a055b0497"&&
        hex(digest)=="91421ddc434954065ee25c14556ee6e12b2f179d641f4c09b6249886939db353","CODEC_KAT");
    q.next_hash=sha(p1.data(),encoded);const auto digest1=sha(plain1.data(),logical);
    need(hex(q.next_hash)=="dcb868d8e5db919d1b67e491bd3b11349273d7c9eddab293099eef255d0a2de9"&&
        hex(digest1)=="f3fb79af731492f8bef10f46697934e894f1a4af2396a906f86516dd31661db4","CODEC_G1_KAT");
    auto d=descriptor(t,false);SECURITY_ATTRIBUTES sa{sizeof(sa),d,FALSE};
    HANDLE writer=opened(backing,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,&sa);
    need(LocalFree(d)==nullptr,"DESCRIPTOR_FREE");own_acl(writer,t,false);
    auto original=ordinary(writer,false,0);distinct_role(original.key,outer,chain,std::array<FILE_ID_INFO,2>{store.key,view.key});DWORD wrote=0;
    win(WriteFile(writer,p.data(),encoded,&wrote,nullptr),"BACKING_WRITE");need(wrote==encoded,"BACKING_WRITE_EXTENT");
    win(FlushFileBuffers(writer),"BACKING_FLUSH");auto written=ordinary(writer,false,encoded);
    need(same(original.key,written.key),"BACKING_ID");close(writer);
    q.backing=opened(backing,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(q.backing,t,false);q.backing_mark=ordinary(q.backing,false,encoded);
    need(same(q.backing_mark.key,written.key)&&!same(written.key,view.key)&&!same(written.key,store.key)&&
        written.key.VolumeSerialNumber==outer.key.VolumeSerialNumber,"BACKING_REOPEN");
    Packed cold{};need(read_packed(q,cold,scratch)&&sha(cold.data(),encoded)==q.backing_hash,"BACKING_COLD");
    const auto backing_allocation=standard(q.backing).AllocationSize.QuadPart;
    // Each CreateFile creates a separate file object/seek position, never DuplicateHandle.
    // Read sharing admits only reads, not data-write/delete; it is not a same-SID/privileged security guarantee.
    for(unsigned slot=0;slot<q.callback_backings.size();++slot){
        auto& held=q.callback_backings[slot];
        held=opened(backing,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
        need(held!=q.backing,"BACKING_SLOT_ALIAS");
        for(unsigned earlier=0;earlier<slot;++earlier)need(held!=q.callback_backings[earlier],"BACKING_SLOT_ALIAS");
        own_acl(held,t,false);need(stable(q.backing_mark,ordinary(held,false,encoded)),"BACKING_SLOT_MARK");
        Packed slot_cold{};need(read_packed_on(q,held,slot_cold,scratch)&&sha(slot_cold.data(),encoded)==q.backing_hash,"BACKING_SLOT_COLD");
        own_acl(held,t,false);need(stable(q.backing_mark,ordinary(held,false,encoded)),"BACKING_SLOT_REPEAT");tick(q);
    }
    // Same physical file but independent native positions. Reset only the main holder.
    win(SetFilePointerEx(q.backing,li(0),nullptr,FILE_BEGIN),"BACKING_MAIN_REWIND");
    for(auto held:q.callback_backings){
        LARGE_INTEGER pos{};win(SetFilePointerEx(held,li(0),&pos,FILE_CURRENT),"BACKING_SLOT_POSITION");
        need(pos.QuadPart==encoded,"BACKING_SLOT_INDEPENDENT_POSITION");
    }
    std::printf("CFAPI_BACKING_SLOTS_READY holders=8 same_file_id=1 separate_positions=1 cold_hash_each=1 read_share_only=1 encoded=%lu logical=%lu backing_allocation=%lld\n",
        static_cast<unsigned long>(encoded),static_cast<unsigned long>(logical),backing_allocation);
    const NTSTATUS rng=BCryptGenRandom(nullptr,q.root_identity.data(),static_cast<ULONG>(q.root_identity.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if(rng!=0)stop("ROOT_NONCE",static_cast<DWORD>(rng));
    const NTSTATUS object_rng=BCryptGenRandom(nullptr,q.object_id.data(),static_cast<ULONG>(q.object_id.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if(object_rng!=0)stop("OBJECT_NONCE",static_cast<DWORD>(object_rng));
    q.identities[0]=file_identity(q.object_id,0,digest);
    q.identities[1]=file_identity(q.object_id,1,digest1);
    need(q.root_identity!=digest&&q.root_identity!=digest1&&q.identities[0]!=q.identities[1]&&
        std::any_of(q.root_identity.begin(),q.root_identity.end(),[](auto n){return n!=0;}),"IDENTITY_DISTINCT");
    vault_members(store,1);
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);repeat_owned_dir(view,t);tick(q);
    CF_SYNC_REGISTRATION reg{};reg.StructSize=sizeof(reg);reg.ProviderName=owner_name;reg.ProviderVersion=provider_version;
    reg.SyncRootIdentity=q.root_identity.data();reg.SyncRootIdentityLength=static_cast<DWORD>(q.root_identity.size());
    CF_SYNC_POLICIES policy{};policy.StructSize=sizeof(policy);policy.Hydration.Primary=CF_HYDRATION_POLICY_PARTIAL;
    policy.Population.Primary=CF_POPULATION_POLICY_ALWAYS_FULL;policy.InSync=CF_INSYNC_POLICY_NONE;
    policy.HardLink=CF_HARDLINK_POLICY_NONE;policy.PlaceholderManagement=CF_PLACEHOLDER_MANAGEMENT_POLICY_DEFAULT;
    // No STREAMING_ALLOWED, platform auto dehydration, unrestricted management or root update.
    cf(CfRegisterSyncRoot(view.name.c_str(),&reg,&policy,CF_REGISTER_FLAG_NONE),"REGISTER");q.registered=true;repeat_dir(view,true);
    cf(CfConnectSyncRoot(view.name.c_str(),callbacks,&q,CF_CONNECT_FLAG_REQUIRE_PROCESS_INFO,&q.key),"CONNECT");q.connected=true;
    q.connection_ready.store(true);
    CF_PLACEHOLDER_CREATE_INFO entry{};entry.RelativeFileName=file_name;
    entry.FsMetadata.BasicInfo.FileAttributes=FILE_ATTRIBUTE_NORMAL;entry.FsMetadata.FileSize=li(logical);
    entry.FileIdentity=q.identities[0].data();entry.FileIdentityLength=static_cast<DWORD>(q.identities[0].size());
    entry.Flags=CF_PLACEHOLDER_CREATE_FLAG_MARK_IN_SYNC;
    DWORD processed=0;cf(CfCreatePlaceholders(view.name.c_str(),&entry,1,CF_CREATE_FLAG_STOP_ON_ERROR,&processed),"PLACEHOLDER_CREATE");
    need(processed==1&&entry.Result==S_OK,"PLACEHOLDER_RESULT");tick(q);
    // Observe the exact newly created placeholder without requesting any data.
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);repeat_owned_dir(view,t,true);members(view.name,file_name);
    HANDLE meta=opened(file,FILE_READ_ATTRIBUTES|READ_CONTROL,FILE_SHARE_READ|FILE_SHARE_WRITE,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    auto profile=placeholder_acl(meta,t);
    need(profile.exact&&(profile.user_owner||profile.default_owner),"ACL_SCOPE");
    auto initial=observe(meta,q);q.fileid.store(initial.fileid);q.rootid.store(initial.rootid);
    need(initial.key.VolumeSerialNumber==outer.key.VolumeSerialNumber&&!same(initial.key,written.key)&&
        !same(initial.key,outer.key)&&!same(initial.key,store.key)&&!same(initial.key,view.key)&&
        initial.disk==0&&initial.ranges==0&&q.calls.load()==0,"INITIAL_DEHYDRATED");
    for(const auto& ancestor:chain)need(!same(initial.key,ancestor.key),"INITIAL_ANCESTRY");
    root_registration(view,q,t);
    if(!profile.user_owner){
        // No privileges/impersonation, DACL write, arbitrary path or fallback.
        // Only the exact existing owner equal to the current token default may change.
        HANDLE edit=opened(file,FILE_READ_ATTRIBUTES|READ_CONTROL|WRITE_OWNER,FILE_SHARE_READ|FILE_SHARE_WRITE,
            OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
        auto before=observe(edit,q);auto repeat=placeholder_acl(edit,t);
        need(same_observed(initial,before)&&before.disk==0&&before.ranges==0&&repeat.exact&&
            !repeat.user_owner&&repeat.default_owner&&repeat.control==profile.control&&repeat.dacl==profile.dacl,
            "OWNER_REPAIR_REPEAT");
        need(same(id(meta),initial.key),"OWNER_META_REPEAT");
        repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);
        members(view.name,file_name);tick(q);quiet(q);need(q.calls.load()==0,"OWNER_REPAIR_CALLBACK");
        DWORD rc=SetSecurityInfo(edit,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION,t.user.data(),nullptr,nullptr,nullptr);
        if(rc!=ERROR_SUCCESS)stop("OWNER_REPAIR",rc);
        auto after=placeholder_acl(edit,t);auto changed=observe(edit,q);
        need(after.exact&&after.user_owner&&after.dacl==profile.dacl&&
            (after.control&(SE_DACL_PRESENT|SE_DACL_PROTECTED|SE_DACL_AUTO_INHERITED|SE_DACL_AUTO_INHERIT_REQ))==
            (profile.control&(SE_DACL_PRESENT|SE_DACL_PROTECTED|SE_DACL_AUTO_INHERITED|SE_DACL_AUTO_INHERIT_REQ))&&
            same_observed(initial,changed)&&changed.disk==0&&changed.ranges==0,"OWNER_REPAIR_RESULT");
        own_acl(edit,t,false,true);close(edit);
        std::puts("CFAPI_OWNER_REPAIR original_default_only=1 exact_dacl_unchanged=1 known_close=1");
    }
    own_acl(meta,t,false,true);auto admitted_initial=observe(meta,q);
    need(same_observed(initial,admitted_initial)&&admitted_initial.disk==0&&admitted_initial.ranges==0,"INITIAL_ACL_REPEAT");
    close(meta);repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);print_observed("initial",initial);
    VaultRecord<176> record0{};
    create_record(record0,record0_path,t,[&](const FILE_ID_INFO& key0){
        distinct_role(key0,outer,chain,std::array<FILE_ID_INFO,4>{store.key,view.key,initial.key,q.backing_mark.key});
        return manifest0(q,view,initial.key,key0,digest);
    });
    vault_members(store,2);need(q.calls.load()==0,"G0_MANIFEST_CALLBACK");tick(q);
    first_partial(file,initial,q);
    auto partial=snapshot(file,q,t);need(same_observed(initial,partial)&&partial.disk>=4096&&partial.disk<=logical&&partial.probe_cover==4096,"PARTIAL_OBSERVATION");
    print_observed("partial",partial);
    view_read(file,initial,q,2,partial.disk<logical);
    auto hydrated=snapshot(file,q,t);need(same_observed(initial,hydrated)&&hydrated.disk==logical,"HYDRATED");
    print_observed("hydrated",hydrated);
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);
    vault_members(store,2);record_read(record0.held,record0,t);
    need(read_packed(q,cold,scratch)&&sha(cold.data(),encoded)==q.backing_hash,"WB_OLD_BACKING");
    quiet(q);const unsigned before_dirty_callbacks=q.calls.load();
    // Ordinary Win32 write to the fully hydrated local file, not a provider transfer.
    HANDLE editor=opened(file,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL);
    own_acl(editor,t,false,true);auto edit_before=observe(editor,q);
    need(same_observed(initial,edit_before)&&edit_before.disk==logical,"WB_EDIT_VIEW");
    win(SetFilePointerEx(editor,li(8192),nullptr,FILE_BEGIN),"WB_EDIT_SEEK");
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);tick(q);
    q.dirty_written=true;DWORD edit_wrote=0;
    win(WriteFile(editor,plain1.data()+8192,4096,&edit_wrote,nullptr),"WB_EDIT_WRITE");
    need(edit_wrote==4096,"WB_EDIT_EXTENT");win(FlushFileBuffers(editor),"WB_EDIT_FLUSH");
    own_acl(editor,t,false,true);need(same(id(editor),initial.key),"WB_EDIT_ID_REPEAT");close(editor);
    quiet(q);need(q.calls.load()==before_dirty_callbacks,"WB_EDIT_CALLBACK");
    // Independent contention controls, before sole continuous share0 capture.
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);
    existing_contention(file,initial,q,t,before_dirty_callbacks);
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);
    HANDLE capture=opened(file,lease_access,0,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(capture,t,false,true);auto dirty=observe_for(capture,q,0,false);
    need(same_observed(initial,dirty)&&dirty.disk==logical&&dirty.modified==logical&&
        dirty.modified_ranges==1&&dirty.modified_cover==4096,"WB_DIRTY_SCOPE");
    // Share-none excludes the tested data/DELETE opens, not all metadata-only opens.
    // The child proves only this specific synthetic metadata operation, not a metadata CAS.
    const USN pre_metadata=file_usn(capture,dirty);
    metadata_mutate_child(capture,dirty,outer,view,chain,q,t,before_dirty_callbacks);
    own_acl(capture,t,false,true);auto post_metadata=observe_for(capture,q,0,false);
    need(same_observed(dirty,post_metadata)&&post_metadata.disk==logical&&post_metadata.modified==logical&&
        post_metadata.modified_ranges==1&&post_metadata.modified_cover==4096,"WB_METADATA_DIRTY_REPEAT");
    metadata_held(capture,dirty.key,q,t,"WB_META_AFTER_CHILD");
    const USN observed=file_usn(capture,dirty);Body captured{};
    std::printf("CFAPI_WB_METADATA_CHILD attempted=1 natural0=1 process_thread_closed=1 image_closed=1 attribute_only=1 exact_creation_lastwrite=1 before_capture_usn=1 usn_same_diagnostic=%u metadata_exclusion_claim=0\n",
        pre_metadata==observed?1u:0u);
    need(exact_read(capture,captured.data(),logical)&&expected(captured,1)&&sha(captured.data(),logical)==digest1,"WB_DIRTY_BYTES");
    own_acl(capture,t,false,true);auto dirty_after=observe_for(capture,q,0,false);
    need(same_observed(dirty,dirty_after)&&dirty_after.modified==dirty.modified&&
        dirty_after.modified_ranges==dirty.modified_ranges&&file_usn(capture,dirty_after)==observed,"WB_CAPTURE_REPEAT");
    metadata_held(capture,dirty.key,q,t,"WB_META_CAPTURE_REPEAT");
    later_contention(file,capture,dirty,q,t,before_dirty_callbacks,"pre_vault");
    own_acl(capture,t,false,true);const auto before_vault=observe_for(capture,q,0,false);
    need(same_observed(dirty,before_vault)&&before_vault.disk==logical&&before_vault.modified==logical&&
        before_vault.modified_ranges==1&&before_vault.modified_cover==4096&&
        file_usn(capture,before_vault)==observed,"WB_LEASE_PRE_VAULT_REPEAT");
    metadata_held(capture,dirty.key,q,t,"WB_META_PRE_VAULT");
    std::printf("CFAPI_WB_DIRTY edit_bytes=4096 modified=%lld modified_cover=%lld ranges=%lu cache=%lld writer_close=1 same_file=1 exact_g1=1 usn_nonzero=1 usn_repeat=1 mapped_dirty_full=1 known_unmap=1\n",
        dirty.modified,dirty.modified_cover,static_cast<unsigned long>(dirty.modified_ranges),dirty.disk);
    // G1 payload outside the view. Original G0 and manifest stay held; no replacement or deletion.
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);vault_members(store,2);tick(q);
    auto next_sd=descriptor(t,false);SECURITY_ATTRIBUTES next_sa{sizeof(next_sa),next_sd,FALSE};
    HANDLE next_writer=opened(next_path,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,&next_sa);
    need(LocalFree(next_sd)==nullptr,"G1_DESCRIPTOR_FREE");own_acl(next_writer,t,false);
    const auto next_birth=ordinary(next_writer,false,0);
    distinct_role(next_birth.key,outer,chain,std::array<FILE_ID_INFO,4>{store.key,view.key,initial.key,q.backing_mark.key});
    need(!same(next_birth.key,record0.mark.key),"G1_RECORD_ALIAS");
    DWORD next_wrote=0;win(WriteFile(next_writer,p1.data(),encoded,&next_wrote,nullptr),"G1_WRITE");
    need(next_wrote==encoded,"G1_WRITE_EXTENT");win(FlushFileBuffers(next_writer),"G1_FLUSH");
    const auto next_written=ordinary(next_writer,false,encoded);need(same(next_birth.key,next_written.key),"G1_CREATOR_ID");
    own_acl(next_writer,t,false);close(next_writer);
    q.next_backing=opened(next_path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(q.next_backing,t,false);q.next_mark=ordinary(q.next_backing,false,encoded);
    need(same(q.next_mark.key,next_written.key)&&q.next_backing!=q.backing,"G1_REOPEN");
    for(auto held:q.callback_backings)need(q.next_backing!=held,"G1_MAIN_SLOT_ALIAS");
    Packed next_cold{};need(read_packed_on(q,q.next_backing,next_cold,scratch,1)&&sha(next_cold.data(),encoded)==q.next_hash,"G1_COLD");
    next_slots(q,next_path,t,scratch);vault_members(store,3);
    VaultRecord<232> record1{};
    create_record(record1,record1_path,t,[&](const FILE_ID_INFO& manifest_key){
        distinct_role(manifest_key,outer,chain,std::array<FILE_ID_INFO,6>{store.key,view.key,initial.key,q.backing_mark.key,record0.mark.key,q.next_mark.key});
        return manifest1(q,view,initial.key,record0.mark.key,observed,digest,digest1);
    });
    vault_members(store,4);record_read(record0.held,record0,t);record_read(record1.held,record1,t);
    q.vault_committed=true;q.next_ready.store(true);
    std::puts("CFAPI_WB_VAULT g0_payload=200 g0_manifest=176 g1_payload=200 g1_manifest=232 both_create_new_flush_known_close_cold=1 old_retained=1 g1_read_slots=8");
    // Observed USN remains a diagnostic. Continuous share0 data custody is B's authority.
    own_acl(capture,t,false,true);auto pre_update=observe_for(capture,q,0,false);
    need(same_observed(dirty,pre_update)&&pre_update.modified==dirty.modified&&
        pre_update.modified_ranges==dirty.modified_ranges&&file_usn(capture,pre_update)==observed,"WB_STALE_USN");
    win(SetFilePointerEx(capture,li(0),nullptr,FILE_BEGIN),"WB_CAPTURE_REWIND");
    Body repeat_plain{};need(exact_read(capture,repeat_plain.data(),logical)&&repeat_plain==captured&&sha(repeat_plain.data(),logical)==digest1,"WB_CAPTURE_REPEAT_BYTES");
    own_acl(capture,t,false,true);need(file_usn(capture,pre_update)==observed,"WB_USN_BEFORE_UPDATE");
    later_contention(file,capture,dirty,q,t,before_dirty_callbacks,"pre_update");
    own_acl(capture,t,false,true);const auto last_dirty=observe_for(capture,q,0,false);
    need(same_observed(dirty,last_dirty)&&last_dirty.disk==logical&&last_dirty.modified==logical&&
        last_dirty.modified_ranges==1&&last_dirty.modified_cover==4096&&
        file_usn(capture,last_dirty)==observed,"WB_LEASE_LAST_DIRTY");
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);vault_members(store,4);
    quiet(q);need(q.calls.load()==before_dirty_callbacks&&q.vault_committed&&q.next_ready.load()&&
        q.generation.load()==0&&observed>0&&file_usn(capture,last_dirty)==observed,"WB_UPDATE_GATE");
    metadata_held(capture,dirty.key,q,t,"WB_META_PRE_UPDATE");
    q.identity_update_attempted=true;
    // New B data-lease protocol only: explicit NULL comparator, never USN CAS/fallback.
    // No FS metadata input, invalidated ranges, dehydrate or second update.
    cf(CfUpdatePlaceholder(capture,nullptr,q.identities[1].data(),static_cast<DWORD>(q.identities[1].size()),
        nullptr,0,CF_UPDATE_FLAG_MARK_IN_SYNC,nullptr,nullptr),"WB_UPDATE_LEASE");
    q.identity_switched=true;
    own_acl(capture,t,false,true);auto switched=observe_for(capture,q,1,true);
    const USN observed_after=file_usn(capture,switched);
    need(same_observed(initial,switched)&&switched.disk==logical&&observed_after>0,"WB_NEW_IDENTITY");
    metadata_held(capture,initial.key,q,t,"WB_META_POST_UPDATE");
    win(SetFilePointerEx(capture,li(0),nullptr,FILE_BEGIN),"WB_NEW_REWIND");
    need(exact_read(capture,repeat_plain.data(),logical)&&repeat_plain==captured&&sha(repeat_plain.data(),logical)==digest1,"WB_NEW_BYTES");
    later_contention(file,capture,switched,q,t,before_dirty_callbacks,"post_update");
    own_acl(capture,t,false,true);auto new_again=observe_for(capture,q,1,true);
    need(same_observed(switched,new_again)&&new_again.disk==logical&&file_usn(capture,new_again)==observed_after,
        "WB_NEW_REPEAT");
    metadata_held(capture,initial.key,q,t,"WB_META_POST_UPDATE_REPEAT");
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);vault_members(store,4);
    quiet(q);need(q.calls.load()==before_dirty_callbacks,"WB_UPDATE_CALLBACK");
    q.generation.store(1);q.clean_confirmed=true;close(capture);quiet(q);
    need(q.calls.load()==before_dirty_callbacks,"WB_CAPTURE_CLOSE_CALLBACK");
    std::puts("CFAPI_WB_LEASE_UPDATE continuous_share_none=1 null_comparator=1 usn_compare=0 observed_pre_post_nonzero_repeat=1 identity_g1=1 mark_in_sync=1 modified_zero=1 full_g1=1 no_dehydrate=1 known_capture_close=1");
    // Separate exact clean G1 reclaim; neither the old nor new vault is deleted.
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);vault_members(store,4);
    record_read(record0.held,record0,t);record_read(record1.held,record1,t);
    need(read_packed(q,cold,scratch)&&sha(cold.data(),encoded)==q.backing_hash&&
        read_packed_on(q,q.next_backing,next_cold,scratch,1)&&sha(next_cold.data(),encoded)==q.next_hash,"WB_RECLAIM_VAULT");
    HANDLE lease=opened(file,lease_access,0,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(lease,t,false,true);auto admitted=observe(lease,q);
    const USN reclaim_usn=file_usn(lease,admitted);
    need(same_observed(initial,admitted)&&admitted.disk==logical&&q.clean_confirmed&&q.vault_committed&&q.generation.load()==1,"WB_RECLAIM_LEASE");
    metadata_held(lease,initial.key,q,t,"WB_META_RECLAIM_ADMIT");
    later_contention(file,lease,admitted,q,t,before_dirty_callbacks,"pre_reclaim");
    Body lease_plain{};need(exact_read(lease,lease_plain.data(),logical)&&expected(lease_plain,1)&&sha(lease_plain.data(),logical)==digest1,"WB_RECLAIM_BYTES");
    own_acl(lease,t,false,true);auto confirmed=observe(lease,q);
    need(same_observed(initial,confirmed)&&confirmed.disk==logical&&file_usn(lease,confirmed)==reclaim_usn,"WB_RECLAIM_REPEAT");
    metadata_held(lease,initial.key,q,t,"WB_META_RECLAIM_REPEAT");
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);vault_members(store,4);
    quiet(q);need(q.calls.load()==before_dirty_callbacks,"WB_RECLAIM_CALLBACK");tick(q);
    metadata_held(lease,initial.key,q,t,"WB_META_PRE_DEHYDRATE");
    q.reclaim_attempted=true;cf(CfDehydratePlaceholder(lease,li(0),li(logical),CF_DEHYDRATE_FLAG_NONE,nullptr),"WB_DEHYDRATE");
    auto reclaimed=observe(lease,q);need(same_observed(initial,reclaimed)&&reclaimed.disk==0&&reclaimed.ranges==0,"WB_RECLAIM_RANGE");
    metadata_held(lease,initial.key,q,t,"WB_META_POST_DEHYDRATE");
    close(lease);print_observed("reclaimed",reclaimed);tick(q);
    view_read(file,initial,q,3,true);
    auto rehydrated=snapshot(file,q,t,&initial.key,"WB_META_REHYDRATED");need(same_observed(initial,rehydrated)&&rehydrated.disk==logical,"WB_REHYDRATED");
    print_observed("rehydrated",rehydrated);quiet(q);
    cf(CfDisconnectSyncRoot(q.key),"DISCONNECT");q.connected=false;quiet(q);
    view_read(file,initial,q,0,false);
    auto final_view=snapshot(file,q,t,&initial.key,"WB_META_FINAL_VIEW");need(same_observed(initial,final_view)&&final_view.disk==logical,"WB_FINAL_HYDRATED");
    root_registration(view,q,t);members(view.name,file_name);vault_members(store,4);
    record_read(record0.held,record0,t);record_read(record1.held,record1,t);
    need(read_packed(q,cold,scratch)&&sha(cold.data(),encoded)==q.backing_hash&&
        read_packed_on(q,q.next_backing,next_cold,scratch,1)&&sha(next_cold.data(),encoded)==q.next_hash,"WB_FINAL_VAULT");
    retire_slots(q,t,scratch,1);retire_slots(q,t,scratch,0);
    std::puts("CFAPI_WB_SLOT_RETIRE g0=8 g1=8 cold_repeat_each=1 known_close_each=1 after_disconnect=1 active=0");
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);
    for(const auto& ancestor:chain)repeat_dir(ancestor);
    tick(q);need(q.clean_confirmed&&q.vault_committed&&q.generation.load()==1&&q.active.load()==0,"WB_UNREGISTER_GATE");
    const auto before_unregister=snapshot(file,q,t,&initial.key,"WB_META_PRE_UNREGISTER");
    need(same_observed(initial,before_unregister)&&before_unregister.disk==logical&&q.metadata_checks==13,"WB_META_UNREGISTER_GATE");
    cf(CfUnregisterSyncRoot(view.name.c_str()),"WB_UNREGISTER");q.unregistered=true;
    HANDLE survivor=opened(file,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(survivor,t,false,true);need(same(ordinary(survivor,false,logical).key,initial.key),"WB_SURVIVOR_ID");
    metadata_held(survivor,initial.key,q,t,"WB_META_SURVIVOR_OPEN");
    Body latest{};need(exact_read(survivor,latest.data(),logical)&&expected(latest,1)&&sha(latest.data(),logical)==digest1,"WB_SURVIVOR_BYTES");
    own_acl(survivor,t,false,true);need(same(ordinary(survivor,false,logical).key,initial.key),"WB_SURVIVOR_ID_REPEAT");
    metadata_held(survivor,initial.key,q,t,"WB_META_SURVIVOR_REPEAT");
    close(survivor);repeat_dir(view);members(view.name,file_name);
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);vault_members(store,4);
    post_payload(q,backing,t,scratch,0);post_record(record0,record0_path,t);
    post_payload(q,next_path,t,scratch,1);post_record(record1,record1_path,t);
    std::puts("CFAPI_WB_POST_VAULT g0_payload=1 g0_manifest=1 g1_payload=1 g1_manifest=1 exact_independent_cold_close_each=1 survivor_same_id_owner_g1_close=1");
    close(record1.held);close(q.next_backing);close(record0.held);close(q.backing);close(view.h);close(store.h);close(outer.h);
    for(auto i=chain.rbegin();i!=chain.rend();++i)close(i->h);
    tick(q);need(q.calls.load()==q.accepted.load()&&q.calls.load()<=8&&q.cancelled.load()==0,"WB_CALLBACK_TOTAL");
    need(q.metadata_attempted&&q.metadata_created&&q.metadata_natural&&q.metadata_process_owners_closed&&
        q.metadata_image_closed&&q.metadata_child_done&&q.metadata_child_class==1&&q.metadata_checks==15,
        "WB_META_FINAL_GATE");
    std::puts("CFAPI_WB_METADATA_PASS child_process=1 exact_creation_lastwrite=1 checks=15 continuous_capture_data_exclusion=1 null_metadata_update=1 durable_payload_both=1 durable_timestamp_authority=0 no_metadata_cas=1 no_metadata_exclusion=1");
    print_fetch_diagnostics(q);
    std::printf("FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA PASS logical=65536 encoded_each=200 g0_sha=%s g1_sha=%s g0_packed_sha=%s g1_packed_sha=%s fetch_calls=%u transfer_success=%u cancelled=0 dirty_capture=1 durable_both=1 nonzero_usn_compare=0 lease_data_exclusion=1 preexisting_denials=4 later_denials=12 clean_identity_g1=1 reclaim_clean=1 rehydrate_g1=1 unregistered=1 survivor=1 post_vault=1 local_ntfs=1 same_volume=1 distinct_volume=0 network_provider=0 custom_driver=0 physical_cold=0 medium_non_elevated=%u store_eligible=0\n",
        hex(digest).c_str(),hex(digest1).c_str(),hex(q.backing_hash).c_str(),hex(q.next_hash).c_str(),q.calls.load(),q.accepted.load(),medium?1u:0u);
    return 0;
}
}
int wmain(int argc,wchar_t** argv) {
    // The only child mode uses the fixed private relation token. No child stdout/stderr.
    if(argc==3&&argv[1]!=nullptr&&argv[2]!=nullptr&&std::wcscmp(argv[1],L"--metadata-child")==0){
        try{return metadata_child(argv[2]);}catch(...){return 78;}
    }
    auto* q=new State; // retained through any failed/unknown callback/close; no cleanup retry.
    try{
        need(argc==1,"ARGC");return run(*q); // Context stays allocated until natural process exit, even after disconnect.
    } catch(const Failure& e){
        q->bad.store(true);q->phase.store(0);
        // No unregister, deletion, forced close, retry or next operation on HOLD.
        print_fetch_diagnostics(*q);
        std::printf("FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD phase=%s code=0x%08lx registered=%u connected=%u unregistered=%u fetch_calls=%u transfer_success=%u cancelled=%u callback_hr=0x%08lx retention=process_exit_no_cleanup_claim\n",
            e.phase,static_cast<unsigned long>(e.code),q->registered?1u:0u,q->connected?1u:0u,q->unregistered?1u:0u,
            q->calls.load(),q->accepted.load(),q->cancelled.load(),static_cast<unsigned long>(q->callback_hr.load()));
        std::printf("CFAPI_WB_METADATA_HOLD attempted=%u child_created=%u known_natural=%u known_process_owners_close=%u known_image_close=%u child_class=%u child_success_receipt=%u chosen_repeats=%u metadata_exclusion_claim=0 durable_timestamp_authority=0 no_retry=1\n",
            q->metadata_attempted?1u:0u,q->metadata_created?1u:0u,q->metadata_natural?1u:0u,
            q->metadata_process_owners_closed?1u:0u,q->metadata_image_closed?1u:0u,q->metadata_child_class,
            q->metadata_child_done?1u:0u,q->metadata_checks);
        std::printf("CFAPI_WB_RETENTION dirty_write_may_have_occurred=%u vault_committed=%u identity_update_may_have_occurred=%u identity_switched=%u clean_confirmed=%u reclaim_may_have_occurred=%u no_delete_requested=1 no_retry=1\n",
            q->dirty_written?1u:0u,q->vault_committed?1u:0u,q->identity_update_attempted?1u:0u,q->identity_switched?1u:0u,q->clean_confirmed?1u:0u,q->reclaim_attempted?1u:0u);return 78;
    } catch(...){
        q->bad.store(true);q->phase.store(0);
        print_fetch_diagnostics(*q);
        std::puts("FLITZ_CFAPI_LOCAL_WRITEBACK_LEASE_B_METADATA HOLD phase=UNEXPECTED known_cleanup=0");return 78;
    }
}
