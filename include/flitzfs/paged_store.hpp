#pragma once
#include "flitzfs/object_store.hpp"
#include <functional>
#include <optional>
#include <stdexcept>

namespace flitzfs {
namespace detail {
struct FoldedCheckpoint;
struct ProjectedInodeGroup {
  std::uint64_t object=0;
  std::vector<std::uint64_t> replaced;
  std::vector<std::byte> bytes;
};
struct ProjectedInodeStep {
  std::uint64_t scanned_through=0;
  const ProjectedInodeGroup* group=nullptr;
};
// A bounded mapping over one immutable native source. Returned groups are
// borrowed until the next call. Generated keys follow all source keys.
struct PagedInodeProjection {
  std::uint64_t first_output=0;
  std::vector<std::byte> rebound_root;
  std::function<const ProjectedInodeGroup*(std::uint64_t)> group;
  std::function<std::optional<ProjectedInodeStep>(std::uint64_t)> next;
};
class IndexedSharedBasePreparation;
class IndexedVolumeView;
class NativeLz4CaptureLease;
class NativeGroupCaptureLease;
class NativeWriteCaptureLease;
class NativeNameIndex;
class PagedReadMetadata;
struct PagedGroupReadFrame;
struct PagedGroupReadRecord;
inline constexpr std::uint64_t kPagedStoreCheckpointWriteBytes=8192;
}
// Scalable object storage for native volumes. The caller supplies an
// exclusively owned, resource-admitted backend.
// One control thread; do not race writers, snapshots or backing mutations.
struct PagedStoreLimits {
  std::uint64_t maximum_physical_bytes=0; // Required; capacity, not current RAM use.
};
// Resource or capacity rejection during nonmutating transaction preparation.
class PagedStoreCapacityError final:public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
  PagedStoreCapacityError(const char* message,bool physical_space,std::uint64_t append_shortfall=0)
      :std::runtime_error(message),physical_space_(physical_space),append_shortfall_(append_shortfall){}
  bool physical_space_exhausted() const noexcept {return physical_space_;}
  // Planning can stop at the first refused record. This is then a lower bound.
  std::uint64_t append_shortfall_bytes() const noexcept {return append_shortfall_;}
 private:
  bool physical_space_=false;
  std::uint64_t append_shortfall_=0;
};
struct PagedStoreInfo {
  // Stored payload total includes both copies in capability 2. Individual
  // StoreObjectInfo lengths still describe one encoded stream; headers/pages
  // and padding are charged by physical_end, not this payload-only counter.
  std::uint64_t generation=0,checkpoint_generation=0,physical_end=0;
  std::uint64_t objects=0,logical_bytes=0,stored_payload_bytes=0;
  std::uint32_t height=0;
  bool degraded_roots=false,degraded_metadata=false;
  bool mirrored_payloads=false,degraded_payloads=false;
  std::uint32_t metadata_page_bytes=0;
  // Counts objects once, regardless of the number of protected copies.
  std::uint32_t stored_lz4_candidates=0;
  // Exact allocation proof allowed these verified candidates to skip encoding a CPU control.
  std::uint32_t stored_lz4_without_cpu_comparison=0;
};
struct PagedStoreWriteResult {
  PagedStoreInfo storage;
  std::uint64_t write_bytes_upper_bound=0;
};
struct PagedCompactedSizes {
  std::uint64_t before=0,after_upper=0;
};
enum class PagedPayloadRepairProgress { idle, checked, repaired, capacity };
enum class PagedPayloadScrubState { idle, checked, repair_queued, unverified_payload, unverified_index, complete };
struct PagedPayloadScrubPosition {
  StoreIdentity image{};
  std::uint64_t generation=0,after=0,through=0;
  bool operator==(const PagedPayloadScrubPosition&) const = default;
};
// Charge both stored frames and the possible decoded bytes of both copies.
inline constexpr std::uint64_t kPagedScrubRecordWorkBytes=2ULL*(128+2ULL*kStoreMaxObjectBytes);
struct PagedPayloadScrubBudget {
  std::uint32_t maximum_objects=1;
  std::uint64_t maximum_object_work_bytes=kPagedScrubRecordWorkBytes;
  // Observe demand before taking another record on the owner's control
  // thread. The callback must not reenter storage or throw.
  std::function<bool(std::uint32_t examined)> should_yield;
};
struct PagedPayloadCheckpointObservation {
  StoreIdentity image{};
  std::uint64_t generation=0;
  std::array<std::byte,32> roots{};
};
namespace detail {
struct PagedObjectDifference {
  PagedPayloadCheckpointObservation baseline,current;
  std::size_t steps=0,changed_objects=0;
  std::uint64_t object_work_bytes=0;
};
}
struct PagedPayloadScrubResult {
  PagedPayloadScrubState state=PagedPayloadScrubState::idle;
  std::uint64_t object_id=0,verified_record_bytes=0;
  std::optional<PagedPayloadScrubPosition> resumable;
  std::uint64_t first_examined_object_id=0;
  std::uint32_t examined_objects=0;
  // Present after a complete in-process pass through one checked checkpoint.
  // An observation of the paged records, never writable admission authority.
  std::optional<PagedPayloadCheckpointObservation> verified_checkpoint;
};
enum class PagedRewriteMode { exact_checkpoint, reconcile_foreground, cold_compression, pack_short_inodes };
class IndexedCoherenceWriter;
class PagedObjectStoreWriter;
class PagedObjectStoreSnapshot final {
 public:
  // Checks roots and the root page. Descendants/payloads are checked on access;
  // this is deliberately NOT the legacy eager full-inventory open contract.
  static PagedObjectStoreSnapshot open(std::shared_ptr<StoreByteIo>,PagedStoreLimits);
  PagedObjectStoreSnapshot(PagedObjectStoreSnapshot&&) noexcept;
  PagedObjectStoreSnapshot& operator=(PagedObjectStoreSnapshot&&) noexcept;
  ~PagedObjectStoreSnapshot();
  StoreIdentity identity() const noexcept;
  PagedStoreLimits limits() const noexcept;
  std::uint32_t isolation_unit() const noexcept;
  // Packed layout accounting for sorted hypothetical encoded records, using this
  // image's capability/isolation. No backend I/O, root publication or encoding.
  std::uint64_t rebuilt_size(std::span<const StoreObjectInfo> records) const;
  // Compare packed compaction at this image's isolation unit, preserving the
  // encoding of untouched records. Use checked totals and changed lookup paths.
  // Charge replacements at their raw upper bound. A rebound object's payload
  // ranges from zero to its decoded length when the copy re-encodes it.
  PagedCompactedSizes rebuilt_size_after(std::span<const StoreMutation> changes,
      std::uint64_t rebound_object=0) const;
  PagedStoreInfo info() const noexcept;
  // True for directly mirrored objects or a bound, immutable sealed reader.
  bool payloads_protected() const noexcept;
  std::optional<StoreObjectInfo> stat(std::uint64_t id) const;
  std::vector<std::byte> read(std::uint64_t id) const;
  // Check the verified logical length before opening or decoding a typed object.
  std::vector<std::byte> read(std::uint64_t id,std::size_t maximum_decoded_bytes) const;
  // Absence is reported only for an absent verified key. Integrity or length
  // failures still throw before the caller receives decoded bytes.
  std::optional<std::vector<std::byte>> read_if_present(std::uint64_t id,std::size_t maximum_decoded_bytes) const;
  // Check the expected generation in the same lookup, before reading any payload.
  std::optional<std::vector<std::byte>> read_if_generation(std::uint64_t id,std::uint64_t generation,
      std::size_t maximum_decoded_bytes) const;
  // Stable keyset pagination: strictly after id, at most limit (1..4096).
  // Uses this immutable snapshot root; no whole-volume list or keyset in RAM.
  std::vector<StoreObjectInfo> list_page(std::uint64_t after,std::size_t limit) const;
  void verify_all() const; // Streaming CPU scrub; potentially long, explicitly invoked.
 private:
  friend class PagedObjectStoreWriter;
  friend class NativeFilesystemSnapshot;
  friend class NativeFilesystemWriter;
  friend class IndexedCoherenceSnapshot;
  friend class detail::IndexedVolumeView;
  friend class detail::NativeLz4CaptureLease;
  friend class detail::NativeGroupCaptureLease;
  friend class detail::NativeWriteCaptureLease;
  friend class detail::NativeNameIndex;
  static PagedObjectStoreSnapshot open_sealed(std::shared_ptr<detail::ProtectedStripeImage>);
  // Scoped to one snapshot and one complete decoded inventory. Only
  // successfully decoded records from a checked mirror pair earn reuse.
  struct AuditMetadataReads {
    struct Record {
      std::uint64_t id;
      std::size_t offset;
      std::uint32_t stored,logical;
    };
    struct Window {
      std::vector<Record> records;
      std::vector<std::byte> frames;
    };
    const PagedObjectStoreSnapshot& owner;
    Window primary{},paired{};
    std::size_t next_paired=0;
    std::vector<std::uint64_t> verified_ids{};
  };
  // Stream decoded objects after checking all payload copies. Metadata
  // already consumed in this decoded audit does not visit the caller twice.
  void visit_verified_objects(const std::function<void(std::uint64_t,std::vector<std::byte>)>&,
      AuditMetadataReads* audited=nullptr) const;
  std::optional<std::vector<std::byte>> read_audit_metadata(AuditMetadataReads&,std::uint64_t id,
      std::uint64_t last_id,std::size_t maximum_decoded_bytes,bool& verified) const;
  // For an already decoded and audited checkpoint under the same backing
  // lease. Both stored replicas still receive fresh reads and digest checks.
  void recheck_verified_mirrors(const PagedObjectStoreSnapshot& audited) const;
  // Compare retained checkpoints of the same append-only backing. The
  // baseline's immutable shared subtrees need an independent prior audit.
  // Discard partial visitor results if this returns an empty observation.
  std::optional<detail::PagedObjectDifference> visit_changed_objects(
      const PagedObjectStoreSnapshot& baseline,std::size_t maximum_steps,std::uint64_t maximum_object_work_bytes,
      const std::function<void(std::uint64_t,const std::optional<std::vector<std::byte>>&,
          const std::optional<std::vector<std::byte>>&)>& visit) const;
  struct Impl;
  class QueryScope {
   public:
    QueryScope(const QueryScope&)=delete;
    QueryScope& operator=(const QueryScope&)=delete;
    ~QueryScope();
   private:
    friend class PagedObjectStoreSnapshot;
    QueryScope(Impl&,detail::PagedReadMetadata*) noexcept;
    Impl* owner_=nullptr;
    detail::PagedReadMetadata* reusable_=nullptr;
    bool owns_lookup_pages_=false;
  };
  // Query scratch can follow a verified read-ahead window on the exact same
  // committed backing. Each active query owns it exclusively.
  QueryScope scoped_query(detail::PagedReadMetadata* reusable=nullptr) const noexcept;
  QueryScope scoped_query(std::shared_ptr<detail::PagedReadMetadata>& retained) const noexcept;
  std::shared_ptr<detail::PagedReadMetadata> take_query_metadata() const noexcept;
  // Consume the span before requesting another metadata object.
  std::span<const std::byte> read_query_metadata(std::uint64_t,std::size_t,
      std::vector<std::byte>& uncached) const;
  std::shared_ptr<StoreByteIo> backing_for_volume_head() const;
  bool same_checkpoint(const PagedObjectStoreSnapshot&) const noexcept;
  std::optional<std::vector<std::byte>> read_matching(std::uint64_t id,std::size_t maximum_decoded_bytes,
      std::optional<std::uint64_t> expected_generation,detail::NativeLz4ReadRoute* route=nullptr) const;
  bool capture_native_lz4(std::uint64_t object,std::size_t maximum_decoded,std::size_t maximum_encoded,
      detail::NativeLz4CapturedFrame&,std::optional<std::size_t> remaining_frame_bytes={}) const;
  bool capture_group_read_record(std::uint64_t object,std::size_t maximum_decoded,
      std::optional<std::uint64_t> generation,detail::PagedGroupReadFrame&) const;
  bool matches_group_read(const detail::PagedGroupReadRecord& member,const detail::PagedGroupReadRecord& base,
      const detail::PagedReadMetadata&,const std::function<bool()>& verify_current_reference) const noexcept;
  std::optional<std::pair<std::uint64_t,std::vector<std::byte>>> read_first_after(std::uint64_t after,
      std::uint64_t last,std::size_t maximum_decoded_bytes) const;
  static PagedObjectStoreSnapshot open_impl(std::shared_ptr<StoreByteIo>,PagedStoreLimits,bool retain_lookup_pages);
  explicit PagedObjectStoreSnapshot(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
enum class PagedStoreBankLayout { separate, shared, compact };

struct PagedStoreMirroredLayout {
  std::uint32_t isolation_unit=0;
  bool shared_banks=false,compact_roots=false;
  bool operator==(const PagedStoreMirroredLayout&) const noexcept=default;
};

class PagedObjectStoreWriter final {
 public:
  class Rewrite;
  static PagedObjectStoreWriter create(std::shared_ptr<StoreByteIo> empty,
      StoreIdentity,PagedStoreLimits,StoreCompressionOptions={});
  // Every payload has an independently checked copy in disjoint qualified
  // failure units. The shared layout uses capability 3 when a bank is
  // larger than a page. Compact also sizes root slots to the qualified
  // failure unit when it is narrower than the legacy slot spacing.
  static PagedObjectStoreWriter create_mirrored(std::shared_ptr<StoreByteIo> empty,
      StoreIdentity,PagedStoreLimits,StoreCompressionOptions={},
      PagedStoreBankLayout=PagedStoreBankLayout::separate);
  // Reproduce a validated mirrored layout in a new store. The provider must
  // support exactly the encoded isolation unit.
  static PagedObjectStoreWriter create_mirrored(std::shared_ptr<StoreByteIo> empty,
      StoreIdentity,PagedStoreLimits,StoreCompressionOptions,PagedStoreMirroredLayout);
  // Exclusive explicit recovery. Fully CPU-scrubs before further writes;
  // repairs root publication only. Damaged descendant metadata is readable via
  // its peer but requires a future streaming rebuild before writable resume.
  static PagedObjectStoreWriter resume(std::shared_ptr<StoreByteIo>,StoreIdentity,
      std::uint64_t expected_generation,PagedStoreLimits,StoreCompressionOptions={});
  // Streaming compact/recovery copy into a NEW empty backend/new identity.
  // Reads surviving metadata peers and independently checks CPU payload bytes.
  // Preserves object IDs/generations. No target root is published until the
  // entire copy is checked. Source must
  // be current and quiescent; source/pinned snapshots are never modified.
  static PagedObjectStoreWriter rebuild(const PagedObjectStoreSnapshot&,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      PagedStoreLimits,StoreCompressionOptions={});
  // One explicit candidate while this foreground writer remains alive. No
  // target writes during preparation or initial incremental source validation.
  Rewrite prepare_rebuild(std::shared_ptr<StoreByteIo> empty_target,StoreIdentity,
      StoreCompressionOptions={},bool reencode=true) const;
  PagedObjectStoreWriter(PagedObjectStoreWriter&&) noexcept;
  PagedObjectStoreWriter& operator=(PagedObjectStoreWriter&&) noexcept;
  ~PagedObjectStoreWriter();
  // Same <=256 ops / 4 MiB input / 1 MiB object limits as the flat store;
  // inventory is bounded by backing capacity, not kStoreMaxObjects.
  // Three barriers; any I/O/publication failure terminally fences this writer.
  PagedStoreInfo commit(std::span<const StoreMutation>);
  // Charge the full appended span and both root writes before asking the
  // backend to admit growth. A budget refusal performs no writes or flushes.
  PagedStoreWriteResult commit_with_write_budget(std::span<const StoreMutation>,std::uint64_t maximum_write_bytes);
  // Actual backend barrier; no new records, root publication or generation.
  // Check current roots/contract/extent before and after. Any failure after
  // barrier entry fences the writer; preflight allocation pressure does not.
  PagedStoreInfo flush_checkpoint();
  PagedObjectStoreSnapshot snapshot() const;
  // Lower bound within this writer's lifetime. Includes superseded pages
  // and encoded records. Readers can still pin every one of these bytes.
  std::uint64_t obsolete_bytes() const noexcept;
  bool poisoned() const noexcept;
 private:
  friend class detail::NativeObjectWriter;
  friend class IndexedCoherenceWriter;
  friend class NativeFileSession;
  friend class NativeFilesystemWriter;
  friend class detail::IndexedSharedBasePreparation;
  friend class detail::NativeNameIndex;
  std::optional<PagedStoreMirroredLayout> mirrored_write_layout() const noexcept;
  std::uint64_t packed_folded_end_bound(std::uint32_t failure_unit,std::size_t rebound_bytes) const noexcept;
  // The indexed session has already verified the selected native checkpoint and
  // proved retired-owner admission before enabling payload repair.
  static PagedObjectStoreWriter resume_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,
      std::uint64_t expected_generation,PagedStoreLimits,StoreCompressionOptions,bool repair_payloads,
      const PagedObjectStoreSnapshot* verified_indexed_source=nullptr);
  // Advisory compact metadata only. Fence the checked root without repairing
  // it. Descendant pages and objects are checked as they are used.
  static PagedObjectStoreWriter resume_advisory(const PagedObjectStoreSnapshot&,StoreCompressionOptions);
  static PagedObjectStoreWriter create_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,
      PagedStoreLimits,StoreCompressionOptions,bool mirrored,std::span<const StoreMutation> initial={},
      std::uint64_t maximum_write_bytes=UINT64_MAX,
      const std::function<bool(std::uint64_t)>& reserve_writes={},bool compact_metadata=false,
      PagedStoreBankLayout=PagedStoreBankLayout::separate,
      std::optional<PagedStoreMirroredLayout> exact_layout={});
  struct RebuildColdEncoding {
    std::uint64_t after_generation,first_object,past_last_object;
    std::function<bool(std::uint64_t)> reserve_writes;
    bool eligible(std::uint64_t id) const noexcept {return id>=first_object && id<past_last_object;}
  };
  Rewrite prepare_rebuild_replacing(std::shared_ptr<StoreByteIo>,StoreIdentity,
      StoreCompressionOptions,std::span<const std::byte> replacement,bool reencode,
      std::size_t identity_offset=40,PagedRewriteMode=PagedRewriteMode::exact_checkpoint,
      std::optional<RebuildColdEncoding> cold={},
      std::optional<detail::PagedInodeProjection> projection={}) const;
  struct RebuildRetention {
    std::size_t maximum_object_bytes;
    std::function<bool(std::uint64_t,std::span<const std::byte>)> keep;
    std::function<bool(std::uint64_t)> charge;
  };
  // Private filtered rotation of an advisory catalog on distinct backing.
  Rewrite prepare_rebuild_retaining(std::shared_ptr<StoreByteIo>,StoreIdentity,
      StoreCompressionOptions,RebuildRetention) const;
  Rewrite prepare_rebuild_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,
      StoreCompressionOptions,std::span<const std::byte> replacement,bool reencode,
      std::size_t identity_offset,std::optional<RebuildRetention>,PagedRewriteMode,
      std::optional<RebuildColdEncoding> cold={},
      std::function<void(std::uint64_t)> folded_admission={},
      std::optional<detail::PagedInodeProjection> projection={}) const;
  enum class RebuildPayloads { preserve, sealed_workspace, mirrored_recovery };
  static PagedObjectStoreWriter rebuild_replacing(const PagedObjectStoreSnapshot&,
      std::shared_ptr<StoreByteIo>,StoreIdentity,PagedStoreLimits,StoreCompressionOptions,
      std::uint64_t replacement_id,std::span<const std::byte> replacement,bool reencode,
      std::size_t identity_offset=40,RebuildPayloads=RebuildPayloads::preserve);
  static detail::FoldedCheckpoint rebuild_folded(const PagedObjectStoreSnapshot&,
      std::shared_ptr<StoreByteIo>,StoreIdentity,StoreCompressionOptions,
      std::span<const std::byte> rebound_root,std::size_t identity_offset);
  PagedObjectStoreSnapshot snapshot_impl(bool retain_lookup_pages) const;
  PagedObjectStoreSnapshot snapshot_for_staging(bool query_cache=false) const;
  bool concurrent_reads_supported() const noexcept;
  // Pin the selected state without backing I/O. The capture has private query,
  // decoder and repair state and needs a concurrent provider.
  std::optional<PagedObjectStoreSnapshot> snapshot_for_capture() const;
  // Borrowed by serialized indexed queries. Independent snapshots and staged
  // workers do not schedule repairs on the selected writer.
  PagedObjectStoreSnapshot snapshot_for_indexed_read() const;
  // Validate the native namespace against the freshly checked tree on each
  // side of the barrier. The borrowed snapshot and its cache end there.
  PagedStoreInfo flush_checkpoint_verified(const std::function<void(const PagedObjectStoreSnapshot&)>&);
  bool payload_repair_pending() const noexcept;
  std::uint64_t capacity_repair_generation() const noexcept;
  PagedPayloadRepairProgress repair_payload();
  PagedPayloadScrubResult scrub_payload(const PagedPayloadScrubBudget& budget={});
  bool restore_payload_scrub(const PagedPayloadScrubPosition&) noexcept;
  std::uint64_t generation_for_staging() const noexcept;
  std::uint64_t physical_end_for_staging() const noexcept;
  std::uint64_t append_floor_for_staging() const noexcept;
  std::uint64_t compaction_savings_lower_bound(std::uint64_t extra_stored_bytes) const noexcept;
  // Native inode records consume their own metadata entries. Keep public
  // transactions at 256 operations. The native adapter admits 512 operations
  // with 4 MiB input, or 768 operations and 64 KiB extra directory-index input
  // for the explicit indexed-name layout, or 1024 operations / 128 KiB extra
  // input for shared-base namespaces. Public admission is unchanged.
  PagedStoreInfo commit_native(std::span<const StoreMutation>,bool directory_indexes=false,bool shared_bases=false);
  PagedStoreInfo commit_staged(std::vector<StoreMutation>);
  std::optional<PagedStoreInfo> commit_if_compacted_smaller(std::span<const StoreMutation>,
      std::uint64_t rebound_object,PagedCompactedSizes&,std::span<const std::span<const StoreMutation>> alternatives,
      std::size_t& selected);
  struct CompactedAdmission {
    std::uint64_t rebound_object;
    PagedCompactedSizes& sizes;
    std::span<const std::span<const StoreMutation>> alternatives;
    std::size_t selected=0;
  };
  PagedStoreWriteResult commit_impl(std::span<const StoreMutation>,std::size_t maximum_operations,
      std::uint64_t maximum_input,std::uint64_t maximum_write_bytes,
      const std::function<bool(std::uint64_t)>& reserve_writes={},CompactedAdmission* compacted=nullptr,
      std::span<StoreMutation> owned={});
  struct Impl;
  explicit PagedObjectStoreWriter(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
enum class PagedRewritePhase {verifying_source,copying,verifying_target,publishing,
    verifying_publication,ready,failed,building_index,awaiting_charge,reconciling,verifying_reconciliation,
    screening_compression,declined};
struct PagedRewriteProgress {
  PagedRewritePhase phase=PagedRewritePhase::failed;
  std::uint64_t objects=0,completed_in_phase=0,required_write_bytes=0;
  StoreIdentity candidate_identity{};
};
// One control thread. Validate the source owner and checkpoint before using a
// candidate. The optional indexed compactor reconciles immutable checkpoints.
// All modes require an exact current checkpoint at finish. Root publication
// stays separate from bounded payload and index preparation.
// Destruction cancels, releases only the target lease and retains partial bytes.
class PagedObjectStoreWriter::Rewrite final {
 public:
  Rewrite(Rewrite&&) noexcept;
  Rewrite& operator=(Rewrite&&) noexcept;
  ~Rewrite();
  bool matches(const PagedObjectStoreWriter&) const noexcept;
  bool ready_for(const PagedObjectStoreWriter&) const noexcept;
  std::uint64_t verified_capacity_repair_generation() const noexcept;
  StoreIdentity identity() const noexcept;
  bool replaces_native_root() const noexcept;
  PagedRewriteProgress progress() const noexcept;
  bool advance(const PagedObjectStoreWriter&);
  PagedObjectStoreWriter finish(const PagedObjectStoreWriter&);
 private:
  friend class PagedObjectStoreWriter;
  friend class NativeFileSession;
  friend class NativeFilesystemWriter;
  void verify_folded_source(const PagedObjectStoreWriter&) const;
  detail::FoldedCheckpoint release_folded_workspace(const PagedObjectStoreWriter&);
  std::uint64_t cold_encoding_through() const noexcept;
  bool packs_short_inodes() const noexcept;
  struct Impl;
  explicit Rewrite(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
} // namespace flitzfs
