#pragma once
// Original bounded persistent external authority and cold read-selection relation.
// Caller facts are not authentication, native observations, writer acknowledgement,
// freshness, path authority, or permission to write or register a projection.
#include "clean_cold_reopen.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace flitzfs::clean_generation::persistent {
namespace rc = flitzfs::clean_generation::recovery;
using Identity = cold::Identity;
using Correlation = std::array<Byte,16>;
inline constexpr std::size_t record_bytes=432;
inline constexpr std::size_t max_generations=64;
inline constexpr std::size_t max_index_bytes=record_bytes*max_generations;
inline constexpr std::size_t max_data_roles=3*max_generations+2;
inline constexpr std::size_t max_file_guards=max_generations+max_data_roles;
inline constexpr std::array<Byte,8> magic{'F','L','T','Z','V','A','0','1'};
inline constexpr std::array<std::string_view,3> suffix{".payload",".manifest",".commit"};

struct Record {
    std::uint64_t generation{};
    std::size_t logical{}, manifest_extent{}, payload_extent{};
    Digest logical_sha{}, manifest_sha{}, payload_sha{}, commit_sha{};
    Digest previous_manifest{}, previous_commit{}, previous_authority{};
    Identity vault{}, index{}, authority{}, payload{}, manifest{}, commit{};
    Correlation dataset{};
    friend bool operator==(const Record&,const Record&)=default;
};
using RecordBytes=std::array<Byte,record_bytes>;
[[nodiscard]] inline bool valid_identity(const Identity& id) noexcept {
    return id.volume!=0 && !zero(View(id.key));
}
[[nodiscard]] inline bool valid_digest(const Digest& digest) noexcept {
    return !zero(View(digest));
}
[[nodiscard]] inline bool valid_record(const Record& r) {
    if(r.generation==0 || r.generation>max_generations || r.logical>max_logical ||
       r.manifest_extent!=manifest_header+entry_bytes*chunk_count(r.logical) ||
       r.payload_extent>r.logical || !valid_digest(r.logical_sha) ||
       !valid_digest(r.manifest_sha) || !valid_digest(r.payload_sha) ||
       !valid_digest(r.commit_sha) || zero(View(r.dataset)))
        return false;
    const bool first=r.generation==1;
    if(zero(View(r.previous_manifest))!=first || zero(View(r.previous_commit))!=first ||
       zero(View(r.previous_authority))!=first)
        return false;
    const std::array<Identity,6> ids{r.vault,r.index,r.authority,r.payload,r.manifest,r.commit};
    for(std::size_t i=0;i<ids.size();++i){
        if(!valid_identity(ids[i]))return false;
        for(std::size_t j=0;j<i;++j)if(ids[i]==ids[j])return false;
    }
    return r.authority.volume==r.index.volume && r.payload.volume==r.vault.volume &&
        r.manifest.volume==r.vault.volume && r.commit.volume==r.vault.volume;
}
namespace detail {
inline void put_id(Mut out,std::size_t pos,const Identity& id){
    put(out,pos,8,id.volume);
    std::copy(id.key.begin(),id.key.end(),out.subspan(pos+8,16).begin());
}
[[nodiscard]] inline Identity get_id(View in,std::size_t pos){
    Identity id{get(in,pos,8),{}};
    const auto key=in.subspan(pos+8,16);
    std::copy(key.begin(),key.end(),id.key.begin());return id;
}
[[nodiscard]] inline bool name(std::string_view observed,char prefix,std::uint64_t generation,
                               std::string_view tail) noexcept {
    if(generation==0 || generation>max_generations || observed.size()!=17+tail.size() ||
       observed.front()!=prefix || observed.substr(17)!=tail)return false;
    constexpr std::string_view hex="0123456789abcdef";
    for(std::size_t i=0;i<16;++i){
        const auto shift=static_cast<unsigned>((15-i)*4);
        const auto digit=static_cast<std::size_t>((generation>>shift)&15U);
        if(observed[1+i]!=hex[digit])return false;
    }
    return true;
}
}
// Structural parsing alone deliberately does not mint an expected digest.
[[nodiscard]] inline Record decode_record(View bytes){
    need(bytes.size()==record_bytes,"VA_RECORD_EXTENT");
    need(std::equal(magic.begin(),magic.end(),bytes.begin()) && get(bytes,8,4)==1 &&
        get(bytes,12,4)==record_bytes && zero(bytes.subspan(424,8)),"VA_RECORD_HEADER");
    const auto g=get(bytes,16,8), logical=get(bytes,24,8), manifest=get(bytes,32,4),payload=get(bytes,36,4);
    need(g>=1 && g<=max_generations && logical<=max_logical && manifest<=max_manifest &&
        payload<=logical,"VA_RECORD_GEOMETRY");
    Record r;
    r.generation=g;r.logical=static_cast<std::size_t>(logical);
    r.manifest_extent=static_cast<std::size_t>(manifest);r.payload_extent=static_cast<std::size_t>(payload);
    r.logical_sha=digest_at(bytes,40);r.manifest_sha=digest_at(bytes,72);
    r.payload_sha=digest_at(bytes,104);r.commit_sha=digest_at(bytes,136);
    r.previous_manifest=digest_at(bytes,168);r.previous_commit=digest_at(bytes,200);
    r.previous_authority=digest_at(bytes,232);
    r.vault=detail::get_id(bytes,264);r.index=detail::get_id(bytes,288);
    r.authority=detail::get_id(bytes,312);r.payload=detail::get_id(bytes,336);
    r.manifest=detail::get_id(bytes,360);r.commit=detail::get_id(bytes,384);
    const auto correlation=bytes.subspan(408,16);
    std::copy(correlation.begin(),correlation.end(),r.dataset.begin());
    need(valid_record(r),"VA_RECORD_FIELDS");return r;
}
// Encodes a candidate only; no acknowledgement or publisher identity.
[[nodiscard]] inline RecordBytes encode_record(const Record& r){
    need(valid_record(r),"VA_RECORD_FIELDS");
    RecordBytes body{};Mut out(body);
    std::copy(magic.begin(),magic.end(),out.begin());
    put(out,8,4,1);put(out,12,4,record_bytes);put(out,16,8,r.generation);
    put(out,24,8,r.logical);put(out,32,4,r.manifest_extent);put(out,36,4,r.payload_extent);
    put_digest(out,40,r.logical_sha);put_digest(out,72,r.manifest_sha);
    put_digest(out,104,r.payload_sha);put_digest(out,136,r.commit_sha);
    put_digest(out,168,r.previous_manifest);put_digest(out,200,r.previous_commit);
    put_digest(out,232,r.previous_authority);
    detail::put_id(out,264,r.vault);detail::put_id(out,288,r.index);
    detail::put_id(out,312,r.authority);detail::put_id(out,336,r.payload);
    detail::put_id(out,360,r.manifest);detail::put_id(out,384,r.commit);
    std::copy(r.dataset.begin(),r.dataset.end(),out.subspan(408,16).begin());
    need(decode_record(View(body))==r,"VA_RECORD_REPEAT");return body;
}

enum class Mode : std::uint8_t { none, retained_current, explicit_read_only };
enum class Provenance : std::uint8_t { none, independently_retained, explicitly_reviewed };
struct External {
    // Must be independently supplied outside the observations. An explicitly
    // reviewed observed digest is integrity-only and never retained-current.
    Mode mode{};Provenance provenance{};
    Identity vault{},index{};
    Correlation dataset{};
    std::uint64_t selected{},tail{};
    Digest selected_authority_sha{},tail_authority_sha{};
};
struct Scope {
    Identity vault{},index{};
    std::size_t index_roles{},data_roles{},vault_depth{},index_depth{};
    bool private_scope{},ordinary_local_ntfs{},known_root_chains{},root_disjoint{};
    bool outside_projection_and_package{},roots_user_selected{},own_acl{},exact_rosters{},repeated_rosters{};
    bool all_guards_held_through_join{},all_known_close{},final_named_repeat{};
    // Exact fresh absence proof for next prefix, as supplied by native caller.
    bool next_authority_absent{},next_commit_absent{},next_payload_absent{},next_manifest_absent{};
};
struct File {
    std::string_view name{};
    Identity identity{};
    std::size_t extent{};
    bool private_scope{},ordinary_single_link{},no_alternate_streams{},own_acl{},read_share_only{};
    bool repeated_mark{},known_close{},final_named_repeat{};
    // Required for authority and selected three bodies only. Unselected
    // generation data and orphan roles must be metadata-only, no full body.
    bool repeated_body{};
    std::optional<View> body{};
};
struct ObservedGeneration {
    File authority{};
    std::array<File,3> data{}; // payload, manifest, commit in exact order.
};
enum class Decision : std::uint8_t { hold, current_selected, recovery_read_only };
enum class Reason : std::uint8_t { none, authority, scope, roster, identity, record, chain,
                                   selected_body, reader, unexpected };
struct Receipt {
    Decision decision{Decision::hold};
    Reason reason{Reason::scope};
    std::uint64_t selected{},tail{};
    Digest selected_authority_sha{},tail_authority_sha{};
    std::size_t indexed{},metadata_only_data{},selected_data{},orphan_roles{};
    bool no_delete{true};
    // No writer-acknowledgement, authentication, callback or durability claim.
};
class Selection;
[[nodiscard]] Selection reopen(const External&,const Scope&,
    std::span<const ObservedGeneration>,std::span<const File>);
class Selection final {
public:
    Selection(const Selection&)=delete;
    Selection& operator=(const Selection&)=delete;
    Selection(Selection&& other) noexcept: receipt_(other.receipt_),reader_(std::move(other.reader_)){
        other.reader_.reset();other.receipt_=Receipt{};
    }
    Selection& operator=(Selection&&)=delete;
    [[nodiscard]] const Receipt& receipt()const noexcept{return receipt_;}
    [[nodiscard]] bool has_reader()const noexcept{return reader_.has_value();}
    // Immutable bounded selection read. Explicit integrity-only mode has no
    // bare Reader handoff to a projected/current consumer.
    [[nodiscard]] Bytes read(std::size_t offset,std::size_t length)const{
        need(reader_.has_value(),"VA_SELECTION_STATE");return reader_->read(offset,length);
    }
    // Not write authority. A separate native current/callback gate is required.
    [[nodiscard]] Reader take_current_reader() &&{
        need(receipt_.decision==Decision::current_selected && reader_.has_value(),"VA_NOT_CURRENT");
        Reader out(std::move(*reader_));reader_.reset();return out;
    }
private:
    Selection()=default;
    friend Selection reopen(const External&,const Scope&,std::span<const ObservedGeneration>,
                            std::span<const File>);
    Receipt receipt_{};
    std::optional<Reader> reader_{};
};
namespace detail {
[[nodiscard]] inline bool authority(const External& e) noexcept{
    const bool retained=e.mode==Mode::retained_current && e.provenance==Provenance::independently_retained;
    const bool recovery=e.mode==Mode::explicit_read_only && e.provenance==Provenance::explicitly_reviewed;
    return (retained||recovery) && valid_identity(e.vault) && valid_identity(e.index) &&
        e.vault!=e.index && !zero(View(e.dataset)) && e.tail>=1 && e.tail<=max_generations &&
        e.selected>=1 && e.selected<=e.tail && valid_digest(e.selected_authority_sha) &&
        valid_digest(e.tail_authority_sha) && (!retained||e.selected==e.tail);
}
[[nodiscard]] inline bool scope(const External& e,const Scope& s) noexcept{
    return s.vault==e.vault && s.index==e.index && s.vault_depth>=1 && s.vault_depth<=16 &&
        s.index_depth>=1 && s.index_depth<=16 && s.private_scope && s.ordinary_local_ntfs &&
        s.known_root_chains && s.root_disjoint && s.outside_projection_and_package &&
        s.roots_user_selected && s.own_acl &&
        s.exact_rosters && s.repeated_rosters && s.all_guards_held_through_join && s.all_known_close &&
        s.final_named_repeat;
}
[[nodiscard]] inline bool file(const File& f) noexcept{
    return valid_identity(f.identity) && f.private_scope && f.ordinary_single_link &&
        f.no_alternate_streams && f.own_acl && f.read_share_only && f.repeated_mark &&
        f.known_close && f.final_named_repeat;
}
[[nodiscard]] inline bool complete_body(const File& f,std::size_t expected,const Digest& digest){
    return f.extent==expected && f.repeated_body && f.body.has_value() &&
        f.body->size()==expected && sha256(*f.body)==digest;
}
[[nodiscard]] inline bool metadata_only(const File& f) noexcept{
    return !f.body.has_value() && !f.repeated_body;
}
class Ids final {
public:
    [[nodiscard]] bool admit(const Identity& id) noexcept{
        if(!valid_identity(id) || used_>=values_.size())return false;
        for(std::size_t i=0;i<used_;++i)if(values_[i]==id)return false;
        values_[used_++]=id;return true;
    }
private:
    std::array<Identity,max_file_guards+2> values_{};
    std::size_t used_{};
};
}
// Caller must keep spans/observations valid and immutable during this bounded
// call. Only selected data bodies are read; all authority records are decoded.
// Native caller owns actual simultaneous guards, close/roster evidence.
[[nodiscard]] inline Selection reopen(const External& external,const Scope& scope,
        std::span<const ObservedGeneration> history,std::span<const File> orphans){
    Selection result;
    auto stop=[&](Reason why){result.receipt_.reason=why;return std::move(result);};
    Reason phase=Reason::authority;
    try{
        if(!detail::authority(external))return stop(phase);
        phase=Reason::scope;
        if(!detail::scope(external,scope))return stop(phase);
        phase=Reason::roster;
        if(history.empty() || history.size()>max_generations || history.size()!=external.tail ||
           orphans.size()>2 || (external.mode==Mode::retained_current && !orphans.empty()) ||
           (history.size()==max_generations && !orphans.empty()) ||
           scope.index_roles!=history.size() || scope.data_roles!=3*history.size()+orphans.size() ||
           scope.data_roles>max_data_roles || scope.index_roles+scope.data_roles>max_file_guards ||
           !scope.next_authority_absent || !scope.next_commit_absent ||
           scope.next_payload_absent!=(orphans.empty()) ||
           scope.next_manifest_absent!=(orphans.size()<2))return stop(phase);
        detail::Ids identities;
        phase=Reason::identity;
        if(!identities.admit(external.vault)||!identities.admit(external.index))return stop(phase);
        Digest last_manifest{},last_commit{},last_authority{};
        Record selected{};
        const ObservedGeneration* selected_files=nullptr;
        for(std::size_t i=0;i<history.size();++i){
            const auto number=static_cast<std::uint64_t>(i)+1;
            const auto& item=history[i];const auto& a=item.authority;
            phase=Reason::roster;
            if(!detail::name(a.name,'a',number,".auth") || a.extent!=record_bytes)return stop(phase);
            phase=Reason::identity;
            if(!detail::file(a)||!identities.admit(a.identity)||a.identity.volume!=external.index.volume)
                return stop(phase);
            phase=Reason::record;
            if(!a.repeated_body||!a.body.has_value()||a.body->size()!=record_bytes)return stop(phase);
            const auto r=decode_record(*a.body);
            const auto authority_sha=sha256(*a.body);
            if(r.generation!=number || r.dataset!=external.dataset || r.vault!=external.vault ||
               r.index!=external.index || r.authority!=a.identity)return stop(phase);
            phase=Reason::chain;
            if(r.previous_manifest!=last_manifest || r.previous_commit!=last_commit ||
               r.previous_authority!=last_authority)return stop(phase);
            const std::array<Identity,3> role_ids{r.payload,r.manifest,r.commit};
            const std::array<std::size_t,3> extents{r.payload_extent,r.manifest_extent,rc::commit_bytes};
            for(std::size_t j=0;j<item.data.size();++j){
                const auto& f=item.data[j];phase=Reason::roster;
                if(!detail::name(f.name,'g',number,suffix[j])||f.extent!=extents[j])return stop(phase);
                phase=Reason::identity;
                if(!detail::file(f)||!identities.admit(f.identity)||f.identity!=role_ids[j])
                    return stop(phase);
                phase=Reason::selected_body;
                if(number==external.selected){
                    if(!f.repeated_body||!f.body.has_value()||f.body->size()!=extents[j])return stop(phase);
                }else if(!detail::metadata_only(f))return stop(phase);
            }
            if(number==external.selected){
                phase=Reason::authority;
                if(authority_sha!=external.selected_authority_sha)return stop(phase);
                selected=r;selected_files=&item;
            }
            last_manifest=r.manifest_sha;last_commit=r.commit_sha;last_authority=authority_sha;
        }
        phase=Reason::authority;
        if(last_authority!=external.tail_authority_sha||!selected_files)return stop(phase);
        for(std::size_t i=0;i<orphans.size();++i){
            const auto& f=orphans[i];phase=Reason::roster;
            if(!detail::name(f.name,'g',external.tail+1,suffix[i])||
               (i==0 && f.extent>max_logical) ||
               (i==1 && f.extent>max_manifest)||!detail::metadata_only(f))return stop(phase);
            // An uncommitted orphan may be a short/partial write. Its extent
            // is only bounded metadata, never a valid manifest-body claim.
            phase=Reason::identity;
            if(!detail::file(f)||!identities.admit(f.identity)||f.identity.volume!=external.vault.volume)
                return stop(phase);
        }
        phase=Reason::selected_body;
        const auto& data=selected_files->data;
        if(!detail::complete_body(data[0],selected.payload_extent,selected.payload_sha)||
           !detail::complete_body(data[1],selected.manifest_extent,selected.manifest_sha)||
           !detail::complete_body(data[2],rc::commit_bytes,selected.commit_sha))return stop(phase);
        const auto commit=rc::decode(*data[2].body,selected.commit_sha);
        if(commit.generation!=selected.generation||commit.logical!=selected.logical||
           commit.manifest_extent!=selected.manifest_extent||commit.payload_extent!=selected.payload_extent||
           commit.manifest_sha!=selected.manifest_sha||commit.payload_sha!=selected.payload_sha||
           commit.previous_manifest!=selected.previous_manifest||commit.previous_commit!=selected.previous_commit)
            return stop(phase);
        phase=Reason::reader;
        auto reader=Reader::open(*data[1].body,*data[0].body,selected.generation,
                                 selected.manifest_sha,selected.previous_manifest);
        verify_logical_digest(reader,selected.logical,selected.logical_sha);
        result.reader_.emplace(std::move(reader));
        result.receipt_={external.mode==Mode::retained_current?Decision::current_selected:
            Decision::recovery_read_only,Reason::none,external.selected,external.tail,
            external.selected_authority_sha,external.tail_authority_sha,history.size(),
            3*(history.size()-1),3,orphans.size(),true};
        return result;
    }catch(const std::invalid_argument&){return stop(phase);}
    catch(...){return stop(Reason::unexpected);}
}
} // namespace flitzfs::clean_generation::persistent
