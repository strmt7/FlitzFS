#include "block_iscsi_terminal_v1.hpp"
#include "native_fs_fixture.hpp"
#include <iostream>

namespace {
namespace q=flitzfs::iscsi_write_bridge_v1;namespace w=flitzfs::iscsi_frame_v1;
namespace b=flitzfs::block_v1;
using b::Byte;using b::Bytes;using b::Code;using b::Observation;
using q::Original;using q::InputCode;using q::TerminalStage;using q::EmissionKind;
using q::Issued;using q::Confirmed;using q::State;
using native_fixture::Ram;using flitzfs::StoreIdentity;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
bool equal(std::span<const Byte> a,std::span<const Byte> b){
  return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin());
}
void put(w::Header& h,unsigned at,unsigned n,std::uint64_t value) {
  for(unsigned i=0;i<n;++i)h[at+n-1-i]=static_cast<Byte>((value>>(8*i))&255U);
}
Bytes pattern(std::size_t n,unsigned salt) {
  Bytes v(n);for(std::size_t i=0;i<n;++i)v[i]=static_cast<Byte>((i*29+i/11+salt)%251+1);
  return v;
}
void append(Bytes& out,std::span<const Byte> bytes) {
  if(!bytes.empty())out.insert(out.end(),bytes.begin(),bytes.end());
}
// Literal independent BHS offsets and explicit padding. Reuse only the
// separately actual-qualified B3a CRC primitive, not bridge frame emission.
Bytes wire(w::Header h,std::span<const Byte> data={}) {
  put(h,5,3,data.size());Bytes result(h.begin(),h.end());append(result,w::digest(h));
  const auto at=result.size();append(result,data);
  while(result.size()%4)result.push_back(Byte{});
  if(!data.empty()){const auto checksum=w::digest(std::span(result).subspan(at));append(result,checksum);}
  return result;
}
constexpr std::uint64_t epoch=7;
constexpr std::uint32_t reserved=UINT32_MAX;
Bytes command(bool ten,std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat,
             std::uint64_t lba,std::uint32_t n,bool fua=false){
  w::Header h{};h[0]=Byte{1};h[1]=Byte{0xa1};
  put(h,16,4,itt);put(h,20,4,std::uint64_t(n)*512);
  put(h,24,4,cmd);put(h,28,4,stat);
  h[32]=static_cast<Byte>(ten?0x2a:0x8a);h[33]=static_cast<Byte>(fua?8:0);
  put(h,34,ten?4U:8U,lba);put(h,ten?39U:42U,ten?2U:4U,n);return wire(h);
}
Bytes segment(Original o,std::uint32_t stat,std::uint32_t ttt,std::uint32_t sn,
              bool final,std::span<const Byte> data){
  w::Header h{};h[0]=Byte{5};h[1]=static_cast<Byte>(final?128:0);
  put(h,16,4,o.itt);put(h,20,4,ttt);put(h,28,4,stat);put(h,36,4,sn);
  return wire(h,data);
}
Bytes r2t(Original o,std::uint32_t stat,std::uint32_t ttt){
  w::Header h{};h[0]=Byte{0x31};h[1]=Byte{128};
  put(h,16,4,o.itt);put(h,20,4,ttt);put(h,24,4,stat);
  put(h,28,4,o.cmdsn+UINT32_C(1));put(h,32,4,o.cmdsn);put(h,44,4,o.expected);
  return wire(h);
}
// Independently constructed terminal bytes, not using the new emitter.
// Response zero means command-completed+GOOD. ExpDataSN/ResidualCount
// stay zero (no Data-In on these whole writes; R2T/Data-Out not counted).
Bytes response(Original o,std::uint32_t stat,bool wrong=false){
  w::Header h{};h[0]=Byte{0x21};h[1]=Byte{128};put(h,16,4,o.itt);
  put(h,24,4,stat);put(h,28,4,o.cmdsn+UINT32_C(1));put(h,32,4,o.cmdsn);
  if(wrong)put(h,36,4,1);
  return wire(h);
}
Bytes nop_in(Original o,std::uint32_t stat,std::uint32_t ttt,bool open){
  w::Header h{};h[0]=Byte{0x20};h[1]=Byte{128};put(h,16,4,reserved);
  put(h,20,4,ttt);put(h,24,4,stat);put(h,28,4,o.cmdsn+UINT32_C(1));
  put(h,32,4,open?o.cmdsn+UINT32_C(1):o.cmdsn);return wire(h);
}
w::Header nop_out(Original o,std::uint32_t stat,std::uint32_t ttt){
  w::Header h{};h[0]=Byte{64};h[1]=Byte{128};put(h,16,4,reserved);
  put(h,20,4,ttt);put(h,24,4,o.cmdsn+UINT32_C(1));put(h,28,4,stat);return h;
}
StoreIdentity identity(){auto id=native_fixture::identity();id[1]=Byte{94};return id;}
std::shared_ptr<Ram> backing() {
  auto r=std::make_shared<Ram>();r->capacity=b::proof_physical_limit;r->failure_unit=4096;return r;
}
struct Cold {Bytes image;std::uint64_t sequence=0,objects=0;};
Cold cold(const Ram& ram) {
  auto r=backing();r->live=ram.durable_bytes();r->stable=r->live;
  auto s=flitzfs::PagedObjectStoreSnapshot::open(r,{b::proof_physical_limit});
  require(s.identity()==identity(),"independent cold selected identity");
  s.verify_all();require(b::healthy(s.info()),"independent cold healthy");
  const auto header=s.read(1,64);
  const std::array<unsigned,40> prefix{'F','L','T','Z','B','L','K','1',0,0,0,1,0,0,0,64,
    0,0,2,0,0,1,0,0,0,0,0,0,0,0,8,0,0,0,0,0,0,0,0,0};
  require(header.size()==64,"actual raw root extent");
  for(std::size_t i=0;i<prefix.size();++i)
    require(std::to_integer<unsigned>(header[i])==prefix[i],"raw root fixed schema");
  Cold out{Bytes(1048576),0,1};
  for(std::size_t i=40;i<48;++i)out.sequence=out.sequence*256+std::to_integer<unsigned>(header[i]);
  require(std::all_of(header.begin()+48,header.end(),[](Byte x){return x==Byte{};}),
    "raw root reserved");
  for(unsigned i=0;i<16;++i) {
    const auto value=s.read_if_present(2+i,65536);
    require(s.stat(2+i).has_value()==value.has_value(),"independent ordinal presence");
    if(value) {
      require(value->size()==65536 &&
        std::any_of(value->begin(),value->end(),[](Byte x){return x!=Byte{};}),
        "raw nonzero canonical slab");
      std::copy(value->begin(),value->end(),out.image.begin()+static_cast<std::ptrdiff_t>(i)*65536);
      ++out.objects;
    }
  }
  require(out.objects==s.info().objects,"no foreign objects");return out;
}
struct Counts {
  unsigned good=0,status=0,pings=0,acks=0,credits=0,
    fences=0,post_retire=0,backend=0,replay=0,cold=0;
};
struct Rig {
  std::shared_ptr<Ram> back=backing();q::Terminal term;Bytes expected=Bytes(1048576);
  Counts& counts;
  Rig(Counts& c,std::uint32_t cmd=9,std::uint32_t stat=17):
    term(back,identity(),epoch,cmd,stat),counts(c){}
  void check(std::uint64_t sequence,std::uint64_t objects){
    const auto actual=cold(*back);
    require(actual.sequence==sequence && actual.objects==objects && actual.image==expected,
      "complete independent raw terminal cold bytes");
    ++counts.cold;
  }
  void receive(const Bytes& raw,InputCode want,bool ack=false,bool fragmented=false){
    if(fragmented) {
      const auto a=term.feed(epoch,std::span(raw).first(17));
      require(a.consumed==17 && a.code==(ack?InputCode::ack_need:InputCode::need),
        "actual one owned receiver partial prefix");
      const auto z=term.feed(epoch,std::span(raw).subspan(17));
      require(z.code==want && z.consumed==raw.size()-17,"same actual receiver remainder");
    } else {
      const auto z=term.feed(epoch,raw);
      require(z.code==want && z.consumed==raw.size(),"actual frame consumed");
    }
  }
  Original prepare(bool ten,std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat,
                  std::uint64_t lba,std::uint32_t n,std::uint64_t local,
                  std::uint32_t ttt,const Bytes& data,bool fua=false,bool zero=false){
    const auto calls=back->calls;
    const Original want{epoch,itt,cmd,n*512,b::Key{epoch,local}};
    require(data.size()==want.expected,"independent source data extent");
    const auto raw=command(ten,itt,cmd,stat,lba,n,fua);
    auto foreign=term.feed(epoch+1,raw);
    require(foreign.code==InputCode::foreign && !foreign.consumed,"foreign command no intake");
    receive(raw,InputCode::burst,false,true);
    require(term.original()==want && term.next_local()==local+1 &&
      term.next_command()==cmd+UINT32_C(1) && term.next_status()==stat &&
      term.stage()==TerminalStage::write && term.write_stage()==State::offer,
      "one actual original under unchanged terminal status baseline");
    auto bad=want;bad.itt^=1;
    require(!term.take_offer(bad),"foreign R2T key");
    const auto offer=term.take_offer(want);const auto expected_offer=r2t(want,stat,ttt);
    require(offer && offer->original==want && offer->ttt==ttt &&
      offer->r2tsn==0 && offer->offset==0 && offer->length==data.size() &&
      equal(offer->frame.wire(),expected_offer) && !term.take_offer(want) &&
      !term.confirm_offer(bad,expected_offer) &&
      term.confirm_offer(want,expected_offer),"actual owned R2T exact observation");
    if(zero)receive(segment(want,stat,ttt,0,false,{}),InputCode::segment);
    receive(segment(want,stat,ttt,zero?1U:0U,true,data),InputCode::ready,false,true);
    require(term.write_stage()==State::ready && term.next_status()==stat &&
      back->calls==calls && term.issue(bad)==Issued::not_ready,
      "complete actual data but no native write before actual original issue");
    return want;
  }
  void issue_good(Original o,std::uint32_t stat,std::uint64_t lba,const Bytes& data,
                  std::uint64_t sequence,std::uint64_t objects){
    const auto flush=back->flushes;
    require(term.issue(o)==Issued::response && term.issue(o)==Issued::not_ready &&
      term.write_stage()==State::claimed && term.locally_active() &&
      term.stage()==TerminalStage::response && back->flushes>=flush+3,
      "one genuine lower commit, actual claimed local result before status");
    ++counts.good;
    auto e=term.evidence();
    require(e && e->original==o && e->source_code==Code::good &&
      e->source_count==data.size() && e->source_sequence==sequence &&
      e->response_statsn==stat && e->ping_ttt==reserved &&
      !e->response_confirmed && !e->ping_confirmed && !e->ack_accepted &&
      !e->local_retired && !e->credit_confirmed && term.next_status()==stat,
      "no confirmation or retirement inferred from true write");
    e->source_count=0;
    require(term.evidence()->source_count==data.size(),"by-value diagnostic cannot edit source");
    std::copy(data.begin(),data.end(),expected.begin()+static_cast<std::ptrdiff_t>(lba*512));
    check(sequence,objects);
  }
  void claim(Original o,EmissionKind kind,const Bytes& expected_frame){
    auto bad=o;bad.itt^=1;
    const auto other=kind==EmissionKind::response?EmissionKind::credit:EmissionKind::response;
    require(!term.take(bad,kind) && !term.take(o,other) &&
      term.confirm(o,kind,Observation::matched,expected_frame)==Confirmed::refused,
      "foreign, wrong-kind or unclaimed emission has no observation");
    const auto emit=term.take(o,kind);
    require(emit && emit->original==o && emit->kind==kind &&
      equal(emit->frame.wire(),expected_frame) && !term.take(o,kind),
      "actual one claimed exact emission");
    require(term.confirm(bad,kind,Observation::matched,expected_frame)==Confirmed::refused &&
      term.confirm(o,other,Observation::matched,expected_frame)==Confirmed::refused,
      "foreign and wrong-kind observations do not retire genuine emission");
  }
  void status(Original o,std::uint32_t stat){
    const auto exact=response(o,stat);claim(o,EmissionKind::response,exact);
    require(term.confirm(o,EmissionKind::response,Observation::matched,exact)==Confirmed::advanced &&
      term.next_status()==stat+UINT32_C(1) && term.stage()==TerminalStage::ping &&
      term.evidence()->response_confirmed && !term.evidence()->local_retired &&
      term.confirm(o,EmissionKind::response,Observation::matched,exact)==Confirmed::refused,
      "only the genuine observed status consumes one StatSN");
    ++counts.status;
  }
  void ping(Original o,std::uint32_t next,std::uint32_t ttt){
    const auto exact=nop_in(o,next,ttt,false);claim(o,EmissionKind::ping,exact);
    require(term.confirm(o,EmissionKind::ping,Observation::matched,exact)==Confirmed::advanced &&
      term.next_status()==next && term.stage()==TerminalStage::waiting_ack &&
      term.evidence()->ping_confirmed && term.evidence()->ping_ttt==ttt &&
      !term.evidence()->ack_accepted && !term.evidence()->local_retired,
      "reserved ITT challenge does not consume StatSN or retire local result");
    ++counts.pings;
  }
  Bytes ack(Original o,std::uint32_t next,std::uint32_t ttt,bool split){
    const auto raw=wire(nop_out(o,next,ttt));
    const auto foreign=term.feed(epoch+1,raw);
    require(foreign.code==InputCode::foreign && !foreign.consumed &&
      term.write_stage()==State::claimed,"foreign ACK no receiver or retirement");
    if(split) {
      const auto a=term.feed(epoch,std::span(raw).first(17));
      require(a.code==InputCode::ack_need && a.consumed==17 &&
        term.write_stage()==State::claimed && !term.evidence()->local_retired &&
        !term.accepted_ack(),"partial ACK no local retirement");
      const auto z=term.feed(epoch,std::span(raw).subspan(17));
      require(z.code==InputCode::ack_complete && z.consumed==raw.size()-17,
        "actual original receiver complete ACK");
    } else receive(raw,InputCode::ack_complete,true);
    const auto snapshot=term.accepted_ack();const auto e=term.evidence();
    require(snapshot && equal(snapshot->wire(),raw) && e && e->ack_accepted &&
      e->local_retired && !e->credit_confirmed && term.stage()==TerminalStage::credit &&
      term.write_stage()==State::idle && !term.locally_active() && term.original()==o &&
      term.next_status()==next,"true local retirement but closed command credit");
    ++counts.acks;return raw;
  }
  void closed(Original o,std::uint32_t stat){
    const auto plausible=command(true,o.itt+1,o.cmdsn+UINT32_C(1),stat,7,1);
    const auto held=term.feed(epoch,plausible);
    require(held.code==InputCode::busy && !held.consumed &&
      term.next_local()==o.local.serial+1,"no new original while outward credit closed");
  }
  void credit(Original o,std::uint32_t next){
    const auto exact=nop_in(o,next,reserved,true);
    claim(o,EmissionKind::credit,exact);
    require(term.confirm(o,EmissionKind::credit,Observation::matched,exact)==Confirmed::reopened &&
      term.stage()==TerminalStage::write && term.write_stage()==State::idle &&
      !term.original() && !term.locally_active() && term.evidence()->credit_confirmed &&
      term.next_status()==next && term.next_command()==o.cmdsn+UINT32_C(1) &&
      term.confirm(o,EmissionKind::credit,Observation::matched,exact)==Confirmed::refused &&
      !term.abandon(o),"only observed credit update opens a fresh original");
    ++counts.credits;
  }
};
void normal(Counts& c){
  Rig r(c,reserved,reserved);r.check(0,1);
  const auto first=pattern(1024,19);
  const auto a=r.prepare(true,101,reserved,reserved,127,2,1,1,first,false,true);
  r.issue_good(a,reserved,127,first,1,3);
  const auto calls=r.back->calls;
  const auto early=r.term.feed(epoch,wire(nop_out(a,0,2)));
  require(early.code==InputCode::busy && !early.consumed && !r.term.evidence()->ack_accepted,
    "early echo before actual outgoing status/challenge not consumed");
  r.closed(a,reserved);r.status(a,reserved);r.closed(a,0);r.ping(a,0,2);
  const auto old_ack=r.ack(a,0,2,true);r.closed(a,0);
  require(r.back->calls==calls,"status/ping/ACK no lower mutation or flush");
  r.credit(a,0);r.check(1,3);
  const auto second=pattern(1024,31);
  const auto bkey=r.prepare(false,102,0,0,2046,2,2,3,second,true,true);
  r.issue_good(bkey,0,2046,second,2,4);
  const auto later=r.back->calls;
  require(!r.term.take(a,EmissionKind::response),"old original cannot claim new terminal");
  r.status(bkey,0);r.ping(bkey,1,4);(void)r.ack(bkey,1,4,true);
  r.closed(bkey,1);r.credit(bkey,1);
  require(r.back->calls==later && r.term.next_command()==1 && r.term.next_status()==1,
    "modular status/command and distinct ping/R2T tags under one actual owner");
  r.check(2,4);
  // Prior exact ACK cannot be parsed as a new task after credit is opened.
  // This selected profile does not implement other general NOP forms.
  const auto replay=r.term.feed(epoch,old_ack);
  require(replay.code==InputCode::fault && replay.consumed==old_ack.size() &&
    r.term.stage()==TerminalStage::fenced && r.term.next_local()==3 &&
    r.term.evidence()->original==bkey && r.term.evidence()->credit_confirmed &&
    r.back->calls==later,"old ACK does not replace last genuine result or consume task");
  r.check(2,4);++c.replay;
}
void terminal_faults(Counts& c){
  for(unsigned mode=0;mode<19;++mode){
    Rig r(c);r.check(0,1);
    const auto data=pattern(512,mode+41);
    const auto o=r.prepare(true,201,9,17,128,1,1,1,data);
    r.issue_good(o,17,128,data,1,2);
    const auto calls=r.back->calls;
    if(mode<2) {
      const auto exact=response(o,17);r.claim(o,EmissionKind::response,exact);
      const auto supplied=mode==0?response(o,17,true):Bytes{};
      require(r.term.confirm(o,EmissionKind::response,
        mode==0?Observation::matched:Observation::lost,supplied)==Confirmed::fenced,
        "changed status or lost delivery fences actual local result");
    } else {
      r.status(o,17);
      if(mode<4) {
        const auto exact=nop_in(o,18,2,false);r.claim(o,EmissionKind::ping,exact);
        const auto supplied=mode==2?nop_in(o,18,3,false):Bytes{};
        require(r.term.confirm(o,EmissionKind::ping,
          mode==2?Observation::matched:Observation::lost,supplied)==Confirmed::fenced,
          "changed or lost challenge fences actual local result");
      } else {
        r.ping(o,18,2);
        if(mode==18) {
          auto raw=wire(nop_out(o,18,2));const auto prefix=raw.size();
          append(raw,command(true,202,10,18,0,1));
          const auto got=r.term.feed(epoch,raw);
          require(got.code==InputCode::fault && got.consumed==prefix,
            "co-present new command before reopening credit cannot be retained");
        } else if(mode<13) {
          auto h=nop_out(o,18,2);Bytes data_out;
          switch(mode) {
            case 4:put(h,20,4,3);break; // wrong original target tag
            case 5:put(h,28,4,17);break; // original status not acknowledged
            case 6:put(h,24,4,12);break; // wrong current command number
            case 7:h[15]=Byte{1};break; // different actual LUN
            case 8:put(h,16,4,UINT32_C(77));break;
            case 9:h[0]=Byte{};break; // not immediate
            case 10:h[1]=Byte{};break; // not final canonical echo
            case 11:data_out=pattern(1,5);break; // forbidden echo payload
            case 12:break; // genuine header digest corruption below
            default:throw std::runtime_error("unreachable ACK control");
          }
          auto bad=wire(h,data_out);if(mode==12)bad.back()^=Byte{1};
          r.receive(bad,InputCode::fault,true);
        } else if(mode<15) {
          if(mode==13){
            const auto raw=wire(nop_out(o,18,2));
            const auto part=r.term.feed(epoch,std::span(raw).first(17));
            require(part.code==InputCode::ack_need && part.consumed==17 &&
              !r.term.evidence()->local_retired,"partial genuine ACK retained");
          }
          auto bad=o;++bad.itt;
          require(!r.term.abandon(bad) && r.term.abandon(o),"exact lost/partial ACK fence");
        } else {
          (void)r.ack(o,18,2,false);r.closed(o,18);
          if(mode==17)require(r.term.abandon(o),"lost credit before first claim");
          else {
            const auto exact=nop_in(o,18,reserved,true);r.claim(o,EmissionKind::credit,exact);
            const auto supplied=mode==15?nop_in(o,18,reserved,false):Bytes{};
            require(r.term.confirm(o,EmissionKind::credit,
              mode==15?Observation::matched:Observation::lost,supplied)==Confirmed::fenced,
              "changed/lost open credit cannot reopen even actually retired local owner");
          }
        }
      }
    }
    const auto e=r.term.evidence();const bool retired=mode>=15 && mode<=17;
    require(r.term.stage()==TerminalStage::fenced && r.term.original()==o && e &&
      e->original==o && e->source_code==Code::good && e->source_count==512 &&
      e->source_sequence==1 && e->response_confirmed==(mode>=2) &&
      e->ping_confirmed==(mode>=4) && e->ack_accepted==retired &&
      e->local_retired==retired && !e->credit_confirmed &&
      r.term.locally_active()!=retired &&
      r.term.write_stage()==(retired?State::idle:State::fenced) &&
      r.term.accepted_ack().has_value()==retired &&
      r.term.next_status()==(mode>=2?18U:17U) &&
      r.term.next_command()==10 && r.term.next_local()==2 &&
      r.back->calls==calls && r.term.issue(o)==Issued::not_ready &&
      !r.term.take(o,EmissionKind::response) && !r.term.take(o,EmissionKind::credit) &&
      !r.term.abandon(o),"fenced original truth, no rollback or further credit");
    const auto fresh=r.term.feed(epoch,command(true,202,10,r.term.next_status(),0,1));
    require(fresh.code==InputCode::fenced && !fresh.consumed && r.back->calls==calls,
      "lost/contradictory terminal refuses actual next original");
    r.check(1,2);++c.fences;if(retired)++c.post_retire;
  }
}
void backend_refusal(Counts& c){
  Rig r(c);r.check(0,1);const auto data=pattern(512,77);
  const auto o=r.prepare(true,301,9,17,128,1,1,1,data);
  const auto calls=r.back->calls;
  const auto writes=r.back->writes;const auto flushes=r.back->flushes;
  r.back->fail_at=calls;r.back->failure=0;
  require(r.term.issue(o)==Issued::fenced && r.back->calls==calls+1 &&
    r.back->writes==writes+1 && r.back->flushes==flushes,
    "real first next lower write fault, not fake source refusal");
  const auto e=r.term.evidence();
  require(e && e->original==o && e->source_code==Code::backend && !e->source_count &&
    e->source_sequence==0 && !e->response_confirmed && !e->ack_accepted &&
    !e->local_retired && !e->credit_confirmed && r.term.next_status()==17 &&
    r.term.next_local()==2 && r.term.locally_active() && r.term.write_stage()==State::fenced &&
    r.term.stage()==TerminalStage::fenced && !r.term.take(o,EmissionKind::response) &&
    !r.term.take(o,EmissionKind::ping) && !r.term.take(o,EmissionKind::credit),
    "real non-GOOD local result kept; no fabricated status, sense or retirement");
  r.check(0,1);++c.backend;
}
} // namespace
int main(int argc,char**){
  if(argc!=1)return 2;
  try {
    Counts c;normal(c);terminal_faults(c);backend_refusal(c);
    require(c.good==21 && c.status==19 && c.pings==17 && c.acks==5 && c.credits==2 &&
      c.fences==19 && c.post_retire==3 && c.backend==1 && c.replay==1 && c.cold==65,
      "preregister actual terminal matrix");
    std::cout<<"bounded iSCSI terminal: good=21; status=19; ping=17; ACK/local retired=5; credit=2; fences=19; post-retire=3; backend=1; replay=1; cold=65\n";
    return 0;
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
