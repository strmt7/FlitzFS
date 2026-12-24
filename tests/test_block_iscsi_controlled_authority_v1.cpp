// Standalone controlled role/lifetime proof, not authentication or activation.
#include "block_iscsi_controlled_authority_v1.hpp"
#include <cstdio>
#include <initializer_list>
#include <stdexcept>
namespace {
namespace a=flitzfs::iscsi_controlled_authority_v1;
void need(bool x){if(!x)throw std::runtime_error("controlled authority invariant");}
struct TestPort final:a::Port {
  std::optional<a::Record> staged;
  a::Join* reenter=nullptr;
  bool nested=false;
  unsigned calls=0;
  std::optional<a::Record> take(const a::Original& original) noexcept override{
    ++calls;
    const auto got=std::exchange(staged,std::nullopt);
    if(reenter){
      if(nested)(void)reenter->advance(original);
      else reenter->end(original.enrollment);
    }
    return got;
  }
};
using Roles=std::array<std::shared_ptr<const a::Role>,7>;
Roles roles(){
  Roles out{};
  constexpr std::array<a::Id,7> ids{61,31,51,41,101,102,81};
  for(std::size_t i=0;i<out.size();++i)
    out[i]=std::make_shared<const a::Role>(a::Role{static_cast<a::RoleKind>(i),ids[i]});
  return out;
}
std::array<std::byte,48> fixture_wire(){
  std::array<std::byte,48> x{};for(std::size_t i=0;i<x.size();++i)x[i]=static_cast<std::byte>(i+1U);return x;
}
std::shared_ptr<const a::Enrollment> make_enrollment(Roles r){
  return std::make_shared<const a::Enrollment>(a::Enrollment{
    std::move(r),17,{31,41,51,61,71},81,91,UINT32_MAX,0,3,fixture_wire()});
}
struct Scenario {
  std::shared_ptr<const a::Enrollment> e=make_enrollment(roles());
  std::array<std::shared_ptr<TestPort>,6> source{};
  a::Join::Ports ports{};
  std::shared_ptr<const a::Role> held_alias;
  std::unique_ptr<a::Join> owner;
  a::Epoch epoch{17,{31,41,51,61,71},201,202,a::Suite::selected_encrypted_mutual,true,true,true,true,true};
  Scenario(){
    for(std::size_t i=0;i<ports.size();++i){source[i]=std::make_shared<TestPort>();ports[i]=source[i];}
  }
  void start(){owner=std::make_unique<a::Join>(e,ports);}
  a::Original original(std::size_t index) const{
    return {e,ports[index],static_cast<a::Phase>(index),static_cast<std::uint32_t>(index+1U)};
  }
  a::Record record(std::size_t index) const{
    auto q=original(index);
    switch(index){
      case 0:return {q,a::TransportRecord{epoch}};
      case 1:return {q,a::DirectionRecord{epoch,a::Direction::initiator,51,401,501,true,true}};
      case 2:return {q,a::DirectionRecord{epoch,a::Direction::target,61,402,502,true,true}};
      case 3:return {q,a::BackingRecord{epoch,81,91,1,true,true,false}};
      case 4:return {q,a::SendRecord{epoch,UINT32_MAX,0,3,true,true,fixture_wire()}};
      case 5:return {q,a::PeerRecord{epoch,UINT32_MAX,0,3,true}};
      default:throw std::runtime_error("test index");
    }
  }
  unsigned calls() const{
    unsigned n=0;for(const auto& p:source)n+=p->calls;return n;
  }
  void good(std::size_t index){
    const auto offered=original(index);
    const auto next=owner->next();
    need(next&&a::joins(*next,offered)&&!owner->receipt());
    source[index]->staged=record(index);
    need(owner->advance(offered)==(index==5?a::Result::complete:a::Result::advanced));
    need(owner->observations()==index+1U&&calls()==index+1U&&!source[index]->staged);
  }
  void prefix(std::size_t count){start();for(std::size_t i=0;i<count;++i)good(i);}
  void held(std::size_t index,unsigned calls_expected){
    need(owner->phase()==a::Phase::fenced&&!owner->next()&&!owner->receipt()&&
         owner->observations()==index&&calls()==calls_expected);
    need(owner->advance(original(index))==a::Result::fenced&&calls()==calls_expected);
  }
};
void good_path(){
  Scenario x;x.start();
  const auto foreign=make_enrollment(roles());
  auto q=x.original(0);q.enrollment=foreign;
  need(x.owner->advance(q)==a::Result::foreign&&x.calls()==0);
  x.owner->end(foreign);need(x.owner->phase()==a::Phase::transport);
  for(std::size_t i=0;i<6;++i)x.good(i);
  const auto r=x.owner->receipt();
  need(r&&r->generation==17&&r->backing_identity==81&&r->backing_sequence==91&&
       r->next_command==UINT32_MAX&&r->next_status==0&&r->observations==6&&!x.owner->next());
  need(x.owner->advance(x.original(5))==a::Result::fenced&&x.calls()==6&&!x.owner->receipt());
}
template<class Edit> void bad(std::size_t index,Edit edit){
  Scenario x;x.prefix(index);auto v=x.record(index);edit(v);x.source[index]->staged=std::move(v);
  need(x.owner->advance(x.original(index))==a::Result::fenced);
  x.held(index,static_cast<unsigned>(index+1U));
}
void faults(){
  using T=a::TransportRecord;using D=a::DirectionRecord;
  using B=a::BackingRecord;using S=a::SendRecord;using P=a::PeerRecord;
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.encrypted=false;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.secured=false;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.peer_bound=false;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.target_bound=false;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.loopback=false;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.suite=a::Suite::unqualified;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.outbound_sa=201;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.inbound_sa=0;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.connection.policy=72;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.connection.socket=42;});
  bad(0,[](a::Record& r){std::get<T>(r.body).epoch.generation=18;});
  bad(0,[](a::Record& r){r.body=a::BackingRecord{};});
  bad(1,[](a::Record& r){std::get<D>(r.body).policy_admitted=false;});
  bad(1,[](a::Record& r){std::get<D>(r.body).matched=false;});
  bad(1,[](a::Record& r){std::get<D>(r.body).direction=a::Direction::target;});
  bad(1,[](a::Record& r){std::get<D>(r.body).principal=61;});
  bad(1,[](a::Record& r){std::get<D>(r.body).challenge=0;});
  bad(1,[](a::Record& r){std::get<D>(r.body).verification=0;});
  bad(1,[](a::Record& r){std::get<D>(r.body).epoch.inbound_sa=212;});
  bad(2,[](a::Record& r){std::get<D>(r.body).challenge=401;});
  bad(2,[](a::Record& r){std::get<D>(r.body).verification=501;});
  bad(2,[](a::Record& r){std::get<D>(r.body).principal=51;});
  bad(2,[](a::Record& r){std::get<D>(r.body).direction=a::Direction::initiator;});
  bad(3,[](a::Record& r){std::get<B>(r.body).identity=82;});
  bad(3,[](a::Record& r){std::get<B>(r.body).sequence=92;});
  bad(3,[](a::Record& r){std::get<B>(r.body).owners=2;});
  bad(3,[](a::Record& r){std::get<B>(r.body).selected_healthy=false;});
  bad(3,[](a::Record& r){std::get<B>(r.body).already_present=false;});
  bad(3,[](a::Record& r){std::get<B>(r.body).active_task=true;});
  bad(4,[](a::Record& r){std::get<S>(r.body).locally_complete=false;});
  bad(4,[](a::Record& r){std::get<S>(r.body).whole=false;});
  bad(4,[](a::Record& r){std::get<S>(r.body).command=0;});
  bad(4,[](a::Record& r){std::get<S>(r.body).next_status=UINT32_MAX;});
  bad(4,[](a::Record& r){std::get<S>(r.body).tsih=4;});
  bad(4,[](a::Record& r){std::get<S>(r.body).observed[47]^=std::byte{1};});
  bad(5,[](a::Record& r){std::get<P>(r.body).valid_progression=false;});
  bad(5,[](a::Record& r){std::get<P>(r.body).command=0;});
  bad(5,[](a::Record& r){std::get<P>(r.body).expected_status=1;});
  bad(5,[](a::Record& r){std::get<P>(r.body).tsih=4;});
  bad(5,[](a::Record& r){std::get<P>(r.body).epoch.connection.policy=72;});
  bad(4,[](a::Record& r){++r.original.ordinal;});
  bad(5,[](a::Record& r){r.original.port=std::make_shared<TestPort>();});
  bad(3,[](a::Record& r){r.original.enrollment=make_enrollment(roles());});
  for(std::size_t i=0;i<6;++i){
    Scenario x;x.prefix(i);need(x.owner->advance(x.original(i))==a::Result::fenced);
    x.held(i,static_cast<unsigned>(i+1U));
    Scenario y;y.prefix(i);auto wrong=y.original(i);++wrong.ordinal;
    need(y.owner->advance(wrong)==a::Result::fenced);y.held(i,static_cast<unsigned>(i));
    for(bool nested:{false,true}){
      Scenario z;z.prefix(i);z.source[i]->staged=z.record(i);z.source[i]->reenter=z.owner.get();
      z.source[i]->nested=nested;need(z.owner->advance(z.original(i))==a::Result::fenced);
      z.held(i,static_cast<unsigned>(i+1U));
    }
  }
}
template<class Edit> void aliased(Edit edit){
  Scenario x;edit(x);x.start();need(x.owner->phase()==a::Phase::fenced&&!x.owner->next()&&
    !x.owner->receipt()&&x.calls()==0&&x.owner->observations()==0);
}
void aliases(){
  aliased([](Scenario& x){auto r=roles();const auto keep=r[1];
    r[1]=std::shared_ptr<const a::Role>(r[0],keep.get());x.e=make_enrollment(r);
    // Keep the intended alias target alive through construction independently.
    x.held_alias=keep;});
  aliased([](Scenario& x){auto r=roles();r[1]=std::shared_ptr<const a::Role>(r[0],nullptr);x.e=make_enrollment(r);});
  aliased([](Scenario& x){auto r=roles();const auto keep=r[1];r[1]=std::shared_ptr<const a::Role>(std::shared_ptr<const a::Role>{},keep.get());
    x.e=make_enrollment(r);x.held_alias=keep;});
  aliased([](Scenario& x){auto r=roles();r[1]=std::make_shared<const a::Role>(a::Role{a::RoleKind::endpoint,32});x.e=make_enrollment(r);});
  aliased([](Scenario& x){x.ports[1]=x.ports[0];});
  aliased([](Scenario& x){x.ports[1]=std::shared_ptr<a::Port>(x.ports[0],x.source[1].get());});
  aliased([](Scenario& x){x.ports[1]=std::shared_ptr<a::Port>(x.source[0].get(),[](a::Port*){});});
  aliased([](Scenario& x){x.ports[1]=std::shared_ptr<a::Port>(x.e->roles[0],x.source[1].get());});
  aliased([](Scenario& x){x.ports[1]=std::shared_ptr<a::Port>(x.e,x.source[1].get());});
  aliased([](Scenario& x){x.ports[1]=std::shared_ptr<a::Port>(x.ports[0],nullptr);});
  aliased([](Scenario& x){x.ports[1]=std::shared_ptr<a::Port>(std::shared_ptr<a::Port>{},x.source[1].get());});
}
}
int main(){
  try{
    good_path();faults();aliases();
    std::puts("B6_AUTHORITY controlled=1 observations=6 wrong=43 absent=6 stale_pre=6 reentry=12 aliases=11 no_activation=1");
    return std::ferror(stdout)?74:0;
  }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
