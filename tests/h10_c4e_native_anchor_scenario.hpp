#pragma once
// Private H10 C4e nonprovider hosted independent anchor scenarios. Only
// newly authored copyrightable original expression owned by Efstratios
// Mitridis is designated under the existing Flitz-NC notice. Earlier C4/
// C4d fixture material, maintained interfaces, dependencies and historical
// grants retain independently applicable terms.
//
// The only carrier here is a new EMPTY dummy metadata object. Existing C4
// seal values are authored fixtures, NOT real native creator/cold evidence.
// No provider, mount, writable admission, owner data or physical durability.
#include "h10_c4e_native_anchor.hpp"
#include "h10_c4d_native_witness_scenario.hpp"

namespace flitzfs::detail::h10_c4e {
enum class Kind:std::uint32_t { clean=1,wrong_holder=2,wrong_carrier=3,wrong_owner=4,wrong_acl=5 };
constexpr bool kind_valid(Kind kind)noexcept{
  return kind==Kind::clean||kind==Kind::wrong_holder||kind==Kind::wrong_carrier||
      kind==Kind::wrong_owner||kind==Kind::wrong_acl;
}
enum class Observed:std::uint32_t { none=0,clean_candidate=1,holder_refused=2,carrier_refused=3,
    owner_refused=4,acl_refused=5 };
constexpr Observed expected_observation(Kind kind)noexcept{
  return kind_valid(kind)?static_cast<Observed>(static_cast<std::uint32_t>(kind)):Observed::none;
}
constexpr std::array<std::wstring_view,2> journal_slots{L"model0.receipt",L"model1.receipt"};
constexpr std::array<std::wstring_view,2> witness_slots{L"protected0.slot",L"protected1.slot"};
struct Paths {
  fs::path stage,carrier_parent,journal,witness,anchor_parent,carrier,anchor,wrong_carrier;
  std::array<fs::path,2> journals,witnesses;
  std::array<fs::path,4> selected()const{return {carrier,journal,witness,anchor};}
};
inline std::optional<Paths> paths_for(const fs::path& root,const w::Attempt& scenario){
  if(!w::nonzero(scenario)||!selected_path(root))return {};
  Paths p{};p.stage=root/(L"flitz-h10-c4e-"+a::hex_attempt(scenario));
  p.carrier_parent=p.stage/L"carrier-side";p.journal=p.carrier_parent/L"model-journal";
  p.witness=p.stage/L"external-witness";p.anchor_parent=p.stage/L"independent-anchor";
  p.carrier=p.carrier_parent/L"carrier-anchor.bin";p.anchor=p.anchor_parent/L"anchor.bin";
  p.wrong_carrier=p.carrier_parent/L"wrong-carrier.bin";
  for(std::size_t i=0;i<2;++i){
    p.journals[i]=p.journal/fs::path(journal_slots[i]);
    p.witnesses[i]=p.witness/fs::path(witness_slots[i]);
  }
  for(const auto& path:{p.stage,p.carrier_parent,p.anchor_parent,p.wrong_carrier,
      p.journals[0],p.journals[1],p.witnesses[0],p.witnesses[1]})
    if(!selected_path(path))return {};
  if(!paths_disjoint(p.selected())||!ordinary_selected(root))return {};
  return p;
}
inline e::Paths model_paths(const Paths& p)noexcept{
  e::Paths result{};
  const std::array<const fs::path*,4> selected{&p.carrier,&p.journal,&p.witness,&p.anchor};
  for(std::size_t i=0;i<result.size();++i){
    const auto value=selected_path(*selected[i]);if(!value)return {};
    result[i]=*value;
  }
  return result;
}
struct Counts {
  std::uint32_t reads=0,writes=0,flushes=0,events=0,files_closed=0,dirs_closed=0,share_conflicts=0;
  bool operator==(const Counts&)const noexcept=default;
};
struct Receipt {
  Observed observation=Observed::none;
  std::uint64_t generation=0;
  c::Digest anchor_hash{},latest_link{};
  Counts io{};SecurityCounts security{};CryptoCounts anchor_crypto{};
  v::CryptoCounts witness_crypto{};
  bool prior_creator_closed=false,retired=false;
};
enum class State { fresh,known_retired,refused,unknown };
inline bool expected_counts(const Counts& value,const Counts& expected)noexcept{return value==expected;}
inline bool security_known(const SecurityCounts& value)noexcept{
  return value.descriptors>0&&value.descriptors<=1024&&value.descriptors==value.known_frees&&
      value.owners>=2*value.descriptors&&value.owners<=2048;
}
inline bool anchor_crypto_exact(const CryptoCounts& counts,std::uint32_t protect,
    std::uint32_t unprotect,std::uint32_t frees)noexcept{
  return counts.protect==protect&&counts.unprotect==unprotect&&counts.known_frees==frees;
}
inline bool witness_crypto_exact(const v::CryptoCounts& counts,std::uint32_t protect,
    std::uint32_t unprotect,std::uint32_t frees)noexcept{
  return counts.protect_calls==protect&&counts.unprotect_calls==unprotect&&counts.known_frees==frees&&
      counts.owner_queries<=64&&counts.owner_queries==2*(protect+unprotect);
}
inline std::optional<d::JournalPair> initial_pair(const d::WitnessAuthority& expected)noexcept{
  if(!d::authority_admitted(expected))return {};
  c::Record first{};first.anchor=expected.carrier;
  const auto bootstrap=c::encode(first);if(!bootstrap)return {};
  first.slot=1;first.phase=c::Phase::clean;first.journal_generation=1;
  first.previous=c::full_link(*bootstrap);first.seal=v::synthetic_seal();
  const auto clean=c::encode(first);if(!clean)return {};
  const d::JournalPair initial{*bootstrap,*clean};
  return c::evaluate(initial[0],initial[1],expected.carrier).state()==c::PairState::clean_candidate?
      std::optional<d::JournalPair>{initial}:std::nullopt;
}

// One dedicated heap owner per scenario. Caller retains it on every
// unknown/refusal; no destructor closes, replace, recovery retry or
// successor. Known close acknowledgements are explicit and ordered.
class Scenario final {
 public:
  Scenario()=default;Scenario(const Scenario&)=delete;Scenario& operator=(const Scenario&)=delete;
  State state()const noexcept{return state_;}
  const e::Holder& holder()const noexcept{return anchor_holder_;}
  const Receipt& receipt()const noexcept{return receipt_;}
  bool create(const fs::path& root,const w::Attempt& scenario,const c::Id& journal_id,
      const c::Id& witness_id,const c::Id& anchor_id,const c::Digest& owner,const Deadline& limit){
    if(state_!=State::fresh)return fail();state_=State::unknown;
    if(!c::nonzero(journal_id)||!c::nonzero(witness_id)||!c::nonzero(anchor_id)||journal_id==witness_id||
       journal_id==anchor_id||witness_id==anchor_id||!c::nonzero(owner)||!context_.initialize(owner,limit)||
       !prepare(root,scenario,limit)||!open_anchor(true,limit)||!open_other(true,limit))return false;
    d::WitnessAuthority expected{};expected.carrier.journal=journal_id;expected.authority=witness_id;
    expected.owner_scope=owner;expected=observed_witness(expected);
    e::Anchor anchor{};anchor.id=anchor_id;anchor.holder=actual_holder();
    anchor.witness=expected;anchor.paths=model_paths(paths_);
    const auto pair=initial_pair(expected);
    if(!pair)return false;
    const auto mirrors=d::encode_witness(expected,*pair);
    if(!mirrors)return false;
    anchor.initial_bootstrap=c::full_link((*pair)[0]);anchor.initial_clean=c::full_link((*pair)[1]);
    const e::Expected independent{anchor.holder,anchor.paths[0],anchor.paths[3]};
    const auto plaintext=e::encode(anchor);
    if(!plaintext||!e::expected_matches(anchor,independent)||
       !e::initial_pair_matches(anchor,*mirrors,*pair)||!all_bindings(anchor,limit))return false;
    // Three exact write-own share0 conflicts; the dummy's metadata-only
    // handle has no data or sharing-conflict claim.
    if(!anchor_.share_refused(context_,limit)||!journal_[0].share_refused(context_,limit)||
       !witness_[0].share_refused(context_,limit))return false;
    share_conflicts_=3;
    for(std::size_t i=0;i<2;++i){
      if(!all_bindings(anchor,limit)||!journal_[i].publish((*pair)[i],context_,limit,
          [&]()noexcept{return all_bindings(anchor,limit);})||!all_bindings(anchor,limit))return false;
      const auto slot=static_cast<std::uint32_t>(i);
      v::Protected protected_slot{};
      if(!witness_protection_.protect(expected,slot,(*pair)[i],protected_slot,limit)||
         !all_bindings(anchor,limit)||!witness_[i].publish(protected_slot,context_,limit,
          [&]()noexcept{return all_bindings(anchor,limit);})||!all_bindings(anchor,limit))return false;
      c::RecordBytes decoded{};
      if(witness_protection_.open(expected,slot,protected_slot,decoded,limit)!=v::CryptoStatus::accepted||
         decoded!=(*pair)[i]||!all_bindings(anchor,limit))return false;
    }
    // Only the synthetic pair fixture and actual own slot closures are
    // measured. Do not construct e::Creation from an invented real cold
    // creator observation. Anchor publication is last, after both pairs'
    // known slot closes, never on a recovered arbitrary or active pair.
    if(!all_bindings(anchor,limit)||!close_pair_files(limit)||!anchor_bindings(anchor,limit))return false;
    e::Protected sealed{};
    if(!anchor_protection_.protect(*plaintext,independent,context_,sealed,limit)||
       !anchor_bindings(anchor,limit)||!anchor_.publish(sealed,context_,limit,
          [&]()noexcept{return anchor_bindings(anchor,limit);})||!anchor_bindings(anchor,limit))return false;
    e::Anchor reread{};
    if(anchor_protection_.open(sealed,independent,context_,reread,limit)!=CryptoStatus::accepted||
       reread!=anchor||!anchor_bindings(anchor,limit))return false;
    anchor_holder_=anchor.holder;
    receipt_.anchor_hash=e::hash(e::HashRole::opaque_cipher,*plaintext);
    receipt_.latest_link=anchor.initial_clean;receipt_.observation=Observed::clean_candidate;receipt_.generation=1;
    if(!c::nonzero(receipt_.anchor_hash)||!finish_known(anchor,limit))return false;
    receipt_.prior_creator_closed=true;receipt_.retired=true;collect();
    if(!expected_counts(receipt_.io,{5,5,5,10,6,5,3})||!security_known(receipt_.security)||
       !anchor_crypto_exact(receipt_.anchor_crypto,1,1,2)||!witness_crypto_exact(receipt_.witness_crypto,2,2,4))return false;
    state_=State::known_retired;return true;
  }
  bool open_existing(const fs::path& root,const w::Attempt& scenario,Kind kind,
      const e::Holder& independently_expected,const c::Digest& expected_anchor_hash,const Deadline& limit){
    if(state_!=State::fresh)return fail();state_=State::unknown;
    if(!kind_valid(kind)||kind==Kind::wrong_acl||!e::holder_admitted(independently_expected)||
       !c::nonzero(expected_anchor_hash)||!limit.live())return false;
    // Current primary context is independently observed first. The exact
    // wrong-owner negative refuses before directory, holder or data I/O.
    const auto primary=v::current_owner(limit);
    if(!primary)return false;
    if(*primary!=independently_expected.owner_scope){
      auto restored=independently_expected.owner_scope;restored.back()^=c::Byte{0x80};
      if(kind!=Kind::wrong_owner||*primary!=restored)return false;
      receipt_.observation=Observed::owner_refused;collect();state_=State::refused;return true;
    }
    if(kind==Kind::wrong_owner||!context_.initialize(independently_expected.owner_scope,limit)||
       !prepare(root,scenario,limit)||!open_anchor(false,limit))return false;
    const auto observed_holder=actual_holder();
    if(observed_holder!=independently_expected){
      auto restored=independently_expected;restored.file.file.back()^=c::Byte{0x80};
      if(kind!=Kind::wrong_holder||observed_holder!=restored)return false;
      receipt_.observation=Observed::holder_refused;collect();state_=State::refused;return true;
    }
    if(kind==Kind::wrong_holder)return false;
    const auto selected_carrier=selected_path(kind==Kind::wrong_carrier?paths_.wrong_carrier:paths_.carrier);
    const auto selected_locator=selected_path(paths_.anchor);
    if(!selected_carrier||!selected_locator)return false;
    const e::Expected independent{independently_expected,*selected_carrier,*selected_locator};
    e::Protected sealed{};
    if(!anchor_only(limit)||!anchor_.read(sealed,context_,limit)||!anchor_only(limit))return false;
    if(kind==Kind::wrong_carrier){
      const auto carrier=selected_path(paths_.carrier);
      if(!carrier)return false;
      const e::Expected correct{independently_expected,*carrier,*selected_locator};
      if(anchor_protection_.wrong_carrier_control(sealed,independent,correct,expected_anchor_hash,context_,limit)!=
          CryptoStatus::carrier_refused||!anchor_only(limit))return false;
      receipt_.observation=Observed::carrier_refused;collect();state_=State::refused;return true;
    }
    e::Anchor anchor{};
    if(kind!=Kind::clean||anchor_protection_.open(sealed,independent,context_,anchor,limit)!=
        CryptoStatus::accepted||!anchor_only(limit))return false;
    // The independently selected anchor is the source of the immutable
    // witness/journal identities. The parent did not supply the witness,
    // a journal generation, slot stamp, mirror or highest record. Parent
    // supplied only exact prior returned anchor hash for corroboration.
    const auto canonical=e::encode(anchor);
    if(!canonical||e::hash(e::HashRole::opaque_cipher,*canonical)!=expected_anchor_hash||
       anchor.paths!=model_paths(paths_)||anchor.holder!=observed_holder||!open_other(false,limit)||
       !all_bindings(anchor,limit))return false;
    d::JournalPair journal{},records{};
    for(std::size_t i=0;i<2;++i){
      v::Protected outer{};
      if(!all_bindings(anchor,limit)||!journal_[i].read(journal[i],context_,limit)||
         !all_bindings(anchor,limit)||!witness_[i].read(outer,context_,limit)||!all_bindings(anchor,limit)||
         witness_protection_.open(anchor.witness,static_cast<std::uint32_t>(i),outer,records[i],limit)!=
           v::CryptoStatus::accepted||!all_bindings(anchor,limit))return false;
    }
    const auto mirrors=d::encode_witness(anchor.witness,records);
    if(!mirrors)return false;
    const auto observed=e::inspect_bound(*canonical,independent,*mirrors,journal);
    if(observed.disposition!=d::Disposition::clean_candidate||observed.exact_generation!=1||
       observed.exact_latest_link!=anchor.initial_clean||!e::initial_pair_matches(anchor,*mirrors,journal)||
       !all_bindings(anchor,limit)||!close_pair_files(limit)||!finish_known(anchor,limit))return false;
    anchor_holder_=anchor.holder;receipt_.anchor_hash=expected_anchor_hash;
    receipt_.latest_link=observed.exact_latest_link;receipt_.generation=1;
    receipt_.observation=Observed::clean_candidate;receipt_.retired=true;collect();
    if(!expected_counts(receipt_.io,{5,0,0,5,6,5,0})||!security_known(receipt_.security)||
       !anchor_crypto_exact(receipt_.anchor_crypto,0,1,1)||!witness_crypto_exact(receipt_.witness_crypto,0,2,2))return false;
    state_=State::known_retired;return true;
  }
  bool wrong_acl(const fs::path& root,const w::Attempt& scenario,
      const c::Digest& independently_expected_owner,const Deadline& limit){
    if(state_!=State::fresh)return fail();state_=State::unknown;
    if(!c::nonzero(independently_expected_owner)||!context_.initialize(independently_expected_owner,limit)||
       !prepare(root,scenario,limit)||!stage_.open(paths_.stage,true,&context_,limit)||
       !ancestors_.repeat(limit)||!stage_.repeat(&context_,limit))return false;
    // A separate NEW empty directory with the narrower owner-only file
    // permission mask. No extra principal, broader rights, data IO,
    // underlying anchor/witness or existing ACL modification.
    CreationDescriptor descriptor;
    if(!context_.creation(descriptor,ObjectRole::file,limit)||
       !CreateDirectoryW(paths_.anchor_parent.c_str(),descriptor.attributes())||!limit.live()||
       !wrong_acl_.take(CreateFileW(paths_.anchor_parent.c_str(),FILE_READ_ATTRIBUTES|READ_CONTROL|SYNCHRONIZE,
          n::directory_share,nullptr,OPEN_EXISTING,n::directory_flags,nullptr))||
       !w::flag_exact(wrong_acl_.get(),false))return false;
    n::DirectoryStamp before{},after{};
    if(!wrong_acl_stamp(before)||before.id==stage_.stamp().id||ancestors_.contains(before.id)||
       !context_.wrong_directory_mask(wrong_acl_.get(),limit)||!wrong_acl_stamp(after)||after!=before||
       !limit.live())return false;
    receipt_.observation=Observed::acl_refused;collect();state_=State::refused;return true;
  }
 private:
  bool wrong_acl_stamp(n::DirectoryStamp& result)const noexcept{
    const auto h=wrong_acl_.get();
    FILE_ATTRIBUTE_TAG_INFO tag{};FILE_BASIC_INFO basic{};FILE_STANDARD_INFO standard{};a::Identity id{};
    if(!h||GetFileType(h)!=FILE_TYPE_DISK||!exact_final(h,paths_.anchor_parent)||
       !GetFileInformationByHandleEx(h,FileAttributeTagInfo,&tag,static_cast<DWORD>(sizeof(tag)))||
       !(tag.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(tag.FileAttributes&(c::forbidden_attributes&~FILE_ATTRIBUTE_DIRECTORY))||
       !GetFileInformationByHandleEx(h,FileBasicInfo,&basic,static_cast<DWORD>(sizeof(basic)))||
       basic.CreationTime.QuadPart<=0||basic.FileAttributes!=tag.FileAttributes||
       !GetFileInformationByHandleEx(h,FileStandardInfo,&standard,static_cast<DWORD>(sizeof(standard)))||
       !standard.Directory||standard.DeletePending||!a::identity(h,id))return false;
    result={n::convert(id),static_cast<std::uint64_t>(basic.CreationTime.QuadPart),tag.FileAttributes};return true;
  }
  bool fail()noexcept{state_=State::unknown;return false;}
  bool prepare(const fs::path& root,const w::Attempt& scenario,const Deadline& limit){
    const auto path=paths_for(root,scenario);
    if(!path||!ancestors_.open(root,limit))return false;
    paths_=*path;return true;
  }
  bool open_anchor(bool create,const Deadline& limit){
    return ancestors_.repeat(limit)&&stage_.open(paths_.stage,create,&context_,limit)&&ancestors_.repeat(limit)&&
       anchor_dir_.open(paths_.anchor_parent,create,&context_,limit)&&stage_.repeat(&context_,limit)&&
       anchor_.open(paths_.anchor,create,context_,limit)&&anchor_only(limit);
  }
  bool open_other(bool create,const Deadline& limit){
    if(!anchor_only(limit)||!carrier_parent_.open(paths_.carrier_parent,create,&context_,limit)||
       !stage_.repeat(&context_,limit)||!journal_dir_.open(paths_.journal,create,&context_,limit)||
       !carrier_parent_.repeat(&context_,limit)||!external_dir_.open(paths_.witness,create,&context_,limit)||
       !stage_.repeat(&context_,limit)||!dummy_.open(paths_.carrier,create,context_,limit))return false;
    for(std::size_t i=0;i<2;++i)
      if(!journal_[i].open(paths_.journals[i],create,context_,limit)||
         !witness_[i].open(paths_.witnesses[i],create,context_,limit)||!private_directories(limit))return false;
    return all_files(limit);
  }
  e::Holder actual_holder()const noexcept{
    return {n::convert(anchor_.stamp().file),anchor_dir_.stamp().id,anchor_.stamp().creation,
        anchor_dir_.stamp().creation,context_.scope()};
  }
  d::WitnessAuthority observed_witness(d::WitnessAuthority value)const noexcept{
    value.carrier.parent=carrier_parent_.stamp().id;
    value.carrier_parent_created=carrier_parent_.stamp().creation;
    value.carrier.carrier=n::convert(dummy_.stamp().file);value.carrier.carrier_created=dummy_.stamp().creation;
    value.carrier.directory=journal_dir_.stamp().id;value.carrier.directory_created=journal_dir_.stamp().creation;
    value.carrier.slot0=n::convert(journal_[0].stamp().file);value.carrier.slot0_created=journal_[0].stamp().creation;
    value.carrier.slot1=n::convert(journal_[1].stamp().file);value.carrier.slot1_created=journal_[1].stamp().creation;
    value.directory=external_dir_.stamp().id;value.directory_created=external_dir_.stamp().creation;
    value.slot0=n::convert(witness_[0].stamp().file);value.slot0_created=witness_[0].stamp().creation;
    value.slot1=n::convert(witness_[1].stamp().file);value.slot1_created=witness_[1].stamp().creation;
    return value;
  }
  bool anchor_only(const Deadline& limit)noexcept{
    if(!ancestors_.repeat(limit)||!stage_.repeat(&context_,limit)||!anchor_dir_.repeat(&context_,limit)||
       !anchor_.repeat_identity(context_,limit))return false;
    const std::array ids{stage_.stamp().id,anchor_dir_.stamp().id,n::convert(anchor_.stamp().file)};
    for(std::size_t i=0;i<ids.size();++i){
      if(ancestors_.contains(ids[i]))return false;
      for(std::size_t j=0;j<i;++j)if(ids[i]==ids[j])return false;
    }
    return true;
  }
  bool private_directories(const Deadline& limit)noexcept{
    return anchor_only(limit)&&carrier_parent_.repeat(&context_,limit)&&journal_dir_.repeat(&context_,limit)&&
       external_dir_.repeat(&context_,limit);
  }
  bool all_files(const Deadline& limit)noexcept{
    if(!private_directories(limit)||!dummy_.repeat(context_,limit))return false;
    for(std::size_t i=0;i<2;++i)
      if(!journal_[i].repeat_identity(context_,limit)||!witness_[i].repeat_identity(context_,limit))return false;
    return true;
  }
  bool all_bindings(const e::Anchor& expected,const Deadline& limit)noexcept{
    if(!all_files(limit)||!e::anchor_admitted(expected)||actual_holder()!=expected.holder||
       observed_witness(expected.witness)!=expected.witness)return false;
    const auto& w0=expected.witness;const auto& carrier=w0.carrier;
    const std::array ids{carrier.parent,carrier.carrier,carrier.directory,carrier.slot0,carrier.slot1,
        w0.directory,w0.slot0,w0.slot1,expected.holder.file,expected.holder.parent};
    for(const auto& id:ids)if(id==stage_.stamp().id||ancestors_.contains(id))return false;
    return true;
  }
  bool close_pair_files(const Deadline& limit)noexcept{
    for(std::size_t count=2;count;--count){
      const auto i=count-1;
      if(!witness_[i].close(context_,limit))return false;++files_closed_;
      if(!journal_[i].close(context_,limit))return false;++files_closed_;
    }
    pairs_closed_=true;return true;
  }
  bool anchor_bindings(const e::Anchor& expected,const Deadline& limit)noexcept{
    // Pair slots are now known closed. Their identities remain independently
    // recorded as prior evidence; never pretend to reobserve held closed FDs.
    return pairs_closed_&&private_directories(limit)&&dummy_.repeat(context_,limit)&&
       actual_holder()==expected.holder&&carrier_parent_.stamp().id==expected.witness.carrier.parent&&
       carrier_parent_.stamp().creation==expected.witness.carrier_parent_created&&
       n::convert(dummy_.stamp().file)==expected.witness.carrier.carrier&&
       dummy_.stamp().creation==expected.witness.carrier.carrier_created&&
       journal_dir_.stamp().id==expected.witness.carrier.directory&&
       journal_dir_.stamp().creation==expected.witness.carrier.directory_created&&
       external_dir_.stamp().id==expected.witness.directory&&external_dir_.stamp().creation==expected.witness.directory_created;
  }
  bool finish_known(const e::Anchor& expected,const Deadline& limit)noexcept{
    if(!anchor_bindings(expected,limit)||!dummy_.close(context_,limit))return false;++files_closed_;
    if(!external_dir_.close(&context_,limit))return false;++dirs_closed_;
    if(!journal_dir_.close(&context_,limit))return false;++dirs_closed_;
    if(!carrier_parent_.close(&context_,limit))return false;++dirs_closed_;
    if(!anchor_only(limit)||actual_holder()!=expected.holder||!anchor_.close(context_,limit))return false;++files_closed_;
    if(!anchor_dir_.close(&context_,limit))return false;++dirs_closed_;
    if(!stage_.close(&context_,limit))return false;++dirs_closed_;
    return ancestors_.close(limit);
  }
  void collect()noexcept{
    receipt_.io.files_closed=files_closed_;receipt_.io.dirs_closed=dirs_closed_;receipt_.io.share_conflicts=share_conflicts_;
    const auto add=[&](n::NativeCounts counts)noexcept{
      receipt_.io.reads+=counts.reads;receipt_.io.writes+=counts.writes;
      receipt_.io.flushes+=counts.flushes;receipt_.io.events+=counts.event_closes;
    };
    add(anchor_.counts());
    for(const auto& item:journal_)add(item.counts());
    for(const auto& item:witness_)add(item.counts());
    receipt_.security=context_.counts();receipt_.anchor_crypto=anchor_protection_.counts();
    receipt_.witness_crypto=witness_protection_.counts();
  }
  Paths paths_{};HeldAncestors ancestors_;PrivateContext context_;
  Directory stage_,carrier_parent_,journal_dir_,external_dir_,anchor_dir_;a::ExplicitHandle wrong_acl_;
  File<0> dummy_;File<e::protected_bytes> anchor_;
  std::array<File<sizeof(c::RecordBytes)>,2> journal_;
  std::array<File<e::protected_bytes>,2> witness_;
  AnchorProtection anchor_protection_;v::Protection witness_protection_;
  e::Holder anchor_holder_{};Receipt receipt_{};
  std::uint32_t files_closed_=0,dirs_closed_=0,share_conflicts_=0;
  bool pairs_closed_=false;State state_=State::fresh;
};
} // namespace flitzfs::detail::h10_c4e
