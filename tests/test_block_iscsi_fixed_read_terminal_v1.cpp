#include "block_iscsi_terminal_v1.hpp"
#include "native_fs_fixture.hpp"
#include <iostream>

namespace {
namespace q=flitzfs::iscsi_write_bridge_v1;namespace w=flitzfs::iscsi_frame_v1;
namespace b=flitzfs::block_v1;
using b::Byte;using b::Bytes;using b::Code;using b::Observation;
using q::Original;using q::InputCode;using q::TerminalStage;using q::EmissionKind;
using q::Issued;using q::Confirmed;using q::State;using q::DiscoveryProfile;
using q::ResidualKind;using q::FixedRead;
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
w::Header head(std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat,
               std::uint32_t edtl,unsigned flags){
  w::Header h{};h[0]=Byte{1};h[1]=static_cast<Byte>(flags);
  put(h,16,4,itt);put(h,20,4,edtl);put(h,24,4,cmd);put(h,28,4,stat);return h;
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
StoreIdentity identity(){auto id=native_fixture::identity();id[1]=Byte{95};return id;}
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
// Same actual stock Ram behind the original writer, with an explicit
// controlled read failure at actual read_exact rather than a guessed offset.
struct ReadFaultIo final:flitzfs::StoreByteIo {
  std::shared_ptr<Ram> ram=backing();
  bool deny=false;mutable unsigned denied=0;
  std::uint64_t extent() const override{return ram->extent();}
  flitzfs::StoreIoContract contract() const noexcept override{return ram->contract();}
  void admit_write(std::uint64_t n) override{ram->admit_write(n);}
  void read_exact(std::uint64_t at,std::span<Byte> out) const override {
    if(deny){++denied;throw std::runtime_error("controlled fixed READ backing fault");}
    ram->read_exact(at,out);
  }
  void write_exact(std::uint64_t at,std::span<const Byte> in) override{ram->write_exact(at,in);}
  void flush() override{ram->flush();}
};
struct ReadCase {
  bool sixteen;std::uint64_t lba;std::uint32_t count,edtl;
  bool no_read_flag=false;
};
w::Header read_header(ReadCase p,std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat){
  auto h=head(itt,cmd,stat,p.edtl,p.no_read_flag?0x81U:0xc1U);
  h[32]=p.sixteen?Byte{0x88}:Byte{0x28};
  put(h,34,p.sixteen?8U:4U,p.lba);put(h,p.sixteen?42U:39U,p.sixteen?4U:2U,p.count);
  return h;
}
w::Header data_header(Original o,std::uint32_t sn,std::uint32_t offset,bool final){
  w::Header h{};h[0]=Byte{0x25};h[1]=final?Byte{128}:Byte{};
  put(h,16,4,o.itt);put(h,20,4,reserved);
  put(h,28,4,o.cmdsn+UINT32_C(1));put(h,32,4,o.cmdsn);
  put(h,36,4,sn);put(h,40,4,offset);return h;
}
struct Wanted {
  std::uint32_t presented=0,sent=0,residual=0;
  ResidualKind kind=ResidualKind::none;Bytes payload;
  std::optional<b::AllocationReceipt> local;
};
Wanted expect(ReadCase p,const Bytes& flat){
  require(p.lba<2048 && p.count<=128 && p.count<=2048-p.lba,"independent valid range");
  Wanted v;v.presented=p.count*512;v.sent=(std::min)(v.presented,p.edtl);
  if(p.edtl>v.presented){v.kind=ResidualKind::underflow;v.residual=p.edtl-v.presented;}
  else if(p.edtl<v.presented){v.kind=ResidualKind::overflow;v.residual=v.presented-p.edtl;}
  const auto start=static_cast<std::ptrdiff_t>(p.lba*512);
  v.payload.assign(flat.begin()+start,flat.begin()+start+v.sent);return v;
}
struct Counters {
  unsigned seed=0,offers=0,out=0,queries=0,reads=0,read_data=0,read_sequences=0,
    exact=0,under=0,over=0,zero=0,status=0,ping=0,retired=0,credit=0,
    pre=0,fences=0,partial_frames=0,partial_sequences=0,backend=0,cold=0;
};
struct Rig {
  std::shared_ptr<ReadFaultIo> io=std::make_shared<ReadFaultIo>();
  std::shared_ptr<Ram> back=io->ram;
  q::Terminal term;Bytes expected=Bytes(1048576);
  Counters& counters;
  std::uint32_t cmd=UINT32_MAX-1,stat=UINT32_MAX-1,ttt=1,itt=400;
  std::uint64_t local=1,sequence=0;
  Rig(Counters& c,DiscoveryProfile p=DiscoveryProfile::known_queries_and_fixed_read):
    term(io,identity(),epoch,UINT32_MAX-1,UINT32_MAX-1,p),counters(c){}
  void check(){
    const auto actual=cold(*back);
    std::uint64_t objects=1;
    for(std::size_t n=0;n<16;++n) {
      auto x=std::span(expected).subspan(n*65536,65536);
      if(std::any_of(x.begin(),x.end(),[](Byte z){return z!=Byte{};}))++objects;
    }
    require(actual.sequence==sequence && actual.objects==objects && actual.image==expected,
      "complete independent raw fixed READ cold image");
    ++counters.cold;
  }
  Original current(std::uint32_t edtl) const{return {epoch,itt,cmd,edtl,{epoch,local}};}
  void receive(const Bytes& raw,InputCode code,bool ack=false,bool fragmented=false){
    if(fragmented) {
      const auto a=term.feed(epoch,std::span(raw).first(17));
      require(a.consumed==17 && a.code==(ack?InputCode::ack_need:InputCode::need),
        "actual same receiver partial");
      const auto z=term.feed(epoch,std::span(raw).subspan(17));
      require(z.code==code && z.consumed==raw.size()-17,"actual frame remainder");
    } else {
      const auto z=term.feed(epoch,raw);
      require(z.code==code && z.consumed==raw.size(),"actual frame consumed");
    }
  }
  void claim(Original o,EmissionKind kind,const Bytes& exact){
    auto bad=o;bad.itt^=1;
    const auto other=kind==EmissionKind::response?EmissionKind::data:EmissionKind::response;
    require(!term.take(bad,kind) && !term.take(o,other) &&
      term.confirm(o,kind,Observation::matched,exact)==Confirmed::refused,
      "foreign wrong kind or unclaimed emission");
    const auto frame=term.take(o,kind);
    require(frame && frame->original==o && frame->kind==kind &&
      equal(frame->frame.wire(),exact) && !term.take(o,kind),
      "actual one claimed exact typed frame");
    require(term.confirm(bad,kind,Observation::matched,exact)==Confirmed::refused &&
      term.confirm(o,other,Observation::matched,exact)==Confirmed::refused,
      "foreign/wrong-kind observation cannot advance");
  }
  void closed_credit(Original o){
    const auto new_command=wire(read_header({false,0,1,512},o.itt+1,
      o.cmdsn+UINT32_C(1),term.next_status()));
    const auto r=term.feed(epoch,new_command);
    require(r.code==InputCode::busy && !r.consumed && term.next_local()==local+1 &&
      term.next_command()==cmd+UINT32_C(1),"no next original before actual credit");
  }
  void finish(Original o,const Wanted& want,std::uint32_t data_pdus,std::uint32_t sequences){
    require(term.evidence() && term.evidence()->payload_planned==want.sent &&
      term.evidence()->payload_confirmed==want.sent &&
      term.evidence()->data_pdus_confirmed==data_pdus &&
      term.evidence()->data_sequences_confirmed==sequences &&
      term.evidence()->residual_kind==want.kind && term.evidence()->residual_count==want.residual &&
      term.evidence()->source_allocation==want.local,"actual complete confirmed coverage before status");
    closed_credit(o);
    const auto exact=response(o,stat,data_pdus,want.kind,want.residual);
    claim(o,EmissionKind::response,exact);
    require(term.confirm(o,EmissionKind::response,Observation::matched,exact)==Confirmed::advanced &&
      term.next_status()==stat+UINT32_C(1) && term.stage()==TerminalStage::ping &&
      !term.evidence()->local_retired,"only response advances StatSN");++counters.status;
    ++stat;
    const auto tag=ttt++;
    const auto ping=nop_in(o,stat,tag,false);claim(o,EmissionKind::ping,ping);
    require(term.confirm(o,EmissionKind::ping,Observation::matched,ping)==Confirmed::advanced &&
      term.stage()==TerminalStage::waiting_ack && term.next_status()==stat &&
      term.evidence()->ping_ttt==tag && !term.evidence()->local_retired,
      "actual independent ping after confirmed response");++counters.ping;
    const auto echo=nop_out(o,stat,tag);
    const auto wrong=term.feed(epoch+1,echo);
    require(wrong.code==InputCode::foreign && !wrong.consumed,"foreign echo unchanged");
    receive(echo,InputCode::ack_complete,true,true);
    const auto accepted=term.accepted_ack();const auto evidence=term.evidence();
    require(accepted && equal(accepted->wire(),echo) && evidence &&
      evidence->ack_accepted && evidence->local_retired && !evidence->credit_confirmed &&
      evidence->source_allocation==want.local && term.stage()==TerminalStage::credit &&
      term.write_stage()==State::idle && !term.locally_active(),"actual local retirement");
    ++counters.retired;closed_credit(o);
    const auto credit=nop_in(o,stat,reserved,true);claim(o,EmissionKind::credit,credit);
    require(term.confirm(o,EmissionKind::credit,Observation::matched,credit)==Confirmed::reopened &&
      term.stage()==TerminalStage::write && term.write_stage()==State::idle &&
      !term.original() && !term.locally_active() && term.evidence()->credit_confirmed &&
      term.next_status()==stat,"distinct confirmed credit");
    ++counters.credit;++local;++cmd;++itt;
  }
  void seed(bool sixteen,std::uint64_t lba,std::uint32_t blocks,unsigned salt){
    const auto bytes=blocks*512;const auto o=current(bytes);
    auto h=head(o.itt,cmd,stat,bytes,0xa1);h[32]=sixteen?Byte{0x8a}:Byte{0x2a};
    if(sixteen)h[33]=Byte{8}; // actual FUA variant at disk end
    put(h,34,sixteen?8U:4U,lba);put(h,sixteen?42U:39U,sixteen?4U:2U,blocks);
    const auto payload=pattern(bytes,salt);
    receive(wire(h),InputCode::burst,false,true);
    require(term.original()==o,"actual prior write original");
    std::uint32_t offset=0,burst=0;
    while(offset<bytes){
      const auto n=(std::min)(std::uint32_t(16384),bytes-offset);const auto tag=ttt++;
      w::Header r{};r[0]=Byte{0x31};r[1]=Byte{128};
      put(r,16,4,o.itt);put(r,20,4,tag);put(r,24,4,stat);
      put(r,28,4,cmd+UINT32_C(1));put(r,32,4,cmd);put(r,36,4,burst);
      put(r,40,4,offset);put(r,44,4,n);
      const auto exact=wire(r);const auto offer=term.take_offer(o);
      require(offer && offer->original==o && offer->ttt==tag &&
        equal(offer->frame.wire(),exact) && term.confirm_offer(o,exact),"actual retained R2T");
      ++counters.offers;++burst;
      std::uint32_t sent=0,dsn=0;
      while(sent<n){
        const auto part=(std::min)(std::uint32_t(8192),n-sent);
        const bool final=sent+part==n,whole=offset+sent+part==bytes;
        w::Header out{};out[0]=Byte{5};out[1]=final?Byte{128}:Byte{};
        put(out,16,4,o.itt);put(out,20,4,tag);put(out,28,4,stat);
        put(out,36,4,dsn++);put(out,40,4,offset+sent);
        receive(wire(out,std::span(payload).subspan(offset+sent,part)),
          whole?InputCode::ready:final?InputCode::burst:InputCode::segment,false,dsn==1);
        sent+=part;++counters.out;
      }
      offset+=n;
    }
    const auto flush=back->flushes;
    require(term.issue(o)==Issued::response && term.evidence() && back->flushes>=flush+3 &&
      term.evidence()->source_count==bytes && term.evidence()->source_sequence==sequence+1 &&
      !term.evidence()->fixed_read && !term.evidence()->discovery &&
      !term.evidence()->source_allocation && !term.evidence()->payload_planned,
      "actual same owned writer, fixed READ opt-in does not bypass writes");
    ++sequence;std::copy(payload.begin(),payload.end(),expected.begin()+static_cast<std::ptrdiff_t>(lba*512));
    const auto calls=back->calls;finish(o,{},0,0);
    require(back->calls==calls,"write terminal no lower effect");++counters.seed;check();
  }
  Original prepare(ReadCase p){
    const auto writes=back->calls;const auto reads=back->read_calls;
    const auto o=current(p.edtl);receive(wire(read_header(p,o.itt,cmd,stat)),InputCode::ready,false,true);
    require(term.original()==o && term.locally_active() && term.write_stage()==State::ready &&
      term.stage()==TerminalStage::write && term.next_local()==local+1 &&
      term.next_command()==cmd+UINT32_C(1) && term.next_status()==stat &&
      back->calls==writes && back->read_calls==reads && !term.take_offer(o),
      "real fixed CDB reservation before issue, no R2T/lower read");
    auto bad=o;bad.expected^=1;require(term.issue(bad)==Issued::not_ready,"foreign original not executed");
    return o;
  }
  Wanted issue(Original o,ReadCase p){
    const auto calls=back->calls;const auto reads=back->read_calls;
    const auto wanted=expect(p,expected);
    require(term.issue(o)==(wanted.sent?Issued::data:Issued::response) &&
      term.issue(o)==Issued::not_ready && term.write_stage()==State::claimed &&
      term.stage()==(wanted.sent?TerminalStage::data:TerminalStage::response) &&
      back->read_calls>reads && back->calls==calls,
      "actual same selected fixed read source, no mutation");
    const auto e=term.evidence();
    const FixedRead fixed{p.lba,p.count,wanted.presented,p.sixteen};
    require(e && e->original==o && e->source_code==Code::good &&
      e->source_count==wanted.presented && e->source_sequence==sequence &&
      e->fixed_read==fixed && !e->discovery && !e->source_allocation &&
      e->payload_planned==wanted.sent && !e->payload_confirmed &&
      !e->data_pdus_confirmed && !e->data_sequences_confirmed &&
      e->residual_kind==wanted.kind && e->residual_count==wanted.residual,
      "actual fixed local source count is independent from original EDTL");
    return wanted;
  }
  void data(Original o,const Wanted& want,std::uint32_t ordinal,std::uint32_t offset,
            std::uint32_t n,bool final){
    const auto exact=wire(data_header(o,ordinal,offset,final),
      std::span(want.payload).subspan(offset,n));
    closed_credit(o);
    const auto before=term.evidence();require(before && before->payload_confirmed==offset &&
      before->data_pdus_confirmed==ordinal && before->data_sequences_confirmed==offset/16384 &&
      !before->local_retired && !before->response_confirmed,"one frame pending, no eager advancement");
    claim(o,EmissionKind::data,exact);
    require(term.confirm(o,EmissionKind::data,Observation::matched,exact)==Confirmed::advanced &&
      term.evidence() && term.evidence()->payload_confirmed==offset+n && term.evidence()->data_pdus_confirmed==ordinal+1 &&
      term.evidence()->data_sequences_confirmed==offset/16384+(final?1U:0U) &&
      term.stage()==(offset+n==want.sent?TerminalStage::response:TerminalStage::data) &&
      term.next_status()==stat && !term.evidence()->local_retired,
      "only matched exact frame advances cursor and correct F sequence");
    require(term.confirm(o,EmissionKind::data,Observation::matched,exact)==Confirmed::refused,
      "duplicate confirmation before next claim cannot advance");
  }
  void read(ReadCase p){
    const auto actual_bytes=back->durable_bytes();const auto calls=back->calls;
    const auto o=prepare(p);const auto wanted=issue(o,p);
    std::uint32_t offset=0,ordinal=0,sequences=0;
    while(offset<wanted.sent){
      const auto n=(std::min)(std::uint32_t(8192),wanted.sent-offset);
      const bool final=offset+n==wanted.sent || (offset+n)%16384==0;
      data(o,wanted,ordinal,offset,n,final);
      offset+=n;++ordinal;sequences+=final?1U:0U;
    }
    require(ordinal==(wanted.sent+8191)/8192 && sequences==(wanted.sent+16383)/16384,
      "independent full sequence geometry");
    finish(o,wanted,ordinal,sequences);
    require(back->calls==calls && back->durable_bytes()==actual_bytes,
      "same original backing no write or flush through fixed read");
    ++counters.reads;counters.read_data+=ordinal;counters.read_sequences+=sequences;
    if(!wanted.sent)++counters.zero;
    if(wanted.kind==ResidualKind::none)++counters.exact;
    else if(wanted.kind==ResidualKind::underflow)++counters.under;
    else ++counters.over;
    check();
  }
  void query(){
    const auto calls=back->calls;const auto o=current(8);
    auto h=head(o.itt,cmd,stat,8,0xc1);h[32]=Byte{0x25};
    receive(wire(h),InputCode::ready,false,true);
    require(term.original()==o && term.issue(o)==Issued::data && term.evidence() &&
      term.evidence()->discovery==b::Discovery::capacity10 &&
      !term.evidence()->fixed_read && term.evidence()->source_count==8,
      "actual B2 query interleaved in same owner, not a fixed read");
    Wanted wv;wv.presented=8;wv.sent=8;wv.local=b::AllocationReceipt{8,8,8,0};
    wv.payload=Bytes{Byte{},Byte{},Byte{7},Byte{255},Byte{},Byte{},Byte{2},Byte{}};
    data(o,wv,0,0,8,true);finish(o,wv,1,1);
    require(back->calls==calls,"same discovery no mutations");++counters.queries;check();
  }
};
void positives(Counters& c){
  Rig r(c);r.check();r.seed(false,127,128,31);r.seed(true,2046,2,47);
  r.read({false,127,128,65536});
  r.read({true,127,128,32769});
  r.read({false,127,128,65537});
  r.query();
  r.read({true,127,128,UINT32_MAX});
  r.read({false,127,128,0});
  r.read({true,2046,2,1024});
  r.read({false,2047,0,0,true});
  r.read({true,2047,0,1});
  r.read({false,0,4,2047}); // actual sparse zeros, independent flat
  r.read({true,127,32,16384});
  r.read({false,127,32,16385});
  r.read({true,127,16,8191});
  require(r.term.next_local()==r.local && r.term.next_command()==r.cmd &&
    r.term.next_status()==r.stat && !r.term.locally_active(),
    "one actual local owner and modular command/status counters across all profiles");
}
void preeffect(Counters& c){
  for(unsigned fault=0;fault<13;++fault){
    const auto profile=fault==0?DiscoveryProfile::write_only:
      fault==1?DiscoveryProfile::known_queries:DiscoveryProfile::known_queries_and_fixed_read;
    Rig r(c,profile);r.check();
    auto h=read_header({false,0,1,512},r.itt,r.cmd,r.stat);Bytes data;
    if(fault==2)h[33]=Byte{8}; // READ FUA remains unsupported
    if(fault==3)h[33]=Byte{16}; // DPO
    if(fault==4)put(h,34,4,2048);
    if(fault==5){put(h,34,4,2047);put(h,39,2,2);}
    if(fault==6)put(h,39,2,129);
    if(fault==7)h[42]=Byte{1}; // unused CDB tail
    if(fault==8)h[1]=Byte{0x81}; // no direction flag for nonzero
    if(fault==9)h[8]=Byte{1}; // other LUN
    if(fault==10)data=pattern(1,7); // unsolicited
    if(fault==11){put(h,34,4,2048);put(h,39,2,0);put(h,20,4,0);} // actual strict LBA even zero
    if(fault==12){h=read_header({true,0,129,1},r.itt,r.cmd,r.stat);}
    const auto raw=wire(h,data);const auto calls=r.back->calls;const auto reads=r.back->read_calls;
    const auto refused=r.term.feed(epoch,raw);
    require(refused.code==InputCode::fault && refused.consumed==raw.size() &&
      r.term.stage()==TerminalStage::fenced && r.term.next_local()==1 &&
      r.term.next_command()==r.cmd && r.term.next_status()==r.stat &&
      !r.term.original() && !r.term.locally_active() && !r.term.evidence() &&
      r.back->calls==calls && r.back->read_calls==reads,
      "pre-effect complete original refusal, no lower read/write or reservation");
    ++c.pre;r.check();
  }
}
void fault_cases(Counters& c){
  for(unsigned fault=0;fault<10;++fault){
    Rig r(c);r.seed(false,127,128,71);const auto stable=r.back->durable_bytes();
    const auto calls=r.back->calls;const ReadCase selected{true,127,128,32769};
    const auto o=r.prepare(selected);const auto wanted=r.issue(o,selected);
    std::uint32_t confirmed=0,sequences=0,offset=0;
    const auto first=wire(data_header(o,0,0,false),std::span(wanted.payload).first(8192));
    if(fault!=0){
      r.data(o,wanted,0,0,8192,false);++confirmed;offset=8192;
      if(fault>=7 && fault<=8){
        // Finish the actual remaining four Data-In PDUs, then corrupt only
        // the independently observed status rather than inventing a read fault.
        while(offset<wanted.sent){
          const auto n=(std::min)(std::uint32_t(8192),wanted.sent-offset);
          const bool final=offset+n==wanted.sent || (offset+n)%16384==0;
          r.data(o,wanted,confirmed,offset,n,final);++confirmed;offset+=n;
          sequences+=final?1U:0U;
        }
      }
    }
    if(fault>=7 && fault<=8){
      const auto exact=response(o,r.stat,confirmed,wanted.kind,wanted.residual);
      r.claim(o,EmissionKind::response,exact);
      const auto wrong=response(o,r.stat,confirmed+(fault==7?1U:0U),wanted.kind,
        wanted.residual+(fault==8?1U:0U));
      require(r.term.confirm(o,EmissionKind::response,Observation::matched,wrong)==Confirmed::fenced,
        "true read frames complete but false observed status refused");
    } else if(fault==9) {
      require(r.term.abandon(o),"true partial confirmed read abandonment");
    } else {
      const auto h=data_header(o,confirmed,offset,fault!=0);
      const auto payload=std::span(wanted.payload).subspan(offset,8192);
      const auto exact=wire(h,payload);r.claim(o,EmissionKind::data,exact);
      auto changed=h;auto wrong=exact;
      if(fault==1){put(changed,40,4,offset+1);wrong=wire(changed,payload);}
      if(fault==2){put(changed,36,4,confirmed+1);wrong=wire(changed,payload);}
      if(fault==3){changed[1]=Byte{};wrong=wire(changed,payload);}
      if(fault==4){Bytes corrupted(payload.begin(),payload.end());corrupted[0]^=Byte{1};wrong=wire(h,corrupted);}
      if(fault==5)wrong=first; // prior genuine frame replay after next claim
      if(fault==6)wrong.back()^=Byte{1};
      const auto observation=fault==0?Observation::lost:Observation::matched;
      require(r.term.confirm(o,EmissionKind::data,observation,wrong)==Confirmed::fenced,
        "false/lost exact pending read frame refuses before any further data or status");
    }
    const auto e=r.term.evidence();
    require(e && e->fixed_read.has_value() && e->source_count==65536 &&
      e->source_sequence==r.sequence && e->payload_confirmed==offset &&
      e->data_pdus_confirmed==confirmed && e->data_sequences_confirmed==sequences &&
      !e->response_confirmed && !e->ping_confirmed && !e->ack_accepted &&
      !e->local_retired && !e->credit_confirmed &&
      r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
      r.term.locally_active() && r.term.original()==o && r.term.next_status()==r.stat &&
      !r.term.take(o,EmissionKind::response) && !r.term.take(o,EmissionKind::data) &&
      !r.term.take(o,EmissionKind::credit) && r.term.issue(o)==Issued::not_ready &&
      r.back->calls==calls && r.back->durable_bytes()==stable,
      "held real original and confirmed predecessor only, no fake status/retire/credit or write");
    ++c.fences;c.partial_frames+=confirmed;c.partial_sequences+=sequences;r.check();
  }
}
void backend(Counters& c){
  Rig r(c);r.seed(false,127,128,91);const auto stable=r.back->durable_bytes();
  const auto calls=r.back->calls;const auto o=r.prepare({false,127,128,65536});
  r.io->deny=true;
  const auto result=r.term.issue(o);r.io->deny=false;
  const auto e=r.term.evidence();
  require(result==Issued::fenced && r.io->denied>0 && e && e->original==o &&
    e->source_code==Code::backend && !e->source_count && e->source_sequence==r.sequence &&
    e->fixed_read==FixedRead{127,128,65536,false} && !e->source_allocation &&
    !e->payload_planned && !e->payload_confirmed && !e->local_retired &&
    !e->response_confirmed && !e->credit_confirmed &&
    r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
    !r.term.take(o,EmissionKind::data) && !r.term.take(o,EmissionKind::response) &&
    r.back->calls==calls && r.back->durable_bytes()==stable,
    "actual lower read failed for the held original, no invented source bytes/status/retirement");
  ++c.backend;r.check();
}
} // namespace
int main(){
  try{
    Counters c;positives(c);preeffect(c);fault_cases(c);backend(c);
    // Whole counters are independently preregistered, not generated from the
    // implementation's terminal state. Counts include genuine seed writes.
    require(c.seed==13 && c.offers==49 && c.out==97 && c.queries==1 &&
      c.reads==12 && c.read_data==36 && c.read_sequences==20 &&
      c.exact==4 && c.under==4 && c.over==4 && c.zero==3 &&
      c.status==26 && c.ping==26 && c.retired==26 && c.credit==26 &&
      c.pre==13 && c.fences==10 && c.partial_frames==17 && c.partial_sequences==6 &&
      c.backend==1 && c.cold==64,"whole fixed READ ledger");
    std::cout<<"bounded iSCSI fixed READ terminal: seeds="<<c.seed<<"; R2T/Out="<<c.offers<<'/'<<c.out
      <<"; query="<<c.queries<<"; reads/Data-In/F="<<c.reads<<'/'<<c.read_data<<'/'<<c.read_sequences
      <<"; E/U/O/zero="<<c.exact<<'/'<<c.under<<'/'<<c.over<<'/'<<c.zero
      <<"; status/ping="<<c.status<<'/'<<c.ping<<"; retire/credit="<<c.retired<<'/'<<c.credit
      <<"; pre="<<c.pre<<"; fences/partial/F="<<c.fences<<'/'<<c.partial_frames<<'/'<<c.partial_sequences
      <<"; read fault="<<c.backend<<"; cold="<<c.cold<<'\n';
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
