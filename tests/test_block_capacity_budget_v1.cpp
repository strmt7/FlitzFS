// Private bounded generic-store budget and publication evidence using the
// existing fixed block schema. No guest, SCSI session, selector, or new
// authority. Each arm owns an independent modeled backing and real writer.
#include "block_scsi_v1.hpp"
#include "native_fs_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace b=flitzfs::block_v1;
using b::Byte;
using b::Bytes;
using flitzfs::PagedObjectStoreSnapshot;
using flitzfs::PagedObjectStoreWriter;
using flitzfs::PagedStoreAppendProjection;
using flitzfs::PagedStoreBankLayout;
using flitzfs::PagedStoreCapacityError;
using flitzfs::PagedStoreInfo;
using flitzfs::StoreByteIo;
using flitzfs::StoreCompressionMode;
using flitzfs::StoreIdentity;
using flitzfs::StoreMutation;
using native_fixture::Ram;

void require(bool ok,const char* why) {
  if(!ok)throw std::runtime_error(why);
}
constexpr std::size_t slab=65536,slabs=16,total=slab*slabs;
constexpr std::uint64_t root_gap=65536,root_page=4096;
constexpr std::uint64_t cap=128ULL*1024*1024;

std::uint64_t little(std::span<const Byte> input,std::size_t offset,unsigned n) {
  require(offset<=input.size() && n<=input.size()-offset && n<=8,"root field");
  std::uint64_t value=0;
  for(unsigned i=0;i<n;++i)
    value|=std::uint64_t{std::to_integer<unsigned>(input[offset+i])}<<(8*i);
  return value;
}
struct Event {
  bool flush=false,root=false;
  std::uint64_t at=0,generation=0,checkpoint=0;
  std::size_t bytes=0,ordinal=0;
};
bool equal_shape(const Event& a,const Event& c) {
  return a.flush==c.flush && a.root==c.root && a.at==c.at &&
    a.generation==c.generation && a.checkpoint==c.checkpoint && a.bytes==c.bytes;
}
struct Trace final:StoreByteIo {
  std::shared_ptr<Ram> ram=std::make_shared<Ram>();
  std::vector<Event> events;
  std::vector<std::uint64_t> admissions;
  bool deny_admit=false;
  // Genuine stock shared-root creation zeroes the complete reserved region
  // before publishing any real root; only that exact initial sequence is
  // allowed to contain zero root-slot pages.
  std::uint64_t initial_zero_end=0;
  Trace() {ram->capacity=cap;ram->failure_unit=4096;}
  std::uint64_t extent() const override {return ram->extent();}
  flitzfs::StoreIoContract contract() const noexcept override {return ram->contract();}
  void admit_write(std::uint64_t n) override {
    admissions.push_back(n);
    if(deny_admit)throw std::runtime_error("controlled prewrite admission refusal");
    ram->admit_write(n);
  }
  void read_exact(std::uint64_t at,std::span<Byte> output) const override {
    ram->read_exact(at,output);
  }
  void write_exact(std::uint64_t at,std::span<const Byte> input) override {
    Event e{false,false,at,0,0,input.size(),ram->calls};
    if(initial_zero_end<2*root_gap) {
      require(at==initial_zero_end && input.size()==root_page &&
        std::all_of(input.begin(),input.end(),[](Byte value){return value==Byte{};}),
        "actual initial shared-root zero page");
      initial_zero_end+=root_page;
    } else if((at==0 || at==root_gap) && input.size()==root_page) {
      constexpr std::array<unsigned,8> magic{'F','L','T','X','P','G','0','1'};
      e.root=true;
      for(std::size_t i=0;i<magic.size();++i)
        require(std::to_integer<unsigned>(input[i])==magic[i],"actual root magic");
      e.generation=little(input,16,8);
      e.checkpoint=little(input,24,8);
      require(little(input,12,4)==e.generation%2 &&
        at==(e.generation%2)*root_gap,"actual root slot");
    }
    events.push_back(e);
    ram->write_exact(at,input);
  }
  void flush() override {
    require(initial_zero_end==2*root_gap,"initial shared-root region not complete");
    events.push_back({true,false,0,0,0,0,ram->calls});
    ram->flush();
  }
};
struct Mark {
  std::size_t calls,writes,flushes,events,admissions;
  std::uint64_t charged,extent;
};
Mark mark(const Trace& t) {
  return {t.ram->calls,t.ram->writes,t.ram->flushes,t.events.size(),
    t.admissions.size(),t.ram->write_bytes,t.extent()};
}
void unchanged_io(const Trace& t,const Mark& before,std::size_t admits) {
  const auto after=mark(t);
  require(after.calls==before.calls && after.writes==before.writes &&
    after.flushes==before.flushes && after.events==before.events &&
    after.admissions==before.admissions+admits && after.charged==before.charged &&
    after.extent==before.extent,"nonpublishing admission lower counters");
}
StoreIdentity identity(unsigned serial) {
  auto id=native_fixture::identity();
  id[1]=static_cast<Byte>(serial);
  return id;
}
Bytes pattern(std::size_t n,std::uint32_t seed) {
  Bytes output(n);
  for(auto& value:output) {
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    value=static_cast<Byte>(seed&255U);
  }
  return output;
}
Bytes seed_bytes() {
  return pattern(total,0x3179a5c3U);
}
Bytes changed_bytes(const Bytes& input) {
  require(input.size()==total,"independent guest extent");
  auto output=input;
  const auto first=pattern(slab,0x7d89bf31U),last=pattern(slab,0x591e31d7U);
  std::copy(first.begin(),first.end(),output.begin());
  std::fill_n(output.begin()+static_cast<std::ptrdiff_t>(7*slab),slab,Byte{});
  std::copy(last.begin(),last.end(),output.end()-static_cast<std::ptrdiff_t>(slab));
  return output;
}
Bytes slice(const Bytes& flat,std::size_t slot) {
  require(flat.size()==total && slot<slabs,"independent slab slice");
  auto start=flat.begin()+static_cast<std::ptrdiff_t>(slot*slab);
  return Bytes(start,start+static_cast<std::ptrdiff_t>(slab));
}
Bytes literal_root(std::uint64_t seq) {
  // Independent canonical root layout. No production root serializer.
  constexpr std::array<unsigned,40> fields{
    'F','L','T','Z','B','L','K','1',0,0,0,1,0,0,0,64,
    0,0,2,0,0,1,0,0,0,0,0,0,0,0,8,0,0,0,0,0,0,0,0,0};
  Bytes result(64);
  for(std::size_t i=0;i<fields.size();++i)result[i]=static_cast<Byte>(fields[i]);
  for(unsigned i=0;i<8;++i)result[47-i]=static_cast<Byte>((seq>>(i*8))&255U);
  return result;
}
StoreMutation replace(std::uint64_t id,Bytes value) {
  StoreMutation result;result.id=id;result.bytes=std::move(value);return result;
}
StoreMutation erase(std::uint64_t id) {
  StoreMutation result;result.id=id;result.erase=true;return result;
}
std::vector<StoreMutation> seed_mutations(const Bytes& flat) {
  std::vector<StoreMutation> output;
  output.push_back(replace(1,literal_root(0)));
  for(std::size_t i=0;i<slabs;++i) {
    auto part=slice(flat,i);
    require(!b::zeros(part),"fully populated raw seed");
    output.push_back(replace(2+i,std::move(part)));
  }
  return output;
}
std::vector<StoreMutation> next_mutations(const Bytes& changed) {
  // Exactly one root, two replacements and one erase. Both complete flat
  // expectations are made independently, before the writer is invoked.
  require(b::zeros(slice(changed,7)) && !b::zeros(slice(changed,0)) &&
    !b::zeros(slice(changed,15)),"canonical next input");
  return {replace(1,literal_root(1)),replace(2,slice(changed,0)),
    erase(9),replace(17,slice(changed,15))};
}
struct Cold {
  PagedStoreInfo info;
  Bytes flat;
};
Cold cold(const Trace& t,const StoreIdentity& id,std::uint64_t seq,
    const Bytes& expected,bool degraded) {
  auto image=std::make_shared<Ram>();
  image->capacity=cap;image->failure_unit=4096;
  image->live=t.ram->durable_bytes();image->stable=image->live;
  auto s=PagedObjectStoreSnapshot::open(image,{cap});
  require(s.identity()==id,"distinct cold backing identity");
  s.verify_all();
  const auto root=s.read(1,64);
  require(root==literal_root(seq) && root==b::root_bytes(seq) &&
    b::read_root(s)==seq,"cold independent root bytes");
  Bytes flat(total);
  std::uint64_t objects=1;
  for(std::size_t i=0;i<slabs;++i) {
    const auto want=slice(expected,i);
    const auto entry=s.stat(2+i);
    const auto data=s.read_if_present(2+i,slab);
    if(b::zeros(want)) {
      require(!entry && !data,"canonical absent zero");
      continue;
    }
    require(entry && data && entry->logical_bytes==slab &&
      entry->stored_payload_bytes==slab && *data==want,"independent raw ordinal");
    std::copy(data->begin(),data->end(),
      flat.begin()+static_cast<std::ptrdiff_t>(i*slab));
    ++objects;
  }
  Bytes via_block(total);
  b::checked_read(s,{0,2048},via_block);
  const auto info=s.info();
  require(flat==expected && via_block==expected &&
    info.objects==objects && info.logical_bytes==64+(objects-1)*slab &&
    info.mirrored_payloads && !info.degraded_payloads && !info.degraded_metadata &&
    info.degraded_roots==degraded && b::healthy(info)!=degraded &&
    info.physical_end<=image->extent(),"cold complete selected inventory/health");
  return {info,std::move(flat)};
}

struct Arm {
  std::shared_ptr<Trace> trace=std::make_shared<Trace>();
  StoreIdentity id;
  PagedObjectStoreWriter writer;
  Bytes old=seed_bytes(),next=changed_bytes(old);
  std::vector<StoreMutation> changes=next_mutations(next);
  PagedStoreInfo prior{};
  explicit Arm(unsigned serial):id(identity(serial)),
    writer(PagedObjectStoreWriter::create_mirrored(trace,id,{cap},
      {StoreCompressionMode::raw,1,false},PagedStoreBankLayout::shared)) {
    constexpr std::size_t init_pages=2*root_gap/root_page;
    require(trace->initial_zero_end==2*root_gap &&
      trace->events.size()>init_pages+4,"actual shared-root initialization complete");
    for(std::size_t i=0;i<init_pages;++i) {
      const auto& e=trace->events[i];
      require(!e.flush && !e.root && e.at==i*root_page &&
        e.bytes==root_page,"dedicated initial nonpublication zero page");
    }
    std::vector<std::size_t> roots;
    for(std::size_t i=init_pages;i<trace->events.size();++i)
      if(trace->events[i].root)roots.push_back(i);
    require(roots.size()==2 && roots[0]>init_pages &&
      trace->events[roots[0]-1].flush && roots[0]+1<roots[1] &&
      trace->events[roots[0]+1].flush && roots[1]+2==trace->events.size() &&
      trace->events[roots[1]+1].flush,"actual creation root/barrier sequence");
    const auto& checkpoint=trace->events[roots[0]];
    const auto& high=trace->events[roots[1]];
    require(checkpoint.at==root_gap && checkpoint.generation==1 &&
      checkpoint.checkpoint==1 && high.at==0 && high.generation==2 &&
      high.checkpoint==1,"actual initial checkpoint/high roots");
    const auto mutations=seed_mutations(old);
    prior=writer.commit(mutations);
    require(b::healthy(prior) && prior.objects==17 && prior.physical_end==trace->extent() &&
      prior.physical_end%4096==0 && trace->ram->durable_matches_live(),"healthy raw seed");
    auto s=writer.snapshot();
    require(s.identity()==id && s.info().generation==prior.generation &&
      s.isolation_unit()==4096 && b::read_root(s)==0,"exact selected floor");
    const auto observed=cold(*trace,id,0,old,false);
    require(observed.info.generation==prior.generation &&
      observed.info.physical_end==prior.physical_end,"fresh seed cold");
  }
  PagedStoreAppendProjection projection() {
    const auto before=mark(*trace);
    auto s=writer.snapshot();
    require(!s.project_append(changes,prior.physical_end,0),
      "zero visit budget must hold");
    auto p=s.project_append(changes,prior.physical_end,128);
    require(p && p->image==id && p->source_generation==prior.generation &&
      p->append_floor==prior.physical_end && p->physical_end_upper_bound>=p->append_floor &&
      p->physical_end_upper_bound<=cap && p->written_index_pages>0,"source-bound raw projection");
    unchanged_io(*trace,before,0);
    return *p;
  }
  void assert_prior(const Mark& before,std::size_t admits,const Bytes& live,const Bytes& durable) {
    unchanged_io(*trace,before,admits);
    require(trace->ram->live==live && trace->ram->durable_bytes()==durable &&
      !writer.poisoned(),"actual old bytes after prewrite refusal");
    const auto observed=cold(*trace,id,0,old,false);
    require(observed.info.generation==prior.generation &&
      observed.info.physical_end==prior.physical_end,"same old selected after refusal");
  }
};
struct Success {
  std::uint64_t charge,end,generation,checkpoint;
  std::vector<Event> events;
};
Success settled(Arm& arm,const PagedStoreAppendProjection& projection,std::uint64_t budget) {
  const auto before=mark(*arm.trace);
  const auto result=arm.writer.commit_with_write_budget(arm.changes,budget);
  const auto after=mark(*arm.trace);
  const auto info=result.storage;
  require(b::healthy(info) && info.generation==arm.prior.generation+2 &&
    info.checkpoint_generation==arm.prior.generation+1 &&
    info.physical_end==arm.trace->extent() &&
    info.physical_end<=projection.physical_end_upper_bound &&
    result.write_bytes_upper_bound==info.physical_end-arm.prior.physical_end+2*root_page &&
    result.write_bytes_upper_bound<=budget && after.charged-before.charged<=result.write_bytes_upper_bound &&
    after.admissions==before.admissions+1 &&
    arm.trace->admissions.back()==info.physical_end &&
    after.flushes==before.flushes+3 && arm.trace->ram->durable_matches_live(),
    "exact completed budgeted publication");
  std::vector<Event> events(arm.trace->events.begin()+static_cast<std::ptrdiff_t>(before.events),
    arm.trace->events.end());
  require(events.size()>5 && !events.front().flush && events.back().flush &&
    after.calls-before.calls==events.size(),"actual complete lower trace");
  std::vector<std::size_t> roots,barriers;
  for(std::size_t i=0;i<events.size();++i) {
    require(events[i].ordinal==before.calls+i,"actual contiguous lower trace");
    if(events[i].root)roots.push_back(i);
    if(events[i].flush)barriers.push_back(i);
  }
  require(roots.size()==2 && barriers.size()==3 &&
    barriers[0]<roots[0] && roots[0]+1==barriers[1] &&
    barriers[1]<roots[1] && roots[1]+1==barriers[2] &&
    barriers[2]+1==events.size(),"actual data and two isolated root barriers");
  require(events[roots[0]].generation==info.checkpoint_generation &&
    events[roots[1]].generation==info.generation &&
    events[roots[0]].checkpoint==info.checkpoint_generation &&
    events[roots[1]].checkpoint==info.checkpoint_generation &&
    events[roots[0]].at!=events[roots[1]].at,"actual root roles");
  const auto observed=cold(*arm.trace,arm.id,1,arm.next,false);
  require(observed.info.generation==info.generation &&
    observed.info.physical_end==info.physical_end && !arm.writer.poisoned(),
    "cold exact completed budgeted publication");
  return {result.write_bytes_upper_bound,info.physical_end,info.generation,
    info.checkpoint_generation,std::move(events)};
}
void equivalent(const Success& a,const Success& c) {
  require(a.charge==c.charge && a.end==c.end && a.generation==c.generation &&
    a.checkpoint==c.checkpoint && a.events.size()==c.events.size(),"fresh raw geometry");
  for(std::size_t i=0;i<a.events.size();++i)
    require(equal_shape(a.events[i],c.events[i]),"independent equivalent lower trace");
}
void budget_refusal(const Success& known) {
  Arm a(94);
  const auto p=a.projection();
  require(known.charge>0,"known actual charge");
  const auto before=mark(*a.trace);
  const auto live=a.trace->ram->live,durable=a.trace->ram->durable_bytes();
  bool refused=false;
  try {
    (void)a.writer.commit_with_write_budget(a.changes,known.charge-1);
  } catch(const PagedStoreCapacityError& error) {
    refused=!error.physical_space_exhausted() && !error.append_demand() &&
      std::string_view(error.what())=="transaction write budget";
  }
  require(refused,"true typed one-byte-less budget refusal");
  a.assert_prior(before,0,live,durable);
  // Same actual still-healthy writer and full mutation, no uncertain retry.
  equivalent(known,settled(a,p,known.charge));
}
void lower_admission_refusal(const Success& known) {
  Arm a(95);
  const auto p=a.projection();
  const auto before=mark(*a.trace);
  const auto live=a.trace->ram->live,durable=a.trace->ram->durable_bytes();
  a.trace->deny_admit=true;
  bool refused=false;
  try {
    (void)a.writer.commit_with_write_budget(a.changes,known.charge);
  } catch(const PagedStoreCapacityError& error) {
    const auto& d=error.append_demand();
    refused=!error.physical_space_exhausted() && d && d->image==a.id &&
      d->source_generation==a.prior.generation && d->append_floor==a.prior.physical_end &&
      d->required_end==known.end;
  }
  require(refused && a.trace->admissions.back()==known.end,"true typed lower admission");
  a.assert_prior(before,1,live,durable);
  a.trace->deny_admit=false;
  equivalent(known,settled(a,p,known.charge));
}
void cut(const Success& known,unsigned serial,std::size_t relative,unsigned model,bool newer,bool degraded) {
  Arm a(serial);
  const auto p=a.projection();
  require(known.end<=p.physical_end_upper_bound && relative<known.events.size(),
    "real controlled cut selector");
  const auto before=mark(*a.trace);
  const auto stable=a.trace->ram->durable_bytes();
  a.trace->ram->failure=model;
  a.trace->ram->fail_at=before.calls+relative;
  bool failed=false;
  try {
    (void)a.writer.commit_with_write_budget(a.changes,known.charge);
  } catch(const PagedStoreCapacityError&) {
    throw std::runtime_error("publication cut was a capacity refusal");
  } catch(const std::runtime_error&) {failed=true;}
  require(failed && a.writer.poisoned() && a.trace->ram->calls==before.calls+relative+1 &&
    a.trace->events.size()==before.events+relative+1 &&
    a.trace->admissions.size()==before.admissions+1 &&
    a.trace->admissions.back()==known.end,"actual attempted lower publication cut");
  for(std::size_t i=0;i<=relative;++i)
    require(equal_shape(a.trace->events[before.events+i],known.events[i]),
      "actual cut trace prefix");
  const auto observed=cold(*a.trace,a.id,newer?1U:0U,newer?a.next:a.old,degraded);
  if(newer) {
    require(observed.info.checkpoint_generation==known.checkpoint &&
      observed.info.generation==(degraded?known.checkpoint:known.generation) &&
      observed.info.physical_end==known.end,"complete new cold diagnostic");
  } else {
    require(observed.info.generation==a.prior.generation &&
      observed.info.physical_end==a.prior.physical_end &&
      a.trace->ram->durable_bytes()==stable,"complete original stable bytes");
  }
  // Writer remains poisoned. No attempt to replay, repair, resume, or report
  // this uncertain operation as successful.
}

void run() {
  Arm control(93);
  const auto p=control.projection();
  const auto upper=p.physical_end_upper_bound-control.prior.physical_end+2*root_page;
  const auto calibrated=settled(control,p,upper);
  budget_refusal(calibrated);
  lower_admission_refusal(calibrated);
  const auto last=calibrated.events.size()-1;
  require(!calibrated.events.front().flush && calibrated.events.back().flush,
    "actual first write and final root flush");
  cut(calibrated,96,0,0,false,false);
  cut(calibrated,97,last,0,true,true);
  cut(calibrated,98,last,1,true,false);
}
} // namespace

int main() {
  try {
    run();
    std::cout<<"BLOCK_B7A initial_zero_pages=192 initial_roots=12 raw_full_seed=6 projection=6 "
      "budget_refusal=1 lower_refusal=1 "
      "completed=3 publication_cuts=3 old=1 new_degraded=1 new_healthy=1 cold=14\n";
    return 0;
  } catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
  }
}
