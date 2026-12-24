#include "block_scsi_v1.hpp"
#include "native_fs_fixture.hpp"
#include <iostream>
#include <initializer_list>
#include <string_view>

namespace {
namespace b=flitzfs::block_v1;
using b::Byte;using b::Bytes;using b::Code;using b::Direction;using b::Key;
using b::Observation;using b::Phase;using b::Retirement;using b::Start;
using native_fixture::Ram;
using flitzfs::StoreByteIo;
using flitzfs::StoreIdentity;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Trace final:StoreByteIo {
  struct Event {bool flush;std::uint64_t at;std::size_t n;std::size_t ordinal;};
  std::shared_ptr<Ram> ram=std::make_shared<Ram>();
  std::vector<Event> events;
  bool deny_reads=false;
  mutable unsigned denied_reads=0;
  Trace(){ram->capacity=b::proof_physical_limit;ram->failure_unit=4096;}
  std::uint64_t extent() const override{return ram->extent();}
  flitzfs::StoreIoContract contract() const noexcept override{return ram->contract();}
  void admit_write(std::uint64_t n) override{ram->admit_write(n);}
  void read_exact(std::uint64_t at,std::span<Byte> out) const override{
    if(deny_reads){++denied_reads;throw std::runtime_error("controlled discovery backing read fault");}
    ram->read_exact(at,out);
  }
  void write_exact(std::uint64_t at,std::span<const Byte> in) override {
    events.push_back({false,at,in.size(),ram->calls});ram->write_exact(at,in);
  }
  void flush() override{events.push_back({true,0,0,ram->calls});ram->flush();}
};
StoreIdentity identity(){auto id=native_fixture::identity();id[1]=Byte{93};return id;}
Bytes cdb(unsigned op,std::uint64_t lba,std::uint32_t count,unsigned flags=0) {
  const bool long_cdb=op==0x88 || op==0x8a || op==0x91;
  Bytes c(long_cdb?16:10);c[0]=static_cast<Byte>(op);c[1]=static_cast<Byte>(flags);
  // Wire oracle built independently from the production decoder.
  for(unsigned i=0;i<(long_cdb?8U:4U);++i) {
    c[(long_cdb?9U:5U)-i]=static_cast<Byte>((lba>>(8*i))&255);
  }
  for(unsigned i=0;i<(long_cdb?4U:2U);++i)
    c[(long_cdb?13U:8U)-i]=static_cast<Byte>((count>>(8*i))&255);
  return c;
}
Bytes pattern(std::size_t count,unsigned salt) {
  Bytes v(count);
  for(std::size_t i=0;i<count;++i)v[i]=static_cast<Byte>((i*37+i/137+salt)%251+1);
  return v;
}
Bytes params(std::initializer_list<b::Range> ranges) {
  Bytes p(8+16*ranges.size());
  p[0]=static_cast<Byte>((p.size()-2)>>8);p[1]=static_cast<Byte>((p.size()-2)&255);
  p[2]=static_cast<Byte>((p.size()-8)>>8);p[3]=static_cast<Byte>((p.size()-8)&255);
  std::size_t at=8;
  for(const auto r:ranges) {
    for(unsigned i=0;i<8;++i)p[at+7-i]=static_cast<Byte>((r.start>>(8*i))&255);
    for(unsigned i=0;i<4;++i)p[at+11-i]=static_cast<Byte>((r.count>>(8*i))&255);
    at+=16;
  }
  return p;
}
void apply(Bytes& image,std::uint64_t lba,std::span<const Byte> data) {
  require(lba*b::sector<=image.size() && data.size()<=image.size()-lba*b::sector,"image fixture range");
  std::copy(data.begin(),data.end(),image.begin()+static_cast<std::ptrdiff_t>(lba*b::sector));
}
void trim(Bytes& image,b::Range range) {
  Bytes zero(static_cast<std::size_t>(range.count*b::sector));
  apply(image,range.start,zero);
}
struct Cold {
  Bytes image;std::uint64_t sequence;bool healthy;std::uint64_t objects;
  std::uint64_t generation,checkpoint,physical_end,extent;bool degraded_roots;
};
Cold cold(const Trace& backing) {
  auto clone=std::make_shared<Ram>();clone->capacity=b::proof_physical_limit;clone->failure_unit=4096;
  clone->live=backing.ram->durable_bytes();clone->stable=clone->live;
  auto s=flitzfs::PagedObjectStoreSnapshot::open(clone,{b::proof_physical_limit});
  require(s.identity()==identity(),"cold identity");
  s.verify_all();
  // Independent fixed schema: root ID 1, big-endian recorded geometry,
  // ordinal slab IDs 2..17 and exact 65536 decoded bytes. Do not use the
  // production slot arithmetic to construct the independent cold oracle.
  const auto header=s.read(1,64);
  const std::array<unsigned,40> prefix{
    'F','L','T','Z','B','L','K','1',0,0,0,1,0,0,0,64,
    0,0,2,0,0,1,0,0,0,0,0,0,0,0,8,0,0,0,0,0,0,0,0,0};
  require(header.size()==64,"raw root extent");
  for(std::size_t i=0;i<prefix.size();++i)
    require(std::to_integer<unsigned>(header[i])==prefix[i],"raw root fields");
  std::uint64_t seq=0;
  for(std::size_t i=40;i<48;++i)seq=seq*256+std::to_integer<unsigned>(header[i]);
  for(std::size_t i=48;i<64;++i)require(header[i]==Byte{},"raw root reserved");
  require(seq==b::read_root(s),"independent root sequence");
  Bytes raw(1048576),image(1048576);
  std::uint64_t known=1;
  for(unsigned i=0;i<16;++i) {
    const auto role=std::uint64_t{2}+i;
    const auto stat=s.stat(role);
    const auto record=s.read_if_present(role,65536);
    require(stat.has_value()==record.has_value(),"raw slab presence");
    if(record) {
      require(stat->logical_bytes==65536 && record->size()==65536,"raw slab shape");
      require(std::any_of(record->begin(),record->end(),[](Byte x){return x!=Byte{};}),
              "zero slab must be absent");
      const auto offset=static_cast<std::ptrdiff_t>(i)*65536;
      std::copy(record->begin(),record->end(),raw.begin()+offset);
      ++known;
    }
  }
  b::checked_read(s,{0,2048},image);
  require(raw==image,"independent raw ordinals equal production read");
  const auto info=s.info();
  require(info.objects==known,"cold unknown object");
  // Every caller compares this independent ordered raw image with its
  // independently assembled exact flat fixture (old or new at fault cuts).
  // Canonical presence was checked for every ordinal above.
  return {std::move(raw),seq,b::healthy(info),known,info.generation,
          info.checkpoint_generation,info.physical_end,clone->extent(),info.degraded_roots};
}
struct Rig {
  std::shared_ptr<Trace> back=std::make_shared<Trace>();
  b::Owner owner{back,identity(),7};
  Bytes image=Bytes(b::blocks*b::sector);
  Key next() const{return {7,owner.next_serial()};}
  Key begin(unsigned opcode,std::uint64_t lba,std::uint32_t count,Direction direction,
            std::uint64_t n,unsigned flags=0) {
    const auto k=next();
    require(owner.begin(k,cdb(opcode,lba,count,flags),direction,n)==Start::reserved,"reserve");
    return k;
  }
  void feed(Key k,std::span<const Byte> payload) {
    std::uint32_t offset=0,ordinal=0;
    while(offset<payload.size()) {
      const auto n=(std::min)(std::size_t(b::max_segment),payload.size()-offset);
      require(owner.feed(k,ordinal,offset,payload.subspan(offset,n),offset+n==payload.size()),"feed");
      ++ordinal;offset+=static_cast<std::uint32_t>(n);
    }
  }
  b::Reply claim(Key k,Code code,std::uint32_t n) {
    const auto r=owner.claim(k);
    require(r.has_value() && r->key==k && r->code==code && r->transferred==n,"claim exact");
    require(!owner.claim(k),"second claim");
    if(code!=Code::good)require(b::zeros(r->read_data),"failed read data");
    return *r;
  }
  b::Reply finish(Key k,Code code,std::uint32_t n) {
    auto r=claim(k,code,n);
    require(owner.retire(k,Observation::matched,code,n)==Retirement::retired,"retire exact");
    require(owner.retire(k,Observation::matched,code,n)==Retirement::foreign,"second retire");
    return r;
  }
  void write(unsigned op,std::uint64_t lba,const Bytes& data,bool fua=false) {
    const auto k=begin(op,lba,static_cast<std::uint32_t>(data.size()/b::sector),
      data.empty()?Direction::none:Direction::out,data.size(),fua?8:0);
    feed(k,data);require(owner.execute(k),"write execute");
    const auto r=finish(k,Code::good,static_cast<std::uint32_t>(data.size()));
    require(r.sequence==owner.sequence(),"write sequence");
    apply(image,lba,data);
  }
  void read(unsigned op,b::Range r) {
    const auto n=static_cast<std::uint32_t>(r.count*b::sector);
    const auto k=begin(op,r.start,static_cast<std::uint32_t>(r.count),n?Direction::in:Direction::none,n);
    require(owner.execute(k),"read execute");
    const auto result=finish(k,Code::good,n);
    require(std::equal(result.read_data.begin(),result.read_data.begin()+n,
      image.begin()+static_cast<std::ptrdiff_t>(r.start*b::sector)),"read bytes");
    require(b::zeros(std::span(result.read_data).subspan(n)),"read tail");
  }
  void verify(std::uint64_t sequence,std::uint64_t objects) const {
    const auto s=cold(*back);
    require(s.healthy && s.sequence==sequence && s.objects==objects && s.image==image,"cold exact");
  }
};

void parser() {
  require(b::parse(cdb(0x28,17,3),Direction::in,1536).command.range.start==17,"read10");
  require(b::parse(cdb(0x88,67,2),Direction::in,1024).code==Code::good,"read16");
  auto p=b::parse(cdb(0x8a,255,128,8),Direction::out,65536);
  require(p.code==Code::good && p.command.fua && p.command.range.count==128,"fua16");
  require(b::parse(cdb(0x2a,1,1,8),Direction::out,512).command.fua,"fua10");
  require(b::parse(cdb(0x35,1,0),Direction::none,0).command.range.count==2047,"sync10 to end");
  require(b::parse(cdb(0x91,2047,1),Direction::none,0).code==Code::good,"sync16");
  require(b::parse(cdb(0x42,0,24),Direction::out,24).code==Code::good,"unmap");
  require(b::parse(cdb(0x42,0,0),Direction::none,0).code==Code::good,"zero parameter");
  require(b::parse(cdb(0x88,2048,1),Direction::in,512).code==Code::range,"beyond end");
  require(b::parse(cdb(0x8a,UINT64_MAX,1),Direction::out,512).code==Code::range,"overflow LBA");
  require(b::parse(cdb(0x8a,0,129),Direction::out,66048).code==Code::budget,"large write");
  require(b::parse(cdb(0x28,0,1),Direction::out,512).code==Code::transfer,"wrong direction");
  require(b::parse(cdb(0x28,0,1),Direction::in,UINT64_MAX).code==Code::transfer,"wrong expected");
  require(b::parse(cdb(0x28,0,1,8),Direction::in,512).code==Code::cdb,"read fua unsupported");
  require(b::parse(cdb(0x35,0,0,2),Direction::none,0).code==Code::cdb,"immed unsupported");
  require(b::parse(cdb(0x42,0,24,1),Direction::out,24).code==Code::cdb,"anchor unsupported");
  require(b::parse(cdb(0x42,0,25),Direction::out,25).code==Code::parameters,"bad parameter length");
  require(b::parse(cdb(0x42,0,144),Direction::out,144).code==Code::budget,"large parameter list");
  auto invalid=cdb(0x2a,1,1);invalid[9]=Byte{1};
  require(b::parse(invalid,Direction::out,512).code==Code::cdb,"control");
  invalid.resize(9);
  require(b::parse(invalid,Direction::out,512).code==Code::cdb,"short CDB");
  require(b::parse(Bytes{Byte{0xff}},Direction::none,0).code==Code::opcode,"unknown");
  require(b::parse({},Direction::none,0).code==Code::cdb,"empty CDB");
  require(b::parse(cdb(0x2a,1,0),Direction::none,0).code==Code::good,"zero write");
  require(b::parse(cdb(0x28,1,0),Direction::none,0).code==Code::good,"zero read");

  auto list=params({{127,3},{128,1},{2047,0}});
  const auto u=b::unmap_ranges(list);
  require(u.code==Code::good && u.count==3 && u.ranges[0].start==127 &&
    u.ranges[2].count==0,"overlap/zero parameter");
  list[4]=Byte{1};require(b::unmap_ranges(list).code==Code::parameters,"header reserved");
  list[4]=Byte{};list[20]=Byte{1};require(b::unmap_ranges(list).code==Code::parameters,"descriptor reserved");
  require(b::unmap_ranges(params({{2047,2}})).code==Code::range,"bad range");
  require(b::unmap_ranges(params({{0,1025}})).code==Code::budget,"too many blocks");
  require(b::unmap_ranges(params({{0,1},{128,1},{256,1},{384,1},{512,1},{640,1},
    {768,129},{1024,1}})).code==Code::budget,"too many distinct slabs");
  require(b::unmap_ranges({}).code==Code::good,"empty list");
}
void healthy_flow() {
  {
    auto back=std::make_shared<Trace>();bool refused=false;
    try{b::Owner bad(back,identity(),0);}catch(const std::runtime_error&){refused=true;}
    require(refused && back->events.empty() && back->extent()==0,"zero epoch physical refusal");
  }
  Rig r;r.verify(0,1);
  auto calls=r.back->ram->calls;r.read(0x28,{0,128});
  require(r.back->ram->calls==calls,"zero sparse read no changes");
  const auto data=pattern(1536,7);
  const auto key=r.begin(0x2a,127,3,Direction::out,data.size());
  require(r.owner.phase()==Phase::collecting,"collect state");
  require(!r.owner.feed({8,key.serial},0,0,std::span(data).first(512),false),"foreign segment");
  require(r.owner.feed(key,0,0,std::span(data).first(512),false),"first segment");
  require(!r.owner.execute(key),"early issue");
  require(r.owner.begin(r.next(),cdb(0x35,0,0),Direction::none,0)==Start::busy,"sync held data");
  require(r.owner.feed(key,1,512,std::span(data).subspan(512),true),"final segment");
  require(r.back->ram->calls==calls,"no writes before issue");
  require(r.owner.execute(key),"actual write");
  require(r.owner.sequence()==1 && r.back->ram->flushes>=3,"actual publish");
  apply(r.image,127,data);r.verify(1,3);
  require(r.owner.begin(r.next(),cdb(0x35,0,0),Direction::none,0)==Start::busy,"sync held return");
  const auto result=r.claim(key,Code::good,1536);
  require(result.sequence==1,"first actual checkpoint");
  require(r.owner.begin(r.next(),cdb(0x28,127,3),Direction::in,1536)==Start::busy,"read held receipt");
  require(r.owner.retire(key,Observation::matched,Code::good,1536)==Retirement::retired,"actual retire");
  require(r.owner.begin(key,cdb(0x28,127,3),Direction::in,1536)==Start::foreign,"replay");
  r.read(0x88,{126,5});
  const auto fua=pattern(b::max_data,29);
  r.write(0x8a,257,fua,true);r.verify(2,5);
  r.read(0x28,{257,128});
  const auto flushes=r.back->ram->flushes;
  auto k=r.begin(0x35,0,0,Direction::none,0);
  require(r.owner.execute(k),"sync10 actual");r.finish(k,Code::good,0);
  k=r.begin(0x91,127,1,Direction::none,0);
  require(r.owner.execute(k),"sync16 actual");r.finish(k,Code::good,0);
  require(r.back->ram->flushes==flushes+2,"two actual lower barriers");
  r.verify(2,5);
  auto p=params({{128,1},{256,128}});
  k=r.begin(0x42,0,static_cast<std::uint32_t>(p.size()),Direction::out,p.size());
  r.feed(k,p);require(r.owner.execute(k),"unmap actual");
  r.finish(k,Code::good,static_cast<std::uint32_t>(p.size()));
  trim(r.image,{128,1});trim(r.image,{256,128});
  r.verify(3,4);r.read(0x88,{127,3});r.read(0x28,{383,2});
  calls=r.back->ram->calls;
  r.write(0x2a,10,{},true);r.read(0x88,{10,0});
  k=r.begin(0x42,0,0,Direction::none,0);
  require(r.owner.execute(k),"zero unmap");r.finish(k,Code::good,0);
  require(r.back->ram->calls==calls,"zero mutations");
  r.verify(3,4);

  const auto fail_payload=pattern(1024,5);
  k=r.begin(0x2a,99,2,Direction::out,fail_payload.size());
  require(!r.owner.feed(k,0,0,std::span(fail_payload).first(512),true),"early payload marker");
  r.finish(k,Code::transfer,0);
  k=r.begin(0x8a,99,2,Direction::out,fail_payload.size());
  require(r.owner.feed(k,0,0,std::span(fail_payload).first(512),false),"partial before duplicate");
  require(!r.owner.feed(k,0,0,std::span(fail_payload).first(512),false),"duplicate payload");
  r.finish(k,Code::transfer,0);
  k=r.begin(0x2a,99,2,Direction::out,fail_payload.size());
  require(!r.owner.feed(k,0,512,std::span(fail_payload).first(512),false),"hole");
  r.finish(k,Code::transfer,0);
  k=r.begin(0x2a,99,2,Direction::out,fail_payload.size());
  require(r.owner.feed(k,0,0,std::span(fail_payload).first(512),false),"prior cancel");
  require(r.owner.cancel(k),"cancel prior");r.finish(k,Code::cancelled,0);
  k=r.begin(0x8a,99,2,Direction::out,fail_payload.size());
  r.feed(k,fail_payload);require(r.owner.cancel(k),"cancel ready");r.finish(k,Code::cancelled,0);
  k=r.begin(0x8a,99,129,Direction::out,66048);r.finish(k,Code::budget,0);
  k=r.begin(0x35,0,0,Direction::none,0,2);r.finish(k,Code::cdb,0);
  p=params({{2047,2}});
  k=r.begin(0x42,0,static_cast<std::uint32_t>(p.size()),Direction::out,p.size());
  r.feed(k,p);require(r.owner.execute(k),"validate bad trim before backend");r.finish(k,Code::range,0);
  require(r.back->ram->calls==calls,"all refusals nonpublishing");
  r.verify(3,4);
}
void seed(Rig& r) {
  r.write(0x2a,127,pattern(1536,17));r.verify(1,3);
}
struct Cut {std::size_t index;Trace::Event event;};
std::array<Cut,2> cuts(const Bytes& data) {
  Rig base;seed(base);
  const auto start=base.back->events.size(),call=base.back->ram->calls;
  base.write(0x8a,255,data,true);
  require(base.back->events.size()>start+3,"real publication event count");
  const auto first=base.back->events[start],last=base.back->events.back();
  require(!first.flush && first.ordinal==call && last.flush &&
    last.ordinal==base.back->ram->calls-1,"real first write/last barrier");
  base.verify(2,4);
  return {{{0,first},{last.ordinal-call,last}}};
}
void write_cut(const Bytes& data,Cut cut,unsigned failure,bool must_new,bool must_old) {
  Rig r;seed(r);
  const auto start=r.back->ram->calls;
  r.back->ram->fail_at=start+cut.index;r.back->ram->failure=failure;
  const auto key=r.begin(0x8a,255,static_cast<std::uint32_t>(data.size()/b::sector),Direction::out,data.size(),8);
  r.feed(key,data);require(r.owner.execute(key),"fault issue");
  const auto last=r.back->events.back();
  require(last.ordinal==start+cut.index && last.flush==cut.event.flush &&
    last.at==cut.event.at && last.n==cut.event.n,"selected actual trace cut");
  const auto result=r.claim(key,Code::backend,0);
  require(result.sequence==1 && r.owner.retire(key,Observation::matched,Code::backend,0)==Retirement::fenced,"uncertain write fenced");
  require(r.owner.begin(r.next(),cdb(0x35,0,0),Direction::none,0)==Start::fenced,"no later sync");
  const auto after_cut=r.back->ram->calls;
  require(!r.owner.close_for_reopen() && r.back->ram->calls==after_cut,"no reopen seal after lost writer cut");
  const auto s=cold(*r.back);
  auto next=r.image;apply(next,255,data);
  const bool old=s.sequence==1 && s.image==r.image && s.objects==3;
  const bool newer=s.sequence==2 && s.image==next && s.objects==4;
  require((old || newer) && (!must_old || old) && (!must_new || newer),"cold only complete old or new");
  if(must_new)require(s.healthy,"fully durable new roots");
}
void failures() {
  const auto data=pattern(b::max_data,43);
  const auto locations=cuts(data);
  write_cut(data,locations[0],0,false,true);
  write_cut(data,locations[1],0,false,false);
  write_cut(data,locations[1],1,true,false);
  for(unsigned fail=0;fail<2;++fail) {
    Rig r;seed(r);
    const auto calls=r.back->ram->calls;
    const auto before=r.back->ram->durable_bytes();
    r.back->ram->fail_at=calls;r.back->ram->failure=fail;
    const auto key=r.begin(fail?0x91:0x35,0,0,Direction::none,0);
    require(r.owner.execute(key),"actual failing sync");
    require(r.back->events.back().flush && r.back->events.back().ordinal==calls,"true lower flush failed");
    r.claim(key,Code::backend,0);
    require(r.owner.retire(key,Observation::matched,Code::backend,0)==Retirement::fenced,"failed sync fenced");
    const auto after_cut=r.back->ram->calls;
    require(!r.owner.close_for_reopen() && r.back->ram->calls==after_cut,"no reopen seal after failed sync");
    require(r.back->ram->durable_bytes()==before,"sync no new checkpoint");
    r.verify(1,3);
  }
  for(unsigned lost=0;lost<3;++lost) {
    Rig r;seed(r);
    const auto key=r.begin(0x2a,255,128,Direction::out,data.size());
    r.feed(key,data);require(r.owner.execute(key),"late outcome commit");
    apply(r.image,255,data);r.verify(2,4);
    if(lost) {
      r.claim(key,Code::good,b::max_data);
      const auto outcome=lost==1?Observation::lost:Observation::matched;
      const auto observed=lost==1?b::max_data:b::max_data-1;
      require(r.owner.retire(key,outcome,Code::good,observed)==Retirement::fenced,"lost/contradictory receipt");
    } else {
      require(!r.owner.cancel(key),"late cancel cannot undo");
    }
    const auto diagnostic=r.owner.retained_on_fence(key);
    require(diagnostic && diagnostic->code==Code::good && diagnostic->sequence==2 &&
      diagnostic->transferred==b::max_data && !r.owner.claim(key),"retain diagnostic, no second delivery");
    require(r.owner.begin(r.next(),cdb(0x35,0,0),Direction::none,0)==Start::fenced,"late fence");
    const auto after_cut=r.back->ram->calls;
    require(!r.owner.close_for_reopen() && r.back->ram->calls==after_cut,"late outcome is not reopen authority");
    r.verify(2,4);
  }
}

template<class F> bool throws(F&& f) {
  try{f();return false;}catch(const std::exception&){return true;}
}
std::shared_ptr<Trace> cloned_trace(const Trace& original) {
  auto clone=std::make_shared<Trace>();
  clone->ram->live=original.ram->durable_bytes();
  clone->ram->stable=clone->ram->live;
  return clone;
}
flitzfs::PagedObjectStoreWriter strict_writer(const std::shared_ptr<Trace>& back,
    StoreIdentity id,std::uint64_t generation) {
  return flitzfs::PagedObjectStoreWriter::resume_healthy(back,id,generation,
    {b::proof_physical_limit},{flitzfs::StoreCompressionMode::automatic,6,false});
}
void read_whole(b::Owner& owner,std::uint64_t epoch,const Bytes& expected) {
  require(expected.size()==1048576,"flat expected size");
  for(unsigned i=0;i<16;++i) {
    const Key k{epoch,owner.next_serial()};
    require(owner.begin(k,cdb(0x88,i*128,128),Direction::in,65536)==Start::reserved,
            "reopened read reserve");
    require(owner.execute(k),"reopened read execute");
    const auto returned=owner.claim(k);
    require(returned && returned->key==k && returned->code==Code::good &&
      returned->transferred==65536 && returned->sequence==owner.sequence(),"reopened exact reply");
    require(std::equal(returned->read_data.begin(),returned->read_data.end(),
      expected.begin()+static_cast<std::ptrdiff_t>(i)*65536),"reopened independent byte read");
    require(owner.retire(k,Observation::matched,Code::good,65536)==Retirement::retired,"reopened read retire");
  }
}
void normal_reopen() {
  Rig r;seed(r);
  const auto before=cold(*r.back);
  const auto calls=r.back->ram->calls;
  const auto reads=r.back->ram->read_calls;
  require(throws([&]{(void)strict_writer(r.back,identity(),before.generation);}),
          "actual duplicate writer lease refusal");
  require(r.back->ram->calls==calls && r.back->ram->read_calls==reads,
          "duplicate lease no backend admission");
  // A ready, held, then claimed actual ordinary read cannot be silently
  // abandoned as a verified idle owner.
  const auto key=r.begin(0x28,127,3,Direction::in,1536);
  require(!r.owner.close_for_reopen(),"ready cannot seal");
  require(r.owner.execute(key),"actual prior read");
  require(!r.owner.close_for_reopen(),"held cannot seal");
  r.claim(key,Code::good,1536);
  require(!r.owner.close_for_reopen(),"claimed cannot seal");
  require(r.owner.retire(key,Observation::matched,Code::good,1536)==Retirement::retired,"prior exact retirement");
  require(r.back->ram->calls==calls,"three holds no backend effect");
  const auto writes=r.back->ram->writes,flushes=r.back->ram->flushes;
  auto permit=r.owner.close_for_reopen();
  require(permit.has_value() && r.owner.phase()==Phase::closed,"actual normal close permit");
  const auto stamp=permit->stamp();
  require(permit->source_epoch()==7 && stamp.identity==identity() &&
    stamp.generation==before.generation && stamp.checkpoint==before.checkpoint &&
    stamp.physical_end==before.physical_end && stamp.extent==before.extent &&
    stamp.sequence==1 && stamp.objects==3,"independently observed exact stamp");
  require(r.back->ram->writes==writes && r.back->ram->flushes==flushes+1,
          "actual seal one lower barrier no writes");
  require(!r.owner.close_for_reopen() &&
    r.owner.begin(r.next(),cdb(0x35,0,0),Direction::none,0)==Start::fenced,"old owner retired");
  auto fresh=b::Owner::reopen(std::move(*permit),8);
  require(fresh && fresh->phase()==Phase::idle && fresh->sequence()==1 &&
    fresh->next_serial()==1,"actual healthy reopen");
  require(r.back->ram->writes==writes && r.back->ram->flushes==flushes+2,
          "actual resume one additional barrier no writes");
  require(!b::Owner::reopen(std::move(*permit),9),"permit one-use");
  require(fresh->begin(key,cdb(0x28,127,3),Direction::in,1536)==Start::foreign,
          "no old source epoch");
  require(r.back->ram->writes==writes && r.back->ram->flushes==flushes+2,"old and replay nonpublishing");
  read_whole(*fresh,8,before.image);
  const auto post_read=cold(*r.back);
  require(post_read.healthy && post_read.sequence==before.sequence &&
    post_read.generation==before.generation && post_read.image==before.image,
    "healthy reopen same selected bytes");
  const auto data=pattern(1024,61);
  const Key write_key{8,fresh->next_serial()};
  require(fresh->begin(write_key,cdb(0x8a,255,2,8),Direction::out,1024)==Start::reserved,
          "fresh next write");
  require(fresh->feed(write_key,0,0,data,true) && fresh->execute(write_key),"fresh actual write");
  auto returned=fresh->claim(write_key);
  require(returned && returned->sequence==2 && returned->transferred==1024 &&
    returned->code==Code::good,"fresh next committed checkpoint");
  require(fresh->retire(write_key,Observation::matched,Code::good,1024)==Retirement::retired,
    "fresh next retirement");
  auto expected=before.image;apply(expected,255,data);
  const auto after=cold(*r.back);
  require(after.healthy && after.sequence==2 && after.generation==before.generation+2 &&
    after.image==expected && after.objects==4,"fresh next cold generation bytes");
  const auto f=r.back->ram->flushes,w=r.back->ram->writes;
  auto final=fresh->close_for_reopen();
  require(final && final->source_epoch()==8 && final->stamp().sequence==2 &&
    r.back->ram->flushes==f+1 && r.back->ram->writes==w,"fresh actual local stop");
}

void refusal_reopen() {
  {
    Trace object;
    std::shared_ptr<StoreByteIo> borrowed(std::shared_ptr<StoreByteIo>{},&object);
    require(throws([&]{b::Owner rejected(borrowed,identity(),7);}) &&
      object.events.empty() && object.extent()==0,"ownerless alias rejected");
  }
  {
    Rig r;seed(r);auto permit=r.owner.close_for_reopen();
    require(permit.has_value(),"old epoch permit");
    const auto calls=r.back->ram->calls;
    require(!b::Owner::reopen(std::move(*permit),7) && r.back->ram->calls==calls,
            "same epoch cannot reopen");
  }
  // Real generic wrong generation or identity is refused under the acquired
  // exclusive lease; no fake lower durability acknowledgement.
  {
    Rig r;seed(r);const auto old=cold(*r.back);
    auto clone=cloned_trace(*r.back);
    auto foreign=identity();foreign[2]=Byte{17};
    require(throws([&]{(void)strict_writer(clone,foreign,old.generation);}),
            "strict foreign identity");
    require(throws([&]{(void)strict_writer(clone,identity(),old.generation+2);}),
            "strict stale generation");
    require(clone->events.empty(),"wrong generic identities nonpublishing");
  }
  for(unsigned malformed=0;malformed<2;++malformed) {
    Rig r;seed(r);auto permit=r.owner.close_for_reopen();
    require(permit.has_value(),"changed source seal");
    auto replacement=b::root_bytes(2);
    if(malformed)replacement[0]^=Byte{1};
    // An explicitly separate controlled writer models a breach of outer
    // exclusive-backing custody while a permit is outstanding. It cannot
    // silently transfer this changed image to the earlier authority.
    {
      auto direct=strict_writer(r.back,identity(),permit->stamp().generation);
      const auto m=b::replace(b::root_object,replacement);
      require(b::healthy(direct.commit(std::span(&m,1))),"actual changed generic root");
    }
    const auto calls=r.back->ram->calls;
    require(!b::Owner::reopen(std::move(*permit),8) && r.back->ram->calls==calls,
            "changed or malformed previous seal refused before generic resume");
    auto snapshot=flitzfs::PagedObjectStoreSnapshot::open(r.back,{b::proof_physical_limit});
    snapshot.verify_all();require(snapshot.read(1,64)==replacement && b::healthy(snapshot.info()),
                                 "actual changed root retained, not repaired");
    if(!malformed)r.verify(2,3);
  }
  for(unsigned mode=0;mode<2;++mode) {
    Rig r;seed(r);
    const auto old_calls=r.back->ram->calls,old_writes=r.back->ram->writes;
    r.back->ram->fail_at=old_calls;r.back->ram->failure=mode;
    require(!r.owner.close_for_reopen() && r.owner.phase()==Phase::fenced,
            "close lower barrier failure no permit");
    require(r.back->events.back().flush && r.back->events.back().ordinal==old_calls &&
      r.back->ram->writes==old_writes,"close exact failing barrier no writes");
    r.verify(1,3);
  }
  for(unsigned mode=0;mode<2;++mode) {
    Rig r;seed(r);auto permit=r.owner.close_for_reopen();
    require(permit.has_value(),"resume fault old permit");
    const auto old_calls=r.back->ram->calls,old_writes=r.back->ram->writes;
    r.back->ram->fail_at=old_calls;r.back->ram->failure=mode;
    require(!b::Owner::reopen(std::move(*permit),8),"resume lower barrier failure no admitted owner");
    require(r.back->events.back().flush && r.back->events.back().ordinal==old_calls &&
      r.back->ram->writes==old_writes,"strict resume exact failing barrier no writes");
    const auto calls=r.back->ram->calls;
    require(!b::Owner::reopen(std::move(*permit),9) && r.back->ram->calls==calls,
            "failed authority not replayed");
    r.verify(1,3);
  }
}
void degraded_reopen() {
  // Select a real previously successful last lower barrier, then fail it
  // on a fresh actual writer. The first new peer has already persisted.
  const auto data=pattern(b::max_data,43);
  const auto selected=cuts(data)[1];
  Rig r;seed(r);const auto start=r.back->ram->calls;
  r.back->ram->fail_at=start+selected.index;r.back->ram->failure=0;
  auto k=r.begin(0x8a,255,128,Direction::out,data.size(),8);r.feed(k,data);
  require(r.owner.execute(k),"true incomplete root commit");
  r.claim(k,Code::backend,0);
  require(r.owner.retire(k,Observation::matched,Code::backend,0)==Retirement::fenced,
          "incomplete commit fenced");
  const auto event=r.back->events.back();
  require(event.flush && event.ordinal==start+selected.index &&
    event.at==selected.event.at && event.n==selected.event.n,"selected actual root barrier");
  const auto calls=r.back->ram->calls;
  require(!r.owner.close_for_reopen() && r.back->ram->calls==calls,
          "degraded old task cannot issue reopen seal");
  const auto diagnostic=cold(*r.back);
  auto expected=r.image;apply(expected,255,data);
  require(diagnostic.degraded_roots && !diagnostic.healthy &&
    diagnostic.image==expected && diagnostic.sequence==2,"real complete newer diagnostic only");
  auto strict_clone=cloned_trace(*r.back),repair_clone=cloned_trace(*r.back);
  require(throws([&]{(void)strict_writer(strict_clone,identity(),diagnostic.generation);}),
          "strict refuses true degraded root under exclusive gate");
  require(strict_clone->events.empty() &&
    strict_clone->ram->durable_bytes()==r.back->ram->durable_bytes(),
    "strict degraded admission no lower writes or flush/repair");
  const auto unchanged=cold(*strict_clone);
  require(unchanged.degraded_roots && unchanged.generation==diagnostic.generation &&
    unchanged.image==diagnostic.image,"unchanged diagnostic clone");
  // Historical generic ordinary resume is intentionally still allowed to
  // repair on a DIFFERENT private diagnostic copy, not the held original.
  {
    auto ordinary=flitzfs::PagedObjectStoreWriter::resume(repair_clone,identity(),
      diagnostic.generation,{b::proof_physical_limit},{flitzfs::StoreCompressionMode::automatic,6,false});
    require(b::healthy(ordinary.snapshot().info()),"legacy root repair unchanged");
  }
  const auto repaired=cold(*repair_clone);
  require(repair_clone->ram->writes>0 && repair_clone->ram->flushes>=3 &&
    repaired.healthy && repaired.generation==diagnostic.generation+2 &&
    repaired.image==diagnostic.image && repaired.sequence==diagnostic.sequence,
    "separate legacy repair real progression");
  const auto still=cold(*r.back);
  require(still.degraded_roots && still.image==diagnostic.image &&
    still.generation==diagnostic.generation,"original not repaired");

  // A healthy precheck alone is insufficient. A real lower read fault
  // introduced only after the actual strict-resume barrier must also refuse,
  // and cannot enter the legacy repair branch.
  Rig clean;seed(clean);const auto clean_cold=cold(*clean.back);
  require(clean.back->events.size()>=2,"actual clean root trace");
  const auto root=clean.back->events[clean.back->events.size()-2];
  require(!root.flush && root.n==4096 && clean.back->events.back().flush,
          "actual last root write and barrier");
  const auto& stable=clean.back->ram->stable;
  require(root.at<=stable.size() && stable.size()-root.at>=8 && stable[root.at]==Byte{'F'} &&
    stable[root.at+1]==Byte{'L'} && stable[root.at+2]==Byte{'T'} &&
    stable[root.at+3]==Byte{'X'} && stable[root.at+4]==Byte{'P'} &&
    stable[root.at+5]==Byte{'G'},"actual root magic");
  auto post_barrier=cloned_trace(*clean.back);
  post_barrier->ram->unreadable_offsets[0]=root.at;
  post_barrier->ram->read_fault_after_flush=1;
  require(throws([&]{(void)strict_writer(post_barrier,identity(),clean_cold.generation);}),
          "strict post-barrier peer observation fault");
  require(post_barrier->events.size()==1 && post_barrier->events[0].flush &&
    post_barrier->ram->writes==0,"strict post-barrier true flush, no repair writes");
  post_barrier->ram->unreadable_offsets[0]=Ram::no_read_fault;
  const auto restored=cold(*post_barrier);
  require(restored.healthy && restored.generation==clean_cold.generation &&
    restored.image==clean_cold.image,"actual cold unchanged after modeled observation loss");
}
void reopen_flow() {normal_reopen();refusal_reopen();degraded_reopen();}
// Discovery oracle uses literal wire offsets, fixed guest geometry and exact
// independently assembled expected data, not the production discovery builder.
Bytes discovery_cdb(unsigned op,std::uint32_t allocation=0,unsigned selector=0,
                    unsigned flags=0) {
  unsigned n=6;
  if(op==0x25 || op==0x5a || op==0x55)n=10;
  else if(op==0xa0)n=12;
  else if(op==0x9e)n=16;
  Bytes c(n);c[0]=static_cast<Byte>(op);c[1]=static_cast<Byte>(flags);
  if(op==0x12) {
    c[2]=static_cast<Byte>(selector);
    c[3]=static_cast<Byte>(allocation>>8);c[4]=static_cast<Byte>(allocation&255);
  } else if(op==0x9e || op==0xa0) {
    const auto at=op==0x9e?10U:6U;
    if(op==0x9e)c[1]=Byte{0x10};
    else c[2]=static_cast<Byte>(selector);
    for(unsigned i=0;i<4;++i)c[at+3-i]=static_cast<Byte>((allocation>>(8*i))&255);
  } else if(op==0x1a || op==0x15 || op==0x5a || op==0x55) {
    if(op==0x1a || op==0x5a)c[2]=static_cast<Byte>(selector);
    if(n==6)c[4]=static_cast<Byte>(allocation&255);
    else {c[7]=static_cast<Byte>(allocation>>8);c[8]=static_cast<Byte>(allocation&255);}
  }
  return c;
}
Bytes bytes(std::initializer_list<unsigned> in) {
  Bytes out;out.reserve(in.size());
  for(const auto v:in)out.push_back(static_cast<Byte>(v));
  return out;
}
Bytes changed(Bytes c,std::size_t offset,unsigned value) {
  require(offset<c.size(),"discovery fixture mutation");
  c[offset]=static_cast<Byte>(value);return c;
}
Direction inbound(std::uint32_t n) {return n?Direction::in:Direction::none;}
Direction outbound(std::uint32_t n) {return n?Direction::out:Direction::none;}
struct DiscoveryCounts {unsigned queries=0,selects=0,refused=0,ready=0,holds=0;};
void query(b::Owner& owner,Trace& backing,std::uint64_t epoch,Bytes c,
           std::uint32_t allocation,const Bytes& full,DiscoveryCounts& counts) {
  const auto k=Key{epoch,owner.next_serial()};
  const auto calls=backing.ram->calls;
  const auto reads=backing.ram->read_calls;
  const auto seq=owner.sequence();
  require(owner.begin_discovery(k,0,c,inbound(allocation),allocation)==Start::reserved &&
    owner.phase()==Phase::ready,"discovery actual reserve");
  require(owner.execute(k),"discovery actual execute");
  const auto r=owner.claim(k);
  const auto n=static_cast<std::uint32_t>((std::min)(full.size(),std::size_t(allocation)));
  const b::AllocationReceipt correct{allocation,static_cast<std::uint32_t>(full.size()),
                                     n,allocation-n};
  require(r && r->key==k && r->code==Code::good && r->transferred==n &&
    r->sequence==seq && r->allocation==correct,"exact allocation and residual");
  require(std::equal(full.begin(),full.begin()+n,r->read_data.begin()) &&
    std::all_of(r->read_data.begin()+n,r->read_data.end(),[](Byte x){return x==Byte{};}),
    "independent metadata and no undisclosed bytes");
  require(!owner.claim(k) &&
    owner.retire(k,Observation::matched,Code::good,n,correct)==Retirement::retired &&
    owner.retire(k,Observation::matched,Code::good,n,correct)==Retirement::foreign,
    "one actual metadata retirement");
  require(backing.ram->calls==calls && backing.ram->read_calls>reads &&
    owner.sequence()==seq,"metadata real backing read with no write/barrier");
  ++counts.queries;
}
void ready(b::Owner& owner,Trace& backing,std::uint64_t epoch,DiscoveryCounts& counts) {
  const Key k{epoch,owner.next_serial()};
  const auto calls=backing.ram->calls;
  const auto reads=backing.ram->read_calls;
  const auto seq=owner.sequence();
  require(owner.begin_discovery(k,0,discovery_cdb(0),Direction::none,0)==Start::reserved &&
    owner.phase()==Phase::ready && owner.execute(k),"real selected ready check");
  const auto r=owner.claim(k);
  require(r && r->code==Code::good && r->transferred==0 && !r->allocation &&
    r->sequence==seq && b::zeros(r->read_data) &&
    owner.retire(k,Observation::matched,Code::good,0)==Retirement::retired,
    "truthful ready terminal");
  require(backing.ram->calls==calls && backing.ram->read_calls>reads &&
    owner.sequence()==seq,"ready not a lower barrier");
  ++counts.ready;
}
void reject(Rig& r,Bytes c,Direction d,std::uint64_t expected,Code code,
            DiscoveryCounts& counts) {
  const auto calls=r.back->ram->calls;
  const auto reads=r.back->ram->read_calls;
  const auto seq=r.owner.sequence();
  const auto k=r.next();
  require(r.owner.begin_discovery(k,0,c,d,expected)==Start::reserved &&
    r.owner.phase()==Phase::held && !r.owner.execute(k),"malformed before any issue");
  const auto result=r.finish(k,code,0);
  require(!result.allocation && result.sequence==seq && r.back->ram->calls==calls &&
    r.back->ram->read_calls==reads,"rejected discovery no actual read/write or fake receipt");
  ++counts.refused;
}
Bytes cache_list(bool ten) {
  Bytes p(ten?28:24);p[ten?8:4]=Byte{8};p[ten?9:5]=Byte{18};return p;
}
void select(Rig& r,bool ten,Bytes payload,Code status,DiscoveryCounts& counts) {
  const auto n=static_cast<std::uint32_t>(payload.size());
  const auto calls=r.back->ram->calls;
  const auto reads=r.back->ram->read_calls;
  const auto seq=r.owner.sequence();
  const auto k=r.next();
  require(r.owner.begin_discovery(k,0,discovery_cdb(ten?0x55U:0x15U,n,0,0x10),
    outbound(n),n)==Start::reserved,"select actual reserve");
  if(n) {
    require(r.owner.phase()==Phase::collecting && !r.owner.execute(k),"select partial held");
    require(r.owner.feed(k,0,0,std::span(payload).first(1),false),"select first");
    require(r.owner.feed(k,1,1,std::span(payload).subspan(1),true),"select complete");
  }
  require(r.owner.execute(k),"select actual execute");
  const auto result=r.finish(k,status,status==Code::good?n:0);
  require(!result.allocation && result.sequence==seq && r.back->ram->calls==calls &&
    (status==Code::good?r.back->ram->read_calls>reads:r.back->ram->read_calls==reads),
    "immutable select no write/barrier or fabricated allocation");
  if(status==Code::good)++counts.selects;else ++counts.refused;
}
void discovery_commands(DiscoveryCounts& counts) {
  Rig r;seed(r);const auto prior=cold(*r.back);
  ready(r.owner,*r.back,7,counts);
  Bytes inquiry(36);inquiry[3]=Byte{2};inquiry[4]=Byte{31};
  constexpr std::string_view fixture="        PRIVATE TEST LUN    ";
  require(fixture.size()==28,"synthetic inquiry exact fixture");
  for(std::size_t i=0;i<fixture.size();++i)inquiry[8+i]=static_cast<Byte>(fixture[i]);
  for(const auto n:std::array<std::uint32_t,9>{0,1,4,5,35,36,37,256,65535})
    query(r.owner,*r.back,7,discovery_cdb(0x12,n),n,inquiry,counts);
  const auto pages=bytes({0,0,0,2,0,176});
  for(const auto n:std::array<std::uint32_t,7>{0,3,4,5,6,7,256})
    query(r.owner,*r.back,7,discovery_cdb(0x12,n,0,1),n,pages,counts);
  Bytes limits(64);limits[1]=Byte{176};limits[3]=Byte{60};limits[11]=Byte{128};
  for(const auto n:std::array<std::uint32_t,10>{0,3,4,8,11,12,63,64,65,65280})
    query(r.owner,*r.back,7,discovery_cdb(0x12,n,176,1),n,limits,counts);
  const auto cap10=bytes({0,0,7,255,0,0,2,0});
  query(r.owner,*r.back,7,discovery_cdb(0x25),8,cap10,counts);
  Bytes cap16(32);cap16[6]=Byte{7};cap16[7]=Byte{255};cap16[10]=Byte{2};
  for(const auto n:std::array<std::uint32_t,8>{0,1,8,12,31,32,33,UINT32_MAX})
    query(r.owner,*r.back,7,discovery_cdb(0x9e,n),n,cap16,counts);
  for(unsigned report=0;report<3;++report) {
    Bytes luns(report==1?8:16);if(report!=1)luns[3]=Byte{8};
    for(const auto n:std::array<std::uint32_t,3>{16,17,UINT32_MAX})
      query(r.owner,*r.back,7,discovery_cdb(0xa0,n,report),n,luns,counts);
  }
  for(const bool ten:{false,true}) {
    Bytes mode=cache_list(ten);mode[ten?1:0]=static_cast<Byte>(ten?26:23);
    const auto size=static_cast<std::uint32_t>(mode.size());
    const auto max=ten?65535U:255U;
    // current, changeable, default, and all-pages; actual DBD 0 and 1.
    const std::array<unsigned,4> codes{8,72,191,63};
    const std::array<unsigned,4> flags{0,8,0,8};
    for(unsigned p=0;p<codes.size();++p)
      for(const auto n:std::array<std::uint32_t,5>{0,1,size-1,size,max})
        query(r.owner,*r.back,7,discovery_cdb(ten?0x5aU:0x1aU,n,codes[p],flags[p]),
              n,mode,counts);
    select(r,ten,{},Code::good,counts);
    select(r,ten,Bytes(ten?8:4),Code::good,counts);
    select(r,ten,cache_list(ten),Code::good,counts);
    const auto at=ten?8U:4U;
    select(r,ten,changed(cache_list(ten),at+2,4),Code::parameters,counts); // WCE
    select(r,ten,changed(cache_list(ten),at,136),Code::parameters,counts); // PS
    select(r,ten,changed(cache_list(ten),at+1,19),Code::parameters,counts);
    select(r,ten,changed(cache_list(ten),ten?1U:0U,1),Code::parameters,counts); // length
  }
  // 34 directed malformed/refused commands, plus eight altered SELECT lists.
  auto bad=[&](Bytes c,Direction d,std::uint64_t n,Code code=Code::cdb) {
    reject(r,std::move(c),d,n,code,counts);
  };
  auto short_inquiry=discovery_cdb(0x12,36);short_inquiry.pop_back();
  bad({},Direction::none,0);
  bad(short_inquiry,Direction::in,36);
  bad(discovery_cdb(0x03,18),Direction::in,18,Code::opcode); // no fake REQUEST SENSE
  bad(cdb(0x42,0,24),Direction::out,24,Code::opcode); // no external trim profile
  bad(discovery_cdb(0x12,36,0,2),Direction::in,36);
  bad(discovery_cdb(0x12,36,176),Direction::in,36);
  bad(discovery_cdb(0x12,36,128,1),Direction::in,36);
  bad(discovery_cdb(0x12,36,131,1),Direction::in,36);
  bad(changed(discovery_cdb(0x12,36),5,1),Direction::in,36);
  bad(discovery_cdb(0x12,36),Direction::out,36,Code::transfer);
  bad(discovery_cdb(0x12,36),Direction::in,UINT64_MAX,Code::transfer);
  bad(changed(discovery_cdb(0x25),5,1),Direction::in,8);
  bad(changed(discovery_cdb(0x25),8,1),Direction::in,8);
  bad(discovery_cdb(0x25),Direction::in,7,Code::transfer);
  bad(changed(discovery_cdb(0x9e,32),1,0x11),Direction::in,32);
  bad(changed(discovery_cdb(0x9e,32),9,1),Direction::in,32);
  bad(changed(discovery_cdb(0x9e,32),14,1),Direction::in,32);
  bad(discovery_cdb(0x9e,32),Direction::in,31,Code::transfer);
  bad(discovery_cdb(0xa0,0),Direction::none,0);
  bad(discovery_cdb(0xa0,15),Direction::in,15);
  bad(discovery_cdb(0xa0,16,3),Direction::in,16);
  bad(changed(discovery_cdb(0xa0,16),10,1),Direction::in,16);
  bad(discovery_cdb(0x1a,24,200),Direction::in,24);
  bad(discovery_cdb(0x1a,24,9),Direction::in,24);
  bad(changed(discovery_cdb(0x1a,24,8),3,1),Direction::in,24);
  bad(discovery_cdb(0x1a,24,8,1),Direction::in,24);
  bad(discovery_cdb(0x5a,28,8,16),Direction::in,28);
  bad(changed(discovery_cdb(0x5a,28,8),6,1),Direction::in,28);
  bad(discovery_cdb(0x15,24,0,17),Direction::out,24);
  bad(discovery_cdb(0x15,24,0,0),Direction::out,24);
  bad(discovery_cdb(0x15,23,0,16),Direction::out,23,Code::parameters);
  bad(changed(discovery_cdb(0x55,28,0,16),6,1),Direction::out,28);
  bad(discovery_cdb(0x55,29,0,16),Direction::out,29,Code::parameters);
  bad(changed(discovery_cdb(0),1,1),Direction::none,0);
  require(counts.queries==84 && counts.selects==6 && counts.refused==42 && counts.ready==1,
    "preregister discovery command matrix");
  const auto stable=cold(*r.back);
  require(stable.image==prior.image && stable.sequence==prior.sequence &&
    stable.generation==prior.generation && stable.physical_end==prior.physical_end &&
    stable.objects==prior.objects,"independent cold after all discovery/selection");
  // Actual normal writes and barriers still traverse this very same owner.
  r.write(0x8a,256,pattern(512,31),true);r.verify(2,4);
  const auto flushes=r.back->ram->flushes;
  const auto sync=r.begin(0x91,0,0,Direction::none,0);
  require(r.owner.execute(sync),"discovery later actual sync");
  r.finish(sync,Code::good,0);
  require(r.back->ram->flushes==flushes+1,"discovery later real barrier");
  auto permit=r.owner.close_for_reopen();
  require(permit && r.owner.phase()==Phase::closed,"actual discovery same-backing handoff");
  auto reopened=b::Owner::reopen(std::move(*permit),8);
  require(reopened && reopened->sequence()==2,"actual discovery same-backing reopen");
  query(*reopened,*r.back,8,discovery_cdb(0x12,36),36,inquiry,counts);
  query(*reopened,*r.back,8,discovery_cdb(0x9e,32),32,cap16,counts);
  ready(*reopened,*r.back,8,counts);
  const auto final=cold(*r.back);
  require(final.healthy && final.sequence==2 && final.image==r.image,"cold after reopen");
}
void discovery_lifetime(DiscoveryCounts& counts) {
  Rig r;seed(r);const auto calls=r.back->ram->calls;
  auto k=r.next();const auto inquiry=discovery_cdb(0x12,36);
  require(r.owner.begin_discovery({8,k.serial},0,inquiry,Direction::in,36)==Start::foreign &&
    r.owner.begin_discovery(k,1,inquiry,Direction::in,36)==Start::foreign &&
    r.owner.next_serial()==k.serial,"wrong original and LUN no reservation");
  // The old entry remains deliberately unchanged, not an external dispatcher.
  require(r.owner.begin(k,inquiry,Direction::in,36)==Start::reserved,"old original entry");
  require(!r.finish(k,Code::opcode,0).allocation,"old entry unknown metadata");
  k=r.next();
  require(r.owner.begin_discovery(k,0,inquiry,Direction::in,36)==Start::reserved,"query ready");
  const auto data=pattern(512,1);
  require(r.owner.begin(r.next(),cdb(0x2a,0,1),Direction::out,512)==Start::busy,
    "ordinary busy before discovery execution");
  require(r.owner.cancel(k),"actual pre-issue discovery cancellation");
  require(!r.finish(k,Code::cancelled,0).allocation && r.back->ram->calls==calls,
    "cancelled discovery has no success receipt");
  k=r.next();
  require(r.owner.begin(k,cdb(0x2a,0,1),Direction::out,512)==Start::reserved &&
    r.owner.begin_discovery(r.next(),0,inquiry,Direction::in,36)==Start::busy,
    "discovery busy before ordinary payload");
  r.feed(k,data);require(r.owner.cancel(k),"ordinary pre-issue cancel");
  r.finish(k,Code::cancelled,0);
  k=r.next();
  require(r.owner.begin_discovery(k,0,inquiry,Direction::in,36)==Start::reserved &&
    r.owner.execute(k),"actual discovery held");
  require(r.owner.begin(r.next(),cdb(0x28,0,1),Direction::in,512)==Start::busy &&
    !r.owner.close_for_reopen(),"discovery held blocks ordinary and seal");
  const auto held=r.claim(k,Code::good,36);
  require(r.owner.begin_discovery(r.next(),0,inquiry,Direction::in,36)==Start::busy &&
    !r.owner.close_for_reopen(),"one claimed discovery only");
  const b::AllocationReceipt exact{36,36,36,0};
  require(held.allocation==exact &&
    r.owner.retire(k,Observation::matched,Code::good,36,exact)==Retirement::retired,
    "original independent discovery count");
  require(r.owner.begin_discovery(k,0,inquiry,Direction::in,36)==Start::foreign,
    "discovery original cannot replay");
  require(r.back->ram->calls==calls && cold(*r.back).image==r.image,
    "all lifetime controls no changes");
  // Actual query already executed and claimed. Missing/contradictory
  // count/residual or lost external observation cannot retire it.
  for(unsigned fault=0;fault<5;++fault) {
    Rig failed;seed(failed);const auto n=failed.back->ram->calls;
    const auto key=failed.next();
    require(failed.owner.begin_discovery(key,0,discovery_cdb(0x12,40),Direction::in,40)
      ==Start::reserved && failed.owner.execute(key),"actual query before terminal fault");
    const auto response=failed.claim(key,Code::good,36);
    require(response.allocation==b::AllocationReceipt{40,36,36,4},"true underrun");
    std::optional<b::AllocationReceipt> observed=b::AllocationReceipt{40,36,36,4};
    auto terminal=Observation::matched;std::uint32_t count=36;
    if(fault==0)observed.reset();
    else if(fault==1)observed->residual=0;
    else if(fault==2)observed->intrinsic=40;
    else if(fault==3)terminal=Observation::lost;
    else count=40;
    require(failed.owner.retire(key,terminal,Code::good,count,observed)==Retirement::fenced &&
      failed.owner.phase()==Phase::fenced && !failed.owner.close_for_reopen() &&
      failed.owner.begin_discovery(failed.next(),0,inquiry,Direction::in,36)==Start::fenced &&
      failed.back->ram->calls==n && cold(*failed.back).image==failed.image,
      "unconfirmed metadata cannot mint retirement or readiness");
    ++counts.holds;
  }
  Rig unreadable;seed(unreadable);const auto n=unreadable.back->ram->calls;
  const auto key=unreadable.next();unreadable.back->deny_reads=true;
  require(unreadable.owner.begin_discovery(key,0,discovery_cdb(0),Direction::none,0)
    ==Start::reserved && unreadable.owner.execute(key) && unreadable.back->denied_reads>0,
    "actual lower read failure in selected readiness");
  const auto rbad=unreadable.claim(key,Code::backend,0);
  require(!rbad.allocation &&
    unreadable.owner.retire(key,Observation::matched,Code::backend,0)==Retirement::fenced &&
    !unreadable.owner.close_for_reopen() && unreadable.back->ram->calls==n,
    "no fake READY or repair");
  unreadable.back->deny_reads=false;
  require(cold(*unreadable.back).image==unreadable.image,"cold unchanged after readiness refusal");
  ++counts.holds;
}
void discovery_flow() {
  DiscoveryCounts counts;discovery_commands(counts);discovery_lifetime(counts);
  require(counts.queries==86 && counts.selects==6 && counts.refused==42 &&
    counts.ready==2 && counts.holds==6,"discovery final matrix");
}
} // namespace

int main(int argc,char** argv) {
  try {
    if(argc==2 && std::string_view(argv[1])=="--discovery") {
      discovery_flow();
      std::cout<<"bounded block discovery: allocation vectors=86; immutable selects=6; refusals=42; ready=2; fences=6; same backing reopen\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--reopen") {
      reopen_flow();
      std::cout<<"bounded block reopen: whole read=16; next write=1; terminal holds=3; close/resume cuts=4; degraded strict=1; old repair=1; post-barrier=1\n";
      return 0;
    }
    if(argc!=1)return 2;
    parser();healthy_flow();failures();
    std::cout<<"bounded block v1: command/data checks; generic slabs=16; write cuts=3; sync failures=2; late fences=3\n";
    return 0;
  } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
