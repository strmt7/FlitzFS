// Private H10 C4d repeated durability model controls. Original owned
// expression only under the existing Flitz-NC notice; existing C4 receipt
// material and historical rights remain applicable. No actual file, native
// protection, device, process, provider, mount, or power-loss operation.
#include "h10_c4d_witness_model.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string_view>
#include <type_traits>

namespace c=flitzfs::detail::c4;
namespace d=flitzfs::detail::c4d;
namespace {
[[noreturn]] void fail(const char* role){
  std::fprintf(stderr,"C4d HOLD %s\n",role);std::exit(1);
}
void required(bool condition,const char* role){if(!condition)fail(role);}
template<std::size_t N> std::array<c::Byte,N> pattern(unsigned first){
  std::array<c::Byte,N> result{};
  for(std::size_t i=0;i<N;++i)result[i]=static_cast<c::Byte>((first+i)&255U);
  return result;
}
c::Digest digest_text(std::string_view text){
  required(text.size()==64,"digest extent");c::Digest result{};
  const auto nibble=[](char code)->unsigned{
    if(code>='0'&&code<='9')return static_cast<unsigned>(code-'0');
    if(code>='a'&&code<='f')return static_cast<unsigned>(code-'a'+10);
    fail("digest digit");
  };
  for(std::size_t i=0;i<result.size();++i)
    result[i]=static_cast<c::Byte>((nibble(text[i*2])<<4)|nibble(text[i*2+1]));
  return result;
}
d::WitnessAuthority synthetic_authority(){
  d::WitnessAuthority a{};
  a.carrier.journal=pattern<16>(17);
  a.carrier.directory={7,pattern<16>(33)};a.carrier.slot0={7,pattern<16>(49)};
  a.carrier.slot1={7,pattern<16>(65)};a.carrier.carrier={7,pattern<16>(81)};
  a.carrier.parent={7,pattern<16>(97)};
  a.carrier.directory_created=1011;a.carrier.slot0_created=1012;
  a.carrier.slot1_created=1013;a.carrier.carrier_created=1014;
  a.authority=pattern<16>(161);a.owner_scope=pattern<32>(177);
  a.directory={11,pattern<16>(113)};a.slot0={11,pattern<16>(129)};a.slot1={11,pattern<16>(145)};
  a.directory_created=2011;a.slot0_created=2012;a.slot1_created=2013;a.carrier_parent_created=1015;
  return a;
}
c::Seal synthetic_seal(std::uint64_t total_writes,unsigned content,unsigned observation){
  c::Seal s{};s.written=500+content;s.changed=600+content;
  s.extent=131075+65536ULL*content;s.attributes=128;s.event_closes=2;
  s.parent_closed=s.backing_closed=s.flush_persists=true;
  s.capacity=16ULL*1024*1024;s.maximum_extent=64ULL*1024*1024;s.allocation_unit=4096;
  s.logical_sector=512;s.atomicity=s.performance=s.effective_atomicity=4096;s.alignment_flags=3;
  s.profile_failure_unit=s.contract_failure_unit=4096;s.image=pattern<16>(211);s.inode=31;
  s.sequence=9+total_writes;s.generation=23+2*total_writes;s.data_bytes=8ULL*1024*1024;
  s.footer=pattern<512>(239);s.raw=pattern<32>(13+content);s.logical=pattern<32>(51+content);
  s.read_calls=100+observation;s.read_bytes=s.extent+65536+observation;
  s.raw_pieces=c::pieces(s.extent,c::raw_piece);s.logical_pieces=9;
  return s;
}
c::RecordBytes record_bytes(const c::Record& value){
  const auto result=c::encode(value);required(result.has_value(),"record encode");return *result;
}
c::Record record_value(const c::RecordBytes& bytes){
  const auto result=c::decode(bytes);required(result.has_value(),"record decode");return *result;
}
d::WitnessPair witness_bytes(const d::WitnessAuthority& a,const d::JournalPair& j){
  const auto result=d::encode_witness(a,j);required(result.has_value(),"witness encode");return *result;
}
d::Plaintext plaintext_bytes(const d::WitnessAuthority& a,std::uint32_t slot,const c::RecordBytes& record){
  const auto result=d::encode_plaintext(a,slot,record);required(result.has_value(),"plaintext encode");return *result;
}

constexpr std::array<c::Byte,3> roots{'R','U','D'};
const std::array<c::Id,3> attempts{pattern<16>(7),pattern<16>(8),pattern<16>(9)};
struct Sequence {
  d::WitnessAuthority authority=synthetic_authority();
  std::array<c::RecordBytes,8> records{};
  std::array<c::Seal,4> seals{synthetic_seal(0,0,1),synthetic_seal(2,1,2),
      synthetic_seal(2,1,3),synthetic_seal(3,2,4)};
  Sequence(){
    required(d::authority_admitted(authority),"exact authority");
    c::Record first{};first.anchor=authority.carrier;records[0]=record_bytes(first);
    first.slot=1;first.phase=c::Phase::clean;first.journal_generation=1;
    first.previous=c::full_link(records[0]);first.seal=seals[0];records[1]=record_bytes(first);
    for(std::size_t i=0;i<roots.size();++i){
      const auto prior=c::evaluate(records[i*2],records[i*2+1],authority.carrier);
      required(prior.state()==c::PairState::clean_candidate,"prior clean");
      const auto intent=c::proposed_intent(prior,roots[i],attempts[i]);
      required(intent.has_value(),"next intent");records[i*2+2]=record_bytes(*intent);
      const auto active=c::evaluate(records[i*2+2],records[i*2+1],authority.carrier);
      required(active.state()==c::PairState::recovery_only,"active pair");
      const auto clean=c::proposed_clean(active,seals[i+1]);
      required(clean.has_value(),"next clean");records[i*2+3]=record_bytes(*clean);
    }
  }
  d::JournalPair prior(std::size_t cycle)const{return {records[cycle*2],records[cycle*2+1]};}
  d::JournalPair active(std::size_t cycle)const{return {records[cycle*2+2],records[cycle*2+1]};}
  d::JournalPair clean(std::size_t cycle)const{return {records[cycle*2+2],records[cycle*2+3]};}
};
struct Cycle {
  d::JournalPair prior,active,clean;
  d::WitnessPair prior_w,active_w,clean_w;
  c::Byte root=0;c::Id attempt{};c::Seal retired{};
};
Cycle cycle_at(const Sequence& sequence,std::size_t index){
  const auto prior=sequence.prior(index),active=sequence.active(index),clean=sequence.clean(index);
  return {prior,active,clean,witness_bytes(sequence.authority,prior),
      witness_bytes(sequence.authority,active),witness_bytes(sequence.authority,clean),
      roots[index],attempts[index],sequence.seals[index+1]};
}

void golden(const Sequence& q){
  // Independent fixed little-endian serializer and ordinary standard SHA-256
  // calculation predict these exact existing C4 record body and full links.
  constexpr std::array<std::string_view,8> body{
    "1462873211b082d28713c3719e20c85a9e5653a80a987f151236dc9eccac0e1e",
    "3ece7bb328ae41c2d446da97e0dd2c058a78eec72cb30cb0c3cd3db9daba6b19",
    "979ceb8fa96d59a7387a332a8a636fcd69d0b5376e867673a591135ecfdfe060",
    "b4e8551e60eeea4d8a2f6441d84f4b172fe448f5551db2609352eaa98f68d2ef",
    "1e6e03ca0a333f426c5f3c0e80eec5f80b2afc8f5d09490541ca3957816bad75",
    "27584ade0e583fff72400abe6a9ec2cee53e5cfcb4318dc833e5ad3c78b49a63",
    "50f7582bb065b969699d93031da3b9a939c270ed63d8c10342bacd31d8532a67",
    "c330309d4c6db46a1b3da3bc97c408d0e00f834a7b4787a4bf67700026a5f024"};
  constexpr std::array<std::string_view,8> link{
    "544194518e14026b5fdbc1752315c320b20e8ebb21ace1a565c4608c9850e805",
    "2f77ffacc7d432a57350d25e54042dfcc5dd1f29ef5ce985c7731b5b136d6d0b",
    "287581e689042365e0055d54f97d143b3e29f618c8499573af17c0fdd9ee2201",
    "57276bc112b5d092edfa2cc35fa6d8503beeb8fa3472e8903ab22d16fe86f081",
    "f8425f89a3a00d5c39212f266a4f9ba1891a7f6bd41b236ac73aff23eec50410",
    "4191918905ad99786d630c91e2bd21dc8ce3f49df6a4a271017e7861acaf3886",
    "774cd11e728a14a86f98aac20a1444fbe10917f694d50fe089a7edfe7f829281",
    "6dcb590d07881fee87861fcc1858f64641c085b27feec5ddc6a105ae24463603"};
  for(std::size_t i=0;i<q.records.size();++i){
    const auto& raw=q.records[i];const auto decoded=record_value(raw);
    required(decoded.anchor==q.authority.carrier&&decoded.journal_generation==i&&
       decoded.slot==i%2&&c::body_digest(raw)==digest_text(body[i])&&
       c::full_link(raw)==digest_text(link[i]),"fixed record vector");
    if(i)required(decoded.previous==digest_text(link[i-1]),"complete preceding link");
    const auto slot=static_cast<std::uint32_t>(i%2);
    // Construct the exact capsule independently field by field; this is
    // canonical PLAINTEXT, not an authenticated or protected object.
    d::Plaintext expected{};
    constexpr std::string_view signature="FLTZC4D1";
    for(std::size_t at=0;at<signature.size();++at)
      expected[at]=static_cast<c::Byte>(signature[at]);
    const auto little=[&](std::size_t at,std::size_t width,std::uint64_t value){
      for(std::size_t j=0;j<width;++j)expected[at+j]=static_cast<c::Byte>(value>>(j*8));
    };
    const auto put=[&](std::size_t at,const auto& bytes){
      for(std::size_t j=0;j<bytes.size();++j)expected[at+j]=bytes[j];
    };
    const auto identity=[&](std::size_t at,const c::Identity& id){
      little(at,8,id.volume);put(at+8,id.file);
    };
    little(8,4,1);little(12,4,8192);little(16,4,slot);
    put(24,q.authority.authority);put(40,q.authority.owner_scope);
    identity(72,q.authority.directory);identity(96,q.authority.slot0);identity(120,q.authority.slot1);
    little(144,8,2011);little(152,8,2012);little(160,8,2013);put(168,q.authority.carrier.journal);little(184,8,1015);
    put(4096,raw);
    const auto actual=plaintext_bytes(q.authority,slot,raw);
    required(actual==expected&&d::decode_plaintext(q.authority,slot,actual)==
       std::optional<c::RecordBytes>{raw},"exact capsule vector");
  }
  required(q.seals[0].sequence==9&&q.seals[1].sequence==11&&q.seals[2].sequence==11&&
      q.seals[3].sequence==12&&q.seals[0].generation==23&&q.seals[1].generation==27&&
      q.seals[2].generation==27&&q.seals[3].generation==29&&
      q.seals[1].raw==q.seals[2].raw&&q.seals[1].logical==q.seals[2].logical,
      "repeated sequence and zero-write geometry");
}

std::size_t every_capsule_byte(const Sequence& q){
  std::size_t count=0;
  auto clean=q.prior(0);
  for(std::uint32_t slot=0;slot<2;++slot){
    const auto original=plaintext_bytes(q.authority,slot,clean[slot]);
    for(std::size_t i=0;i<original.size();++i){
      auto bad=original;bad[i]^=c::Byte{1};
      required(!d::decode_plaintext(q.authority,slot,bad),"single capsule byte admitted");++count;
    }
  }
  required(count==16384,"every capsule byte count");return count;
}
std::size_t authority_controls(const Sequence& q){
  std::size_t count=0;const auto initial=q.prior(0);const auto witness=witness_bytes(q.authority,initial);
  const auto reject_invalid=[&](const d::WitnessAuthority& a){
    required(!d::authority_admitted(a)&&!d::encode_plaintext(a,0,initial[0])&&
      !d::decode_plaintext(a,0,witness[0])&&
      d::inspect(a,witness,initial).disposition==d::Disposition::refused,"invalid authority admitted");++count;
  };
  {auto a=q.authority;a.authority={};reject_invalid(a);}
  {auto a=q.authority;a.authority=a.carrier.journal;reject_invalid(a);}
  {auto a=q.authority;a.owner_scope={};reject_invalid(a);}
  {auto a=q.authority;a.directory_created=0;reject_invalid(a);}
  {auto a=q.authority;a.slot0_created=0;reject_invalid(a);}
  {auto a=q.authority;a.slot1_created=0;reject_invalid(a);}
  {auto a=q.authority;a.carrier_parent_created=0;reject_invalid(a);}
  {auto a=q.authority;a.carrier_parent_created=c::max_generation;reject_invalid(a);}
  constexpr std::array ids{&d::WitnessAuthority::directory,&d::WitnessAuthority::slot0,&d::WitnessAuthority::slot1};
  constexpr std::array births{&d::WitnessAuthority::directory_created,&d::WitnessAuthority::slot0_created,
       &d::WitnessAuthority::slot1_created};
  for(auto member:ids){
    {auto a=q.authority;(a.*member).volume=0;reject_invalid(a);}
    {auto a=q.authority;(a.*member).file={};reject_invalid(a);}
    {auto a=q.authority;(a.*member).volume=12;reject_invalid(a);}
  }
  for(auto member:births){auto a=q.authority;a.*member=c::max_generation;reject_invalid(a);}
  for(std::size_t i=0;i<ids.size();++i)
    for(std::size_t j=0;j<i;++j){
      auto a=q.authority;a.*ids[i]=a.*ids[j];reject_invalid(a);
    }
  auto same_volume=q.authority;
  for(auto member:ids)(same_volume.*member).volume=q.authority.carrier.carrier.volume;
  required(d::authority_admitted(same_volume),"separate same-volume objects allowed");
  const auto& ca=q.authority.carrier;
  const std::array carrier_ids{ca.directory,ca.slot0,ca.slot1,ca.carrier,ca.parent};
  for(auto member:ids)for(const auto& carrier:carrier_ids){
    auto a=same_volume;a.*member=carrier;reject_invalid(a);
  }
  {auto a=q.authority;a.carrier.parent=a.carrier.carrier;reject_invalid(a);}
  required(count==39,"invalid authority count");
  const auto reject_changed=[&](const d::WitnessAuthority& a){
    required(d::authority_admitted(a)&&!d::decode_plaintext(a,0,witness[0])&&
      !d::decode_witness(a,witness)&&
      d::inspect(a,witness,initial).disposition==d::Disposition::refused,"altered trusted context admitted");++count;
  };
  {auto a=q.authority;a.authority[15]^=1;reject_changed(a);}
  {auto a=q.authority;a.owner_scope[31]^=1;reject_changed(a);}
  for(auto member:ids){auto a=q.authority;(a.*member).file[15]^=1;reject_changed(a);}
  for(auto member:births){auto a=q.authority;++(a.*member);reject_changed(a);}
  {auto a=q.authority;a.carrier.parent.file[15]^=1;reject_changed(a);}
  {auto a=q.authority;a.carrier.journal[15]^=1;reject_changed(a);}
  {auto a=q.authority;++a.carrier_parent_created;reject_changed(a);}
  required(count==50,"altered authority count");return count;
}
std::size_t capsule_controls(const Sequence& q){
  std::size_t count=0;const auto initial=q.prior(0);const auto witness=witness_bytes(q.authority,initial);
  const auto reject=[&](bool refused){required(refused,"capsule typed refusal");++count;};
  for(std::uint32_t slot=0;slot<2;++slot){
    reject(!d::decode_plaintext(q.authority,slot,witness[1U-slot]));
    reject(!d::encode_plaintext(q.authority,slot,initial[1U-slot]));
  }
  reject(!d::decode_plaintext(q.authority,2,witness[0]));
  reject(!d::encode_plaintext(q.authority,2,initial[0]));
  {auto bad=witness;std::swap(bad[0],bad[1]);reject(!d::decode_witness(q.authority,bad));}
  for(std::size_t slot=0;slot<2;++slot){
    auto bad=witness;bad[slot][0]^=1;reject(d::inspect(q.authority,bad,initial).disposition==d::Disposition::refused);
    auto journal=initial;journal[slot][0]^=1;reject(d::inspect(q.authority,witness,journal).disposition==d::Disposition::refused);
  }
  {auto bad=witness;bad[0]=plaintext_bytes(q.authority,0,q.records[6]);
    reject(!d::decode_witness(q.authority,bad));}
  {auto altered=record_value(initial[0]);altered.anchor.parent.file[15]^=1;
    reject(!d::encode_plaintext(q.authority,0,record_bytes(altered)));}
  {auto bad=initial;bad[0]=q.records[6];reject(!d::encode_witness(q.authority,bad));}
  required(count==14,"capsule typed count");return count;
}

void exact_inspection(const d::Inspection& value,d::Disposition expected,
    std::uint64_t generation,const c::Digest& link){
  required(value.disposition==expected,"inspection disposition");
  if(expected==d::Disposition::clean_candidate||expected==d::Disposition::recovery_only)
    required(value.exact_generation==generation&&value.exact_latest_link==link&&c::nonzero(link),"exact link");
  else required(!value.exact_generation&&!c::nonzero(value.exact_latest_link),"no mismatch authority");
}
std::size_t cross_pairs(const Sequence& q){
  std::array<d::JournalPair,7> journal{};
  journal[0]=q.prior(0);
  for(std::size_t i=0;i<3;++i){journal[i*2+1]=q.active(i);journal[i*2+2]=q.clean(i);}
  std::array<d::WitnessPair,7> witness{};
  for(std::size_t i=0;i<journal.size();++i)witness[i]=witness_bytes(q.authority,journal[i]);
  std::size_t count=0,mismatched=0,clean=0,active=0;
  for(std::size_t i=0;i<witness.size();++i)for(std::size_t j=0;j<journal.size();++j){
    const auto observed=d::inspect(q.authority,witness[i],journal[j]);
    if(i!=j){exact_inspection(observed,d::Disposition::mismatch_review,0,{});++mismatched;}
    else{
      const auto expected=(i&1U)?d::Disposition::recovery_only:d::Disposition::clean_candidate;
      exact_inspection(observed,expected,i+1,c::full_link(q.records[i+1]));
      if(i&1U)++active;else ++clean;
    }
    ++count;
  }
  required(count==49&&mismatched==42&&clean==4&&active==3,"cross pair cardinality");
  // Coherent rollback of both independent files and the journal cannot be
  // detected by this pure protocol. It is still merely a CLEAN candidate.
  exact_inspection(d::inspect(q.authority,witness.front(),journal.front()),
      d::Disposition::clean_candidate,1,c::full_link(q.records[1]));
  return count;
}

constexpr auto known_admission=d::AdmissionObservation::exact_held_clean_prior_retirement_and_cold;
constexpr auto known_publish=d::PublicationObservation::written_flushed_repeated_same_held;
constexpr auto known_retirement=d::RetirementObservation::complete_worker_provider_backing_cold_and_own_root_absence;
constexpr auto known_close=d::CloseObservation::known_all_owned;
void advance_to(d::LiveWitnessModel& model,const Cycle& x,d::ModelState stage){
  using S=d::ModelState;
  required(model.state()==S::fresh,"fresh model");
  if(stage==S::fresh)return;
  required(model.proposed_external_intent()&&*model.proposed_external_intent()==x.active_w&&
      !model.proposed_journal_intent()&&!model.proposed_journal_clean()&&!model.proposed_external_clean()&&
      model.acknowledge_external_intent(known_publish,x.active_w,x.prior),"external intent");
  if(stage==S::external_intent)return;
  required(model.proposed_journal_intent()&&*model.proposed_journal_intent()==x.active&&
      !model.proposed_external_intent()&&!model.proposed_journal_clean()&&!model.proposed_external_clean()&&
      model.acknowledge_journal_intent(known_publish,x.active_w,x.active),"journal intent");
  if(stage==S::shared_intent)return;
  required(model.issue_backing_once(x.active_w,x.active),"sole backing");
  if(stage==S::backing_issued)return;
  required(model.observe_retirement(known_retirement,x.root,x.attempt,x.retired,x.active_w,x.active),
      "known retirement");
  if(stage==S::retirement_checked)return;
  required(model.proposed_journal_clean()&&*model.proposed_journal_clean()==x.clean&&
      !model.proposed_external_clean()&&model.acknowledge_journal_clean(known_publish,x.active_w,x.clean),
      "journal clean");
  if(stage==S::journal_clean)return;
  required(model.acknowledge_journal_close(known_close),"journal closed");
  if(stage==S::journal_closed)return;
  required(model.proposed_external_clean()&&*model.proposed_external_clean()==x.clean_w&&
      model.acknowledge_external_clean(known_publish,x.clean_w),"external clean");
  if(stage==S::external_clean)return;
  required(stage==S::retired_closed&&model.acknowledge_external_close(known_close),"external closed");
}
void no_successor(d::LiveWitnessModel& model,const Cycle& x){
  required(model.state()==d::ModelState::unknown&&!model.proposed_external_intent()&&
      !model.proposed_journal_intent()&&!model.proposed_journal_clean()&&!model.proposed_external_clean()&&
      !model.issue_backing_once(x.active_w,x.active)&&model.state()==d::ModelState::unknown,
      "unknown successor");
}
std::size_t lifecycle_controls(const Sequence& q){
  using S=d::ModelState;
  std::size_t count=0;
  for(std::size_t i=0;i<3;++i){
    const auto x=cycle_at(q,i);d::LiveWitnessModel model(q.authority,x.prior_w,x.prior,x.root,x.attempt,known_admission);
    advance_to(model,x,S::retired_closed);
    required(model.state()==S::retired_closed,"known repeated retirement");
  }
  const auto x=cycle_at(q,0);
  const auto reject_initial=[&](const d::WitnessPair& w,const d::JournalPair& j,c::Byte root,
      const c::Id& attempt,d::AdmissionObservation proof){
    d::LiveWitnessModel model(q.authority,w,j,root,attempt,proof);no_successor(model,x);++count;
  };
  for(const auto evidence:{d::AdmissionObservation::missing,d::AdmissionObservation::prior_retirement_only,
       d::AdmissionObservation::cold_only})reject_initial(x.prior_w,x.prior,x.root,x.attempt,evidence);
  for(c::Byte root:std::array<c::Byte,4>{0,'C','[','r'})reject_initial(x.prior_w,x.prior,root,x.attempt,known_admission);
  reject_initial(x.prior_w,x.prior,x.root,{},known_admission);
  reject_initial(x.clean_w,x.clean,'R',x.attempt,known_admission);
  reject_initial(x.active_w,x.active,x.root,x.attempt,known_admission);
  reject_initial(x.active_w,x.prior,x.root,x.attempt,known_admission);
  {auto bad=x.prior_w;bad[1][0]^=1;reject_initial(bad,x.prior,x.root,x.attempt,known_admission);}
  // Saturated but canonical linked pair: no new INTENT or uint64 wrap.
  c::Record last{};last.slot=0;last.phase=c::Phase::intent;last.journal_generation=c::max_generation-1;
  last.anchor=q.authority.carrier;last.previous=pattern<32>(143);last.seal=q.seals[0];
  last.root='R';last.attempt=pattern<16>(192);
  const auto high_intent=record_bytes(last);
  last.slot=1;last.phase=c::Phase::clean;last.journal_generation=c::max_generation;
  last.previous=c::full_link(high_intent);last.root=0;last.attempt={};
  const d::JournalPair saturated{high_intent,record_bytes(last)};
  const auto saturated_w=witness_bytes(q.authority,saturated);
  exact_inspection(d::inspect(q.authority,saturated_w,saturated),d::Disposition::clean_candidate,
      c::max_generation,c::full_link(saturated[1]));
  reject_initial(saturated_w,saturated,'U',x.attempt,known_admission);
  required(count==13,"admission refusal count");

  const auto reject_at=[&](S stage,auto deny){
    d::LiveWitnessModel model(q.authority,x.prior_w,x.prior,x.root,x.attempt,known_admission);
    advance_to(model,x,stage);required(!deny(model),"modeled false accepted");
    no_successor(model,x);++count;
  };
  for(const auto proof:{d::PublicationObservation::unknown,d::PublicationObservation::written_only,
        d::PublicationObservation::written_flushed}){
    reject_at(S::fresh,[&](auto& m){return m.acknowledge_external_intent(proof,x.active_w,x.prior);});
    reject_at(S::external_intent,[&](auto& m){return m.acknowledge_journal_intent(proof,x.active_w,x.active);});
    reject_at(S::retirement_checked,[&](auto& m){return m.acknowledge_journal_clean(proof,x.active_w,x.clean);});
    reject_at(S::journal_closed,[&](auto& m){return m.acknowledge_external_clean(proof,x.clean_w);});
  }
  reject_at(S::fresh,[&](auto& m){return m.acknowledge_external_intent(known_publish,x.prior_w,x.prior);});
  reject_at(S::fresh,[&](auto& m){return m.acknowledge_external_intent(known_publish,x.active_w,x.active);});
  reject_at(S::external_intent,[&](auto& m){return m.acknowledge_journal_intent(known_publish,x.prior_w,x.active);});
  reject_at(S::external_intent,[&](auto& m){return m.acknowledge_journal_intent(known_publish,x.active_w,x.prior);});
  reject_at(S::shared_intent,[&](auto& m){return m.issue_backing_once(x.prior_w,x.active);});
  reject_at(S::shared_intent,[&](auto& m){return m.issue_backing_once(x.active_w,x.prior);});
  reject_at(S::backing_issued,[&](auto& m){return m.observe_retirement(known_retirement,'U',x.attempt,x.retired,x.active_w,x.active);});
  reject_at(S::backing_issued,[&](auto& m){return m.observe_retirement(known_retirement,x.root,attempts[1],x.retired,x.active_w,x.active);});
  for(const auto proof:{d::RetirementObservation::unknown,d::RetirementObservation::worker_only,
      d::RetirementObservation::native_provider_only,d::RetirementObservation::cold_unverified})
    reject_at(S::backing_issued,[&](auto& m){return m.observe_retirement(proof,x.root,x.attempt,x.retired,x.active_w,x.active);});
  reject_at(S::backing_issued,[&](auto& m){return m.observe_retirement(known_retirement,x.root,x.attempt,x.retired,x.prior_w,x.active);});
  reject_at(S::backing_issued,[&](auto& m){return m.observe_retirement(known_retirement,x.root,x.attempt,x.retired,x.active_w,x.prior);});
  std::array<c::Seal,4> bad_seals{x.retired,x.retired,q.seals[0],x.retired};
  ++bad_seals[0].generation;bad_seals[1].footer[0]^=1;bad_seals[2].raw[0]^=1;
  bad_seals[3].sequence=q.seals[0].sequence+8193;bad_seals[3].generation=q.seals[0].generation+2*8193;
  for(const auto& bad:bad_seals)
    reject_at(S::backing_issued,[&](auto& m){return m.observe_retirement(known_retirement,x.root,x.attempt,bad,x.active_w,x.active);});
  reject_at(S::retirement_checked,[&](auto& m){return m.acknowledge_journal_clean(known_publish,x.clean_w,x.clean);});
  reject_at(S::retirement_checked,[&](auto& m){return m.acknowledge_journal_clean(known_publish,x.active_w,x.active);});
  reject_at(S::journal_clean,[&](auto& m){return m.acknowledge_journal_close(d::CloseObservation::unknown);});
  reject_at(S::journal_closed,[&](auto& m){return m.acknowledge_external_clean(known_publish,x.active_w);});
  reject_at(S::external_clean,[&](auto& m){return m.acknowledge_external_close(d::CloseObservation::unknown);});
  required(count==48,"publication and retirement refusals");
  reject_at(S::fresh,[&](auto& m){return m.acknowledge_journal_intent(known_publish,x.active_w,x.active);});
  reject_at(S::external_intent,[&](auto& m){return m.issue_backing_once(x.active_w,x.active);});
  reject_at(S::shared_intent,[&](auto& m){return m.observe_retirement(known_retirement,x.root,x.attempt,x.retired,x.active_w,x.active);});
  reject_at(S::backing_issued,[&](auto& m){return m.acknowledge_journal_clean(known_publish,x.active_w,x.clean);});
  reject_at(S::retirement_checked,[&](auto& m){return m.acknowledge_journal_close(known_close);});
  reject_at(S::journal_clean,[&](auto& m){return m.acknowledge_external_clean(known_publish,x.clean_w);});
  reject_at(S::journal_closed,[&](auto& m){return m.acknowledge_external_close(known_close);});
  reject_at(S::backing_issued,[&](auto& m){return m.issue_backing_once(x.active_w,x.active);});
  reject_at(S::external_intent,[&](auto& m){return m.acknowledge_external_intent(known_publish,x.active_w,x.prior);});
  reject_at(S::retired_closed,[&](auto& m){return m.acknowledge_external_close(known_close);});
  required(count==58,"ordering and replay refusal count");
  for(const auto stage:{S::fresh,S::external_intent,S::shared_intent,S::backing_issued,
       S::retirement_checked,S::journal_clean,S::journal_closed,S::external_clean,S::retired_closed}){
    d::LiveWitnessModel model(q.authority,x.prior_w,x.prior,x.root,x.attempt,known_admission);
    advance_to(model,x,stage);model.uncertain();no_successor(model,x);++count;
  }
  required(count==67,"sticky unknown count");return count;
}

struct Counts {std::uint64_t total=0,clean=0,active=0,mismatch=0,refused=0,inspections=0;};
void tally(Counts& count,d::Disposition value){
  ++count.total;
  switch(value){
    case d::Disposition::clean_candidate:++count.clean;break;
    case d::Disposition::recovery_only:++count.active;break;
    case d::Disposition::mismatch_review:++count.mismatch;break;
    case d::Disposition::refused:++count.refused;break;
  }
}
template<std::size_t N,class Observe> void cuts(Counts& count,const std::array<c::Byte,N>& old,
    const std::array<c::Byte,N>& next,d::Disposition before,d::Disposition after,
    std::uint64_t before_generation,const c::Digest& before_link,std::uint64_t after_generation,
    const c::Digest& after_link,Observe observe){
  std::size_t different=0;
  for(std::size_t i=0;i<N;++i)if(old[i]!=next[i])++different;
  required(different>0,"cut replacement distinct");
  for(const bool suffix:{false,true}){
    auto current=old;std::size_t changed=0;
    auto observed=observe(current);++count.inspections;
    for(std::size_t step=0;step<=N;++step){
      // Every prefix and suffix extent is modeled. Only actually different
      // bytes change the candidate; identical consecutive byte arrays reuse
      // the same deterministic pure inspection, not a physical operation.
      if(step){
        const auto at=suffix?N-step:step-1;
        if(current[at]!=next[at]){
          current[at]=next[at];++changed;observed=observe(current);++count.inspections;
        }
      }
      if(!changed)exact_inspection(observed,before,before_generation,before_link);
      else if(changed==different)exact_inspection(observed,after,after_generation,after_link);
      else exact_inspection(observed,d::Disposition::refused,0,{});
      tally(count,observed.disposition);
    }
    required(current==next&&changed==different,"cut endpoint");
  }
}
Counts interruption_controls(const Sequence& q){
  Counts total{};using D=d::Disposition;
  for(std::size_t i=0;i<3;++i){
    const auto x=cycle_at(q,i);
    const auto old_generation=static_cast<std::uint64_t>(2*i+1);
    const auto old_link=c::full_link(x.prior[1]),intent_link=c::full_link(x.active[0]),
        clean_link=c::full_link(x.clean[1]);
    cuts(total,x.prior_w[0],x.active_w[0],D::clean_candidate,D::mismatch_review,
        old_generation,old_link,0,{},[&](const d::Plaintext& record){
          auto w=x.prior_w;w[0]=record;return d::inspect(q.authority,w,x.prior);
        });
    cuts(total,x.prior[0],x.active[0],D::mismatch_review,D::recovery_only,
        0,{},old_generation+1,intent_link,[&](const c::RecordBytes& record){
          auto j=x.prior;j[0]=record;return d::inspect(q.authority,x.active_w,j);
        });
    cuts(total,x.active[1],x.clean[1],D::recovery_only,D::mismatch_review,
        old_generation+1,intent_link,0,{},[&](const c::RecordBytes& record){
          auto j=x.active;j[1]=record;return d::inspect(q.authority,x.active_w,j);
        });
    cuts(total,x.active_w[1],x.clean_w[1],D::mismatch_review,D::clean_candidate,
        0,{},old_generation+2,clean_link,[&](const d::Plaintext& record){
          auto w=x.active_w;w[1]=record;return d::inspect(q.authority,w,x.clean);
        });
  }
  required(total.total==147480&&total.clean==24728&&total.active==152&&
      total.mismatch==24880&&total.refused==97720&&total.inspections==5164,
      "independent all-cut census");
  return total;
}
} // namespace

int main(){
  static_assert(!std::is_copy_constructible_v<d::LiveWitnessModel> &&
                !std::is_move_constructible_v<d::LiveWitnessModel>);
  const Sequence fixture;
  golden(fixture);
  const auto bytes=every_capsule_byte(fixture);
  const auto authority=authority_controls(fixture);
  const auto capsule=capsule_controls(fixture);
  const auto cross=cross_pairs(fixture);
  const auto lifecycle=lifecycle_controls(fixture);
  const auto cuts=interruption_controls(fixture);
  required(bytes==16384&&authority==50&&capsule==14&&cross==49&&lifecycle==67&&
      cuts.total==147480,"final exact counts");
  std::printf("FLITZ_H10_C4D_WITNESS_PURE state=PASS fixed_vectors=8 cycles=3 zero_write_cycles=1 "
      "clean_generations=4 matched_active=3 cross_pairs=49 mismatch_pairs=42 capsule_byte_refusals=16384 "
      "authority_refusals=50 capsule_typed_refusals=14 lifecycle_refusals=67 cut_models=147480 "
      "clean_candidates=24728 recovery_only=152 mismatch_review=24880 refused=97720 "
      "distinct_cut_inspections=5164 provider=NO mount=NO native_auth=NO physical=UNASSESSED coherent_rollback=UNASSESSED\n");
  return 0;
}
