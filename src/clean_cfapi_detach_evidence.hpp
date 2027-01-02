#pragma once
// Original portable CFAPI detach/export evidence relation. This module owns
// no handles or files, performs no I/O, and cannot authorize mutation. Each
// native observation and original roster must be independently acquired and
// rejoined by a separate owner. The small envelope is a qualification fixture,
// not a production capacity limit or hostile namespace proof.
#include "clean_dirty_writeback_journal.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace flitzfs::clean_generation::detach_evidence {

using IdBytes=dirty_journal::IdBytes;
inline constexpr std::size_t max_files=64;
inline constexpr std::size_t max_directories=128;
inline constexpr std::uint64_t max_payload=8ULL*1024*1024*1024;
enum class Intent : Byte { stop_only=1, explicit_export_and_detach=2 };
enum class Connection : Byte { connected_quiet=1, disconnected_known=2, unregistered_known=3 };
enum class Registration : Byte { unknown=0, exact_registered=1, exact_not_registered=2 };
enum class DirectoryProof : Byte { unassessed=0, fully_populated=1, ordinary_survivors=2 };
enum class UnregisterResult : Byte { unknown=0, known_success=1, known_failure=2 };
enum class Location : Byte { user_selected_external=1, package_data=2, unknown=3 };
enum class Dirty : Byte { clean_fresh=1, dirty=2, restart_revalidation_required=3, unknown=4 };
enum class ViewKind : Byte { placeholder=1, plain_file=2 };
enum class ViewProof : Byte { absent=1, fresh_full=2, retained_prior=3 };
enum class State : Byte { hold=0, stop_only_candidate, prepare_candidate, disconnect_candidate,
    unregister_candidate, survivor_relation };
enum class Reason : Byte { none=0, intent, scope, authority, roster, dirty, generation,
    backing, capacity, view, export_body, connection, continuity, directory_population, directory_survivors,
    unregister_unknown, unregister_failed };

struct NativeId {
    IdBytes volume{};
    std::uint64_t serial{};
    IdBytes file{};
    friend bool operator==(const NativeId&,const NativeId&)=default;
};
[[nodiscard]] inline bool valid(const NativeId& x) noexcept {
    return x.serial!=0 && !zero(View(x.volume)) && !zero(View(x.file));
}
[[nodiscard]] inline bool same_volume(const NativeId& a,const NativeId& b) noexcept {
    return a.volume==b.volume && a.serial==b.serial;
}
[[nodiscard]] inline bool volume_consistent(const NativeId& a,const NativeId& b) noexcept {
    return a.volume!=b.volume || a.serial==b.serial;
}
struct RootSet {
    NativeId projection{},backing{},export_root{};
    Location projection_location=Location::unknown,backing_location=Location::unknown,export_location=Location::unknown;
    // Exact independently held current directory identities, canonical root-
    // first ancestors, no reparse/foreign entries and no nested roots. Never
    // inferred from names, a path prefix, package identity or volume equality.
    bool external_owner_join=false;
    friend bool operator==(const RootSet&,const RootSet&)=default;
};
struct ExpectedFile {
    Digest relative_name{}; // external canonical relative-name digest
    NativeId original_view{};
    std::uint64_t generation{},extent{};
    Digest logical_sha{}, durable_authority{};
    friend bool operator==(const ExpectedFile&,const ExpectedFile&)=default;
};
struct FileObservation {
    Digest relative_name{};
    NativeId view{},backing_owner{},backing_object{},export_owner{},export_copy{};
    std::uint64_t generation{},extent{},resident{},usn{};
    Digest logical_sha{},durable_authority{},backing_logical_sha{},export_logical_sha{};
    Dirty dirty=Dirty::unknown;
    ViewKind kind=ViewKind::placeholder;
    ViewProof view_proof=ViewProof::absent;
    bool view_name_join=false,backing_name_join=false,export_name_join=false;
    bool backing_cold_rejoined=false,export_cold_rejoined=false;
};
struct Authority {
    RootSet roots{};
    // Caller independently verifies complete canonical original roster and
    // snapshots. This is the exact sorted projection of that roster, including
    // directory/namespace authority carried separately by roster_sha.
    Digest roster_sha{};
    std::span<const ExpectedFile> files{};
    // Independently anchored canonical relative directory names + original
    // native IDs, including the projection root. Population and ID survival
    // are distinct from a lexical name roster; unregistration may remove
    // not-fully-populated dirs and skip failures even on success.
    std::size_t directory_count{};
    Digest directory_ids_sha{};
};
struct Snapshot {
    RootSet roots{};
    Digest roster_sha{};
    Connection connection=Connection{};
    // The owner, not this relation, proves complete roster, original root
    // registration and file identities, no unadmitted deeper contact, known
    // closure, quiet callbacks and cooperative mutation exclusion.
    bool complete_namespace=false,known_retirement=false,mutation_exclusion=false;
    Registration registration=Registration::unknown;
    bool callbacks_quiet=false;
    std::span<const FileObservation> files{};
    std::size_t directory_count{};
    Digest directory_ids_sha{};
    DirectoryProof directory_proof=DirectoryProof::unassessed;
};
struct Budget {
    std::uint64_t projection_free{},export_free{},projection_metadata{},export_metadata{},
        projection_reserve{},export_reserve{};
    bool fresh=false,empty_export_stage=false;
};
struct Assessment {
    State state=State::hold;
    Reason reason=Reason::authority;
    std::uint64_t logical_bytes{};
    // Portable fixture NEVER returns native action or release authority.
    bool may_mutate=false,metadata_preserved=false,independent_volume=false;
};
[[nodiscard]] inline Assessment held(Reason why) noexcept {return {State::hold,why,0,false,false,false};}
[[nodiscard]] inline Assessment accepted(State s,std::uint64_t n) noexcept {return {s,Reason::none,n,false,false,false};}
[[nodiscard]] inline bool add(std::uint64_t& a,std::uint64_t b) noexcept {
    if(b>std::numeric_limits<std::uint64_t>::max()-a)return false;
    a+=b;return true;
}
[[nodiscard]] inline bool roots_valid(const RootSet& r,bool require_export) noexcept {
    if(!valid(r.projection)||!valid(r.backing)||r.projection==r.backing||
        !volume_consistent(r.projection,r.backing)||!r.external_owner_join||
        r.projection_location!=Location::user_selected_external||
        r.backing_location!=Location::user_selected_external)return false;
    // A normal stop needs no export destination. An absent optional root is
    // exact all-zero, not a malformed or unknown existing location.
    if(!require_export&&r.export_root==NativeId{}&&r.export_location==Location::unknown)return true;
    return valid(r.export_root)&&r.projection!=r.export_root&&r.backing!=r.export_root&&
        volume_consistent(r.projection,r.export_root)&&volume_consistent(r.backing,r.export_root)&&
        r.export_location==Location::user_selected_external;
}
[[nodiscard]] inline Reason authority_shape(const Authority& a,bool require_export,std::uint64_t& bytes) noexcept {
    if(!roots_valid(a.roots,require_export))return Reason::scope;
    if(zero(View(a.roster_sha))||a.files.size()>max_files)return Reason::authority;
    bytes=0;
    for(std::size_t i=0;i<a.files.size();++i) {
        const auto& x=a.files[i];
        if(zero(View(x.relative_name))||!valid(x.original_view)||
            !same_volume(x.original_view,a.roots.projection)||x.original_view==a.roots.projection||
            x.original_view==a.roots.backing||x.original_view==a.roots.export_root||
            x.generation==0||x.generation>persistent::max_generations||
            zero(View(x.logical_sha))||zero(View(x.durable_authority))||
            !add(bytes,x.extent)||bytes>max_payload)return Reason::authority;
        if(i>0&&!(a.files[i-1].relative_name<x.relative_name))return Reason::roster;
        for(std::size_t j=0;j<i;++j)if(a.files[j].original_view==x.original_view)return Reason::roster;
    }
    return Reason::none;
}
[[nodiscard]] inline Reason base(const Authority& a,const Snapshot& s,Connection expect,
    bool require_export,std::uint64_t& bytes) noexcept {
    const auto shape=authority_shape(a,require_export,bytes);if(shape!=Reason::none)return shape;
    if(s.roots!=a.roots||s.roster_sha!=a.roster_sha||!s.roots.external_owner_join||
        !s.complete_namespace||!s.known_retirement||!s.mutation_exclusion||!s.callbacks_quiet)
        return Reason::scope;
    if(s.connection!=expect||s.registration!=(expect==Connection::unregistered_known?Registration::exact_not_registered:Registration::exact_registered))
        return Reason::connection;
    if(s.files.size()!=a.files.size())return Reason::roster;
    for(std::size_t i=0;i<a.files.size();++i) {
        const auto& x=a.files[i];const auto& y=s.files[i];
        if(y.relative_name!=x.relative_name||y.view!=x.original_view||!y.view_name_join)return Reason::roster;
        if(y.dirty!=Dirty::clean_fresh)return Reason::dirty;
        if(y.generation!=x.generation||y.extent!=x.extent||y.durable_authority!=x.durable_authority)
            return Reason::generation;
        if(y.backing_owner!=a.roots.backing||!y.backing_name_join||
            !valid(y.backing_object)||!same_volume(y.backing_object,a.roots.backing)||
            y.backing_object==a.roots.backing||y.backing_object==y.view||
            y.backing_object==a.roots.projection||y.backing_object==a.roots.export_root||
            !y.backing_cold_rejoined||y.backing_logical_sha!=x.logical_sha)
            return Reason::backing;
        for(const auto& z:a.files)if(y.backing_object==z.original_view)return Reason::backing;
        if(y.usn==0||y.resident>y.extent)return Reason::view;
        if(expect==Connection::unregistered_known&&y.kind!=ViewKind::plain_file)return Reason::view;
        if(expect!=Connection::unregistered_known&&y.kind!=ViewKind::placeholder)return Reason::view;
        // Exact full authority is required only for reclamation/detach, not
        // ordinary disconnect of an already clean backed item.
        if(y.view_proof!=ViewProof::absent&&y.view_proof!=ViewProof::fresh_full&&
            y.view_proof!=ViewProof::retained_prior)return Reason::view;
        if((expect==Connection::connected_quiet&&y.view_proof==ViewProof::retained_prior)||
            (expect==Connection::disconnected_known&&y.view_proof!=ViewProof::retained_prior)||
            (expect==Connection::unregistered_known&&y.view_proof!=ViewProof::fresh_full))
            return Reason::view;
        if(y.view_proof==ViewProof::fresh_full&&(y.resident!=x.extent||y.logical_sha!=x.logical_sha))
            return Reason::view;
        if(y.view_proof==ViewProof::absent&&!zero(View(y.logical_sha)))return Reason::view;
    }
    return Reason::none;
}
[[nodiscard]] inline Reason complete_export(const Authority& a,const Snapshot& s,ViewProof proof) noexcept {
    for(std::size_t i=0;i<a.files.size();++i) {
        const auto& x=a.files[i];const auto& y=s.files[i];
        if(y.view_proof!=proof||y.resident!=x.extent||y.logical_sha!=x.logical_sha)
            return Reason::view;
        if(y.export_owner!=a.roots.export_root||!y.export_name_join||
            !valid(y.export_copy)||!same_volume(y.export_copy,a.roots.export_root)||
            y.export_copy==a.roots.export_root||y.export_copy==a.roots.projection||
            y.export_copy==a.roots.backing||y.export_copy==y.view||y.export_copy==y.backing_object||
            !y.export_cold_rejoined||y.export_logical_sha!=x.logical_sha)
            return Reason::export_body;
        for(const auto& z:s.files)if(y.export_copy==z.view||y.export_copy==z.backing_object)
            return Reason::export_body;
        for(std::size_t j=0;j<i;++j)if(s.files[j].export_copy==y.export_copy)
            return Reason::export_body;
    }
    return Reason::none;
}
[[nodiscard]] inline Reason directory_evidence(const Authority& a,const Snapshot& s,DirectoryProof want) noexcept {
    const auto refusal=want==DirectoryProof::ordinary_survivors?Reason::directory_survivors:Reason::directory_population;
    if(a.directory_count==0||a.directory_count>max_directories||zero(View(a.directory_ids_sha))||
        s.directory_count!=a.directory_count||s.directory_ids_sha!=a.directory_ids_sha||
        s.directory_proof!=want)return refusal;
    return Reason::none;
}
[[nodiscard]] inline Assessment ordinary_stop(const Authority& a,const Snapshot& s,Intent intent) noexcept {
    if(intent!=Intent::stop_only)return held(Reason::intent);
    std::uint64_t bytes{};const auto r=base(a,s,Connection::connected_quiet,false,bytes);
    if(r!=Reason::none)return held(r);
    return accepted(State::stop_only_candidate,bytes);
}
[[nodiscard]] inline Assessment prepare(const Authority& a,const Snapshot& s,Intent intent,const Budget& b) noexcept {
    if(intent!=Intent::explicit_export_and_detach)return held(Reason::intent);
    std::uint64_t bytes{};const auto r=base(a,s,Connection::connected_quiet,true,bytes);
    if(r!=Reason::none)return held(r);
    for(const auto& y:s.files)if(y.export_copy!=NativeId{}||y.export_owner!=NativeId{}||
        y.export_cold_rejoined||y.export_name_join||!zero(View(y.export_logical_sha)))
        return held(Reason::export_body);
    if(!b.fresh||!b.empty_export_stage||b.projection_metadata==0||b.export_metadata==0||
        b.projection_reserve==0||b.export_reserve==0)return held(Reason::capacity);
    // Conservative full logical allocation on both sides, plus bounded caller
    // metadata and reserve; no inferred compressed/sparse savings. On one
    // volume there is one free count and both simultaneous allocations.
    auto view=bytes,copy=bytes;
    if(!add(view,b.projection_metadata)||!add(copy,b.export_metadata))return held(Reason::capacity);
    if(same_volume(a.roots.projection,a.roots.export_root)) {
        if(b.projection_free!=b.export_free||b.projection_reserve!=b.export_reserve||
            !add(view,copy)||!add(view,b.projection_reserve)||view>b.projection_free)
            return held(Reason::capacity);
    } else if(!add(view,b.projection_reserve)||!add(copy,b.export_reserve)||
        view>b.projection_free||copy>b.export_free)return held(Reason::capacity);
    return accepted(State::prepare_candidate,bytes);
}
[[nodiscard]] inline Assessment before_disconnect(const Authority& a,const Snapshot& s,Intent intent) noexcept {
    if(intent!=Intent::explicit_export_and_detach)return held(Reason::intent);
    std::uint64_t bytes{};const auto r=base(a,s,Connection::connected_quiet,true,bytes);
    if(r!=Reason::none)return held(r);
    const auto e=complete_export(a,s,ViewProof::fresh_full);if(e!=Reason::none)return held(e);
    const auto dirs=directory_evidence(a,s,DirectoryProof::fully_populated);if(dirs!=Reason::none)return held(dirs);
    return accepted(State::disconnect_candidate,bytes);
}
[[nodiscard]] inline Assessment before_unregister(const Authority& a,const Snapshot& before,
    const Snapshot& after,Intent intent) noexcept {
    const auto prior=before_disconnect(a,before,intent);if(prior.state!=State::disconnect_candidate)return prior;
    std::uint64_t bytes{};const auto r=base(a,after,Connection::disconnected_known,true,bytes);
    if(r!=Reason::none)return held(r);
    const auto e=complete_export(a,after,ViewProof::retained_prior);if(e!=Reason::none)return held(e);
    const auto dirs=directory_evidence(a,after,DirectoryProof::fully_populated);if(dirs!=Reason::none)return held(dirs);
    // After disconnect do not read data and accidentally initiate hydration;
    // caller must rejoin complete original IDs/resident bytes and current
    // nonzero USNs before the one explicitly intended unregister attempt.
    for(std::size_t i=0;i<a.files.size();++i){
        const auto& x=before.files[i];const auto& y=after.files[i];
        if(x.usn!=y.usn||x.export_copy!=y.export_copy||
            x.backing_object!=y.backing_object||x.resident!=y.resident)
            return held(Reason::continuity);
    }
    return accepted(State::unregister_candidate,bytes);
}
[[nodiscard]] inline Assessment after_unregister(const Authority& a,const Snapshot& before,
    const Snapshot& disconnected,const Snapshot& survivor,Intent intent,UnregisterResult result) noexcept {
    const auto prior=before_unregister(a,before,disconnected,intent);
    if(prior.state!=State::unregister_candidate)return prior;
    if(result!=UnregisterResult::known_success)return held(result==UnregisterResult::known_failure?
        Reason::unregister_failed:Reason::unregister_unknown);
    std::uint64_t bytes{};const auto r=base(a,survivor,Connection::unregistered_known,true,bytes);
    if(r!=Reason::none)return held(r);
    const auto e=complete_export(a,survivor,ViewProof::fresh_full);if(e!=Reason::none)return held(e);
    const auto dirs=directory_evidence(a,survivor,DirectoryProof::ordinary_survivors);if(dirs!=Reason::none)return held(dirs);
    for(std::size_t i=0;i<a.files.size();++i){
        const auto& x=disconnected.files[i];const auto& y=survivor.files[i];
        if(x.export_copy!=y.export_copy||x.backing_object!=y.backing_object)
            return held(Reason::continuity);
    }
    // Same readable plain-file IDs and exact logical bytes; no claim that
    // registration changes preserve all timestamps/ACL/USN, and no authority
    // to delete backing or other user data.
    return accepted(State::survivor_relation,bytes);
}

} // namespace flitzfs::clean_generation::detach_evidence
