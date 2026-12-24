#pragma once
// Original, restricted block-container/scsi command proof. No transport or host device.
#include "flitzfs/paged_store.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzfs::iscsi_write_bridge_v1 { class Bridge; }
namespace flitzfs::block_v1 {
using Byte=std::byte;
using Bytes=std::vector<Byte>;
using In=std::span<const Byte>;
using Out=std::span<Byte>;
inline constexpr std::uint32_t sector=512,slab=65536,slab_blocks=slab/sector;
inline constexpr std::uint32_t blocks=2048,slabs=blocks/slab_blocks;
inline constexpr std::uint32_t max_data=slab,max_segment=16384,max_ranges=8,max_slabs=8;
inline constexpr std::uint32_t max_unmap=8+16*max_ranges;
inline constexpr std::uint64_t root_object=1,first_slab=2;
inline constexpr std::uint64_t proof_physical_limit=128ULL*1024*1024;
static_assert(max_slabs*slab+64<=kStoreMaxTransactionBytes && max_slabs+1<=kStoreMaxObjects);
static_assert(slab<=kStoreMaxObjectBytes && slabs*slab_blocks==blocks);
static_assert(max_unmap<max_data);
inline unsigned octet(Byte v) noexcept{return std::to_integer<unsigned>(v);}
inline std::uint64_t get(In input,std::size_t offset,unsigned len) noexcept {
  std::uint64_t v=0;
  for(unsigned i=0;i<len;++i)v=(v<<8)|octet(input[offset+i]);
  return v;
}
inline void put(Out output,std::size_t offset,unsigned len,std::uint64_t v) noexcept {
  for(unsigned i=0;i<len;++i){output[offset+len-1-i]=static_cast<Byte>(v&255);v>>=8;}
}
inline bool zeros(In data) noexcept {
  return std::all_of(data.begin(),data.end(),[](Byte b){return b==Byte{};});
}
enum class Code {good,opcode,cdb,transfer,parameters,range,budget,backend,cancelled};
enum class Op {read,write,synchronize,unmap};
enum class Direction {none,in,out};
struct Range {std::uint64_t start=0,count=0;};
inline bool in_range(Range r) noexcept {
  return r.start<blocks && r.count<=blocks-r.start;
}
struct Command {
  Op op=Op::read;Range range{};bool fua=false;
  Direction direction=Direction::none;std::uint32_t transfer=0;
};
struct Parsed {Code code=Code::opcode;Command command{};};
inline Parsed parse(In cdb,Direction direction,std::uint64_t expected) noexcept {
  if(cdb.empty())return {Code::cdb,{}};
  const auto opcode=octet(cdb[0]);
  unsigned size=0;
  Command c;
  switch(opcode) {
    case 0x28:c.op=Op::read;size=10;break;
    case 0x88:c.op=Op::read;size=16;break;
    case 0x2a:c.op=Op::write;size=10;break;
    case 0x8a:c.op=Op::write;size=16;break;
    case 0x35:c.op=Op::synchronize;size=10;break;
    case 0x91:c.op=Op::synchronize;size=16;break;
    case 0x42:c.op=Op::unmap;size=10;break;
    default:return {Code::opcode,{}};
  }
  if(cdb.size()!=size || cdb[size-1]!=Byte{})return {Code::cdb,{}};
  if(c.op==Op::unmap) {
    if(!zeros(cdb.subspan(1,6)))return {Code::cdb,{}};
    const auto n=get(cdb,7,2);
    if(n>max_unmap)return {Code::budget,{}};
    if(n && (n<8 || (n-8)%16))return {Code::parameters,{}};
    c.transfer=static_cast<std::uint32_t>(n);
    c.direction=n?Direction::out:Direction::none;
  } else {
    const auto flags=octet(cdb[1]);
    // Restricted first profile: no nonzero group/control, protection, DPO,
    // READ FUA, or asynchronous/IMMED synchronize. WRITE FUA is supported.
    if((c.op==Op::write?(flags&~8U):flags) ||
       cdb[size==10?6:14]!=Byte{})return {Code::cdb,{}};
    c.fua=c.op==Op::write && (flags&8U)!=0;
    c.range.start=get(cdb,2,size==10?4:8);
    c.range.count=get(cdb,size==10?7:10,size==10?2:4);
    if(!in_range(c.range))return {Code::range,{}};
    if(c.op==Op::synchronize) {
      // Count zero means from start through end. A stronger full-device
      // barrier satisfies this valid requested interval.
      if(!c.range.count)c.range.count=blocks-c.range.start;
    } else {
      if(c.range.count>max_data/sector)return {Code::budget,{}};
      c.transfer=static_cast<std::uint32_t>(c.range.count*sector);
      c.direction=c.transfer?(c.op==Op::read?Direction::in:Direction::out):Direction::none;
    }
  }
  if(c.direction!=direction || expected!=c.transfer)return {Code::transfer,{}};
  return {Code::good,c};
}

// Explicit local discovery cohort only. No target/node identity, nexus, host
// or standards-conformance claim. The ordinary data parser above is unchanged.
enum class Discovery {inquiry,pages,limits,capacity10,capacity16,luns,well_known,
  cache6,cache10,select6,select10,ready};
struct DiscoveryPlan {
  Discovery kind=Discovery::ready;Direction direction=Direction::none;
  std::uint32_t allocation=0,intrinsic=0;
};
struct DiscoveryParsed {Code code=Code::opcode;DiscoveryPlan plan{};};
inline constexpr std::uint32_t discovery_cap=64;
struct AllocationReceipt {
  std::uint32_t allocation=0,intrinsic=0,transferred=0,residual=0;
  friend bool operator==(const AllocationReceipt&,const AllocationReceipt&)=default;
};
inline DiscoveryParsed parse_discovery(In cdb,Direction dir,std::uint64_t expected) noexcept {
  if(cdb.empty())return {Code::cdb,{}};
  const auto op=octet(cdb[0]);
  unsigned size=0;
  switch(op) {
    case 0x00:case 0x12:case 0x1a:case 0x15:size=6;break;
    case 0x25:case 0x5a:case 0x55:size=10;break;
    case 0xa0:size=12;break;
    case 0x9e:size=16;break;
    default:return {Code::opcode,{}};
  }
  if(cdb.size()!=size || cdb[size-1]!=Byte{})return {Code::cdb,{}};
  DiscoveryPlan p;
  if(op==0x00) {
    if(!zeros(cdb.subspan(1,4)))return {Code::cdb,{}};
    p.kind=Discovery::ready;
  } else if(op==0x12) {
    if(octet(cdb[1])&~1U)return {Code::cdb,{}};
    const auto page=octet(cdb[2]);
    if(cdb[1]==Byte{}) {
      if(page)return {Code::cdb,{}};
      p.kind=Discovery::inquiry;p.intrinsic=36;
    } else if(page==0) {p.kind=Discovery::pages;p.intrinsic=6;}
    else if(page==0xb0) {p.kind=Discovery::limits;p.intrinsic=64;}
    else return {Code::cdb,{}};
    p.allocation=static_cast<std::uint32_t>(get(cdb,3,2));
    p.direction=p.allocation?Direction::in:Direction::none;
  } else if(op==0x25) {
    if(!zeros(cdb.subspan(1,8)))return {Code::cdb,{}};
    p={Discovery::capacity10,Direction::in,8,8};
  } else if(op==0x9e) {
    if(cdb[1]!=Byte{0x10} || !zeros(cdb.subspan(2,8)) || cdb[14]!=Byte{})
      return {Code::cdb,{}};
    p.kind=Discovery::capacity16;p.intrinsic=32;
    p.allocation=static_cast<std::uint32_t>(get(cdb,10,4));
    p.direction=p.allocation?Direction::in:Direction::none;
  } else if(op==0xa0) {
    if(cdb[1]!=Byte{} || !zeros(cdb.subspan(3,3)) || cdb[10]!=Byte{})
      return {Code::cdb,{}};
    const auto report=octet(cdb[2]);
    if(report>2)return {Code::cdb,{}};
    p.kind=report==1?Discovery::well_known:Discovery::luns;p.intrinsic=report==1?8U:16U;
    p.allocation=static_cast<std::uint32_t>(get(cdb,6,4));
    if(p.allocation<16)return {Code::cdb,{}};
    p.direction=Direction::in;
  } else if(op==0x1a || op==0x5a) {
    // Only the unsaveable caching page (or all pages in this narrow cohort).
    // No long-LBA descriptor, subpage, DPOFUA, saved settings or other pages.
    const bool ten=op==0x5a;
    const auto page=octet(cdb[2])&63U;
    if((octet(cdb[1])&~8U) || (page!=8 && page!=63) ||
       (octet(cdb[2])>>6)==3 || cdb[3]!=Byte{} ||
       (ten && !zeros(cdb.subspan(4,3))))return {Code::cdb,{}};
    p.kind=ten?Discovery::cache10:Discovery::cache6;p.intrinsic=ten?28U:24U;
    p.allocation=static_cast<std::uint32_t>(get(cdb,ten?7U:4U,ten?2U:1U));
    p.direction=p.allocation?Direction::in:Direction::none;
  } else {
    const bool ten=op==0x55;
    // PF=1, SP=0. Only zero, empty header, or exact unchanged cache page.
    if(cdb[1]!=Byte{0x10} || !zeros(cdb.subspan(2,ten?5U:2U)))return {Code::cdb,{}};
    p.kind=ten?Discovery::select10:Discovery::select6;
    const auto n=get(cdb,ten?7U:4U,ten?2U:1U);
    const auto header=ten?8U:4U;
    if(n!=0 && n!=header && n!=header+20)return {Code::parameters,{}};
    p.allocation=static_cast<std::uint32_t>(n);
    p.direction=n?Direction::out:Direction::none;
  }
  if(dir!=p.direction || expected!=p.allocation)return {Code::transfer,{}};
  return {Code::good,p};
}
inline bool is_query(Discovery k) noexcept {
  return k!=Discovery::ready && k!=Discovery::select6 && k!=Discovery::select10;
}
inline bool unchanged_cache(DiscoveryPlan p,In bytes) noexcept {
  if(p.kind!=Discovery::select6 && p.kind!=Discovery::select10)return false;
  if(bytes.size()!=p.allocation)return false;
  const auto header=p.kind==Discovery::select10?8U:4U;
  if(bytes.empty())return true;
  if(bytes.size()!=header && bytes.size()!=header+20)return false;
  if(!zeros(bytes.first(header)))return false;
  if(bytes.size()==header)return true;
  return bytes[header]==Byte{8} && bytes[header+1]==Byte{18} &&
    zeros(bytes.subspan(header+2));
}
// Fixed bounded logical reply. Allocation can be UINT32_MAX but cannot
// cause an allocation or a write past this fixed output. All intrinsic
// lengths are encoded before truncation, including the zero-allocation case.
inline std::array<Byte,discovery_cap> discovery_bytes(Discovery kind) noexcept {
  std::array<Byte,discovery_cap> data{};
  switch(kind) {
    case Discovery::inquiry: {
      data[3]=Byte{2};data[4]=Byte{31};
      // Explicitly synthetic local fixture text. No assigned vendor ID,
      // product version, compliance level, serial, name or globally unique ID.
      constexpr char label[]="        PRIVATE TEST LUN    ";
      static_assert(sizeof(label)==29);
      for(std::size_t i=0;i<28;++i)data[8+i]=static_cast<Byte>(label[i]);
      break;
    }
    case Discovery::pages:
      data[3]=Byte{2};data[4]=Byte{};data[5]=Byte{0xb0};break;
    case Discovery::limits:
      data[1]=Byte{0xb0};data[3]=Byte{60};put(data,8,4,max_data/sector);break;
    case Discovery::capacity10:
      put(data,0,4,blocks-1);put(data,4,4,sector);break;
    case Discovery::capacity16:
      put(data,0,8,blocks-1);put(data,8,4,sector);break; // no LBPME/LBPRZ
    case Discovery::luns:
      data[3]=Byte{8};break; // one enrolled logical unit, LUN 0
    case Discovery::well_known:break;
    case Discovery::cache6:
      data[0]=Byte{23};data[4]=Byte{8};data[5]=Byte{18};break;
    case Discovery::cache10:
      data[1]=Byte{26};data[8]=Byte{8};data[9]=Byte{18};break;
    default:break;
  }
  return data;
}

struct Unmap {
  Code code=Code::parameters;std::array<Range,max_ranges> ranges{};
  std::uint32_t count=0;
};
inline Unmap unmap_ranges(In p) noexcept {
  if(p.empty())return {Code::good,{},0};
  if(p.size()<8 || p.size()>max_unmap || (p.size()-8)%16 ||
     get(p,0,2)!=p.size()-2 || get(p,2,2)!=p.size()-8 ||
     !zeros(p.subspan(4,4)))return {};
  Unmap u{Code::good,{},static_cast<std::uint32_t>((p.size()-8)/16)};
  std::uint64_t total=0;std::array<bool,slabs> touched{};unsigned distinct=0;
  for(unsigned i=0;i<u.count;++i) {
    const auto at=8+16*i;
    if(!zeros(p.subspan(at+12,4)))return {};
    const Range r{get(p,at,8),get(p,at+8,4)};
    if(!in_range(r))return {Code::range,{},0};
    if(r.count>max_slabs*slab_blocks-total)return {Code::budget,{},0};
    total+=r.count;u.ranges[i]=r;
    if(r.count)for(auto s=r.start/slab_blocks;s<=(r.start+r.count-1)/slab_blocks;++s)
      if(!touched[s]){touched[s]=true;++distinct;}
    if(distinct>max_slabs)return {Code::budget,{},0};
  }
  return u;
}

// Independent new logical container. The generic paged-store envelope is
// unchanged. This object is never a native file-filesystem root.
// Header: eight-byte magic, version, header size, sector/slab size, block
// count, schema flags (zero), sequence, then sixteen reserved zero bytes.
inline constexpr std::array<Byte,8> magic{Byte{'F'},Byte{'L'},Byte{'T'},Byte{'Z'},
    Byte{'B'},Byte{'L'},Byte{'K'},Byte{'1'}};
inline Bytes root_bytes(std::uint64_t sequence) {
  Bytes b(64);
  std::copy(magic.begin(),magic.end(),b.begin());
  put(b,8,4,1);put(b,12,4,b.size());put(b,16,4,sector);put(b,20,4,slab);
  put(b,24,8,blocks);put(b,40,8,sequence);
  return b;
}
inline std::uint64_t root_sequence(In b) {
  if(b.size()!=64 || !std::equal(magic.begin(),magic.end(),b.begin()) || get(b,8,4)!=1 ||
     get(b,12,4)!=64 || get(b,16,4)!=sector || get(b,20,4)!=slab ||
     get(b,24,8)!=blocks || !zeros(b.subspan(32,8)) || !zeros(b.subspan(48,16)))
    throw std::runtime_error("block root");
  return get(b,40,8);
}
inline bool healthy(const PagedStoreInfo& info) noexcept {
  return info.generation!=0 && info.checkpoint_generation!=0 &&
    info.checkpoint_generation<std::numeric_limits<std::uint64_t>::max() &&
    info.generation==info.checkpoint_generation+1 &&
    info.mirrored_payloads && !info.degraded_roots &&
    !info.degraded_metadata && !info.degraded_payloads;
}
inline StoreMutation replace(std::uint64_t id,Bytes bytes) {
  StoreMutation m;m.id=id;m.bytes=std::move(bytes);return m;
}
inline StoreMutation erase(std::uint64_t id) {
  StoreMutation m;m.id=id;m.erase=true;return m;
}
inline Bytes load_slab(const PagedObjectStoreSnapshot& s,unsigned slot) {
  if(slot>=slabs)throw std::runtime_error("block slot");
  auto value=s.read_if_present(first_slab+slot,slab);
  if(!value)return Bytes(slab);
  if(value->size()!=slab || zeros(*value))throw std::runtime_error("block slab");
  return std::move(*value);
}
inline std::uint64_t read_root(const PagedObjectStoreSnapshot& s) {
  return root_sequence(s.read(root_object,64));
}
inline void checked_read(const PagedObjectStoreSnapshot& s,Range range,Out out) {
  if(!in_range(range) || range.count*sector!=out.size())
    throw std::runtime_error("block read range");
  auto pos=range.start*sector;
  std::size_t done=0;
  while(done<out.size()) {
    const auto offset=static_cast<std::size_t>(pos%slab);
    const auto n=(std::min)(out.size()-done,slab-offset);
    auto value=load_slab(s,static_cast<unsigned>(pos/slab));
    std::copy_n(value.begin()+static_cast<std::ptrdiff_t>(offset),n,
                out.begin()+static_cast<std::ptrdiff_t>(done));
    pos+=n;done+=n;
  }
}

class Owner;
class Disk;
struct SnapshotStamp {
  StoreIdentity identity{};
  std::uint64_t generation=0,checkpoint=0,physical_end=0,extent=0,sequence=0,objects=0;
  friend bool operator==(const SnapshotStamp&,const SnapshotStamp&)=default;
};
struct SnapshotShape {
  SnapshotStamp stamp{};
  Bytes flat;
  friend bool operator==(const SnapshotShape&,const SnapshotShape&)=default;
};
// A single-use private same-backing handoff, not a persisted OS task or
// permission to recover an uncertain operation. The small proof retains
// the whole original 1 MiB logical image before the close barrier.
class ReopenPermit final {
 public:
  ReopenPermit(ReopenPermit&&)=default;
  ReopenPermit& operator=(ReopenPermit&&)=delete;
  ReopenPermit(const ReopenPermit&)=delete;
  ReopenPermit& operator=(const ReopenPermit&)=delete;
  SnapshotStamp stamp() const noexcept{return shape_.stamp;}
  std::uint64_t source_epoch() const noexcept{return old_epoch_;}
 private:
  friend class Owner;
  friend class Disk;
  ReopenPermit(std::shared_ptr<StoreByteIo> backing,SnapshotShape shape,std::uint64_t epoch):
    backing_(std::move(backing)),shape_(std::move(shape)),old_epoch_(epoch) {}
  std::shared_ptr<StoreByteIo> backing_;
  SnapshotShape shape_;
  std::uint64_t old_epoch_=0;
};

class Disk {
  friend class Owner;
 public:
  ~Disk()=default;
 private:
  // The caller supplies one separately enrolled empty backing. Exclusive
  // ownership, physical reservation and its durable-flush contract are
  // external prerequisites; this fixture uses true stock modeled StoreByteIo.
  explicit Disk(std::shared_ptr<StoreByteIo> backing,StoreIdentity identity):
    backing_(enroll(std::move(backing),identity)),identity_(identity),
    writer_(PagedObjectStoreWriter::create_mirrored(backing_,identity_,
      {proof_physical_limit},{StoreCompressionMode::automatic,6,false},
      PagedStoreBankLayout::shared)) {
    const auto m=replace(root_object,root_bytes(0));
    if(!healthy(writer_.commit(std::span(&m,1))))throw std::runtime_error("block format");
  }
  explicit Disk(ReopenPermit permit):
    backing_(std::move(permit.backing_)),identity_(permit.shape_.stamp.identity),
    writer_(resume_admitted(backing_,permit.shape_)),sequence_(permit.shape_.stamp.sequence) {}
  Disk(const Disk&)=delete;Disk& operator=(const Disk&)=delete;
  std::uint64_t sequence() const noexcept{return sequence_;}
  void read(Range r,Out to) {
    auto s=writer_.snapshot();
    if(read_root(s)!=sequence_)throw std::runtime_error("block generation");
    checked_read(s,r,to);
    if(!healthy(s.info()))throw std::runtime_error("block read health");
  }
  void write(Range r,In input) {
    if(!in_range(r) || r.count>max_data/sector || r.count*sector!=input.size())
      throw std::runtime_error("block write range");
    if(input.empty())return;
    ChangeSet changes;
    auto s=writer_.snapshot();
    prepare(s,changes,r,input);
    publish(s,changes);
  }
  void unmap(const Unmap& ranges) {
    if(ranges.code!=Code::good || ranges.count>max_ranges)
      throw std::runtime_error("block unmap plan");
    ChangeSet changes;
    auto s=writer_.snapshot();
    for(unsigned i=0;i<ranges.count;++i) {
      if(!in_range(ranges.ranges[i]))throw std::runtime_error("block unmap range");
      prepare(s,changes,ranges.ranges[i],{});
    }
    publish(s,changes);
  }
  void discovery_ready() {
    // This selected, already-owned backing must still be healthy and
    // canonical. Join the held writer view to a fresh actual root selection
    // and full decoded shape from the same retained backing. No repair,
    // publish, or lower flush on a discovery query.
    const auto held=inspect(writer_.snapshot(),backing_,identity_);
    const auto observed=PagedObjectStoreSnapshot::open(backing_,{proof_physical_limit});
    if(held.stamp.sequence!=sequence_ || inspect(observed,backing_,identity_)!=held)
      throw std::runtime_error("block discovery readiness");
  }
  void synchronize() {
    // Genuine lower barrier and root/contract verification, even with no
    // writes newly pending. A thrown barrier is not successful delivery.
    if(!healthy(writer_.flush_checkpoint()))throw std::runtime_error("block sync");
    auto s=writer_.snapshot();
    if(read_root(s)!=sequence_ || !healthy(s.info()))throw std::runtime_error("block sync root");
  }
 private:
  static std::shared_ptr<StoreByteIo> enroll(std::shared_ptr<StoreByteIo> backing,
      const StoreIdentity& identity) {
    if(!backing || backing.use_count()==0 || backing->extent()!=0 || zeros(identity))
      throw std::runtime_error("block backing/identity");
    return backing;
  }
  // Inspect exactly the snapshot selected from our same retained backing.
  // Caller-visible scalar stamp data cannot construct a ReopenPermit.
  static SnapshotShape inspect(const PagedObjectStoreSnapshot& s,
      const std::shared_ptr<StoreByteIo>& backing,const StoreIdentity& identity) {
    if(!backing || backing.use_count()==0 || s.identity()!=identity || zeros(identity))
      throw std::runtime_error("block snapshot identity");
    s.verify_all();
    const auto seq=read_root(s);
    SnapshotShape shape;
    shape.flat.resize(blocks*sector);
    std::uint64_t objects=1;
    for(unsigned i=0;i<slabs;++i) {
      const auto role=first_slab+i;
      const auto stat=s.stat(role);
      auto data=s.read_if_present(role,slab);
      if(stat.has_value()!=data.has_value())throw std::runtime_error("block slab presence");
      if(data) {
        if(stat->logical_bytes!=slab || data->size()!=slab || zeros(*data))
          throw std::runtime_error("block slab canonical");
        const auto offset=static_cast<std::ptrdiff_t>(i)*slab;
        std::copy(data->begin(),data->end(),shape.flat.begin()+offset);
        ++objects;
      }
    }
    const auto info=s.info();
    const auto extent=backing->extent();
    if(!healthy(info) || info.objects!=objects || info.physical_end>extent)
      throw std::runtime_error("block snapshot health");
    shape.stamp={identity,info.generation,info.checkpoint_generation,
                 info.physical_end,extent,seq,objects};
    return shape;
  }
  static PagedObjectStoreWriter resume_admitted(const std::shared_ptr<StoreByteIo>& backing,
      const SnapshotShape& expected) {
    if(!backing || backing.use_count()==0 || expected.flat.size()!=blocks*sector)
      throw std::runtime_error("block reopen authority");
    auto prior=PagedObjectStoreSnapshot::open(backing,{proof_physical_limit});
    if(inspect(prior,backing,expected.stamp.identity)!=expected)
      throw std::runtime_error("block reopen prior");
    // Use the real same-object exclusive writer gate. Unlike ordinary
    // resume(), this opt-in must never republish degraded roots.
    auto writer=PagedObjectStoreWriter::resume_healthy(backing,expected.stamp.identity,
      expected.stamp.generation,{proof_physical_limit},{StoreCompressionMode::automatic,6,false});
    if(inspect(writer.snapshot(),backing,expected.stamp.identity)!=expected)
      throw std::runtime_error("block reopen authenticated result");
    return writer;
  }
  ReopenPermit seal(std::uint64_t epoch) {
    auto before=inspect(writer_.snapshot(),backing_,identity_);
    if(before.stamp.sequence!=sequence_)throw std::runtime_error("block seal prior");
    synchronize();
    if(inspect(writer_.snapshot(),backing_,identity_)!=before)
      throw std::runtime_error("block seal barrier");
    return ReopenPermit(backing_,std::move(before),epoch);
  }
  using ChangeSet=std::array<std::optional<Bytes>,slabs>;
  static void prepare(const PagedObjectStoreSnapshot& s,ChangeSet& set,Range range,In bytes) {
    auto pos=range.start*sector,left=range.count*sector;
    std::size_t used=0;unsigned touched=0;
    for(const auto& v:set)touched+=v.has_value()?1U:0U;
    while(left) {
      const auto slot=static_cast<unsigned>(pos/slab);
      const auto at=static_cast<std::size_t>(pos%slab);
      const auto n=static_cast<std::size_t>((std::min)(left,std::uint64_t(slab-at)));
      if(!set[slot]) {
        if(++touched>max_slabs)throw std::runtime_error("block mutation budget");
        set[slot]=load_slab(s,slot);
      }
      auto start=set[slot]->begin()+static_cast<std::ptrdiff_t>(at);
      if(bytes.empty())std::fill_n(start,n,Byte{});
      else std::copy_n(bytes.begin()+static_cast<std::ptrdiff_t>(used),n,start);
      pos+=n;left-=n;used+=n;
    }
  }
  void publish(const PagedObjectStoreSnapshot& prior,ChangeSet& set) {
    if(read_root(prior)!=sequence_ || !healthy(prior.info()))throw std::runtime_error("block prior");
    std::vector<StoreMutation> m;m.reserve(max_slabs+1);
    for(unsigned i=0;i<slabs;++i)if(set[i]) {
      if(zeros(*set[i])) {
        if(prior.stat(first_slab+i))m.push_back(erase(first_slab+i));
      } else m.push_back(replace(first_slab+i,std::move(*set[i])));
    }
    if(m.empty())return;
    if(m.size()>max_slabs || sequence_==std::numeric_limits<std::uint64_t>::max())
      throw std::runtime_error("block sequence/budget");
    const auto next=sequence_+1;
    m.push_back(replace(root_object,root_bytes(next)));
    const auto committed=writer_.commit(m); // one actual atomic generic checkpoint
    if(!healthy(committed))throw std::runtime_error("block commit health");
    auto after=writer_.snapshot();
    if(read_root(after)!=next || !healthy(after.info()))throw std::runtime_error("block commit root");
    sequence_=next;
  }
  std::shared_ptr<StoreByteIo> backing_;
  StoreIdentity identity_{};
  PagedObjectStoreWriter writer_;
  std::uint64_t sequence_=0;
};

struct Key {
  std::uint64_t epoch=0,serial=0;
  friend bool operator==(const Key&,const Key&)=default;
};
enum class Phase {idle,collecting,ready,held,claimed,fenced,closed};
enum class Start {reserved,busy,foreign,fenced};
struct Reply {
  Key key{};Code code=Code::backend;std::uint32_t transferred=0;
  std::uint64_t sequence=0;
  std::array<Byte,max_data> read_data{};
  std::optional<AllocationReceipt> allocation;
};
enum class Observation {matched,lost,contradictory};
enum class Retirement {retired,foreign,fenced};

// Restricted one-LUN, depth-one, serialized local owner. This is not a
// socket/task authenticator or a full SCSI status encoder. The issuer must
// independently bind original task, epoch, transport coverage and terminal.
class Owner final {
 public:
  Owner(std::shared_ptr<StoreByteIo> backing,StoreIdentity identity,std::uint64_t epoch):
    disk_(new Disk(check_epoch(std::move(backing),epoch),identity)),epoch_(epoch) {}
  Owner(const Owner&)=delete;Owner& operator=(const Owner&)=delete;
  Phase phase() const noexcept{return phase_;}
  std::uint64_t sequence() const noexcept{return disk_?disk_->sequence():closed_sequence_;}
  // A normal idle local retirement only. Unconfirmed tasks cannot mint an
  // ordinary reopen capability even if their independent cold image is new.
  std::optional<ReopenPermit> close_for_reopen() noexcept {
    if(phase_!=Phase::idle || !disk_)return std::nullopt;
    try {
      auto permit=disk_->seal(epoch_);
      closed_sequence_=disk_->sequence();disk_.reset();phase_=Phase::closed;
      return std::optional<ReopenPermit>(std::move(permit));
    } catch(...) {
      phase_=Phase::fenced;return std::nullopt;
    }
  }
  // Consumes the actual privately issued backing/stamp. No replacement
  // backing argument and no replay after failed admission. Fresh epoch
  // ordering is this local proof's contract, not an OS login guarantee.
  static std::unique_ptr<Owner> reopen(ReopenPermit permit,std::uint64_t fresh_epoch) noexcept {
    if(!eligible_reopen(permit,fresh_epoch))return {};
    try{return std::unique_ptr<Owner>(new Owner(std::move(permit),fresh_epoch));}
    catch(...){return {};}
  }
  std::uint64_t next_serial() const noexcept{return next_;}
  Start begin(Key key,In cdb,Direction dir,std::uint64_t expected) noexcept {
    const auto admitted=reserve(key);
    if(admitted!=Start::reserved)return admitted;
    const auto p=parse(cdb,dir,expected);
    if(p.code!=Code::good){complete(p.code,0);return Start::reserved;}
    command_=p.command;
    phase_=command_.direction==Direction::out?Phase::collecting:Phase::ready;
    return Start::reserved;
  }
  // An explicit opt-in private discovery request, not a second owner or
  // public dispatcher. Only this method admits the fixture metadata CDBs.
  Start begin_discovery(Key key,std::uint64_t lun,In cdb,Direction dir,
                        std::uint64_t expected) noexcept {
    if(phase_==Phase::fenced || phase_==Phase::closed)return Start::fenced;
    if(lun!=0)return Start::foreign;
    const auto admitted=reserve(key);
    if(admitted!=Start::reserved)return admitted;
    const auto p=parse_discovery(cdb,dir,expected);
    if(p.code!=Code::good){complete(p.code,0);return Start::reserved;}
    discovery_=p.plan;
    command_.direction=p.plan.direction;
    command_.transfer=p.plan.direction==Direction::out?p.plan.allocation:0;
    phase_=p.plan.direction==Direction::out?Phase::collecting:Phase::ready;
    return Start::reserved;
  }
  // final_payload is a trusted whole-task coverage marker, NOT a direct
  // iSCSI Data-Out F bit. Each segment must join the exact original key,
  // offset and ordinal, with no gaps, overlap, overruns or early terminator.
  bool feed(Key key,std::uint32_t ordinal,std::uint32_t offset,In data,bool final_payload) noexcept {
    if(key!=key_ || phase_!=Phase::collecting)return false;
    const auto left=command_.transfer-received_;
    if(ordinal!=ordinal_ || offset!=received_ || data.empty() ||
       data.size()>max_segment || data.size()>left || final_payload!=(data.size()==left)) {
      complete(Code::transfer,0);return false;
    }
    std::copy(data.begin(),data.end(),input_.begin()+received_);
    received_+=static_cast<std::uint32_t>(data.size());++ordinal_;
    if(final_payload)phase_=Phase::ready;
    return true;
  }
  bool execute(Key key) noexcept {
    if(key!=key_ || phase_!=Phase::ready)return false;
    try {
      if(discovery_) {
        const auto p=*discovery_;
        if(p.kind==Discovery::select6 || p.kind==Discovery::select10) {
          if(!unchanged_cache(p,std::span(input_).first(p.allocation))){
            complete(Code::parameters,0);return true;
          }
        }
        disk_->discovery_ready();
        if(is_query(p.kind)) {
          const auto intrinsic=discovery_bytes(p.kind);
          const auto n=(std::min)(p.intrinsic,p.allocation);
          std::copy_n(intrinsic.begin(),n,reply_.read_data.begin());
          reply_.allocation=AllocationReceipt{p.allocation,p.intrinsic,n,p.allocation-n};
          complete(Code::good,n);
        } else complete(Code::good,p.allocation);
        return true;
      }
      const auto& c=command_;
      if(c.op==Op::read)disk_->read(c.range,std::span(reply_.read_data).first(c.transfer));
      else if(c.op==Op::write)disk_->write(c.range,std::span(input_).first(c.transfer));
      else if(c.op==Op::synchronize)disk_->synchronize();
      else {
        const auto u=unmap_ranges(std::span(input_).first(c.transfer));
        if(u.code!=Code::good){complete(u.code,0);return true;}
        disk_->unmap(u);
      }
      // Both FUA and ordinary (WCE=0) writes reach this only after the actual
      // committed root/checkpoint verification. Neither uses a volatile ACK.
      complete(Code::good,c.transfer);
    } catch(...) {
      // May already have published a root. Do not retry, roll back, or
      // pretend a stable old sequence is the actual durable outcome.
      reply_.read_data.fill(Byte{});reply_.allocation.reset();
      backend_uncertain_=true;complete(Code::backend,0);
    }
    return true;
  }
  bool cancel(Key key) noexcept {
    if(key!=key_)return false;
    if(phase_==Phase::collecting || phase_==Phase::ready) {
      complete(Code::cancelled,0);return true;
    }
    if(phase_==Phase::held || phase_==Phase::claimed) {
      // No after-commit cancellation can undo a prior real operation.
      phase_=Phase::fenced;return false;
    }
    return false;
  }
  std::optional<Reply> claim(Key key) noexcept {
    if(key!=key_ || phase_!=Phase::held)return std::nullopt;
    phase_=Phase::claimed;return reply_;
  }
  // This is a local diagnostic copy, not a second completion or a claim
  // that an external recipient observed anything.
  std::optional<Reply> retained_on_fence(Key key) const noexcept {
    if(key!=key_ || phase_!=Phase::fenced)return std::nullopt;
    return reply_;
  }
  Retirement retire(Key key,Observation observation,Code code,std::uint32_t n,
                    std::optional<AllocationReceipt> allocation={}) noexcept {
    if(key!=key_ || phase_!=Phase::claimed)return Retirement::foreign;
    if(observation!=Observation::matched || code!=reply_.code ||
       n!=reply_.transferred || allocation!=reply_.allocation || backend_uncertain_) {
      phase_=Phase::fenced;return Retirement::fenced;
    }
    key_={};phase_=Phase::idle;return Retirement::retired;
  }
 private:
  friend class flitzfs::iscsi_write_bridge_v1::Bridge;
  static bool eligible_reopen(const ReopenPermit& permit,std::uint64_t fresh_epoch) noexcept {
    return permit.backing_ && permit.backing_.use_count()!=0 && fresh_epoch>permit.old_epoch_;
  }
  // The trusted enclosing local bridge owns this exact nonmovable Owner
  // by value. Direct prvalue construction preserves the one real writer.
  static Owner take_reopen_value(ReopenPermit permit,std::uint64_t fresh_epoch) {
    if(!eligible_reopen(permit,fresh_epoch))throw std::runtime_error("block reopen epoch/permit");
    return Owner(std::move(permit),fresh_epoch);
  }
  explicit Owner(ReopenPermit permit,std::uint64_t epoch):
    disk_(new Disk(std::move(permit))),epoch_(epoch) {}
  static std::shared_ptr<StoreByteIo> check_epoch(std::shared_ptr<StoreByteIo> backing,
      std::uint64_t epoch) {
    if(!epoch)throw std::runtime_error("block epoch");
    return backing;
  }
  Start reserve(Key key) noexcept {
    if(phase_==Phase::fenced || phase_==Phase::closed)return Start::fenced;
    if(key.epoch!=epoch_ || !key.serial || key.serial!=next_)return Start::foreign;
    if(phase_!=Phase::idle)return Start::busy;
    if(next_==std::numeric_limits<std::uint64_t>::max()){
      phase_=Phase::fenced;return Start::fenced;
    }
    ++next_;key_=key;received_=0;ordinal_=0;reply_=Reply{};
    discovery_.reset();command_=Command{};
    return Start::reserved;
  }
  void complete(Code code,std::uint32_t n) noexcept {
    reply_.key=key_;reply_.code=code;reply_.transferred=n;
    // For backend uncertainty this is only the last confirmed local sequence,
    // explicitly not an authoritative claim about the persisted image.
    reply_.sequence=sequence();phase_=Phase::held;
  }
  std::unique_ptr<Disk> disk_;const std::uint64_t epoch_;std::uint64_t closed_sequence_=0;
  std::uint64_t next_=1;Key key_{};Phase phase_=Phase::idle;
  Command command_{};std::optional<DiscoveryPlan> discovery_;
  std::uint32_t received_=0,ordinal_=0;bool backend_uncertain_=false;
  std::array<Byte,max_data> input_{};Reply reply_{};
};
} // namespace flitzfs::block_v1
