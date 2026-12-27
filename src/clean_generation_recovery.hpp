#pragma once
// Original append-only generation recovery control. No filesystem operations.
// Native caller owns exact same-held private file identity, flush/close/cold
// evidence, and fresh known-presence observations; these flags do not prove OS
// durability or authenticate an untrusted expected head.
#include "clean_generation.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>

namespace flitzfs::clean_generation::recovery {
inline constexpr std::size_t commit_bytes=192;
inline constexpr std::array<Byte,8> commit_magic{'F','L','T','Z','G','H','0','1'};
struct Witness {
    std::size_t extent{};
    Digest sha{};
    bool private_scope{};
    bool same_file{};
    bool writer_flush_reported{};
    bool writer_close_known{};
    bool cold_repeat_exact{};
    bool cold_close_known{};
};
inline bool exact_witness(View body,const Witness& witness){
    return body.size()<=max_logical && witness.extent==body.size() &&
        witness.private_scope && witness.same_file && witness.writer_flush_reported &&
        witness.writer_close_known && witness.cold_repeat_exact && witness.cold_close_known &&
        sha256(body)==witness.sha;
}
struct Record {
    std::uint64_t generation{};
    std::size_t logical{};
    std::size_t manifest_extent{};
    std::size_t payload_extent{};
    Digest manifest_sha{};
    Digest payload_sha{};
    Digest previous_commit{};
    Digest previous_manifest{};
};
struct Commit {
    std::array<Byte,commit_bytes> body{};
    Digest sha{};
};
inline bool predecessors_valid(std::uint64_t generation,const Digest& previous_commit,
                                const Digest& previous_manifest){
    return chain_valid(generation,previous_manifest) &&
        (generation==1?zero(View(previous_commit)):!zero(View(previous_commit)));
}
inline Record decode(View body,const Digest& expected_commit){
    need(body.size()==commit_bytes && sha256(body)==expected_commit,"CG_COMMIT_EXPECTED");
    need(std::equal(commit_magic.begin(),commit_magic.end(),body.begin()) &&
        get(body,8,4)==1 && get(body,12,4)==commit_bytes &&
        zero(body.subspan(168,24)),"CG_COMMIT_HEADER");
    const auto number=get(body,16,8),logical=get(body,24,8);
    const auto manifest=get(body,32,4),payload=get(body,36,4);
    need(logical<=max_logical && manifest>=manifest_header && manifest<=max_manifest &&
        payload<=logical && manifest==manifest_header+entry_bytes*chunk_count(static_cast<std::size_t>(logical)),
        "CG_COMMIT_EXTENT");
    const Record r{number,static_cast<std::size_t>(logical),static_cast<std::size_t>(manifest),
        static_cast<std::size_t>(payload),digest_at(body,40),digest_at(body,72),
        digest_at(body,104),digest_at(body,136)};
    need(predecessors_valid(r.generation,r.previous_commit,r.previous_manifest),"CG_COMMIT_CHAIN");
    return r;
}
// Issue only a byte candidate, not an installed/current authority. The caller
// must persist this exact new record only AFTER both independently held bodies
// have reached the represented durable/close/cold precondition. Never overwrite.
inline Commit issue(const Generation& generation,std::uint64_t expected_number,
                    const Digest& previous_commit,const Digest& previous_manifest,
                    const Witness& manifest_witness,const Witness& payload_witness){
    need(predecessors_valid(expected_number,previous_commit,previous_manifest),"CG_COMMIT_CHAIN");
    const View manifest(generation.manifest),payload(generation.payload);
    need(exact_witness(manifest,manifest_witness) && exact_witness(payload,payload_witness) &&
        generation.manifest_sha==manifest_witness.sha,"CG_COMMIT_BODY_WITNESS");
    const auto reader=Reader::open(manifest,payload,expected_number,generation.manifest_sha,previous_manifest);
    Commit commit;
    Mut bytes(commit.body);
    std::copy(commit_magic.begin(),commit_magic.end(),bytes.begin());
    put(bytes,8,4,1);put(bytes,12,4,commit_bytes);
    put(bytes,16,8,expected_number);put(bytes,24,8,reader.size());
    put(bytes,32,4,manifest.size());put(bytes,36,4,payload.size());
    put_digest(bytes,40,manifest_witness.sha);put_digest(bytes,72,payload_witness.sha);
    put_digest(bytes,104,previous_commit);put_digest(bytes,136,previous_manifest);
    commit.sha=sha256(View(commit.body));
    const auto repeat=decode(View(commit.body),commit.sha);
    need(repeat.generation==expected_number && repeat.logical==reader.size() &&
        repeat.manifest_extent==manifest.size() && repeat.payload_extent==payload.size() &&
        repeat.manifest_sha==manifest_witness.sha && repeat.payload_sha==payload_witness.sha &&
        repeat.previous_commit==previous_commit && repeat.previous_manifest==previous_manifest,
        "CG_COMMIT_SELF_CHECK");
    return commit;
}
enum class Visibility : std::uint8_t { known_absent, present, unknown };
struct Slot {
    Visibility visibility{Visibility::unknown};
    std::optional<View> manifest{};
    std::optional<View> payload{};
    std::optional<View> commit{};
    std::optional<Witness> manifest_witness{};
    std::optional<Witness> payload_witness{};
    std::optional<Witness> commit_witness{};
};
inline Record verified_slot(const Slot& slot,std::uint64_t number,const Digest& expected_commit,
                            const Digest& previous_commit,const Digest& previous_manifest){
    need(slot.visibility==Visibility::present && slot.manifest && slot.payload && slot.commit &&
        slot.manifest_witness && slot.payload_witness && slot.commit_witness,"CG_RECOVERY_PRESENCE");
    need(exact_witness(*slot.commit,*slot.commit_witness) &&
        slot.commit_witness->sha==expected_commit,"CG_RECOVERY_COMMIT");
    const auto record=decode(*slot.commit,expected_commit);
    need(record.generation==number && record.previous_commit==previous_commit &&
        record.previous_manifest==previous_manifest,"CG_RECOVERY_CHAIN");
    need(slot.manifest->size()==record.manifest_extent && slot.payload->size()==record.payload_extent &&
        exact_witness(*slot.manifest,*slot.manifest_witness) &&
        exact_witness(*slot.payload,*slot.payload_witness) &&
        slot.manifest_witness->sha==record.manifest_sha && slot.payload_witness->sha==record.payload_sha,
        "CG_RECOVERY_BODIES");
    const auto reader=Reader::open(*slot.manifest,*slot.payload,number,record.manifest_sha,previous_manifest);
    need(reader.size()==record.logical && reader.generation()==number,"CG_RECOVERY_READ");
    return record;
}
enum class Decision : std::uint8_t { hold, prior, next };
struct Receipt {
    Decision decision{Decision::hold};
    std::uint64_t current{};
    Digest current_commit{};
    bool prior_readable{};
    bool no_delete{true};
};
// Fixed two-generation private recovery controller. Both expected commit
// digests are independent caller authority, not supplied by an untrusted slot.
// A fresh known-absent next commit selects the verified prior generation;
// any visible or uncertain malformed commit is a HOLD, not silent rollback.
inline Receipt recover_pair(const Slot& prior,const Slot& next,const Digest& expected_prior,
                            const Digest& expected_next){
    Receipt result;
    Record old{};
    try{old=verified_slot(prior,1,expected_prior,Digest{},Digest{});}
    catch(const std::invalid_argument&){return result;}
    result.prior_readable=true;
    if(next.visibility==Visibility::unknown)return result;
    if(next.visibility==Visibility::known_absent){
        if(next.commit || next.commit_witness ||
            (next.manifest_witness && !next.manifest) || (next.payload_witness && !next.payload))
            return result;
        result.decision=Decision::prior;
        result.current=1;
        result.current_commit=expected_prior;
        return result;
    }
    try{
        const auto candidate=verified_slot(next,2,expected_next,expected_prior,old.manifest_sha);
        need(candidate.generation==2,"CG_RECOVERY_NEXT");
    }catch(const std::invalid_argument&){return result;}
    result.decision=Decision::next;
    result.current=2;
    result.current_commit=expected_next;
    return result;
}
} // namespace flitzfs::clean_generation::recovery
