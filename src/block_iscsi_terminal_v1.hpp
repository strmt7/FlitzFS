#pragma once
// Original restricted in-process terminal owner, not a socket, login,
// external acknowledgment authority or complete iSCSI command implementation.
// Good local writes, enrolled B2 queries, fixed READs and selected true synchronous barriers.
#include "block_iscsi_write_bridge_v1.hpp"

namespace flitzfs::iscsi_write_bridge_v1 {
enum class TerminalStage {write,response,response_claimed,ping,ping_claimed,
  waiting_ack,credit,credit_claimed,fenced,data,data_claimed,closed};
enum class EmissionKind {response,ping,credit,data};
enum class Issued {not_ready,response,fenced,data};
enum class DiscoveryProfile {write_only,known_queries,known_queries_and_fixed_read,
  known_queries_fixed_read_and_synchronize,known_queries_fixed_read_sync_and_cache_query,
  known_queries_fixed_read_sync_cache_and_immutable_select};
enum class ResidualKind {none,overflow,underflow};
enum class Confirmed {refused,advanced,reopened,fenced};
enum class InputCode {need,burst,segment,ready,ack_need,ack_complete,busy,foreign,fault,fenced,closed};
struct TerminalIntake {InputCode code=InputCode::need;std::size_t consumed=0;};
struct Emission {
  Original original{};EmissionKind kind=EmissionKind::response;w::Frame frame;
};
// By-value diagnostics from the actually owned source and controlled frame
// acceptance. Not a second source completion, actual TCP send/receipt,
// or claim that a guest NTFS operation became durable.
struct TerminalEvidence {
  Original original{};
  b::Code source_code=b::Code::backend;
  std::uint32_t source_count=0;std::uint64_t source_sequence=0;
  std::uint32_t response_statsn=0,ping_ttt=UINT32_MAX;
  bool response_confirmed=false,ping_confirmed=false,ack_accepted=false,
       local_retired=false,credit_confirmed=false;
  std::optional<b::Discovery> discovery={};
  std::optional<b::AllocationReceipt> source_allocation={};
  std::uint32_t payload_planned=0,payload_confirmed=0,data_pdus_confirmed=0;
  ResidualKind residual_kind=ResidualKind::none;std::uint32_t residual_count=0;
  std::optional<FixedRead> fixed_read={};
  std::uint32_t data_sequences_confirmed=0;
  std::optional<SyncBarrier> sync={};
  std::optional<CacheQuery> cache_query={};
  std::optional<CacheSelect> cache_select={};
};
class Terminal final {
 public:
  Terminal(std::shared_ptr<StoreByteIo> backing,StoreIdentity identity,
           std::uint64_t epoch,std::uint32_t first_cmdsn,std::uint32_t first_statsn,
           DiscoveryProfile discovery=DiscoveryProfile::write_only):
    bridge_(checked_backing(std::move(backing),discovery),identity,epoch,first_cmdsn,first_statsn) {
      set_profile(discovery);
    }
  Terminal(const Terminal&)=delete;Terminal& operator=(const Terminal&)=delete;
  // Never create a new logical backing on this path. The original owner
  // minted this permit only after a normal local close. Consume it once.
  static std::unique_ptr<Terminal> reopen_local(b::ReopenPermit permit,std::uint64_t fresh_epoch,
      std::uint32_t first_cmdsn,std::uint32_t first_statsn,
      DiscoveryProfile discovery=DiscoveryProfile::write_only) noexcept {
    try{return std::unique_ptr<Terminal>(new Terminal(std::move(permit),fresh_epoch,
             first_cmdsn,first_statsn,discovery));}
    catch(...){return {};}
  }
  LocalCloseResult close_local() noexcept {
    if(stage_==TerminalStage::closed)return {LocalClose::already_closed,{}};
    if(stage_==TerminalStage::fenced)return {LocalClose::fenced,{}};
    if(stage_!=TerminalStage::write)return {LocalClose::busy,{}};
    // No original response/emission remains outstanding. The exact
    // previously accepted ACK and its final evidence are diagnostics only.
    if(original_ || emission_ || (evidence_ && (!accepted_ack_ ||
       !evidence_->response_confirmed || !evidence_->ping_confirmed ||
       !evidence_->ack_accepted || !evidence_->local_retired || !evidence_->credit_confirmed)) ||
       (!evidence_ && accepted_ack_)){
      fence();return {LocalClose::fenced,{}};
    }
    auto result=bridge_.close_local();
    if(result.code==LocalClose::closed && result.permit && bridge_.state()==State::closed){
      stage_=TerminalStage::closed;return result;
    }
    if(result.code==LocalClose::busy && !result.permit)return result;
    fence();return {LocalClose::fenced,{}};
  }
  TerminalStage stage() const noexcept{return stage_;}
  State write_stage() const noexcept{return bridge_.state();}
  bool locally_active() const noexcept{return bridge_.locally_active();}
  std::optional<Original> original() const noexcept{
    return original_?original_:bridge_.original();
  }
  std::uint64_t sequence() const noexcept{return bridge_.sequence();}
  std::uint64_t next_local() const noexcept{return bridge_.next_local();}
  std::uint32_t next_command() const noexcept{return bridge_.next_command();}
  std::uint32_t next_status() const noexcept{return bridge_.next_status();}
  // Last actually issued source, even after retirement or a later failed
  // intake. Its original key, not this accessor, determines its scope.
  std::optional<TerminalEvidence> evidence() const noexcept{return evidence_;}
  std::optional<w::Frame> accepted_ack() const noexcept{return accepted_ack_;}
  TerminalIntake feed(std::uint64_t epoch,In wire) noexcept {
    if(stage_==TerminalStage::closed)return {InputCode::closed,0};
    if(stage_==TerminalStage::fenced)return {InputCode::fenced,0};
    if(epoch!=bridge_.epoch_)return {InputCode::foreign,0};
    if(stage_==TerminalStage::waiting_ack)return acknowledgment(wire);
    // Closed credit stays closed even after actual local retirement. No
    // newly consumed bytes before controlled confirmation of its publication.
    if(stage_!=TerminalStage::write)return {InputCode::busy,0};
    const auto r=bridge_.feed(epoch,wire);
    switch(r.code) {
      case Received::need:return {InputCode::need,r.consumed};
      case Received::burst:return {InputCode::burst,r.consumed};
      case Received::segment:return {InputCode::segment,r.consumed};
      case Received::ready:return {InputCode::ready,r.consumed};
      case Received::busy:return {InputCode::busy,r.consumed};
      case Received::foreign:return {InputCode::foreign,r.consumed};
      case Received::fault:fence();return {InputCode::fault,r.consumed};
      case Received::fenced:fence();return {InputCode::fenced,r.consumed};
      case Received::closed:fence();return {InputCode::fault,r.consumed};
    }
    fence();return {InputCode::fault,r.consumed};
  }
  std::optional<Offer> take_offer(Original original) noexcept {
    if(stage_!=TerminalStage::write)return std::nullopt;
    return bridge_.take_offer(original);
  }
  bool confirm_offer(Original original,In independently_observed) noexcept {
    if(stage_!=TerminalStage::write)return false;
    const bool ok=bridge_.confirm_offer(original,independently_observed);
    if(bridge_.state()==State::fenced)fence();
    return ok;
  }
  Issued issue(Original original) noexcept {
    if(stage_!=TerminalStage::write || !bridge_.matches(original) ||
       bridge_.state()!=State::ready)return Issued::not_ready;
    original_=original;evidence_.reset();accepted_ack_.reset();
    // Bound a lifetime's non-recycled TTT space before actual issue. One
    // independent ping tag is needed after this specific local result.
    if(bridge_.ttt_next_==UINT32_MAX){fence();return Issued::fenced;}
    const auto prior_sequence=bridge_.sequence();
    if(!bridge_.issue(original)){fence();return Issued::fenced;}
    const auto source=bridge_.claim(original);
    if(!source){fence();return Issued::fenced;}
    evidence_=TerminalEvidence{original,source->code,source->transferred,
      source->sequence,bridge_.statsn_};
    if(bridge_.discovery_) {
      evidence_->discovery=bridge_.discovery_->kind;
      evidence_->source_allocation=source->allocation;
    }
    evidence_->fixed_read=bridge_.fixed_read_;
    evidence_->sync=bridge_.sync_;
    evidence_->cache_query=bridge_.cache_query_;
    evidence_->cache_select=bridge_.cache_select_;
    // Never turn a backend error, cancellation, short transfer, or
    // ambiguous actual source into a fabricated outward GOOD or sense.
    if(source->key!=original.local || source->code!=b::Code::good ||
       source->sequence!=bridge_.sequence()){
      fence();return Issued::fenced;
    }
    if(bridge_.cache_select_) {
      const auto& selected=*bridge_.cache_select_;
      const auto direction=selected.length?b::Direction::out:b::Direction::none;
      const b::DiscoveryPlan plan{selected.ten?b::Discovery::select10:b::Discovery::select6,
        direction,selected.length,0};
      if(bridge_.discovery_ || bridge_.fixed_read_ || bridge_.sync_ || bridge_.cache_query_ ||
         !selected.complete || selected.length>selected.parameters.size() ||
         selected.length!=original.expected || source->transferred!=selected.length ||
         source->sequence!=prior_sequence || source->allocation || !b::zeros(source->read_data) ||
         !b::zeros(std::span(selected.parameters).subspan(selected.length)) ||
         !b::unchanged_cache(plan,std::span(selected.parameters).first(selected.length))) {
        fence();return Issued::fenced;
      }
      // No response data, cache mutation or barrier. The actual B2
      // selected source verified the immutable list and current health.
    } else if(bridge_.sync_) {
      // Actual locally owned synchronize source has no Data-In or write
      // count. Code::good here is from Disk::synchronize; no invented
      // backing generation or physical barrier receipt in the Reply.
      if(bridge_.fixed_read_ || bridge_.discovery_ || original.expected ||
         source->transferred || source->allocation || !b::zeros(source->read_data)){
        fence();return Issued::fenced;
      }
    } else if(bridge_.fixed_read_) {
      if(bridge_.discovery_ || !project_fixed_read(original,*bridge_.fixed_read_,*source)){
        fence();return Issued::fenced;
      }
    } else if(!bridge_.discovery_) {
      // Unchanged exact write-only source admission.
      if(source->transferred!=original.expected || source->allocation ||
         !b::zeros(source->read_data)){
        fence();return Issued::fenced;
      }
    } else if(!project_query(original,*bridge_.discovery_,*source)){
      fence();return Issued::fenced;
    }
    if(evidence_->payload_planned) {
      if(!queue_data()){fence();return Issued::fenced;}
      return Issued::data;
    }
    if(!queue_response()){fence();return Issued::fenced;}
    return Issued::response;
  }
  std::optional<Emission> take(Original original,EmissionKind kind) noexcept {
    if(!matches(original) || !emission_ || emission_->kind!=kind)return std::nullopt;
    if(kind==EmissionKind::data && stage_==TerminalStage::data)
      stage_=TerminalStage::data_claimed;
    else if(kind==EmissionKind::response && stage_==TerminalStage::response)
      stage_=TerminalStage::response_claimed;
    else if(kind==EmissionKind::ping && stage_==TerminalStage::ping)
      stage_=TerminalStage::ping_claimed;
    else if(kind==EmissionKind::credit && stage_==TerminalStage::credit)
      stage_=TerminalStage::credit_claimed;
    else return std::nullopt;
    return emission_; // bounded separately owned value; no mutable escape
  }
  // Controlled observation is joined to the exact actual pending emission,
  // not free status/count/sequence input. Claim alone does not establish
  // delivery; explicit loss or contradiction never opens further credit.
  Confirmed confirm(Original original,EmissionKind kind,b::Observation observed,
                    In independently_observed) noexcept {
    if(!matches(original) || !emission_ || !evidence_ ||
       emission_->kind!=kind ||
       !((kind==EmissionKind::data && stage_==TerminalStage::data_claimed) ||
         (kind==EmissionKind::response && stage_==TerminalStage::response_claimed) ||
         (kind==EmissionKind::ping && stage_==TerminalStage::ping_claimed) ||
         (kind==EmissionKind::credit && stage_==TerminalStage::credit_claimed)))
      return Confirmed::refused;
    const auto raw=emission_->frame.wire();
    if(observed!=b::Observation::matched || raw.size()!=independently_observed.size() ||
       !std::equal(raw.begin(),raw.end(),independently_observed.begin())){
      fence();return Confirmed::fenced;
    }
    if(kind==EmissionKind::data) {
      const auto shape=next_data_shape();
      const auto h=emission_->frame.header();
      if(!shape || emission_->frame.opcode()!=0x25 ||
         emission_->frame.data().size()!=shape->length ||
         h[1]!=(shape->final?Byte{128}:Byte{}) ||
         Bridge::get32(h,36)!=evidence_->data_pdus_confirmed ||
         Bridge::get32(h,40)!=evidence_->payload_confirmed){
        fence();return Confirmed::fenced;
      }
      // Only an independently matched exact pending frame moves the
      // confirmed cursor. Sequence F does not itself settle the source.
      evidence_->payload_confirmed+=shape->length;
      ++evidence_->data_pdus_confirmed;
      if(shape->final)++evidence_->data_sequences_confirmed;
      const bool more=evidence_->payload_confirmed<evidence_->payload_planned;
      if(!(more?queue_data():queue_response())){fence();return Confirmed::fenced;}
      return Confirmed::advanced;
    }
    if(kind==EmissionKind::response) {
      evidence_->response_confirmed=true;++bridge_.statsn_; // only status consumes StatSN
      const auto ttt=bridge_.ttt_next_++; // preflight reserved capacity in issue
      evidence_->ping_ttt=ttt;
      if(!queue(EmissionKind::ping,terminal_header(0x20,UINT32_MAX,ttt,false),
                TerminalStage::ping)){
        fence();return Confirmed::fenced;
      }
      return Confirmed::advanced;
    }
    if(kind==EmissionKind::ping) {
      evidence_->ping_confirmed=true;
      emission_.reset();stage_=TerminalStage::waiting_ack;return Confirmed::advanced;
    }
    if(!evidence_->local_retired || !evidence_->ack_accepted ||
       bridge_.state()!=State::idle || bridge_.locally_active()){
      fence();return Confirmed::fenced;
    }
    evidence_->credit_confirmed=true;emission_.reset();original_.reset();
    stage_=TerminalStage::write;return Confirmed::reopened;
  }
  // Controlled missing terminal/partial ACK. No task-management PDU is
  // implemented. A late observation cannot undo the actual lower write.
  bool abandon(Original original) noexcept {
    if(stage_==TerminalStage::write || stage_==TerminalStage::fenced ||
       stage_==TerminalStage::closed || !matches(original))return false;
    fence();return true;
  }
 private:
  Terminal(b::ReopenPermit permit,std::uint64_t epoch,std::uint32_t first_cmdsn,
      std::uint32_t first_statsn,DiscoveryProfile discovery):
    bridge_(checked_permit(std::move(permit),discovery),epoch,first_cmdsn,first_statsn) {
    set_profile(discovery);
  }
  static void check_profile(DiscoveryProfile discovery) {
    // Reject invalid selection before the actual generic writer is created.
    if(discovery!=DiscoveryProfile::write_only && discovery!=DiscoveryProfile::known_queries &&
       discovery!=DiscoveryProfile::known_queries_and_fixed_read &&
       discovery!=DiscoveryProfile::known_queries_fixed_read_and_synchronize &&
       discovery!=DiscoveryProfile::known_queries_fixed_read_sync_and_cache_query &&
       discovery!=DiscoveryProfile::known_queries_fixed_read_sync_cache_and_immutable_select)
      throw std::runtime_error("block discovery profile");
  }
  static std::shared_ptr<StoreByteIo> checked_backing(std::shared_ptr<StoreByteIo> backing,
      DiscoveryProfile discovery) {
    check_profile(discovery);return backing;
  }
  static b::ReopenPermit checked_permit(b::ReopenPermit permit,DiscoveryProfile discovery) {
    check_profile(discovery);return permit;
  }
  void set_profile(DiscoveryProfile discovery) noexcept {
      bridge_.discovery_enabled_=discovery!=DiscoveryProfile::write_only;
      bridge_.fixed_read_enabled_=discovery==DiscoveryProfile::known_queries_and_fixed_read ||
        discovery==DiscoveryProfile::known_queries_fixed_read_and_synchronize ||
        discovery==DiscoveryProfile::known_queries_fixed_read_sync_and_cache_query ||
        discovery==DiscoveryProfile::known_queries_fixed_read_sync_cache_and_immutable_select;
      bridge_.sync_enabled_=discovery==DiscoveryProfile::known_queries_fixed_read_and_synchronize ||
        discovery==DiscoveryProfile::known_queries_fixed_read_sync_and_cache_query ||
        discovery==DiscoveryProfile::known_queries_fixed_read_sync_cache_and_immutable_select;
      bridge_.cache_query_enabled_=discovery==DiscoveryProfile::known_queries_fixed_read_sync_and_cache_query ||
        discovery==DiscoveryProfile::known_queries_fixed_read_sync_cache_and_immutable_select;
      bridge_.cache_select_enabled_=discovery==DiscoveryProfile::known_queries_fixed_read_sync_cache_and_immutable_select;
  }
  bool project_query(Original original,b::DiscoveryPlan plan,const b::Reply& source) noexcept {
    if(!evidence_ || source.transferred>b::discovery_cap ||
       !b::zeros(std::span(source.read_data).subspan(source.transferred)))return false;
    const bool cache=plan.kind==b::Discovery::cache6 || plan.kind==b::Discovery::cache10;
    if(cache!=evidence_->cache_query.has_value())return false;
    if(cache && evidence_->cache_query->ten!=(plan.kind==b::Discovery::cache10))return false;
    if(plan.kind==b::Discovery::ready) {
      if(original.expected || plan.allocation || plan.intrinsic ||
         source.transferred || source.allocation)return false;
    } else {
      if(!b::is_query(plan.kind) || plan.intrinsic>b::discovery_cap)return false;
      const auto count=(std::min)(plan.allocation,plan.intrinsic);
      const b::AllocationReceipt wanted{plan.allocation,plan.intrinsic,count,plan.allocation-count};
      if(source.transferred!=count ||
         source.allocation!=std::optional<b::AllocationReceipt>{wanted})return false;
    }
    return project_length(source.transferred,original.expected);
  }
  bool project_fixed_read(Original original,FixedRead plan,const b::Reply& source) noexcept {
    if(!evidence_ || !evidence_->fixed_read || evidence_->discovery ||
       plan.transfer>b::max_data || source.allocation ||
       source.transferred!=plan.transfer ||
       !b::zeros(std::span(source.read_data).subspan(source.transferred)))return false;
    return project_length(source.transferred,original.expected);
  }
  bool project_length(std::uint32_t presented,std::uint32_t expected) noexcept {
    if(!evidence_ || presented>b::max_data)return false;
    evidence_->payload_planned=(std::min)(presented,expected);
    if(presented>expected) {
      evidence_->residual_kind=ResidualKind::overflow;evidence_->residual_count=presented-expected;
    } else if(presented<expected) {
      evidence_->residual_kind=ResidualKind::underflow;evidence_->residual_count=expected-presented;
    }
    return true;
  }
  // One pending actual Data-In at a time: selected query <=64 B remains
  // one F frame. Fixed READ slices only retained actual local bytes; keep
  // DataSN task-global and F per bounded sequence, no A/S/status/StatSN.
  struct DataShape {std::uint32_t length;bool final;};
  static_assert(burst_cap%pdu_cap==0 && b::max_data%pdu_cap==0);
  std::optional<DataShape> next_data_shape() const noexcept {
    if(!evidence_ || !bridge_.result_ ||
       (evidence_->discovery.has_value()==evidence_->fixed_read.has_value()) ||
       !evidence_->payload_planned ||
       evidence_->payload_planned>(evidence_->fixed_read?b::max_data:b::discovery_cap) ||
       evidence_->payload_planned>bridge_.result_->transferred ||
       evidence_->payload_confirmed>=evidence_->payload_planned ||
       evidence_->data_pdus_confirmed>=b::max_data/pdu_cap ||
       evidence_->payload_confirmed!=evidence_->data_pdus_confirmed*pdu_cap ||
       evidence_->data_sequences_confirmed!=evidence_->payload_confirmed/burst_cap)
      return std::nullopt;
    const auto whole=evidence_->payload_planned-evidence_->payload_confirmed;
    const auto remaining=burst_cap-(evidence_->payload_confirmed%burst_cap);
    const auto n=(std::min)(pdu_cap,(std::min)(whole,remaining));
    return DataShape{n,n==whole || n==remaining};
  }
  bool queue_data() noexcept {
    const auto shape=next_data_shape();
    if(!original_ || !shape)return false;
    w::Header h{};h[0]=Byte{0x25};h[1]=shape->final?Byte{128}:Byte{};
    b::put(h,16,4,original_->itt);b::put(h,20,4,UINT32_MAX); // no supplied TTT
    b::put(h,28,4,bridge_.next_cmdsn_);
    b::put(h,32,4,bridge_.next_cmdsn_-UINT32_C(1));
    b::put(h,36,4,evidence_->data_pdus_confirmed);
    b::put(h,40,4,evidence_->payload_confirmed);
    auto frame=w::Frame::emit(outbound,h,std::span(bridge_.result_->read_data)
                              .subspan(evidence_->payload_confirmed,shape->length));
    if(!frame)return false;
    emission_=Emission{*original_,EmissionKind::data,std::move(*frame)};
    stage_=TerminalStage::data;return true;
  }
  bool queue_response() noexcept {
    if(!original_ || !evidence_ ||
       evidence_->payload_confirmed!=evidence_->payload_planned ||
       evidence_->payload_planned>b::max_data ||
       evidence_->data_pdus_confirmed!=(evidence_->payload_planned+pdu_cap-1)/pdu_cap ||
       evidence_->data_sequences_confirmed!=(evidence_->payload_planned+burst_cap-1)/burst_cap)
      return false;
    auto h=terminal_header(0x21,original_->itt,0,false);
    // Response=0, SCSI Status=0. Only observed Data-In counts in ExpDataSN;
    // R2T/Data-Out does not. Residual compares actual SPDTL with original EDTL.
    b::put(h,36,4,evidence_->data_pdus_confirmed);
    if(evidence_->residual_kind==ResidualKind::overflow)h[1]|=Byte{4};
    else if(evidence_->residual_kind==ResidualKind::underflow)h[1]|=Byte{2};
    b::put(h,44,4,evidence_->residual_count);
    return queue(EmissionKind::response,h,TerminalStage::response);
  }
  bool matches(Original original) const noexcept{return original_ && *original_==original;}
  w::Header terminal_header(unsigned opcode,std::uint32_t itt,std::uint32_t ttt,
                            bool open) const noexcept {
    w::Header h{};h[0]=static_cast<Byte>(opcode);h[1]=Byte{128};
    b::put(h,16,4,itt);b::put(h,20,4,ttt);b::put(h,24,4,bridge_.statsn_);
    b::put(h,28,4,bridge_.next_cmdsn_);
    b::put(h,32,4,open?bridge_.next_cmdsn_:bridge_.next_cmdsn_-UINT32_C(1));
    return h;
  }
  bool queue(EmissionKind kind,w::Header header,TerminalStage stage) noexcept {
    if(!original_)return false;
    auto frame=w::Frame::emit(outbound,header,{});
    if(!frame)return false;
    emission_=Emission{*original_,kind,std::move(*frame)};
    stage_=stage;return true;
  }
  TerminalIntake acknowledgment(In bytes) noexcept {
    // The SAME owned ingress receiver as the complete original write.
    // No second parser/stream, no rewriting incoming ExpStatSN to legacy.
    const auto got=bridge_.receiver_.feed(bytes);
    if(got.code==w::Code::need){
      bridge_.receiver_partial_=bridge_.receiver_partial_ || got.consumed!=0;
      return {InputCode::ack_need,got.consumed};
    }
    if(got.code!=w::Code::frame){fence();return {InputCode::fault,got.consumed};}
    bridge_.receiver_partial_=false;
    auto f=bridge_.receiver_.take();
    // In this closed-credit cohort, bytes co-present after the exact echo
    // precede any new credit publication. Do not retain them for a later
    // command under reopened credit; only the consumed prefix is reported.
    if(got.consumed!=bytes.size() || !f || !evidence_ || !original_ ||
       !evidence_->response_confirmed || !evidence_->ping_confirmed){
      fence();return {InputCode::fault,got.consumed};
    }
    const auto h=f->header();
    // Strict canonical zero-payload immediate echo; a general receiver
    // may accept other NOP forms/reserved bits, not in this narrow cohort.
    if(f->opcode()!=0 || h[0]!=Byte{64} || h[1]!=Byte{128} ||
       !b::zeros(h.subspan(2,2)) || !b::zeros(h.subspan(8,8)) ||
       !f->data().empty() || Bridge::get32(h,16)!=UINT32_MAX ||
       Bridge::get32(h,20)!=evidence_->ping_ttt ||
       Bridge::get32(h,24)!=bridge_.next_cmdsn_ ||
       Bridge::get32(h,28)!=bridge_.statsn_ || !b::zeros(h.subspan(32))){
      fence();return {InputCode::fault,got.consumed};
    }
    accepted_ack_=std::move(*f);evidence_->ack_accepted=true;
    // The echo acknowledges the status sequence; it supplies no backend
    // count or logical sequence. Use only our actual retained local result.
    const auto retired=bridge_.retire_source(*original_,b::Observation::matched,
      evidence_->source_code,evidence_->source_count,evidence_->source_sequence,
      evidence_->source_allocation);
    if(retired!=b::Retirement::retired){
      fence();return {InputCode::fault,got.consumed};
    }
    evidence_->local_retired=true;
    if(!queue(EmissionKind::credit,terminal_header(0x20,UINT32_MAX,UINT32_MAX,true),
              TerminalStage::credit)){
      fence();return {InputCode::fault,got.consumed};
    }
    return {InputCode::ack_complete,got.consumed};
  }
  void fence() noexcept {
    if(stage_==TerminalStage::fenced || stage_==TerminalStage::closed)return;
    if(bridge_.receiver_partial_){
      (void)bridge_.receiver_.end();bridge_.receiver_partial_=false;
    }
    if(const auto key=bridge_.original()) {
      if(bridge_.state()==State::held || bridge_.state()==State::claimed)
        (void)bridge_.cancel(*key); // actual local fence, never rollback
      else if(bridge_.state()!=State::fenced)bridge_.fence();
    }
    // If the local owner already retired, the outer credit still fences.
    // Its explicit receipt remains distinguishable from an unretired issue.
    stage_=TerminalStage::fenced;
  }
  Bridge bridge_;
  TerminalStage stage_=TerminalStage::write;
  std::optional<Original> original_;
  std::optional<TerminalEvidence> evidence_;
  std::optional<Emission> emission_;
  std::optional<w::Frame> accepted_ack_;
};
} // namespace flitzfs::iscsi_write_bridge_v1
