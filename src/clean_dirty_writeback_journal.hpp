#pragma once
// Original bounded dirty-rescan writeback journal. This is a portable integrity
// and restart relation, not a native file/handle authority or durable writer.
// It never admits a clean view, enables mark/reclaim, or promotes a generation.
#include "clean_persistent_vault_authority.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace flitzfs::clean_generation::dirty_journal {

inline constexpr std::size_t record_bytes=384;
inline constexpr std::size_t stages_per_transaction=4;
inline constexpr std::size_t max_records=
    (persistent::max_generations-1)*stages_per_transaction;
inline constexpr std::size_t max_index_bytes=max_records*record_bytes;
inline constexpr std::size_t modeled_named_4k_cap=max_records*4096;
inline constexpr std::size_t modeled_transaction_4k=stages_per_transaction*4096;
inline constexpr std::array<Byte,8> magic{'F','L','T','Z','W','B','J','1'};
static_assert(persistent::max_generations==64 && max_records==252 &&
    max_index_bytes==96768 && modeled_named_4k_cap==1032192);

enum class Stage : Byte {
    dirty_capture=1,
    immutable_prepared=2,
    externally_retained=3,
    mark_observed=4
};
using IdBytes=std::array<Byte,16>;
using RecordBytes=std::array<Byte,record_bytes>;

struct Identity {
    // Volume GUID bytes in textual order; serial and native file IDs are
    // independent exact external observations, not paths or authentication.
    IdBytes volume{};
    std::uint64_t serial{};
    IdBytes view{},root{};
    friend bool operator==(const Identity&,const Identity&)=default;
};
struct Metadata {
    std::uint64_t creation{},last_write{};
    Digest acl_sha{};
    friend bool operator==(const Metadata&,const Metadata&)=default;
};
struct Record {
    // Sequence and next generation are derived, not independent writer input.
    Stage stage{};
    std::uint64_t prior_generation{};
    std::size_t logical_extent{};
    Identity identity{};
    Metadata metadata{};
    Digest logical_sha{},prior_authority{},next_authority{},previous_record{};
    friend bool operator==(const Record&,const Record&)=default;
};
struct Encoded {
    RecordBytes wire{};
    Digest whole_sha{};
};
struct Decoded {
    Record fields{};
    Digest whole_sha{};
};
[[nodiscard]] inline bool valid_identity(const Identity& id) noexcept {
    return id.serial!=0 && !zero(View(id.volume)) &&
        !zero(View(id.view)) && !zero(View(id.root)) && id.view!=id.root;
}
[[nodiscard]] inline bool valid_metadata(const Metadata& m) noexcept {
    constexpr auto time_max=static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    return m.creation>0 && m.creation<=time_max && m.last_write>0 &&
        m.last_write<=time_max && !zero(View(m.acl_sha));
}
namespace detail {
[[nodiscard]] inline bool valid_stage(Stage stage) noexcept {
    return stage==Stage::dirty_capture || stage==Stage::immutable_prepared ||
        stage==Stage::externally_retained || stage==Stage::mark_observed;
}
[[nodiscard]] inline std::uint64_t sequence(const Record& r) noexcept {
    // Used only after prior generation and stage have been bounded.
    return static_cast<std::uint64_t>(stages_per_transaction)*
        (r.prior_generation-1)+static_cast<Byte>(r.stage);
}
[[nodiscard]] inline bool valid(const Record& r) noexcept {
    if(!valid_stage(r.stage) || r.prior_generation<1 ||
        r.prior_generation>=persistent::max_generations ||
        r.logical_extent>max_logical || !valid_identity(r.identity) ||
        !valid_metadata(r.metadata) || zero(View(r.logical_sha)) ||
        zero(View(r.prior_authority)))return false;
    const auto seq=sequence(r);
    if(seq<1 || seq>max_records || zero(View(r.previous_record))!=(seq==1))
        return false;
    if(r.stage==Stage::dirty_capture)return zero(View(r.next_authority));
    return !zero(View(r.next_authority)) && r.next_authority!=r.prior_authority;
}
inline void put_id(Mut out,std::size_t pos,const IdBytes& id) {
    std::copy(id.begin(),id.end(),out.subspan(pos,id.size()).begin());
}
[[nodiscard]] inline IdBytes get_id(View in,std::size_t pos) {
    IdBytes id{};
    std::copy_n(in.subspan(pos,id.size()).begin(),id.size(),id.begin());
    return id;
}
}

// An encoder describes a proposed record only. Its self-computed digest is
// not an independently retained expectation, and cannot authorize a restart.
[[nodiscard]] inline std::optional<Encoded> encode_record(const Record& r) {
    if(!detail::valid(r))return std::nullopt;
    Encoded result{};
    Mut wire(result.wire);
    std::copy(magic.begin(),magic.end(),wire.begin());
    put(wire,8,2,1);put(wire,10,2,record_bytes);
    wire[12]=static_cast<Byte>(r.stage);
    put(wire,16,8,detail::sequence(r));
    put(wire,24,8,r.prior_generation);put(wire,32,8,r.prior_generation+1);
    put(wire,40,4,static_cast<std::uint64_t>(r.logical_extent));
    put(wire,44,4,1);
    detail::put_id(wire,48,r.identity.volume);put(wire,64,8,r.identity.serial);
    detail::put_id(wire,72,r.identity.view);detail::put_id(wire,88,r.identity.root);
    put_digest(wire,104,r.logical_sha);
    put_digest(wire,168,r.prior_authority);put_digest(wire,200,r.next_authority);
    put_digest(wire,232,r.previous_record);
    put(wire,264,8,r.metadata.creation);put(wire,272,8,r.metadata.last_write);
    put_digest(wire,280,r.metadata.acl_sha);
    const auto metadata_sha=sha256(View(wire).subspan(264,48));
    if(zero(View(metadata_sha)))return std::nullopt;
    put_digest(wire,136,metadata_sha);
    put_digest(wire,352,sha256(View(wire).first(352)));
    result.whole_sha=sha256(View(wire));
    if(zero(View(result.whole_sha)))return std::nullopt;
    return result;
}

// The caller must supply immutable, exact bytes and an independently retained
// expected whole-record digest. Nothing in this parser establishes provenance.
[[nodiscard]] inline std::optional<Decoded> decode_record(View wire,const Digest& expected) {
    if(wire.size()!=record_bytes || zero(View(expected)))return std::nullopt;
    // Private fixed-size snapshot: no borrowed bytes are returned or retained.
    // Caller still serializes mutable access during the copy.
    RecordBytes body{};
    std::copy(wire.begin(),wire.end(),body.begin());
    const View in(body);
    const auto whole=sha256(in);
    if(whole!=expected || !std::equal(magic.begin(),magic.end(),in.begin()) ||
        get(in,8,2)!=1 || get(in,10,2)!=record_bytes ||
        !zero(in.subspan(13,3)) || !zero(in.subspan(312,40)) ||
        get(in,44,4)!=1 || sha256(in.first(352))!=digest_at(in,352))
        return std::nullopt;
    const auto seq=get(in,16,8),prior=get(in,24,8),next=get(in,32,8);
    const auto logical=get(in,40,4);
    if(prior<1 || prior>=persistent::max_generations ||
        next!=prior+1 || logical>max_logical)return std::nullopt;
    const auto metadata_sha=digest_at(in,136);
    if(zero(View(metadata_sha)) || sha256(in.subspan(264,48))!=metadata_sha)
        return std::nullopt;
    Record r{};
    r.stage=static_cast<Stage>(in[12]);r.prior_generation=prior;
    r.logical_extent=static_cast<std::size_t>(logical);
    r.identity={detail::get_id(in,48),get(in,64,8),
        detail::get_id(in,72),detail::get_id(in,88)};
    r.metadata={get(in,264,8),get(in,272,8),digest_at(in,280)};
    r.logical_sha=digest_at(in,104);r.prior_authority=digest_at(in,168);
    r.next_authority=digest_at(in,200);r.previous_record=digest_at(in,232);
    if(!detail::valid(r) || seq!=detail::sequence(r))return std::nullopt;
    return Decoded{r,whole};
}
namespace detail {
[[nodiscard]] inline bool follows(const Decoded& a,const Decoded& b) noexcept {
    const auto& x=a.fields;const auto& y=b.fields;
    if(!valid(x) || !valid(y) || zero(View(a.whole_sha)) || zero(View(b.whole_sha)) ||
        sequence(y)!=sequence(x)+1 || x.identity!=y.identity ||
        y.previous_record!=a.whole_sha)return false;
    if(x.stage==Stage::mark_observed)
        return y.stage==Stage::dirty_capture &&
            y.prior_generation==x.prior_generation+1 &&
            y.prior_authority==x.next_authority;
    return static_cast<Byte>(y.stage)==static_cast<Byte>(x.stage)+1 &&
        y.prior_generation==x.prior_generation &&
        y.logical_extent==x.logical_extent && y.logical_sha==x.logical_sha &&
        y.metadata==x.metadata && y.prior_authority==x.prior_authority &&
        (x.stage==Stage::dirty_capture || y.next_authority==x.next_authority);
}
}

// The roster must be the full prefix, not a tail, and each expectation must be
// independently retained outside these input bytes. Tail and current authority
// are distinct observations outside the journal. Nothing here proves that the
// caller's authority selection is authentic/up to date or physically durable.
struct Witness {
    View wire{};
    Digest expected_whole{};
};
struct ExternalAnchor {
    Identity identity{};
    Digest genesis_prior{},expected_tail{};
    std::uint64_t current_generation{};
    Digest current_authority{};
};
enum class RestartState : Byte { hold,dirty_fresh_revalidation_required };
enum class HoldReason : Byte {
    none,empty_or_excessive,anchor,record,chain,current_mismatch,saturated
};
struct RestartObservation {
    RestartState state=RestartState::hold;
    HoldReason reason=HoldReason::anchor;
    std::size_t verified_records{};
    Stage tail_stage{};
    std::uint64_t current_generation{};
};
namespace detail {
[[nodiscard]] inline RestartObservation hold(HoldReason reason) noexcept {
    // Do not hand out selected record fields on any refusal.
    return {RestartState::hold,reason,0,Stage{},0};
}
}

// All admitted restart states are DIRTY/fresh revalidation required. There is
// no success token to clear dirty, mark, reclaim, write, delete, fall back,
// repair, reset the journal or promote a self-computed authority. Saturation
// is a terminal HOLD for this journal design, not permission to overwrite.
[[nodiscard]] inline RestartObservation inspect_history(
        std::span<const Witness> rows,const ExternalAnchor& anchor) {
    if(rows.empty() || rows.size()>max_records)
        return detail::hold(HoldReason::empty_or_excessive);
    if(!valid_identity(anchor.identity) || zero(View(anchor.genesis_prior)) ||
        zero(View(anchor.expected_tail)) || zero(View(anchor.current_authority)) ||
        anchor.current_generation<1 || anchor.current_generation>persistent::max_generations)
        return detail::hold(HoldReason::anchor);
    std::optional<Decoded> previous;
    for(const auto& row:rows){
        const auto current=decode_record(row.wire,row.expected_whole);
        if(!current)return detail::hold(HoldReason::record);
        const auto& r=current->fields;
        if(r.identity!=anchor.identity)return detail::hold(HoldReason::chain);
        if(!previous){
            if(detail::sequence(r)!=1 || r.stage!=Stage::dirty_capture ||
                r.prior_authority!=anchor.genesis_prior)
                return detail::hold(HoldReason::chain);
        }else if(!detail::follows(*previous,*current))
            return detail::hold(HoldReason::chain);
        previous=current;
    }
    // A nonempty span always set previous; keep refusal explicit.
    if(!previous || previous->whole_sha!=anchor.expected_tail ||
        detail::sequence(previous->fields)!=rows.size())
        return detail::hold(HoldReason::chain);
    const auto& tail=previous->fields;
    const bool retained_next=tail.stage==Stage::externally_retained ||
        tail.stage==Stage::mark_observed;
    const auto generation=tail.prior_generation+(retained_next?1U:0U);
    const auto& authority=retained_next?tail.next_authority:tail.prior_authority;
    if(generation!=anchor.current_generation || authority!=anchor.current_authority)
        return detail::hold(HoldReason::current_mismatch);
    if(rows.size()==max_records)return detail::hold(HoldReason::saturated);
    return {RestartState::dirty_fresh_revalidation_required,HoldReason::none,
        rows.size(),tail.stage,generation};
}

} // namespace flitzfs::clean_generation::dirty_journal
