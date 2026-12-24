#include "block_iscsi_terminal_v1.hpp"
#include "native_fs_fixture.hpp"
#include <iostream>
#include <vector>

namespace {
namespace q=flitzfs::iscsi_write_bridge_v1;namespace w=flitzfs::iscsi_frame_v1;
namespace b=flitzfs::block_v1;
using b::Byte;using b::Bytes;using b::Code;using b::Observation;
using q::Original;using q::InputCode;using q::TerminalStage;using q::EmissionKind;
using q::Issued;using q::Confirmed;using q::State;using q::DiscoveryProfile;
using q::ResidualKind;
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
enum class Kind {standard,cache6,cache10};
struct Query {
  Kind kind;std::uint32_t alloc,edtl;
  bool no_read_flag=false;
  unsigned page=8,control=0;bool dbd=false;
};
b::Discovery kind_of(Kind k) {
  switch(k) {
    case Kind::standard:return b::Discovery::inquiry;
    case Kind::cache6:return b::Discovery::cache6;
    case Kind::cache10:return b::Discovery::cache10;
  }
  throw std::runtime_error("unknown independent fixture kind");
}
std::optional<q::CacheQuery> cache_of(Query p){
  if(p.kind==Kind::standard)return {};
  return q::CacheQuery{p.kind==Kind::cache10,p.dbd,p.page,p.control};
}
w::Header head(std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat,
               std::uint32_t edtl,unsigned flags){
  w::Header h{};h[0]=Byte{1};h[1]=static_cast<Byte>(flags);
  put(h,16,4,itt);put(h,20,4,edtl);put(h,24,4,cmd);put(h,28,4,stat);return h;
}
w::Header query_header(Query p,std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat){
  auto h=head(itt,cmd,stat,p.edtl,p.no_read_flag?0x81U:0xc1U);
  switch(p.kind) {
    case Kind::standard:
      h[32]=Byte{0x12};require(p.alloc<=65535,"literal INQUIRY allocation width");
      put(h,35,2,p.alloc);break;
    case Kind::cache6:case Kind::cache10:{
      const bool ten=p.kind==Kind::cache10;
      require(p.alloc<=(ten?65535U:255U),"literal MODE SENSE allocation width");
      h[32]=ten?Byte{0x5a}:Byte{0x1a};
      h[33]=p.dbd?Byte{8}:Byte{};
      h[34]=static_cast<Byte>(p.control*64+p.page);
      put(h,ten?39U:36U,ten?2U:1U,p.alloc);break;
    }
  }
  return h;
}
// Independent literal full MODE SENSE bytes. Read-only capability proof:
// cached-write enable zero for current/default/changeable, no PS/DPOFUA,
// no invented block descriptors or mutable configuration.
Bytes intrinsic(Kind k){
  switch(k) {
    case Kind::standard:{
      Bytes v(36);v[3]=Byte{2};v[4]=Byte{31};
      constexpr char label[]="        PRIVATE TEST LUN    ";
      static_assert(sizeof(label)==29);
      for(std::size_t i=0;i<28;++i)v[i+8]=static_cast<Byte>(label[i]);
      return v;
    }
    case Kind::cache6:{
      Bytes v(24);v[0]=Byte{23};v[4]=Byte{8};v[5]=Byte{18};return v;
    }
    case Kind::cache10:{
      Bytes v(28);v[1]=Byte{26};v[8]=Byte{8};v[9]=Byte{18};return v;
    }
  }
  throw std::runtime_error("unknown independent fixture bytes");
}
struct Wanted {
  std::optional<b::AllocationReceipt> local;
  std::optional<q::CacheQuery> cache;
  std::optional<q::CacheSelect> select;
  std::uint32_t presented=0,sent=0,residual=0;
  ResidualKind kind=ResidualKind::none;Bytes payload;
};
Wanted expect(Query p){
  const auto full=intrinsic(p.kind);Wanted wv;wv.cache=cache_of(p);
  const auto size=static_cast<std::uint32_t>(full.size());
  wv.presented=(std::min)(size,p.alloc);
  wv.local=b::AllocationReceipt{p.alloc,size,wv.presented,p.alloc-wv.presented};
  wv.sent=(std::min)(wv.presented,p.edtl);
  if(p.edtl>wv.presented){wv.kind=ResidualKind::underflow;wv.residual=p.edtl-wv.presented;}
  else if(p.edtl<wv.presented){wv.kind=ResidualKind::overflow;wv.residual=wv.presented-p.edtl;}
  wv.payload.assign(full.begin(),full.begin()+static_cast<std::ptrdiff_t>(wv.sent));return wv;
}
w::Header data_header(Original o){
  w::Header h{};h[0]=Byte{0x25};h[1]=Byte{128};
  put(h,16,4,o.itt);put(h,20,4,reserved);
  put(h,28,4,o.cmdsn+UINT32_C(1));put(h,32,4,o.cmdsn);return h;
}
Bytes response(Original o,std::uint32_t stat,std::uint32_t pdus,
               ResidualKind kind,std::uint32_t residual){
  w::Header h{};h[0]=Byte{0x21};h[1]=Byte{128};
  if(kind==ResidualKind::overflow)h[1]|=Byte{4};
  if(kind==ResidualKind::underflow)h[1]|=Byte{2};
  put(h,16,4,o.itt);put(h,24,4,stat);put(h,28,4,o.cmdsn+UINT32_C(1));
  put(h,32,4,o.cmdsn);put(h,36,4,pdus);put(h,44,4,residual);return wire(h);
}
Bytes nop_in(Original o,std::uint32_t stat,std::uint32_t ttt,bool open){
  w::Header h{};h[0]=Byte{0x20};h[1]=Byte{128};put(h,16,4,reserved);
  put(h,20,4,ttt);put(h,24,4,stat);put(h,28,4,o.cmdsn+UINT32_C(1));
  put(h,32,4,open?o.cmdsn+UINT32_C(1):o.cmdsn);return wire(h);
}
Bytes nop_out(Original o,std::uint32_t stat,std::uint32_t ttt){
  w::Header h{};h[0]=Byte{64};h[1]=Byte{128};put(h,16,4,reserved);
  put(h,20,4,ttt);put(h,24,4,o.cmdsn+UINT32_C(1));put(h,28,4,stat);return wire(h);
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
  unsigned seed=0,queries=0,data=0,selects=0,offers=0,out=0,empty=0,
    statuses=0,pings=0,retired=0,credits=0,pre=0,parameters=0,coverage=0,late=0,backend=0,profile=0,cold=0;
};
struct Rig {
  std::shared_ptr<Ram> back=backing();q::Terminal term;Bytes expected=Bytes(1048576);
  Counts& counts;
  Rig(Counts& c,std::uint32_t cmd=9,std::uint32_t stat=17,
      DiscoveryProfile profile=DiscoveryProfile::known_queries_fixed_read_sync_cache_and_immutable_select):
    term(back,identity(),epoch,cmd,stat,profile),counts(c){}
  void check(std::uint64_t sequence,std::uint64_t objects){
    const auto actual=cold(*back);
    require(actual.sequence==sequence && actual.objects==objects && actual.image==expected,
      "complete independent raw discovery cold bytes");++counts.cold;
  }
  void receive(const Bytes& raw,InputCode want,bool ack=false,bool fragmented=false){
    if(fragmented) {
      const auto a=term.feed(epoch,std::span(raw).first(17));
      require(a.consumed==17 && a.code==(ack?InputCode::ack_need:InputCode::need),
        "actual one owned receiver partial");
      const auto z=term.feed(epoch,std::span(raw).subspan(17));
      require(z.code==want && z.consumed==raw.size()-17,"same actual receiver remainder");
    } else {
      const auto z=term.feed(epoch,raw);
      require(z.code==want && z.consumed==raw.size(),"actual frame consumed");
    }
  }
  void claim(Original o,EmissionKind kind,const Bytes& expected_frame){
    auto bad=o;bad.itt^=1;
    const auto other=kind==EmissionKind::response?EmissionKind::data:EmissionKind::response;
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
  void status(Original o,std::uint32_t stat,const Wanted& want){
    const auto exact=response(o,stat,want.sent?1U:0U,want.kind,want.residual);
    claim(o,EmissionKind::response,exact);
    require(term.confirm(o,EmissionKind::response,Observation::matched,exact)==Confirmed::advanced &&
      term.next_status()==stat+UINT32_C(1) && term.stage()==TerminalStage::ping &&
      term.evidence()->response_confirmed && !term.evidence()->local_retired,
      "only observed real response consumes StatSN");
    ++counts.statuses;
  }
  void ping(Original o,std::uint32_t next,std::uint32_t ttt){
    const auto exact=nop_in(o,next,ttt,false);claim(o,EmissionKind::ping,exact);
    require(term.confirm(o,EmissionKind::ping,Observation::matched,exact)==Confirmed::advanced &&
      term.next_status()==next && term.stage()==TerminalStage::waiting_ack &&
      term.evidence()->ping_confirmed && term.evidence()->ping_ttt==ttt &&
      !term.evidence()->ack_accepted && !term.evidence()->local_retired,
      "same actual status-bound challenge");++counts.pings;
  }
  void finish(Original o,std::uint32_t stat,std::uint32_t ttt,const Wanted& want){
    const auto next=stat+UINT32_C(1);status(o,stat,want);ping(o,next,ttt);
    const auto echo=nop_out(o,next,ttt);const auto foreign=term.feed(epoch+1,echo);
    require(foreign.code==InputCode::foreign && !foreign.consumed,"foreign echo unchanged");
    receive(echo,InputCode::ack_complete,true,true);
    const auto ack=term.accepted_ack();const auto e=term.evidence();
    require(ack && equal(ack->wire(),echo) && e && e->ack_accepted && e->local_retired &&
      !e->credit_confirmed && e->source_allocation==want.local && e->cache_query==want.cache &&
      e->cache_select==want.select &&
      term.stage()==TerminalStage::credit && term.write_stage()==State::idle &&
      !term.locally_active() && term.original()==o,"actual local receipt retirement before credit");
    ++counts.retired;
    const auto plausible=wire(query_header({Kind::standard,4,4},o.itt+1,
      o.cmdsn+UINT32_C(1),next));
    const auto held=term.feed(epoch,plausible);
    require(held.code==InputCode::busy && !held.consumed && term.next_local()==o.local.serial+1,
      "new query cannot enter before actual credit");
    const auto credit=nop_in(o,next,reserved,true);claim(o,EmissionKind::credit,credit);
    require(term.confirm(o,EmissionKind::credit,Observation::matched,credit)==Confirmed::reopened &&
      term.stage()==TerminalStage::write && term.write_stage()==State::idle &&
      !term.original() && !term.locally_active() && term.evidence()->credit_confirmed &&
      term.evidence()->source_allocation==want.local && term.evidence()->cache_query==want.cache &&
      term.evidence()->cache_select==want.select &&
      term.next_status()==next,
      "actual matching credit opens one next original");++counts.credits;
  }
  void seed(std::uint32_t cmd,std::uint32_t stat,std::uint64_t serial=1,
      std::uint32_t ttt=1,std::uint32_t lba=128,unsigned salt=17,
      std::uint64_t seq=1,std::uint64_t objects=2,bool fua=false){
    const Original o{epoch,100+static_cast<std::uint32_t>(serial),cmd,512,{epoch,serial}};
    auto h=head(o.itt,cmd,stat,512,0xa1);h[32]=Byte{0x2a};
    if(fua)h[33]=Byte{8};
    put(h,34,4,lba);put(h,39,2,1);const auto data=pattern(512,salt);
    receive(wire(h),InputCode::burst,false,true);
    require(term.original()==o,"same actual query-enabled owner first normal write");
    w::Header r{};r[0]=Byte{0x31};r[1]=Byte{128};
    put(r,16,4,o.itt);put(r,20,4,ttt);put(r,24,4,stat);
    put(r,28,4,cmd+UINT32_C(1));put(r,32,4,cmd);put(r,44,4,512);
    const auto want_offer=wire(r);const auto offer=term.take_offer(o);
    require(offer && offer->original==o && offer->ttt==ttt &&
      equal(offer->frame.wire(),want_offer) && term.confirm_offer(o,want_offer),
      "actual same owned R2T");
    w::Header out{};out[0]=Byte{5};out[1]=Byte{128};
    put(out,16,4,o.itt);put(out,20,4,ttt);put(out,28,4,stat);
    receive(wire(out,data),InputCode::ready,false,true);
    const auto flush=back->flushes;
    require(term.issue(o)==Issued::response && back->flushes>=flush+3 &&
      term.evidence()->source_count==512 && term.evidence()->source_sequence==seq &&
      !term.evidence()->discovery && !term.evidence()->source_allocation &&
      !term.evidence()->cache_query && !term.evidence()->cache_select &&
      !term.evidence()->fixed_read && !term.evidence()->sync &&
      !term.evidence()->payload_planned && !term.evidence()->residual_count,
      "same actual legacy write, no simulated source or data-in");
    std::copy(data.begin(),data.end(),expected.begin()+static_cast<std::ptrdiff_t>(lba)*512);
    const auto calls=back->calls;finish(o,stat,ttt+1,{});
    require(back->calls==calls,"exact write terminal no lower mutations");
    check(seq,objects);++counts.seed;
  }
  Original prepare(Query p,std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat,
                   std::uint64_t local){
    const auto calls=back->calls;const auto reads=back->read_calls;
    const Original o{epoch,itt,cmd,p.edtl,{epoch,local}};
    const auto raw=wire(query_header(p,itt,cmd,stat));
    receive(raw,InputCode::ready,false,true);
    require(term.original()==o && term.locally_active() && term.write_stage()==State::ready &&
      term.stage()==TerminalStage::write && term.next_local()==local+1 &&
      term.next_command()==cmd+UINT32_C(1) && term.next_status()==stat &&
      back->calls==calls && back->read_calls==reads && !term.take_offer(o),
      "actual query original ready, no lower read before real issue, no R2T");
    auto bad=o;++bad.itt;require(term.issue(bad)==Issued::not_ready,"foreign original not executed");
    return o;
  }
  Wanted issue(Original o,Query p,std::uint32_t stat,std::uint64_t seq){
    const auto reads=back->read_calls;const auto calls=back->calls;const auto want=expect(p);
    require(term.issue(o)==(want.sent?Issued::data:Issued::response) &&
      term.issue(o)==Issued::not_ready && term.write_stage()==State::claimed &&
      term.stage()==(want.sent?TerminalStage::data:TerminalStage::response) &&
      back->read_calls>reads && back->calls==calls,
      "actual healthy existing source query, no lower writes or flushes");
    const auto e=term.evidence();
    require(e && e->original==o && e->source_code==Code::good &&
      e->source_count==want.presented && e->source_sequence==seq &&
      e->discovery==kind_of(p.kind) && e->source_allocation==want.local &&
      e->cache_query==cache_of(p) && !e->cache_select && !e->fixed_read && !e->sync &&
      e->payload_planned==want.sent && !e->payload_confirmed && !e->data_pdus_confirmed &&
      e->residual_kind==want.kind && e->residual_count==want.residual &&
      !e->response_confirmed && !e->local_retired && term.next_status()==stat,
      "actual source CDB allocation vs original EDTL projection, no hidden count");
    return want;
  }
  void data(Original o,const Wanted& want,std::uint32_t stat){
    if(!want.sent){
      require(!term.take(o,EmissionKind::data) && term.stage()==TerminalStage::response &&
        !term.evidence()->data_pdus_confirmed,"zero wire bytes no Data-In");
      return;
    }
    const auto exact=wire(data_header(o),want.payload);
    require(!term.take(o,EmissionKind::response),"status cannot precede actual Data-In");
    claim(o,EmissionKind::data,exact);
    require(term.confirm(o,EmissionKind::data,Observation::matched,exact)==Confirmed::advanced &&
      term.stage()==TerminalStage::response && term.next_status()==stat &&
      term.evidence()->payload_confirmed==want.sent &&
      term.evidence()->data_pdus_confirmed==1 && !term.evidence()->response_confirmed &&
      term.confirm(o,EmissionKind::data,Observation::matched,exact)==Confirmed::refused,
      "exact one observed bounded Data-In, not an observed status");
    ++counts.data;
  }
};


struct Selection {bool ten;unsigned length;};
w::Header select_header(Selection p,std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat){
  auto h=head(itt,cmd,stat,p.length,p.length?0xa1U:0x81U);
  h[32]=p.ten?Byte{0x55}:Byte{0x15};h[33]=Byte{0x10};
  put(h,p.ten?39U:36U,p.ten?2U:1U,p.length);return h;
}
Bytes literal_list(Selection p) {
  const auto header=p.ten?8U:4U;
  require(!p.length || p.length==header || p.length==header+20,
    "independent fixed cache-list shape");
  Bytes bytes(p.length);
  if(p.length==header+20){bytes[header]=Byte{8};bytes[header+1]=Byte{18};}
  return bytes;
}
q::CacheSelect selected(Selection p,const Bytes& body) {
  q::CacheSelect result{p.ten,p.length,true,{}};
  require(body.size()==p.length && body.size()<=result.parameters.size(),
    "independent complete selection evidence bound");
  std::copy(body.begin(),body.end(),result.parameters.begin());return result;
}
Original prepare_select(Rig& r,Selection p,std::uint32_t itt,std::uint32_t cmd,
    std::uint32_t stat,std::uint64_t serial) {
  const Original o{epoch,itt,cmd,p.length,{epoch,serial}};
  const auto calls=r.back->calls;const auto reads=r.back->read_calls;
  r.receive(wire(select_header(p,itt,cmd,stat)),p.length?InputCode::burst:InputCode::ready,
    false,true);
  require(r.term.original()==o && r.term.locally_active() &&
    r.term.next_command()==cmd+UINT32_C(1) && r.term.next_status()==stat &&
    r.term.next_local()==serial+1 && r.back->calls==calls && r.back->read_calls==reads &&
    r.term.write_stage()==(p.length?State::offer:State::ready),
    "real original selection reserved without lower effect");
  auto wrong=o;wrong.itt^=1;
  require(r.term.issue(wrong)==Issued::not_ready && !r.term.take_offer(wrong),
    "foreign original cannot take selected source");
  if(p.length)require(r.term.issue(o)==Issued::not_ready,"no issue before complete list");
  else require(!r.term.take_offer(o),"zero length no Data-Out offer");
  return o;
}
void grant_offer(Rig& r,Original o,std::uint32_t stat,std::uint32_t ttt) {
  const auto reads=r.back->read_calls;const auto calls=r.back->calls;
  w::Header h{};h[0]=Byte{0x31};h[1]=Byte{128};
  put(h,16,4,o.itt);put(h,20,4,ttt);put(h,24,4,stat);
  put(h,28,4,o.cmdsn+UINT32_C(1));put(h,32,4,o.cmdsn);put(h,44,4,o.expected);
  const auto exact=wire(h);auto bad=o;++bad.itt;
  const auto offer=r.term.take_offer(o);
  require(offer && offer->original==o && offer->ttt==ttt &&
    offer->r2tsn==0 && offer->offset==0 && offer->length==o.expected &&
    equal(offer->frame.wire(),exact) && !r.term.take_offer(o) &&
    !r.term.confirm_offer(bad,exact) && r.term.confirm_offer(o,exact) &&
    r.term.write_stage()==State::collecting && r.back->read_calls==reads &&
    r.back->calls==calls && r.term.issue(o)==Issued::not_ready,
    "same exact actual R2T on retained selection");++r.counts.offers;
}
w::Header out_header(Original o,std::uint32_t stat,std::uint32_t ttt,
    std::uint32_t sn,std::uint32_t offset,bool final) {
  w::Header h{};h[0]=Byte{5};h[1]=final?Byte{128}:Byte{};
  put(h,16,4,o.itt);put(h,20,4,ttt);put(h,28,4,stat);
  put(h,36,4,sn);put(h,40,4,offset);return h;
}
void supply(Rig& r,Original o,std::uint32_t stat,std::uint32_t ttt,const Bytes& body) {
  const auto calls=r.back->calls;const auto reads=r.back->read_calls;
  require(body.size()==o.expected && body.size()>=4,"actual selected body bound");
  r.receive(wire(out_header(o,stat,ttt,0,0,false),std::span(body).first(2)),InputCode::segment,
    false,true);++r.counts.out;
  require(r.term.issue(o)==Issued::not_ready,"partial selected body not ready");
  r.receive(wire(out_header(o,stat,ttt,1,2,false)),InputCode::segment);
  ++r.counts.out;++r.counts.empty;
  require(r.term.issue(o)==Issued::not_ready,"empty PDU does not finish parameter list");
  r.receive(wire(out_header(o,stat,ttt,2,2,true),std::span(body).subspan(2)),InputCode::ready,
    false,true);++r.counts.out;
  require(r.term.write_stage()==State::ready && !r.term.take_offer(o) &&
    r.back->calls==calls && r.back->read_calls==reads,
    "actual complete data/sequence coverage stays before local issue");
}
Wanted issue_select(Rig& r,Original o,Selection p,const Bytes& body,std::uint64_t seq) {
  Wanted want;want.select=selected(p,body);
  const auto calls=r.back->calls;const auto reads=r.back->read_calls;
  require(r.term.issue(o)==Issued::response && r.term.issue(o)==Issued::not_ready &&
    r.term.stage()==TerminalStage::response && r.term.write_stage()==State::claimed &&
    r.back->calls==calls && r.back->read_calls>reads && r.term.sequence()==seq,
    "actual unchanged B2 list precheck+healthy read, no write or barrier");
  const auto e=r.term.evidence();
  require(e && e->original==o && e->source_code==Code::good &&
    e->source_count==p.length && e->source_sequence==seq &&
    e->cache_select==want.select && !e->source_allocation && !e->cache_query &&
    !e->fixed_read && !e->sync && !e->discovery && !e->payload_planned &&
    !e->payload_confirmed && !e->data_pdus_confirmed && !e->data_sequences_confirmed &&
    !e->residual_count && e->residual_kind==ResidualKind::none &&
    !e->response_confirmed && !e->local_retired && !r.term.take(o,EmissionKind::data),
    "actual consumed exact immutable list, no Data-In or invented receipt");
  return want;
}
void cache_read(Rig& r,std::uint32_t cmd,std::uint32_t stat,std::uint64_t serial,
    std::uint32_t ttt,bool ten) {
  const Query p{ten?Kind::cache10:Kind::cache6,ten?28U:24U,ten?28U:24U,
    false,8,0,true};
  const auto o=r.prepare(p,800+static_cast<std::uint32_t>(serial),cmd,stat,serial);
  const auto want=r.issue(o,p,stat,1);
  r.data(o,want,stat);r.finish(o,stat,ttt,want);
  r.check(1,2);++r.counts.queries;
}
void normal(Counts& c){
  auto cmd=reserved-UINT32_C(1),stat=reserved-UINT32_C(1);
  Rig r(c,cmd,stat);r.check(0,1);r.seed(cmd,stat);++cmd;++stat;
  cache_read(r,cmd,stat,2,3,false);++cmd;++stat;
  const std::array<Selection,6> rows{{{false,0},{false,4},{false,24},
    {true,0},{true,8},{true,28}}};
  std::uint32_t ttt=4;
  const auto baseline=r.back->calls;
  for(std::size_t i=0;i<rows.size();++i){
    const auto p=rows[i];const auto payload=literal_list(p);
    const auto o=prepare_select(r,p,400+static_cast<std::uint32_t>(i),cmd,stat,
      static_cast<std::uint64_t>(i)+3);
    if(p.length){grant_offer(r,o,stat,ttt);supply(r,o,stat,ttt,payload);++ttt;}
    const auto want=issue_select(r,o,p,payload,1);
    r.finish(o,stat,ttt,want);++ttt;
    require(r.term.sequence()==1 && r.back->calls==baseline,
      "complete local selection and confirmation never alter storage or WCE");
    r.check(1,2);++c.selects;++cmd;++stat;
  }
  require(ttt==14,"independent selected R2T/challenge ordinals");
  cache_read(r,cmd,stat,9,ttt,true);++cmd;++stat;++ttt;
  r.seed(cmd,stat,10,ttt,256,31,2,3,true);++cmd;++stat;
  require(r.term.next_local()==11 && r.term.next_command()==cmd && r.term.next_status()==stat,
    "same owner query/immutable list/next actual write generations and counters");
}
void pre_refusals(Counts& c){
  const std::array<DiscoveryProfile,5> old{{
    DiscoveryProfile::write_only,DiscoveryProfile::known_queries,
    DiscoveryProfile::known_queries_and_fixed_read,
    DiscoveryProfile::known_queries_fixed_read_and_synchronize,
    DiscoveryProfile::known_queries_fixed_read_sync_and_cache_query
  }};
  for(unsigned fault=0;fault<20;++fault){
    Rig r(c,9,17,fault<old.size()?old[fault]:
      DiscoveryProfile::known_queries_fixed_read_sync_cache_and_immutable_select);
    auto h=select_header({true,28},500,9,17);Bytes payload;
    switch(fault){
      case 0:case 2:case 4:h=select_header({false,0},500,9,17);break;
      case 1:case 3:break; // all old profiles refuse selected input route
      case 5:h[0]=Byte{0x41};break;
      case 6:h[15]=Byte{1};break;
      case 7:h[1]=Byte{0xe1};break;
      case 8:h[1]=Byte{0x81};break;
      case 9:put(h,20,4,27);break;
      case 10:h[34]=Byte{1};break;
      case 11:h[33]=Byte{};break; // PF clear
      case 12:h[33]=Byte{0x11};break; // save page not supported
      case 13:h[41]=Byte{1};break;
      case 14:h[47]=Byte{1};break;
      case 15:h=select_header({true,9},500,9,17);break;
      case 16:payload=pattern(1,3);break;
      case 17:h=select_header({false,0},500,9,17);h[1]=Byte{0xa1};break;
      case 18:put(h,28,4,18);break;
      case 19:h=head(500,9,17,0,0x81);h[32]=Byte{0x42};break;
      default:throw std::runtime_error("unreachable preissue control");
    }
    const auto calls=r.back->calls;const auto reads=r.back->read_calls;
    r.receive(wire(h,payload),InputCode::fault);
    require(r.term.stage()==TerminalStage::fenced && !r.term.original() &&
      !r.term.evidence() && r.term.next_local()==1 && r.term.next_command()==9 &&
      r.term.next_status()==17 && r.back->calls==calls && r.back->read_calls==reads,
      "unselected/invalid original refused before actual source/health read");
    r.check(0,1);++c.pre;
  }
  auto back=backing();bool refused=false;
  try{q::Terminal t(back,identity(),epoch,9,17,static_cast<DiscoveryProfile>(123));(void)t;}
  catch(const std::runtime_error&){refused=true;}
  require(refused && back->extent()==0 && back->calls==0 && back->read_calls==0,
    "invalid profile refused before actual writer creation");++c.profile;
}
void parameter_faults(Counts& c){
  for(unsigned mode=0;mode<8;++mode){
    Rig r(c);r.check(0,1);
    const Selection p{(mode%2)!=0,(mode%2)!=0?28U:24U};
    auto body=literal_list(p);const auto h=p.ten?8U:4U;
    switch(mode){
      case 0:body[0]=Byte{1};break;
      case 1:body[7]=Byte{8};break;
      case 2:body[h]=Byte{0x88};break; // PS
      case 3:body[h]=Byte{0x0a};break;
      case 4:body[h+1]=Byte{17};break;
      case 5:body[h+2]=Byte{4};break; // WCE=1 request refused
      case 6:body[h+2]=Byte{1};break; // other cache setting, no mutation
      case 7:body.back()=Byte{1};break;
      default:throw std::runtime_error("unreachable immutable body control");
    }
    const auto o=prepare_select(r,p,600,9,17,1);
    grant_offer(r,o,17,1);supply(r,o,17,1,body);
    const auto calls=r.back->calls;const auto reads=r.back->read_calls;
    require(r.term.issue(o)==Issued::fenced && r.back->calls==calls &&
      r.back->read_calls==reads && r.term.sequence()==0,
      "real B2 owner rejects changed body before actual backend read");
    const auto e=r.term.evidence();
    require(e && e->cache_select==std::optional<q::CacheSelect>{selected(p,body)} &&
      e->original==o && e->source_code==Code::parameters &&
      !e->source_count && !e->source_allocation && !e->payload_planned &&
      !e->response_confirmed && !e->local_retired && !e->credit_confirmed &&
      r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
      r.term.next_status()==17 && r.term.next_local()==2 &&
      !r.term.take(o,EmissionKind::response) && !r.term.take(o,EmissionKind::data),
      "actual retained parameter error, no fabricated GOOD or sense");
    r.check(0,1);++c.parameters;
  }
}
void coverage_faults(Counts& c){
  for(unsigned mode=0;mode<6;++mode){
    Rig r(c);r.check(0,1);const Selection p{false,24};
    auto body=literal_list(p);const auto o=prepare_select(r,p,700,9,17,1);
    grant_offer(r,o,17,1);
    const auto calls=r.back->calls;const auto reads=r.back->read_calls;
    auto h=out_header(o,17,1,0,0,true);
    switch(mode){
      case 0:put(h,20,4,2);break;
      case 1:put(h,36,4,1);break;
      case 2:put(h,40,4,1);break;
      case 3:body.resize(3);break;
      case 4:body.push_back(Byte{});break;
      case 5:
        r.receive(wire(out_header(o,17,1,0,0,false),body),InputCode::segment);
        ++c.out;require(r.term.issue(o)==Issued::not_ready,"whole bytes without F not ready");
        h=out_header(o,17,1,1,24,true);body.resize(1);break;
      default:throw std::runtime_error("unreachable input coverage control");
    }
    r.receive(wire(h,body),InputCode::fault);
    require(r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
      r.term.original()==o && !r.term.evidence() && r.term.sequence()==0 &&
      r.term.next_local()==2 && r.term.next_status()==17 &&
      r.back->calls==calls && r.back->read_calls==reads &&
      r.term.issue(o)==Issued::not_ready && !r.term.take(o,EmissionKind::response),
      "coverage fault fences reserved original without service issue or terminal");
    r.check(0,1);++c.coverage;
  }
}
void late_faults(Counts& c){
  for(unsigned mode=0;mode<3;++mode){
    Rig r(c);r.check(0,1);
    const Selection p=mode==0?Selection{false,0}:mode==1?Selection{true,8}:Selection{false,24};
    const auto body=literal_list(p);const auto o=prepare_select(r,p,900,9,17,1);
    std::uint32_t challenge=1;
    if(p.length){grant_offer(r,o,17,1);supply(r,o,17,1,body);++challenge;}
    const auto want=issue_select(r,o,p,body,0);const auto calls=r.back->calls;
    if(mode==0)require(r.term.abandon(o),"actual selected local success late abandoned");
    else if(mode==1){
      const auto exact=response(o,17,0,ResidualKind::none,0);
      r.claim(o,EmissionKind::response,exact);
      require(r.term.confirm(o,EmissionKind::response,Observation::lost,{})==Confirmed::fenced,
        "true selected status lost");
    } else {
      r.status(o,17,want);r.ping(o,18,challenge);
      r.receive(nop_out(o,18,challenge+1),InputCode::fault,true);
    }
    const auto e=r.term.evidence();
    require(e && e->original==o && e->source_code==Code::good &&
      e->source_count==p.length && e->cache_select==want.select && e->source_sequence==0 &&
      e->response_confirmed==(mode==2) && e->ping_confirmed==(mode==2) &&
      !e->ack_accepted && !e->local_retired && !e->credit_confirmed &&
      r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
      r.term.locally_active() && r.term.next_status()==(mode==2?18U:17U) &&
      r.back->calls==calls && !r.term.take(o,EmissionKind::credit),
      "real selected result held, no false terminal or rollback inference");
    r.check(0,1);++c.late;
  }
}
void read_failure(Counts& c){
  Rig r(c);r.check(0,1);const Selection p{true,28};const auto body=literal_list(p);
  const auto o=prepare_select(r,p,1000,9,17,1);
  grant_offer(r,o,17,1);supply(r,o,17,1,body);
  const auto& raw=r.back->durable_bytes();
  const std::array<Byte,8> magic{Byte{'F'},Byte{'L'},Byte{'T'},Byte{'X'},
    Byte{'P'},Byte{'G'},Byte{'0'},Byte{'1'}};
  require(raw.size()>=65536+magic.size() &&
    std::equal(magic.begin(),magic.end(),raw.begin()) &&
    std::equal(magic.begin(),magic.end(),raw.begin()+65536),"actual two selected fixed root peers");
  const auto calls=r.back->calls;const auto reads=r.back->read_calls;
  r.back->unreadable_offsets={0,65536};
  require(r.term.issue(o)==Issued::fenced && r.back->read_calls>reads && r.back->calls==calls,
    "both actual selected root locations unreadable, true lower fault");
  const auto e=r.term.evidence();
  require(e && e->cache_select==std::optional<q::CacheSelect>{selected(p,body)} &&
    e->source_code==Code::backend && e->source_sequence==0 &&
    !e->source_count && !e->source_allocation && !e->payload_planned &&
    !e->response_confirmed && !e->local_retired &&
    r.term.next_status()==17 && r.term.next_local()==2 &&
    r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
    r.term.locally_active() && !r.term.take(o,EmissionKind::response),
    "real selected backend error no fabricated terminal");
  r.check(0,1);++c.backend;
}
} // namespace
int main(int argc,char**){
  if(argc!=1)return 2;
  try {
    Counts c;normal(c);pre_refusals(c);parameter_faults(c);coverage_faults(c);late_faults(c);read_failure(c);
    require(c.seed==2 && c.queries==2 && c.data==2 && c.selects==6 &&
      c.offers==21 && c.out==46 && c.empty==15 && c.statuses==11 && c.pings==11 &&
      c.retired==10 && c.credits==10 && c.pre==20 && c.parameters==8 &&
      c.coverage==6 && c.late==3 && c.backend==1 && c.profile==1 && c.cold==67,
      "preregister actual immutable select terminal matrix");
    std::cout<<"bounded iSCSI immutable cache select: writes/query=2/2; select=6; select R2T/Out/empty=21/46/15; status/ping=11/11; retire/credit=10/10; pre/parameters/coverage=20/8/6; late=3; read fault=1; profile=1; cold=67\n";
    return 0;
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
