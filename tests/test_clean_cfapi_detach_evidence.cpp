// Original portable three-file CFAPI detach/export evidence fixture.
// No CFAPI, driver, native handle, filesystem, package or user file contact.
#include "clean_cfapi_detach_evidence.hpp"
#include "clean_cfapi_directory_path_plan.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace cg=flitzfs::clean_generation;
namespace de=cg::detach_evidence;
using cg::Byte;
using cg::Digest;
using cg::View;

namespace {
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
Digest label(std::string_view x){
    cg::Bytes b;
    for(char c:x)b.push_back(static_cast<Byte>(static_cast<unsigned char>(c)));
    return cg::sha256(View(b));
}
de::NativeId native(Byte volume,Byte file){
    de::NativeId id{};id.volume[0]=volume;id.volume[15]=0xA1;
    id.serial=0x1000U+volume;id.file[0]=file;id.file[15]=0xB2;return id;
}
using Rows=std::array<de::FileObservation,3>;
struct Fixture{
    de::RootSet roots{};
    std::array<de::ExpectedFile,3> expected{};
    Rows prepared{},hydrated{},disconnected{},survivor{};
    Digest roster=label("independently retained complete synthetic roster");
    Digest directory_ids=label("independent root and one child directory native identities");
    explicit Fixture(bool shared=false){
        roots.projection=native(1,1);roots.backing=native(2,1);roots.export_root=native(shared?Byte{1}:Byte{3},9);
        roots.projection_location=roots.backing_location=roots.export_location=de::Location::user_selected_external;
        roots.external_owner_join=true;
        const std::array<std::uint64_t,3> extents{0,17,4097};
        const std::array<std::string_view,3> names{"zero-length","small-file","boundary"};
        for(std::size_t i=0;i<expected.size();++i){
            auto& x=expected[i];x.relative_name=label(names[i]);
            x.original_view=native(1,static_cast<Byte>(i+2U));x.generation=3U+i;x.extent=extents[i];
            cg::Bytes bytes(static_cast<std::size_t>(x.extent));
            for(std::size_t j=0;j<bytes.size();++j)bytes[j]=static_cast<Byte>((j*37U+i*19U+5U)&255U);
            x.logical_sha=cg::sha256(View(bytes));x.durable_authority=label(names[i]);
        }
        std::sort(expected.begin(),expected.end(),[](const auto& a,const auto& b){return a.relative_name<b.relative_name;});
        for(std::size_t i=0;i<expected.size();++i){
            const auto& x=expected[i];auto& row=hydrated[i];row.relative_name=x.relative_name;
            row.view=x.original_view;row.backing_owner=roots.backing;row.backing_object=native(2,static_cast<Byte>(i+2U));
            row.export_owner=roots.export_root;row.export_copy=native(shared?Byte{1}:Byte{3},static_cast<Byte>(i+10U));
            row.generation=x.generation;row.extent=x.extent;row.resident=x.extent;row.usn=100U+i;
            row.logical_sha=x.logical_sha;row.durable_authority=x.durable_authority;
            row.backing_logical_sha=x.logical_sha;row.export_logical_sha=x.logical_sha;
            row.dirty=de::Dirty::clean_fresh;row.kind=de::ViewKind::placeholder;
            row.view_proof=de::ViewProof::fresh_full;
            row.view_name_join=row.backing_name_join=row.export_name_join=true;
            row.backing_cold_rejoined=row.export_cold_rejoined=true;
            prepared[i]=row;
            prepared[i].export_owner={};prepared[i].export_copy={};
            prepared[i].export_logical_sha={};prepared[i].export_name_join=false;
            prepared[i].export_cold_rejoined=false;prepared[i].resident=x.extent/2U;
            prepared[i].logical_sha={};prepared[i].view_proof=de::ViewProof::absent;
            disconnected[i]=row;disconnected[i].view_proof=de::ViewProof::retained_prior;
            survivor[i]=row;survivor[i].kind=de::ViewKind::plain_file;survivor[i].usn+=50;
        }
    }
    de::Authority authority() const{return {roots,roster,std::span<const de::ExpectedFile>(expected),2,directory_ids};}
    de::Snapshot snap(std::span<const de::FileObservation> rows,de::Connection connection) const{
        de::Snapshot s{};s.roots=roots;s.roster_sha=roster;s.connection=connection;
        s.complete_namespace=s.known_retirement=s.mutation_exclusion=s.callbacks_quiet=true;
        s.registration=connection==de::Connection::unregistered_known?
            de::Registration::exact_not_registered:de::Registration::exact_registered;
        s.files=rows;s.directory_count=2;s.directory_ids_sha=directory_ids;
        s.directory_proof=connection==de::Connection::unregistered_known?
            de::DirectoryProof::ordinary_survivors:de::DirectoryProof::fully_populated;
        return s;
    }
};
constexpr auto stop=de::Intent::stop_only;
constexpr auto detach=de::Intent::explicit_export_and_detach;
constexpr auto connected=de::Connection::connected_quiet;
constexpr auto disconnected=de::Connection::disconnected_known;
constexpr auto unregistered=de::Connection::unregistered_known;
void result(de::Assessment a,de::State s,de::Reason r=de::Reason::none){
    require(a.state==s&&a.reason==r&&!a.may_mutate&&!a.metadata_preserved&&!a.independent_volume,
        "DETACH_RESULT");
    require(a.logical_bytes==(s==de::State::hold?0ULL:4114ULL),"DETACH_EXTENT");
}
void no(de::Assessment a,de::Reason r){result(a,de::State::hold,r);}
de::Budget budget(std::uint64_t p,std::uint64_t e){
    return {p,e,128,256,1024,1024,true,true};
}
void stop_and_prepare(){
    Fixture f;auto a=f.authority();auto s=f.snap(f.prepared,connected);
    // Neither ordinary stop nor capacity preregistration forces directory
    // population or ordinary-directory proof. Detach must obtain it later.
    s.directory_proof=de::DirectoryProof::unassessed;s.directory_count=0;s.directory_ids_sha={};
    result(de::ordinary_stop(a,s,stop),de::State::stop_only_candidate);
    no(de::before_disconnect(a,s,stop),de::Reason::intent);
    no(de::before_unregister(a,f.snap(f.hydrated,connected),f.snap(f.disconnected,disconnected),stop),de::Reason::intent);
    result(de::prepare(a,s,detach,budget(5266,5394)),de::State::prepare_candidate);
    no(de::prepare(a,s,detach,budget(5265,5394)),de::Reason::capacity);
    no(de::prepare(a,s,detach,budget(5266,5393)),de::Reason::capacity);
    auto b=budget(100000,100000);b.fresh=false;
    no(de::prepare(a,s,detach,b),de::Reason::capacity);
    b.fresh=true;b.empty_export_stage=false;no(de::prepare(a,s,detach,b),de::Reason::capacity);
    b.empty_export_stage=true;b.export_metadata=std::numeric_limits<std::uint64_t>::max();
    no(de::prepare(a,s,detach,b),de::Reason::capacity);
    no(de::prepare(a,f.snap(f.hydrated,connected),detach,budget(100000,100000)),de::Reason::export_body);
    Fixture shared(true);auto sa=shared.authority();auto ss=shared.snap(shared.prepared,connected);
    result(de::prepare(sa,ss,detach,budget(9636,9636)),de::State::prepare_candidate);
    no(de::prepare(sa,ss,detach,budget(9635,9635)),de::Reason::capacity);
    no(de::prepare(sa,ss,detach,budget(9636,9637)),de::Reason::capacity);
    auto alias=shared.hydrated;alias[1].export_copy=alias[0].view;
    no(de::before_disconnect(sa,shared.snap(alias,connected),detach),de::Reason::export_body);
    b=budget(100000,100000);b.export_reserve=1025;
    no(de::prepare(sa,ss,detach,b),de::Reason::capacity);
    // A normal stop does not require the user to select an export destination.
    f.roots.export_root={};f.roots.export_location=de::Location::unknown;
    result(de::ordinary_stop(f.authority(),f.snap(f.prepared,connected),stop),de::State::stop_only_candidate);
    no(de::prepare(f.authority(),f.snap(f.prepared,connected),detach,budget(100000,100000)),de::Reason::scope);
}
void original_root_and_roster(){
    Fixture f;auto a=f.authority();auto h=f.snap(f.hydrated,connected);
    auto changed=h;changed.roots.backing_location=de::Location::package_data;
    no(de::before_disconnect(a,changed,detach),de::Reason::scope);
    auto p=a;p.roots.backing_location=de::Location::package_data;
    no(de::before_disconnect(p,h,detach),de::Reason::scope);
    p=a;p.roots.projection_location=de::Location::package_data;
    no(de::before_disconnect(p,h,detach),de::Reason::scope);
    p=a;p.roots.export_location=de::Location::package_data;
    no(de::before_disconnect(p,h,detach),de::Reason::scope);
    p=a;p.roots.export_root=p.roots.projection;no(de::before_disconnect(p,h,detach),de::Reason::scope);
    changed=h;changed.complete_namespace=false;no(de::before_disconnect(a,changed,detach),de::Reason::scope);
    changed=h;changed.roster_sha=label("different complete roster");
    no(de::before_disconnect(a,changed,detach),de::Reason::scope);
    changed=h;changed.files=std::span<const de::FileObservation>(f.hydrated).first(2);
    no(de::before_disconnect(a,changed,detach),de::Reason::roster);
    auto rows=f.hydrated;std::swap(rows[0],rows[1]);
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::roster);
    rows=f.hydrated;rows[1]=rows[0];no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::roster);
    rows=f.hydrated;rows[1].view_name_join=false;
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::roster);
    auto expected=f.expected;expected[1].original_view=expected[0].original_view;
    p=a;p.files=expected;no(de::before_disconnect(p,h,detach),de::Reason::roster);
}
void dirty_and_body_proof(){
    Fixture f;auto a=f.authority();auto rows=f.hydrated;
    for(auto state: {de::Dirty::dirty,de::Dirty::restart_revalidation_required,de::Dirty::unknown}){
        rows=f.hydrated;rows[1].dirty=state;
        no(de::ordinary_stop(a,f.snap(rows,connected),stop),de::Reason::dirty);
        no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::dirty);
    }
    rows=f.hydrated;++rows[1].generation;
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::generation);
    rows=f.hydrated;rows[1].durable_authority=label("wrong journal tail");
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::generation);
    rows=f.hydrated;rows[1].backing_owner=f.roots.projection;
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::backing);
    rows=f.hydrated;rows[1].backing_cold_rejoined=false;
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::backing);
    rows=f.hydrated;rows[1].backing_logical_sha=label("wrong cold restore");
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::backing);
    rows=f.hydrated;rows[1].export_owner=f.roots.backing;
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::export_body);
    rows=f.hydrated;rows[1].export_cold_rejoined=false;
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::export_body);
    rows=f.hydrated;rows[1].export_logical_sha=label("wrong export bytes");
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::export_body);
    rows=f.hydrated;rows[1].export_copy=rows[0].export_copy;
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::export_body);
    rows=f.hydrated;rows[1].view_proof=de::ViewProof::absent;rows[1].logical_sha={};
    no(de::before_disconnect(a,f.snap(rows,connected),detach),de::Reason::view);
    // A cold retained packed-vault object can serve more than one logical
    // file if independent per-file generation/body proof remains exact.
    rows=f.hydrated;rows[1].backing_object=rows[0].backing_object;
    result(de::before_disconnect(a,f.snap(rows,connected),detach),de::State::disconnect_candidate);
    // Backing and projection may reside on one physical volume. Identity
    // ownership still rejects a projected file masquerading as backing.
    f.roots.backing=native(1,55U);rows=f.hydrated;
    for(std::size_t i=0;i<rows.size();++i){rows[i].backing_owner=f.roots.backing;rows[i].backing_object=native(1,static_cast<Byte>(20U+i));}
    result(de::before_disconnect(f.authority(),f.snap(rows,connected),detach),de::State::disconnect_candidate);
    rows[1].backing_object=rows[0].view;
    no(de::before_disconnect(f.authority(),f.snap(rows,connected),detach),de::Reason::backing);
}
void disconnect_rejoin_and_survivors(){
    Fixture f;auto a=f.authority(),a2=a;auto before=f.snap(f.hydrated,connected);
    auto after=f.snap(f.disconnected,disconnected);auto end=f.snap(f.survivor,unregistered);
    result(de::before_disconnect(a,before,detach),de::State::disconnect_candidate);
    auto dirs=before;dirs.directory_proof=de::DirectoryProof::unassessed;
    no(de::before_disconnect(a,dirs,detach),de::Reason::directory_population);
    dirs=before;dirs.directory_proof=de::DirectoryProof::ordinary_survivors;
    no(de::before_disconnect(a,dirs,detach),de::Reason::directory_population);
    dirs=before;dirs.directory_count=1;
    no(de::before_disconnect(a,dirs,detach),de::Reason::directory_population);
    dirs=before;dirs.directory_ids_sha=label("same names but substituted directory identity");
    no(de::before_disconnect(a,dirs,detach),de::Reason::directory_population);
    auto unanchored=a;unanchored.directory_ids_sha={};
    no(de::before_disconnect(unanchored,before,detach),de::Reason::directory_population);
    unanchored=a;unanchored.directory_count=de::max_directories+1U;
    no(de::before_disconnect(unanchored,before,detach),de::Reason::directory_population);
    result(de::before_unregister(a,before,after,detach),de::State::unregister_candidate);
    dirs=after;dirs.directory_proof=de::DirectoryProof::unassessed;
    no(de::before_unregister(a,before,dirs,detach),de::Reason::directory_population);
    dirs=after;dirs.directory_ids_sha=label("different directory after disconnect");
    no(de::before_unregister(a,before,dirs,detach),de::Reason::directory_population);
    result(de::after_unregister(a,before,after,end,detach,de::UnregisterResult::known_success),de::State::survivor_relation);
    dirs=end;dirs.directory_proof=de::DirectoryProof::fully_populated;
    no(de::after_unregister(a,before,after,dirs,detach,de::UnregisterResult::known_success),de::Reason::directory_survivors);
    dirs=end;dirs.directory_proof=de::DirectoryProof::unassessed;
    no(de::after_unregister(a,before,after,dirs,detach,de::UnregisterResult::known_success),de::Reason::directory_survivors);
    dirs=end;dirs.directory_count=1;
    no(de::after_unregister(a,before,after,dirs,detach,de::UnregisterResult::known_success),de::Reason::directory_survivors);
    dirs=end;dirs.directory_ids_sha=label("all names present but directory ID replaced");
    no(de::after_unregister(a,before,after,dirs,detach,de::UnregisterResult::known_success),de::Reason::directory_survivors);
    no(de::after_unregister(a,before,after,end,detach,de::UnregisterResult::unknown),de::Reason::unregister_unknown);
    no(de::after_unregister(a,before,after,end,detach,de::UnregisterResult::known_failure),de::Reason::unregister_failed);
    auto changed=after;changed.known_retirement=false;
    no(de::before_unregister(a,before,changed,detach),de::Reason::scope);
    changed=after;changed.callbacks_quiet=false;no(de::before_unregister(a,before,changed,detach),de::Reason::scope);
    changed=after;changed.registration=de::Registration::unknown;
    no(de::before_unregister(a,before,changed,detach),de::Reason::connection);
    auto rows=f.disconnected;rows[0].usn+=1U;
    no(de::before_unregister(a,before,f.snap(rows,disconnected),detach),de::Reason::continuity);
    rows=f.disconnected;rows[0].usn=0;
    no(de::before_unregister(a,before,f.snap(rows,disconnected),detach),de::Reason::view);
    rows=f.disconnected;rows[0].view_proof=de::ViewProof::fresh_full;
    no(de::before_unregister(a,before,f.snap(rows,disconnected),detach),de::Reason::view);
    rows=f.disconnected;rows[0].export_copy=native(3,44U);
    no(de::before_unregister(a,before,f.snap(rows,disconnected),detach),de::Reason::continuity);
    auto e=end;e.registration=de::Registration::unknown;
    no(de::after_unregister(a,before,after,e,detach,de::UnregisterResult::known_success),de::Reason::connection);
    e=end;e.files=std::span<const de::FileObservation>(f.survivor).first(2);
    no(de::after_unregister(a,before,after,e,detach,de::UnregisterResult::known_success),de::Reason::roster);
    rows=f.survivor;rows[0].logical_sha=label("corrupt survivor");
    no(de::after_unregister(a,before,after,f.snap(rows,unregistered),detach,de::UnregisterResult::known_success),de::Reason::view);
    rows=f.survivor;rows[0].kind=de::ViewKind::placeholder;
    no(de::after_unregister(a,before,after,f.snap(rows,unregistered),detach,de::UnregisterResult::known_success),de::Reason::view);
    // A surviving plain view and matching hashes are insufficient if the
    // external durable object or export owner relationship changed after
    // disconnect. Each replacement is otherwise independently admissible:
    // same volume, fresh nonalias ID, same bytes and generation.
    std::size_t changed_index=0;
    while(changed_index<f.survivor.size()&&f.survivor[changed_index].extent==0)++changed_index;
    require(changed_index<f.survivor.size(),"DETACH_CONTINUITY_NONEMPTY");
    const auto refuses_survivor_substitution=[&](const Rows& candidate){
        const auto snapshot=f.snap(candidate,unregistered);
        std::uint64_t bytes{};
        require(de::base(a,snapshot,unregistered,true,bytes)==de::Reason::none&&bytes==4114ULL,
            "DETACH_CONTINUITY_BASE");
        require(de::complete_export(a,snapshot,de::ViewProof::fresh_full)==de::Reason::none,
            "DETACH_CONTINUITY_EXPORT");
        require(de::directory_evidence(a,snapshot,de::DirectoryProof::ordinary_survivors)==de::Reason::none,
            "DETACH_CONTINUITY_DIRECTORY");
        no(de::after_unregister(a,before,after,snapshot,detach,de::UnregisterResult::known_success),
            de::Reason::continuity);
    };
    rows=f.survivor;rows[changed_index].export_copy=native(3,44U);
    refuses_survivor_substitution(rows);
    rows=f.survivor;rows[changed_index].backing_object=native(2,45U);
    refuses_survivor_substitution(rows);
    result(de::after_unregister(a,before,after,end,detach,de::UnregisterResult::known_success),
        de::State::survivor_relation);
    a2.files={};auto em=f.snap({},unregistered); // externally proven empty roster is not fabricated by partial results
    no(de::after_unregister(a2,before,after,em,detach,de::UnregisterResult::known_success),de::Reason::roster);
}

// Direct portable tests of the exact production directory-path helper used
// by the native standalone transport. All metadata and paths are invented;
// no Windows API, file, mount, registration or data source is contacted.
void directory_path_geometry() {
    namespace dp=flitz::clean_cfapi::directory_path;
    using Kind=dp::DirectoryKind;
    constexpr auto dir=dp::attr_directory;
    constexpr auto reparse=dir|dp::attr_reparse;
    constexpr auto root=dp::required_cloud_root_state;
    unsigned metadata=0,lexical=0,prefix=0;
    auto classify=[&](std::uint32_t attrs,std::uint32_t tag,std::uint32_t state,bool cloud,Kind want){
        require(dp::classify_directory_metadata(attrs,tag,state,cloud)==want,"PATH_METADATA");
        ++metadata;
    };
    classify(dir,0xA000000Cu,dp::state_invalid,false,Kind::ordinary);
    classify(dir,0x9000001Au,root,true,Kind::ordinary);
    for(std::uint32_t ordinal=0;ordinal<16;++ordinal){
        const std::uint32_t tag=0x9000001Au|(ordinal<<12U);
        classify(reparse,tag,root,true,Kind::cloud_root_candidate);
        classify(reparse,tag,dp::permitted_cloud_root_state,true,Kind::cloud_root_candidate);
        classify(reparse,tag,root,false,Kind::refused);
    }
    constexpr std::array<std::uint32_t,7> foreign{0xA0000003u,0xA000000Cu,0x80000015u,
        0x80000017u,0x9000001Cu,0x9001001Au,0x9000001Bu};
    for(auto tag:foreign)classify(reparse,tag,root,true,Kind::refused);
    constexpr std::array<std::uint32_t,7> bad_state{0u,dp::state_placeholder,dp::state_sync_root,
        root|dp::state_partial,root|dp::state_partially_on_disk,dp::state_invalid,root|0x40u};
    for(auto state:bad_state)classify(reparse,0x9000001Au,state,true,Kind::refused);
    for(auto bit:std::array<std::uint32_t,6>{dp::attr_offline,dp::attr_device,dp::attr_normal,dp::attr_encrypted,
                                           dp::attr_recall_open_or_ea,dp::attr_recall_data}){
        classify(dir|bit,0,0,false,Kind::refused);
        classify(reparse|bit,0x9000001Au,root,true,Kind::refused);
    }
    classify(0,0,0,false,Kind::refused);
    classify(dp::attr_reparse,0x9000001Au,root,true,Kind::refused);
    for(const wchar_t* name:{L"C:\\normal",L"D:\\COM10\\Program Files",L"C:\\abc\\NULx.txt",L"E:\\.hidden\\LPT10"}){
        require(dp::local_name(name),"PATH_LEXICAL_POSITIVE");++lexical;
    }
    constexpr std::array<const wchar_t*,13> refused{L"C:\\CON",L"C:\\safe\\AUX",L"C:\\nUl.tar.gz",
        L"C:\\PRN",L"C:\\coM9.ext",L"C:\\LPT1.txt",L"C:\\COM1 .txt",L"C:\\ CON.txt",
        L"C:\\safe\\..\\leaf",L"\\\\server\\share",L"C:\\a:stream",L"C:\\a\\\\b",L"C:\\a.\\b"};
    auto no_contact=[&](const std::wstring& path){
        unsigned contacts=0;
        auto rejoin=[&](){++contacts;};
        auto append=[&](const std::wstring&){++contacts;};
        require(!dp::local_name(path)&&!dp::walk_local_directory_prefixes(path,rejoin,append)&&contacts==0,
                "PATH_LEXICAL_NO_CONTACT");
        ++lexical;
    };
    for(const auto* name:refused)no_contact(name);
    std::wstring too_deep=L"C:\\";
    for(unsigned i=0;i<32U;++i){if(i)too_deep+=L'\\';too_deep+=L'a';}
    no_contact(too_deep);
    const std::wstring path=L"C:\\one\\two\\three";
    const std::vector<std::wstring> expected{L"C:\\one",L"C:\\one\\two",L"C:\\one\\two\\three"};
    {
        unsigned joins=0;
        std::vector<std::wstring> opened;
        auto rejoin=[&](){++joins;};
        auto append=[&](const std::wstring& name){opened.push_back(name);};
        require(dp::walk_local_directory_prefixes(path,rejoin,append)&&joins==6U&&opened==expected,
                "PATH_PREFIX_ROSTER");
        ++prefix;
    }
    struct InventedParentDrift{};
    for(unsigned fail_at=1U;fail_at<=6U;++fail_at){
        unsigned joins=0;
        bool refused_drift=false;
        std::vector<std::wstring> opened;
        auto rejoin=[&](){if(++joins==fail_at)throw InventedParentDrift{};};
        auto append=[&](const std::wstring& name){opened.push_back(name);};
        try{(void)dp::walk_local_directory_prefixes(path,rejoin,append);}
        catch(const InventedParentDrift&){refused_drift=true;}
        require(refused_drift&&joins==fail_at&&opened.size()==fail_at/2U&&
                std::equal(opened.begin(),opened.end(),expected.begin()),"PATH_PREFIX_NO_SUCCESSOR");
        ++prefix;
    }
    require(metadata==78U&&lexical==18U&&prefix==7U,"PATH_GEOMETRY_COUNTS");
    std::cout<<"FLITZ_CFAPI_DIRECTORY_PATH_GEOMETRY_R0 PASS metadata=78 lexical=18 prefix=7 synthetic=YES native=NO\n";
}

} // namespace
int main(){
    try{
        directory_path_geometry();
        stop_and_prepare();original_root_and_roster();dirty_and_body_proof();disconnect_rejoin_and_survivors();
        std::cout<<"FLITZ_CFAPI_DETACH_EVIDENCE_R0 PASS groups=4 syntheticFiles=3 logicalBytes=4114 native=NO mutation=NO provider=NO\n";
        return 0;
    } catch(const std::exception&){std::cout<<"FLITZ_CFAPI_DETACH_EVIDENCE_R0 HOLD\n";return 78;}
}
