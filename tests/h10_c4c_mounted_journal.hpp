#pragma once
// Private synthetic H10 C4c mounted journal owner; no public/default path.
// Only original expression owned by Efstratios Mitridis is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt; existing/derived helpers, interfaces,
// dependencies, data and historical grants retain their applicable terms.
#include "h10_c4c_initial_cold.hpp"
#if !defined(FLITZFS_H10_C4C_DURABLE_APP) || FLITZFS_H10_C4C_DURABLE_APP!=1
#error MountedJournal requires the distinct C4c engineering variant
#endif

namespace flitzfs::detail::h10_c4c {
class MountedPreparation;
class MountedSupervisor;
class MountedRecovery;

struct PreparedReceipt {
  TransferOutputSeal closed{};
  c::WholeObservation seed{};
  a::Stamp seed_stamp{};
  c4::Anchor anchor{};
  std::array<c4::RecordBytes,2> pair{};
};
struct RetiredReceipt {
  TransferOutputSeal closed{};
  c4::RecordBytes intent{},clean{};
  Digest trace{},decoded_sha{};
  std::uint64_t writes=0;
};
static_assert(std::is_nothrow_copy_assignable_v<PreparedReceipt>);
static_assert(std::is_nothrow_copy_assignable_v<RetiredReceipt>);

inline bool seed_stamp_admitted(const a::Stamp& stamp)noexcept{
  return stamp.file.valid()&&stamp.extent==c::logical_extent&&stamp.creation&&stamp.write&&stamp.change&&
      stamp.attrs&&!(stamp.attrs&(c::forbidden_regular|FILE_ATTRIBUTE_DIRECTORY))&&stamp.links==1;
}
inline bool prepared_receipt(const PreparedReceipt& value)noexcept{
  const auto sealed=d::convert(value.closed);
  const auto pair=c4::evaluate(value.pair[0],value.pair[1],value.anchor);
  return sealed&&d::expected_carrier(value.anchor,value.closed)&&
      pair.state()==c4::PairState::clean_candidate&&pair.latest()&&
      pair.latest()->phase==c4::Phase::clean&&pair.latest()->journal_generation==1&&
      pair.latest()->seal==*sealed&&value.closed.checkpoint.accepted.data_bytes==c::image_data&&
      value.closed.checkpoint.capacity==c::capacity&&value.seed.pieces==65&&
      seed_stamp_admitted(value.seed_stamp)&&value.seed_stamp.file.volume==value.closed.file.identity.volume&&
      !b::identity_match(value.seed_stamp.file,value.closed.file.identity)&&
      !b::identity_match(value.seed_stamp.file,value.closed.file.parent)&&
      value.seed.footer==value.closed.checkpoint.accepted.trailer&&
      value.seed.raw_blake3==value.closed.checkpoint.logical&&w::nonzero(value.seed.sha256);
}

// The unkeyed prepared/retired values are candidate data only. The actual
// fixed-role held process protocols establish trusted expected bytes and
// their lifecycle. No public mount or journal publication authority.
class MountedJournal final {
 public:
  MountedJournal()=default;
  MountedJournal(const MountedJournal&)=delete;
  MountedJournal& operator=(const MountedJournal&)=delete;
  enum class State {fresh,prepared_closed,live_unconsumed,worker_transferred,worker_authorized,retired_closed,
                    intent_closed,recovery_refused,unknown};
  State state()const noexcept{return state_;}
  std::array<d::NativeCounts,2> counts()const noexcept{return journal_.counts();}
  void hold()noexcept{if(state_!=State::prepared_closed&&state_!=State::retired_closed&&state_!=State::intent_closed){
      state_=State::unknown;journal_.hold();}}
 private:
  friend class MountedPreparation;
  friend class MountedSupervisor;
  friend class MountedRecovery;

  // Separate exact known creator preparation role. The caller has sole
  // actual stock seed and a known retired creator, and retains ancestry.
  // C4b private slot publication invokes this actual independent full cold,
  // not a caller callback or assumed receipt. No provider is acquired here.
  bool prepare(const fs::path& backing,a::Directory& stage,
      const std::shared_ptr<c::HeldRead>& seed,const c::WholeObservation& expected,
      const TransferOutputSeal& closed,const c4::Id& id,const FixedCarrierLocalRoot& root,
      PreparedReceipt& result,const c::Deadline& limit)noexcept{
    if(state_!=State::fresh)return fail();
    state_=State::unknown;
    try{
      if(!root_exact(root)||!root.distinct_path(stage.path().native())||
         !root.distinct_path(backing.native())||!c::fixed_letter_absent(root)||
         !stage.repeat()||!limit.live()||!c4::nonzero(id)||
         backing!=stage.path()/fs::path(d::backing_leaf))return fail();
      InitialCold cold;
      if(!journal_.create_initial(stage.path(),closed,id,limit,[&](const c4::Anchor& trusted){
           return d::expected_carrier(trusted,closed)&&stage.repeat()&&c::fixed_letter_absent(root)&&
               cold.observe(backing,stage,seed,expected,closed,limit)&&cold.accepted()&&
               cold.pieces()==65&&cold.logical()==closed.checkpoint.logical&&
               cold.raw()==closed.raw&&cold.sha256()==expected.sha256&&
               stage.repeat()&&c::fixed_letter_absent(root)&&limit.live();
         }))return fail();
      PreparedReceipt candidate{};candidate.anchor=journal_.anchor();
      if(!seed||!seed->repeat())return fail();
      candidate.closed=closed;candidate.seed=expected;candidate.seed_stamp=seed->admitted();
      if(!journal_.pair_bytes(candidate.pair,limit)||!prepared_receipt(candidate)||
         !stage.repeat()||!seed||!seed->repeat()||!c::fixed_letter_absent(root)||
         !journal_.close(limit))return fail();
      // Journal is known closed; a later metadata/letter HOLD does not
      // claim the CLEAN on disk was rolled back or invalidated.
      if(!stage.repeat()||!seed->repeat()||!c::fixed_letter_absent(root)||!limit.live())return fail();
      result=candidate;state_=State::prepared_closed;return true;
    }catch(...){return fail();}
  }
  // Distinct supervisor, only after exact previous held preparation
  // process terminal/natural retirement. Do not learn expected anchor,
  // file stamp, record or attempt from the just-opened journal itself.
  bool begin(const fs::path& backing,a::Directory& stage,const PreparedReceipt& expected,
      const w::Attempt& attempt,const FixedCarrierLocalRoot& root,
      const c::Deadline& limit)noexcept{
    if(state_!=State::fresh)return fail();
    state_=State::unknown;
    try{
      if(!prepared_receipt(expected)||!w::nonzero(attempt)||!root_exact(root)||
         !root.distinct_path(stage.path().native())||!root.distinct_path(backing.native())||
         backing!=stage.path()/fs::path(d::backing_leaf)||
         !b::identity_match(stage.id(),expected.closed.file.parent)||
         !stage.repeat()||!c::fixed_letter_absent(root)||!limit.live())return fail();
      const auto prior=c4::evaluate(expected.pair[0],expected.pair[1],expected.anchor);
      const auto intent=c4::proposed_intent(prior,static_cast<c4::Byte>(root.letter()),d::octets(attempt));
      const auto bytes=intent?c4::encode(*intent):std::nullopt;
      if(!bytes||!journal_.open_existing(stage.path(),expected.anchor,d::Access::read_write,limit))return fail();
      // Active disk pair never becomes a new live write attempt, even if
      // otherwise exact expected original preparation record and stage.
      if(journal_.pair_state()==c4::PairState::recovery_only){
        std::array<c4::RecordBytes,2> actual{};
        if(!journal_.pair_bytes(actual,limit)||actual[1]!=expected.pair[1]||
           !stage.repeat()||!c::fixed_letter_absent(root)||!limit.live())return fail();
        refused_pair_=actual;state_=State::recovery_refused;journal_.hold();return false;
      }
      std::array<c4::RecordBytes,2> pair{};
      if(!journal_.pair_bytes(pair,limit)||pair!=expected.pair||
         !journal_.matches(expected.pair[1],limit)||!journal_.clean_matches(expected.closed,limit)||
         !stage.repeat()||!c::fixed_letter_absent(root)||!limit.live())return fail();
      // Own all variable-lifetime local state before the irreversible slot write.
      prepared_=expected;attempt_=attempt;root_=root;backing_=backing;
      if(!journal_.start_intent(static_cast<c4::Byte>(root.letter()),d::octets(attempt),expected.closed,limit)||
         !journal_.pair_bytes(pair,limit)||pair[0]!=*bytes||pair[1]!=expected.pair[1]||
         !journal_.matches(*bytes,limit)||!stage.repeat()||
         !c::fixed_letter_absent(root)||!limit.live())return fail();
      intent_=*bytes;state_=State::live_unconsumed;return true;
    }catch(...){return fail();}
  }

  // Directed actual active-pair writable refusal only. No raw backing
  // open/provider or accepted journal retirement is implied.
  bool observed_refused_active(const std::array<c4::RecordBytes,2>& expected)const noexcept{
    if(state_!=State::recovery_refused||journal_.state()!=d::JournalState::unknown||
       refused_pair_!=expected)return false;
    for(const auto& row:journal_.counts())if(row.reads!=1||row.writes||row.flushes||row.event_closes!=1)return false;
    return true;
  }
  // Directed disposable recovery case only. The same live owner leaves
  // a known durable INTENT and retires its journal without opening a
  // carrier/provider. No later writable admission from this owner.
  bool leave_intent_for_recovery(a::Directory& stage,std::array<c4::RecordBytes,2>& result,
      const c::Deadline& limit)noexcept{
    if(state_!=State::live_unconsumed||!root_)return fail();
    state_=State::unknown;
    try{
      std::array<c4::RecordBytes,2> pair{};
      if(!same_stage(stage)||!c::fixed_letter_absent(*root_)||
         !journal_.pair_bytes(pair,limit)||pair[0]!=intent_||pair[1]!=prepared_.pair[1]||
         !journal_.matches(intent_,limit)||!journal_.close(limit))return fail();
      if(!same_stage(stage)||!c::fixed_letter_absent(*root_)||!limit.live())return fail();
      result=pair;state_=State::intent_closed;return true;
    }catch(...){return fail();}
  }

  // Sole active intent consumption, exact once. Existing C3 transfer owner
  // is the only one acquiring the new share0 object. It will be handed
  // to the exact held native worker by the existing nine-role process
  // route; neither journal nor GUI receives a backing handle alias.
  bool reopen(FixedCarrierOutputTransfer& transfer,a::Directory& stage,
      HANDLE& extracted,TransferOutputSeal& reopened,const c::Deadline& limit)noexcept{
    if(state_!=State::live_unconsumed||!root_||extracted!=INVALID_HANDLE_VALUE)return fail();
    state_=State::unknown;
    try{
      if(!same_stage(stage)||!journal_.matches(intent_,limit)||!c::fixed_letter_absent(*root_)||
         !limit.live())return fail();
      if(!transfer.reopen_existing(backing_,prepared_.closed,extracted,reopened)||
         transfer.state()!=TransferOutputState::transferred||extracted==INVALID_HANDLE_VALUE||
         reopened.file!=prepared_.closed.file||reopened.profile!=prepared_.closed.profile||
         !b::contract_exact(reopened.contract)||!b::checkpoint_equal(reopened.checkpoint,prepared_.closed.checkpoint)||
         reopened.raw!=prepared_.closed.raw||!reopened.parent_closed||reopened.backing_closed||
         !same_stage(stage)||!journal_.matches(intent_,limit)||!c::fixed_letter_absent(*root_)||
         !limit.live())return fail();
      reopened_=reopened;state_=State::worker_transferred;return true;
    }catch(...){return fail();}
  }
  static Digest digest_octets(const c4::Digest& value)noexcept{
    Digest out{};for(std::size_t i=0;i<out.size();++i)out[i]=static_cast<std::byte>(value[i]);
    return out;
  }
  // Sole exact worker authority construction. Bind both canonical durable
  // record links to the existing held worker packet before HELLO, then
  // require its exact authority digest in final independently decoded trace.
  std::optional<c::Packet> worker_authority(c::Envelope& value,a::Directory& stage,
      const c::Deadline& limit)noexcept{
    if(state_!=State::worker_transferred||!root_){(void)fail();return {};}
    state_=State::unknown;
    try{
      const auto& seal=value.seal;
      if(value.role!=c::Role::authority||value.attempt!=attempt_||
         value.backing_path!=backing_.native()||value.stage_path!=stage.path().native()||
         value.selected_root!=static_cast<std::uint8_t>(root_->letter())||
         value.seed_sha!=prepared_.seed.sha256||seal.file!=reopened_.file||
         seal.profile!=reopened_.profile||!b::contract_exact(seal.contract)||
         !b::checkpoint_equal(seal.checkpoint,reopened_.checkpoint)||seal.raw!=reopened_.raw||
         seal.read_calls!=reopened_.read_calls||seal.read_bytes!=reopened_.read_bytes||
         seal.raw_pieces!=reopened_.raw_pieces||seal.logical_pieces!=reopened_.logical_pieces||
         seal.event_closes!=reopened_.event_closes||!seal.parent_closed||seal.backing_closed||
         w::nonzero(value.durable_intent)||w::nonzero(value.durable_prior)||value.durable_generation||
         !same_stage(stage)||!journal_.matches(intent_,limit)||!c::fixed_letter_absent(*root_)||
         !limit.live()){(void)fail();return {};}
      value.durable_intent=digest_octets(c4::full_link(intent_));
      value.durable_prior=digest_octets(c4::full_link(prepared_.pair[1]));
      value.durable_generation=2;
      const auto packet=c::encode(value);
      if(!packet||!w::nonzero(c::digest(*packet))||!same_stage(stage)||
         !journal_.matches(intent_,limit)||!c::fixed_letter_absent(*root_)||
         !limit.live()){(void)fail();return {};}
      worker_authority_=c::digest(*packet);state_=State::worker_authorized;return packet;
    }catch(...){(void)fail();return {};}
  }
  // Private to the fixed actual MountedSupervisor implementation, which
  // has already verified the full held worker terminal/trace, own mapping
  // removal, actual provider/native/guest/backing/cold/export and known
  // retirement; no public raw seal/Boolean permission. This additional
  // exact journal relation check is not itself proof of those operations.
  bool complete_after_verified_mount(a::Directory& stage,const TransferOutputSeal& retired,
      const c::TraceVerified& trace,const c::ColdComparison& compared,
      RetiredReceipt& result,const c::Deadline& limit)noexcept{
    if(state_!=State::worker_authorized||!root_)return fail();
    state_=State::unknown;
    try{
      const auto old=d::convert(prepared_.closed),now=d::convert(retired);
      const auto& meta=trace.meta;
      if(!old||!now||!d::expected_carrier(prepared_.anchor,retired)||!c4::observed_successor(*old,*now)||
         !trace.nonempty_writes||trace.nonempty_writes>c::trace_limit||!trace.intervals||
         !w::nonzero(trace.digest)||!w::nonzero(worker_authority_)||meta.authority!=worker_authority_||meta.attempt!=attempt_||
         meta.initial_sequence!=old->sequence||meta.initial_generation!=old->generation||
         meta.final_sequence!=now->sequence||meta.final_generation!=now->generation||
         now->sequence-old->sequence!=trace.nonempty_writes||
         now->generation-old->generation!=std::uint64_t{2}*trace.nonempty_writes||
         compared.raw!=retired.raw||compared.logical!=retired.checkpoint.logical||
         compared.pieces!=65||!compared.changed||!w::nonzero(compared.sha256)||
         !same_stage(stage)||!c::fixed_letter_absent(*root_)||!journal_.matches(intent_,limit)||
         !limit.live())return fail();
      const auto active=c4::evaluate(intent_,prepared_.pair[1],prepared_.anchor);
      const auto clean=c4::proposed_clean(active,*now);
      const auto bytes=clean?c4::encode(*clean):std::nullopt;
      if(!bytes)return fail();
      // The private shared publication itself requires the unknown
      // in-progress journal state, not the public live or recovered pair.
      // No new call may consume that intent after entering this boundary.
      if(!journal_.live_clean_candidate())return fail();
      journal_.hold();
      if(!journal_.publish_checked_clean(retired,limit))return fail();
      if(!journal_.commit_checked_clean(retired))return fail();
      std::array<c4::RecordBytes,2> pair{};
      if(!journal_.pair_bytes(pair,limit)||pair[0]!=intent_||pair[1]!=*bytes||
         !journal_.matches(*bytes,limit)||!same_stage(stage)||!c::fixed_letter_absent(*root_))return fail();
      for(const auto& row:journal_.counts())if(row.reads!=2||row.writes!=1||row.flushes!=1||row.event_closes!=3)
        return fail();
      if(!journal_.close(limit))return fail();
      if(!same_stage(stage)||!c::fixed_letter_absent(*root_)||!limit.live())return fail();
      RetiredReceipt candidate{retired,intent_,*bytes,trace.digest,compared.sha256,trace.nonempty_writes};
      result=candidate;state_=State::retired_closed;return true;
    }catch(...){return fail();}
  }
  bool same_stage(a::Directory& stage)const{
    return stage.repeat()&&backing_.parent_path()==stage.path()&&
        b::identity_match(stage.id(),prepared_.closed.file.parent);
  }
  static bool root_exact(const FixedCarrierLocalRoot& root)noexcept{
    return root.letter()==static_cast<wchar_t>(c::fixture_selected_root);
  }
  bool fail()noexcept{state_=State::unknown;journal_.hold();return false;}
  d::Journal journal_;
  State state_=State::fresh;
  PreparedReceipt prepared_{};
  TransferOutputSeal reopened_{};
  Digest worker_authority_{};
  c4::RecordBytes intent_{};
  std::array<c4::RecordBytes,2> refused_pair_{};
  w::Attempt attempt_{};
  std::optional<FixedCarrierLocalRoot> root_;
  fs::path backing_;
};

} // namespace flitzfs::detail::h10_c4c
