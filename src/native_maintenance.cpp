#include "flitzfs/native_maintenance.hpp"
#include "flitzfs/native_session.hpp"
#include "flitzfs/gpu_anchor_match.hpp"
#include "native_group_codec.hpp"
#include "native_group_ordinal.hpp"
#include "native_maintenance_source.hpp"
#include "optimization_feature_wire.hpp"
#include "record_digest.hpp"
#include "store_codec.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <deque>
#include <limits>
#include <map>
#include <set>
namespace flitzfs {
namespace {
using Digest=detail::Digest;using Phase=NativeMaintenancePhase;using Defer=NativeMaintenanceDeferral;
using ContentLookup=detail::IndexedContentLookup;
constexpr std::uint64_t million=1000000,fixed_scratch=16ULL*kNativeExtentBytes,member_scratch=8ULL*kNativeExtentBytes;
constexpr unsigned positional_bands=8;
constexpr unsigned fragment_band=kCoherenceBandCount;
constexpr unsigned ordinal_lane_band=fragment_band+1;
constexpr std::uint64_t yield_scale=1024;

std::size_t discovery_family(unsigned band) noexcept {
  if(band<positional_bands)return 0;
  if(band<kCoherenceMaskedBand)return 1;
  if(band<kCoherenceModularBand)return 2;
  return band==ordinal_lane_band?5:band==fragment_band?4:3;
}
constexpr std::size_t xor_reference_tiles=8,xor_planes=8;
using XorReferencePlane=std::array<std::uint64_t,anchor_match::xor_plane_bytes/sizeof(std::uint64_t)>;
using XorReferenceSample=std::array<XorReferencePlane,xor_reference_tiles*xor_planes>;
using XorReferenceOrder=std::array<std::uint64_t,3>;
static_assert(kOptimizationGroupBands==positional_bands+detail::kNativeGroupShiftFeatures);
static_assert(kOptimizationGroupBands<=(std::numeric_limits<std::uint32_t>::max)());
static_assert(std::tuple_size_v<detail::NativeGroupDeltaSignatures> == kCoherenceModularWidths);
// Charge extra history for its retained entry, bucket membership, and the
// overlapping controller, publisher and verifier copies of checkpoint rows.
constexpr auto packing_index_scratch=sizeof(detail::NativePackingSketch)+128+
    std::tuple_size_v<detail::NativePackingSketch>*sizeof(std::pair<std::pair<unsigned,std::uint64_t>,std::uint64_t>);
constexpr auto fragment_lanes=std::tuple_size_v<detail::NativePackingSketch>;
constexpr auto minimum_pack_extension_bytes=detail::kPagedStoreCheckpointWriteBytes/2;
// Sorted postings cover one current window and its funded representatives.
// The rare-key filter bounds the per-seed counters and each seed can add
// one pair to the existing candidate order.
constexpr std::uint64_t fragment_nomination_scratch=
    (kOptimizationGroupRepresentatives+kNativeMaxDirtyExtents)*packing_index_scratch+
    fragment_lanes*fragment_lanes*96+kNativeMaxDirtyExtents*192;
constexpr auto representative_scratch=8*(sizeof(OptimizationGroupFeature)+sizeof(OptimizationGroupProjection)+
    sizeof(detail::CoherenceScanKeys)+sizeof(std::optional<XorReferenceSample>))+packing_index_scratch;
static_assert(kOptimizationGroupRepresentatives>kNativeMaxDirtyExtents);
struct GroupMemoryBudget {std::size_t members=0,representatives=0;};
GroupMemoryBudget group_memory_budget(const detail::MaintenanceResources& resources,bool indexed,
    bool sections=false,bool packing=false,bool assembled_prefix=false) noexcept {
  const bool prefixed=sections && store_zstd_available();
  const auto packing_scratch=2*kNativeExtentBytes+kNativeMaxDirtyExtents*packing_index_scratch;
  const auto scratch=fixed_scratch+(indexed?detail::kNativeGroupAnchorIndexBytes:0)+(packing?packing_scratch:0)+
      (prefixed?(std::max)(detail::kStorePrefixEncoderMemoryCap+kNativeExtentBytes,detail::kStoreDecoderMemoryCap):0);
  if(resources.memory_allowance<=scratch)return {};
  const auto available=resources.memory_allowance-scratch;
  // A complete CPU or AMD search window can retain a packed candidate and
  // its proposed index edits while the foreground continues.
  // Prefix funding covers the staged member alternative and its encoded
  // replacement. A sparse compatible family consumes that staged input
  // during pricing; it never clones a complete alternate mutation batch.
  const auto member_bytes=member_scratch+(packing?kNativeExtentBytes:0)+
      (sections?4*kNativeExtentBytes:0)+(prefixed?2*kNativeExtentBytes:0)+
      (assembled_prefix?2*kNativeExtentBytes:0);
  if(available<2*member_bytes)return {};
  const auto extra=indexed?(std::min)(std::uint64_t{kOptimizationGroupRepresentatives-kNativeMaxDirtyExtents},
      (available-2*member_bytes)/representative_scratch):0;
  const auto funded=(available-extra*representative_scratch)/member_bytes;
  // Indexed batches retain several independently bounded transactions.
  // The flat writer still cannot operate beyond its complete namespace.
  const auto limit=indexed?std::uint64_t{(std::numeric_limits<std::size_t>::max)()}:
      std::uint64_t{kNativeMaxExtents};
  const auto members=static_cast<std::size_t>((std::min)(funded,limit));
  return {members,indexed?(std::min)(members,kNativeMaxDirtyExtents)+static_cast<std::size_t>(extra):0};
}
constexpr auto checkpoint_window_samples=kOptimizationGroupScanInputBytes/(2*kNativeExtentBytes);
std::uint64_t fraction(std::uint64_t total,std::uint64_t ppm) noexcept {
  return total/million*ppm+total%million*ppm/million;
}
std::uint64_t add(std::uint64_t a,std::uint64_t b) noexcept {
  return b>(std::numeric_limits<std::uint64_t>::max)()-a?(std::numeric_limits<std::uint64_t>::max)():a+b;
}
bool indexed_member_candidate(const NativeContentToken& token) noexcept {
  return !token.grouped || token.packed_slice;
}
std::uint64_t word(std::span<const std::byte> bytes) noexcept {
  std::uint64_t result=0;for(unsigned i=0;i<8;++i)result|=std::uint64_t(std::to_integer<unsigned>(bytes[i]))<<(8*i);return result;
}
OptimizationXorSignatures sample_xor_signatures(std::span<const std::byte> extent) {
  constexpr std::size_t samples=16,sample_bytes=64;
  constexpr auto spacing=kNativeExtentBytes/samples;
  std::array<std::byte,samples*sample_bytes> sampled{},masked{};
  for(std::size_t i=0;i<samples;++i)
    std::ranges::copy(extent.subspan(i*spacing,sample_bytes),sampled.begin()+i*sample_bytes);
  OptimizationXorSignatures signatures{};
  for(unsigned pair=0;pair<signatures.size();++pair) {
    const auto keep=static_cast<std::byte>(255U^(3U<<(pair*2)));
    std::ranges::transform(sampled,masked.begin(),[keep](auto value){return value&keep;});
    if(std::ranges::any_of(masked,[first=masked.front()](auto value){return value!=first;}))
      signatures[pair]=word(detail::record_digest(masked));
  }
  return signatures;
}
XorReferenceSample sample_xor_reference(std::span<const std::byte> extent) {
  XorReferenceSample observations{};
  constexpr auto tile_bytes=anchor_match::xor_tile_bytes;
  constexpr auto spacing=kNativeExtentBytes/(tile_bytes*xor_reference_tiles);
  static_assert(kNativeExtentBytes%(tile_bytes*xor_reference_tiles)==0 && spacing%2==0);
  for(std::size_t i=0;i<xor_reference_tiles;++i) {
    // Sample a complete tile in each stratum, away from the even tiles used
    // in the discovery signature.
    const auto index=i*spacing+2*((i*7)%(spacing/2))+1;
    const auto tile=extent.subspan(index*tile_bytes,tile_bytes);
    for(std::size_t segment=0;segment<anchor_match::xor_plane_bytes;++segment) {
      const auto bytes=word(tile.subspan(segment*8,8));
      for(unsigned bit=0;bit<xor_planes;++bit) {
        const auto plane=detail::native_xor_plane_byte(bytes,bit);
        observations[i*xor_planes+bit][segment/8]|=std::uint64_t(plane)<<(8*(segment%8));
      }
    }
  }
  return observations;
}
std::uint32_t sampled_xor_cost(const XorReferenceSample& member,const XorReferenceSample& base) noexcept {
  using namespace anchor_match;
  std::uint32_t dense=xor_reference_tiles,sparse=xor_reference_tiles;
  for(std::size_t tile=0;tile<xor_reference_tiles;++tile) {
    std::uint32_t active=0;
    for(std::size_t bit=0;bit<xor_planes;++bit) {
      const auto plane=tile*xor_planes+bit;
      const auto& a=member[plane];const auto& b=base[plane];
      std::uint32_t ones=0;
      for(std::size_t w=0;w<a.size();++w)ones+=static_cast<std::uint32_t>(std::popcount(a[w]^b[w]));
      if(!ones)continue;
      ++active;
      const auto descriptor=sparse_xor_descriptor(ones);
      sparse+=descriptor==sparse_plane_dense?xor_plane_bytes:1+(descriptor&~sparse_plane_inverse);
    }
    dense+=active*xor_plane_bytes;
    sparse+=active!=0; // Sparse tiles carry a second mask when any plane differs.
  }
  return (std::min)(dense,sparse);
}
bool usable_indexed_band(unsigned band,std::uint64_t fingerprint) {
  if(band>=positional_bands)return fingerprint!=0;
  static const auto zero_band=word(detail::record_digest(std::array<std::byte,kNativeExtentBytes/positional_bands>{}));
  return fingerprint!=zero_band;
}
void append(std::vector<std::byte>& bytes,std::uint64_t value) {
  std::array<std::byte,sizeof(value)> encoded;
  for(std::size_t i=0;i<encoded.size();++i)encoded[i]=static_cast<std::byte>(value>>(8*i));
  bytes.insert(bytes.end(),encoded.begin(),encoded.end());
}
}
std::optional<std::uint64_t> detail::maintenance_memory_allowance(
    const NativeMaintenanceObservation& observed,const NativeMaintenancePolicy& policy) noexcept {
  if(!observed.physical_total || observed.physical_available>observed.physical_total ||
      !observed.commit_limit || observed.commit_available>observed.commit_limit ||
      !policy.memory_share_divisor)return {};
  const auto physical_reserve=observed.physical_total/16,commit_reserve=observed.commit_limit/16;
  const auto physical=observed.physical_available>physical_reserve?observed.physical_available-physical_reserve:0;
  const auto commit=observed.commit_available>commit_reserve?observed.commit_available-commit_reserve:0;
  return (std::min)(physical,commit)/policy.memory_share_divisor;
}
std::optional<detail::MaintenanceResources> detail::maintenance_resources(
    const NativeMaintenanceObservation& observed,std::uint64_t now_ms,const NativeMaintenancePolicy& policy) noexcept {
  if(!observed.valid || observed.captured_ms>now_ms || now_ms-observed.captured_ms>policy.maximum_age_ms ||
      !observed.cpu_total_ticks || observed.cpu_busy_ticks>observed.cpu_total_ticks || !observed.cpu_window_ms ||
      observed.cpu_window_ms>policy.maximum_cpu_window_ms || observed.cpu_window_ms>observed.captured_ms)return {};
  const auto memory=maintenance_memory_allowance(observed,policy);
  if(!memory)return {};
  return MaintenanceResources{*memory,
      observed.cpu_busy_ticks>fraction(observed.cpu_total_ticks,policy.maximum_cpu_busy_ppm)};
}
std::size_t detail::maintenance_group_member_limit(const MaintenanceResources& resources,bool indexed) noexcept {
  return group_memory_budget(resources,indexed).members;
}
std::optional<std::uint32_t> detail::coherence_primary_band(
    const std::array<std::uint64_t,kOptimizationGroupBands>& bands) {
  for(std::uint32_t band=0;band<bands.size();++band)
    if(bands[band] && usable_indexed_band(band,bands[band]))return band;
  return {};
}
std::optional<std::uint32_t> detail::coherence_shift_band(
    const std::array<std::uint64_t,kOptimizationGroupBands>& bands) noexcept {
  std::optional<std::uint32_t> selected;
  for(std::uint32_t band=positional_bands;band<bands.size();++band) {
    if(bands[band] && (!selected || bands[band]<bands[*selected]))selected=band;
  }
  return selected;
}
struct NativeGroupMaintenance::Impl {
  struct Feature {
    NativeContentToken token;
    Digest content{};
    std::array<std::uint64_t,kOptimizationGroupBands> bands{};
    OptimizationXorSignatures projections{};
    detail::NativeGroupDeltaSignatures deltas{};
    detail::NativePackingSketch packing{};
    bool projected=false,deltas_sampled=false,measured=false,packing_assigned=false;
    std::optional<XorReferenceSample> reference_sample{};
  };
  struct GroupTrial {
    std::uint64_t incumbent_bytes=0;
    std::size_t family=0;
  };
  struct StagedGroup {
    NativeFilesystemWriter::SharedBaseWork work;
    std::vector<std::uint64_t> ids;
    std::optional<Digest> sampled_key;
    std::size_t member_count,search_members;
    GroupTrial trial;
  };
  using Band=std::pair<unsigned,std::uint64_t>;
  using PackingPosting=std::pair<Band,std::uint64_t>;
  struct Bucket {
    std::vector<std::uint64_t> ids;
    std::uint64_t incumbent_bytes=0;
    bool compare_packed_pair=false;
  };
  struct Candidate {
    Band band;
    std::uint64_t score=0;
    std::size_t members=0;
  };
  struct OrdinalObservation {
    std::uint64_t object,revision;
    Digest content;
    detail::NativeOrdinalLaneKeys keys;
  };
  struct OrdinalRun {std::size_t first,last;std::uint64_t bytes;};
  // Worst-case current or retained keys, sorted postings, candidate-run capacity,
  // disjoint cluster membership and retained vector growth. No catalog I/O.
  static constexpr std::uint64_t ordinal_sample_charge=2*sizeof(OrdinalObservation)+
      detail::kNativeOrdinalCompositeCount*(sizeof(PackingPosting)+sizeof(OrdinalRun))+
      4*sizeof(std::uint64_t)+2*sizeof(Candidate)+256;
  std::weak_ptr<detail::NativeMaintenanceSource> source;
  // Nonempty only for the private detached-carrier path. The borrowed
  // writer is held by the enclosing synchronous FixedFileCarrier operation.
  std::shared_ptr<detail::NativeMaintenanceSource> detached_owner;
  bool detached_terminal=false;
  std::shared_ptr<const void> reservation;
  NativeMaintenancePolicy policy;NativeMaintenanceProgress state;
  const bool automatic_compression;
  // Each discovery family starts with the same neutral prior.
  // Update only from settled indexed trials under the existing work grant.
  std::array<std::uint64_t,6> yield_by_family{
      yield_scale/2,yield_scale/2,yield_scale/2,yield_scale/2,yield_scale/2,yield_scale/2};
  GroupTrial group_trial;
  Phase phase=Phase::idle;StoreIdentity image{};NativeExtentSelection cursor{};
  bool first=true,stopped=false;unsigned pending_history=0;
  std::uint64_t scan_sequence=0,completed_sequence=0;
  // Checked lookup pages follow successive samples of the same checkpoint.
  std::shared_ptr<detail::PagedReadMetadata> sampling_metadata;
  std::uint64_t checkpoint_samples=0;
  bool checkpoint_loaded=false,checkpoint_due=false,checkpoint_unavailable=false,scan_revisit=false;
  std::array<NativeExtentSelection,kNativeMaxDirtyExtents> updates{};
  std::size_t update_count=0,next_update=0;
  bool updates_need_sweep=false;
  bool prefer_coherence=true;
  std::array<bool,kStoreMaxObjects+1> seen{};
  std::map<std::uint64_t,Feature> features;
  // Indexed discovery retains only a window and a bounded set of prior
  // representatives. Neither owns a namespace snapshot or decoded bytes.
  std::map<std::uint64_t,Feature> representatives;
  // A relocated sample can rejoin discovery only after a live token lookup.
  std::map<std::uint64_t,Feature> relocated_samples;
  bool extent_scan_exhausted=false;
  std::optional<NativeExtentSelection> refresh_base;
  std::map<Band,Bucket> buckets;
  std::vector<Candidate> candidate_order;
  std::size_t candidate_index=0,band_offset=0;
  std::vector<OrdinalObservation> ordinal_observations,ordinal_history;
  std::vector<Candidate> ordinal_order;
  std::size_t ordinal_index=0,ordinal_grant=0,ordinal_history_grant=0;
  bool defer_ordinal_publication=false,ordinal_prior_match_seen=false;

  std::uint64_t coherence_after=0,coherence_binding=0;
  std::optional<std::uint64_t> census_failed_binding,census_demand_binding;
  std::uint64_t census_empty_queries=0;
  struct CatalogOpportunity {
    const NativeCatalogQueryObserver* observer;
    std::size_t maximum_ids;
    bool construct;
  };
  std::uint64_t packing_after=0,affinity_pack_after=0;
  struct PackingWindow {
    std::vector<PackingPosting> postings;
    std::vector<std::pair<std::uint32_t,std::uint64_t>> prior_sizes;
  };
  struct PackingAffinityIndex {
    std::vector<PackingPosting> postings;
    std::uint32_t minimum_bytes=kNativeExtentBytes;
  };
  std::optional<PackingWindow> packing_window;
  std::optional<PackingAffinityIndex> affinity_index;
  unsigned coherence_query=0;
  struct CoherenceAlternateProbe {Band key;std::uint64_t generation,after=0;};
  std::optional<CoherenceAlternateProbe> coherence_alternate;
  // Zero means a normal immutable-content attempt. A nonzero value
  // records the selected generation of one checked equal-allocation tie.
  // The FIFO owns iterators, not duplicate 32-byte candidate keys.
  using AttemptHistory=std::map<Digest,std::uint64_t>;
  AttemptHistory attempted;std::deque<AttemptHistory::iterator> attempted_order;
  std::optional<NativeFilesystemWriter::SharedBaseWork> work;
  std::deque<StagedGroup> staged_groups;
  std::set<std::uint64_t> staged_objects;
  std::set<std::uint64_t> deferred_batch_objects;
  std::size_t staged_extents=0,staged_search_members=0;
  std::size_t staged_scan_extents=0;
  bool work_batched=false,batch_draining=false;
  bool fragments_admitted=false;
  bool work_sampled_retry=false;
  std::optional<Digest> work_sampled_key;
  Digest work_key{};std::size_t work_members=0;
  bool work_price_retry=false;
  Digest prospective_key{};
  std::vector<std::uint64_t> work_ids;
  std::uint64_t last_observation=0,last_capture=0,tokens=1000000,debt=0,predicted=1000000;
  std::uint64_t floor_generation=0;
  explicit Impl(const std::shared_ptr<detail::NativeMaintenanceSource>& s,NativeMaintenancePolicy p)
      :source(s),policy(p),automatic_compression(s->automatic_compression){}
  ~Impl(){discard_catalog_census();cancel_coherence_work();}
  void discard_catalog_census() noexcept {
    if(!policy.catalog_census_maximum_ids)return;
    if(const auto owner=source.lock();owner && owner->coherence && owner->coherence->key_census_bytes()) {
      owner->coherence->discard_key_census();
      census_empty_queries=0;
    }
  }
  void cancel_coherence_work() noexcept {
    if(const auto owner=source.lock())owner->cancel_coherence_work();
  }
  bool can_skip_at_floor(const detail::NativeMaintenanceSource& owner) const noexcept {
    return policy.skip_groups_at_compacted_floor && phase==Phase::idle && !active_group() &&
        !owner.coherence && !owner.coherence_writer && !owner.coherence_storage && !owner.scan_funded();
  }
  bool discovery_pending(const NativeFilesystemWriter& writer,const detail::NativeMaintenanceSource& owner,
      StoreIdentity image_id) const noexcept {
    const auto generation=writer.recompression_generation();
    if(owner.group_append_shortfall(image_id,generation))return false;
    if(image==image_id && floor_generation && floor_generation==generation && can_skip_at_floor(owner))return false;
    return active_group() || (checkpoint_due && owner.scan_funded()) || phase!=Phase::idle ||
        (writer.maintenance_has_candidates() &&
        (image!=image_id || completed_sequence!=writer.maintenance_content_sequence() || new_coherence(owner,image_id)));
  }
  void discard_ordinal_window() noexcept {
    if(!ordinal_grant && !ordinal_observations.capacity() && !ordinal_order.capacity())return;
    std::vector<OrdinalObservation>{}.swap(ordinal_observations);
    std::vector<Candidate>{}.swap(ordinal_order);
    for(auto it=buckets.lower_bound({ordinal_lane_band,0});it!=buckets.end() && it->first.first==ordinal_lane_band;)
      it=buckets.erase(it);
    ordinal_index=ordinal_grant=0;
  }
  void discard_ordinal_lanes() noexcept {
    discard_ordinal_window();
    std::vector<OrdinalObservation>{}.swap(ordinal_history);
    ordinal_history_grant=0;ordinal_prior_match_seen=false;
  }
  void set_ordinal_grant(std::size_t grant,std::size_t history=0) noexcept {
    if(!grant || ordinal_observations.capacity()>grant || ordinal_history.capacity()>history)
      discard_ordinal_lanes();
    ordinal_grant=grant;ordinal_history_grant=history;
    if(!history)ordinal_prior_match_seen=false;
  }
  void discard_optional_hints() noexcept {
    discard_ordinal_lanes();discard_catalog_census();
    census_demand_binding.reset();census_empty_queries=0;
  }
  void reset_index(bool keep_relocated_samples=false) noexcept {
    discard_optional_hints();census_failed_binding.reset();
    work.reset();staged_groups.clear();staged_objects.clear();deferred_batch_objects.clear();
    sampling_metadata.reset();
    staged_extents=staged_search_members=staged_scan_extents=0;
    work_batched=batch_draining=false;
    work_sampled_retry=work_price_retry=false;work_sampled_key.reset();group_trial={};
    features.clear();buckets.clear();attempted_order.clear();attempted.clear();candidate_order.clear();
    candidate_index=band_offset=0;completed_sequence=0;phase=Phase::idle;state.owned_payload_bytes=0;pending_history=0;work_ids.clear();
    floor_generation=0;
    relocated_samples.clear();
    if(keep_relocated_samples)relocated_samples.swap(representatives);
    else representatives.clear();
    refresh_base.reset();extent_scan_exhausted=false;
    coherence_after=coherence_binding=0;
    coherence_query=0;coherence_alternate.reset();packing_after=affinity_pack_after=0;
    packing_window.reset();affinity_index.reset();
    checkpoint_loaded=checkpoint_due=false;checkpoint_samples=state.sampled_extents;scan_revisit=false;
    update_count=next_update=0;
    updates_need_sweep=false;
  }
  void forget(const Digest& key) noexcept {
    const auto found=attempted.find(key);
    if(found==attempted.end())return;
    std::erase(attempted_order,found);
    attempted.erase(found);
  }
  void remember(const Digest& key) {
    const auto inserted=attempted.try_emplace(key,0);
    if(inserted.second)try{attempted_order.push_back(inserted.first);}catch(...){attempted.erase(inserted.first);throw;}
    if(attempted_order.size()>8*kNativeMaxExtents) {
      const auto oldest=attempted_order.front();attempted_order.pop_front();attempted.erase(oldest);
    }
  }
  void forget_pending() noexcept {
    if(pending_history)forget(work_key);
    if(pending_history==2)forget(prospective_key);
    pending_history=0;
  }
  bool active_group() const noexcept{return work.has_value() || !staged_groups.empty();}
  std::size_t group_members() const noexcept{return staged_extents+(work?work_members:0);}
  bool can_advance_pending_cpu(std::span<const NativeSharedBaseSearchWindow> prefix,
      std::size_t maximum_members) const noexcept {
    // The adviser reserves this exact leading segment until it settles.
    if(!batch_draining || staged_groups.size()<prefix.size() ||
        !std::equal(prefix.begin(),prefix.end(),staged_groups.begin(),[](const auto& window,const auto& group) {
          return window==group.work.search_window();
        }))return false;
    return work || staged_groups.size()>prefix.size() ||
        (maximum_members-staged_extents>=2 && (refresh_base || candidate_index<candidate_order.size()));
  }
  std::uint64_t owned_payload() const noexcept {
    auto bytes=work?work->progress().owned_payload_bytes:0;
    for(const auto& group:staged_groups)bytes=add(bytes,group.work.progress().owned_payload_bytes);
    return bytes;
  }
  void emit_batch() noexcept {
    sampling_metadata.reset();
    batch_draining=true;
    state.search_batch_ready=true;
    phase=Phase::preparing;
  }
  NativeMaintenanceProgress progress() const noexcept {
    auto result=state;
    result.ordinal_lane_retained_samples=ordinal_observations.size();
    result.ordinal_lane_granted_samples=ordinal_grant;
    result.ordinal_lane_granted_bytes=ordinal_grant*ordinal_sample_charge;
    result.ordinal_lane_retained_representatives=ordinal_history.size();
    result.ordinal_lane_granted_representatives=ordinal_history_grant;
    result.ordinal_lane_granted_representative_bytes=ordinal_history_grant*ordinal_sample_charge;
    if(const auto owner=source.lock()) {
      if(owner->writer)result.append_shortfall_bytes=owner->group_append_shortfall(
          owner->writer->maintenance_identity(),owner->writer->recompression_generation());
      if(owner->coherence) {
        result.coherence_catalog_bytes=owner->coherence->info().physical_end;
        result.coherence_census_bytes=owner->coherence->key_census_bytes();
        if(census_demand_binding==owner->coherence_binding)result.coherence_census_demand=census_empty_queries;
      }
      result.coherence_compactions=owner->coherence_compactions;
      result.coherence_discards=owner->coherence_discards;
      result.coherence_compacted_bytes_saved=owner->coherence_compacted_bytes_saved;
    }else result.phase=Phase::failed;
    return result;
  }
  NativeMaintenanceProgress defer(Defer reason,bool release=false) noexcept {
    if(release)reset_index();
    if(reason==Defer::memory)cancel_coherence_work();
    state.phase=Phase::deferred;state.deferral=reason;
    state.owned_payload_bytes=owned_payload();return progress();
  }
  void begin_scan(NativeFilesystemWriter& writer) noexcept {
    update_count=next_update=0;
    updates_need_sweep=false;
    scan_sequence=writer.maintenance_content_sequence();cursor={};first=true;seen.fill(false);phase=Phase::scanning;
    extent_scan_exhausted=false;scan_revisit=false;
  }
  bool begin_update_scan(NativeFilesystemWriter& writer,std::uint64_t previous) noexcept {
    const auto count=writer.maintenance_changes_since(previous,updates);
    if(!count || !*count)return false;
    update_count=*count;
    next_update=0;
    updates_need_sweep=false;
    scan_sequence=writer.maintenance_content_sequence();
    phase=Phase::scanning;
    extent_scan_exhausted=false;
    return true;
  }
  void complete_scan(NativeFilesystemWriter& writer) noexcept {
    if(!scan_revisit && !updates_need_sweep) {
      if(writer.maintenance_content_sequence()==scan_sequence) {
        update_count=next_update=0;
        completed_sequence=scan_sequence;
        relocated_samples.clear();
        phase=Phase::idle;
        return;
      }
      if(begin_update_scan(writer,scan_sequence))return;
    }
    begin_scan(writer);
  }
  bool new_coherence(const detail::NativeMaintenanceSource& owner,StoreIdentity image_id) const noexcept {
    return owner.coherence && owner.coherence->image()==image_id && owner.coherence_binding!=coherence_binding;
  }
  bool restore_scan(NativeFilesystemWriter& writer,const detail::NativeMaintenanceSource& owner,
      std::size_t maximum_representatives,bool new_catalog) {
    checkpoint_loaded=true;
    const auto saved=owner.restore_scan();
    if(!saved || saved->image!=image || saved->namespace_sequence>writer.maintenance_sequence())return false;
    const bool same=saved->namespace_sequence==writer.maintenance_sequence();
    const bool complete=saved->complete && same && !new_catalog && saved->xor_sampling;
    begin_scan(writer);
    if(!saved->complete || complete) {
      scan_revisit=saved->revisit || !same || new_catalog || !saved->xor_sampling;
      cursor={saved->inode,saved->extent_index};first=false;
    }
    // Same-image records can span unrelated commits. The live extent binding
    // must still match before any representative is reused or selected.
    auto projection=saved->projections.begin();
    for(std::size_t row=0;row<saved->representatives.size();++row) {
      const auto& item=saved->representatives[row];
      const NativeContentToken token{{item.inode,item.extent_index},item.object,item.revision,item.revision,
          item.exact_base,item.exact_base};
      Feature feature{token,item.content,item.bands};
      if(projection!=saved->projections.end() && projection->representative==row) {
        feature.projections=projection->signatures;
        feature.projected=true;
        ++projection;
      }
      representatives.emplace(item.object,std::move(feature));
      trim_representatives(maximum_representatives);
    }
    if(complete) {
      relocated_samples.clear();
      completed_sequence=scan_sequence;
      phase=Phase::idle;
    }
    ++state.checkpoints_restored;
    return true;
  }
  bool checkpoint_step(NativeFilesystemWriter& writer,const detail::NativeMaintenanceSource& owner,
      std::size_t maximum_representatives,bool new_catalog) {
    // A pending update scan is volatile. Keep the last recoverable sweep
    // checkpoint until its candidate work has settled.
    if(checkpoint_unavailable || update_count)return false;
    try {
      if(!checkpoint_loaded && restore_scan(writer,owner,maximum_representatives,new_catalog))return true;
      if(!checkpoint_due || !owner.scan_funded())return false;
      checkpoint_due=false;
      OptimizationGroupScan scan;
      scan.image=image;scan.namespace_sequence=writer.maintenance_sequence();
      scan.inode=cursor.inode;scan.extent_index=cursor.extent_index;
      scan.revisit=scan_revisit || scan_sequence!=writer.maintenance_content_sequence();
      scan.complete=phase==Phase::idle&&!scan.revisit;
      scan.xor_sampling=true;
      scan.representatives.reserve(representatives.size());
      std::vector<detail::CoherenceScanKeys> catalog_keys;
      const bool can_publish_catalog=owner.coherence_writer || owner.coherence_storage;
      if(can_publish_catalog)catalog_keys.reserve(representatives.size());
      for(const auto& [id,feature]:representatives) {
        const auto& token=feature.token;
        if(can_publish_catalog && (feature.projected || feature.deltas_sampled))
          catalog_keys.push_back({static_cast<std::uint32_t>(scan.representatives.size()),
              feature.projected?feature.projections:OptimizationXorSignatures{},
              feature.deltas_sampled?feature.deltas:detail::NativeGroupDeltaSignatures{}});
        scan.representatives.push_back({token.extent.inode,token.extent.extent_index,
            id,token.revision,feature.content,feature.bands,token.exact_base});
      }
      const auto projection_capacity=detail::optimization_group_projection_capacity(scan.representatives.size());
      scan.projections.reserve(projection_capacity);
      // Prefer reusable anchors when the fixed slot has limited optional space.
      for(const bool anchor:{true,false}) {
        std::uint32_t row=0;
        for(const auto& [id,feature]:representatives) {
          (void)id;
          if(scan.projections.size()==projection_capacity)break;
          if(feature.projected && feature.token.exact_base==anchor)
            scan.projections.push_back({row,feature.projections});
          ++row;
        }
      }
      std::ranges::sort(scan.projections,{},&OptimizationGroupProjection::representative);
      if(owner.publish_scan(std::move(scan),catalog_keys)) {
        ++state.checkpoints_published;
        checkpoint_samples=state.sampled_extents;
      }
      return true;
    }catch(const std::exception&) {
      // Advisory refusal is independent of the indexed writer and file access.
      checkpoint_due=false;checkpoint_unavailable=true;
      if(writer.poisoned())throw NativeFsError(NativeFsErrorCode::storage_failure,"checkpoint source is no longer readable");
      return false;
    }
  }
  Feature measure(NativeContentToken token,std::span<const std::byte> bytes,bool indexed,bool ordinal=false) {
    Feature feature;
    feature.token=token;
    feature.measured=true;
    ++state.sampled_extents;
    if(bytes.empty())return feature;
    feature.content=detail::record_digest(bytes);
    constexpr auto width=kNativeExtentBytes/positional_bands;
    for(unsigned i=0;i<positional_bands;++i)
      feature.bands[i]=word(detail::record_digest(std::span<const std::byte>(bytes).subspan(i*width,width)));
    if(indexed) {
      const auto short_payload=feature.token.standalone_bytes &&
          feature.token.standalone_bytes<kNativeExtentBytes && store_zstd_available();
      const auto shifted=detail::native_group_shift_features(bytes,
          short_payload || fragments_admitted?&feature.packing:nullptr);
      std::copy(shifted.begin(),shifted.end(),feature.bands.begin()+positional_bands);
      feature.projections=sample_xor_signatures(bytes);
      feature.deltas=detail::native_group_delta_signatures(bytes);
      feature.projected=feature.deltas_sampled=true;
      if(std::ranges::any_of(feature.projections,[](auto signature){return signature!=0;}))
        feature.reference_sample=sample_xor_reference(bytes);
    }
    if(ordinal && ordinal_grant && (indexed_member_candidate(token) || token.exact_base)) {
      auto keys=detail::native_group_ordinal_keys(bytes);
      if(std::ranges::any_of(keys,[](auto key){return key!=0;})) {
        const auto prior=std::ranges::find(ordinal_observations,token.object,&OrdinalObservation::object);
        if(prior!=ordinal_observations.end()) {
          *prior={token.object,token.revision,feature.content,keys};
          ++state.ordinal_lane_samples;
        }else if(ordinal_observations.size()<ordinal_grant) {
          if(ordinal_observations.capacity()<ordinal_grant)ordinal_observations.reserve(ordinal_grant);
          ordinal_observations.push_back({token.object,token.revision,feature.content,keys});
          ++state.ordinal_lane_samples;
        }
      }
    }
    return feature;
  }
  static void append_packing_postings(std::vector<PackingPosting>& postings,std::uint64_t id,const Feature& feature) {
    for(unsigned lane=0;lane<fragment_lanes;++lane)
      if(feature.packing[lane])postings.emplace_back(Band{lane,feature.packing[lane]},id);
  }
  void nominate_fragments() {
    if(features.size()+representatives.size()<2)return;
    std::vector<PackingPosting> postings;
    postings.reserve((features.size()+representatives.size())*fragment_lanes);
    const auto add=[&](const auto& entries,bool retained) {
      for(const auto& [id,value]:entries) {
        if((retained && features.contains(id)) ||
            (!indexed_member_candidate(value.token) && !value.token.exact_base))continue;
        append_packing_postings(postings,id,value);
      }
    };
    add(features,false);
    add(representatives,true);
    std::ranges::sort(postings);
    const auto share_key=[](const auto& left,const auto& right) {
      for(std::size_t i=0;i<left.size();++i)if(left[i] && left[i]==right[i])return true;
      return false;
    };
    const auto share_band=[](const Feature& left,const Feature& right) {
      for(unsigned band=0;band<left.bands.size();++band)
        if(left.bands[band] && left.bands[band]==right.bands[band] && usable_indexed_band(band,left.bands[band]))
          return true;
      return false;
    };
    std::set<std::pair<std::uint64_t,std::uint64_t>> nominated;
    const bool can_pack=store_zstd_available();
    const bool lone_short=automatic_compression && can_pack && std::ranges::count_if(features,[](const auto& entry) {
      const auto& token=entry.second.token;
      return !token.grouped && token.standalone_bytes && token.standalone_bytes<kNativeExtentBytes;
    })==1;
    for(const auto& [id,seed]:features) {
      if(!indexed_member_candidate(seed.token))continue;
      struct Score {unsigned matches=0,weight=0;};
      std::map<std::uint64_t,Score> peers;
      for(unsigned lane=0;lane<fragment_lanes;++lane) {
        if(!seed.packing[lane])continue;
        const auto matches=std::ranges::equal_range(postings,Band{lane,seed.packing[lane]},
            std::ranges::less{},&PackingPosting::first);
        const auto count=static_cast<std::size_t>(std::ranges::distance(matches));
        // Common minima provide weak evidence and can have long postings.
        if(count<2 || count>fragment_lanes)continue;
        for(const auto& [key,peer]:matches) {
          (void)key;
          if(peer==id)continue;
          auto& score=peers[peer];
          ++score.matches;
          score.weight+=static_cast<unsigned>(fragment_lanes/count);
        }
      }
      std::uint64_t preferred=0;
      unsigned best=0;
      bool compare_packed_pair=false;
      for(const auto& [peer,score]:peers) {
        if(score.matches<2 || score.weight<=best)continue;
        const auto& match=indexed_feature(peer);
        const auto seed_bytes=seed.token.standalone_bytes,peer_bytes=match.token.standalone_bytes;
        const bool packs=can_pack && seed_bytes && peer_bytes &&
            std::uint64_t{seed_bytes}+peer_bytes<=kNativeExtentBytes;
        // The ordinary packing pass still owns local groups. A lone short
        // member can price both layouts with its retained short partner.
        if(packs && (!lone_short || features.contains(peer) || seed.token.grouped ||
            match.token.grouped || match.token.exact_base))continue;
        if(share_band(seed,match) || share_key(seed.projections,match.projections) ||
            share_key(seed.deltas,match.deltas))continue;
        preferred=peer;
        best=score.weight;
        compare_packed_pair=packs;
      }
      if(!preferred || !nominated.emplace((std::min)(id,preferred),(std::max)(id,preferred)).second)
        continue;
      auto& bucket=buckets[{fragment_band,id}];
      bucket.ids={id,preferred};
      bucket.compare_packed_pair=compare_packed_pair;
      const auto& match=indexed_feature(preferred);
      bucket.incumbent_bytes=seed.token.stored_payload_bytes;
      if(features.contains(preferred) && indexed_member_candidate(match.token))
        bucket.incumbent_bytes+=match.token.stored_payload_bytes;
      ++state.fragment_nominations;
    }
  }
  static bool candidate_precedes(const Candidate& a,const Candidate& b) noexcept {
    if(a.score!=b.score)return a.score>b.score;
    return a.members==b.members?a.band<b.band:a.members>b.members;
  }
  bool indexed_candidates_pending() const noexcept {
    return candidate_index<candidate_order.size() || ordinal_index<ordinal_order.size();
  }
  Band next_indexed_candidate() noexcept {
    if(ordinal_index<ordinal_order.size() && (candidate_index==candidate_order.size() ||
        candidate_precedes(ordinal_order[ordinal_index],candidate_order[candidate_index])))
      return ordinal_order[ordinal_index++].band;
    return candidate_order[candidate_index++].band;
  }
  static bool matches_ordinal(const Feature& feature,const OrdinalObservation& observation) noexcept {
    return feature.token.revision==observation.revision && feature.content==observation.content &&
        (indexed_member_candidate(feature.token) || feature.token.exact_base);
  }
  void prune_ordinal_history() noexcept {
    std::erase_if(ordinal_history,[&](const auto& observation) {
      const auto found=representatives.find(observation.object);
      return found==representatives.end() || !matches_ordinal(found->second,observation);
    });
  }
  void remember_ordinal_history(const OrdinalObservation& observation) {
    if(!ordinal_history_grant)return;
    const auto found=representatives.find(observation.object);
    if(found==representatives.end() || !matches_ordinal(found->second,observation))return;
    const auto prior=std::ranges::find(ordinal_history,observation.object,&OrdinalObservation::object);
    if(prior!=ordinal_history.end())*prior=observation;
    else {
      if(ordinal_history.size()==ordinal_history_grant) {
        const auto victim=std::ranges::find_if(ordinal_history,[&](const auto& old) {
          const auto row=representatives.find(old.object);
          return row==representatives.end() || !row->second.token.exact_base;
        });
        if(victim==ordinal_history.end() && !found->second.token.exact_base)return;
        ordinal_history.erase(victim==ordinal_history.end()?ordinal_history.begin():victim);
      }
      if(ordinal_history.capacity()<ordinal_history_grant)ordinal_history.reserve(ordinal_history_grant);
      ordinal_history.push_back(observation);
    }
    ++state.ordinal_lane_history_samples;
  }
  void nominate_ordinal_lanes() {
    if(!ordinal_grant || ordinal_observations.size()+ordinal_history.size()<2)return;
    prune_ordinal_history();
    const bool delayed=defer_ordinal_publication && ordinal_history_grant;
    // The ordinary representative count is a conservative bound even when
    // some rows lack ordinal keys or the current window repeats a row.
    const bool settle_now=delayed && (extent_scan_exhausted ||
        representative_count()+features.size()>ordinal_history_grant);
    // No prior-only posting scan is needed until a real two-object
    // composite match has been observed on this funded scan.
    const bool settle_prior=settle_now && ordinal_prior_match_seen;
    const auto observations=ordinal_observations.size()+ordinal_history.size();
    std::vector<PackingPosting> postings;
    postings.reserve(observations*detail::kNativeOrdinalCompositeCount);
    const auto append_observation=[&](const OrdinalObservation& observation,bool prior,const auto& accept) {
      const auto current=features.find(observation.object);
      const Feature* feature=current!=features.end()?&current->second:nullptr;
      if(!feature && prior) {
        const auto found=representatives.find(observation.object);
        if(found!=representatives.end())feature=&found->second;
      }
      if(!feature || !matches_ordinal(*feature,observation))return;
      detail::native_group_ordinal_composites(observation.keys,[&](unsigned index,std::uint64_t key) {
        const Band band{index,key};
        if(accept(band))postings.emplace_back(band,observation.object);
      });
    };
    const auto all=[](Band){return true;};
    for(const auto& observation:ordinal_observations)append_observation(observation,false,all);
    for(const auto& observation:ordinal_history)
      if(features.contains(observation.object))append_observation(observation,true,all);
    std::ranges::sort(postings);
    if(!ordinal_history.empty() && (settle_prior || !postings.empty())) {
      // Ordinary eager discovery needs a current key. A delayed settlement
      // explicitly admits prior-only candidates before eviction or scan end.
      const auto local=postings.size();
      const auto current_key=[&](Band key) {
        const auto end=postings.begin()+static_cast<std::ptrdiff_t>(local);
        const auto found=std::lower_bound(postings.begin(),end,key,
            [](const auto& row,Band band){return row.first<band;});
        return found!=end && found->first==key;
      };
      for(const auto& observation:ordinal_history)if(!features.contains(observation.object)) {
        if(settle_prior)append_observation(observation,true,all);
        else append_observation(observation,true,current_key);
      }
      std::ranges::sort(postings);
      const auto duplicates=std::ranges::unique(postings);
      postings.erase(duplicates.begin(),duplicates.end());
    }
    state.ordinal_lane_postings+=postings.size();
    std::vector<OrdinalRun> runs;
    runs.reserve(postings.size()/2);
    for(std::size_t run_begin=0;run_begin<postings.size();) {
      auto last=run_begin+1;
      while(last<postings.size() && postings[last].first==postings[run_begin].first)++last;
      if(last-run_begin>=2) {
        std::uint64_t bytes=0;
        for(auto i=run_begin;i<last;++i) {
          const auto& token=indexed_feature(postings[i].second).token;
          if(automatic_compression && indexed_member_candidate(token))bytes+=token.stored_payload_bytes;
        }
        runs.push_back({run_begin,last,bytes});
      }
      run_begin=last;
    }
    if(delayed && !runs.empty())ordinal_prior_match_seen=true;
    std::ranges::sort(runs,[&](const auto& a,const auto& b) {
      if(a.bytes!=b.bytes)return a.bytes>b.bytes;
      const auto na=a.last-a.first,nb=b.last-b.first;
      return na==nb?postings[a.first].first<postings[b.first].first:na>nb;
    });
    std::vector<std::uint64_t> assigned;
    assigned.reserve(observations);
    for(const auto& run:runs) {
      // Grow only for unassigned members. Reserving the entire overlapping
      // run would retain quadratic vector capacity across small disjoint
      // clusters, despite their bounded total membership.
      std::vector<std::uint64_t> ids;
      for(auto i=run.first;i<run.last;++i) {
        const auto id=postings[i].second;
        if(std::ranges::find(assigned,id)==assigned.end())ids.push_back(id);
      }
      if(ids.size()<2)continue;
      const bool local=std::ranges::any_of(ids,[&](auto id) {
        const auto current=features.find(id);
        return current!=features.end() && indexed_member_candidate(current->second.token);
      });
      if(!local && (!settle_prior || std::ranges::none_of(ids,[&](auto id) {
        return indexed_member_candidate(indexed_feature(id).token);
      })))continue;
      // Ordinary bands already nominate complete covered sets. A new
      // candidate may join members from different ordinary subsets.
      const auto covered=std::ranges::any_of(buckets,[&](const auto& entry) {
        const auto& [band,bucket]=entry;
        return band.first<ordinal_lane_band && bucket.ids.size()>=ids.size() &&
            std::ranges::all_of(ids,[&](auto id){return std::ranges::find(bucket.ids,id)!=bucket.ids.end();});
      });
      // Even a covered set claims its members for this bounded disjoint
      // scan, avoiding repeated subset checks across equivalent composites.
      assigned.insert(assigned.end(),ids.begin(),ids.end());
      if(covered)continue;
      const bool cross_window=std::ranges::any_of(ids,[&](auto id){return !features.contains(id);});
      if(delayed && !settle_now && cross_window && std::ranges::none_of(ids,[&](auto id) {
        return indexed_feature(id).token.exact_base;
      })) {
        // Keep the bound observations, not a staged group or decoded data.
        // A later window, final settlement or retention pressure can price it.
        ++state.ordinal_lane_deferred_groups;
        continue;
      }
      std::uint64_t bytes=0;
      for(const auto id:ids) {
        const auto& token=indexed_feature(id).token;
        if(automatic_compression && indexed_member_candidate(token))bytes+=token.stored_payload_bytes;
      }
      const Band band{ordinal_lane_band,ids.front()};
      buckets.emplace(band,Bucket{std::move(ids),bytes,false});
      ++state.ordinal_lane_groups;
      if(cross_window)++state.ordinal_lane_history_groups;
      if(!local)++state.ordinal_lane_history_only_groups;
    }
  }
  void rank_buckets(bool indexed) {
    sampling_metadata.reset();
    buckets.clear();
    const auto add_bands=[&](std::uint64_t id,const Feature& feature,bool retained) {
      const auto add_band=[&](Band band) {
        if(retained) {
          if(const auto bucket=buckets.find(band);bucket!=buckets.end())bucket->second.ids.push_back(id);
          return;
        }
        auto& bucket=buckets[band];
        bucket.ids.push_back(id);
        // Retained representatives can supply a base. Local members provide
        // the incumbent bytes this scan can potentially recover.
        if(indexed && automatic_compression && indexed_member_candidate(feature.token))
          bucket.incumbent_bytes+=feature.token.stored_payload_bytes;
      };
      const auto count=indexed?feature.bands.size():positional_bands;
      for(unsigned i=0;i<count;++i) {
        if(!indexed || usable_indexed_band(i,feature.bands[i]))add_band({i,feature.bands[i]});
      }
      if(indexed) {
        for(unsigned i=0;i<feature.projections.size();++i) {
          if(feature.projections[i])add_band({kCoherenceMaskedBand+i,feature.projections[i]});
        }
        for(unsigned i=0;i<feature.deltas.size();++i) {
          if(feature.deltas[i])add_band({kCoherenceModularBand+i,feature.deltas[i]});
        }
      }
    };
    for(const auto& [id,feature]:features) {
      if(indexed && !indexed_member_candidate(feature.token) && !feature.token.exact_base)continue;
      add_bands(id,feature,false);
    }
    if(indexed)for(const auto& [id,feature]:representatives) {
      if(!features.contains(id))add_bands(id,feature,true);
    }
    if(indexed && fragments_admitted)nominate_fragments();
    if(indexed)nominate_ordinal_lanes();
    candidate_order.clear();ordinal_order.clear();
    for(const auto& [band,bucket]:buckets) {
      if(bucket.ids.size()<2)continue;
      const auto score=bucket.incumbent_bytes*yield_by_family[discovery_family(band.first)]/yield_scale;
      auto& order=band.first==ordinal_lane_band?ordinal_order:candidate_order;
      order.push_back({band,score,bucket.ids.size()});
    }
    std::ranges::sort(candidate_order,candidate_precedes);
    std::ranges::sort(ordinal_order,candidate_precedes);
    candidate_index=band_offset=ordinal_index=0;phase=Phase::candidates;
  }
  void learn_candidate_yield(const NativeSharedBaseCommit& result) noexcept {
    if(!group_trial.incumbent_bytes)return;
    const auto saved=result.applied?result.before_compacted_lower_bound-result.after_compacted_upper_bound:0;
    const auto observed=(std::min)(saved,group_trial.incumbent_bytes)*yield_scale/group_trial.incumbent_bytes;
    auto& estimate=yield_by_family[group_trial.family];
    // Retain a small exploration prior while recent outcomes adjust priority.
    // A score only orders candidates. Every publication still uses the
    // checked compacted size comparison and exact reconstruction.
    estimate=(std::max)(yield_scale/16,(7*estimate+observed)/8);
    ++state.candidate_yield_observations;
  }
  void account_group(const NativeSharedBaseCommit& result,std::uint64_t previous_end) noexcept {
    ++state.published_groups;
    state.minimum_compacted_bytes_saved=add(state.minimum_compacted_bytes_saved,
        result.before_compacted_lower_bound-result.after_compacted_upper_bound);
    if(result.transaction.storage.physical_end>=previous_end)
      state.retained_history_bytes_added=add(state.retained_history_bytes_added,result.transaction.storage.physical_end-previous_end);
  }
  const Feature& indexed_feature(std::uint64_t id) const {
    const auto sampled=features.find(id);
    return sampled!=features.end()?sampled->second:representatives.at(id);
  }
  std::size_t representative_count() const noexcept {
    return representatives.size()+relocated_samples.size();
  }
  void trim_representatives(std::size_t maximum) noexcept {
    while(representative_count()>maximum && !relocated_samples.empty())
      relocated_samples.erase(relocated_samples.begin());
    while(representatives.size()>maximum) {
      const auto disposable=std::ranges::find_if(representatives,[](const auto& item){return !item.second.token.exact_base;});
      representatives.erase(disposable==representatives.end()?representatives.begin():disposable);
    }
  }
  void retain_indexed_window(std::size_t maximum) {
    while(!features.empty()) {
      auto node=features.extract(features.begin());
      auto position=representatives.lower_bound(node.key());
      if(position!=representatives.end() && position->first==node.key())
        position=representatives.erase(position);
      auto& feature=node.mapped();
      feature.packing_assigned=false;
      if(indexed_member_candidate(feature.token) || feature.token.exact_base)
        representatives.insert(position,std::move(node));
    }
    trim_representatives(maximum);
    if(ordinal_history_grant && !extent_scan_exhausted) {
      prune_ordinal_history();
      for(const auto& observation:ordinal_observations)remember_ordinal_history(observation);
      discard_ordinal_window();
    }else discard_ordinal_lanes();
    buckets.clear();candidate_order.clear();
    coherence_after=0;coherence_query=0;coherence_alternate.reset();
    packing_after=affinity_pack_after=0;packing_window.reset();affinity_index.reset();
  }
  void accept_coherence_candidate(const OptimizationGroupFeature& hit,Band key,
      std::size_t maximum_representatives) {
    if(features.contains(hit.object))return;
    auto known=representatives.find(hit.object);
    const bool added=known==representatives.end();
    if(added) {
      trim_representatives(maximum_representatives-1);
      const NativeContentToken token{{hit.inode,hit.extent_index},hit.object,hit.revision,hit.revision,
          hit.exact_base,hit.exact_base};
      known=representatives.emplace(hit.object,Feature{token,hit.content,hit.bands}).first;
    }
    auto& feature=known->second;
    if(feature.token.revision!=hit.revision || feature.content!=hit.content ||
        feature.token.extent.inode!=hit.inode || feature.token.extent.extent_index!=hit.extent_index ||
        feature.token.exact_base!=hit.exact_base)return;
    if(key.first>=kCoherenceModularBand) {
      auto& signature=feature.deltas[key.first-kCoherenceModularBand];
      if(feature.deltas_sampled || signature==key.second)return;
      signature=key.second;
    }else if(key.first>=kCoherenceMaskedBand) {
      auto& signature=feature.projections[key.first-kCoherenceMaskedBand];
      if(feature.projected || signature==key.second)return;
      signature=key.second;
    }else {
      if(feature.projected || (!added && feature.bands==hit.bands))return;
      feature.bands=hit.bands;
    }
    ++state.coherence_matches;
    // Trial preparation checks the live binding and independently verifies
    // the selected bytes before publication.
    rank_buckets(true);
  }
  bool query_coherence(detail::NativeMaintenanceSource& owner,std::size_t maximum_representatives,
      CatalogOpportunity opportunity) {
    auto& catalog=owner.coherence;
    if(!catalog)return false;
    if(catalog->image()!=image){owner.retire_coherence();return false;}
    constexpr auto modular_query=1+kOptimizationXorProjections;
    const auto shifted_query=catalog->has_modular_keys()?modular_query+kCoherenceModularWidths:
        catalog->has_projected_keys()?modular_query:1;
    const auto last_query=shifted_query+detail::kNativeGroupShiftFeatures;
    const auto catalog_info=catalog->info();
    if(catalog_info.objects<=1)return false; // Only the catalog root is present.
    const auto generation=catalog_info.generation;
    // Demand prices bounded construction steps, not a historical input or a
    // cache-only proof. A different selected binding starts a new observation.
    const auto required_empty=catalog_info.objects<=policy.catalog_census_maximum_ids?
        std::uint64_t(policy.catalog_census_minimum_empty_per_step)*
        ((catalog_info.objects+kCoherenceCensusStepIds-1)/kCoherenceCensusStepIds):0;
    if(required_empty && census_demand_binding!=owner.coherence_binding) {
      census_demand_binding=owner.coherence_binding;census_empty_queries=0;
    }
    constexpr unsigned max_cached_misses=4;
    unsigned cached_misses=0;
    for(auto sample=features.lower_bound(coherence_after);sample!=features.end();++sample) {
      const auto& feature=sample->second;
      if(coherence_after!=sample->first) {
        coherence_after=sample->first;coherence_query=0;coherence_alternate.reset();
      }
      if(!indexed_member_candidate(feature.token))continue;
      const auto primary=detail::coherence_primary_band(feature.bands);
      while(coherence_query<=last_query) {
        const auto query=coherence_query;
        Band key{};
        if(query==0) {
          if(primary)key={*primary,feature.bands[*primary]};
        }else if(query>=shifted_query) {
          // The persisted preferred band belongs to the older extent. An
          // edit can change the query extent's preference and keep that key.
          const auto preferred=detail::coherence_shift_band(feature.bands);
          auto band=preferred;
          if(query>shifted_query) {
            // The loop bounds query-shifted_query to 1..kNativeGroupShiftFeatures;
            // the result is in [positional_bands,kOptimizationGroupBands).
            band=static_cast<std::uint32_t>(positional_bands+query-shifted_query-1);
            if(band==preferred)band.reset();
          }
          if(band && band!=primary)key={*band,feature.bands[*band]};
        }else if(query<modular_query) {
          const auto index=query-1;
          key={kCoherenceMaskedBand+index,feature.projections[index]};
        }else {
          const auto index=query-modular_query;
          key={kCoherenceModularBand+static_cast<unsigned>(index),feature.deltas[index]};
        }
        if(!key.second){++coherence_query;coherence_alternate.reset();continue;}
        if(coherence_alternate && (coherence_alternate->key!=key || coherence_alternate->generation!=generation))
          coherence_alternate.reset();
        std::optional<OptimizationGroupFeature> hit;
        std::optional<std::uint64_t> alternate_cursor;
        const auto alternate_after=coherence_alternate?std::optional{coherence_alternate->after}:std::nullopt;
        bool cached_empty=false;
        try {
          const auto proof=opportunity.maximum_ids?
              catalog->key_census_miss(key.first,key.second,alternate_after):std::nullopt;
          cached_empty=proof?*proof:catalog->cached_miss(key.first,key.second,alternate_after);
          if(proof && *proof)++state.coherence_census_misses;
          if(!proof && !cached_empty && opportunity.construct && opportunity.maximum_ids &&
              census_empty_queries>=required_empty && census_failed_binding!=owner.coherence_binding) {
            // A separate, fresh, already-admitted opportunity builds at most
            // one ID page before retrying this exact undispatched query.
            try {
              const auto census=catalog->advance_key_census(opportunity.maximum_ids);
              if(census!=IndexedCoherenceCensusProgress::refused) {
                ++state.coherence_census_steps;
                if(census==IndexedCoherenceCensusProgress::ready)++state.coherence_censuses_ready;
                return true;
              }
              census_failed_binding=owner.coherence_binding;
            }catch(const std::bad_alloc&) {
              // Optional allocation refusal neither loses checked postings nor
              // forces the ordinary group scan to surrender its existing grant.
              census_failed_binding=owner.coherence_binding;
            }
          }
          if(cached_empty)++state.coherence_cached_misses;
          else ++state.coherence_lookups;
          if(coherence_alternate) {
            auto next=cached_empty?std::nullopt:
                catalog->next_alternate(key.first,key.second,coherence_alternate->after);
            if(next) {
              coherence_alternate->after=next->cursor;
              alternate_cursor=next->cursor;
              hit=std::move(next->representative);
            }else {coherence_alternate.reset();++coherence_query;}
          }else {
            if(!cached_empty)hit=catalog->find(key.first,key.second);
            if(catalog->has_alternates())coherence_alternate=CoherenceAlternateProbe{key,generation};
            else ++coherence_query;
          }
        }
        catch(const std::bad_alloc&){throw;}
        catch(const std::exception&){owner.retire_coherence();++state.coherence_failures;return true;}
        // An alternate collision retains a cursor and is not an empty result.
        // The primary API already filters any collision to an empty result.
        if(!cached_empty && !hit && !alternate_cursor && census_empty_queries<required_empty)
          ++census_empty_queries;
        const auto prior_matches=state.coherence_matches;
        if(hit)accept_coherence_candidate(*hit,key,maximum_representatives);
        if(!cached_empty && opportunity.observer && opportunity.observer->observe)
          opportunity.observer->observe(opportunity.observer->context,{image,catalog->backing_identity(),owner.coherence_binding,
              generation,owner.writer->recompression_generation(),key.first,key.second,alternate_after,
              alternate_cursor,hit?&*hit:nullptr,state.coherence_matches!=prior_matches});
        // Keep the existing limit of one lookup that can read the provider.
        if(!cached_empty || ++cached_misses==max_cached_misses)return true;
      }
    }
    return cached_misses!=0;
  }
  XorReferenceOrder choose_xor_reference(std::span<const NativeContentToken> group) const {
    const auto original=group.front().object;
    // With two members the sampled XOR cost is the same in either direction.
    if(group.size()<3)return {original};
    std::vector<const XorReferenceSample*> samples;
    samples.reserve(group.size());
    for(const auto& member:group) {
      const auto& sample=features.at(member.object).reference_sample;
      if(!sample)return {original};
      samples.push_back(&*sample);
    }
    if(std::ranges::all_of(samples,[&](const auto* sample){return *sample==*samples.front();}))return {original};
    using PlaneMember=std::pair<XorReferencePlane,std::size_t>;
    std::vector<PlaneMember> ordered(samples.size());
    std::vector<std::size_t> matches(samples.size());
    for(std::size_t site=0;site<samples.front()->size();++site) {
      const auto first_plane=(*samples.front())[site];
      if(std::ranges::all_of(samples,[site,first_plane](const auto* sample){return (*sample)[site]==first_plane;}))
        continue;
      for(std::size_t i=0;i<samples.size();++i)ordered[i]={(*samples[i])[site],i};
      std::ranges::sort(ordered,{},&PlaneMember::first);
      // A matching tile plane requires zero payload bytes in packed XOR.
      // Members with one equal plane save the same bytes, including
      // a constant self-match. No pairwise extent matrix is needed.
      for(auto first_match=ordered.begin();first_match!=ordered.end();) {
        auto end=first_match+1;
        while(end!=ordered.end() && end->first==first_match->first)++end;
        const auto count=static_cast<std::size_t>(end-first_match);
        for(auto item=first_match;item!=end;++item)matches[item->second]+=count;
        first_match=end;
      }
    }
    const auto dense=static_cast<std::size_t>(std::ranges::max_element(matches)-matches.begin());
    // The preliminary comparison uses a bounded, stratified probe set even
    // for large groups. Verify the shortlist over every retained sample.
    std::array<const XorReferenceSample*,xor_reference_tiles> probes{};
    const auto count=(std::min)(probes.size(),samples.size());
    for(std::size_t i=0;i<count;++i)probes[i]=samples[i*(samples.size()-1)/(count-1)];
    const auto cost=[&](std::size_t candidate,std::span<const XorReferenceSample* const> peers) {
      std::uint64_t result=0;
      for(const auto* other:peers)result=add(result,sampled_xor_cost(*samples[candidate],*other));
      return result;
    };
    const auto probe_set=std::span(probes).first(count);
    auto preferred=dense;
    auto sampled_best=cost(dense,probe_set);
    for(std::size_t i=0;i<samples.size();++i) {
      const auto value=cost(i,probe_set);
      if(value<sampled_best){preferred=i;sampled_best=value;}
    }
    auto best=dense;
    auto best_cost=cost(dense,samples);
    for(const auto candidate:{preferred,std::size_t{0}}) {
      if(candidate==best)continue;
      const auto value=cost(candidate,samples);
      if(value<best_cost){best=candidate;best_cost=value;}
    }
    XorReferenceOrder result{group[best].object};
    std::size_t next=1;
    for(const auto candidate:{group[dense].object,original})
      if(std::ranges::find(result,candidate)==result.end())result[next++]=candidate;
    return result;
  }
  void propose_indexed_group(NativeFilesystemWriter& writer,std::size_t maximum_members,
      std::size_t remaining_extents,bool collect_batch,std::size_t packing_members=0) {
    const auto band=next_indexed_candidate();
    if(band.first==fragment_band && !fragments_admitted)return;
    const auto& bucket=buckets.at(band);
    const auto& ids=bucket.ids;
    const bool compare_packed_pair=bucket.compare_packed_pair;
    if(compare_packed_pair && (packing_members<2 || !staged_groups.empty()))return;
    const auto reusable=std::ranges::find_if(ids,[&](auto id){return indexed_feature(id).token.exact_base;});
    const auto prior=std::ranges::find_if(ids,[&](auto id){return !features.contains(id);});
    auto representative=reusable!=ids.end()?*reusable:prior!=ids.end()?*prior:ids.front();
    if(!features.contains(representative)) {
      const auto& token=representatives.at(representative).token;
      const auto live=writer.maintenance_token(token.extent);
      if(!live || live->object!=token.object || live->revision!=token.revision) {
        representatives.erase(representative);
        rank_buckets(true);
        return;
      }
    }
    std::vector<NativeContentToken> expected;
    expected.reserve((std::min)(maximum_members,ids.size()));
    expected.push_back(indexed_feature(representative).token);
    for(const auto id:ids) {
      if(expected.size()==maximum_members)break;
      const auto found=features.find(id);
      if(id!=representative && found!=features.end() && indexed_member_candidate(found->second.token))
        expected.push_back(found->second.token);
    }
    if(band.first==ordinal_lane_band && ordinal_history_grant) {
      // At least one local member comes first. Additional historical
      // standalone bindings use the same incremental checked preparation.
      for(const auto id:ids) {
        if(expected.size()==maximum_members)break;
        if(id==representative || features.contains(id))continue;
        const auto& token=representatives.at(id).token;
        if(indexed_member_candidate(token))expected.push_back(token);
      }
    }
    if(expected.size()<2)return;
    if(!staged_objects.empty()) {
      const auto staged=static_cast<std::size_t>(std::ranges::count_if(expected,[&](const auto& token) {
        return staged_objects.contains(token.object);
      }));
      if(staged==expected.size())return;
      if(staged || expected.size()>remaining_extents || std::ranges::any_of(expected,[&](const auto& token) {
        return deferred_batch_objects.contains(token.object);
      })) {
        // Keep the ranking of intersecting candidates. Other candidates can
        // still fill this batch. Revisit the same window after it settles.
        for(const auto& token:expected)deferred_batch_objects.insert(token.object);
        return;
      }
    }
    XorReferenceOrder references{representative};
    const bool masked_reference=reusable==ids.end() && prior==ids.end() &&
        band.first>=kCoherenceMaskedBand && band.first<kCoherenceModularBand;
    if(masked_reference)
      references=choose_xor_reference(expected);
    std::ranges::sort(expected,{},&NativeContentToken::object);
    std::vector<NativeExtentSelection> selected;
    std::vector<std::byte> key;
    selected.reserve(expected.size());key.reserve(16+48*expected.size());
    append(key,2);append(key,0);
    for(const auto& token:expected) {
      selected.push_back(token.extent);
      append(key,token.object);append(key,token.revision);
      const auto& content=indexed_feature(token.object).content;
      key.insert(key.end(),content.begin(),content.end());
    }
    const auto candidate_key=[&](std::byte mode,std::uint64_t anchor) {
      key.front()=mode;
      for(unsigned i=0;i<8;++i)key[8+i]=static_cast<std::byte>(anchor>>(8*i));
      return detail::record_digest(key);
    };
    const auto can_attempt=[&](const Digest& candidate_digest) {
      const auto previous=attempted.find(candidate_digest);
      if(previous==attempted.end())return true;
      // Reconsider only a checked tie after a later layout generation, at
      // final settlement. Never re-run a permanent content refusal.
      return defer_ordinal_publication && ordinal_history_grant && band.first==ordinal_lane_band &&
          extent_scan_exhausted && previous->second && previous->second!=writer.recompression_generation();
    };
    const bool compare_references=masked_reference && expected.size()>2;
    bool allow_subset=!compare_references && !compare_packed_pair;
    std::size_t choice=0;
    work_sampled_key.reset();
    work_sampled_retry=work_price_retry=false;
    for(;choice<references.size() && references[choice];++choice) {
      representative=references[choice];
      work_key=candidate_key(std::byte{2},representative);
      if(!can_attempt(work_key))continue;
      if(!choice && compare_references) {
        const auto refined=candidate_key(std::byte{3},representative);
        if(attempted.contains(refined))work_sampled_retry=true;
        else {work_sampled_key=work_key;work_key=refined;}
      }
      break;
    }
    if(choice==references.size() || !references[choice]) {
      if(!compare_references)return;
      representative=references.front();
      work_key=candidate_key(std::byte{4},representative);
      if(attempted.contains(work_key))return;
      // Exhaust the full-group alternatives before retaining a subset. Use
      // the preferred nominee for a single bounded fallback.
      allow_subset=true;
      work_sampled_retry=true;
    } else if(compare_references)--candidate_index;
    work_ids.clear();work_ids.reserve(expected.size());
    for(const auto& token:expected)work_ids.push_back(token.object);
    const auto base=indexed_feature(representative).token.extent;
    work_price_retry=attempted.contains(work_key);
    remember(work_key);
    const bool batch=collect_batch && !compare_packed_pair;
    const auto mode=compare_packed_pair?NativeFilesystemWriter::SharedBaseMode::compare_packed_pair:
        NativeFilesystemWriter::SharedBaseMode::compare;
    work.emplace(writer.prepare_shared_base(base,selected,expected,
        batch || !staged_groups.empty(),allow_subset,mode));
    if(work_price_retry) {
      // Consume eligibility only after the checked preparation starts.
      attempted.find(work_key)->second=0;
      ++state.ordinal_lane_price_retries;
    }
    work_members=expected.size();work_batched=batch;
    group_trial={0,discovery_family(band.first)};
    if(automatic_compression)for(const auto& token:expected)
      if(indexed_member_candidate(token))group_trial.incumbent_bytes+=token.stored_payload_bytes;
    ++state.attempted_groups;phase=Phase::preparing;
  }
  const PackingWindow& pack_index() {
    if(packing_window)return *packing_window;
    PackingWindow window;
    window.postings.reserve(representatives.size()*std::tuple_size_v<detail::NativePackingSketch>);
    window.prior_sizes.reserve(representatives.size());
    for(const auto& [id,feature]:representatives) {
      const auto bytes=feature.token.standalone_bytes;
      if(features.contains(id) || !bytes || bytes>=kNativeExtentBytes)continue;
      window.prior_sizes.emplace_back(bytes,id);
      append_packing_postings(window.postings,id,feature);
    }
    std::ranges::sort(window.postings);
    std::ranges::sort(window.prior_sizes,[](auto a,auto b){return a.first==b.first?a.second>b.second:a.first<b.first;});
    return packing_window.emplace(std::move(window));
  }

  const Feature* choose_packing_partner(const Feature& seed,std::uint32_t remaining,bool& similar,
      const Feature* incumbent) {
    const auto& sketch=seed.packing;
    if(incumbent && std::ranges::none_of(sketch,[](auto value){return value!=0;}))return nullptr;
    const auto& index=pack_index();
    unsigned best=0;
    if(incumbent) {
      // A replacement keeps the current bin's count and byte geometry.
      const auto size=std::lower_bound(index.prior_sizes.begin(),index.prior_sizes.end(),remaining,
          [](const auto& row,auto value){return row.first<value;});
      if(size==index.prior_sizes.end() || size->first!=remaining)return nullptr;
      for(std::size_t i=0;i<sketch.size();++i)
        best+=sketch[i] && sketch[i]==incumbent->packing[i];
    }
    const auto candidate=[&](std::uint64_t object) -> const Feature* {
      const auto found=representatives.find(object);
      if(found==representatives.end() || features.contains(object) || staged_objects.contains(object) ||
          deferred_batch_objects.contains(object))return nullptr;
      const auto& feature=found->second;
      const auto size=feature.token.standalone_bytes;
      return !feature.packing_assigned && size && size<=remaining && (!incumbent || size==remaining)?&feature:nullptr;
    };
    std::map<std::uint64_t,unsigned> hits;
    for(unsigned i=0;i<sketch.size();++i) {
      if(!sketch[i])continue;
      const Band key{i,sketch[i]};
      auto posting=std::lower_bound(index.postings.begin(),index.postings.end(),key,
          [](const auto& row,const Band& value){return row.first<value;});
      for(;posting!=index.postings.end() && posting->first==key;++posting) {
        ++state.packing_postings_examined;
        ++hits[posting->second];
      }
    }
    const Feature* partner=nullptr;
    for(const auto& [object,count]:hits) {
      const auto* matched=candidate(object);
      if(matched && (count>best || (partner && count==best &&
          matched->token.standalone_bytes>partner->token.standalone_bytes))) {
        partner=matched;
        best=count;
      }
    }
    similar=partner!=nullptr;
    if(partner || incumbent)return partner;
    auto prior=std::upper_bound(index.prior_sizes.begin(),index.prior_sizes.end(),remaining,
        [](auto value,const auto& row){return value<row.first;});
    while(prior!=index.prior_sizes.begin()) {
      if(const auto* fit=candidate((--prior)->second))return fit;
    }
    return nullptr;
  }

  bool packing_candidate(const Feature& feature) const {
    const auto& token=feature.token;
    return !feature.packing_assigned && token.standalone_bytes &&
        token.standalone_bytes<kNativeExtentBytes && !staged_objects.contains(token.object);
  }
  bool begin_packed_group(NativeFilesystemWriter& writer,std::span<const NativeContentToken> expected) {
    std::vector<std::byte> key;
    key.reserve(16+16*expected.size());
    append(key,5);
    for(const auto& token:expected) {
      append(key,token.object);
      append(key,token.revision);
    }
    work_key=detail::record_digest(key);
    if(attempted.contains(work_key))return false;
    if(policy.skip_independent_packs_at_compacted_floor ||
        (policy.automatic_pack_floor && writer.maintenance_pack_floor_preferred())) {
      // Unlike an actual preparation, a price-only refusal expires when the
      // committed layout changes, even if none of its members were edited.
      append(key,writer.recompression_generation());
      const auto refusal=detail::record_digest(key);
      if(attempted.contains(refusal))return false;
      if(writer.maintenance_pack_floor_reached(expected)) {
        remember(refusal);
        ++state.attempted_groups;
        ++state.declined_groups;
        ++state.pack_floor_refusals;
        return true;
      }
    }
    std::vector<NativeExtentSelection> selected;
    selected.reserve(expected.size());
    work_ids.clear();
    work_ids.reserve(expected.size());
    for(const auto& token:expected) {
      selected.push_back(token.extent);
      work_ids.push_back(token.object);
    }
    work.emplace(writer.prepare_shared_base(selected.front(),selected,expected,!staged_groups.empty(),false,
        NativeFilesystemWriter::SharedBaseMode::pack));
    remember(work_key);
    work_members=selected.size();
    group_trial={};
    work_batched=false;
    work_sampled_retry=work_price_retry=false;
    work_sampled_key.reset();
    ++state.attempted_groups;
    phase=Phase::preparing;
    return true;
  }
  const PackingAffinityIndex& current_packing_index() {
    if(affinity_index)return *affinity_index;
    PackingAffinityIndex index;
    std::uint32_t second=kNativeExtentBytes;
    for(const auto& [id,feature]:features) {
      (void)id;
      const auto bytes=feature.token.standalone_bytes;
      if(!bytes || bytes>=kNativeExtentBytes)continue;
      second=(std::min)(second,(std::max)(bytes,index.minimum_bytes));
      index.minimum_bytes=(std::min)(bytes,index.minimum_bytes);
    }
    // Two distinct extents must fit the independently decoded block. The
    // smallest sizes remain a lower bound as members leave the scan window.
    if(index.minimum_bytes+second>kNativeExtentBytes)return affinity_index.emplace(std::move(index));
    const auto maximum_bytes=kNativeExtentBytes-index.minimum_bytes;
    index.postings.reserve(features.size()*fragment_lanes);
    for(const auto& [id,feature]:features) {
      const auto bytes=feature.token.standalone_bytes;
      if(bytes && bytes<=maximum_bytes)append_packing_postings(index.postings,id,feature);
    }
    std::ranges::sort(index.postings);
    return affinity_index.emplace(std::move(index));
  }
  const NativeContentToken* packing_extension(std::map<std::uint64_t,Feature>::const_iterator seed,
      const NativeContentToken& peer,std::uint32_t remaining) const {
    // Look for one fitting member in the funded window with at least two
    // shared fingerprint lanes with either endpoint of the pair.
    const auto& left=seed->second.packing;
    const auto& right=features.at(peer.object).packing;
    const NativeContentToken* best=nullptr;
    unsigned best_matches=1;
    for(auto at=std::next(seed);at!=features.end();++at) {
      const auto& feature=at->second;
      const auto& token=feature.token;
      if(token.object==peer.object || token.standalone_bytes>remaining ||
          token.stored_payload_bytes<minimum_pack_extension_bytes ||
          !packing_candidate(feature) || deferred_batch_objects.contains(token.object))continue;
      unsigned left_matches=0,right_matches=0;
      for(std::size_t lane=0;lane<fragment_lanes;++lane) {
        const auto key=feature.packing[lane];
        left_matches+=key && key==left[lane];
        right_matches+=key && key==right[lane];
      }
      const auto matches=(std::max)(left_matches,right_matches);
      if(matches>best_matches || (best && matches==best_matches &&
          token.stored_payload_bytes>best->stored_payload_bytes)) {
        best=&token;
        best_matches=matches;
      }
    }
    return best;
  }
  bool propose_affinity_pack(NativeFilesystemWriter& writer,std::size_t maximum_members) {
    static_assert(fragment_lanes<=std::numeric_limits<std::uint32_t>::digits);
    struct Peer {
      const NativeContentToken* token;
      std::uint32_t lanes;
    };
    std::vector<Peer> peers;
    const auto& index=current_packing_index();
    if(index.postings.empty())return false;
    const auto& postings=index.postings;
    using PostingRange=std::ranges::subrange<std::vector<PackingPosting>::const_iterator>;
    // Keep a related family in one independently decoded block when the
    // current byte and member grants can accommodate it.
    for(auto seed=features.upper_bound(affinity_pack_after);seed!=features.end();++seed) {
      const auto previous=affinity_pack_after;
      affinity_pack_after=seed->first;
      const auto& left=seed->second;
      if(!packing_candidate(left) || deferred_batch_objects.contains(seed->first))continue;
      const auto capacity=kNativeExtentBytes-left.token.standalone_bytes;
      if(capacity<index.minimum_bytes)continue;
      peers.clear();
      std::array<PostingRange,fragment_lanes> matches{};
      std::size_t matching_lanes=0;
      for(unsigned lane=0;lane<fragment_lanes;++lane) {
        if(!left.packing[lane])continue;
        const auto range=std::ranges::equal_range(postings,Band{lane,left.packing[lane]},
            std::ranges::less{},&PackingPosting::first);
        const auto later=std::ranges::upper_bound(range,seed->first,std::ranges::less{},&PackingPosting::second);
        matches[lane]={later,range.end()};
        matching_lanes+=!matches[lane].empty();
      }
      // One shared fingerprint cannot produce a family. Skip even a long
      // posting list when it has no corroborating lane in this window.
      if(matching_lanes<2)continue;
      std::map<std::uint64_t,std::uint32_t> lane_hits;
      for(unsigned lane=0;lane<fragment_lanes;++lane) {
        for(const auto& posting:matches[lane]) {
          ++state.packing_affinity_postings_examined;
          lane_hits[posting.second]|=std::uint32_t{1}<<lane;
        }
      }
      for(const auto& [id,lanes]:lane_hits) {
        if(std::popcount(lanes)<2)continue;
        const auto match=features.find(id);
        if(match==features.end() || !packing_candidate(match->second) ||
            match->second.token.standalone_bytes>capacity || deferred_batch_objects.contains(id))continue;
        peers.push_back({&match->second.token,lanes});
      }
      if(peers.empty())continue;
      std::ranges::sort(peers,[](const Peer& a,const Peer& b) {
        const auto left_matches=std::popcount(a.lanes),right_matches=std::popcount(b.lanes);
        if(left_matches!=right_matches)return left_matches>right_matches;
        if(a.token->stored_payload_bytes!=b.token->stored_payload_bytes)
          return a.token->stored_payload_bytes>b.token->stored_payload_bytes;
        return a.token->object<b.token->object;
      });
      const std::array pair{left.token,*peers.front().token};
      const auto spare=capacity-pair.back().standalone_bytes;
      if(maximum_members>2 && spare>=index.minimum_bytes) {
        std::vector<NativeContentToken> family(pair.begin(),pair.end());
        auto remaining=spare;
        auto common_lanes=peers.front().lanes;
        std::uint64_t additional_payload=0;
        for(const auto& peer:std::span(peers).subspan(1)) {
          if(!remaining || family.size()==maximum_members)break;
          const auto shared=common_lanes&peer.lanes;
          if(peer.token->standalone_bytes>remaining || std::popcount(shared)<2)continue;
          family.push_back(*peer.token);
          common_lanes=shared;
          remaining-=peer.token->standalone_bytes;
          additional_payload+=peer.token->stored_payload_bytes;
        }
        if(additional_payload<minimum_pack_extension_bytes) {
          if(const auto* extra=packing_extension(seed,pair.back(),spare)) {
            family.resize(2);
            family.push_back(*extra);
            additional_payload=extra->stored_payload_bytes;
          }
        }
        // Spend another transaction trial when the additional stored payload
        // is at least one paged-store page. Smaller candidates retain the
        // pair and regular packing passes.
        if(additional_payload>=minimum_pack_extension_bytes) {
          std::ranges::sort(family,{},&NativeContentToken::object);
          if(begin_packed_group(writer,family)) {
            // Revisit the pair if the full family fails its size comparison.
            affinity_pack_after=previous;
            return true;
          }
        }
      }
      if(begin_packed_group(writer,pair))return true;
    }
    return false;
  }
  bool propose_packed_group(NativeFilesystemWriter& writer,std::size_t maximum_members) {
    if(propose_affinity_pack(writer,maximum_members))return true;
    auto seed=features.upper_bound(packing_after);
    while(seed!=features.end() && !packing_candidate(seed->second))++seed;
    if(seed==features.end())return false;
    std::vector<NativeContentToken> expected;
    auto last=seed;
    auto remaining=kNativeExtentBytes;
    for(auto next=seed;next!=features.end() && remaining && expected.size()<maximum_members;++next) {
      auto& feature=next->second;
      const auto bytes=feature.token.standalone_bytes;
      if(bytes>remaining || !packing_candidate(feature))continue;
      expected.push_back(feature.token);
      feature.packing_assigned=true;
      remaining-=bytes;
      last=next;
    }
    bool similar=false;
    const bool singleton=expected.size()==1;
    const auto* incumbent=singleton?nullptr:&last->second;
    const auto bytes=incumbent?incumbent->token.standalone_bytes:remaining;
    const auto* partner=representatives.empty()?nullptr:choose_packing_partner(seed->second,bytes,similar,incumbent);
    if(partner) {
      const auto& token=partner->token;
      const auto live=writer.maintenance_token(token.extent);
      if(!live || live->object!=token.object || live->revision!=token.revision) {
        representatives.erase(token.object);
        if(singleton) {
          seed->second.packing_assigned=false;
          return true;
        }
        similar=false;
      } else {
        if(incumbent) {
          last->second.packing_assigned=false;
          expected.back()=token;
        } else expected.push_back(token);
        std::ranges::sort(expected,{},&NativeContentToken::object);
      }
    }
    // Advance only to the seed so a larger skipped extent can start the
    // next group. Current members are tried once in this admitted window.
    packing_after=seed->first;
    if(expected.size()>=2 && begin_packed_group(writer,expected) && similar)++state.packing_similar_partners;
    return true;
  }
  std::optional<detail::IndexedContentSample> next_indexed_sample(NativeFilesystemWriter& writer,
      const std::function<bool(const NativeContentToken&)>& read_payload) {
    if(!update_count)return writer.maintenance_sample(cursor,first?ContentLookup::first:ContentLookup::after,
        read_payload,&sampling_metadata);
    if(next_update==update_count)return {};
    const auto extent=updates[next_update++];
    return writer.maintenance_sample(extent,ContentLookup::exact,read_payload,&sampling_metadata).value_or(
        detail::IndexedContentSample{NativeContentToken{extent},{}});
  }
  void step_indexed(NativeFilesystemWriter& writer,std::size_t maximum_members,
      std::size_t maximum_representatives,bool collect_batch,detail::NativeMaintenanceSource& owner,
      std::size_t maximum_packed_members,CatalogOpportunity opportunity) {
    // The budget limits one trial and one scan window. Existing anchors can
    // accept further windows without rewriting earlier members.
    const auto maximum=(std::min)(maximum_members,kNativeMaxDirtyExtents);
    if(refresh_base) {
      const auto selected=*refresh_base;
      refresh_base.reset();
      if(selected.inode) {
        const auto sample=writer.maintenance_sample(selected,ContentLookup::published_reference);
        if(sample && sample->payload) {
          auto feature=measure(sample->token,*sample->payload,true);
          if(feature.token.exact_base) {
            const auto content=feature.content;
            representatives.insert_or_assign(sample->token.object,std::move(feature));
            if(ordinal_history_grant) {
              prune_ordinal_history();
              const auto keys=detail::native_group_ordinal_keys(*sample->payload);
              if(std::ranges::any_of(keys,[](auto key){return key!=0;}))
                remember_ordinal_history({sample->token.object,sample->token.revision,content,keys});
            }
          }
        }
      }
      trim_representatives(maximum_representatives);
      rank_buckets(true);
      return;
    }
    if(phase==Phase::scanning) {
      const Feature* reusable=nullptr;
      const auto sample=next_indexed_sample(writer,[&](const auto& token) {
        const auto retained=representatives.find(token.object);
        const auto relocated=relocated_samples.find(token.object);
        const auto* known=retained!=representatives.end()?&retained->second:
            (relocated!=relocated_samples.end()?&relocated->second:nullptr);
        const bool can_publish_catalog=owner.coherence_writer || owner.coherence_storage;
        if(known && known->projected && known->token.revision==token.revision &&
            (!owner.automatic_compression || known->measured) &&
            (known->deltas_sampled || !can_publish_catalog) &&
            known->token.extent.inode==token.extent.inode &&
            known->token.extent.extent_index==token.extent.extent_index)reusable=known;
        return !reusable;
      });
      if(sample) {
        const auto& token=sample->token;
        if(!staged_groups.empty())++staged_scan_extents;
        if(!update_count){cursor=token.extent;first=false;}
        if(token.object) {
          if(reusable) {
            auto matched=*reusable;
            matched.token.stored_payload_bytes=token.stored_payload_bytes;
            features.insert_or_assign(token.object,std::move(matched));
            ++state.reused_features;
          } else {
            auto feature=measure(token,sample->payload.value(),true,ordinal_grant!=0);
            if(indexed_member_candidate(feature.token) || feature.token.exact_base)
              features.insert_or_assign(token.object,std::move(feature));
            else {
              features.erase(token.object);
              representatives.erase(token.object);
            }
          }
          relocated_samples.erase(token.object);
        }
        if(features.size()>=maximum)rank_buckets(true);
      } else {extent_scan_exhausted=true;rank_buckets(true);}
      return;
    }
    if(indexed_candidates_pending()) {
      propose_indexed_group(writer,maximum,maximum_members-staged_extents,collect_batch,maximum_packed_members);
      return;
    }
    if(!deferred_batch_objects.empty()) {
      emit_batch();
      return;
    }
    if(query_coherence(owner,maximum_representatives,opportunity))return;
    // Settle the AMD batch before closing this scan or deciding whether an
    // updated extent still needs a sweep to find distant candidates.
    if((update_count || extent_scan_exhausted) && !staged_groups.empty() && !batch_draining) {
      emit_batch();
      return;
    }
    if(owner.automatic_compression && maximum_packed_members>staged_extents) {
      const auto grant=(std::min)({maximum,maximum_members-staged_extents,maximum_packed_members-staged_extents});
      if(grant>=2 && propose_packed_group(writer,grant))return;
    }
    if(update_count) {
      updates_need_sweep=updates_need_sweep ||
          std::ranges::any_of(features,[](const auto& entry){return !entry.second.token.grouped;});
    }
    retain_indexed_window(maximum_representatives);
    if(extent_scan_exhausted)complete_scan(writer);
    else phase=Phase::scanning;
    const auto samples=state.sampled_extents-checkpoint_samples;
    checkpoint_due=!checkpoint_unavailable && !first && samples &&
        (phase==Phase::idle || samples>=checkpoint_window_samples);
  }
  bool refine_reference(NativeFilesystemWriter& writer,std::size_t maximum_members,bool sections) {
    const bool compare=(sections || work->progress().packed_pair_comparison) &&
        !work_batched && work_members>=2 && !work_sampled_retry;
    const auto purpose=compare?NativeSharedBaseSearchPurpose::section_comparison:NativeSharedBaseSearchPurpose::advice;
    if((compare || work_sampled_key) && writer.stage_shared_base_search(*work,work_members-1,maximum_members,purpose))
      return true;
    if(!work_sampled_key || !writer.price_shared_base_reference(*work))return false;
    ++state.cpu_reference_pairs;
    return true;
  }
  void step(NativeFilesystemWriter& writer,std::size_t maximum_members,std::size_t maximum_representatives,
      NativeGroupSearchOpportunity search,detail::NativeMaintenanceSource& owner,
      bool sections,std::size_t packing_members,bool staged_reference,bool assembled_prefix,
      CatalogOpportunity opportunity) {
    const bool can_batch=search.collect_batch && writer.maintenance_indexed();
    const bool collect_batch=can_batch && search.maximum_members;
    if(!staged_groups.empty() && !batch_draining) {
      if(!collect_batch || staged_search_members>search.maximum_members)batch_draining=true;
      else if(!work && (staged_search_members==search.maximum_members || maximum_members-staged_extents<2 ||
          staged_scan_extents>=search.maximum_members)) {
        emit_batch();
        return;
      }
    }
    if(batch_draining && !work) {
      if(staged_groups.empty()) {
        batch_draining=false;
        deferred_batch_objects.clear();
      }
      if(refresh_base) {
        step_indexed(writer,maximum_members,maximum_representatives,false,owner,0,opportunity);
        return;
      }
      if(staged_groups.empty()) {
        rank_buckets(true);
        return;
      } else {
        const bool cpu_suffix=!search.pending_prefix.empty();
        if(cpu_suffix && staged_groups.size()==search.pending_prefix.size()) {
          // Use only the current ranking while an adviser owns the batch.
          // Keep the scan window and its deferred intersections for settlement.
          propose_indexed_group(writer,(std::min)(maximum_members,kNativeMaxDirtyExtents),
              maximum_members-staged_extents,false);
          return;
        }
        auto& next=cpu_suffix?staged_groups.back():staged_groups.front();
        work.emplace(std::move(next.work));
        for(const auto id:next.ids)staged_objects.erase(id);
        work_ids=std::move(next.ids);
        work_sampled_key=std::move(next.sampled_key);work_sampled_retry=work_price_retry=false;
        work_members=next.member_count;work_batched=true;
        group_trial=next.trial;
        staged_extents-=next.member_count;staged_search_members-=next.search_members;
        if(cpu_suffix)staged_groups.pop_back();
        else staged_groups.pop_front();
        if(staged_groups.empty())staged_scan_extents=0;
        phase=Phase::preparing;
      }
    }
    if(work) {
      writer.admit_shared_base_variants(*work,packing_members!=0,work_batched && staged_reference,
          owner.automatic_compression,assembled_prefix);
      if(phase==Phase::preparing) {
        auto grant=(std::min)(search.maximum_members,maximum_members);
        if(work_batched)grant=!batch_draining && grant>staged_search_members?
            (std::min)(grant-staged_search_members,work_members-1):0;
        if(work_sampled_retry)grant=0;
        const auto window=work->search_window();
        const auto* reply=work_sampled_retry?nullptr:search.reply;
        if(window && !search.replies.empty()) {
          const auto found=std::ranges::find(search.replies,window,&NativeSharedBaseSearchReply::window);
          if(found!=search.replies.end())reply=&*found;
        }
        if(!reply && writer.stage_shared_base_search(*work,grant,maximum_members)) {
          const auto completed=work->search_window();
          if(completed && work_batched) {
            const auto searched=completed.members().size();
            staged_objects.insert(work_ids.begin(),work_ids.end());
            staged_groups.push_back({std::move(*work),std::move(work_ids),work_sampled_key,work_members,searched,group_trial});
            staged_extents+=work_members;staged_search_members+=searched;
            work.reset();phase=Phase::candidates;
            if(staged_search_members==search.maximum_members || maximum_members-staged_extents<2)emit_batch();
          } else state.search_window_ready=static_cast<bool>(completed);
        } else if((reply || !refine_reference(writer,maximum_members,sections)) && writer.advance_shared_base(*work,{},reply))
          phase=Phase::publishing;
      } else if(writer.maintenance_indexed()) {
        const auto previous_end=writer.maintenance_physical_end();
        const auto before=work->progress();
        const auto result=writer.finish_shared_base(*work);
        if(before.packed_pair_comparison && result.before_compacted_lower_bound)++state.packed_pair_comparisons;
        const bool reselected=before.reference_changed;
        learn_candidate_yield(result);
        const bool price_tie_eligible=defer_ordinal_publication && ordinal_history_grant &&
            group_trial.family==discovery_family(ordinal_lane_band);
        group_trial={};
        if(result.applied) {
          account_group(result,previous_end);
          state.advised_members_published=add(state.advised_members_published,result.advised_members);
          state.prefixed_zstd_members=add(state.prefixed_zstd_members,result.prefixed_zstd_members);
          if(result.packed_reference)++state.packed_reference_groups;
          if(result.section_reference)++state.section_reference_groups;
          else if(reselected && !result.packed_reference)++state.reselected_reference_groups;
          for(const auto id:work_ids) {
            if(std::ranges::binary_search(result.skipped_objects,id))continue;
            features.erase(id);
            representatives.erase(id);
          }
          // Even a base with no visible representative invalidates the
          // candidate ranking that included the replaced member records.
          refresh_base=result.reference;
        } else {
          if(work_sampled_key && !reselected)remember(*work_sampled_key);
          if(price_tie_eligible && !work_price_retry && result.before_compacted_lower_bound &&
              result.after_compacted_upper_bound==result.before_compacted_lower_bound) {
            // Record the actual generation in the existing bounded entry.
            // No extra key, allocation or inferred generation is needed.
            if(const auto found=attempted.find(work_key);found!=attempted.end()) {
              found->second=writer.recompression_generation();
              ++state.ordinal_lane_price_ties;
            }
          }
          ++state.declined_groups;
        }
        work.reset();work_ids.clear();phase=Phase::candidates;
      } else {
        const auto before_end=writer.maintenance_physical_end();
        // Preallocate both the outcome and the identical newly published
        // group key. No post-commit diagnostic allocation or immediate repeat.
        std::vector<std::byte> next_key;next_key.reserve(8+48*work_ids.size());append(next_key,1);
        const auto next_revision=add(writer.recompression_generation(),2);
        for(const auto id:work_ids){append(next_key,id);append(next_key,next_revision);
          const auto& hash=features.at(id).content;next_key.insert(next_key.end(),hash.begin(),hash.end());}
        prospective_key=detail::record_digest(next_key);
        remember(work_key);pending_history=1;remember(prospective_key);pending_history=2;
        const auto result=writer.finish_shared_base(*work);pending_history=0;
        if(result.applied) {
          account_group(result,before_end);
          // Source physical history remains until separately selected compaction.
          completed_sequence=0;begin_scan(writer);
        } else {forget(prospective_key);++state.declined_groups;phase=Phase::candidates;}
        work.reset();work_ids.clear();
      }
      state.owned_payload_bytes=owned_payload();return;
    }
    if(phase==Phase::idle) {
      if(completed_sequence==writer.maintenance_content_sequence())return;
      if(!begin_update_scan(writer,completed_sequence))begin_scan(writer);
      return;
    }
    if(writer.maintenance_indexed()) {
      step_indexed(writer,maximum_members,maximum_representatives,can_batch && !batch_draining,owner,packing_members,opportunity);
      return;
    }
    if(phase==Phase::scanning) {
      const auto next=writer.maintenance_next(cursor,first);
      if(next) {
        cursor=next->extent;first=false;seen[next->object]=true;
        const auto found=features.find(next->object);
        if(found!=features.end() && found->second.token.content_revision==next->content_revision) {
          found->second.token=*next;++state.reused_features;return;
        }
        const auto bytes=writer.maintenance_read(*next);
        features[next->object]=measure(*next,bytes,false);return;
      }
      for(auto it=features.begin();it!=features.end();)it=!seen[it->first]?features.erase(it):std::next(it);
      rank_buckets(false);return;
    }
    if(candidate_index==candidate_order.size()){complete_scan(writer);return;}
    const auto& ids=buckets.at(candidate_order[candidate_index].band).ids;
    if(ids.size()<2 || band_offset>=ids.size()) {
      ++candidate_index;band_offset=0;return;
    }
    const auto count=(std::min)(maximum_members,ids.size()-band_offset);
    if(count<2){band_offset=ids.size();return;}
    std::vector<NativeExtentSelection> selections;std::vector<std::byte> key;work_ids.clear();
    selections.reserve(count);key.reserve(8+count*48);append(key,1);
    for(std::size_t i=0;i<count;++i) {
      const auto found=features.find(ids[band_offset+i]);
      if(found==features.end() || !writer.maintenance_matches(found->second.token)) {
        completed_sequence=0;phase=Phase::idle;return;
      }
      const auto& feature=found->second;selections.push_back(feature.token.extent);work_ids.push_back(feature.token.object);
      append(key,feature.token.object);append(key,feature.token.revision);
      key.insert(key.end(),feature.content.begin(),feature.content.end());
    }
    band_offset+=count;work_key=detail::record_digest(key);
    if(attempted.contains(work_key))return;
    work.emplace(writer.prepare_shared_base(selections.front(),selections));work_members=count;
    ++state.attempted_groups;phase=Phase::preparing;
  }
};
NativeGroupMaintenance::NativeGroupMaintenance(NativeFileSession& session,NativeMaintenancePolicy policy) {
  if(!policy.maximum_age_ms || policy.maximum_age_ms>1000 || policy.memory_share_divisor<16 ||
      policy.memory_share_divisor>4096 || policy.maximum_cpu_busy_ppm>million ||
      !policy.work_share_ppm || policy.work_share_ppm>50000 || !policy.maximum_cpu_window_ms || policy.maximum_cpu_window_ms>2000 ||
      policy.catalog_census_maximum_ids>kCoherenceMaxCensusIds ||
      policy.catalog_census_minimum_empty_per_step>kCoherenceMaxCensusIds ||
      (policy.catalog_census_minimum_empty_per_step && !policy.catalog_census_maximum_ids) ||
      policy.ordinal_lane_maximum_representatives>kOptimizationGroupRepresentatives ||
      (policy.ordinal_lane_maximum_representatives && !policy.ordinal_lane_nominations) ||
      (policy.ordinal_lane_defer_cross_window_publication && !policy.ordinal_lane_maximum_representatives))
    throw NativeFsError(NativeFsErrorCode::invalid_operation,"invalid maintenance policy");
  const auto source=session.maintenance_source().lock();
  if(!source || !source->active.expired())throw NativeFsError(NativeFsErrorCode::invalid_operation,"maintenance controller already owned");
  auto p=std::make_unique<Impl>(source,policy);p->reservation=std::make_shared<const unsigned char>(static_cast<unsigned char>(0));
  source->active=p->reservation;impl_=std::move(p);
}
NativeGroupMaintenance::NativeGroupMaintenance(
    NativeFilesystemWriter& writer,StoreCompressionOptions encoding,DetachedCarrier) {
  if(encoding.mode!=StoreCompressionMode::automatic || !writer.maintenance_indexed() ||
     writer.maintenance_busy() || writer.poisoned() || writer.snapshot().needs_session_recovery())
    throw NativeFsError(NativeFsErrorCode::invalid_operation,"detached carrier group writer admission");
  // No managed volume, advisory backing, journal, catalog, or selector.
  // Never publish or restore advice through an invented namespace.
  auto source=std::make_shared<detail::NativeMaintenanceSource>();
  source->writer=&writer;
  source->automatic_compression=true;
  source->restore_scan=[]()->std::optional<OptimizationGroupScan>{return {};};
  source->scan_funded=[] {return false;};
  source->publish_scan=[](OptimizationGroupScan,std::span<const detail::CoherenceScanKeys>){return false;};
  source->coherence_pending=[] {return false;};
  source->advance_coherence=[] {throw std::logic_error("detached carrier coherence not admitted");};
  auto p=std::make_unique<Impl>(source,NativeMaintenancePolicy{});
  p->detached_owner=source;
  source->terminal=&p->detached_terminal;
  p->reservation=std::make_shared<const unsigned char>(static_cast<unsigned char>(0));
  source->active=p->reservation;
  impl_=std::move(p);
}
NativeGroupMaintenance::NativeGroupMaintenance(NativeGroupMaintenance&&) noexcept=default;
NativeGroupMaintenance& NativeGroupMaintenance::operator=(NativeGroupMaintenance&&) noexcept=default;
NativeGroupMaintenance::~NativeGroupMaintenance()=default;
NativeMaintenanceProgress NativeGroupMaintenance::progress() const noexcept {
  return impl_?impl_->progress():NativeMaintenanceProgress{Phase::failed};
}
bool NativeGroupMaintenance::active_group() const noexcept {
  return impl_ && impl_->active_group();
}
std::size_t NativeGroupMaintenance::active_group_members() const noexcept {
  return impl_?impl_->group_members():0;
}
bool NativeGroupMaintenance::pending() const noexcept {
  if(!impl_ || impl_->stopped)return false;
  const auto source=impl_->source.lock();
  if(!source || !source->writer || !source->terminal || *source->terminal || source->writer->poisoned())return false;
  const auto& writer=*source->writer;
  const auto image=writer.maintenance_identity();
  return impl_->discovery_pending(writer,*source,image) || source->coherence_pending();
}
void NativeGroupMaintenance::release_staged_groups() noexcept {
  if(!active_group())return;
  impl_->reset_index();
  impl_->state.phase=Phase::idle;
  impl_->state.search_window_ready=false;
  impl_->state.search_batch_ready=false;
}
void NativeGroupMaintenance::release_optional_discovery_hints() noexcept {
  if(impl_)impl_->discard_optional_hints();
}
void NativeGroupMaintenance::cancel() noexcept {
  if(impl_){
    impl_->cancel_coherence_work();impl_->reset_index();impl_->stopped=true;
    impl_->state.phase=Phase::failed;impl_->source.reset();impl_->reservation.reset();
  }
}
NativeSharedBaseSearchWindow NativeGroupMaintenance::search_window() const noexcept {
  if(!impl_ || !impl_->work || impl_->state.phase!=Phase::preparing)return {};
  const auto source=impl_->source.lock();
  if(!source || !source->writer || !source->terminal || *source->terminal || source->writer->poisoned())return {};
  return impl_->work->search_window();
}
std::vector<NativeSharedBaseSearchWindow> NativeGroupMaintenance::search_batch() const {
  std::vector<NativeSharedBaseSearchWindow> windows;
  if(!impl_ || !impl_->state.search_batch_ready)return windows;
  const auto source=impl_->source.lock();
  if(!source || !source->writer || !source->terminal || *source->terminal || source->writer->poisoned())
    return windows;
  windows.reserve(impl_->staged_groups.size());
  for(const auto& group:impl_->staged_groups)
    if(auto window=group.work.search_window())windows.push_back(std::move(window));
  return windows;
}
bool NativeGroupMaintenance::has_retained_search() const noexcept {
  return impl_ && ((impl_->work && impl_->work->search_window()) ||
      std::ranges::any_of(impl_->staged_groups,[](const auto& group) {
        return static_cast<bool>(group.work.search_window());
      }));
}
NativeMaintenanceProgress NativeGroupMaintenance::advance(const NativeMaintenanceObservation& observed,std::uint64_t now_ms,
    NativeGroupSearchOpportunity search) {
  if(!impl_)return {Phase::failed};
  auto& p=*impl_;
  p.state.search_window_ready=false;
  p.state.search_batch_ready=false;
  // A retry recommendation describes this observation only. An early
  // refusal carries no prior duty deadline forward.
  p.state.next_opportunity_delay_ms=0;
  const auto source=p.source.lock();
  if(p.stopped || !source || !source->writer || !source->terminal || *source->terminal || source->writer->poisoned()) {
    p.reset_index();p.state.phase=Phase::failed;return p.progress();
  }
  auto& writer=*source->writer;const auto image=writer.maintenance_identity();
  const bool indexed=writer.maintenance_indexed();
  if(p.image!=image) {
    const auto& relocation=source->relocation;
    p.reset_index(indexed && relocation.from==p.image && relocation.to==image);
    p.image=image;
  }
  if(!observed.sequence || observed.sequence<=p.last_observation)return p.defer(Defer::observation);
  p.last_observation=observed.sequence;
  auto resources=detail::maintenance_resources(observed,now_ms,p.policy);
  if(!resources || observed.captured_ms<p.last_capture)return p.defer(Defer::observation,true);
  if(observed.continued && observed.captured_ms!=p.last_capture)return p.defer(Defer::observation);
  const auto elapsed=p.last_capture?(std::min)(observed.captured_ms-p.last_capture,observed.cpu_window_ms):0;
  p.last_capture=observed.captured_ms;
  auto budget=group_memory_budget(*resources,indexed);
  const bool batched_work=p.work && p.work_batched;
  const bool retained_sections=p.work && !batched_work && p.work->progress().section_comparison;
  const bool offer_sections=indexed && !batched_work && !search.maximum_members && !search.collect_batch && !search.reply &&
      search.replies.empty() && p.staged_groups.empty();
  bool sections=false;
  if(retained_sections || offer_sections) {
    const auto variant=group_memory_budget(*resources,indexed,true);
    if(retained_sections || (variant.members>=3 && p.group_members()<=variant.members)) {
      budget=variant;
      sections=true;
    }
  }
  p.fragments_admitted=false;
  if(indexed && p.policy.fragment_nominations && resources->memory_allowance>fragment_nomination_scratch) {
    auto available=*resources;
    available.memory_allowance-=fragment_nomination_scratch;
    const auto fragment_budget=group_memory_budget(available,true,sections);
    if(fragment_budget.members>=(std::max)(std::size_t{2},p.group_members()) &&
        fragment_budget.representatives>=p.representative_count()) {
      *resources=available;
      budget=fragment_budget;
      p.fragments_admitted=true;
    }
  }
  const auto [maximum_members,maximum_representatives]=budget;
  if(maximum_members<2 || p.group_members()>maximum_members)return p.defer(Defer::memory,true);
  if(p.representative_count()>maximum_representatives) {
    if(p.phase!=Phase::idle)return p.defer(Defer::memory,true);
    p.trim_representatives(maximum_representatives);
  }
  const auto fits=[&](const GroupMemoryBudget& extra) {
    return p.group_members()<=extra.members && p.representative_count()<=extra.representatives;
  };
  const auto packing_budget=group_memory_budget(*resources,indexed,sections,true);
  const auto packing_members=indexed && store_zstd_available() && fits(packing_budget)?packing_budget.members:0;
  if(!packing_members)p.affinity_index.reset();
  // Fund optional trials on the live staged group without reducing the
  // ordinary scan or batch grant. Account for a simultaneous packed proposal.
  const bool staged_reference=indexed && p.active_group() &&
      fits(group_memory_budget(*resources,indexed,true,packing_members!=0));
  // Admit the additional assembled-prefix proposal without reducing the
  // existing scan window or the memory grant for its ordinary alternatives.
  const bool assembled_prefix=(sections || staged_reference) && source->automatic_compression &&
      store_zstd_available() && fits(group_memory_budget(*resources,indexed,true,packing_members!=0,true));
  const auto preserves_ordinary_grant=[&](const detail::MaintenanceResources& reduced) {
    const auto scan=group_memory_budget(reduced,indexed,sections);
    const auto packs=group_memory_budget(reduced,indexed,sections,true);
    return scan.members==maximum_members && scan.representatives==maximum_representatives &&
        (!packing_members || (packs.members==packing_members && fits(packs))) &&
        (!staged_reference || fits(group_memory_budget(reduced,indexed,true,packing_members!=0))) &&
        (!assembled_prefix || fits(group_memory_budget(reduced,indexed,true,packing_members!=0,true)));
  };
  const bool ordinary_cpu=!search.maximum_members && !search.collect_batch && !search.reply &&
      search.replies.empty() && search.pending_prefix.empty();
  const auto fund_ordinal=[&](std::size_t upper,std::size_t minimum) {
    std::size_t grant=0;
    while(grant<upper) {
      const auto trial=grant+(upper-grant+1)/2;
      const auto charge=trial*Impl::ordinal_sample_charge;
      auto reduced=*resources;
      if(charge<reduced.memory_allowance) {
        reduced.memory_allowance-=charge;
        if(preserves_ordinary_grant(reduced)){grant=trial;continue;}
      }
      upper=trial-1;
    }
    if(grant<minimum)return std::size_t{0};
    resources->memory_allowance-=grant*Impl::ordinal_sample_charge;
    return grant;
  };
  // Preserve the ordinary scan, packing and preparation shape.
  const auto ordinal_grant=p.policy.ordinal_lane_nominations && indexed && ordinary_cpu?
      fund_ordinal((std::min)(maximum_members,kNativeMaxDirtyExtents),2):0;
  std::size_t census_grant=0;
  if(p.policy.catalog_census_maximum_ids && source->coherence) {
    const auto& catalog=*source->coherence;
    const auto objects=catalog.info().objects;
    if(indexed && catalog.image()==image && objects>1 && objects<=p.policy.catalog_census_maximum_ids &&
        ordinary_cpu) {
      // The checked metadata path is already part of the ordinary group's
      // fixed scratch. Charge the additional ID allocation against the same
      // allowance, and retain it only if every selected ordinary grant fits.
      const auto charge=(std::max)(objects*sizeof(std::uint64_t),std::uint64_t(catalog.key_census_bytes()));
      if(charge<resources->memory_allowance) {
        auto reduced=*resources;
        reduced.memory_allowance-=charge;
        if(preserves_ordinary_grant(reduced)) {
          census_grant=static_cast<std::size_t>(objects);
          *resources=reduced;
        }
      }
    }
    if(!census_grant)p.discard_catalog_census();
  }
  // History has lower priority than all earlier admitted ordinary,
  // current-window and exact census work.
  const auto ordinal_history_grant=ordinal_grant?
      fund_ordinal((std::min)(maximum_representatives,p.policy.ordinal_lane_maximum_representatives),1):0;
  // Qualify only the two observed mirror geometries. Intermediate/unknown
  // widths and raw/unavailable-codec resources keep the eager route.
  const auto isolation=writer.maintenance_mirrored_isolation_unit();
  p.defer_ordinal_publication=p.policy.ordinal_lane_defer_cross_window_publication &&
      source->automatic_compression && store_zstd_available() && (isolation==4096 || isolation==kStoreCommitUnit);
  p.set_ordinal_grant(ordinal_grant,ordinal_history_grant);
  const bool new_catalog=p.new_coherence(*source,image);
  if(!writer.maintenance_has_candidates())p.reset_index();
  const bool discovering=p.discovery_pending(writer,*source,image);
  const bool reclaiming=source->coherence_pending();
  if(!discovering && !reclaiming) {
    p.set_ordinal_grant(0);
    if(source->group_append_shortfall(image,writer.recompression_generation()))return p.defer(Defer::capacity);
    p.state.phase=Phase::idle;p.state.deferral=Defer::none;return p.progress();
  }
  if(observed.foreground_pending)return p.defer(Defer::foreground);
  if(resources->cpu_busy)return p.defer(Defer::cpu);
  if(!search.pending_prefix.empty() && (search.maximum_members || search.reply || !search.replies.empty() ||
      !p.can_advance_pending_cpu(search.pending_prefix,maximum_members)))return p.defer(Defer::other_maintenance);
  if(!p.active_group() && writer.maintenance_busy())return p.defer(Defer::other_maintenance);
  const bool service_coherence=reclaiming && !p.active_group() && (p.prefer_coherence || !discovering);
  if(observed.continued && (p.phase==Phase::publishing || service_coherence ||
      (indexed && !p.active_group() && p.checkpoint_due && source->scan_funded())))return p.defer(Defer::observation);
  // Credit only fresh idle observation intervals. Time paces pending work; it
  // never discovers a candidate or overrides contention/integrity evidence.
  const auto elapsed_ns=elapsed>(std::numeric_limits<std::uint64_t>::max)()/million?
      (std::numeric_limits<std::uint64_t>::max)():elapsed*million;
  auto credit=fraction(elapsed_ns,p.policy.work_share_ppm);
  if(credit>=p.debt){credit-=p.debt;p.debt=0;}else {p.debt-=credit;credit=0;}
  const auto burst=(std::max)(std::uint64_t(1000000),add(p.predicted,p.predicted));
  p.tokens=(std::min)(burst,add(p.tokens,credit));
  if(p.debt || p.tokens<p.predicted) {
    const auto missing=add(p.debt,p.predicted>p.tokens?p.predicted-p.tokens:0);
    p.state.next_opportunity_delay_ms=missing/p.policy.work_share_ppm+(missing%p.policy.work_share_ppm!=0);
    return p.defer(Defer::duty);
  }
  const auto before=std::chrono::steady_clock::now();
  try {
    if(service_coherence) {
      const auto previous=source->coherence_compactions;
      source->advance_coherence();
      if(source->coherence_compactions!=previous && !p.representatives.empty())p.checkpoint_due=true;
      p.prefer_coherence=false;
      p.state.phase=source->coherence_pending()?Phase::preparing:p.phase;
    }else if(discovering && indexed && p.can_skip_at_floor(*source) && writer.maintenance_group_floor_reached()) {
      p.floor_generation=writer.recompression_generation();
      ++p.state.group_floor_refusals;
      p.state.phase=Phase::idle;
    }else {
      if(new_catalog) {
        p.coherence_binding=source->coherence_binding;
        p.coherence_after=0;
        p.coherence_query=0;
        p.coherence_alternate.reset();
        p.completed_sequence=0;
        if(p.phase!=Phase::idle)p.scan_revisit=true;
      }
      // Until queued groups settle, the previous cursor must remain
      // restartable. The tentative group windows only exist in this process.
      if(!indexed || observed.continued || p.active_group() ||
          !p.checkpoint_step(writer,*source,maximum_representatives,new_catalog))
        p.step(writer,maximum_members,maximum_representatives,search,*source,sections,packing_members,
            staged_reference,assembled_prefix,{observed.catalog_query_observer,census_grant,!observed.continued});
      p.prefer_coherence=true;
      p.state.phase=p.phase;
    }
    p.state.deferral=Defer::none;
  }catch(const std::bad_alloc&){p.reset_index();p.state.phase=Phase::deferred;p.state.deferral=Defer::memory;}
  catch(const NativeFsError& error) {
    p.forget_pending();
    const bool was_indexed_group=writer.maintenance_indexed() && p.work.has_value();
    p.work.reset();p.group_trial={};p.state.owned_payload_bytes=p.owned_payload();
    if(!writer.poisoned() && was_indexed_group && error.code()==NativeFsErrorCode::limit &&
        error.append_shortfall_bytes()) {
      // This plan was refused before writes. Release the other staged groups
      // so the existing reclaimer can act, and suppress duplicate work on
      // this exact published image generation.
      source->group_append_refusal={image,writer.recompression_generation(),error.append_shortfall_bytes()};
      ++p.state.declined_groups;
      p.reset_index();
      p.state.phase=Phase::deferred;p.state.deferral=Defer::capacity;
    } else if(!writer.poisoned() && error.code()==NativeFsErrorCode::limit) {
      if(was_indexed_group) {
        p.work_ids.clear();p.phase=Phase::candidates;++p.state.declined_groups;
      } else p.reset_index();
      p.state.phase=Phase::deferred;p.state.deferral=Defer::memory;
    } else if(!writer.poisoned() && (error.code()==NativeFsErrorCode::invalid_operation || error.code()==NativeFsErrorCode::not_found)) {
      p.work_ids.clear();
      if(writer.maintenance_indexed())p.state.phase=p.phase=Phase::candidates;
      else {p.completed_sequence=0;p.phase=Phase::idle;p.state.phase=Phase::scanning;}
    } else {p.reset_index();p.state.phase=Phase::failed;p.stopped=true;}
  }catch(const std::exception&){p.reset_index();p.state.phase=Phase::failed;p.stopped=true;}
  const auto elapsed_work=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-before).count();
  const auto used=elapsed_work>0?static_cast<std::uint64_t>(elapsed_work):1;
  p.state.elapsed_work_ns=add(p.state.elapsed_work_ns,used);
  p.predicted=(std::max)(used,p.predicted-p.predicted/8+used/8);
  if(used>p.tokens){p.debt=add(p.debt,used-p.tokens);p.tokens=0;}else p.tokens-=used;
  return p.progress();
}
}
