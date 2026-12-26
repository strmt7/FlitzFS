#pragma once
// Private H10 C4d synthetic ordinary-file witness scenarios. New original
// expression only under the existing Flitz-NC notice; prior material,
// dependencies, interfaces and historical grants remain unaffected.
// No carrier contents are opened or fabricated as real FLFC authority.
// The dummy anchor is an actual empty ordinary file; all C4 seal fields
// below are synthetic protocol values. No live journal transition, mount,
// device, provider, physical flush or writable admission is inferred.
#include "h10_c4d_native_protected_witness.hpp"

namespace flitzfs::detail::h10_c4d {
enum class ScenarioKind:std::uint32_t { clean=1,active=2,mismatch=3,wrong_slot=4 };
constexpr std::wstring_view journal_leaf=L"model-journal",external_leaf=L"protected-witness";
constexpr std::wstring_view carrier_leaf=L"carrier-anchor.bin";
constexpr std::array<std::wstring_view,2> journal_slots{L"model0.receipt",L"model1.receipt"};
constexpr std::array<std::wstring_view,2> witness_slots{L"protected0.slot",L"protected1.slot"};
constexpr bool kind_valid(ScenarioKind kind)noexcept{
  return kind==ScenarioKind::clean||kind==ScenarioKind::active||
      kind==ScenarioKind::mismatch||kind==ScenarioKind::wrong_slot;
}
constexpr d::Disposition disposition(ScenarioKind kind)noexcept{
  switch(kind){
    case ScenarioKind::clean:return d::Disposition::clean_candidate;
    case ScenarioKind::active:return d::Disposition::recovery_only;
    case ScenarioKind::mismatch:return d::Disposition::mismatch_review;
    case ScenarioKind::wrong_slot:return d::Disposition::refused;
  }
  return d::Disposition::refused;
}
inline std::optional<fs::path> scenario_path(const fs::path& root,const w::Attempt& scenario){
  if(!a::ordinary_local(root)||!w::nonzero(scenario))return {};
  auto path=root/(L"flitz-h10-c4d-"+a::hex_attempt(scenario));
  if(!a::ordinary_local(path)||!a::ordinary_local(path/fs::path(carrier_leaf))||
     !a::ordinary_local(path/fs::path(journal_leaf)/fs::path(journal_slots[1]))||
     !a::ordinary_local(path/fs::path(external_leaf)/fs::path(witness_slots[1])))return {};
  return path;
}
template<std::size_t N> constexpr std::array<c::Byte,N> pattern(unsigned first)noexcept{
  std::array<c::Byte,N> result{};
  for(std::size_t i=0;i<N;++i)result[i]=static_cast<c::Byte>((first+i)&255U);
  return result;
}
// Exact model values previously used in the pure fixture, not a seal of
// the dummy anchor or a substitute for provider/backing/cold evidence.
constexpr c::Seal synthetic_seal()noexcept{
  c::Seal s{};s.written=500;s.changed=600;s.extent=131075;s.attributes=128;s.event_closes=2;
  s.parent_closed=s.backing_closed=s.flush_persists=true;
  s.capacity=16ULL*1024*1024;s.maximum_extent=64ULL*1024*1024;s.allocation_unit=4096;
  s.logical_sector=512;s.atomicity=s.performance=s.effective_atomicity=4096;s.alignment_flags=3;
  s.profile_failure_unit=s.contract_failure_unit=4096;s.image=pattern<16>(211);s.inode=31;
  s.sequence=9;s.generation=23;s.data_bytes=8ULL*1024*1024;s.footer=pattern<512>(239);
  s.raw=pattern<32>(13);s.logical=pattern<32>(51);s.read_calls=101;s.read_bytes=s.extent+65537;
  s.raw_pieces=c::pieces(s.extent,c::raw_piece);s.logical_pieces=9;return s;
}
static_assert(c::seal_admitted(synthetic_seal()));
struct Snapshot {d::JournalPair journal,external;};
inline std::optional<Snapshot> snapshot(const d::WitnessAuthority& expected,
    ScenarioKind kind,const c::Id& attempt)noexcept{
  if(!d::authority_admitted(expected)||!kind_valid(kind)||!c::nonzero(attempt))return {};
  c::Record first{};first.anchor=expected.carrier;
  const auto bootstrap=c::encode(first);if(!bootstrap)return {};
  first.slot=1;first.phase=c::Phase::clean;first.journal_generation=1;
  first.previous=c::full_link(*bootstrap);first.seal=synthetic_seal();
  const auto clean=c::encode(first);if(!clean)return {};
  const d::JournalPair initial{*bootstrap,*clean};
  const auto pair=c::evaluate(initial[0],initial[1],expected.carrier);
  if(pair.state()!=c::PairState::clean_candidate)return {};
  const auto pending=c::proposed_intent(pair,'R',attempt);
  const auto intent=pending?c::encode(*pending):std::nullopt;
  if(!intent)return {};
  const d::JournalPair active{*intent,*clean};
  if(c::evaluate(active[0],active[1],expected.carrier).state()!=c::PairState::recovery_only)return {};
  switch(kind){
    case ScenarioKind::clean:case ScenarioKind::wrong_slot:return Snapshot{initial,initial};
    case ScenarioKind::active:return Snapshot{active,active};
    case ScenarioKind::mismatch:return Snapshot{initial,active};
  }
  return {};
}
using PairLinks=std::array<c::Digest,4>;
inline PairLinks links(const Snapshot& snapshot)noexcept{
  return {c::full_link(snapshot.journal[0]),c::full_link(snapshot.journal[1]),
          c::full_link(snapshot.external[0]),c::full_link(snapshot.external[1])};
}
inline bool nonzero_links(const PairLinks& value)noexcept{
  return std::ranges::all_of(value,[](const auto& link){return c::nonzero(link);});
}
inline bool expected_links(const d::WitnessAuthority& expected,ScenarioKind kind,
                           const c::Id& attempt,const PairLinks& value)noexcept{
  const auto authored=snapshot(expected,kind,attempt);
  return authored&&nonzero_links(value)&&links(*authored)==value;
}

// Separate empty dummy anchor. This may never issue data I/O. It exists
// solely to exercise real independent volume/file/creation identity joins.
class AnchorFile final {
 public:
  bool open(const fs::path& path,bool create,const Deadline& limit){
    if(entered_)return fail();entered_=true;
    if(!a::ordinary_local(path)||!limit.live())return fail();
    path_=path;
    if(!owner_.take(CreateFileW(path.c_str(),create?(GENERIC_READ|GENERIC_WRITE):FILE_READ_ATTRIBUTES,
        0,nullptr,create?CREATE_NEW:OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr))||
       !w::flag_exact(owner_.get(),false)||!observe(stamp_)||!limit.live())return fail();
    return true;
  }
  bool repeat(const Deadline& limit)noexcept{
    a::Stamp now{};
    if(!owner_.owned()||!limit.live()||!observe(now)||now!=stamp_)return fail();
    return true;
  }
  bool close(const Deadline& limit)noexcept{if(!repeat(limit))return false;return owner_.close();}
  const a::Stamp& stamp()const noexcept{return stamp_;}
 private:
  bool observe(a::Stamp& now)const noexcept{
    return owner_.owned()&&a::ordinary_stamp(owner_.get(),path_,now)&&now.attrs&&
      !(now.attrs&c::forbidden_attributes)&&now.links==1&&!now.extent;
  }
  bool fail()noexcept{owner_.unknown();return false;}
  a::ExplicitHandle owner_;fs::path path_;a::Stamp stamp_{};bool entered_=false;
};
struct Counts {
  std::uint32_t reads=0,writes=0,flushes=0,events=0,closed=0,share_conflicts=0;
  bool operator==(const Counts&)const noexcept=default;
};
enum class ScenarioState { fresh,held,known_retired,metadata_refused,unknown };
enum class StateObservation { none,exact_clean_candidate,exact_recovery_only,exact_mismatch_review,exact_slot_refusal };
constexpr StateObservation observation(ScenarioKind kind)noexcept{
  switch(kind){
    case ScenarioKind::clean:return StateObservation::exact_clean_candidate;
    case ScenarioKind::active:return StateObservation::exact_recovery_only;
    case ScenarioKind::mismatch:return StateObservation::exact_mismatch_review;
    case ScenarioKind::wrong_slot:return StateObservation::exact_slot_refusal;
  }
  return StateObservation::none;
}

// The creator knows the authority from actual held CREATE_NEW objects.
// A subsequent process MUST receive it separately from the protected slots
// and journal. No data read, DPAPI, pair evaluation or writable admission
// before all eight separately held object identities and births agree.
// All fixture scenarios are disjoint; no repair/rewrite of recovered data.
class Scenario final {
 public:
  Scenario()=default;Scenario(const Scenario&)=delete;Scenario& operator=(const Scenario&)=delete;
  ScenarioState state()const noexcept{return state_;}
  const d::WitnessAuthority& authority()const noexcept{return expected_;}
  const PairLinks& expected()const noexcept{return links_;}
  const std::array<Protected,2>& protected_snapshot()const noexcept{return protected_;}
  StateObservation observed()const noexcept{return observed_;}
  std::uint64_t generation()const noexcept{return generation_;}
  Counts counts()const noexcept{
    Counts result{};result.closed=closed_;result.share_conflicts=share_conflicts_;
    const auto add=[&](n::NativeCounts k){result.reads+=k.reads;result.writes+=k.writes;
      result.flushes+=k.flushes;result.events+=k.event_closes;};
    for(const auto& item:journal_)add(item.counts());
    for(const auto& item:witness_)add(item.counts());
    return result;
  }
  CryptoCounts protection_counts()const noexcept{return protection_.counts();}
  bool create(const fs::path& path,ScenarioKind kind,const c::Id& journal_id,
      const c::Id& authority_id,const c::Id& attempt,const c::Digest& owner,
      const Deadline& limit){
    if(state_!=ScenarioState::fresh)return fail();state_=ScenarioState::unknown;
    if(!kind_valid(kind)||kind==ScenarioKind::wrong_slot||!paths(path)||!limit.live()||
       !c::nonzero(journal_id)||!c::nonzero(authority_id)||journal_id==authority_id||
       !c::nonzero(attempt)||!c::nonzero(owner)||!protection_.owner_is(owner,limit)||
       !CreateDirectoryW(path.c_str(),nullptr)||
       !stage_.open(path)||!limit.live()||!CreateDirectoryW(journal_path_.c_str(),nullptr)||
       !journal_dir_.open(journal_path_)||!stage_.repeat()||
       !CreateDirectoryW(external_path_.c_str(),nullptr)||!external_dir_.open(external_path_)||
       !directories(limit)||!dummy_.open(dummy_path_,true,limit)||!directories(limit))return false;
    for(std::size_t i=0;i<2;++i){
      if(!journal_[i].open(journal_paths_[i],true,limit)||!directories(limit)||
         !witness_[i].open(external_paths_[i],true,limit)||!directories(limit))return false;
    }
    expected_.carrier.journal=journal_id;expected_.authority=authority_id;expected_.owner_scope=owner;
    expected_=observed_authority();
    if(!d::authority_admitted(expected_)||!repeat_all(limit))return false;
    const auto authored=snapshot(expected_,kind,attempt);
    if(!authored)return false;
    links_=links(*authored);if(!nonzero_links(links_))return false;
    if(!journal_[0].share_refused(limit)||!witness_[0].share_refused(limit)||!repeat_all(limit))return false;
    share_conflicts_=2;
    // These are preselected, distinct synthetic on-disk scenarios, NOT
    // transitions of a live model or proof of its publication ordering.
    for(std::size_t i=0;i<2;++i){
      if(!repeat_all(limit)||!c::decode(authored->journal[i])||
         !journal_[i].publish(authored->journal[i],limit,[&]() noexcept{return stable_bindings(limit);})||
         !repeat_all(limit))return false;
      const auto slot=static_cast<std::uint32_t>(i);
      if(!protection_.protect(expected_,slot,authored->external[i],protected_[i],limit)||
         !witness_[i].publish(protected_[i],limit,[&]() noexcept{return stable_bindings(limit);})||
         !repeat_all(limit))return false;
      c::RecordBytes decoded{};
      if(protection_.open(expected_,slot,protected_[i],decoded,limit)!=CryptoStatus::accepted||
         decoded!=authored->external[i])return false;
    }
    if(!check_snapshot(*authored,kind)||!repeat_all(limit))return false;
    state_=ScenarioState::held;return true;
  }
  bool open_existing(const fs::path& path,const d::WitnessAuthority& expected,
      ScenarioKind kind,const c::Id& attempt,const PairLinks& expected_pair,const Deadline& limit){
    if(state_!=ScenarioState::fresh)return fail();state_=ScenarioState::unknown;
    expected_=expected;links_=expected_pair;
    // For the single terminal wrong-slot control, all expected values are
    // independently supplied; actual contents must never be read. Its links
    // are not calculated against the deliberately changed external identity.
    if(!kind_valid(kind)||!d::authority_admitted(expected)||!nonzero_links(links_)||
       (kind!=ScenarioKind::wrong_slot&&!expected_links(expected,kind,attempt,links_))||
       !paths(path)||!limit.live()||!protection_.owner_is(expected.owner_scope,limit)||
       !stage_.open(path)||!journal_dir_.open(journal_path_)||!external_dir_.open(external_path_)||
       !directories(limit)||!dummy_.open(dummy_path_,false,limit)||!directories(limit))return false;
    for(std::size_t i=0;i<2;++i){
      if(!journal_[i].open(journal_paths_[i],false,limit)||!directories(limit)||
         !witness_[i].open(external_paths_[i],false,limit)||!directories(limit))return false;
    }
    if(!repeat_metadata(limit))return false;
    const auto actual=observed_authority();
    if(kind==ScenarioKind::wrong_slot){
      auto restored=expected;restored.slot0.file.back()^=c::Byte{0x80};
      if(!d::authority_admitted(actual)||actual==expected||restored!=actual||
          !expected_links(restored,ScenarioKind::clean,attempt,links_)||counts()!=Counts{})return false;
      observed_=StateObservation::exact_slot_refusal;state_=ScenarioState::metadata_refused;
      return true;
    }
    if(actual!=expected||!repeat_all(limit))return false;
    Snapshot fresh{};
    for(std::size_t i=0;i<2;++i){
      if(!repeat_all(limit)||!journal_[i].read(fresh.journal[i],limit)||
         !witness_[i].read(protected_[i],limit)||!repeat_all(limit)||
         protection_.open(expected_,static_cast<std::uint32_t>(i),protected_[i],fresh.external[i],limit)!=
             CryptoStatus::accepted||!repeat_all(limit))return false;
    }
    if(links(fresh)!=links_||!check_snapshot(fresh,kind)||!repeat_all(limit))return false;
    state_=ScenarioState::held;return true;
  }
  bool close(const Deadline& limit)noexcept{
    if(state_!=ScenarioState::held||!repeat_all(limit))return fail();state_=ScenarioState::unknown;
    // Child and creator retire all separately owned file objects before
    // the containing directory objects. No file removal or rewrite.
    for(std::size_t i=2;i>0;--i){
      if(!witness_[i-1].close(limit))return false;++closed_;
      if(!journal_[i-1].close(limit))return false;++closed_;
    }
    if(!dummy_.close(limit))return false;++closed_;
    if(!directories(limit)||!external_dir_.close()||!journal_dir_.close()||
       !stage_.close()||!limit.live())return false;
    state_=ScenarioState::known_retired;return true;
  }
 private:
  bool paths(const fs::path& path){
    if(!a::ordinary_local(path)||path==path.root_path())return false;
    journal_path_=path/fs::path(journal_leaf);external_path_=path/fs::path(external_leaf);
    dummy_path_=path/fs::path(carrier_leaf);
    for(std::size_t i=0;i<2;++i){
      journal_paths_[i]=journal_path_/fs::path(journal_slots[i]);
      external_paths_[i]=external_path_/fs::path(witness_slots[i]);
      if(!a::ordinary_local(journal_paths_[i])||!a::ordinary_local(external_paths_[i]))return false;
    }
    return a::ordinary_local(dummy_path_);
  }
  d::WitnessAuthority observed_authority()const noexcept{
    auto value=expected_;auto& carrier=value.carrier;
    carrier.parent=stage_.stage().id;value.carrier_parent_created=stage_.stage().creation;
    carrier.directory=journal_dir_.stamp().id;carrier.directory_created=journal_dir_.stamp().creation;
    value.directory=external_dir_.stamp().id;value.directory_created=external_dir_.stamp().creation;
    carrier.carrier=n::convert(dummy_.stamp().file);carrier.carrier_created=dummy_.stamp().creation;
    carrier.slot0=n::convert(journal_[0].stamp().file);carrier.slot0_created=journal_[0].stamp().creation;
    carrier.slot1=n::convert(journal_[1].stamp().file);carrier.slot1_created=journal_[1].stamp().creation;
    value.slot0=n::convert(witness_[0].stamp().file);value.slot0_created=witness_[0].stamp().creation;
    value.slot1=n::convert(witness_[1].stamp().file);value.slot1_created=witness_[1].stamp().creation;
    return value;
  }
  bool directories(const Deadline& limit)noexcept{
    return limit.live()&&stage_.repeat()&&journal_dir_.repeat()&&external_dir_.repeat()&&limit.live();
  }
  bool stable_bindings(const Deadline& limit)noexcept{
    // One slot's extent and times may be transitioning during its sole
    // write. Repeat these immutable directory/dummy identities and all
    // original held identity/creation stamps; repeat full slot stamps
    // immediately before and after each publication, never through write.
    if(!directories(limit)||!dummy_.repeat(limit))return false;
    for(std::size_t i=0;i<2;++i)if(!journal_[i].repeat_identity(limit)||!witness_[i].repeat_identity(limit))return false;
    return observed_authority()==expected_&&directories(limit);
  }
  bool repeat_metadata(const Deadline& limit)noexcept{
    if(!directories(limit)||!dummy_.repeat(limit))return false;
    for(std::size_t i=0;i<2;++i)if(!journal_[i].repeat(limit)||!witness_[i].repeat(limit))return false;
    return directories(limit);
  }
  bool repeat_all(const Deadline& limit)noexcept{
    return repeat_metadata(limit)&&observed_authority()==expected_;
  }
  bool check_snapshot(const Snapshot& fresh,ScenarioKind kind)noexcept{
    const auto witness=d::encode_witness(expected_,fresh.external);
    if(!witness||links(fresh)!=links_)return false;
    const auto joined=d::inspect(expected_,*witness,fresh.journal);
    if(joined.disposition!=disposition(kind)||joined.disposition==d::Disposition::refused)return false;
    if(kind==ScenarioKind::mismatch){
      if(joined.exact_generation||c::nonzero(joined.exact_latest_link))return false;
    }else if(joined.exact_generation!=(kind==ScenarioKind::clean?1U:2U)||
        joined.exact_latest_link!=links_[kind==ScenarioKind::clean?1:0])return false;
    observed_=observation(kind);generation_=joined.exact_generation;return true;
  }
  bool fail()noexcept{state_=ScenarioState::unknown;return false;}
  ScenarioState state_=ScenarioState::fresh;StateObservation observed_=StateObservation::none;
  std::uint64_t generation_=0;std::uint32_t closed_=0,share_conflicts_=0;
  fs::path journal_path_,external_path_,dummy_path_;
  std::array<fs::path,2> journal_paths_{},external_paths_{};
  n::Ancestors stage_;n::Directory journal_dir_,external_dir_;AnchorFile dummy_;
  std::array<Slot<sizeof(c::RecordBytes)>,2> journal_{};
  std::array<Slot<protected_bytes>,2> witness_{};
  d::WitnessAuthority expected_{};PairLinks links_{};
  std::array<Protected,2> protected_{};Protection protection_;
};
} // namespace flitzfs::detail::h10_c4d
