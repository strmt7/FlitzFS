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
  unsigned seed=0,queries=0,data=0,zero=0,exact=0,under=0,over=0,
    statuses=0,pings=0,retired=0,credits=0,pre=0,fences=0,backend=0,profile=0,cold=0;
};
struct Rig {
  std::shared_ptr<Ram> back=backing();q::Terminal term;Bytes expected=Bytes(1048576);
  Counts& counts;
  Rig(Counts& c,std::uint32_t cmd=9,std::uint32_t stat=17,
      DiscoveryProfile profile=DiscoveryProfile::known_queries_fixed_read_sync_and_cache_query):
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
      !term.evidence()->cache_query && !term.evidence()->fixed_read && !term.evidence()->sync &&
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
      e->cache_query==cache_of(p) && !e->fixed_read && !e->sync &&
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

void normal(Counts& c){
  auto cmd=reserved-UINT32_C(1),stat=reserved-UINT32_C(1);
  Rig r(c,cmd,stat);r.check(0,1);r.seed(cmd,stat);++cmd;++stat;
  std::vector<Query> rows;
  // All 24 selected combinations of form, current/changeable/default,
  // caching/all page, and actual DBD bit; none selects mutable cache.
  for(const auto kind:{Kind::cache6,Kind::cache10})
    for(unsigned control=0;control<3;++control)
      for(const unsigned page:{8U,63U})
        for(const bool dbd:{false,true}){
          const std::uint32_t n=kind==Kind::cache6?24U:28U;
          rows.push_back({kind,n,n,false,page,control,dbd});
        }
  const std::array<Query,8> bounds{{
    {Kind::cache6,255,255,false,8,0,true},
    {Kind::cache10,65535,reserved,false,63,2,true},
    {Kind::cache6,5,2,false,8,1,false},
    {Kind::cache10,9,20,false,63,0,true},
    {Kind::cache6,0,0,true,8,2,false},
    {Kind::cache10,0,1,false,8,1,true},
    {Kind::cache6,24,0,false,63,0,false},
    {Kind::cache10,28,3,false,8,2,false}
  }};
  rows.insert(rows.end(),bounds.begin(),bounds.end());
  require(rows.size()==32,"independently bounded cache query matrix");
  const auto calls=r.back->calls;
  for(std::size_t i=0;i<rows.size();++i){
    const auto p=rows[i];const auto ordinal=static_cast<std::uint32_t>(i);
    const auto o=r.prepare(p,400+ordinal,cmd,stat,static_cast<std::uint64_t>(i)+2);
    const auto want=r.issue(o,p,stat,1);
    // Full-output rows compare every literal header/cache byte. Boundary
    // rows independently check actual source counts, allocation and the
    // exact observed projected prefix; unoffered bytes are not public evidence.
    if(i==24)require(want.presented==24 && want.sent==24 && want.residual==231,
      "six-byte CDB maximum allocation remains bounded");
    if(i==25)require(want.presented==28 && want.sent==28 &&
      want.residual==reserved-UINT32_C(28),"ten-byte allocation and independent max EDTL");
    if(i==26)require(want.presented==5 && want.sent==2 && want.residual==3 &&
      want.local->residual==0 && want.kind==ResidualKind::overflow,
      "distinct truncated CDB output and external overflow");
    if(i==27)require(want.presented==9 && want.sent==9 && want.residual==11,
      "independent short local length underflows external expectation");
    if(i==30)require(!want.sent && want.presented==24 && want.residual==24,
      "actual presented cache response with zero external EDTL");
    const auto early=r.term.feed(epoch,nop_out(o,stat+UINT32_C(1),3+ordinal));
    require(early.code==InputCode::busy && !early.consumed,"early ACK before actual status");
    r.data(o,want,stat);r.finish(o,stat,3+ordinal,want);
    require(r.back->calls==calls && r.term.sequence()==1,
      "actual MODE SENSE cannot change WCE, write, flush or checkpoint");
    r.check(1,2);++c.queries;
    if(!want.sent)++c.zero;
    if(want.kind==ResidualKind::none)++c.exact;
    else if(want.kind==ResidualKind::underflow)++c.under;else ++c.over;
    ++cmd;++stat;
  }
  // Same actual owner and receiver, fresh subsequent FUA write. No
  // lingering cache query or pretend mutation from the earlier reads.
  r.seed(cmd,stat,34,35,256,31,2,3,true);++cmd;++stat;
  require(r.term.next_local()==35 && r.term.next_command()==cmd && r.term.next_status()==stat,
    "modular counters across ordinary, cache query and subsequent FUA");
}
void pre_refusals(Counts& c){
  const std::array<DiscoveryProfile,4> old{{
    DiscoveryProfile::write_only,DiscoveryProfile::known_queries,
    DiscoveryProfile::known_queries_and_fixed_read,
    DiscoveryProfile::known_queries_fixed_read_and_synchronize
  }};
  for(unsigned fault=0;fault<19;++fault){
    Rig r(c,9,17,fault<old.size()?old[fault]:
      DiscoveryProfile::known_queries_fixed_read_sync_and_cache_query);
    auto h=query_header({Kind::cache10,28,28},500,9,17);Bytes payload;
    switch(fault){
      case 0:case 1:case 2:case 3:break; // all old profiles refuse same valid source
      case 4:h[15]=Byte{1};break;
      case 5:h[0]=Byte{0x41};break;
      case 6:h[1]=Byte{0xe1};break;
      case 7:h[1]=Byte{0x81};break;
      case 8:h[47]=Byte{1};break;
      case 9:h[35]=Byte{1};break; // unsupported subpage
      case 10:h[33]=Byte{0x10};break; // unsupported LLBAA
      case 11:h[34]=Byte{0xc8};break; // saved page
      case 12:h[34]=Byte{0x0a};break; // other mode page
      case 13:h[36]=Byte{1};break; // reserved MODE SENSE10
      case 14:h[41]=Byte{1};break; // CDB control
      case 15:payload=pattern(1,3);break;
      case 16: // valid zero MODE SELECT6 local shape is NOT a query
        h=head(500,9,17,0,0x81);h[32]=Byte{0x15};h[33]=Byte{0x10};break;
      case 17:
        h=head(500,9,17,0,0x81);h[32]=Byte{0x55};h[33]=Byte{0x10};break;
      case 18: // zero-list UNMAP remains a separately held operation
        h=head(500,9,17,0,0x81);h[32]=Byte{0x42};break;
      default:throw std::runtime_error("unreachable preissue control");
    }
    const auto calls=r.back->calls;const auto reads=r.back->read_calls;
    r.receive(wire(h,payload),InputCode::fault);
    require(r.term.stage()==TerminalStage::fenced && !r.term.original() &&
      !r.term.evidence() && r.term.next_local()==1 && r.term.next_command()==9 &&
      r.term.next_status()==17 && r.back->calls==calls && r.back->read_calls==reads,
      "unselected or malformed cache/mutator refused before real source");
    r.check(0,1);++c.pre;
  }
  auto back=backing();bool refused=false;
  try{q::Terminal t(back,identity(),epoch,9,17,static_cast<DiscoveryProfile>(123));(void)t;}
  catch(const std::runtime_error&){refused=true;}
  require(refused && back->extent()==0 && back->calls==0 && back->read_calls==0,
    "invalid profile refused before actual writer creation");++c.profile;
}
void terminal_faults(Counts& c){
  for(unsigned mode=0;mode<7;++mode){
    Rig r(c);r.check(0,1);
    const Query p=mode==6?Query{Kind::cache6,0,1}:Query{Kind::cache10,28,4};
    const auto o=r.prepare(p,600,9,17,1);const auto want=r.issue(o,p,17,0);
    const auto calls=r.back->calls;
    if(mode<3){
      const auto exact=wire(data_header(o),want.payload);r.claim(o,EmissionKind::data,exact);
      auto changed=want.payload;auto h=data_header(o);
      if(mode==0)changed[0]^=Byte{1};
      if(mode==2)put(h,40,4,1);
      const auto raw=mode==1?Bytes{}:wire(h,changed);
      require(r.term.confirm(o,EmissionKind::data,mode==1?Observation::lost:Observation::matched,
        raw)==Confirmed::fenced,"actual Data-In mismatch/loss does not become status");
    } else {
      r.data(o,want,17);
      if(mode==5){
        r.status(o,17,want);r.ping(o,18,1);
        r.receive(nop_out(o,18,2),InputCode::fault,true);
      } else {
        const auto exact=response(o,17,want.sent?1U:0U,want.kind,want.residual);
        r.claim(o,EmissionKind::response,exact);
        const auto wrong=response(o,17,mode==3?0U:(want.sent?1U:0U),
          want.kind,mode==3?want.residual:want.residual+1);
        require(r.term.confirm(o,EmissionKind::response,Observation::matched,wrong)==Confirmed::fenced,
          "actual Data-In count or logical residual drift refuses status");
      }
    }
    const auto e=r.term.evidence();const bool confirmed_data=mode>=3 && mode<=5;
    require(e && e->original==o && e->source_code==Code::good &&
      e->source_count==want.presented && e->source_sequence==0 &&
      e->source_allocation==want.local && e->cache_query==want.cache &&
      e->payload_planned==want.sent &&
      e->payload_confirmed==(confirmed_data?want.sent:0U) &&
      e->data_pdus_confirmed==(confirmed_data?1U:0U) &&
      e->response_confirmed==(mode==5) && e->ping_confirmed==(mode==5) &&
      !e->ack_accepted && !e->local_retired && !e->credit_confirmed &&
      r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
      r.term.locally_active() && r.term.original()==o && r.term.next_local()==2 &&
      r.term.next_status()==(mode==5?18U:17U) && r.back->calls==calls &&
      !r.term.take(o,EmissionKind::data) && !r.term.take(o,EmissionKind::response) &&
      !r.term.take(o,EmissionKind::credit) && r.term.issue(o)==Issued::not_ready,
      "retained actual query receipt, no fake retirement or credit");
    const auto fresh=r.term.feed(epoch,wire(query_header(p,601,10,r.term.next_status())));
    require(fresh.code==InputCode::fenced && !fresh.consumed,"no new original after terminal fence");
    r.check(0,1);++c.fences;
  }
}
void read_failure(Counts& c){
  Rig r(c);r.check(0,1);const Query p{Kind::cache6,24,24,false,63,2,true};
  const auto o=r.prepare(p,700,9,17,1);
  const auto& raw=r.back->durable_bytes();
  // Qualify actual default fixed mirrored peer locations before injecting
  // a real lower read fault: literal stock root magic at both enrolled slots.
  const std::array<Byte,8> magic{Byte{'F'},Byte{'L'},Byte{'T'},Byte{'X'},
    Byte{'P'},Byte{'G'},Byte{'0'},Byte{'1'}};
  require(raw.size()>=65536+magic.size() &&
    std::equal(magic.begin(),magic.end(),raw.begin()) &&
    std::equal(magic.begin(),magic.end(),raw.begin()+65536),"actual two selected fixed root peers");
  const auto calls=r.back->calls;const auto reads=r.back->read_calls;
  r.back->unreadable_offsets={0,65536};
  require(r.term.issue(o)==Issued::fenced && r.back->read_calls>reads && r.back->calls==calls,
    "both selected root locations unreadable, actual lower read refusal, no lower write/flush");
  const auto e=r.term.evidence();
  require(e && e->discovery==b::Discovery::cache6 && e->cache_query==cache_of(p) &&
    e->source_code==Code::backend &&
    e->source_sequence==0 && !e->source_count && !e->source_allocation &&
    !e->payload_planned && !e->response_confirmed && !e->local_retired &&
    r.term.next_status()==17 && r.term.next_local()==2 &&
    r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
    r.term.locally_active() &&
    !r.term.take(o,EmissionKind::data) && !r.term.take(o,EmissionKind::response),
    "real read backend error never fabricated into query data/status");
  r.check(0,1);++c.backend;
}
} // namespace
int main(int argc,char**){
  if(argc!=1)return 2;
  try {
    Counts c;normal(c);pre_refusals(c);terminal_faults(c);read_failure(c);
    require(c.seed==2 && c.queries==32 && c.data==32 && c.zero==3 &&
      c.exact==25 && c.under==4 && c.over==3 && c.statuses==35 && c.pings==35 &&
      c.retired==34 && c.credits==34 && c.pre==19 && c.fences==7 &&
      c.backend==1 && c.profile==1 && c.cold==70,"preregister read-only cache terminal matrix");
    std::cout<<"bounded iSCSI cache query terminal: writes=2; queries=32; Data-In=32; zero=3; E/U/O=25/4/3; status/ping=35/35; retire/credit=34/34; pre=19; fences=7; read fault=1; profile=1; cold=70\n";
    return 0;
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
