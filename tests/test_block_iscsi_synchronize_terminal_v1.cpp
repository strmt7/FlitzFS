#include "block_iscsi_terminal_v1.hpp"
#include "native_fs_fixture.hpp"
#include <iostream>

namespace {
namespace q=flitzfs::iscsi_write_bridge_v1;namespace w=flitzfs::iscsi_frame_v1;
namespace b=flitzfs::block_v1;
using b::Byte;using b::Bytes;using b::Code;using b::Observation;
using q::Original;using q::InputCode;using q::TerminalStage;using q::EmissionKind;
using q::Issued;using q::Confirmed;using q::State;using q::DiscoveryProfile;
using q::ResidualKind;using q::FixedRead;using q::SyncBarrier;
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
  bool deny=false,fail_after_flush=false;mutable unsigned denied=0;
  unsigned flush_entered=0,flush_completed=0;
  std::uint64_t extent() const override{return ram->extent();}
  flitzfs::StoreIoContract contract() const noexcept override{return ram->contract();}
  void admit_write(std::uint64_t n) override{ram->admit_write(n);}
  void read_exact(std::uint64_t at,std::span<Byte> out) const override {
    if(deny){++denied;throw std::runtime_error("controlled fixed READ backing fault");}
    ram->read_exact(at,out);
  }
  void write_exact(std::uint64_t at,std::span<const Byte> in) override{ram->write_exact(at,in);}
  void flush() override{
    ++flush_entered;ram->flush();++flush_completed;
    if(fail_after_flush)throw std::runtime_error("controlled after true lower flush failure");
  }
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
struct SyncCase {bool sixteen;std::uint64_t lba;std::uint32_t count;};
w::Header sync_header(SyncCase p,std::uint32_t itt,std::uint32_t cmd,std::uint32_t stat){
  auto h=head(itt,cmd,stat,0,0x81);h[32]=p.sixteen?Byte{0x91}:Byte{0x35};
  put(h,34,p.sixteen?8U:4U,p.lba);put(h,p.sixteen?42U:39U,p.sixteen?4U:2U,p.count);return h;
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
    pre=0,fences=0,partial_frames=0,partial_sequences=0,backend=0,cold=0,
    sync_good=0,late_sync=0,late_status=0,pre_read_fault=0,lower_fault=0,post_fault=0;
};
struct Rig {
  std::shared_ptr<ReadFaultIo> io=std::make_shared<ReadFaultIo>();
  std::shared_ptr<Ram> back=io->ram;
  q::Terminal term;Bytes expected=Bytes(1048576);
  Counters& counters;
  std::uint32_t cmd=UINT32_MAX-1,stat=UINT32_MAX-1,ttt=1,itt=400;
  std::uint64_t local=1,sequence=0;
  Rig(Counters& c,DiscoveryProfile p=DiscoveryProfile::known_queries_fixed_read_and_synchronize):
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
      !term.evidence()->fixed_read && !term.evidence()->discovery && !term.evidence()->sync &&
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
      e->fixed_read==fixed && !e->discovery && !e->sync && !e->source_allocation &&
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
      !term.evidence()->fixed_read && !term.evidence()->sync && term.evidence()->source_count==8,
      "actual B2 query interleaved in same owner, not a fixed read");
    Wanted wv;wv.presented=8;wv.sent=8;wv.local=b::AllocationReceipt{8,8,8,0};
    wv.payload=Bytes{Byte{},Byte{},Byte{7},Byte{255},Byte{},Byte{},Byte{2},Byte{}};
    data(o,wv,0,0,8,true);finish(o,wv,1,1);
    require(back->calls==calls,"same discovery no mutations");++counters.queries;check();
  }
  Original prepare_sync(SyncCase p){
    const auto calls=back->calls,flushes=back->flushes;
    const auto reads=back->read_calls;const auto o=current(0);
    receive(wire(sync_header(p,o.itt,cmd,stat)),InputCode::ready,false,true);
    require(term.original()==o && term.locally_active() && term.write_stage()==State::ready &&
      term.stage()==TerminalStage::write && term.next_local()==local+1 &&
      term.next_command()==cmd+UINT32_C(1) && term.next_status()==stat &&
      back->calls==calls && back->flushes==flushes && back->read_calls==reads && !term.take_offer(o),
      "actual synchronize original held before any lower effect");
    auto bad=o;bad.expected=1;require(term.issue(bad)==Issued::not_ready,"foreign synchronize refused");
    return o;
  }
  SyncBarrier wanted_sync(SyncCase p) const {
    require(p.lba<2048 && p.count<=2048-p.lba,"literal valid sync range");
    return {p.lba,p.count,p.count?p.count:static_cast<std::uint32_t>(2048-p.lba),p.sixteen};
  }
  void issue_sync(Original o,SyncCase p){
    const auto calls=back->calls,flush=back->flushes,writes=back->writes;
    const auto reads=back->read_calls;const auto enter=io->flush_entered,done=io->flush_completed;
    const auto prior=back->durable_bytes();
    require(term.issue(o)==Issued::response && term.evidence() &&
      term.issue(o)==Issued::not_ready && term.write_stage()==State::claimed &&
      term.stage()==TerminalStage::response && term.next_status()==stat &&
      back->calls==calls+1 && back->flushes==flush+1 && back->writes==writes &&
      back->read_calls>reads && io->flush_entered==enter+1 && io->flush_completed==done+1 &&
      back->durable_bytes()==prior,"actual whole-device lower barrier once, no root write");
    const auto e=term.evidence();
    require(e && e->original==o && e->sync==wanted_sync(p) &&
      e->source_code==Code::good && !e->source_count && e->source_sequence==sequence &&
      !e->fixed_read && !e->discovery && !e->source_allocation && !e->payload_planned &&
      !e->payload_confirmed && !e->data_pdus_confirmed && !e->data_sequences_confirmed &&
      !e->residual_count && e->residual_kind==ResidualKind::none && !e->local_retired,
      "actual typed synchronize receipt, not a discovery/zero-write or invented physical stamp");
    require(!term.take(o,EmissionKind::data),"no Data-In for no-data synchronize");
  }
  void synchronize(SyncCase p){
    const auto before=back->durable_bytes();const auto calls=back->calls;
    const auto o=prepare_sync(p);issue_sync(o,p);finish(o,{},0,0);
    require(back->calls==calls+1 && back->durable_bytes()==before &&
      term.evidence()->sync==wanted_sync(p) && term.evidence()->credit_confirmed,
      "same real source and true lower barrier before terminal/ACK/credit");
    ++counters.sync_good;check();
  }
};
void positives(Counters& c){
  Rig r(c);r.check();r.synchronize({false,0,0});
  r.seed(false,127,2,31);
  r.read({true,127,2,1024});
  r.synchronize({false,127,1});
  r.synchronize({true,127,0});
  r.synchronize({false,2047,0});
  r.seed(true,2046,2,47);r.query();
  r.synchronize({true,0,0});
  require(r.term.next_local()==r.local && r.term.next_command()==r.cmd &&
    r.term.next_status()==r.stat && !r.term.locally_active(),
    "same actual owner across writes, query, read and true barriers");
}
void preeffect(Counters& c){
  for(unsigned fault=0;fault<15;++fault){
    const auto profile=fault==0?DiscoveryProfile::write_only:
      fault==1?DiscoveryProfile::known_queries:
      fault==2?DiscoveryProfile::known_queries_and_fixed_read:
      DiscoveryProfile::known_queries_fixed_read_and_synchronize;
    Rig r(c,profile);r.check();
    auto h=sync_header({false,127,1},r.itt,r.cmd,r.stat);Bytes payload;
    if(fault==3)h[33]=Byte{2}; // IMMED
    if(fault==4)h[33]=Byte{4}; // selected unsupported SYNC_NV
    if(fault==5)h[38]=Byte{1}; // group
    if(fault==6)h[41]=Byte{1}; // control
    if(fault==7){put(h,34,4,2048);put(h,39,2,0);}
    if(fault==8){put(h,34,4,2047);put(h,39,2,2);}
    if(fault==9)put(h,20,4,1); // EDTL
    if(fault==10)h[1]=Byte{0xc1}; // read direction
    if(fault==11)payload=pattern(1,9);
    if(fault==12)h[8]=Byte{1};
    if(fault==13)h[47]=Byte{1};
    if(fault==14){h=sync_header({true,127,UINT32_MAX},r.itt,r.cmd,r.stat);}
    const auto raw=wire(h,payload);const auto calls=r.back->calls;
    const auto reads=r.back->read_calls;const auto enter=r.io->flush_entered;
    const auto refused=r.term.feed(epoch,raw);
    require(refused.code==InputCode::fault && refused.consumed==raw.size() &&
      r.term.stage()==TerminalStage::fenced && r.term.next_local()==1 &&
      r.term.next_command()==r.cmd && r.term.next_status()==r.stat &&
      !r.term.original() && !r.term.locally_active() && !r.term.evidence() &&
      r.back->calls==calls && r.back->read_calls==reads && r.io->flush_entered==enter,
      "pre-effect complete original refusal, no lower read/write/flush or reservation");
    ++c.pre;r.check();
  }
}
void late(Counters& c){
  for(unsigned fault=0;fault<3;++fault){
    Rig r(c);r.seed(false,128,1,71);
    const auto stable=r.back->durable_bytes();const auto calls=r.back->calls;
    const SyncCase p{true,127,0};const auto o=r.prepare_sync(p);r.issue_sync(o,p);
    if(fault==0)require(r.term.abandon(o),"true successful barrier then terminal abandoned");
    else {
      const auto exact=response(o,r.stat,0,ResidualKind::none,0);
      r.claim(o,EmissionKind::response,exact);
      if(fault==1)require(r.term.confirm(o,EmissionKind::response,Observation::lost,exact)==Confirmed::fenced,
        "true barrier, response loss");
      else {
        require(r.term.confirm(o,EmissionKind::response,Observation::matched,exact)==Confirmed::advanced,
          "actual observed status before later ping loss");++c.late_status;++r.stat;
        const auto ping=nop_in(o,r.stat,r.ttt,false);r.claim(o,EmissionKind::ping,ping);
        require(r.term.confirm(o,EmissionKind::ping,Observation::lost,ping)==Confirmed::fenced,
          "true barrier and observed status, challenge lost");
      }
    }
    const auto e=r.term.evidence();
    require(e && e->sync==r.wanted_sync(p) && e->source_code==Code::good &&
      !e->source_count && e->source_sequence==r.sequence &&
      e->response_confirmed==(fault==2) && !e->ping_confirmed &&
      !e->ack_accepted && !e->local_retired && !e->credit_confirmed &&
      r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
      r.term.locally_active() && r.term.original()==o && r.term.next_status()==r.stat &&
      !r.term.take(o,EmissionKind::response) && !r.term.take(o,EmissionKind::credit) &&
      r.back->calls==calls+1 && r.back->durable_bytes()==stable,
      "actual successful lower barrier retained, no remote retirement/credit");
    ++c.late_sync;r.check();
  }
}
void backend(Counters& c){
  for(unsigned fault=0;fault<3;++fault){
    Rig r(c);r.seed(false,128,1,91);
    const auto stable=r.back->durable_bytes();const auto calls=r.back->calls;
    const auto flush=r.back->flushes,writes=r.back->writes;
    const auto enter=r.io->flush_entered,done=r.io->flush_completed;
    const SyncCase p{false,0,0};const auto o=r.prepare_sync(p);
    if(fault==0)r.io->deny=true; // real lower read fails before any flush
    if(fault==1){r.back->failure=0;r.back->fail_at=calls;} // actual Ram lower flush throws
    if(fault==2)r.io->fail_after_flush=true; // actual lower completes then error
    const auto result=r.term.issue(o);
    r.io->deny=false;r.io->fail_after_flush=false;
    r.back->fail_at=(std::numeric_limits<std::size_t>::max)();
    const auto e=r.term.evidence();
    const auto attempted=fault?1U:0U,completed=fault==2?1U:0U;
    require(result==Issued::fenced && e && e->original==o && e->sync==r.wanted_sync(p) &&
      e->source_code==Code::backend && !e->source_count && e->source_sequence==r.sequence &&
      !e->source_allocation && !e->payload_planned && !e->payload_confirmed &&
      !e->local_retired && !e->response_confirmed && !e->credit_confirmed &&
      r.term.stage()==TerminalStage::fenced && r.term.write_stage()==State::fenced &&
      !r.term.take(o,EmissionKind::data) && !r.term.take(o,EmissionKind::response) &&
      !r.term.take(o,EmissionKind::credit) && r.term.issue(o)==Issued::not_ready &&
      r.io->flush_entered==enter+attempted && r.io->flush_completed==done+completed &&
      r.back->calls==calls+attempted && r.back->flushes==flush+attempted &&
      r.back->writes==writes && r.back->durable_bytes()==stable &&
      (fault!=0 || r.io->denied>0),"actual distinct failed before/at/after lower flush, no fake GOOD");
    if(fault==0)++c.pre_read_fault;
    if(fault==1)++c.lower_fault;
    if(fault==2)++c.post_fault;
    r.check();
  }
}
} // namespace
int main(){
  try{
    Counters c;positives(c);preeffect(c);late(c);backend(c);
    // Counts separate local good barrier, lost terminal, and three bounded
    // failure positions. No inferred success from unchanged cold bytes.
    require(c.seed==8 && c.offers==8 && c.out==8 && c.queries==1 &&
      c.reads==1 && c.read_data==1 && c.read_sequences==1 && c.exact==1 &&
      c.sync_good==5 && c.status==15 && c.ping==15 && c.retired==15 && c.credit==15 &&
      c.pre==15 && c.late_sync==3 && c.late_status==1 &&
      c.pre_read_fault==1 && c.lower_fault==1 && c.post_fault==1 && c.cold==52,
      "whole true synchronize ledger");
    std::cout<<"bounded iSCSI synchronize terminal: seeds="<<c.seed<<"; read/query="<<c.reads<<'/'<<c.queries
      <<"; good barriers="<<c.sync_good<<"; status/ping="<<c.status<<'/'<<c.ping
      <<"; retire/credit="<<c.retired<<'/'<<c.credit<<"; pre="<<c.pre
      <<"; late/status="<<c.late_sync<<'/'<<c.late_status<<"; before/lower/after="<<c.pre_read_fault<<'/'
      <<c.lower_fault<<'/'<<c.post_fault<<"; cold="<<c.cold<<'\n';
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
