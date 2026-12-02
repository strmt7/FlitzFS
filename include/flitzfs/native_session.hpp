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
  bool budgeted=false,repair_pending=false;
  std::optional<std::uint64_t> settled_input_bytes,loss_input_baseline;
};
enum class NativeOptimizationBudgetProgress { unchanged,published,deferred };
struct NativeOptimizationBudgetPublication {
  NativeOptimizationBudgetProgress progress=NativeOptimizationBudgetProgress::deferred;
  NativeOptimizationInfo state;
};
enum class NativeVolumeReclaimProgress {idle,copying,ready,published,retiring,pinned,failed};
// Request packing only within an otherwise admitted logical reclaim. A
// stale packing candidate falls back to foreground-reconciled reclaim.
enum class NativeVolumeReclaimMode {logical_only,release_backing,include_cold,shorten_packed_tail,pack_short_inodes};
struct NativeDenseFileSpace {
  std::uint64_t file_end=0,physical_limit=0,owned_payload_bytes=0,interior_reusable_bytes=0,retired_tail_bytes=0;
  // Live OS allocation of the ordinary file, when the provider verifies it.
  std::optional<std::uint64_t> allocated_file_bytes;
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

class NativeFileSession final {
 public:
  static constexpr std::size_t max_contexts=256;
  // Experimental aggregate ownership ceiling, not a product sizing policy.
  static constexpr unsigned max_optimization_bindings=4;
  // Consumes exclusive writer ownership and fully verifies admission. No raw
  // writer accessor; unresolved old-session state must be separately recovered.
  static NativeFileSession create(NativeFilesystemWriter writer);
  static NativeFileSession create(NativeFilesystemWriter writer,NativeDispositionPolicy);
  // Qualified custom backends only: NEW head/image, exclusive global provider
  // ownership and distinct stable volume/image IDs. No file or mount factory.
  static NativeFileSession create_volume(std::shared_ptr<StoreByteIo> empty_head,
      StoreIdentity volume_identity,std::shared_ptr<StoreByteIo> empty_image,
      StoreIdentity image_identity,StoreCompressionOptions foreground={},
      StoreCheckpointOptions checkpoints={},NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  // NEW indexed native volume on qualified backing.
  static NativeFileSession create_indexed_volume(std::shared_ptr<StoreByteIo> empty_head,
      StoreIdentity volume_identity,std::shared_ptr<StoreByteIo> empty_image,
      StoreIdentity image_identity,PagedStoreLimits,StoreCompressionOptions foreground={},
      NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={},
      NativeVolumePlacement placement=NativeVolumePlacement::external,
      NativeIndexedDataLayout=NativeIndexedDataLayout::extents,
      NativeVolumeHeadLayout=NativeVolumeHeadLayout::legacy,
      PagedStoreBankLayout=PagedStoreBankLayout::shared);
  // NEW explicitly bounded paged volume: mirrored payloads, indexed names and
  // shared-base capability. Legacy create_volume bytes/defaults are unchanged.
  static NativeFileSession create_paged_volume(std::shared_ptr<StoreByteIo> empty_head,
      StoreIdentity volume_identity,std::shared_ptr<StoreByteIo> empty_image,StoreIdentity image_identity,
      PagedStoreLimits,StoreCompressionOptions foreground={},
      NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  // Trusted serialized maintenance control. No automatic resource grant,
  // advisory-credit spending, scheduler or GPU launch is implied.
  NativeFilesystemWriter::SharedBaseWork prepare_shared_base(NativeExtentSelection,
      std::span<const NativeExtentSelection>);
  bool advance_shared_base(NativeFilesystemWriter::SharedBaseWork&);
  NativeSharedBaseCommit finish_shared_base(NativeFilesystemWriter::SharedBaseWork&);
  // Actual old controller/dispatcher/context retirement is an external
  // prerequisite. Never discards unresolved persisted file-context state.
  static NativeFileSession resume_volume(std::shared_ptr<StoreByteIo> head,
      StoreIdentity volume_identity,std::uint64_t expected_epoch,
      const NativeVolumeImageResolver&,StoreCompressionOptions foreground={},
      NativeDispositionPolicy=NativeDispositionPolicy::aggregate);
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
  // Caller proves exclusive ownership and that all previous dispatcher and
  // file contexts have retired. Restore verified payload redundancy and finish
  // durable indexed lifetimes before writable admission.
  static NativeFileSession resume_closed_indexed_volume(std::shared_ptr<StoreByteIo> head,
      StoreIdentity volume_identity,std::uint64_t expected_epoch,const NativeVolumeImageResolver&,
      StoreCompressionOptions foreground={},NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      const NativeStartupRepairProvider& repair_target={});
  NativeVolumeHeadInfo volume_info() const;
  // Uses the selected writer's aligned append boundary, including
  // trailing bytes left outside the selected checkpoint after recovery.
  NativeVolumeSpace indexed_volume_space() const;
  // Reports the packed backing independently of the mounted namespace usage.
  std::optional<NativeDenseFileSpace> dense_file_space() const;
  // The serialized idle owner admits one verified repair. Its checkpoint
  // preserves namespace state, file contexts and logical object generations.
  bool indexed_payload_repair_pending() const noexcept;
  // A verified failed append admission bound to the current storage checkpoint.
  std::uint64_t indexed_capacity_repair_generation() const noexcept;
  PagedPayloadRepairProgress repair_indexed_payload();
  bool indexed_payload_scrub_eligible() const noexcept;
  // One serialized read-only step from the selected index. The cursor belongs
  // to the writer and reaches only the key range captured at the start of a pass.
  PagedPayloadScrubResult scrub_indexed_payload(std::uint64_t utc=0,const PagedPayloadScrubBudget& budget={});
  // Only after an admitted scan, with no pending foreground activity.
  bool checkpoint_indexed_payload_scrub();
  // One admitted idle opportunity. The identity source is invoked only when
  // starting a new image. These operations use the session's control thread.
  bool persistent_reclamation_pending(bool allow_cold=false) const;
  bool persistent_reclamation_pending(NativeVolumeReclaimMode,std::uint64_t private_workspace_bytes=0) const;
  // A subsequent bounded release can only operate on the unpinned inactive image.
  bool inactive_image_retirement_ready() const noexcept;
  NativeVolumeReclaimProgress advance_persistent_reclamation(const std::function<StoreIdentity()>&,
      bool allow_cold=false,detail::NativeSealScratchOffer={});
  // Release already reclaimable backing under its own storage opportunity.
  // Cold codec screening and sealing require include_cold.
  NativeVolumeReclaimProgress advance_persistent_reclamation(const std::function<StoreIdentity()>&,
      NativeVolumeReclaimMode,detail::NativeSealScratchOffer={});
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
  ~NativeFileSession();
  NativeFileSession(NativeFileSession&&) noexcept;
  NativeFileSession& operator=(NativeFileSession&&)=delete; // Cannot replace an owner with live contexts.
  NativeFileSession(const NativeFileSession&)=delete;
  NativeFileSession& operator=(const NativeFileSession&)=delete;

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
  NativeInodeState info(const NativeFileHandle&) const;
  std::optional<NativeBasicMetadata> basic_metadata(const NativeFileHandle&) const;
  NativeFsCommit set_basic_metadata(const NativeFileHandle&,const NativeBasicMetadata&);
  std::vector<NativeFileInfo> list(const NativeFileHandle&) const;
  // Names and committed metadata in canonical directory order. The marker is
  // exclusive in the current generation, so a later call may observe edits.
  NativeDirectoryRecordPage list_page(const NativeFileHandle&,std::string_view after,
      std::size_t maximum) const;
  std::vector<std::byte> read(const NativeFileHandle&,std::uint64_t offset,std::uint32_t bytes,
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
  NativeInodeWriteCommit write(const NativeFileHandle&,std::uint64_t offset,
      std::span<const std::byte>,NativeInodeWriteOptions options={});
  NativeFsCommit truncate(const NativeFileHandle&,std::uint64_t bytes);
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
  NativeFsCommit create_entry(std::string_view path,bool directory=false);
  // Trusted creation path: data/namespace and explicit full basic metadata
  // publish atomically. Access checking remains the future OS adapter's job.
  NativeFsCommit create_entry(std::string_view path,bool directory,const NativeBasicMetadata&);
  NativeFsCommit create_entry(std::string_view path,bool directory,
      const NativeBasicMetadata&,std::span<const std::byte> security);
  NativeFsCommit rename(const NativeFileHandle&,std::string_view target,bool replace=false);

  // Default aggregate policy preserves other opens' explicit requests/latches.
  // Explicit windows_global policy clears the inode-wide pending intent on
  // cancel; still-unprocessed per-open initial options re-arm at Cleanup.
  void set_delete(const NativeFileHandle&,bool requested);
  // delete_file is the trusted future FSD Cleanup flag, not a user permission.
  // Preserve context for later paging I/O; only Close releases it.
  void cleanup(const NativeFileHandle&,bool delete_file);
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
  // Active contexts require Cleanup. Healthy provisional contexts retire
  // without Cleanup/storage mutation; poisoned contexts remain retained.
  // Retire detached data only after the last owned context.
  // Failed retirement keeps the context and fences further I/O.
  void close(const NativeFileHandle&);
  // All native mutations already acknowledge after publication barriers.
  // Both forms execute a real shared-image flush; a file form first validates
  // its still-owned context and remains valid after Cleanup until Close.
  NativeFsCommit flush();
  NativeFsCommit flush(const NativeFileHandle&);
  // One bounded reclaim operation for an already closed indexed inode.
  bool retirement_pending() const noexcept;
  bool reclaim_retired_inode();
  bool directory_backfill_pending() const noexcept;
  NativeDirectoryBackfillStep advance_directory_backfill();
  void cancel_directory_backfill() noexcept;
  NativePackedInodeMigrationStep advance_packed_inode_migration(
      std::uint64_t after,std::uint64_t maximum_write_bytes);
  std::optional<NativeManagedForeground> managed_foreground() const noexcept;
  bool matches_managed_foreground(const NativeManagedForeground&) const noexcept;
  NativeFilesystemSnapshot snapshot() const;
  NativeSessionStats stats() const noexcept;
  // Cached advisory change detection only: zero for terminal/moved state.
  // No backing read, authorization or independently verified health claim.
  std::uint64_t namespace_sequence() const noexcept;
  bool poisoned() const noexcept;
 private:
  friend class NativeGroupMaintenance;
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
  friend class WinFspNativeWritable;
  // Cached identity and generation for work captured under the Windows owner.
  std::pair<StoreIdentity,std::uint64_t> read_ahead_checkpoint() const noexcept;
  std::unique_ptr<detail::NativeWriteCaptureLease> lease_committed_write_capture() const;
  void bind_persistent_reclamation(std::shared_ptr<detail::NativeVolumeFileReclaimer>);
  void bind_memory_idle_compaction() noexcept;
  void bind_persistent_reclamation_wake(const std::shared_ptr<detail::NativeVolumeRangeWake>&) noexcept;
  friend class detail::NativeVolumeFileReclaimer;
  friend struct MemoryVolumeBacking;
  std::uint64_t packed_folded_end_bound(std::uint32_t failure_unit) const noexcept;
  std::uint64_t catalog_retirement_selection(std::optional<OptimizationCatalogSelection>&) const noexcept;
  bool begin_idle_compaction_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,bool owned_file_target,PagedRewriteMode);
  bool idle_seal_funded(std::uint64_t bytes) const noexcept;
  bool reserve_idle_seal(std::uint64_t bytes);
  NativeOptimizationInfo bind_optimization_area(std::shared_ptr<StoreByteIo>,
      std::uint64_t,unsigned,bool create,bool rebuild,bool budgeted=false);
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
