#pragma once

// Shared private bounded indexed migration audit/backfill fixture.
// Original V44/V50a test logic moved with explicit authored geometry.
// Not a product API, provider, physical or mounted filesystem claim.
#include "native_legacy_migration_fixture.hpp"
#include "native_indexed_volume.hpp"
#include "native_name_index.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace native_fixture::legacy_migration {
// Independently derive each old nonzero logical block, including its
// zero-filled legacy physical object suffix, from the authored payload.
inline Bytes authored_block(const Expected& row,std::uint64_t block,bool full) {
  require(block<=row.payload.size()/kNativeExtentBytes);
  const auto start=static_cast<std::size_t>(block*kNativeExtentBytes);
  const auto count=(std::min)(row.payload.size()-start,static_cast<std::size_t>(kNativeExtentBytes));
  Bytes bytes(row.payload.begin()+static_cast<std::ptrdiff_t>(start),
      row.payload.begin()+static_cast<std::ptrdiff_t>(start+count));
  while(!bytes.empty() && bytes.back()==std::byte{0})bytes.pop_back();
  if(full && !bytes.empty())bytes.resize(kNativeExtentBytes);
  return bytes;
}
struct IndexedExtentExpectation {
  std::uint64_t count,frame_bytes,next_extent;
};
struct IndexedAudit {
  detail::IndexedVolumeRoot root;
  std::map<std::uint64_t,detail::IndexedPathBound> shapes;
  std::uint64_t extent_frame_bytes=0;
  std::map<std::pair<std::uint64_t,std::uint64_t>,std::uint64_t> extent_objects;
};
inline IndexedAudit indexed_audit(const std::shared_ptr<Ram>& source,const Rows& expected,const RawAudit& raw,
    std::uint64_t sequence,IndexedExtentExpectation geometry) {
  require(geometry.count && geometry.count<=(std::numeric_limits<std::uint64_t>::max)()-1 &&
      geometry.next_extent==geometry.count+1 && geometry.frame_bytes>0);
  const auto p=PagedObjectStoreSnapshot::open(source,limits);p.verify_all();
  const auto s=p.info();
  require(p.identity()==raw.identity && s.generation==raw.generation && s.checkpoint_generation==raw.checkpoint &&
      s.physical_end==raw.physical && s.objects==raw.records.size() && s.mirrored_payloads &&
      !s.degraded_roots && !s.degraded_metadata && !s.degraded_payloads);
  const auto bytes=p.read(1);require(bytes==raw.records.at(1).bytes);
  const detail::IndexedVolumeView v(p,bytes);
  v.verify_all();
  IndexedAudit result{v.root(),{},0,{}};
  const detail::NativeNameIndex index(p);
  std::set<std::uint64_t> selected_extents;
  require(result.root.identity==raw.identity && result.root.sequence==sequence &&
      result.root.inodes==expected.size() && !result.root.active_lifetimes && !result.root.retiring_inodes &&
      !result.root.detached_inodes && !result.root.shared_members && !result.root.shared_bases &&
      !result.root.inline_files && !result.root.packed_inodes && result.root.format==2);
  for(const auto& [path,row]:expected) {
    const auto n=v.inode(row.file.inode);
    require(n.inode==row.file.inode && n.parent==row.file.parent && n.size==row.file.logical_bytes &&
        n.born==row.file.created_sequence && n.modified==row.file.modified_sequence &&
        n.directory==row.file.directory && n.basic==row.basic && n.security==row.sd &&
        n.allocation==row.reserve && n.lifetime==detail::IndexedLifetime::linked && n.inline_data.empty());
    const auto leaf=path.empty()?std::string{}:path.substr(path.find_last_of('/')==std::string::npos?
        0:path.find_last_of('/')+1);
    require(n.name==leaf);
    for(std::uint64_t block=0;block*kNativeExtentBytes<row.payload.size();++block) {
      const auto wanted=authored_block(row,block,false);
      const auto object=index.find(detail::native_extent_key(n.inode,block));
      if(wanted.empty()){require(!object);continue;}
      require(object && selected_extents.insert(*object).second &&
          result.extent_objects.emplace(std::pair{n.inode,block},*object).second);
      const auto extent=p.read(*object);
      constexpr auto header=detail::kIndexedExtentHeaderBytes;
      require(extent.size()==header+wanted.size() && raw.records.at(*object).bytes==extent &&
          std::string(reinterpret_cast<const char*>(extent.data()),8)=="FLTXPE01" &&
          little(extent,8,8)==row.file.inode && little(extent,16,8)==block &&
          std::equal(wanted.begin(),wanted.end(),extent.begin()+static_cast<std::ptrdiff_t>(header)));
      result.extent_frame_bytes+=extent.size();
    }
    if(n.shape) {
      require(n.directory && result.shapes.emplace(n.inode,n.shape->bound()).second);
      // Independent complete histogram from authored ASCII descendants.
      // One contribution per actual immediate child; the two axes have
      // independent maxima across that child's subtree.
      using Histogram=std::map<std::uint16_t,std::uint64_t>;
      Histogram unit_counts,component_counts;
      const auto prefix=path.empty()?std::string{}:path+"/";
      for(const auto& [child,entry]:expected)if(entry.file.inode!=n.inode && entry.file.parent==n.inode) {
        require(child.starts_with(prefix) && child.size()>prefix.size());
        const auto child_leaf=child.substr(prefix.size());
        require(child_leaf.find('/')==std::string::npos && child_leaf.size()<=100);
        std::uint16_t units=static_cast<std::uint16_t>(child_leaf.size()),components=1;
        const auto child_prefix=child+"/";
        for(const auto& [descendant,desc]:expected)if(descendant.starts_with(child_prefix)) {
          require(desc.file.inode!=entry.file.inode && descendant.size()>prefix.size());
          const auto relative=descendant.substr(prefix.size());
          require(relative.size()<=100);
          units=(std::max)(units,static_cast<std::uint16_t>(relative.size()));
          components=(std::max)(components,static_cast<std::uint16_t>(1+std::count(relative.begin(),relative.end(),'/')));
        }
        ++unit_counts[units];++component_counts[components];
      }
      const auto matches=[](const auto& observed,const Histogram& wanted) {
        if(observed.size()!=wanted.size())return false;
        auto at=wanted.begin();
        for(const auto& bucket:observed) {
          if(bucket.bound!=at->first || bucket.children!=at->second)return false;
          ++at;
        }
        return true;
      };
      require(matches(n.shape->units,unit_counts) && matches(n.shape->components,component_counts));
      const auto units=unit_counts.empty()?std::uint16_t{0}:unit_counts.rbegin()->first;
      const auto components=component_counts.empty()?std::uint16_t{0}:component_counts.rbegin()->first;
      require(n.shape->bound()==detail::IndexedPathBound{units,components});
    }
  }
  require(selected_extents.size()==result.root.extents && selected_extents.size()==geometry.count &&
      result.extent_objects.size()==selected_extents.size() &&
      result.root.next_extent==selected_extents.size()+1 && result.root.next_extent==geometry.next_extent &&
      result.extent_frame_bytes==geometry.frame_bytes);
  return result;
}
struct Backfilled {
  RawAudit converted;
  detail::IndexedVolumeRoot final_root;
  Rows expected;
  unsigned scanning=0,published=0;
  std::uint64_t baseline_calls=0,baseline_flushes=0;
};
inline Backfilled backfill(const std::shared_ptr<Ram>& live,const RawAudit& initial,const Rows& original,
    const IndexedAudit& imported,IndexedExtentExpectation geometry,
    std::span<const std::string_view> order,StoreCompressionOptions policy) {
  // Before any target mutation, require the exact authored directory roster,
  // unique real directory inodes and every child's publication before its parent.
  require(!order.empty() && order.size()<=64 && order.back().empty());
  std::map<std::uint64_t,std::size_t> directory_order;
  std::size_t directories=0;
  for(const auto& [path,row]:original)if(row.file.directory)++directories;
  require(directories==order.size());
  for(std::size_t i=0;i<order.size();++i) {
    const auto& row=original.at(std::string(order[i]));
    require(row.file.path==order[i] && row.file.directory && directory_order.emplace(row.file.inode,i).second);
  }
  for(std::size_t i=0;i+1<order.size();++i) {
    const auto& row=original.at(std::string(order[i]));
    require(directory_order.contains(row.file.parent) && i<directory_order.at(row.file.parent));
  }
  require(imported.shapes.empty() && !imported.root.directory_shapes && !imported.root.directory_backfill_complete);
  const auto old_copy=image(live->stable);const Preserved preserved(*old_copy);
  Backfilled result;result.expected=original;
  auto current=imported;auto raw=initial;
  {
    const Preserved before_resume(*live);
    auto writer=NativeFilesystemWriter::resume(PagedObjectStoreWriter::resume(live,
        initial.identity,initial.generation,limits,policy));
    require(!writer.poisoned() && writer.directory_backfill_pending());
    require(live->writes==before_resume.writes && live->write_bytes==before_resume.write_bytes &&
        live->stable==before_resume.bytes && live->live==before_resume.bytes &&
        live->calls>=before_resume.calls && live->flushes>=before_resume.flushes);
    result.baseline_calls=live->calls-before_resume.calls;
    result.baseline_flushes=live->flushes-before_resume.flushes;
    require(result.baseline_calls==result.baseline_flushes);
    for(unsigned opportunities=0;writer.directory_backfill_pending();++opportunities) {
      require(opportunities<64);
      const Preserved before(*live);
      const auto step=writer.advance_directory_backfill();
      require(live->durable_matches_live() && !writer.poisoned());
      const auto c=image(live->stable);const auto native=NativeFilesystemSnapshot::open_image(c,indexed_storage);
      auto next_raw=raw_audit(c,indexed_storage);
      join(native,next_raw);
      auto wanted=current.root;
      if(step==NativeDirectoryBackfillStep::scanning) {
        ++result.scanning;before.check(*live,true);
        require(next_raw.generation==raw.generation && next_raw.checkpoint==raw.checkpoint);
      }else{
        require(step==NativeDirectoryBackfillStep::published && result.published<order.size());
        require(live->writes>before.writes && live->flushes>before.flushes &&
            next_raw.generation==raw.generation+2 && next_raw.checkpoint==raw.generation+1);
        ++result.published;++wanted.sequence;wanted.directory_shapes=true;
        // Exact deterministic child-before-parent publication. No file
        // modified_sequence change is permitted, and no fabricated metadata.
        const auto changed=std::string(order[result.published-1]);
        result.expected.at(changed).file.modified_sequence=wanted.sequence;
        wanted.directory_backfill_complete=result.published==order.size();
      }
      rows(native,result.expected,wanted.sequence);
      const auto observed=indexed_audit(c,result.expected,next_raw,wanted.sequence,geometry);
      require(observed.root==wanted && observed.extent_frame_bytes==imported.extent_frame_bytes);
      if(step==NativeDirectoryBackfillStep::scanning)require(observed.shapes==current.shapes);
      else {
        require(observed.shapes.size()==current.shapes.size()+1);
        for(const auto& [inode,shape]:current.shapes)require(observed.shapes.at(inode)==shape);
        require(observed.shapes.contains(result.expected.at(std::string(order[result.published-1])).file.inode));
      }
      require(c->calls==0);
      current=observed;raw=std::move(next_raw);
    }
    require(result.scanning && result.published==order.size() && current.root.directory_backfill_complete &&
        current.shapes.size()==order.size() && !writer.directory_backfill_pending());
    const Preserved before_flush(*live);
    const auto barrier=writer.flush();
    require(barrier.sequence==current.root.sequence && live->stable==before_flush.bytes &&
        live->live==before_flush.bytes && live->writes==before_flush.writes &&
        live->write_bytes==before_flush.write_bytes && live->flushes==before_flush.flushes+1 &&
        live->calls==before_flush.calls+1);
  }
  result.converted=raw_audit(image(live->stable),indexed_storage);
  result.final_root=current.root;
  require(same_raw(result.converted,raw));
  const auto old_snap=NativeFilesystemSnapshot::open_image(old_copy,indexed_storage);
  join(old_snap,initial);rows(old_snap,original,imported.root.sequence);
  const auto old_raw=raw_audit(old_copy,indexed_storage);
  require(same_raw(old_raw,initial));
  const auto old_audit=indexed_audit(old_copy,original,old_raw,imported.root.sequence,geometry);
  require(old_audit.root==imported.root && old_audit.shapes.empty());
  preserved.check(*old_copy,true);return result;
}
} // namespace native_fixture::legacy_migration
