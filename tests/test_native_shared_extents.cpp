#include "native_fs_fixture.hpp"
#include <algorithm>
#include <functional>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>

namespace {
using namespace flitzfs;
using namespace native_fixture;
unsigned checks=0;
void require(bool condition,const char* message) {
  ++checks;if(!condition)throw std::runtime_error(message);
}
template<class F> void rejects(F&& operation,const char* message) {
  ++checks;try{operation();}catch(const NativeFsError&){return;}
  throw std::runtime_error(message);
}
NativeFilesystemWriter fresh(const std::shared_ptr<Ram>& ram,StoreCompressionMode mode) {
  return NativeFilesystemWriter::initialize(ObjectStoreWriter::create(ram,identity(),{mode,6,false}));
}
void populate(NativeFilesystemWriter& fs,const Bytes& bytes) {
  const std::array<NativeFileMutation,4> operations{{
    file_create("a"),file_create("b"),file_write("a",0,bytes),file_write("b",0,bytes)}};
  fs.apply(operations);
}
void contents(const NativeFilesystemSnapshot& fs,const Bytes& a,const Bytes& b) {
  require(fs.read("a",0,kNativeMaxReadBytes)==a,"first shared file changed");
  require(fs.read("b",0,kNativeMaxReadBytes)==b,"second shared file changed");
  fs.verify_all();
}
void sharing_and_mutation(StoreCompressionMode mode) {
  const auto bytes=data(kNativeExtentBytes,77);
  auto ram=std::make_shared<Ram>();auto fs=fresh(ram,mode);populate(fs,bytes);
  auto prior=fs.snapshot();const auto old_sequence=prior.sequence();
  const auto first_inode=prior.stat("a").inode,second_inode=prior.stat("b").inode;
  const auto shared=fs.coalesce_equal_extents();
  require(shared.sequence==old_sequence+1 && shared.storage.objects==2,"equal files did not share one payload");
  contents(fs.snapshot(),bytes,bytes);contents(prior,bytes,bytes);
  require(fs.snapshot().stat("a").inode==first_inode && fs.snapshot().stat("b").inode==second_inode,
      "coalescing changed file identity");
  const auto calls=ram->calls,sequence=fs.snapshot().sequence();
  require(fs.coalesce_equal_extents().sequence==sequence && ram->calls==calls,"coalescing an existing group wrote again");
  auto retained=fs.snapshot();auto altered=bytes;altered[19]^=std::byte{1};
  const std::array<NativeFileMutation,3> mutate_and_revert{{
    file_write("a",19,Bytes{altered[19]}),file_write("b",7,Bytes{bytes[7]^std::byte{1}}),
    file_write("b",7,Bytes{bytes[7]})}};
  fs.apply(mutate_and_revert);
  require(fs.snapshot().storage_info().objects==3,"shared write did not detach private payload");
  contents(fs.snapshot(),altered,bytes);contents(retained,bytes,bytes);
  // Reversion in a single transaction may reattach only verified original bytes.
  const std::array<NativeFileMutation,2> revert{{file_write("b",3,Bytes{std::byte{1}}),
                                               file_write("b",3,Bytes{bytes[3]})}};
  fs.apply(revert);contents(fs.snapshot(),altered,bytes);
  file_apply(fs,file_write("a",0,bytes));fs.coalesce_equal_extents();
  require(fs.snapshot().storage_info().objects==2,"restored files did not coalesce");
  file_apply(fs,file_truncate("a",17));
  const Bytes short_bytes(bytes.begin(),bytes.begin()+17);contents(fs.snapshot(),short_bytes,bytes);
  file_apply(fs,file_truncate("a",kNativeExtentBytes));
  auto regrown=short_bytes;regrown.resize(kNativeExtentBytes);contents(fs.snapshot(),regrown,bytes);
  file_apply(fs,file_write("a",0,bytes));fs.coalesce_equal_extents();
  file_apply(fs,file_remove("a"));
  require(fs.snapshot().storage_info().objects==2 && fs.snapshot().read("b",0,kNativeMaxReadBytes)==bytes,
      "deleting first name removed a shared dependency");
  contents(retained,bytes,bytes);contents(prior,bytes,bytes);
  file_apply(fs,file_remove("b"));require(fs.snapshot().storage_info().objects==1,"last reference retained live payload");
}
void within_file_and_noop() {
  auto ram=std::make_shared<Ram>();auto fs=fresh(ram,StoreCompressionMode::raw);
  const auto empty_sequence=fs.snapshot().sequence(),empty_calls=ram->calls;
  require(fs.coalesce_equal_extents().sequence==empty_sequence && ram->calls==empty_calls,
      "empty coalescing changed legacy bytes");
  const auto block=data(kNativeExtentBytes,9);auto repeated=block;
  repeated.insert(repeated.end(),block.begin(),block.end());
  file_apply(fs,file_create("a"));file_apply(fs,file_write("a",0,repeated));
  fs.coalesce_equal_extents();require(fs.snapshot().storage_info().objects==2,"same-file equal extents did not share");
  const auto changed=data(29,2);file_apply(fs,file_write("a",kNativeExtentBytes+11,changed));
  std::copy(changed.begin(),changed.end(),repeated.begin()+kNativeExtentBytes+11);
  require(fs.snapshot().read("a",0,kNativeMaxReadBytes)==repeated,"same-file update changed another block");
  auto unrelated=std::make_shared<Ram>();auto unique=fresh(unrelated,StoreCompressionMode::raw);
  file_apply(unique,file_create("x"));file_apply(unique,file_write("x",0,block));
  const auto before=unrelated->live;const auto calls=unrelated->calls;
  unique.coalesce_equal_extents();
  require(unrelated->live==before && unrelated->calls==calls,"unique data upgraded or wrote metadata");
  file_apply(unique,file_create("y"));file_apply(unique,file_write("y",0,data(kNativeExtentBytes,10)));
  const auto different=unrelated->live;const auto different_calls=unrelated->calls;
  unique.coalesce_equal_extents();
  require(unrelated->live==different && unrelated->calls==different_calls,"different data shared a payload");
}
// Two logical blocks can alias a single immutable payload before a single write.
void cross_alias_boundary(bool restore_first) {
  constexpr auto extent=std::size_t(kNativeExtentBytes);
  constexpr auto start=extent-5;
  Bytes block(extent);
  for(std::size_t i=0;i<extent;++i)block[i]=static_cast<std::byte>(1U+i%251U);
  auto original=block;
  original.insert(original.end(),block.begin(),block.end());
  Bytes patch(original.begin()+start,original.begin()+start+12);
  for(auto& byte:patch)byte^=std::byte{0xff};
  const Bytes first_tail(original.begin()+start,original.begin()+extent);
  auto expected=original;
  const auto changed_start=restore_first?5U:0U;
  std::copy(patch.begin()+changed_start,patch.end(),expected.begin()+start+changed_start);

  auto ram=std::make_shared<Ram>();std::optional<NativeFilesystemSnapshot> retained;
  std::uint64_t sequence=0,first_inode=0,peer_inode=0;
  const auto objects=restore_first?3U:4U; // Namespace, unchanged peer payload, one or two new payloads.
  {
    auto fs=fresh(ram,StoreCompressionMode::raw);
    const std::array<NativeFileMutation,4> seed{{
        file_create("a"),file_create("b"),file_write("a",0,original),file_write("b",0,block)}};
    fs.apply(seed);
    const auto shared=fs.coalesce_equal_extents();
    retained.emplace(fs.snapshot());
    first_inode=retained->stat("a").inode;peer_inode=retained->stat("b").inode;
    require(shared.storage.objects==2 && first_inode!=peer_inode,
        "boundary fixture did not share the payload across both logical blocks and the peer");
    const std::array<NativeFileMutation,2> updates{{
        file_write("a",start,patch),file_write("a",start,first_tail)}};
    const auto committed=fs.apply(std::span<const NativeFileMutation>(updates).first(restore_first?2U:1U));
    sequence=committed.sequence;
    require(sequence==retained->sequence()+1 && committed.storage.objects==objects,
        "boundary write did not retain the exact private/shared payload count");
    contents(fs.snapshot(),expected,block);
  }
  const auto cold=NativeFilesystemSnapshot::open(ObjectStoreSnapshot::open(image(ram->stable)));
  require(cold.sequence()==sequence && cold.storage_info().objects==objects &&
      cold.stat("a").inode==first_inode && cold.stat("b").inode==peer_inode,
      "fresh reader selected different identities or shared storage");
  contents(cold,expected,block);
  contents(*retained,original,block);
}
void compact_and_resume(StoreCompressionMode mode) {
  auto ram=std::make_shared<Ram>();const auto block=data(kNativeExtentBytes,71);
  std::optional<NativeFilesystemSnapshot> source,unshared;
  {auto fs=fresh(ram,mode);populate(fs,block);
    unshared.emplace(NativeFilesystemSnapshot::open(ObjectStoreSnapshot::open(image(ram->stable))));
    fs.coalesce_equal_extents();source.emplace(fs.snapshot());}
  auto target=std::make_shared<Ram>();auto id=identity();id[5]=std::byte{37};
  std::uint64_t generation=0;
  {
    auto copy=NativeFilesystemWriter::compact(*source,target,id,{mode,6,false});
    auto copied=copy.snapshot();contents(copied,block,block);
    require(copied.identity()==id && copied.sequence()==source->sequence() &&
        copied.stat("a").inode==source->stat("a").inode &&
        copied.stat("b").inode==source->stat("b").inode,"compaction changed namespace identity/sequence");
    require(copy.snapshot().storage_info().objects==2,"compaction expanded shared payload");
    auto control=std::make_shared<Ram>();auto control_id=id;control_id[6]=std::byte{1};
    auto ordinary=NativeFilesystemWriter::compact(*unshared,control,control_id,{mode,6,false});
    contents(ordinary.snapshot(),block,block);
    const auto plain=ordinary.snapshot().storage_info(),deduplicated=copied.storage_info();
    require(deduplicated.physical_end<plain.physical_end &&
        deduplicated.stored_payload_bytes<plain.stored_payload_bytes,
        "sharing did not reduce complete freshly compacted image cost");
    std::cout<<"Shared extent compacted size: {\"mode\":\""
        <<(mode==StoreCompressionMode::raw?"raw":"automatic")
        <<"\",\"source_bytes\":"<<2*kNativeExtentBytes
        <<",\"ordinary_image_bytes\":"<<plain.physical_end
        <<",\"shared_image_bytes\":"<<deduplicated.physical_end
        <<",\"ordinary_active_payload_bytes\":"<<plain.stored_payload_bytes
        <<",\"shared_active_payload_bytes\":"<<deduplicated.stored_payload_bytes<<"}\n";
    generation=copy.snapshot().storage_info().generation;
  }
  auto recovered=NativeFilesystemSnapshot::open(ObjectStoreSnapshot::open(image(target->stable)));
  contents(recovered,block,block);
  {
    auto resumed=NativeFilesystemWriter::resume(ObjectStoreWriter::resume(target,id,generation,{mode,6,false}));
    auto altered=block;altered.back()^=std::byte{3};
    resumed.write_inode(resumed.snapshot().stat("b").inode,kNativeExtentBytes-1,Bytes{altered.back()});
    contents(resumed.snapshot(),block,altered);
  }
  contents(recovered,block,block);contents(*source,block,block);
}
void detached_lifetime() {
  auto ram=std::make_shared<Ram>();auto fs=fresh(ram,StoreCompressionMode::raw);
  const auto bytes=data(kNativeExtentBytes,81);populate(fs,bytes);fs.coalesce_equal_extents();
  const auto inode=fs.snapshot().stat("a").inode;
  fs.set_delete_pending(inode,true);fs.unlink_inode(inode);
  require(fs.snapshot().read_inode(inode,0,kNativeMaxReadBytes)==bytes,"detached shared inode lost data");
  auto changed=bytes;changed[0]^=std::byte{8};fs.write_inode(inode,0,Bytes{changed[0]});
  require(fs.snapshot().read_inode(inode,0,kNativeMaxReadBytes)==changed &&
      fs.snapshot().read("b",0,kNativeMaxReadBytes)==bytes,"detached write damaged visible sibling");
  fs.retire_inode(inode);
  require(fs.snapshot().read("b",0,kNativeMaxReadBytes)==bytes && fs.snapshot().storage_info().objects==2,
      "retirement removed live shared dependency");
}
void smallest_existing_encoding() {
  auto ram=std::make_shared<Ram>();const Bytes bytes(kNativeExtentBytes,std::byte{0x5a});
  {
    auto fs=fresh(ram,StoreCompressionMode::raw);
    const std::array<NativeFileMutation,3> ops{{file_create("a"),file_create("b"),file_write("a",0,bytes)}};
    fs.apply(ops);
  }
  const auto generation=ObjectStoreSnapshot::open(ram).info().generation;
  auto fs=NativeFilesystemWriter::resume(ObjectStoreWriter::resume(ram,identity(),generation,
      {StoreCompressionMode::automatic,6,false}));
  file_apply(fs,file_write("b",0,bytes));auto old=fs.snapshot();
  const auto records=ObjectStoreSnapshot::open(ram).list();
  std::optional<StoreObjectInfo> smallest;std::uint32_t largest=0;
  for(const auto& record:records)if(record.id!=1) {
    if(!smallest || record.stored_payload_bytes<smallest->stored_payload_bytes)smallest=record;
    largest=(std::max)(largest,record.stored_payload_bytes);
  }
  require(smallest && smallest->stored_payload_bytes<largest,"fixture lacks different stored encodings");
  fs.coalesce_equal_extents();const auto shared=ObjectStoreSnapshot::open(ram).list();
  require(shared.size()==2,"mixed encodings did not coalesce");
  const auto chosen=std::find_if(shared.begin(),shared.end(),[](const auto& record){return record.id!=1;});
  require(chosen!=shared.end() && chosen->id==smallest->id &&
      chosen->stored_payload_bytes==smallest->stored_payload_bytes,"larger first encoding selected as shared base");
  contents(fs.snapshot(),bytes,bytes);contents(old,bytes,bytes);
}
// Observe only ordinary complete flat-object reads before coalescing publishes.
// On a successful flat read, each traced non-raw extent payload leads to one
// codec decode in read_object. This is not a count of unrelated codec work.
class CoalesceTrace final:public StoreByteIo {
 public:
  Ram ram;
  mutable std::uint64_t raw_reads=0,encoded_reads=0;
  mutable std::array<std::uint64_t,kStoreMaxObjects+1> reads_by_object{};
  bool observing=false;
  std::uint64_t extent() const override{return ram.extent();}
  StoreIoContract contract() const noexcept override{return ram.contract();}
  void admit_write(std::uint64_t end) override{ram.admit_write(end);}
  void write_exact(std::uint64_t at,std::span<const std::byte> bytes) override {
    observing=false;ram.write_exact(at,bytes);
  }
  void flush() override{ram.flush();}
  void read_exact(std::uint64_t at,std::span<std::byte> bytes) const override {
    ram.read_exact(at,bytes);
    if(!observing)return;
    if(next_ && at==next_->offset && bytes.size()==next_->bytes) {
      if(next_->encoded)++encoded_reads;else ++raw_reads;
      ++reads_by_object[next_->object];
      next_.reset();
      return;
    }
    next_.reset();
    if(bytes.size()!=128 || std::string_view(reinterpret_cast<const char*>(bytes.data()),8)!="FLTXDAT1")
      return;
    const auto get=[&](std::size_t offset,unsigned width) {
      std::uint64_t value=0;
      for(unsigned i=0;i<width;++i)value|=std::uint64_t(std::to_integer<unsigned char>(bytes[offset+i]))<<(8*i);
      return value;
    };
    const auto object=get(16,8);
    if(object>1 && object<reads_by_object.size() && get(32,4)==kNativeExtentBytes && get(36,4))
      next_=Payload{object,at+128,get(36,4),get(12,4)!=0};
  }
 private:
  struct Payload {std::uint64_t object,offset,bytes;bool encoded;};
  mutable std::optional<Payload> next_;
};

void coalescing_read_work() {
  constexpr std::array<unsigned,16> order{0,1,0,0,0,0,0,0,1,1,1,1,1,1,0,1};
  const std::array<Bytes,2> expected{Bytes(kNativeExtentBytes,std::byte{0x5a}),
      Bytes(kNativeExtentBytes,std::byte{0xa5})};
  const auto name=[](unsigned n){return "member-"+std::to_string(n);};
  const auto populate_one=[&](NativeFilesystemWriter& fs,unsigned n) {
    const std::array ops{file_create(name(n)),file_write(name(n),0,expected[order[n]])};
    fs.apply(ops);
  };
  auto trace=std::make_shared<CoalesceTrace>();
  {
    auto writer=NativeFilesystemWriter::initialize(
        ObjectStoreWriter::create(trace,identity(),{StoreCompressionMode::raw,6,false}));
    populate_one(writer,0);populate_one(writer,1);
  }
  const auto generation=ObjectStoreSnapshot::open(trace).info().generation;
  std::uint64_t calls=0,bytes=0;
  std::array<std::uint64_t,2> cheapest_reads{};
  {
    auto writer=NativeFilesystemWriter::resume(
        ObjectStoreWriter::resume(trace,identity(),generation,{StoreCompressionMode::automatic,6,false}));
    for(unsigned i=2;i<order.size();++i)populate_one(writer,i);
    const auto stored=ObjectStoreSnapshot::open(trace);
    const auto old=writer.snapshot();
    std::array<std::optional<StoreObjectInfo>,2> cheapest{};
    unsigned raw=0,encoded=0;
    for(const auto& record:stored.list())if(record.id!=1) {
      const auto bytes=stored.read(record.id);
      require(bytes==expected[0] || bytes==expected[1],"unplanned generated coalescing block");
      const auto group=bytes==expected[0]?0U:1U;
      if(record.stored_payload_bytes<kNativeExtentBytes)++encoded;else ++raw;
      auto& best=cheapest[group];
      if(!best || std::pair{record.stored_payload_bytes,record.id}<
          std::pair{best->stored_payload_bytes,best->id})best=record;
    }
    require(raw==2 && encoded==14 && cheapest[0] && cheapest[1] &&
        cheapest[0]->stored_payload_bytes<kNativeExtentBytes &&
        cheapest[1]->stored_payload_bytes<kNativeExtentBytes,"fixture needs a later cheaper representative in both groups");
    calls=trace->ram.read_calls;bytes=trace->ram.read_bytes;
    trace->observing=true;
    const auto shared=writer.coalesce_equal_extents();
    trace->observing=false;
    calls=trace->ram.read_calls-calls;bytes=trace->ram.read_bytes-bytes;
    require(trace->raw_reads>=2 && trace->encoded_reads>=14,"coalescing failed to read each generated source extent");
    for(std::size_t i=0;i<cheapest.size();++i)
      cheapest_reads[i]=trace->reads_by_object.at(cheapest[i]->id);
    require(cheapest_reads[0]>=3 && cheapest_reads[1]>=3,"replaced representative was not revalidated after interleaving");
    require(shared.storage.objects==3 && shared.sequence==old.sequence()+1,"coalescing did not publish exactly two live extent objects");
    const auto retained=ObjectStoreSnapshot::open(trace).list();
    const auto has=[&](const StoreObjectInfo& wanted) {
      return std::ranges::any_of(retained,[&](const auto& have) {
        return have.id==wanted.id && have.stored_payload_bytes==wanted.stored_payload_bytes;
      });
    };
    require(retained.size()==3 && has(*cheapest[0]) && has(*cheapest[1]),"coalescing changed the cheapest representative");
    require(old.read(name(0),0,kNativeExtentBytes)==expected[0] &&
        old.read(name(1),0,kNativeExtentBytes)==expected[1],"coalescing changed the previous snapshot");
  }
  auto cold=std::make_shared<Ram>();cold->live=trace->ram.stable;cold->stable=trace->ram.stable;
  const auto restored=NativeFilesystemSnapshot::open(ObjectStoreSnapshot::open(cold));
  restored.verify_all();
  for(unsigned i=0;i<order.size();++i)
    require(restored.read(name(i),0,kNativeExtentBytes)==expected[order[i]],"cold coalesced bytes differ from authored input");
  std::cout<<"coalescing_read_work checks="<<checks<<" backing_calls="<<calls<<" backing_bytes="<<bytes
      <<" raw_extent_reads="<<trace->raw_reads<<" encoded_extent_decodes="<<trace->encoded_reads
      <<" first_rep_reads="<<cheapest_reads[0]<<" second_rep_reads="<<cheapest_reads[1]<<'\n';
}

std::uint64_t integer(const Bytes& bytes,std::size_t at,unsigned width) {
  if(at>bytes.size() || width>bytes.size()-at)throw std::runtime_error("fixture field bounds");
  std::uint64_t result=0;for(unsigned i=0;i<width;++i)
    result|=std::uint64_t(std::to_integer<unsigned char>(bytes[at+i]))<<(8*i);
  return result;
}
void put(Bytes& bytes,std::size_t at,std::uint64_t value,unsigned width) {
  for(unsigned i=0;i<width;++i)bytes.at(at+i)=static_cast<std::byte>(value>>(8*i));
}
void malicious_namespace() {
  auto ram=std::make_shared<Ram>();const auto block=data(kNativeExtentBytes,3);
  {auto fs=fresh(ram,StoreCompressionMode::raw);populate(fs,block);fs.coalesce_equal_extents();}
  for(unsigned attack=0;attack<4;++attack) {
    auto target=image(ram->stable);auto snapshot=ObjectStoreSnapshot::open(target);auto metadata=snapshot.read(1);
    require(integer(metadata,8,4)==7,"shared namespace capability absent");
    if(attack==0){metadata[7]=std::byte{'6'};put(metadata,8,6,4);} // Legacy formats still forbid aliases.
    if(attack==1){metadata[7]=std::byte{'8'};put(metadata,8,8,4);} // Unknown format.
    if(attack>=2) {
      std::size_t cursor=64;bool edited=false;
      for(std::uint64_t i=0;i<integer(metadata,12,4);++i) {
        const auto extents=integer(metadata,cursor+50,2),names=integer(metadata,cursor+48,2);
        const auto extent_at=cursor+104+static_cast<std::size_t>(names);
        if(integer(metadata,cursor,8)==3) {
          if(attack==2)put(metadata,extent_at+8,0,8); // Missing/invalid dependency.
          else put(metadata,cursor+24,1,8); // Shared nonzero bytes beyond EOF.
          edited=true;break;
        }
        cursor=extent_at+static_cast<std::size_t>(extents)*16;
      }
      require(edited,"malicious fixture inode missing");
    }
    {
      auto writer=ObjectStoreWriter::resume(target,identity(),snapshot.info().generation,{StoreCompressionMode::raw,6,false});
      const StoreMutation mutation{1,false,metadata};writer.commit_replicated({&mutation,1});
    }
    rejects([&]{(void)NativeFilesystemSnapshot::open(ObjectStoreSnapshot::open(target));},"invalid shared namespace exposed");
  }
}
void interrupted_transactions(StoreCompressionMode mode,bool after_sharing) {
  const auto bytes=data(kNativeExtentBytes,22);auto altered=bytes;altered[7]^=std::byte{4};
  auto seed=std::make_shared<Ram>();
  {auto fs=fresh(seed,mode);populate(fs,bytes);if(after_sharing)fs.coalesce_equal_extents();}
  const auto baseline=seed->stable;
  auto perform=[&](NativeFilesystemWriter& fs){
    if(after_sharing)file_apply(fs,file_write("a",7,Bytes{altered[7]}));else fs.coalesce_equal_extents();
  };
  auto probe=image(baseline);std::size_t steps=0;
  {
    const auto info=ObjectStoreSnapshot::open(probe).info();
    auto fs=NativeFilesystemWriter::resume(ObjectStoreWriter::resume(probe,identity(),info.generation,{mode,6,false}));
    probe->calls=0;perform(fs);steps=probe->calls;
  }
  require(steps>0,"fault campaign had no publication operations");
  for(unsigned fault=0;fault<3;++fault)for(std::size_t step=0;step<steps;++step) {
    auto target=image(baseline);
    {
      const auto info=ObjectStoreSnapshot::open(target).info();
      auto fs=NativeFilesystemWriter::resume(ObjectStoreWriter::resume(target,identity(),info.generation,{mode,6,false}));
      target->calls=0;target->fail_at=step;target->failure=fault;
      rejects([&]{perform(fs);},"failed shared transaction acknowledged");
      require(fs.poisoned(),"failed shared writer was not fenced");
      const auto calls=target->calls;
      rejects([&]{fs.coalesce_equal_extents();},"fenced coalescing retried");
      require(target->calls==calls,"fenced writer performed I/O");
    }
    auto recovered=NativeFilesystemSnapshot::open(ObjectStoreSnapshot::open(image(target->stable)));
    const auto actual=recovered.read("a",0,kNativeMaxReadBytes);
    require(actual==bytes || (after_sharing && actual==altered),"interrupted publication exposed partial data");
    require(recovered.read("b",0,kNativeMaxReadBytes)==bytes,"failed detachment damaged sibling");
    recovered.verify_all();
  }
}
}
int main(int argc,char** argv) {
  try {
    if(argc!=1) {
      if(argc!=2)return 2;
      const std::string_view selected=argv[1];
      if(selected=="--coalescing-read-work") {
        coalescing_read_work();
        return std::cout.flush()?0:1;
      }
      if(selected!="--cross-alias-boundary")return 2;
      cross_alias_boundary(false);cross_alias_boundary(true);
      std::cout<<"PASS: "<<checks<<" cross-alias boundary checks.\n";
      return std::cout.flush()?0:1;
    }
    within_file_and_noop();cross_alias_boundary(false);cross_alias_boundary(true);
    detached_lifetime();smallest_existing_encoding();malicious_namespace();
    for(auto mode:{StoreCompressionMode::raw,StoreCompressionMode::automatic}) {
      sharing_and_mutation(mode);compact_and_resume(mode);
      interrupted_transactions(mode,false);interrupted_transactions(mode,true);
    }
    std::cout<<"PASS: "<<checks<<" shared-extent checks; exact equality, private updates, deletion, compaction, legacy rejection and interrupted publication.\n";
    return 0;
  }catch(const std::exception& error){std::cerr<<"shared-extent failure after "<<checks<<": "<<error.what()<<'\n';return 1;}
}
