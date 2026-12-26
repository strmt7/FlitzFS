#pragma once
// Private H10 C4d repeated durability authority model. Copyrightable newly
// authored original expression owned by Efstratios Mitridis is designated
// under LICENSES/Flitz-Noncommercial-1.0.txt. Existing and derived material,
// interfaces, algorithms, dependencies and historical grants retain their
// applicable terms. No commercial, distribution or combined-work claim.
//
// Pure candidate bytes and state transitions only: no user path, Win32
// process, provider, device, file, credential, protection or native mount.
// The existing C4 receipt codec remains unchanged. A future native owner
// must independently establish the external authority, user-bound protected
// plaintext, exact held identities, actual write/flush/readback/close and
// prior retirement/cold evidence. No authentication or coherent rollback
// prevention follows from this plaintext or from matching two copies.

#include "h10_c4_durable_receipt.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace flitzfs::detail::c4d {
using c4::Byte;
using c4::Id;
using c4::Digest;
using c4::Identity;
using c4::Anchor;
using c4::Seal;
using c4::RecordBytes;
using JournalPair=std::array<RecordBytes,2>;
constexpr std::size_t capsule_header_bytes=4096,capsule_bytes=8192;
using Plaintext=std::array<Byte,capsule_bytes>;
using WitnessPair=std::array<Plaintext,2>;
constexpr std::array<Byte,8> magic{'F','L','T','Z','C','4','D','1'};
static_assert(capsule_header_bytes==sizeof(RecordBytes)&&capsule_bytes==2*sizeof(RecordBytes));

// This value is an expected immutable external authority, not a discovery
// result. The native caller must obtain it independently of either pair.
// owner_scope is an exact nonzero user-context identity digest, not a key
// or a credential. It does not by itself identify or authenticate a caller.
struct WitnessAuthority {
  Anchor carrier{};
  Id authority{};
  Digest owner_scope{};
  Identity directory{},slot0{},slot1{};
  std::uint64_t directory_created=0,slot0_created=0,slot1_created=0,carrier_parent_created=0;
  bool operator==(const WitnessAuthority&)const noexcept=default;
};
constexpr bool authority_admitted(const WitnessAuthority& expected)noexcept {
  if(!c4::anchor_admitted(expected.carrier)||!c4::nonzero(expected.authority)||
     expected.authority==expected.carrier.journal||!c4::nonzero(expected.owner_scope)||
     !c4::positive_time(expected.directory_created)||!c4::positive_time(expected.slot0_created)||
     !c4::positive_time(expected.slot1_created)||!c4::positive_time(expected.carrier_parent_created))return false;
  const std::array external{expected.directory,expected.slot0,expected.slot1};
  const auto& a=expected.carrier;
  const std::array carrier{a.directory,a.slot0,a.slot1,a.carrier,a.parent};
  for(std::size_t i=0;i<external.size();++i){
    if(!external[i].volume||!c4::nonzero(external[i].file)||
       external[i].volume!=external[0].volume)return false;
    for(std::size_t j=0;j<i;++j)if(external[i]==external[j])return false;
    for(const auto& id:carrier)if(external[i]==id)return false;
  }
  return true;
}

// The canonical two-page PLAINTEXT is to-be-protected by a different native
// owner. Header 0..191 is fixed; 192..4095 are zero; 4096..8191 are exactly
// one complete canonical C4 journal slot. There is intentionally no new
// home-grown authentication scheme, no secret, padding/ABI copy or key here.
// The caller must enforce exact same-user authenticated unprotect and file
// custody before passing plaintext. A successful decode alone is not trust.
inline std::optional<RecordBytes> expected_header(const WitnessAuthority& expected,
    std::uint32_t slot)noexcept{
  if(slot>1||!authority_admitted(expected))return {};
  RecordBytes header{};
  using namespace c4::wire;
  put<0>(header,magic);
  le<8,4>(header,1);le<12,4>(header,capsule_bytes);le<16,4>(header,slot);
  put<24>(header,expected.authority);put<40>(header,expected.owner_scope);
  id<72>(header,expected.directory);id<96>(header,expected.slot0);id<120>(header,expected.slot1);
  le<144,8>(header,expected.directory_created);
  le<152,8>(header,expected.slot0_created);le<160,8>(header,expected.slot1_created);
  put<168>(header,expected.carrier.journal);le<184,8>(header,expected.carrier_parent_created);
  return header;
}
inline std::optional<Plaintext> encode_plaintext(const WitnessAuthority& expected,
    std::uint32_t slot,const RecordBytes& record)noexcept{
  const auto header=expected_header(expected,slot);
  const auto decoded=header?c4::decode(record):std::nullopt;
  if(!header||!decoded||decoded->slot!=slot||decoded->anchor!=expected.carrier)return {};
  Plaintext result{};
  std::copy(header->begin(),header->end(),result.begin());
  std::copy(record.begin(),record.end(),result.begin()+capsule_header_bytes);
  return result;
}
inline std::optional<RecordBytes> decode_plaintext(const WitnessAuthority& expected,
    std::uint32_t slot,const Plaintext& plaintext)noexcept{
  const auto header=expected_header(expected,slot);
  if(!header||!std::equal(header->begin(),header->end(),plaintext.begin()))return {};
  RecordBytes record{};
  std::copy_n(plaintext.begin()+capsule_header_bytes,record.size(),record.begin());
  const auto decoded=c4::decode(record);
  if(!decoded||decoded->slot!=slot||decoded->anchor!=expected.carrier)return {};
  return record;
}
inline std::optional<WitnessPair> encode_witness(const WitnessAuthority& expected,
    const JournalPair& records)noexcept{
  const auto pair=c4::evaluate(records[0],records[1],expected.carrier);
  if(!pair.latest()||pair.state()==c4::PairState::refused)return {};
  const auto first=encode_plaintext(expected,0,records[0]);
  const auto second=encode_plaintext(expected,1,records[1]);
  if(!first||!second)return {};
  return WitnessPair{*first,*second};
}
inline std::optional<JournalPair> decode_witness(const WitnessAuthority& expected,
    const WitnessPair& witness)noexcept{
  const auto first=decode_plaintext(expected,0,witness[0]);
  const auto second=decode_plaintext(expected,1,witness[1]);
  if(!first||!second)return {};
  const auto pair=c4::evaluate(*first,*second,expected.carrier);
  if(!pair.latest()||pair.state()==c4::PairState::refused)return {};
  return JournalPair{*first,*second};
}

enum class Disposition { refused,clean_candidate,recovery_only,mismatch_review };
struct Inspection {
  Disposition disposition=Disposition::refused;
  std::uint64_t exact_generation=0;
  Digest exact_latest_link{};
  bool operator==(const Inspection&)const noexcept=default;
};
// A fresh process never gets writable authority from a recovered INTENT,
// from just one good pair, or from the higher of two different generations.
// Even a matching CLEAN is a candidate only, not a native lease or a
// statement about prior process retirement, actual bytes or anti-rollback.
inline Inspection inspect(const WitnessAuthority& expected,const WitnessPair& witness,
    const JournalPair& journal)noexcept{
  const auto external=decode_witness(expected,witness);
  const auto actual=c4::evaluate(journal[0],journal[1],expected.carrier);
  if(!external||!actual.latest()||actual.state()==c4::PairState::refused)return {};
  if(*external!=journal)return {Disposition::mismatch_review,0,{}};
  const auto state=actual.state()==c4::PairState::clean_candidate?
      Disposition::clean_candidate:Disposition::recovery_only;
  return {state,actual.latest()->journal_generation,actual.latest_link()};
}

// These are explicitly modeled observations for deterministic tests only.
// Future native code must not fabricate these from disk flags, a PID,
// elapsed time, boolean RPC output, unkeyed integrity or this pure model.
enum class AdmissionObservation { missing, prior_retirement_only, cold_only,
    exact_held_clean_prior_retirement_and_cold };
enum class PublicationObservation { unknown, written_only, written_flushed,
    written_flushed_repeated_same_held };
enum class RetirementObservation { unknown, worker_only, native_provider_only,
    cold_unverified, complete_worker_provider_backing_cold_and_own_root_absence };
enum class CloseObservation { unknown, known_all_owned };
enum class ModelState { unknown, fresh, external_intent, shared_intent, backing_issued,
    retirement_checked, journal_clean, journal_closed, external_clean, retired_closed };

// Exactly one synthetic write-admission lifecycle. The two independent
// pairs must be held throughout this model's logical transaction. External
// INTENT -> journal INTENT -> one backing issuance. Known full retirement
// -> journal CLEAN -> known journal close -> external CLEAN -> known
// external close. Lost or uncertain acknowledgement is sticky UNKNOWN,
// even when the observed disk bytes coincidentally look complete.
//
// Native external bytes will be opaque protected blobs of a separately
// bounded extent, not the 8192-byte plaintext extent. This model does not
// assert that a record write is atomic, or that flushing means physical
// power-loss safety, or that a recovered active pair can be resumed.
class LiveWitnessModel final {
 public:
  LiveWitnessModel(const WitnessAuthority& expected,const WitnessPair& external,
      const JournalPair& journal,Byte root,const Id& attempt,AdmissionObservation observed)noexcept:
      expected_(expected),prior_external_(external),prior_journal_(journal),root_(root),attempt_(attempt){
    if(observed!=AdmissionObservation::exact_held_clean_prior_retirement_and_cold||
       inspect(expected_,prior_external_,prior_journal_).disposition!=Disposition::clean_candidate)return;
    const auto prior=c4::evaluate(prior_journal_[0],prior_journal_[1],expected_.carrier);
    const auto intent=c4::proposed_intent(prior,root_,attempt_);
    const auto bytes=intent?c4::encode(*intent):std::nullopt;
    if(!bytes)return;
    active_journal_={*bytes,prior_journal_[1]};
    const auto external_intent=encode_witness(expected_,active_journal_);
    if(!external_intent||(*external_intent)[1]!=prior_external_[1])return;
    active_external_=*external_intent;
    if(inspect(expected_,active_external_,active_journal_).disposition!=Disposition::recovery_only)return;
    state_=ModelState::fresh;
  }
  LiveWitnessModel(const LiveWitnessModel&)=delete;
  LiveWitnessModel& operator=(const LiveWitnessModel&)=delete;
  LiveWitnessModel(LiveWitnessModel&&)=delete;
  LiveWitnessModel& operator=(LiveWitnessModel&&)=delete;
  ModelState state()const noexcept{return state_;}
  // Exact prospective bytes only; their production is not an I/O receipt.
  const WitnessPair* proposed_external_intent()const noexcept{
    return state_==ModelState::fresh?&active_external_:nullptr;
  }
  const JournalPair* proposed_journal_intent()const noexcept{
    return state_==ModelState::external_intent?&active_journal_:nullptr;
  }
  const JournalPair* proposed_journal_clean()const noexcept{
    return state_==ModelState::retirement_checked?&clean_journal_:nullptr;
  }
  const WitnessPair* proposed_external_clean()const noexcept{
    return state_==ModelState::journal_closed?&clean_external_:nullptr;
  }
  bool acknowledge_external_intent(PublicationObservation observed,const WitnessPair& external,
      const JournalPair& journal)noexcept{
    if(state_!=ModelState::fresh||!published(observed)||external!=active_external_||
       journal!=prior_journal_)return fail();
    state_=ModelState::external_intent;return true;
  }
  bool acknowledge_journal_intent(PublicationObservation observed,const WitnessPair& external,
      const JournalPair& journal)noexcept{
    if(state_!=ModelState::external_intent||!published(observed)||
       !active(external,journal))return fail();
    state_=ModelState::shared_intent;return true;
  }
  bool issue_backing_once(const WitnessPair& external,const JournalPair& journal)noexcept{
    if(state_!=ModelState::shared_intent||!active(external,journal))return fail();
    state_=ModelState::backing_issued;return true;
  }
  bool observe_retirement(RetirementObservation observed,Byte root,const Id& attempt,
      const Seal& retired,const WitnessPair& external,const JournalPair& journal)noexcept{
    if(state_!=ModelState::backing_issued||
       observed!=RetirementObservation::complete_worker_provider_backing_cold_and_own_root_absence||
       root!=root_||attempt!=attempt_||!active(external,journal))return fail();
    const auto live=c4::evaluate(active_journal_[0],active_journal_[1],expected_.carrier);
    if(!live.latest()||live.latest()->root!=root_||live.latest()->attempt!=attempt_)return fail();
    const auto clean=c4::proposed_clean(live,retired);
    const auto bytes=clean?c4::encode(*clean):std::nullopt;
    if(!bytes)return fail();
    clean_journal_={active_journal_[0],*bytes};
    const auto witness=encode_witness(expected_,clean_journal_);
    if(!witness||(*witness)[0]!=active_external_[0])return fail();
    clean_external_=*witness;
    if(inspect(expected_,clean_external_,clean_journal_).disposition!=Disposition::clean_candidate)return fail();
    state_=ModelState::retirement_checked;return true;
  }
  bool acknowledge_journal_clean(PublicationObservation observed,const WitnessPair& external,
      const JournalPair& journal)noexcept{
    if(state_!=ModelState::retirement_checked||!published(observed)||external!=active_external_||
       journal!=clean_journal_)return fail();
    state_=ModelState::journal_clean;return true;
  }
  bool acknowledge_journal_close(CloseObservation observed)noexcept{
    if(state_!=ModelState::journal_clean||observed!=CloseObservation::known_all_owned)return fail();
    state_=ModelState::journal_closed;return true;
  }
  // The actual journal is already known closed; do not fictitiously perform
  // a held-object repeat after close. The next fresh process independently
  // reopens and compares both exact pairs and backing content again.
  bool acknowledge_external_clean(PublicationObservation observed,const WitnessPair& external)noexcept{
    if(state_!=ModelState::journal_closed||!published(observed)||external!=clean_external_)return fail();
    state_=ModelState::external_clean;return true;
  }
  bool acknowledge_external_close(CloseObservation observed)noexcept{
    if(state_!=ModelState::external_clean||observed!=CloseObservation::known_all_owned)return fail();
    state_=ModelState::retired_closed;return true;
  }
  void uncertain()noexcept{state_=ModelState::unknown;}
 private:
  static constexpr bool published(PublicationObservation p)noexcept{
    return p==PublicationObservation::written_flushed_repeated_same_held;
  }
  bool active(const WitnessPair& external,const JournalPair& journal)const noexcept{
    return external==active_external_&&journal==active_journal_&&
        inspect(expected_,external,journal).disposition==Disposition::recovery_only;
  }
  bool fail()noexcept{uncertain();return false;}
  const WitnessAuthority expected_;
  const WitnessPair prior_external_;
  const JournalPair prior_journal_;
  const Byte root_;
  const Id attempt_;
  ModelState state_=ModelState::unknown;
  WitnessPair active_external_{},clean_external_{};
  JournalPair active_journal_{},clean_journal_{};
};
} // namespace flitzfs::detail::c4d
