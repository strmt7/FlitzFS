// Original optional paired model workload. Cross-lane schedule only;
// all mixed data is generated in memory and checked against independent frozen pins.
#include "native_fs_fixture.hpp"
#include "native_indexed_volume.hpp"
#include "native_group_codec.hpp"
#include "native_name_index.hpp"
#include "paged_physical_inspection.hpp"
#include "clean_generation.hpp"
#include "record_digest.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace native_fixture;
using namespace flitzfs::detail;
constexpr std::size_t extent=kNativeExtentBytes,block=4096,extent_count=16,image_bytes=extent*extent_count;
constexpr PagedStoreLimits cap{256ULL*1024*1024};
constexpr NativeImageStorage image_storage{NativeImageKind::indexed_paged,cap.maximum_physical_bytes};
constexpr StoreCompressionOptions raw_mode{StoreCompressionMode::raw,1,false};
constexpr NativeBasicMetadata basic{11,22,33,44,0x20};
constexpr std::uint64_t root_cost=8192,target_id=2,peer_id=3;
constexpr std::size_t trace_count=1024,read_count=717,write_count=307,trace_row=45;
static_assert(extent==65536 && image_bytes==1048576 && kNativeMaxReadBytes>=image_bytes);
struct Fail {const char* reason;};
void need(bool x,const char* why){if(!x)throw Fail{why};}
struct Role {std::size_t bytes;std::string_view sha;};
constexpr std::array<Role,6> roles{{
    {1048576,"d3d8acb8b7b9d03847449f9e18b06aef0ba4aa0fb32245b9c9cd816d7bc98aa7"},
    {5120,"2f217c40feb93f1ef56d9995f104249f8a6f1c6830d1f3db4b4557f7a520a6aa"},
    {1257472,"7cffa49b693b6609df34bed25e82a08f502ea7a64f5b437a512ba5ed07f03d25"},
    {2936832,"e0a849738606ac0d9024564b64d8c99b86ff042a5bfacfb18274d966b2534850"},
    {46080,"582cb7e5973bcff694596a0929b0338f64c1699cf6de005bca390bae736e207d"},
    {1048576,"fa0dfdf58a70066b5031490417f21ad76014c882880237a83f7fe25608bb6ee1"}
}};
using View=std::span<const std::byte>;
using Fixture=std::array<Bytes,roles.size()>;
auto sha(View bytes){
    return clean_generation::sha256(clean_generation::View(
        reinterpret_cast<const clean_generation::Byte*>(bytes.data()),bytes.size()));
}
bool exact_sha(View bytes,std::string_view want){
    const auto h=sha(bytes);constexpr std::string_view hex="0123456789abcdef";
    if(want.size()!=64)return false;
    for(std::size_t i=0;i<h.size();++i){
      const auto n=static_cast<unsigned>(h[i]);
      if(want[2*i]!=hex[n>>4] || want[2*i+1]!=hex[n&15])return false;
    }
    return true;
}
bool exact_trace_hash(View bytes,View expected){
    const auto h=sha(bytes);
    return expected.size()==h.size() && std::equal(h.begin(),h.end(),expected.begin(),expected.end(),
      [](auto left,std::byte right){return static_cast<unsigned>(left)==std::to_integer<unsigned>(right);});
}
void put_le(std::span<std::byte> bytes,std::size_t start,std::size_t count,std::uint64_t value){
    need(count<=8 && start<=bytes.size() && count<=bytes.size()-start,"FIXTURE_FIELD");
    for(std::size_t i=0;i<count;++i)bytes[start+i]=static_cast<std::byte>((value>>(8*i))&0xffu);
}
std::uint32_t schedule_step(std::uint32_t& state) noexcept {
    state^=state<<13;state^=state>>17;state^=state<<5;return state;
}
Fixture fixture(){
    Fixture all;
    for(std::size_t i=0;i<roles.size();++i){
      all[i].resize(roles[i].bytes);
      need(all[i].capacity()==roles[i].bytes,"FIXTURE_CAP");
    }
    need(all[0].size()==image_bytes && all[5].size()==image_bytes && all[1].size()==5*trace_count &&
      all[2].size()==block*write_count && all[3].size()==block*read_count &&
      all[4].size()==trace_row*trace_count,"FIXTURE_ROSTER");
    all[0]=data(image_bytes,72001u);all[5]=all[0];
    // Shared first-party logical schedule; payloads are distinct FS data.
    std::array<std::uint8_t,trace_count> flags{};
    std::fill_n(flags.begin(),write_count,std::uint8_t{1});
    std::uint32_t order=0x6d2b79f5u;
    for(std::size_t i=trace_count-1;i>0;--i){
      const auto j=static_cast<std::size_t>(schedule_step(order))%(i+1);
      std::swap(flags[i],flags[j]);
    }
    std::uint32_t offsets=0x1b873593u;std::size_t read_at=0,write_at=0;
    for(std::size_t ordinal=0;ordinal<trace_count;++ordinal){
      const auto op=flags[ordinal];const auto block_id=schedule_step(offsets)%(image_bytes/block);
      const auto offset=block_id*block;
      auto schedule=std::span<std::byte>(all[1]).subspan(5*ordinal,5);
      put_le(schedule,0,1,op);put_le(schedule,1,4,block_id);
      auto trace=std::span<std::byte>(all[4]).subspan(trace_row*ordinal,trace_row);
      put_le(trace,0,4,ordinal);put_le(trace,4,1,op);put_le(trace,5,4,offset);
      auto evolving=std::span<std::byte>(all[5]).subspan(offset,block);
      View payload;
      if(op==1){
        need(write_at<write_count,"FIXTURE_WRITE_COUNT");
        const auto generated=data(block,72002u+static_cast<unsigned>(ordinal));
        need(!std::ranges::equal(generated,evolving),"FIXTURE_UNCHANGED_WRITE");
        auto dest=std::span<std::byte>(all[2]).subspan(write_at*block,block);
        std::ranges::copy(generated,dest.begin());std::ranges::copy(generated,evolving.begin());
        put_le(trace,9,4,write_at++);payload=dest;
      }else{
        need(op==0 && read_at<read_count,"FIXTURE_READ_COUNT");
        auto dest=std::span<std::byte>(all[3]).subspan(read_at*block,block);
        std::ranges::copy(evolving,dest.begin());put_le(trace,9,4,read_at++);payload=dest;
      }
      const auto digest=sha(payload);
      for(std::size_t i=0;i<digest.size();++i)trace[13+i]=static_cast<std::byte>(digest[i]);
    }
    need(read_at==read_count && write_at==write_count,"FIXTURE_COUNTS");
    std::size_t total=0;
    // Pins frozen by independent neutral construction before model execution.
    for(std::size_t i=0;i<roles.size();++i){
      need(all[i].size()==roles[i].bytes && all[i].capacity()==roles[i].bytes &&
        exact_sha(all[i],roles[i].sha),"FIXTURE_BODY");
      total+=all[i].size();
    }
    need(total==6342656,"FIXTURE_TOTAL");return all;
}
std::uint64_t le(View bytes,std::size_t start,std::size_t count){
    need(count<=8 && start<=bytes.size() && count<=bytes.size()-start,"TRACE_FIELD");
    std::uint64_t value=0;
    for(std::size_t i=0;i<count;++i)
      value|=static_cast<std::uint64_t>(std::to_integer<unsigned>(bytes[start+i]))<<(8*i);
    return value;
}
struct Counters {
    std::uint64_t reads{},read_calls{},writes{},calls{},fences{};
};
Counters sample(const Ram& io){
    return {io.read_bytes,io.read_calls,io.write_bytes,
      static_cast<std::uint64_t>(io.calls),static_cast<std::uint64_t>(io.flushes)};
}
Counters delta(Counters before,Counters after){
    need(after.reads>=before.reads && after.read_calls>=before.read_calls && after.writes>=before.writes &&
      after.calls>=before.calls && after.fences>=before.fences,"COUNTER_ORDER");
    return {after.reads-before.reads,after.read_calls-before.read_calls,after.writes-before.writes,
      after.calls-before.calls,after.fences-before.fences};
}
void add(Counters& sum,Counters x){
    sum.reads+=x.reads;sum.read_calls+=x.read_calls;sum.writes+=x.writes;sum.calls+=x.calls;sum.fences+=x.fences;
}
void describe(std::string_view arm,std::string_view phase,Counters x){
    std::cout<<"FS_MIXED_R2_PHASE arm="<<arm<<" phase="<<phase<<" reads="<<x.reads
      <<" read_calls="<<x.read_calls<<" writes="<<x.writes<<" calls="<<x.calls<<" fences="<<x.fences<<'\n';
}
std::shared_ptr<Ram> model(){
    auto io=std::make_shared<Ram>(Ram::FlushMode::undo_journal);io->capacity=cap.maximum_physical_bytes;
    io->failure_unit=static_cast<std::uint32_t>(block);
    need(io->contract().write_failure_unit_bytes==block && io->contract().successful_flush_persists,"MODEL_CONTRACT");
    return io;
}
std::shared_ptr<Ram> clone(View checkpoint){
    auto io=model();need(checkpoint.size()<=cap.maximum_physical_bytes,"MODEL_EXTENT");
    io->live.assign(checkpoint.begin(),checkpoint.end());io->flush();
    need(io->durable_matches_live(),"MODEL_CLONE");
    return io;
}
void exact_layout(const Ram& io){
    // Observe only the already-owned model roots: no extra backing I/O.
    const auto bytes=View(io.live);
    need(kStoreCommitUnit==65536 && bytes.size()>=kStoreCommitUnit+block,"MODEL_LAYOUT_EXTENT");
    for(std::size_t slot=0;slot<2;++slot){
      const auto root=bytes.subspan(slot*kStoreCommitUnit,block);
      need(std::string_view(reinterpret_cast<const char*>(root.data()),8)=="FLTXPG01" &&
        le(root,8,4)==2 && le(root,12,4)==slot && le(root,56,4)==block && le(root,60,4)==block &&
        std::ranges::equal(record_digest(root.first(block-32)),root.last(32)),"MODEL_LAYOUT");
    }
}
NativeFilesystemWriter resume(const std::shared_ptr<Ram>& io){
    const auto prior=PagedObjectStoreSnapshot::open(io,cap).info();
    auto store=PagedObjectStoreWriter::resume(io,identity(),prior.generation,cap,raw_mode);
    exact_layout(*io);
    return NativeFilesystemWriter::resume(std::move(store));
}
void verify_files(const NativeFilesystemSnapshot& snapshot,View target,View peer){
    const auto a=snapshot.stat("target"),b=snapshot.stat("peer");
    need(a.inode==target_id && b.inode==peer_id && a.logical_bytes==image_bytes &&
      b.logical_bytes==image_bytes && snapshot.basic_metadata(target_id)==basic &&
      snapshot.basic_metadata(peer_id)==basic,"FILE_METADATA");
    const auto target_bytes=snapshot.read("target",0,static_cast<std::uint32_t>(image_bytes));
    const auto peer_bytes=snapshot.read("peer",0,static_cast<std::uint32_t>(image_bytes));
    need(std::ranges::equal(target_bytes,target) && std::ranges::equal(peer_bytes,peer) &&
      snapshot.read("target",image_bytes,1).empty() && snapshot.read("peer",image_bytes,1).empty(),"FILE_FINAL_EOF");
}
struct Group {
    std::uint64_t target_member{},peer_member{},anchor{},anchor_gen{},peer_gen{};
    PagedPhysicalRecord anchor_location{},peer_location{};
};
using Groups=std::array<Group,extent_count>;
std::uint64_t extent_id(const NativeNameIndex& names,std::uint64_t inode,std::size_t i){
    const auto found=names.find(native_extent_key(inode,i));need(bool(found) && *found!=0,"MEMBER_ID");return *found;
}
bool group_tag(View frame){
    need(frame.size()>=24,"MEMBER_FRAME");
    const auto tag=std::string_view(reinterpret_cast<const char*>(frame.data()),8);
    need(tag=="FLTXPD01" || tag=="FLTXPE01","MEMBER_FORMAT");
    return tag=="FLTXPD01";
}
std::map<std::uint64_t,PagedPhysicalRecord> locations(const PagedObjectStoreSnapshot& store){
    std::map<std::uint64_t,PagedPhysicalRecord> records;
    const auto walk=PagedPhysicalInspection::visit(store,[&](const auto& x){
      if(x.object_id)need(records.emplace(x.object_id,x).second,"PHYSICAL_RECORD_DUP");
    });
    need(walk.end==store.info().physical_end,"PHYSICAL_EXTENT");return records;
}
bool same_location(const PagedPhysicalRecord& a,const PagedPhysicalRecord& b){
    return a.object_id==b.object_id && a.primary==b.primary && a.peer==b.peer &&
      a.header_bytes==b.header_bytes && a.stored_bytes==b.stored_bytes && a.stream_unit==b.stream_unit;
}
Groups initial_groups(const PagedObjectStoreSnapshot& store){
    const NativeNameIndex names(store);
    const auto records=locations(store);
    Groups groups{};std::set<std::uint64_t> ids;
    for(std::size_t i=0;i<extent_count;++i){
      auto& q=groups[i];q.target_member=extent_id(names,target_id,i);q.peer_member=extent_id(names,peer_id,i);
      const auto a=store.read(q.target_member,extent+24),b=store.read(q.peer_member,extent+24);
      need(group_tag(a) && group_tag(b),"INITIAL_GROUP");
      const auto x=read_native_group_header(View(a).subspan(24),NativeGroupMethod::aligned_patches);
      const auto y=read_native_group_header(View(b).subspan(24),NativeGroupMethod::aligned_patches);
      q.anchor=x.base_id;q.anchor_gen=x.base_generation;
      const auto base_info=store.stat(q.anchor),peer_info=store.stat(q.peer_member);
      need(base_info && peer_info && base_info->generation==q.anchor_gen &&
        base_info->logical_bytes==extent+8 && x.base_id==y.base_id && x.base_generation==y.base_generation &&
        names.find(native_group_reference_key(q.anchor,q.target_member))==q.target_member &&
        names.find(native_group_reference_key(q.anchor,q.peer_member))==q.peer_member,"INITIAL_REFERENCES");
      q.peer_gen=peer_info->generation;
      need(ids.insert(q.target_member).second && ids.insert(q.peer_member).second &&
        ids.insert(q.anchor).second && records.contains(q.anchor) && records.contains(q.peer_member),"INITIAL_DISTINCT_OBJECTS");
      q.anchor_location=records.at(q.anchor);q.peer_location=records.at(q.peer_member);
    }
    need(ids.size()==48,"INITIAL_OBJECT_ROSTER");return groups;
}
bool representation(const PagedObjectStoreSnapshot& store,const Group& group,std::size_t i){
    const NativeNameIndex names(store);
    need(extent_id(names,target_id,i)==group.target_member && extent_id(names,peer_id,i)==group.peer_member,
      "MEMBER_IDENTITIES");
    const auto target_frame=store.read(group.target_member,extent+24);
    const auto peer_frame=store.read(group.peer_member,extent+24);
    const auto grouped=group_tag(target_frame);
    need(group_tag(peer_frame),"PEER_GROUP");
    const auto peer_ref=read_native_group_header(View(peer_frame).subspan(24),NativeGroupMethod::aligned_patches);
    const auto anchor_info=store.stat(group.anchor),peer_info=store.stat(group.peer_member);
    need(anchor_info && peer_info && anchor_info->generation==group.anchor_gen &&
      peer_info->generation==group.peer_gen && peer_ref.base_id==group.anchor && peer_ref.base_generation==group.anchor_gen &&
      names.find(native_group_reference_key(group.anchor,group.peer_member))==group.peer_member,"IMMUTABLE_PEER_REFERENCE");
    if(grouped){
      const auto ref=read_native_group_header(View(target_frame).subspan(24),NativeGroupMethod::aligned_patches);
      need(ref.base_id==group.anchor && ref.base_generation==group.anchor_gen &&
        names.find(native_group_reference_key(group.anchor,group.target_member))==group.target_member,"TARGET_GROUP_REFERENCE");
    }else need(!names.find(native_group_reference_key(group.anchor,group.target_member)),"STALE_TARGET_REFERENCE");
    return grouped;
}
void final_groups(const PagedObjectStoreSnapshot& store,const Groups& groups,const std::array<bool,extent_count>& target_group){
    const auto records=locations(store);
    for(std::size_t i=0;i<extent_count;++i){
      const auto& q=groups[i];
      need(representation(store,q,i)==target_group[i] && records.contains(q.anchor) && records.contains(q.peer_member) &&
        same_location(records.at(q.anchor),q.anchor_location) &&
        same_location(records.at(q.peer_member),q.peer_location),"FINAL_GROUPS_AND_PHYSICAL_PEER");
    }
}
using IndexPaths=std::map<std::uint64_t,bool>;
IndexPaths index_paths(const PagedObjectStoreSnapshot& store,const Ram& io){
    IndexPaths out;
    const auto layout=PagedPhysicalInspection::visit(store,[&](const auto& rec){
      if(!rec.object_id){
        need(rec.primary<io.live.size() && io.live.size()-rec.primary>12,"INDEX_PATH_RANGE");
        need(out.emplace(rec.primary,io.live.at(static_cast<std::size_t>(rec.primary)+12)==std::byte{}).second,
          "INDEX_PATH_DUPLICATE");
      }
    });
    need(layout.end==store.info().physical_end,"INDEX_PRIOR_END");return out;
}
void physical_price(const PagedObjectStoreSnapshot& now,std::uint64_t floor,IndexPaths old_index,
                    const NativeIndexedAppend& receipt){
    std::uint64_t records=0,pages=0,names=0;std::uint32_t written=0;
    const auto layout=PagedPhysicalInspection::visit(now,[&](const auto& rec){
      if(rec.primary<floor){
        need(rec.peer<floor,"OLD_REPLICA_RANGE");
        if(!rec.object_id)need(old_index.erase(rec.primary)==1,"OLD_INDEX_REFERENCE");
        return;
      }
      need(rec.peer>=floor && rec.peer<now.info().physical_end,"NEW_REPLICA_RANGE");
      const auto bytes=2ULL*(static_cast<std::uint64_t>(rec.header_bytes)+rec.stored_bytes);
      if(rec.object_id){
        records+=bytes;
        if(rec.object_id>=kNativeNameIndexObject && rec.object_id-kNativeNameIndexObject<kNativeIndexedInodeLimit)names+=bytes;
      }else{pages+=bytes;++written;}
    });
    const auto& c=receipt.components;
    need(records==c.record_bytes && pages==c.index_page_bytes && names==receipt.name_index_record_bytes &&
      c.replaced_leaf_pages==static_cast<std::uint32_t>(std::ranges::count_if(old_index,[](const auto& x){return x.second;})) &&
      c.replaced_index_pages==old_index.size() && c.written_index_pages==written &&
      layout.end>=floor && layout.end-floor==receipt.protected_bytes &&
      records+pages+c.padding_bytes==receipt.protected_bytes,"PHYSICAL_PAID_PRICE");
}
struct Seed {Bytes durable;Groups groups;std::uint64_t sequence{},generation{},physical_end{};Counters population{},validation{};};
Seed seed(View initial){
    auto io=model();const auto begin=sample(*io);
    auto store=PagedObjectStoreWriter::create_mirrored(io,identity(),cap,raw_mode,PagedStoreBankLayout::separate);
    exact_layout(*io);
    auto writer=NativeFilesystemWriter::initialize_indexed(std::move(store),NativeIndexedDataLayout::extents);
    const auto created=writer.apply(std::array{file_create("target"),file_create("peer")});
    need(created.created_inodes==std::vector<std::uint64_t>{target_id,peer_id},"SEED_IDS");
    writer.set_basic_metadata(target_id,basic);writer.set_basic_metadata(peer_id,basic);
    for(std::size_t i=0;i<extent_count;++i){
      const auto bytes=initial.subspan(i*extent,extent);
      const auto a=writer.write_inode(target_id,i*extent,bytes,{}),b=writer.write_inode(peer_id,i*extent,bytes,{});
      need(a.inode==target_id && b.inode==peer_id && a.bytes==extent && b.bytes==extent,"SEED_WRITES");
    }
    for(std::size_t i=0;i<extent_count;++i){
      const std::array<NativeExtentSelection,2> pair{{{target_id,i},{peer_id,i}}};
      const auto formed=writer.compress_shared_base(pair.front(),pair);
      need(formed.applied && formed.members==2,"SEED_GROUP_FORMATION");
    }
    const auto population=delta(begin,sample(*io));
    need(io->durable_matches_live(),"SEED_DURABLE");
    const auto data=io->durable_bytes();
    const auto reopened_io=clone(data);const auto validation_start=sample(*reopened_io);
    const auto reopened=NativeFilesystemSnapshot::open_image(reopened_io,image_storage);
    reopened.verify_all();verify_files(reopened,initial,initial);
    const auto summary=reopened.shared_base_info();const auto storage=reopened.storage_info();
    need(summary.enabled && summary.members==32 && summary.bases==16 &&
      reopened.workload_info().committed_input_bytes==2*image_bytes,"SEED_GROUP_ROSTER");
    const auto objects=PagedObjectStoreSnapshot::open(reopened_io,cap);
    const auto groups=initial_groups(objects);
    const auto checked=delta(validation_start,sample(*reopened_io));
    need(!checked.writes && !checked.calls && !checked.fences,"SEED_REOPEN_READ_ONLY");
    return {data,groups,reopened.sequence(),storage.generation,storage.physical_end,population,checked};
}
struct Arm {
    Counters attach{},read_ops{},write_ops{},validation{},reopen{};
    std::uint64_t record{},index{},padding{},protected_bytes{},name_bytes{},end{};
    std::size_t retained{},materialized{},plain{},final_members{};
};
Arm run(const Seed& checkpoint,const Fixture& all,bool enabled){
    auto io=clone(checkpoint.durable);const auto attach_before=sample(*io);auto writer=resume(io);
    const auto attach_done=sample(*io);Arm result;result.attach=delta(attach_before,attach_done);
    auto shadow=all[0];std::array<bool,extent_count> group_flags{};group_flags.fill(true);
    std::size_t read_at=0,write_at=0;std::uint64_t sequence=checkpoint.sequence,generation=checkpoint.generation;
    std::uint64_t workload=2*image_bytes,floor=checkpoint.physical_end;
    for(std::size_t ordinal=0;ordinal<trace_count;++ordinal){
      const auto schedule=View(all[1]).subspan(5*ordinal,5);
      const auto op=le(schedule,0,1),block_id=le(schedule,1,4);
      need(op<=1 && block_id<image_bytes/block,"SCHEDULE_FIELD");
      const auto offset=static_cast<std::size_t>(block_id)*block,which=offset/extent;
      const auto trace=View(all[4]).subspan(trace_row*ordinal,trace_row);
      const auto selected_index=op?write_at:read_at;
      need(le(trace,0,4)==ordinal && le(trace,4,1)==op && le(trace,5,4)==offset &&
        le(trace,9,4)==selected_index,"TRACE_BINDING");
      if(op==0){
        need(read_at<read_count,"READ_COUNT");
        const auto expected=View(all[3]).subspan(read_at*block,block);
        need(std::ranges::equal(expected,View(shadow).subspan(offset,block)) &&
          exact_trace_hash(expected,trace.subspan(13,32)),"READ_ORACLE");
        const auto from=sample(*io);
        const auto bytes=writer.snapshot().read("target",offset,static_cast<std::uint32_t>(block));
        const auto measured=delta(from,sample(*io));
        need(!measured.writes && !measured.calls && !measured.fences &&
          std::ranges::equal(bytes,expected),"READ_EXACT");
        add(result.read_ops,measured);++read_at;continue;
      }
      need(write_at<write_count,"WRITE_COUNT");
      const auto payload=View(all[2]).subspan(write_at*block,block);
      need(!std::ranges::equal(payload,View(shadow).subspan(offset,block)) &&
        exact_trace_hash(payload,trace.subspan(13,32)),"WRITE_ORACLE");
      IndexPaths old_index;
      {
        const auto before=PagedObjectStoreSnapshot::open(io,cap);
        need(before.info().generation==generation && before.info().physical_end==floor,"BEFORE_CHECKPOINT");
        old_index=index_paths(before,*io);
      }
      const auto from=sample(*io);
      const auto write_result=writer.write_inode(target_id,offset,payload,NativeInodeWriteOptions{false,false,enabled});
      const auto measured=delta(from,sample(*io));
      const auto& tx=write_result.transaction;
      need(write_result.inode==target_id && write_result.offset==offset && write_result.bytes==block &&
        tx.indexed_append && io->durable_matches_live(),"WRITE_DURABLE");
      const auto& receipt=*tx.indexed_append;
      sequence+=1;generation+=2;workload+=block;
      need(tx.sequence==sequence && tx.storage.generation==generation &&
        tx.storage.physical_end>=floor && tx.storage.physical_end-floor==receipt.protected_bytes &&
        receipt.image==identity() && measured.writes==receipt.protected_bytes+root_cost &&
        measured.fences==3 && !receipt.retired_group_bases,"WRITE_COMPLETE_PRICE");
      const auto& parts=receipt.components;
      need(parts.record_bytes+parts.index_page_bytes+parts.padding_bytes==receipt.protected_bytes,"COMPONENT_SUM");
      std::ranges::copy(payload,shadow.begin()+static_cast<std::ptrdiff_t>(offset));
      const auto after=PagedObjectStoreSnapshot::open(io,cap);
      need(after.info().generation==generation && after.info().physical_end==tx.storage.physical_end,"AFTER_CHECKPOINT");
      physical_price(after,floor,std::move(old_index),receipt);
      const auto grouped=representation(after,checkpoint.groups[which],which);
      need(!grouped || group_flags[which],"NO_NEW_GROUP");
      if(group_flags[which]){
        if(grouped){++result.retained;need(enabled && receipt.retired_group_members==0,"RETAINED_GROUP");}
        else{++result.materialized;need(receipt.retired_group_members==1,"MATERIALIZED_GROUP");}
      }else{++result.plain;need(!receipt.retired_group_members,"PLAIN_GROUP");}
      group_flags[which]=grouped;
      const auto native=writer.snapshot();
      const auto groups=native.shared_base_info();
      need(native.sequence()==sequence && native.storage_info().generation==generation &&
        native.workload_info().committed_input_bytes==workload && groups.bases==16 &&
        groups.members==16+static_cast<std::size_t>(std::ranges::count(group_flags,true)) &&
        std::ranges::equal(native.read("target",offset,static_cast<std::uint32_t>(block)),payload),"WRITE_READBACK");
      add(result.write_ops,measured);result.record+=parts.record_bytes;result.index+=parts.index_page_bytes;
      result.padding+=parts.padding_bytes;result.protected_bytes+=receipt.protected_bytes;
      result.name_bytes+=receipt.name_index_record_bytes;floor=tx.storage.physical_end;++write_at;
    }
    need(read_at==read_count && write_at==write_count && shadow==all[5] &&
      result.retained+result.materialized+result.plain==write_count &&
      result.write_ops.fences==921 && result.write_ops.writes==result.protected_bytes+2514944 &&
      result.record+result.index+result.padding==result.protected_bytes &&
      floor-checkpoint.physical_end==result.protected_bytes && io->durable_matches_live(),"TRACE_COMPLETE");
    if(!enabled)need(result.retained==0 && result.materialized==16 && result.plain==291,"STOCK_EXACT_MATERIALIZATION");
    auto accounted=result.read_ops;add(accounted,result.write_ops);
    result.validation=delta(accounted,delta(attach_done,sample(*io)));
    need(!result.validation.writes && !result.validation.calls && !result.validation.fences,"VALIDATION_READ_ONLY");
    const auto durable=io->durable_bytes();
    const auto independent=clone(durable);const auto reopen_start=sample(*independent);
    const auto reopened=NativeFilesystemSnapshot::open_image(independent,image_storage);
    reopened.verify_all();verify_files(reopened,all[5],all[0]);
    const auto objects=PagedObjectStoreSnapshot::open(independent,cap);
    final_groups(objects,checkpoint.groups,group_flags);
    need(reopened.sequence()==sequence && reopened.storage_info().generation==generation &&
      reopened.storage_info().physical_end==floor && reopened.workload_info().committed_input_bytes==workload &&
      reopened.shared_base_info().bases==16 &&
      reopened.shared_base_info().members==16+static_cast<std::size_t>(std::ranges::count(group_flags,true)) &&
      independent->durable_matches_live(),"COLD_EXACT_REOPEN");
    result.reopen=delta(reopen_start,sample(*independent));result.end=floor;
    result.final_members=reopened.shared_base_info().members;
    need(!result.reopen.writes && !result.reopen.calls && !result.reopen.fences,"COLD_REOPEN_READ_ONLY");
    return result;
}
void report(std::string_view name,const Arm& arm){
    describe(name,"attach",arm.attach);describe(name,"read",arm.read_ops);describe(name,"write",arm.write_ops);
    describe(name,"validation",arm.validation);describe(name,"cold_reopen",arm.reopen);
    std::cout<<"FS_MIXED_R2_PRICE arm="<<name<<" record="<<arm.record<<" index="<<arm.index
      <<" padding="<<arm.padding<<" protected="<<arm.protected_bytes<<" name_record_subset="<<arm.name_bytes
      <<" end="<<arm.end<<" retained="<<arm.retained<<" materialized="<<arm.materialized
      <<" plain="<<arm.plain<<" final_members="<<arm.final_members<<" final_bases=16\n";
}
} // namespace
int main(){
    try{
      const auto all=fixture();
      const auto shared=seed(all[0]);
      const auto stock=run(shared,all,false); // No successor on any failed stock proof.
      const auto selected=run(shared,all,true);
      describe("shared","population",shared.population);describe("shared","validation",shared.validation);
      report("stock",stock);report("retained",selected);
      std::cout<<"FS_R1B_GROUPED_MIXED1024_CONTINUITY_R2 state=PASS arms=2 trace=1024 reads=717 writes=307 "
        "readBytes=2936832 writeBytes=1257472 fencesPerArm=921 rootBytesPerArm=2514944 "
        "peer=EXACT final=EXACT eof=EXACT physicalMount=NO nativeDriver=NO timingRank=NO officialScore=NO\n";
      std::cout.flush();return std::cout?0:79;
    }catch(const Fail& f){std::cerr<<"FS_MIXED_R2_HOLD "<<f.reason<<'\n';return 79;}
     catch(...){std::cerr<<"FS_MIXED_R2_HOLD UNEXPECTED\n";return 79;}
}
