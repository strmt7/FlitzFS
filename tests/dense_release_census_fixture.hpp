#pragma once

#include "dense_file_fixture.hpp"
#include "dense_volume_backing.hpp"
#include "native_indexed_volume.hpp"
#include "native_group_codec.hpp"
#include "paged_physical_inspection.hpp"
#include "record_digest.hpp"
#include <compare>
#include <iostream>
#include <map>

namespace native_fixture {
using namespace flitzfs;

enum class ReleaseObservation {pin_open,edit,pin_release,settled};

// Checked snapshots of the actual published/pinned record union, never
// allocator authority. All provider reads run on independently owned clones.
class DenseReleaseCensus {
  using Record=detail::PagedPhysicalRecord;
  struct Key {
    StoreIdentity image;
    std::uint64_t virtual_begin,object,primary,peer;
    std::uint32_t header,stored,stream;
    auto operator<=>(const Key&) const=default;
  };
  struct Entry {
    unsigned mask=0;
    std::vector<detail::DenseLogicalRange> ranges;
    std::vector<detail::Digest> digests;
  };
  using Records=std::map<Key,Entry>;
  struct Classification {
    std::uint64_t inode=0,block=0,base=0,generation=0;
    unsigned kind=0; // unknown, ordinary, grouped, packed, base
  };
  static void require(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
  class SelectionRegion final:public StoreByteIo {
   public:
    SelectionRegion(std::shared_ptr<detail::DenseVolumeBacking> backing,std::uint64_t begin,std::uint64_t capacity):
        backing_(std::move(backing)),begin_(begin) {
      require(begin_<=backing_->extent(),"census image begins outside checked backing");
      end_=(std::min)(capacity,backing_->extent()-begin_);
    }
    std::uint64_t extent() const override {return end_;}
    StoreIoContract contract() const noexcept override {return backing_->contract();}
    void read_exact(std::uint64_t offset,std::span<std::byte> out) const override {
      require(offset<=end_ && out.size()<=end_-offset,"census region read exceeds checked image");
      backing_->read_exact(begin_+offset,out);
    }
    void write_exact(std::uint64_t,std::span<const std::byte>) override {throw std::runtime_error("read-only census");}
    void flush() override {throw std::runtime_error("read-only census");}
    void admit_write(std::uint64_t) override {throw std::runtime_error("read-only census");}
   protected:
    bool allows_writer() const noexcept override {return false;}
   private:
    std::shared_ptr<detail::DenseVolumeBacking> backing_;
    std::uint64_t begin_,end_;
  };
  Records pinned_;
  std::map<Key,Classification> known_;
  std::uint64_t event_=0;

  static Classification classify(const PagedObjectStoreSnapshot& store,std::uint64_t object) {
    const auto info=store.stat(object);
    require(info.has_value(),"selected data census lost an object");
    const auto frame=store.read(object,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    require(frame.size()>=8,"selected data census has a short frame");
    const std::string_view magic(reinterpret_cast<const char*>(frame.data()),8);
    Classification result;
    result.generation=info->generation;
    if(magic=="FLTXPA01"){result.kind=4;return result;}
    require(frame.size()>24,"selected extent census has a short owner binding");
    const auto word=[&](std::size_t offset) {
      require(offset+8<=frame.size(),"selected extent census truncated binding");
      std::uint64_t n=0;for(unsigned i=0;i<8;++i)n|=std::uint64_t(std::to_integer<unsigned>(frame[offset+i]))<<(8*i);
      return n;
    };
    result.inode=word(8);result.block=word(16);
    if(magic=="FLTXPE01")result.kind=1;
    else if(magic=="FLTXPD01") {
      result.kind=2;
      result.base=detail::read_native_group_header(std::span(frame).subspan(24),detail::NativeGroupMethod::prefixed_zstd).base_id;
    }else if(magic=="FLTXPD02"){result.kind=3;result.base=word(24);}
    else throw std::runtime_error("unexpected selected data frame");
    return result;
  }

  static std::string identity_text(const StoreIdentity& image) {
    constexpr std::string_view digits="0123456789abcdef";
    std::string out;
    for(auto b:image){const auto v=std::to_integer<unsigned>(b);out.push_back(digits[v>>4]);out.push_back(digits[v&15]);}
    return out;
  }
  static std::vector<detail::Digest> checked_ranges(const detail::DenseVolumeBacking& backing,
      const Entry& entry) {
    std::vector<detail::Digest> digests;
    for(const auto range:entry.ranges) {
      const auto begin=range.offset-range.offset%kStoreCommitUnit;
      const auto end=(range.offset+range.bytes+kStoreCommitUnit-1)/kStoreCommitUnit*kStoreCommitUnit;
      require(backing.mapped_bytes(begin,end-begin)==end-begin,"pinned record mapping changed");
      Bytes bytes(static_cast<std::size_t>(range.bytes));
      backing.read_exact(range.offset,bytes);
      digests.push_back(detail::record_digest(bytes));
    }
    return digests;
  }
 public:
  /// Record independently checked published and actual retained-reader ranges.
  /// @param[in] phase Observed acknowledgement or pin/settlement boundary.
  /// @param[in] cycle One-based owner reopen cycle.
  /// @param[in] completed Cumulative acknowledged edit count.
  /// @param[in] logical Cumulative acknowledged input bytes.
  /// @param[in] edited Edited file ordinal, or -1 outside the edit boundary.
  /// @param[in] source Owned stable backing, cloned before inspection.
  /// @param[in] acquiring Actual held reader at pin acquisition, otherwise null.
  void observe(ReleaseObservation phase,unsigned cycle,unsigned completed,std::uint64_t logical,int edited,
      const DenseTailRam& source,const NativeFilesystemSnapshot* acquiring=nullptr) {
    auto clone=DenseTailRam::replay(source);
    const auto dense=detail::DenseVolumeBacking::open(clone,false,true);
    Records records;
    std::optional<StoreIdentity> selected_image;
    std::optional<std::uint64_t> selected_generation;
    std::uint64_t selected_begin=0,selected_capacity=0;
    detail::PagedPhysicalInspection::visit_dense_volume_roots(clone,[&](const auto& image,const auto& root,const Record& record) {
      if(image.selected && root.selected) {
        selected_image=image.selection.image_identity;
        selected_generation=root.generation;
        selected_begin=image.logical_begin;
        selected_capacity=image.selection.storage.maximum_physical_bytes;
      }
      const Key key{image.selection.image_identity,image.logical_begin,record.object_id,record.primary,record.peer,
          record.header_bytes,record.stored_bytes,record.stream_unit};
      auto [it,inserted]=records.try_emplace(key);
      auto& entry=it->second;
      const auto mask=1U<<((image.selected?0:2)+(root.selected?0:1));
      require(!(entry.mask&mask),"duplicate checked record within one root");
      entry.mask|=mask;
      if(inserted)detail::PagedPhysicalInspection::visit_record_ranges(record,[&](auto offset,auto bytes) {
        entry.ranges.push_back({image.logical_begin+offset,bytes});
      });
    });
    require(selected_image && selected_generation,"missing checked selected root");
    const auto store=PagedObjectStoreSnapshot::open(std::make_shared<SelectionRegion>(dense,selected_begin,selected_capacity),
        {selected_capacity});
    require(store.identity()==*selected_image && store.info().generation==*selected_generation,"selected classifier bound a different root");
    constexpr auto domain_mask=~(detail::kNativeIndexedInodeLimit-1);
    for(const auto& [key,entry]:records)if((entry.mask&1) &&
        (key.object&domain_mask)==detail::kNativeIndexedDataObject && !known_.contains(key))
      known_.emplace(key,classify(store,key.object));
    if(acquiring) {
      require(phase==ReleaseObservation::pin_open && pinned_.empty() && acquiring->identity()==*selected_image &&
          acquiring->storage_info().generation==*selected_generation,"pinned census differs from actual held reader");
      for(const auto& [key,entry]:records)if(entry.mask&1) {
        auto copy=entry;
        copy.mask=16;
        copy.digests=checked_ranges(*dense,copy);
        pinned_.emplace(key,std::move(copy));
      }
    }
    if(phase==ReleaseObservation::pin_release) {
      require(!pinned_.empty(),"pin release without capture");
      pinned_.clear();
    }
    for(const auto& [key,entry]:pinned_) {
      auto [where,inserted]=records.try_emplace(key,entry);
      if(inserted)require(checked_ranges(*dense,entry)==entry.digests,"pinned record bytes changed after publication");
      where->second.mask|=16;
    }
    dense->verify_read_allocation();
    require(!clone->bytes.writes && !clone->bytes.flushes,"census changed clone");
    const auto stats=dense->file_space();
    std::cerr<<"release_event event="<<event_<<" phase="<<static_cast<unsigned>(phase)<<" cycle="<<cycle<<" edits="<<completed
        <<" edited="<<edited<<" logical="<<logical<<" file="<<stats.file_end
        <<" owned="<<stats.owned_payload_bytes<<" reusable="<<stats.interior_reusable_bytes
        <<" pinned="<<pinned_.size()<<" records="<<records.size()<<'\n';
    std::uint64_t metadata=0,metadata_count=0;
    for(const auto& [key,entry]:records) {
      std::uint64_t charge=0;for(const auto range:entry.ranges)charge+=range.bytes;
      if((key.object&domain_mask)!=detail::kNativeIndexedDataObject) {
        metadata+=charge;++metadata_count;continue;
      }
      const auto known=known_.find(key);
      const auto cls=known==known_.end()?Classification{}:known->second;
      std::cerr<<"release_record event="<<event_<<" image="<<identity_text(key.image)
          <<" begin="<<key.virtual_begin<<" object="<<key.object<<" primary="<<key.primary<<" peer="<<key.peer
          <<" header="<<key.header<<" stored="<<key.stored<<" stream="<<key.stream
          <<" protected="<<charge<<" mask="<<entry.mask<<" kind="<<cls.kind<<" inode="<<cls.inode
          <<" block="<<cls.block<<" base="<<cls.base<<" generation="<<cls.generation<<'\n';
    }
    std::cerr<<"release_metadata event="<<event_++<<" count="<<metadata_count<<" protected="<<metadata<<'\n';
  }
};

} // namespace native_fixture
