// Standalone controlled role/lifetime proof, not authentication or activation.
#include "block_iscsi_controlled_authority_v1.hpp"
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string_view>
namespace {
namespace a=flitzfs::iscsi_controlled_authority_v1;
void need(bool x){if(!x)throw std::runtime_error("controlled authority invariant");}
constexpr auto port_count=std::tuple_size_v<a::Join::Ports>;
void require_index(std::size_t index) {
  if(index>=port_count)throw std::out_of_range("controlled fixture index");
}
void require_prefix(std::size_t count) {
  if(count>port_count)throw std::out_of_range("controlled fixture prefix");
}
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
  std::array<std::shared_ptr<TestPort>,port_count> source{};
  a::Join::Ports ports{};
  std::shared_ptr<const a::Role> held_alias;
  std::unique_ptr<a::Join> owner;
  a::Epoch epoch{17,{31,41,51,61,71},201,202,a::Suite::selected_encrypted_mutual,true,true,true,true,true};
  Scenario(){
    for(std::size_t i=0;i<ports.size();++i){source[i]=std::make_shared<TestPort>();ports[i]=source[i];}
  }
  void start(){owner=std::make_unique<a::Join>(e,ports);}
  a::Original original(std::size_t index) const{
    require_index(index);
    return {e,ports[index],a::request_phases[index],static_cast<std::uint32_t>(index+1U)};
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
  void prefix(std::size_t count){require_prefix(count);start();for(std::size_t i=0;i<count;++i)good(i);}
  void held(std::size_t index,unsigned calls_expected){
    require_index(index);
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
  require_index(index);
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
template<class Operation> void refused(const Operation& operation) {
  try {operation();}
  catch(const std::out_of_range&) {return;}
  throw std::runtime_error("controlled fixture bound accepted");
}
void ordinal_boundaries(){
  using P=a::Phase;
  static_assert(std::is_same_v<std::underlying_type_t<P>,int>);
  constexpr std::array<P,11> phases{P::transport,P::initiator_proof,P::target_proof,
    P::backing_ready,P::final_sent,P::peer_progress,P::controlled_complete,P::fenced,
    static_cast<P>(-1),static_cast<P>(8),static_cast<P>((std::numeric_limits<int>::max)())};
  constexpr std::array<P,6> successors{P::initiator_proof,P::target_proof,P::backing_ready,
    P::final_sent,P::peer_progress,P::controlled_complete};
  constexpr std::array<std::uint32_t,9> counts{0,1,2,3,4,5,6,7,UINT32_MAX};
  static_assert(port_count==6);
  unsigned allowed=0,denied=0,prefixes=0,index_refused=0,prefix_refused=0;
  for(std::size_t phase=0;phase<phases.size();++phase)for(const auto count:counts) {
    const auto index=a::checked_phase_index(phases[phase],count);
    const auto successor=a::checked_phase_successor(phases[phase],count);
    if(phase<port_count&&phase==count) {
      need(index==std::optional<std::size_t>{phase}&&successor==std::optional<P>{successors[phase]});
      ++allowed;
    }else {
      need(!index&&!successor);++denied;
    }
  }
  for(std::size_t count=0;count<=port_count;++count) {
    Scenario x;x.prefix(count);
    const auto original_owner=x.owner.get();
    const auto check=[&] {
      need(x.owner.get()==original_owner&&x.owner->observations()==count&&x.calls()==count);
      for(std::size_t i=0;i<port_count;++i)need(x.source[i]->calls==(i<count?1U:0U)&&!x.source[i]->staged);
      if(count<port_count) {
        const auto next=x.owner->next();
        need(x.owner->phase()==phases[count]&&next&&a::joins(*next,x.original(count))&&!x.owner->receipt());
      }else {
        const auto r=x.owner->receipt();
        need(x.owner->phase()==P::controlled_complete&&!x.owner->next()&&r&&r->generation==17&&
             r->backing_identity==81&&r->backing_sequence==91&&r->next_command==UINT32_MAX&&
             r->next_status==0&&r->observations==6);
      }
    };
    check();
    const auto foreign=make_enrollment(roles());
    auto q=x.original(count<port_count?count:port_count-1);q.enrollment=foreign;
    need(x.owner->advance(q)==a::Result::foreign);x.owner->end(foreign);check();
    x.owner->end(x.e);
    need(x.owner->phase()==P::fenced&&!x.owner->next()&&!x.owner->receipt()&&
         x.owner.get()==original_owner&&x.owner->observations()==count&&x.calls()==count);
    ++prefixes;
  }
  constexpr auto huge=(std::numeric_limits<std::size_t>::max)();
  for(auto index:{port_count,huge}) {
    Scenario x;x.start();
    const auto original_owner=x.owner.get();const auto enrollment=x.e;
    const auto stable=[&] {
      need(x.owner.get()==original_owner&&a::same(x.e,enrollment)&&x.owner->phase()==P::transport&&
           x.owner->observations()==0&&x.calls()==0&&!x.owner->receipt());
      for(const auto& port:x.source)need(!port->staged&&port->calls==0);
    };
    refused([&]{(void)x.original(index);});stable();++index_refused;
    refused([&]{(void)x.record(index);});stable();++index_refused;
    refused([&]{x.good(index);});stable();++index_refused;
    refused([&]{x.held(index,0);});stable();++index_refused;
    bool edited=false;
    refused([&]{bad(index,[&](a::Record&){edited=true;});});
    need(!edited);stable();++index_refused;
  }
  for(auto count:{port_count+1,huge}) {
    Scenario x;const auto enrollment=x.e;
    refused([&]{x.prefix(count);});
    need(!x.owner&&x.calls()==0&&a::same(x.e,enrollment));
    for(const auto& port:x.source)need(!port->staged&&port->calls==0);
    ++prefix_refused;
  }
  need(allowed==6&&denied==93&&prefixes==7&&index_refused==10&&prefix_refused==2);
}
}
int main(int argc,char** argv){
  try{
    if(argc==2&&std::string_view(argv[1])=="--ordinal-boundaries"){
      ordinal_boundaries();
      std::puts("B6_ORDINAL_BOUNDS pairs=99 valid=6 refused=93 prefixes=7 index_refused=10 prefix_refused=2 no_activation=1");
      return std::ferror(stdout)?74:0;
    }
    if(argc!=1)return 2;
    good_path();faults();aliases();
    std::puts("B6_AUTHORITY controlled=1 observations=6 wrong=43 absent=6 stale_pre=6 reentry=12 aliases=11 no_activation=1");
    return std::ferror(stdout)?74:0;
  }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
