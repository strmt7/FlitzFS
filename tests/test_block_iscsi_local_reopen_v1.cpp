#include "block_iscsi_terminal_v1.hpp"
#include "native_fs_fixture.hpp"
#include <iostream>
#include <stdexcept>

namespace {
namespace b=flitzfs::block_v1;namespace q=flitzfs::iscsi_write_bridge_v1;
namespace w=flitzfs::iscsi_frame_v1;
using b::Byte;using b::Bytes;using b::In;using native_fixture::Ram;
using q::Original;using q::InputCode;using q::EmissionKind;using q::Confirmed;
using q::TerminalStage;using q::LocalClose;using q::State;
using flitzfs::StoreIdentity;
constexpr auto profile=q::DiscoveryProfile::known_queries_fixed_read_sync_cache_and_immutable_select;
void require(bool v,const char* why){if(!v)throw std::runtime_error(why);}
bool equal(In a,In z){return a.size()==z.size() && std::equal(a.begin(),a.end(),z.begin());}
template<class A> void put(A& h,unsigned at,unsigned n,std::uint64_t v){
  for(unsigned i=0;i<n;++i)h[at+n-1-i]=static_cast<Byte>((v>>(8*i))&255U);
}
Bytes pattern(std::size_t n,unsigned salt){
  Bytes v(n);for(std::size_t i=0;i<n;++i)v[i]=static_cast<Byte>((i*29+i/11+salt)%251+1);
  return v;
}
void append(Bytes& out,In v){if(!v.empty())out.insert(out.end(),v.begin(),v.end());}
Bytes wire(w::Header h,In data={}){
  put(h,5,3,data.size());Bytes out(h.begin(),h.end());append(out,w::digest(h));
  const auto at=out.size();append(out,data);while(out.size()%4)out.push_back(Byte{});
  if(!data.empty()){const auto checksum=w::digest(std::span(out).subspan(at));append(out,checksum);}
  return out;
}
Bytes literal_root(std::uint64_t seq){
  constexpr std::array<unsigned,40> prefix{'F','L','T','Z','B','L','K','1',0,0,0,1,0,0,0,64,
    0,0,2,0,0,1,0,0,0,0,0,0,0,0,8,0,0,0,0,0,0,0,0,0};
  Bytes v(64);for(std::size_t i=0;i<prefix.size();++i)v[i]=static_cast<Byte>(prefix[i]);
  put(v,40,8,seq);return v;
}
StoreIdentity identity(){auto id=native_fixture::identity();id[1]=Byte{94};return id;}
std::shared_ptr<Ram> backing(){
  auto r=std::make_shared<Ram>();r->capacity=b::proof_physical_limit;r->failure_unit=4096;return r;
}
struct Counts {
  unsigned seed=0,owner_close=0,local_close=0,reopen=0,reject=0,busy=0,closed=0,foreign=0,
    read=0,query=0,write=0,sync=0,data=0,offers=0,out=0,status=0,ping=0,retired=0,
    credit=0,late=0,close_fault=0,reopen_fault=0,competing=0,changed=0,degraded=0,cold=0;
};
struct Capture {
  std::size_t calls,writes,flushes;
  std::uint64_t reads,write_bytes;
  Bytes live,durable;
};
Capture capture(const Ram& r){
  return {r.calls,r.writes,r.flushes,r.read_calls,r.write_bytes,r.live,r.durable_bytes()};
}
void unchanged(const Ram& r,const Capture& before,bool reads=false){
  require(r.calls==before.calls && r.writes==before.writes && r.flushes==before.flushes &&
    r.write_bytes==before.write_bytes && (reads || r.read_calls==before.reads) &&
    r.live==before.live && r.durable_bytes()==before.durable,"no lower effect or mutation");
}
void one_barrier(const Ram& r,const Capture& before){
  require(r.calls==before.calls+1 && r.writes==before.writes && r.flushes==before.flushes+1 &&
    r.write_bytes==before.write_bytes && r.read_calls>before.reads &&
    r.live==before.live && r.durable_bytes()==before.durable,"one actual lower flush, no root write");
}
struct Fixture {
  Counts& c;std::shared_ptr<Ram> back=backing();Bytes expected=Bytes(1048576);
  std::uint64_t sequence=0;
  explicit Fixture(Counts& counts):c(counts){}
  void apply(std::uint32_t lba,In value){
    std::copy(value.begin(),value.end(),expected.begin()+static_cast<std::ptrdiff_t>(lba)*512);
    ++sequence;
  }
  b::SnapshotStamp check(bool degraded=false){
    // Separate durable clone is a cold diagnostic only, never a reopen capability.
    auto image=backing();image->live=back->durable_bytes();image->stable=image->live;
    auto s=flitzfs::PagedObjectStoreSnapshot::open(image,{b::proof_physical_limit});
    s.verify_all();const auto info=s.info();
    require(s.identity()==identity() && info.mirrored_payloads &&
      info.degraded_roots==degraded && !info.degraded_metadata && !info.degraded_payloads &&
      (degraded || b::healthy(info)),"cold exact selected health");
    require(s.read(1,64)==literal_root(sequence),"independent cold root schema/sequence");
    std::uint64_t objects=1;Bytes flat(expected.size());
    for(unsigned i=0;i<16;++i){
      const auto want=std::span(expected).subspan(static_cast<std::size_t>(i)*65536,65536);
      const bool nonzero=std::any_of(want.begin(),want.end(),[](Byte x){return x!=Byte{};});
      const auto raw=s.read_if_present(2+i,65536);const auto stat=s.stat(2+i);
      require(raw.has_value()==nonzero && stat.has_value()==nonzero,"independent ordinal presence");
      if(raw){
        require(raw->size()==65536 && stat->logical_bytes==65536 && equal(*raw,want),
          "independent raw slab ordinal bytes");
        std::copy(raw->begin(),raw->end(),flat.begin()+static_cast<std::ptrdiff_t>(i)*65536);
        ++objects;
      }
    }
    Bytes guest(expected.size());b::checked_read(s,{0,2048},guest);
    require(flat==expected && guest==expected && info.objects==objects &&
      info.physical_end<=image->extent(),"full cold selected logical image");
    ++c.cold;return {identity(),info.generation,info.checkpoint_generation,
      info.physical_end,image->extent(),sequence,objects};
  }
};
b::ReopenPermit seed_close(Fixture& f,std::uint64_t epoch){
  auto owner=std::make_unique<b::Owner>(f.back,identity(),epoch);
  const b::Key k{epoch,1};std::array<Byte,10> cdb{};
  cdb[0]=Byte{0x2a};put(cdb,2,4,127);put(cdb,7,2,1);
  const auto data=pattern(512,17);
  require(owner->begin(k,cdb,b::Direction::out,512)==b::Start::reserved &&
    owner->feed(k,0,0,data,true) && owner->execute(k),"actual old local seed");
  const auto result=owner->claim(k);
  require(result && result->key==k && result->code==b::Code::good &&
    result->transferred==512 && result->sequence==1 &&
    owner->retire(k,b::Observation::matched,result->code,result->transferred)==b::Retirement::retired,
    "actual old local claim and retire");
  f.apply(127,data);f.check();++f.c.seed;
  const auto hold=capture(*f.back);auto permit=owner->close_for_reopen();
  one_barrier(*f.back,hold);
  require(permit && permit->source_epoch()==epoch && permit->stamp()==f.check() &&
    owner->phase()==b::Phase::closed && owner->sequence()==1,"actual old-owner capability");
  const auto closed=capture(*f.back);
  require(!owner->close_for_reopen() &&
    owner->begin({epoch,2},cdb,b::Direction::out,512)==b::Start::fenced,
    "old owner sticky closed, no second capability");
  unchanged(*f.back,closed);++f.c.owner_close;return std::move(*permit);
}
w::Header head(Original o,std::uint32_t stat,unsigned flags){
  w::Header h{};h[0]=Byte{1};h[1]=static_cast<Byte>(flags);
  put(h,16,4,o.itt);put(h,20,4,o.expected);put(h,24,4,o.cmdsn);put(h,28,4,stat);return h;
}
Bytes response(Original o,std::uint32_t stat,unsigned pdus){
  w::Header h{};h[0]=Byte{0x21};h[1]=Byte{128};put(h,16,4,o.itt);
  put(h,24,4,stat);put(h,28,4,o.cmdsn+UINT32_C(1));put(h,32,4,o.cmdsn);
  put(h,36,4,pdus);return wire(h);
}
Bytes ping(Original o,std::uint32_t stat,std::uint32_t tag,bool open){
  w::Header h{};h[0]=Byte{0x20};h[1]=Byte{128};put(h,16,4,UINT32_MAX);
  put(h,20,4,tag);put(h,24,4,stat);put(h,28,4,o.cmdsn+UINT32_C(1));
  put(h,32,4,open?o.cmdsn+UINT32_C(1):o.cmdsn);return wire(h);
}
Bytes echo(Original o,std::uint32_t stat,std::uint32_t tag){
  w::Header h{};h[0]=Byte{64};h[1]=Byte{128};put(h,16,4,UINT32_MAX);
  put(h,20,4,tag);put(h,24,4,o.cmdsn+UINT32_C(1));put(h,28,4,stat);return wire(h);
}
Bytes datain(Original o,In data){
  w::Header h{};h[0]=Byte{0x25};h[1]=Byte{128};put(h,16,4,o.itt);put(h,20,4,UINT32_MAX);
  put(h,28,4,o.cmdsn+UINT32_C(1));put(h,32,4,o.cmdsn);return wire(h,data);
}
bool equal_evidence(const std::optional<q::TerminalEvidence>& a,const std::optional<q::TerminalEvidence>& z){
  if(a.has_value()!=z.has_value())return false;
  return !a || (a->original==z->original && a->source_code==z->source_code &&
    a->source_count==z->source_count && a->source_sequence==z->source_sequence &&
    a->response_statsn==z->response_statsn && a->ping_ttt==z->ping_ttt &&
    a->response_confirmed==z->response_confirmed && a->ping_confirmed==z->ping_confirmed &&
    a->ack_accepted==z->ack_accepted && a->local_retired==z->local_retired &&
    a->credit_confirmed==z->credit_confirmed && a->discovery==z->discovery &&
    a->source_allocation==z->source_allocation && a->payload_planned==z->payload_planned &&
    a->payload_confirmed==z->payload_confirmed && a->data_pdus_confirmed==z->data_pdus_confirmed &&
    a->residual_kind==z->residual_kind && a->residual_count==z->residual_count &&
    a->fixed_read==z->fixed_read && a->data_sequences_confirmed==z->data_sequences_confirmed &&
    a->sync==z->sync && a->cache_query==z->cache_query && a->cache_select==z->cache_select);
}
bool equal_ack(const std::optional<w::Frame>& a,const std::optional<w::Frame>& z){
  return a.has_value()==z.has_value() && (!a || equal(a->wire(),z->wire()));
}
enum class Finish {normal,hold,lose_response,lose_credit};
struct Session {
  Fixture& f;q::Terminal& term;const std::uint64_t epoch;
  std::uint32_t cmd,stat,tag=1;std::uint64_t serial=1;
  Session(Fixture& fixture,q::Terminal& terminal,std::uint64_t e,std::uint32_t c,std::uint32_t s):
    f(fixture),term(terminal),epoch(e),cmd(c),stat(s){}
  Original original(std::uint32_t n)const{
    return {epoch,100+static_cast<std::uint32_t>(serial),cmd,n,{epoch,serial}};
  }
  void busy(){
    const auto old=capture(*f.back);const auto s=term.stage();const auto prior=term.original();
    const auto ws=term.write_stage();const auto e=term.evidence();const auto a=term.accepted_ack();
    const auto m=term.close_local();
    require(m.code==LocalClose::busy && !m.permit && term.stage()==s &&
      term.write_stage()==ws && term.original()==prior &&
      equal_evidence(e,term.evidence()) && equal_ack(a,term.accepted_ack()),"busy preserves actual roles");
    unchanged(*f.back,old);++f.c.busy;
  }
  void start(Original o,const Bytes& raw,InputCode want,bool partial=false){
    const auto before=capture(*f.back);
    if(partial){
      const auto a=term.feed(epoch,std::span(raw).first(17));
      require(a.code==InputCode::need && a.consumed==17 && !term.original(),"real partial frame");
      busy();
      const auto z=term.feed(epoch,std::span(raw).subspan(17));
      require(z.code==want && z.consumed==raw.size()-17,"same partial receiver continues");
    }else{
      const auto a=term.feed(epoch,raw);require(a.code==want && a.consumed==raw.size(),"actual command");
    }
    ++cmd;++serial;
    require(term.original()==o && term.next_local()==serial && term.next_command()==cmd &&
      term.next_status()==stat,"same actual task/epoch/serial");unchanged(*f.back,before);
  }
  void emit(Original o,EmissionKind kind,const Bytes& expected,Confirmed result,bool hold=false){
    const auto e=term.take(o,kind);
    require(e && e->original==o && e->kind==kind && equal(e->frame.wire(),expected) &&
      !term.take(o,kind),"actual exact emission once");
    if(hold)busy();
    require(term.confirm(o,kind,b::Observation::matched,expected)==result,
      "separate exact terminal observation");
  }
  void fence_check(Original o){
    const auto old=capture(*f.back);const auto e=term.evidence();
    const auto m=term.close_local();
    require(m.code==LocalClose::fenced && !m.permit && term.stage()==TerminalStage::fenced &&
      equal_evidence(e,term.evidence()) && !term.abandon(o),"no close capability after loss");
    unchanged(*f.back,old);
  }
  void finish(Original o,unsigned pdus,Finish mode){
    const auto before=capture(*f.back);
    if(mode==Finish::lose_response){
      require(term.stage()==TerminalStage::response && term.abandon(o) &&
        term.evidence()->source_code==b::Code::good && !term.evidence()->local_retired,
        "true committed result, missing public status");
      fence_check(o);++f.c.late;unchanged(*f.back,before);return;
    }
    if(mode==Finish::hold)busy();
    emit(o,EmissionKind::response,response(o,stat,pdus),Confirmed::advanced);
    ++stat;++f.c.status;
    require(term.next_status()==stat && term.evidence()->response_confirmed &&
      !term.evidence()->local_retired,"status alone not retirement");
    const auto ttt=tag++;emit(o,EmissionKind::ping,ping(o,stat,ttt,false),Confirmed::advanced);
    ++f.c.ping;
    const auto ack=echo(o,stat,ttt);const auto a=term.feed(epoch,ack);
    require(a.code==InputCode::ack_complete && a.consumed==ack.size() &&
      term.evidence()->ack_accepted && term.evidence()->local_retired &&
      !term.evidence()->credit_confirmed && term.write_stage()==State::idle &&
      term.stage()==TerminalStage::credit && term.original()==o &&
      equal(term.accepted_ack()->wire(),ack),"actual local retire, outer credit still held");
    ++f.c.retired;
    if(mode==Finish::lose_credit){
      require(term.abandon(o) && term.evidence()->local_retired &&
        !term.evidence()->credit_confirmed,"actual retired but lost credit");
      fence_check(o);++f.c.late;unchanged(*f.back,before);return;
    }
    if(mode==Finish::hold)busy();
    emit(o,EmissionKind::credit,ping(o,stat,UINT32_MAX,true),Confirmed::reopened,mode==Finish::hold);
    require(term.stage()==TerminalStage::write && term.write_stage()==State::idle &&
      !term.original() && term.evidence()->credit_confirmed,"actual credit confirmed");
    ++f.c.credit;unchanged(*f.back,before);
  }
  void read(std::uint32_t lba,std::uint32_t sectors,bool partial=false){
    const auto o=original(sectors*512);auto h=head(o,stat,0xc1);h[32]=Byte{0x28};
    put(h,34,4,lba);put(h,39,2,sectors);start(o,wire(h),InputCode::ready,partial);
    const auto before=capture(*f.back);
    require(term.issue(o)==q::Issued::data && term.evidence()->source_count==o.expected &&
      term.evidence()->source_sequence==f.sequence && term.evidence()->fixed_read &&
      !term.evidence()->source_allocation && term.evidence()->residual_count==0 &&
      f.back->read_calls>before.reads,"genuine fixed read after reopen");
    unchanged(*f.back,before,true);
    const auto want=std::span(f.expected).subspan(static_cast<std::size_t>(lba)*512,o.expected);
    emit(o,EmissionKind::data,datain(o,want),Confirmed::advanced);++f.c.data;
    finish(o,1,Finish::normal);++f.c.read;f.check();
  }
  void query(){
    const auto o=original(4);auto h=head(o,stat,0xc1);h[32]=Byte{0x12};put(h,35,2,4);
    start(o,wire(h),InputCode::ready);
    const auto before=capture(*f.back);
    require(term.issue(o)==q::Issued::data && term.evidence()->source_count==4 &&
      term.evidence()->source_sequence==f.sequence &&
      term.evidence()->source_allocation==b::AllocationReceipt{4,36,4,0} &&
      f.back->read_calls>before.reads,"genuine retained discovery source");
    unchanged(*f.back,before,true);
    const std::array<Byte,4> want{Byte{},Byte{},Byte{},Byte{2}};
    emit(o,EmissionKind::data,datain(o,want),Confirmed::advanced);++f.c.data;
    finish(o,1,Finish::normal);++f.c.query;f.check();
  }
  void write(std::uint32_t lba,unsigned salt,bool fua,Finish mode=Finish::normal){
    const auto o=original(512);auto h=head(o,stat,0xa1);h[32]=Byte{0x2a};
    if(fua)h[33]=Byte{8};
    put(h,34,4,lba);put(h,39,2,1);start(o,wire(h),InputCode::burst);
    if(mode==Finish::hold)busy();
    const auto ttt=tag++;w::Header offer{};offer[0]=Byte{0x31};offer[1]=Byte{128};
    put(offer,16,4,o.itt);put(offer,20,4,ttt);put(offer,24,4,stat);
    put(offer,28,4,cmd);put(offer,32,4,o.cmdsn);put(offer,44,4,512);
    const auto actual=term.take_offer(o);const auto expected=wire(offer);
    require(actual && actual->original==o && actual->ttt==ttt &&
      equal(actual->frame.wire(),expected) && term.confirm_offer(o,expected),"actual R2T");
    ++f.c.offers;if(mode==Finish::hold)busy();
    w::Header out{};out[0]=Byte{5};out[1]=Byte{128};put(out,16,4,o.itt);put(out,20,4,ttt);
    put(out,28,4,stat);const auto data=pattern(512,salt);const auto bytes=wire(out,data);
    const auto a=term.feed(epoch,bytes);
    require(a.code==InputCode::ready && a.consumed==bytes.size(),"actual complete write ingress");
    ++f.c.out;const auto before=capture(*f.back);
    require(term.issue(o)==q::Issued::response && f.back->flushes>=before.flushes+3 &&
      term.evidence()->source_count==512 && term.evidence()->source_sequence==f.sequence+1 &&
      !term.evidence()->source_allocation && !term.evidence()->payload_planned,"real lower write");
    f.apply(lba,data);++f.c.write;finish(o,0,mode);f.check();
  }
  void sync(){
    const auto o=original(0);auto h=head(o,stat,0x81);h[32]=Byte{0x35};start(o,wire(h),InputCode::ready);
    const auto before=capture(*f.back);
    require(term.issue(o)==q::Issued::response && term.evidence()->sync &&
      term.evidence()->source_count==0 && term.evidence()->source_sequence==f.sequence,
      "actual selected synchronize");one_barrier(*f.back,before);
    finish(o,0,Finish::normal);++f.c.sync;f.check();
  }
  void foreign_old(std::uint64_t old_epoch){
    const auto before=capture(*f.back);const auto o=Original{old_epoch,101,cmd,512,{old_epoch,1}};
    auto h=head(o,stat,0xc1);h[32]=Byte{0x28};put(h,39,2,1);
    const auto a=term.feed(old_epoch,wire(h));
    require(a.code==InputCode::foreign && a.consumed==0 && term.next_local()==1 &&
      !term.original() && term.issue(o)==q::Issued::not_ready && !term.take_offer(o) &&
      !term.abandon(o),"old epoch unable to enter new local owner");
    unchanged(*f.back,before);++f.c.foreign;
  }
  b::ReopenPermit close(){
    const auto before=capture(*f.back);const auto evidence=term.evidence();const auto ack=term.accepted_ack();
    auto r=term.close_local();one_barrier(*f.back,before);
    require(r.code==LocalClose::closed && r.permit && r.permit->source_epoch()==epoch &&
      r.permit->stamp()==f.check() && term.stage()==TerminalStage::closed &&
      term.write_stage()==State::closed && !term.original() && !term.locally_active() &&
      equal_evidence(evidence,term.evidence()) && equal_ack(ack,term.accepted_ack()),
      "actual normal local close with exact retained diagnostics");
    ++f.c.local_close;
    const auto stopped=capture(*f.back);const auto repeated=term.close_local();
    const auto o=evidence?evidence->original:original(0);
    const auto raw=wire(head(o,stat,0x81));const auto a=term.feed(epoch,raw);
    require(repeated.code==LocalClose::already_closed && !repeated.permit &&
      a.code==InputCode::closed && a.consumed==0 && !term.take_offer(o) &&
      !term.confirm_offer(o,raw) && term.issue(o)==q::Issued::not_ready &&
      !term.take(o,EmissionKind::response) &&
      term.confirm(o,EmissionKind::response,b::Observation::matched,raw)==Confirmed::refused &&
      !term.abandon(o) && term.stage()==TerminalStage::closed && term.write_stage()==State::closed &&
      term.next_local()==serial && term.next_command()==cmd && term.next_status()==stat &&
      equal_evidence(evidence,term.evidence()) && equal_ack(ack,term.accepted_ack()),
      "sticky closed object cannot resurrect from old proof");
    unchanged(*f.back,stopped);++f.c.closed;return std::move(*r.permit);
  }
};
std::unique_ptr<q::Terminal> reopen(Fixture& f,b::ReopenPermit permit,std::uint64_t epoch,
    std::uint32_t cmd,std::uint32_t stat){
  const auto stamp=permit.stamp();const auto before=capture(*f.back);
  auto term=q::Terminal::reopen_local(std::move(permit),epoch,cmd,stat,profile);
  one_barrier(*f.back,before);
  require(term && term->stage()==TerminalStage::write && term->write_stage()==State::idle &&
    term->sequence()==stamp.sequence && term->next_local()==1 && term->next_command()==cmd &&
    term->next_status()==stat && !term->original() && !term->evidence() &&
    !term->accepted_ack() && stamp==f.check(),"actual new local owner, same authentic checkpoint");
  ++f.c.reopen;return term;
}
void successful(Counts& counts){
  Fixture f(counts);auto permit=seed_close(f,7);
  auto first=reopen(f,std::move(permit),9,17,27);
  const auto consumed=capture(*f.back);
  require(!q::Terminal::reopen_local(std::move(permit),10,1,1,profile),"consumed permit not recreated");
  unchanged(*f.back,consumed);++counts.reject;
  Session s(f,*first,9,17,27);s.foreign_old(7);s.read(127,1,true);s.query();s.write(128,31,true,Finish::hold);s.sync();
  auto local=s.close();
  auto second=reopen(f,std::move(local),11,101,201);
  Session n(f,*second,11,101,201);n.foreign_old(9);n.read(127,2);n.write(400,41,false);
  auto final=n.close();
  require(final.source_epoch()==11 && final.stamp().sequence==3,"second true terminal close");
  // An actually never-used owner is an eligible clean local retirement.
  Fixture empty(counts);auto idle=std::make_unique<q::Terminal>(empty.back,identity(),21,5,7,profile);
  Session i(empty,*idle,21,5,7);auto fresh=i.close();
  auto next=reopen(empty,std::move(fresh),22,8,9);
  Session z(empty,*next,22,8,9);auto done=z.close();
  require(done.stamp().sequence==0,"empty exact local continuity");
}
enum class Fault {stale,bad_profile,competing,degraded,changed,flush};
void refusal(Counts& counts,Fault mode){
  Fixture f(counts);auto permit=seed_close(f,31);
  if(mode==Fault::competing){
    // Same exact StoreByteIo instance is already exclusively owned.
    auto writer=flitzfs::PagedObjectStoreWriter::resume_healthy(f.back,identity(),
      permit.stamp().generation,{b::proof_physical_limit});
    const auto before=capture(*f.back);
    require(!q::Terminal::reopen_local(std::move(permit),32,1,1,profile),"real competing lease refusal");
    unchanged(*f.back,before,true);++counts.competing;
  }else if(mode==Fault::changed){
    // Separately authorized fixture mutation with genuine generic writer.
    {
      auto writer=flitzfs::PagedObjectStoreWriter::resume_healthy(f.back,identity(),
        permit.stamp().generation,{b::proof_physical_limit});
      const auto next=pattern(512,99);Bytes slab(65536);
      std::copy(next.begin(),next.end(),slab.begin());
      std::array<flitzfs::StoreMutation,2> m;
      m[0].id=1;m[0].bytes=literal_root(2);m[1].id=3;m[1].bytes=std::move(slab);
      require(b::healthy(writer.commit(m)),"actual later generic checkpoint");f.apply(128,next);
    }
    const auto before=capture(*f.back);
    require(!q::Terminal::reopen_local(std::move(permit),32,1,1,profile),"changed original backing refused");
    unchanged(*f.back,before,true);++counts.changed;
  }else if(mode==Fault::degraded){
    require(f.back->live.size()>65536 && f.back->live[0]==Byte{'F'} &&
      f.back->live[65536]==Byte{'F'},"actual two stock root slots");
    f.back->live[0]^=Byte{1};f.back->stable=f.back->live;
    const auto before=capture(*f.back);
    require(!q::Terminal::reopen_local(std::move(permit),32,1,1,profile),"actual damaged root cannot repair");
    unchanged(*f.back,before,true);++counts.degraded;
  }else{
    const auto before=capture(*f.back);
    if(mode==Fault::flush){
      f.back->fail_at=f.back->calls;
      require(!q::Terminal::reopen_local(std::move(permit),32,1,1,profile),"actual lower reopen barrier failure");
      require(f.back->failure==0 && f.back->calls==before.calls+1 &&
        f.back->flushes==before.flushes+1 && f.back->writes==before.writes &&
        f.back->live==before.live && f.back->durable_bytes()==before.durable,"actual failed lower barrier no writes");
      ++counts.reopen_fault;
    }else{
      const auto epoch=mode==Fault::stale?31U:32U;
      const auto p=mode==Fault::bad_profile?static_cast<q::DiscoveryProfile>(255):profile;
      require(!q::Terminal::reopen_local(std::move(permit),epoch,1,1,p),"pre-effect permit/profile refusal");
      unchanged(*f.back,before);
    }
    if(mode==Fault::stale){
      const auto stopped=capture(*f.back);
      require(!q::Terminal::reopen_local(std::move(permit),32,1,1,profile),"failed attempt consumed permit");
      unchanged(*f.back,stopped);++counts.reject;
    }
  }
  ++counts.reject;f.check(mode==Fault::degraded);
}
void close_fault(Counts& counts){
  Fixture f(counts);auto term=std::make_unique<q::Terminal>(f.back,identity(),41,3,7,profile);
  Session s(f,*term,41,3,7);s.write(128,51,false);
  const auto before=capture(*f.back);f.back->fail_at=f.back->calls;
  const auto closed=term->close_local();
  require(closed.code==LocalClose::fenced && !closed.permit && term->stage()==TerminalStage::fenced &&
    term->write_stage()==State::fenced && term->evidence()->credit_confirmed &&
    f.back->calls==before.calls+1 && f.back->flushes==before.flushes+1 &&
    f.back->writes==before.writes && f.back->live==before.live &&
    f.back->durable_bytes()==before.durable,"actual close barrier failure after true retired write");
  const auto stopped=capture(*f.back);const auto next=term->close_local();
  require(next.code==LocalClose::fenced && !next.permit,"permanent local close fence");
  unchanged(*f.back,stopped);++counts.close_fault;f.check();
}
void late(Counts& counts,Finish mode){
  Fixture f(counts);auto term=std::make_unique<q::Terminal>(f.back,identity(),51,13,23,profile);
  Session s(f,*term,51,13,23);s.write(128,61,true,mode);
}
}
int main(int argc,char**){
  try{
    require(argc==1,"standalone fixture only");Counts c;successful(c);
    for(const auto f:{Fault::stale,Fault::bad_profile,Fault::competing,Fault::degraded,Fault::changed,Fault::flush})refusal(c,f);
    close_fault(c);late(c,Finish::lose_response);late(c,Finish::lose_credit);
    require(c.seed==7 && c.owner_close==7 && c.local_close==4 && c.reopen==3 &&
      c.reject==8 && c.busy==6 && c.closed==4 && c.foreign==2 && c.read==2 &&
      c.query==1 && c.write==5 && c.sync==1 && c.data==3 && c.offers==5 &&
      c.out==5 && c.status==8 && c.ping==8 && c.retired==8 && c.credit==7 &&
      c.late==2 && c.close_fault==1 && c.reopen_fault==1 && c.competing==1 &&
      c.changed==1 && c.degraded==1 && c.cold==37,"complete independent fixture census");
    std::cout<<"block local retirement/reopen: seed=7; owner/local=7/4; reopen/reject=3/8; busy/closed/foreign=6/4/2; read/query/write/sync=2/1/5/1; data/offer/out=3/5/5; status/ping/retire/credit=8/8/8/7; late=2; close/reopen fault=1/1; competing/changed/degraded=1/1/1; cold=37\n";
    return 0;
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
