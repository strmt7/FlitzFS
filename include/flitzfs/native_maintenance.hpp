#pragma once
#include "flitzfs/native_filesystem.hpp"
namespace flitzfs {
class NativeFileSession;
namespace detail { class FixedFileCarrier; }
struct NativeDenseReclaimQuery;
struct NativeDenseInteriorOpportunity;
struct OptimizationGroupFeature;
/// One completed, checked catalog provider query (not a cached index miss).
/// The representative, if present, is borrowed only during the observer call.
struct NativeCatalogQueryReceipt {
  StoreIdentity image{},backing{};
  std::uint64_t binding=0,catalog_generation=0,live_generation=0;
  std::uint32_t band=0;
  std::uint64_t fingerprint=0;
  std::optional<std::uint64_t> alternate_after,alternate_cursor;
  const OptimizationGroupFeature* representative=nullptr;
  bool nominated=false;
};
/// Caller-owned diagnostic observer. Synchronous, non-reentrant, nonthrowing;
/// neither the observer nor borrowed receipt data is retained by the controller.
struct NativeCatalogQueryObserver {
  void* context=nullptr;
  void (*observe)(void*,const NativeCatalogQueryReceipt&) noexcept=nullptr;
};
// Trusted host collector input, not authentication or a memory reservation.
// CPU fields describe one real observation window in the same counter domain.
struct NativeMaintenanceObservation {
  std::uint64_t sequence=0,captured_ms=0;
  std::uint64_t physical_total=0,physical_available=0,commit_limit=0,commit_available=0;
  std::uint64_t cpu_total_ticks=0,cpu_busy_ticks=0,cpu_window_ms=0;
  bool valid=false,foreground_pending=false;
  // A new admission attempt with refreshed memory and the same CPU capture.
  // It can spend remaining idle credit on ordinary bounded work without publication.
  bool continued=false;
  // Optional borrowed query for this synchronous WinFsp opportunity. Leaving
  // its provider ceiling empty samples the selected ordinary file when eligible.
  const NativeDenseReclaimQuery* dense_reclaim_query=nullptr;
  // Optional borrowed interior request for one fresh WinFsp opportunity.
  // A blocked inode reaper can admit one explicit retirement at its refused checkpoint.
  const NativeDenseInteriorOpportunity* dense_interior_opportunity=nullptr;
  /// Optional shared run budget to sample an outstanding refused dense append.
  std::uint64_t dense_refused_append_runs=0;
  /// When nonzero, sample a refused reaper append and inspect at most this many queued inodes.
  std::size_t dense_reaper_backlog_inodes=0;
  /// Optional diagnostics for actual successful catalog queries in this opportunity.
  const NativeCatalogQueryObserver* catalog_query_observer=nullptr;
};
struct NativeMaintenancePolicy {
  std::uint32_t maximum_age_ms=250,memory_share_divisor=64,maximum_cpu_window_ms=2000;
  std::uint32_t maximum_cpu_busy_ppm=125000,work_share_ppm=10000;
  bool fragment_nominations=true;
  /// Skip discovery at the current compacted size floor when no advice work needs it.
  bool skip_groups_at_compacted_floor=false;
  /// Force the independent short-extent floor check at any supported geometry.
  bool skip_independent_packs_at_compacted_floor=false;
  /// Select the floor check automatically for indexed mirrored commit-unit isolation.
  bool automatic_pack_floor=true;
  /// Opt-in exact catalog ID census, only within the otherwise unused CPU group grant.
  /// Zero keeps ordinary checked lookup policy; the maximum is kCoherenceMaxCensusIds.
  std::size_t catalog_census_maximum_ids=0;
  /// Require this many actual empty provider results per census construction step.
  /// Zero preserves the explicit eager census; no demand is retained across a replaced binding.
  std::uint32_t catalog_census_minimum_empty_per_step=0;
  /// Opt-in ephemeral ordinal lane nominations on already-read current-window extents.
  /// Admit only from otherwise unused CPU group allowance; no persisted catalog keys.
  bool ordinal_lane_nominations=false;
  /// Additional opt-in bound for ordinal observations of ordinary live representatives.
  /// At most kOptimizationGroupRepresentatives, with ordinal_lane_nominations enabled.
  /// Zero keeps current-window-only nominations; no signatures persist across scans.
  std::size_t ordinal_lane_maximum_representatives=0;
  /// Opt-in delayed cross-window publication on qualified 4 KiB or full commit-unit mirrored checkpoints.
  /// Requires retained ordinal representatives and automatic Zstd-capable encoding.
  /// Other geometry and raw/unavailable-codec fallback keep eager selection.
  /// Settle before eviction or scan completion; retry a checked price tie once after layout change.
  bool ordinal_lane_defer_cross_window_publication=false;
};
enum class NativeMaintenancePhase {idle,scanning,candidates,preparing,publishing,deferred,failed};
enum class NativeMaintenanceDeferral {none,observation,foreground,cpu,memory,duty,other_maintenance,capacity};
struct NativeMaintenanceProgress {
  NativeMaintenancePhase phase=NativeMaintenancePhase::idle;
  NativeMaintenanceDeferral deferral=NativeMaintenanceDeferral::none;
  std::uint64_t sampled_extents=0,reused_features=0,attempted_groups=0,published_groups=0,declined_groups=0;
  std::uint64_t minimum_compacted_bytes_saved=0,retained_history_bytes_added=0,elapsed_work_ns=0;
  std::uint64_t next_opportunity_delay_ms=0,owned_payload_bytes=0;
  std::uint64_t checkpoints_restored=0,checkpoints_published=0;
  // Ordinary lookups may read the provider. Cached misses need only the
  // already-checked index and have their own bounded per-opportunity budget.
  std::uint64_t coherence_lookups=0,coherence_matches=0,coherence_failures=0;
  std::uint64_t coherence_cached_misses=0;
  std::uint64_t coherence_catalog_bytes=0; // Footprint of the attached checked advisory checkpoint.
  std::uint64_t coherence_compactions=0,coherence_discards=0,coherence_compacted_bytes_saved=0;
  std::uint64_t advised_members_published=0;
  std::uint64_t cpu_reference_pairs=0,reselected_reference_groups=0,section_reference_groups=0;
  std::uint64_t prefixed_zstd_members=0,packed_reference_groups=0;
  std::uint64_t packing_postings_examined=0,packing_similar_partners=0;
  std::uint64_t packing_affinity_postings_examined=0;
  std::uint64_t append_shortfall_bytes=0;
  std::uint64_t candidate_yield_observations=0;
  std::uint64_t fragment_nominations=0;
  std::uint64_t packed_pair_comparisons=0;
  /// Checkpoints whose allocation geometry ruled out any group saving.
  std::uint64_t group_floor_refusals=0;
  /// Direct packing proposals ruled out before preparing member payloads.
  std::uint64_t pack_floor_refusals=0;
  bool search_window_ready=false; // Newly staged by this opportunity.
  bool search_batch_ready=false;
  /// Completed metadata-only census steps and ready censuses in this controller.
  std::uint64_t coherence_census_steps=0,coherence_censuses_ready=0;
  /// Exact absence proofs from complete censuses, included in coherence_cached_misses.
  std::uint64_t coherence_census_misses=0;
  /// Current optional retained ID allocation, not persisted catalog footprint.
  std::uint64_t coherence_census_bytes=0;
  /// Observed empty actual query results in the current admitted binding, capped at its demand threshold.
  std::uint64_t coherence_census_demand=0;
  /// Current-window observations and all ordinal composite postings and nominated clusters.
  std::uint64_t ordinal_lane_samples=0,ordinal_lane_postings=0,ordinal_lane_groups=0;
  /// Current retained observations and conservative full scratch grant, not persisted bytes.
  std::uint64_t ordinal_lane_retained_samples=0,ordinal_lane_granted_samples=0,ordinal_lane_granted_bytes=0;
  /// Additional cross-window observations admitted and clusters including a prior representative.
  std::uint64_t ordinal_lane_history_samples=0,ordinal_lane_history_groups=0;
  /// Retained representative observations and their separate conservative scratch grant.
  std::uint64_t ordinal_lane_retained_representatives=0,ordinal_lane_granted_representatives=0,
      ordinal_lane_granted_representative_bytes=0;
  /// Deferred cross-window nominations and checked prior-only settlement nominations.
  std::uint64_t ordinal_lane_deferred_groups=0,ordinal_lane_history_only_groups=0;
  // Checked equal-bound refusals and actual once-only final-generation retries.
  std::uint64_t ordinal_lane_price_ties=0,ordinal_lane_price_retries=0;
};
// An optional, separately admitted adviser can stage source incrementally.
// A batch grant counts the aggregate non-base members across staged groups.
// Supply results by immutable window identity. While an adviser holds a
// submitted prefix, unsubmitted groups and disjoint discovered candidates
// can advance on CPU within the same resource grant.
// An empty result with no pending prefix uses CPU preparation.
struct NativeGroupSearchOpportunity {
  std::size_t maximum_members=0;
  const NativeSharedBaseSearchReply* reply=nullptr;
  bool collect_batch=false;
  std::span<const NativeSharedBaseSearchReply> replies{};
  std::span<const NativeSharedBaseSearchWindow> pending_prefix{};
};
// Event/opportunity-driven CPU baseline. Automatically discovers related
// content groups; no caller-supplied file list, online model or thread/timer.
// Invoke on the qualified low-priority serialized control context. Polling
// never proves OS priority, physical durability or complete host interference.
class NativeGroupMaintenance final {
 public:
  explicit NativeGroupMaintenance(NativeFileSession&,NativeMaintenancePolicy={});
  NativeGroupMaintenance(NativeGroupMaintenance&&) noexcept;
  NativeGroupMaintenance& operator=(NativeGroupMaintenance&&) noexcept;
  ~NativeGroupMaintenance();
  NativeMaintenanceProgress advance(const NativeMaintenanceObservation&,std::uint64_t now_ms,
      NativeGroupSearchOpportunity={});
  NativeSharedBaseSearchWindow search_window() const noexcept;
  std::vector<NativeSharedBaseSearchWindow> search_batch() const;
  bool has_retained_search() const noexcept;
  NativeMaintenanceProgress progress() const noexcept;
  bool pending() const noexcept;
  bool active_group() const noexcept;
  void release_staged_groups() noexcept;
  /// Shed optional current-window and representative lane hints and exact catalog ID census.
  /// Called by the serialized owner when other maintenance refuses resources.
  /// Does not cancel ordinary group work or retire the persisted catalog.
  void release_optional_discovery_hints() noexcept;
  std::size_t active_group_members() const noexcept;
  void cancel() noexcept;
 private:
  // Only FixedFileCarrier's scoped detached optimization may borrow its
  // exclusive standalone candidate writer. The ordinary session-based
  // managed-volume constructor and its admission are unchanged.
  friend class detail::FixedFileCarrier;
  struct DetachedCarrier {};
  NativeGroupMaintenance(NativeFilesystemWriter&, StoreCompressionOptions, DetachedCarrier);
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}
