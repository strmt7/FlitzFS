// Original disposable hosted CFAPI read/reclaim proof, not a product mount.
// No remote service, supplied path, shell integration, driver install or volume creation.
#include "../src/cfapi_standalone_transport.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

namespace {
using namespace flitz::standalone_cfapi;
constexpr DWORD runs = 64;
constexpr DWORD run_length = logical / runs;
constexpr DWORD encoded = 8 + 3 * runs;
constexpr wchar_t file_name[] = L"payload.bin";
constexpr wchar_t owner_name[] = L"FlitzFS disposable hosted CFAPI proof";
constexpr wchar_t provider_version[] = L"1";
constexpr std::array<unsigned char, 8> magic{70,76,73,84,90,82,76,49};
using Packed = std::array<unsigned char, encoded>;
unsigned char value(DWORD i) {
    return static_cast<unsigned char>((37u*i + 19u + 11u*(i % 7u)) & 255u);
}
Packed pack() {
    Packed p{};
    std::copy(magic.begin(), magic.end(), p.begin());
    for (DWORD i=0; i<runs; ++i) {
        const DWORD at=8+3*i;
        p[at]=static_cast<unsigned char>(run_length & 255u);
        p[at+1]=static_cast<unsigned char>(run_length >> 8u);
        p[at+2]=value(i);
    }
    return p;
}
bool decode(const Packed& p, Body& b) {
    if (!std::equal(magic.begin(),magic.end(),p.begin())) return false;
    DWORD out=0;
    for (DWORD i=0; i<runs; ++i) {
        const DWORD at=8+3*i;
        const DWORD n=static_cast<DWORD>(p[at]) | (static_cast<DWORD>(p[at+1])<<8u);
        if (n!=run_length || n>logical-out || p[at+2]!=value(i)) return false;
        std::fill_n(b.begin()+out,n,p[at+2]); out+=n;
    }
    return out==logical;
}
bool expected(const Body& b) {
    for (DWORD i=0; i<logical; ++i) if(b[i]!=value(i/run_length)) return false;
    return true;
}
enum class FetchReason : unsigned {
    pending=0,accepted,identity,range,active_cap,cap,deadline,bad,phase,process_missing,process_extent,process_pid,backing,
    post_read_bad,post_read_deadline,transfer,post_transfer_bad,post_transfer_deadline,exception
};
struct FetchDiagnostic {
    std::atomic<unsigned> entered{0},done{0},phase{0},active{0},owns{0},bounded{0};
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
    std::array<unsigned char,32> root_identity{},file_identity{};
    HANDLE backing=INVALID_HANDLE_VALUE;
    std::array<HANDLE,8> callback_backings{};
    Mark backing_mark{};Digest backing_hash{};
    bool registered=false,connected=false,unregistered=false;
    CF_CONNECTION_KEY key{};
    bool time() const {const auto now=GetTickCount64();return now>=born&&now-born<120000;}
};
void tick(const State& q){need(q.time()&&!q.bad.load(),"DEADLINE_OR_CALLBACK");}
bool read_packed_on(const State& q,HANDLE held,Packed& p,Body& b) {
    if(held==INVALID_HANDLE_VALUE||held==nullptr||!stable(q.backing_mark,ordinary(held,false,encoded)))return false;
    if(!SetFilePointerEx(held,li(0),nullptr,FILE_BEGIN)||
        !exact_read(held,p.data(),encoded))return false;
    return p==pack()&&decode(p,b)&&expected(b)&&
        stable(q.backing_mark,ordinary(held,false,encoded));
}
bool read_packed(State& q,Packed& p,Body& b) {
    return read_packed_on(q,q.backing,p,b);
}
bool request_identity(const State& q,const CF_CALLBACK_INFO* i) {
    return i&&i->StructSize>=sizeof(CF_CALLBACK_INFO)&&i->CallbackContext==&q&&
        q.connection_ready.load()&&std::memcmp(&i->ConnectionKey,&q.key,sizeof(q.key))==0&&
        i->FileId.QuadPart!=0&&i->FileId.QuadPart==q.fileid.load()&&
        i->SyncRootFileId.QuadPart!=0&&i->SyncRootFileId.QuadPart==q.rootid.load()&&
        i->FileSize.QuadPart==logical&&i->FileIdentity&&i->FileIdentityLength==q.file_identity.size()&&
        std::memcmp(i->FileIdentity,q.file_identity.data(),q.file_identity.size())==0&&
        i->SyncRootIdentity&&i->SyncRootIdentityLength==q.root_identity.size()&&
        std::memcmp(i->SyncRootIdentity,q.root_identity.data(),q.root_identity.size())==0;
}
void CALLBACK fetch(const CF_CALLBACK_INFO* i,const CF_CALLBACK_PARAMETERS* p) {
    if(!i||i->StructSize<sizeof(CF_CALLBACK_INFO)||!i->CallbackContext)return;
    auto& q=*static_cast<State*>(i->CallbackContext);
    const auto active=q.active.fetch_add(1);const auto count=q.calls.fetch_add(1);
    auto* diagnostic=count<q.fetch_diagnostics.size()?&q.fetch_diagnostics[count]:nullptr;
    bool owns=request_identity(q,i),ok=false,sent=false;Range r{};
    const bool bounded=requested(p,r);
    FetchReason cause=FetchReason::pending;
    try {
        // Preserve the exact old admission ordering, with at most eight separate backing readers.
        // Each atomic ordinal owns one fixed holder for its sole read; no shared offset or lock through CfExecute.
        // No callback logs until the owner observes atomics. Do not retain native callback pointers.
        // Cancel stays sticky; a race at the last check/transfer is not a no-transfer guarantee.
        const auto phase=q.phase.load();
        if(diagnostic){
            diagnostic->phase.store(phase);diagnostic->active.store(std::min(active,8u));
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
            if(!read_packed_on(q,q.callback_backings[count],z,body))cause=FetchReason::backing;
            else if(q.bad.load())cause=FetchReason::post_read_bad;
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
    DWORD ranges=0;LONGLONG range_bytes=0,probe_cover=0;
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
Observed observe(HANDLE h,State& q) {
    Observed o{};o.key=id(h);auto s=standard(h);
    need(!s.Directory&&s.NumberOfLinks==1&&s.EndOfFile.QuadPart==logical,"PLACEHOLDER_EXTENT");
    o.allocation=s.AllocationSize.QuadPart;
    alignas(CF_PLACEHOLDER_STANDARD_INFO) std::array<unsigned char,512> b{};DWORD n=0;
    cf(CfGetPlaceholderInfo(h,CF_PLACEHOLDER_INFO_STANDARD,b.data(),static_cast<DWORD>(b.size()),&n),"PLACEHOLDER_INFO");
    constexpr auto off=offsetof(CF_PLACEHOLDER_STANDARD_INFO,FileIdentity);
    need(n>=off&&n<=b.size()&&n-off>=q.file_identity.size(),"PLACEHOLDER_INFO_EXTENT");
    CF_PLACEHOLDER_STANDARD_INFO info{};std::memcpy(&info,b.data(),off);
    need(info.FileIdentityLength==q.file_identity.size()&&
        std::memcmp(b.data()+off,q.file_identity.data(),q.file_identity.size())==0&&
        info.FileId.QuadPart!=0&&info.SyncRootFileId.QuadPart!=0&&info.ModifiedDataSize.QuadPart==0&&
        info.InSyncState==CF_IN_SYNC_STATE_IN_SYNC&&known_nonpinned_fixture_state(info.PinState),"PLACEHOLDER_IDENTITY");
    o.fileid=info.FileId.QuadPart;o.rootid=info.SyncRootFileId.QuadPart;o.disk=info.OnDiskDataSize.QuadPart;
    DWORD modified=0;o.range_bytes=range_bytes(h,CF_PLACEHOLDER_RANGE_INFO_ONDISK,o.ranges,&o.probe_cover);
    need(range_bytes(h,CF_PLACEHOLDER_RANGE_INFO_MODIFIED,modified)==0&&modified==0&&
        o.disk>=0&&o.disk<=logical&&o.disk==o.range_bytes,"PLACEHOLDER_CLEAN");
    return o;
}
Observed snapshot(const std::wstring& path,State& q,Token& t) {
    HANDLE h=opened(path,FILE_READ_ATTRIBUTES|READ_CONTROL,FILE_SHARE_READ|FILE_SHARE_WRITE,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(h,t,false,true);
    auto o=observe(h,q);close(h);return o;
}
bool same_observed(const Observed& a,const Observed& b) {
    return same(a.key,b.key)&&a.fileid==b.fileid&&a.rootid==b.rootid;
}
void print_fetch_diagnostics(const State& q) {
    const unsigned count=q.calls.load(),n=std::min(count,8u);
    for(unsigned j=0;j<n;++j){
        const auto& d=q.fetch_diagnostics[j];
        const unsigned done=d.done.load();
        std::printf("CFAPI_FETCH_DIAG ordinal=%u entered=%u done=%u phase=%u active_class=%u owns=%u bounded=%u off=%lld len=%lld reason=%s data_attempt=%u data_hr=0x%08lx negative_attempt=%u negative_hr=0x%08lx\n",
            j,d.entered.load(),done,d.phase.load(),d.active.load(),d.owns.load(),d.bounded.load(),d.off.load(),d.len.load(),
            done?fetch_reason(d.reason.load()):"PENDING",d.data_attempt.load(),static_cast<unsigned long>(d.data_hr.load()),
            d.negative_attempt.load(),static_cast<unsigned long>(d.negative_hr.load()));
    }
    std::printf("CFAPI_FETCH_DIAG_TOTAL observed=%u slots=%u overflow=%u active_now=%u\n",count,n,count>8?1u:0u,std::min(q.active.load(),8u));
}
bool exact_view_read(HANDLE h,Body& b,unsigned phase) {
    DWORD got=0;const BOOL first=ReadFile(h,b.data(),logical,&got,nullptr);
    const DWORD first_error=first?ERROR_SUCCESS:GetLastError();
    BOOL eof=FALSE;DWORD extra_count=0,eof_error=ERROR_SUCCESS;bool attempted=false,match=false;
    if(first&&got==logical){
        unsigned char extra=0;extra_count=1;attempted=true;eof=ReadFile(h,&extra,1,&extra_count,nullptr);
        eof_error=eof?ERROR_SUCCESS:GetLastError();
        if(eof&&extra_count==0)match=expected(b);
    }
    std::printf("CFAPI_FULL_READ_DIAG phase=%u first_ok=%u first_bytes=%lu first_error=0x%08lx eof_attempt=%u eof_ok=%u eof_bytes=%lu eof_error=0x%08lx exact_plain=%u\n",
        phase,first?1u:0u,static_cast<unsigned long>(std::min(got,logical+1u)),static_cast<unsigned long>(first_error),
        attempted?1u:0u,eof?1u:0u,static_cast<unsigned long>(std::min(extra_count,DWORD{2})),static_cast<unsigned long>(eof_error),match?1u:0u);
    return first&&got==logical&&attempted&&eof&&extra_count==0&&match;
}
void view_read(const std::wstring& path,const Observed& base,State& q,unsigned phase,bool callback_required) {
    tick(q);need(q.active.load()==0,"READ_ENTRY");const unsigned previous=q.accepted.load();
    q.phase.store(phase);
    HANDLE h=opened(path,GENERIC_READ,FILE_SHARE_READ,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL);
    need(same(id(h),base.key),"READ_ID");Body b{};
    need(exact_view_read(h,b,phase),"READ_BYTES");need(same(id(h),base.key),"READ_ID_REPEAT");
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
    const auto temp=env(L"RUNNER_TEMP");auto chain=hold_chain(temp);
    Dir outer=create_dir(temp+L"\\flitz-cfapi-fixture-r1",t);
    Dir store=create_dir(outer.name+L"\\store",t);Dir view=create_dir(outer.name+L"\\view",t);
    need(!same(outer.key,store.key)&&!same(outer.key,view.key)&&!same(store.key,view.key)&&
        outer.key.VolumeSerialNumber==chain.back().key.VolumeSerialNumber&&
        store.key.VolumeSerialNumber==outer.key.VolumeSerialNumber&&view.key.VolumeSerialNumber==outer.key.VolumeSerialNumber,"PRIVATE_DIRS");
    for(const auto& d:chain)need(!same(d.key,outer.key)&&!same(d.key,store.key)&&!same(d.key,view.key),"ANCESTRY");
    members(store.name,nullptr);members(view.name,nullptr);
    const auto backing=store.name+L"\\packed.rle",file=view.name+L"\\"+file_name;
    const auto p=pack();Body plain{};need(decode(p,plain)&&expected(plain),"CODEC");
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
    auto d=descriptor(t,false);SECURITY_ATTRIBUTES sa{sizeof(sa),d,FALSE};
    HANDLE writer=opened(backing,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,&sa);
    need(LocalFree(d)==nullptr,"DESCRIPTOR_FREE");own_acl(writer,t,false);
    auto original=ordinary(writer,false,0);DWORD wrote=0;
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
    q.file_identity=digest;
    need(q.root_identity!=q.file_identity&&std::any_of(q.root_identity.begin(),q.root_identity.end(),[](auto n){return n!=0;}),"IDENTITY_DISTINCT");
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
    entry.FileIdentity=q.file_identity.data();entry.FileIdentityLength=static_cast<DWORD>(q.file_identity.size());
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
    first_partial(file,initial,q);
    auto partial=snapshot(file,q,t);need(same_observed(initial,partial)&&partial.disk>=4096&&partial.disk<=logical&&partial.probe_cover==4096,"PARTIAL_OBSERVATION");
    print_observed("partial",partial);
    view_read(file,initial,q,2,partial.disk<logical);
    auto hydrated=snapshot(file,q,t);need(same_observed(initial,hydrated)&&hydrated.disk==logical,"HYDRATED");
    print_observed("hydrated",hydrated);
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);
    need(read_packed(q,cold,scratch)&&sha(cold.data(),encoded)==q.backing_hash,"RECLAIM_BACKING");
    tick(q);
    // Exclusive native share-none is intentionally confined to this own fixture.
    // No writer writes plaintext here. In a product use a separately qualified oplock/generation lease.
    HANDLE lease=opened(file,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(lease,t,false,true);auto admitted=observe(lease,q);
    need(same_observed(initial,admitted)&&admitted.disk==logical,"RECLAIM_LEASE");
    Body lease_plain{};need(exact_read(lease,lease_plain.data(),logical)&&expected(lease_plain)&&sha(lease_plain.data(),logical)==digest,"RECLAIM_LEASE_BYTES");
    own_acl(lease,t,false,true);auto confirmed=observe(lease,q);
    need(same_observed(initial,confirmed)&&confirmed.disk==logical,"RECLAIM_LEASE_REPEAT");tick(q);
    cf(CfDehydratePlaceholder(lease,li(0),li(logical),CF_DEHYDRATE_FLAG_NONE,nullptr),"DEHYDRATE");
    auto reclaimed=observe(lease,q);need(same_observed(initial,reclaimed)&&reclaimed.disk==0&&reclaimed.ranges==0,"RECLAIM_RANGE");
    close(lease);print_observed("reclaimed",reclaimed);tick(q);
    view_read(file,initial,q,3,true);
    auto rehydrated=snapshot(file,q,t);need(same_observed(initial,rehydrated)&&rehydrated.disk==logical,"REHYDRATED");
    print_observed("rehydrated",rehydrated);quiet(q);
    cf(CfDisconnectSyncRoot(q.key),"DISCONNECT");q.connected=false;quiet(q);
    view_read(file,initial,q,0,false); // fresh handle, cache read while provider disconnected
    auto final=snapshot(file,q,t);need(same_observed(initial,final)&&final.disk==logical,"FINAL_HYDRATED");
    root_registration(view,q,t);members(view.name,file_name);members(store.name,L"packed.rle");
    need(read_packed(q,cold,scratch)&&sha(cold.data(),encoded)==q.backing_hash,"FINAL_BACKING");
    need(!q.connected&&q.active.load()==0,"BACKING_SLOT_RETIRE_GATE");
    for(auto held:q.callback_backings){
        own_acl(held,t,false);need(stable(q.backing_mark,ordinary(held,false,encoded)),"BACKING_SLOT_FINAL_MARK");
        Packed slot_cold{};need(read_packed_on(q,held,slot_cold,scratch)&&sha(slot_cold.data(),encoded)==q.backing_hash,"BACKING_SLOT_FINAL_COLD");
        own_acl(held,t,false);need(stable(q.backing_mark,ordinary(held,false,encoded)),"BACKING_SLOT_FINAL_REPEAT");tick(q);
    }
    for(auto holder=q.callback_backings.rbegin();holder!=q.callback_backings.rend();++holder)close(*holder);
    tick(q);
    std::puts("CFAPI_BACKING_SLOTS_CLOSED holders=8 cold_repeat_each=1 known_close_each=1 after_disconnect=1 active=0");
    repeat_owned_dir(outer,t);repeat_owned_dir(store,t);root_registration(view,q,t);
    for(const auto& a:chain)repeat_dir(a);
    tick(q);cf(CfUnregisterSyncRoot(view.name.c_str()),"UNREGISTER");q.unregistered=true;
    // Unregister can skip files. Verify this exact fully hydrated own file survived as ordinary.
    HANDLE survivor=opened(file,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    own_acl(survivor,t,false,true);
    need(same(ordinary(survivor,false,logical).key,initial.key),"SURVIVOR_ID");
    Body latest{};need(exact_read(survivor,latest.data(),logical)&&expected(latest)&&sha(latest.data(),logical)==digest,"SURVIVOR_BYTES");
    own_acl(survivor,t,false,true);need(same(ordinary(survivor,false,logical).key,initial.key),"SURVIVOR_ID_REPEAT");
    close(survivor);repeat_dir(view);members(view.name,file_name);
    close(q.backing);close(view.h);close(store.h);close(outer.h);
    for(auto i=chain.rbegin();i!=chain.rend();++i)close(i->h);
    tick(q);
    print_fetch_diagnostics(q);
    std::printf("FLITZ_CFAPI_LOCAL_READ_R1 PASS logical=%lu encoded=%lu backing_allocation=%lld backing_sha=%s logical_sha=%s fetch_calls=%u transfer_success=%u cancelled=%u reclaim_lease_read=1 fully_hydrated_before_unregister=1 unregistered=1 survivor=1 read_paths=5 local_ntfs=1 same_volume=1 distinct_volume=0 network_provider=0 custom_driver=0 writeback=0 physical_cold=0 medium_non_elevated=%u store_eligible=0\n",
        static_cast<unsigned long>(logical),static_cast<unsigned long>(encoded),backing_allocation,
        hex(q.backing_hash).c_str(),hex(digest).c_str(),q.calls.load(),q.accepted.load(),q.cancelled.load(),medium?1u:0u);
    return 0;
}
}
int wmain(int argc,wchar_t**) {
    auto* q=new State; // retained through any failed/unknown callback/close; no cleanup retry.
    try{
        need(argc==1,"ARGC");return run(*q); // Context stays allocated until natural process exit, even after disconnect.
    } catch(const Failure& e){
        q->bad.store(true);q->phase.store(0);
        // No unregister, deletion, forced close, retry or next operation on HOLD.
        print_fetch_diagnostics(*q);
        std::printf("FLITZ_CFAPI_LOCAL_READ_R1 HOLD phase=%s code=0x%08lx registered=%u connected=%u unregistered=%u fetch_calls=%u transfer_success=%u cancelled=%u callback_hr=0x%08lx retention=process_exit_no_cleanup_claim\n",
            e.phase,static_cast<unsigned long>(e.code),q->registered?1u:0u,q->connected?1u:0u,q->unregistered?1u:0u,
            q->calls.load(),q->accepted.load(),q->cancelled.load(),static_cast<unsigned long>(q->callback_hr.load()));return 78;
    } catch(...){
        q->bad.store(true);q->phase.store(0);
        print_fetch_diagnostics(*q);
        std::puts("FLITZ_CFAPI_LOCAL_READ_R1 HOLD phase=UNEXPECTED known_cleanup=0");return 78;
    }
}
