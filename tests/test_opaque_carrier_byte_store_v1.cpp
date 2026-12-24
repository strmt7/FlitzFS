// Private bounded opaque fixed byte-store conformance; not VHDX, SCSI,
// a filesystem mount, a driver, a physical storage test or activation API.
#include "flitzfs/paged_store.hpp"
#include "native_fs_fixture.hpp"
#include "paged_physical_inspection.hpp"
#include "record_digest.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace flitzfs;
namespace {
using Bytes=native_fixture::Bytes;
using native_fixture::Ram;
using Byte=std::byte;
using Digest=detail::Digest;
constexpr std::size_t slab=65536,slots=16,total=slab*slots,sector_alignment=512;
constexpr std::uint64_t cap=32ULL*1024*1024,budget=1024ULL*1024,root_charge=2*4096;
constexpr PagedStoreLimits limits{cap};
constexpr StoreCompressionOptions codec{StoreCompressionMode::raw,1,false,false};
constexpr std::uint64_t max_seq=(std::numeric_limits<std::uint64_t>::max)();
void must(bool ok,const char* why) {if(!ok)throw std::logic_error(why);}
bool zero(std::span<const Byte> b) {
  return std::all_of(b.begin(),b.end(),[](Byte x){return x==Byte{};});
}
std::uint64_t le(std::span<const Byte> b,std::size_t at,unsigned n) {
  must(n && n<=8 && at<=b.size() && n<=b.size()-at,"field extent");
  std::uint64_t value=0;
  for(unsigned i=0;i<n;++i)value|=std::uint64_t(std::to_integer<unsigned>(b[at+i]))<<(8*i);
  return value;
}
void put(Bytes& b,std::size_t at,unsigned n,std::uint64_t value) {
  must(n && n<=8 && at<=b.size() && n<=b.size()-at,"field encode");
  for(unsigned i=0;i<n;++i)b[at+i]=static_cast<Byte>((value>>(8*i))&255U);
}
Bytes root_bytes(std::uint64_t seq) {
  Bytes b(64);
  constexpr std::string_view magic="FLTZCAR1";
  for(std::size_t i=0;i<magic.size();++i)b[i]=static_cast<Byte>(magic[i]);
  put(b,8,4,1);put(b,12,4,64);put(b,16,8,total);put(b,24,4,slab);
  put(b,28,4,sector_alignment);put(b,32,8,seq);return b;
}
StoreIdentity identity() {
  auto x=native_fixture::identity();x[1]=Byte{0xca};x[2]=Byte{0x71};return x;
}
bool healthy(const PagedStoreInfo& s) {
  return s.mirrored_payloads && !s.degraded_roots && !s.degraded_metadata && !s.degraded_payloads &&
      s.checkpoint_generation && s.checkpoint_generation!=max_seq && s.generation==s.checkpoint_generation+1;
}
bool same_stamp(const PagedStoreInfo& a,const PagedStoreInfo& b) {
  return a.generation==b.generation && a.checkpoint_generation==b.checkpoint_generation &&
      a.physical_end==b.physical_end && a.objects==b.objects && a.logical_bytes==b.logical_bytes &&
      a.stored_payload_bytes==b.stored_payload_bytes && a.mirrored_payloads==b.mirrored_payloads;
}
struct Event {bool flush=false,root=false;std::uint64_t at=0,bytes=0,generation=0,checkpoint=0;
  std::size_t ordinal=0;Digest digest{};
  bool operator==(const Event&) const=default;};
class Trace final:public StoreByteIo {
  std::shared_ptr<Ram> ram_;
  std::array<Event,512> events_{};
  std::size_t count_=0;
  void log(Event e) {
    must(count_<events_.size(),"trace capacity");
    events_[count_++]=e;
  }
 public:
  explicit Trace(std::shared_ptr<Ram> ram):ram_(std::move(ram)) {}
  void clear() noexcept {count_=0;}
  std::span<const Event> events() const noexcept {return {events_.data(),count_};}
  std::uint64_t extent() const override{return ram_->extent();}
  StoreIoContract contract() const noexcept override{return ram_->contract();}
  void admit_write(std::uint64_t end) override{ram_->admit_write(end);}
  void read_exact(std::uint64_t at,std::span<Byte> out) const override{ram_->read_exact(at,out);}
  void write_exact(std::uint64_t at,std::span<const Byte> in) override {
    Event event{false,false,at,in.size(),0,0,ram_->calls,detail::record_digest(in)};
    // Tracing is only armed on existing healthy clones, not fresh initial
    // zeroing pages. Identify genuine actual root writes before forwarding.
    if((at==0 || at==65536) && in.size()==4096){
      constexpr std::array<unsigned char,8> magic{'F','L','T','X','P','G','0','1'};
      for(std::size_t i=0;i<magic.size();++i)
        must(std::to_integer<unsigned char>(in[i])==magic[i],"actual carrier root write");
      event.root=true;event.generation=le(in,16,8);event.checkpoint=le(in,24,8);
      must(le(in,12,4)==event.generation%2 && at==(event.generation%2)*65536,"actual root slot");
    }
    log(event);ram_->write_exact(at,in);
  }
  void flush() override {
    log({true,false,0,0,0,0,ram_->calls,{}});ram_->flush();
  }
};
struct Model {
  const std::shared_ptr<Ram> ram;
  const std::shared_ptr<Trace> trace;
  const std::shared_ptr<StoreByteIo> io;
  explicit Model(Bytes bytes,bool traced=false):
      ram(native_fixture::image(std::move(bytes),4096)),
      trace(traced?std::make_shared<Trace>(ram):nullptr),
      io(trace?std::static_pointer_cast<StoreByteIo>(trace):std::static_pointer_cast<StoreByteIo>(ram)) {
    ram->capacity=cap;must(ram->extent()<=cap && ram->durable_matches_live(),"model admission");
  }
};
struct Mark {
  std::size_t calls,writes,flushes;
  std::uint64_t write_bytes,extent,read_calls,read_bytes;
};
Mark mark(const Model& m) {
  const auto& r=*m.ram;return {r.calls,r.writes,r.flushes,r.write_bytes,r.extent(),r.read_calls,r.read_bytes};
}
bool no_mutation(Mark a,Mark b) {
  return a.calls==b.calls && a.writes==b.writes && a.flushes==b.flushes &&
      a.write_bytes==b.write_bytes && a.extent==b.extent;
}
bool no_io(Mark a,Mark b) {
  return no_mutation(a,b) && a.read_calls==b.read_calls && a.read_bytes==b.read_bytes;
}
bool one_fence(Mark a,Mark b) {
  return b.calls==a.calls+1 && b.writes==a.writes && b.flushes==a.flushes+1 &&
      b.write_bytes==a.write_bytes && b.extent==a.extent;
}
struct Authority {
  const std::shared_ptr<StoreByteIo> backing;
  const StoreIdentity image;
  const std::uint64_t lifetime;
};
bool same_owner(const std::shared_ptr<const Authority>& a,const std::shared_ptr<const Authority>& b) {
  return a && b && a.get()==b.get() && !a.owner_before(b) && !b.owner_before(a);
}
enum class Result {ok,context,range,alignment,capacity,held};
class Owner;
class Context final {
  friend class Owner;
  std::shared_ptr<const Authority> authority_;
  std::uint64_t serial_=0;
  explicit Context(std::shared_ptr<const Authority> a,std::uint64_t s):authority_(std::move(a)),serial_(s){}
 public:
  Context()=default;
  Context(Context&&)=default;
  Context& operator=(Context&&)=default;
  Context(const Context&)=delete;
  Context& operator=(const Context&)=delete;
  explicit operator bool() const noexcept{return authority_ && serial_;}
};
struct Outcome {Result result=Result::held;bool changed=false;std::uint64_t upper=0,attempted=0;};
class Owner final {
  struct Entry {std::uint64_t serial=0;bool write=false,active=false;};
  const std::shared_ptr<Model> model_;
  const std::shared_ptr<const Authority> authority_;
  std::optional<PagedObjectStoreWriter> writer_;
  std::array<Entry,4> contexts_{};
  std::uint64_t next_=1,seq_=0;
  PagedStoreInfo stamp_{};
  bool held_=false,retired_=false;
  explicit Owner(std::shared_ptr<Model> m,std::uint64_t lifetime):
      model_(std::move(m)),authority_(std::make_shared<const Authority>(Authority{model_->io,identity(),lifetime})) {
    must(lifetime && model_->ram->failure_unit==4096 && model_->ram->capacity==cap,"owner enrollment");
  }
  bool active() const noexcept{return writer_.has_value() && !held_ && !retired_;}
  Entry* entry(const Context& c) {
    if(!same_owner(authority_,c.authority_) || !c.serial_)return nullptr;
    for(auto& e:contexts_)if(e.active && e.serial==c.serial_)return &e;
    return nullptr;
  }
  Result fence() noexcept {held_=true;return Result::held;}
  Result admit(const Context& c,std::int64_t signed_at,std::size_t count,bool nc,bool write) {
    if(!active())return Result::held;
    const auto e=entry(c);
    if(!e || (write && !e->write))return Result::context;
    if(signed_at<0 || count>slab)return Result::range;
    const auto at=static_cast<std::uint64_t>(signed_at);
    if(at>total || count>total-at)return Result::range;
    if(nc && (at%sector_alignment || count%sector_alignment))return Result::alignment;
    return Result::ok;
  }
  void check_selected(const PagedObjectStoreSnapshot& s,const PagedStoreInfo& expected,std::uint64_t seq) const {
    // The current retained writer is serialized. Check actual selected root
    // and selected stamp, not all unrelated payloads on every byte operation.
    must(s.identity()==authority_->image && healthy(s.info()) && same_stamp(s.info(),expected) &&
        expected.physical_end==model_->io->extent() && expected.physical_end<=cap &&
        s.isolation_unit()==4096 && s.read(1,64)==root_bytes(seq) &&
        healthy(s.info()) && same_stamp(s.info(),expected),"selected carrier checkpoint");
  }
  static Bytes read_slab(const PagedObjectStoreSnapshot& s,std::size_t slot) {
    must(slot<slots,"slab key");
    const auto id=std::uint64_t(slot)+2;
    const auto row=s.stat(id);
    if(!row)return Bytes(slab);
    must(row->id==id && row->logical_bytes==slab && row->stored_payload_bytes==slab &&
        row->generation && row->generation<=s.info().generation,"raw selected slab metadata");
    auto body=s.read(id,slab);
    must(body.size()==slab && !zero(body),"selected slab body");return body;
  }
  Result checked_flush() {
    try {
      const auto a=mark(*model_);
      const auto bytes=model_->ram->stable;
      const auto prior=writer_->snapshot();
      check_selected(prior,stamp_,seq_);
      const auto observed=writer_->flush_checkpoint();
      const auto after=writer_->snapshot();
      check_selected(after,stamp_,seq_);
      must(healthy(observed) && same_stamp(observed,stamp_) && one_fence(a,mark(*model_)) &&
          model_->ram->stable==bytes && model_->ram->live==bytes,"carrier durable fence");
      return Result::ok;
    } catch(const std::runtime_error&) {return fence();}
    catch(...) {held_=true;throw;}
  }
 public:
  Owner(const Owner&)=delete;Owner& operator=(const Owner&)=delete;
  ~Owner()=default;
  static std::unique_ptr<Owner> create(std::shared_ptr<Model> m,std::uint64_t lifetime) {
    must(!m->io->extent() && m->ram->durable_matches_live(),"fresh carrier");
    auto x=std::unique_ptr<Owner>(new Owner(std::move(m),lifetime));
    x->writer_.emplace(PagedObjectStoreWriter::create_mirrored(x->model_->io,identity(),limits,codec,
        PagedStoreBankLayout::shared));
    const auto empty=x->writer_->snapshot();const auto prior=empty.info();
    must(healthy(prior) && !prior.objects && prior.physical_end==x->model_->io->extent(),"empty selected generic root");
    const StoreMutation root{1,false,root_bytes(0)};
    const auto published=x->writer_->commit_with_write_budget({&root,1},budget);
    x->stamp_=published.storage;
    must(x->stamp_.objects==1 && x->stamp_.generation==prior.generation+2 &&
        published.write_bytes_upper_bound<=budget,"initial carrier root");
    x->check_selected(x->writer_->snapshot(),x->stamp_,0);return x;
  }
  static std::unique_ptr<Owner> resume(std::shared_ptr<Model> m,std::uint64_t lifetime,
      const PagedStoreInfo& expected,std::uint64_t sequence) {
    must(healthy(expected) && m->io->extent()==expected.physical_end && m->ram->durable_matches_live(),
        "healthy exact resume admission");
    auto x=std::unique_ptr<Owner>(new Owner(std::move(m),lifetime));
    const auto before=mark(*x->model_);const auto bytes=x->model_->ram->stable;
    x->writer_.emplace(PagedObjectStoreWriter::resume_healthy(
        x->model_->io,identity(),expected.generation,limits,codec));
    x->stamp_=expected;x->seq_=sequence;
    x->check_selected(x->writer_->snapshot(),expected,sequence);
    must(one_fence(before,mark(*x->model_)) && x->model_->ram->stable==bytes &&
        x->model_->ram->live==bytes,"same selected resume fence");
    return x;
  }
  Context open(bool write) {
    if(!active() || next_==max_seq)return {};
    for(auto& e:contexts_)if(!e.active){e={next_++,write,true};return Context(authority_,e.serial);}
    return {};
  }
  bool close(const Context& c) {
    if(!active())return false;
    auto e=entry(c);if(!e)return false;e->active=false;return true;
  }
  Result read(const Context& c,std::int64_t signed_at,std::span<Byte> out,bool nc=false) {
    const auto a=admit(c,signed_at,out.size(),nc,false);if(a!=Result::ok)return a;
    if(out.empty())return Result::ok;
    try {
      const auto snapshot=writer_->snapshot();check_selected(snapshot,stamp_,seq_);
      Bytes stage(out.size());const auto at=static_cast<std::size_t>(signed_at);
      std::size_t consumed=0;
      while(consumed<stage.size()){
        const auto start=at+consumed,slot=start/slab,offset=start%slab;
        const auto count=(std::min)(stage.size()-consumed,slab-offset);
        const auto body=read_slab(snapshot,slot);
        std::copy_n(body.begin()+static_cast<std::ptrdiff_t>(offset),count,
            stage.begin()+static_cast<std::ptrdiff_t>(consumed));consumed+=count;
      }
      must(healthy(snapshot.info()) && same_stamp(snapshot.info(),stamp_),"read current stamp");
      std::copy(stage.begin(),stage.end(),out.begin());return Result::ok;
    } catch(const std::runtime_error&) {return fence();}
      catch(...) {held_=true;throw;}
  }
  Outcome write(const Context& c,std::int64_t signed_at,std::span<const Byte> in,bool nc=false) {
    const auto a=admit(c,signed_at,in.size(),nc,true);if(a!=Result::ok)return {a};
    if(in.empty())return {Result::ok};
    const auto before=mark(*model_);
    // Complete raw model witness only for pre-write refusal comparison; not
    // an intended production foreground copy or an RSS/throughput claim.
    const auto raw_before=model_->ram->stable;
    try {
      const Bytes copied(in.begin(),in.end());
      const auto snapshot=writer_->snapshot();check_selected(snapshot,stamp_,seq_);
      must(snapshot.info().physical_end%4096==0,"append floor alignment");
      std::vector<StoreMutation> changes;changes.reserve(3);
      const auto at=static_cast<std::size_t>(signed_at);std::size_t consumed=0;
      while(consumed<copied.size()){
        const auto start=at+consumed,slot=start/slab,offset=start%slab;
        const auto count=(std::min)(copied.size()-consumed,slab-offset);
        const auto old=read_slab(snapshot,slot);auto next=old;
        std::copy_n(copied.begin()+static_cast<std::ptrdiff_t>(consumed),count,
            next.begin()+static_cast<std::ptrdiff_t>(offset));
        if(next!=old){
          const bool erase=zero(next);
          changes.push_back({std::uint64_t(slot)+2,erase,erase?Bytes{}:std::move(next)});
        }
        consumed+=count;
      }
      if(changes.empty())return {checked_flush()};
      must(changes.size()<=2 && seq_!=max_seq,"bounded changed carrier sequence");
      changes.push_back({1,false,root_bytes(seq_+1)});
      const auto p=snapshot.project_append(changes,stamp_.physical_end,128);
      if(!p){
        check_selected(snapshot,stamp_,seq_);
        must(no_mutation(before,mark(*model_)) && model_->ram->stable==raw_before &&
            model_->ram->live==raw_before && !writer_->poisoned(),"unavailable projection mutated");
        return {Result::capacity};
      }
      must(p->image==authority_->image && p->source_generation==stamp_.generation &&
          p->append_floor==stamp_.physical_end && p->physical_end_upper_bound>=p->append_floor,
          "source-bound carrier projection");
      const auto append=p->physical_end_upper_bound-p->append_floor;
      if(p->physical_end_upper_bound>cap || append>budget-root_charge){
        must(no_mutation(before,mark(*model_)) && model_->ram->stable==raw_before &&
            model_->ram->live==raw_before && !writer_->poisoned(),"capacity projection mutated");
        return {Result::capacity};
      }
      const auto upper=append+root_charge;
      const auto result=writer_->commit_with_write_budget(changes,budget);
      const auto after=mark(*model_);
      must(healthy(result.storage) && result.storage.generation==stamp_.generation+2 &&
          result.storage.checkpoint_generation==stamp_.generation+1 &&
          result.storage.physical_end>=stamp_.physical_end && result.storage.physical_end<=p->physical_end_upper_bound &&
          result.write_bytes_upper_bound==result.storage.physical_end-stamp_.physical_end+root_charge &&
          result.write_bytes_upper_bound<=upper && result.write_bytes_upper_bound<=budget &&
          after.write_bytes>=before.write_bytes && after.write_bytes-before.write_bytes<=result.write_bytes_upper_bound &&
          after.flushes==before.flushes+3 && model_->ram->durable_matches_live(),
          "actual durable bounded commit");
      check_selected(writer_->snapshot(),result.storage,seq_+1);
      stamp_=result.storage;++seq_;
      return {Result::ok,true,upper,after.write_bytes-before.write_bytes};
    } catch(const PagedStoreCapacityError&) {
      if(!writer_->poisoned() && no_mutation(before,mark(*model_)) &&
          model_->ram->stable==raw_before && model_->ram->live==raw_before){
        try {check_selected(writer_->snapshot(),stamp_,seq_);}
        catch(const std::runtime_error&) {return {fence()};}
        catch(...) {held_=true;throw;}
        return {Result::capacity};
      }
      return {fence()};
    } catch(const std::runtime_error&) {return {fence()};}
      catch(...) {held_=true;throw;}
  }
  Result flush(const Context& c) {
    if(!active())return Result::held;
    if(!entry(c))return Result::context;
    return checked_flush();
  }
  Result retire() {
    if(!active())return Result::held;
    if(std::any_of(contexts_.begin(),contexts_.end(),[](const Entry& e){return e.active;}))return Result::context;
    const auto f=checked_flush();if(f!=Result::ok)return f;
    writer_.reset();retired_=true;return Result::ok;
  }
  bool held() const noexcept{return held_;}
  PagedStoreInfo stamp() const noexcept{return stamp_;}
  std::uint64_t sequence() const noexcept{return seq_;}
};
struct ObjectEvidence {std::uint64_t generation=0;Bytes body;bool operator==(const ObjectEvidence&) const=default;};
struct Cold {
  PagedStoreInfo info;StoreIdentity image{};std::uint64_t sequence=0;
  std::map<std::uint64_t,ObjectEvidence> objects;
  Bytes payload;
};
// Independent typed wire decode, monotone complete inventory and whole fixed
// logical image. Never infer selected bytes from the owner response.
Cold inspect(const Bytes& raw) {
  auto m=std::make_shared<Model>(raw);const auto snapshot=PagedObjectStoreSnapshot::open(m->io,limits);
  snapshot.verify_all();const auto s=snapshot.info();
  must(snapshot.identity()==identity() && s.mirrored_payloads && !s.degraded_metadata && !s.degraded_payloads &&
      s.checkpoint_generation && s.physical_end<=m->io->extent() && s.physical_end<=cap &&
      snapshot.isolation_unit()==4096 && (s.generation==s.checkpoint_generation+1 ||
        (s.degraded_roots && s.generation==s.checkpoint_generation)),"cold actual selected store");
  Cold out{s,snapshot.identity(),0,{},Bytes(total)};
  std::uint64_t last=0,logical=0;
  for(unsigned pages=0;;){
    must(++pages<=7,"cold bounded inventory");
    const auto page=snapshot.list_page(last,3);
    if(page.empty())break;
    must(page.size()<=3,"cold page size");
    for(const auto& row:page){
      must(row.id>last && row.id<=slots+1 && row.generation && row.generation<=s.generation &&
          row.logical_bytes==(row.id==1?64:slab) && row.stored_payload_bytes==row.logical_bytes,
          "cold raw record metadata");
      last=row.id;auto bytes=snapshot.read(row.id,row.id==1?64:slab);
      must(bytes.size()==row.logical_bytes,"cold complete record");
      logical+=bytes.size();
      if(row.id==1){
        constexpr std::array<unsigned char,8> magic{'F','L','T','Z','C','A','R','1'};
        for(std::size_t i=0;i<magic.size();++i)must(std::to_integer<unsigned char>(bytes[i])==magic[i],"cold carrier magic");
        must(le(bytes,8,4)==1 && le(bytes,12,4)==64 && le(bytes,16,8)==1048576 &&
            le(bytes,24,4)==65536 && le(bytes,28,4)==512 && zero(std::span<const Byte>(bytes).subspan(40)),
            "cold independent carrier geometry");
        out.sequence=le(bytes,32,8);
      }else{
        must(!zero(bytes),"cold canonical sparse slab");
        std::copy(bytes.begin(),bytes.end(),out.payload.begin()+static_cast<std::ptrdiff_t>((row.id-2)*slab));
      }
      must(out.objects.emplace(row.id,ObjectEvidence{row.generation,std::move(bytes)}).second,"cold unique ID");
    }
  }
  must(out.objects.contains(1) && out.objects.size()==s.objects && logical==s.logical_bytes &&
      s.stored_payload_bytes==2*logical && !m->ram->calls && same_stamp(snapshot.info(),s),"cold closure");
  return out;
}
Cold expect_cold(const Model& m,const Owner& owner,const Bytes& independent,std::size_t count) {
  const auto before=mark(m);
  auto cold=inspect(m.ram->stable);
  must(healthy(cold.info) && same_stamp(cold.info,owner.stamp()) &&
      cold.sequence==owner.sequence() && cold.payload==independent && cold.objects.size()==count &&
      no_io(before,mark(m)) && m.ram->durable_matches_live(),"independent cold equality");
  return cold;
}
Bytes pattern(std::size_t size,std::uint32_t seed) {
  Bytes out(size);
  for(auto& b:out){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;b=static_cast<Byte>((seed%255U)+1U);}
  return out;
}
Bytes sequence_bytes(unsigned first) {
  Bytes x(23);
  for(std::size_t i=0;i<x.size();++i)x[i]=static_cast<Byte>(first+i);
  return x;
}
void update(Bytes& oracle,std::size_t at,std::span<const Byte> body) {
  must(at<=oracle.size() && body.size()<=oracle.size()-at,"oracle extent");
  std::copy(body.begin(),body.end(),oracle.begin()+static_cast<std::ptrdiff_t>(at));
}
void read_exact(Owner& owner,const Context& c,const Model& m,const Bytes& oracle,std::size_t at,std::size_t count,bool nc=false) {
  const auto before=mark(m);Bytes out(count,Byte{0xD5});
  must(owner.read(c,static_cast<std::int64_t>(at),out,nc)==Result::ok &&
      std::equal(out.begin(),out.end(),oracle.begin()+static_cast<std::ptrdiff_t>(at)) &&
      no_mutation(before,mark(m)),"actual requested exact read");
}
struct Totals {unsigned changed=0,reads=0,refused=0,barriers=0;std::uint64_t projected=0,written=0;};
void change(Owner& owner,const Context& c,const Model& m,Bytes& oracle,std::size_t at,const Bytes& body,
    bool nc,std::size_t count,Totals& t) {
  const auto before=owner.stamp();const auto old=owner.sequence();
  const auto result=owner.write(c,static_cast<std::int64_t>(at),body,nc);
  must(result.result==Result::ok && result.changed && result.upper<=budget && result.attempted<=result.upper &&
      result.attempted && owner.sequence()==old+1 && owner.stamp().generation==before.generation+2,
      "complete changed write receipt");
  update(oracle,at,body);(void)expect_cold(m,owner,oracle,count);
  ++t.changed;t.projected+=result.upper;t.written+=result.attempted;
}
template<class F> void noio_refusal(const Model& m,F f,Totals& t) {
  const auto before=mark(m);const auto bytes=m.ram->stable;
  must(f() && no_io(before,mark(m)) && m.ram->stable==bytes && m.ram->live==bytes,"nonmutating refusal");
  ++t.refused;
}
struct Seed {Bytes raw,oracle;Cold cold;};
Seed ordinary(Totals& t) {
  auto m=std::make_shared<Model>(Bytes{});auto owner=Owner::create(m,1);
  auto rw=owner->open(true),ro=owner->open(false);
  must(rw && ro,"live original contexts");
  noio_refusal(*m,[&]{
    try {(void)Owner::resume(m,77,owner->stamp(),owner->sequence());}
    catch(const std::runtime_error&){return true;}
    return false;
  },t); // actual duplicate writer lease, not pointer-value equality
  auto another_read=owner->open(false),another_write=owner->open(true);
  must(another_read && another_write,"exact context table capacity");
  noio_refusal(*m,[&]{return !owner->open(false);},t);
  must(owner->close(another_read) && owner->close(another_write),"retire auxiliary contexts");
  Bytes oracle(total);(void)expect_cold(*m,*owner,oracle,1);
  const auto first=sequence_bytes(1),aligned=pattern(1024,0x3273ba1dU);
  change(*owner,rw,*m,oracle,65529,first,false,3,t);
  read_exact(*owner,ro,*m,oracle,65525,32);++t.reads;
  Bytes control(32,Byte{0xd5});const auto sentinel=control;
  noio_refusal(*m,[&]{return owner->read(ro,65525,control,true)==Result::alignment && control==sentinel;},t);
  change(*owner,rw,*m,oracle,131072-512,aligned,true,4,t);
  read_exact(*owner,ro,*m,oracle,131072-512,1024,true);++t.reads;
  read_exact(*owner,ro,*m,oracle,131072-8,17);++t.reads;
  Seed seed{m->ram->stable,oracle,expect_cold(*m,*owner,oracle,4)};
  const auto opaque=pattern(slab,0x5bcdf7a9U);
  change(*owner,rw,*m,oracle,7*slab,opaque,true,5,t);
  const auto before=mark(*m);const auto same=owner->stamp();const auto same_seq=owner->sequence();
  const auto identical=owner->write(rw,7*slab,opaque,true);
  must(identical.result==Result::ok && !identical.changed && one_fence(before,mark(*m)) &&
      same_stamp(owner->stamp(),same) && owner->sequence()==same_seq,"identical byte actual fence");++t.barriers;
  (void)expect_cold(*m,*owner,oracle,5);
  change(*owner,rw,*m,oracle,7*slab,Bytes(slab),true,4,t);
  change(*owner,rw,*m,oracle,total-1,Bytes{Byte{0xf3}},false,5,t);
  read_exact(*owner,ro,*m,oracle,total-1,1);++t.reads;
  const auto eof_before=mark(*m);
  must(owner->read(ro,total,{})==Result::ok && owner->write(rw,total,{}).result==Result::ok &&
      no_io(eof_before,mark(*m)),"true zero-byte EOF");
  noio_refusal(*m,[&]{return owner->read(ro,-1,control)==Result::range && control==sentinel;},t);
  noio_refusal(*m,[&]{return owner->read(ro,total+1,{})==Result::range;},t);
  noio_refusal(*m,[&]{return owner->write(rw,total,first).result==Result::range;},t);
  noio_refusal(*m,[&]{return owner->write(rw,(std::numeric_limits<std::int64_t>::max)(),first).result==Result::range;},t);
  const Bytes too_large(slab+1,Byte{1});
  noio_refusal(*m,[&]{return owner->write(rw,0,too_large).result==Result::range;},t);
  noio_refusal(*m,[&]{return owner->write(rw,1,first,true).result==Result::alignment;},t);
  noio_refusal(*m,[&]{return owner->write(rw,0,first,true).result==Result::alignment;},t);
  noio_refusal(*m,[&]{return owner->read(ro,total-1,control)==Result::range && control==sentinel;},t);
  noio_refusal(*m,[&]{return owner->write(ro,0,first).result==Result::context;},t);
  const Context foreign;
  noio_refusal(*m,[&]{return owner->read(foreign,0,control)==Result::context && control==sentinel;},t);
  noio_refusal(*m,[&]{return owner->flush(foreign)==Result::context;},t);
  noio_refusal(*m,[&]{return owner->retire()==Result::context;},t);
  const auto flush_before=mark(*m);
  must(owner->flush(rw)==Result::ok && one_fence(flush_before,mark(*m)),"named one fence");++t.barriers;
  must(owner->close(ro),"close original readonly");
  noio_refusal(*m,[&]{return owner->read(ro,0,control)==Result::context && control==sentinel;},t);
  must(owner->close(rw),"close original rw");
  const auto final=expect_cold(*m,*owner,oracle,5);
  const auto retained=mark(*m);const auto bytes=m->ram->stable;
  must(owner->retire()==Result::ok && one_fence(retained,mark(*m)) && m->ram->stable==bytes,"true original retirement fence");
  ++t.barriers;
  noio_refusal(*m,[&]{return owner->read(rw,0,control)==Result::held && control==sentinel;},t);
  owner.reset();
  auto successor=Owner::resume(m,2,final.info,final.sequence);
  auto fresh=successor->open(true);must(bool(fresh),"new original context");
  noio_refusal(*m,[&]{return successor->read(rw,0,control)==Result::context && control==sentinel;},t);
  read_exact(*successor,fresh,*m,oracle,65525,32);++t.reads;
  (void)expect_cold(*m,*successor,oracle,5);
  must(successor->close(fresh),"successor close");
  const auto terminal=mark(*m);
  must(successor->retire()==Result::ok && one_fence(terminal,mark(*m)),"successor terminal fence");++t.barriers;
  return seed;
}
enum class Classification {unverified,old_healthy,old_degraded,new_healthy,new_degraded};
Classification classify(const Bytes& actual,const Cold& old,const Cold& next) {
  std::optional<Cold> state;
  try {state=inspect(actual);}catch(const std::runtime_error&){return Classification::unverified;}
  const auto matches=[&](const Cold& expected){
    return state->image==expected.image && state->sequence==expected.sequence &&
      state->objects==expected.objects && state->payload==expected.payload &&
      state->info.checkpoint_generation==expected.info.checkpoint_generation &&
      state->info.physical_end==expected.info.physical_end &&
      state->info.logical_bytes==expected.info.logical_bytes &&
      state->info.stored_payload_bytes==expected.info.stored_payload_bytes &&
      (state->info.generation==expected.info.generation ||
       (state->info.degraded_roots && state->info.generation==expected.info.checkpoint_generation));
  };
  if(matches(old))return state->info.degraded_roots?Classification::old_degraded:Classification::old_healthy;
  if(matches(next))return state->info.degraded_roots?Classification::new_degraded:Classification::new_healthy;
  throw std::logic_error("cold selected mixed or foreign carrier");
}
const char* label(Classification c) {
  switch(c){
    case Classification::unverified:return "U";
    case Classification::old_healthy:return "OH";
    case Classification::old_degraded:return "OD";
    case Classification::new_healthy:return "NH";
    case Classification::new_degraded:return "ND";
  }return "?";
}
std::string hex(const Digest& bytes) {
  constexpr char chars[]="0123456789abcdef";std::string s;s.reserve(64);
  for(Byte b:bytes){const auto v=std::to_integer<unsigned>(b);s.push_back(chars[v>>4]);s.push_back(chars[v&15U]);}
  return s;
}
void failed_read(const Seed& seed) {
  auto m=std::make_shared<Model>(seed.raw);
  auto owner=Owner::resume(m,3,seed.cold.info,seed.cold.sequence);auto rw=owner->open(true);
  auto cold=std::make_shared<Model>(seed.raw);
  const auto snapshot=PagedObjectStoreSnapshot::open(cold->io,limits);snapshot.verify_all();
  std::array<std::uint64_t,2> offsets{Ram::no_read_fault,Ram::no_read_fault};
  (void)detail::PagedPhysicalInspection::visit(snapshot,[&](const detail::PagedPhysicalRecord& row){
    if(row.object_id==3){must(offsets[0]==Ram::no_read_fault && row.primary!=row.peer && row.primary && row.peer,
        "distinct actual second slab copies");offsets={row.primary,row.peer};}
  });
  must(offsets[0]!=Ram::no_read_fault && offsets[1]!=Ram::no_read_fault,"actual second slab observation");
  m->ram->unreadable_offsets=offsets;
  const auto before=mark(*m);Bytes output(23,Byte{0xd5});const auto sentinel=output;
  must(owner->read(rw,65529,output)==Result::held && owner->held() && output==sentinel &&
      no_mutation(before,mark(*m)) && m->ram->read_calls>before.read_calls,"late selected read no partial exposure");
  const auto held=mark(*m);
  must(owner->write(rw,0,sequence_bytes(1)).result==Result::held && owner->flush(rw)==Result::held &&
      no_io(held,mark(*m)),"late read fenced successor");
  owner.reset();
  must(m->ram->stable==seed.raw && m->ram->live==seed.raw,"read fault no raw mutation");
  const auto recovered=inspect(m->ram->stable);
  must(recovered.objects==seed.cold.objects && recovered.payload==seed.oracle && healthy(recovered.info),
      "separate healthy cold after modeled read fault");
}
void campaign(const Seed& seed) {
  const auto patch=sequence_bytes(101);
  auto expected=seed.oracle;update(expected,65529,patch);
  std::vector<Event> baseline;Bytes successful;
  std::optional<Cold> next;
  for(bool traced:{false,true}){
    auto m=std::make_shared<Model>(seed.raw,traced);
    auto owner=Owner::resume(m,4,seed.cold.info,2);auto rw=owner->open(true);
    if(traced)m->trace->clear();
    const auto before=mark(*m);
    const auto receipt=owner->write(rw,65529,patch);
    must(receipt.result==Result::ok && receipt.changed && owner->sequence()==3 &&
        owner->stamp().objects==seed.cold.info.objects && m->ram->flushes==before.flushes+3,"calibrated branch");
    const auto measured=expect_cold(*m,*owner,expected,4);
    if(!traced){successful=m->ram->stable;next=measured;}
    else {
      must(m->ram->stable==successful && m->ram->live==successful && measured.objects==next->objects &&
          same_stamp(measured.info,next->info),"plain traced actual exact bytes");
      const auto events=m->trace->events();baseline.assign(events.begin(),events.end());
      must(!baseline.empty() && baseline.size()==m->ram->calls-before.calls && baseline.size()<=512,"true lower trace census");
      for(std::size_t i=0;i<baseline.size();++i)must(baseline[i].ordinal==before.calls+i,"true lower ordinal");
    }
    owner.reset();
  }
  must(next.has_value() && next->sequence==3 && !baseline.empty(),"independent next branch");
  std::vector<std::size_t> roots,barriers;
  for(std::size_t i=0;i<baseline.size();++i){
    if(baseline[i].root)roots.push_back(i);
    if(baseline[i].flush)barriers.push_back(i);
  }
  must(roots.size()==2 && barriers.size()==3 && barriers[0]<roots[0] && roots[0]+1==barriers[1] &&
      barriers[1]<roots[1] && roots[1]+1==barriers[2] && barriers[2]+1==baseline.size() &&
      baseline[roots[0]].generation==next->info.checkpoint_generation && baseline[roots[1]].generation==next->info.generation &&
      baseline[roots[0]].checkpoint==next->info.checkpoint_generation && baseline[roots[1]].checkpoint==next->info.checkpoint_generation,
      "actual root pair and three ordered barriers");
  unsigned count=0;std::array<unsigned,5> classifications{};
  for(std::size_t i=0;i<baseline.size();++i){
    const auto& e=baseline[i];std::array<Classification,3> observed{};
    for(unsigned mode=0;mode<3;++mode){
      auto m=std::make_shared<Model>(seed.raw,true);
      auto owner=Owner::resume(m,5,seed.cold.info,2);auto rw=owner->open(true);
      m->trace->clear();const auto start=mark(*m);
      must(start.calls==baseline.front().ordinal,"same pre-attempt lower ordinal");
      m->ram->failure=mode;m->ram->fail_at=start.calls+i;
      const auto receipt=owner->write(rw,65529,patch);
      must(receipt.result==Result::held && !receipt.changed && owner->held(),"no outward success after entered failure");
      const auto trace=m->trace->events();
      must(trace.size()==i+1 && m->ram->calls==start.calls+i+1 &&
          std::equal(trace.begin(),trace.end(),baseline.begin()),"failed lower attempted digest prefix");
      const auto held=mark(*m);
      must(owner->flush(rw)==Result::held && owner->write(rw,0,patch).result==Result::held &&
          no_io(held,mark(*m)),"no successor operation after error");
      owner.reset();
      observed[mode]=classify(m->ram->stable,seed.cold,*next);
      ++classifications[static_cast<std::size_t>(observed[mode])];++count;
    }
    const auto digest=hex(e.digest);
    std::printf("CARRIER_CUT ordinal=%zu kind=%s offset=%llu bytes=%llu gen=%llu checkpoint=%llu digest=%s %s/%s/%s\n",
        i,e.flush?"F":e.root?"R":"W",static_cast<unsigned long long>(e.at),static_cast<unsigned long long>(e.bytes),
        static_cast<unsigned long long>(e.generation),static_cast<unsigned long long>(e.checkpoint),
        digest.c_str(),label(observed[0]),label(observed[1]),label(observed[2]));
  }
  for(unsigned mode=0;mode<3;++mode){
    auto m=std::make_shared<Model>(seed.raw,true);
    auto owner=Owner::resume(m,6,seed.cold.info,2);auto rw=owner->open(true);
    m->trace->clear();m->ram->failure=mode;m->ram->fail_at=m->ram->calls;
    const auto before=mark(*m);
    must(owner->flush(rw)==Result::held && owner->held() && m->trace->events().size()==1 &&
        m->trace->events().front().flush && m->ram->calls==before.calls+1 &&
        m->ram->writes==before.writes,"true barrier-only failure");
    const auto held=mark(*m);
    must(owner->flush(rw)==Result::held && no_io(held,mark(*m)),"barrier sticky failure");
    owner.reset();
    must(m->ram->stable==seed.raw && classify(m->ram->stable,seed.cold,*next)==Classification::old_healthy,
        "barrier-only old complete bytes");
  }
  const auto writes=static_cast<unsigned>(std::count_if(baseline.begin(),baseline.end(),[](const Event& e){return !e.flush;}));
  must(count==3*baseline.size() && writes+3==baseline.size(),"complete mutation lower campaign");
  std::printf("CARRIER_CUTS boundaries=%zu writes=%u flushes=3 cases=%u U=%u OH=%u OD=%u NH=%u ND=%u barriers=3\n",
      baseline.size(),writes,count,classifications[0],classifications[1],classifications[2],classifications[3],classifications[4]);
}
}
int main() {
  try {
    must(!store_zstd_available() && !store_lz4_available(),"controlled raw-only actor");
    Totals t;const auto seed=ordinary(t);
    must(t.changed==5 && t.reads==5 && t.refused==18 && t.barriers==4 &&
        seed.cold.sequence==2 && seed.cold.objects.size()==4 && seed.cold.payload==seed.oracle,
        "ordinary independent roster");
    failed_read(seed);campaign(seed);
    std::printf("CARRIER1 opaque_bytes=%zu slab=%zu changed=%u reads=%u zero_eof=1 refused=%u fences=%u resume_fences=1 late_read=1 raw_projected=%llu raw_attempted=%llu old_formats=UNCHANGED native=NO\n",
        total,slab,t.changed,t.reads,t.refused,t.barriers,
        static_cast<unsigned long long>(t.projected),static_cast<unsigned long long>(t.written));
    return 0;
  }catch(const std::exception& error){std::fprintf(stderr,"%s\n",error.what());return 1;}
}
