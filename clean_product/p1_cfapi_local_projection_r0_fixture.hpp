#pragma once
// Original native-shaped positive CFAPI proof for one fixed clean generation.
// Private single-purpose class only; no product driver/mount, no caller-selected
// file, no public factory, no arbitrary path, no OS mutation at compilation.
// The missing hosted carrier is a separate authority and lifetime proof.
#include "p1_cfapi_local_projection_r0_owners.hpp"
#include <limits>
#include <iterator>

namespace flitz::clean_local_cfapi_r0 {
[[nodiscard]] constexpr unsigned hex_digit(char c) noexcept {
    return c>='0'&&c<='9'?static_cast<unsigned>(c-'0'):
        c>='a'&&c<='f'?static_cast<unsigned>(c-'a'+10):0xffU;
}
template<std::size_t N>
[[nodiscard]] constexpr cg::Digest digest_literal(const char (&s)[N]) {
    static_assert(N==65);
    cg::Digest d{};
    for (std::size_t i=0;i<d.size();++i) {
        const auto a=hex_digit(s[2*i]),b=hex_digit(s[2*i+1]);
        if (a>15||b>15) throw Stop{Fault::digest};
        d[i]=static_cast<cg::Byte>((a<<4U)|b);
    }
    return d;
}
inline constexpr auto expected_logical = digest_literal("9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0");
inline constexpr auto expected_payload = digest_literal("a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe");
inline constexpr auto expected_manifest = digest_literal("ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501");
inline constexpr auto expected_commit = digest_literal("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026");
inline constexpr auto expected_first = digest_literal("3ec1e1905a0bd8bbb5932254222a8c20ec6cfc04d8da0812ef707dce5660cc84");
inline constexpr auto expected_cross = digest_literal("da366b0c95a8a51ee47e95fbf9f0ca1fd6456a47e216dcf1a8e62780a4c873af");
inline constexpr auto expected_tail = digest_literal("a5eb9f0214294592294499e20e156f37c149af8c3b3b50bad8481ddccbeb336e");
inline constexpr std::size_t payload_bytes=65829,manifest_bytes=416,commit_bytes=192;
inline constexpr std::size_t wire_bytes=payload_bytes+manifest_bytes+commit_bytes;
static_assert(wire_bytes==66437);

struct CacheObservation {
    std::uint32_t resident{},ranges{};
    LONGLONG allocation{};
    CF_PIN_STATE pin{};
    CF_IN_SYNC_STATE in_sync{};
    bool operator==(const CacheObservation&) const noexcept=default;
};
struct LocalReport {
    Stage stage{Stage::cold};
    Fault fault{Fault::authority};
    bool unknown{};
    bool reentry_refused{};
    bool callback_retained{};
    bool register_attempted{},registered{};
    bool placeholder_attempted{},placeholder_created{};
    bool dehydrate_attempted{},dehydrated{};
    bool unregister_attempted{},unregistered{};
    bool survivor_verified{},own_cleanup_known{},complete{};
    bool borrowed_carrier_owners_retained{true};
    bool physical_durability_unassessed{true};
    std::array<LONGLONG,3> vault_allocation{};
    CacheObservation cold{},hydrated{},reclaim{},rehydrated{};
    std::array<CacheObservation,3> after_slice{};
    std::uint32_t first_cycle_fetch{},first_cycle_direct{},second_cycle_fetch{},second_cycle_direct{};
    std::uint32_t ordinary_slice_reads{},ordinary_full_reads{};
    CF_PLATFORM_INFO platform{};
    LocalCounts owners{};
    CallbackCounts callbacks{};
};

class R0HostedFixture final {
    friend class FutureQualifiedHostedCarrier;
    using Clock=std::chrono::steady_clock;
    static constexpr wchar_t provider_name[]=L"FlitzFS local generation R0 engineering fixture";
    static constexpr wchar_t provider_version[]=L"0";
    static constexpr wchar_t projected_name[]=L"generation-1.bin";
    static constexpr wchar_t payload_name[]=L"g0.payload";
    static constexpr wchar_t manifest_name[]=L"g0.manifest";
    static constexpr wchar_t commit_name[]=L"g0.commit";

    explicit R0HostedFixture(Clock::time_point deadline) noexcept
        : deadline_(deadline),scratch_(deadline),callback_(deadline) {}
    R0HostedFixture(const R0HostedFixture&)=delete;
    R0HostedFixture& operator=(const R0HostedFixture&)=delete;
    ~R0HostedFixture()=default;
    // The carrier MUST hold this private object and input authority from
    // before native acquisition through its full process/callback terminal
    // join. A HOLD never permits deleting this object or issuing new work.
    [[nodiscard]] LocalReport run(QualifiedScratch& q) noexcept {
        if (started_) {auto r=report_;r.reentry_refused=true;return r;}
        started_=true;
        try {
            run_once(q);
            advance(Stage::complete);
            report_.fault=Fault::none;
            report_.complete=true;
        } catch (const Stop& e) {
            report_.fault=e.fault;
            if (callback_.observe().connect_attempted&&!callback_.observe().payloads_released) {
                callback_.fail(CallbackFault::internal);
                report_.callback_retained=true;
            }
        } catch (...) {
            report_.fault=Fault::internal;
            if (callback_.observe().connect_attempted&&!callback_.observe().payloads_released) {
                callback_.fail();
                report_.callback_retained=true;
            }
        }
        report_.owners=scratch_.counts_;
        report_.callbacks=callback_.observe();
        report_.unknown=scratch_.unknown_||call_unknown_||report_.callbacks.fatal||report_.callbacks.static_overflow;
        if(report_.unknown) {
            report_.complete=false;
            if(report_.fault==Fault::none) report_.fault=Fault::callback;
        }
        return report_;
    }
    void advance(Stage next) {
        if (static_cast<unsigned>(next)!=static_cast<unsigned>(report_.stage)+1U)
            scratch_.stop(Fault::internal);
        report_.stage=next;
    }
    void need(bool value,Fault f) {scratch_.need(value,f);}
    void tick() {
        scratch_.tick();
        const auto observed=callback_.observe();
        if(observed.connect_attempted)
            need(!observed.fatal&&!observed.static_overflow&&
                 (!observed.disconnected||observed.pointer_detached),Fault::callback);
    }
    void exact_call(HRESULT result) {
        // A non-S_OK direct result is retained in its designated owner/field.
        // No guessed success, retry, fallback, unregister or cleanup follows.
        if (result!=S_OK) {call_unknown_=true;scratch_.stop(Fault::sync_api);}
        tick();
    }
    static LARGE_INTEGER li(LONGLONG value) noexcept {LARGE_INTEGER out{};out.QuadPart=value;return out;}
    static cg::Bytes logical_fixture() {
        cg::Bytes body(logical,0);
        for (std::size_t i=0;i<cg::chunk_bytes;++i) body[i]=static_cast<cg::Byte>(1+i%7);
        std::uint32_t x=0x9e3779b9U;
        for (std::size_t i=cg::chunk_bytes;i<2*cg::chunk_bytes;++i) {
            x^=x<<13;x^=x>>17;x^=x<<5;body[i]=static_cast<cg::Byte>(x&255U);
        }
        constexpr std::array<cg::Byte,5> tail{9,0,9,0,0};
        std::copy(tail.begin(),tail.end(),body.end()-static_cast<std::ptrdiff_t>(tail.size()));
        return body;
    }
    [[nodiscard]] static std::array<cg::Byte,identity_bytes> file_identity() noexcept {
        std::array<cg::Byte,identity_bytes> body{};
        constexpr std::array<cg::Byte,8> magic{'F','L','T','Z','C','F','R','0'};
        std::copy(magic.begin(),magic.end(),body.begin());
        body[8]=1; // little endian fixed generation
        std::copy(expected_manifest.begin(),expected_manifest.end(),body.begin()+16);
        std::copy(expected_commit.begin(),expected_commit.end(),body.begin()+48);
        return body;
    }
    void verify_platform(QualifiedScratch& q) {
        tick();
        platform_result_=CfGetPlatformInfo(&report_.platform);
        exact_call(platform_result_);
        need(report_.platform.BuildNumber==q.expected_platform_.BuildNumber&&
            report_.platform.RevisionNumber==q.expected_platform_.RevisionNumber&&
            report_.platform.IntegrationNumber==q.expected_platform_.IntegrationNumber&&
            report_.platform.BuildNumber!=0&&report_.platform.IntegrationNumber!=0,Fault::authority);
    }
    void directory_join(bool vault_ready,bool projected_ready) {
        tick();scratch_.repeat_parents();
        static_cast<void>(scratch_.mark(outer_));scratch_.acl(outer_,true);
        static_cast<void>(scratch_.mark(vault_));scratch_.acl(vault_,true);
        static_cast<void>(scratch_.mark(view_));scratch_.acl(view_,true);
        scratch_.roster(outer_,{L"view",L"vault"});
        if (vault_ready) scratch_.roster(vault_,{payload_name,manifest_name,commit_name});
        else scratch_.roster(vault_,{});
        if (projected_ready) scratch_.roster(view_,{projected_name});
        else scratch_.roster(view_,{});
    }
    void vault_create() {
        auto body=logical_fixture();
        need(body.size()==logical&&cg::sha256(cg::View(body))==expected_logical,Fault::digest);
        const auto gen=cg::build_generation(cg::View(body),1,cg::Digest{});
        need(gen.payload.size()==payload_bytes&&gen.manifest.size()==manifest_bytes&&
            gen.manifest_sha==expected_manifest&&cg::sha256(cg::View(gen.payload))==expected_payload&&
            cg::sha256(cg::View(gen.manifest))==expected_manifest,Fault::digest);
        bodies_[0]=scratch_.write_new(scratch_.child(vault_path_,payload_name),cg::View(gen.payload),expected_payload);
        scratch_.roster(vault_,{payload_name});
        bodies_[1]=scratch_.write_new(scratch_.child(vault_path_,manifest_name),cg::View(gen.manifest),expected_manifest);
        scratch_.roster(vault_,{payload_name,manifest_name});
        advance(Stage::bodies);
        // Encoder bytes alone never establish commitment. The above separate
        // new writer/read-close and independent cold read-close receipts join.
        const auto commit=rc::issue(gen,1,cg::Digest{},cg::Digest{},bodies_[1].witness,bodies_[0].witness);
        need(commit.sha==expected_commit&&commit.body.size()==commit_bytes&&
            cg::sha256(cg::View(commit.body))==expected_commit,Fault::digest);
        bodies_[2]=scratch_.write_new(scratch_.child(vault_path_,commit_name),cg::View(commit.body),expected_commit);
        scratch_.roster(vault_,{payload_name,manifest_name,commit_name});
        for (std::size_t i=0;i<bodies_.size();++i) report_.vault_allocation[i]=bodies_[i].allocation;
        advance(Stage::commit);
    }
    [[nodiscard]] cc::BoundGeneration::Owner retained_generation() {
        // All bytes are re-read from distinct exact cold names, never encoder
        // aliases or supplied plaintext. Retain physical owner IDs separately.
        auto payload=scratch_.repeat_vault(bodies_[0]);
        auto manifest=scratch_.repeat_vault(bodies_[1]);
        auto commit=scratch_.repeat_vault(bodies_[2]);
        const rc::Slot slot{rc::Visibility::present,cg::View(manifest),cg::View(payload),cg::View(commit),
            bodies_[1].witness,bodies_[0].witness,bodies_[2].witness};
        const auto rec=rc::verified_slot(slot,1,expected_commit,cg::Digest{},cg::Digest{});
        need(rec.generation==1&&rec.logical==logical&&rec.payload_extent==payload_bytes&&
            rec.manifest_extent==manifest_bytes&&rec.payload_sha==expected_payload&&
            rec.manifest_sha==expected_manifest,Fault::digest);
        auto reader=cg::Reader::open(cg::View(manifest),cg::View(payload),1,expected_manifest,cg::Digest{});
        need(reader.size()==logical&&reader.records()==3,Fault::digest);
        // Complete independent logical reconstruction before callback admission.
        cg::Bytes decoded;decoded.reserve(logical);
        for (std::size_t off=0;off<logical;) {
            const auto count=(std::min)(cg::chunk_bytes,static_cast<std::size_t>(logical)-off);
            auto slice=reader.read(off,count);decoded.insert(decoded.end(),slice.begin(),slice.end());off+=count;
        }
        need(decoded.size()==logical&&cg::sha256(cg::View(decoded))==expected_logical,Fault::digest);
        return cc::BoundGeneration::bind(std::move(reader),{1,expected_manifest,logical});
    }
    void repeat_vault() {
        tick();scratch_.roster(vault_,{payload_name,manifest_name,commit_name});
        // Exact full raw repeat and re-decode, but never replace the live bound
        // owner; only the originally admitted immutable generation serves IO.
        auto fresh=retained_generation();
        need(fresh&&fresh->authority()==cc::GenerationAuthority{1,expected_manifest,logical},Fault::digest);
    }
    void root_registration(QualifiedScratch& q) {
        tick();
        const auto m=scratch_.mark(view_);
        alignas(CF_SYNC_ROOT_STANDARD_INFO) std::array<std::byte,2048> bytes{};
        DWORD wrote{};
        root_query_result_=CfGetSyncRootInfoByHandle(scratch_.get(view_),CF_SYNC_ROOT_INFO_STANDARD,
            bytes.data(),static_cast<DWORD>(bytes.size()),&wrote);
        ++scratch_.counts_.sync_queries;exact_call(root_query_result_);
        constexpr auto off=offsetof(CF_SYNC_ROOT_STANDARD_INFO,SyncRootIdentity);
        need(wrote>=off+q.root_identity_.size()&&wrote<=bytes.size(),Fault::sync_api);
        CF_SYNC_ROOT_STANDARD_INFO info{};std::memcpy(&info,bytes.data(),off);
        need(static_cast<std::uint64_t>(info.SyncRootFileId.QuadPart)==m.legacy_id&&
            info.HydrationPolicy.Primary==CF_HYDRATION_POLICY_PARTIAL&&
            info.HydrationPolicy.Modifier==CF_HYDRATION_POLICY_MODIFIER_NONE&&
            info.PopulationPolicy.Primary==CF_POPULATION_POLICY_ALWAYS_FULL&&
            info.PopulationPolicy.Modifier==CF_POPULATION_POLICY_MODIFIER_NONE&&
            info.InSyncPolicy==CF_INSYNC_POLICY_NONE&&info.HardLinkPolicy==CF_HARDLINK_POLICY_NONE&&
            info.SyncRootIdentityLength==q.root_identity_.size()&&
            std::memcmp(bytes.data()+off,q.root_identity_.data(),q.root_identity_.size())==0,Fault::sync_api);
        need(std::equal(std::begin(provider_name),std::end(provider_name),info.ProviderName)&&
            std::equal(std::begin(provider_version),std::end(provider_version),info.ProviderVersion),Fault::sync_api);
    }
    void register_root(QualifiedScratch& q) {
        directory_join(true,false);scratch_.not_under_root(scratch_.get(view_));
        CF_SYNC_REGISTRATION reg{};reg.StructSize=sizeof(reg);
        reg.ProviderName=provider_name;reg.ProviderVersion=provider_version;
        reg.SyncRootIdentity=q.root_identity_.data();
        reg.SyncRootIdentityLength=static_cast<DWORD>(q.root_identity_.size());
        CF_SYNC_POLICIES policy{};policy.StructSize=sizeof(policy);
        policy.Hydration.Primary=CF_HYDRATION_POLICY_PARTIAL;
        policy.Hydration.Modifier=CF_HYDRATION_POLICY_MODIFIER_NONE;
        policy.Population.Primary=CF_POPULATION_POLICY_ALWAYS_FULL;
        policy.Population.Modifier=CF_POPULATION_POLICY_MODIFIER_NONE;
        policy.InSync=CF_INSYNC_POLICY_NONE;policy.HardLink=CF_HARDLINK_POLICY_NONE;
        policy.PlaceholderManagement=CF_PLACEHOLDER_MANAGEMENT_POLICY_DEFAULT;
        report_.register_attempted=true;
        register_result_=CfRegisterSyncRoot(view_path_.c_str(),&reg,&policy,CF_REGISTER_FLAG_NONE);
        report_.registered=register_result_==S_OK; // side-effect highwater retained first
        ++scratch_.counts_.mutations;exact_call(register_result_);
        scratch_.slots_[view_].shape=Shape::root_after_register;
        root_registration(q);directory_join(true,false);advance(Stage::registered);
    }
    void connect(QualifiedScratch& q) {
        const auto m=scratch_.mark(view_);
        CallbackEpoch::Root root{view_path_,q.volume_guid_,q.volume_dos_,q.volume_serial_,
            m.legacy_id,q.root_identity_,q.process_id_};
        if (!callback_.connect(std::move(root))) scratch_.stop(Fault::callback);
        advance(Stage::connected);
    }
    [[nodiscard]] std::uint32_t range_bytes(std::size_t i,CF_PLACEHOLDER_RANGE_INFO_CLASS cls,
                                             std::uint32_t& count) {
        std::array<CF_FILE_RANGE,64> ranges{};DWORD written=0;
        const auto h=scratch_.get(i);
        range_result_=CfGetPlaceholderRangeInfo(h,cls,li(0),li(-1),ranges.data(),
            static_cast<DWORD>(sizeof(ranges)),&written);
        ++scratch_.counts_.sync_queries;exact_call(range_result_);
        need(written<=sizeof(ranges)&&written%sizeof(CF_FILE_RANGE)==0,Fault::shape);
        count=written/static_cast<DWORD>(sizeof(CF_FILE_RANGE));
        std::uint32_t total=0;LONGLONG end=0;
        for (std::size_t j=0;j<count;++j) {
            const auto a=ranges[j].StartingOffset.QuadPart,n=ranges[j].Length.QuadPart;
            need(a>=end&&a>=0&&a<logical&&n>0&&n<=static_cast<LONGLONG>(logical)-a,
                Fault::shape);
            end=a+n;
            need(total<=logical-static_cast<std::uint32_t>(n),Fault::shape);
            total+=static_cast<std::uint32_t>(n);
        }
        return total;
    }
    CacheObservation cache(std::size_t i) {
        tick();
        const auto m=scratch_.mark(i);scratch_.acl(i,false,true);
        const auto root=scratch_.mark(view_);
        alignas(CF_PLACEHOLDER_STANDARD_INFO) std::array<std::byte,512> raw{};
        DWORD wrote{};
        placeholder_info_result_=CfGetPlaceholderInfo(scratch_.get(i),CF_PLACEHOLDER_INFO_STANDARD,
            raw.data(),static_cast<DWORD>(raw.size()),&wrote);
        ++scratch_.counts_.sync_queries;exact_call(placeholder_info_result_);
        constexpr auto off=offsetof(CF_PLACEHOLDER_STANDARD_INFO,FileIdentity);
        need(wrote>=off+file_identity_.size()&&wrote<=raw.size(),Fault::shape);
        CF_PLACEHOLDER_STANDARD_INFO info{};std::memcpy(&info,raw.data(),off);
        need(info.FileIdentityLength==file_identity_.size()&&
            std::memcmp(raw.data()+off,file_identity_.data(),file_identity_.size())==0&&
            static_cast<std::uint64_t>(info.FileId.QuadPart)==m.legacy_id&&
            static_cast<std::uint64_t>(info.SyncRootFileId.QuadPart)==root.legacy_id&&
            m.standard.EndOfFile.QuadPart==logical&&info.ModifiedDataSize.QuadPart==0&&
            info.OnDiskDataSize.QuadPart>=0&&info.OnDiskDataSize.QuadPart<=logical&&
            info.InSyncState==CF_IN_SYNC_STATE_IN_SYNC&&
            (info.PinState==CF_PIN_STATE_UNSPECIFIED||info.PinState==CF_PIN_STATE_UNPINNED),Fault::shape);
        std::uint32_t n=0,mod=0;
        const auto resident=range_bytes(i,CF_PLACEHOLDER_RANGE_INFO_ONDISK,n);
        need(range_bytes(i,CF_PLACEHOLDER_RANGE_INFO_MODIFIED,mod)==0&&mod==0&&
            resident==static_cast<std::uint32_t>(info.OnDiskDataSize.QuadPart),Fault::shape);
        const auto repeat=scratch_.mark(i);
        need(same_marker(m,repeat),Fault::identity);
        return {resident,n,m.standard.AllocationSize.QuadPart,info.PinState,info.InSyncState};
    }
    std::size_t metadata() {
        return scratch_.reopen(projected_,Shape::placeholder,FILE_READ_ATTRIBUTES|READ_CONTROL,
            FILE_SHARE_READ|FILE_SHARE_WRITE,true,file_id_,file_legacy_);
    }
    std::wstring normalized(std::size_t i) {
        std::array<wchar_t,native_path_cap> raw{};
        const DWORD size=GetFinalPathNameByHandleW(scratch_.get(i),raw.data(),
            static_cast<DWORD>(raw.size()),VOLUME_NAME_NT|FILE_NAME_NORMALIZED);
        need(size>0&&size<raw.size(),Fault::identity);
        std::wstring result(raw.data(),size);
        need(result.starts_with(L"\\Device\\")&&result.size()>projected_.size()-2&&
            same_path(result.substr(result.size()-(projected_.size()-2)),projected_.substr(2)),Fault::identity);
        return result;
    }
    void placeholder(cc::BoundGeneration::Owner generation) {
        tick();directory_join(true,false);scratch_.absent(projected_,Shape::placeholder);
        CF_PLACEHOLDER_CREATE_INFO entry{};
        entry.RelativeFileName=projected_name;
        entry.FsMetadata.BasicInfo.FileAttributes=FILE_ATTRIBUTE_NORMAL;
        entry.FsMetadata.FileSize=li(logical);
        entry.FileIdentity=file_identity_.data();
        entry.FileIdentityLength=static_cast<DWORD>(file_identity_.size());
        entry.Flags=CF_PLACEHOLDER_CREATE_FLAG_MARK_IN_SYNC;
        report_.placeholder_attempted=true;
        create_result_=CfCreatePlaceholders(view_path_.c_str(),&entry,1,CF_CREATE_FLAG_STOP_ON_ERROR,&processed_);
        create_entry_result_=entry.Result;create_usn_=entry.CreateUsn;
        report_.placeholder_created=create_result_==S_OK&&create_entry_result_==S_OK&&processed_==1;
        ++scratch_.counts_.mutations;
        if(!report_.placeholder_created){call_unknown_=true;scratch_.stop(Fault::sync_api);}
        tick();
        const auto i=scratch_.open(projected_,Shape::placeholder,FILE_READ_ATTRIBUTES|READ_CONTROL,
            FILE_SHARE_READ|FILE_SHARE_WRITE,OPEN_EXISTING,nullptr,true);
        const auto mark=scratch_.mark(i);scratch_.bind_id(i,mark,true);
        file_id_=mark.id;file_legacy_=mark.legacy_id;
        const auto native=normalized(i);
        report_.cold=cache(i);
        need(report_.cold.resident==0&&report_.cold.ranges==0,Fault::shape);
        scratch_.close(i);directory_join(true,true);
        CallbackEpoch::File file{native,file_legacy_,file_identity_};
        if (!callback_.bind(std::move(file),std::move(generation))) scratch_.stop(Fault::callback);
        advance(Stage::placeholder);
        advance(Stage::initial_cold);
    }
    std::size_t ordinary(DWORD access=GENERIC_READ|READ_CONTROL,DWORD share=FILE_SHARE_READ) {
        // Ordinary data open (no OPEN_REPARSE_POINT, no CfHydrate API).
        return scratch_.reopen(projected_,Shape::placeholder,access,share,false,file_id_,file_legacy_);
    }
    void slice(std::size_t off,std::size_t n,const cg::Digest& digest) {
        tick();const auto i=ordinary();scratch_.acl(i,false,true);
        const auto data=scratch_.read(i,off,n,off+n==logical);
        need(cg::sha256(cg::View(data))==digest,Fault::digest);
        static_cast<void>(scratch_.mark(i));scratch_.close(i);tick();++report_.ordinary_slice_reads;
        need(callback_.quiet(),Fault::callback);
    }
    void full_on(std::size_t i) {
        const auto a=scratch_.read(i,0,logical,true);
        const auto b=scratch_.read(i,0,logical,true);
        need(a==b&&cg::sha256(cg::View(a))==expected_logical,Fault::digest);
        static_cast<void>(scratch_.mark(i));++report_.ordinary_full_reads;
    }
    [[nodiscard]] CacheObservation full_hydrate() {
        const auto i=ordinary();scratch_.acl(i,false,true);
        full_on(i);scratch_.close(i);
        tick();need(callback_.quiet(),Fault::callback);
        const auto meta=metadata();const auto observation=cache(meta);
        need(observation.resident==logical&&observation.ranges>0,Fault::shape);scratch_.close(meta);
        return observation;
    }
    void reclaim(QualifiedScratch& q) {
        tick();directory_join(true,true);root_registration(q);repeat_vault();
        need(callback_.quiet(),Fault::callback);
        // Exclusive synchronous data and DELETE lease, with no app readers,
        // known full hydrated bytes and clean state observed on this same held
        // handle immediately before the single direct dehydrate call.
        const auto i=ordinary(GENERIC_READ|GENERIC_WRITE|DELETE|READ_CONTROL,0);
        const auto first=cache(i);
        need(first.resident==logical&&first.ranges>0,Fault::shape);
        full_on(i);const auto before=cache(i);
        need(before==first&&callback_.quiet(),Fault::shape);
        advance(Stage::pre_reclaim);
        report_.dehydrate_attempted=true;
        dehydrate_result_=CfDehydratePlaceholder(scratch_.get(i),li(0),li(logical),
            CF_DEHYDRATE_FLAG_NONE,nullptr);
        report_.dehydrated=dehydrate_result_==S_OK;
        ++scratch_.counts_.mutations;exact_call(dehydrate_result_);
        report_.reclaim=cache(i);
        need(report_.reclaim.resident==0&&report_.reclaim.ranges==0,Fault::shape);
        scratch_.close(i);need(callback_.quiet(),Fault::callback);advance(Stage::reclaimed);
    }
    void unregister(QualifiedScratch& q) {
        // Do not call destructive unregister with any dehydrated/unknown file
        // or unverified foreign namespace. Cooperatively isolated one file only.
        tick();directory_join(true,true);root_registration(q);repeat_vault();
        auto i=metadata();const auto hydrated=cache(i);
        need(hydrated.resident==logical&&hydrated.ranges>0,Fault::shape);scratch_.close(i);
        need(callback_.quiet(),Fault::callback);
        if (!callback_.disconnect()) scratch_.stop(Fault::callback);
        advance(Stage::disconnected);
        // Verify retained immutable vault and exact fully hydrated placeholder
        // again after known disconnect before unregister; no callbacks or data
        // reads that could rehydrate once the provider is disconnected.
        directory_join(true,true);root_registration(q);repeat_vault();
        i=metadata();const auto after=cache(i);
        need(after.resident==logical&&after.ranges>0,Fault::shape);scratch_.close(i);
        report_.unregister_attempted=true;
        unregister_result_=CfUnregisterSyncRoot(view_path_.c_str());
        report_.unregistered=unregister_result_==S_OK;
        ++scratch_.counts_.mutations;exact_call(unregister_result_);
        scratch_.slots_[view_].shape=Shape::ordinary_dir;
        scratch_.not_under_root(scratch_.get(view_));
        advance(Stage::unregistered);
        i=scratch_.reopen(projected_,Shape::plain_file,HeldScratch::reader_access,FILE_SHARE_READ,
            true,file_id_,file_legacy_);
        scratch_.acl(i,false,true);scratch_.stream(i,logical);
        const auto survivor=scratch_.read_twice(i,logical,expected_logical);
        need(same_id(survivor.id,file_id_)&&survivor.legacy_id==file_legacy_,Fault::identity);
        scratch_.close(i);repeat_vault();directory_join(true,true);
        report_.survivor_verified=true;advance(Stage::survivor);
    }
    void cleanup() {
        tick();need(report_.unregistered&&report_.survivor_verified&&
            callback_.observe().pointer_detached&&callback_.observe().payloads_released&&
            !callback_.observe().static_overflow,Fault::retire);
        directory_join(true,true);
        auto i=scratch_.reopen(projected_,Shape::plain_file,HeldScratch::reader_access|DELETE,0,true,file_id_,file_legacy_);
        scratch_.acl(i,false,true);scratch_.stream(i,logical);
        static_cast<void>(scratch_.read_twice(i,logical,expected_logical));
        scratch_.dispose(i);scratch_.roster(view_,{});
        for (const auto& v:bodies_) {
            i=scratch_.reopen(v.name,Shape::plain_file,HeldScratch::reader_access|DELETE,0,true,v.id,v.legacy_id);
            scratch_.acl(i,false);scratch_.stream(i,static_cast<LONGLONG>(v.witness.extent));
            const auto read=scratch_.read_twice(i,v.witness.extent,v.witness.sha);
            need(read.body==v.cold,Fault::digest);scratch_.dispose(i);
        }
        scratch_.roster(vault_,{});
        // Exact known closed-and-reacquired empty directory ID under a still
        // held no-delete parent; not a claim of continuity across reopen.
        const auto delete_dir=[this](std::size_t slot) {
            scratch_.roster(slot,{});
            const auto exact=scratch_.slots_[slot].id;
            const auto legacy=scratch_.slots_[slot].legacy_id;
            const auto path=scratch_.slots_[slot].name;
            scratch_.close(slot);
            const auto owner=scratch_.reopen(path,Shape::ordinary_dir,HeldScratch::dir_access|DELETE,
                0,true,exact,legacy);
            scratch_.acl(owner,true);scratch_.roster(owner,{});
            scratch_.dispose(owner);
        };
        delete_dir(view_);scratch_.roster(outer_,{L"vault"});
        delete_dir(vault_);scratch_.roster(outer_,{});
        delete_dir(outer_);scratch_.repeat_parents();
        need(scratch_.descriptor_==nullptr&&scratch_.counts_.descriptors==scratch_.counts_.descriptor_closes&&
            scratch_.counts_.acquired==scratch_.counts_.retired,Fault::retire);
        for (std::size_t j=0;j<scratch_.used_;++j)
            need(scratch_.slots_[j].state==OwnState::retired||scratch_.slots_[j].state==OwnState::known_absent,
                 Fault::retire);
        report_.own_cleanup_known=true;advance(Stage::cleanup);
    }
    void run_once(QualifiedScratch& q) {
        need(deadline_>Clock::now()&&deadline_-Clock::now()<=wall_bound,Fault::deadline);
        scratch_.attach(q);verify_platform(q);
        outer_path_=scratch_.child(q.temp_,q.event_leaf_);
        view_path_=scratch_.child(outer_path_,L"view");
        vault_path_=scratch_.child(outer_path_,L"vault");
        projected_=scratch_.child(view_path_,projected_name);
        outer_=scratch_.new_dir(outer_path_);scratch_.roster(outer_,{});
        view_=scratch_.new_dir(view_path_);scratch_.roster(outer_,{L"view"});
        vault_=scratch_.new_dir(vault_path_);
        directory_join(false,false);advance(Stage::scratch);
        vault_create();
        auto retained=retained_generation();advance(Stage::retained);
        register_root(q);connect(q);placeholder(std::move(retained));
        const auto initial_callbacks=callback_.observe();
        constexpr std::array<std::size_t,3> offs{0,65530,131072};
        constexpr std::array<std::size_t,3> lens{4096,29,4101};
        constexpr std::array<cg::Digest,3> digests{expected_first,expected_cross,expected_tail};
        for (std::size_t j=0;j<offs.size();++j) {
            slice(offs[j],lens[j],digests[j]);
            const auto meta=metadata();report_.after_slice[j]=cache(meta);scratch_.close(meta);
        }
        report_.hydrated=full_hydrate();
        const auto first=callback_.observe();
        need(first.fetch>initial_callbacks.fetch&&first.direct_positive_returns>initial_callbacks.direct_positive_returns&&
             callback_.quiet(),Fault::callback);
        report_.first_cycle_fetch=first.fetch-initial_callbacks.fetch;
        report_.first_cycle_direct=first.direct_positive_returns-initial_callbacks.direct_positive_returns;
        advance(Stage::first_hydrated);
        reclaim(q);const auto before_second=callback_.observe();
        report_.rehydrated=full_hydrate();
        const auto second=callback_.observe();
        need(second.fetch>before_second.fetch&&second.direct_positive_returns>before_second.direct_positive_returns&&
             callback_.quiet(),Fault::callback);
        report_.second_cycle_fetch=second.fetch-before_second.fetch;
        report_.second_cycle_direct=second.direct_positive_returns-before_second.direct_positive_returns;
        advance(Stage::rehydrated);
        unregister(q);cleanup();
    }

    const Clock::time_point deadline_;
    HeldScratch scratch_;
    CallbackEpoch callback_;
    bool started_{},call_unknown_{};
    LocalReport report_{};
    std::array<VaultBody,3> bodies_{};
    std::wstring outer_path_{},view_path_{},vault_path_{},projected_{};
    std::size_t outer_{},view_{},vault_{};
    FILE_ID_INFO file_id_{};std::uint64_t file_legacy_{};
    const std::array<cg::Byte,identity_bytes> file_identity_{file_identity()};
    HRESULT platform_result_{E_UNEXPECTED},register_result_{E_UNEXPECTED},create_result_{E_UNEXPECTED},
        create_entry_result_{E_UNEXPECTED},root_query_result_{E_UNEXPECTED},
        placeholder_info_result_{E_UNEXPECTED},range_result_{E_UNEXPECTED},
        dehydrate_result_{E_UNEXPECTED},unregister_result_{E_UNEXPECTED};
    DWORD processed_{};
    USN create_usn_{};
};
} // namespace flitz::clean_local_cfapi_r0
