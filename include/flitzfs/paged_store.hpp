#pragma once
#include "flitzfs/object_store.hpp"
#include <functional>
#include <optional>
#include <stdexcept>

namespace flitzfs {
namespace detail {
struct FoldedCheckpoint;
class PagedPhysicalInspection;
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
struct PagedStoreAppendDemand {
  StoreIdentity image{};
  std::uint64_t source_generation=0,append_floor=0,required_end=0;
  bool operator==(const PagedStoreAppendDemand&) const=default;
};
// Resource or capacity rejection during nonmutating transaction preparation.
class PagedStoreCapacityError final:public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
  PagedStoreCapacityError(const char* message,bool physical_space,std::uint64_t append_shortfall=0,
      std::optional<PagedStoreAppendDemand> demand={})
      :std::runtime_error(message),physical_space_(physical_space),append_shortfall_(append_shortfall),demand_(demand){}
  bool physical_space_exhausted() const noexcept {return physical_space_;}
  // Planning can stop at the first refused record. This is then a lower bound.
  std::uint64_t append_shortfall_bytes() const noexcept {return append_shortfall_;}
  // Exact encoded image end when a complete plan reached a capacity check.
  const std::optional<PagedStoreAppendDemand>& append_demand() const noexcept {return demand_;}
 private:
  bool physical_space_=false;
  std::uint64_t append_shortfall_=0;
  std::optional<PagedStoreAppendDemand> demand_{};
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
struct PagedStoreAppendComponents {
  std::uint64_t record_bytes=0;     // Encoded records, their framing and stored copies.
  std::uint64_t index_page_bytes=0; // Both copies of the paged object index.
  std::uint64_t padding_bytes=0;    // Remaining bytes in the appended span.
  std::uint32_t replaced_leaf_pages=0;  // Distinct old leaves affected by changed keys.
  std::uint32_t replaced_index_pages=0; // Old pages on those paths, including leaves.
  std::uint32_t written_index_pages=0;  // New pages, counting each mirrored pair once.
};
struct PagedStoreAppendProjection {
  StoreIdentity image{};
  std::uint64_t source_generation=0;
  std::uint64_t append_floor=0,physical_end_upper_bound=0;
  std::uint32_t replaced_leaf_pages=0,replaced_index_pages=0,written_index_pages=0;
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
  std::uint64_t object_work_bytes=0,backing_read_bytes=0;
};
struct PagedBackingReadBudget {
  std::uint64_t maximum_bytes=0;
  std::uint64_t bytes=0;
  bool exhausted=false;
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
  /// Open checked roots and the root page. Later accesses verify descendants and payloads.
  /// @param[in] image Readable backing to retain in the snapshot.
  /// @param[in] limits Maximum admitted backing size in bytes.
  /// @return The owned read-only view of the selected checkpoint.
  static PagedObjectStoreSnapshot open(std::shared_ptr<StoreByteIo> image,PagedStoreLimits limits);
  /// Take ownership of an existing snapshot.
  /// @param[in,out] other Source snapshot.
  PagedObjectStoreSnapshot(PagedObjectStoreSnapshot&& other) noexcept;
  /// Replace the current snapshot with an existing snapshot.
  /// @param[in,out] other Source snapshot whose ownership is transferred.
  /// @return This snapshot after the transfer.
  PagedObjectStoreSnapshot& operator=(PagedObjectStoreSnapshot&& other) noexcept;
  /// Release the retained image reference.
  ~PagedObjectStoreSnapshot();
  /// @return Selected image identity, or a zero identity for a moved-from snapshot.
  StoreIdentity identity() const noexcept;
  /// @return Admitted backing limits, or default limits for a moved-from snapshot.
  PagedStoreLimits limits() const noexcept;
  /// @return Qualified checkpoint isolation unit in bytes, or zero for a moved-from snapshot.
  std::uint32_t isolation_unit() const noexcept;
  /// Estimate a packed rebuild using this checkpoint's layout and isolation unit.
  /// @param[in] records Hypothetical object records ordered by strictly increasing nonzero ID.
  /// @return Physical bytes required for the packed image with the supplied stored lengths.
  std::uint64_t rebuilt_size(std::span<const StoreObjectInfo> records) const;
  /// Compare packed rebuild sizes using checked object totals and changed lookup paths.
  /// Untouched records retain their encoding. Replacements are priced at their raw upper bound.
  /// @param[in] changes Hypothetical inserts, replacements and erasures with distinct object IDs.
  /// @param[in] rebound_object Object whose re-encoded payload ranges from zero to its decoded length.
  ///                           Zero leaves every untouched object at its checked stored length.
  /// @return Packed size before and lower and upper packed size bounds after the changes.
  PagedCompactedSizes rebuilt_size_after(std::span<const StoreMutation> changes,
      std::uint64_t rebound_object=0) const;
  /// Price a staged object batch on this checkpoint using raw record lengths.
  /// Reads only index pages. Performs no encoding, write admission or publication.
  /// @param[in] changes Nonempty staged inserts, replacements and erasures within ordinary commit limits.
  /// @param[in] append_floor Current writer append boundary at this checkpoint, aligned to the isolation unit.
  /// @param[in] maximum_index_visits Maximum number of old index pages to visit, counting replica pairs once.
  /// @return Source-bound end and exact index page counts, or empty on unavailable state or budget exhaustion.
  /// The end can exceed configured capacity. Invalid inputs and unreadable index pages throw.
  std::optional<PagedStoreAppendProjection> project_append(std::span<const StoreMutation> changes,
      std::uint64_t append_floor,std::uint32_t maximum_index_visits) const;
  /// @return Selected checkpoint information and observed health, or default information after a move.
  PagedStoreInfo info() const noexcept;
  /// @return Whether objects are directly mirrored or bound to an immutable sealed reader.
  bool payloads_protected() const noexcept;
  /// Look up an object's checked metadata.
  /// @param[in] id Object ID at the selected checkpoint.
  /// @return Object metadata if the key exists, or an empty result if it is absent.
  std::optional<StoreObjectInfo> stat(std::uint64_t id) const;
  /// Read and verify a complete object up to the format's object size limit.
  /// @param[in] id Object ID at the selected checkpoint.
  /// @return Owned decoded bytes.
  /// @throws std::runtime_error If the object is absent or fails verification.
  std::vector<std::byte> read(std::uint64_t id) const;
  /// Check the logical length before reading or decoding a typed object.
  /// @param[in] id Object ID at the selected checkpoint.
  /// @param[in] maximum_decoded_bytes Maximum accepted logical object length in bytes.
  /// @return Owned decoded bytes.
  /// @throws std::runtime_error If the object is absent, exceeds the limit, or fails verification.
  std::vector<std::byte> read(std::uint64_t id,std::size_t maximum_decoded_bytes) const;
  /// Read and verify the object when the checked key exists.
  /// @param[in] id Object ID at the selected checkpoint.
  /// @param[in] maximum_decoded_bytes Maximum accepted logical object length in bytes.
  /// @return Owned decoded bytes, or an empty result for an absent key.
  /// @throws std::runtime_error If verification or length admission fails.
  std::optional<std::vector<std::byte>> read_if_present(std::uint64_t id,std::size_t maximum_decoded_bytes) const;
  /// Check the expected generation in the key lookup before reading the payload.
  /// @param[in] id Object ID at the selected checkpoint.
  /// @param[in] generation Expected object generation.
  /// @param[in] maximum_decoded_bytes Maximum accepted logical object length in bytes.
  /// @return Owned decoded bytes, or an empty result for an absent or differently versioned object.
  /// @throws std::runtime_error If verification or length admission fails.
  std::optional<std::vector<std::byte>> read_if_generation(std::uint64_t id,std::uint64_t generation,
      std::size_t maximum_decoded_bytes) const;
  /// Read one metadata page from this immutable checkpoint in increasing object-ID order.
  /// @param[in] after Exclusive cursor. Zero starts before the first object.
  /// @param[in] limit Maximum entries to return, from 1 through 4,096.
  /// @return Owned page of object metadata, empty after the final object.
  std::vector<StoreObjectInfo> list_page(std::uint64_t after,std::size_t limit) const;
  /// Stream a CPU scrub over the checkpoint's metadata and payloads.
  /// Inspect info() for degradation observed during the scrub.
  void verify_all() const;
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
  friend class detail::PagedPhysicalInspection;
  static PagedObjectStoreSnapshot open_sealed(std::shared_ptr<detail::ProtectedStripeImage>);
  // Scoped to one snapshot and one complete decoded inventory. Only
  // successfully decoded records from a checked mirror pair earn reuse.
  struct AuditMetadataReads {
    AuditMetadataReads(const PagedObjectStoreSnapshot&,std::size_t lookup_budget);
    ~AuditMetadataReads();
    void release_lookup() noexcept;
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
    struct LookupCache;
    std::unique_ptr<LookupCache> lookup;
  };
  // Stream decoded objects after checking all payload copies. Metadata
  // already consumed in this decoded audit does not visit the caller twice.
  void visit_verified_objects(const std::function<void(std::uint64_t,std::vector<std::byte>)>&,
      AuditMetadataReads* audited=nullptr) const;
  std::optional<std::vector<std::byte>> read_audit_metadata(AuditMetadataReads&,std::uint64_t id,
      std::uint64_t last_id,std::size_t maximum_decoded_bytes,bool& verified) const;
  // Reuse checked lookup pages for one frame. The independent inventory still verifies both copies.
  std::optional<std::vector<std::byte>> read_audit_frame(const AuditMetadataReads&,std::uint64_t id,
      std::size_t maximum_decoded_bytes) const;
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
  class ReadBudgetScope {
   public:
    ReadBudgetScope(const ReadBudgetScope&)=delete;
    ReadBudgetScope& operator=(const ReadBudgetScope&)=delete;
    ~ReadBudgetScope();
    std::uint64_t bytes() const noexcept {return budget_.bytes;}
    bool exhausted() const noexcept {return budget_.exhausted;}
   private:
    friend class PagedObjectStoreSnapshot;
    ReadBudgetScope(Impl&,Impl&,std::uint64_t maximum_bytes);
    Impl& source_;
    Impl& baseline_;
    detail::PagedBackingReadBudget budget_;
  };
  // Charge exact requests from both serialized snapshots to one allowance.
  ReadBudgetScope scoped_read_budget(const PagedObjectStoreSnapshot& baseline,
      std::uint64_t maximum_bytes) const;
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
  /// @param[in,out] retained Checked metadata for this exact healthy checkpoint.
  /// @param[in] demand_inode CPU-only partial demand owner; zero clears recency history.
  /// @param[in] demand_block Logical extent ordinal when demand_inode is nonzero.
  /// @return Exclusive query scope; demand history only selects leaf replacement.
  QueryScope scoped_query(std::shared_ptr<detail::PagedReadMetadata>& retained,
      std::uint64_t demand_inode=0,std::uint64_t demand_block=0) const noexcept;
  std::shared_ptr<detail::PagedReadMetadata> take_query_metadata() const noexcept;
  // Consume the span before requesting another metadata object.
  std::span<const std::byte> read_query_metadata(std::uint64_t,std::size_t,
      std::vector<std::byte>& uncached) const;
  std::shared_ptr<StoreByteIo> backing_for_volume_head() const;
  bool same_checkpoint(const PagedObjectStoreSnapshot&) const noexcept;
  // One exact selected mirrored entry, bounded and independently checked on both copies.
  unsigned verify_retained_group_copies(std::uint64_t object,std::uint64_t generation,
      std::size_t maximum_decoded) const;
  std::optional<std::vector<std::byte>> read_matching(std::uint64_t id,std::size_t maximum_decoded_bytes,
      std::optional<std::uint64_t> expected_generation,detail::NativeLz4ReadRoute* route=nullptr,
      const AuditMetadataReads* audited=nullptr) const;
  bool capture_native_lz4(std::uint64_t object,std::size_t maximum_decoded,std::size_t maximum_encoded,
      detail::NativeLz4CapturedFrame&,std::optional<std::size_t> remaining_frame_bytes={}) const;
  bool capture_group_read_record(std::uint64_t object,std::size_t maximum_decoded,
      std::optional<std::uint64_t> generation,detail::PagedGroupReadFrame&) const;
  bool matches_group_read(const detail::PagedGroupReadRecord& member,const detail::PagedGroupReadRecord& base,
      const detail::PagedReadMetadata&,const std::function<bool()>& verify_current_reference) const noexcept;
  std::optional<std::pair<std::uint64_t,std::vector<std::byte>>> read_first_after(std::uint64_t after,
      std::uint64_t last,std::size_t maximum_decoded_bytes) const;
  bool cached_range_empty(std::uint64_t after,std::uint64_t last) const noexcept;
  // Checked metadata only; writes at most the supplied number of sorted IDs.
  std::size_t checked_ids_after(std::uint64_t after,std::span<std::uint64_t> output) const;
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
  /// Create and publish an empty paged store.
  /// @param[in,out] empty New, exclusively owned backing for the initial checkpoint.
  /// @param[in] id Unique nonzero image identity.
  /// @param[in] limits Admitted backing limits in bytes.
  /// @param[in] compression CPU encoding policy for new objects.
  /// @return Writer holding the new store's lease.
  static PagedObjectStoreWriter create(std::shared_ptr<StoreByteIo> empty,
      StoreIdentity id,PagedStoreLimits limits,StoreCompressionOptions compression={});
  /// Create a paged store with independently checked payload copies in disjoint qualified failure units.
  /// Shared layout uses capability 3 when a bank is larger than a page. Compact layout also sizes
  /// root slots to the qualified failure unit when it is narrower than the legacy slot spacing.
  /// @param[in,out] empty New, exclusively owned backing for the initial checkpoint.
  /// @param[in] id Unique nonzero image identity.
  /// @param[in] limits Admitted backing limits in bytes.
  /// @param[in] compression CPU encoding policy for new objects.
  /// @param[in] layout Requested bank and root-slot layout.
  /// @return Writer holding the mirrored store's lease.
  static PagedObjectStoreWriter create_mirrored(std::shared_ptr<StoreByteIo> empty,
      StoreIdentity id,PagedStoreLimits limits,StoreCompressionOptions compression={},
      PagedStoreBankLayout layout=PagedStoreBankLayout::separate);
  /// Create a store using the exact isolation unit and slot layout of a validated mirror.
  /// @param[in,out] empty New, exclusively owned backing qualified for that unit.
  /// @param[in] id Unique nonzero image identity.
  /// @param[in] limits Admitted backing limits in bytes.
  /// @param[in] compression CPU encoding policy for new objects.
  /// @param[in] layout Validated source geometry to reproduce.
  /// @return Writer holding the new mirrored store's lease.
  static PagedObjectStoreWriter create_mirrored(std::shared_ptr<StoreByteIo> empty,
      StoreIdentity id,PagedStoreLimits limits,StoreCompressionOptions compression,PagedStoreMirroredLayout layout);
  /// Scrub an exclusively owned store and resume the selected checkpoint, repairing root publication as needed.
  /// Descendant metadata damage requires a checked streaming rebuild before writable resume.
  /// @param[in,out] image Backing to verify, fence and repair.
  /// @param[in] expected_identity Previously verified image identity.
  /// @param[in] expected_generation Exact publication generation to resume.
  /// @param[in] limits Admitted backing limits in bytes.
  /// @param[in] compression CPU encoding policy for subsequent writes.
  /// @return Resumed writer holding the recovered image lease.
  static PagedObjectStoreWriter resume(std::shared_ptr<StoreByteIo> image,StoreIdentity expected_identity,
      std::uint64_t expected_generation,PagedStoreLimits limits,StoreCompressionOptions compression={});
  /// Resume only an already healthy fully verified image. Under the ordinary
  /// exclusive writer lease, refuse degraded roots instead of republishing
  /// them. A successful admission fences the same checkpoint without writes.
  static PagedObjectStoreWriter resume_healthy(std::shared_ptr<StoreByteIo> image,
      StoreIdentity expected_identity,std::uint64_t expected_generation,
      PagedStoreLimits limits,StoreCompressionOptions compression={});
  /// Stream a verified compact copy, using surviving peers when needed.
  /// Publish the target root after checking the whole copy.
  /// @param[in] source Current quiescent snapshot. This operation reads its backing.
  /// @param[in,out] empty_target New backing that receives the verified copy.
  /// @param[in] new_identity Distinct identity for the rebuilt store.
  /// @param[in] limits Admitted target backing limits in bytes.
  /// @param[in] compression CPU encoding policy for the copy and subsequent writes.
  /// @return Writer holding the rebuilt store, with the original object IDs and generations.
  static PagedObjectStoreWriter rebuild(const PagedObjectStoreSnapshot& source,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      PagedStoreLimits limits,StoreCompressionOptions compression={});
  /// Prepare a bounded rebuild against this live foreground owner.
  /// Target writes start after the candidate's initial source verification.
  /// @param[in,out] empty_target New backing reserved for successive rebuild steps.
  /// @param[in] new_identity Distinct identity for the candidate.
  /// @param[in] compression CPU encoding policy for re-encoded records and future writes.
  /// @param[in] reencode Whether to re-encode live records. False preserves their encoding.
  /// @return A rebuild candidate that retains the target lease.
  Rewrite prepare_rebuild(std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      StoreCompressionOptions compression={},bool reencode=true) const;
  /// Take ownership of an existing writer's lease.
  /// @param[in,out] other Source writer whose ownership is transferred.
  PagedObjectStoreWriter(PagedObjectStoreWriter&& other) noexcept;
  /// Release the current writer and take ownership from another writer.
  /// @param[in,out] other Source of the writer lease.
  /// @return This writer after the transfer.
  PagedObjectStoreWriter& operator=(PagedObjectStoreWriter&& other) noexcept;
  /// Release the writer lease, including a lease held after a terminal failure.
  ~PagedObjectStoreWriter();
  /// Publish an atomic batch through three barriers. Backing capacity bounds the total inventory.
  /// Publication failure fences this writer.
  /// @param[in] mutations Up to 256 operations, 4 MiB of new data and 1 MiB per object.
  /// @return The published checkpoint after the backing flushes.
  PagedStoreInfo commit(std::span<const StoreMutation> mutations);
  /// Bound the appended span and both root writes before admitting backing growth.
  /// @param[in] mutations Atomic mutation batch with the same limits as commit().
  /// @param[in] maximum_write_bytes Maximum allowed charge for the batch, in bytes.
  /// @return The published checkpoint and upper bound on backing writes.
  /// @throws PagedStoreCapacityError If the batch exceeds the allowance, before writes or flushes.
  PagedStoreWriteResult commit_with_write_budget(std::span<const StoreMutation> mutations,
      std::uint64_t maximum_write_bytes);
  /// Flush the current checkpoint, checking roots, backing contract and extent before and after.
  /// A failure after barrier entry fences the writer. Preflight allocation pressure leaves it usable.
  /// @return The checked checkpoint at its existing generation.
  PagedStoreInfo flush_checkpoint();
  /// Check the root page of the writer's last published checkpoint.
  /// @return Owned snapshot retaining the backing for that checkpoint.
  PagedObjectStoreSnapshot snapshot() const;
  /// @return Lower bound on obsolete bytes observed by this writer, or zero if it is terminal.
  /// This includes superseded pages and encoded records that earlier readers can still pin.
  std::uint64_t obsolete_bytes() const noexcept;
  /// @return Whether this writer is unable to continue publication.
  bool poisoned() const noexcept;
 private:
  friend class detail::NativeObjectWriter;
  friend class IndexedCoherenceWriter;
  friend class NativeFileSession;
  friend class NativeFilesystemWriter;
  friend class detail::IndexedSharedBasePreparation;
  friend class detail::NativeNameIndex;
  friend class detail::PagedPhysicalInspection;
  std::optional<PagedStoreMirroredLayout> mirrored_write_layout() const noexcept;
  bool raw_retention_available(const PagedObjectStoreSnapshot&) const noexcept;
  std::optional<std::array<PagedStoreAppendProjection,2>> project_raw_retention_pair(
      const PagedObjectStoreSnapshot&,std::span<const StoreMutation> stock,
      std::span<const StoreMutation> alternative) const;
  std::uint64_t packed_folded_end_bound(std::uint32_t failure_unit,std::size_t rebound_bytes) const noexcept;
  bool compacted_at_record_floor(std::uint64_t minimum_records) const noexcept;
  // The indexed session has already verified the selected native checkpoint and
  // proved retired-owner admission before enabling payload repair.
  static PagedObjectStoreWriter resume_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,
      std::uint64_t expected_generation,PagedStoreLimits,StoreCompressionOptions,bool repair_payloads,
      const PagedObjectStoreSnapshot* verified_indexed_source=nullptr,bool allow_root_repair=true);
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
    std::uint64_t after_generation=0,first_object=0,past_last_object=0;
    std::function<bool(std::uint64_t)> reserve_writes;
    // Exact current native occupied-image publication boundary; zero disables
    // the optional small-coarse no-gain proof.
    std::uint64_t publication_limit=0;
    bool eligible(std::uint64_t id) const noexcept {return id>=first_object && id<past_last_object;}
  };
  Rewrite prepare_rebuild_replacing(std::shared_ptr<StoreByteIo>,StoreIdentity,
      StoreCompressionOptions,std::span<const std::byte> replacement,bool reencode,
      std::size_t identity_offset=40,PagedRewriteMode=PagedRewriteMode::exact_checkpoint,
      std::optional<RebuildColdEncoding> cold={},
      std::optional<detail::PagedInodeProjection> projection={}) const;
  struct RebuildRetention {
    std::size_t maximum_object_bytes=0;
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
  struct AppendObservation {
    // Optionally attribute bytes to records in a caller-owned object domain.
    std::uint64_t record_mask=0,record_prefix=0;
    PagedStoreAppendComponents components{};
    std::uint64_t matching_record_bytes=0;
  };
  PagedStoreInfo commit_staged(std::vector<StoreMutation>,AppendObservation* append=nullptr,
      const PagedStoreAppendProjection* retained_projection=nullptr);
  // A family has one reference identity. The owned compatible list contains
  // only checked independent member replacements and their rebound root;
  // staged payloads may be consumed during pricing, not published on refusal.
  struct CompactedFamily {
    std::span<const StoreMutation> primary;
    std::span<StoreMutation> compatible;
    std::size_t primary_precedence=0,compatible_precedence=0;
  };
  // Inputs: equivalent object membership in every family, checked independent
  // representation alternatives within each family, and the rebound root.
  // Outputs: strict compacted admission, selected family and actual compatible
  // object IDs; no selection on refusal.
  std::optional<PagedStoreInfo> commit_if_compacted_smaller(std::span<const CompactedFamily>,
      std::uint64_t rebound_object,PagedCompactedSizes&,std::size_t& selected,
      std::vector<std::uint64_t>& selected_compatible);
  struct CompactedAdmission {
    std::uint64_t rebound_object;
    PagedCompactedSizes& sizes;
    std::span<const CompactedFamily> families;
    std::vector<std::uint64_t> selected_compatible;
    std::size_t selected=0;
  };
  PagedStoreWriteResult commit_impl(std::span<const StoreMutation>,std::size_t maximum_operations,
      std::uint64_t maximum_input,std::uint64_t maximum_write_bytes,
      const std::function<bool(std::uint64_t)>& reserve_writes={},CompactedAdmission* compacted=nullptr,
      std::span<StoreMutation> owned={},AppendObservation* append=nullptr,
      const PagedStoreAppendProjection* retained_projection=nullptr);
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
  // Advisory cumulative full cold searches, completed no-gain reuse and
  // single-preset recipe attempts/successes. None grants publication.
  std::uint64_t cold_codec_trials=0,cold_no_gain_reused=0,cold_recipe_attempts=0,cold_recipe_reused=0;
};
// One control thread. Validate the source owner and checkpoint before using a
// candidate. The optional indexed compactor reconciles immutable checkpoints.
// All modes require an exact current checkpoint at finish. Root publication
// stays separate from bounded payload and index preparation.
// Destruction cancels, releases only the target lease and retains partial bytes.
class PagedObjectStoreWriter::Rewrite final {
 public:
  /// Construct an empty candidate without acquiring a target lease.
  Rewrite() noexcept;
  /// Take ownership of a partial or completed rebuild.
  /// @param[in,out] other Source candidate whose target lease is transferred.
  Rewrite(Rewrite&& other) noexcept;
  /// Release the current candidate and take ownership from another candidate.
  /// @param[in,out] other Source candidate whose target lease is transferred.
  /// @return This candidate after the transfer.
  Rewrite& operator=(Rewrite&& other) noexcept;
  /// Release the target lease and retain any bytes already written to the candidate.
  ~Rewrite();
  /// @return Whether no candidate implementation or target lease is owned.
  /// Empty includes moved-from, invalidated and finished candidates, not an ordinary incomplete candidate.
  [[nodiscard]] bool empty() const noexcept;
  /// Check whether this candidate can still use the foreground source.
  /// @param[in] writer Live writer to check for compatible ownership and checkpoint state.
  /// @return Whether this writer remains an eligible source.
  bool matches(const PagedObjectStoreWriter& writer) const noexcept;
  /// Check whether the candidate has verified this writer's exact current checkpoint.
  /// @param[in] writer Live source writer.
  /// @return Whether the target is ready for that checkpoint.
  bool ready_for(const PagedObjectStoreWriter& writer) const noexcept;
  /// @return Verified source generation for capacity repair, or zero without a confirmed repair.
  std::uint64_t verified_capacity_repair_generation() const noexcept;
  /// @return Candidate identity, or a zero identity for an empty candidate.
  StoreIdentity identity() const noexcept;
  /// @return Whether the candidate replaces the native root during reconstruction.
  bool replaces_native_root() const noexcept;
  /// @return Current phase, completed work, projected charge and candidate-local
  /// cold trial counters, or default failed progress. Counters are advisory.
  PagedRewriteProgress progress() const noexcept;
  /// Advance one bounded step. Failure releases the target lease and retains partial bytes.
  /// @param[in] writer Live writer supplying the source checkpoint.
  /// @return Whether the target is ready for the source checkpoint at the end of the step.
  bool advance(const PagedObjectStoreWriter& writer);
  /// Transfer an already verified target into a new writer.
  /// @param[in] writer Live source writer whose current checkpoint must still match exactly.
  /// @return Writer owning the verified target store.
  PagedObjectStoreWriter finish(const PagedObjectStoreWriter& writer);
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
