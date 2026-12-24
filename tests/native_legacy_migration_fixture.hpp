#pragma once

// Shared private bounded native migration fixture. Definitions moved
// mechanically from test_legacy_migration_formats.cpp. Not product APIs.
#include "flitzfs/native_session.hpp"
#include "native_fs_fixture.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace native_fixture::legacy_migration {
using namespace flitzfs;
using Bytes=native_fixture::Bytes;
using Ram=native_fixture::Ram;
using Code=NativeFsErrorCode;
inline constexpr StoreCompressionOptions codec{StoreCompressionMode::raw,1,false};
inline constexpr std::uint64_t image_cap=32ULL*1024*1024;
inline constexpr PagedStoreLimits limits{128ULL*1024*1024};
inline constexpr NativeImageStorage indexed_storage{NativeImageKind::indexed_paged,limits.maximum_physical_bytes};

inline void require(bool ok,const std::source_location at=std::source_location::current()) {
  if(!ok)throw std::runtime_error("legacy format continuity at line "+
      std::to_string(at.line())+" column "+std::to_string(at.column()));
}
template<class F> void reject_native(F&& f,Code code,const std::source_location at=std::source_location::current()) {
  bool refused=false;
  try{f();}catch(const NativeFsError& e){refused=e.code()==code;}
  require(refused,at);
}
inline std::shared_ptr<Ram> image(const Bytes& data={}) {
  require(data.size()<=image_cap);
  auto r=native_fixture::image(data,4096);r->capacity=image_cap;return r;
}
inline std::shared_ptr<Ram> head(const Bytes& data={}) {
  require(data.size()<=kVolumeHeadBytes);
  auto r=native_fixture::image(data,4096);r->capacity=kVolumeHeadBytes;return r;
}
inline StoreIdentity id(unsigned value) {
  auto result=native_fixture::identity();result[1]=static_cast<std::byte>(value);return result;
}
inline bool separate(const std::shared_ptr<Ram>& a,const std::shared_ptr<Ram>& b) {
  return a && b && a.get()!=b.get() && (a.owner_before(b)||b.owner_before(a));
}
struct Preserved {
  Bytes bytes;
  std::size_t calls,writes,flushes;
  std::uint64_t read_calls,read_bytes,write_bytes;
  explicit Preserved(const Ram& r):bytes(r.stable),calls(r.calls),writes(r.writes),
      flushes(r.flushes),read_calls(r.read_calls),read_bytes(r.read_bytes),write_bytes(r.write_bytes) {
    require(r.durable_matches_live());
  }
  void check(const Ram& r,bool may_read) const {
    require(r.live==bytes && r.stable==bytes && r.extent()==bytes.size() &&
        r.calls==calls && r.writes==writes && r.flushes==flushes && r.write_bytes==write_bytes);
    if(!may_read)require(r.read_calls==read_calls && r.read_bytes==read_bytes);
    else require(r.read_calls>=read_calls && r.read_bytes>=read_bytes);
  }
};
inline bool same_store(const StoreCommitInfo& a,const StoreCommitInfo& b) {
  return a.generation==b.generation && a.checkpoint_generation==b.checkpoint_generation &&
      a.physical_end==b.physical_end && a.objects==b.objects && a.logical_bytes==b.logical_bytes &&
      a.stored_payload_bytes==b.stored_payload_bytes && a.replicated_checkpoint==b.replicated_checkpoint &&
      a.degraded_checkpoint==b.degraded_checkpoint && a.degraded_root==b.degraded_root;
}
inline bool same_usage(NativeAllocationUsage a,NativeAllocationUsage b) {
  return a.charged_extents==b.charged_extents && a.live_extents==b.live_extents;
}
inline bool healthy(const NativeFilesystemSnapshot& fs) {
  fs.verify_all();
  const auto s=fs.storage_info();
  return s.replicated_checkpoint && !s.degraded_checkpoint && !s.degraded_root &&
      s.checkpoint_generation && s.generation && fs.sequence() && !fs.needs_session_recovery();
}
inline NativeVolumeHeadView read_head(const std::shared_ptr<Ram>& h,const std::shared_ptr<Ram>& b,
    StoreIdentity volume,StoreIdentity own_image) {
  return NativeVolumeHeadView::open(h,volume,[&](const StoreIdentity& wanted)->std::shared_ptr<StoreByteIo>{
    return wanted==own_image?b:nullptr;
  });
}
struct Expected {
  NativeFileInfo file;
  std::optional<NativeBasicMetadata> basic;
  std::optional<NativeSecurityDescriptor> sd;
  std::optional<std::uint64_t> reserve;
  Bytes payload;
};
using Rows=std::map<std::string,Expected>;
inline bool same_row(const NativeFileInfo& a,const NativeFileInfo& b) {
  return a.inode==b.inode && a.parent==b.parent && a.path==b.path && a.directory==b.directory &&
      a.logical_bytes==b.logical_bytes && a.created_sequence==b.created_sequence &&
      a.modified_sequence==b.modified_sequence;
}
inline void rows(const NativeFilesystemSnapshot& fs,const Rows& expected,std::uint64_t sequence) {
  require(fs.sequence()==sequence && !fs.needs_session_recovery());
  std::set<std::uint64_t> seen;
  for(const auto& [key,row]:expected) {
    const auto file=fs.stat(key);
    require(same_row(file,row.file) && same_row(fs.stat_inode(file.inode),row.file) &&
        seen.insert(file.inode).second && fs.basic_metadata(file.inode)==row.basic &&
        fs.security_descriptor(file.inode)==row.sd &&
        fs.allocation_info(file.inode).reserved_bytes==row.reserve);
    if(!file.directory) {
      require(row.payload.size()==file.logical_bytes);
      const auto size=static_cast<std::uint32_t>(row.payload.size()+1);
      require(fs.read(key,0,size)==row.payload && fs.read_inode(file.inode,0,size)==row.payload &&
          fs.read_inode(file.inode,file.logical_bytes,1).empty());
    }
  }
  // Exhaust both normal and bounded enumeration independently. The cursor is
  // from this actual retained snapshot, not an externally invented rank.
  for(const auto& [key,row]:expected)if(row.file.directory) {
    std::set<std::string> wanted,whole,paged;
    for(const auto& [path,child]:expected)
      if(child.file.parent==row.file.inode && child.file.inode!=row.file.inode)wanted.insert(path);
    for(const auto& entry:fs.list(key)) {
      require(same_row(entry,expected.at(entry.path).file) && whole.insert(entry.path).second);
    }
    NativeDirectoryCursor cursor;unsigned pages=0;
    for(;;) {
      require(++pages<=expected.size()+1);
      auto page=fs.list_inode_page(row.file.inode,cursor,1);
      require(page.entries.size()<=1 && (!page.next || !page.entries.empty()));
      for(const auto& entry:page.entries)
        require(same_row(entry,expected.at(entry.path).file) && paged.insert(entry.path).second);
      if(!page.next)break;
      cursor=*page.next;
    }
    require(whole==wanted && paged==wanted);
  }
}
inline std::uint64_t little(std::span<const std::byte> bytes,std::size_t at,unsigned count) {
  require(count && count<=8 && at<=bytes.size() && count<=bytes.size()-at);
  std::uint64_t value=0;
  for(unsigned i=0;i<count;++i)value|=std::uint64_t(std::to_integer<unsigned>(bytes[at+i]))<<(i*8);
  return value;
}
struct Record {StoreObjectInfo info;Bytes bytes;};
using Inventory=std::map<std::uint64_t,Record>;
struct RawAudit {
  StoreIdentity identity{};
  std::uint64_t generation=0,checkpoint=0,physical=0,logical=0,stored=0;
  Inventory records;
};
template<class Store>
void add_records(const Store& store,std::span<const StoreObjectInfo> entries,RawAudit& result,
    std::uint64_t& previous) {
  for(const auto& entry:entries) {
    require(entry.id>previous && entry.logical_bytes<=kStoreMaxObjectBytes);
    previous=entry.id;auto bytes=store.read(entry.id);
    require(bytes.size()==entry.logical_bytes && result.records.emplace(entry.id,
        Record{entry,std::move(bytes)}).second);
  }
}
inline RawAudit raw_audit(const std::shared_ptr<Ram>& b,NativeImageStorage storage) {
  require(b && b->durable_matches_live() && b->extent()<=b->capacity);
  RawAudit result;std::uint64_t last=0;
  if(storage.kind==NativeImageKind::flat) {
    require(!storage.maximum_physical_bytes);
    const auto store=ObjectStoreSnapshot::open(b);store.verify_all();
    const auto s=store.info();
    require(s.replicated_checkpoint && !s.degraded_checkpoint && !s.degraded_root);
    result.identity=store.identity();result.generation=s.generation;result.checkpoint=s.checkpoint_generation;
    result.physical=s.physical_end;result.logical=s.logical_bytes;result.stored=s.stored_payload_bytes;
    const auto entries=store.list();add_records(store,entries,result,last);
    require(result.records.size()==s.objects && store.source_bytes()==b->extent());
  }else{
    require((storage.kind==NativeImageKind::paged || storage.kind==NativeImageKind::indexed_paged) &&
        storage.maximum_physical_bytes==limits.maximum_physical_bytes);
    const auto store=PagedObjectStoreSnapshot::open(b,limits);store.verify_all();
    const auto s=store.info();
    require(s.mirrored_payloads && !s.degraded_roots && !s.degraded_metadata && !s.degraded_payloads);
    result.identity=store.identity();result.generation=s.generation;result.checkpoint=s.checkpoint_generation;
    result.physical=s.physical_end;result.logical=s.logical_bytes;result.stored=s.stored_payload_bytes;
    // Force page boundaries even on the small fixture. Complete monotone
    // keyed exhaustion is independently checked against the selected count.
    for(unsigned pages=0;;) {
      require(++pages<=257);
      const auto page=store.list_page(last,3);
      if(page.empty())break;
      require(page.size()<=3);add_records(store,page,result,last);
    }
    require(result.records.size()==s.objects);
  }
  std::uint64_t decoded=0;
  for(const auto& [key,record]:result.records) {
    require(key==record.info.id && record.info.generation &&
        record.info.generation<=result.generation);
    decoded+=record.bytes.size();
  }
  require(result.identity!=StoreIdentity{} && result.generation && result.checkpoint &&
      result.physical<=b->extent() && result.records.contains(1) && decoded==result.logical);
  return result;
}
inline bool same_raw(const RawAudit& before,const RawAudit& after) {
  if(before.identity!=after.identity || before.generation!=after.generation ||
      before.checkpoint!=after.checkpoint || before.physical!=after.physical ||
      before.logical!=after.logical || before.stored!=after.stored ||
      before.records.size()!=after.records.size())return false;
  for(const auto& [key,record]:before.records) {
    const auto at=after.records.find(key);
    if(at==after.records.end() || record.info.id!=at->second.info.id ||
        record.info.generation!=at->second.info.generation ||
        record.info.logical_bytes!=at->second.info.logical_bytes ||
        record.info.stored_payload_bytes!=at->second.info.stored_payload_bytes ||
        record.bytes!=at->second.bytes)return false;
  }
  return true;
}
inline void join(const NativeFilesystemSnapshot& fs,const RawAudit& raw) {
  require(healthy(fs) && fs.identity()==raw.identity);
  const auto s=fs.storage_info();
  require(s.generation==raw.generation && s.checkpoint_generation==raw.checkpoint &&
      s.physical_end==raw.physical && s.objects==raw.records.size() &&
      s.logical_bytes==raw.logical && s.stored_payload_bytes==raw.stored);
}
} // namespace native_fixture::legacy_migration
