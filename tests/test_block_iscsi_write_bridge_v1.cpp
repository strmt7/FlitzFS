#include "block_iscsi_write_bridge_v1.hpp"
#include "native_fs_fixture.hpp"
#include <iostream>

namespace {
namespace q=flitzfs::iscsi_write_bridge_v1;namespace w=flitzfs::iscsi_frame_v1;
namespace b=flitzfs::block_v1;
using b::Byte;using b::Bytes;using b::Code;using b::Observation;using b::Retirement;
using q::Original;using q::Received;using q::State;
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
constexpr std::uint32_t stat=0xa1b2c3d4U;
w::Header command(bool ten,std::uint32_t itt,std::uint32_t cmd,std::uint64_t lba,
                  std::uint32_t blocks,bool fua=false) {
  w::Header h{};h[0]=Byte{1};h[1]=Byte{0xa1};
  put(h,16,4,itt);put(h,20,4,std::uint64_t(blocks)*512);
  put(h,24,4,cmd);put(h,28,4,stat);
  h[32]=static_cast<Byte>(ten?0x2a:0x8a);h[33]=static_cast<Byte>(fua?8:0);
  put(h,34,ten?4U:8U,lba);put(h,ten?39U:42U,ten?2U:4U,blocks);return h;
}
w::Header segment(std::uint32_t itt,std::uint32_t ttt,std::uint32_t sn,
                  std::uint32_t offset,bool final) {
  w::Header h{};h[0]=Byte{5};h[1]=static_cast<Byte>(final?128:0);
  put(h,16,4,itt);put(h,20,4,ttt);put(h,28,4,stat);
  put(h,36,4,sn);put(h,40,4,offset);return h;
}
Bytes offer_wire(Original o,std::uint32_t ttt,std::uint32_t r2t,
                 std::uint32_t offset,std::uint32_t n) {
  w::Header h{};h[0]=Byte{49};h[1]=Byte{128};
  put(h,16,4,o.itt);put(h,20,4,ttt);put(h,24,4,stat);
  put(h,28,4,o.cmdsn+UINT32_C(1));put(h,32,4,o.cmdsn);
  put(h,36,4,r2t);put(h,40,4,offset);put(h,44,4,n);return wire(h);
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
struct Rig {
  std::shared_ptr<Ram> back=backing();
  q::Bridge bridge;
  Bytes expected=Bytes(1048576);
  explicit Rig(std::uint32_t first=0):bridge(back,identity(),epoch,first,stat){}
  void check(std::uint64_t sequence,std::uint64_t objects) {
    const auto actual=cold(*back);
    require(actual.sequence==sequence && actual.objects==objects && actual.image==expected,
      "complete independent raw cold bytes");
  }
  void apply(std::uint64_t lba,std::span<const Byte> data) {
    std::copy(data.begin(),data.end(),expected.begin()+static_cast<std::ptrdiff_t>(lba*512));
  }
  void receive(const Bytes& raw,Received wanted,bool fragmented=false) {
    if(fragmented) {
      const auto a=bridge.feed(epoch,std::span(raw).first(17));
      require(a.code==Received::need && a.consumed==17,"actual frame prefix");
      const auto z=bridge.feed(epoch,std::span(raw).subspan(17));
      require(z.code==wanted && z.consumed==raw.size()-17,"actual frame remaining");
    } else {
      const auto z=bridge.feed(epoch,raw);
      require(z.code==wanted && z.consumed==raw.size(),"actual frame consumed");
    }
  }
  Original start(bool ten,std::uint32_t itt,std::uint32_t cmd,std::uint64_t lba,
                 std::uint32_t n,std::uint64_t local,bool fua=false) {
    const Original want{epoch,itt,cmd,n*512,b::Key{epoch,local}};
    receive(wire(command(ten,itt,cmd,lba,n,fua)),Received::burst,true);
    require(bridge.original()==want && bridge.state()==State::offer &&
      bridge.next_local()==local+1 && bridge.next_command()==cmd+UINT32_C(1),
      "actual one local reservation and modular command window");
    return want;
  }
  void offer(Original original,std::uint32_t ttt,std::uint32_t r2t,
             std::uint32_t offset,std::uint32_t n) {
    auto foreign=original;++foreign.epoch;
    require(!bridge.take_offer(foreign),"foreign offer no claim");
    const auto held=bridge.take_offer(original);const auto wanted=offer_wire(original,ttt,r2t,offset,n);
    require(held && held->original==original && held->ttt==ttt && held->r2tsn==r2t &&
      held->offset==offset && held->length==n && equal(held->frame.wire(),wanted) &&
      !bridge.take_offer(original) && !bridge.issue(original),
      "actual one privately emitted and claimed R2T");
    require(!bridge.confirm_offer(foreign,wanted) && bridge.confirm_offer(original,wanted) &&
      bridge.state()==State::collecting,"independent expected R2T join");
  }
  void complete(Original o,Code code,std::uint32_t n,std::uint64_t sequence,
                Observation observation=Observation::matched) {
    const auto actual=bridge.claim(o);
    require(actual && actual->key==o.local && actual->code==code && actual->transferred==n &&
      actual->sequence==sequence && !actual->allocation && !bridge.claim(o),"actual local result claim");
    const auto done=bridge.retire(o,observation,code,n,sequence);
    require(done==(observation==Observation::matched?Retirement::retired:Retirement::fenced),
      "controlled terminal, not external status");
  }
};
struct Counts {unsigned normal_writes=0,offers=0,pdus=0,zero_pdus=0,refusals=0,
  cancelled=0,partial_cancel=0,late_commits=0;};
void normal(Counts& c) {
  Rig r(UINT32_MAX);r.check(0,1);const auto calls=r.back->calls;
  const auto input=pattern(65536,8);
  const auto raw=wire(command(true,101,UINT32_MAX,127,128));
  const auto foreign=r.bridge.feed(8,raw);
  require(foreign.code==Received::foreign && foreign.consumed==0 && r.bridge.next_local()==1,
    "foreign session no reservation");
  const auto key=r.start(true,101,UINT32_MAX,127,128,1);
  for(unsigned i=0;i<4;++i) {
    const auto base=i*16384,ttt=i+1;
    const auto early=r.bridge.feed(epoch,wire(segment(101,ttt,0,base,false),
      std::span(input).subspan(base,8192)));
    require(early.code==Received::busy && early.consumed==0,"no data before offered R2T");
    r.offer(key,ttt,i,base,16384);++c.offers;
    r.receive(wire(segment(101,ttt,0,base,false),std::span(input).subspan(base,8192)),
      Received::segment,true);++c.pdus;
    r.receive(wire(segment(101,ttt,1,base+8192,false)),Received::segment);
    ++c.pdus;++c.zero_pdus;
    const bool last=i==3;
    r.receive(wire(segment(101,ttt,2,base+8192,!last),
      std::span(input).subspan(base+8192,8192)),last?Received::segment:Received::burst);
    ++c.pdus;
    require(r.bridge.covered()==base+16384 && r.back->calls==calls &&
      !r.bridge.issue(key),"full sequence bytes not actual publication");
    if(last) {
      require(r.bridge.state()==State::collecting && r.bridge.covered()==65536,
        "full task bytes but no final F");
      r.receive(wire(segment(101,ttt,3,65536,true)),Received::ready);
      ++c.pdus;++c.zero_pdus;
    }
  }
  require(r.bridge.state()==State::ready && r.back->calls==calls,"true whole sequence ready");
  r.check(0,1);
  const auto flushes=r.back->flushes;
  require(r.bridge.issue(key) && !r.bridge.issue(key) && r.back->flushes>=flushes+3,
    "one real generic commit after coverage");
  r.apply(127,input);r.check(1,3);
  auto busy=r.bridge.feed(epoch,raw);require(busy.code==Received::busy && busy.consumed==0,
    "no original replacement while source result held");
  r.complete(key,Code::good,65536,1);++c.normal_writes;
  require(r.bridge.state()==State::idle && r.bridge.next_command()==0 &&
    r.bridge.next_status()==stat,"controlled retirement, no wire status inferred");
  const auto next=r.start(false,102,0,2046,2,2,true);
  const auto small=pattern(1024,11);r.offer(next,5,0,0,1024);++c.offers;
  r.receive(wire(segment(102,5,0,0,true),small),Received::ready);++c.pdus;
  require(r.bridge.issue(next),"actual FUA after next scoped original");
  r.apply(2046,small);r.check(2,4);r.complete(next,Code::good,1024,2);++c.normal_writes;
}
void faulted(Rig& r,std::optional<Original> key,std::size_t calls) {
  require(r.bridge.state()==State::fenced && r.back->calls==calls && r.bridge.sequence()==0,
    "fault fenced without native effect");
  const auto result=r.bridge.retained();
  if(key)require(result && result->code==Code::cancelled && result->transferred==0 &&
    result->key==key->local && !r.bridge.issue(*key) && !r.bridge.claim(*key),
    "real cancelled original retained, no clean receipt");
  else require(!result && r.bridge.next_local()==1,"before actual owner reserve");
  const auto fresh=r.bridge.feed(epoch,wire(command(true,11,0,0,1)));
  require(fresh.code==Received::fenced && fresh.consumed==0,"no synthetic later task");
  r.check(0,1);
}
void negatives(Counts& c) {
  for(unsigned fault=0;fault<4;++fault) {
    Rig r;const auto calls=r.back->calls;
    auto h=command(true,1,0,0,2);
    if(fault==0)h[32]=Byte{0x28};
    else if(fault==1)put(h,24,4,1);
    else if(fault==2)h[47]=Byte{1};
    else put(h,20,4,512);
    r.receive(wire(h),Received::fault);faulted(r,std::nullopt,calls);++c.refusals;
  }
  const auto bytes=pattern(512,7);
  for(unsigned fault=0;fault<8;++fault) {
    Rig r;const auto calls=r.back->calls;const auto o=r.start(true,1,0,0,2,1);
    r.offer(o,1,0,0,1024);
    auto h=segment(1,1,0,0,false);
    if(fault==0)put(h,20,4,2); // foreign TTT
    else if(fault==1)put(h,16,4,2); // foreign ITT
    else if(fault==2)put(h,40,4,1); // gap
    else if(fault==3)put(h,36,4,1); // wrong DataSN
    else if(fault==4)h[1]=Byte{128}; // early F
    else if(fault==5)h[15]=Byte{1}; // foreign LUN
    else if(fault==6)h=command(true,2,1,1,1); // next task while no credit
    auto raw=wire(h,fault==6?std::span<const Byte>{}:std::span<const Byte>(bytes));
    if(fault==7)raw.back()^=Byte{1}; // actual DataDigest mismatch
    r.receive(raw,Received::fault);faulted(r,o,calls);++c.refusals;
  }
  for(const bool overlap:{false,true}) {
    Rig r;const auto calls=r.back->calls;const auto key=r.start(true,1,0,0,2,1);
    r.offer(key,1,0,0,1024);
    r.receive(wire(segment(1,1,0,0,false),bytes),Received::segment);
    require(r.bridge.covered()==512 && r.back->calls==calls,"actual prior segment only");
    r.receive(wire(segment(1,1,overlap?1U:0U,overlap?256U:0U,false),bytes),
      Received::fault);
    faulted(r,key,calls);++c.refusals;
  }
  {
    Rig r;const auto calls=r.back->calls;const auto key=r.start(true,1,0,0,1,1);
    require(r.bridge.take_offer(key).has_value(),"real initial offer");
    auto wrong=offer_wire(key,1,0,0,512);wrong[20]^=Byte{1};
    require(!r.bridge.confirm_offer(key,wrong),"independent offer mismatch");
    faulted(r,key,calls);++c.refusals;
  }
  {
    Rig r;const auto calls=r.back->calls;const auto key=r.start(true,1,0,0,1,1);
    r.offer(key,1,0,0,512);
    for(unsigned i=0;i<32;++i)r.receive(wire(segment(1,1,i,0,false)),Received::segment);
    r.receive(wire(segment(1,1,32,0,false)),Received::fault);
    faulted(r,key,calls);++c.refusals;
  }
}
void cancellations(Counts& c) {
  {
    Rig r;const auto calls=r.back->calls;const auto key=r.start(true,1,0,0,1,1);
    auto wrong=key;++wrong.itt;
    require(!r.bridge.cancel(wrong) && r.bridge.cancel(key),"bound actual pre-issue cancellation");
    r.complete(key,Code::cancelled,0,0);
    require(r.back->calls==calls && r.bridge.state()==State::idle,"controlled cancel retirement");
    r.check(0,1);
    const auto fresh=r.start(true,2,1,0,1,2);
    require(r.bridge.cancel(fresh),"fresh original after retired cancel");
    r.complete(fresh,Code::cancelled,0,0);r.check(0,1);c.cancelled=2;
  }
  for(const bool final:{false,true}) {
    Rig r;const auto calls=r.back->calls;const auto key=r.start(true,1,0,0,1,1);
    r.offer(key,1,0,0,512);
    r.receive(wire(segment(1,1,0,0,final),pattern(512,3)),
      final?Received::ready:Received::segment);
    require(r.bridge.covered()==512 && r.bridge.cancel(key),
      "actual complete-byte preissue cancel with and without F");
    r.complete(key,Code::cancelled,0,0);
    require(r.back->calls==calls,"no commit before real issue");
    r.check(0,1);++c.cancelled;
  }
  {
    Rig r;const auto calls=r.back->calls;const auto key=r.start(true,1,0,0,1,1);
    r.offer(key,1,0,0,512);
    const auto raw=wire(segment(1,1,0,0,true),pattern(512,3));
    const auto partial=r.bridge.feed(epoch,std::span(raw).first(17));
    require(partial.code==Received::need && partial.consumed==17 &&
      !r.bridge.cancel(key),"partial stream cancellation holds");
    faulted(r,key,calls);++c.partial_cancel;
  }
  for(const bool lost:{false,true}) {
    Rig r;const auto key=r.start(false,1,0,128,1,1,true);
    r.offer(key,1,0,0,512);const auto data=pattern(512,6);
    r.receive(wire(segment(1,1,0,0,true),data),Received::ready);
    require(r.bridge.issue(key),"real prior commit");r.apply(128,data);r.check(1,2);
    const auto after=r.back->calls;
    if(lost)r.complete(key,Code::good,512,1,Observation::lost);
    else require(!r.bridge.cancel(key),"late cancel cannot undo actual commit");
    const auto retained=r.bridge.retained();
    require(retained && retained->code==Code::good && retained->key==key.local &&
      retained->transferred==512 && retained->sequence==1 && r.bridge.state()==State::fenced &&
      r.back->calls==after && !r.bridge.issue(key),"actual durable model result held, no rollback");
    r.check(1,2);++c.late_commits;
  }
}
} // namespace
int main(int argc,char**) {
  if(argc!=1)return 2;
  try {
    Counts c;normal(c);negatives(c);cancellations(c);
    require(c.normal_writes==2 && c.offers==5 && c.pdus==14 && c.zero_pdus==5 &&
      c.refusals==16 && c.cancelled==4 && c.partial_cancel==1 && c.late_commits==2,
      "preregister in-process bridge matrix");
    std::cout<<"bounded iSCSI write coverage: writes=2; R2T=5; Data-Out=14; zero=5; refusals=16; cancelled=4; partial fence=1; late commits=2\n";
    return 0;
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
