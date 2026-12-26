#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/indexed_coherence.hpp"
#include "dense_volume_backing.hpp"
#include "store_file.hpp"
#include "ordinary_inspection_internal.hpp"
#include "native_volume_file_reclaimer.hpp"
#include "native_creation_validation.hpp"
#include "native_volume_file_geometry.hpp"
#include "paged_physical_inspection.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <iterator>
#include <limits>
#include <map>
#include <mutex>
#include <utility>

namespace flitzfs {
namespace {
constexpr auto image_offset=detail::kVolumeFileImageOffset;
constexpr auto maximum_file_bytes=detail::kVolumeFileMaximumBytes;
constexpr std::uint64_t retirement_quantum=4*1024*1024;
constexpr auto dense_seal_controls=NativeHybridControls::compact;
using Error=NativeFsErrorCode;
using detail::PairedFileGeometry;
[[noreturn]] void fail(Error code,const char* message){throw NativeFsError(code,message);}
void check_image_capacity(std::uint64_t bytes,Error code) {
  if(!detail::valid_volume_file_image_capacity(bytes))
    fail(code,"invalid indexed volume-file capacity");
}
PairedFileGeometry paired_file_geometry(std::uint64_t bytes,bool catalog,Error code) {
  const auto plan=detail::plan_paired_file_geometry(bytes,catalog);
  if(!plan)fail(code,"invalid paired image range capacity");
  return *plan;
}
std::uint64_t image_start(const NativeVolumeSelection& selected) noexcept {
  return detail::paired_image_start(selected.storage.maximum_physical_bytes,selected.epoch);
}
using DenseWindowCoverage=std::map<std::uint64_t,std::uint64_t>;
constexpr auto dense_selector_work=detail::kVolumeFileSelectorBytes/kStoreCommitUnit;
void protect_dense_windows(DenseWindowCoverage& windows,std::uint64_t offset,std::uint64_t bytes) {
  constexpr auto unit=kStoreCommitUnit;
  const auto begin=offset/unit,end=(offset+bytes-1)/unit+1;
  auto next=windows.upper_bound(begin);
  auto merged=windows.end();
  if(next!=windows.begin()) {
    const auto previous=std::prev(next);
    if(previous->second>=begin)merged=previous;
  }
  if(merged==windows.end())merged=windows.emplace_hint(next,begin,end);
  merged->second=(std::max)(merged->second,end);
  while(next!=windows.end() && next->first<=merged->second) {
    merged->second=(std::max)(merged->second,next->second);
    next=windows.erase(next);
  }
}
struct DenseInteriorWorkspaceLimit {};
}

struct NativeDenseInteriorScan::Impl {
  NativeDenseInteriorSource source;
  NativeVolumeSelection selection;
  std::weak_ptr<StoreByteIo> image;
  detail::PagedPhysicalInspection::MetadataCursor metadata;
  std::optional<detail::PagedPhysicalLayout> layout;
  DenseWindowCoverage protected_windows;
  std::vector<detail::DenseLogicalRange> candidates;
  std::optional<detail::DenseInteriorReclaimCursor> allocator;
  std::uint64_t protected_end=0;
  std::size_t allocation_ranges=0;
  bool protected_boundaries=false;
  const std::uint64_t maximum_retired_units;

  Impl(NativeDenseInteriorSource from,const NativeVolumeSelection& selected,const std::shared_ptr<StoreByteIo>& backing,
      std::uint64_t retired_units)
      :source(from),selection(selected),image(backing),maximum_retired_units(retired_units) {}
  std::size_t intervals() const noexcept {
    const auto additional=allocator?allocator->additional_retirement_ranges():0;
    return protected_windows.size()+candidates.size()+allocation_ranges+additional;
  }
};
NativeDenseInteriorScan::NativeDenseInteriorScan() noexcept=default;
NativeDenseInteriorScan::~NativeDenseInteriorScan()=default;
NativeDenseInteriorScan::NativeDenseInteriorScan(NativeDenseInteriorScan&&) noexcept=default;
NativeDenseInteriorScan& NativeDenseInteriorScan::operator=(NativeDenseInteriorScan&&) noexcept=default;

std::optional<PagedStoreLimits> NativeVolumeFile::paired_image_limits(std::uint64_t backing_bytes,bool packed) {
  backing_bytes=(std::min)(backing_bytes,maximum_file_bytes);
  const auto usable=packed?detail::DenseVolumeBacking::payload_capacity(backing_bytes):backing_bytes;
  constexpr auto minimum=detail::kVolumeFileMinimumPairedImageBytes/kStoreCommitUnit;
  if(usable<image_offset+2*minimum*kStoreCommitUnit)return std::nullopt;
  auto low=minimum,high=(usable-image_offset)/(2*kStoreCommitUnit);
  // Catalog slots are derived from the image capacity. Use the same layout
  // as creation and reopen so reserve rounding cannot overstate capacity.
  while(low<high) {
    const auto middle=low+(high-low+1)/2;
    if(paired_file_geometry(middle*kStoreCommitUnit,true,Error::invalid_operation).file_end<=usable)
      low=middle;
    else
      high=middle-1;
  }
  return PagedStoreLimits{low*kStoreCommitUnit};
}

struct NativeVolumeFile::Owner {
  const std::shared_ptr<StoreByteIo> physical;
  std::shared_ptr<StoreByteIo> backing;
  const bool writable;
  NativeVolumeRangeIo* ranges=nullptr;
  detail::DenseVolumeBacking* dense_file=nullptr;
  bool leased=false;

  explicit Owner(std::shared_ptr<StoreByteIo> file,bool write):physical(std::move(file)),
      backing(physical),writable(write) {
    if(!physical)fail(Error::invalid_operation,"missing volume-file backing");
    if(writable) {
      if(!valid_store_io_contract(physical->contract()) || !physical->acquire_writer())
        fail(Error::invalid_operation,"volume file requires an exclusive qualified writer");
      leased=true;
      install_ranges();
    }
  }
  void install_ranges() noexcept {
    auto* candidate=dynamic_cast<NativeVolumeRangeIo*>(backing.get());
    ranges=writable && candidate && backing->contract().isolated_range_reclamation &&
        candidate->supports_reclaimable_ranges()?candidate:nullptr;
  }
  void install_dense(std::shared_ptr<detail::DenseVolumeBacking> dense) {
    dense_file=dense.get();
    backing=std::move(dense);
    install_ranges();
  }
  std::weak_ptr<detail::NativeVolumeRangeWake> load_reclamation_wake() const noexcept {
    const std::lock_guard lock(wake_mutex_);
    return reclamation_wake_;
  }
  void bind_reclamation_wake(const std::shared_ptr<detail::NativeVolumeRangeWake>& wake) noexcept {
    const std::lock_guard lock(wake_mutex_);
    reclamation_wake_=wake;
  }
  void pin_reader() {
    if(!leased) {
      leased=physical->acquire_exclusive_use();
      if(!leased)fail(Error::invalid_operation,"paired volume inspection requires a retired backing owner");
    }
  }
  ~Owner(){if(leased)physical->release_writer();}

 private:
  // The pin drops on any reader thread. Signal through a copied weak pointer
  // after releasing this lock, since the callback can wake the owner thread.
  mutable std::mutex wake_mutex_;
  std::weak_ptr<detail::NativeVolumeRangeWake> reclamation_wake_;
};

struct NativeVolumeFile::Region final:StoreByteIo,detail::StoreGrowthCheck {
  const std::shared_ptr<Owner> owner;
  const std::uint64_t offset,capacity;
  const bool tail;
  std::atomic<std::uint64_t> fixed_extent;
  const std::shared_ptr<StoreByteIo> image_pin;

  Region(std::shared_ptr<Owner> file,std::uint64_t base,std::uint64_t limit,
      std::uint64_t initialized,bool follows_end=false,std::shared_ptr<StoreByteIo> pin={})
      :owner(std::move(file)),offset(base),capacity(limit),tail(follows_end),fixed_extent(initialized),
       image_pin(std::move(pin)){}
  static std::shared_ptr<Region> slice(const std::shared_ptr<Region>& range,std::uint64_t at,
      std::uint64_t limit,std::uint64_t extent,std::shared_ptr<StoreByteIo> pin={}) {
    if(at>range->capacity || !limit || limit>range->capacity-at || extent>limit)
      fail(Error::corrupt,"volume image component exceeds its owned range");
    return std::make_shared<Region>(range->owner,range->offset+at,limit,extent,false,std::move(pin));
  }
  // All copies of a selected or staged region share this pin. The reclaimer
  // retains the underlying Region separately after a selector switch.
  static std::shared_ptr<StoreByteIo> pin_image(const std::shared_ptr<Region>& region) {
    struct Pin {
      explicit Pin(const std::shared_ptr<Region>& selected):image(selected){}
      ~Pin() {
        const auto file=image->owner;
        image.reset();
        if(const auto wake=file->load_reclamation_wake().lock())wake->signal();
      }
      std::shared_ptr<Region> image;
    };
    return {std::make_shared<Pin>(region),region.get()};
  }
  std::uint64_t extent() const override {
    if(!tail)return fixed_extent.load(std::memory_order_acquire);
    const auto end=owner->backing->extent();
    if(end>offset+capacity)fail(Error::corrupt,"volume file exceeds its image extent limit");
    return end<=offset?0:end-offset;
  }
  void read_exact(std::uint64_t at,std::span<std::byte> out) const override {
    const auto end=extent();
    if(at>end || out.size()>end-at)fail(Error::corrupt,"volume-file read exceeds its region");
    if(!out.empty())owner->backing->read_exact(offset+at,out);
  }
  void write_exact(std::uint64_t at,std::span<const std::byte> bytes) override {
    if(!owner->writable)fail(Error::invalid_operation,"read-only volume file");
    if(at>capacity || bytes.size()>capacity-at)fail(Error::limit,"volume-file write exceeds its region");
    if(bytes.empty())return;
    owner->backing->write_exact(offset+at,bytes);
    if(!tail)fixed_extent.store((std::max)(fixed_extent.load(std::memory_order_relaxed),
        at+static_cast<std::uint64_t>(bytes.size())),std::memory_order_release);
  }
  void admit_write(std::uint64_t projected) override {
    if(!owner->writable)fail(Error::invalid_operation,"read-only volume file");
    const auto current=extent();
    if(projected<current || projected>capacity)fail(Error::limit,"volume-file admission exceeds its region");
    const auto end=(std::max)(owner->backing->extent(),offset+projected);
    if(owner->ranges)owner->ranges->admit_contiguous_growth(end,offset+current,offset+projected);
    else owner->backing->admit_write(end);
  }
  void check_growth(std::uint64_t projected) const override {
    const auto current=extent();
    if(projected<current || projected>capacity)fail(Error::limit,"volume-file admission exceeds its region");
    if(owner->dense_file) {
      const auto end=(std::max)(owner->backing->extent(),offset+projected);
      owner->dense_file->check_contiguous_growth(end,offset+current,offset+projected);
    }
  }
  void flush() override {
    if(!owner->writable)fail(Error::invalid_operation,"read-only volume file");
    owner->backing->flush();
  }
  StoreIoContract contract() const noexcept override {return owner->backing->contract();}
  bool concurrent_reads_supported() const noexcept override {
    return owner->backing->concurrent_reads_supported();
  }
  std::uint64_t allocation_extent() const {
    const auto end=owner->ranges->allocated_extent(offset,capacity);
    if(end>capacity || end%kStoreCommitUnit)fail(Error::storage_failure,"invalid volume allocation bound");
    return end;
  }
  void reclaim_tail(bool inactive_image=false) {
    const auto before=allocation_extent();
    if(!before){fixed_extent.store(0,std::memory_order_release);return;}
    auto start=(before-1)/retirement_quantum*retirement_quantum;
    // Deleting a contiguous mapping touches one packed directory even if
    // the run owns many units. Leave sparse, scratch and advice work bounded
    // by the ordinary byte quantum.
    if(inactive_image && owner->dense_file)
      start=(std::min)(start,owner->dense_file->trailing_run_start(offset,offset+before)-offset);
    owner->ranges->reclaim_range(offset+start,before-start);
    flush();
    const auto after=allocation_extent();
    fixed_extent.store(after,std::memory_order_release);
    if(after>=before)fail(Error::storage_failure,"volume range allocation did not decrease");
  }
 protected:
  bool allows_writer() const noexcept override {return owner->writable;}
};

struct NativeVolumeFile::CatalogRanges {
  struct Slot {
    std::shared_ptr<Region> range;
    bool needs_review=false;
  };
  const std::shared_ptr<StoreByteIo> advice;
  const StoreIdentity volume;
  std::array<Slot,2> slots;
  std::uint64_t retirement_failure_sequence=0;

  CatalogRanges(const std::shared_ptr<Owner>& owner,std::shared_ptr<StoreByteIo> area,StoreIdentity volume_id,
      PairedFileGeometry geometry,std::uint64_t visible_end):advice(std::move(area)),volume(volume_id) {
    for(std::size_t i=0;i<slots.size();++i) {
      const auto offset=geometry.images_end+i*geometry.catalog_capacity;
      slots[i]={std::make_shared<Region>(owner,offset,geometry.catalog_capacity,0),visible_end>offset};
    }
  }
  static std::size_t slot_of(StoreIdentity identity) noexcept {
    return std::to_integer<unsigned>(identity.back())&1u;
  }
  std::optional<std::size_t> available(const std::optional<OptimizationCatalogSelection>& selected,
      bool needs_review) const noexcept {
    for(std::size_t i=0;i<slots.size();++i)
      if((!selected || slot_of(selected->backing)!=i) &&
          slots[i].needs_review==needs_review && slots[i].range.use_count()==1)return i;
    return {};
  }
  OptimizationSnapshot authority() const {return read_optimization_state(*advice,volume);}
  static bool paired(const OptimizationSnapshot& state) noexcept {
    return state.code==OptimizationReadCode::available && !state.degraded && state.state.settled_input_bytes;
  }
  IndexedCoherenceStorage::Reservation reserve() {
    const auto state=authority();
    if(!paired(state) || state.sequence>(std::numeric_limits<std::uint64_t>::max)()-2)return {};
    const auto selected=state.state.catalog_selection;
    const auto open=available(selected,false);
    if(!open)return {};
    // The first catalog write follows a paid journal publication. A
    // materialized ID therefore cannot be reused at the same sequence.
    auto identity=volume;
    for(unsigned i=0;i<8;++i)identity[i]=static_cast<std::byte>(state.sequence>>(i*8));
    identity.back()=(identity.back()&std::byte{0xfe})|static_cast<std::byte>(*open);
    if(identity==volume || (selected && identity==selected->image))identity[8]^=std::byte{0x80};
    auto& slot=slots[*open];
    auto pin=Region::pin_image(slot.range);
    slot.needs_review=true;
    return {identity,std::move(pin)};
  }
  std::shared_ptr<StoreByteIo> resolve(StoreIdentity identity) {
    auto& slot=slots[slot_of(identity)];
    if(slot.range.use_count()!=1)return {};
    slot.range->fixed_extent.store(slot.range->allocation_extent(),std::memory_order_release);
    return Region::pin_image(slot.range);
  }
  bool pending(std::uint64_t sequence,const std::optional<OptimizationCatalogSelection>& selected) const noexcept {
    return sequence && sequence!=retirement_failure_sequence && available(selected,true).has_value();
  }
  NativeVolumeReclaimProgress retire(std::uint64_t sequence,const std::optional<OptimizationCatalogSelection>& selected) {
    const auto inactive=available(selected,true);
    if(!inactive)return NativeVolumeReclaimProgress::idle;
    try {
      const auto state=authority();
      if(!paired(state) || state.sequence!=sequence || state.state.catalog_selection!=selected)
        fail(Error::corrupt,"unconfirmed catalog selection prevents range reclamation");
      auto& slot=slots[*inactive];
      slot.range->reclaim_tail();
      slot.needs_review=slot.range->extent()!=0;
      return NativeVolumeReclaimProgress::retiring;
    }catch(const std::exception&) {
      retirement_failure_sequence=sequence;
      return NativeVolumeReclaimProgress::failed;
    }
  }
};

namespace detail {
using Progress=NativeVolumeReclaimProgress;
using Action=NativeVolumeReclaimAction;
NativeVolumeFileReclaimer::NativeVolumeFileReclaimer(std::shared_ptr<StoreByteIo> head,
    std::shared_ptr<NativeVolumeFile::Region> active,std::shared_ptr<NativeVolumeFile::Region> spare,
    bool recover_spare,std::shared_ptr<NativeVolumeFile::CatalogRanges> catalog):
    head_(std::move(head)),active_(std::move(active)),spare_(std::move(spare)),catalog_(std::move(catalog)),
    phase_(recover_spare?Phase::retiring:Phase::idle) {}

bool NativeVolumeFileReclaimer::pending(const NativeFileSession& session,NativeVolumeReclaimMode mode,
    std::uint64_t private_workspace_bytes) const {
  if(mode==NativeVolumeReclaimMode::shorten_packed_tail)return dense_work_pending(session,mode);
  if(image_work(session,mode==NativeVolumeReclaimMode::include_cold,private_workspace_bytes).kind!=ImageWorkKind::none ||
      dense_work_pending(session,mode))return true;
  if(!catalog_)return false;
  std::optional<OptimizationCatalogSelection> selected;
  const auto sequence=session.catalog_retirement_selection(selected);
  return catalog_->pending(sequence,selected);
}
std::optional<NativeDenseFileSpace> NativeVolumeFileReclaimer::dense_file_space() const {
  const auto* dense=active_->owner->dense_file;
  return dense?std::optional{dense->file_space()}:std::nullopt;
}
std::optional<NativeDenseProviderSpace> NativeVolumeFileReclaimer::observe_dense_provider_space() const {
  const auto* dense=active_->owner->dense_file;
  if(!dense || phase_==Phase::failed || phase_==Phase::uncertain)return {};
  return dense->observe_provider_space();
}
std::optional<NativeDenseOwnershipBinding> NativeVolumeFileReclaimer::dense_ownership_binding(
    const NativeVolumeHeadInfo& head,const std::shared_ptr<StoreByteIo>& image,NativeDenseInteriorSource source) const {
  const auto* dense=active_->owner->dense_file;
  if(!dense || phase_!=Phase::idle || image.get()!=active_.get() || head.degraded || head.selection.sealed_range ||
      head.selection.image_identity!=source.image || head.selection.epoch!=source.epoch)return {};
  return dense->ownership_binding();
}
std::optional<NativeDenseOwnershipState> NativeVolumeFileReclaimer::observe_dense_ownership_state(
    const NativeVolumeHeadInfo& head,const std::shared_ptr<StoreByteIo>& image,NativeDenseInteriorSource source,
    NativeDenseOwnershipBinding expected) const {
  if(dense_ownership_binding(head,image,source)!=expected)return {};
  const auto* dense=active_->owner->dense_file;
  const auto state=dense->observe_ownership_state(expected);
  if(!state)return {};
  NativeVolumeHeadView::verify_paired_file_selection(*head_,head.selection);
  return dense->ownership_binding()==expected?state:std::nullopt;
}
NativeDenseSealWorkspaceQuotes NativeVolumeFileReclaimer::compare_dense_seal_workspaces(
    const NativeFileSession& session,bool include_file,std::uint64_t private_workspace_bytes,
    std::optional<std::uint64_t> maximum_run_visits) const {
  const auto* dense=active_->owner->dense_file;
  if(!dense || !cold_target_available() || !session.idle_compaction_context_ready() ||
      session.indexed_capacity_repair_generation() || spare_->allocation_extent())return {};
  const auto plans=seal_plans(session,include_file,private_workspace_bytes);
  if(!plans.available())return {};
  const auto geometry=[](const std::optional<SealPlan>& plan)->std::optional<DenseSealCandidate> {
    if(!plan)return {};
    return DenseSealCandidate{plan->sealed,plan->backing};
  };
  auto quotes=dense->estimate_seal_footprints({active_->offset,active_->capacity},
      {detail::kVolumeFileAdviceOffset,kOptimizationAreaBytes},geometry(plans.file),geometry(plans.private_memory),maximum_run_visits);
  if(quotes.file)quotes.file->funding=session.idle_seal_funding(plans.file->writes);
  if(quotes.private_memory) {
    quotes.private_memory->funding=session.idle_seal_funding(plans.private_memory->writes);
    quotes.private_memory->private_workspace_bytes=plans.private_memory->workspace;
  }
  return quotes;
}
std::optional<NativeDenseReclaimEstimate> NativeVolumeFileReclaimer::estimate_dense_reclaim(std::uint64_t append_end,
    std::uint64_t copy_end_bound,std::uint32_t source_unit,std::uint64_t protected_growth,
    std::optional<std::uint64_t> maximum_run_visits) const {
  const auto* dense=active_->owner->dense_file;
  constexpr auto root_unit=static_cast<std::uint32_t>(detail::kPagedStoreCheckpointWriteBytes/2);
  if(!dense || !cold_target_available() || !copy_end_bound || active_->extent()!=append_end ||
      source_unit!=(std::max)(root_unit,spare_->contract().write_failure_unit_bytes) || spare_->allocation_extent())
    return {};
  return dense->estimate_reclaim({active_->offset,active_->capacity},append_end,copy_end_bound,protected_growth,
      maximum_run_visits);
}
std::optional<std::uint64_t> NativeVolumeFileReclaimer::dense_append_end(const PagedStoreAppendDemand& demand) const {
  if(!active_->owner->dense_file || phase_==Phase::failed || phase_==Phase::uncertain)return {};
  const auto current=active_->extent();
  if(current>demand.append_floor)return {};
  return current;
}
std::optional<NativeDenseAppendEstimate> NativeVolumeFileReclaimer::estimate_dense_append(
    const PagedStoreAppendDemand& demand,std::uint64_t maximum_run_visits,
    std::optional<NativeDenseProviderSpace> provider_space) const {
  const auto current=dense_append_end(demand);
  if(!current)return {};
  return active_->owner->dense_file->estimate_append({active_->offset,active_->capacity},*current,
      demand.required_end,maximum_run_visits,provider_space);
}
std::optional<NativeDenseAppendObservation> NativeVolumeFileReclaimer::observe_dense_append(
    const PagedStoreAppendDemand& demand,std::uint64_t maximum_run_visits,
    const std::function<bool()>& can_sample) const {
  const auto current=dense_append_end(demand);
  if(!current)return {};
  return active_->owner->dense_file->observe_append({active_->offset,active_->capacity},*current,
      demand.required_end,maximum_run_visits,can_sample);
}
std::optional<NativeDenseInteriorEstimate> NativeVolumeFileReclaimer::estimate_dense_interior_reclaim(
    const NativeFilesystemWriter& writer,const NativeVolumeHeadInfo& head,const std::shared_ptr<StoreByteIo>& image,
    NativeDenseInteriorSource source,std::uint64_t work) const {
  const auto* dense=active_->owner->dense_file;
  constexpr auto unit=kStoreCommitUnit;
  if(work<=dense_selector_work || !dense_interior_source_ready(writer,image))return {};
  work-=dense_selector_work;
  try {
    DenseWindowCoverage protected_windows;
    const auto protect=[&](std::uint64_t offset,std::uint64_t bytes) {
      protect_dense_windows(protected_windows,offset,bytes);
    };
    PagedPhysicalInspection::MetadataCursor cursor;
    const auto layout=PagedPhysicalInspection::advance_paired_metadata(writer,image,cursor,work,protect).layout;
    // A resumed writer can retain allocation beyond the paired checkpoint.
    // Only measure interior windows inside the published end.
    if(!layout || layout->end>active_->extent() || !work)return {};
    protect(0,layout->root_region_bytes);
    protect(layout->end-1,1);
    std::vector<DenseLogicalRange> candidates;
    std::uint64_t protected_end=0;
    for(const auto& [begin,end]:protected_windows) {
      if(begin>protected_end)candidates.push_back({active_->offset+protected_end*unit,(begin-protected_end)*unit});
      protected_end=end;
    }
    const auto quote=dense->estimate_interior_reclaim(candidates,work);
    if(!quote || !quote->retired_mapped_bytes)return {};
    check_inactive(head);
    return NativeDenseInteriorEstimate{source,quote->current_file_bytes,quote->retired_mapped_bytes,
        quote->minimum_packed_file_bytes};
  } catch(const std::runtime_error&) {
    return {};
  }
}
bool NativeVolumeFileReclaimer::dense_interior_source_ready(const NativeFilesystemWriter& writer,
    const std::shared_ptr<StoreByteIo>& image) const {
  // The reclaimer and the session's managed pin must be the only Region owners.
  return active_->owner->dense_file && cold_target_available() && !spare_->allocation_extent() &&
      active_.use_count()==2 && image.get()==active_.get() && active_->extent()==writer.indexed_append_floor();
}
std::optional<NativeDenseReaderOwnership> NativeVolumeFileReclaimer::observe_dense_reader_ownership(
    const NativeFilesystemWriter& writer,const std::shared_ptr<StoreByteIo>& image,NativeDenseInteriorSource source) const {
  if(!active_->owner->dense_file || image.get()!=active_.get())return {};
  const auto readers=PagedPhysicalInspection::reader_ownership(writer,image);
  if(!readers)return {};
  return NativeDenseReaderOwnership{source,readers->current,readers->superseded,readers->untracked || active_.use_count()!=2};
}
NativeDenseInteriorStep NativeVolumeFileReclaimer::advance_dense_interior_reclaim(const NativeFilesystemWriter& writer,
    const NativeVolumeHeadInfo& head,const std::shared_ptr<StoreByteIo>& image,NativeDenseInteriorSource source,
    NativeDenseInteriorScan& scan,std::uint64_t maximum_work,std::size_t maximum_intervals,bool allow_current_readers) const {
  return advance_dense_interior_scan(writer,head,image,source,scan,maximum_work,maximum_intervals,allow_current_readers,0,nullptr);
}
NativeDenseInteriorStep NativeVolumeFileReclaimer::advance_dense_interior_scan(const NativeFilesystemWriter& writer,
    const NativeVolumeHeadInfo& head,const std::shared_ptr<StoreByteIo>& image,NativeDenseInteriorSource source,
    NativeDenseInteriorScan& scan,std::uint64_t maximum_work,std::size_t maximum_intervals,bool allow_current_readers,
    std::uint64_t maximum_retired_units,NativeDenseInteriorScan* confirmed_scan) const {
  using Result=NativeDenseInteriorProgress;
  using Metadata=PagedPhysicalInspection::MetadataProgress;
  constexpr auto unit=kStoreCommitUnit;
  auto state=std::move(scan.impl_);
  auto work=maximum_work;
  const auto pending=[&]() -> NativeDenseInteriorStep {
    scan.impl_=std::move(state);
    return {Result::pending,maximum_work-work,{}};
  };
  const auto unavailable=[&]() -> NativeDenseInteriorStep {return {Result::unavailable,maximum_work-work,{}};};
  try {
    if(!maximum_intervals)return unavailable();
    if(allow_current_readers) {
      const auto ownership=PagedPhysicalInspection::reader_ownership(writer,image);
      if(!ownership || ownership->superseded || ownership->untracked)return unavailable();
    } else if(image.use_count()!=3)return unavailable();
    if(!dense_interior_source_ready(writer,image))return unavailable();
    if(state && (state->source!=source || state->selection!=head.selection || state->image.owner_before(image) ||
        image.owner_before(state->image) || state->intervals()>maximum_intervals ||
        state->maximum_retired_units!=maximum_retired_units))return unavailable();
    if(!work)return pending();
    if(!state)state=std::make_unique<NativeDenseInteriorScan::Impl>(source,head.selection,image,maximum_retired_units);
    const auto protect=[&](std::uint64_t offset,std::uint64_t bytes) {
      protect_dense_windows(state->protected_windows,offset,bytes);
      if(state->intervals()>maximum_intervals)throw DenseInteriorWorkspaceLimit{};
    };
    if(!state->layout) {
      const auto step=PagedPhysicalInspection::advance_paired_metadata(writer,image,state->metadata,work,protect,
          allow_current_readers);
      if(step.progress==Metadata::pending)return pending();
      if(!step.layout || step.layout->end>active_->extent())return unavailable();
      state->layout=step.layout;
    }
    if(!state->protected_boundaries) {
      if(work<2)return pending();
      work-=2;
      protect(0,state->layout->root_region_bytes);
      protect(state->layout->end-1,1);
      state->candidates.reserve(state->protected_windows.size());
      state->protected_boundaries=true;
    }
    if(!state->allocator) {
      auto& windows=state->protected_windows;
      while(!windows.empty() && work) {
        --work;
        const auto first=windows.begin();
        const auto [begin,end]=*first;
        if(begin>state->protected_end)
          state->candidates.push_back({active_->offset+state->protected_end*unit,(begin-state->protected_end)*unit});
        state->protected_end=end;
        windows.erase(first);
      }
      if(!windows.empty())return pending();
      state->allocation_ranges=state->candidates.size();
      state->allocator.emplace(std::exchange(state->candidates,{}),maximum_retired_units);
    }

    std::optional<NativeDenseInteriorEstimate> estimate;
    if(state->allocation_ranges) {
      const auto step=active_->owner->dense_file->advance_interior_reclaim(*state->allocator,work,
          maximum_intervals-state->allocation_ranges);
      if(step.progress==DenseInteriorReclaimProgress::pending)return pending();
      if(!step.quote)return unavailable();
      const auto& quote=*step.quote;
      if(quote.retired_mapped_bytes)
        estimate=NativeDenseInteriorEstimate{source,quote.current_file_bytes,quote.retired_mapped_bytes,
            quote.minimum_packed_file_bytes};
    }
    if(work<dense_selector_work+PagedPhysicalInspection::paired_confirmation_work())return pending();
    const auto confirmed=PagedPhysicalInspection::confirm_paired_metadata(writer,image,state->metadata,work,allow_current_readers);
    if(confirmed!=Metadata::complete)return unavailable();
    work-=dense_selector_work;
    check_inactive(head);
    if(confirmed_scan && estimate)confirmed_scan->impl_=std::move(state);
    return {Result::complete,maximum_work-work,estimate};
  } catch(const DenseInteriorWorkspaceLimit&) {
    return unavailable();
  } catch(const std::runtime_error&) {
    return unavailable();
  }
}
NativeDenseInteriorRetirementStep NativeVolumeFileReclaimer::advance_dense_interior_retirement(
    const NativeFilesystemWriter& writer,const NativeVolumeHeadInfo& head,const std::shared_ptr<StoreByteIo>& image,
    NativeDenseInteriorSource source,NativeDenseInteriorScan& scan,std::uint64_t maximum_work,
    std::size_t maximum_intervals,std::uint64_t maximum_retired_units) const {
  using Scan=NativeDenseInteriorProgress;
  using Result=NativeDenseInteriorRetirementProgress;
  NativeDenseInteriorScan confirmed;
  const auto step=advance_dense_interior_scan(writer,head,image,source,scan,maximum_work,maximum_intervals,true,
      maximum_retired_units,&confirmed);
  if(step.progress==Scan::unavailable)return {Result::unavailable,step.work_used,0};
  if(step.progress==Scan::pending)return {Result::pending,step.work_used,0};
  if(!confirmed.impl_)return {Result::complete,step.work_used,0};
  auto retired=active_->owner->dense_file->retire_interior_batch(*confirmed.impl_->allocator);
  retired.work_used=step.work_used;
  return retired;
}
bool NativeVolumeFileReclaimer::dense_work_pending(const NativeFileSession& session,NativeVolumeReclaimMode mode) const {
  const auto* dense=active_->owner->dense_file;
  if(mode==NativeVolumeReclaimMode::logical_only || mode==NativeVolumeReclaimMode::pack_short_inodes ||
      !dense || phase_!=Phase::idle || !session.idle_compaction_context_ready())return false;
  if(mode==NativeVolumeReclaimMode::shorten_packed_tail)
    return dense->tail_shorten_pending(retirement_quantum) && image_work(session,false).kind==ImageWorkKind::none;
  return dense->tail_work_pending(retirement_quantum);
}
NativeVolumeFileReclaimer::ImageWork NativeVolumeFileReclaimer::image_work(const NativeFileSession& session,bool allow_cold,
    std::uint64_t private_workspace_bytes) const {
  if(phase_==Phase::retiring) {
    if(scratch_ || spare_.use_count()==1 || active_->owner->load_reclamation_wake().expired())
      return {ImageWorkKind::ongoing};
    return {};
  }
  if(phase_==Phase::uncertain || phase_==Phase::failed)return {};
  if(seal_)return {ImageWorkKind::ongoing};
  if(!session.idle_compaction_context_ready())return {};
  if(phase_!=Phase::idle)return {ImageWorkKind::ongoing};
  if(const auto repair=session.indexed_capacity_repair_generation()) {
    if(repair!=attempted_repair_)return {ImageWorkKind::reclaim,repair};
    return {};
  }
  const auto space=session.indexed_volume_space();
  const auto obsolete=space.obsolete_bytes;
  if(obsolete>attempted_obsolete_ && obsolete-attempted_obsolete_>=abandoned_bytes_ && space.reclamation_worthwhile())
    return {.kind=ImageWorkKind::reclaim,.obsolete_bytes=obsolete};
  if(!allow_cold)return {};
  if(session.idle_cold_compaction_pending())return {.kind=ImageWorkKind::cold,.cold_copy_funded=true};
  auto plans=funded_seal_plans(session,private_workspace_bytes);
  if(!plans.available())return {};
  return {.kind=ImageWorkKind::cold,.seal=std::move(plans)};
}
bool NativeVolumeFileReclaimer::seal_preparation_pending(const NativeFileSession& session) const noexcept {
  return seal_ && seal_->source_current(session) && seal_->can_continue_preparation();
}
std::uint64_t NativeVolumeFileReclaimer::projected_seal_writes(
    const NativeVolumeSelection& selected,const NativeFilesystemWriter& writer) const noexcept {
  if(!cold_target_available())return 0;
  const auto plan=seal_plan(selected,writer.packed_folded_end_bound(spare_->contract().write_failure_unit_bytes));
  return plan?plan->writes:0;
}
std::optional<NativeVolumeFileReclaimer::SealPlan> NativeVolumeFileReclaimer::seal_plan(
    const NativeVolumeSelection& selected,std::uint64_t packed_end_bound,std::uint64_t private_workspace_bytes) const noexcept {
  try {
    if(selected.sealed_range)return {};
    const auto contract=spare_->contract();
    const auto allowance=private_workspace_bytes/kStoreCommitUnit*kStoreCommitUnit;
    if(private_workspace_bytes && !allowance)return {};
    const auto fitted=NativeHybridBacking::workspace_capacity(
        selected.volume_identity,contract,packed_end_bound,spare_->capacity,allowance,dense_seal_controls);
    if(fitted<=detail::kFixedPagedRoots.extent())return {};
    // Reserve the whole unit that contains the last fitted workspace byte.
    const auto workspace=(1+(fitted-1)/kStoreCommitUnit)*kStoreCommitUnit;
    const auto sealed=NativeHybridBacking::projected_sealed_bytes(
        selected.volume_identity,contract,workspace,spare_->capacity,dense_seal_controls);
    const auto staging=workspace+sealed;
    const auto backing=allowance?sealed:staging;
    if(backing>spare_->capacity)return {};
    // Include overwritten roots and binding records in the selected charge.
    return SealPlan{workspace,staging,backing,backing+detail::kVolumeFileSelectorBytes,sealed};
  }catch(const std::exception&){return {};}
}
NativeVolumeFileReclaimer::SealPlans NativeVolumeFileReclaimer::seal_plans(
    const NativeFileSession& session,bool include_file,std::uint64_t private_workspace_bytes) const {
  SealPlans plans;
  const auto selection=session.volume_info().selection;
  const auto bound=session.packed_folded_end_bound(spare_->contract().write_failure_unit_bytes);
  if(include_file)plans.file=seal_plan(selection,bound);
  if(private_workspace_bytes)plans.private_memory=seal_plan(selection,bound,private_workspace_bytes);
  return plans;
}
NativeVolumeFileReclaimer::SealPlans NativeVolumeFileReclaimer::funded_seal_plans(
    const NativeFileSession& session,std::uint64_t private_workspace_bytes) const {
  if(!cold_target_available())return {};
  auto plans=seal_plans(session,true,private_workspace_bytes);
  if(plans.file && !session.idle_seal_funded(plans.file->writes))plans.file.reset();
  if(plans.private_memory && (!session.idle_seal_funded(plans.private_memory->writes) ||
      (plans.file && plans.private_memory->workspace<plans.file->workspace)))plans.private_memory.reset();
  return plans;
}
void NativeVolumeFileReclaimer::bind_wake(const std::shared_ptr<NativeVolumeRangeWake>& wake) noexcept {
  active_->owner->bind_reclamation_wake(wake);
}

void NativeVolumeFileReclaimer::check_inactive(const NativeVolumeHeadInfo& current) const {
  if(current.degraded || !paired_volume_file(current.selection.placement) ||
      image_start(current.selection)!=active_->offset || active_->offset==spare_->offset)
    fail(Error::corrupt,"unconfirmed volume selection prevents range reclamation");
  // Capture both replicas immediately before changing allocation ownership.
  NativeVolumeHeadView::verify_paired_file_selection(*head_,current.selection);
}
Progress NativeVolumeFileReclaimer::retire(const NativeVolumeHeadInfo& current) {
  if(spare_.use_count()!=1)return Progress::pinned;
  check_inactive(current);
  auto& range=*spare_;
  range.reclaim_tail(true);
  if(!range.extent())phase_=Phase::idle;
  return Progress::retiring;
}

NativeStartupRepairImage NativeVolumeFileReclaimer::startup_repair_image(const NativeVolumeHeadInfo& authority,
    const std::function<StoreIdentity()>& identity) {
  // The closed repair owner has verified every current byte and fenced both
  // selector peers. Any incomplete older candidate is outside that selection.
  if(authority.degraded || image_start(authority.selection)!=active_->offset || spare_.use_count()!=1)
    fail(Error::invalid_operation,"startup repair spare range is unavailable");
  while(spare_->allocation_extent()) {
    if(retire(authority)==Progress::pinned)
      fail(Error::invalid_operation,"startup repair spare range is pinned");
  }
  return {NativeVolumeFile::Region::pin_image(spare_),identity()};
}
void NativeVolumeFileReclaimer::adopt_startup_repair(const NativeVolumeSelection& original,
    const NativeVolumeSelection& repaired) {
  if(repaired==original)return;
  if(repaired.epoch!=original.epoch+1 || repaired.parent_identity!=original.image_identity ||
      !paired_volume_file(repaired.placement) || repaired.placement!=original.placement ||
      image_start(repaired)!=spare_->offset)
    fail(Error::storage_failure,"startup repair selected an unexpected range");
  adopt_selection();
}
void NativeVolumeFileReclaimer::settle_recovery(std::uint64_t previous_epoch,const NativeVolumeSelection& selected) {
  if(phase_!=Phase::uncertain || !paired_volume_file(selected.placement))
    fail(Error::storage_failure,"recovered selector is outside the owned range transition");
  const auto offset=image_start(selected);
  if(selected.epoch==previous_epoch && offset==active_->offset) {
    phase_=Phase::retiring;
    return;
  }
  if(selected.epoch>previous_epoch && selected.epoch-previous_epoch==1 && offset==spare_->offset) {
    adopt_selection();
    return;
  }
  fail(Error::storage_failure,"recovered selector chose an unexpected range");
}
void NativeVolumeFileReclaimer::adopt_selection() noexcept {
  active_.swap(spare_);
  attempted_obsolete_=0;
  abandoned_bytes_=0;
  attempted_repair_=0;
  packed_copy_attempted_=false;
  phase_=Phase::retiring;
}
void NativeVolumeFileReclaimer::discard_seal() noexcept {
  seal_.reset();
  workspace_.reset();
  base_bytes_=0;
}
void NativeVolumeFileReclaimer::retire_scratch() {
  try {
    if(!scratch_->retire_step())return;
  }catch(...) {
    scratch_.reset();
    scratch_bytes_=0;
    throw;
  }
  scratch_.reset();
  scratch_bytes_=0;
}
bool NativeVolumeFileReclaimer::shed_scratch(std::uint64_t retained_bytes) noexcept {
  if(!scratch_ || (phase_!=Phase::retiring && scratch_bytes_<=retained_bytes))return false;
  if(seal_ && seal_->phase()!=NativeHybridBacking::BuildPhase::awaiting_tail) {
    discard_seal();
    phase_=Phase::retiring;
  }
  try{retire_scratch();}
  catch(...) {
    discard_seal();
    phase_=Phase::retiring;
  }
  return true;
}
Progress NativeVolumeFileReclaimer::begin_seal(NativeFileSession& session,const std::function<StoreIdentity()>& next_identity,
    const SealPlans& plans,NativeSealScratchOffer offer,StoreCompressionOptions compression) {
  const auto current=session.volume_info();
  check_inactive(current);
  const auto destination=spare_->contract();
  auto scratch=plans.private_memory?offer.create(plans.private_memory->workspace,destination):nullptr;
  if(scratch) {
    constexpr auto root_unit=static_cast<std::uint32_t>(detail::kPagedStoreCheckpointWriteBytes/2);
    const auto& store=scratch->store();
    const auto contract=store?store->contract():StoreIoContract{};
    if(!valid_store_io_contract(contract) || (std::max)(root_unit,contract.write_failure_unit_bytes)!=
        (std::max)(root_unit,destination.write_failure_unit_bytes))scratch.reset();
  }
  const auto& plan=scratch?plans.private_memory:plans.file;
  if(!plan)return Progress::idle;
  const auto identity=next_identity();
  const auto& file=*spare_->owner;
  const auto end=scratch?plan->backing:spare_->capacity;
  file.ranges->admit_range_write((std::max)(file.backing->extent(),spare_->offset+end),plan->backing);
  if(!session.reserve_idle_seal(plan->writes))return Progress::idle;
  phase_=Phase::copying;
  if(scratch) {
    scratch_=std::move(scratch);
    scratch_bytes_=plan->workspace;
  }else workspace_=NativeVolumeFile::Region::slice(spare_,spare_->capacity-plan->workspace,plan->workspace,0);
  seal_.emplace(NativeHybridBacking::prepare_impl(session,scratch_?scratch_->store():workspace_,destination,identity,
      spare_->capacity,plan->staging,compression,true,dense_seal_controls));
  return Progress::copying;
}
NativeVolumeReclaimStep NativeVolumeFileReclaimer::advance_seal(NativeFileSession& session) {
  using Stage=NativeHybridBacking::BuildPhase;
  using Region=NativeVolumeFile::Region;
  if(!seal_->source_current(session) || session.indexed_capacity_repair_generation()) {
    discard_seal();
    phase_=Phase::retiring;
    return {Progress::retiring,Action::prepare_image};
  }
  const auto stage=seal_->phase();
  if(stage==Stage::awaiting_base) {
    if(!seal_->reduces_selected_footprint(session)) {
      discard_seal();
      phase_=Phase::retiring;
      return {Progress::retiring,Action::prepare_image};
    }
    base_bytes_=seal_->required_store_bytes();
    if(workspace_ && base_bytes_>workspace_->offset-spare_->offset)
      fail(Error::storage_failure,"sealed base overlaps its private workspace");
    seal_->provide_store(session,Region::slice(spare_,0,base_bytes_,0,Region::pin_image(spare_)));
    return {Progress::copying,Action::prepare_image};
  }
  if(stage==Stage::awaiting_tail) {
    if(scratch_) {
      if(scratch_->store().use_count()!=1)return {Progress::pinned,Action::retire_workspace};
      retire_scratch();
      return {Progress::copying,Action::retire_workspace};
    }
    if(workspace_) {
      if(workspace_.use_count()!=1)return {Progress::pinned,Action::retire_workspace};
      check_inactive(session.volume_info());
      workspace_->reclaim_tail();
      if(!workspace_->extent())workspace_.reset();
      return {Progress::copying,Action::retire_workspace};
    }
    seal_->provide_store(session,Region::slice(spare_,base_bytes_,seal_->required_store_bytes(),0,
        Region::pin_image(spare_)));
    return {Progress::copying,Action::prepare_image};
  }
  if(stage!=Stage::ready) {
    if(!seal_->advance(session))return {Progress::copying,Action::prepare_image};
    phase_=Phase::ready;
    return {Progress::ready,Action::prepare_image};
  }
  phase_=Phase::uncertain;
  std::shared_ptr<NativeHybridBacking> replacement;
  const bool published=seal_->publish(session,replacement);
  discard_seal();
  if(!published) {
    phase_=Phase::retiring;
    return {Progress::retiring,Action::publish_image};
  }
  adopt_selection();
  return {Progress::published,Action::publish_image};
}

Progress NativeVolumeFileReclaimer::advance_dense(const NativeVolumeHeadInfo& current) {
  try {
    check_inactive(current);
    return active_->owner->dense_file->advance_tail(retirement_quantum)?Progress::retiring:Progress::idle;
  }catch(const std::exception&){phase_=Phase::failed;return Progress::failed;}
}

NativeVolumeReclaimStep NativeVolumeFileReclaimer::advance(NativeFileSession& session,const std::function<StoreIdentity()>& identity,
    NativeVolumeReclaimMode mode,NativeSealScratchOffer scratch) {
  if(mode==NativeVolumeReclaimMode::shorten_packed_tail)
    return dense_work_pending(session,mode)?NativeVolumeReclaimStep{advance_dense(session.volume_info()),Action::pack_tail}:
        NativeVolumeReclaimStep{};
  const auto allow_cold=mode==NativeVolumeReclaimMode::include_cold;
  const auto workspace=scratch.create?scratch.bytes:0;
  // Use one decision within this advance. Publication and scratch
  // admission still perform their own live storage and funding checks.
  const auto image=image_work(session,allow_cold,workspace);
  const bool image_pending=image.kind!=ImageWorkKind::none;
  if(catalog_ && (!image_pending || (phase_==Phase::idle && !identity) ||
      (phase_==Phase::retiring && spare_.use_count()!=1))) {
    std::optional<OptimizationCatalogSelection> selected;
    const auto sequence=session.catalog_retirement_selection(selected);
    if(catalog_->pending(sequence,selected))return {catalog_->retire(sequence,selected),Action::retire_catalog};
  }
  if(phase_==Phase::retiring) {
    const auto action=scratch_?Action::retire_workspace:Action::retire_inactive_image;
    try {
      if(scratch_) {
        retire_scratch();
        return {Progress::retiring,action};
      }
      return {retire(session.volume_info()),action};
    }
    catch(const std::exception&){phase_=Phase::failed;return {Progress::failed,action};}
  }
  const bool release_only=mode==NativeVolumeReclaimMode::release_backing && !identity;
  if((release_only || !image_pending || image.kind==ImageWorkKind::cold) && dense_work_pending(session,mode))
    return {advance_dense(session.volume_info()),Action::pack_tail};
  if(phase_==Phase::idle && !identity)return {};
  if(!image_pending)return {};
  try {
    if(seal_)return advance_seal(session);
    if(phase_==Phase::idle) {
      const bool reclaim=image.kind==ImageWorkKind::reclaim;
      if(reclaim) {
        attempted_repair_=image.repair_generation;
        attempted_obsolete_=attempted_repair_?session.indexed_volume_space().obsolete_bytes:image.obsolete_bytes;
        abandoned_bytes_=0;
      }
      if(spare_.use_count()!=1 || spare_->allocation_extent())
        fail(Error::invalid_operation,"inactive volume range is unavailable");
      if(image.kind==ImageWorkKind::cold) {
        const auto foreground=session.managed_foreground();
        const bool fuse=foreground && foreground->compression.experimental_cold_byte_planes;
        if(fuse || !image.cold_copy_funded) {
          // A funded ordinary cold copy delays seal pricing until fusion needs it.
          const auto plans=image.cold_copy_funded?funded_seal_plans(session,workspace):image.seal;
          const auto sealed=begin_seal(session,identity,plans,scratch,
              fuse?foreground->compression:StoreCompressionOptions{});
          if(sealed!=Progress::idle || !image.cold_copy_funded)return {sealed,Action::prepare_image};
        }
      }
      auto rewrite=reclaim?PagedRewriteMode::reconcile_foreground:PagedRewriteMode::cold_compression;
      if(reclaim && mode==NativeVolumeReclaimMode::pack_short_inodes && !packed_copy_attempted_ &&
          !attempted_repair_ && !session.volume_info().selection.sealed_range) {
        const auto foreground=session.managed_foreground();
        if(foreground && foreground->data_layout==NativeIndexedDataLayout::inline_small_files) {
          // Packing binds an exact checkpoint. Use ordinary reconciliation
          // after the first interrupted or refused attempt on this image.
          packed_copy_attempted_=true;
          rewrite=PagedRewriteMode::pack_short_inodes;
        }
      }
      if(!session.begin_idle_compaction_impl(NativeVolumeFile::Region::pin_image(spare_),identity(),true,rewrite))
        return {Progress::idle,Action::prepare_image};
      phase_=Phase::copying;
      return {Progress::copying,Action::prepare_image};
    }
    if(phase_==Phase::copying) {
      switch(session.advance_recompression()) {
        case NativeFileSession::RecompressionProgress::copying:return {Progress::copying,Action::prepare_image};
        case NativeFileSession::RecompressionProgress::ready:
          phase_=Phase::ready;return {Progress::ready,Action::prepare_image};
        case NativeFileSession::RecompressionProgress::declined:
          phase_=Phase::idle;return {Progress::idle,Action::prepare_image}; // The screen wrote no image bytes.
        case NativeFileSession::RecompressionProgress::stale:
          abandoned_bytes_=spare_->extent();phase_=Phase::retiring;return {Progress::retiring,Action::prepare_image};
      }
    }
    if(session.idle_compaction_preparation_pending()) {
      phase_=Phase::copying;
      return {Progress::copying,Action::prepare_image};
    }
    phase_=Phase::uncertain;
    if(!session.publish_staged_recompression(true,true)) {
      abandoned_bytes_=spare_->extent();phase_=Phase::retiring;return {Progress::retiring,Action::publish_image};
    }
    adopt_selection();
    return {Progress::published,Action::publish_image};
  }catch(const std::exception&) {
    if(session.poisoned()){phase_=Phase::uncertain;throw;}
    abandoned_bytes_=spare_->extent();
    abandon(session);
    return {Progress::failed};
  }
}

void NativeVolumeFileReclaimer::abandon(NativeFileSession& session) noexcept {
  session.cancel_recompression();
  discard_seal();
  if(phase_==Phase::copying || phase_==Phase::ready || (phase_==Phase::uncertain && !session.poisoned()))
    phase_=Phase::retiring;
}
void NativeVolumeFileReclaimer::cancel(NativeFileSession& session) noexcept {
  abandon(session);
  scratch_.reset();
  scratch_bytes_=0;
}
} // namespace detail

NativeVolumeImageResolver NativeVolumeFile::Regions::resolver() const {
  return [retained=image,expected=selection.image_identity](const StoreIdentity& requested) {
    return requested==expected?retained:nullptr;
  };
}
std::uint64_t NativeVolumeFile::Regions::advice_sequence() const {
  const auto observed=read_optimization_state(*advice,selection.volume_identity);
  return observed.code==OptimizationReadCode::available && observed.state.settled_input_bytes?observed.sequence:0;
}
void NativeVolumeFile::Regions::configure_catalog(NativeFileSession& session) const noexcept {
  if(!reclaimer || !reclaimer->catalog_)return;
  try {
    const auto& catalog=reclaimer->catalog_;
    session.configure_indexed_coherence(std::make_shared<IndexedCoherenceStorage>(
        PagedStoreLimits{catalog->slots.front().range->capacity},
        [catalog]{return catalog->reserve();},[catalog](StoreIdentity id){return catalog->resolve(id);}));
  }catch(const std::exception&) {
    // Optional learning must leave the selected file data available.
  }
}
NativeVolumeFile::Regions NativeVolumeFile::new_regions(std::shared_ptr<StoreByteIo> file,
    StoreIdentity volume,PagedStoreLimits limits,std::optional<std::uint64_t> dense_physical_limit) {
  check_image_capacity(limits.maximum_physical_bytes,Error::invalid_operation);
  auto owner=std::make_shared<Owner>(std::move(file),true);
  if(owner->backing->extent())fail(Error::invalid_operation,"volume-file creation requires empty backing");
  const auto bytes=limits.maximum_physical_bytes;
  if(dense_physical_limit) {
    const auto geometry=paired_file_geometry(bytes,true,Error::invalid_operation);
    owner->install_dense(detail::DenseVolumeBacking::create(owner->physical,volume,geometry.file_end,
        *dense_physical_limit));
  }
  auto head=std::make_shared<Region>(owner,0,detail::kVolumeFileSelectorBytes,0);
  auto advice=std::make_shared<Region>(owner,detail::kVolumeFileAdviceOffset,kOptimizationAreaBytes,0);
  auto image=std::make_shared<Region>(owner,image_offset,bytes,0,!owner->ranges);
  Regions regions{head,image,advice,{},{}};
  if(owner->ranges) {
    const auto geometry=paired_file_geometry(bytes,true,Error::invalid_operation);
    auto catalog=geometry.catalog_capacity?
        std::make_shared<CatalogRanges>(owner,advice,volume,geometry,0):nullptr;
    regions.selection.placement=catalog?NativeVolumePlacement::paired_file_catalog_ranges:
        NativeVolumePlacement::paired_file_ranges;
    auto spare=std::make_shared<Region>(owner,image_offset+bytes,bytes,0);
    regions.reclaimer=std::make_shared<detail::NativeVolumeFileReclaimer>(head,image,std::move(spare),false,std::move(catalog));
    regions.image=Region::pin_image(image);
  }
  return regions;
}
NativeVolumeFile::Regions NativeVolumeFile::open_regions(std::shared_ptr<StoreByteIo> file,bool writable,
    std::optional<StoreIdentity> expected,bool retain_read_authority,std::optional<bool> classified_dense) {
  if(classified_dense && writable)fail(Error::invalid_operation,"classified inspection is read-only");
  auto owner=std::make_shared<Owner>(std::move(file),writable);
  if(retain_read_authority)owner->pin_reader();
  const bool dense = classified_dense ? *classified_dense : detail::DenseVolumeBacking::recognizes(*owner->physical);
  if(dense) {
    owner->pin_reader();
    owner->install_dense(detail::DenseVolumeBacking::open(owner->physical,writable,writable || retain_read_authority));
  }
  return open_ranges(owner,expected);
}
NativeVolumeFile::Regions NativeVolumeFile::open_ranges(const std::shared_ptr<Owner>& owner,
    std::optional<StoreIdentity> expected) {
  const bool writable=owner->writable;
  const auto* dense=owner->dense_file;
  if(dense) {
    if(expected && *expected!=dense->volume_identity())
      fail(Error::corrupt,"dense volume-file identity mismatch");
    expected=dense->volume_identity();
  }
  const auto end=owner->backing->extent();
  if(end<image_offset+detail::kVolumeFileInitialRootBytes || end>maximum_file_bytes)
    fail(Error::corrupt,"truncated or oversized volume file");
  auto head=std::make_shared<Region>(owner,0,detail::kVolumeFileSelectorBytes,detail::kVolumeFileSelectorBytes);
  const auto selected=NativeVolumeHeadView::inspect_selector_impl(*head,expected,!writable).selection;
  if(selected.storage.kind!=NativeImageKind::indexed_paged)
    fail(Error::corrupt,"head does not select an indexed volume-file image");
  const auto bytes=selected.storage.maximum_physical_bytes;
  check_image_capacity(bytes,Error::corrupt);
  auto advice=std::make_shared<Region>(owner,detail::kVolumeFileAdviceOffset,kOptimizationAreaBytes,kOptimizationAreaBytes);
  if(selected.placement==NativeVolumePlacement::external) {
    if(selected.epoch!=1 || end-image_offset>bytes || owner->ranges || dense)
      fail(Error::corrupt,"invalid linear volume-file extent or selection");
    return {std::move(head),std::make_shared<Region>(owner,image_offset,bytes,0,true),std::move(advice),selected,{}};
  }
  const bool has_catalog=selected.placement==NativeVolumePlacement::paired_file_catalog_ranges;
  const auto geometry=paired_file_geometry(bytes,has_catalog,Error::corrupt);
  if(end>geometry.file_end || (has_catalog && !geometry.catalog_capacity) ||
      (dense && dense->logical_limit()!=geometry.file_end))
    fail(Error::corrupt,"volume file exceeds its paired range geometry");
  if(writable && !owner->ranges)fail(Error::invalid_operation,"paired volume file requires a qualified range provider");
  const auto offset=image_start(selected);
  const auto visible=end>offset?(std::min)(bytes,end-offset):0;
  auto image=std::make_shared<Region>(owner,offset,bytes,visible);
  Regions regions{head,image,advice,selected,{}};
  if(writable) {
    image->fixed_extent.store(image->allocation_extent(),std::memory_order_release);
    auto spare=std::make_shared<Region>(owner,offset==image_offset?image_offset+bytes:image_offset,bytes,0);
    const auto recover_spare=spare->allocation_extent()!=0;
    auto catalog=has_catalog?
        std::make_shared<CatalogRanges>(owner,advice,selected.volume_identity,geometry,end):nullptr;
    regions.reclaimer=std::make_shared<detail::NativeVolumeFileReclaimer>(head,image,std::move(spare),recover_spare,
        std::move(catalog));
  } else {
    owner->pin_reader();
  }
  if(!selected.sealed_range) {
    if(writable)regions.image=Region::pin_image(image);
    return regions;
  }
  const auto& sealed=*selected.sealed_range;
  const auto base_bytes=sealed.base_bytes,indexed_end=sealed.indexed_end,tail_prefix=sealed.tail_prefix_bytes();
  const auto present=(std::min)(visible,image->extent());
  if(present<base_bytes+tail_prefix)
    fail(Error::corrupt,"sealed image components are outside the selected file range");
  const auto contract=image->contract();
  if(writable && (!valid_store_io_contract(contract) || base_bytes%contract.write_failure_unit_bytes))
    fail(Error::invalid_operation,"sealed component alignment exceeds the current backing contract");
  const auto tail_capacity=(std::min)(bytes-base_bytes,tail_prefix+(bytes-indexed_end));
  auto pin=Region::pin_image(image);
  auto base=Region::slice(image,0,base_bytes,base_bytes,pin);
  auto tail=Region::slice(image,base_bytes,tail_capacity,(std::min)(tail_capacity,present-base_bytes),std::move(pin));
  regions.image=NativeHybridBacking::open(std::move(base),std::move(tail),selected.image_identity,bytes,bytes);
  return regions;
}
NativeFileSession NativeVolumeFile::create(std::shared_ptr<StoreByteIo> empty,StoreIdentity volume,
    StoreIdentity image,PagedStoreLimits limits,StoreCompressionOptions foreground,
    NativeDispositionPolicy disposition,std::optional<NativeVolumeRootMetadata> root) {
  return create_regions(new_regions(std::move(empty),volume,limits),volume,image,limits,
      foreground,disposition,std::move(root));
}
NativeFileSession NativeVolumeFile::create_dense(std::shared_ptr<StoreByteIo> empty,
    std::uint64_t physical_limit,StoreIdentity volume,StoreIdentity image,PagedStoreLimits limits,
    StoreCompressionOptions foreground,NativeDispositionPolicy disposition,
    std::optional<NativeVolumeRootMetadata> root,NativeDenseAdvicePolicy advice) {
  return create_regions(new_regions(std::move(empty),volume,limits,physical_limit),volume,image,limits,
      foreground,disposition,std::move(root),advice);
}
NativeFileSession NativeVolumeFile::create_regions(Regions region,StoreIdentity volume,StoreIdentity image,
    PagedStoreLimits limits,StoreCompressionOptions foreground,NativeDispositionPolicy disposition,
    std::optional<NativeVolumeRootMetadata> root,NativeDenseAdvicePolicy advice) {
  const bool defer=advice!=NativeDenseAdvicePolicy::eager && static_cast<const Region&>(*region.advice).owner->dense_file;
  auto session=NativeFileSession::create_indexed_volume(std::move(region.head),volume,std::move(region.image),
      image,limits,foreground,disposition,std::move(root),region.selection.placement,
      NativeIndexedDataLayout::inline_small_files);
  if(defer)session.defer_dense_advice(std::move(region.advice),0,advice);
  else session.create_budgeted_optimization_area(std::move(region.advice));
  region.configure_catalog(session);
  session.bind_persistent_reclamation(std::move(region.reclaimer));
  return session;
}
NativeFileSession NativeVolumeFile::resume(std::shared_ptr<StoreByteIo> existing,
    std::optional<StoreIdentity> expected,StoreCompressionOptions foreground,NativeDispositionPolicy disposition,
    const std::function<StoreIdentity()>& startup_repair_identity,NativeDenseAdvicePolicy advice) {
  return resume_regions(open_regions(std::move(existing),true,expected),foreground,disposition,startup_repair_identity,{},{},advice);
}
NativeFileSession NativeVolumeFile::resume_regions(Regions region,StoreCompressionOptions foreground,
    NativeDispositionPolicy disposition,const std::function<StoreIdentity()>& startup_repair_identity,
    const detail::IndexedReopenAdmission& admission,const std::function<void(StoreIdentity)>& retain_verified,
    NativeDenseAdvicePolicy advice) {
  const auto& selected=region.selection;
  auto* const dense=static_cast<const Region&>(*region.head).owner->dense_file;
  NativeStartupRepairProvider target;
  if(region.reclaimer && startup_repair_identity)
    target=[&](const auto& authority){return region.reclaimer->startup_repair_image(authority,startup_repair_identity);};
  auto session=NativeFileSession::resume_volume_impl(std::move(region.head),selected.volume_identity,
      selected.epoch,region.resolver(),foreground,disposition,true,target,admission,retain_verified);
  if(region.reclaimer)region.reclaimer->adopt_startup_repair(selected,session.volume_info().selection);
  auto& area=static_cast<Region&>(*region.advice);
  if(dense && advice!=NativeDenseAdvicePolicy::eager && !area.allocation_extent()) {
    // Unmapped does not distinguish intentional absence from lost optional
    // history across owners. Reestablish a conservative current-input floor.
    area.fixed_extent.store(0,std::memory_order_release);
    session.defer_dense_advice(std::move(region.advice),session.workload_info().committed_input_bytes,advice);
  }else if(const auto sequence=region.advice_sequence())
    session.resume_budgeted_optimization_area(std::move(region.advice),sequence);
  if(dense)dense->finish_reopen();
  region.configure_catalog(session);
  session.bind_persistent_reclamation(std::move(region.reclaimer));
  return session;
}
NativeVolumeHeadView NativeVolumeFile::inspect(std::shared_ptr<StoreByteIo> existing,
    std::optional<StoreIdentity> expected) {
  return inspect_recovery(std::move(existing),expected).view;
}
NativeVolumeHeadView NativeVolumeFile::inspect(const std::filesystem::path& path,std::optional<StoreIdentity> expected) {
  return inspect_recovery(path,expected).view;
}
void detail::PagedPhysicalInspection::visit_dense_volume_roots(std::shared_ptr<StoreByteIo> backing,
    const DenseRootVisitor& visitor) {
  const auto regions=NativeVolumeFile::open_regions(std::move(backing),false,{},true);
  const auto owner=static_cast<const NativeVolumeFile::Region&>(*regions.head).owner;
  const auto* dense=owner->dense_file;
  if(!dense || dense->read_only_allocation_health()!=NativePackedAllocationHealth::settled)
    fail(Error::invalid_operation,"volume root inspection requires a settled dense allocation map");
  dense->verify_read_allocation();
  const auto end=owner->backing->extent();
  const auto volume=regions.selection.volume_identity;
  std::optional<NativeVolumeSelection> alternate;
  const auto selected=NativeVolumeHeadView::inspect_selector_impl(*regions.head,volume,false,&alternate);
  if(selected.selection!=regions.selection)
    fail(Error::storage_failure,"volume selection changed during root inspection");
  if(!paired_volume_file(selected.selection.placement) || selected.selection.sealed_range ||
      (alternate && alternate->sealed_range))
    fail(Error::invalid_operation,"volume root inspection requires ordinary paired images");
  const auto check_mapping=[&](std::uint64_t offset,std::uint64_t bytes) {
    const auto begin=offset-offset%kStoreCommitUnit;
    const auto rounded_end=(offset+bytes+kStoreCommitUnit-1)/kStoreCommitUnit*kStoreCommitUnit;
    if(dense->mapped_bytes(begin,rounded_end-begin)!=rounded_end-begin)
      fail(Error::corrupt,"published root references an unmapped window");
  };
  const auto scan=[&](const NativeVolumeSelection& selection,std::shared_ptr<StoreByteIo> region,bool current) {
    const DensePublishedImage image{selection,image_start(selection),current};
    const auto snapshot=NativeVolumeHeadView::open_bound_image(selection,std::move(region),true);
    snapshot.verify_all();
    bool checked_controls=false;
    visit_published_roots(snapshot,[&](const auto& root,const auto& record) {
      if(!checked_controls) {
        check_mapping(image.logical_begin,root.layout.root_region_bytes);
        checked_controls=true;
      }
      visit_record_ranges(record,[&](auto offset,auto bytes){check_mapping(image.logical_begin+offset,bytes);});
      visitor(image,root,record);
    });
  };
  scan(selected.selection,regions.image,true);
  if(alternate) {
    const auto begin=image_start(*alternate),capacity=alternate->storage.maximum_physical_bytes;
    const auto visible=end>begin?(std::min)(capacity,end-begin):0;
    scan(*alternate,std::make_shared<NativeVolumeFile::Region>(owner,begin,capacity,visible),false);
  }
  std::optional<NativeVolumeSelection> rechecked_alternate;
  const auto rechecked=NativeVolumeHeadView::inspect_selector_impl(*regions.head,volume,false,&rechecked_alternate);
  if(rechecked.selection!=selected.selection || rechecked.degraded!=selected.degraded ||
      rechecked_alternate!=alternate || owner->backing->extent()!=end)
    fail(Error::storage_failure,"published volume roots changed during inspection");
  dense->verify_read_allocation();
  owner->physical->verify_backing();
}
NativeVolumeFileInspection NativeVolumeFile::inspect_recovery(std::shared_ptr<StoreByteIo> existing,
    std::optional<StoreIdentity> expected) {
  return inspect_regions(open_regions(std::move(existing),false,expected));
}
NativeVolumeFileInspection NativeVolumeFile::inspect_regions(Regions region) {
  const auto owner=static_cast<const Region&>(*region.head).owner;
  auto view=NativeVolumeHeadView::open_indexed_recovery(
      std::move(region.head),region.selection.volume_identity,region.resolver());
  return {std::move(view),owner->dense_file?owner->dense_file->read_only_allocation_health():std::nullopt};
}
NativeVolumeFileInspection NativeVolumeFile::inspect_recovery(const std::filesystem::path& path,
    std::optional<StoreIdentity> expected) {
  auto file=ReadOnlyFile::open(path);
  file.lock_shared_nonblocking();
  return inspect_recovery_pinned(std::move(file),expected);
}
NativeVolumeFileInspection NativeVolumeFile::inspect_recovery_pinned(ReadOnlyFile file,
    std::optional<StoreIdentity> expected) {
  const auto source=detail::read_pinned_store_file(std::move(file),maximum_file_bytes);
  auto inspected=inspect_recovery(source,expected);
  source->verify_backing();
  return inspected;
}
NativeVolumeFileInspection detail::ClassifiedNativeInspection::open(ReadOnlyFile file, bool dense) {
  const auto backing=detail::read_pinned_store_file(std::move(file),maximum_file_bytes);
  auto inspection=NativeVolumeFile::inspect_regions(NativeVolumeFile::open_regions(backing,false,{},false,dense));
  backing->verify_backing();
  return inspection;
}
struct NativeVolumeFile::RecoveryFile::Impl {
  std::shared_ptr<Owner> owner;
  NativeVolumeSelection selection;
  NativeFilesystemSnapshot snapshot;
  NativeFileInfo file;
};
NativeVolumeFile::RecoveryFile::RecoveryFile() noexcept=default;
NativeVolumeFile::RecoveryFile::RecoveryFile(std::unique_ptr<Impl> impl) noexcept:impl_(std::move(impl)) {}
NativeVolumeFile::RecoveryFile::RecoveryFile(RecoveryFile&&) noexcept=default;
NativeVolumeFile::RecoveryFile& NativeVolumeFile::RecoveryFile::operator=(RecoveryFile&&) noexcept=default;
NativeVolumeFile::RecoveryFile::~RecoveryFile()=default;
bool NativeVolumeFile::RecoveryFile::empty() const noexcept {return !impl_;}
const NativeFileInfo& NativeVolumeFile::RecoveryFile::entry() const {
  if(empty())fail(Error::invalid_operation,"empty native recovery file");
  return impl_->file;
}
std::vector<std::byte> NativeVolumeFile::RecoveryFile::read(std::uint64_t offset,std::uint32_t bytes) const {
  const auto inode=entry().inode;
  return impl_->snapshot.read_inode(inode,offset,bytes);
}
void NativeVolumeFile::RecoveryFile::verify_source() const {
  if(empty())fail(Error::invalid_operation,"empty native recovery file");
  const auto& owner=impl_->owner;
  owner->physical->verify_backing();
  if(owner->dense_file)owner->dense_file->verify_read_allocation();
  auto current=open_ranges(owner,impl_->selection.volume_identity);
  if(current.selection!=impl_->selection)
    fail(Error::storage_failure,"native recovery selector changed");
  auto observed=NativeVolumeHeadView::open_bound_image(current.selection,std::move(current.image),true);
  if(!impl_->snapshot.matches_indexed_checkpoint(observed))
    fail(Error::storage_failure,"native recovery image checkpoint changed");
  owner->physical->verify_backing();
}
NativeVolumeFile::RecoveryFile NativeVolumeFile::open_recovery_file(std::shared_ptr<StoreByteIo> existing,
    std::string_view path,NativeRecoveryScope scope,std::optional<StoreIdentity> expected) {
  if(scope!=NativeRecoveryScope::whole_image && scope!=NativeRecoveryScope::selected_file)
    fail(Error::invalid_operation,"invalid native recovery scope");
  auto region=open_regions(std::move(existing),false,expected,true);
  auto owner=static_cast<const Region&>(*region.head).owner;
  auto snapshot=NativeVolumeHeadView::open_bound_image(region.selection,std::move(region.image),true);
  if(scope==NativeRecoveryScope::whole_image)snapshot.verify_all();
  auto entry=snapshot.stat(path);
  if(entry.directory)fail(Error::is_directory,"cannot extract a native directory");
  owner->physical->verify_backing();
  return RecoveryFile(std::make_unique<RecoveryFile::Impl>(std::move(owner),region.selection,std::move(snapshot),
      std::move(entry)));
}
NativeVolumeFile::RecoveryFile NativeVolumeFile::open_recovery_file(const std::filesystem::path& volume,
    std::string_view path,NativeRecoveryScope scope,std::optional<StoreIdentity> expected) {
  return open_recovery_file(detail::read_store_file(volume,maximum_file_bytes),path,scope,expected);
}
#ifdef _WIN32
namespace {
std::uint64_t new_volume_file_limit(StoreIoContract contract,PagedStoreLimits limits,
    std::optional<std::uint64_t> dense_physical_limit={}) {
  check_image_capacity(limits.maximum_physical_bytes,Error::invalid_operation);
  if(dense_physical_limit) {
    if(!valid_store_io_contract(contract) || contract.isolated_range_reclamation ||
        *dense_physical_limit<5*kStoreCommitUnit || *dense_physical_limit>maximum_file_bytes)
      fail(Error::invalid_operation,"dense creation requires a qualified ordinary file and physical limit");
    (void)paired_file_geometry(limits.maximum_physical_bytes,true,Error::invalid_operation);
    return *dense_physical_limit;
  }
  const auto bytes=limits.maximum_physical_bytes;
  return contract.isolated_range_reclamation?
      paired_file_geometry(bytes,true,Error::invalid_operation).file_end:image_offset+bytes;
}
}
std::shared_ptr<StoreByteIo> NativeVolumeFile::create_backing(const std::filesystem::path& path,StoreIoContract contract,
    PagedStoreLimits limits,std::wstring_view expected_volume,std::optional<std::uint64_t> dense_physical_limit) {
  return detail::new_volume_file(path,contract,new_volume_file_limit(contract,limits,dense_physical_limit),expected_volume);
}
std::shared_ptr<StoreByteIo> NativeVolumeFile::reopen_backing(const std::filesystem::path& path,StoreIoContract contract,
    std::wstring_view expected_volume) {
  return detail::reopen_volume_file(path,contract,maximum_file_bytes,expected_volume);
}
NativeFileSession NativeVolumeFile::create(const std::filesystem::path& path,StoreIoContract contract,StoreIdentity volume,
    StoreIdentity image,PagedStoreLimits limits,StoreCompressionOptions foreground,
    NativeDispositionPolicy disposition,std::optional<NativeVolumeRootMetadata> root) {
  const auto limit=new_volume_file_limit(contract,limits);
  detail::admit_named_volume_creation(volume,image,foreground,disposition,root?&*root:nullptr,NativeDenseAdvicePolicy::eager);
  return create(detail::new_volume_file(path,contract,limit),volume,image,limits,foreground,disposition,std::move(root));
}
NativeFileSession NativeVolumeFile::create_dense(const std::filesystem::path& path,StoreIoContract contract,
    std::uint64_t physical_limit,StoreIdentity volume,StoreIdentity image,PagedStoreLimits limits,
    StoreCompressionOptions foreground,NativeDispositionPolicy disposition,std::optional<NativeVolumeRootMetadata> root,
    NativeDenseAdvicePolicy advice) {
  const auto limit=new_volume_file_limit(contract,limits,physical_limit);
  detail::admit_named_volume_creation(volume,image,foreground,disposition,root?&*root:nullptr,advice);
  return create_dense(detail::new_volume_file(path,contract,limit),physical_limit,volume,image,limits,
      foreground,disposition,std::move(root),advice);
}
NativeFileSession NativeVolumeFile::resume(const std::filesystem::path& path,StoreIoContract contract,
    std::optional<StoreIdentity> expected,StoreCompressionOptions foreground,NativeDispositionPolicy disposition,
    NativeDenseAdvicePolicy advice) {
  return resume(reopen_backing(path,contract),expected,foreground,disposition,{},advice);
}
#endif
} // namespace flitzfs
