#pragma once
// Original restricted in-process authority proof. No socket, credential,
// crypto, policy, protocol activation, StoreByteIo, or mutable backing.
#include "block_iscsi_controlled_login_v1.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace flitzfs::iscsi_controlled_authority_v1 {
using Id=std::uint64_t;
enum class RoleKind {naming,endpoint,initiator,transport,verifier,outbound,backing};
struct Role {
  const RoleKind kind;const Id identity;
};
template<class T> bool live(const std::shared_ptr<T>& p) noexcept {
  return bool(p)&&p.use_count()>0;
}
template<class A,class B> bool same(const std::shared_ptr<A>& a,const std::shared_ptr<B>& b) noexcept {
  return live(a)&&live(b)&&static_cast<const void*>(a.get())==static_cast<const void*>(b.get())&&
    !a.owner_before(b)&&!b.owner_before(a);
}
template<class A,class B> bool separate(const std::shared_ptr<A>& a,const std::shared_ptr<B>& b) noexcept {
  return live(a)&&live(b)&&static_cast<const void*>(a.get())!=static_cast<const void*>(b.get())&&
    (a.owner_before(b)||b.owner_before(a));
}
enum class Phase {transport,initiator_proof,target_proof,backing_ready,final_sent,peer_progress,
                  controlled_complete,fenced};
inline constexpr std::array<Phase,6> request_phases{
  Phase::transport,Phase::initiator_proof,Phase::target_proof,
  Phase::backing_ready,Phase::final_sent,Phase::peer_progress};
inline constexpr std::array<Phase,6> request_successors{
  Phase::initiator_proof,Phase::target_proof,Phase::backing_ready,
  Phase::final_sent,Phase::peer_progress,Phase::controlled_complete};
constexpr std::optional<std::size_t> checked_phase_index(Phase phase,std::uint32_t observations) noexcept {
  if(observations>=request_phases.size())return std::nullopt;
  const auto index=static_cast<std::size_t>(observations);
  return phase==request_phases[index]?std::optional<std::size_t>{index}:std::nullopt;
}
constexpr std::optional<Phase> checked_phase_successor(Phase phase,std::uint32_t observations) noexcept {
  const auto index=checked_phase_index(phase,observations);
  return index?std::optional<Phase>{request_successors[*index]}:std::nullopt;
}
enum class Suite {unqualified,selected_encrypted_mutual};
enum class Direction {initiator,target};
struct Connection {
  // Opaque fixture identities. Not native handles, a routable address,
  // assigned IQN, actual token, session ID or externally usable port.
  Id endpoint{},socket{},peer{},target{},policy{};
  friend bool operator==(const Connection&,const Connection&)=default;
};
struct Epoch {
  Id generation{};
  Connection connection{};
  Id inbound_sa{},outbound_sa{};
  Suite suite=Suite::unqualified;
  bool secured=false,encrypted=false,peer_bound=false,target_bound=false,loopback=false;
  friend bool operator==(const Epoch&,const Epoch&)=default;
};
struct Enrollment {
  const std::array<std::shared_ptr<const Role>,7> roles;
  const Id generation;
  const Connection connection;
  const Id backing_identity,backing_sequence;
  const std::uint32_t first_cmdsn,next_statsn;
  const std::uint16_t tsih;
  const std::array<std::byte,48> expected_final; // synthetic owned observation, not real protocol PDU
};
class Port;
struct Original {
  std::shared_ptr<const Enrollment> enrollment;
  std::shared_ptr<const Port> port;
  Phase phase=Phase::transport;
  std::uint32_t ordinal=0;
};
inline bool joins(const Original& a,const Original& b) noexcept {
  return same(a.enrollment,b.enrollment)&&same(a.port,b.port)&&a.phase==b.phase&&a.ordinal==b.ordinal;
}
struct TransportRecord {Epoch epoch{};};
struct DirectionRecord {
  Epoch epoch{};
  Direction direction=Direction::initiator;
  Id principal{},challenge{},verification{};
  bool policy_admitted=false,matched=false;
};
struct BackingRecord {
  Epoch epoch{};
  Id identity{},sequence{};
  std::uint32_t owners{};
  bool selected_healthy=false,already_present=false,active_task=false;
};
struct SendRecord {
  Epoch epoch{};
  std::uint32_t command{},next_status{};
  std::uint16_t tsih{};
  bool locally_complete=false,whole=false;
  std::array<std::byte,48> observed{};
};
struct PeerRecord {
  Epoch epoch{};
  std::uint32_t command{},expected_status{};
  std::uint16_t tsih{};
  bool valid_progression=false;
};
using Body=std::variant<TransportRecord,DirectionRecord,BackingRecord,SendRecord,PeerRecord>;
struct Record {Original original{};Body body{};};
// Installed controlled producer; a fixture stages each independent record.
// There is no native adapter or arbitrary callback-based activation authority.
class Port {
public:
  virtual ~Port()=default;
  virtual std::optional<Record> take(const Original&) noexcept=0;
};
struct ControlledReceipt {
  Id generation{},backing_identity{},backing_sequence{};
  std::uint32_t next_command{},next_status{},observations{};
};
// ControlledReceipt is diagnostic only; not derived from an actual B4a model
// final, not convertible into a storage or session capability.
static_assert(!std::is_constructible_v<ControlledReceipt,iscsi_controlled_login_v1::ControlledFinal>);
enum class Result {foreign,advanced,complete,fenced};
class Join final {
public:
  using Ports=std::array<std::shared_ptr<Port>,6>;
  static_assert(std::tuple_size_v<Ports> == request_phases.size());
  static_assert(request_phases.size()==request_successors.size());
  Join(std::shared_ptr<const Enrollment> e,Ports ports) noexcept:
    enrollment_(std::move(e)),ports_(std::move(ports)) {
    if(!live(enrollment_)){fence();return;}
    const auto& x=*enrollment_;
    if(!x.generation||!x.connection.endpoint||!x.connection.socket||!x.connection.peer||
       !x.connection.target||x.connection.peer==x.connection.target||!x.connection.policy||
       !x.backing_identity||!x.backing_sequence||!x.tsih){fence();return;}
    for(std::size_t i=0;i<x.roles.size();++i){
      const auto& a=x.roles[i];
      if(!separate(enrollment_,a)||a->kind!=static_cast<RoleKind>(i)||!a->identity){fence();return;}
      for(std::size_t j=0;j<i;++j){
        if(!separate(a,x.roles[j])||a->identity==x.roles[j]->identity){fence();return;}
      }
      for(const auto& port:ports_)if(!separate(a,port)){fence();return;}
    }
    if(x.connection.target!=x.roles[0]->identity||x.connection.endpoint!=x.roles[1]->identity||
       x.connection.peer!=x.roles[2]->identity||x.connection.socket!=x.roles[3]->identity||
       x.backing_identity!=x.roles[6]->identity){fence();return;}
    for(std::size_t i=0;i<ports_.size();++i){
      if(!separate(enrollment_,ports_[i])){fence();return;}
      for(std::size_t j=0;j<i;++j)if(!separate(ports_[i],ports_[j])){fence();return;}
    }
  }
  Join(const Join&)=delete;Join& operator=(const Join&)=delete;
  Phase phase() const noexcept{return phase_;}
  std::uint32_t observations() const noexcept{return observations_;}
  std::optional<Original> next() const noexcept {
    const auto index=checked_phase_index(phase_,observations_);
    if(!index||*index>=ports_.size())return std::nullopt;
    return Original{enrollment_,ports_[*index],phase_,observations_+1U};
  }
  std::optional<ControlledReceipt> receipt() const noexcept {
    return phase_==Phase::controlled_complete&&observations_==request_phases.size()?receipt_:std::nullopt;
  }
  Result advance(const Original& request) noexcept {
    if(!same(enrollment_,request.enrollment))return Result::foreign;
    if(phase_==Phase::fenced)return Result::fenced;
    if(active_){fence();return Result::fenced;}
    const auto index=checked_phase_index(phase_,observations_);
    const auto successor=checked_phase_successor(phase_,observations_);
    if(!index||*index>=ports_.size()||!successor){fence();return Result::fenced;}
    const auto expected=next();
    if(!expected||!joins(*expected,request)){fence();return Result::fenced;}
    Guard guard(*this);
    const auto actual=ports_[*index]->take(*expected);
    if(phase_==Phase::fenced||checked_phase_index(phase_,observations_)!=index||
       !actual||!joins(actual->original,*expected)||!admit(actual->body)){
      fence();return Result::fenced;
    }
    ++observations_;
    phase_=*successor;
    if(phase_==Phase::controlled_complete){
      if(observations_!=request_phases.size()){fence();return Result::fenced;}
      receipt_=ControlledReceipt{enrollment_->generation,enrollment_->backing_identity,
        enrollment_->backing_sequence,enrollment_->first_cmdsn,enrollment_->next_statsn,observations_};
      return Result::complete;
    }
    return Result::advanced;
  }
  void end(const std::shared_ptr<const Enrollment>& e) noexcept {
    if(same(enrollment_,e))fence();
  }
private:
  class Guard final {
  public:
    explicit Guard(Join& x) noexcept:owner_(x){owner_.active_=true;}
    ~Guard(){owner_.active_=false;}
    Guard(const Guard&)=delete;Guard& operator=(const Guard&)=delete;
  private:Join& owner_;
  };
  void fence() noexcept{phase_=Phase::fenced;receipt_.reset();}
  bool valid_epoch(const Epoch& x) const noexcept {
    return x.generation==enrollment_->generation&&x.connection==enrollment_->connection&&
      x.inbound_sa&&x.outbound_sa&&x.inbound_sa!=x.outbound_sa&&
      x.suite==Suite::selected_encrypted_mutual&&x.secured&&x.encrypted&&
      x.peer_bound&&x.target_bound&&x.loopback;
  }
  bool retained(const Epoch& x) const noexcept{return epoch_&&*epoch_==x;}
  bool admit(const Body& body) noexcept {
    switch(phase_){
      case Phase::transport:{
        const auto* v=std::get_if<TransportRecord>(&body);
        if(!v||!valid_epoch(v->epoch))return false;
        epoch_=v->epoch;return true;
      }
      case Phase::initiator_proof:case Phase::target_proof:{
        const auto* v=std::get_if<DirectionRecord>(&body);
        if(!v||!retained(v->epoch)||!v->policy_admitted||!v->matched||
           !v->challenge||!v->verification)return false;
        if(phase_==Phase::initiator_proof){
          if(v->direction!=Direction::initiator||v->principal!=enrollment_->connection.peer)return false;
          first_challenge_=v->challenge;first_verification_=v->verification;return true;
        }
        return v->direction==Direction::target&&v->principal==enrollment_->connection.target&&
          v->challenge!=first_challenge_&&v->verification!=first_verification_;
      }
      case Phase::backing_ready:{
        const auto* v=std::get_if<BackingRecord>(&body);
        return v&&retained(v->epoch)&&v->identity==enrollment_->backing_identity&&
          v->sequence==enrollment_->backing_sequence&&v->owners==1&&
          v->selected_healthy&&v->already_present&&!v->active_task;
      }
      case Phase::final_sent:{
        const auto* v=std::get_if<SendRecord>(&body);
        return v&&retained(v->epoch)&&v->command==enrollment_->first_cmdsn&&
          v->next_status==enrollment_->next_statsn&&v->tsih==enrollment_->tsih&&
          v->locally_complete&&v->whole&&v->observed==enrollment_->expected_final;
      }
      case Phase::peer_progress:{
        const auto* v=std::get_if<PeerRecord>(&body);
        return v&&retained(v->epoch)&&v->command==enrollment_->first_cmdsn&&
          v->expected_status==enrollment_->next_statsn&&v->tsih==enrollment_->tsih&&v->valid_progression;
      }
      case Phase::controlled_complete:case Phase::fenced:return false;
    }
    return false;
  }
  std::shared_ptr<const Enrollment> enrollment_;
  Ports ports_;
  Phase phase_=Phase::transport;std::uint32_t observations_=0;
  bool active_=false;
  std::optional<Epoch> epoch_;
  Id first_challenge_=0,first_verification_=0;
  std::optional<ControlledReceipt> receipt_;
};
} // namespace flitzfs::iscsi_controlled_authority_v1
