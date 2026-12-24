#pragma once
// Original restricted in-process write coverage bridge. No socket, login,
// actual iSCSI status/TMF/ack, authentication or external requester claim.
#include "block_iscsi_frame_v1.hpp"
#include "block_scsi_v1.hpp"

namespace flitzfs::iscsi_write_bridge_v1 {
namespace w=iscsi_frame_v1;
namespace b=block_v1;
using Byte=std::byte;
using In=std::span<const Byte>;
inline constexpr std::uint32_t burst_cap=16384,pdu_cap=8192,pdus_per_burst=32;
inline constexpr w::Policy inbound{w::Sender::initiator,w::Phase::full,
  w::Digest::crc32c,w::Digest::crc32c,pdu_cap};
inline constexpr w::Policy outbound{w::Sender::target,w::Phase::full,
  w::Digest::crc32c,w::Digest::crc32c,pdu_cap};
static_assert(burst_cap<=b::max_data && pdu_cap<=burst_cap);
enum class State {idle,offer,offer_claimed,collecting,ready,held,claimed,fenced,closed};
enum class Received {need,burst,segment,ready,busy,foreign,fault,fenced,closed};
// Trusted local control only; the move-only permit is the sole custody
// capability. This is not a protocol Logout or operating-system detach.
enum class LocalClose {closed,busy,fenced,already_closed};
struct LocalCloseResult {
  LocalClose code=LocalClose::fenced;
  std::optional<b::ReopenPermit> permit;
};
struct Intake {Received code=Received::need;std::size_t consumed=0;};
struct Original {
  std::uint64_t epoch=0;std::uint32_t itt=0,cmdsn=0,expected=0;
  b::Key local{};
  friend bool operator==(const Original&,const Original&)=default;
};
// A fixed READ CDB's actual bounded device-to-initiator transfer, distinct
// from the original iSCSI EDTL and from B2 CDB allocation receipts.
struct FixedRead {
  std::uint64_t lba=0;std::uint32_t sectors=0,transfer=0;bool sixteen=false;
  friend bool operator==(const FixedRead&,const FixedRead&)=default;
};
// Typed selected synchronous CDB original and actual normalized interval.
// Local backend executes a stronger whole-device barrier, not a range claim.
struct SyncBarrier {
  std::uint64_t lba=0;std::uint32_t requested=0,effective=0;bool sixteen=false;
  friend bool operator==(const SyncBarrier&,const SyncBarrier&)=default;
};
// Selected actual original MODE SENSE form/page-control/page/DBD; the
// independent CDB allocation receipt belongs to the same B2 query owner.
struct CacheQuery {
  bool ten=false,dbd=false;unsigned page=0,control=0;
  friend bool operator==(const CacheQuery&,const CacheQuery&)=default;
};
// Selected unchanged cache list. Retain the actual admitted form and
// complete collected parameter bytes, not a reconstruction from count.
struct CacheSelect {
  bool ten=false;std::uint32_t length=0;bool complete=false;
  std::array<Byte,28> parameters{};
  friend bool operator==(const CacheSelect&,const CacheSelect&)=default;
};
struct Offer {
  Original original{};std::uint32_t ttt=0,r2tsn=0,offset=0,length=0;
  w::Frame frame;
};
class Terminal;
class Bridge final {
 public:
  Bridge(std::shared_ptr<StoreByteIo> backing,StoreIdentity identity,
         std::uint64_t epoch,std::uint32_t first_cmdsn,std::uint32_t next_statsn):
    owner_(std::move(backing),identity,epoch),epoch_(epoch),next_cmdsn_(first_cmdsn),
    statsn_(next_statsn),receiver_(inbound) {}
  Bridge(const Bridge&)=delete;Bridge& operator=(const Bridge&)=delete;
  State state() const noexcept{return state_;}
  std::uint64_t sequence() const noexcept{return owner_.sequence();}
  std::uint64_t next_local() const noexcept{return owner_.next_serial();}
  std::uint32_t next_command() const noexcept{return next_cmdsn_;}
  std::uint32_t next_status() const noexcept{return statsn_;} // never sent status here
  std::uint32_t covered() const noexcept{return covered_;}
  bool locally_active() const noexcept{return original_.has_value();}
  std::optional<Original> original() const noexcept{return original_;}
  Intake feed(std::uint64_t epoch,In wire) noexcept {
    if(state_==State::closed)return {Received::closed,0};
    if(state_==State::fenced)return {Received::fenced,0};
    if(epoch!=epoch_)return {Received::foreign,0}; // synthetic source cohort only
    if(state_!=State::idle && state_!=State::collecting)return {Received::busy,0};
    const auto incoming=receiver_.feed(wire);
    if(incoming.code==w::Code::need) {
      receiver_partial_=receiver_partial_ || incoming.consumed!=0;
      return {Received::need,incoming.consumed};
    }
    if(incoming.code!=w::Code::frame){fence();return {Received::fault,incoming.consumed};}
    receiver_partial_=false;
    auto frame=receiver_.take();
    if(!frame){fence();return {Received::fault,incoming.consumed};}
    const auto result=state_==State::idle?command(std::move(*frame)):segment(*frame);
    if(result==Received::fault)fence();
    return {result,incoming.consumed};
  }
  std::optional<Offer> take_offer(Original original) noexcept {
    if(!matches(original) || state_!=State::offer || !offer_)return std::nullopt;
    state_=State::offer_claimed;return offer_;
  }
  // Controlled fixture's independently expected exact R2T bytes, not a
  // socket-send receipt or permission to authenticate an arbitrary peer.
  bool confirm_offer(Original original,In independently_observed) noexcept {
    if(!matches(original) || state_!=State::offer_claimed || !offer_)return false;
    const auto emitted=offer_->frame.wire();
    if(independently_observed.size()!=emitted.size() ||
       !std::equal(emitted.begin(),emitted.end(),independently_observed.begin())){
      fence();return false;
    }
    state_=State::collecting;return true;
  }
  // The actual owner is still collecting until genuine complete byte and
  // sequence coverage, then ready until this explicit local issue.
  bool issue(Original original) noexcept {
    if(!matches(original) || state_!=State::ready)return false;
    if(!owner_.execute(original.local)){fence();return false;}
    state_=State::held;return true;
  }
  bool cancel(Original original) noexcept {
    if(!matches(original) || state_==State::idle || state_==State::fenced ||
       state_==State::closed)return false;
    if(state_==State::held || state_==State::claimed) {
      // A late local cancellation cannot undo an issued mutation.
      (void)owner_.cancel(original.local);
      state_=State::fenced;retain_fenced();return false;
    }
    // A partial frame can still be in the local receiver. A cancelled
    // original must never leak that frame into the next task. Fence such
    // unfinished stream custody rather than pretending clean retirement.
    if(receiver_partial_){fence();return false;}
    if(!owner_.cancel(original.local)){fence();return false;}
    offer_.reset();ingress_.fill(Byte{});state_=State::held;return true;
  }
  std::optional<b::Reply> claim(Original original) noexcept {
    if(!matches(original) || state_!=State::held)return std::nullopt;
    result_=owner_.claim(original.local);
    if(!result_){fence();return std::nullopt;}
    state_=State::claimed;return result_;
  }
  std::optional<b::Reply> retained() const noexcept {
    return state_==State::fenced?result_:std::nullopt;
  }
  b::Retirement retire(Original original,b::Observation observed,b::Code code,
                       std::uint32_t count,std::uint64_t sequence) noexcept {
    return retire_source(original,observed,code,count,sequence,{});
  }
 private:
  friend class Terminal; // bounded, single-owner terminal extension only
  Bridge(b::ReopenPermit permit,std::uint64_t epoch,
         std::uint32_t first_cmdsn,std::uint32_t next_statsn):
    owner_(b::Owner::take_reopen_value(std::move(permit),epoch)),epoch_(epoch),
    next_cmdsn_(first_cmdsn),statsn_(next_statsn),receiver_(inbound) {}
  LocalCloseResult close_local() noexcept {
    if(state_==State::closed)return {LocalClose::already_closed,{}};
    if(state_==State::fenced || owner_.phase()==b::Phase::fenced){
      fence();return {LocalClose::fenced,{}};
    }
    if(state_!=State::idle || receiver_partial_)return {LocalClose::busy,{}};
    // Retired higher-level diagnostics may persist, but none of these
    // actual actionable roles or bounded ingress may remain live.
    if(owner_.phase()!=b::Phase::idle || original_ || command_frame_ ||
       offer_ || result_ || discovery_ || fixed_read_ || sync_ || cache_query_ ||
       cache_select_ || covered_ || !b::zeros(ingress_)){
      fence();return {LocalClose::fenced,{}};
    }
    if(receiver_.end()!=w::Code::closed){fence();return {LocalClose::fenced,{}};}
    auto permit=owner_.close_for_reopen();
    if(!permit || owner_.phase()!=b::Phase::closed){
      fence();return {LocalClose::fenced,{}};
    }
    state_=State::closed;
    return {LocalClose::closed,std::move(permit)};
  }
  // Only the owning Terminal may settle a query with its actual local
  // allocation receipt. The legacy public write-only method supplies none.
  b::Retirement retire_source(Original original,b::Observation observed,b::Code code,
      std::uint32_t count,std::uint64_t sequence,
      std::optional<b::AllocationReceipt> allocation) noexcept {
    if(!matches(original) || state_!=State::claimed || !result_)return b::Retirement::foreign;
    if(sequence!=result_->sequence || allocation!=result_->allocation)
      observed=b::Observation::contradictory;
    const auto reply=owner_.retire(original.local,observed,code,count,allocation);
    if(reply!=b::Retirement::retired){state_=State::fenced;return b::Retirement::fenced;}
    original_.reset();command_frame_.reset();offer_.reset();result_.reset();discovery_.reset();fixed_read_.reset();sync_.reset();cache_query_.reset();cache_select_.reset();
    ingress_.fill(Byte{});covered_=0;state_=State::idle;return reply;
  }
  bool matches(Original original) const noexcept{return original_ && *original_==original;}
  static std::uint32_t get32(In h,std::size_t at) noexcept {
    return static_cast<std::uint32_t>(b::get(h,at,4));
  }
  Received command(w::Frame frame) noexcept {
    const auto h=frame.header();
    if(cache_select_enabled_ && (h[1]==Byte{0xa1} || h[1]==Byte{0x81}) &&
       (h[32]==Byte{0x15} || h[32]==Byte{0x55}))
      return cache_select_command(std::move(frame));
    if(sync_enabled_ && h[1]==Byte{0x81} && (h[32]==Byte{0x35} || h[32]==Byte{0x91}))
      return synchronize_command(std::move(frame));
    if(fixed_read_enabled_ && (h[1]==Byte{0xc1} || h[1]==Byte{0x81}) &&
       (h[32]==Byte{0x28} || h[32]==Byte{0x88}))
      return fixed_read_command(std::move(frame));
    if(discovery_enabled_ && (h[1]==Byte{0xc1} || h[1]==Byte{0x81}))
      return discovery_command(std::move(frame));
    // Exact known single-LUN write profile: no immediate/unsolicited input,
    // bidi, read, generic external UNMAP or management commands here.
    if(frame.opcode()!=1 || (w::octet(h[0])&64U) || h[1]!=Byte{0xa1} ||
       !frame.data().empty() || !b::zeros(h.subspan(8,8)) ||
       get32(h,16)==UINT32_MAX || get32(h,24)!=next_cmdsn_ ||
       get32(h,28)!=statsn_)return Received::fault;
    const auto op=w::octet(h[32]);
    if(op!=0x2a && op!=0x8a)return Received::fault;
    const auto cdb_size=op==0x2a?10U:16U;
    if(!b::zeros(h.subspan(32+cdb_size)))return Received::fault;
    const auto expected=get32(h,20);
    const auto bytes=h.subspan(32,cdb_size);
    const auto parsed=b::parse(bytes,b::Direction::out,expected);
    if(!expected || parsed.code!=b::Code::good || parsed.command.op!=b::Op::write)
      return Received::fault;
    const b::Key local{epoch_,owner_.next_serial()};
    if(owner_.begin(local,bytes,b::Direction::out,expected)!=b::Start::reserved)
      return Received::fault;
    // A real reservation exists even if the expected local phase fails.
    // Retain original before classifying such a contradictory result.
    original_=Original{epoch_,get32(h,16),next_cmdsn_,expected,local};
    command_frame_=std::move(frame);++next_cmdsn_; // uint32 modular
    if(owner_.phase()!=b::Phase::collecting)return Received::fault;
    covered_=0;r2tsn_=0;result_.reset();ingress_.fill(Byte{});
    return make_offer()?Received::burst:Received::fault;
  }
  // Selected read-only B2 queries on this same actual
  // owner and receiver. Original EDTL is NOT the local CDB allocation.
  Received discovery_command(w::Frame frame) noexcept {
    const auto h=frame.header();
    if(!discovery_enabled_ || frame.opcode()!=1 || (w::octet(h[0])&64U) ||
       !frame.data().empty() || !b::zeros(h.subspan(8,8)) ||
       get32(h,16)==UINT32_MAX || get32(h,24)!=next_cmdsn_ ||
       get32(h,28)!=statsn_)return Received::fault;
    const auto op=w::octet(h[32]);
    unsigned cdb_size=0;std::uint32_t allocation=0;
    switch(op) {
      case 0x00:cdb_size=6;break;
      case 0x12:cdb_size=6;allocation=static_cast<std::uint32_t>(b::get(h,35,2));break;
      case 0x25:cdb_size=10;allocation=8;break;
      case 0x9e:cdb_size=16;allocation=get32(h,42);break;
      case 0xa0:cdb_size=12;allocation=get32(h,38);break;
      case 0x1a:
        if(!cache_query_enabled_)return Received::fault;
        cdb_size=6;allocation=w::octet(h[36]);break;
      case 0x5a:
        if(!cache_query_enabled_)return Received::fault;
        cdb_size=10;allocation=static_cast<std::uint32_t>(b::get(h,39,2));break;
      default:return Received::fault; // ordinary READ, selects and other CDBs separate
    }
    const auto expected=get32(h,20);
    const auto direction=allocation?b::Direction::in:b::Direction::none;
    if((h[1]!=Byte{0xc1} &&
        (h[1]!=Byte{0x81} || allocation || expected)) ||
       (op==0x00 && expected) || !b::zeros(h.subspan(32+cdb_size)))
      return Received::fault;
    const auto cdb=h.subspan(32,cdb_size);
    const auto parsed=b::parse_discovery(cdb,direction,allocation);
    if(parsed.code!=b::Code::good ||
       (!b::is_query(parsed.plan.kind) && parsed.plan.kind!=b::Discovery::ready))
      return Received::fault;
    const b::Key local{epoch_,owner_.next_serial()};
    if(owner_.begin_discovery(local,0,cdb,direction,allocation)!=b::Start::reserved)
      return Received::fault;
    original_=Original{epoch_,get32(h,16),next_cmdsn_,expected,local};
    if(parsed.plan.kind==b::Discovery::cache6 || parsed.plan.kind==b::Discovery::cache10)
      cache_query_=CacheQuery{op==0x5a,(w::octet(cdb[1])&8U)!=0,
        w::octet(cdb[2])&63U,w::octet(cdb[2])>>6U};
    command_frame_=std::move(frame);++next_cmdsn_;
    discovery_=parsed.plan;
    if(owner_.phase()!=b::Phase::ready)return Received::fault;
    covered_=0;r2tsn_=0;result_.reset();ingress_.fill(Byte{});state_=State::ready;
    return Received::ready;
  }
  // The only selected immutable MODE SELECT profile. Local exact CDB
  // allocation equals original EDTL, with no silent short or excess input.
  Received cache_select_command(w::Frame frame) noexcept {
    const auto h=frame.header();
    if(!cache_select_enabled_ || frame.opcode()!=1 || (w::octet(h[0])&64U) ||
       !frame.data().empty() || !b::zeros(h.subspan(8,8)) ||
       get32(h,16)==UINT32_MAX || get32(h,24)!=next_cmdsn_ ||
       get32(h,28)!=statsn_)return Received::fault;
    const bool ten=h[32]==Byte{0x55};
    if(!ten && h[32]!=Byte{0x15})return Received::fault;
    const auto cdb_size=ten?10U:6U;
    if(!b::zeros(h.subspan(32+cdb_size)))return Received::fault;
    const auto allocation=static_cast<std::uint32_t>(b::get(h,ten?39U:36U,ten?2U:1U));
    const auto expected=get32(h,20);
    if(allocation>28 || allocation!=expected ||
       h[1]!=(allocation?Byte{0xa1}:Byte{0x81}))return Received::fault;
    const auto cdb=h.subspan(32,cdb_size);
    const auto direction=allocation?b::Direction::out:b::Direction::none;
    const auto parsed=b::parse_discovery(cdb,direction,allocation);
    if(parsed.code!=b::Code::good || parsed.plan.kind!=(ten?b::Discovery::select10:b::Discovery::select6))
      return Received::fault;
    const b::Key local{epoch_,owner_.next_serial()};
    if(owner_.begin_discovery(local,0,cdb,direction,allocation)!=b::Start::reserved)
      return Received::fault;
    original_=Original{epoch_,get32(h,16),next_cmdsn_,expected,local};
    cache_select_=CacheSelect{ten,allocation,allocation==0,{}};
    command_frame_=std::move(frame);++next_cmdsn_;
    covered_=0;r2tsn_=0;result_.reset();ingress_.fill(Byte{});
    if(allocation) {
      if(owner_.phase()!=b::Phase::collecting)return Received::fault;
      return make_offer()?Received::burst:Received::fault;
    }
    if(owner_.phase()!=b::Phase::ready)return Received::fault;
    state_=State::ready;return Received::ready;
  }
  // Sole new selected fixed READ10/16 route. A CDB count, not the peer's
  // EDTL, determines actual local transfer and bounded actual Owner input.
  Received fixed_read_command(w::Frame frame) noexcept {
    const auto h=frame.header();
    if(!fixed_read_enabled_ || frame.opcode()!=1 || (w::octet(h[0])&64U) ||
       !frame.data().empty() || !b::zeros(h.subspan(8,8)) ||
       get32(h,16)==UINT32_MAX || get32(h,24)!=next_cmdsn_ ||
       get32(h,28)!=statsn_)return Received::fault;
    const bool sixteen=h[32]==Byte{0x88};
    if(!sixteen && h[32]!=Byte{0x28})return Received::fault;
    const auto cdb_size=sixteen?16U:10U;
    if(!b::zeros(h.subspan(32+cdb_size)))return Received::fault;
    const auto cdb=h.subspan(32,cdb_size);
    const auto sectors=b::get(cdb,sixteen?10U:7U,sixteen?4U:2U);
    if(sectors>b::max_data/b::sector)return Received::fault;
    const auto transfer=static_cast<std::uint32_t>(sectors*b::sector);
    const auto expected=get32(h,20);
    const auto direction=transfer?b::Direction::in:b::Direction::none;
    if(h[1]!=Byte{0xc1} &&
       (h[1]!=Byte{0x81} || transfer || expected))return Received::fault;
    const auto parsed=b::parse(cdb,direction,transfer);
    if(parsed.code!=b::Code::good || parsed.command.op!=b::Op::read ||
       parsed.command.transfer!=transfer)return Received::fault;
    const b::Key local{epoch_,owner_.next_serial()};
    if(owner_.begin(local,cdb,direction,transfer)!=b::Start::reserved)
      return Received::fault;
    original_=Original{epoch_,get32(h,16),next_cmdsn_,expected,local};
    command_frame_=std::move(frame);++next_cmdsn_;
    fixed_read_=FixedRead{parsed.command.range.start,static_cast<std::uint32_t>(sectors),
                          transfer,sixteen};
    if(owner_.phase()!=b::Phase::ready)return Received::fault;
    covered_=0;r2tsn_=0;result_.reset();ingress_.fill(Byte{});state_=State::ready;
    return Received::ready;
  }
  // No data, no IMMED, exact local ready source. Never reinterpret
  // a zero-data write, discovery query or missing callback as a barrier.
  Received synchronize_command(w::Frame frame) noexcept {
    const auto h=frame.header();
    if(!sync_enabled_ || frame.opcode()!=1 || (w::octet(h[0])&64U) ||
       h[1]!=Byte{0x81} || !frame.data().empty() || !b::zeros(h.subspan(8,8)) ||
       get32(h,16)==UINT32_MAX || get32(h,20)!=0 ||
       get32(h,24)!=next_cmdsn_ || get32(h,28)!=statsn_)return Received::fault;
    const bool sixteen=h[32]==Byte{0x91};
    if(!sixteen && h[32]!=Byte{0x35})return Received::fault;
    const auto cdb_size=sixteen?16U:10U;
    if(!b::zeros(h.subspan(32+cdb_size)))return Received::fault;
    const auto cdb=h.subspan(32,cdb_size);
    const auto parsed=b::parse(cdb,b::Direction::none,0);
    if(parsed.code!=b::Code::good || parsed.command.op!=b::Op::synchronize ||
       parsed.command.transfer || parsed.command.range.count>b::blocks)
      return Received::fault;
    const auto requested=static_cast<std::uint32_t>(b::get(cdb,sixteen?10U:7U,sixteen?4U:2U));
    const b::Key local{epoch_,owner_.next_serial()};
    if(owner_.begin(local,cdb,b::Direction::none,0)!=b::Start::reserved)
      return Received::fault;
    original_=Original{epoch_,get32(h,16),next_cmdsn_,0,local};
    command_frame_=std::move(frame);++next_cmdsn_;
    sync_=SyncBarrier{parsed.command.range.start,requested,
      static_cast<std::uint32_t>(parsed.command.range.count),sixteen};
    if(owner_.phase()!=b::Phase::ready)return Received::fault;
    covered_=0;r2tsn_=0;result_.reset();ingress_.fill(Byte{});state_=State::ready;
    return Received::ready;
  }
  bool make_offer() noexcept {
    if(!original_ || covered_>=original_->expected || ttt_next_==UINT32_MAX)return false;
    const auto n=(std::min)(burst_cap,original_->expected-covered_);
    const auto ttt=ttt_next_++;
    w::Header h{};h[0]=Byte{0x31};h[1]=Byte{128};
    b::put(h,16,4,original_->itt);b::put(h,20,4,ttt);b::put(h,24,4,statsn_);
    b::put(h,28,4,next_cmdsn_);b::put(h,32,4,next_cmdsn_-UINT32_C(1));
    b::put(h,36,4,r2tsn_);b::put(h,40,4,covered_);b::put(h,44,4,n);
    auto emitted=w::Frame::emit(outbound,h,{});
    if(!emitted)return false;
    offer_=Offer{*original_,ttt,r2tsn_,covered_,n,std::move(*emitted)};
    datasn_=0;state_=State::offer;return true;
  }
  Received segment(const w::Frame& frame) noexcept {
    if(!original_ || !offer_ || frame.opcode()!=5)return Received::fault;
    const auto h=frame.header();const auto data=frame.data();
    const auto final=(w::octet(h[1])&128U)!=0;
    if((w::octet(h[1])&127U) || !b::zeros(h.subspan(8,8)) ||
       get32(h,16)!=original_->itt || get32(h,20)!=offer_->ttt ||
       get32(h,28)!=statsn_ || get32(h,36)!=datasn_ || datasn_>=pdus_per_burst ||
       get32(h,40)!=covered_ || covered_<offer_->offset ||
       covered_>original_->expected || covered_-offer_->offset>offer_->length)
      return Received::fault;
    const auto remaining=offer_->length-(covered_-offer_->offset);
    if(data.size()>remaining || data.size()>original_->expected-covered_ ||
       (final && data.size()!=remaining))return Received::fault;
    if(!data.empty())std::copy(data.begin(),data.end(),ingress_.begin()+covered_);
    covered_+=static_cast<std::uint32_t>(data.size());++datasn_;
    // DataSN and F are per real R2T sequence. A legal empty PDU consumes
    // sequence ordinal but no logical bytes; full bytes alone are not final.
    if(!final)return Received::segment;
    if(covered_!=original_->expected){++r2tsn_;return make_offer()?Received::burst:Received::fault;}
    offer_.reset();
    std::uint32_t offset=0,ordinal=0;
    while(offset<covered_) {
      const auto n=(std::min)(std::uint32_t(b::max_segment),covered_-offset);
      if(!owner_.feed(original_->local,ordinal,offset,std::span(ingress_).subspan(offset,n),
                      offset+n==covered_))return Received::fault;
      offset+=n;++ordinal;
    }
    if(owner_.phase()!=b::Phase::ready)return Received::fault;
    if(cache_select_) {
      if(cache_select_->complete || cache_select_->length!=covered_ ||
         covered_>cache_select_->parameters.size())return Received::fault;
      std::copy_n(ingress_.begin(),covered_,cache_select_->parameters.begin());
      cache_select_->complete=true;
    }
    ingress_.fill(Byte{});state_=State::ready;return Received::ready;
  }
  void retain_fenced() noexcept {
    if(original_) {
      if(const auto r=owner_.retained_on_fence(original_->local))result_=r;
      else if(owner_.phase()==b::Phase::held)result_=owner_.claim(original_->local);
    }
    offer_.reset();ingress_.fill(Byte{});
  }
  void fence() noexcept {
    if(state_==State::closed)return;
    if(original_ && (owner_.phase()==b::Phase::collecting || owner_.phase()==b::Phase::ready))
      (void)owner_.cancel(original_->local);
    if(receiver_partial_){(void)receiver_.end();receiver_partial_=false;}
    state_=State::fenced;retain_fenced();
  }
  b::Owner owner_;
  const std::uint64_t epoch_;
  std::uint32_t next_cmdsn_,statsn_,ttt_next_=1,r2tsn_=0,datasn_=0,covered_=0;
  w::Receiver receiver_;
  // A bounded extra whole-payload ingress copy is deliberate for the proof.
  // An actual product may later optimize only after measured exact equality.
  std::array<Byte,b::max_data> ingress_{};
  bool receiver_partial_=false;State state_=State::idle;
  std::optional<Original> original_;
  std::optional<w::Frame> command_frame_;
  std::optional<Offer> offer_;
  std::optional<b::Reply> result_;
  bool discovery_enabled_=false,fixed_read_enabled_=false,sync_enabled_=false,
       cache_query_enabled_=false,cache_select_enabled_=false; // legacy Bridge remains write-only
  std::optional<b::DiscoveryPlan> discovery_;
  std::optional<FixedRead> fixed_read_;
  std::optional<SyncBarrier> sync_;
  std::optional<CacheQuery> cache_query_;
  std::optional<CacheSelect> cache_select_;
};
} // namespace flitzfs::iscsi_write_bridge_v1
