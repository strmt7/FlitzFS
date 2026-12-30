#include "native_indexed_volume.hpp"
#include "indexed_names.hpp"
#include "native_corpus_fixture.hpp"
#include "native_fs_fixture.hpp"
#include "native_lz4_fixture.hpp"
#include "native_lz4_read.hpp"
#include "native_group_codec.hpp"
#include "clean_generation.hpp"
#include "paged_physical_inspection.hpp"
#include "record_digest.hpp"
#include <utility>
#include "native_security_fixture.hpp"
#include "flitzfs/native_session.hpp"
#include "flitzfs/volume_head.hpp"
#include "flitzfs/read_only_file.hpp"
#include <charconv>
#include <chrono>
#include <ctime>
#include <iostream>
#include <map>
#include <numeric>
#include <random>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>

namespace {
using namespace native_fixture;
using namespace flitzfs::detail;
constexpr PagedStoreLimits limits{kStoreMaxPhysicalBytes};
constexpr NativeImageStorage indexed{NativeImageKind::indexed_paged,limits.maximum_physical_bytes};
constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};

void require(bool ok,const char* message) {
  if(!ok)throw std::runtime_error(message);
}
template<class Integer>
std::uint32_t checked_read_size(Integer value) {
  if(!std::in_range<std::uint32_t>(value))throw std::out_of_range("fixture read size");
  return static_cast<std::uint32_t>(value);
}
void strict_read_size_geometry() {
  constexpr auto max=(std::numeric_limits<std::uint32_t>::max)();
  require(checked_read_size(std::uint64_t{0})==0,"zero read size");
  require(checked_read_size(std::uint32_t{1})==1,"one read size");
  require(checked_read_size(std::size_t{17})==17,"size_t read size");
  require(checked_read_size(std::uint64_t{max})==max,"maximum read size");
  const auto refused=[](auto value) {
    try {(void)checked_read_size(value);}
    catch(const std::out_of_range&) {return true;}
    return false;
  };
  require(refused(std::uint64_t{max}+1),"oversized read size accepted");
  require(refused((std::numeric_limits<std::uint64_t>::max)()),"wide read size accepted");
  require(refused(std::int64_t{-1}),"negative read size accepted");
}
template<class Operation>
void refuses(NativeFsErrorCode code,const Operation& operation) {
  try { operation(); }
  catch(const NativeFsError& error) {
    if(error.code()==code)return;
    throw;
  }
  throw std::runtime_error("invalid indexed operation completed");
}
std::shared_ptr<Ram> empty() {
  auto result=std::make_shared<Ram>();
  result->failure_unit=4096;
  return result;
}
StoreIdentity identity_for(unsigned role) {
  auto result=identity();
  result[1]=static_cast<std::byte>(role);
  return result;
}
std::string file(unsigned index){return "f"+std::to_string(100000+index);}
Bytes payload(unsigned index) {
  auto bytes=data(17,index);
  bytes.back()=std::byte{0x55};
  return bytes;
}

class IndexedProfilePhase {
 public:
  IndexedProfilePhase(std::string_view name,bool enabled,const Ram& image,const Ram* head=nullptr)
    : name_(enabled?name:std::string_view{}),image_(image),head_(head),
      image_before_(Counters::read(&image)),head_before_(Counters::read(head)) {
    if(name_.empty())return;
    std::cout<<"indexed_profile_phase_begin phase="<<name_<<std::endl;
    started_=std::chrono::steady_clock::now();
    cpu_=std::clock();
  }

  void report() const {
    if(name_.empty())return;
    const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now()-started_).count();
    const auto cpu_ticks=std::clock()-cpu_;
    const auto image=Counters::read(&image_),head=Counters::read(head_);
    std::cout<<"indexed_profile_phase_result phase="<<name_
        <<" elapsed_ns="<<elapsed<<" cpu_ticks="<<cpu_ticks<<" clock_hz="<<CLOCKS_PER_SEC
        <<" image_read_bytes="<<image.read_bytes-image_before_.read_bytes
        <<" image_read_calls="<<image.read_calls-image_before_.read_calls
        <<" image_write_bytes="<<image.write_bytes-image_before_.write_bytes
        <<" image_flushes="<<image.flushes-image_before_.flushes
        <<" head_read_bytes="<<head.read_bytes-head_before_.read_bytes
        <<" head_read_calls="<<head.read_calls-head_before_.read_calls
        <<" head_write_bytes="<<head.write_bytes-head_before_.write_bytes
        <<" head_flushes="<<head.flushes-head_before_.flushes
        <<" model_image_extent_bytes="<<image_.extent()
        <<" model_image_live_capacity_bytes="<<image_.live.capacity()
        <<" model_image_stable_capacity_bytes="<<image_.stable.capacity()<<std::endl;
  }

 private:
  struct Counters {
    std::uint64_t read_bytes{},read_calls{},write_bytes{};
    std::size_t flushes{};
    static Counters read(const Ram* ram) {
      return ram?Counters{ram->read_bytes,ram->read_calls,ram->write_bytes,ram->flushes}:Counters{};
    }
  };
  std::string_view name_;
  const Ram& image_;
  const Ram* head_;
  const Counters image_before_,head_before_;
  std::chrono::steady_clock::time_point started_{};
  std::clock_t cpu_{};
};

std::string profile_durable_digest(const Ram& ram) {
  require(ram.durable_matches_live(),"readback did not settle the modeled backing");
  const auto bytes=record_digest(ram.live);
  std::string hex;
  hex.reserve(bytes.size()*2);
  for(const auto byte:bytes) {
    constexpr std::string_view digits="0123456789abcdef";
    const auto value=std::to_integer<unsigned>(byte);
    hex.push_back(digits[value>>4]);
    hex.push_back(digits[value&15]);
  }
  return hex;
}

class AttachReadProfile final:public StoreByteIo {
 public:
  AttachReadProfile(std::shared_ptr<Ram> image,const Ram& selector,const NativeFilesystemSnapshot& source)
      :image_(std::move(image)),selector_(selector) {
    const auto checked=NativeFilesystemSnapshot::open_image(image_,source.image_storage());
    require(checked.sequence()==source.sequence(),"attach census source changed");
    checked.verify_all();
    const auto layout=PagedPhysicalInspection::visit(checked,[&](const PagedPhysicalRecord& record) {
      const auto role=record_role(record.object_id);
      PagedPhysicalInspection::visit_record_ranges(record,[&](auto offset,auto bytes) {
        windows_.push_back({offset,offset+bytes,role});
      });
    });
    extent_=image_->extent();
    require(layout.end<=extent_,"attach census crosses the backing extent");
    windows_.push_back({0,layout.root_region_bytes,Role::checkpoint_slots});
    std::ranges::sort(windows_,{},&Window::begin);
    std::uint64_t before=0;
    for(const auto& window:windows_) {
      require(window.begin>=before && window.begin<window.end && window.end<=layout.end,
          "attach census has overlapping or invalid record ranges");
      before=window.end;
    }
  }

  void begin() noexcept {
    metrics_={};
    initial_image_fences_=image_->flushes;
    initial_selector_fences_=selector_.flushes;
  }
  std::uint64_t extent() const override {return image_->extent();}
  void read_exact(std::uint64_t offset,std::span<std::byte> out) const override {
    image_->read_exact(offset,out);
    require(image_->extent()==extent_,"attach role census no longer matches the selected extent");
    const auto phase=selector_.flushes>initial_selector_fences_?2:image_->flushes>initial_image_fences_?1:0;
    auto& traffic=metrics_[phase];
    ++traffic.requests;
    std::array<bool,role_count> touched{};
    auto cursor=offset;
    const auto end=offset+out.size();
    const auto charge=[&](Role role,std::uint64_t next) {
      const auto index=static_cast<std::size_t>(role);
      traffic.bytes[index]+=next-cursor;
      touched[index]=true;
      cursor=next;
    };
    auto window=std::ranges::upper_bound(windows_,cursor,{},&Window::end);
    while(cursor<end) {
      if(window==windows_.end() || window->begin>=end) {charge(Role::other_range,end);break;}
      if(cursor<window->begin)charge(Role::other_range,window->begin);
      charge(window->role,(std::min)(window->end,end));
      ++window;
    }
    for(std::size_t i=0;i<role_count;++i)traffic.request_touched[i]+=touched[i];
  }
  void write_exact(std::uint64_t offset,std::span<const std::byte> bytes) override {image_->write_exact(offset,bytes);}
  void flush() override {image_->flush();}
  void admit_write(std::uint64_t end) override {image_->admit_write(end);}
  StoreIoContract contract() const noexcept override {return image_->contract();}

  void report(unsigned pass,std::uint64_t expected_bytes,std::uint64_t expected_calls) const {
    constexpr std::array phases{"before_image_fence","between_fences","after_selector_fence"};
    constexpr std::array roles{"checkpoint_slots","object_pages","namespace_root","name_index",
        "inode_frames","extent_frames","other_objects","other_range"};
    static_assert(roles.size()==role_count);
    std::uint64_t bytes=0,calls=0;
    for(std::size_t phase=0;phase<phases.size();++phase) {
      const auto& traffic=metrics_[phase];
      calls+=traffic.requests;
      std::cout<<"attach_read_phase pass="<<pass<<" phase="<<phases[phase]<<" calls="<<traffic.requests;
      for(std::size_t role=0;role<role_count;++role) {
        bytes+=traffic.bytes[role];
        std::cout<<' '<<roles[role]<<"_bytes="<<traffic.bytes[role]<<' '<<roles[role]<<"_calls="
            <<traffic.request_touched[role];
      }
      std::cout<<'\n';
    }
    require(bytes==expected_bytes && calls==expected_calls,"attach role census did not account for all provider reads");
  }

 private:
  enum class Role {checkpoint_slots,object_pages,namespace_root,name_index,inode_frames,extent_frames,other_objects,
      other_range,count};
  static constexpr auto role_count=static_cast<std::size_t>(Role::count);
  struct Window {std::uint64_t begin,end;Role role;};
  struct Traffic {
    std::uint64_t requests=0;
    std::array<std::uint64_t,role_count> bytes{},request_touched{};
  };
  static Role record_role(std::uint64_t id) noexcept {
    const auto domain=id&~(kNativeIndexedInodeLimit-1);
    if(!id)return Role::object_pages;
    if(id==1)return Role::namespace_root;
    if(domain==kNativeNameIndexObject)return Role::name_index;
    if(domain==(1ULL<<63) || domain==kIndexedInodePageObject)return Role::inode_frames;
    if(domain==kNativeIndexedDataObject)return Role::extent_frames;
    return Role::other_objects;
  }
  std::shared_ptr<Ram> image_;
  const Ram& selector_;
  std::vector<Window> windows_;
  std::uint64_t extent_=0,initial_image_fences_=0,initial_selector_fences_=0;
  mutable std::array<Traffic,3> metrics_{};
};

template<class Verify>
std::uint64_t profile_indexed_reopen(const std::shared_ptr<Ram>& image,const NativeFilesystemSnapshot& source,unsigned files,
    std::uint64_t logical_bytes,std::string_view workload,const Verify& verify,StoreCompressionOptions encoding=raw,
    unsigned passes=1,bool measure_phases=false,bool measure_roles=false) {
  const auto volume=identity_for(82);
  auto head=empty();
  if(measure_phases)head->failure_unit=image->failure_unit;
  const IndexedProfilePhase selector("selector_setup",measure_phases,*image,head.get());
  {auto owner=NativeVolumeHeadWriter::create(head,volume,source);}
  const auto layout=PagedObjectStoreSnapshot::open(image,{source.image_storage().maximum_physical_bytes}).info();
  selector.report();
  const auto bytes_written=image->write_bytes,head_written=head->write_bytes;
  const auto profiled=measure_roles?std::make_shared<AttachReadProfile>(image,*head,source):nullptr;
  const auto resolve=[&](const auto& id)->std::shared_ptr<StoreByteIo> {
    require(id==source.identity(),"scale reopen selected a different image");
    if(profiled)return profiled;
    return image;
  };
  std::uint64_t reopened_bytes=0;
  for(unsigned pass=0;pass<passes;++pass) {
    if(profiled)profiled->begin();
    const IndexedProfilePhase attach("writable_attach",measure_phases,*image,head.get());
    const auto read_before=image->read_bytes,calls_before=image->read_calls;
    const auto head_read_before=head->read_bytes,head_calls_before=head->read_calls;
    const auto image_fences=image->flushes,head_fences=head->flushes;
    const auto cpu=std::clock();
    const auto started=std::chrono::steady_clock::now();
    const auto session=NativeFileSession::resume_closed_indexed_volume(head,volume,1,resolve,encoding);
    const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-started).count();
    const auto cpu_ticks=std::clock()-cpu;
    attach.report();
    if(profiled)profiled->report(pass,image->read_bytes-read_before,image->read_calls-calls_before);
    require(image->flushes==image_fences+1 && head->flushes==head_fences+1,
        "clean indexed reopen did not fence the image and selector once");
    const auto read_after=image->read_bytes-image->read_bytes_at_flush;
    reopened_bytes=(std::max)(reopened_bytes,image->read_bytes-read_before);
    std::cout<<"indexed_scale_reopen files="<<files
        <<" image_pre_flush_bytes="<<image->read_bytes_at_flush-read_before
        <<" image_post_flush_bytes="<<read_after
        <<" image_read_calls="<<image->read_calls-calls_before
        <<" head_pre_flush_bytes="<<head->read_bytes_at_flush-head_read_before
        <<" head_post_flush_bytes="<<head->read_bytes-head->read_bytes_at_flush
        <<" head_read_calls="<<head->read_calls-head_calls_before
        <<" image_flushes="<<image->flushes-image_fences
        <<" head_flushes="<<head->flushes-head_fences
        <<" backing_write_bytes="<<image->write_bytes-bytes_written+head->write_bytes-head_written
        <<" reopen_ns="<<elapsed<<" cpu_ticks="<<cpu_ticks<<" clock_hz="<<CLOCKS_PER_SEC
        <<" logical_bytes="<<logical_bytes<<" workload="<<workload
        <<" objects="<<layout.objects<<" object_tree_height="<<layout.height
        <<" image_physical_bytes="<<layout.physical_end
        <<" stored_payload_bytes="<<layout.stored_payload_bytes<<" pass="<<pass<<'\n';
    require(image->write_bytes==bytes_written && head->write_bytes==head_written,
        "clean indexed reopen rewrote the image or selector");
  }
  const IndexedProfilePhase readback("independent_readback",measure_phases,*image,head.get());
  const auto restored=NativeFilesystemSnapshot::open_image(image,source.image_storage());
  require(restored.sequence()==source.sequence(),"scaled writable reopen selected a different namespace");
  verify(restored);
  readback.report();
  require(image->write_bytes==bytes_written && head->write_bytes==head_written,
      "independent CPU readback rewrote the image or selector");
  if(measure_phases)std::cout<<"indexed_profile_durable_digest image="<<profile_durable_digest(*image)
      <<" head="<<profile_durable_digest(*head)<<std::endl;
  std::cout<<"indexed_reopen_readback files="<<files<<" workload="<<workload<<" exact=1\n";
  return reopened_bytes;
}

void indexed_reopen_checks_batched_replicas() {
  const auto image=empty(),head=empty();
  const auto first=payload(9027),second=payload(9028);
  IndexedVolumeBuilder builder(PagedObjectStoreWriter::create_mirrored(image,identity(),limits,raw),
      1,4,{true,first.size()+second.size()},2);
  const std::array<IndexedInodeInput,3> inodes{{
      {1,0,0,1,1,true,"",std::nullopt,std::nullopt,std::nullopt},{2,1,first.size(),1,1,false,"first",std::nullopt,std::nullopt,std::nullopt},{3,1,second.size(),1,1,false,"second",std::nullopt,std::nullopt,std::nullopt}}};
  const std::array<IndexedExtentInput,2> extents{{{2,0,first},{3,0,second}}};
  builder.append(std::span(inodes).first(1));
  builder.append(std::span(inodes).subspan(1),extents);
  const auto source=builder.finish();
  const auto volume=identity_for(83);
  {auto owner=NativeVolumeHeadWriter::create(head,volume,source);}
  const auto offset_of=[&](const Bytes& payload) {
    const auto match=std::ranges::search(image->live,payload);
    require(!match.empty(),"batched-replica fixture did not store its raw bytes");
    return static_cast<std::uint64_t>(match.begin()-image->live.begin());
  };
  const auto first_at=offset_of(first),second_at=offset_of(second);
  require(first_at<second_at && first_at/image->failure_unit==second_at/image->failure_unit,
      "batched-replica fixture does not share a bank");
  const auto resolve=[&](const auto& id)->std::shared_ptr<StoreByteIo> {
    return id==source.identity()?image:nullptr;
  };
  const auto verify_before_fences=[&](std::uint64_t bank) {
    const auto snapshot=NativeFilesystemSnapshot::open_image(image,source.image_storage());
    const auto writes=image->write_bytes;
    image->corrupt_read_offset=second_at+bank+1;
    image->corrupt_read_number=1;
    image->matching_reads=0;
    image->corrupted_read_start=Ram::no_read_fault;
    snapshot.verify_all();
    const auto first_in_bank=first_at+bank;
    require(snapshot.storage_info().degraded_checkpoint && image->write_bytes==writes &&
        image->corrupted_read_start/image->failure_unit==first_in_bank/image->failure_unit &&
        image->corrupted_read_start<=first_in_bank,
        "decoded audit lost verified survivors or accepted a degraded run");
    image->corrupt_read_offset=Ram::no_read_fault;
    require(snapshot.read_inode(2,0,checked_read_size(first.size()))==first &&
        snapshot.read_inode(3,0,checked_read_size(second.size()))==second,
        "degraded decoded audit changed the recoverable files");
  };
  verify_before_fences(0);
  verify_before_fences(image->failure_unit);

  // A fault in either bank invalidates the paired observation even when
  // the first decoded child would not encounter the damaged byte.
  const auto objects=PagedObjectStoreSnapshot::open(image,limits);
  const auto first_inode=offset_of(objects.read((1ULL<<63)|2));
  const auto second_inode=offset_of(objects.read((1ULL<<63)|3));
  require(first_inode<second_inode && first_inode/image->failure_unit==second_inode/image->failure_unit,
      "inode read window fixture does not share a bank");
  for(const auto bank:std::array<std::uint64_t,2>{0,image->failure_unit}) {
    auto snapshot=NativeFilesystemSnapshot::open_image(image,source.image_storage());
    const auto writes=image->write_bytes;
    image->corrupt_read_offset=second_inode+bank+1;
    image->corrupt_read_number=1;
    image->matching_reads=0;
    image->corrupted_read_start=Ram::no_read_fault;
    snapshot.verify_all();
    image->corrupt_read_offset=Ram::no_read_fault;
    require(snapshot.storage_info().degraded_checkpoint && image->corrupted_read_start<=first_inode+bank &&
        image->write_bytes==writes && snapshot.read_inode(2,0,checked_read_size(first.size()))==first &&
        snapshot.read_inode(3,0,checked_read_size(second.size()))==second,
        "namespace run accepted a failed observation or lost checked inode content");
  }

  const auto reject_after_fences=[&](std::uint64_t first_frame,std::uint64_t second_frame,std::uint64_t bank,bool both) {
    const auto writes=image->write_bytes+head->write_bytes;
    const auto image_fences=image->flushes,head_fences=head->flushes;
    image->corrupt_read_offset=second_frame+bank+1;
    image->corrupt_read_number=2;
    image->corrupt_followup_offset=both?second_frame+image->failure_unit+1:Ram::no_read_fault;
    image->matching_reads=0;
    image->corrupted_read_start=Ram::no_read_fault;
    refuses(NativeFsErrorCode::invalid_operation,[&] {
      (void)NativeFileSession::resume_closed_indexed_volume(head,volume,1,resolve,raw);
    });
    const auto last_bank=both?image->failure_unit:bank;
    const auto first_peer_at=first_frame+last_bank;
    require(image->corrupted_read_start/image->failure_unit==first_peer_at/image->failure_unit &&
        image->corrupted_read_start<=first_peer_at && image->flushes==image_fences+1 &&
        head->flushes==head_fences+1 && image->write_bytes+head->write_bytes==writes,
        "writable reopen did not reject an interior replica observation after both fences");
  };
  reject_after_fences(first_at,second_at,0,false);
  reject_after_fences(first_at,second_at,image->failure_unit,false);
  reject_after_fences(first_inode,second_inode,image->failure_unit,false);
  // Equality between two identically damaged observations is insufficient.
  reject_after_fences(first_at,second_at,0,true);
  image->corrupt_read_offset=Ram::no_read_fault;
  const auto session=NativeFileSession::resume_closed_indexed_volume(head,volume,1,resolve,raw);
  const auto restored=NativeFilesystemSnapshot::open_image(image,source.image_storage());
  require(restored.read_inode(2,0,checked_read_size(first.size()))==first && restored.read_inode(3,0,checked_read_size(second.size()))==second,
      "failed batched replica check changed the recoverable files");
}

void ram_range_fences_match_full_copy() {
  const auto bytes=data(91,1604);
  for(const auto unit:{4096U,65536U})for(unsigned cut=0;cut<3;++cut)for(const auto cut_write:{false,true}) {
    Ram full,ranges(Ram::FlushMode::written_ranges),journaled(Ram::FlushMode::undo_journal);
    const auto check=[&](const auto& action,bool fault=false) {
      for(auto* backing:std::array{&full,&ranges,&journaled}) {
        bool threw=false;
        try{action(*backing);}catch(const std::runtime_error&){threw=true;}
        require(threw==fault,"range fence changed the modeled fault outcome");
      }
      for(const auto* backing:std::array{&ranges,&journaled})
        require(full.live==backing->live && full.stable==backing->durable_bytes() && full.calls==backing->calls &&
            full.writes==backing->writes && full.flushes==backing->flushes,"range fence changed the modeled bytes");
    };
    check([&](Ram& backing){backing.failure_unit=unit;backing.failure=cut;});
    check([&](Ram& backing){backing.write_exact(120,bytes);});
    check([&](Ram& backing){backing.write_exact(unit+10,bytes);});
    check([&](Ram& backing){backing.write_exact(150,bytes);});
    check([](Ram& backing){backing.flush();});
    check([&](Ram& backing){backing.write_exact(100,bytes);});
    check([&](Ram& backing){backing.write_exact(130,bytes);});
    check([&](Ram& backing){backing.write_exact(2*unit,bytes);});
    if(cut_write)
      check([&](Ram& backing){backing.fail_at=backing.calls;backing.write_exact(unit-6,bytes);},true);
    else
      check([](Ram& backing){backing.fail_at=backing.calls;backing.flush();},true);
    check([](Ram& backing){backing.flush();});
  }
}

void indexed_audit_rereads_cached_metadata() {
  constexpr unsigned files=512,batch=64;
  const auto backing=empty();
  const auto source=[&] {
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(backing,identity(),limits,raw,PagedStoreBankLayout::compact),
        NativeIndexedDataLayout::inline_small_files);
    for(unsigned first=0;first<files;first+=batch) {
      std::vector<NativeFileMutation> edits;
      edits.reserve(2*batch);
      for(unsigned i=first;i<first+batch;++i) {
        const auto name=file((i*257)%files);
        edits.push_back(file_create(name));
        edits.push_back(file_write(name,0,payload(i)));
      }
      writer.apply(edits);
    }
    return writer.snapshot();
  }();
  PagedPhysicalRecord leaf{};
  PagedPhysicalInspection::visit(source,[&](const auto& record){if(!record.object_id)leaf=record;});
  require(leaf.primary && leaf.peer==leaf.primary+backing->failure_unit,"metadata fixture lacks a mirrored leaf");
  for(const auto offset:{leaf.primary,leaf.peer}) {
    const auto snapshot=NativeFilesystemSnapshot::open_image(backing,source.image_storage());
    const auto writes=backing->write_bytes;
    backing->corrupt_read_offset=offset+1;
    backing->corrupt_read_number=2;
    backing->matching_reads=0;
    backing->corrupted_read_start=Ram::no_read_fault;
    snapshot.verify_all();
    require(backing->matching_reads==2 && backing->corrupted_read_start==offset &&
        snapshot.storage_info().degraded_checkpoint && backing->write_bytes==writes,
        "verified inventory missed a changed copy of a cached index leaf");
    backing->corrupt_read_offset=Ram::no_read_fault;
    require(snapshot.read_inode(files+1,0,17)==payload(files-1),"cached metadata audit changed a file");
  }
}

void populated_native_snapshot(unsigned files=1024,bool reopen_only=false) {
  constexpr unsigned batch=32;
  const std::uint64_t sparse=3+files;
  constexpr auto sparse_size=(std::numeric_limits<std::uint64_t>::max)()-7;
  constexpr auto last_block=(sparse_size-1)/kNativeExtentBytes;
  auto ram=empty();
  if(files>1024)ram->capacity=192ULL*1024*1024;
  const PagedStoreLimits image_limits{ram->capacity};
  const NativeImageStorage storage{indexed.kind,ram->capacity};
  IndexedVolumeBuilder builder(PagedObjectStoreWriter::create_mirrored(ram,identity(),image_limits,raw),
      2,sparse+1,{true,files*17},(reopen_only || files>1024)?2:1);
  const std::array<IndexedInodeInput,2> root{{{1,0,0,1,1,true,"",std::nullopt,std::nullopt,std::nullopt},
      {2,1,0,2,2,true,"Data",std::nullopt,std::nullopt,std::nullopt}}};
  builder.append(root);
  refuses(NativeFsErrorCode::storage_failure,[&]{(void)NativeFilesystemSnapshot::open_image(ram,storage);});
  for(unsigned first=0;first<files;first+=batch) {
    std::vector<Bytes> contents;
    std::vector<IndexedInodeInput> inodes;
    std::vector<IndexedExtentInput> extents;
    contents.reserve(batch);inodes.reserve(batch);extents.reserve(batch);
    for(unsigned i=first;i<(std::min)(first+batch,files);++i) {
      contents.push_back(payload(i));const auto inode=std::uint64_t{3}+i;
      inodes.push_back({inode,2,contents.back().size(),2,2,false,file(i),std::nullopt,std::nullopt,std::nullopt});
      extents.push_back({inode,0,contents.back()});
    }
    builder.append(inodes,extents);
  }
  const IndexedInodeInput large{sparse,2,sparse_size,2,2,false,"z-sparse",std::nullopt,std::nullopt,std::nullopt};
  const auto a=payload(7001),b=payload(7002),c=payload(7003);
  const std::array<IndexedExtentInput,3> sparse_extents{{{sparse,127,a},{sparse,128,b},{sparse,last_block,c}}};
  builder.append({&large,1},sparse_extents);
  const auto published=builder.finish();
  const auto reopen=[&] {
    profile_indexed_reopen(ram,published,files,files*17ULL,"short_files",[&](const auto& snapshot) {
      for(unsigned i=0;i<files;++i)
        require(snapshot.read_inode(3+i,0,17)==payload(i),"scaled writable reopen changed a named file");
      require(snapshot.read_inode(sparse,127ULL*kNativeExtentBytes,17)==a &&
          snapshot.read_inode(sparse,last_block*kNativeExtentBytes,17)==c,"scaled writable reopen changed sparse data");
    });
  };
  if(reopen_only) {
    reopen();
    return;
  }
  const auto start_open=ram->read_bytes;
  const auto view=NativeFilesystemSnapshot::open_image(ram,storage);
  const auto open_bytes=ram->read_bytes-start_open;
  require(view.image_storage()==storage && view.sequence()==2 && view.identity()==identity() &&
      view.allocation_usage().live_extents==files+3,"indexed native root counts");
  const auto start_lookup=ram->read_bytes;
  const auto last=view.stat("DATA/"+file(files-1));
  const auto lookup_bytes=ram->read_bytes-start_lookup;
  require(last.inode==files+2 && last.path=="Data/"+file(files-1) && last.logical_bytes==17,
      "indexed path did not resolve persisted data");
  const auto start_scrub=ram->read_bytes,scrub_calls=ram->read_calls;
  view.verify_all();
  const auto scrub_bytes=ram->read_bytes-start_scrub;
  const auto scrub_reads=ram->read_calls-scrub_calls;
  const auto audit_read_budget=files>1024?5000ULL*files:4*view.storage_info().physical_end;
  require(scrub_bytes<audit_read_budget,
      "indexed scrub repeated object and metadata reads on the short-file fixture");
  const auto objects=PagedObjectStoreSnapshot::open(ram,image_limits);
  const auto layout=objects.info();
  // A complete raw inventory would read at least the stored payload in one
  // replica. This bound is independent of the full audit's read algorithm.
  const auto one_copy_bytes=layout.stored_payload_bytes/2;
  require(layout.mirrored_payloads && open_bytes<one_copy_bytes && lookup_bytes<one_copy_bytes,
      "indexed volume loaded whole namespace for lookup");
  std::optional<NativeDirectoryCursor> cursor;
  unsigned seen=0;
  do {
    const auto page=view.list_inode_page(2,cursor.value_or(NativeDirectoryCursor{}),29);
    for(const auto& entry:page.entries) {
      if(seen<files) {
        require(entry.path=="Data/"+file(seen) && entry.inode==3+seen &&
            view.read_inode(entry.inode,0,25)==payload(seen),"scaled native enumeration/readback");
      }else require(entry.inode==sparse && entry.logical_bytes==sparse_size,"large sparse inode metadata");
      ++seen;
    }
    cursor=page.next;
  }while(cursor);
  require(seen==files+1,"indexed directory lost a named file");
  const auto first=view.list_inode_page(2,{},1);
  require(first.next.has_value(),"missing indexed snapshot cursor");
  refuses(NativeFsErrorCode::invalid_operation,[&]{(void)published.list_inode_page(2,*first.next);});
  refuses(NativeFsErrorCode::corrupt,[&] {
    (void)NativeFilesystemSnapshot::open_image(ram,{NativeImageKind::paged,ram->capacity});
  });
  require(view.read_inode(sparse,127ULL*kNativeExtentBytes,17)==a &&
      view.read_inode(sparse,128ULL*kNativeExtentBytes,17)==b &&
      view.read_inode(sparse,last_block*kNativeExtentBytes,17)==c &&
      view.read_inode(sparse,sparse_size-3,8)==Bytes(3),"sparse block indexing or high-offset EOF");
  auto cross=Bytes(2);
  cross.insert(cross.end(),b.begin(),b.begin()+3);
  require(view.read_inode(sparse,128ULL*kNativeExtentBytes-2,5)==cross,"indexed range across sparse blocks");
  const std::array ranges{NativeInodeReadRange{sparse,128ULL*kNativeExtentBytes-2,5},
      NativeInodeReadRange{4,0,17},NativeInodeReadRange{sparse,sparse_size-3,8}};
  require(view.read_inode_ranges(ranges)==std::vector{cross,payload(1),Bytes(3)},
      "indexed range batch changed sparse reads or ordering");
  std::cout<<"indexed_volume files="<<files<<" image_bytes="<<view.storage_info().physical_end
      <<" open_read_bytes="<<open_bytes<<" lookup_read_bytes="<<lookup_bytes
      <<" scrub_read_bytes="<<scrub_bytes<<" sparse_size="<<sparse_size
      <<" scrub_read_calls="<<scrub_reads<<" object_tree_height="<<layout.height
      <<" one_copy_payload_bytes="<<one_copy_bytes<<'\n';

  if(files>1024)reopen();

  // Re-seal a semantically wrong owner through the ordinary object store.
  // Object integrity succeeds here, but the indexed reader must refuse it.
  const NativeNameIndex names(objects);
  const auto object=names.find(native_extent_key(3,0));
  require(object.has_value(),"indexed source extent not found");
  auto frame=objects.read(*object);frame.at(8)^=std::byte{2};
  {
    auto writer=PagedObjectStoreWriter::resume(ram,identity(),objects.info().generation,image_limits,raw);
    const StoreMutation wrong{*object,false,std::move(frame)};
    writer.commit({&wrong,1});
  }
  const auto malformed=NativeFilesystemSnapshot::open_image(ram,storage);
  refuses(NativeFsErrorCode::corrupt,[&]{(void)malformed.read_inode(3,0,17);});
  const std::array mixed{NativeInodeReadRange{4,0,17},NativeInodeReadRange{3,0,17}};
  refuses(NativeFsErrorCode::corrupt,[&]{(void)malformed.read_inode_ranges(mixed);});
  require(malformed.read_inode(4,0,17)==payload(1) && view.read_inode(3,0,17)==payload(0),
      "bad extent crossed ownership or changed an older root");
  refuses(NativeFsErrorCode::corrupt,[&]{malformed.verify_all();});
}

void indexed_unreachable_name_page() {
  auto image=empty();
  const auto contents=payload(943);
  {
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(image,identity(),limits,raw));
    writer.apply(std::array{file_create("document"),file_write("document",0,contents)});
  }
  const auto original=NativeFilesystemSnapshot::open_image(image,indexed);
  original.verify_all();
  const auto store=PagedObjectStoreSnapshot::open(image,limits);
  auto root=store.read(kNativeNameIndexObject,40);
  const auto field=[&](std::size_t offset) {
    std::uint64_t value=0;
    for(unsigned i=0;i<8;++i)value|=std::to_integer<std::uint64_t>(root.at(offset+i))<<(8*i);
    return value;
  };
  const auto live_page=field(16),unused_ordinal=field(24);
  require(live_page && unused_ordinal && unused_ordinal<kNativeIndexedInodeLimit-1,
      "name page inventory fixture");
  const auto orphan=kNativeNameIndexObject|unused_ordinal;
  for(unsigned i=0;i<8;++i)root.at(24+i)=static_cast<std::byte>((unused_ordinal+1)>>(8*i));
  {
    auto writer=PagedObjectStoreWriter::resume(image,identity(),store.info().generation,limits,raw);
    const std::array changes{StoreMutation{kNativeNameIndexObject,false,std::move(root)},
        StoreMutation{orphan,false,store.read(live_page,4096)}};
    writer.commit(changes);
  }
  const auto protected_objects=PagedObjectStoreSnapshot::open(image,limits);
  protected_objects.verify_all();
  const auto with_orphan=NativeFilesystemSnapshot::open_image(image,indexed);
  refuses(NativeFsErrorCode::corrupt,[&]{NativeNameIndex(protected_objects).verify_all();});
  refuses(NativeFsErrorCode::corrupt,[&]{with_orphan.verify_all();});
  require(original.read("document",0,checked_read_size(contents.size()))==contents &&
      with_orphan.read("document",0,checked_read_size(contents.size()))==contents,"orphan changed selected payload bytes");
  std::cout<<"indexed_name_page_inventory protected_orphan_refused=1 earlier_snapshot_exact=1\n";
}

void compare(const NativeFilesystemSnapshot& source,const NativeFilesystemSnapshot& indexed_copy) {
  require(source.sequence()==indexed_copy.sequence() && source.workload_info()==indexed_copy.workload_info(),
      "migration changed namespace sequence or accounting");
  const auto source_dir=source.stat("A"),target_dir=indexed_copy.stat("A");
  require(source_dir.inode==target_dir.inode && indexed_copy.list().size()==source.list().size(),
      "migration changed parent or root names");
  for(const std::string_view name:{"A/file.bin","target.bin","stable.bin"}) {
    const auto before=source.stat(name),after=indexed_copy.stat(name);
    require(before.inode==after.inode && before.parent==after.parent &&
        before.created_sequence==after.created_sequence && before.modified_sequence==after.modified_sequence &&
        before.path==after.path && before.logical_bytes==after.logical_bytes &&
        source.basic_metadata(before.inode)==indexed_copy.basic_metadata(after.inode) &&
        source.security_descriptor(before.inode)==indexed_copy.security_descriptor(after.inode) &&
        source.allocation_info(before.inode).reserved_bytes==indexed_copy.allocation_info(after.inode).reserved_bytes &&
        source.read(name,0,kNativeMaxReadBytes)==indexed_copy.read(name,0,kNativeMaxReadBytes),
        "migration changed a file, allocation or metadata");
  }
}

void migration(bool paged) {
  auto medium=empty();
  auto old=paged?NativeFilesystemWriter::initialize_shared_bases(
      PagedObjectStoreWriter::create_mirrored(medium,identity(),limits,raw)):
      NativeFilesystemWriter::initialize(ObjectStoreWriter::create(medium,identity(),raw));
  old.enable_workload_accounting();
  old.apply(baseline());
  file_apply(old,file_write("A/file.bin",kNativeExtentBytes-2,payload(12)));
  const auto target_inode=old.inspect_path("target.bin").info.inode;
  old.set_security_descriptor(target_inode,native_security_fixture::descriptor());
  old.reserve_inode_result(target_inode,8192);
  for(std::uint64_t i=1;i<=12;++i)old.set_basic_metadata(target_inode,{i,i,i,i,0x20});
  constexpr unsigned grouped_files=6;
  if(paged) {
    std::vector<NativeExtentSelection> selections;
    const auto base=data(kNativeExtentBytes,215);
    for(unsigned i=0;i<grouped_files;++i) {
      const auto path="grouped-"+std::to_string(i);
      auto bytes=base;bytes[i*731]^=std::byte{47};
      const auto result=old.apply(std::array{file_create(path),file_write(path,0,std::move(bytes))});
      selections.push_back({result.created_inodes.at(0),0});
    }
    const auto result=old.compress_shared_base(selections.front(),selections);
    require(result.applied && result.members==grouped_files,"legacy group migration fixture");
  }
  const auto source=old.snapshot();
  const auto source_bytes=medium->stable;
  const auto source_writes=medium->writes;
  auto target=empty();
  const auto compression=paged?StoreCompressionOptions{StoreCompressionMode::automatic,6,false}:raw;
  const auto copy=source.create_indexed_copy(target,identity_for(88),limits,compression);
  const auto operations=target->calls;
  copy.verify_all();
  compare(source,copy);
  require(medium->stable==source_bytes && medium->writes==source_writes &&
      copy.identity()!=source.identity(),"migration altered its source");
  if(paged) {
    require(source.shared_base_info().members==grouped_files,"legacy copy skipped shared-base source");
    for(unsigned i=0;i<grouped_files;++i) {
      const auto path="grouped-"+std::to_string(i);
      require(copy.stat(path).inode==source.stat(path).inode &&
          copy.read(path,0,kNativeExtentBytes)==source.read(path,0,kNativeExtentBytes),
          "indexed migration lost CPU-decoded shared contents");
    }
  }
  {
    const auto published=copy.storage_info().generation;
    auto candidate=image(target->stable,4096);
    auto resumed=NativeFilesystemWriter::resume(
        PagedObjectStoreWriter::resume(candidate,copy.identity(),published,limits,compression));
    const auto amount=2*kNativeExtentBytes+6U;
    file_apply(resumed,file_truncate("target.bin",amount));
    const auto info=resumed.inspect_allocation(target_inode);
    require(info.info.logical_bytes==amount && info.reserved_bytes==2*kNativeExtentBytes+kNativeAllocationUnit &&
        info.info.basic==copy.basic_metadata(target_inode) &&
        resumed.inspect_security_descriptor(target_inode)==copy.security_descriptor(target_inode),
        "first indexed transaction lost imported allocation or metadata");
    require(resumed.read_inode(target_inode,0,31)==copy.read_inode(target_inode,0,31) &&
        resumed.read_inode(target_inode,amount-6,6)==Bytes(6) && copy.stat("target.bin").logical_bytes==31,
        "first indexed transaction lost migrated input or changed its source");
    resumed.snapshot().verify_all();
  }
  // Faults in the synthetic backend cover every write and flush. The only
  // native namespace this image may expose is the complete verified copy.
  if(paged)return;
  unsigned incomplete=0,complete=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<operations;++cut) {
    auto failed=empty();failed->failure=mode;failed->fail_at=cut;
    refuses(NativeFsErrorCode::storage_failure,[&] {
      (void)source.create_indexed_copy(failed,identity_for(88),limits,raw);
    });
    auto recovered=image(failed->stable,4096);
    std::optional<NativeFilesystemSnapshot> published;
    try { published.emplace(NativeFilesystemSnapshot::open_image(recovered,indexed)); }
    catch(const std::runtime_error&) {}
    if(published){published->verify_all();compare(source,*published);++complete;}
    else ++incomplete;
    require(medium->stable==source_bytes && medium->writes==source_writes,"faulted migration altered source");
  }
  require(incomplete>0 && complete>0,"interruption matrix did not reach both publication states");
  std::cout<<"indexed_import_faults="<<complete+incomplete<<" unpublished="<<incomplete
      <<" verified_published="<<complete<<'\n';
}

NativeFilesystemWriter new_writer(const std::shared_ptr<Ram>& ram,PagedStoreLimits capacity=limits) {
  return NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(ram,identity(),capacity,raw));
}

void indexed_overwrite_checks_existing_extent() {
  auto original=data(1024,9131),replacement=data(original.size(),9132),suffix=data(37,9133);
  original.back()=replacement.back()=suffix.back()=std::byte{1};
  for(bool damage:{false,true}) {
    auto backing=empty();
    auto writer=new_writer(backing);
    writer.apply(std::array{file_create("data"),file_write("data",0,original)});
    const auto retained=writer.snapshot();
    if(!damage) {
      file_apply(writer,file_write("data",0,replacement));
      const auto replaced=writer.snapshot();
      file_apply(writer,file_write("data",replacement.size(),suffix));
      auto grown=replacement;
      grown.insert(grown.end(),suffix.begin(),suffix.end());
      require(retained.read("data",0,checked_read_size(grown.size()))==original &&
          replaced.read("data",0,checked_read_size(grown.size()))==replacement &&
          writer.snapshot().read("data",0,checked_read_size(grown.size()))==grown,
          "indexed overwrite or extent growth changed retained or current bytes");
      writer.snapshot().verify_all();
      continue;
    }
    const auto first=std::ranges::search(backing->live,original);
    require(!first.empty(),"overwrite fixture is missing the first payload replica");
    const auto second=std::ranges::search(std::ranges::subrange(first.end(),backing->live.end()),original);
    require(!second.empty(),"overwrite fixture is missing the second payload replica");
    for(auto at:{first.begin(),second.begin()}) {
      const auto offset=static_cast<std::size_t>(at-backing->live.begin());
      backing->live[offset]^=std::byte{1};
      backing->stable[offset]^=std::byte{1};
    }
    const auto faulted=backing->stable;
    const auto calls=backing->calls;
    const std::array edits{file_create("unpublished"),file_write("data",0,replacement)};
    refuses(NativeFsErrorCode::storage_failure,[&]{writer.apply(edits);});
    require(backing->calls==calls && backing->live==faulted && backing->stable==faulted &&
        writer.snapshot().sequence()==retained.sequence(),
        "indexed whole overwrite crossed publication after losing both prior replicas");
  }
}

NativeFilesystemWriter resume_writer(const std::shared_ptr<Ram>& ram,std::uint64_t generation) {
  return NativeFilesystemWriter::resume(
      PagedObjectStoreWriter::resume(ram,identity(),generation,limits,raw));
}

// Alternation must decode each verified base only once per admitted batch,
// but no previous query or unused EOF output may enlarge its cache grant.
void indexed_batch_base_reuse(std::uint32_t unit) {
  auto backing=empty();
  backing->failure_unit=unit;
  auto writer=new_writer(backing);
  std::array<Bytes,6> payloads{data(kNativeExtentBytes,2891),{},data(kNativeExtentBytes,6203),{},
      data(kNativeExtentBytes,9349),{}};
  payloads[1]=payloads[0];
  payloads[3]=payloads[2];
  payloads[5]=payloads[4];
  payloads[1][741]^=std::byte{19};
  payloads[3][851]^=std::byte{31};
  payloads[5][961]^=std::byte{43};
  const auto created=writer.apply(std::array{file_create("a"),file_write("a",0,payloads[0]),
      file_create("ap"),file_write("ap",0,payloads[1]),file_create("b"),file_write("b",0,payloads[2]),
      file_create("bp"),file_write("bp",0,payloads[3]),
      file_create("c"),file_write("c",0,payloads[4]),file_create("cp"),file_write("cp",0,payloads[5])});
  const auto& inodes=created.created_inodes;
  for(unsigned i:{0U,2U,4U}) {
    const std::array<NativeExtentSelection,2> group{{{inodes.at(i),0},{inodes.at(i+1),0}}};
    require(writer.compress_shared_base(group.front(),group).members==group.size(),
        "alternating range fixture did not publish both members");
  }
  const auto snapshot=writer.snapshot();
  const auto store=PagedObjectStoreSnapshot::open(backing,limits);
  std::vector<PagedPhysicalRecord> bases;
  PagedPhysicalInspection::visit(store,[&](const auto& r) {
    if((r.object_id&kNativeGroupBaseBit) && r.stored_bytes==kNativeExtentBytes+8)bases.push_back(r);
  });
  require(bases.size()==3 && std::ranges::all_of(bases,[](const auto& r){return r.peer!=0;}),"alternating fixture lacks replicated bases");
  constexpr std::uint32_t bytes=128;
  const std::array<NativeInodeReadRange,6> ranges{{{inodes[0],700,bytes},{inodes[2],800,bytes},
      {inodes[4],900,bytes},{inodes[1],700,bytes},{inodes[3],800,bytes},{inodes[5],900,bytes}}};
  const auto slice=[&](unsigned i,unsigned offset) {
    return Bytes(payloads[i].begin()+offset,payloads[i].begin()+offset+bytes);
  };
  const std::vector expected{slice(0,700),slice(2,800),slice(4,900),
      slice(1,700),slice(3,800),slice(5,900)};
  auto full=std::vector(ranges.begin(),ranges.end());
  full.push_back({inodes[0],kNativeExtentBytes,kNativeMaxReadBytes-6*bytes});
  auto constrained=full;
  // A grant of 3.5 extents funds two bases and one tile, but not three
  // bases. The cyclic sequence must evict and reread each base.
  constrained.back().bytes-=3*kNativeExtentBytes+kNativeExtentBytes/2;
  auto full_expected=expected;
  full_expected.emplace_back();
  for(const auto& base:bases) {
    backing->corrupt_read_offset=base.primary+base.header_bytes;
    backing->matching_reads=0;
    require(snapshot.read_inode_ranges(ranges)==expected && backing->matching_reads==1,
        "admitted alternating batch reread its verified base");
    require(snapshot.read_inode_ranges(ranges)==expected && backing->matching_reads==2,
        "subsequent range batch retained earlier verified data");
    backing->matching_reads=0;
    require(snapshot.read_inode_ranges(constrained)==full_expected && backing->matching_reads==2,
        "bounded two-base cache did not evict cyclic entries");
    backing->matching_reads=0;
    require(snapshot.read_inode_ranges(full)==full_expected && backing->matching_reads==2,
        "fully funded output did not use the single-base fallback");
  }
  auto recovered=image(backing->stable,unit);
  const auto reader=NativeFilesystemSnapshot::open_image(recovered,indexed);
  recovered->unreadable_offsets[0]=bases[0].primary+bases[0].header_bytes;
  require(reader.read_inode_ranges(ranges)==expected && reader.storage_info().degraded_checkpoint,
      "alternating batch did not preserve checked surviving-replica read");
  recovered->unreadable_offsets[1]=bases[0].peer+bases[0].header_bytes;
  refuses(NativeFsErrorCode::storage_failure,[&]{(void)reader.read_inode_ranges(ranges);});
  std::cout<<"indexed_batch_base_reuse unit="<<unit
      <<" bases=3 admitted_reads_per_base=1 constrained_reads_per_base=2 full_budget_reads_per_base=2 cpu_exact=1\n";
}

void indexed_partial_member_reuse(std::uint32_t unit) {
  auto backing=empty();
  backing->failure_unit=unit;
  auto writer=new_writer(backing);
  const auto a=data(kNativeExtentBytes,911),b=data(kNativeExtentBytes,912);
  auto c=data(kNativeExtentBytes,913),d=c;
  d[1235]^=std::byte{17};
  const auto created=writer.apply(std::array{
      file_create("a"),file_write("a",0,a),file_create("b"),file_write("b",0,b),
      file_create("c"),file_write("c",0,c),file_create("d"),file_write("d",0,d)});
  const auto& ids=created.created_inodes;
  const std::array<NativeExtentSelection,2> group{{{ids[2],0},{ids[3],0}}};
  require(writer.compress_shared_base(group.front(),group).members==group.size(),
      "partial read fixture did not publish both grouped members");
  const auto selected=writer.snapshot();
  const auto store=PagedObjectStoreSnapshot::open(backing,limits);
  const auto object=NativeNameIndex(store).find(native_extent_key(ids[0],0));
  require(object.has_value(),"partial read fixture lost independent record");
  PagedPhysicalRecord record{};
  PagedPhysicalInspection::visit(store,[&](const auto& r) {
    if(r.object_id==*object)record=r;
  });
  require(record.peer && record.stored_bytes==kNativeExtentBytes+kIndexedExtentHeaderBytes,
      "partial read fixture lacks replicated ordinary extent");
  constexpr std::uint32_t offset=1234,bytes=128;
  const std::array<const Bytes*,4> contents{&a,&b,&c,&d};
  std::vector<NativeInodeReadRange> ranges;
  std::vector<Bytes> expected;
  for(unsigned i=0;i<16;++i) {
    ranges.push_back({ids[i%4],offset,bytes});
    const auto& input=*contents[i%4];
    expected.emplace_back(input.begin()+offset,input.begin()+offset+bytes);
  }
  backing->corrupt_read_offset=record.primary+record.header_bytes;
  auto observed=backing->matching_reads;
  require(selected.read_inode_ranges(ranges)==expected && backing->matching_reads-observed==1,
      "partial batch reread its verified ordinary extent");
  observed=backing->matching_reads;
  require(selected.read_inode_ranges(ranges)==expected && backing->matching_reads-observed==1,
      "a new batch borrowed retained data from the previous batch");
  auto constrained=ranges;
  constrained.push_back({ids[0],kNativeExtentBytes,kNativeMaxReadBytes-16*bytes});
  auto full_expected=expected;
  full_expected.emplace_back();
  observed=backing->matching_reads;
  require(selected.read_inode_ranges(constrained)==full_expected && backing->matching_reads-observed==4,
      "full requested output budget did not refuse optional members");

  observed=backing->matching_reads;
  for(unsigned i=0;i<ranges.size();++i)
    require(writer.read_inode(ranges[i].inode,offset,bytes)==expected[i],
        "retained mixed partial read changed bytes");
  require(backing->matching_reads-observed==1,"retained ordinary member was reread");
  observed=backing->matching_reads;
  selected.verify_all();
  require(backing->matching_reads>observed,"independent verification borrowed retained member");
  const auto replacement=data(bytes,918);
  writer.write_inode(ids[0],offset,replacement);
  require(writer.read_inode(ids[0],offset,bytes)==replacement &&
      selected.read_inode(ids[0],offset,bytes)==expected.front(),
      "partial cache crossed a committed overwrite or changed a held reader");
  writer.truncate_inode(ids[0],offset+1);
  require(writer.read_inode(ids[0],offset,bytes)==Bytes{replacement.front()},
      "partial cache crossed a committed truncate");

  // At the original two-base admission threshold only one ordinary full
  // frame fits in spare payload allowance. The next required base evicts it,
  // but the dedicated tile remains and both original base slots still fit.
  IndexedSharedBaseCache cache(3*kNativeExtentBytes+kNativeExtentBytes/2);
  require(cache.bind(store),"partial member budget fixture did not bind");
  auto frame=Bytes(kNativeExtentBytes+kIndexedExtentHeaderBytes);
  std::ranges::copy(a,frame.begin()+kIndexedExtentHeaderBytes);
  cache.remember_member(ids[0],0,*object,std::move(frame),kIndexedExtentHeaderBytes);
  const auto hit=cache.find_member(ids[0],0,*object);
  require(hit && std::ranges::equal(hit->payload,a),"spare grant did not retain an ordinary frame");
  auto tile=b;
  cache.remember_tiled(ids[1],0,2,std::move(tile));
  for(std::uint64_t i=1;i<=2;++i) {
    IndexedSharedBaseRead entry{i,1,NativeGroupBase(Bytes(kNativeExtentBytes+8),8)};
    cache.remember(entry);
    require(!entry.base,"original base grant refused required cached frame");
  }
  require(!cache.find_member(ids[0],0,*object) && cache.find(1,1) && cache.find(2,1) &&
      cache.find_tiled(ids[1],0,2),"optional member displaced required base or tile");
  cache.clear();
  require(!cache.find(1,1) && !cache.find_tiled(ids[1],0,2),"cache clear retained a prior binding");

  // A retained non-tiled group member revisits its exact dependent base,
  // so later required-base admission observes the original base recency.
  IndexedSharedBaseCache dependent(5*kNativeExtentBytes+kNativeExtentBytes/2);
  require(dependent.bind(store),"dependent member fixture did not bind");
  const auto base=[&](std::uint64_t id) {
    IndexedSharedBaseRead entry{id,1,NativeGroupBase(Bytes(kNativeExtentBytes+8),8)};
    dependent.remember(entry);
    require(!entry.base,"dependent cache refused a required base");
  };
  base(1);base(2);
  auto grouped=c;
  dependent.remember_member(ids[2],0,3,std::move(grouped),0,1,1);
  const auto group_hit=dependent.find_member(ids[2],0,3);
  require(group_hit && group_hit->base==1 && std::ranges::equal(group_hit->payload,c),
      "dependent decoded member did not retain its exact base association");
  base(3);base(4);base(5);
  require(dependent.find(1,1) && !dependent.find(2,1) && !dependent.find_member(ids[2],0,3),
      "dependent member changed original base recency or outlasted its spare grant");
  std::cout<<"indexed_partial_members unit="<<unit
      <<" batch_reuse=1 retained_reuse=1 output_bound=1 base_priority=1 tile_priority=1 base_recency=1"
      <<" overwrite_exact=1 held_read_exact=1 truncate_exact=1 audit_reread=1\n";
}

void indexed_query_page_lifetime(std::uint32_t unit) {
  auto backing=empty();
  backing->failure_unit=unit;
  auto writer=new_writer(backing);
  const auto base=data(kNativeExtentBytes,2067);
  auto expected=base;
  expected.insert(expected.end(),base.begin(),base.end());
  expected[kNativeExtentBytes+721]^=std::byte{17};
  const auto created=writer.apply(std::array{file_create("D",true),file_create("D/E",true),
      file_create("D/E/file"),file_write("D/E/file",0,expected),
      file_create("D/E/peer"),file_write("D/E/peer",0,base)});
  const auto file=created.created_inodes.at(2),peer=created.created_inodes.at(3);
  const std::array<NativeExtentSelection,3> group{{{file,0},{file,1},{peer,0}}};
  require(writer.compress_shared_base(group.front(),group).members==group.size(),
      "scoped query fixture must read shared-base references");

  const auto snapshot=writer.snapshot();
  const auto index=PagedObjectStoreSnapshot::open(backing,limits);
  const auto peer_object=NativeNameIndex(index).find(native_extent_key(peer,0));
  require(peer_object.has_value(),"scoped query fixture did not publish its peer member");
  PagedPhysicalRecord anchor{},member{};
  PagedPhysicalInspection::visit(index,[&](const auto& record) {
    if(record.stored_bytes==kNativeExtentBytes+8)anchor=record;
    if(record.object_id==*peer_object)member=record;
  });
  require(anchor.peer && member.peer,"scoped query fixture did not locate grouped payload copies");
  const std::array ranges{NativeInodeReadRange{file,617,512},NativeInodeReadRange{peer,117,512},
      NativeInodeReadRange{file,kNativeExtentBytes+701,512},NativeInodeReadRange{peer,kNativeExtentBytes-7,512}};
  const auto slice=[](const Bytes& bytes,std::size_t offset,std::size_t count) {
    return Bytes(bytes.begin()+static_cast<std::ptrdiff_t>(offset),bytes.begin()+static_cast<std::ptrdiff_t>(offset+count));
  };
  const std::vector expected_ranges{slice(expected,617,512),slice(base,117,512),
      slice(expected,kNativeExtentBytes+701,512),slice(base,kNativeExtentBytes-7,7)};
  backing->corrupt_read_offset=anchor.primary+anchor.header_bytes;
  const auto batch_bytes=backing->read_bytes,batch_calls=backing->read_calls;
  require(snapshot.read_inode_ranges(ranges)==expected_ranges,"grouped range batch changed bytes, order or EOF");
  const auto anchor_reads=backing->matching_reads;
  std::cout<<"indexed_range_batch failure_unit="<<unit<<" ranges="<<ranges.size()
      <<" anchor_reads="<<anchor_reads<<" read_calls="<<backing->read_calls-batch_calls
      <<" read_bytes="<<backing->read_bytes-batch_bytes<<'\n';
  require(anchor_reads==1 && snapshot.read_inode_ranges(ranges)==expected_ranges && backing->matching_reads==2,
      "verified base must be reused within one batch and released before the next batch");
  backing->matching_reads=0;

  auto faulted=image(backing->stable,unit);
  const auto recovered=NativeFilesystemSnapshot::open_image(faulted,indexed);
  faulted->unreadable_offsets[0]=anchor.primary+anchor.header_bytes;
  require(recovered.read_inode_ranges(ranges)==expected_ranges,"grouped range batch failed to read a surviving base copy");
  faulted->unreadable_offsets[1]=anchor.peer+anchor.header_bytes;
  refuses(NativeFsErrorCode::storage_failure,[&]{(void)recovered.read_inode_ranges(ranges);});
  faulted->unreadable_offsets={member.primary+member.header_bytes,member.peer+member.header_bytes};
  refuses(NativeFsErrorCode::storage_failure,[&]{(void)recovered.read_inode_ranges(ranges);});

  const auto descriptor=index.read(kNativeNameIndexObject,40);
  std::uint64_t page=0;
  for(unsigned i=0;i<8;++i)page|=std::to_integer<std::uint64_t>(descriptor[16+i])<<(8*i);
  const auto frame=index.read(page,4096);
  const auto prefix=std::span(frame).first(40);
  auto& bytes=backing->live;
  const auto primary=std::ranges::search(bytes,prefix).begin();
  require(primary!=bytes.end(),"scoped query fixture did not locate its name page");
  const auto start=static_cast<std::size_t>(primary-bytes.begin());
  const auto replica=start+backing->failure_unit;
  require(replica+prefix.size()<=bytes.size() &&
      std::ranges::equal(std::span(bytes).subspan(replica,prefix.size()),prefix),
      "scoped query fixture did not locate the second name page");
  backing->corrupt_read_offset=start;
  constexpr auto length=static_cast<std::uint32_t>(2*kNativeExtentBytes);
  require(snapshot.read("D/E/file",0,length)==expected && backing->matching_reads==1,
      "independent read should verify the name page once across path and grouped extents");
  require(writer.read_inode(file,0,length)==expected && backing->matching_reads==2,
      "foreground read should verify the name page once across grouped extents");

  refuses(NativeFsErrorCode::not_found,[&]{(void)snapshot.read("D/E/missing",0,1);});
  require(backing->matching_reads==3,"a later query reused a previously verified page");
  bytes[start]^=std::byte{1};
  require(snapshot.read("D/E/file",0,length)==expected && snapshot.storage_info().degraded_checkpoint,
      "cache survived a failed query or hid a single damaged name page");
  bytes[replica]^=std::byte{1};
  refuses(NativeFsErrorCode::storage_failure,[&]{(void)snapshot.read("D/E/file",0,length);});
  bool scrub_refused=false;
  try {snapshot.verify_all();}
  catch(const std::runtime_error&) {scrub_refused=true;}
  require(scrub_refused,"independent scrub accepted two damaged name page copies");
  std::cout<<"indexed_query_pages verified_once=true cache_released_after_error=true"
      <<" survivor_verified=true both_copies_rejected=true\n";
}

void indexed_extent_advice() {
  constexpr std::uint64_t block=1ULL<<20,offset=block*kNativeExtentBytes;
  constexpr std::uint32_t header_bytes=24;
  constexpr StoreCompressionOptions fast{StoreCompressionMode::fast,1,false};
  const auto plain=native_lz4_fixture::source();
  require(plain.back()!=std::byte{},"indexed advice fixture must retain a complete extent");
  const auto alternative=native_lz4_fixture::alternative_block(plain);
  const NativeLz4ExtentCandidate valid{block,alternative};
  const auto run=[&](std::span<const std::byte> bytes,std::span<const NativeLz4ExtentCandidate> candidates,
      StoreCompressionOptions compression) {
    auto ram=empty();
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(ram,identity(),limits,compression));
    const auto created=file_create("target");
    writer.apply({&created,1});
    auto session=NativeFileSession::create(std::move(writer));
    const auto handle=session.open("target",{true,true,true});
    const auto prior=session.snapshot();
    const auto written=session.write_storage_with_lz4_result(handle,offset,bytes,candidates);
    require(written.offset==offset && written.bytes==bytes.size() &&
        written.state.info.logical_bytes==offset+bytes.size(),"indexed advice changed committed write facts");
    session.cleanup(handle,false);
    session.close(handle);
    const auto reopened=NativeFilesystemSnapshot::open_image(ram,indexed);
    reopened.verify_all();
    require(reopened.read("target",offset,static_cast<std::uint32_t>(bytes.size()))==Bytes(bytes.begin(),bytes.end()) &&
        prior.read("target",offset,1).empty(),"indexed advice changed current or retained bytes");
    const auto objects=PagedObjectStoreSnapshot::open(ram,limits);
    const auto extent=objects.stat(kNativeIndexedDataObject|1);
    require(extent && extent->logical_bytes==header_bytes+bytes.size(),"indexed advice changed data framing");
    return std::pair{extent->stored_payload_bytes,std::move(ram->stable)};
  };

  const auto baseline=run(plain,{},fast);
  const auto advised=run(plain,{&valid,1},fast);
  if(store_lz4_available()) {
    require(advised.first==alternative.size()+header_bytes && advised.first!=baseline.first,
        "indexed store did not select the independently supplied LZ4 representation");
  }else require(advised==baseline,"missing LZ4 changed CPU fallback");
  const auto malformed=std::array{std::byte{0xf0},std::byte{0xff}};
  const NativeLz4ExtentCandidate invalid{block,malformed},unrelated{block+1,alternative};
  const std::array duplicate{valid,NativeLz4ExtentCandidate{block,{}}};
  require(run(plain,{&invalid,1},fast)==baseline && run(plain,{&unrelated,1},fast)==baseline &&
      run(plain,duplicate,fast)==baseline,"invalid, misaddressed or ambiguous indexed advice changed CPU bytes");
  auto changed=plain;
  changed[8193]^=std::byte{0x21};
  require(run(changed,{&valid,1},fast)==run(changed,{},fast) &&
      run(plain,{&valid,1},raw)==run(plain,{},raw),
      "stale indexed advice or raw mode changed the accepted CPU representation");
  const auto partial=std::span<const std::byte>(plain).first(plain.size()-3);
  require(run(partial,{&valid,1},fast)==run(partial,{},fast),"full extent advice overrode a partial indexed extent");
  std::cout<<"indexed_lz4_advice decoder="<<store_lz4_available()<<" offset="<<offset
      <<" CPU_payload="<<baseline.first<<" advised_payload="<<advised.first<<'\n';
}
void indexed_extent_read_route() {
  constexpr StoreCompressionOptions fast{StoreCompressionMode::fast,1,false};
  auto ram=empty();
  auto writer=NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(ram,identity(),limits,fast));
  const auto created=file_create("read-target");
  writer.apply({&created,1});
  auto session=NativeFileSession::create(std::move(writer));
  const auto reader=session.open("read-target",{true,true,true});
  const auto plain=native_lz4_fixture::source();
  const auto encoded=native_lz4_fixture::alternative_block(plain);
  const NativeLz4ExtentCandidate hint{1,encoded};
  const auto offset=kNativeExtentBytes;
  (void)session.write_storage_with_lz4_result(reader,offset,plain,{&hint,1});

  struct ReadyRoute final:detail::NativeLz4ReadRoute {
    std::optional<Bytes> ready;
    detail::NativeLz4ReadKey key{};
    std::size_t offers=0,rejections=0,encoded_bytes=0;
    std::optional<Bytes> try_ready(const detail::NativeLz4ReadKey& offered,
        std::span<const std::byte> bytes) noexcept override {
      key=offered;
      ++offers;
      encoded_bytes=bytes.size();
      return std::exchange(ready,std::nullopt);
    }
    void reject(const detail::NativeLz4ReadKey& rejected) noexcept override {
      if(rejected==key)++rejections;
    }
  } route;

  require(session.read(reader,0,8,&route)==Bytes(8) && route.offers==0,
      "sparse reads offered backing bytes");
  require(session.read(reader,offset,static_cast<std::uint32_t>(plain.size()),&route)==plain,
      "unavailable route changed the CPU read");
  if(!store_lz4_available()) {
    require(route.offers==0,"codec-free recovery offered LZ4");
    return;
  }

  const auto store=PagedObjectStoreSnapshot::open(ram,limits);
  const auto frame=store.read(kNativeIndexedDataObject|1);
  require(route.offers==1 && route.key.image==identity() && route.key.object==(kNativeIndexedDataObject|1) &&
      route.key.generation>0 && route.key.decoded_bytes==frame.size() &&
      route.key.decoded_digest==detail::record_digest(frame) && route.encoded_bytes==encoded.size()+24,
      "wrong exact native LZ4 frame binding");
  const auto before=route.key;
  route.ready=frame;
  require(session.read(reader,offset-3,7,&route)==Bytes({std::byte{},std::byte{},std::byte{},
      plain[0],plain[1],plain[2],plain[3]}) && route.offers==2 && route.rejections==0,
      "correct ready frame or sparse-bounded range failed");

  // A previously verified CPU-only partial member must not bypass an
  // explicit route's frame validation and completion disposition.
  require(session.read(reader,offset,1)==Bytes{plain[0]}, "CPU partial member changed bytes");
  route.ready=Bytes(1);
  require(session.read(reader,offset,1,&route)==Bytes{plain[0]} && route.rejections==1,
      "short completion changed CPU fallback");
  route.ready=frame;
  route.ready->back()^=std::byte{1};
  require(session.read(reader,offset,1,&route)==Bytes{plain[0]} && route.rejections==2,
      "wrong bytes outside the requested range bypassed decoded verification");

  const std::byte after=plain.front()^std::byte{1};
  (void)session.write(reader,offset,{&after,1});
  route.ready=frame;
  require(session.read(reader,offset,1,&route)==Bytes{after} && route.rejections==3 && route.key!=before,
      "late frame from the old object generation changed the current file");
  const auto offers=route.offers;
  require(session.read(reader,offset+plain.size(),1,&route).empty() && route.offers==offers,
      "end of file offered a decode");
  session.snapshot().verify_all();
  std::cout<<"indexed_ready_read offers="<<route.offers<<" rejected="<<route.rejections
      <<" CPU_fallback_exact=1\n";
}
void growing_native_writer() {
  using Error=NativeFsErrorCode;
  constexpr unsigned files=1024,batch=32;
  auto ram=empty();
  auto writer=new_writer(ram);
  require(writer.image_kind()==NativeImageKind::indexed_paged&&writer.snapshot().sequence()==1,
      "indexed writer did not initialize a clean empty volume");
  file_apply(writer,file_create("Data",true));
  const auto before=writer.snapshot();
  for(unsigned first=0;first<files;first+=batch) {
    std::vector<NativeFileMutation> operations;
    operations.reserve(batch*2);
    for(unsigned i=first;i<first+batch;++i) {
      const auto path="Data/"+file(i);
      operations.push_back(file_create(path));
      operations.push_back(file_write(path,0,payload(i)));
    }
    require(writer.apply(operations).created_inodes.size()==batch,"indexed writer lost a batch creation");
  }
  require(before.list_inode_page(2).entries.empty(),"indexed writer changed a retained empty directory");
  const auto written=writer.snapshot();
  const auto scrub_start=ram->read_bytes;
  written.verify_all();
  const auto scrub_bytes=ram->read_bytes-scrub_start;
  const auto update_start=ram->read_bytes;
  const auto update=file_write("data/"+file(files-1),0,payload(3000));
  const auto append=writer.apply({&update,1});
  const auto update_bytes=ram->read_bytes-update_start;
  // This fixed workload budgets one write independently of scrub work.
  constexpr auto update_read_budget=172U*1024;
  require(update_bytes<update_read_budget,"single path write exceeded its fixture read budget");
  require(written.read_inode(2+files,0,17)==payload(files-1) &&
      writer.read_inode(2+files,0,17)==payload(3000),"indexed update changed preceding snapshot bytes");
  auto current=writer.snapshot();
  unsigned seen=0;
  std::optional<NativeDirectoryCursor> cursor;
  do {
    const auto page=current.list_inode_page(2,cursor.value_or(NativeDirectoryCursor{}),41);
    for(const auto& entry:page.entries) {
      const auto expected_index=seen+1==files?3000:seen;
      require(entry.path=="Data/"+file(seen) && entry.inode==3+seen &&
          current.read_inode(entry.inode,0,100)==payload(expected_index),"indexed writer enumeration or byte readback");
      ++seen;
    }
    cursor=page.next;
  }while(cursor);
  require(seen==files && current.allocation_usage().live_extents==files &&
      writer.workload_info().committed_input_bytes==(files+1)*17 &&
      writer.flush().sequence==append.sequence,"scaled indexed writer accounting or flush");
  const auto stable=ram->stable;
  auto isolated=image(stable,4096);
  auto reopened=resume_writer(isolated,append.storage.generation);
  const auto fresh=file_apply(reopened,file_create("resumed"));
  require(fresh.created_inodes==std::vector<std::uint64_t>{3+files} &&
      reopened.inspect_path("DATA/"+file(files-1)).info.inode==2+files,
      "resumed indexed writer lost the allocator or prior names");

  constexpr auto high=(std::numeric_limits<std::uint64_t>::max)()-7;
  const auto high_data=payload(444);
  const auto sequence=
      reopened.apply(std::array{file_write("resumed",high-high_data.size(),high_data)}).sequence;
  require(reopened.read_inode(fresh.created_inodes.front(),high-high_data.size(),100)==high_data &&
      reopened.inspect_allocation(fresh.created_inodes.front()).info.logical_bytes==high,
      "indexed write at high offset did not preserve sparse EOF");
  const auto calls=isolated->calls;
  refuses(Error::limit,[&] {
    file_apply(reopened,file_write("resumed",high,high_data));
  });
  refuses(Error::not_empty,[&]{file_apply(reopened,file_remove("Data"));});
  refuses(Error::invalid_operation,[&] {
    file_apply(reopened,file_rename("Data","Data/cycle"));
  });
  const std::array rollback{file_create("rollback"),file_write("missing",0,payload(123))};
  refuses(Error::not_found,[&]{reopened.apply(rollback);});
  require(isolated->calls==calls && reopened.snapshot().sequence()==sequence && !reopened.poisoned(),
      "rejected indexed transaction reached backing or fenced healthy writer");
  refuses(Error::not_found,[&]{(void)reopened.inspect_path("rollback");});
  const std::array reset{file_truncate("resumed",high-8),file_truncate("resumed",high),
      file_truncate("resumed",3),file_truncate("resumed",high),
      file_rename("Data","Longer-Directory")};
  reopened.apply(reset);
  require(reopened.read_inode(fresh.created_inodes.front(),high-high_data.size(),100)==Bytes(high_data.size()) &&
      reopened.inspect_path("longer-directory/"+file(0)).info.inode==3,
      "indexed shrink/re-extension leaked bytes or directory rename lost descendants");
  reopened.snapshot().verify_all();
  require(ram->stable==stable,"isolated resume changed the original backing");
  std::cout<<"indexed_writer files="<<files<<" image_bytes="<<current.storage_info().physical_end
      <<" single_write_read_bytes="<<update_bytes<<" full_scrub_read_bytes="<<scrub_bytes<<'\n';
}

void indexed_capacity_and_metadata() {
  using Error=NativeFsErrorCode;
  auto ram=empty();
  auto limited=new_writer(ram,{512U*1024});
  const auto created=file_apply(limited,file_create("large"));
  const auto calls=ram->calls;
  refuses(Error::limit,[&]{file_apply(limited,file_write("large",0,data(8*kNativeExtentBytes,13)));});
  require(ram->calls==calls && !limited.poisoned() && limited.snapshot().sequence()==created.sequence,
      "indexed capacity refusal crossed publication or fenced a healthy writer");
  file_apply(limited,file_write("large",0,payload(3)));
  require(limited.snapshot().read("large",0,17)==payload(3),"indexed writer did not continue after capacity refusal");

  auto roomy=empty();
  auto writer=new_writer(roomy);
  const auto contents=data(2*kStoreMaxObjectBytes+17,47);
  auto write=file_write("wide",0,contents);
  const NativeBasicMutation basic{0,1,{11,22,33,44,0x20}};
  const NativeSecurityMutation security{0,1,native_security_fixture::descriptor()};
  const std::array create{file_create("wide"),std::move(write)};
  const auto result=writer.apply_with_metadata(create,{&basic,1},{&security,1});
  const auto id=result.created_inodes.front();
  require(writer.read_inode(id,0,kNativeMaxReadBytes)==contents &&
      writer.inspect_basic_metadata(id)==basic.value && writer.inspect_security_descriptor(id)==security.value,
      "indexed writer did not publish a multimegabyte input and metadata together");
  const auto no_op=writer.enable_workload_accounting();
  require(no_op.sequence==result.sequence && no_op.storage.generation==result.storage.generation,
      "indexed accounting enable published an unchanged root");

  const std::string long_dir(99,'d'),long_leaf(99,'f');
  const std::string old="p/"+long_dir;
  writer.apply(std::array{file_create("p",true),file_create(old,true),file_create(old+"/"+long_leaf)});
  const std::string longer(99,'q');
  file_apply(writer,file_rename("p",longer));
  const auto enlarged=longer+"/"+long_dir+"/"+long_leaf;
  require(writer.inspect_path(enlarged).info.logical_bytes==0,
      "directory growth lost the indexed descendant");
  writer.snapshot().verify_all();

  auto tampered=image(roomy->stable,4096);
  const auto objects=PagedObjectStoreSnapshot::open(tampered,limits);
  auto root=objects.read(1);
  require(root.at(92)==std::byte{1},"expanding directory rename did not promote the name profile");
  root.at(92)=std::byte{0};
  auto store=PagedObjectStoreWriter::resume(tampered,identity(),objects.info().generation,limits,raw);
  const StoreMutation downgraded{1,false,std::move(root)};
  store.commit({&downgraded,1});
  refuses(Error::corrupt,[&]{(void)NativeFilesystemSnapshot::open_image(tampered,indexed).stat(enlarged);});
}

void indexed_full_directory_listing() {
  constexpr unsigned depth=12,files=1024,batch=64;
  auto medium=empty();
  auto writer=new_writer(medium);
  std::string folder="Tree";
  for(unsigned i=0;i<depth;++i) {
    file_apply(writer,file_create(folder,true));
    if(i+1<depth)folder+="/Branch";
  }
  for(unsigned first=0;first<files;first+=batch) {
    std::vector<NativeFileMutation> creates;
    for(unsigned i=first;i<first+batch;++i)creates.push_back(file_create(folder+"/"+file(i)));
    writer.apply(creates);
  }
  constexpr auto directory=depth+1;
  const auto pinned=writer.snapshot();
  writer.apply(std::array{file_rename("Tree","Moved"),file_create("Empty",true)});
  const auto moved=writer.snapshot();

  const auto first_read=medium->read_calls,first_byte=medium->read_bytes;
  const auto all=pinned.list_inode(directory);
  const auto full_calls=medium->read_calls-first_read,full_bytes=medium->read_bytes-first_byte;
  require(all.size()==files,"indexed full listing did not return every child");
  // The repeated-parent control requires 1,350 reads and 713,520 bytes.
  require(full_calls<1250 && full_bytes<600U*1024,"indexed full listing repeated directory ancestry work");
  std::optional<NativeDirectoryCursor> cursor;
  std::size_t next=0;
  do {
    const auto page=pinned.list_inode_page(directory,cursor.value_or(NativeDirectoryCursor{}),128);
    for(const auto& row:page.entries) {
      const auto& full=all.at(next);
      require(full.path==folder+"/"+file(static_cast<unsigned>(next)) &&
          full.path==row.path && full.inode==row.inode && full.parent==row.parent &&
          full.logical_bytes==row.logical_bytes && full.created_sequence==row.created_sequence &&
          full.modified_sequence==row.modified_sequence && full.directory==row.directory,
          "indexed full listing differs from its public pages");
      ++next;
    }
    cursor=page.next;
  }while(cursor);
  require(next==files,"indexed page walk did not return every child");
  const auto paged_calls=medium->read_calls-first_read-full_calls;
  const auto paged_bytes=medium->read_bytes-first_byte-full_bytes;
  std::cout<<"indexed_full_listing files="<<files<<" depth="<<depth<<" full_read_calls="<<full_calls
      <<" paged_read_calls="<<paged_calls<<" full_read_bytes="<<full_bytes<<" paged_read_bytes="<<paged_bytes<<'\n';
  const auto renamed=moved.list_inode(directory);
  require(renamed.size()==files && renamed.front().inode==all.front().inode &&
      renamed.front().path=="Moved"+all.front().path.substr(4) &&
      renamed.back().path=="Moved"+all.back().path.substr(4),"indexed full listing lost the selected path spelling");
  require(moved.list("Empty").empty(),"indexed full listing added entries to an empty directory");
  refuses(NativeFsErrorCode::not_directory,[&]{(void)pinned.list_inode(all.front().inode);});
}

bool same_directory_record(const NativeDirectoryRecord& left,const NativeDirectoryRecord& right) {
  const auto& a=left.state.info;const auto& b=right.state.info;
  return left.name==right.name && a.inode==b.inode && a.logical_bytes==b.logical_bytes &&
      a.modified_sequence==b.modified_sequence && a.basic==b.basic && a.directory==b.directory &&
      a.delete_pending==b.delete_pending && a.unlinked==b.unlinked &&
      left.state.reserved_bytes==right.state.reserved_bytes;
}

void indexed_path_list_query(std::uint32_t unit) {
  auto seed=empty();seed->failure_unit=unit;
  auto writer=NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(seed,identity(),limits,raw),
      NativeIndexedDataLayout::packed_small_file_inodes);
  constexpr unsigned entries=129;
  writer.apply(std::array{file_create("Outer",true),file_create("Outer/Nested",true),
      file_create("Outer/Other",true),file_create("Outer/Other/untouched")});
  for(unsigned first=0;first<entries;first+=16) {
    std::vector<NativeFileMutation> batch;
    for(unsigned i=first;i<(std::min)(first+16,entries);++i) {
      auto name="Outer/Nested/"+file(i);
      batch.push_back(file_create(name));
      if(i%64==0)batch.push_back(file_write(name,0,payload(i)));
    }
    writer.apply(batch);
  }
  constexpr auto path="outer/NESTED";
  const auto measure=[](const Ram& medium){return std::pair{medium.read_calls,medium.read_bytes};};
  const auto delta=[](auto end,auto start){return std::pair{end.first-start.first,end.second-start.second};};
  auto control=image(seed->stable,unit);
  const auto store=PagedObjectStoreSnapshot::open(control,limits);
  const IndexedVolumeView split(store,store.read(1,kIndexedVolumeRootMaximumBytes));
  auto start=measure(*control);
  const auto baseline=split.list_all(split.resolve(path).inode);
  const auto baseline_work=delta(measure(*control),start);

  auto current=image(seed->stable,unit);
  const auto snapshot=NativeFilesystemSnapshot::open(PagedObjectStoreSnapshot::open(current,limits));
  start=measure(*current);
  const auto rows=snapshot.list(path);
  const auto work=delta(measure(*current),start);
  const auto same=[](const NativeFileInfo& a,const NativeFileInfo& b) {
    return a.inode==b.inode && a.parent==b.parent && a.logical_bytes==b.logical_bytes &&
        a.created_sequence==b.created_sequence && a.modified_sequence==b.modified_sequence &&
        a.directory==b.directory && a.path==b.path;
  };
  require(rows.size()==entries && std::ranges::equal(rows,baseline,same),
      "path-scoped indexed listing changed ordered metadata");
  for(unsigned i=0;i<entries;++i)
    require(rows[i].path=="Outer/Nested/"+file(i) && !rows[i].directory &&
        rows[i].logical_bytes==(i%64==0?17U:0U),"path-scoped indexed listing differs from authored names or sizes");
  require(work.first<baseline_work.first && work.second<baseline_work.second,
      "path resolution and directory listing did not share checked metadata");

  const auto missing=[&](std::string_view name,bool parent) {
    try{(void)snapshot.list(name);}
    catch(const NativeFsError& error) {
      require(error.code()==NativeFsErrorCode::not_found && error.missing_parent()==parent,
          "path-scoped listing changed missing-name or missing-parent status");
      return;
    }
    throw std::runtime_error("absent indexed directory unexpectedly listed");
  };
  missing("Outer/Nested/absent",false);
  missing("Outer/absent/child",true);
  refuses(NativeFsErrorCode::not_directory,[&]{(void)snapshot.list("Outer/Nested/"+file(0));});
  start=measure(*current);
  require(std::ranges::equal(snapshot.list(path),rows,same) &&
      delta(measure(*current),start)==work,"path listing retained query state across calls");
  require(current->writes==0 && current->flushes==0 && current->live==seed->stable,
      "path listing mutated the ordinary valid backing");

  auto unavailable=image(seed->stable,unit);
  const auto failed=NativeFilesystemSnapshot::open(PagedObjectStoreSnapshot::open(unavailable,limits));
  unavailable->maximum_read_bytes=0; // Refuse the backing read; do not corrupt an image.
  refuses(NativeFsErrorCode::storage_failure,[&]{(void)failed.list(path);});
  require(unavailable->writes==0 && unavailable->flushes==0 && unavailable->live==seed->stable,
      "path listing storage refusal mutated the backing");
  std::cout<<"indexed_path_list_query unit="<<unit<<" entries="<<entries
      <<" split_reads="<<baseline_work.first<<" path_reads="<<work.first
      <<" split_bytes="<<baseline_work.second<<" path_bytes="<<work.second<<'\n';
}

// Exercise the short first-batch boundary and a wide directory whose
// neighboring parents share name pages. Compare all fields with public pages.
void indexed_full_listing_matrix(std::uint32_t unit,NativeIndexedDataLayout layout,bool shuffled=true,
    bool query_scope=false) {
  auto medium=empty();medium->failure_unit=unit;
  auto writer=NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(medium,identity(),limits,raw),layout);
  constexpr std::array sizes{0U,1U,63U,64U,65U,129U,1025U,7U};
  std::vector<std::pair<std::string,unsigned>> records;
  for(unsigned d=0;d<sizes.size();++d) {
    const auto parent="Dir"+std::to_string(d);
    file_apply(writer,file_create(parent,true));
    for(unsigned i=0;i<sizes[d];++i)records.emplace_back(parent+"/"+file(i),i);
  }
  std::mt19937 random(7181);
  if(shuffled)std::shuffle(records.begin(),records.end(),random);
  for(std::size_t first=0;first<records.size();first+=32) {
    std::vector<NativeFileMutation> creates;
    for(std::size_t i=first;i<(std::min)(first+32,records.size());++i) {
      const auto& [path,index]=records[i];
      creates.push_back(file_create(path,index%13==0));
      if(index%13!=0 && index%7==0)creates.push_back(file_write(path,0,payload(index)));
    }
    writer.apply(creates);
  }
  const auto same=[](const NativeFileInfo& a,const NativeFileInfo& b) {
    return a.inode==b.inode && a.parent==b.parent && a.logical_bytes==b.logical_bytes &&
        a.created_sequence==b.created_sequence && a.modified_sequence==b.modified_sequence &&
        a.directory==b.directory && a.path==b.path;
  };
  const auto pinned=writer.snapshot();
  pinned.verify_all();
  std::uint64_t full_calls=0,full_bytes=0,paged_calls=0,paged_bytes=0,writer_calls=0,writer_bytes=0;
  for(unsigned d=0;d<sizes.size();++d) {
    const auto parent="Dir"+std::to_string(d);
    const auto id=pinned.stat(parent).inode;
    auto calls=medium->read_calls,bytes=medium->read_bytes;
    const auto all=pinned.list_inode(id);
    full_calls+=medium->read_calls-calls;full_bytes+=medium->read_bytes-bytes;
    require(all.size()==sizes[d],"whole directory traversal changed cardinality");
    calls=medium->read_calls;bytes=medium->read_bytes;
    std::optional<NativeDirectoryCursor> cursor;std::size_t next=0;
    do {
      const auto page=pinned.list_inode_page(id,cursor.value_or(NativeDirectoryCursor{}),17);
      for(const auto& row:page.entries) {
        require(next<all.size() && same(row,all[next]) &&
            row.path==parent+"/"+file(static_cast<unsigned>(next)),
            "full directory traversal differs from keyset pages");
        ++next;
      }
      cursor=page.next;
    }while(cursor);
    require(next==all.size(),"whole directory traversal ended early");
    paged_calls+=medium->read_calls-calls;paged_bytes+=medium->read_bytes-bytes;
    calls=medium->read_calls;bytes=medium->read_bytes;
    const auto current=writer.inspect_directory(id);
    writer_calls+=medium->read_calls-calls;writer_bytes+=medium->read_bytes-bytes;
    require(std::ranges::equal(all,current,same),"writer and snapshot whole directory traversal differ");
  }
  const auto wide=pinned.stat("Dir6").inode;
  writer.apply(std::array{file_rename("Dir6","Renamed"),file_create("Dir6",true)});
  const auto renamed=writer.snapshot();
  const auto old=pinned.list_inode(wide),current=renamed.list_inode(wide);
  require(old.size()==current.size() && renamed.list("Dir6").empty(),
      "directory move changed whole directory traversal membership");
  for(std::size_t i=0;i<old.size();++i)
    require(old[i].inode==current[i].inode && current[i].path=="Renamed"+old[i].path.substr(4),
        "whole directory traversal lost the retained namespace spelling");
  renamed.verify_all();
  std::cout<<"indexed_listing_matrix unit="<<unit<<" packed="<<(layout==NativeIndexedDataLayout::packed_small_file_inodes)
      <<" shuffled="<<shuffled<<" entries="<<records.size()<<" full_calls="<<full_calls<<" full_bytes="<<full_bytes
      <<" paged_calls="<<paged_calls<<" paged_bytes="<<paged_bytes<<" writer_calls="<<writer_calls
      <<" writer_bytes="<<writer_bytes<<" exact=1\n";
  if(!query_scope)return;
  auto session=NativeFileSession::create(std::move(writer));
  const auto collect=[&](const NativeFileHandle& handle,std::size_t maximum,bool reuse) {
    std::vector<NativeDirectoryRecord> entries;
    if(reuse) {
      require(session.visit_directory_pages(handle,{},maximum,[&](const NativeDirectoryRecordPage& page) {
        entries.insert(entries.end(),page.entries.begin(),page.entries.end());
        return maximum;
      }),"directory visitor stopped a complete enumeration");
      return entries;
    }
    std::string marker;
    for(;;) {
      auto page=session.list_page(handle,marker,maximum);
      if(page.more) {
        require(!page.entries.empty() && page.entries.back().name!=marker,"directory query did not advance");
        marker=page.entries.back().name;
      }
      entries.insert(entries.end(),std::make_move_iterator(page.entries.begin()),
          std::make_move_iterator(page.entries.end()));
      if(!page.more)return entries;
    }
  };
  for(auto maximum:{1U,17U,32U}) {
    std::uint64_t baseline_calls=0,baseline_bytes=0,reuse_calls=0,reuse_bytes=0;
    for(unsigned d=0;d<sizes.size();++d) {
      const auto parent=d==6?std::string("Renamed"):"Dir"+std::to_string(d);
      const auto handle=session.open(parent,{true,false,false},NativeOpenKind::directory);
      auto calls=medium->read_calls,bytes=medium->read_bytes;
      const auto baseline=collect(handle,maximum,false);
      const auto prior_calls=medium->read_calls-calls,prior_bytes=medium->read_bytes-bytes;
      baseline_calls+=prior_calls;baseline_bytes+=prior_bytes;
      calls=medium->read_calls;bytes=medium->read_bytes;
      const auto candidate=collect(handle,maximum,true);
      reuse_calls+=medium->read_calls-calls;reuse_bytes+=medium->read_bytes-bytes;
      require(candidate.size()==sizes[d] && std::ranges::equal(candidate,baseline,same_directory_record),
          "query-local metadata changed a directory page");
      require(medium->read_calls-calls<=prior_calls && medium->read_bytes-bytes<=prior_bytes,
          "query-local metadata increased backing work for an individual directory");
      session.cleanup(handle,false);session.close(handle);
    }
    std::cout<<"indexed_directory_query_scope unit="<<unit<<" packed="
        <<(layout==NativeIndexedDataLayout::packed_small_file_inodes)<<" shuffled="<<shuffled
        <<" maximum="<<maximum<<" baseline_calls="<<baseline_calls<<" baseline_bytes="<<baseline_bytes
        <<" reuse_calls="<<reuse_calls<<" reuse_bytes="<<reuse_bytes<<" exact=1\n";
  }
  const auto handle=session.open("Renamed",{true,false,false},NativeOpenKind::directory);
  const auto calls=medium->read_calls,bytes=medium->read_bytes;
  const auto first=session.list_page(handle,{},32);
  const auto first_calls=medium->read_calls-calls,first_bytes=medium->read_bytes-bytes;
  require(first.entries.size()==32 && first.more,"directory query fixture lost its wide first page");
  unsigned visits=0;
  const auto stopped_calls=medium->read_calls,stopped_bytes=medium->read_bytes;
  require(!session.visit_directory_pages(handle,{},32,[&](const auto& page) {
    ++visits;
    require(page.more && std::ranges::equal(page.entries,first.entries,same_directory_record),
        "directory visitor changed the first page");
    return std::size_t{0};
  }) && visits==1,"directory visitor read beyond a stopped page");
  require(medium->read_calls-stopped_calls==first_calls && medium->read_bytes-stopped_bytes==first_bytes,
      "stopped directory visitor increased first-page backing work");
  refuses(NativeFsErrorCode::limit,[&]{
    (void)session.visit_directory_pages(handle,{},32,[](const auto&){return std::size_t{1025};});
  });
  try {
    (void)session.visit_directory_pages(handle,{},32,[](const auto&)->std::size_t {
      throw std::runtime_error("visitor unwind");
    });
    throw std::runtime_error("directory visitor swallowed an exception");
  }catch(const std::runtime_error& error) {
    require(std::string_view(error.what())=="visitor unwind","directory visitor changed an exception");
  }
  const auto recovered=session.list_page(handle,{},32);
  require(recovered.more==first.more && std::ranges::equal(recovered.entries,first.entries,same_directory_record),
      "directory query scratch crossed a refused or unwound visitor");
  const auto file_handle=session.open("Renamed/"+file(33),{true,true,true});
  visits=0;
  std::string marker;
  require(!session.visit_directory_pages(handle,{},32,[&](const auto& page) {
    if(++visits==1) {
      marker=page.entries.back().name;
      session.create_entry("Renamed/added");
      session.set_delete(file_handle,true);
      return std::size_t{32};
    }
    const auto fresh=session.list_page(handle,marker,32);
    require(page.more==fresh.more && std::ranges::equal(page.entries,fresh.entries,same_directory_record) &&
        std::ranges::any_of(page.entries,[](const auto& entry){return entry.state.info.delete_pending;}),
        "directory query scratch crossed a committed edit or lost pending delete state");
    return std::size_t{0};
  }) && visits==2,"directory query edit fixture did not stop on the second page");
  const auto changed=session.list_page(handle,{},32);
  require(changed.entries.front().name=="added","directory query edit was not independently visible");
  session.set_delete(file_handle,false);
  session.cleanup(file_handle,false);session.close(file_handle);
  session.cleanup(handle,false);session.close(handle);
  session.snapshot().verify_all();
}

void indexed_directory_moves() {
  using Error=NativeFsErrorCode;
  constexpr unsigned files=384,batch=32;
  const std::string expanded="directory-with-a-longer-name";
  const auto contents=payload(101);
  const auto from_path=[](unsigned i){return "tree/branch/"+file(i);};
  auto old_medium=empty(),medium=empty();
  IndexedVolumeBuilder legacy(PagedObjectStoreWriter::create_mirrored(old_medium,identity(),limits,raw),
      1,files+4,{true,0},2);
  const std::array<IndexedInodeInput,3> dirs{{{1,0,0,1,1,true,"",std::nullopt,std::nullopt,std::nullopt},{2,1,0,1,1,true,"tree",std::nullopt,std::nullopt,std::nullopt},
      {3,2,0,1,1,true,"branch",std::nullopt,std::nullopt,std::nullopt}}};
  legacy.append(dirs);
  auto modern=new_writer(medium);
  modern.apply(std::array{file_create("tree",true),file_create("tree/branch",true)});
  for(unsigned first=0;first<files;first+=batch) {
    std::vector<IndexedInodeInput> inodes;
    std::vector<NativeFileMutation> create;
    for(unsigned i=first;i<first+batch;++i) {
      inodes.push_back({i+4,3,i?0:contents.size(),1,1,false,file(i),std::nullopt,std::nullopt,std::nullopt});
      create.push_back(file_create(from_path(i)));
    }
    if(!first) {
      const IndexedExtentInput extent{4,0,contents};
      legacy.append(inodes,{&extent,1});
      create.push_back(file_write(from_path(0),0,contents));
    } else legacy.append(inodes);
    modern.apply(create);
  }
  const auto legacy_view=legacy.finish();
  auto old=resume_writer(old_medium,legacy_view.storage_info().generation);
  const auto measure=[&](auto& writer,const auto& backing) {
    const auto reads=backing->read_calls,bytes=backing->read_bytes;
    file_apply(writer,file_rename("tree",expanded));
    const auto cost=std::pair{backing->read_calls-reads,backing->read_bytes-bytes};
    const auto view=writer.snapshot();
    require(view.stat(expanded+"/branch/"+file(0)).inode==4 &&
        view.read(expanded+"/branch/"+file(0),0,100)==contents,"indexed subtree move changed identity or bytes");
    view.verify_all();
    return cost;
  };
  const auto prior_cost=measure(old,old_medium);
  const auto current_cost=measure(modern,medium);
  std::cout<<"indexed_directory_move descendants="<<files+1<<" old_read_calls="<<prior_cost.first
      <<" new_read_calls="<<current_cost.first<<" old_read_bytes="<<prior_cost.second
      <<" new_read_bytes="<<current_cost.second<<'\n';
  require(current_cost.first*4<prior_cost.first && current_cost.second*2<prior_cost.second,
      "indexed measured directory move did not reduce descendant reads");

  // Moving an older subtree into a measured one invalidates its dependent bounds.
  old.apply(std::array{file_create("holder",true),file_create("holder/nested",true),
      file_rename(expanded,"holder/nested/tree-with-a-longer-name-than-before")});
  auto mixed=old.snapshot();
  mixed.verify_all();
  require(mixed.read("holder/nested/tree-with-a-longer-name-than-before/branch/"+file(0),0,100)==contents,
      "indexed mixed-format move lost old subtree data");

  const auto dir1=expanded+"/"+std::string(255,'x');
  const auto dir2=dir1+"/"+std::string(255,'y');
  const auto dir3=dir2+"/"+std::string(255,'z');
  const auto leaf_units=1022-dir3.size()-1;
  const auto left=dir3+"/"+std::string(leaf_units,'a');
  const auto right=dir3+"/"+std::string(leaf_units,'b');
  modern.apply(std::array{file_create(dir1,true),file_create(dir2,true),file_create(dir3,true),
      file_create(left),file_create(right)});
  const auto grows=[&] {file_apply(modern,file_rename(expanded,expanded+"x"));};
  const auto reject_growth=[&] {
    const auto writes=medium->calls;
    refuses(Error::invalid_path,grows);
    require(medium->calls==writes && !modern.poisoned(),"indexed summary overflow reached publication");
  };
  reject_growth();
  file_apply(modern,file_remove(left));
  reject_growth();
  file_apply(modern,file_remove(right));
  grows();
  std::string deep="deep";
  file_apply(modern,file_create(deep,true));
  for(unsigned i=1;i<16;++i) {
    deep+="/d";
    file_apply(modern,file_create(deep,true));
  }
  refuses(Error::invalid_path,[&]{file_apply(modern,file_rename("deep",expanded+"x/deep"));});
  modern.snapshot().verify_all();

  auto tampered=image(medium->stable,4096);
  const auto objects=PagedObjectStoreSnapshot::open(tampered,limits);
  const IndexedVolumeView view(objects,objects.read(1));
  auto root=view.inode(1);
  root.shape->replace({},IndexedPathBound{1,1});
  auto store=PagedObjectStoreWriter::resume(tampered,identity(),objects.info().generation,limits,raw);
  const StoreMutation forged{(1ULL<<63)|1,false,encode_indexed_inode(root,view.root())};
  store.commit({&forged,1});
  const auto bad=NativeFilesystemSnapshot::open_image(tampered,indexed);
  refuses(Error::corrupt,[&]{bad.verify_all();});

  auto unreachable=empty();
  IndexedVolumeBuilder cyclic(PagedObjectStoreWriter::create_mirrored(unreachable,identity(),limits,raw),
      1,4,{true,0},2);
  const std::array<IndexedInodeInput,3> island{{{1,0,0,1,1,true,"",std::nullopt,std::nullopt,std::nullopt},{2,3,0,1,1,true,"left",std::nullopt,std::nullopt,std::nullopt},
      {3,2,0,1,1,true,"right",std::nullopt,std::nullopt,std::nullopt}}};
  cyclic.append(island);
  refuses(Error::corrupt,[&]{(void)cyclic.finish();});
}

void indexed_directory_backfill() {
  using Step=NativeDirectoryBackfillStep;
  using Error=NativeFsErrorCode;
  constexpr unsigned files=130;
  const auto contents=payload(314);
  auto medium=empty();
  IndexedVolumeBuilder legacy(PagedObjectStoreWriter::create_mirrored(medium,identity(),limits,raw),
      1,files+5,{true,0},2);
  std::vector<IndexedInodeInput> inodes{{1,0,0,1,1,true,"",std::nullopt,std::nullopt,std::nullopt},{2,1,0,1,1,true,"old",std::nullopt,std::nullopt,std::nullopt},
      {3,2,0,1,1,true,"nested",std::nullopt,std::nullopt,std::nullopt},{files+4,3,contents.size(),1,1,false,"member",std::nullopt,std::nullopt,std::nullopt}};
  for(unsigned i=0;i<files;++i)inodes.push_back({i+4,2,0,1,1,false,file(i),std::nullopt,std::nullopt,std::nullopt});
  const IndexedExtentInput extent{files+4,0,contents};
  legacy.append(inodes,{&extent,1});
  const auto before=legacy.finish();
  auto writer=resume_writer(medium,before.storage_info().generation);
  const auto initial_writes=medium->calls,initial_reads=medium->read_calls;
  require(writer.directory_backfill_pending() && medium->read_calls==initial_reads,"backfill demand reads storage");
  require(writer.advance_directory_backfill()==Step::scanning && writer.advance_directory_backfill()==Step::scanning &&
      medium->calls==initial_writes,"backfill scan produced an incomplete publication");
  file_apply(writer,file_rename("old/"+file(0),"old/a longer member name"));
  Step step=Step::scanning;
  for(unsigned i=0;i<20 && step==Step::scanning;++i)step=writer.advance_directory_backfill();
  require(step==Step::published && writer.directory_backfill_pending(),"backfill did not publish the first child");
  const auto durable=writer.snapshot();
  durable.verify_all();

  auto restarted=image(medium->stable,4096);
  auto resumed=resume_writer(restarted,durable.storage_info().generation);
  unsigned published=0,steps=0;
  while(resumed.directory_backfill_pending() && ++steps<30) {
    const auto progress=resumed.advance_directory_backfill();
    require(progress==Step::scanning || progress==Step::published,"reopened backfill stopped early");
    published+=progress==Step::published;
  }
  require(published==2 && !resumed.directory_backfill_pending(),"restart repeated a durable child summary");
  const auto reads=restarted->read_calls;
  require(resumed.advance_directory_backfill()==Step::idle && restarted->read_calls==reads,
      "finished directory backfill performed backing reads");
  file_apply(resumed,file_rename("old","directory-with-a-longer-prefix"));
  const auto final=resumed.snapshot();
  final.verify_all();
  require(final.stat("directory-with-a-longer-prefix/a longer member name").inode==4 &&
      final.read("directory-with-a-longer-prefix/nested/member",0,100)==contents &&
      durable.read("old/nested/member",0,100)==contents,
      "backfill or resumed rename changed acknowledged bytes or live identity");

  auto power_source=empty();
  IndexedVolumeBuilder root_only(PagedObjectStoreWriter::create_mirrored(power_source,identity(),limits,raw),
      1,3,{true,0},2);
  const std::array<IndexedInodeInput,2> small{{{1,0,0,1,1,true,"",std::nullopt,std::nullopt,std::nullopt},{2,1,contents.size(),1,1,false,"data",std::nullopt,std::nullopt,std::nullopt}}};
  const IndexedExtentInput root_extent{2,0,contents};
  root_only.append(small,{&root_extent,1});
  const auto selected=root_only.finish().storage_info();
  const auto stable=power_source->stable;
  auto good=image(stable,4096);
  auto completed=resume_writer(good,selected.generation);
  require(completed.advance_directory_backfill()==Step::scanning,"backfill did not prepare publication");
  const auto before_calls=good->calls;
  require(completed.advance_directory_backfill()==Step::published,"backfill root was not published");
  const auto boundaries=good->calls-before_calls;
  unsigned prior=0,committed=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
    auto target=image(stable,4096);
    auto interrupted=resume_writer(target,selected.generation);
    require(interrupted.advance_directory_backfill()==Step::scanning,"backfill fault setup");
    target->failure=mode;target->fail_at=target->calls+cut;
    refuses(Error::storage_failure,[&]{(void)interrupted.advance_directory_backfill();});
    require(interrupted.poisoned(),"uncertain directory summary publication left the writer active");
    const auto recovered=NativeFilesystemSnapshot::open_image(image(target->stable,4096),indexed);
    recovered.verify_all();
    require(recovered.read("data",0,100)==contents,"summary recovery lost acknowledged payload");
    if(recovered.sequence()==1)++prior;
    else if(recovered.sequence()==2)++committed;
    else throw std::runtime_error("summary recovery selected a partial transaction");
  }
  require(prior && committed,"backfill recovery did not exercise both atomic outcomes");

  auto full=image(stable,4096);
  auto limited=NativeFilesystemWriter::resume(PagedObjectStoreWriter::resume(full,identity(),selected.generation,
      {selected.physical_end},raw));
  require(limited.advance_directory_backfill()==Step::scanning,"full-volume summary scan rejected");
  const auto calls=full->calls;
  require(limited.advance_directory_backfill()==Step::capacity && !limited.poisoned() &&
      !limited.directory_backfill_pending() && limited.advance_directory_backfill()==Step::idle && full->calls==calls,
      "capacity refusal repeated or touched a healthy checkpoint");
  std::cout<<"indexed_directory_backfill restarted_publications="<<published<<" cuts="<<prior+committed
      <<" previous="<<prior<<" committed="<<committed<<'\n';
}

void indexed_windows_names() {
  using Error=NativeFsErrorCode;
  IndexedVolumeRoot root;
  root.sequence=2;
  root.next_inode=3;
  root.name_profile=kIndexedOrdinalNames;
  IndexedInodeInput inode{2,1,0,2,2,false,"Readme",std::nullopt,std::nullopt,std::nullopt};
  auto inode_frame=encode_indexed_inode(inode,root);
  require(decode_indexed_inode_frame(inode_frame,2,root).inode.name==inode.name,"valid stored inode name changed");
  inode_frame.back()=std::byte{'/'};
  refuses(Error::corrupt,[&]{(void)decode_indexed_inode_frame(inode_frame,2,root);});

  inode.security=native_security_fixture::descriptor();
  inode_frame=encode_indexed_inode(inode,root);
  require(decode_indexed_inode_frame(inode_frame,2,root).inode.security==inode.security,"valid stored descriptor changed");
  inode_frame[inode_frame.size()-inode.security->size()]=std::byte{};
  refuses(Error::corrupt,[&]{(void)decode_indexed_inode_frame(inode_frame,2,root);});

  const auto utf8=[](std::u8string_view value){return std::string(reinterpret_cast<const char*>(value.data()),value.size());};
  const auto read_root=[](const auto& medium){return PagedObjectStoreSnapshot::open(medium,limits).read(1);};
  auto ram=empty();
  auto writer=new_writer(ram);
  file_apply(writer,file_create("Legacy"));
  const auto previous=image(ram->stable,4096);
  require(read_root(previous).at(92)==std::byte{0},"legacy-compatible names changed the root profile");

  const auto folder=utf8(u8"Caf\u00e9 \u2c62");
  const auto folder_alias=utf8(u8"CAF\u00c9 \u026b");
  const auto leaf=utf8(u8"\u2c62 \u6f22 \U0001f600.txt");
  const auto leaf_alias=utf8(u8"\u026b \u6f22 \U0001f600.TXT");
  const auto next=utf8(u8"\u767d.txt");
  const auto decomposed=utf8(u8"Cafe\u0301 \u2c62");
  const auto contents=payload(256);
  writer.apply(std::array{file_create(folder,true),file_create(folder_alias+"/"+leaf),
      file_write(folder_alias+"/"+leaf_alias,0,contents),file_create(folder+"/"+next),file_create(decomposed)});
  const auto directory=writer.inspect_path(folder).info.inode;
  const auto file_id=writer.inspect_path(folder_alias+"/"+leaf_alias).info.inode;
  require(writer.inspect_path(folder_alias+"/"+leaf_alias).info.path==folder+"/"+leaf &&
      writer.inspect_path(decomposed).info.inode!=directory && read_root(ram).at(92)==std::byte{1},
      "indexed Unicode aliases lost original spelling or collapsed distinct Unicode names");
  const auto listing=writer.snapshot();
  const auto first_page=listing.list_inode_page(directory,{},1);
  require(first_page.entries.size()==1 && first_page.entries.front().path==folder+"/"+leaf && first_page.next,
      "indexed first directory page changed the Unicode display name");
  const auto page=listing.list_inode_page(directory,*first_page.next,1);
  require(page.entries.size()==1 && page.entries.front().path==folder+"/"+next && !page.next,
      "indexed Unicode directory cursor repeated or skipped a name");
  writer.apply(std::array{file_rename(folder,folder_alias),file_rename(folder+"/"+leaf,folder+"/"+leaf_alias)});
  require(writer.inspect_path(folder+"/"+leaf).info.inode==file_id &&
      writer.inspect_path(folder+"/"+leaf).info.path==folder_alias+"/"+leaf_alias,
      "indexed case-only rename changed identity or truncated the display name");

  std::string full_name;
  for(unsigned i=0;i<255;++i)full_name+=utf8(u8"\u6f22");
  const auto first=full_name;
  const auto second=first+"/"+full_name;
  const auto third=second+"/"+full_name;
  const auto longest=third+"/"+full_name.substr(3);
  writer.apply(std::array{file_create(first,true),file_create(second,true),file_create(third,true),file_create(longest)});
  std::string supplementary;
  for(unsigned i=0;i<127;++i)supplementary+=utf8(u8"\U0001f600");
  file_apply(writer,file_create(supplementary+"a"));
  const auto calls=ram->calls;
  for(const auto& invalid:std::array{std::string("\xc0\xaf"),std::string("\xed\xa0\x80"),
        std::string("\xf4\x90\x80\x80"),std::string("a\0b",3),utf8(u8"COM\u00b9.txt"),
        utf8(u8"LpT\u00b2 .txt"),std::string("space "),std::string("a:b"),std::string("a/../b"),
        longest+"z",full_name+"z",supplementary+"ab"}) {
    refuses(Error::invalid_path,[&]{file_apply(writer,file_create(invalid));});
  }
  refuses(Error::already_exists,[&]{file_apply(writer,file_create(folder+"/"+leaf));});
  require(ram->calls==calls,"rejected Unicode publication modified backing storage");

  auto target=empty();
  auto candidate=writer.prepare_paged_recompression(target,identity_for(49),raw,false);
  unsigned steps=0;
  while(!writer.advance_paged_recompression(candidate))
    require(++steps<1000,"indexed Unicode rebuild did not finish");
  auto copy=writer.finish_paged_recompression(candidate);
  const auto restored=NativeFilesystemSnapshot::open_image(target,indexed);
  restored.verify_all();
  require(restored.read(folder+"/"+leaf,0,100)==contents && restored.list(third).front().path==longest &&
      read_root(target).at(92)==std::byte{1},"rebuild or CPU reopen lost the namespace profile or file bytes");
  const auto old=NativeFilesystemSnapshot::open_image(previous,indexed);
  old.verify_all();
  require(old.list().size()==1 && old.list().front().path=="Legacy","legacy root lost backward compatibility");

  auto frame=read_root(target);
  frame.at(92)=std::byte{2};
  const auto generation=restored.storage_info().generation;
  // Re-seal an unknown profile in an independent image.
  auto incompatible=image(target->stable,4096);
  auto store=PagedObjectStoreWriter::resume(incompatible,restored.identity(),generation,limits,raw);
  const StoreMutation unknown{1,false,std::move(frame)};
  store.commit({&unknown,1});
  refuses(Error::corrupt,[&]{(void)NativeFilesystemSnapshot::open_image(incompatible,indexed);});
  file_apply(copy,file_remove(folder+"/"+leaf));
  require(copy.snapshot().list(folder).size()==1 && restored.read(folder+"/"+leaf,0,100)==contents,
      "removing an aliased name affected a stable snapshot");
  std::cout<<"indexed_names Unicode UTF-16 limits and CPU recovery verified\n";
}

void indexed_stable_inode_io() {
  using Error=NativeFsErrorCode;
  auto ram=empty();
  auto writer=new_writer(ram);
  auto expected=payload(77);
  const auto unrelated=payload(78);
  const NativeBasicMutation basic{0,1,{11,22,33,44,2}};
  const std::array create{file_create("original"),file_write("original",0,expected)};
  const auto id=writer.apply_with_basic(create,{&basic,1}).created_inodes.front();
  const auto before=writer.snapshot();
  writer.apply(std::array{file_rename("original","renamed"),file_create("original"),
      file_write("original",0,unrelated)});

  const auto extra=data(9,546);
  const auto append=writer.write_inode_storage_result(id,(std::numeric_limits<std::uint64_t>::max)(),extra,
      {true,false},{501,true,false,true,true});
  require(append.offset==expected.size() && append.bytes==extra.size() &&
      append.state.info.inode==id && append.state.info.logical_bytes==expected.size()+extra.size() &&
      append.state.info.basic==NativeBasicMetadata{11,22,501,501,0x22},
      "indexed append did not return selected EOF and committed metadata");
  expected.insert(expected.end(),extra.begin(),extra.end());

  const auto replacement=data(5,999);
  const auto constrained=writer.write_inode_storage_result(id,expected.size()-2,replacement,{false,true});
  std::copy_n(replacement.begin(),2,expected.end()-2);
  require(constrained.bytes==2 && constrained.state.info.logical_bytes==expected.size() &&
      writer.read_inode(id,0,100)==expected && writer.snapshot().read("original",0,100)==unrelated,
      "indexed constrained write extended EOF or changed a reused name");
  const auto stable=ram->calls;
  const auto no_op=writer.write_inode_storage_result(id,(std::numeric_limits<std::uint64_t>::max)(),
      replacement,{false,true},{502,true,false,true,true});
  require(no_op.bytes==0 && no_op.transaction.sequence==constrained.transaction.sequence &&
      no_op.state.info.basic==constrained.state.info.basic && ram->calls==stable,
      "indexed constrained no-op committed data or metadata");

  constexpr auto high=(std::numeric_limits<std::uint64_t>::max)()-7;
  const auto truncate=writer.truncate_inode_storage_result(id,high,{503,false,true,false,false});
  require(truncate.state.info.logical_bytes==high && truncate.state.info.basic->last_access_time==503 &&
      writer.read_inode(id,high-5,25)==Bytes(5),"indexed truncate did not publish sparse EOF and metadata");
  writer.truncate_inode(id,5);
  writer.truncate_inode(id,expected.size());
  expected.resize(5);
  expected.resize(append.state.info.logical_bytes);
  require(writer.read_inode(id,0,100)==expected && before.read_inode(id,0,100)==payload(77),
      "indexed stable inode writes exposed discarded tails or altered pinned bytes");

  file_apply(writer,file_remove("renamed"));
  const auto call_count=ram->calls;
  refuses(Error::not_found,[&]{(void)writer.write_inode_storage_result(id,0,replacement);});
  require(ram->calls==call_count && !writer.poisoned() && writer.snapshot().read("original",0,100)==unrelated,
      "stale indexed inode wrote to a different file");
  writer.snapshot().verify_all();
}

void indexed_session_lifetimes(NativeIndexedDataLayout layout=NativeIndexedDataLayout::extents) {
  using Error=NativeFsErrorCode;
  using SessionError=NativeSessionErrorCode;
  auto ram=empty();
  auto session=NativeFileSession::create(NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(ram,identity(),limits,raw),layout),NativeDispositionPolicy::windows_global);
  const NativeFileAccess access{true,true,true};
  const auto security=native_security_fixture::descriptor();
  const NativeBasicMetadata file_basic{11,22,33,44,0x20},directory_basic{11,22,33,44,0x10};
  const auto made=session.create_open("target",false,file_basic,security,{access,{true},{true,true},false});
  const auto id=made.info.inode;
  const auto peer=session.open("TARGET",access,NativeOpenKind::file,{true},{true,true});
  const auto initial=payload(518),extra=payload(529);
  session.write(made.handle,0,initial);
  const auto unreserved=session.allocation_usage();
  const auto live_extents=layout==NativeIndexedDataLayout::extents?1U:0U;
  require(unreserved.live_extents==live_extents && unreserved.charged_extents==1,
      "indexed unreserved file accounting");
  constexpr std::uint64_t reserved=32U*1024*1024;
  session.reserve_result(made.handle,reserved);
  require(session.allocation_usage().charged_extents==reserved/kNativeExtentBytes &&
      session.allocation_info(peer).reserved_bytes==reserved,"indexed reservation count for a populated file");
  session.reserve_result(made.handle,8192);
  require(session.allocation_usage().charged_extents==1,"indexed shrink left stale reservation charges");

  session.set_delete(made.handle,true);
  const auto marked=session.snapshot();
  require(marked.needs_session_recovery() && marked.inode_state(id).delete_pending &&
      session.lookup("target").state.info.delete_pending,"indexed pending intent not visible to the owning session");
  try {
    (void)session.open("target",access);
    throw std::runtime_error("indexed delete-pending file reopened");
  }catch(const NativeSessionError& error){if(error.code()!=SessionError::delete_pending)throw;}
  session.set_delete(peer,false);
  require(!session.snapshot().needs_session_recovery(),"indexed WinFsp-global cancellation retained old intent");
  session.set_delete(made.handle,true);
  session.cleanup(made.handle,true,{88,false,true,false,false});
  const auto detached=session.snapshot();
  require(detached.needs_session_recovery() && detached.inode_state(id).unlinked &&
      detached.inode_state(id).info.path.empty() && detached.basic_metadata(id)->last_access_time==88,
      "indexed Cleanup did not publish detach and metadata together");
  refuses(Error::not_found,[&]{(void)session.lookup("target");});

  const auto replacement=session.create_open("target",false,file_basic,security,{access,{},{},false});
  const auto other=payload(1000);
  session.write(replacement.handle,0,other);
  session.write(peer,0,extra,{true,false});
  auto combined=initial;
  combined.insert(combined.end(),extra.begin(),extra.end());
  session.close(made.handle);
  require(session.read(peer,0,100)==combined && session.read(replacement.handle,0,100)==other &&
      session.security_descriptor(peer)==security,"indexed detach lost peer I/O or changed the replacement");
  const auto root=session.open("",{},NativeOpenKind::directory);
  const auto page=session.list_page(root,{},1);
  require(page.entries.size()==1 && page.entries.front().name=="target" &&
      page.entries.front().state.info.inode==replacement.info.inode && !page.more,
      "indexed session directory exposed a detached inode");
  const auto still_owned=session.snapshot();
  session.cleanup(peer,false);
  session.close(peer);
  const auto closed=session.snapshot();
  require(!closed.needs_session_recovery() && !session.reclaim_retired_inode(),
      "small indexed inode retirement left residual references");
  refuses(Error::not_found,[&]{(void)closed.read_inode(id,0,100);});
  require(still_owned.read_inode(id,0,100)==combined && marked.read_inode(id,0,100)==initial &&
      detached.read_inode(id,0,100)==initial,"retirement changed older indexed snapshots");

  const auto directory=session.create_open("temp",true,directory_basic,security,{access,{},{},false});
  session.set_delete(directory.handle,true);
  refuses(Error::invalid_operation,[&]{(void)session.create_entry("temp/child");});
  session.set_delete(directory.handle,false);
  session.create_entry("temp/child");
  refuses(Error::not_empty,[&]{session.set_delete(directory.handle,true);});
  session.cleanup(directory.handle,false);
  session.close(directory.handle);
  session.cleanup(root,false);
  session.close(root);
  session.cleanup(replacement.handle,false);
  session.close(replacement.handle);
  require(session.stats().contexts==0 && !session.poisoned(),"indexed session did not retire all contexts");
  session.snapshot().verify_all();
}

void indexed_append_components() {
  using Banks=PagedStoreBankLayout;
  const auto prefix=data(480,450);
  const Bytes suffix(2048,std::byte{0x5a});
  auto expected=prefix;
  expected.insert(expected.end(),suffix.begin(),suffix.end());
  for(auto unit:{4096U,65536U})for(auto banks:{Banks::separate,Banks::shared,Banks::compact}) {
    if(unit==65536 && banks==Banks::compact)continue;
    const auto backing=empty();
    backing->failure_unit=unit;
    const auto label=banks==Banks::separate?"separate":banks==Banks::shared?"shared":"compact";
    const auto inspect=[&](const char* stage,std::uint64_t floor,std::uint64_t before_writes,const NativeFsCommit& commit) {
      const auto reopened=NativeFilesystemSnapshot::open_image(image(backing->stable,unit),indexed);
      reopened.verify_all();
      std::uint64_t records=0,pages=0;
      const auto layout=PagedPhysicalInspection::visit(reopened,[&](const auto& record) {
        if(record.primary<floor) {
          require(record.peer<floor,"a prior record reaches into the new append span");
          return;
        }
        require(record.peer>=floor && record.peer<commit.storage.physical_end,"a new record lacks its appended peer");
        const auto bytes=2ULL*(std::uint64_t{record.header_bytes}+record.stored_bytes);
        (record.object_id?records:pages)+=bytes;
      });
      const auto& append=commit.indexed_append;
      require(append && append->image==identity() && commit.sequence==reopened.sequence() &&
          layout.end==commit.storage.physical_end && append->protected_bytes==layout.end-floor,
          "indexed append does not match the independently selected checkpoint");
      const auto& components=append->components;
      require(components.record_bytes==records && components.index_page_bytes==pages &&
          records+pages+components.padding_bytes==append->protected_bytes &&
          backing->write_bytes-before_writes==append->protected_bytes+8192,
          "append components disagree with the checked physical records or the two root writes");
      std::cout<<"indexed_append_components unit="<<unit<<" banks="<<label<<" stage="<<stage
          <<" appended="<<append->protected_bytes<<" records="<<records<<" pages="<<pages
          <<" padding="<<components.padding_bytes<<'\n';
    };
    const auto generation=[&] {
      auto writer=NativeFilesystemWriter::initialize_indexed(
          PagedObjectStoreWriter::create_mirrored(backing,identity(),limits,raw,banks),
          NativeIndexedDataLayout::inline_small_files);
      const auto apply=[&](const char* stage,std::span<const NativeFileMutation> changes) {
        const auto floor=backing->extent();
        const auto before_writes=backing->write_bytes;
        const auto result=writer.apply(changes);
        inspect(stage,floor,before_writes,result);
        return result.storage.generation;
      };
      apply("inline",std::array{file_create("target"),file_write("target",0,prefix)});
      apply("promotion",std::array{file_write("target",prefix.size(),suffix)});
      const auto old_height=PagedObjectStoreSnapshot::open(backing,limits).info().height;
      std::vector<NativeFileMutation> neighbors;
      for(unsigned entry=0;entry<72;++entry)neighbors.push_back(file_create(file(entry)));
      const auto after_split=apply("index_split",neighbors);
      require(PagedObjectStoreSnapshot::open(backing,limits).info().height>old_height,
          "append component fixture did not split the paged index");
      const auto pinned=writer.snapshot();
      require(pinned.read("target",0,kNativeMaxReadBytes)==expected,"append component fixture lost the promoted file");
      const auto inode=pinned.stat("target").inode;
      const auto prior_calls=backing->calls;
      const auto noop=writer.write_inode(inode,kNativeExtentBytes,suffix,{false,true});
      require(!noop.bytes && !noop.transaction.indexed_append && backing->calls==prior_calls,
          "a no-op returned append components");
      backing->capacity=backing->extent();
      refuses(NativeFsErrorCode::limit,[&]{file_apply(writer,file_write("target",0,prefix));});
      require(backing->calls==prior_calls && writer.snapshot().sequence()==pinned.sequence(),
          "capacity refusal changed the append component checkpoint");
      backing->capacity=limits.maximum_physical_bytes;
      return after_split;
    }();
    const auto old_end=backing->extent();
    backing->live.resize(backing->live.size()+17,std::byte{0x53});
    backing->stable=backing->live;
    auto resumed=NativeFilesystemWriter::resume(PagedObjectStoreWriter::resume(backing,identity(),generation,limits,
        StoreCompressionOptions{StoreCompressionMode::automatic,3,false}));
    const auto before_writes=backing->write_bytes;
    const auto changed=file_apply(resumed,file_write("target",prefix.size(),suffix));
    inspect("retained_tail",old_end+unit,before_writes,changed);
    require(resumed.snapshot().read("target",0,kNativeMaxReadBytes)==expected &&
        std::ranges::all_of(std::span(backing->stable).subspan(static_cast<std::size_t>(old_end),17),
            [](auto byte){return byte==std::byte{0x53};}),"reopened append modified the existing tail");
  }
}

void indexed_append_forecast_transfer() {
  constexpr std::size_t training_bytes=12289;
  constexpr unsigned batch_names=96,maximum_names=4096;
  const auto steady=data(training_bytes,830);
  const auto base=data(kNativeExtentBytes,831);
  auto member=base;
  member[training_bytes+32]^=std::byte{31};
  const auto patch=data(training_bytes,832);
  auto expected_anchor=base,expected_member=member;
  std::ranges::copy(patch,expected_anchor.begin());
  std::ranges::copy(patch,expected_member.begin());
  for(auto unit:{4096U,65536U}) {
    auto backing=empty();
    backing->failure_unit=unit;
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(backing,identity(),limits,raw,PagedStoreBankLayout::shared));
    const auto created=writer.apply(std::array{file_create("target"),file_create("anchor"),file_create("member"),
        file_write("anchor",0,base),file_write("member",0,member)}).created_inodes;
    std::uint64_t history=0,training_records=0;
    for(unsigned sample=0;sample<8;++sample) {
      const auto committed=file_apply(writer,file_write("target",0,data(training_bytes,800+sample)));
      require(committed.indexed_append && committed.indexed_append->image==identity(),"transfer training lacks append evidence");
      history=(std::max)(history,committed.indexed_append->protected_bytes);
      training_records=(std::max)(training_records,committed.indexed_append->components.record_bytes);
    }
    const auto learned_height=PagedObjectStoreSnapshot::open(backing,limits).info().height;
    require(learned_height==0 && history>=2*training_bytes && history%2==0,"transfer needs a shallow mirrored training image");
    require(training_records>=2*training_bytes && training_records%2==0,"transfer needs a raw mirrored training frame");
    const auto allowance=history/2-training_bytes;
    const auto record_allowance=training_records/2-training_bytes;
    const auto align=[](std::uint64_t bytes,std::uint64_t width){return (bytes+width-1)/width*width;};
    const auto compare=[&](const char* stage,const Bytes& prior,std::span<const NativeFileMutation> writes,
        const NativeFsCommit& published,std::uint64_t retained_span) {
      const auto& append=published.indexed_append;
      const auto prior_backing=image(prior,unit);
      const auto old_image=PagedObjectStoreSnapshot::open(prior_backing,limits);
      const auto new_image=PagedObjectStoreSnapshot::open(backing,limits);
      const auto old=old_image.info(),now=new_image.info();
      require(append && append->image==identity() && now.physical_end-old.physical_end==append->protected_bytes,
          "transfer replay lost the published growth");
      std::map<std::uint64_t,bool> previous_pages;
      PagedPhysicalInspection::visit(old_image,[&](const auto& record) {
        // The checked on-disk page header stores the level at byte 12.
        if(!record.object_id) {
          const auto level=prior.at(static_cast<std::size_t>(record.primary)+12);
          previous_pages.emplace(record.primary,level==std::byte{});
        }
      });
      std::uint32_t written_pages=0;
      std::uint64_t name_bytes=0;
      PagedPhysicalInspection::visit(new_image,[&](const auto& record) {
        if(record.primary<old.physical_end) {
          if(!record.object_id)require(previous_pages.erase(record.primary)==1,"old paged index lost its page identity");
        }else if(!record.object_id)++written_pages;
        else if(record.object_id>=kNativeNameIndexObject && record.object_id-kNativeNameIndexObject<kNativeIndexedInodeLimit)
          name_bytes+=2ULL*(std::uint64_t{record.header_bytes}+record.stored_bytes);
      });
      const auto replaced_leaves=std::ranges::count_if(previous_pages,[](const auto& entry){return entry.second;});
      const auto prior_groups=NativeFilesystemSnapshot::open_image(prior_backing,indexed).shared_base_info();
      const auto groups=writer.snapshot().shared_base_info();
      const auto& components=append->components;
      require(components.replaced_leaf_pages==static_cast<std::uint32_t>(replaced_leaves) &&
          components.replaced_index_pages==previous_pages.size() && components.written_index_pages==written_pages &&
          append->name_index_record_bytes==name_bytes && append->retired_group_members==prior_groups.members-groups.members &&
          append->retired_group_bases==prior_groups.bases-groups.bases,
          "append attribution disagrees with old and new physical index pages or dependency counts");
      const auto shape=2*align(retained_span+allowance,unit);
      // The shared-bank image aligns to the page width in each copy. Price
      // one rewritten path; extra keys and page splits can exceed it.
      const auto pages=std::uint64_t{old.height+1}*old.metadata_page_bytes;
      const auto depth=2*align(align(retained_span+record_allowance,old.metadata_page_bytes)+pages,unit);
      const auto trial=[&](std::uint64_t budget) {
        auto bounded=image(prior,unit);
        auto candidate=resume_writer(bounded,old.generation);
        const auto before_calls=bounded->calls;
        bounded->capacity=old.physical_end+budget;
        bool admitted=false;
        try {
          const auto observed=candidate.apply(writes);
          require(observed.indexed_append && observed.indexed_append->protected_bytes==append->protected_bytes &&
              observed.storage.generation==published.storage.generation && observed.sequence==published.sequence,
              "transfer replay changed the published checkpoint");
          admitted=true;
        }catch(const NativeFsError& error) {
          require(error.code()==NativeFsErrorCode::limit && std::string_view(error.what())=="RAM admission" &&
              bounded->calls==before_calls,"transfer replay reached a different refusal boundary");
        }
        require(admitted==(append->protected_bytes<=budget) && bounded->stable==(admitted?backing->stable:prior),
            "transfer replay disagreed with the exact provider ceiling or changed durable bytes");
        return admitted;
      };
      const auto admitted=trial(shape);
      const auto depth_admitted=depth==shape?admitted:trial(depth);
      if(!admitted)require(trial(append->protected_bytes),"exact growth failed to fund the transferred write");
      require(components.record_bytes+components.index_page_bytes+components.padding_bytes==append->protected_bytes,
          "transfer replay lost append byte accounting");
      std::cout<<"indexed_append_transfer unit="<<unit<<" stage="<<stage<<" base_height="<<learned_height
          <<" old_height="<<old.height<<" new_height="<<now.height<<" old_objects="<<old.objects
          <<" operations="<<writes.size()<<" span="<<retained_span<<" forecast="<<shape<<" depth_forecast="<<depth
          <<" append="<<append->protected_bytes<<" records="<<components.record_bytes
          <<" pages="<<components.index_page_bytes<<" padding="<<components.padding_bytes
          <<" admitted="<<admitted<<" depth_admitted="<<depth_admitted<<'\n';
      std::cout<<"indexed_append_paths unit="<<unit<<" stage="<<stage
          <<" replaced_leaves="<<components.replaced_leaf_pages<<" replaced_pages="<<components.replaced_index_pages
          <<" written_pages="<<components.written_index_pages<<" name_bytes="<<append->name_index_record_bytes
          <<" retired_members="<<append->retired_group_members<<" retired_bases="<<append->retired_group_bases<<'\n';
    };
    bool split=false;
    for(unsigned first=0;first<maximum_names;first+=batch_names) {
      std::vector<NativeFileMutation> changes;
      changes.push_back(file_write("target",0,steady));
      for(unsigned entry=first;entry<first+batch_names;++entry)changes.push_back(file_create(file(entry)));
      const auto before=PagedObjectStoreSnapshot::open(backing,limits).info();
      const auto prior=backing->stable;
      const auto committed=writer.apply(changes);
      const auto after=PagedObjectStoreSnapshot::open(backing,limits).info();
      if(before.height>0 && after.height>before.height) {
        compare("root_split",prior,changes,committed,training_bytes);
        split=true;
        break;
      }
    }
    require(split,"transfer replay did not split a populated paged root");
    const auto replay=[&](const char* stage,const char* path,const Bytes& bytes,std::uint64_t retained_span) {
      const auto prior=backing->stable;
      const std::array changes{file_write(path,0,bytes)};
      const auto committed=writer.apply(changes);
      compare(stage,prior,changes,committed,retained_span);
    };
    replay("deep_overwrite","target",patch,training_bytes);
    // Probe the identical first member write on the same deep, ungrouped
    // namespace before publishing the shared-base dependency.
    replay("plain_extent","anchor",patch,kNativeExtentBytes);
    file_apply(writer,file_write("anchor",0,base));
    const std::array<NativeExtentSelection,2> group{{{created[1],0},{created[2],0}}};
    require(writer.compress_shared_base(group.front(),group).applied,"transfer replay did not publish a shared base");
    const auto held=writer.snapshot();
    require(held.shared_base_info().members==2 && held.shared_base_info().bases==1,"transfer group has wrong references");
    replay("group_member","anchor",patch,kNativeExtentBytes);
    const auto other=writer.snapshot();
    require(other.shared_base_info().members==1 && other.shared_base_info().bases==1 &&
        other.read("member",0,kNativeExtentBytes)==member,"foreground replacement changed the remaining member");
    replay("last_member","member",patch,kNativeExtentBytes);
    const auto reopened=NativeFilesystemSnapshot::open_image(image(backing->stable,unit),indexed);
    reopened.verify_all();
    require(reopened.shared_base_info().members==0 && reopened.shared_base_info().bases==0 &&
        reopened.read("target",0,kNativeMaxReadBytes)==patch &&
        reopened.read("anchor",0,kNativeExtentBytes)==expected_anchor &&
        reopened.read("member",0,kNativeExtentBytes)==expected_member &&
        held.read("anchor",0,kNativeExtentBytes)==base && held.read("member",0,kNativeExtentBytes)==member,
        "forecast transfer changed the retained or independently reopened payloads");
  }
}

void indexed_group_write_reversion(bool reuse_expected) {
  constexpr auto block=kNativeExtentBytes;
  constexpr std::size_t first=block-3;
  const NativeBasicMetadata basic{11,22,33,44,0x20};
  auto left=data(block,831),right=data(block,836);
  left.back()=std::byte{0x5a};right.back()=std::byte{0xa5};
  auto left_peer=left,right_peer=right;
  left_peer[2048]^=std::byte{1};right_peer[3072]^=std::byte{2};
  auto original=left;
  original.insert(original.end(),right.begin(),right.end());
  Bytes first_edit(8,std::byte{0x17}),overlap(4,std::byte{0x89});
  for(std::size_t i=0;i<first_edit.size();++i)
    if(first_edit[i]==original[first+i])first_edit[i]^=std::byte{1};
  const Bytes restore(original.begin()+static_cast<std::ptrdiff_t>(first),
      original.begin()+static_cast<std::ptrdiff_t>(first+first_edit.size()));
  auto different=restore;
  different.back()^=std::byte{4};
  for(auto unit:{4096U,65536U}) {
    auto backing=empty();backing->failure_unit=unit;
    auto writer=new_writer(backing);
    const auto created=writer.apply(std::array{file_create("target"),file_write("target",0,original),
        file_create("left"),file_write("left",0,left_peer),
        file_create("right"),file_write("right",0,right_peer)}).created_inodes;
    const auto target=created.at(0);
    writer.set_basic_metadata(target,basic);
    const std::array<NativeExtentSelection,2> group_left{{{target,0},{created.at(1),0}}};
    const std::array<NativeExtentSelection,2> group_right{{{target,1},{created.at(2),0}}};
    require(writer.compress_shared_base(group_left.front(),group_left).members==2 &&
        writer.compress_shared_base(group_right.front(),group_right).members==2,
        "write reversion fixture needs two distinct shared groups");
    const auto placements=[&](const std::shared_ptr<Ram>& selected) {
      const auto image=PagedObjectStoreSnapshot::open(selected,limits);
      NativeNameIndex names(image);
      std::array<std::array<std::uint64_t,5>,2> result{};
      for(unsigned i=0;i<result.size();++i)
        result[i][0]=names.find(native_extent_key(target,i)).value();
      PagedPhysicalInspection::visit(image,[&](const auto& record) {
        for(auto& row:result)if(row[0]==record.object_id)
          row={record.object_id,record.primary,record.peer,record.header_bytes,record.stored_bytes};
      });
      require(result[0][1] && result[1][1] && result[0][2] && result[1][2],
          "indexed write reversion requires both mirrored member placements");
      return result;
    };
    const auto before=writer.snapshot();
    const auto physical=placements(backing);
    const auto work=before.workload_info().committed_input_bytes;
    const auto data=backing->stable;
    const auto writes=backing->calls;
    const std::array refusal{file_write("target",first,first_edit),file_create("left")};
    refuses(NativeFsErrorCode::already_exists,[&]{writer.apply(refusal);});
    require(!writer.poisoned() && backing->calls==writes && backing->stable==data &&
        writer.snapshot().sequence()==before.sequence() && placements(backing)==physical &&
        writer.workload_info().committed_input_bytes==work,"refused later namespace step published an earlier write");
    const std::array reverted{file_write("target",first,first_edit),file_write("target",first+1,overlap),
        file_write("target",first,restore)};
    const auto reverted_commit=writer.apply(reverted);
    const auto after=writer.snapshot();
    const auto groups=after.shared_base_info();
    const auto reverted_placements=placements(backing);
    require(reverted_commit.indexed_append && reverted_commit.indexed_append->retired_group_members==(reuse_expected?0U:2U) &&
        !reverted_commit.indexed_append->retired_group_bases && groups.members==(reuse_expected?4U:2U) &&
        groups.bases==2 && (reverted_placements[0]==physical[0])==reuse_expected &&
        (reverted_placements[1]==physical[1])==reuse_expected,
        "byte-exact final reversion had unexpected shared member placement");
    require(after.sequence()==before.sequence()+1 && after.stat_inode(target).modified_sequence==after.sequence() &&
        after.basic_metadata(target)==basic && after.workload_info().committed_input_bytes==
        work+first_edit.size()+overlap.size()+restore.size(),
        "write reversion skipped ordinary metadata or accepted logical-work accounting");
    const auto reopened=NativeFilesystemSnapshot::open_image(image(backing->stable,unit),indexed);
    reopened.verify_all();
    require(reopened.read("target",0,2*block)==original && reopened.read("left",0,block)==left_peer &&
        reopened.read("right",0,block)==right_peer,"reverted bytes or peer contents failed independent reopen");
    // Independently start the changed-final case at the same grouped checkpoint.
    // The control's previous reverted branch has intentionally lost two references.
    auto negative=image(data,unit);
    const auto generation=PagedObjectStoreSnapshot::open(negative,limits).info().generation;
    auto negative_writer=NativeFilesystemWriter::resume(PagedObjectStoreWriter::resume(negative,identity(),generation,limits,raw));
    require(placements(negative)==physical && negative_writer.snapshot().sequence()==before.sequence(),
        "changed-final branch did not start at the same grouped checkpoint");
    const std::array changed{file_write("target",first,first_edit),file_write("target",first,different)};
    const auto changed_commit=negative_writer.apply(changed);
    const auto changed_placements=placements(negative);
    const auto different_image=NativeFilesystemSnapshot::open_image(image(negative->stable,unit),indexed);
    different_image.verify_all();
    auto expected=original;expected[first+different.size()-1]^=std::byte{4};
    require(changed_commit.indexed_append && changed_commit.indexed_append->retired_group_members==(reuse_expected?1U:2U) &&
        !changed_commit.indexed_append->retired_group_bases && (changed_placements[0]==physical[0])==reuse_expected &&
        changed_placements[1]!=physical[1] && different_image.shared_base_info().members==(reuse_expected?3U:2U) &&
        different_image.shared_base_info().bases==2 &&
        different_image.read("target",0,2*block)==expected && after.read("target",0,2*block)==original &&
        different_image.read("left",0,block)==left_peer && different_image.read("right",0,block)==right_peer,
        "mixed exact/nonexact final comparison lost changed bytes or produced unexpected placement");
    std::cout<<"indexed_group_reversion arm="<<(reuse_expected?"candidate":"stock")<<" unit="<<unit
        <<" reverted_retired="<<reverted_commit.indexed_append->retired_group_members
        <<" changed_retired="<<changed_commit.indexed_append->retired_group_members
        <<" exact_recovery=1 refusal_unchanged=1\n";
  }
}

void indexed_inline_transitions(NativeIndexedDataLayout layout=NativeIndexedDataLayout::inline_small_files) {
  using Error=NativeFsErrorCode;
  const auto original=payload(174);
  const auto sentinel=payload(183);
  constexpr auto tail_offset=kNativeExtentBytes+119;
  auto grown=original;
  grown.resize(tail_offset);
  const auto tail=payload(176);
  grown.insert(grown.end(),tail.begin(),tail.end());
  auto sparse_small=original;
  sparse_small.resize(kIndexedInlineFileBytes);

  for(const bool promote:{true,false}) {
    auto source=empty();
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(source,identity(),limits,raw),layout);
    const auto& before=promote?sparse_small:grown;
    const auto& after=promote?grown:sparse_small;
    const auto initial=writer.apply(std::array{file_create("target"),file_write("target",0,before),
        file_create("keep"),file_write("keep",0,sentinel)});
    const auto pinned=writer.snapshot();
    pinned.verify_all();
    const auto initial_extents=promote?0U:2U;
    const auto final_extents=promote?2U:0U;
    require(pinned.allocation_usage().live_extents==initial_extents &&
        pinned.allocation_usage().charged_extents==initial_extents+(promote?2U:1U) &&
        pinned.read("target",0,kNativeExtentBytes+256)==before,"inline source placement or sparse read differs");

    const std::array changes{promote?file_write("target",tail_offset,tail):
        file_truncate("target",kIndexedInlineFileBytes),file_rename("target","after")};
    const auto stable=source->stable;
    std::size_t boundaries=0;
    {
      auto candidate=image(stable,4096);
      const auto selected=[&] {
        auto replay=resume_writer(candidate,initial.storage.generation);
        const auto start=candidate->calls;
        replay.apply(changes);
        boundaries=candidate->calls-start;
        return replay.snapshot();
      }();
      selected.verify_all();
      require(selected.allocation_usage().live_extents==final_extents &&
          selected.allocation_usage().charged_extents==final_extents+(promote?1U:2U) &&
          selected.read("after",0,kNativeExtentBytes+256)==after,"inline transition changed bytes or charge");
      auto compact=empty();
      auto detached=NativeFilesystemWriter::compact(selected,compact,identity_for(64),raw).snapshot();
      detached.verify_all();
      require(detached.read("after",0,kNativeExtentBytes+256)==after,
          "inline transition failed independent compacted readback");
    }
    unsigned previous=0,complete=0;
    for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
      auto candidate=image(stable,4096);
      auto interrupted=resume_writer(candidate,initial.storage.generation);
      candidate->failure=mode;
      candidate->fail_at=candidate->calls+cut;
      refuses(Error::storage_failure,[&]{(void)interrupted.apply(changes);});
      require(interrupted.poisoned(),"interrupted inline transition kept its writer");
      const auto recovered=NativeFilesystemSnapshot::open_image(image(candidate->stable,4096),indexed);
      recovered.verify_all();
      require(recovered.read("keep",0,100)==sentinel,"interrupted inline transition changed an unrelated file");
      if(recovered.sequence()==initial.sequence) {
        ++previous;
        require(recovered.read("target",0,kNativeExtentBytes+256)==before &&
            recovered.allocation_usage().live_extents==initial_extents,"inline recovery mixed the prior layout");
        refuses(Error::not_found,[&]{(void)recovered.stat("after");});
      }else {
        ++complete;
        require(recovered.sequence()==initial.sequence+1 && recovered.read("after",0,kNativeExtentBytes+256)==after &&
            recovered.allocation_usage().live_extents==final_extents,"inline recovery mixed the complete layout");
        refuses(Error::not_found,[&]{(void)recovered.stat("target");});
      }
    }
    require(previous && complete && source->stable==stable &&
        pinned.read("target",0,kNativeExtentBytes+256)==before,"inline faults failed to preserve both checkpoints");
    std::cout<<"inline_transition direction="<<(promote?"to_extents":"to_inline")<<" recovery_cases="<<previous+complete
        <<" previous="<<previous<<" complete="<<complete<<'\n';
  }

  auto source=empty();
  auto writer=NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(source,identity(),limits,raw),layout);
  const auto initial=writer.apply(std::array{file_create("short"),file_write("short",0,original)});
  if(layout==NativeIndexedDataLayout::inline_small_files) {
    const auto replica=image(source->stable,source->failure_unit);
    const auto object=(1ULL<<63)|initial.created_inodes.front();
    auto frame=PagedObjectStoreSnapshot::open(replica,limits).read(object);
    require(std::ranges::equal(std::span(frame).last(original.size()),original),"standalone inline suffix differs");
    frame.back()=std::byte{};
    {
      auto editor=PagedObjectStoreWriter::resume(replica,identity(),initial.storage.generation,limits,raw);
      const StoreMutation malformed{object,false,std::move(frame)};
      editor.commit({&malformed,1});
    }
    refuses(Error::corrupt,[&]{NativeFilesystemSnapshot::open_image(replica,indexed).verify_all();});
  }
  file_apply(writer,file_truncate("short",kIndexedInlineFileBytes+1));
  auto expected=original;
  expected.resize(kIndexedInlineFileBytes+1);
  require(writer.snapshot().allocation_usage().live_extents==1 &&
      writer.snapshot().read("short",0,1024)==expected,"zero-only growth did not retain leading inline bytes");
  writer.apply(std::array{file_truncate("short",0),file_truncate("short",kIndexedInlineFileBytes)});
  const auto sparse=writer.snapshot();
  sparse.verify_all();
  require(!sparse.allocation_usage().live_extents && !sparse.allocation_usage().charged_extents &&
      sparse.read("short",0,1024)==Bytes(kIndexedInlineFileBytes),"truncate and sparse regrowth revived old bytes");
}

void indexed_inode_page_inventory() {
  using Error=NativeFsErrorCode;
  auto backing=empty();
  auto writer=NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(backing,identity(),limits,raw),
      NativeIndexedDataLayout::packed_small_file_inodes);
  const auto one=payload(311),two=payload(312);
  const auto created=writer.apply(std::array{file_create("one"),file_write("one",0,one),
      file_create("two"),file_write("two",0,two)});
  const auto pinned=writer.snapshot();
  pinned.verify_all();
  const auto store=PagedObjectStoreSnapshot::open(backing,limits);
  constexpr auto page=kIndexedInodePageObject|1;
  constexpr auto standalone=1ULL<<63;
  require(store.stat(page).has_value() && !store.stat(standalone|created.created_inodes.front()) &&
      !store.stat(standalone|created.created_inodes.back()),"short inodes did not share an exclusive page");
  refuses(Error::not_directory,[&]{(void)pinned.read("one/child",0,1);});

  const auto altered=[&](StoreMutation change) {
    auto replica=image(backing->stable,4096);
    const auto generation=pinned.storage_info().generation;
    {
      auto editor=PagedObjectStoreWriter::resume(replica,identity(),generation,limits,raw);
      editor.commit({&change,1});
    }
    refuses(Error::corrupt,[&] {
      auto bad=NativeFilesystemSnapshot::open_image(replica,indexed);
      bad.verify_all();
    });
  };
  auto rows=store.read(page);
  const auto slot=created.created_inodes.front();
  const auto length_at=8+2*slot;
  const auto length=std::to_integer<unsigned>(rows.at(length_at)) |
      (std::to_integer<unsigned>(rows.at(length_at+1))<<8);
  require(length && length+24<=rows.size(),"first packed inode has no complete row");
  altered({standalone|slot,false,Bytes(rows.begin()+24,rows.begin()+24+length)});
  auto untrimmed=rows;
  untrimmed.at(24+length-1)=std::byte{};
  altered({page,false,std::move(untrimmed)});
  rows.at(length_at+1)=std::byte{0xff};
  altered({page,false,std::move(rows)});
  auto root=store.read(1);
  root.at(93)&=~std::byte{4};
  altered({1,false,std::move(root)});

  writer.apply(std::array{file_remove("one"),file_remove("two")});
  const auto current=PagedObjectStoreSnapshot::open(backing,limits);
  require(!current.stat(page),"retiring the final row left an empty inode page");
  writer.snapshot().verify_all();
  require(pinned.read("one",0,checked_read_size(one.size()))==one && pinned.read("two",0,checked_read_size(two.size()))==two,
      "reclaiming an inode page changed a pinned view");
}

void indexed_packed_audit_keeps_replica_checks() {
  constexpr unsigned files=4096,batch=32;
  constexpr PagedStoreLimits audit_limits{128ULL*1024*1024};
  auto backing=std::make_shared<Ram>(Ram::FlushMode::written_ranges),head=empty();
  backing->failure_unit=head->failure_unit=4096;
  const auto volume=identity_for(90),image_id=identity();
  const auto source=[&] {
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(backing,image_id,audit_limits,raw),
        NativeIndexedDataLayout::packed_small_file_inodes);
    file_apply(writer,file_create("Data",true));
    for(unsigned begin=0;begin<files;begin+=batch) {
      std::vector<NativeFileMutation> edits;
      edits.reserve(2*batch);
      for(unsigned i=begin;i<begin+batch;++i) {
        const auto name="Data/"+file(i*257%files);
        edits.push_back(file_create(name));
        edits.push_back(file_write(name,0,payload(i)));
      }
      writer.apply(edits);
    }
    return writer.snapshot();
  }();
  {auto owner=NativeVolumeHeadWriter::create(head,volume,source);}
  std::optional<PagedPhysicalRecord> packed_frame;
  PagedPhysicalInspection::visit(source,[&](const auto& record) {
    if(record.object_id==(kIndexedInodePageObject|1))packed_frame=record;
  });
  require(packed_frame && packed_frame->peer,"packed audit fixture lacks a mirrored inode frame");
  const auto unchanged=backing->write_bytes+head->write_bytes;
  const auto expected=payload(0);
  backing->corrupt_read_offset=packed_frame->peer;
  backing->corrupt_read_number=1;
  {
    const auto checked=NativeFilesystemSnapshot::open_image(backing,source.image_storage());
    checked.verify_all();
    require(checked.storage_info().degraded_checkpoint && backing->matching_reads &&
        checked.read("Data/"+file(0),0,static_cast<std::uint32_t>(expected.size()))==expected,
        "packed audit missed an independently checked replica or changed surviving data");
  }
  require(backing->write_bytes+head->write_bytes==unchanged,"read-only packed audit wrote to the backing");

  const auto resolve=[&](const auto& id)->std::shared_ptr<StoreByteIo> {return id==image_id?backing:nullptr;};
  const auto image_fences=backing->flushes,head_fences=head->flushes;
  backing->matching_reads=0;
  backing->read_fault_fence_backing=head.get();
  backing->read_fault_after_flush=head_fences+1;
  refuses(NativeFsErrorCode::invalid_operation,[&] {
    (void)NativeFileSession::resume_closed_indexed_volume(head,volume,1,resolve,raw);
  });
  require(backing->matching_reads && backing->flushes==image_fences+1 && head->flushes==head_fences+1 &&
      backing->write_bytes+head->write_bytes==unchanged,"packed reopen missed a post-fence replica change");
  backing->corrupt_read_offset=Ram::no_read_fault;
  const auto reopened=NativeFileSession::resume_closed_indexed_volume(head,volume,1,resolve,raw);
  require(reopened.snapshot().sequence()==source.sequence() &&
      reopened.snapshot().read("Data/"+file(0),0,static_cast<std::uint32_t>(expected.size()))==expected,
      "fresh packed reopen did not retain the checked checkpoint");
}

void indexed_packed_inode_migration() {
  using Error=NativeFsErrorCode;
  constexpr auto standalone=1ULL<<63;
  constexpr auto packed=kIndexedInodePageObject|1;
  const auto first=payload(271),second=payload(272);
  const auto large=data(kIndexedInlineFileBytes+1,273);
  constexpr NativeBasicMetadata metadata{11,22,33,44,0x20};
  for(const auto unit:{4096U,65536U}) {
    auto backing=empty();
    backing->failure_unit=unit;
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(backing,identity(),limits,raw,PagedStoreBankLayout::compact),
        NativeIndexedDataLayout::inline_small_files);
    const std::array changes{file_create("first"),file_write("first",0,first),
        file_create("second"),file_write("second",0,second),file_create("large"),file_write("large",0,large)};
    const NativeBasicMutation basic{0,1,metadata};
    const auto created=writer.apply_with_basic(changes,{&basic,1});
    const auto first_id=created.created_inodes.front(),second_id=created.created_inodes.at(1);
    const auto large_id=created.created_inodes.back();
    const auto pinned=writer.snapshot();
    const auto source=backing->stable;
    const auto earlier=PagedObjectStoreSnapshot::open(backing,limits);
    const auto before_calls=backing->calls;
    refuses(Error::limit,[&]{(void)writer.advance_packed_inode_migration(0,0);});
    require(!writer.poisoned() && backing->calls==before_calls && backing->stable==source,
        "packed migration used storage without a write grant");
    const auto verify=[&](const std::shared_ptr<Ram>& image,bool migrated) {
      const auto snapshot=NativeFilesystemSnapshot::open_image(image,indexed);
      snapshot.verify_all();
      const auto store=PagedObjectStoreSnapshot::open(image,limits);
      require(snapshot.sequence()==pinned.sequence() && snapshot.basic_metadata(first_id)==metadata &&
          snapshot.stat("first").inode==first_id && snapshot.stat("second").inode==second_id &&
          snapshot.read("first",0,100)==first && snapshot.read("second",0,100)==second &&
          snapshot.read("large",0,1024)==large && store.stat(standalone|large_id),
          "packed migration changed names, inode identities, metadata or contents");
      require(bool(store.stat(packed))==migrated && bool(store.stat(standalone|first_id))!=migrated &&
          bool(store.stat(standalone|second_id))!=migrated,
          "packed migration mixed physical representations");
    };

    const auto writes=backing->write_bytes;
    const auto step=writer.advance_packed_inode_migration(0,8*kStoreCommitUnit);
    const auto boundaries=backing->calls-before_calls;
    require(step.complete && step.packed_inodes==2 && step.scanned_through==large_id &&
        step.write_bytes_upper_bound>=backing->write_bytes-writes && step.write_bytes_upper_bound>0,
        "packed migration accounted for a different set of rows or writes");
    verify(backing,true);
    const auto migrated=writer.snapshot();
    const std::array ranges{NativeInodeReadRange{second_id,0,100},NativeInodeReadRange{large_id,0,1024},
        NativeInodeReadRange{first_id,2,100},NativeInodeReadRange{second_id,17,100}};
    const std::vector expected{second,large,Bytes(first.begin()+2,first.end()),Bytes{}};
    const auto before=migrated.read_inode_ranges(ranges);
    require(pinned.read_inode_ranges(ranges)==expected && before==expected &&
        migrated.read_inode_ranges({}).empty(),"packed range batch changed bytes, ordering or earlier generations");
    const auto reads=backing->read_calls;
    const std::array oversized{NativeInodeReadRange{first_id,0,kNativeMaxReadBytes},
        NativeInodeReadRange{second_id,0,1}};
    const std::vector<NativeInodeReadRange> too_many(1025,{first_id,0,0});
    refuses(Error::limit,[&]{(void)migrated.read_inode_ranges(oversized);});
    refuses(Error::limit,[&]{(void)migrated.read_inode_ranges(too_many);});
    require(backing->read_calls==reads,"range batch read backing before admitting its budget");
    const NativeInodeReadRange absent{large_id+1,0,0},directory{1,0,0};
    refuses(Error::not_found,[&]{(void)migrated.read_inode_ranges({&absent,1});});
    refuses(Error::is_directory,[&]{(void)migrated.read_inode_ranges({&directory,1});});
    auto damaged=image(backing->stable,unit);
    const auto checked=NativeFilesystemSnapshot::open_image(damaged,indexed);
    require(checked.read_inode_ranges(ranges)==expected,"reopened packed range batch differs");
    const auto frame=PagedObjectStoreSnapshot::open(damaged,limits).read(packed);
    const auto match=std::ranges::search(damaged->live,frame);
    require(!match.empty(),"packed range fault fixture did not store its raw page");
    const auto at=static_cast<std::size_t>(match.begin()-damaged->live.begin());
    require(at+unit+frame.size()<=damaged->live.size() &&
        std::ranges::equal(frame,std::span(damaged->live).subspan(at+unit,frame.size())),
        "packed range fault fixture did not store a second page copy");
    damaged->live[at]^=std::byte{1};
    damaged->live[at+unit]^=std::byte{1};
    refuses(Error::storage_failure,[&]{(void)checked.read_inode_ranges(ranges);});
    require(pinned.read_inode(first_id,0,100)==first && earlier.read(standalone|second_id).size()>second.size() &&
        !earlier.stat(packed),"packed migration invalidated the prior checkpoint");
    const auto done=writer.advance_packed_inode_migration(step.scanned_through,0);
    require(done.complete && !done.packed_inodes && backing->calls==before_calls+boundaries,
        "completed packed migration issued extra writes");

    std::size_t previous=0,complete=0;
    for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
      auto candidate=image(source,unit);
      auto interrupted=resume_writer(candidate,created.storage.generation);
      candidate->failure=mode;
      candidate->fail_at=candidate->calls+cut;
      refuses(Error::storage_failure,[&]{(void)interrupted.advance_packed_inode_migration(0,8*kStoreCommitUnit);});
      require(interrupted.poisoned(),"interrupted packed inode writer accepted further operations");
      const auto recovered=image(candidate->stable,unit);
      const bool recovered_migration=PagedObjectStoreSnapshot::open(recovered,limits).stat(packed).has_value();
      verify(recovered,recovered_migration);
      if(recovered_migration)++complete;
      else ++previous;
    }
    require(previous && complete,"packed migration faults did not reach both checkpoints");
    std::cout<<"packed_inode_migration unit="<<unit<<" cuts="<<previous+complete
        <<" previous="<<previous<<" complete="<<complete<<" write_bound="<<step.write_bytes_upper_bound<<'\n';
  }
}

void indexed_detach_recovery() {
  using Error=NativeFsErrorCode;
  auto original=empty();
  auto writer=new_writer(original);
  const auto seed=writer.apply(std::array{file_create("target"),file_write("target",0,payload(995)),
      file_create("keep"),file_write("keep",0,payload(996))});
  const auto id=seed.created_inodes.front();
  const auto marked=writer.set_delete_pending(id,true);
  const auto stable=original->stable;
  auto successful=image(stable,4096);
  std::size_t boundaries=0;
  {
    auto paged=PagedObjectStoreWriter::resume(successful,identity(),marked.storage.generation,limits,raw);
    const auto start=successful->calls;
    auto recovered=NativeFilesystemWriter::resume_closed_session(std::move(paged));
    boundaries=successful->calls-start;
    require(!recovered.snapshot().needs_session_recovery(),"indexed closed-session recovery retained old intent");
  }
  unsigned old=0,complete=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
    auto failed=image(stable,4096);
    auto paged=PagedObjectStoreWriter::resume(failed,identity(),marked.storage.generation,limits,raw);
    failed->failure=mode;failed->fail_at=failed->calls+cut;
    refuses(Error::storage_failure,[&] {
      (void)NativeFilesystemWriter::resume_closed_session(std::move(paged));
    });
    auto selected=image(failed->stable,4096);
    const auto prior=NativeFilesystemSnapshot::open_image(selected,indexed);
    prior.verify_all();
    require(prior.read("keep",0,100)==payload(996),"indexed interrupted recovery lost an unrelated file");
    if(prior.needs_session_recovery()) {
      ++old;
      require(prior.sequence()==marked.sequence && prior.inode_state(id).delete_pending &&
          prior.read("target",0,100)==payload(995),"indexed recovery exposed mixed pending state");
    } else {
      ++complete;
      require(prior.sequence()==marked.sequence+1,"indexed recovery published an unexpected sequence");
      refuses(Error::not_found,[&]{(void)prior.stat("target");});
    }
    auto reopened=NativeFilesystemWriter::resume_closed_session(PagedObjectStoreWriter::resume(
        selected,identity(),prior.storage_info().generation,limits,raw));
    const auto final=reopened.snapshot();
    final.verify_all();
    require(!final.needs_session_recovery() && final.read("keep",0,100)==payload(996),
        "indexed recovery could not finish after an interrupted attempt");
    refuses(Error::not_found,[&]{(void)final.read_inode(id,0,100);});
  }
  require(old && complete && original->stable==stable,"indexed closed recovery missed a checkpoint or changed its source");
  std::cout<<"indexed_closed_recovery_faults="<<old+complete<<" previous="<<old<<" complete="<<complete<<'\n';
}

void check_retirement_cuts(const Bytes& stable,std::uint64_t generation,std::size_t boundaries,
    std::uint64_t inode,std::size_t before,std::size_t after) {
  using Error=NativeFsErrorCode;
  unsigned previous=0,advanced=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
    auto failed=image(stable,4096);
    auto writer=resume_writer(failed,generation);
    failed->failure=mode;failed->fail_at=failed->calls+cut;
    refuses(Error::storage_failure,[&]{(void)writer.reclaim_retired_inode();});
    require(writer.poisoned(),"interrupted indexed reclamation did not fence writer");
    const auto recovered=NativeFilesystemSnapshot::open_image(image(failed->stable,4096),indexed);
    const auto mapped=recovered.allocation_usage().live_extents;
    if(mapped==before)++previous;
    else if(mapped==after)++advanced;
    else throw std::runtime_error("indexed interruption exposed partially reclaimed extent references");
    require(!recovered.needs_session_recovery() && recovered.read("keep",0,100)==payload(888),
        "indexed reclamation affected a live name or unrelated file bytes");
    refuses(Error::not_found,[&]{(void)recovered.read_inode(inode,0,17);});
    recovered.verify_all();
  }
  require(previous && advanced,"indexed reclamation did not exercise both durability outcomes");
  std::cout<<"indexed_reclamation_faults="<<previous+advanced<<" previous="<<previous
      <<" advanced="<<advanced<<'\n';
}

void indexed_large_retirement() {
  using Error=NativeFsErrorCode;
  auto ram=empty();
  constexpr unsigned blocks=273,write_batch=48;
  Bytes stable;
  std::uint64_t generation=0;
  {
    auto writer=new_writer(ram);
    const auto created=writer.apply(std::array{file_create("spanned"),file_create("keep"),
        file_write("keep",0,payload(888))});
    const auto id=created.created_inodes.front();
    for(unsigned first=0;first<blocks;first+=write_batch) {
      std::vector<NativeFileMutation> operations;
      for(unsigned i=first;i<(std::min)(first+write_batch,blocks);++i)
        operations.push_back(file_write("spanned",std::uint64_t(i)*kNativeExtentBytes,payload(i)));
      writer.apply(operations);
    }
    auto session=NativeFileSession::create(std::move(writer));
    const auto handle=session.open("spanned",{true,true,true});
    session.reserve_result(handle,64U*1024*1024);
    session.set_delete(handle,true);
    session.cleanup(handle,true);
    const auto detached=session.snapshot();
    const auto read_offset=std::uint64_t(blocks-1)*kNativeExtentBytes;
    require(detached.read_inode(id,read_offset,17)==payload(blocks-1) &&
        detached.allocation_usage().live_extents==blocks+1,"indexed large detach lost data");
    auto pending=image(ram->stable,4096);
    auto prior_objects=PagedObjectStoreWriter::resume(pending,identity(),detached.storage_info().generation,limits,raw);
    const auto calls=pending->calls;
    refuses(Error::invalid_operation,[&] {
      (void)NativeFilesystemWriter::resume(std::move(prior_objects));
    });
    require(pending->calls==calls,"ordinary indexed native admission tried to retire old contexts");
    auto recovered=NativeFilesystemWriter::resume_closed_session(PagedObjectStoreWriter::resume(
        pending,identity(),detached.storage_info().generation,limits,raw));
    require(!recovered.snapshot().needs_session_recovery() && recovered.reclaim_retired_inode(),
        "closed-session admission did not queue large detached recovery");
    session.close(handle);
    const auto retiring=session.snapshot();
    require(!retiring.needs_session_recovery() && retiring.allocation_usage().live_extents==blocks+1 &&
        retiring.read("keep",0,100)==payload(888),
        "first large retirement touched extent data or recovery predicate");
    refuses(Error::not_found,[&]{(void)retiring.read_inode(id,read_offset,17);});
    retiring.verify_all();
    const auto retiring_bytes=ram->stable;
    const auto before=ram->calls;
    require(session.reclaim_retired_inode(),"large indexed file did not enqueue reaping");
    const auto after=session.snapshot();
    require(after.allocation_usage().live_extents>1 && after.allocation_usage().live_extents<blocks+1 &&
        ram->calls>before && detached.read_inode(id,read_offset,17)==payload(blocks-1),
        "indexed reaping exceeded one bounded quantum or invalidated an earlier root");
    check_retirement_cuts(retiring_bytes,retiring.storage_info().generation,ram->calls-before,id,
        blocks+1,after.allocation_usage().live_extents);
    generation=after.storage_info().generation;
    stable=ram->stable;
  }
  auto reopened=resume_writer(ram,generation);
  unsigned remaining=0;
  while(reopened.reclaim_retired_inode()) {
    ++remaining;
    require(remaining<=blocks,"indexed retirement did not make progress");
  }
  const auto clean=reopened.snapshot();
  clean.verify_all();
  require(remaining>1 && clean.allocation_usage().live_extents==1 && clean.allocation_usage().charged_extents==1 &&
      clean.read("keep",0,100)==payload(888) && ram->stable!=stable,
      "indexed reopened reaping did not release extents and reservation exactly");
  std::cout<<"indexed_large_retirement_blocks="<<blocks<<" quanta="<<remaining+1<<'\n';
}

void indexed_head_independent_sequence() {
  constexpr auto native_sequence=std::uint64_t{1}<<40;
  const auto volume_id=identity_for(76);
  auto head=empty();
  auto backing=empty();
  IndexedVolumeBuilder builder(PagedObjectStoreWriter::create_mirrored(backing,identity(),limits,raw),
      native_sequence,3,{true,0},2);
  const auto contents=payload(763);
  const std::array<IndexedInodeInput,2> inodes{{{1,0,0,1,1,true,"",std::nullopt,std::nullopt,std::nullopt},
      {2,1,contents.size(),native_sequence,native_sequence,false,"picked",std::nullopt,std::nullopt,std::nullopt}}};
  const IndexedExtentInput extent{2,0,contents};
  builder.append(inodes,{&extent,1});
  const auto source=builder.finish();
  auto owner=NativeVolumeHeadWriter::create(head,volume_id,source);
  const auto select=[&](const auto& id)->std::shared_ptr<StoreByteIo> {
    require(id==identity(),"indexed head called the wrong image resolver");
    return backing;
  };
  const auto view=NativeVolumeHeadView::open(head,volume_id,select);
  const auto selected=view.info().selection;
  require(selected.storage==indexed && selected.namespace_sequence==native_sequence &&
      selected.minimum_checkpoint<native_sequence && view.filesystem().read("picked",0,100)==contents,
      "indexed head confused checkpoint and imported namespace sequence");
  require(head->stable.at(8)==std::byte{3} && head->stable.at(96)==std::byte{2},
      "indexed head did not publish distinct wire kind");
  refuses(NativeFsErrorCode::corrupt,[&] {
    (void)NativeVolumeHeadView::open(head,volume_id,[&](const auto&){return head;});
  });
}

void indexed_staged_rebuild() {
  auto backing=empty(),target=empty();
  auto writer=new_writer(backing);
  const auto contents=payload(672);
  writer.apply(std::array{file_create("data"),file_write("data",0,contents)});
  const auto source=writer.snapshot();
  const auto source_bytes=backing->stable;
  const auto image_id=identity_for(48);
  auto candidate=writer.prepare_paged_recompression(target,image_id,raw,false);
  unsigned steps=0;
  while(!writer.advance_paged_recompression(candidate))
    require(++steps<1000,"indexed staged rebuild did not finish");
  auto copied=writer.finish_paged_recompression(candidate);
  const auto result=copied.snapshot();
  result.verify_all();
  require(result.identity()==image_id && result.sequence()==source.sequence() &&
      result.read("data",0,100)==contents && backing->stable==source_bytes,
      "indexed staged rebuild did not rebind its own root exactly");
  file_apply(copied,file_write("data",0,payload(673)));
  require(source.read("data",0,100)==contents,"new indexed writer changed its source snapshot");
}

void indexed_reconciled_rebuild() {
  auto backing=empty(),target=empty();
  auto writer=new_writer(backing);
  const auto name=[](unsigned i){return "sample"+std::to_string(i);};
  std::map<std::string,Bytes> expected;
  const auto create=[&](unsigned i) {
    const auto path=name(i);
    auto bytes=data(251+i,92+i);
    writer.apply(std::array{file_create(path),file_write(path,0,bytes)});
    expected.emplace(path,std::move(bytes));
  };
  for(unsigned i=0;i<84;++i)create(i);
  const auto pinned=writer.snapshot();
  const auto image_id=identity_for(51);
  auto candidate=writer.prepare_paged_recompression(target,image_id,raw,false,PagedRewriteMode::reconcile_foreground);
  std::uint64_t source_reads=0,target_reads=0,read_bytes=0;
  std::uint64_t reconciliation_writes=0,reconciliation_bytes=0;
  const auto advance=[&] {
    const auto phase=candidate.progress().phase;
    const auto source_before=backing->read_calls,target_before=target->read_calls;
    const auto bytes_before=backing->read_bytes+target->read_bytes;
    const auto writes=target->writes;
    const auto bytes_written=target->write_bytes;
    const auto complete=writer.advance_paged_recompression(candidate);
    source_reads+=backing->read_calls-source_before;
    target_reads+=target->read_calls-target_before;
    read_bytes+=backing->read_bytes+target->read_bytes-bytes_before;
    if(phase==PagedRewritePhase::reconciling) {
      reconciliation_writes+=target->writes-writes;
      reconciliation_bytes+=target->write_bytes-bytes_written;
    }
    return complete;
  };
  require(!advance(),"indexed candidate completed before first scan");
  // Delete enough adjoining keys to remove old leaves and insert new keys
  // beyond the old tree's end. Neither change should restart the private copy.
  for(unsigned i=0;i<31;++i) {
    file_apply(writer,file_remove(name(i)));
    expected.erase(name(i));
  }
  for(unsigned i=84;i<96;++i)create(i);
  unsigned steps=0;
  while(candidate.progress().phase!=PagedRewritePhase::reconciling) {
    require(!advance() && ++steps<2000,
        "indexed rebuild did not start reconciliation against committed edits");
  }
  // Admit another foreground commit after the delta cursor captured its root.
  create(96);
  unsigned catchup=0;
  while(!advance())
    require(++catchup<500,"indexed reconciliation did not converge");
  require(writer.paged_recompression_ready(candidate),"reconciled image did not bind to the current source");

  const auto former_path=name(65);
  file_apply(writer,file_rename(former_path,"renamed"));
  auto bytes=std::move(expected.at(former_path));
  expected.erase(former_path);
  expected.emplace("renamed",std::move(bytes));
  const auto previous_target_extent=target->extent();
  require(!writer.paged_recompression_ready(candidate),"late commit left the staged target publishable");
  refuses(NativeFsErrorCode::storage_failure,[&]{(void)writer.finish_paged_recompression(candidate);});
  require(target->extent()==previous_target_extent,"stale publication touched the private image");
  unsigned late_steps=0;
  while(!advance())
    require(++late_steps<100,"late foreground commit restarted the full copy");

  const auto source=writer.snapshot();
  auto rebuilt=writer.finish_paged_recompression(candidate);
  const auto observed=NativeFilesystemSnapshot::open_image(target,indexed);
  observed.verify_all();
  require(observed.sequence()==source.sequence() && observed.identity()==image_id &&
      observed.storage_info().objects==source.storage_info().objects &&
      observed.storage_info().physical_end<source.storage_info().physical_end &&
      late_steps*4<steps && pinned.read(name(0),0,512)==data(251,92),
      "incremental reconciliation lost source identity, space or a pinned reader");
  const auto prior_records=PagedObjectStoreSnapshot::open(backing,limits).list_page(0,4096);
  const auto new_records=PagedObjectStoreSnapshot::open(target,limits).list_page(0,4096);
  require(prior_records.size()==new_records.size(),"reconciled object inventory count differs");
  for(std::size_t i=0;i<prior_records.size();++i) {
    const auto& original=prior_records[i];
    const auto& copied=new_records[i];
    require(original.id==copied.id && original.generation==copied.generation &&
        original.logical_bytes==copied.logical_bytes,
        "reconciled object identity or version differs");
  }
  for(const auto& [path,value]:expected)
    require(observed.read(path,0,512)==value,"reconciled reopen lost file bytes");
  for(unsigned i=0;i<31;++i)
    refuses(NativeFsErrorCode::not_found,[&]{(void)observed.stat(name(i));});
  refuses(NativeFsErrorCode::not_found,[&]{(void)observed.stat(former_path);});
  require(rebuilt.snapshot().sequence()==source.sequence(),"reconciled writer cached a stale namespace");
  // This fixed workload previously used 7,990 reads during staged advances.
  // Leave margin for layout changes while catching a fresh walk per record.
  require(source_reads+target_reads<5000,"reconciled rebuild repeated checked backing reads");
  require(reconciliation_writes<140,"private reconciliation wrote its small frames individually");
  std::cout<<"indexed_reconciliation retained_files="<<expected.size()<<" deleted_files=31 baseline_steps="<<steps
      <<" catchup_steps="<<catchup<<" late_steps="<<late_steps
      <<" source_read_calls="<<source_reads<<" target_read_calls="<<target_reads
      <<" read_bytes="<<read_bytes<<" reconciliation_writes="<<reconciliation_writes
      <<" reconciliation_bytes="<<reconciliation_bytes<<" target_extent="<<target->extent()<<'\n';
}

void advance_to_compaction_ready(NativeFileSession& session) {
  using Progress=NativeFileSession::RecompressionProgress;
  for(unsigned step=0;step<2000;++step) {
    const auto result=session.advance_recompression();
    if(result==Progress::ready)return;
    require(result==Progress::copying,"unchanged staged compaction became stale");
  }
  throw std::runtime_error("staged compaction did not finish");
}

void indexed_managed_staged_compaction() {
  using Progress=NativeFileSession::RecompressionProgress;
  const auto volume_id=identity_for(63),source_id=identity_for(64),target_id=identity_for(65);
  auto head=empty(),source=empty(),stale=empty(),target=empty();
  auto session=NativeFileSession::create_indexed_volume(head,volume_id,source,source_id,limits,raw);
  session.create_entry("retain");
  const auto handle=session.open("retain",{true,true,true});
  auto expected=data(16*kNativeExtentBytes,735);
  session.write(handle,0,expected);
  const auto pinned=session.snapshot();
  session.write(handle,0,payload(159));
  auto overwrite=payload(160);
  require(session.begin_idle_compaction(stale,identity_for(66)),"could not start initial indexed compaction");
  advance_to_compaction_ready(session);
  session.write(handle,0,overwrite);
  std::copy(overwrite.begin(),overwrite.end(),expected.begin());
  const auto stale_reads=stale->read_bytes;
  const auto stale_calls=head->calls;
  const auto source_reads=source->read_bytes;
  require(session.advance_recompression()==Progress::stale && head->calls==stale_calls &&
      stale->read_bytes==stale_reads && source->read_bytes==source_reads,
      "stale staged compaction touched its image or selector");
  const auto prior=source->stable;
  const auto previous_free=session.indexed_volume_space().free_bytes;
  require(session.begin_idle_compaction(target,target_id),"could not start fresh indexed compaction");
  advance_to_compaction_ready(session);
  const auto reads=source->read_bytes+target->read_bytes;
  const auto old_calls=source->calls,new_calls=target->calls,head_calls=head->calls;
  const auto selected=session.publish_idle_recompression();
  const auto switch_reads=source->read_bytes+target->read_bytes-reads;
  require(source->calls==old_calls && target->calls==new_calls && head->calls==head_calls+4 &&
      switch_reads<expected.size()/2,"indexed staged selection repeated a body scan or write");
  require(selected && selected->selection.epoch==2 && selected->selection.image_identity==target_id &&
      selected->selection.parent_identity==source_id && source->stable==prior &&
      session.indexed_volume_space().free_bytes>previous_free &&
      session.read(handle,0,static_cast<std::uint32_t>(expected.size()))==expected,
      "staged selection lost a context or failed to reclaim committed space");
  require(!session.begin_idle_compaction({},identity_for(67)),"unchanged compacted image retried");
  overwrite=payload(161);
  session.write(handle,0,overwrite);
  std::copy(overwrite.begin(),overwrite.end(),expected.begin());
  require(session.read(handle,0,static_cast<std::uint32_t>(expected.size()))==expected &&
      pinned.read("retain",0,static_cast<std::uint32_t>(expected.size()))==data(expected.size(),735),
      "old CPU reader or new writer lost acknowledged data");
  session.cleanup(handle,false);
  session.close(handle);
  std::cout<<"indexed_compaction_switch_image_read_bytes="<<switch_reads
           <<" selected_live_file_bytes="<<expected.size()<<'\n';
}

void indexed_managed_packed_reclaim(unsigned files) {
  const auto volume=identity_for(91),source_id=identity_for(92),target_id=identity_for(93);
  auto head=empty(),backing=empty(),control=empty(),target=empty();
  auto session=NativeFileSession::create_indexed_volume(head,volume,backing,source_id,limits,raw,
      NativeDispositionPolicy::windows_global,{},NativeVolumePlacement::external,
      NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  constexpr NativeBasicMetadata attributes{11,22,33,44,0x20};
  for(unsigned i=0;i<files;++i) {
    session.create_entry(file(i),false,attributes,native_security_fixture::descriptor());
    const auto handle=session.open(file(i),{true,true,false});
    session.write(handle,0,payload(i+500));
    session.cleanup(handle,false);
    session.close(handle);
  }
  const auto handle=session.open(file(0),{true,true,false});
  session.write(handle,0,payload(599)); // Ensure ordinary reclaim has superseded records.
  const auto pinned=session.snapshot();
  const auto inode=pinned.stat(file(0)).inode;
  const auto expected=pinned.read(file(0),0,100);
  const auto retained_source=backing->stable;
  const auto detached=NativeFilesystemSnapshot::open_image(image(retained_source,4096),pinned.image_storage());
  (void)NativeFilesystemWriter::compact(detached,control,identity_for(94),raw);
  const auto source_calls=backing->calls;
  const auto selector_calls=head->calls;
  require(session.begin_idle_compaction(target,target_id,PagedRewriteMode::pack_short_inodes),
      "could not begin priced inode projection");
  advance_to_compaction_ready(session);
  require(head->calls==selector_calls && backing->calls==source_calls,"private packed copy wrote the active volume");
  const auto selected=session.publish_idle_recompression();
  require(selected && selected->selection.image_identity==target_id && selected->selection.epoch==2 &&
      backing->stable==retained_source && backing->calls==source_calls &&
      session.read(handle,0,100)==expected && pinned.read_inode(inode,0,100)==expected,
      "packed handoff changed a pinned source or live handle");
  const auto current=session.snapshot();
  current.verify_all();
  require(current.sequence()==pinned.sequence() && current.stat(file(0)).inode==inode &&
      current.basic_metadata(inode)==pinned.basic_metadata(inode),
      "packed handoff changed the logical namespace");
  for(unsigned i=0;i<files;++i)
    require(current.read(file(i),0,100)==pinned.read(file(i),0,100),"packed copy changed acknowledged bytes");

  const auto store=PagedObjectStoreSnapshot::open(target,limits);
  constexpr auto first_page=kIndexedInodePageObject|1;
  constexpr auto direct=1ULL<<63;
  const auto control_store=PagedObjectStoreSnapshot::open(control,limits);
  if(files>1) {
    require(store.stat(first_page) && !store.stat(direct|inode) && target->extent()<control->extent() &&
        store.info().objects<control_store.info().objects && target->write_bytes<control->write_bytes,
        "paced packing did not beat the equivalent ordinary reclaim");
  }else require(!store.stat(first_page) && store.stat(direct|inode) &&
        target->extent()==control->extent(),"empty projection activated a format change");
  std::cout<<"packed_reclaim_work files="<<files<<" control_bytes="<<control->extent()
      <<" target_bytes="<<target->extent()<<" control_writes="<<control->write_bytes
      <<" target_writes="<<target->write_bytes<<" original_unchanged=1\n";
  session.write(handle,0,payload(600));
  require(session.read(handle,0,100)==payload(600) && pinned.read_inode(inode,0,100)==expected,
      "retained writer after packed handoff lost its inode mapping");
  session.cleanup(handle,false);
  session.close(handle);
}

void indexed_managed_staged_faults(bool packed_copy=false) {
  using Error=NativeFsErrorCode;
  constexpr unsigned head_boundaries=4;
  unsigned previous=0,advanced=0;
  for(unsigned mode=0;mode<3;++mode)for(unsigned cut=0;cut<head_boundaries;++cut) {
    const auto volume_id=identity_for(68),source_id=identity_for(69),target_id=identity_for(70);
    auto head=empty(),source=empty(),target=empty();
    auto session=NativeFileSession::create_indexed_volume(head,volume_id,source,source_id,limits,raw,
        NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,
        packed_copy?NativeIndexedDataLayout::inline_small_files:NativeIndexedDataLayout::extents);
    session.create_entry("data");
    if(packed_copy)for(unsigned i=0;i<48;++i) {
      const auto name=file(i);
      session.create_entry(name);
      const auto small=session.open(name,{true,true,false});
      session.write(small,0,payload(i+200));
      session.cleanup(small,false);
      session.close(small);
    }
    const auto handle=session.open("data",{true,true,true});
    for(unsigned i=0;i<6;++i)session.write(handle,0,payload(i));
    const auto expected=payload(185);
    session.write(handle,0,expected);
    const auto layout=packed_copy?PagedRewriteMode::pack_short_inodes:PagedRewriteMode::exact_checkpoint;
    require(session.begin_idle_compaction(target,target_id,layout),"could not begin head-fault fixture");
    advance_to_compaction_ready(session);
    if(packed_copy)require(PagedObjectStoreSnapshot::open(target,limits).stat(kIndexedInodePageObject|1).has_value(),
        "head-fault fixture did not activate the candidate layout");
    const auto source_before=source->stable;
    head->failure=mode;head->fail_at=head->calls+cut;
    refuses(Error::storage_failure,[&]{(void)session.publish_idle_recompression();});
    require(session.poisoned() && source->stable==source_before,"ambiguous staged selection modified the source");
    const auto recovered=session.recover_volume();
    if(recovered.selection.epoch==1 && recovered.selection.image_identity==source_id)++previous;
    else if(recovered.selection.epoch==2 && recovered.selection.image_identity==target_id)++advanced;
    else throw std::runtime_error("staged recovery selected an unrelated image");
    require(session.read(handle,0,100)==expected,"staged selector recovery lost acknowledged bytes");
    if(packed_copy) {
      const auto snapshot=session.snapshot();
      snapshot.verify_all();
      for(unsigned i=0;i<48;++i)
        require(snapshot.read(file(i),0,100)==payload(i+200),"projected selector recovery changed a short file");
    }
    session.cleanup(handle,false);
    session.close(handle);
  }
  require(previous && advanced,"staged selector faults did not exercise both owned images");
  if(packed_copy)std::cout<<"packed_reclaim_selector_cuts="<<previous+advanced
      <<" previous="<<previous<<" advanced="<<advanced<<'\n';

  auto head=empty(),source=empty(),target=empty();
  auto session=NativeFileSession::create_indexed_volume(
      head,identity_for(71),source,identity_for(72),limits,raw);
  session.create_entry("data");
  const auto handle=session.open("data",{true,true,true});
  const auto expected=payload(186);
  session.write(handle,0,expected);
  require(session.begin_idle_compaction(target,identity_for(73)),"could not begin anchor fixture");
  advance_to_compaction_ready(session);
  target->live.at(0)^=std::byte{1};
  const auto head_calls=head->calls;
  refuses(Error::invalid_operation,[&]{(void)session.publish_idle_recompression();});
  require(!session.poisoned() && head->calls==head_calls &&
      session.volume_info().selection.epoch==1 && session.read(handle,0,100)==expected,
      "rejected private anchor affected the live original selection");
  session.cleanup(handle,false);
  session.close(handle);
  std::cout<<"indexed_compaction_head_cuts="<<previous+advanced
           <<" original="<<previous<<" candidate="<<advanced<<'\n';
}

void indexed_managed_handoff() {
  using Error=NativeFsErrorCode;
  const auto volume=identity_for(60),source_id=identity_for(61),candidate_id=identity_for(62);
  auto head=empty(),backing=empty(),candidate=empty();
  const auto contents=payload(1914);
  Bytes old_head;
  std::uint64_t before_size=0,after_size=0;
  {
    auto session=NativeFileSession::create_indexed_volume(head,volume,backing,source_id,limits,raw);
    session.create_entry("data");
    const auto handle=session.open("data",{true,true,true});
    for(unsigned i=0;i<12;++i)session.write(handle,0,payload(i));
    session.write(handle,0,contents);
    const auto pinned=session.snapshot();
    const auto before=backing->stable;
    before_size=pinned.storage_info().physical_end;
    old_head=head->stable;
    const auto selected=session.compact_volume(candidate,candidate_id,raw);
    after_size=session.snapshot().storage_info().physical_end;
    require(selected.selection.epoch==2 && selected.selection.storage==indexed &&
        selected.selection.image_identity==candidate_id && selected.selection.parent_identity==source_id &&
        session.read(handle,0,100)==contents && pinned.read("data",0,100)==contents &&
        backing->stable==before && after_size<before_size,
        "indexed compacted selection lost an owned handle or altered its source");
    session.cleanup(handle,false);
    session.close(handle);
  }

  const NativeVolumeImageResolver resolve=[&](const auto& id)->std::shared_ptr<StoreByteIo> {
    if(id==source_id)return backing;
    if(id==candidate_id)return candidate;
    throw std::runtime_error("unexpected indexed resolver identity");
  };
  auto reopened=NativeFileSession::resume_volume(head,volume,2,resolve,raw);
  require(reopened.snapshot().read("data",0,100)==contents &&
      reopened.volume_info().selection.image_identity==candidate_id,
      "indexed managed reopen did not select the durable compacted image");
  auto old=NativeFilesystemSnapshot::open_image(backing,indexed);
  auto newer=NativeFilesystemSnapshot::open_image(candidate,indexed);
  // The live reopened writer must retire before the candidate can be leased
  // again. Move it into a short scope and retain only immutable snapshots.
  {auto closing=std::move(reopened);}
  unsigned previous=0,advanced=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<4;++cut) {
    auto torn=image(old_head,4096);
    auto owner=NativeVolumeHeadWriter::resume(torn,volume,1,old);
    torn->failure=mode;torn->fail_at=torn->calls+cut;
    refuses(Error::storage_failure,[&]{(void)owner.publish_compacted(old,newer);});
    require(owner.poisoned(),"failed indexed head publication retained write authority");
    unsigned resolutions=0;
    const auto observed=NativeVolumeHeadView::open(image(torn->stable,4096),volume,[&](const auto& id) {
      ++resolutions;return resolve(id);
    });
    require(resolutions==1 && observed.filesystem().read("data",0,100)==contents,
        "indexed interrupted head selected fallback or wrong bytes");
    const auto selection=observed.info().selection;
    if(selection.epoch==1 && selection.image_identity==source_id)++previous;
    else if(selection.epoch==2 && selection.image_identity==candidate_id)++advanced;
    else throw std::runtime_error("indexed interrupted head used a partial selection");
  }
  require(previous && advanced,"indexed head fault sweep missed a selection");
  std::cout<<"indexed_managed_compaction source_bytes="<<before_size<<" target_bytes="<<after_size
      <<" head_faults="<<previous+advanced<<" previous="<<previous<<" advanced="<<advanced<<'\n';
}

constexpr auto recovered_name="targ\xc3\xa9t.bin";
constexpr auto recovered_alias="TARG\xc3\x89T.BIN";
void verify_recovered_batch(const NativeFilesystemSnapshot& snapshot,bool committed) {
  using Error=NativeFsErrorCode;
  require(snapshot.sequence()==(committed?3U:2U) &&
      snapshot.read("stable.bin",0,100)==data(31,18),"indexed recovery lost acknowledged stable data");
  const auto entries=snapshot.list_inode_page(1).entries;
  if(committed) {
    require(entries.size()==2 && snapshot.read(recovered_alias,0,100000)==final_bytes() &&
        snapshot.stat(recovered_name).inode==3 && snapshot.allocation_usage().live_extents==3,
        "indexed recovery published a partial replacement");
    refuses(Error::not_found,[&]{(void)snapshot.stat("target.bin");});
    refuses(Error::not_found,[&]{(void)snapshot.stat("A");});
    refuses(Error::not_found,[&]{(void)snapshot.stat("B");});
  } else {
    require(entries.size()==3 && snapshot.read("target.bin",0,100)==data(31,2) &&
        snapshot.read("A/file.bin",0,100)==data(17,1) && snapshot.stat("target.bin").inode==4 &&
        snapshot.allocation_usage().live_extents==3,"indexed recovery mixed checkpoint metadata and bytes");
    refuses(Error::not_found,[&]{(void)snapshot.stat(recovered_name);});
  }
  snapshot.verify_all();
}

void indexed_transaction_recovery() {
  using Error=NativeFsErrorCode;
  auto original=empty();
  auto writer=new_writer(original);
  const auto baseline_commit=writer.apply(baseline());
  const auto original_snapshot=writer.snapshot();
  const auto stable=original->stable;
  auto operations=update();
  operations.push_back(file_rename("target.bin",recovered_name));
  auto success=image(stable,4096);
  std::size_t boundaries=0;
  {
    auto candidate=resume_writer(success,baseline_commit.storage.generation);
    const auto calls=success->calls;
    candidate.apply(operations);
    boundaries=success->calls-calls;
    verify_recovered_batch(candidate.snapshot(),true);
  }

  unsigned old=0,complete=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
    auto backing=image(stable,4096);
    auto candidate=resume_writer(backing,baseline_commit.storage.generation);
    const auto retained=candidate.snapshot();
    backing->failure=mode;
    backing->fail_at=backing->calls+cut;
    refuses(Error::storage_failure,[&]{candidate.apply(operations);});
    require(candidate.poisoned(),"ambiguous indexed publication did not fence writer");
    const auto calls=backing->calls;
    refuses(Error::storage_failure,[&]{candidate.apply(operations);});
    require(backing->calls==calls,"indexed writer retried after failed publication");
    verify_recovered_batch(retained,false);
    const auto recovered=NativeFilesystemSnapshot::open_image(image(backing->stable,4096),indexed);
    const auto committed=recovered.sequence()==3;
    verify_recovered_batch(recovered,committed);
    if(committed)++complete;
    else ++old;
  }
  verify_recovered_batch(original_snapshot,false);
  require(original->stable==stable && old && complete,"indexed recovery did not exercise both valid checkpoints");
  std::cout<<"indexed_writer_faults="<<old+complete<<" previous="<<old<<" committed="<<complete<<'\n';
}

void indexed_staged_name_bindings() {
  using Error=NativeFsErrorCode;
  auto backing=empty();
  auto writer=new_writer(backing);
  const auto original=payload(329),victim=payload(331),replacement=payload(337),transient=payload(347);
  writer.apply(std::array{file_create("Original"),file_write("Original",0,original),file_create("Destination"),
      file_write("Destination",0,victim)});
  const auto before=writer.snapshot();
  const auto source_id=before.stat("Original").inode,victim_id=before.stat("Destination").inode;

  const auto change=writer.apply(std::array{file_rename("Original","Destination",true),
      file_rename("destination","DESTINATION"),file_rename("DESTINATION","Fresh"),file_create("destination"),
      file_write("destination",0,replacement),file_create("Transient"),file_remove("Transient"),
      file_create("transient"),file_write("Transient",0,transient),file_create("Dropped"),file_remove("Dropped")});
  const auto reopened=NativeFilesystemSnapshot::open_image(image(backing->stable,4096),indexed);
  reopened.verify_all();
  const auto entries=reopened.list_inode_page(1);
  require(change.created_inodes.size()==4 && entries.entries.size()==3 && !entries.next,
      "indexed name edits retained transient bindings");
  require(entries.entries[0].path=="destination" && entries.entries[0].inode==change.created_inodes[0] &&
      entries.entries[1].path=="Fresh" && entries.entries[1].inode==source_id &&
      entries.entries[2].path=="transient" && entries.entries[2].inode==change.created_inodes[2],
      "indexed name edits changed ordering, spelling, or inode bindings");
  require(reopened.read("destination",0,100)==replacement && reopened.read("fresh",0,100)==original &&
      reopened.read("transient",0,100)==transient,"indexed name edits changed payloads");
  refuses(Error::not_found,[&]{(void)reopened.stat_inode(victim_id);});
  refuses(Error::not_found,[&]{(void)reopened.stat_inode(change.created_inodes[1]);});
  require(before.read("Original",0,100)==original && before.read("Destination",0,100)==victim,
      "indexed name edits changed the pinned namespace");
}

void indexed_staged_directory_bindings() {
  using Error=NativeFsErrorCode;
  auto backing=empty();
  auto writer=new_writer(backing);
  const auto original=payload(353),moved=payload(359),fresh=payload(367);
  writer.apply(std::array{file_create("Tree",true),file_create("Tree/Original",true),
      file_create("Tree/Original/Nested",true),file_create("Tree/Target",true),
      file_create("Tree/Empty",true),file_create("Tree/Original/Nested/Item"),
      file_write("Tree/Original/Nested/Item",0,original)});
  const auto before=writer.snapshot();
  const auto previous_dir=before.stat("Tree/Original").inode,empty_dir=before.stat("Tree/Empty").inode;
  const auto previous_item=before.stat("Tree/Original/Nested/Item").inode;
  const auto writes=backing->writes,fences=backing->flushes;
  refuses(Error::not_found,[&] {
    writer.apply(std::array{file_write("Tree/Original/Nested/Item",0,moved),
        file_rename("Tree/Original","Tree/Target/Moved"),file_create("Tree/Original/Nested/Absent")});
  });
  require(backing->writes==writes && backing->flushes==fences &&
      writer.snapshot().sequence()==before.sequence(),"a moved ancestor was visible under its old name");

  writer.apply(std::array{file_write("Tree/Original/Nested/Item",0,moved),
      file_create("Tree/Empty/Temporary"),file_remove("Tree/Empty/Temporary"),file_remove("Tree/Empty"),
      file_create("Tree/empty",true),file_create("Tree/empty/New"),file_write("Tree/empty/New",0,fresh),
      file_rename("Tree/Original","Tree/Target/Moved"),file_create("Tree/original",true),
      file_create("Tree/original/Nested",true),file_create("Tree/original/Nested/Item"),
      file_write("Tree/original/Nested/Item",0,fresh),file_rename("Tree/Target/Moved","Tree/Target/MOVED"),
      file_write("Tree/Target/MOVED/Nested/Item",0,moved)});
  const auto reopened=NativeFilesystemSnapshot::open_image(image(backing->stable,4096),indexed);
  reopened.verify_all();
  const auto target=reopened.list("Tree/Target");
  require(target.size()==1 && target.front().path=="Tree/Target/MOVED" && target.front().inode==previous_dir &&
      reopened.stat("Tree/Target/MOVED/Nested/Item").inode==previous_item &&
      reopened.stat("Tree/original").inode!=previous_dir && reopened.stat("Tree/empty").inode!=empty_dir,
      "staged directory reuse changed a directory name or inode identity");
  require(reopened.read("Tree/Target/MOVED/Nested/Item",0,128)==moved &&
      reopened.read("Tree/original/Nested/Item",0,128)==fresh && reopened.read("Tree/empty/New",0,128)==fresh,
      "staged directory reuse routed to another file");
  refuses(Error::not_found,[&]{(void)reopened.stat_inode(empty_dir);});
  require(before.read("Tree/Original/Nested/Item",0,128)==original && before.stat("Tree/Empty").inode==empty_dir,
      "directory reuse changed the pinned namespace");
}

IndexedVolumeView ownership_view(const PagedObjectStoreSnapshot& store) {
  return IndexedVolumeView(store,store.read(1,kIndexedVolumeRootMaximumBytes));
}
constexpr IndexedVolumeView::OwnershipBudget ownership_budget{4096,kNativeMaxReadBytes,kNativeMaxReadBytes};
void indexed_ownership_shadow() {
  const auto backing=empty();
  auto writer=NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(backing,identity(),limits,raw,PagedStoreBankLayout::compact),
      NativeIndexedDataLayout::inline_small_files);
  writer.apply(std::array{file_create("Left",true),file_create("Right",true)});
  for(unsigned first=0;first<2048;first+=32) {
    std::vector<NativeFileMutation> batch;
    for(unsigned i=first;i<first+32;++i) {
      const auto path="Left/"+file((i*257U)%2048);
      batch.push_back(file_create(path));
      batch.push_back(file_write(path,0,payload(i)));
    }
    writer.apply(batch);
  }
  writer.snapshot().verify_all();
  const auto audit=[&](std::string_view operation,const auto& change) {
    const auto old_store=PagedObjectStoreSnapshot::open(backing,limits);
    const auto before=ownership_view(old_store);
    change();
    const auto new_store=PagedObjectStoreSnapshot::open(backing,limits);
    const auto after=ownership_view(new_store);
    auto limited=ownership_budget;
    limited.maximum_steps=1;
    require(!after.compare_ownership(before,limited),"indexed ownership comparison escaped its tree-step budget");
    limited=ownership_budget;
    limited.maximum_object_work_bytes=1;
    require(!after.compare_ownership(before,limited),
        "indexed ownership comparison escaped its budget");
    const auto writes=backing->write_bytes;
    const auto reads=backing->read_bytes;
    const auto result=after.compare_ownership(before,ownership_budget);
    const auto shadow_bytes=backing->read_bytes-reads;
    require(result && result->changed_objects && result->steps<=ownership_budget.maximum_steps &&
        result->object_work_bytes<=ownership_budget.maximum_object_work_bytes && result->backing_read_bytes==shadow_bytes,
        "indexed ownership comparison did not cover a healthy change");
    require(result->baseline.image==old_store.identity() && result->current.image==new_store.identity() &&
        result->baseline.generation==old_store.info().generation && result->current.generation==new_store.info().generation &&
        result->baseline.roots!=result->current.roots,"indexed ownership observation lost its root binding");
    limited=ownership_budget;
    for(const auto cap:{std::uint64_t{0},std::uint64_t{1},shadow_bytes/2,shadow_bytes-1}) {
      limited.maximum_backing_read_bytes=cap;
      const auto read_start=backing->read_bytes;
      require(!after.compare_ownership(before,limited) && backing->read_bytes-read_start<=cap,
          "indexed ownership comparison exceeded its backing read allowance");
    }
    limited.maximum_backing_read_bytes=0;
    const auto identical=before.compare_ownership(before,limited);
    require(identical && !identical->changed_objects && !identical->backing_read_bytes,
        "same checkpoint required backing reads in the ownership comparison");
    limited.maximum_backing_read_bytes=shadow_bytes;
    const auto exact_start=backing->read_bytes;
    const auto exact=after.compare_ownership(before,limited);
    require(exact && exact->backing_read_bytes==shadow_bytes && backing->read_bytes-exact_start==shadow_bytes &&
        exact->changed_objects==result->changed_objects && exact->current.roots==result->current.roots,
        "indexed ownership comparison changed after a backing read deferral");
    const auto opened=NativeFilesystemSnapshot::open_image(backing,indexed);
    const auto full_start=backing->read_bytes;
    opened.verify_all();
    const auto full_bytes=backing->read_bytes-full_start;
    require(backing->write_bytes==writes && shadow_bytes<full_bytes,
        "indexed ownership comparison wrote backing or did more I/O than the full audit");
    std::cout<<"indexed_ownership operation="<<operation<<" changed_objects="<<result->changed_objects
        <<" steps="<<result->steps<<" shadow_read_bytes="<<shadow_bytes<<" full_read_bytes="<<full_bytes
        <<" charged_object_work_bytes="<<result->object_work_bytes<<" backing_read_bounds=exact\n";
  };
  const auto first=payload(281),second=payload(282);
  std::uint64_t inode=0;
  audit("create",[&] {
    inode=writer.apply(std::array{file_create("Left/working"),file_write("Left/working",0,first)}).created_inodes.front();
  });
  audit("promote",[&]{file_apply(writer,file_write("Left/working",kNativeExtentBytes+13,second));});
  audit("rename",[&]{file_apply(writer,file_rename("Left/working","Right/moved"));});
  audit("reserve",[&]{writer.reserve_inode_result(inode,3ULL*kNativeExtentBytes);});
  audit("truncate",[&]{file_apply(writer,file_truncate("Right/moved",first.size()));});
  require(writer.snapshot().read("Right/moved",0,1024)==first,"shadow churn changed acknowledged bytes");
  audit("pending",[&]{writer.set_delete_pending(inode,true);});
  audit("detach",[&]{writer.unlink_inode(inode);});
  audit("retire",[&]{writer.retire_inode(inode);});
  audit("migrate",[&] {
    require(writer.advance_packed_inode_migration(0,8*kStoreCommitUnit).packed_inodes>=2,
        "shadow fixture did not migrate any packed pages");
  });
  const auto base=data(kNativeExtentBytes,283);
  auto variant=base;
  variant[721]^=std::byte{17};
  const auto members=writer.apply(std::array{file_create("Left/base"),file_write("Left/base",0,base),
      file_create("Right/variant"),file_write("Right/variant",0,variant)}).created_inodes;
  writer.snapshot().verify_all();
  audit("group",[&] {
    const std::array<NativeExtentSelection,2> group{{{members[0],0},{members[1],0}}};
    require(writer.compress_shared_base(group.front(),group).applied,"shadow fixture did not publish a group");
  });
  audit("drop-base",[&] {
    writer.apply(std::array{file_remove("Left/base"),file_remove("Right/variant")});
  });
  const auto reopened=NativeFilesystemSnapshot::open_image(backing,indexed);
  for(unsigned i=0;i<2048;++i)
    require(reopened.read("Left/"+file((i*257U)%2048),0,100)==payload(i),"shadow churn changed a retained file");

  {auto retired=std::move(writer);}
  const auto old_store=PagedObjectStoreSnapshot::open(backing,limits);
  const auto before=ownership_view(old_store);
  const auto names=old_store.read(kNativeNameIndexObject,40);
  const auto read_id=[](const Bytes& bytes,std::size_t offset) {
    std::uint64_t id=0;
    for(unsigned i=0;i<8;++i)id|=std::to_integer<std::uint64_t>(bytes.at(offset+i))<<(8*i);
    return id;
  };
  const auto write_id=[](Bytes& bytes,std::size_t offset,std::uint64_t id) {
    for(unsigned i=0;i<8;++i)bytes.at(offset+i)=static_cast<std::byte>(id>>(8*i));
  };
  const auto branch=read_id(names,16);
  require(branch && std::to_integer<unsigned>(names.at(12)),"indexed ownership fixture lacks a name branch");
  const auto rerouted=image(backing->stable,4096);
  const auto rerouted_baseline=PagedObjectStoreSnapshot::open(rerouted,limits);
  const auto prior_view=ownership_view(rerouted_baseline);
  auto new_names=names;
  auto new_branch=old_store.read(branch,4096);
  const auto next_page=read_id(names,24),replacement=kNativeNameIndexObject|next_page;
  write_id(new_names,16,replacement);
  write_id(new_names,24,next_page+1);
  write_id(new_branch,24,replacement);
  const std::array move_root{StoreMutation{kNativeNameIndexObject,false,std::move(new_names)},
      StoreMutation{replacement,false,std::move(new_branch)}};
  const StoreMutation removal{branch,true,{}};
  {
    auto editor=PagedObjectStoreWriter::resume(rerouted,identity(),rerouted_baseline.info().generation,limits,raw);
    editor.commit(move_root);
    const auto orphaned=editor.snapshot();
    const auto orphaned_view=ownership_view(orphaned);
    refuses(NativeFsErrorCode::corrupt,[&]{orphaned_view.verify_all();});
    refuses(NativeFsErrorCode::corrupt,[&]{(void)orphaned_view.compare_ownership(prior_view,ownership_budget);});
    editor.commit({&removal,1});
    const auto settled=editor.snapshot();
    const auto settled_view=ownership_view(settled);
    settled_view.verify_all();
    require(settled_view.compare_ownership(prior_view,ownership_budget).has_value(),
        "shadow refused a rerouted name root after retiring its former branch");
  }
  {
    auto editor=PagedObjectStoreWriter::resume(backing,identity(),old_store.info().generation,limits,raw);
    editor.commit({&removal,1});
  }
  const auto new_store=PagedObjectStoreSnapshot::open(backing,limits);
  const auto after=ownership_view(new_store);
  refuses(NativeFsErrorCode::corrupt,[&]{(void)after.compare_ownership(before,ownership_budget);});
  refuses(NativeFsErrorCode::storage_failure,[&]{after.verify_all();});
  std::cout<<"indexed_ownership_links missing_referenced_branch_refused=1"
      " orphaned_branch_refused=1 retired_branch_accepted=1\n";
}

void indexed_ownership_recovery() {
  using Error=NativeFsErrorCode;
  const auto seed=empty();
  const auto keep=payload(881),edit=payload(882);
  const auto seeded=[&] {
    auto writer=new_writer(seed);
    return writer.apply(std::array{file_create("keep"),file_write("keep",0,keep),file_create("edit")});
  }();
  const std::array change{file_write("edit",7,edit),file_rename("edit","updated")};
  auto probe=image(seed->stable,4096);
  std::size_t boundaries=0;
  {
    auto writer=resume_writer(probe,seeded.storage.generation);
    const auto calls=probe->calls;
    writer.apply(change);
    boundaries=probe->calls-calls;
  }
  std::size_t old=0,complete=0,deferred=0;
  for(unsigned mode=0;mode<3;++mode)for(std::size_t cut=0;cut<boundaries;++cut) {
    const auto backing=image(seed->stable,4096);
    const auto baseline=PagedObjectStoreSnapshot::open(backing,limits);
    const auto before=ownership_view(baseline);
    before.verify_all();
    {
      auto writer=resume_writer(backing,seeded.storage.generation);
      backing->failure=mode;
      backing->fail_at=backing->calls+cut;
      refuses(Error::storage_failure,[&]{writer.apply(change);});
      require(writer.poisoned(),"shadow fault did not fence the interrupted owner");
    }
    backing->live=backing->stable;
    const auto current=PagedObjectStoreSnapshot::open(backing,limits);
    const auto after=ownership_view(current);
    const auto result=after.compare_ownership(before,ownership_budget);
    const auto reopened=NativeFilesystemSnapshot::open_image(backing,indexed);
    const bool committed=after.root().sequence!=before.root().sequence;
    reopened.verify_all();
    require(reopened.read("keep",0,100)==keep,"shadow recovery lost acknowledged contents");
    if(committed) {
      require(reopened.read("updated",7,100)==edit,"shadow recovery mixed rename and data publication");
      ++complete;
    }else {
      require(reopened.read("edit",0,100).empty(),"shadow recovery exposed unpublished bytes");
      ++old;
    }
    const auto health=current.info();
    const bool degraded=health.degraded_roots || health.degraded_metadata || health.degraded_payloads;
    require(bool(result)!=degraded && (!result || bool(result->changed_objects)==committed),
        "shadow recovery disagreed with the independent checkpoint");
    if(!result)++deferred;
  }
  require(old && complete && deferred,"shadow fault campaign missed a recovery outcome");
  const auto baseline=PagedObjectStoreSnapshot::open(seed,limits);
  const auto before=ownership_view(baseline);
  before.verify_all();
  const auto foreign=PagedObjectStoreSnapshot::open(image(seed->stable,4096),limits);
  require(!ownership_view(foreign).compare_ownership(before,ownership_budget),"shadow accepted a different backing");
  {
    auto writer=PagedObjectStoreWriter::resume(seed,identity(),seeded.storage.generation,limits,raw);
    const NativeNameEdit inconsistent{{1,"edit"},seeded.created_inodes[1],seeded.created_inodes[0]};
    NativeNameIndex::commit(writer,{&inconsistent,1});
  }
  const auto current=PagedObjectStoreSnapshot::open(seed,limits);
  const auto after=ownership_view(current);
  refuses(Error::corrupt,[&]{(void)after.compare_ownership(before,ownership_budget);});
  refuses(Error::corrupt,[&]{after.verify_all();});
  std::cout<<"indexed_ownership_recovery cuts="<<old+complete<<" previous="<<old<<" committed="<<complete
      <<" degraded_deferred="<<deferred<<" inconsistent_name_refused=1\n";
}

void profile_cpython_reopen(const char* path,bool compressed=false) {
  if(compressed)require(store_zstd_available(),"compressed CPython profile requires Zstandard");
  const auto encoding=compressed?StoreCompressionOptions{StoreCompressionMode::automatic,3,true}:raw;
  const NamedCorpusFixture corpus(path);
  const auto& files=corpus.files();
  std::map<std::string,std::uint64_t> directories{{"",1}};
  for(const auto& directory:corpus.directories())directories.try_emplace(directory,0);
  const auto total=corpus.logical_bytes();

  auto backing=empty();
  backing->capacity=2*total+160ULL*1024*1024;
  IndexedVolumeBuilder builder(PagedObjectStoreWriter::create_mirrored(backing,identity(),
      {backing->capacity},encoding),2,directories.size()+files.size()+1,{},2);
  std::vector<IndexedInodeInput> directory_batch;
  std::uint64_t inode=1;
  for(auto& [path_id,key]:directories) {
    key=inode++;
    const auto separator=path_id.rfind('/');
    const auto parent=separator==std::string::npos?std::string{}:path_id.substr(0,separator);
    const auto leaf=separator==std::string::npos?path_id:path_id.substr(separator+1);
    const bool root=path_id.empty();
    directory_batch.push_back({key,root?0:directories.at(parent),0,root?1U:2U,2,true,leaf,std::nullopt,std::nullopt,std::nullopt});
    if(directory_batch.size()==32) {
      builder.append(directory_batch);
      directory_batch.clear();
    }
  }
  if(!directory_batch.empty())builder.append(directory_batch);

  std::vector<IndexedInodeInput> inode_batch;
  std::vector<IndexedExtentInput> extents;
  std::vector<Bytes> payloads;
  const auto publish=[&] {
    builder.append(inode_batch,extents);
    inode_batch.clear();
    extents.clear();
    payloads.clear();
  };
  for(const auto& file:files) {
    if(inode_batch.size()==32 || extents.size()+(file.bytes+kNativeExtentBytes-1)/kNativeExtentBytes>48)publish();
    const auto separator=file.path.rfind('/');
    const auto parent=separator==std::string::npos?std::string{}:file.path.substr(0,separator);
    const auto leaf=separator==std::string::npos?file.path:file.path.substr(separator+1);
    const auto id=inode++;
    inode_batch.push_back({id,directories.at(parent),file.bytes,2,2,false,leaf,std::nullopt,std::nullopt,std::nullopt});
    const auto& payload=payloads.emplace_back(corpus.read(file));
    for(std::size_t first=0;first<payload.size();first+=kNativeExtentBytes) {
      auto bytes=std::span(payload).subspan(first,(std::min<std::size_t>)(payload.size()-first,kNativeExtentBytes));
      while(!bytes.empty() && bytes.back()==std::byte{})bytes=bytes.first(bytes.size()-1);
      if(!bytes.empty())extents.push_back({id,first/kNativeExtentBytes,bytes});
    }
  }
  if(!inode_batch.empty())publish();
  const auto published=builder.finish();
  profile_indexed_reopen(backing,published,static_cast<unsigned>(files.size()),total,
      compressed?"cpython_compressed":"cpython_lib",
      [&](const NativeFilesystemSnapshot& restored) {
    for(const auto& file:files) {
      require(restored.stat(file.path).logical_bytes==file.bytes &&
          restored.read(file.path,0,checked_read_size(file.bytes))==
              corpus.read(file),
          "CPython source file differs after indexed reopen");
    }
  },encoding);
}

enum class NamedInlineProfile { inline_control, fresh_packed, migrated, packed_reclaim };
enum class PackedReadback { point, paged, paged_batch };
struct IndexedReopenOptions {
  unsigned failure_unit=4096;
  bool measure_phases=false;
  PackedReadback readback=PackedReadback::point;
  bool batched_ingest=false;
  bool journaled=false;
  std::uint64_t reserved_extent=0;
  NativeIndexedDataLayout layout=NativeIndexedDataLayout::packed_small_file_inodes;
  unsigned permutation_seed=0;
  bool compact=false;
  bool measure_roles=false;
  bool compact_paging=false;
  bool compact_cache=false;
  bool compact_recompress=false;
  bool compact_domain_census=false;
};
constexpr unsigned packed_reopen_pressure_files=32768;
constexpr unsigned packed_reopen_scale_files=100000;
constexpr unsigned packed_reopen_million_files=1000000;
PackedReadback packed_readback(std::string_view mode) {
  if(mode=="paged")return PackedReadback::paged;
  if(mode=="paged_batch")return PackedReadback::paged_batch;
  require(mode=="point","packed reopen readback must be point, paged or paged_batch");
  return PackedReadback::point;
}
unsigned profile_count(std::string_view input,unsigned limit,const char* detail) {
  unsigned value=0;
  const auto parsed=std::from_chars(input.data(),input.data()+input.size(),value);
  require(parsed.ec==std::errc{} && parsed.ptr==input.data()+input.size() && value && value<=limit,detail);
  return value;
}

struct IndexedProfileSpace {
  std::uint64_t extent=0,end=0,root_region=0,tree=0,record=0,padding=0;
};
void profile_indexed_space(std::string_view stage,const Ram& backing,const NativeFilesystemSnapshot& snapshot,
    IndexedProfileSpace* observed=nullptr) {
  std::uint64_t tree_bytes=0,record_bytes=0;
  const auto layout=PagedPhysicalInspection::visit(snapshot,[&](const auto& record) {
    const auto bytes=std::uint64_t{record.header_bytes}+record.stored_bytes;
    (record.object_id?record_bytes:tree_bytes)+=record.peer?2*bytes:bytes;
  });
  const auto counted=layout.root_region_bytes+tree_bytes+record_bytes;
  require(counted<=layout.end && layout.end<=backing.extent(),"indexed compaction footprint exceeds the backing");
  if(observed)*observed={backing.extent(),layout.end,layout.root_region_bytes,tree_bytes,record_bytes,layout.end-counted};
  std::cout<<"indexed_compaction_space stage="<<stage<<" extent_bytes="<<backing.extent()
      <<" committed_end_bytes="<<layout.end<<" root_region_bytes="<<layout.root_region_bytes
      <<" live_tree_replica_bytes="<<tree_bytes<<" live_record_replica_bytes="<<record_bytes
      <<" history_and_padding_bytes="<<layout.end-counted<<std::endl;
}

// Test-only reader of an independently owned, quiescent synthetic image.
// The underlying model is retained as const; the wrapper has no writable path.
class PackedQueryReadOnlyRam final:public StoreByteIo {
 public:
  enum class Mode {steady,zero,prior_degraded,after_changed,after_zero,after_throw,after_degraded,
                    initial_throw,first_changed,first_zero,first_throw,first_degraded};
  explicit PackedQueryReadOnlyRam(std::shared_ptr<const Ram> medium):medium_(std::move(medium)) {
    require(bool(medium_),"packed cache fixture missing owned medium");
  }
  void arm(Mode mode) noexcept {mode_=mode;reads_=revisions_=0;armed_=true;}
  void note_owned_mutation() {
    require(!armed_ && base_revision_==1,"invalid owned fixture revision transition");
    base_revision_=2;
  }
  std::size_t requested_reads() const noexcept {return reads_;}
  std::size_t revision_checks() const noexcept {return revisions_;}
  std::uint64_t extent() const override{return medium_->extent();}
  StoreIoContract contract() const noexcept override{return medium_->contract();}
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
    if(armed_)++reads_;
    medium_->read_exact(at,out);
  }
  std::uint64_t content_revision() const override {
    if(!armed_)return base_revision_;
    ++revisions_;
    if(mode_==Mode::initial_throw || (mode_==Mode::first_throw && revisions_>1) ||
       (mode_==Mode::after_throw && reads_))throw std::runtime_error("invented revision observation failure");
    if(mode_==Mode::zero || (mode_==Mode::first_zero && revisions_>1) ||
       (mode_==Mode::after_zero && reads_))return 0;
    if((mode_==Mode::first_changed && revisions_>1) || (mode_==Mode::after_changed && reads_))return base_revision_+1;
    return base_revision_;
  }
  bool backing_degraded() const noexcept override {
    return armed_ && (mode_==Mode::prior_degraded || (mode_==Mode::first_degraded && revisions_) ||
        (mode_==Mode::after_degraded && reads_));
  }
  void write_exact(std::uint64_t,std::span<const std::byte>) override {throw std::runtime_error("read-only cache fixture write");}
  void flush() override {throw std::runtime_error("read-only cache fixture flush");}
  void admit_write(std::uint64_t) override {throw std::runtime_error("read-only cache fixture admission");}
 protected:
  bool allows_writer() const noexcept override{return false;}
 private:
  std::shared_ptr<const Ram> medium_;
  Mode mode_=Mode::steady;
  bool armed_=false;
  std::uint64_t base_revision_=1;
  mutable std::size_t reads_=0,revisions_=0;
};

std::string packed_query_digest(std::span<const std::byte> bytes) {
  std::string hex;
  const auto sha=clean_generation::sha256(clean_generation::View(
      reinterpret_cast<const clean_generation::Byte*>(bytes.data()),bytes.size()));
  for(const auto byte:sha) {
    constexpr std::string_view digits="0123456789abcdef";
    const auto n=static_cast<unsigned>(byte);
    hex.push_back(digits[n>>4]);hex.push_back(digits[n&15]);
  }
  return hex;
}

void indexed_packed_query_cache_r0() {
  using Error=NativeFsErrorCode;
  using Mode=PackedQueryReadOnlyRam::Mode;
  constexpr auto policy=NativeBatchReadPolicy::packed_query_cache_r0;
  constexpr std::array<std::string_view,27> fixture_sha{{
    "0d05cf57c05e242e54e2dbc88737d7e8868eebda8df57c32ebc4a6f191a0207a",
    "953218e6da93ec395c2a9b4f90002d482707da3e2dd44960962d7e97fe19cfd8",
    "c8b178be11d1dcabb5141b8738a4d586dba4a10eea6cf5f142d6dd1f9bc5cb7c",
    "df621dd31f2da98dbb37e6af0700ce4523b6d0103d95498ec38a3883c0fd6f10",
    "69e3d0405a199c17ac0d04799962d478b8183d0d3ff40265ccf8a9bf89a42dc1",
    "95b327bc975861dfcdd10bc8abe46bcee95023e25b1ee20427bd88fa5c146003",
    "ac41c4f913fdd74fd29963eb3cab0382561ce50471a02d74abbfaa71adc8de83",
    "83828b84dd7f53115791619cf97b974e40e60f0f6cd48f03437d3e17ecbb2970",
    "aac0959040c79fe1e0114733c7832d3d77b5d52e4716eb8eee1fb966798a84c7",
    "805f725e08f96a52f2918852b13ad248e494e81563f83c8beadf8edb5b92e9a6",
    "832ea830b3c4c048fe04370d60723039f5b7175eacb313a736fe2a18c2a545af",
    "3ad9d7f6dbac55578f50c913a52f1f7ab553f7447a4e20a507ac29a6b02a3636",
    "a2c7b119b10f263d893ab06cdc385557caed7eaafcc22f5b0ccb748828802f08",
    "d16f88f55d9f90f95d3805e3f4b1f7b126384f59514e73037383f2edab9f3c2c",
    "d73851a62c6f16713cc540d3c88269f5300de892b798d844e8bf6ccef3d6f537",
    "21ab942637fd5d83bf1c99fde75e6520945ded20c7ef612e3b1db05f6c5c0889",
    "80bdfa53cf83f674f3718481e7a65b2fa47004b8732b50ddbda6feaf909bb30f",
    "299165e8fc449caa022d57fef0002e83ab0f3f519140ba8675e5efbf10bca469",
    "1bfa9925b7e2c0323750c17774bac4fccb66737aa39835bc14240c27247879b8",
    "44d32215692a6986ec7b7d53f4e0969c6477f610194344cb1b86be3e4254df26",
    "f0fb13a48119e47d317f32d7a4db27dc34ba82780bdd1f690b0c0e0d71e67f3a",
    "b8299000131bdb58b09ad1af7005e9c02725a33c4f7a41ee0a56208c10c211eb",
    "b289ddb25708105a94013853d85b0c107e86d7995d4965a1c8810c0ab7d2f037",
    "baf0f8a8d3dcd45a5fde8293af0eb232c5a644a136cb3ecb3ab5ed7f31069be2",
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    "72eb0ce983a52c299129e7c74b7df99675cbff35ce9b23aa4c73c6ad676c503f",
    "ae662395c641c75e859d21a0353215fddad3a4c245cfa64c250a430140d67d34",
  }};
  std::array<Bytes,27> files;
  for(unsigned i=0;i<24;++i)files[i]=payload(i);
  files[25].resize(65540);files[25].back()=std::byte{0x7d};
  files[26]=data(641,271);
  for(std::size_t i=0;i<files.size();++i)
    require(packed_query_digest(files[i])==fixture_sha[i],"packed cache frozen payload differs");
  const auto expected=[&](std::span<const NativeInodeReadRange> ranges) {
    std::vector<Bytes> result;
    for(const auto& row:ranges) {
      require(row.inode>=3 && row.inode<=29,"packed cache fixture requested unknown positive inode");
      const auto& file=files[static_cast<std::size_t>(row.inode-3)];
      const auto begin=static_cast<std::size_t>((std::min)(row.offset,std::uint64_t{file.size()}));
      const auto size=(std::min)(file.size()-begin,std::size_t{row.bytes});
      result.emplace_back(file.begin()+static_cast<std::ptrdiff_t>(begin),
          file.begin()+static_cast<std::ptrdiff_t>(begin+size));
    }
    return result;
  };
  const auto aggregate=[&](const std::vector<Bytes>& result) {
    Bytes all;for(const auto& file:result)all.insert(all.end(),file.begin(),file.end());
    return packed_query_digest(all);
  };
  for(const auto unit:{4096U,65536U}) {
    const auto build=[&](NativeIndexedDataLayout layout) {
      auto backing=empty();backing->failure_unit=unit;
      {
        auto writer=NativeFilesystemWriter::initialize_indexed(PagedObjectStoreWriter::create_mirrored(
            backing,identity(),limits,raw,PagedStoreBankLayout::compact),layout);
        file_apply(writer,file_create("Data",true));
        std::vector<NativeFileMutation> edits;
        for(unsigned i=0;i<24;++i) {
          const auto path="Data/"+file(i);edits.push_back(file_create(path));
          edits.push_back(file_write(path,0,files[i]));
        }
        edits.push_back(file_create("Data/empty"));
        edits.push_back(file_create("Data/hole"));
        edits.push_back(file_write("Data/hole",65539,Bytes{std::byte{0x7d}}));
        edits.push_back(file_create("Data/standalone"));
        edits.push_back(file_write("Data/standalone",0,files[26]));
        writer.apply(edits);
      }
      const auto verified=NativeFilesystemSnapshot::open_image(backing,indexed);
      verified.verify_all();
      require(verified.stat("Data").inode==2 && verified.stat("Data/empty").inode==27 &&
          verified.stat("Data/hole").inode==28 && verified.stat("Data/standalone").inode==29,
          "packed cache fixture identity differs");
      for(unsigned i=0;i<24;++i)require(verified.stat("Data/"+file(i)).inode==i+3,
          "packed cache fixture inode order differs");
      return backing;
    };
    const std::shared_ptr<const Ram> medium=build(NativeIndexedDataLayout::packed_small_file_inodes);
    const auto initial=profile_durable_digest(*medium);
    const auto initial_writes=medium->write_bytes;
    const auto initial_fences=medium->flushes;
    const auto provider=[&](std::shared_ptr<const Ram> source=std::shared_ptr<const Ram>{}) {
      return std::make_shared<PackedQueryReadOnlyRam>(source?std::move(source):medium);
    };
    std::size_t positives=0,refused=0;
    const auto positive=[&](std::vector<NativeInodeReadRange> ranges,std::string_view sha,
        Mode mode=Mode::steady,bool no_revision=false,std::shared_ptr<const Ram> source={}) {
      const auto want=expected(ranges);
      require(aggregate(want)==sha,"packed cache frozen expected result differs");
      const auto old_provider=provider(source);
      const auto old=NativeFilesystemSnapshot::open_image(old_provider,indexed);
      old_provider->arm(Mode::steady);
      require(old.read_inode_ranges(ranges)==want,"packed cache original bytes differ");
      const auto old_reads=old_provider->requested_reads();
      const auto next_provider=provider(source);
      const auto next=NativeFilesystemSnapshot::open_image(next_provider,indexed);
      next_provider->arm(mode);
      const auto got=next.read_inode_ranges(ranges,policy);
      require(got==want && aggregate(got)==sha,"packed cache opt-in bytes differ");
      if(no_revision)require(next_provider->revision_checks()==0 && next_provider->requested_reads()==old_reads,
          "packed cache deterministic refusal broadened old read path");
      if(mode==Mode::zero)require(next_provider->revision_checks()==1 && next_provider->requested_reads()==old_reads,
          "packed cache known zero did not use the old path");
      ++positives;
    };
    const auto negative=[&](std::vector<NativeInodeReadRange> ranges,Error code,
        Mode mode=Mode::steady,bool zero_reads=false,bool old_too=false,
        NativeBatchReadPolicy requested=NativeBatchReadPolicy::packed_query_cache_r0) {
      if(old_too) {
        const auto old_provider=provider();
        const auto old=NativeFilesystemSnapshot::open_image(old_provider,indexed);
        old_provider->arm(Mode::steady);
        refuses(code,[&]{(void)old.read_inode_ranges(ranges);});
        if(zero_reads)require(!old_provider->requested_reads(),"old budget error read backing");
      }
      const auto box=provider();
      const auto snap=NativeFilesystemSnapshot::open_image(box,indexed);
      box->arm(mode);
      refuses(code,[&]{(void)snap.read_inode_ranges(ranges,requested);});
      if(zero_reads)require(!box->requested_reads(),"packed cache refusal performed a requested read");
      if(mode==Mode::steady && zero_reads)require(!box->revision_checks(),"packed cache budget error reached revision");
      if(mode==Mode::initial_throw)require(box->revision_checks()==1,"packed cache initial refusal retried revision");
      if(mode==Mode::first_changed || mode==Mode::first_zero || mode==Mode::first_throw)
        require(box->revision_checks()==2,"packed cache first-request refusal retried revision");
      if(mode==Mode::first_degraded)require(box->revision_checks()==1,"packed cache first-request degradation passed health");
      if(mode==Mode::after_changed || mode==Mode::after_zero || mode==Mode::after_throw || mode==Mode::after_degraded)
        require(box->requested_reads()>0,"packed cache post-entry control did not reach actual synthetic read");
      ++refused;
    };
    positive({},"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",Mode::steady,true);
    positive({{3,0,17},{17,2,100},{3,1,16},{25,17,1},{4,16,2},{17,0,0},{11,3,7},{3,17,1}},"9e57300d6fe9f90e19e4a429f3ab681adf7cf6b7c7038ba523ceb85a2a4d5ce8");
    positive({{28,65534,8},{28,0,4096},{28,65540,1},{27,0,7}},"291c4e45d83392868e75453518098890373f1df26d40d7030fdfb1ae0c2ab5c9");
    positive({{29,0,641},{3,0,17},{29,640,3},{29,641,1}},"fb938246288e6b88f82c97a771db137d8e10f3e0d984f9063e595efc277a1454");
    positive({{3,0,4194303},{4,0,1}},"dbd4586d47d99d340f62eedf3a2ca413f678612c97cefe9884f1918be0af3b98",Mode::steady,true);
    positive(std::vector<NativeInodeReadRange>(1024,NativeInodeReadRange{3,0,0}),"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    positive({{17,0,17},{3,0,17},{17,17,1},{3,0,17}},"aa3e4dd2a61e64fc191a1a5a0c0221e0e8d6fc29b5152590732de0055469aacd",Mode::zero);
    {
      const std::shared_ptr<const Ram> standalone=build(NativeIndexedDataLayout::inline_small_files);
      const auto box=provider(standalone);
      const auto view=NativeFilesystemSnapshot::open_image(box,indexed);
      const std::array<NativeInodeReadRange,4> ranges{{{17,0,17},{3,0,17},{17,17,1},{3,0,17}}};
      box->arm(Mode::steady);
      require(view.read_inode_ranges(ranges,policy)==expected(ranges) && !box->revision_checks(),
          "packed cache standalone layout used extended policy");
    }
    positive({{25,0,17},{3,0,17},{11,0,17},{25,0,17}},"f3f0472364b547aa6f8df5472c9f5f5932cef0ecbb4c5c44fa77a498859c78b0");
    {
      const auto a=NativeFilesystemSnapshot::open_image(provider(),indexed);
      const auto b=NativeFilesystemSnapshot::open_image(provider(),indexed);
      const auto page=a.list_inode_page(2,{},2);
      require(page.next.has_value(),"packed cache cursor fixture missing continuation");
      refuses(Error::invalid_operation,[&]{(void)b.list_inode_page(2,*page.next,2);});
    }
    positive({{3,0,17},{17,0,17},{3,0,17}},"f8e3d2ad40ca7318e0ad22404339b3b0187d593887a5e3710814b484e4f980bb",Mode::zero);
    positive({{3,0,4128575},{4,0,1}},"dbd4586d47d99d340f62eedf3a2ca413f678612c97cefe9884f1918be0af3b98",Mode::steady,true);
    positive({{3,0,4128571},{4,0,1}},"dbd4586d47d99d340f62eedf3a2ca413f678612c97cefe9884f1918be0af3b98",Mode::steady,true);
    positive({{3,0,4127999},{4,0,1}},"dbd4586d47d99d340f62eedf3a2ca413f678612c97cefe9884f1918be0af3b98",Mode::steady,true);
    negative(std::vector<NativeInodeReadRange>(1025,NativeInodeReadRange{3,0,0}),Error::limit,Mode::steady,true,true);
    negative({{3,0,4194304},{4,0,1}},Error::limit,Mode::steady,true,true);
    negative({{3,0,17}},Error::invalid_operation,Mode::steady,true,false,static_cast<NativeBatchReadPolicy>(99));
    negative({{30,0,0},{2,0,0}},Error::not_found,Mode::steady,false,true);
    negative({{2,0,0},{30,0,0}},Error::is_directory,Mode::steady,false,true);
    negative({{3,0,17},{30,0,1}},Error::not_found,Mode::steady,false,true);
    negative({{3,0,17},{2,0,1}},Error::is_directory,Mode::steady,false,true);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::after_changed,false);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::after_zero,false);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::after_throw,false);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::after_degraded,false);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::initial_throw,true);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::first_changed,true);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::first_zero,true);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::first_throw,true);
    negative({{3,0,17},{17,0,17},{3,0,17}},Error::storage_failure,Mode::first_degraded,true);
    // Select the current physical packed page from the independently checked
    // index, not an arbitrary matching historic byte sequence.
    std::optional<PagedPhysicalRecord> packed;
    {
      const auto view=NativeFilesystemSnapshot::open_image(provider(),indexed);
      PagedPhysicalInspection::visit(view,[&](const auto& record){
        if(record.object_id==(kIndexedInodePageObject|1)) {
          require(!packed,"packed cache duplicate physical page");packed=record;
        }
      });
    }
    require(packed && packed->primary && packed->peer && packed->primary!=packed->peer,
        "packed cache fixture lacks mirrored page");
    {
      auto fault=image(medium->live,unit);
      const auto box=provider(fault);
      const auto view=NativeFilesystemSnapshot::open_image(box,indexed);
      require(packed->primary<fault->live.size() && packed->peer<fault->live.size(),"packed cache damage bounds");
      fault->live[packed->primary]^=std::byte{1};fault->live[packed->peer]^=std::byte{1};
      box->note_owned_mutation();
      box->arm(Mode::steady);
      const std::array<NativeInodeReadRange,2> rows{{{3,0,17},{17,0,17}}};
      refuses(Error::storage_failure,[&]{(void)view.read_inode_ranges(rows,policy);});
      require(box->requested_reads()>0,"packed cache both-copy damage not observed");
      ++refused;
    }
    {
      auto fault=image(medium->live,unit);
      const auto box=provider(fault);
      const auto view=NativeFilesystemSnapshot::open_image(box,indexed);
      fault->unreadable_offsets[0]=packed->primary;
      box->arm(Mode::prior_degraded);
      const std::array<NativeInodeReadRange,3> rows{{{3,0,17},{17,0,17},{3,0,17}}};
      const auto got=view.read_inode_ranges(rows,policy);
      require(got==expected(rows) && aggregate(got)=="f8e3d2ad40ca7318e0ad22404339b3b0187d593887a5e3710814b484e4f980bb" &&
          !box->revision_checks(),"packed cache known degraded route did not recover exact old bytes");
      ++positives;
    }
    const auto box=provider();
    const auto no_write=[&](const auto& call) {
      bool caught=false;try{call();}catch(const std::runtime_error&){caught=true;}
      require(caught,"immutable packed cache provider admitted a write");
    };
    no_write([&]{box->write_exact(0,files[0]);});
    no_write([&]{box->flush();});
    no_write([&]{box->admit_write(medium->extent());});
    require(positives==13 && refused==17 && medium->write_bytes==initial_writes &&
        medium->flushes==initial_fences && profile_durable_digest(*medium)==initial,
        "packed cache directed controls or immutable source differ");
    std::cout<<"indexed_packed_query_cache_r0 unit="<<unit<<" positive=13 refused=17 wrapper_refused=3"
        <<" source_exact=1 original_order=1 default=unchanged native=NO"<<std::endl;
  }
}

// Fixed-domain accounting of existing checked records, not a new wire parser.
// IDs and ordinal rules come from the maintained version-one object domains.
enum class ProfileDomain : std::size_t {
  store_index,namespace_root,standalone_inode,packed_inode,name_index,data,lifetime,retirement,
  bad_domain,bad_ordinal
};
constexpr ProfileDomain profile_recompress_domain(std::uint64_t id) noexcept {
  if(!id)return ProfileDomain::store_index;
  if(id==1)return ProfileDomain::namespace_root;
  constexpr auto ordinal_mask=(std::uint64_t{1}<<61)-1;
  const auto domain=id>>61;
  if(!domain || domain==7)return ProfileDomain::bad_domain;
  if(!(id&ordinal_mask) && domain!=3)return ProfileDomain::bad_ordinal;
  switch(domain) {
    case 1:return ProfileDomain::data;
    case 2:return ProfileDomain::lifetime;
    case 3:return ProfileDomain::name_index;
    case 4:return ProfileDomain::standalone_inode;
    case 5:return ProfileDomain::retirement;
    case 6:return ProfileDomain::packed_inode;
    default:return ProfileDomain::bad_domain;
  }
}
void profile_recompress_domain_controls() {
  constexpr std::array<std::pair<std::uint64_t,ProfileDomain>,18> controls{{
    {0ULL,ProfileDomain::store_index},
    {1ULL,ProfileDomain::namespace_root},
    {2305843009213693953ULL,ProfileDomain::data},
    {4611686018427387907ULL,ProfileDomain::lifetime},
    {6917529027641081856ULL,ProfileDomain::name_index},
    {6917529027641081857ULL,ProfileDomain::name_index},
    {9223372036854775809ULL,ProfileDomain::standalone_inode},
    {11529215046068469761ULL,ProfileDomain::retirement},
    {13835058055282163713ULL,ProfileDomain::packed_inode},
    {16140901064495857663ULL,ProfileDomain::packed_inode},
    {2ULL,ProfileDomain::bad_domain},
    {2305843009213693952ULL,ProfileDomain::bad_ordinal},
    {4611686018427387904ULL,ProfileDomain::bad_ordinal},
    {9223372036854775808ULL,ProfileDomain::bad_ordinal},
    {11529215046068469760ULL,ProfileDomain::bad_ordinal},
    {13835058055282163712ULL,ProfileDomain::bad_ordinal},
    {16140901064495857665ULL,ProfileDomain::bad_domain},
    {18446744073709551615ULL,ProfileDomain::bad_domain},
  }};
  unsigned positive=0,refused=0;
  for(const auto& [id,expected]:controls) {
    const auto actual=profile_recompress_domain(id);
    require(actual==expected,"recompression domain classifier control differs");
    if(actual==ProfileDomain::bad_domain || actual==ProfileDomain::bad_ordinal)++refused;
    else ++positive;
  }
  require(positive==10 && refused==8,"recompression domain classifier control roster differs");
}
struct ProfileDomainRow {
  std::uint64_t objects=0,logical=0,stored=0,headers=0;
  std::array<std::uint64_t,4> codec_count{},codec_stored{};
};
struct ProfileDomainCensus {
  std::array<ProfileDomainRow,8> rows{};
  std::uint64_t tree_pages=0,tree_page_bytes=0,tree_replica_bytes=0;
  bool complete=false;
};
void profile_domain_add(std::uint64_t& value,std::uint64_t increment,std::uint64_t cap) {
  require(value<=cap && increment<=cap-value,"recompression domain scalar bound");
  value+=increment;
}
void profile_domain_emit(std::string_view stage,const ProfileDomainCensus& census) {
  constexpr std::array<std::string_view,8> names{{
      "store_index","namespace","standalone_inode","packed_inode","name_index","data","lifetime","retirement"}};
  for(std::size_t i=0;i<names.size();++i) {
    const auto& row=census.rows[i];
    std::cout<<"indexed_recompress_domain_census arm="<<stage<<" domain="<<names[i]
        <<" objects="<<row.objects<<" logical_object_bytes="<<row.logical
        <<" record_stored_replica_bytes="<<row.stored<<" record_header_replica_bytes="<<row.headers
        <<" record_replica_bytes="<<row.stored+row.headers
        <<" raw_count="<<row.codec_count[0]<<" zstd_count="<<row.codec_count[1]
        <<" zero_count="<<row.codec_count[2]<<" pattern_count="<<row.codec_count[3]
        <<" raw_replica_bytes="<<row.codec_stored[0]<<" zstd_replica_bytes="<<row.codec_stored[1]
        <<" zero_replica_bytes="<<row.codec_stored[2]<<" pattern_replica_bytes="<<row.codec_stored[3]
        <<" tree_pages="<<(i?0:census.tree_pages)<<" tree_page_bytes="<<(i?0:census.tree_page_bytes)
        <<" tree_replica_bytes="<<(i?0:census.tree_replica_bytes)<<std::endl;
  }
}

// Diagnostic over an already independently verified owned model. The checked
// index supplies both stream locations; header bytes are observed directly,
// not charged as modeled I/O or used as new recovery/publication authority.
void profile_recompress_codecs(std::string_view stage,const Ram& medium,
    const NativeFilesystemSnapshot& snapshot,bool raw_only,
    ProfileDomainCensus* domains=nullptr,const IndexedProfileSpace* space=nullptr) {
  snapshot.verify_all();
  const auto info=snapshot.storage_info();
  require(info.replicated_checkpoint && !info.degraded_root && !info.degraded_checkpoint,
      "recompression codec census requires verified replicas");
  require((domains==nullptr)==(space==nullptr),"recompression domain census scope differs");
  std::uint64_t domain_objects_cap=0,domain_logical_cap=0;
  const auto domain_physical_cap=medium.extent();
  if(domains) {
    require(!domains->complete && std::in_range<std::uint64_t>(info.objects),"recompression domain owner differs");
    domain_objects_cap=static_cast<std::uint64_t>(info.objects);
    require(domain_objects_cap<=(std::numeric_limits<std::uint64_t>::max)()/kStoreMaxObjectBytes,
        "recompression domain logical bound");
    domain_logical_cap=domain_objects_cap*kStoreMaxObjectBytes;
    require(info.logical_bytes<=domain_logical_cap,"recompression domain logical inventory bound");
  }
  std::array<std::uint64_t,4> count{},stored{};
  std::uint64_t previous=0,objects=0,total=0;
  const auto integer=[](std::span<const std::byte> bytes,std::size_t at,unsigned length) {
    require(length && length<=8 && at<=bytes.size() && length<=bytes.size()-at,"codec header integer extent");
    std::uint64_t result=0;
    for(unsigned i=0;i<length;++i)result|=std::uint64_t(std::to_integer<unsigned>(bytes[at+i]))<<(8*i);
    return result;
  };
  const auto layout=PagedPhysicalInspection::visit(snapshot,[&](const auto& record) {
    if(!record.object_id) {
      if(domains) {
        require(record.primary && record.peer && record.primary!=record.peer && !record.header_bytes &&
            (record.stored_bytes==1024 || record.stored_bytes==4096),"recompression domain tree geometry");
        if(!domains->tree_pages)domains->tree_page_bytes=record.stored_bytes;
        require(domains->tree_page_bytes==record.stored_bytes,"recompression domain mixed tree page extent");
        const auto paid=std::uint64_t{2}*record.stored_bytes;
        profile_domain_add(domains->tree_pages,1,domain_physical_cap/paid);
        profile_domain_add(domains->tree_replica_bytes,paid,domain_physical_cap);
      }
      return;
    }
    require(record.object_id>previous && record.primary && record.peer && record.primary!=record.peer &&
        record.header_bytes==128 && record.stored_bytes<=kStoreMaxObjectBytes,"codec census record geometry");
    previous=record.object_id;++objects;
    const std::uint64_t one=128ULL+record.stored_bytes,complete=2*one;
    std::array<std::array<std::byte,128>,2> headers{};
    std::array<std::size_t,2> filled{};
    std::uint64_t consumed=0;
    PagedPhysicalInspection::visit_record_ranges(record,[&](std::uint64_t at,std::uint64_t length) {
      require(length && at<=medium.live.size() && length<=medium.live.size()-at &&
          consumed<=complete && length<=complete-consumed,"codec census replica span bounds");
      for(std::size_t copy=0;copy<headers.size();++copy) {
        const auto start=copy*one;
        const auto first=(std::max)(consumed,start),last=(std::min)(consumed+length,start+128);
        if(first>=last)continue;
        const auto n=static_cast<std::size_t>(last-first);
        require(first-start==filled[copy] && n<=headers[copy].size()-filled[copy],"codec census header continuity");
        const auto from=static_cast<std::size_t>(at+first-consumed);
        std::copy_n(medium.live.begin()+static_cast<std::ptrdiff_t>(from),n,
            headers[copy].begin()+static_cast<std::ptrdiff_t>(filled[copy]));
        filled[copy]+=n;
      }
      consumed+=length;
    });
    require(consumed==complete && filled[0]==128 && filled[1]==128 && headers[0]==headers[1],
        "codec census mirrored header differs");
    const std::span<const std::byte> header(headers[0]);
    const auto tag=std::string_view(reinterpret_cast<const char*>(header.data()),8);
    const auto codec=integer(header,12,4),logical=integer(header,32,4),encoded=integer(header,36,4);
    require(tag=="FLTXDAT1" && integer(header,8,4)==1 && integer(header,16,8)==record.object_id &&
        integer(header,24,8)>0 && logical<=kStoreMaxObjectBytes && encoded==record.stored_bytes &&
        encoded<=logical && codec<count.size() && (!raw_only || codec==0),"codec census verified header differs");
    const auto index=static_cast<std::size_t>(codec);
    require(total<=medium.extent() && 2*encoded<=medium.extent()-total,"codec census price overflow");
    ++count[index];stored[index]+=2*encoded;total+=2*encoded;
    if(domains) {
      const auto domain=profile_recompress_domain(record.object_id);
      require(domain!=ProfileDomain::bad_domain,"recompression domain ID DOMAIN");
      require(domain!=ProfileDomain::bad_ordinal,"recompression domain ID ORDINAL");
      const auto lane=static_cast<std::size_t>(domain);
      require(lane && lane<domains->rows.size(),"recompression domain object lane differs");
      auto& tally=domains->rows[lane];
      profile_domain_add(tally.objects,1,domain_objects_cap);
      profile_domain_add(tally.logical,logical,domain_logical_cap);
      profile_domain_add(tally.stored,std::uint64_t{2}*encoded,domain_physical_cap);
      profile_domain_add(tally.headers,256,domain_physical_cap);
      profile_domain_add(tally.codec_count[index],1,domain_objects_cap);
      profile_domain_add(tally.codec_stored[index],std::uint64_t{2}*encoded,domain_physical_cap);
    }
  });
  require(objects==info.objects && total==info.stored_payload_bytes,"codec census complete inventory differs");
  if(domains) {
    ProfileDomainRow all{};
    require(domains->tree_pages && domains->tree_page_bytes &&
        domains->tree_pages<=domain_physical_cap/(2*domains->tree_page_bytes) &&
        domains->tree_pages*2*domains->tree_page_bytes==domains->tree_replica_bytes,
        "recompression domain tree price differs");
    for(std::size_t lane=1;lane<domains->rows.size();++lane) {
      const auto& tally=domains->rows[lane];
      profile_domain_add(all.objects,tally.objects,domain_objects_cap);
      profile_domain_add(all.logical,tally.logical,domain_logical_cap);
      profile_domain_add(all.stored,tally.stored,domain_physical_cap);
      profile_domain_add(all.headers,tally.headers,domain_physical_cap);
      std::uint64_t lane_objects=0,lane_stored=0;
      for(std::size_t c=0;c<count.size();++c) {
        profile_domain_add(lane_objects,tally.codec_count[c],domain_objects_cap);
        profile_domain_add(lane_stored,tally.codec_stored[c],domain_physical_cap);
        profile_domain_add(all.codec_count[c],tally.codec_count[c],domain_objects_cap);
        profile_domain_add(all.codec_stored[c],tally.codec_stored[c],domain_physical_cap);
      }
      require(lane_objects==tally.objects && lane_stored==tally.stored &&
          tally.objects<=domain_physical_cap/256 && tally.headers==tally.objects*256 &&
          tally.stored<=domain_physical_cap-tally.headers,"recompression domain lane price differs");
    }
    require(all.objects==objects && all.logical==info.logical_bytes && all.stored==total &&
        all.codec_count==count && all.codec_stored==stored && all.objects<=domain_physical_cap/256 &&
        all.headers==all.objects*256,"recompression domain inventory differs");
    std::uint64_t record_paid=all.stored;
    profile_domain_add(record_paid,all.headers,domain_physical_cap);
    std::uint64_t image_paid=layout.root_region_bytes;
    profile_domain_add(image_paid,domains->tree_replica_bytes,domain_physical_cap);
    profile_domain_add(image_paid,record_paid,domain_physical_cap);
    require(layout.root_region_bytes==kPagedStoreCheckpointWriteBytes && layout.end==info.physical_end &&
        layout.end<=domain_physical_cap && image_paid<=layout.end && space->extent==domain_physical_cap &&
        space->end==layout.end && space->root_region==layout.root_region_bytes &&
        space->tree==domains->tree_replica_bytes && space->record==record_paid &&
        space->padding==layout.end-image_paid,"recompression domain complete image price differs");
    domains->complete=true;
  }
  std::cout<<"indexed_recompress_codec_census arm="<<stage<<" objects="<<objects<<" stored_replica_bytes="<<total
      <<" raw_count="<<count[0]<<" zstd_count="<<count[1]<<" zero_count="<<count[2]<<" pattern_count="<<count[3]
      <<" raw_replica_bytes="<<stored[0]<<" zstd_replica_bytes="<<stored[1]
      <<" zero_replica_bytes="<<stored[2]<<" pattern_replica_bytes="<<stored[3]
      <<" verified=1 diagnostic_direct=1"<<std::endl;
}
template<class Verify>
void profile_indexed_compaction(std::shared_ptr<Ram> backing,NativeFilesystemSnapshot source,const Verify& verify,
    bool paired_paging=false,bool paired_cache=false,bool paired_recompress=false,bool paired_domains=false) {
  require(!paired_paging || !paired_cache,"distinct compact readback experiments");
  require(!paired_recompress || (!paired_paging && !paired_cache),"distinct compact recompression experiment");
  require(!paired_domains || paired_recompress,"domain census requires exact paired recompression");
  IndexedProfileSpace raw_space{};
  auto original=std::make_optional(std::move(source));
  const std::weak_ptr<Ram> source_lifetime=backing;
  const auto source_digest=profile_durable_digest(*backing);
  profile_indexed_space("populated",*backing,*original);
  auto held=std::make_optional(NativeFilesystemSnapshot::open_image(backing,original->image_storage()));
  auto head=std::make_shared<Ram>(Ram::FlushMode::undo_journal);
  auto target=std::make_shared<Ram>(Ram::FlushMode::undo_journal);
  head->failure_unit=target->failure_unit=backing->failure_unit;
  target->capacity=backing->capacity;
  const auto volume=identity_for(82),target_id=identity_for(92);
  {
    auto owner=NativeVolumeHeadWriter::create(head,volume,*original,NativeVolumePlacement::external,NativeVolumeHeadLayout::compact);
    const auto compacted=[&] {
      const IndexedProfilePhase read("compaction_source",true,*backing);
      const IndexedProfilePhase write("compaction_target",true,*target);
      auto snapshot=NativeFilesystemWriter::compact(*original,target,target_id,raw).snapshot();
      read.report();
      write.report();
      return snapshot;
    }();
    profile_indexed_space("compacted",*target,compacted,paired_domains?&raw_space:nullptr);
    const IndexedProfilePhase source_selection("compaction_selection_source",true,*backing);
    const IndexedProfilePhase selection("compaction_selection",true,*target,head.get());
    const auto selected=owner.publish_compacted(*original,compacted);
    selection.report();
    source_selection.report();
    require(!selected.degraded && selected.selection.epoch==2 && selected.selection.image_identity==target_id,
        "indexed compaction did not select the verified target");
  }
  // Let only the retained reader keep the old RAM image alive.
  const auto source_bytes=backing->extent();
  const auto source_sequence=original->sequence();
  original.reset();
  backing.reset();
  {
    const auto old=source_lifetime.lock();
    require(old && held->sequence()==source_sequence,"compaction lost the retained source image");
    std::cout<<"indexed_compaction_occupancy stage=selected_with_source extent_bytes="
        <<old->extent()+target->extent()+head->extent()<<" retained_source_bytes="<<old->extent()<<std::endl;
    const auto parts=verify(*held,*old);
    require(profile_durable_digest(*old)==source_digest,"compaction changed the retained source image");
    if(paired_paging || paired_cache || paired_recompress)require(source_bytes==670384128 &&
        source_digest=="b23fda5be0926f05acbc205e62c739a790fdd155072933618e974b54dcf48403" &&
        parts==std::array<std::uint64_t,4>{1845346824,661900,1751646208,627527},
        "matched compaction source readback differs");
  }
  held.reset();
  require(source_lifetime.expired(),"compaction kept the retired source image alive");
  if(paired_recompress) {
    auto selected=std::make_optional(NativeVolumeHeadView::open(head,volume,[&](const auto& id){
      return id==target_id?std::shared_ptr<StoreByteIo>{target}:nullptr;
    }));
    require(selected->info().selection.epoch==2 && selected->filesystem().sequence()==source_sequence,
        "independent selector reopen changed the compacted namespace");
    const auto baseline=verify(selected->filesystem(),*target);
    constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,3,true,false};
    require(store_zstd_available() && store_zstd_version()==10600,"exact Zstd160 private evaluation required");
    const auto raw_digest=profile_durable_digest(*target),prior_head=profile_durable_digest(*head);
    require(!selected->info().degraded && selected->info().selection.image_identity==target_id &&
        baseline==std::array<std::uint64_t,4>{1434067464,560846,1372143616,534985} &&
        target->extent()==36913152 && head->extent()==8192 &&
        raw_digest=="4e523f42dd853adb78767a893de2c468679fb172ae970803f99cfd499f1e329c" &&
        prior_head=="243761bd808680111381f605cec1f84529dc57713c1b7d4eceadc3d379b54961",
        "matched recompression raw compact baseline differs");
    const auto raw_info=selected->filesystem().storage_info();
    ProfileDomainCensus raw_census{},automatic_census{};
    profile_recompress_codecs("raw",*target,selected->filesystem(),true,
        paired_domains?&raw_census:nullptr,paired_domains?&raw_space:nullptr);
    const auto raw_writes=target->write_bytes,head_writes=head->write_bytes;
    const auto raw_fences=target->flushes,head_fences=head->flushes;
    const auto still_raw=[&] {
      return target->extent()==36913152 && target->write_bytes==raw_writes && profile_durable_digest(*target)==raw_digest;
    };
    const auto still_head=[&] {
      return head->extent()==8192 && head->write_bytes==head_writes && profile_durable_digest(*head)==prior_head;
    };
    auto recompressed=std::make_shared<Ram>(Ram::FlushMode::undo_journal);
    recompressed->failure_unit=target->failure_unit;recompressed->capacity=target->capacity;
    const auto new_id=identity_for(93);
    const auto candidate=[&] {
      const IndexedProfilePhase reading("recompression_source",true,*target);
      const IndexedProfilePhase writing("recompression_target",true,*recompressed);
      auto snapshot=NativeFilesystemWriter::recompress(selected->filesystem(),recompressed,new_id,encoding,{}).snapshot();
      reading.report();writing.report();return snapshot;
    }();
    require(still_raw() && still_head() && target->flushes==raw_fences && head->flushes==head_fences,
        "private recompression changed the retained source or selector");
    IndexedProfileSpace automatic_space{};
    profile_indexed_space("recompressed",*recompressed,candidate,paired_domains?&automatic_space:nullptr);
    const auto candidate_digest=profile_durable_digest(*recompressed);
    {
      const auto independently_opened=NativeFilesystemSnapshot::open_image(recompressed,candidate.image_storage());
      require(independently_opened.sequence()==source_sequence && independently_opened.identity()==new_id &&
          independently_opened.storage_info().objects==raw_info.objects &&
          independently_opened.storage_info().logical_bytes==raw_info.logical_bytes,
          "independent recompressed image inventory differs");
      const IndexedProfilePhase readback("recompression_private_readback",true,*recompressed);
      (void)verify(independently_opened,*recompressed);readback.report();
      profile_recompress_codecs("automatic_level3",*recompressed,independently_opened,false,
          paired_domains?&automatic_census:nullptr,paired_domains?&automatic_space:nullptr);
    }
    if(paired_domains) {
      require(raw_census.complete && automatic_census.complete,"recompression domain census incomplete");
      for(std::size_t lane=1;lane<raw_census.rows.size();++lane)
        require(raw_census.rows[lane].objects==automatic_census.rows[lane].objects &&
            raw_census.rows[lane].logical==automatic_census.rows[lane].logical,
            "recompression changed the domain inventory");
    }
    require(still_raw() && still_head() && profile_durable_digest(*recompressed)==candidate_digest,
        "independent recompressed readback changed an owned image");
    {
      const IndexedProfilePhase raw_resume("recompression_resume_source",true,*target);
      const IndexedProfilePhase head_resume("recompression_resume_head",true,*recompressed,head.get());
      auto owner=NativeVolumeHeadWriter::resume(head,volume,2,selected->filesystem());
      raw_resume.report();head_resume.report();
      require(still_raw() && still_head() && target->flushes==raw_fences+1 && head->flushes==head_fences+1 &&
          owner.info().selection==selected->info().selection && !owner.info().degraded,
          "healthy raw selector resume changed bytes or fence schedule");
      const auto candidate_fences=recompressed->flushes,candidate_writes=recompressed->write_bytes;
      const IndexedProfilePhase raw_selection("recompression_selection_source",true,*target);
      const IndexedProfilePhase new_selection("recompression_selection",true,*recompressed,head.get());
      const auto chosen=owner.publish_compacted(selected->filesystem(),candidate);
      new_selection.report();raw_selection.report();
      require(!chosen.degraded && chosen.selection.epoch==3 && chosen.selection.image_identity==new_id &&
          chosen.selection.namespace_sequence==source_sequence && still_raw() && target->flushes==raw_fences+1 &&
          recompressed->write_bytes==candidate_writes && recompressed->flushes==candidate_fences+1 &&
          head->write_bytes==head_writes+8192 && head->flushes==head_fences+3 &&
          profile_durable_digest(*recompressed)==candidate_digest,"recompression selector publication differs");
    }
    const auto final_head=profile_durable_digest(*head);
    require(final_head!=prior_head && head->extent()==8192 && still_raw(),"new recompression selector not durable");
    {
      const auto chosen=NativeVolumeHeadView::open(head,volume,[&](const auto& id){
        return id==new_id?std::shared_ptr<StoreByteIo>{recompressed}:nullptr;
      });
      require(!chosen.info().degraded && chosen.info().selection.epoch==3 &&
          chosen.info().selection.image_identity==new_id && chosen.filesystem().sequence()==source_sequence,
          "independent recompression selector differs");
      const IndexedProfilePhase readback("recompression_selected_readback",true,*recompressed,head.get());
      (void)verify(chosen.filesystem(),*recompressed);readback.report();
    }
    const auto retained_parts=verify(selected->filesystem(),*target);
    require(retained_parts==baseline && still_raw() && profile_durable_digest(*recompressed)==candidate_digest &&
        profile_durable_digest(*head)==final_head,"retained or selected recompression readback differs");
    const auto raw_extent=target->extent(),candidate_extent=recompressed->extent();
    const auto retained_source=std::weak_ptr<Ram>(target);
    std::cout<<"indexed_recompress_price raw_extent="<<raw_extent<<" recompressed_extent="<<candidate_extent
        <<" head_extent="<<head->extent()<<" selected_with_raw_extent="<<raw_extent+candidate_extent+head->extent()
        <<" raw_live_capacity="<<target->live.capacity()<<" selected_live_capacity="<<recompressed->live.capacity()
        <<" logical_files=100000 logical_bytes=1700000 smaller="<<(candidate_extent<raw_extent)<<std::endl;
    selected.reset();target.reset();
    require(retained_source.expired(),"recompression retained retired raw image");
    std::cout<<"indexed_recompress_complete source="<<source_digest<<" raw_compact="<<raw_digest
        <<" raw_head="<<prior_head<<" recompressed="<<candidate_digest<<" head="<<final_head
        <<" extent_after_retire="<<candidate_extent+head->extent()<<" exact=1 zstd_version=10600 native=NO"<<std::endl;
    if(paired_domains) {
      profile_domain_emit("raw",raw_census);
      profile_domain_emit("automatic_level3",automatic_census);
      std::cout<<"indexed_recompress_domain_complete controls_positive=10 controls_refused=8 rows=16"
          <<" objects="<<raw_info.objects<<" logical_object_bytes="<<raw_info.logical_bytes
          <<" raw_complete="<<raw_extent+head->extent()<<" automatic_complete="<<candidate_extent+head->extent()
          <<" retained_overlap="<<raw_extent+candidate_extent+head->extent()
          <<" head_extent="<<head->extent()<<" domain_inventory_equal=1 verified=1 extra_model_io=0 native=NO"<<std::endl;
    }
    return;
  }
  const std::shared_ptr<const Ram> medium=target;
  std::shared_ptr<StoreByteIo> readback_target=target;
  std::shared_ptr<PackedQueryReadOnlyRam> cache_owner;
  if(paired_cache) {
    cache_owner=std::make_shared<PackedQueryReadOnlyRam>(medium);
    readback_target=cache_owner;
    target.reset();
  }
  const auto resolve=[&](const auto& id){return id==target_id?readback_target:nullptr;};
  const auto counters=[&] {
    return std::array<std::uint64_t,8>{medium->read_bytes,medium->read_calls,medium->write_bytes,medium->flushes,
        head->read_bytes,head->read_calls,head->write_bytes,head->flushes};
  };
  const auto steady=[&] {
    return medium->extent()==36913152 && head->extent()==8192 &&
        profile_durable_digest(*medium)=="4e523f42dd853adb78767a893de2c468679fb172ae970803f99cfd499f1e329c" &&
        profile_durable_digest(*head)=="243761bd808680111381f605cec1f84529dc57713c1b7d4eceadc3d379b54961";
  };
  const auto unchanged_writes=[](const auto& before,const auto& after) {
    return before[2]==after[2] && before[3]==after[3] && before[6]==after[6] && before[7]==after[7];
  };
  std::optional<NativeVolumeSelection> baseline_selection;
  std::array<std::uint64_t,4> baseline_parts{};
  const auto baseline_begin=counters();
  auto baseline_attach=baseline_begin,baseline_end=baseline_begin;
  if(paired_paging || paired_cache)require(steady(),"matched compact target or selector differs before readback");
  {
    const auto selected=NativeVolumeHeadView::open(head,volume,resolve);
    require(selected.info().selection.epoch==2 && selected.filesystem().sequence()==source_sequence,
        "independent selector reopen changed the compacted namespace");
    if(paired_paging || paired_cache) {
      require(!selected.info().degraded && selected.info().selection.image_identity==target_id,
          "matched baseline selector differs");
      baseline_selection=selected.info().selection;
    }
    baseline_attach=counters();
    if(cache_owner)cache_owner->arm(PackedQueryReadOnlyRam::Mode::steady);
    baseline_parts=verify(selected.filesystem(),*medium);
  }
  baseline_end=counters();
  if(cache_owner)require(!cache_owner->revision_checks(),"original128 entered packed cache policy");
  if(paired_paging || paired_cache) {
    require(baseline_selection && baseline_parts==std::array<std::uint64_t,4>{1434067464,560846,1372143616,534985} &&
        unchanged_writes(baseline_begin,baseline_end) && steady(),"matched baseline compact readback differs");
  }
  if(paired_paging) {
    // The first view (including its cursors and query caches) is already retired.
    const auto sorted_begin=counters();
    auto sorted_attach=sorted_begin;
    std::array<std::uint64_t,4> sorted_parts{};
    {
      const auto selected=NativeVolumeHeadView::open(head,volume,resolve);
      require(!selected.info().degraded && selected.info().selection==*baseline_selection &&
          selected.filesystem().sequence()==source_sequence,"matched sorted selector differs");
      sorted_attach=counters();
      sorted_parts=verify(selected.filesystem(),*medium,true);
    }
    const auto sorted_end=counters();
    require(unchanged_writes(sorted_begin,sorted_end) && steady(),"matched sorted readback changed target or selector");
    const auto print=[&](std::string_view arm,const auto& parts,const auto& begin,const auto& attached,const auto& end) {
      std::cout<<"indexed_compaction_paging arm="<<arm<<" files=100000 logical_bytes=1700000"
          <<" inventory_read_bytes="<<parts[0]<<" inventory_read_calls="<<parts[1]
          <<" selected_read_bytes="<<parts[2]<<" selected_read_calls="<<parts[3]
          <<" target_attach_read_bytes="<<attached[0]-begin[0]<<" target_attach_read_calls="<<attached[1]-begin[1]
          <<" head_attach_read_bytes="<<attached[4]-begin[4]<<" head_attach_read_calls="<<attached[5]-begin[5]
          <<" target_readback_full_bytes="<<end[0]-attached[0]<<" target_readback_full_calls="<<end[1]-attached[1]
          <<" head_readback_full_bytes="<<end[4]-attached[4]<<" head_readback_full_calls="<<end[5]-attached[5]
          <<" target_write_bytes="<<end[2]-begin[2]<<" target_flushes="<<end[3]-begin[3]
          <<" head_write_bytes="<<end[6]-begin[6]<<" head_flushes="<<end[7]-begin[7]
          <<" exact=1"<<std::endl;
    };
    print("page128_original",baseline_parts,baseline_begin,baseline_attach,baseline_end);
    print("page1024_inode_sorted",sorted_parts,sorted_begin,sorted_attach,sorted_end);
  }
  if(paired_cache) {
    // Compare fresh views on one const, exactly revision-bound target. Keep
    // original request order in both 1024-row arms; never sort the new API.
    const auto run=[&](std::string_view label,bool wide,bool cached) {
      const auto begin=counters();
      auto attached=begin;
      std::array<std::uint64_t,4> parts{};
      {
        const auto selected=NativeVolumeHeadView::open(head,volume,resolve);
        require(baseline_selection && !selected.info().degraded && selected.info().selection==*baseline_selection &&
            selected.filesystem().sequence()==source_sequence,"matched packed cache selector differs");
        attached=counters();
        require(bool(cache_owner),"matched packed cache owner missing");
        cache_owner->arm(PackedQueryReadOnlyRam::Mode::steady);
        parts=verify(selected.filesystem(),*medium,false,wide,cached);
      }
      const auto end=counters();
      // 100 nonempty batches, one admission and one final check plus two
      // checks per requested file. An allocation fallback cannot satisfy this.
      require(cache_owner->revision_checks()==(cached?200200U:0U),"matched packed cache admission count differs");
      require(unchanged_writes(begin,end) && steady(),"matched packed cache readback changed target or selector");
      std::cout<<"indexed_compaction_cache arm="<<label<<" files=100000 logical_bytes=1700000"
          <<" inventory_read_bytes="<<parts[0]<<" inventory_read_calls="<<parts[1]
          <<" selected_read_bytes="<<parts[2]<<" selected_read_calls="<<parts[3]
          <<" target_attach_read_bytes="<<attached[0]-begin[0]<<" target_attach_read_calls="<<attached[1]-begin[1]
          <<" head_attach_read_bytes="<<attached[4]-begin[4]<<" head_attach_read_calls="<<attached[5]-begin[5]
          <<" target_readback_full_bytes="<<end[0]-attached[0]<<" target_readback_full_calls="<<end[1]-attached[1]
          <<" head_readback_full_bytes="<<end[4]-attached[4]<<" head_readback_full_calls="<<end[5]-attached[5]
          <<" revision_checks="<<cache_owner->revision_checks()
          <<" target_write_bytes="<<end[2]-begin[2]<<" target_flushes="<<end[3]-begin[3]
          <<" head_write_bytes="<<end[6]-begin[6]<<" head_flushes="<<end[7]-begin[7]
          <<" exact=1"<<std::endl;
    };
    std::cout<<"indexed_compaction_cache arm=page128_original files=100000 logical_bytes=1700000"
        <<" inventory_read_bytes="<<baseline_parts[0]<<" inventory_read_calls="<<baseline_parts[1]
        <<" selected_read_bytes="<<baseline_parts[2]<<" selected_read_calls="<<baseline_parts[3]
        <<" target_attach_read_bytes="<<baseline_attach[0]-baseline_begin[0]
        <<" target_attach_read_calls="<<baseline_attach[1]-baseline_begin[1]
        <<" head_attach_read_bytes="<<baseline_attach[4]-baseline_begin[4]
        <<" head_attach_read_calls="<<baseline_attach[5]-baseline_begin[5]
        <<" target_readback_full_bytes="<<baseline_end[0]-baseline_attach[0]
        <<" target_readback_full_calls="<<baseline_end[1]-baseline_attach[1]
        <<" head_readback_full_bytes="<<baseline_end[4]-baseline_attach[4]
        <<" head_readback_full_calls="<<baseline_end[5]-baseline_attach[5]<<" revision_checks=0"
        <<" target_write_bytes="<<baseline_end[2]-baseline_begin[2]<<" target_flushes="<<baseline_end[3]-baseline_begin[3]
        <<" head_write_bytes="<<baseline_end[6]-baseline_begin[6]<<" head_flushes="<<baseline_end[7]-baseline_begin[7]
        <<" exact=1"<<std::endl;
    run("page1024_original",true,false);
    run("page1024_original_cached_r0",true,true);
  }
  std::cout<<"indexed_compaction_occupancy stage=source_retired extent_bytes="
      <<medium->extent()+head->extent()<<" retained_source_bytes=0 released_source_bytes="<<source_bytes<<std::endl;
  std::cout<<"indexed_compaction_complete source="<<source_digest<<" target="<<profile_durable_digest(*medium)
      <<" head="<<profile_durable_digest(*head)<<" exact=1"<<std::endl;
}

void profile_indexed_reopen_order(unsigned files,bool permuted,unsigned passes,unsigned directories,
    IndexedReopenOptions options={}) {
  const unsigned batch=options.batched_ingest?128:32;
  constexpr unsigned multiplier=257;
  require(!permuted || options.permutation_seed || std::gcd(multiplier,files)==1,"indexed reopen order would repeat a name");
  const auto fences=options.journaled?Ram::FlushMode::undo_journal:
      options.batched_ingest?Ram::FlushMode::written_ranges:Ram::FlushMode::full_image;
  auto backing=std::make_shared<Ram>(fences);
  backing->failure_unit=options.failure_unit;
  const auto nested=directories>1;
  const bool paged=options.readback!=PackedReadback::point;
  const bool batched_reads=options.readback==PackedReadback::paged_batch;
  const auto packed=options.layout==NativeIndexedDataLayout::packed_small_file_inodes;
  const std::string_view layout_name=packed?"packed":options.layout==NativeIndexedDataLayout::inline_small_files?"standalone":"extents";
  backing->capacity=(std::max)(192ULL*1024*1024,files*(nested?20ULL:10ULL)*1024);
  if(options.reserved_extent) {
    require(options.reserved_extent<=backing->live.max_size(),"packed reopen model extent exceeds addressable size");
    backing->capacity=options.reserved_extent;
    const auto capacity=static_cast<std::size_t>(backing->capacity);
    backing->live.reserve(capacity);
    if(!options.journaled)backing->stable.reserve(capacity);
  }
  if(options.measure_phases)std::cout<<"indexed_profile_scale files="<<files<<" directories="<<directories
      <<" failure_unit_bytes="<<options.failure_unit<<" multiplier="<<(options.permutation_seed?0:multiplier)
      <<" batch_files="<<batch
      <<" readback="<<(batched_reads?"paged_batch":paged?"paged":"point")
      <<" name_order="<<(permuted?"permuted":"ordered")
      <<" model_fence="<<(options.journaled?"undo_journal":options.batched_ingest?"written_ranges":"full_image")
      <<" model_image_capacity_bytes="<<backing->capacity
      <<" layout="<<layout_name<<" permutation_seed="<<options.permutation_seed<<std::endl;
  const auto directory=[](unsigned i){return "Data/d"+std::to_string(1000+i);};
  std::vector<unsigned> permutation;
  if(permuted && options.permutation_seed) {
    permutation.resize(files);
    std::iota(permutation.begin(),permutation.end(),0U);
    std::mt19937 random(options.permutation_seed);
    // Keep the permutation identical across standard library implementations.
    for(auto count=files;count>1;--count)std::swap(permutation[count-1],permutation[random()%count]);
  }
  const auto name_index=[&](unsigned i) {
    if(!permutation.empty())return permutation[i];
    return permuted?(i*multiplier)%files:i;
  };
  const auto name_width=file(files-1).size();
  const auto path_for=[&](unsigned i) {
    const auto key=name_index(i);
    const auto parent=nested?directory(key/(files/directories)):"Data";
    auto leaf=file(key);
    if(leaf.size()<name_width)leaf.insert(1,name_width-leaf.size(),'0');
    return parent+"/"+leaf;
  };
  auto published=[&] {
    const IndexedProfilePhase population("population",options.measure_phases,*backing);
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(backing,identity(),{backing->capacity},raw,PagedStoreBankLayout::compact),
        options.layout);
    file_apply(writer,file_create("Data",true));
    for(unsigned first=0;nested && first<directories;first+=batch) {
      std::vector<NativeFileMutation> edits;
      edits.reserve(batch);
      for(unsigned i=first;i<(std::min)(first+batch,directories);++i)
        edits.push_back(file_create(directory(i),true));
      writer.apply(edits);
    }
    for(unsigned first=0;first<files;first+=batch) {
      std::vector<NativeFileMutation> edits;
      edits.reserve(2*batch);
      for(unsigned i=first;i<(std::min)(first+batch,files);++i) {
        const auto path=path_for(i);
        edits.push_back(file_create(path));
        edits.push_back(file_write(path,0,payload(i)));
      }
      writer.apply(edits);
    }
    auto snapshot=writer.snapshot();
    population.report();
    return snapshot;
  }();
  const auto verify=[&](const NativeFilesystemSnapshot& snapshot,const Ram& medium,bool sorted1024=false,
      bool wide1024=false,bool packed_cache=false) {
    const auto top=snapshot.stat("Data");
    require(top.directory && top.inode==2 && top.path=="Data","Packed reopen lost its fixture directory");
    const auto first_inode=3ULL+(nested?directories:0);
    if(paged) {
      const auto roots=snapshot.list_inode_page(1);
      require(!roots.next && roots.entries.size()==1 && roots.entries.front().directory &&
          roots.entries.front().inode==top.inode && roots.entries.front().path==top.path,
          "Packed reopen root inventory differs");
      if(nested) {
        const auto parents=snapshot.list_inode_page(top.inode);
        require(!parents.next && parents.entries.size()==directories,"Packed reopen directory count differs");
        for(unsigned i=0;i<directories;++i) {
          const auto& parent=parents.entries[i];
          require(parent.directory && parent.inode==3+i && parent.parent==top.inode &&
              parent.path==directory(i),"Packed reopen directory identity differs");
        }
      }
      std::vector<unsigned> ordinal(files);
      for(unsigned i=0;i<files;++i)ordinal[name_index(i)]=i;
      std::uint64_t inventory_bytes=0,inventory_calls=0,selected_bytes=0,selected_calls=0;
      const auto per_directory=files/directories;
      for(unsigned i=0;i<directories;++i) {
        const auto parent=nested?3ULL+i:top.inode;
        const auto end=(i+1)*per_directory;
        auto index=i*per_directory;
        NativeDirectoryCursor cursor;
        for(;;) {
          const auto before_inventory=medium.read_bytes,before_inventory_calls=medium.read_calls;
          const bool wide=sorted1024 || wide1024;
          auto page=wide?snapshot.list_inode_page(parent,cursor,1024):snapshot.list_inode_page(parent,cursor);
          if(wide)require(page.entries.size()<=1024,"matched sorted page exceeds its request cap");
          inventory_bytes+=medium.read_bytes-before_inventory;
          inventory_calls+=medium.read_calls-before_inventory_calls;
          require(!page.next || !page.entries.empty(),"Packed reopen cursor did not advance");
          const auto before_selected=medium.read_bytes,before_selected_calls=medium.read_calls;
          std::vector<Bytes> contents;
          if(batched_reads) {
            std::vector<NativeInodeReadRange> ranges;
            ranges.reserve(page.entries.size());
            if(sorted1024) {
              std::vector<std::size_t> order(page.entries.size());
              std::iota(order.begin(),order.end(),std::size_t{0});
              std::sort(order.begin(),order.end(),[&](auto a,auto b) {
                const auto left=page.entries[a].inode,right=page.entries[b].inode;
                return left==right?a<b:left<right;
              });
              for(const auto row:order)ranges.push_back({page.entries[row].inode,0,17});
              auto sorted=snapshot.read_inode_ranges(ranges);
              require(sorted.size()==order.size(),"matched sorted read count differs");
              contents.resize(order.size());
              for(std::size_t row=0;row<order.size();++row)contents[order[row]]=std::move(sorted[row]);
            }else{
              for(const auto& entry:page.entries)ranges.push_back({entry.inode,0,17});
              contents=packed_cache?snapshot.read_inode_ranges(ranges,NativeBatchReadPolicy::packed_query_cache_r0):
                  snapshot.read_inode_ranges(ranges);
            }
            require(contents.size()==ranges.size(),"Packed reopen returned a different number of reads");
          }
          for(std::size_t row=0;row<page.entries.size();++row) {
            const auto& entry=page.entries[row];
            require(index<end,"Packed reopen returned an unexpected file");
            const auto file_ordinal=ordinal[index++];
            require(!entry.directory && entry.parent==parent && entry.path==path_for(file_ordinal) &&
                entry.inode==first_inode+file_ordinal && entry.logical_bytes==17,
                "Packed reopen changed the paged file binding");
            const auto expected=payload(file_ordinal);
            require(batched_reads?contents[row]==expected:snapshot.read_inode(entry.inode,0,17)==expected,
                "Packed reopen changed the paged file bytes");
          }
          selected_bytes+=medium.read_bytes-before_selected;
          selected_calls+=medium.read_calls-before_selected_calls;
          if(!page.next)break;
          cursor=std::move(*page.next);
        }
        require(index==end,"Packed reopen omitted a file");
      }
      if(options.measure_phases)std::cout<<"indexed_profile_readback_parts inventory_read_bytes="<<inventory_bytes
          <<" inventory_read_calls="<<inventory_calls<<" selected_read_bytes="<<selected_bytes
          <<" selected_read_calls="<<selected_calls<<std::endl;
      return std::array<std::uint64_t,4>{inventory_bytes,inventory_calls,selected_bytes,selected_calls};
    }
    for(unsigned i=0;nested && i<directories;++i) {
      const auto path=directory(i);
      const auto entry=snapshot.stat(path);
      require(entry.directory && entry.inode==3+i && entry.path==path,"Packed reopen lost a fan-out directory");
    }
    for(unsigned i=0;i<files;++i) {
      const auto path=path_for(i);
      const auto entry=snapshot.stat(path);
      require(!entry.directory && entry.path==path && entry.inode==first_inode+i && entry.logical_bytes==17 &&
          snapshot.read(path,0,17)==payload(i),
          "Packed reopen changed the name binding or file bytes");
    }
    return std::array<std::uint64_t,4>{};
  };
  if(options.compact) {
    profile_indexed_compaction(std::move(backing),std::move(published),verify,
        options.compact_paging,options.compact_cache,options.compact_recompress,options.compact_domain_census);
    return;
  }
  const auto reopened_bytes=profile_indexed_reopen(backing,published,files,files*17ULL,
      std::string(layout_name)+(permuted?"_permuted":"_ordered"),
      [&](const auto& snapshot){verify(snapshot,*backing);},raw,passes,options.measure_phases,options.measure_roles);
  if(packed && !nested && permuted && !options.permutation_seed && files==packed_reopen_pressure_files)
    require(reopened_bytes<=90ULL*1024*1024,"Packed reopen reread too many pages under cache pressure");
}

void profile_named_inline(const std::filesystem::path& path,NamedInlineProfile mode=NamedInlineProfile::inline_control,
    std::uint32_t unit=4096) {
  const bool compare_packed=mode!=NamedInlineProfile::inline_control;
  const NamedCorpusFixture corpus(path);
  require(store_zstd_available() && corpus.files().size()<=512 && corpus.logical_bytes()<=4ULL*1024*1024,
      "named inline profile exceeds the admitted cohort or lacks Zstandard");
  constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,3,true};
  const auto count=corpus.files().size()+corpus.directories().size();
  const auto capacity=kStoreMaxPhysicalBytes+count*kNativeExtentBytes;
  const NativeImageStorage storage{NativeImageKind::indexed_paged,capacity};
  const auto security=native_security_fixture::descriptor();
  constexpr NativeBasicMetadata directory_info{11,22,33,44,0x10},file_info{11,22,33,44,0x20};
  const auto layouts=compare_packed?
      std::array{NativeIndexedDataLayout::inline_small_files,NativeIndexedDataLayout::packed_small_file_inodes}:
      std::array{NativeIndexedDataLayout::extents,NativeIndexedDataLayout::inline_small_files};
  const auto head_layout=compare_packed?NativeVolumeHeadLayout::compact:NativeVolumeHeadLayout::legacy;
  const auto image_layout=compare_packed?PagedStoreBankLayout::compact:PagedStoreBankLayout::shared;
  for(const auto layout:layouts) {
    const bool packed=layout==NativeIndexedDataLayout::packed_small_file_inodes;
    const bool migrate=mode==NamedInlineProfile::migrated && packed;
    const bool staged=mode==NamedInlineProfile::packed_reclaim;
    const bool wide_seed=staged && unit!=4096;
    auto head=empty(),backing=empty(),compacted=empty();
    compacted->failure_unit=unit;
    backing->capacity=compacted->capacity=capacity;
    constexpr auto kind=NativeDispositionPolicy::windows_global;
    std::uint64_t reclaim_source_reads=0,reclaim_target_reads=0;
    bool packed_active=false;
    const auto reclaim=[&](NativeFileSession& session) {
      const auto writes=backing->write_bytes,reads=backing->read_bytes;
      const auto rewrite=packed?PagedRewriteMode::pack_short_inodes:PagedRewriteMode::exact_checkpoint;
      require(session.begin_idle_compaction(compacted,identity_for(29),rewrite),"named reclaim could not begin");
      advance_to_compaction_ready(session);
      require(session.publish_idle_recompression().has_value() && backing->write_bytes==writes,
          "named reclaim did not select its copy without source writes");
      reclaim_source_reads=backing->read_bytes-reads;
      reclaim_target_reads=compacted->read_bytes;
    };
    const auto observe_layout=[&](const NativeFileSession& session) {
      const auto managed=session.managed_foreground();
      require(managed.has_value(),"named profile lost its managed layout");
      packed_active=managed->data_layout==NativeIndexedDataLayout::packed_small_file_inodes;
    };
    {
      auto session=NativeFileSession::create_indexed_volume(head,identity_for(89),backing,identity(),{capacity},
          encoding,kind,NativeVolumeRootMetadata{directory_info,security},NativeVolumePlacement::external,
          migrate || staged?NativeIndexedDataLayout::inline_small_files:layout,head_layout,image_layout);
      for(const auto& directory:corpus.directories())session.create_entry(directory,true,directory_info,security);
      for(const auto& file:corpus.files()) {
        session.create_entry(file.path,false,file_info,security);
        const auto handle=session.open(file.path,{true,true,false});
        session.write(handle,0,corpus.read(file));
        session.cleanup(handle,false);
        session.close(handle);
      }
      if(migrate) {
        const auto writes=backing->write_bytes;
        std::uint64_t after=0,charge=0;
        std::size_t packed_count=0,opportunities=0;
        for(;;) {
          const auto step=session.advance_packed_inode_migration(after,8*kStoreCommitUnit);
          charge+=step.write_bytes_upper_bound;
          packed_count+=step.packed_inodes;
          ++opportunities;
          if(step.complete)break;
          require(step.scanned_through>after && opportunities<=count,"packed inode migration cursor did not advance");
          after=step.scanned_through;
        }
        require(charge>=backing->write_bytes-writes,"packed inode migration exceeded the observed write budget");
        std::cout<<"named_inode_migration rows="<<packed_count<<" opportunities="<<opportunities
            <<" writes="<<backing->write_bytes-writes<<" write_bound="<<charge<<'\n';
      }
      require(session.stats().contexts==0,"named inline profile retained an open context");
      if(staged && !wide_seed)reclaim(session);
      observe_layout(session);
    }
    if(wide_seed) {
      // Stage a verified wide image before generating reclaimable history.
      // This avoids retaining hundreds of wide-unit ingest transactions.
      auto wide=empty(),wide_head=empty();
      wide->failure_unit=wide_head->failure_unit=unit;
      wide->capacity=capacity;
      const auto source_id=identity_for(88),volume=identity_for(89);
      {
        const auto source=NativeVolumeHeadView::open(head,volume,[&](const StoreIdentity& id) {
          return id==identity()?backing:std::shared_ptr<Ram>{};
        });
        (void)NativeFilesystemWriter::compact(source.filesystem(),wide,source_id,encoding);
        const auto seed=NativeFilesystemSnapshot::open_image(wide,source.filesystem().image_storage());
        (void)NativeVolumeHeadWriter::create(wide_head,volume,seed);
      }
      backing=std::move(wide);
      head=std::move(wide_head);
      auto session=NativeFileSession::resume_closed_indexed_volume(head,volume,1,[&](const StoreIdentity& id) {
        return id==source_id?backing:std::shared_ptr<Ram>{};
      },encoding,kind);
      const auto& name=corpus.files().front().path;
      const auto handle=session.open(name,{true,true,true});
      session.rename(handle,"flitzfs-reclaim-fixture-temporary");
      session.rename(handle,name);
      session.cleanup(handle,false);
      session.close(handle);
      reclaim(session);
      observe_layout(session);
    }
    if(!staged) {
      const auto source=NativeVolumeHeadView::open(head,identity_for(89),[&](const StoreIdentity& id) {
        return id==identity()?backing:std::shared_ptr<Ram>{};
      });
      (void)NativeFilesystemWriter::compact(source.filesystem(),compacted,identity_for(29),encoding);
    }
    const auto selected=NativeFilesystemSnapshot::open_image(compacted,storage);
    selected.verify_all();
    const auto begin=compacted->read_bytes;
    for(const auto& file:corpus.files()) {
      require(selected.read(file.path,0,static_cast<std::uint32_t>(file.bytes))==corpus.read(file),
          "named inline profile changed CPU bytes");
    }
    const auto name=migrate?"migrated":packed?(staged?"packed_reclaim":"packed"):
        layout==NativeIndexedDataLayout::inline_small_files?"inline":"extents";
    std::cout<<"named_inline_profile layout="<<name
        <<" failure_unit="<<unit<<" packed_active="<<packed_active
        <<" files="<<corpus.files().size()<<" directories="<<corpus.directories().size()
        <<" logical_bytes="<<corpus.logical_bytes()<<" compacted_bytes="<<compacted->extent()
        <<" selector_bytes="<<head->extent()<<" ingested_bytes="<<backing->extent()
        <<" physical_read_bytes="<<compacted->read_bytes-begin
        <<" ingest_write_bytes="<<backing->write_bytes+head->write_bytes
        <<" compaction_write_bytes="<<compacted->write_bytes
        <<" reclaim_source_read_bytes="<<reclaim_source_reads
        <<" reclaim_target_read_bytes="<<reclaim_target_reads
        <<" live_extents="<<selected.allocation_usage().live_extents<<" cpu_exact=1\n";
  }
}

// Distinct continuity reconstitution: retain the previously frozen fixture,
// not the unavailable earlier candidate body. All outcomes are newly checked.
void grouped_overwrite_retention_continuity() {
  using Error=NativeFsErrorCode;
  using Banks=PagedStoreBankLayout;
  constexpr PagedStoreLimits cap{16ULL*1024*1024};
  constexpr NativeImageStorage view{NativeImageKind::indexed_paged,cap.maximum_physical_bytes};
  constexpr std::size_t block=kNativeExtentBytes;
  constexpr std::uint64_t target=2,peer=3,member=kNativeIndexedDataObject|1,
      peer_member=kNativeIndexedDataObject|2,anchor=kNativeIndexedDataObject|3;
  constexpr NativeBasicMetadata metadata{11,22,33,44,0x20};
  const auto digest=[](std::span<const std::byte> bytes) {
    std::string hex;
    // Frozen fixture literals are SHA-256, not the native store's BLAKE3.
    const auto sha=clean_generation::sha256(clean_generation::View(
        reinterpret_cast<const clean_generation::Byte*>(bytes.data()),bytes.size()));
    for(const auto byte:sha) {
      constexpr std::string_view digits="0123456789abcdef";
      const auto n=static_cast<unsigned>(byte);
      hex.push_back(digits[n>>4]);hex.push_back(digits[n&15]);
    }
    return hex;
  };
  auto base=data(block,831);base.back()=std::byte{0x5a};
  auto one=base;one[1031]^=std::byte{1};
  const Bytes one_input{one[1031]},reverse{base[1031]};
  const Bytes restore(base.begin()+16384,base.begin()+20480);
  auto patch=restore;for(auto& byte:patch)byte^=std::byte{0xa5};
  auto four=base;std::ranges::copy(patch,four.begin()+16384);
  auto one_four=four;one_four[1031]=one[1031];
  require(digest(base)=="b3363ab5d908022418ece4ff8fd246953b3ced6bca834dcfce31a2178baf48d8" &&
      digest(one_input)=="3ad4e44a4306fb62b2df0ab7069c67b9a0f8c8eff9f1cba8e7f851199df720c9" &&
      digest(one)=="a6bd8a2124a123fc56cb2f0fe175690f8b1172132cf1c6baf624a594b3c86940" &&
      digest(patch)=="4bf5802ca82b890046cba497a7b137c03b5c5b69dc46c1a8a8e501b1c8d391fc" &&
      digest(four)=="784ed05b91f99d1d725f441f779d366105caebe0c8f6b7e5f5784be020fed968" &&
      digest(one_four)=="c23ce40eb1278c93763fbb6147ee22e52463bd0a18493c77bfffdd0aed16fad4" &&
      digest(reverse)=="f8d20e598df20877e4d826246fc31ffb4615cbc059aec9ec8e5b28951d844a3f" &&
      digest(restore)=="ca204712224ac48eac9595cef9b2b4f557aaab10f5134e618a8765234b1554d1","continuity exact initial content");
  constexpr std::array<std::array<std::string_view,2>,16> complement_pins{{
    {"d1b75bd9e5c17c6b9b7c628bcab4e802bc1ff7af8aad619b67e5e932c7e37586",
     "3a209bbfb4ebd64964f057baef2dfcc1339f2d19a664c0980ff7c7b3601b0bda"},
    {"f8cc3bbe7a1aebe3db27abe98ad9cdbb89942b7222597ce00b41cfe75de0b39f",
     "98b73df8c496adf3d6e4925620841b1fb157591f2ebd8e55a1b6999c3a47915b"},
    {"2bf09ef5ba3e9331224f974d60c77a5fa8cfbaa617371a5b53bb39e68353544d",
     "141f9a7e83a8edfe8eb3a66cf36ad4c17a4842c981d6c63b91408206b778e3d5"},
    {"5c8f23f489939d49ad39c110c87979bde9febf1eca8874b9e5c2f6a8431c0152",
     "fc536c8ed82e1f83766d8e01281aecac32e03a6808ee2b81cb2c96e4b34ac092"},
    {"342e957613e38d63e50f0c30398aa904e08fca6bcd42a029c4d31c71daac442c",
     "9c65fb04c24517b98f20890dfec15e1f2c124ef22c15f0424078ce2b8d212b71"},
    {"f2fe63618767cc4fb0ef3c42b6db0499f3318056690287d5936d0144f1622cfe",
     "41b7de485ac30df1b8acef5dc2dc8927a1131b2bd3e6a4e70b0db8aea852e23e"},
    {"f59b576299ecfa7166e31aa56585a4462c467f9a3da08d86d30e1de1d382aedd",
     "4185de761abbd8b27c4d15d5807ec01899defc231408d1c4e08cff2cbbc7ef96"},
    {"274d8713f123f53521bffa13937906e78b41de0f56d1e3685a6b1f305dcf2d8a",
     "a7c1d5bfbff9f2bde34c5e33809af2c5dd88302125b20dae32e85391d65f87df"},
    {"339e73564966c191df8a8c52490c94728cd903108573a57fadcad7dd9658daa3",
     "bfaaaec9a356b33890bcbb514e89990e4dabc00745ebc272907b15535eb15bc6"},
    {"f25fcd613bfc1879db4dc299bcb2d34336d9e39cd47025b9c83b1e4f2ff4b941",
     "97cfaac47dda29d29f7f26cc5aaa2eae68850cbc25910273fd52405ffc19c8a2"},
    {"b89acc759415d47200f494075cfdd990fee16f0bf50b8a5b32ab5e99c457f055",
     "24206fdc067c13d902ac571d385721e0da36ef5244a84de314f55e0216dd3823"},
    {"65523ef4eebd9829ab97ce43319b41293715fb176d52bdad0a98ce6abead4284",
     "2a39585f71b78aa7a1678a9ed049fbfa7ee0438b4b9f041cbdf090b5d051111a"},
    {"39c1a3d36b959e08f764ae9504f12f81b222d2d7940bec4736f0ceedbcb2326c",
     "bb49c1fd27e00d00ec368b3bde1e361f70238532c21217ee4467d1a976a01bb5"},
    {"8e4d4378f536ffcc1a744265e749a32c9035ba781a7131fac220ebf093b9e0f3",
     "abcf26118cba0e4dfb0f35a666a9a4e660b21d6daee8f3c0a7516aaee1439527"},
    {"160594f9b028b9e56319c9b758393562ed40e9c0413fb6f73a36ac5dc4b78d50",
     "a7172875bee6e2f2cca068090c15d1fbb431c331596a29f59bff215178dac45d"},
    {"2ebafb6f8149bc354794c244cf5f583aabf776a07774e11f0a050674759b9a4f",
     "9ebe86a1c8217548f84361ee5146ca94310077b929914e7fbd4c512018fa2bf7"}
  }};
  const auto clone=[&](const Bytes& bytes,std::uint32_t unit) {
    auto backing=image(bytes,unit);backing->capacity=cap.maximum_physical_bytes;return backing;
  };
  const auto resume=[&](const std::shared_ptr<Ram>& backing,StoreCompressionOptions mode=raw) {
    const auto before=PagedObjectStoreSnapshot::open(backing,cap).info();
    return NativeFilesystemWriter::resume(
        PagedObjectStoreWriter::resume(backing,identity(),before.generation,cap,mode));
  };
  const auto verify_file=[&](const NativeFilesystemSnapshot& snapshot,const Bytes& bytes,bool has_peer) {
    const auto info=snapshot.stat("target");
    require(info.inode==target && info.logical_bytes==bytes.size() && snapshot.basic_metadata(target)==metadata &&
        snapshot.read("target",0,kNativeMaxReadBytes)==bytes &&
        snapshot.read("target",bytes.size(),1).empty(),"continuity target/metadata/EOF");
    if(has_peer) {
      require(snapshot.stat("peer").inode==peer && snapshot.read("peer",0,kNativeMaxReadBytes)==base &&
          snapshot.read("peer",base.size(),1).empty(),"continuity unaffected peer/EOF");
    }else refuses(Error::not_found,[&]{(void)snapshot.stat("peer");});
  };
  const auto verify_representation=[&](const PagedObjectStoreSnapshot& store,bool grouped,
      bool has_peer,bool peer_grouped) {
    const NativeNameIndex names(store);
    const auto member_id=names.find(native_extent_key(target,0));
    require(member_id && *member_id==member,"continuity stable member identity");
    const auto frame=store.read(member,block+24);
    require(frame.size()>=24,"continuity extent frame");
    const auto tag=std::string_view(reinterpret_cast<const char*>(frame.data()),8);
    require(tag==(grouped?"FLTXPD01":"FLTXPE01"),"continuity retained/ordinary frame kind");
    if(grouped) {
      const auto ref=read_native_group_header(std::span(frame).subspan(24),NativeGroupMethod::aligned_patches);
      const auto object=store.stat(anchor);
      require(ref.base_id==anchor && ref.base_generation==9 && object && object->generation==9 &&
          object->logical_bytes==block+8 && names.find(native_group_reference_key(anchor,member))==member,
          "continuity old group anchor identity");
    }else require(!names.find(native_group_reference_key(anchor,member)),"continuity stale target reference");
    if(has_peer) {
      require(names.find(native_extent_key(peer,0))==peer_member &&
          bool(names.find(native_group_reference_key(anchor,peer_member)))==peer_grouped,
          "continuity peer reference identity");
    }else require(!names.find(native_group_reference_key(anchor,peer_member)),"continuity stale peer reference");
    require(bool(store.stat(anchor))==(grouped||peer_grouped),"continuity base liveness");
  };
  struct Seed {Bytes plain,grouped;};
  const auto seed=[&](std::uint32_t unit,Banks banks) {
    auto backing=clone({},unit);
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(backing,identity(),cap,raw,banks),NativeIndexedDataLayout::extents);
    const auto create=writer.apply(std::array{file_create("target"),file_write("target",0,base),
        file_create("peer"),file_write("peer",0,base)});
    require(create.created_inodes==std::vector<std::uint64_t>{target,peer},"continuity fixed inode seed");
    writer.set_basic_metadata(target,metadata);
    const auto old=writer.snapshot();old.verify_all();verify_file(old,base,true);
    require(old.sequence()==3 && old.storage_info().generation==8 &&
        old.workload_info().committed_input_bytes==2*block,"continuity prior checkpoint");
    const auto plain=backing->stable;
    const auto before=PagedObjectStoreSnapshot::open(backing,cap);
    require(before.read(1,136).at(8)==std::byte{2},"continuity prior format");
    const std::array<NativeExtentSelection,2> group{{{target,0},{peer,0}}};
    const auto formed=writer.compress_shared_base(group.front(),group);
    require(formed.applied && formed.members==2,"continuity existing group formation");
    const auto grouped=writer.snapshot();grouped.verify_all();verify_file(grouped,base,true);verify_file(old,base,true);
    const auto store=PagedObjectStoreSnapshot::open(backing,cap);
    require(grouped.sequence()==4 && store.info().generation==10 && store.info().objects==9 &&
        store.info().height==0 && store.read(1,136).at(8)==std::byte{3} &&
        grouped.shared_base_info().members==2 && grouped.shared_base_info().bases==1 &&
        grouped.workload_info().committed_input_bytes==2*block,"continuity calibrated group geometry");
    const auto before_member=store.stat(member);
    require(before_member && before_member->generation==9 && before_member->logical_bytes==152,
        "continuity initial member frame");
    verify_representation(store,true,true,true);
    return Seed{plain,backing->stable};
  };
  struct Price {std::uint64_t record,index,pad,total,writes;std::size_t calls;};
  constexpr std::array<std::array<Price,6>,2> prices{{
    {{{133300,8192,5964,147456,155648,43},{1582,8192,6610,16384,24576,11},
      {9772,8192,6612,24576,32768,13},{1564,8192,6628,16384,24576,11},
      {1004,8192,7188,16384,24576,11},{133152,8192,6112,147456,155648,43}}},
    {{{133300,8192,251724,393216,401408,73},{1582,8192,252370,262144,270336,71},
      {9772,8192,244180,262144,270336,69},{1564,8192,252388,262144,270336,71},
      {1004,8192,252948,262144,270336,71},{133152,8192,251872,393216,401408,73}}}
  }};
  struct Outcome {
    Bytes durable;
    std::optional<NativeIndexedAppend> append;
    Price price{};
    std::uint64_t read_bytes=0,read_calls=0,end=0,generation=0,sequence=0;
    std::size_t members=0,bases=0;
  };
  const auto physical=[&](const Bytes& previous,const Bytes& current,std::uint32_t unit,
      const NativeIndexedAppend& receipt) {
    const auto old_backing=clone(previous,unit),new_backing=clone(current,unit);
    const auto old=PagedObjectStoreSnapshot::open(old_backing,cap);
    const auto now=PagedObjectStoreSnapshot::open(new_backing,cap);
    std::map<std::uint64_t,bool> index_paths;
    PagedPhysicalInspection::visit(old,[&](const auto& record) {
      if(!record.object_id)index_paths.emplace(record.primary,
          previous.at(static_cast<std::size_t>(record.primary)+12)==std::byte{});
    });
    PagedPhysicalRecord old_anchor{},new_anchor{};
    PagedPhysicalInspection::visit(old,[&](const auto& record) {
      if(record.object_id==anchor)old_anchor=record;
    });
    std::uint64_t records=0,pages=0,names=0;
    std::uint32_t written=0;
    const auto floor=old.info().physical_end;
    const auto layout=PagedPhysicalInspection::visit(now,[&](const auto& record) {
      if(record.object_id==anchor)new_anchor=record;
      if(record.primary<floor) {
        require(record.peer<floor,"continuity old replica leaves prior checkpoint");
        if(!record.object_id)require(index_paths.erase(record.primary)==1,"continuity old index path");
        return;
      }
      require(record.peer>=floor && record.peer<now.info().physical_end,"continuity new replica placement");
      const auto bytes=2ULL*(std::uint64_t{record.header_bytes}+record.stored_bytes);
      if(record.object_id) {
        records+=bytes;
        if(record.object_id>=kNativeNameIndexObject && record.object_id-kNativeNameIndexObject<kNativeIndexedInodeLimit)
          names+=bytes;
      }else {pages+=bytes;++written;}
    });
    const auto& c=receipt.components;
    require(records==c.record_bytes && pages==c.index_page_bytes && names==receipt.name_index_record_bytes &&
        c.replaced_leaf_pages==static_cast<std::uint32_t>(std::ranges::count_if(index_paths,
          [](const auto& entry){return entry.second;})) &&
        c.replaced_index_pages==index_paths.size() && c.written_index_pages==written &&
        layout.end-floor==receipt.protected_bytes && records+pages+c.padding_bytes==receipt.protected_bytes,
        "continuity independently priced physical records/pages/names");
    if(old_anchor.object_id && new_anchor.object_id)
      require(old_anchor.primary==new_anchor.primary && old_anchor.peer==new_anchor.peer &&
          old_anchor.stored_bytes==new_anchor.stored_bytes && old_anchor.header_bytes==new_anchor.header_bytes,
          "continuity immutable old base placement");
  };
  const auto run=[&](const Bytes& prior,std::uint32_t unit,const Bytes& before,const Bytes& after,
      std::uint64_t offset,std::span<const std::byte> input,NativeInodeWriteOptions options,
      bool has_peer=true,StoreCompressionOptions mode=raw) {
    auto backing=clone(prior,unit);auto writer=resume(backing,mode);
    const auto held=writer.snapshot();verify_file(held,before,has_peer);
    const auto old=held.storage_info();
    const auto old_groups=held.shared_base_info();
    const auto calls=backing->calls,flushes=backing->flushes,writes=backing->write_bytes;
    const auto rb=backing->read_bytes,rc=backing->read_calls;
    const auto result=writer.write_inode(target,offset,input,options);
    const auto& tx=result.transaction;
    const auto read_bytes=backing->read_bytes-rb,read_calls=backing->read_calls-rc;
    const auto actual_calls=backing->calls-calls,actual_writes=backing->write_bytes-writes;
    const auto actual_flushes=backing->flushes-flushes;
    require(result.bytes==input.size() && result.offset==(options.append?before.size():offset) &&
        backing->durable_matches_live(),"continuity accepted exact input");
    const auto reopened=NativeFilesystemSnapshot::open_image(clone(backing->stable,unit),view);
    reopened.verify_all();verify_file(reopened,after,has_peer);verify_file(held,before,has_peer);
    const auto groups=reopened.shared_base_info();
    require(reopened.sequence()==held.sequence()+(!input.empty()) &&
        reopened.storage_info().generation==old.generation+2*(!input.empty()) &&
        reopened.workload_info().committed_input_bytes==held.workload_info().committed_input_bytes+input.size() &&
        tx.sequence==reopened.sequence() && tx.storage.generation==reopened.storage_info().generation,
        "continuity generation/workload/independent reopening");
    Outcome output{backing->stable,tx.indexed_append,{},read_bytes,read_calls,tx.storage.physical_end,
        tx.storage.generation,tx.sequence,groups.members,groups.bases};
    if(input.empty()) {
      require(!output.append && !actual_calls && !actual_writes && !actual_flushes &&
          output.durable==prior,"continuity zero-length exact refusal-free no-op");
      return output;
    }
    require(output.append && output.append->image==identity() && actual_flushes==3 &&
        output.append->retired_group_members==old_groups.members-groups.members &&
        output.append->retired_group_bases==old_groups.bases-groups.bases &&
        actual_writes==output.append->protected_bytes+8192 && output.end-old.physical_end==output.append->protected_bytes,
        "continuity paid append plus two roots and three fences");
    const auto& c=output.append->components;
    output.price={c.record_bytes,c.index_page_bytes,c.padding_bytes,output.append->protected_bytes,
        actual_writes,actual_calls};
    physical(prior,output.durable,unit,*output.append);
    return output;
  };
  const auto price_exact=[&](const Outcome& actual,const Price& expected,std::uint64_t name_bytes) {
    require(actual.append && actual.price.record==expected.record && actual.price.index==expected.index &&
        actual.price.pad==expected.pad && actual.price.total==expected.total &&
        actual.price.writes==expected.writes && actual.price.calls==expected.calls &&
        actual.append->name_index_record_bytes==name_bytes && actual.append->components.replaced_leaf_pages==1 &&
        actual.append->components.replaced_index_pages==1 && actual.append->components.written_index_pages==1,
        "continuity frozen complete paid price/call boundary");
  };
  const auto repr=[&](const Outcome& outcome,std::uint32_t unit,bool grouped,bool has_peer=true,bool peer_grouped=true) {
    const auto objects=PagedObjectStoreSnapshot::open(clone(outcome.durable,unit),cap);
    verify_representation(objects,grouped,has_peer,peer_grouped);
    require(outcome.members==std::size_t(grouped)+std::size_t(peer_grouped) &&
        outcome.bases==std::size_t(grouped||peer_grouped),"continuity exact group counts");
  };
  std::size_t complement_pairs=0,retained_pairs=0,fallback_complements=0,fallback_pairs=0,
      damage=0,capacity=0,trials=0,previous=0,committed=0;
  constexpr NativeInodeWriteOptions enabled{false,false,true};
  for(unsigned geometry=0;geometry<2;++geometry) {
    const auto unit=geometry?65536U:4096U;
    const auto initial=seed(unit,Banks::separate);
    const auto s1=run(initial.grouped,unit,base,one,1031,one_input,{});
    const auto c1=run(initial.grouped,unit,base,one,1031,one_input,enabled);
    const auto s4=run(initial.grouped,unit,base,four,16384,patch,{});
    const auto c4=run(initial.grouped,unit,base,four,16384,patch,enabled);
    for(const auto* stock:{&s1,&s4}){price_exact(*stock,prices[geometry][0],920);repr(*stock,unit,false);}
    price_exact(c1,prices[geometry][1],0);repr(c1,unit,true);
    price_exact(c4,prices[geometry][2],0);repr(c4,unit,true);
    for(const auto* outcome:{&s1,&s4,&c1,&c4}) {
      const auto store=PagedObjectStoreSnapshot::open(clone(outcome->durable,unit),cap);
      const auto member_info=store.stat(member),base_info=store.stat(anchor);
      require(member_info && member_info->generation==11 && base_info && base_info->generation==9,
          "continuity old store generation plus one for rewritten member");
    }
    std::cout<<"grouped_continuity_price unit="<<unit<<" stock="<<s4.price.total
        <<" retained_one="<<c1.price.total<<" retained_four="<<c4.price.total
        <<" stock_read_bytes="<<s4.read_bytes<<" retained_read_bytes="<<c4.read_bytes<<'\n';
    const auto s_no=run(initial.grouped,unit,base,base,1031,reverse,{});
    const auto c_no=run(initial.grouped,unit,base,base,1031,reverse,enabled);
    price_exact(s_no,prices[geometry][4],0);price_exact(c_no,prices[geometry][4],0);
    require(s_no.durable==c_no.durable,"continuity no-op exact stock");repr(c_no,unit,true);
    const auto s_back=run(s1.durable,unit,one,base,1031,reverse,{});
    const auto c_back=run(c1.durable,unit,one,base,1031,reverse,enabled);
    repr(s_back,unit,false);repr(c_back,unit,true);price_exact(c_back,prices[geometry][3],0);
    const auto zero=PagedObjectStoreSnapshot::open(clone(c_back.durable,unit),cap).stat(member);
    require(zero && zero->logical_bytes==152,"continuity zero patch existing representation");

    const auto sweep=[&](const Bytes& grouped,std::size_t steps,bool shared) {
      auto state=grouped,logical=base;
      bool retained=true;
      for(std::size_t step=0;step<steps;++step) {
        const auto begin=step*4096;
        Bytes change(base.begin()+static_cast<std::ptrdiff_t>(begin),
            base.begin()+static_cast<std::ptrdiff_t>(begin+4096));
        for(auto& byte:change)byte^=std::byte{0xff};
        auto expected=logical;std::ranges::copy(change,expected.begin()+static_cast<std::ptrdiff_t>(begin));
        require(digest(change)==complement_pins[step][0] && digest(expected)==complement_pins[step][1],
            "continuity full complement raw fixtures");
        const auto stock=run(state,unit,logical,expected,begin,change,{});
        const auto candidate=run(state,unit,logical,expected,begin,change,enabled);
        const bool kept=candidate.members==2;
        ++complement_pairs;
        if(kept) {
          require(retained && candidate.price.total<stock.price.total,"continuity strict complete price");
          repr(candidate,unit,true);++retained_pairs;
        }else {
          require(candidate.durable==stock.durable,"continuity paid fallback exact original");
          repr(candidate,unit,false);++fallback_complements;
        }
        if(shared) {
          require(stock.price.total==262144 && stock.price.writes==270336 && stock.price.record==133300 &&
              stock.price.index==8192 && stock.price.pad==120652,"continuity frozen shared-bank stock price");
          if(step<14)require(kept && candidate.price.total==131072 && candidate.price.writes==139264 &&
              candidate.price.record==9772+8192*step && candidate.price.index==8192,
              "continuity shared-bank strict lower price");
          else require(!kept && candidate.price.total==stock.price.total,"continuity shared-bank equal-price fallback");
        }
        retained=kept;state=candidate.durable;logical=std::move(expected);
      }
      require(!retained,"continuity divergence must retire old target reference");
      if(!shared)require(!encode_native_group_member(logical,base,anchor,9),
          "continuity full complement has no existing aligned offer");
    };
    sweep(initial.grouped,16,false);
    if(unit==65536)sweep(seed(unit,Banks::shared).grouped,15,true);

    auto only=clone(initial.grouped,unit);
    {
      auto writer=resume(only);const auto held=writer.snapshot();
      file_apply(writer,file_remove("peer"));
      verify_file(held,base,true);
      require(writer.snapshot().shared_base_info().members==1 &&
          writer.snapshot().shared_base_info().bases==1,"continuity sole reference");
    }
    const auto last_stock=run(only->stable,unit,base,four,16384,patch,{},false);
    const auto last_selected=run(only->stable,unit,base,four,16384,patch,enabled,false);
    price_exact(last_stock,prices[geometry][5],772);price_exact(last_selected,prices[geometry][2],0);
    repr(last_stock,unit,false,false,false);repr(last_selected,unit,true,false,false);
    for(const auto* result:{&last_stock,&last_selected}) {
      auto finished=clone(result->durable,unit);auto writer=resume(finished);
      const auto held=writer.snapshot();file_apply(writer,file_remove("target"));
      auto reopened=NativeFilesystemSnapshot::open_image(clone(finished->stable,unit),view);
      reopened.verify_all();verify_file(held,four,false);
      require(reopened.list().empty() && !reopened.shared_base_info().members &&
          !reopened.shared_base_info().bases && !reopened.allocation_usage().live_extents,
          "continuity final reference retirement");
    }
    auto deep=clone(initial.grouped,unit);
    {
      auto writer=resume(deep);std::vector<NativeFileMutation> changes;
      for(unsigned i=0;i<72;++i)changes.push_back(file_create(file(i)));
      writer.apply(changes);
      writer.snapshot().verify_all();
      require(PagedObjectStoreSnapshot::open(deep,cap).info().height>0,"continuity deep index");
    }
    const auto deep_stock=run(deep->stable,unit,base,four,16384,patch,{});
    const auto deep_selected=run(deep->stable,unit,base,four,16384,patch,enabled);
    require(deep_selected.price.total<deep_stock.price.total,"continuity deep complete paid saving");
    repr(deep_stock,unit,false);repr(deep_selected,unit,true);
    for(const auto* result:{&deep_stock,&deep_selected}) {
      const auto reopened=NativeFilesystemSnapshot::open_image(clone(result->durable,unit),view);
      require(reopened.list().size()==74,"continuity 72 untouched neighbor names");
      for(unsigned i=0;i<72;++i)require(reopened.stat(file(i)).logical_bytes==0 &&
          reopened.read(file(i),0,1).empty(),"continuity untouched neighbor bytes");
    }
    struct Closed {const Bytes* state;std::uint64_t offset;Bytes input,after;NativeInodeWriteOptions options;
      StoreCompressionOptions mode;};
    auto append=base;append.push_back(base.front());
    Bytes over(base.begin()+16384,base.begin()+20481);for(auto& byte:over)byte^=std::byte{0xa5};
    auto over_result=base;std::ranges::copy(over,over_result.begin()+16384);
    const Bytes cross{std::byte{0x13},std::byte{0x22},std::byte{0x46},std::byte{0x70}};
    auto cross_result=base;cross_result.resize(block+2);std::ranges::copy(cross,cross_result.begin()+block-2);
    const std::array<Closed,7> closed{{
      {&initial.plain,16384,patch,four,{},raw},
      {&initial.grouped,16384,patch,four,{},StoreCompressionOptions{}},
      {&initial.grouped,0,Bytes{base.front()},append,{true,false,false},raw},
      {&initial.grouped,16384,patch,four,{false,true,false},raw},
      {&initial.grouped,16384,over,over_result,{},raw},
      {&initial.grouped,block-2,cross,cross_result,{},raw},
      {&initial.grouped,1031,{},base,{},raw}
    }};
    for(const auto& row:closed) {
      const auto stock=run(*row.state,unit,base,row.after,row.offset,row.input,row.options,true,row.mode);
      auto option=row.options;option.experimental_retain_grouped_overwrite=true;
      const auto selected=run(*row.state,unit,base,row.after,row.offset,row.input,option,true,row.mode);
      require(stock.durable==selected.durable && stock.price.total==selected.price.total &&
          stock.members==selected.members && stock.bases==selected.bases,"continuity unsupported route exact parity");
      ++fallback_pairs;
    }

    for(unsigned arm=0;arm<3;++arm) {
      auto backing=clone(initial.grouped,unit);auto writer=resume(backing);
      backing->capacity=c4.end-(arm==0?1:0);
      const auto old=writer.snapshot();
      const auto calls=backing->calls,flushes=backing->flushes,writes=backing->write_bytes;
      if(arm==1) {
        const auto result=writer.write_inode(target,16384,patch,enabled);
        require(result.transaction.storage.physical_end==c4.end && backing->stable==c4.durable &&
            backing->calls-calls==c4.price.calls && backing->flushes-flushes==3 &&
            backing->write_bytes-writes==c4.price.writes,"continuity exact capacity boundary");
      }else {
        refuses(Error::limit,[&]{writer.write_inode(target,16384,patch,arm==0?enabled:NativeInodeWriteOptions{});});
        require(backing->stable==initial.grouped && backing->live==initial.grouped &&
            backing->calls==calls && backing->flushes==flushes && backing->write_bytes==writes &&
            writer.snapshot().sequence()==old.sequence(),"continuity capacity before writes");
      }
      verify_file(old,base,true);++capacity;
    }
    for(const auto object:{member,anchor})for(unsigned side=0;side<3;++side) {
      auto backing=clone(initial.grouped,unit);auto writer=resume(backing);
      PagedPhysicalRecord position{};
      PagedPhysicalInspection::visit(PagedObjectStoreSnapshot::open(backing,cap),[&](const auto& record){
        if(record.object_id==object)position=record;
      });
      require(position.object_id==object && position.primary && position.peer,"continuity damage physical role");
      if(side!=1)backing->live.at(static_cast<std::size_t>(position.primary))^=std::byte{1};
      if(side!=0)backing->live.at(static_cast<std::size_t>(position.peer))^=std::byte{1};
      backing->stable=backing->live;const auto damaged=backing->stable;
      const auto calls=backing->calls,flushes=backing->flushes,writes=backing->write_bytes;
      refuses(side==2?Error::storage_failure:Error::replica_repair_pending,
          [&]{writer.write_inode(target,16384,patch,enabled);});
      require(backing->stable==damaged && backing->live==damaged &&
          backing->calls==calls && backing->flushes==flushes && backing->write_bytes==writes,
          "continuity replica damage retains without write/fallback");
      ++damage;
    }

    for(bool selected:{false,true}) {
      const auto& outcome=selected?c4:s4;
      const auto calls=prices[geometry][selected?2:0].calls;
      require(outcome.price.calls==calls,"continuity exact fault boundary before trial");
      for(unsigned fault=0;fault<3;++fault)for(std::size_t cut=0;cut<calls;++cut) {
        auto backing=clone(initial.grouped,unit);
        {
          auto writer=resume(backing);
          const auto held=writer.snapshot();
          backing->failure=fault;backing->fail_at=backing->calls+cut;
          const auto option=selected?enabled:NativeInodeWriteOptions{};
          refuses(Error::storage_failure,[&]{writer.write_inode(target,16384,patch,option);});
          require(writer.poisoned(),"continuity failed publication poisons owner");
          const auto stopped=backing->calls,writes=backing->write_bytes,flushes=backing->flushes;
          refuses(Error::storage_failure,[&]{writer.write_inode(target,16384,patch,option);});
          require(backing->calls==stopped && backing->write_bytes==writes && backing->flushes==flushes,
              "continuity poisoned owner no successor");
          verify_file(held,base,true);
        }
        const auto recovered=clone(backing->stable,unit);
        const auto reopened=NativeFilesystemSnapshot::open_image(recovered,view);
        const auto store=PagedObjectStoreSnapshot::open(recovered,cap);
        reopened.verify_all();
        if(reopened.sequence()==4) {
          verify_file(reopened,base,true);verify_representation(store,true,true,true);
          require(reopened.workload_info().committed_input_bytes==2*block,"continuity prior workload");
          ++previous;
        }else {
          require(reopened.sequence()==5,"continuity no intermediate namespace");
          verify_file(reopened,four,true);verify_representation(store,selected,true,true);
          require(reopened.workload_info().committed_input_bytes==2*block+patch.size(),"continuity complete workload");
          ++committed;
        }
        ++trials;
      }
    }
  }
  require(complement_pairs==47 && retained_pairs+fallback_complements==47 && fallback_pairs==14 &&
      damage==12 && capacity==6 && trials==594 && previous==562 && committed==32,
      "continuity frozen denominator/result counts");
  std::cout<<"GROUPED_OVERWRITE_RETAIN_CONTINUITY_R1 state=PASS complement_pairs="<<complement_pairs
      <<" retained="<<retained_pairs<<" complement_fallback="<<fallback_complements
      <<" fallback_pairs="<<fallback_pairs<<" damage="<<damage<<" capacity="<<capacity
      <<" crash_trials="<<trials<<" previous="<<previous<<" committed="<<committed
      <<" default_changed=0 wire_changed=0 physical_mount=0\n";
}

}

int main(int argc,char** argv) {
  try {
    if(argc==2 && std::string_view(argv[1])=="--grouped-overwrite-retain-r0") {
      grouped_overwrite_retention_continuity();return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--strict-fixture-geometry") {
      strict_read_size_geometry();
      std::cout<<"PASS: indexed strict fixture geometry read_sizes=4 refused=3\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--inline-small-files"){
      indexed_session_lifetimes(NativeIndexedDataLayout::inline_small_files);
      indexed_inline_transitions();
      indexed_append_components();
      indexed_append_forecast_transfer();
      std::cout<<"PASS: inline indexed lifecycle, fenced transitions and byte-exact CPU readback\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--packed-small-file-inodes"){
      constexpr auto layout=NativeIndexedDataLayout::packed_small_file_inodes;
      indexed_session_lifetimes(layout);
      indexed_inline_transitions(layout);
      indexed_inode_page_inventory();
      indexed_packed_audit_keeps_replica_checks();
      indexed_packed_inode_migration();
      indexed_managed_packed_reclaim(48);
      indexed_managed_packed_reclaim(1);
      indexed_managed_staged_faults(true);
      std::cout<<"PASS: packed indexed inode lifecycle, fenced transitions and byte-exact CPU readback\n";
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--profile-named-inline"){
      profile_named_inline(argv[2]);
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--profile-named-packed-inodes"){
      profile_named_inline(argv[2],NamedInlineProfile::fresh_packed);
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--profile-packed-inode-migration"){
      profile_named_inline(argv[2],NamedInlineProfile::migrated);
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--profile-packed-inode-reclaim"){
      profile_named_inline(argv[2],NamedInlineProfile::packed_reclaim);
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--profile-packed-inode-reclaim-64k"){
      profile_named_inline(argv[2],NamedInlineProfile::packed_reclaim,65536);
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--reconciled-rebuild"){
      indexed_reconciled_rebuild();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--scale-audit"){
      populated_native_snapshot(16384);
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--profile-reopen-count") {
      const std::string_view value(argv[2]);
      unsigned files=0;
      const auto result=std::from_chars(value.data(),value.data()+value.size(),files);
      require(result.ec==std::errc{} && result.ptr==value.data()+value.size() && files && files<=16384,
          "invalid bounded reopen profile size");
      populated_native_snapshot(files,true);
      return 0;
    }
    if(argc>=2 && (std::string_view(argv[1])=="--profile-indexed-reopen" ||
        std::string_view(argv[1])=="--profile-indexed-compaction" ||
        std::string_view(argv[1])=="--profile-indexed-attach-traffic")) {
      require(argc==6 || argc==7,"indexed reopen profile requires layout, files, failure unit, directories and optional seed");
      const std::string_view layout(argv[2]),unit(argv[4]);
      require(layout=="packed" || layout=="standalone" || layout=="extents","invalid indexed reopen layout");
      require(unit=="4096" || unit=="65536","invalid indexed reopen failure unit");
      const auto files=profile_count(argv[3],packed_reopen_million_files,"invalid indexed reopen file count");
      const auto directories=profile_count(argv[5],64,"invalid indexed reopen directory count");
      require(files%directories==0,"indexed reopen directory count must divide its file count");
      IndexedReopenOptions options{unit=="4096"?4096U:65536U,true,PackedReadback::paged_batch,false,true};
      if(layout=="standalone")options.layout=NativeIndexedDataLayout::inline_small_files;
      if(layout=="extents")options.layout=NativeIndexedDataLayout::extents;
      if(argc==7)options.permutation_seed=profile_count(argv[6],(std::numeric_limits<unsigned>::max)(),"invalid indexed reopen seed");
      options.compact=std::string_view(argv[1])=="--profile-indexed-compaction";
      options.measure_roles=std::string_view(argv[1])=="--profile-indexed-attach-traffic";
      profile_indexed_reopen_order(files,options.permutation_seed!=0,3,directories,options);
      return 0;
    }
    if(argc>=4 && argc<=8 && std::string_view(argv[1])=="--profile-packed-reopen-order") {
      const auto files=profile_count(argv[2],packed_reopen_pressure_files,"invalid packed reopen profile size");
      const std::string_view order(argv[3]);
      require(!(files&(files-1)) && (order=="ordered" || order=="permuted"),
          "invalid packed reopen profile size or order");
      const auto passes=argc>=5?profile_count(argv[4],9,"invalid packed reopen profile pass count"):1;
      const auto directories=argc>=6?profile_count(argv[5],64,"invalid packed reopen directory count"):1;
      require(files%directories==0,"packed reopen directory count must divide its file count");
      IndexedReopenOptions options;
      if(argc>=7) {
        options.measure_phases=true;
        options.readback=packed_readback(argv[6]);
      }
      if(argc==8) {
        require(std::string_view(argv[7])=="journaled","invalid packed reopen fence model");
        options.journaled=true;
      }
      profile_indexed_reopen_order(files,order=="permuted",passes,directories,options);
      return 0;
    }
    if(argc>=2 && std::string_view(argv[1])=="--packed-query-cache-r0") {
      require(argc==2,"invalid packed cache directed profile");
      indexed_packed_query_cache_r0();return 0;
    }
    const bool compact_domain_census=argc>=2 &&
        std::string_view(argv[1])=="--profile-packed-reopen-scale-compact-recompress-domain-census-r0";
    const bool compact_recompress=compact_domain_census || (argc>=2 &&
        std::string_view(argv[1])=="--profile-packed-reopen-scale-compact-recompress");
    const bool compact_cache=argc>=2 &&
        std::string_view(argv[1])=="--profile-packed-reopen-scale-compact-cache-r0";
    const bool compact_paging=argc>=2 &&
        std::string_view(argv[1])=="--profile-packed-reopen-scale-compact-paging";
    const bool compact_scale=compact_recompress || compact_cache || compact_paging || (argc>=2 &&
        std::string_view(argv[1])=="--profile-packed-reopen-scale-compact");
    if(compact_scale)require(argc==8 && std::string_view(argv[2])=="100000" &&
        std::string_view(argv[3])=="4096" && std::string_view(argv[4])=="paged_batch" &&
        std::string_view(argv[5])=="batched" && std::string_view(argv[6])=="permuted" &&
        std::string_view(argv[7])=="journaled","invalid matched scale compaction profile");
    if(compact_recompress)require(store_zstd_available() && store_zstd_version()==10600,
        "exact Zstd160 private evaluation required");
    if(compact_domain_census)profile_recompress_domain_controls();
    if(compact_scale || (argc>=4 && argc<=8 &&
        std::string_view(argv[1])=="--profile-packed-reopen-scale")) {
      const std::string_view files(argv[2]),unit(argv[3]);
      const bool million=files=="1000000";
      require((files=="100000" || million) && (unit=="4096" || unit=="65536"),
          "packed reopen scale requires 100000 or 1000000 files and a 4096 or 65536 byte failure unit");
      IndexedReopenOptions options{unit=="4096"?4096U:65536U,true};
      if(argc>=5)options.readback=packed_readback(argv[4]);
      if(argc>=6) {
        require(std::string_view(argv[5])=="batched","packed reopen ingest mode must be batched");
        options.batched_ingest=true;
      }
      const auto order=argc>=7?std::string_view(argv[6]):std::string_view{"permuted"};
      require(order=="ordered" || order=="permuted","invalid packed reopen name order");
      const bool ordered=order=="ordered";
      if(argc==8) {
        require(std::string_view(argv[7])=="journaled","invalid packed reopen fence model");
        options.journaled=true;
      }
      if(million) {
        require(options.batched_ingest && options.readback!=PackedReadback::point,
            "million-name profile requires paged or paged_batch readback with batched ingest");
        require(ordered || options.journaled,"million-name permuted profile requires the journaled model");
        options.reserved_extent=(ordered?4ULL:9ULL)*1024*1024*1024;
      }
      options.compact=compact_scale;
      options.compact_paging=compact_paging;
      options.compact_cache=compact_cache;
      options.compact_recompress=compact_recompress;
      options.compact_domain_census=compact_domain_census;
      profile_indexed_reopen_order(million?packed_reopen_million_files:packed_reopen_scale_files,!ordered,1,50,options);
      return 0;
    }
    if(argc==3 && (std::string_view(argv[1])=="--profile-cpython-reopen" ||
        std::string_view(argv[1])=="--profile-cpython-compressed-reopen")) {
      profile_cpython_reopen(argv[2],std::string_view(argv[1])=="--profile-cpython-compressed-reopen");
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--reopen-replicas"){
      indexed_reopen_checks_batched_replicas();
      indexed_audit_rereads_cached_metadata();
      indexed_overwrite_checks_existing_extent();
      ram_range_fences_match_full_copy();
      std::cout<<"PASS: replica checks during reopen and overwrite, extent growth, and CPU readback\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--ownership-shadow") {
      indexed_ownership_shadow();
      indexed_ownership_recovery();
      return 0;
    }
    if(argc==3 && std::string_view(argv[1])=="--group-write-reversion") {
      const auto arm=std::string_view(argv[2]);
      require(arm=="stock" || arm=="candidate","unknown write reversion arm");
      indexed_group_write_reversion(arm=="candidate");
      return std::cout.flush()?0:1;
    }
    if(argc==2 && std::string_view(argv[1])=="--path-list-query") {
      for(auto unit:{4096U,65536U})indexed_path_list_query(unit);
      return 0;
    }
    if(argc==2 && (std::string_view(argv[1])=="--full-listing-matrix" ||
        std::string_view(argv[1])=="--directory-query-scope-matrix")) {
      const bool query_scope=std::string_view(argv[1])=="--directory-query-scope-matrix";
      for(auto unit:{4096U,65536U}) {
        for(auto layout:{NativeIndexedDataLayout::extents,NativeIndexedDataLayout::packed_small_file_inodes})
          indexed_full_listing_matrix(unit,layout,true,query_scope);
        indexed_full_listing_matrix(unit,NativeIndexedDataLayout::packed_small_file_inodes,false,query_scope);
        if(!query_scope)indexed_path_list_query(unit);
      }
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--full-directory-listing") {
      indexed_full_directory_listing();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--batch-base-reuse") {
      for(auto unit:{4096U,65536U})indexed_batch_base_reuse(unit);
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--partial-members") {
      for(auto unit:{4096U,65536U})indexed_partial_member_reuse(unit);
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--query-pages") {
      for(auto unit:{4096U,65536U})indexed_query_page_lifetime(unit);
      return 0;
    }
    require(argc==1,"unknown indexed volume test option");
    populated_native_snapshot();indexed_unreachable_name_page();migration(false);migration(true);growing_native_writer();indexed_capacity_and_metadata();indexed_stable_inode_io();indexed_session_lifetimes();indexed_detach_recovery();
    indexed_large_retirement();indexed_head_independent_sequence();indexed_staged_rebuild();indexed_reconciled_rebuild();
    indexed_managed_handoff();indexed_managed_staged_compaction();indexed_managed_staged_faults();
    indexed_transaction_recovery();indexed_staged_name_bindings();indexed_staged_directory_bindings();
    for(auto unit:{4096U,65536U})indexed_query_page_lifetime(unit);
    indexed_extent_advice();indexed_extent_read_route();
    indexed_full_directory_listing();indexed_directory_moves();indexed_directory_backfill();indexed_windows_names(); }
  catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
