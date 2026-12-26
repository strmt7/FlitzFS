#pragma once
// Private synthetic H10 C4c actual preparation and recovery-only roles.
// Original owned expression only under the existing Flitz-NC notice.
// No provider or mounted volume in this header; exact native local ordinary
// compressed carrier/sidecar only in a held same-image fixture process.
#include "h10_c4c_journal_transport.hpp"
#include "h10_c4c_final_cold.hpp"

namespace flitzfs::detail::h10_c4c {
inline bool open_exact_seed(const std::shared_ptr<c::HeldRead>& seed,a::Directory& stage,
    const ipc::Envelope& command,const c::Deadline& limit) {
  return seed&&seed_stamp_admitted(command.seed_stamp)&&stage.repeat()&&
      seed->open(stage.path()/L"authored-empty-fixed.vhd",stage,limit,nullptr,&command.seed_stamp)&&
      seed->admitted()==command.seed_stamp&&seed->repeat()&&limit.live();
}
inline bool exact_seed_observation(const c::WholeObservation& actual,const ipc::Envelope& command)noexcept{
  return actual.sha256==command.seed_sha&&actual.pieces==65&&
      w::nonzero(actual.raw_blake3)&&w::nonzero(actual.footer);
}
inline ipc::Envelope process_report(const ipc::Envelope& command,const ipc::Packet& packet)noexcept{
  auto result=command;result.direction=ipc::Direction::terminal;
  result.command_join=ipc::digest(packet);result.flags=ipc::expected_flags(command.role,result.direction);
  return result;
}

class MountedPreparation final {
 public:
  static std::optional<ipc::Envelope> run(const ipc::Envelope& command,const ipc::Packet& packet,
      a::Directory& stage,const FixedCarrierLocalRoot& root,const c::Deadline& limit)noexcept{
    struct Attempt {
      std::shared_ptr<c::HeldRead> seed=std::make_shared<c::HeldRead>();
      std::shared_ptr<StoreByteIo> output;
      FixedCarrierOutputTransfer creator;
      MountedJournal journal;
    };
    std::unique_ptr<Attempt> attempt;
    auto refuse=[&]()noexcept->std::optional<ipc::Envelope>{
      if(attempt){if(attempt->seed)attempt->seed->hold();attempt->journal.hold();(void)attempt.release();}
      return {};
    };
    try{
      const auto canonical=ipc::encode(command);
      if(!canonical||*canonical!=packet)return {};
      if(command.role!=ipc::Role::prepare||command.direction!=ipc::Direction::command||
         !ipc::admitted(command)||root.letter()!=static_cast<wchar_t>(command.root)||
         !stage.repeat()||!root.distinct_path(stage.path().native())||!c::fixed_letter_absent(root)||
         !limit.live())return {};
      const auto backing=stage.path()/fs::path(d::backing_leaf);
      if(!root.distinct_path(backing.native())||!a::ordinary_local(backing)||!a::absent(backing))return {};
      attempt=std::make_unique<Attempt>();auto& source=attempt->seed;
      if(!open_exact_seed(source,stage,command,limit))return refuse();
      const auto initial=c::observe_whole(source,true);
      if(!initial||!exact_seed_observation(*initial,command)||source->calls()!=65||
         source->content_revision()!=1||!c::guest_model_sha(false)||!c::guest_model_sha(true))return refuse();
      const auto source_id=c::owner_token(c::backing_token(source->admitted().file));
      const StoreIdentity target_id=command.invocation;
      w::Attempt journal_nonce{};
      if(!w::nonzero(source_id)||source_id==target_id||!w::exact_random(journal_nonce)||
         journal_nonce==target_id||journal_nonce==source_id)return refuse();
      const auto destination=volume_file_destination(backing);
      if(destination.available_growth<c::capacity||destination.geometry.maximum_extent<c::capacity||
         !stage.repeat()||!source->repeat()||!c::fixed_letter_absent(root)||!limit.live())return refuse();
      attempt->output=new_volume_file(backing,b::contract,c::capacity,destination.volume_root);
      const FixedCarrierSeedBinding seed{source_id,source->content_revision(),c::image_data,
          initial->footer,initial->raw_blake3};
      const auto prior=source->calls();
      const auto admitted=FixedFileCarrier::provision_verified_seed(source,attempt->output,seed,target_id,c::limits,c::encoding);
      if(source->calls()-prior!=195||source->content_revision()!=1||
         admitted.seed_digest!=initial->raw_blake3||admitted.accepted.image!=target_id||
         admitted.accepted.data_bytes!=c::image_data||admitted.accepted.trailer!=initial->footer||
         attempt->output.use_count()!=1||!source->repeat()||!stage.repeat()||
         !c::fixed_letter_absent(root)||!limit.live())return refuse();
      TransferOutputSeal closed{};
      const TransferCheckpoint checkpoint{admitted.accepted,initial->raw_blake3,c::capacity};
      if(!attempt->creator.retire_prepared(attempt->output,backing,checkpoint,closed)||attempt->output||
         attempt->creator.state()!=TransferOutputState::retired||!closed.parent_closed||!closed.backing_closed||
         !b::identity_match(stage.id(),closed.file.parent)||!source->repeat()||!stage.repeat()||
         !c::fixed_letter_absent(root)||!limit.live())return refuse();
      PreparedReceipt prepared{};
      if(!attempt->journal.prepare(backing,stage,source,*initial,closed,d::octets(journal_nonce),root,prepared,limit)||
         attempt->journal.state()!=MountedJournal::State::prepared_closed||
         !prepared_receipt(prepared)||prepared.seed_stamp!=command.seed_stamp||source->calls()!=325||
         !source->repeat()||!stage.repeat())return refuse();
      const auto final=c::observe_whole(source,true);
      if(!final||final->raw_blake3!=initial->raw_blake3||final->sha256!=initial->sha256||
         final->footer!=initial->footer||final->pieces!=65||source->calls()!=390||
         source->bytes()!=6ULL*c::logical_extent||source.use_count()!=1||
         !source->repeat()||!stage.repeat()||!c::fixed_letter_absent(root)||!limit.live())return refuse();
      if(!source->close())return refuse();
      source.reset();
      if(!stage.repeat()||!c::fixed_letter_absent(root)||!limit.live())return refuse();
      auto report=process_report(command,packet);report.records=2;
      report.pair=prepared.pair;report.counts=attempt->journal.counts();
      if(!ipc::joined(command,packet,report))return refuse();
      attempt.reset();return report;
    }catch(...){return refuse();}
  }
};

class MountedRecovery final {
 public:
  static std::optional<ipc::Envelope> run(const ipc::Envelope& command,const ipc::Packet& packet,
      a::Directory& stage,const FixedCarrierLocalRoot& root,const c::Deadline& limit)noexcept{
    struct Attempt {
      std::shared_ptr<c::HeldRead> seed;
      MountedJournal mounted;
      d::Journal read_only;
    };
    std::unique_ptr<Attempt> attempt;
    auto refuse=[&]()noexcept->std::optional<ipc::Envelope>{
      if(attempt){if(attempt->seed)attempt->seed->hold();attempt->mounted.hold();
        attempt->read_only.hold();(void)attempt.release();}
      return {};
    };
    try{
      const auto canonical=ipc::encode(command);
      if(!canonical||*canonical!=packet)return {};
      if(command.direction!=ipc::Direction::command||command.role==ipc::Role::prepare||
         command.role==ipc::Role::controller||!ipc::admitted(command)||
         root.letter()!=static_cast<wchar_t>(command.root)||!stage.repeat()||
         !root.distinct_path(stage.path().native())||!c::fixed_letter_absent(root)||!limit.live())return {};
      const auto backing=stage.path()/fs::path(d::backing_leaf);
      if(!root.distinct_path(backing.native())||!a::ordinary_local(backing))return {};
      auto report=process_report(command,packet);
      attempt=std::make_unique<Attempt>();
      if(command.role==ipc::Role::leave_intent){
        const auto expected=ipc::prepared(command);
        if(!expected||!attempt->mounted.begin(backing,stage,*expected,command.invocation,root,limit)||
           !attempt->mounted.leave_intent_for_recovery(stage,report.pair,limit)||
           attempt->mounted.state()!=MountedJournal::State::intent_closed)return refuse();
        report.counts=attempt->mounted.counts();
      }else if(command.role==ipc::Role::refuse_writable){
        // Exact original trusted preparation from the active pair's
        // prior CLEAN1 and canonical BOOTSTRAP0. This same actual
        // writable admission route observes the persisted active pair.
        const auto intent=c4::decode(command.pair[0]),prior_clean=c4::decode(command.pair[1]);
        if(!intent||!prior_clean||intent->attempt==d::octets(command.invocation))return refuse();
        c4::Record bootstrap{};bootstrap.anchor=prior_clean->anchor;
        const auto boot=c4::encode(bootstrap);
        const auto closed=d::ipc::restore(*prior_clean);
        if(!boot||!closed)return refuse();
        PreparedReceipt expected{};expected.closed=*closed;expected.anchor=prior_clean->anchor;
        expected.pair={*boot,command.pair[1]};expected.seed_stamp=command.seed_stamp;
        expected.seed={closed->checkpoint.logical,command.seed_sha,closed->checkpoint.accepted.trailer,65};
        if(!prepared_receipt(expected)||attempt->mounted.begin(backing,stage,expected,command.invocation,root,limit)||
           !attempt->mounted.observed_refused_active(command.pair))return refuse();
        report.counts=attempt->mounted.counts();
        if(!stage.repeat()||!c::fixed_letter_absent(root)||!limit.live()||!ipc::joined(command,packet,report))return refuse();
        // Intentional isolated negative: both slot owners remain unknown,
        // zero carrier reopen/provider, no accepted close or later attempt.
        (void)attempt.release();return report;
      }else{
        const auto first=c4::decode(command.pair[0]),second=c4::decode(command.pair[1]);
        if(!first||!second)return refuse();
        const auto expected=c4::evaluate(command.pair[0],command.pair[1],second->anchor);
        if(!expected.latest()||!attempt->read_only.open_existing(stage.path(),second->anchor,d::Access::read_only,limit))return refuse();
        std::array<c4::RecordBytes,2> actual{};
        const auto terminal=c4::encode(*expected.latest());
        const auto closed=d::ipc::restore(*expected.latest());
        if(!terminal||!closed||!b::identity_match(stage.id(),closed->file.parent)||
           !attempt->read_only.pair_bytes(actual,limit)||actual!=command.pair||
           attempt->read_only.pair_state()!=expected.state()||
           !attempt->read_only.matches(*terminal,limit)||!stage.repeat()||!c::fixed_letter_absent(root)||
           !limit.live())return refuse();
        attempt->seed=std::make_shared<c::HeldRead>();auto& seed=attempt->seed;
        if(!open_exact_seed(seed,stage,command,limit))return refuse();
        const auto initial=c::observe_whole(seed,true);
        if(!initial||!exact_seed_observation(*initial,command)||seed->calls()!=65)return refuse();
        if(command.role==ipc::Role::verify_recovery){
          InitialCold cold;
          if(expected.state()!=c4::PairState::recovery_only||
             !cold.observe(backing,stage,seed,*initial,*closed,limit)||!cold.accepted()||cold.pieces()!=65||
             seed->calls()!=130)return refuse();
        }else if(command.role==ipc::Role::verify_clean){
          FinalCold cold;
          if(expected.state()!=c4::PairState::clean_candidate||
             !cold.observe(backing,stage,*closed,command.decoded_sha,limit)||!cold.accepted()||
             cold.pieces()!=65||seed->calls()!=65)return refuse();
        }else return refuse();
        const auto final=c::observe_whole(seed,true);
        const auto expected_calls=command.role==ipc::Role::verify_recovery?195U:130U;
        if(!final||final->raw_blake3!=initial->raw_blake3||final->sha256!=initial->sha256||
           final->footer!=initial->footer||final->pieces!=65||seed->calls()!=expected_calls||
           seed.use_count()!=1||!seed->repeat()||!attempt->read_only.matches(*terminal,limit)||
           !stage.repeat()||!c::fixed_letter_absent(root)||!limit.live()||!seed->close())return refuse();
        seed.reset();
        if(!attempt->read_only.close(limit))return refuse();
        report.counts=attempt->read_only.counts();
      }
      if(!stage.repeat()||!c::fixed_letter_absent(root)||!limit.live()||!ipc::joined(command,packet,report))return refuse();
      attempt.reset();return report;
    }catch(...){return refuse();}
  }
};
} // namespace flitzfs::detail::h10_c4c
