#pragma once
#include "flitzfs/volume_head.hpp"
#include "flitzfs/optimization_state.hpp"
#include <memory>
#include <utility>

namespace flitzfs {
class IndexedCoherenceWriter;
class IndexedCoherenceStorage;
class NativeGroupMaintenance;
class NativeHybridBacking;
namespace detail {
struct NativeMaintenanceSource;
struct NativeCleanupRevision {
  std::uint64_t inode=0,before=0,after=0;
};
class NativeSealScratch;
struct NativeSealScratchOffer {
  std::uint64_t bytes=0;
  std::unique_ptr<NativeSealScratch> (*create)(std::uint64_t,StoreIoContract) noexcept=nullptr;
};
}
// Pure CPU ownership layer for the future Windows adapter. It never creates
// a driver, dispatcher, mount, worker or thread. One control thread is required.
enum class NativeSessionErrorCode {
  invalid_handle,access_denied,delete_pending,sharing_violation,
  invalid_options,limit,terminal
};
class NativeSessionError final:public std::runtime_error {
 public:
  NativeSessionError(NativeSessionErrorCode code,const char* message):std::runtime_error(message),code_(code){}
  NativeSessionErrorCode code() const noexcept{return code_;}
 private:
  NativeSessionErrorCode code_;
};
enum class NativeOpenKind {any,file,directory};
// Explicit runtime policy; stored bytes are identical. The default preserves
// historical per-open aggregation. Windows cancellation clears global intent.
enum class NativeDispositionPolicy {aggregate,windows_global};
struct NativeFileAccess {
  bool read=true,write=false,erase=false; // Already authorized by the future OS adapter.
};
// Separate already-authorized WRITE_ATTRIBUTES-like grant; data write does
// not silently grant permission to replace persisted timestamps/attributes.
struct NativeBasicAccess {bool write=false;};
// Already-authorized full descriptor access, not an ACL evaluator or a claim
// that WRITE_DAC alone authorizes owner/SACL replacement.
struct NativeSecurityAccess {bool read=false,replace=false;};
// A separately checked create/overwrite operation grant. WinFsp may remove
// implicit WRITE_DATA/DELETE from returned GrantedAccess after checking it;
// data/delete/WRITE_ATTRIBUTES bits alone must not infer this authorization.
struct NativeOverwriteAccess {bool overwrite=false,supersede=false;};
// The initial FILE_DELETE_ON_CLOSE option was checked by the FSD. It is NOT
// explicit DELETE access and publishes no pending intent before real Cleanup.
struct NativeInitialDeleteAccess {bool on_cleanup=false;};
// A value alias for ONE open instance, not another open/reference count.
// Only owning open/create/prepare APIs create contexts; Close invalidates aliases.
// Weak ownership prevents stale tokens from binding to another session.
class NativeFileHandle final {
 public:
  NativeFileHandle() noexcept=default;
 private:
  friend class NativeFileSession;
  std::weak_ptr<const void> owner_;
  std::uint64_t token_=0;
};
// Grants have already been authorized by the Windows/FSD caller. Creation
// authority on the parent and descriptor inheritance are NOT evaluated here.
struct NativeSessionCreateOptions {
  NativeFileAccess access;
  NativeBasicAccess basic_access;
  NativeSecurityAccess security_access;
  bool delete_on_close=false; // Historical durable intent, NOT the FSD initial option.
};
// Driver-facing creation options, distinct from the historical explicit
// durable initial-intent option in NativeSessionCreateOptions.
struct NativePreparedCreateOptions {
  NativeFileAccess access;
  NativeBasicAccess basic_access;
  NativeSecurityAccess security_access;
  NativeInitialDeleteAccess initial_delete;
};
struct NativeSessionCreateCommit {
  NativeFsCommit transaction;
  NativeInodeCommitInfo info;
  NativeFileHandle handle;
};
struct NativeSessionStorageCreateCommit {
  NativeFsCommit transaction;
  NativeInodeAllocationInfo state;
  NativeFileHandle handle;
};
struct NativeSessionStats {
  std::uint32_t contexts=0,cleaned=0,delete_requests=0,latched_inodes=0;
  bool fenced=true; // Table diagnostics, not an independent storage/driver verdict.
};
// Trusted startup metadata for a NEW root, published together before its head.
struct NativeVolumeSpace {
  std::uint64_t total_bytes=0,free_bytes=0;
  std::uint64_t obsolete_bytes=0; // Conservative estimate from committed history, before reader pins.
  std::uint64_t compression_shortfall_bytes=0;
  bool reclamation_worthwhile() const noexcept {
    if(free_bytes>total_bytes)return false;
    const auto used=total_bytes-free_bytes;
    return obsolete_bytes && obsolete_bytes<=used && (obsolete_bytes>=used-obsolete_bytes ||
        obsolete_bytes>free_bytes || (compression_shortfall_bytes && obsolete_bytes>=compression_shortfall_bytes));
  }
};
struct NativeVolumeRootMetadata {
  NativeBasicMetadata basic;
  std::span<const std::byte> security;
};
// Cached diagnostics, not provider authentication or OS authorization.
/// Optional dense advisory materialization policy. No mode changes file data encoding.
enum class NativeDenseAdvicePolicy {
  eager, ///< Initialize the journal during dense creation (the default).
  deferred_funded, ///< Require fresh committed foreground input before materializing.
  deferred_input_or_scrub ///< Also allow fresh verified work to seed the first useful scrub cursor.
};
enum class NativeOptimizationPhase {unbound,ready,unavailable,terminal};
struct NativeOptimizationInfo {
  NativeOptimizationPhase phase=NativeOptimizationPhase::unbound;
  OptimizationReadCode read_code=OptimizationReadCode::absent;
  std::uint64_t sequence=0,reserved_bytes=0;
  unsigned remaining_publications=0;
  bool session_ready=false;
  // All admitted areas, including unavailable/poisoned history; no I/O.
  std::uint64_t owned_area_bytes=0;
  unsigned binding_attempts=0;
  // Cached budget diagnostics, never current-input or publication authority.
  bool budgeted=false,repair_pending=false,deferred_materialization=false;
  bool deferred_scrub_funding=false; ///< Reserved unmapped area also accepts fresh scrub work.
  std::optional<std::uint64_t> settled_input_bytes,loss_input_baseline;
};
enum class NativeOptimizationBudgetProgress { unchanged,published,deferred };
struct NativeOptimizationBudgetPublication {
  NativeOptimizationBudgetProgress progress=NativeOptimizationBudgetProgress::deferred;
  NativeOptimizationInfo state;
};
enum class NativeVolumeReclaimProgress {idle,copying,ready,published,retiring,pinned,failed};
/// Work selected by one reclamation step. A selected action can defer or fail.
enum class NativeVolumeReclaimAction {
  none,prepare_image,retire_workspace,publish_image,retire_inactive_image,retire_catalog,pack_tail
};
struct NativeVolumeReclaimStep {
  NativeVolumeReclaimProgress progress=NativeVolumeReclaimProgress::idle;
  NativeVolumeReclaimAction action=NativeVolumeReclaimAction::none;
};
// Request packing only within an otherwise admitted logical reclaim. A
// stale packing candidate falls back to foreground-reconciled reclaim.
enum class NativeVolumeReclaimMode {logical_only,release_backing,include_cold,shorten_packed_tail,pack_short_inodes};
struct NativeDenseFileSpace {
  std::uint64_t file_end=0,physical_limit=0,owned_payload_bytes=0,interior_reusable_bytes=0,retired_tail_bytes=0;
  // Live OS allocation of the ordinary file, when the provider verifies it.
  std::optional<std::uint64_t> allocated_file_bytes;
};
/// Foreground credit used by the persistent seal admission policy.
struct NativeDenseSealFunding {
  /// Planned backing write bytes charged for the sealed image, selector and any file workspace.
  std::uint64_t planned_write_bytes=0;
  /// Foreground input bytes required to reserve this plan.
  std::uint64_t required_input_bytes=0;
  /// Unspent input after the saved settlement and current screen floor, when available.
  std::optional<std::uint64_t> available_input_bytes{};
  bool funded() const noexcept {
    return required_input_bytes && available_input_bytes && *available_input_bytes>=required_input_bytes;
  }
  bool operator==(const NativeDenseSealFunding&) const = default;
};
/// Modeled whole-file bytes for a seal on settled dense storage.
struct NativeDenseSealFootprint {
  std::uint64_t current_file_bytes=0;
  std::uint64_t current_fully_packed_bytes=0;
  std::uint64_t additional_advice_bytes=0;
  // Packed size assumes all surviving allocations are moved to the lowest
  // slots. A staging bound keeps the selected source and its readers intact.
  // An empty bound exceeds the stored capacity. The provider can still refuse.
  std::optional<std::uint64_t> sealed_fully_packed_bound, sealed_with_advice_fully_packed_bound;
  std::optional<std::uint64_t> staging_file_bound, staging_with_advice_file_bound;
  /// Funding quote for this workspace placement, when the session can price it.
  std::optional<NativeDenseSealFunding> funding{};
  /// Required private lease capacity in bytes, or zero for a file workspace.
  std::uint64_t private_workspace_bytes=0;
  bool operator==(const NativeDenseSealFootprint&) const = default;
};
/// File and private-memory seal quotes from one settled allocation observation.
struct NativeDenseSealWorkspaceQuotes {
  std::optional<NativeDenseSealFootprint> file,private_memory;
};
/// In-place append capacity in the settled dense allocation map.
struct NativeDenseAppendEstimate {
  std::uint64_t file_end=0,file_limit=0;
  bool image_fits=false;
  /// Empty when the configured image or backing limit cannot fund the append.
  std::optional<std::uint64_t> file_end_bound{};
  /// Mapped bytes that would have to be retired to fit the supplied provider ceiling.
  /// Empty without a matching sample, or if even an empty map cannot fit the append.
  std::optional<std::uint64_t> minimum_retirement_bytes{};
};
/// Point-in-time ordinary-file capacity after the provider's disk reserve.
struct NativeDenseProviderSpace {
  /// Verified physical EOF in bytes.
  std::uint64_t file_end=0;
  /// Sampled absolute file end, equal to EOF when the provider has zero growth headroom.
  std::uint64_t provider_file_end=0;
};
namespace detail {
struct NativeDenseAppendObservation {
  NativeDenseProviderSpace provider;
  NativeDenseAppendEstimate estimate;
};
}
/// Current byte budgets for a preserved-encoding dense image copy.
struct NativeDenseReclaimEstimate {
  std::uint64_t source_append_end=0,source_mapped_bytes=0,copy_end_bound=0;
  std::uint64_t file_end=0,file_limit=0;
  bool deferred_image_fits=false,early_image_fits=false;
  // Each bound includes the existing file. An empty bound means the modeled
  // image or configured backing limit cannot fund that upper bound.
  std::optional<std::uint64_t> deferred_file_end_bound{},early_file_end_bound{};
  // Peak across copying and then appending once the source range has retired.
  // The estimate takes no credit for shortening the file.
  std::optional<std::uint64_t> early_file_end_after_release_bound{};
  bool operator==(const NativeDenseReclaimEstimate&) const = default;
};
/// Source of an advisory interior-space quote.
struct NativeDenseInteriorSource {
  StoreIdentity image{};
  std::uint64_t epoch=0,generation=0;
  bool operator==(const NativeDenseInteriorSource&) const = default;
};
/// Independent budgets for a read-only comparison of selected indexed ownership.
struct NativeDenseOwnershipBudget {
  std::size_t maximum_steps=0;
  std::uint64_t maximum_object_work_bytes=0,maximum_image_read_bytes=0;
  /// Selector bytes are charged separately from the two image snapshots.
  std::uint64_t maximum_selector_read_bytes=0;
};
namespace detail {
struct NativeDenseOwnershipBinding {
  // The allocation revision is local to this live allocator. Zero provider
  // revision means continuity is unknown, not a verified unchanged backing.
  std::uint64_t allocation_revision=0,provider_content_revision=0;
  bool operator==(const NativeDenseOwnershipBinding&) const=default;
};
struct NativeDenseOwnershipState {
  NativeDenseFileSpace space;
  NativeDenseProviderSpace provider;
  NativeDenseOwnershipBinding binding;
};
struct NativeDenseOwnershipShadow {
  NativeDenseInteriorSource source;
  PagedObjectDifference comparison;
  NativeDenseOwnershipState allocation;
  std::uint64_t selector_read_bytes=0;
};
}
/// Point-in-time ownership of the currently selected dense image.
struct NativeDenseReaderOwnership {
  NativeDenseInteriorSource source;
  std::uint64_t current_readers=0,superseded_readers=0;
  /// The managed aliases and registered readers did not explain exact ownership.
  bool untracked_image_owners=false;
  bool operator==(const NativeDenseReaderOwnership&) const = default;
};
/// Bytes observed or modeled for an ordinary paired image.
struct NativeDenseInteriorEstimate {
  NativeDenseInteriorSource source;
  /// Current backing-file EOF.
  std::uint64_t current_file_bytes=0;
  /// Mapped bytes in gaps between protected logical windows.
  std::uint64_t retired_mapped_bytes=0;
  /// Modeled minimum backing-file EOF after full retirement and packing.
  std::uint64_t minimum_packed_file_bytes=0;
  bool operator==(const NativeDenseInteriorEstimate&) const = default;
};
enum class NativeDenseInteriorProgress {unavailable,pending,complete};
enum class NativeDenseInteriorReaderPolicy {no_readers,current_checkpoint};
struct NativeDenseInteriorStep {
  NativeDenseInteriorProgress progress=NativeDenseInteriorProgress::unavailable;
  std::uint64_t work_used=0;
  /// Complete quotes only. Empty completion means there are no mapped candidate windows.
  std::optional<NativeDenseInteriorEstimate> estimate;
};
enum class NativeDenseInteriorRetirementProgress {unavailable,pending,complete,failed};
struct NativeDenseInteriorRetirementStep {
  NativeDenseInteriorRetirementProgress progress=NativeDenseInteriorRetirementProgress::unavailable;
  std::uint64_t work_used=0,retired_mapped_bytes=0;
};
struct NativeDenseReclaimQuery {
  std::uint64_t protected_growth=0,maximum_run_visits=0;
  // Current provider ceiling expressed as an absolute file end.
  std::optional<std::uint64_t> provider_file_end{};
  // Empty retains the source through the burst. Otherwise this prices
  // the protected append completed before the source range retires.
  std::optional<std::uint64_t> growth_before_release{};
};
enum class NativeDenseReclaimChoice {unavailable,append_in_place,copy_first,capacity_pressure};
struct NativeDenseReclaimAdvice {
  NativeDenseReclaimChoice choice=NativeDenseReclaimChoice::unavailable;
  StoreIdentity source_image{};
  std::uint64_t source_generation=0;
  std::optional<std::uint64_t> append_file_end_bound{},copy_file_end_bound{};
  bool operator==(const NativeDenseReclaimAdvice&) const = default;
};
struct NativeStartupRepairImage {
  std::shared_ptr<StoreByteIo> backing;
  StoreIdentity identity{};
};
// Called only with a held, independently verified selector after append
// repair is refused. The provider owns the target across a failed switch.
using NativeStartupRepairProvider=std::function<NativeStartupRepairImage(const NativeVolumeHeadInfo&)>;
namespace detail {
class NativeVolumeFileReclaimer;
class NativeVolumeRangeWake;
}

/// Own a resumable dense volume inspection without pinning its backing.
class NativeDenseInteriorScan final {
 public:
  NativeDenseInteriorScan() noexcept;
  ~NativeDenseInteriorScan();
  NativeDenseInteriorScan(NativeDenseInteriorScan&&) noexcept;
  NativeDenseInteriorScan& operator=(NativeDenseInteriorScan&&) noexcept;
 private:
  friend class detail::NativeVolumeFileReclaimer;
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
/// A caller-owned interior inspection or retirement request for one idle maintenance turn.
struct NativeDenseInteriorOpportunity {
  /// Scan owned by the caller for the duration of this synchronous opportunity.
  NativeDenseInteriorScan& scan;
  /// Maximum charged work in this turn.
  std::uint64_t maximum_work=0;
  /// Maximum retained intervals, subject to current idle memory allowance.
  std::size_t maximum_intervals=0;
  /// Source required by the caller, when supplied.
  std::optional<NativeDenseInteriorSource> expected{};
  /// Explicit retirement limit in 64 KiB units. Empty requests a read-only estimate.
  std::optional<std::uint64_t> maximum_retired_units{};
};

class NativeFileSession final {
 public:
  static constexpr std::size_t max_contexts=256;
  // Experimental aggregate ownership ceiling, not a product sizing policy.
  static constexpr unsigned max_optimization_bindings=4;
  /// Own an admitted native writer and use aggregate delete disposition.
  /// @param[in] writer Healthy native writer with file-context support. Ownership is transferred.
  /// @return Session with an empty handle table and exclusive writer ownership.
  static NativeFileSession create(NativeFilesystemWriter writer);
  /// Own an admitted native writer with an explicit delete disposition policy.
  /// @param[in] writer Healthy native writer with file-context support. Ownership is transferred.
  /// @param[in] policy Runtime rule for aggregating or cancelling delete requests.
  /// @return Session with an empty handle table and exclusive writer ownership.
  static NativeFileSession create(NativeFilesystemWriter writer,NativeDispositionPolicy policy);
  /// Publish and select a new flat volume on qualified custom backings under exclusive provider ownership.
  /// @param[in,out] empty_head New backing for the volume selector.
  /// @param[in] volume_identity Nonzero stable volume identity.
  /// @param[in,out] empty_image Distinct new backing for the native image.
  /// @param[in] image_identity Nonzero image identity distinct from the volume identity.
  /// @param[in] foreground Encoding policy for ordinary writes.
  /// @param[in] checkpoints Flat object store checkpoint layout options.
  /// @param[in] policy Runtime delete disposition policy.
  /// @param[in] root Optional initial root-directory metadata.
  /// @return Session owning the published image and selector.
  static NativeFileSession create_volume(std::shared_ptr<StoreByteIo> empty_head,
      StoreIdentity volume_identity,std::shared_ptr<StoreByteIo> empty_image,
      StoreIdentity image_identity,StoreCompressionOptions foreground={},
      StoreCheckpointOptions checkpoints={},NativeDispositionPolicy policy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  /// Publish and select a new indexed volume under exclusive provider ownership.
  /// @param[in,out] empty_head New backing for the selector.
  /// @param[in] volume_identity Nonzero stable volume identity.
  /// @param[in,out] empty_image Distinct new backing for the mirrored indexed image.
  /// @param[in] image_identity Nonzero image identity distinct from the volume identity.
  /// @param[in] limits Admitted image capacity in bytes.
  /// @param[in] foreground Encoding policy for ordinary writes.
  /// @param[in] policy Runtime delete disposition policy.
  /// @param[in] root Optional initial root-directory metadata.
  /// @param[in] placement Provider-declared image placement.
  /// @param[in] data_layout Initial small-file storage policy.
  /// @param[in] head_layout Selector root-slot layout.
  /// @param[in] image_layout Requested mirrored image bank layout.
  /// @return Indexed session owning the published image and selector.
  static NativeFileSession create_indexed_volume(std::shared_ptr<StoreByteIo> empty_head,
      StoreIdentity volume_identity,std::shared_ptr<StoreByteIo> empty_image,
      StoreIdentity image_identity,PagedStoreLimits limits,StoreCompressionOptions foreground={},
      NativeDispositionPolicy policy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={},
      NativeVolumePlacement placement=NativeVolumePlacement::external,
      NativeIndexedDataLayout data_layout=NativeIndexedDataLayout::extents,
      NativeVolumeHeadLayout head_layout=NativeVolumeHeadLayout::legacy,
      PagedStoreBankLayout image_layout=PagedStoreBankLayout::shared);
  /// Publish and select a new bounded paged volume with mirrored payloads and shared-base capability.
  /// @param[in,out] empty_head New backing for the volume selector.
  /// @param[in] volume_identity Nonzero stable volume identity.
  /// @param[in,out] empty_image Distinct new backing for the native image.
  /// @param[in] image_identity Nonzero image identity distinct from the volume identity.
  /// @param[in] limits Admitted image capacity in bytes.
  /// @param[in] foreground Encoding policy for ordinary writes.
  /// @param[in] policy Runtime delete disposition policy.
  /// @param[in] root Optional initial root-directory metadata.
  /// @return Session owning the selected bounded paged image and selector.
  static NativeFileSession create_paged_volume(std::shared_ptr<StoreByteIo> empty_head,
      StoreIdentity volume_identity,std::shared_ptr<StoreByteIo> empty_image,StoreIdentity image_identity,
      PagedStoreLimits limits,StoreCompressionOptions foreground={},
      NativeDispositionPolicy policy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  // Trusted serialized maintenance control. No automatic resource grant,
  // advisory-credit spending, scheduler or GPU launch is implied.
  NativeFilesystemWriter::SharedBaseWork prepare_shared_base(NativeExtentSelection,
      std::span<const NativeExtentSelection>);
  bool advance_shared_base(NativeFilesystemWriter::SharedBaseWork&);
  NativeSharedBaseCommit finish_shared_base(NativeFilesystemWriter::SharedBaseWork&);
  /// Resume a selected volume after the previous controller, dispatcher and contexts retire.
  /// Use closed indexed recovery when persisted lifetimes still need resolution.
  /// @param[in,out] head Selector backing under exclusive provider ownership.
  /// @param[in] volume_identity Previously verified volume identity.
  /// @param[in] expected_epoch Previously observed selector epoch.
  /// @param[in] resolver Provider mapping from selected image ID to its backing.
  /// @param[in] foreground Encoding policy for ordinary writes.
  /// @param[in] policy Runtime delete disposition policy.
  /// @return Session for the verified selected image.
  static NativeFileSession resume_volume(std::shared_ptr<StoreByteIo> head,
      StoreIdentity volume_identity,std::uint64_t expected_epoch,
      const NativeVolumeImageResolver& resolver,StoreCompressionOptions foreground={},
      NativeDispositionPolicy policy=NativeDispositionPolicy::aggregate);
  // Explicit serialized control operation, never called by ordinary I/O.
  // Adopted resolved contexts/tokens/grants survive; no synthetic Cleanup/Close.
  // Candidate policy is separate from the retained foreground write policy.
  NativeVolumeHeadInfo compact_volume(std::shared_ptr<StoreByteIo> empty_target,
      StoreIdentity new_image_identity,StoreCompressionOptions candidate={},
      StoreCheckpointOptions checkpoints={});
  NativeVolumeHeadInfo recompress_volume(std::shared_ptr<StoreByteIo> empty_target,
      StoreIdentity new_image_identity,StoreCompressionOptions candidate={},
      StoreCheckpointOptions checkpoints={});
  // Prepare a fresh image under the same serial control as foreground calls.
  // Each advance copies at most one live object. A committed source change
  // invalidates the candidate before another copy or any head publication.
  enum class RecompressionProgress { copying,ready,stale,declined };
  void begin_recompression(std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_image,
      StoreCompressionOptions compression={},StoreCheckpointOptions checkpoints={});
  RecompressionProgress advance_recompression();
  // Optional bounded input for an external match finder. The caller may
  // compute outside the session control lock and submit only on a later call.
  std::optional<StoreRecompressionInput> next_recompression_input() const;
  RecompressionProgress advance_recompression(std::uint64_t object_id,
      std::span<const StoreMatchProposal> matches);
  // No I/O, allocation, discovery, GPU work or publication. Returns nothing
  // after cancellation, failure, source mutation, terminal state or handoff.
  // Repeated reads do not mean another completed step; bind image/generation/object.
  std::optional<StoreRecompressionFeedback> recompression_feedback() const noexcept;
  NativeVolumeHeadInfo publish_recompression();
  void cancel_recompression() noexcept;
  // A controller supplies one observed quiet opportunity and a qualified
  // fresh target. Suppress repeated attempts on the same acknowledged image.
  bool begin_idle_recompression(std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_image,
      StoreCompressionOptions compression={},StoreCheckpointOptions checkpoints={});
  // Repack the selected indexed image, preserving existing object encodings.
  // Use the same serialized advance, publish and cancel calls as idle recompression.
  bool begin_idle_compaction(std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_image,
      PagedRewriteMode=PagedRewriteMode::exact_checkpoint);
  bool idle_compaction_context_ready() const noexcept;
  // Cached funding and source checks. The screened copy still needs freshly
  // admitted idle work and a durable reservation before it writes a candidate.
  bool idle_cold_compaction_pending() const noexcept;
  // Observe the current matching idle paged candidate without backing I/O.
  std::optional<PagedRewriteProgress> idle_compaction_progress() const noexcept;
  bool idle_compaction_preparation_pending() const noexcept;
  // Requires a ready idle candidate and a separate quiet publication window.
  // An empty result indicates measured savings did not justify a handoff.
  std::optional<NativeVolumeHeadInfo> publish_idle_recompression();
  // One explicit CPU recovery attempt for a failed maintenance transition only.
  // Retire the old head owner, independently select/compare, repair selected
  // metadata and resume the SAME context table. No failed-target retry/fallback.
  // Failure remains terminal with images/contexts retained and no second attempt.
  NativeVolumeHeadInfo recover_volume();
  /// Restore indexed redundancy and finish durable lifetimes before writable admission.
  /// The caller confirms exclusive ownership and retirement of the previous dispatcher and contexts.
  /// @param[in,out] head Selector backing to verify and update if recovery publishes a replacement.
  /// @param[in] volume_identity Previously verified volume identity.
  /// @param[in] expected_epoch Previously observed selector epoch.
  /// @param[in] resolver Provider mapping from selected image ID to its backing.
  /// @param[in] foreground Encoding policy for ordinary writes.
  /// @param[in] policy Runtime delete disposition policy.
  /// @param[in] repair_target Optional provider for a fresh image when append repair is refused.
  /// @return Writable session for the recovered selected image.
  static NativeFileSession resume_closed_indexed_volume(std::shared_ptr<StoreByteIo> head,
      StoreIdentity volume_identity,std::uint64_t expected_epoch,const NativeVolumeImageResolver& resolver,
      StoreCompressionOptions foreground={},NativeDispositionPolicy policy=NativeDispositionPolicy::aggregate,
      const NativeStartupRepairProvider& repair_target={});
  /// @return Owned selector state from the last accepted publication.
  /// @throws NativeSessionError If this session lacks volume authority or is terminal.
  NativeVolumeHeadInfo volume_info() const;
  // Uses the selected writer's aligned append boundary, including
  // trailing bytes left outside the selected checkpoint after recovery.
  NativeVolumeSpace indexed_volume_space() const;
  // Reports the packed backing independently of the mounted namespace usage.
  std::optional<NativeDenseFileSpace> dense_file_space() const;
  /// Sample ordinary-file disk headroom on the serialized session owner.
  /// The provider verifies the current EOF and applies its volume reserve and file limit.
  /// The sample leaves admission to the next write, including checks for live memory and disk space.
  /// @return Current EOF and sampled maximum file end, or empty when unavailable.
  /// @throws std::runtime_error If the provider cannot query the opened volume or its lifetime ends.
  std::optional<NativeDenseProviderSpace> observe_dense_provider_space() const;
  /// Compare an independently audited earlier snapshot with the current selected indexed checkpoint.
  /// Call on the serialized session owner. Open and audit the input views separately;
  /// this observation never replaces writable admission or the full CPU audit.
  /// @param[in] baseline Retained, independently audited snapshot of this exact image backing.
  /// @param[in] current Snapshot of the writer's exact current checkpoint.
  /// @param[in] budget Tree, changed-record, image-read and separate selector-read limits.
  /// @return Complete changed ownership and settled allocator/provider observation, or empty if unavailable.
  /// @throws NativeFsError If the comparison or paired selector detects inconsistent storage.
  /// Provider observation failures can also propagate. No write admission is implied.
  std::optional<detail::NativeDenseOwnershipShadow> observe_dense_ownership_shadow(
      const NativeFilesystemSnapshot& baseline,const NativeFilesystemSnapshot& current,
      NativeDenseOwnershipBudget budget) const;
  /// Estimate the file-backed seal from the current allocation and rewrite plan.
  /// Call on the serialized session owner. This issues no provider I/O or admission.
  /// @return Settled dense footprint and current funding quote, or empty if no seal can be priced.
  std::optional<NativeDenseSealFootprint> estimate_dense_seal_footprint() const;
  /// Price the dense seal for the specified workspace on the serialized session owner.
  /// This performs no provider I/O, resource reservation or fallback to another workspace placement.
  /// @param[in] private_workspace_bytes Available private workspace in bytes. Zero prices the file workspace.
  /// @return Modeled backing footprint, required private lease and current funding, or empty if the plan cannot be priced.
  std::optional<NativeDenseSealFootprint> estimate_dense_seal_footprint(std::uint64_t private_workspace_bytes) const;
  /// Price the specified workspace within a shared allocation map work budget.
  /// @param[in] private_workspace_bytes Available private workspace in bytes. Zero prices the file workspace.
  /// @param[in] maximum_run_visits Shared budget for source and advice run counts, in addition to fixed tree lookups and boundary probes.
  /// @return Complete read-only quote, or empty when unavailable or the budget is zero or exhausted.
  std::optional<NativeDenseSealFootprint> estimate_dense_seal_footprint(std::uint64_t private_workspace_bytes,
      std::uint64_t maximum_run_visits) const;
  /// Compare file and memory workspaces on the serialized session owner without provider I/O.
  /// @param[in] private_workspace_bytes Available private workspace in bytes. Zero requests the file quote alone.
  /// @param[in] maximum_run_visits Work allowed for the single allocation observation, or empty for a full scan if needed.
  /// @return Complete quotes for available plans. Both entries are empty if allocation is unsettled or the allowance is exhausted.
  NativeDenseSealWorkspaceQuotes compare_dense_seal_workspaces(std::uint64_t private_workspace_bytes,
      std::optional<std::uint64_t> maximum_run_visits={}) const;
  /// Compare appending in place with copying first. Price the copy with the old
  /// image held through the append and with its range retired before the append.
  /// Walks overlapping allocation runs on the serialized session owner without
  /// provider I/O. It assumes no writes during the copy. The provider decides admission.
  /// @param[in] protected_growth Upper bound in bytes on the subsequent append
  /// in either image, including metadata and replicas.
  /// @return Both estimates for an eligible raw dense session, or empty when
  /// the layout or current work prevents an estimate.
  std::optional<NativeDenseReclaimEstimate> estimate_dense_reclaim(std::uint64_t protected_growth) const;
  /// Estimate both schedules within one allocation map work budget.
  /// Uses the same serialized owner and read-only inputs as the full estimate.
  /// @param[in] protected_growth Upper bound in bytes on the subsequent protected append.
  /// @param[in] maximum_run_visits Shared budget for allocation run counts, in addition to fixed tree lookups and boundary probes.
  /// @return Complete estimate, or empty when unavailable or the budget is zero or exhausted.
  std::optional<NativeDenseReclaimEstimate> estimate_dense_reclaim(std::uint64_t protected_growth,
      std::uint64_t maximum_run_visits) const;
  /// Estimate reclaimable mapped windows and the fully packed file size on the serialized session owner.
  /// Reads selectors and index metadata. A complete estimate grants no allocation or write authority.
  /// @param[in] maximum_work Shared budget for selectors, pages, records, replica segments and allocation runs.
  /// @param[in] expected Optional prior source. A mismatch returns empty before inspecting the backing.
  /// @return Fresh estimate, or empty when no candidate exists or work, ownership or checkpoint state defers inspection.
  /// @throws std::bad_alloc If the inspection workspace could not be allocated.
  std::optional<NativeDenseInteriorEstimate> estimate_dense_interior_reclaim(std::uint64_t maximum_work,
      std::optional<NativeDenseInteriorSource> expected={}) const;
  /// Advance a read-only interior estimate on the serialized session owner.
  /// @param[in,out] scan Owned continuation. Invalidation and completion release its workspace.
  /// @param[in] maximum_work Work allowance for this turn. Final root verification needs at least nine units in one turn.
  /// @param[in] maximum_intervals Bound on retained protected intervals and candidate ranges. Zero discards the scan.
  /// @param[in] expected Optional prior source. A mismatch discards the scan before backing I/O.
  /// @param[in] readers Allow only exact current-checkpoint readers in the opt-in policy. Earlier and unexplained owners still defer inspection.
  /// @return Progress, work consumed and a complete estimate when mapped candidates exist.
  /// @throws std::bad_alloc If the inspection workspace could not be allocated.
  NativeDenseInteriorStep advance_dense_interior_reclaim(NativeDenseInteriorScan& scan,std::uint64_t maximum_work,
      std::size_t maximum_intervals,std::optional<NativeDenseInteriorSource> expected={},
      NativeDenseInteriorReaderPolicy readers=NativeDenseInteriorReaderPolicy::no_readers) const;
  /// Retire mapped allocation units from one directory on the serialized session owner.
  /// Account for current readers and confirm both selector and paged root pairs before updating allocation.
  /// @param[in,out] scan Owned continuation. Invalidation and completion release its workspace.
  /// @param[in] maximum_work Work allowance for this turn's inspection. A final confirmation needs nine units.
  /// @param[in] maximum_intervals Bound on retained intervals. Zero discards the scan.
  /// @param[in] expected Optional prior source. A mismatch discards the scan before backing I/O.
  /// @param[in] maximum_retired_units Maximum 64 KiB units to retire. Zero or a changed limit discards the scan.
  /// @return Pending inspection, complete with the bytes retired, unavailable, or failed with the session fenced.
  /// @throws std::bad_alloc If the inspection workspace could not be allocated before any update.
  NativeDenseInteriorRetirementStep advance_dense_interior_retirement(NativeDenseInteriorScan& scan,
      std::uint64_t maximum_work,std::size_t maximum_intervals,std::optional<NativeDenseInteriorSource> expected={},
      std::uint64_t maximum_retired_units=1);
  /// Observe selected image readers on the serialized session owner without backing I/O.
  /// The counts describe an ordinary dense image and confer no reuse authority.
  /// @return Checkpoint-bound current and older readers, or empty when the selected writer is unavailable.
  std::optional<NativeDenseReaderOwnership> observe_dense_reader_ownership() const;
  /// Price an exact refused append in place on the serialized session owner.
  /// Uses the settled map without provider I/O or write admission.
  /// @param[in] demand Completed encoded plan reported by a capacity refusal.
  /// @param[in] maximum_run_visits Budget for counting the append's allocation runs.
  /// @param[in] provider_space Optional ceiling with the same physical EOF as the settled map.
  /// @return Configured-capacity estimate and optional retirement lower bound, or empty for a stale plan or unavailable accounting.
  std::optional<NativeDenseAppendEstimate> estimate_refused_dense_append(const PagedStoreAppendDemand& demand,
      std::uint64_t maximum_run_visits,std::optional<NativeDenseProviderSpace> provider_space={}) const;
  /// Price a dense append opportunity on the serialized session owner.
  /// This consumes a supplied observation and makes no provider calls.
  /// @param[in] query Protected append budget, current provider ceiling and optional reader release point.
  /// @return Advisory choice and modeled bounds for the source generation, or unavailable if the input or work budget is incomplete.
  NativeDenseReclaimAdvice advise_dense_reclaim(const NativeDenseReclaimQuery& query) const;
  /// @return Whether the active indexed writer has a pending payload repair.
  bool indexed_payload_repair_pending() const noexcept;
  /// @return The storage generation of a verified capacity-blocked repair, or zero if unavailable.
  std::uint64_t indexed_capacity_repair_generation() const noexcept;
  /// Advance one verified payload repair on the serialized idle owner.
  /// A repair preserves namespace state, file contexts and logical object generations.
  /// @return Idle, checked, repaired or awaiting capacity.
  PagedPayloadRepairProgress repair_indexed_payload();
  /// @return Whether the active indexed writer supports a verified payload scan.
  bool indexed_payload_scrub_eligible() const noexcept;
  /// Read one bounded scrub step from the selected index on the serialized owner.
  /// The writer owns the cursor, whose range is fixed when the pass begins.
  /// @param[in] utc UTC in 100-nanosecond ticks since 1601. Zero skips advisory restoration and checkpoint staging.
  /// @param[in] budget Maximum objects, per-object work bytes and optional non-throwing yield callback.
  /// @return Scan progress, verified bytes and an optional resumable position.
  PagedPayloadScrubResult scrub_indexed_payload(std::uint64_t utc=0,const PagedPayloadScrubBudget& budget={});
  /// Publish a staged scrub position after an admitted scan while foreground work is idle.
  /// An explicit deferred-input-or-scrub reservation can seed its first useful pair here.
  /// @return Whether the advisory checkpoint was durably published.
  bool checkpoint_indexed_payload_scrub();
  /// Observe persistent work on the serialized session owner.
  /// @param[in] allow_cold Include cold-codec work when true. Otherwise use logical-only reclamation.
  /// @return Whether the eligible provider has work for the selected mode.
  bool persistent_reclamation_pending(bool allow_cold=false) const;
  /// Observe persistent work for the requested placement and maintenance mode.
  /// @param[in] mode Kind of reclamation to consider.
  /// @param[in] private_workspace_bytes Available private workspace in bytes. Zero excludes private-workspace sealing.
  /// @return Whether the eligible provider has work within the specified mode.
  bool persistent_reclamation_pending(NativeVolumeReclaimMode mode,std::uint64_t private_workspace_bytes=0) const;
  /// @return Whether the inactive image is unpinned and eligible for bounded retirement.
  bool inactive_image_retirement_ready() const noexcept;
  /// Advance one persistent reclamation step on the serialized session owner.
  /// @param[in] next_identity Factory called only when a new image starts. An empty factory skips new image creation.
  /// @param[in] allow_cold Include cold-codec work when true. Otherwise use logical-only reclamation.
  /// @param[in] scratch Optional private workspace offer for sealing.
  /// @return Progress of the admitted step.
  NativeVolumeReclaimProgress advance_persistent_reclamation(const std::function<StoreIdentity()>& next_identity,
      bool allow_cold=false,detail::NativeSealScratchOffer scratch={});
  /// Advance one reclamation step on the serialized session owner.
  /// With release_backing and an empty identity source, eligible dense tail work can proceed while a copy is pending.
  /// @param[in] next_identity Factory called when starting a new image, or empty to skip new image creation.
  /// @param[in] mode Requested work. Cold codec screening and sealing require include_cold.
  /// @param[in] scratch Optional private workspace offer for sealing.
  /// @return Progress of the admitted step.
  /// @throws NativeFsError If the session is fenced or moved from. Uncertain publication can propagate provider errors.
  NativeVolumeReclaimProgress advance_persistent_reclamation(const std::function<StoreIdentity()>& next_identity,
      NativeVolumeReclaimMode mode,detail::NativeSealScratchOffer scratch={});
  /// Advance the same serialized step and report its selected backing action.
  /// @param[in] next_identity Factory called when starting a new image, or empty to skip new image creation.
  /// @param[in] mode Requested work.
  /// @param[in] scratch Optional private workspace offer for sealing.
  /// @return Step progress and action for attributing any provider work.
  /// @throws NativeFsError If the session is fenced or moved from. Uncertain publication can propagate provider errors.
  NativeVolumeReclaimStep advance_persistent_reclamation_step(const std::function<StoreIdentity()>& next_identity,
      NativeVolumeReclaimMode mode,detail::NativeSealScratchOffer scratch={});
  // One memory-only cleanup step after a fresh resource observation.
  bool shed_persistent_seal_scratch(std::uint64_t retained_bytes) noexcept;
  void cancel_persistent_reclamation() noexcept;
  // Explicit managed-volume control; reject pending/staged maintenance.
  // Preserve live contexts and return cached scalars without post-commit I/O.
  NativeWorkloadInfo enable_workload_accounting();
  // Diagnostic, not current-integrity or credit authority. No I/O/allocation.
  NativeWorkloadInfo workload_info() const noexcept;
  // Explicit trusted control, serialized with session calls. The provider has
  // already reserved/nonaliased this area and authorized the helper. One binding
  // attempt per session; failures retain the area and do not fence user data.
  NativeOptimizationInfo create_optimization_area(std::shared_ptr<StoreByteIo>,
      unsigned publication_limit=1);
  NativeOptimizationInfo resume_optimization_area(std::shared_ptr<StoreByteIo>,
      std::uint64_t expected_sequence,unsigned publication_limit=1);
  // Separate controlled recovery: only unavailable/poisoned advice, NEW area,
  // empty policy. Retain every former backing/lease until session retirement.
  // The provider must publish/retain its selected-area mapping independently;
  // this operation never changes a data head or manufactures durable mapping.
  // Healthy state cannot be rebuilt to reset its publication allowance.
  NativeOptimizationInfo rebuild_optimization_area(std::shared_ptr<StoreByteIo>,
      unsigned publication_limit=1);
  NativeOptimizationInfo publish_optimization_state(const OptimizationState&);
  // Separately controlled input-funded advisory protocol. No normal-I/O caller.
  NativeOptimizationInfo create_budgeted_optimization_area(std::shared_ptr<StoreByteIo>,
      unsigned publication_limit=1);
  /// @return Whether fresh foreground input could fund an unmapped dense advisory area on an idle turn.
  /// This cached query issues no provider I/O and does not grant publication authority.
  bool deferred_advice_pending() const noexcept;
  /// Materialize the deferred dense advisory area on the serialized, already admitted idle owner.
  /// @return True only when the existing funded creation path publishes a ready area.
  /// A failed admitted area retains its owner and requires the existing recovery rules.
  bool advance_deferred_advice();
  NativeOptimizationInfo resume_budgeted_optimization_area(std::shared_ptr<StoreByteIo>,
      std::uint64_t expected_sequence,unsigned publication_limit=1);
  // Explicit failed-funded-advice preflight. May establish a verified loss
  // baseline; cached facts only decline. No candidate allocation or authority:
  // rebuild still independently verifies input and admission before writes.
  bool prepare_budgeted_optimization_rebuild();
  NativeOptimizationInfo rebuild_budgeted_optimization_area(std::shared_ptr<StoreByteIo>,
      unsigned publication_limit=1);
  NativeOptimizationBudgetPublication repair_budgeted_optimization_area();
  NativeOptimizationBudgetPublication publish_budgeted_optimization_state(const OptimizationState&);
  // Owned cached copy; unavailable advice returns no policy. Normal I/O never
  // calls these methods. Diagnostics do not authorize a background operation.
  // Read-only advisory binding for the currently selected indexed image.
  // Binding needs a separately owned catalog and leaves file data untouched.
  void bind_indexed_coherence(std::shared_ptr<StoreByteIo>,PagedStoreLimits);
  // Take an exclusively provisioned writer for this volume and active image.
  // Subsequent scan publications fund its changes from the existing journal.
  void bind_indexed_coherence_writer(IndexedCoherenceWriter);
  // Enable funded lazy creation. An identified provider reopens the catalog
  // chosen by the advisory journal on an admitted maintenance opportunity.
  // A lease-only provider can retain its writer across an in-process retirement.
  void configure_indexed_coherence(std::shared_ptr<IndexedCoherenceStorage>);
  OptimizationSnapshot optimization_snapshot() const;
  NativeOptimizationInfo optimization_info() const noexcept;
  // Trusted pre-open adapter lookup for namespace/security admission. No new
  // context or authority is created; caller must perform OS access checking.
  NativePathLookup lookup(std::string_view path) const;
  /// Release the session owner. Complete external cleanup and close before destruction.
  ~NativeFileSession();
  /// Transfer session ownership while preserving the identities of its open handles.
  /// @param[in,out] other Source session.
  NativeFileSession(NativeFileSession&& other) noexcept;
  NativeFileSession& operator=(NativeFileSession&&)=delete; // Cannot replace an owner with live contexts.
  NativeFileSession(const NativeFileSession&)=delete;
  NativeFileSession& operator=(const NativeFileSession&)=delete;

  /// Open one owned context on the selected file or directory.
  /// @param[in] path Root-relative path under the selected image's naming rules.
  /// @param[in] access Data and delete access already granted by the caller.
  /// @param[in] kind Required file or directory type, or any.
  /// @return Active handle bound to the selected inode and this session.
  NativeFileHandle open(std::string_view path,NativeFileAccess access={},
      NativeOpenKind kind=NativeOpenKind::any);
  NativeFileHandle open(std::string_view path,NativeFileAccess access,
      NativeOpenKind kind,NativeBasicAccess basic_access);
  NativeFileHandle open(std::string_view path,NativeFileAccess access,
      NativeOpenKind kind,NativeBasicAccess basic_access,NativeSecurityAccess security_access);
  NativeFileHandle open(std::string_view path,NativeFileAccess access,
      NativeOpenKind kind,NativeBasicAccess basic_access,NativeSecurityAccess security_access,
      NativeOverwriteAccess overwrite_access);
  // Existing regular inode for the two-stage FSD Open -> Overwrite protocol.
  // Exactly one prechecked operation grant is required. No data/delete intent
  // is published by preparation. Queries may build Open metadata; ordinary I/O
  // remains blocked until successful overwrite AND explicit trusted adoption.
  NativeFileHandle prepare_overwrite(std::string_view path,NativeFileAccess access,
      NativeBasicAccess basic_access,NativeSecurityAccess security_access,
      NativeOverwriteAccess overwrite_access);
  NativeFileHandle prepare_overwrite(std::string_view path,NativeFileAccess access,
      NativeBasicAccess basic_access,NativeSecurityAccess security_access,
      NativeOverwriteAccess overwrite_access,NativeInitialDeleteAccess initial_delete);
  // General FSD Open has no overwrite stage. Cancellation before adoption
  // preserves the inode; initial delete becomes effective only at Cleanup.
  NativeFileHandle prepare_open(std::string_view path,NativeFileAccess access,
      NativeOpenKind kind,NativeBasicAccess basic_access,NativeSecurityAccess security_access,
      NativeInitialDeleteAccess initial_delete={});
  NativeInodeMutationCommit overwrite_prepared_result(const NativeFileHandle&,
      const NativeOverwriteMetadata&);
  // Trusted adapter transition, not kernel adoption attestation. No I/O.
  void adopt_prepared(const NativeFileHandle&);
  // Preflight an owned context/token before any durable creation. NEW name,
  // complete metadata and optional delete-on-close intent publish atomically;
  // successful return/slot installation needs no post-commit allocation/query.
  NativeSessionCreateCommit create_open(std::string_view path,bool directory,
      const NativeBasicMetadata&,std::span<const std::byte> security,
      NativeSessionCreateOptions options={});
  NativeSessionCreateCommit create_prepared(std::string_view path,bool directory,
      const NativeBasicMetadata&,std::span<const std::byte> security,
      NativePreparedCreateOptions options={});
  NativeSessionStorageCreateCommit create_prepared_storage(std::string_view path,bool directory,
      const NativeBasicMetadata&,std::span<const std::byte> security,
      std::optional<std::uint64_t> reservation,NativePreparedCreateOptions options={});
  NativeInodeAllocationCommit overwrite_storage_result(const NativeFileHandle&,
      const NativeOverwriteMetadata&,std::optional<std::uint64_t> reservation={});
  NativeInodeAllocationCommit overwrite_prepared_storage_result(const NativeFileHandle&,
      const NativeOverwriteMetadata&,std::optional<std::uint64_t> reservation={});
  NativeInodeStorageMutationCommit write_storage_result(const NativeFileHandle&,std::uint64_t offset,
      std::span<const std::byte>,NativeInodeWriteOptions options={},
      const NativeAutomaticMetadata& effect={});
  // Optional independently checked extent advice; active write ownership and
  // commit-bound outputs are identical to write_storage_result. No worker starts.
  NativeInodeStorageMutationCommit write_storage_with_lz4_result(const NativeFileHandle&,
      std::uint64_t offset,std::span<const std::byte>,std::span<const NativeLz4ExtentCandidate>,
      NativeInodeWriteOptions options={},const NativeAutomaticMetadata& effect={});
  NativeInodeStorageMutationCommit truncate_storage_result(const NativeFileHandle&,std::uint64_t bytes,
      const NativeAutomaticMetadata& effect={});
  std::optional<NativeSecurityDescriptor> security_descriptor(const NativeFileHandle&) const;
  // Trusted adapter merge input; active FULL replacement grant is required.
  // This does not grant the caller permission to expose any descriptor part.
  std::optional<NativeSecurityDescriptor> security_descriptor_for_update(const NativeFileHandle&) const;
  NativeFsCommit set_security_descriptor(const NativeFileHandle&,std::span<const std::byte>);
  /// Inspect the file identity and lifetime visible through an owned context.
  /// @param[in] handle Active context from this session.
  /// @return Current inode metadata and lifecycle flags.
  NativeInodeState info(const NativeFileHandle& handle) const;
  std::optional<NativeBasicMetadata> basic_metadata(const NativeFileHandle&) const;
  NativeFsCommit set_basic_metadata(const NativeFileHandle&,const NativeBasicMetadata&);
  /// Enumerate a directory's direct children in canonical name order.
  /// @param[in] handle Owned directory handle with read access.
  /// @return Owned list of the current entries.
  std::vector<NativeFileInfo> list(const NativeFileHandle& handle) const;
  /// Enumerate one page of committed metadata in the current directory view.
  /// Each call can observe a different generation after foreground edits.
  /// @param[in] handle Owned directory handle with read access.
  /// @param[in] after Exclusive name marker, or empty to start at the first entry.
  /// @param[in] maximum Maximum entries to return, from 1 through 1,024.
  /// @return The owned entries and a flag indicating further entries in this view.
  NativeDirectoryRecordPage list_page(const NativeFileHandle& handle,std::string_view after,
      std::size_t maximum) const;
  /// Visit consecutive bounded directory pages with query-local metadata reuse.
  /// @param[in] handle Owned directory handle with read access.
  /// @param[in] after Exclusive name marker, or empty to start at the first entry.
  /// @param[in] maximum Initial page size, from 1 through 1,024.
  /// @param[in] consume Caller operation receiving a borrowed checked page,
  /// returning zero to stop or the next page size (1 through 1,024).
  /// @return True if all remaining entries were consumed, false if the visitor stopped.
  /// Each page checks its current owner and checkpoint. Scratch is destroyed
  /// before return or unwinding; it is never retained across callbacks.
  bool visit_directory_pages(const NativeFileHandle& handle,std::string_view after,
      std::size_t maximum,const std::function<std::size_t(const NativeDirectoryRecordPage&)>& consume) const;
  /// Read verified bytes from the inode owned by this handle.
  /// @param[in] handle Owned file handle with read access, valid through Cleanup until Close.
  /// @param[in] offset Starting logical byte offset.
  /// @param[in] bytes Requested byte count, at most kNativeMaxReadBytes.
  /// @param[in] route Optional internal standard-extent read route retained by the caller during the call.
  /// @param[in] groups Optional internal grouped-extent read route retained by the caller during the call.
  /// @return Owned bytes, shortened at EOF, with zeros for holes.
  std::vector<std::byte> read(const NativeFileHandle& handle,std::uint64_t offset,std::uint32_t bytes,
      detail::NativeLz4ReadRoute* route=nullptr,detail::NativeGroupReadRoute* groups=nullptr) const;
  // Advisory read-ahead captures one encoded frame without decoding its payload.
  // Call under the owning control context. The caller sets its byte grant.
  bool capture_native_lz4(const NativeFileHandle&,std::uint64_t offset,std::size_t maximum_encoded,
      detail::NativeLz4CapturedFrame&) const;
  // Issue under session control. The capture owns a private snapshot of the
  // selected image and can read its encoded frame without the session lock.
  bool supports_leased_lz4_capture() const noexcept;
  std::unique_ptr<detail::NativeLz4CaptureLease> lease_native_lz4_capture(
      const NativeFileHandle&,std::uint64_t offset,std::size_t maximum_encoded) const;
  std::unique_ptr<detail::NativeGroupCaptureLease> lease_native_group_capture(
      const NativeFileHandle&,std::uint64_t offset) const;
  /// Publish a write against the inode owned by this handle.
  /// @param[in] handle Owned file handle with data-write access.
  /// @param[in] offset Requested logical byte offset. Append uses the current EOF.
  /// @param[in] bytes Input limited by the selected native layout.
  /// @param[in] options Append and constrained-write policy.
  /// @return Actual offset, accepted byte count and transaction result.
  NativeInodeWriteCommit write(const NativeFileHandle& handle,std::uint64_t offset,
      std::span<const std::byte> bytes,NativeInodeWriteOptions options={});
  /// Publish a change to the file's logical end.
  /// @param[in] handle Owned file handle with data-write access.
  /// @param[in] bytes New logical file length in bytes.
  /// @return Native transaction result for the resulting file length.
  NativeFsCommit truncate(const NativeFileHandle& handle,std::uint64_t bytes);
  NativeInodeAllocationInfo allocation_info(const NativeFileHandle&) const;
  // Active owned data-write preflight; denied/provisional calls reject before
  // backing I/O. Future Windows bridges must preflight output before mutation.
  NativeInodeAllocationInfo mutation_info(const NativeFileHandle&) const;
  NativeAllocationUsage allocation_usage() const;
  // Already-authorized data-write ownership; unchanged context lifetime and
  // terminal fencing. This reserves native live slots, not host disk space.
  NativeInodeAllocationCommit reserve_result(const NativeFileHandle&,std::uint64_t aligned_bytes,
      const NativeAutomaticMetadata& effect={});
  // Trusted automatic FSD effects share the durable data transaction and
  // require data-write access, independently of explicit attribute grants.
  // Context ownership remains valid through late paging until Close.
  NativeInodeWriteCommit write_with_metadata(const NativeFileHandle&,std::uint64_t offset,
      std::span<const std::byte>,NativeInodeWriteOptions,const NativeAutomaticMetadata&);
  NativeFsCommit truncate_with_metadata(const NativeFileHandle&,std::uint64_t bytes,
      const NativeAutomaticMetadata&);
  // Owned commit-bound facts, with no post-commit query/tuple lookup.
  NativeInodeMutationCommit write_result(const NativeFileHandle&,std::uint64_t offset,
      std::span<const std::byte>,NativeInodeWriteOptions options={},
      const NativeAutomaticMetadata& effect={});
  NativeInodeMutationCommit truncate_result(const NativeFileHandle&,std::uint64_t bytes,
      const NativeAutomaticMetadata& effect={});
  // Already-authorized Overwrite/Supersede event before Cleanup.
  // Preserve its ownership and descriptor; no post-commit result query.
  NativeInodeMutationCommit overwrite_result(const NativeFileHandle&,const NativeOverwriteMetadata&);
  /// Create an entry through the serialized namespace interface.
  /// @param[in] path New root-relative path under an existing directory.
  /// @param[in] directory True for a directory, false for a regular file.
  /// @return Transaction result identifying the new inode.
  NativeFsCommit create_entry(std::string_view path,bool directory=false);
  // Trusted creation path: data/namespace and explicit full basic metadata
  // publish atomically. Access checking remains the future OS adapter's job.
  NativeFsCommit create_entry(std::string_view path,bool directory,const NativeBasicMetadata&);
  NativeFsCommit create_entry(std::string_view path,bool directory,
      const NativeBasicMetadata&,std::span<const std::byte> security);
  /// Rename the active inode owned by this handle while preserving its identity.
  /// @param[in] handle Owned, uncleaned context with rename access.
  /// @param[in] target Destination root-relative path.
  /// @param[in] replace Whether to allow replacement of a compatible, unopened entry.
  /// @return The committed namespace change.
  NativeFsCommit rename(const NativeFileHandle& handle,std::string_view target,bool replace=false);

  /// Set or cancel delete intent with the selected disposition policy.
  /// Aggregate cancellation preserves other requests and latches. Windows-global cancellation clears
  /// inode-wide intent, while still-unprocessed initial options can re-arm at Cleanup.
  /// @param[in] handle Owned, uncleaned context with delete access.
  /// @param[in] requested Whether to set intent or cancel under the active policy.
  void set_delete(const NativeFileHandle& handle,bool requested);
  /// Process the cleanup event and retain the context for late paging I/O.
  /// @param[in] handle Owned context to mark cleaned.
  /// @param[in] delete_file Trusted adapter Cleanup deletion flag. Detachment requires authorized intent.
  void cleanup(const NativeFileHandle& handle,bool delete_file);
  // Already-authorized FSD Cleanup effects do not require explicit attribute-
  // write access. First success keeps its timestamp; repeated identical action
  // requests are no-ops even if the caller sampled a later valid clock.
  void cleanup(const NativeFileHandle&,bool delete_file,const NativeCleanupMetadata&);
  // Separate name avoids ambiguity for historical cleanup(...,{}). Optional
  // tracked reservation trim shares the SAME metadata/unlink publication.
  void cleanup_event(const NativeFileHandle&,bool delete_file,const NativeCleanupEvent&,
      detail::NativeCleanupRevision* revision=nullptr);
  // No I/O or context release. Required when a void OS callback cannot report
  // an internal failure; the adapter must separately signal its supervisor.
  void fence() noexcept;
  /// Release a cleaned active context or a healthy provisional context.
  /// The final Close retires detached data. A failed retirement retains the context.
  /// A prepublication capacity refusal can be retried by the owner. A void OS callback must fence on failure.
  /// @param[in] handle Owned context to close. Success invalidates all aliases of the handle.
  void close(const NativeFileHandle& handle);
  /// Flush the shared image through a backing checkpoint barrier.
  /// @return The checked checkpoint at its existing namespace sequence.
  NativeFsCommit flush();
  /// Validate a context, then flush the shared image through a backing checkpoint barrier.
  /// @param[in] handle Owned context, valid through Cleanup until Close.
  /// @return The checked checkpoint at its existing namespace sequence.
  NativeFsCommit flush(const NativeFileHandle& handle);
  /// @return Whether a closed indexed inode has queued retirement work.
  bool retirement_pending() const noexcept;
  /// Estimate retirement work at the current checkpoint on the serialized owner.
  /// @param[in] maximum_inodes Maximum queued inodes to inspect. Zero uses the cached count.
  /// @return The indexed backlog estimate, or an empty result when an indexed owner is unavailable.
  /// @throws NativeFsError If required metadata cannot be verified.
  std::optional<NativeRetirementBacklog> retirement_backlog(std::size_t maximum_inodes) const;
  /// Estimate the backlog while yielding before the next inode check when requested.
  /// @param[in] maximum_inodes Maximum queued inodes to inspect. Zero uses the cached count.
  /// @param[in] should_yield Optional prompt, nonthrowing and nonreentrant poll before root verification,
  /// before a marker read and before checking its inode. A true response requests a lower-bound result.
  /// @return The checked prefix and a lower bound for the remaining batches, or an empty result without an indexed owner.
  /// @throws NativeFsError If required metadata cannot be verified.
  std::optional<NativeRetirementBacklog> retirement_backlog(
      std::size_t maximum_inodes,const std::function<bool()>& should_yield) const;
  /// Reclaim one bounded prefix of a closed inode's indexed extents on the serialized owner.
  /// @return Whether one retirement transaction committed.
  /// @throws NativeFsError With limit if prepublication capacity prevents the step. The queued retirement remains retryable.
  bool reclaim_retired_inode();
  /// @return Whether the active indexed namespace has directory backfill work available at its current checkpoint.
  bool directory_backfill_pending() const noexcept;
  /// Scan or publish one directory shape step on the serialized owner.
  /// @return Idle, scanning, published or blocked by the current image capacity.
  NativeDirectoryBackfillStep advance_directory_backfill();
  /// Discard private directory backfill work. Committed directory shapes remain available.
  void cancel_directory_backfill() noexcept;
  /// Convert one eligible group of standalone inode records into a packed page.
  /// @param[in] after Exclusive inode scan position. Zero begins at the start.
  /// @param[in] maximum_write_bytes Maximum admitted backing write bytes for this step.
  /// @return Last inspected inode, write bound, published row count and completion status.
  /// @throws NativeFsError If source verification, admission or publication fails.
  NativePackedInodeMigrationStep advance_packed_inode_migration(
      std::uint64_t after,std::uint64_t maximum_write_bytes);
  std::optional<NativeManagedForeground> managed_foreground() const noexcept;
  bool matches_managed_foreground(const NativeManagedForeground&) const noexcept;
  /// Capture a checked snapshot of the current acknowledged namespace.
  /// @return Immutable native snapshot retaining the selected image and its records.
  NativeFilesystemSnapshot snapshot() const;
  /// @return Context, cleanup, delete and fence counters from in-memory session state.
  NativeSessionStats stats() const noexcept;
  // Cached advisory change detection only: zero for terminal/moved state.
  // No backing read, authorization or independently verified health claim.
  std::uint64_t namespace_sequence() const noexcept;
  bool poisoned() const noexcept;
 private:
  friend class NativeGroupMaintenance;
  NativeDirectoryRecordPage list_page_impl(const NativeFileHandle&,std::string_view after,
      std::size_t maximum,std::shared_ptr<detail::PagedReadMetadata>* metadata) const;
  friend class NativeHybridBacking;
  const NativeFilesystemWriter& hybrid_source(bool owned_file_target) const;
  std::uint64_t selected_indexed_image_bytes() const;
  bool publish_hybrid_replacement(const std::shared_ptr<NativeHybridBacking>&,
      const NativeFilesystemSnapshot&,bool owned_file_target);
  std::weak_ptr<detail::NativeMaintenanceSource> maintenance_source();
  struct Impl;
  std::unique_ptr<Impl> impl_;
  explicit NativeFileSession(std::unique_ptr<Impl>) noexcept;
  Impl& ready() const;
  // Platform metadata is validated during the selected namespace audit,
  // before retaining a verified volume or allowing repair to mutate storage.
  static NativeFileSession resume_volume_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,std::uint64_t,
      const NativeVolumeImageResolver&,StoreCompressionOptions,NativeDispositionPolicy,bool closed_indexed,
      const NativeStartupRepairProvider& repair_target={},const detail::IndexedReopenAdmission& admission={},
      const std::function<void(StoreIdentity)>& retain_verified={});
  static NativeFileSession create_volume_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,
      std::shared_ptr<StoreByteIo>,StoreIdentity,NativeImageStorage,StoreCompressionOptions,
      StoreCheckpointOptions,NativeDispositionPolicy,std::optional<NativeVolumeRootMetadata>,
      NativeVolumePlacement=NativeVolumePlacement::external,NativeIndexedDataLayout=NativeIndexedDataLayout::extents,
      NativeVolumeHeadLayout=NativeVolumeHeadLayout::legacy,PagedStoreBankLayout=PagedStoreBankLayout::shared);
  friend class NativeVolumeFile;
  void defer_dense_advice(std::shared_ptr<StoreByteIo>,std::uint64_t input_baseline,NativeDenseAdvicePolicy);
  friend class WinFspNativeWritable;
  // Cached identity and generation for work captured under the Windows owner.
  std::pair<StoreIdentity,std::uint64_t> read_ahead_checkpoint() const noexcept;
  const detail::NativeVolumeFileReclaimer* dense_append_reclaimer(const PagedStoreAppendDemand&) const;
  // Price once and sample provider capacity during the same allocation observation.
  std::optional<detail::NativeDenseAppendObservation> observe_refused_dense_append(
      const PagedStoreAppendDemand&,std::uint64_t maximum_run_visits,const std::function<bool()>& can_sample) const;
  std::optional<NativeDenseInteriorSource> dense_interior_source(std::optional<NativeDenseInteriorSource>) const;
  std::unique_ptr<detail::NativeWriteCaptureLease> lease_committed_write_capture() const;
  void bind_persistent_reclamation(std::shared_ptr<detail::NativeVolumeFileReclaimer>);
  void bind_memory_idle_compaction() noexcept;
  void bind_persistent_reclamation_wake(const std::shared_ptr<detail::NativeVolumeRangeWake>&) noexcept;
  friend class detail::NativeVolumeFileReclaimer;
  friend struct MemoryVolumeBacking;
  std::uint64_t packed_folded_end_bound(std::uint32_t failure_unit) const noexcept;
  std::optional<NativeDenseSealFootprint> estimate_dense_seal_footprint_impl(std::uint64_t private_workspace_bytes,
      std::optional<std::uint64_t> maximum_run_visits) const;
  std::optional<NativeDenseReclaimEstimate> estimate_dense_reclaim_impl(std::uint64_t protected_growth,
      std::optional<std::uint64_t> maximum_run_visits) const;
  std::uint64_t catalog_retirement_selection(std::optional<OptimizationCatalogSelection>&) const noexcept;
  bool begin_idle_compaction_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,bool owned_file_target,PagedRewriteMode);
  std::optional<NativeDenseSealFunding> idle_seal_funding(std::uint64_t bytes) const noexcept;
  bool idle_seal_funded(std::uint64_t bytes) const noexcept;
  bool reserve_idle_seal(std::uint64_t bytes);
  enum class OptimizationBinding {legacy_create,legacy_resume,legacy_rebuild,
      funded_create,funded_resume,funded_rebuild,dense_materialize,dense_scrub_materialize};
  bool deferred_advice_context_ready() const noexcept;
  NativeOptimizationInfo materialize_deferred_advice(OptimizationBinding,std::optional<OptimizationPayloadScrub> = {});
  NativeOptimizationInfo bind_optimization_area(std::shared_ptr<StoreByteIo>,
      std::uint64_t,unsigned,OptimizationBinding,std::optional<OptimizationPayloadScrub> = {});
  static void admit_replacement(const Impl&,const std::shared_ptr<StoreByteIo>&,StoreIdentity,bool owned_file_target=false);
  static bool handoff_contexts_resolved(const Impl&) noexcept;
  static void admit_handoff_contexts(const Impl&);
  static void begin_handoff(Impl&,NativeFilesystemSnapshot,std::shared_ptr<StoreByteIo>,StoreIdentity);
  static NativeVolumeHeadInfo finish_handoff(Impl&);
  static NativeVolumeHeadInfo publish_indexed_handoff(Impl&,NativeFilesystemWriter,
      const NativeFilesystemSnapshot&,std::shared_ptr<StoreByteIo>,
      std::optional<NativePairedSealedRange> = std::nullopt);
  static void adopt_handoff(Impl&,const NativeVolumeHeadInfo&) noexcept;
  bool stage_recompression(std::shared_ptr<StoreByteIo>,StoreIdentity,StoreCompressionOptions,
      StoreCheckpointOptions,bool idle);
  std::optional<NativeVolumeHeadInfo> publish_staged_recompression(bool idle,bool owned_file_target=false);
  NativeVolumeHeadInfo replace_volume(std::shared_ptr<StoreByteIo>,StoreIdentity,
      StoreCompressionOptions,StoreCheckpointOptions,bool reencode);
  std::size_t slot_for(const NativeFileHandle&,bool allow_provisional=false) const;
  NativeFileHandle open_impl(std::string_view,NativeFileAccess,NativeOpenKind,
      NativeBasicAccess,NativeSecurityAccess,NativeOverwriteAccess,bool provisional,
      bool awaiting_overwrite,NativeInitialDeleteAccess,const NativeInodeCommitInfo* looked_up=nullptr);
  NativeSessionStorageCreateCommit create_impl(std::string_view,bool,const NativeBasicMetadata&,
      std::span<const std::byte>,NativeSessionCreateOptions,bool,NativeInitialDeleteAccess,
      std::optional<std::uint64_t> reservation={});
  NativeInodeAllocationCommit overwrite_impl(const NativeFileHandle&,
      const NativeOverwriteMetadata&,bool provisional,std::optional<std::uint64_t> reservation={});
};
}
