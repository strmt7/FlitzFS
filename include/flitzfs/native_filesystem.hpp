#pragma once
#include "flitzfs/object_store.hpp"
#include "flitzfs/paged_store.hpp"
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace flitzfs {
class PagedObjectStoreSnapshot;
class PagedObjectStoreWriter;
enum class NativeImageKind:std::uint32_t {flat=0,paged=1,indexed_paged=2,sealed_indexed=3};
enum class NativeIndexedDataLayout {extents,inline_small_files,packed_small_file_inodes};
constexpr bool valid_native_indexed_data_layout(NativeIndexedDataLayout layout) noexcept {
  return layout==NativeIndexedDataLayout::extents || layout==NativeIndexedDataLayout::inline_small_files ||
      layout==NativeIndexedDataLayout::packed_small_file_inodes;
}
struct NativeManagedForeground {
  StoreCompressionOptions compression;
  PagedStoreMirroredLayout layout;
  NativeIndexedDataLayout data_layout=NativeIndexedDataLayout::extents;
  bool operator==(const NativeManagedForeground& other) const noexcept {
    return layout==other.layout && data_layout==other.data_layout &&
        compression.mode==other.compression.mode && compression.zstd_level==other.compression.zstd_level &&
        compression.require_zstd==other.compression.require_zstd;
  }
};
struct NativeImageStorage {
  NativeImageKind kind=NativeImageKind::flat;
  std::uint64_t maximum_physical_bytes=0; // Required only for paged images.
  bool operator==(const NativeImageStorage&) const=default;
};
namespace detail {class NativeObjectSnapshot;class NativeObjectWriter;class IndexedSharedBasePreparation;class NativeLz4CaptureLease;class NativeWriteCaptureLease;class NativeVolumeFileReclaimer;struct NativeGroupReadRoute;enum class NativeInodeAction;}
// Native file and extent primitives shared by the CPU recovery reader and the
// Windows session adapter. The adapter owns mount and write admission.
inline constexpr std::uint32_t kNativeExtentBytes=65536;
inline constexpr std::uint64_t kNativeMaxFileBytes=1ULL<<40; // Sparse logical size.
inline constexpr std::uint32_t kNativeMaxReadBytes=4U*1024*1024;
inline constexpr std::size_t kNativeMaxNodes=256; // Legacy namespace cap, including root inode 1.
inline constexpr std::size_t kNativeMaxExtents=kStoreMaxObjects-1;
// Reserve one full metadata object inside the 4 MiB object-transaction budget.
inline constexpr std::size_t kNativeMaxDirtyExtents=(kStoreMaxTransactionBytes-kNativeExtentBytes)/kNativeExtentBytes;
enum class NativeFsErrorCode {
  invalid_path,not_found,already_exists,not_directory,is_directory,not_empty,
  invalid_operation,limit,corrupt,storage_failure,replica_repair_pending
};
enum class NativeDirectoryBackfillStep {idle,scanning,published,capacity};
struct NativePackedInodeMigrationStep {
  std::uint64_t scanned_through=0;
  std::uint64_t write_bytes_upper_bound=0;
  std::size_t packed_inodes=0;
  bool complete=false;
};
class NativeFsError final:public std::runtime_error {
 public:
  enum class MissingPath {name,parent};
  NativeFsError(NativeFsErrorCode code,const char* message,std::uint64_t append_shortfall=0,
      std::optional<PagedStoreAppendDemand> demand={})
      :std::runtime_error(message),code_(code),append_shortfall_(append_shortfall),demand_(demand){}
  NativeFsError(MissingPath missing,const char* message)
      :std::runtime_error(message),code_(NativeFsErrorCode::not_found),missing_parent_(missing==MissingPath::parent),
       append_shortfall_(0){}
  NativeFsErrorCode code() const noexcept{return code_;}
  bool missing_parent() const noexcept{return missing_parent_;}
  std::uint64_t append_shortfall_bytes() const noexcept{return append_shortfall_;}
  // The refused plan belongs to its original image, generation and append floor.
  const std::optional<PagedStoreAppendDemand>& append_demand() const noexcept{return demand_;}
 private:
  NativeFsErrorCode code_;
  bool missing_parent_=false;
  std::uint64_t append_shortfall_;
  std::optional<PagedStoreAppendDemand> demand_{};
};
// Borrowed complete LZ4 block for one final native extent. The call must remain
// serialized and both this span and its bytes immutable until return.
struct NativeLz4ExtentCandidate {
  std::uint64_t extent_index=0;
  std::span<const std::byte> payload;
};
// Pure bounded descriptor admission, before backing I/O; throws limit on an
// excessive count, per-payload size or aggregate size. Never reads payload data.
void validate_native_lz4_extent_candidates(std::span<const NativeLz4ExtentCandidate>);

struct NativeFileInfo {
  std::uint64_t inode=0,parent=0,logical_bytes=0,created_sequence=0,modified_sequence=0;
  bool directory=false;
  std::string path;
};

// Canonical persisted Windows basic metadata. Times are explicit nonnegative
// 100-ns UTC values, never Win32 request sentinels or transaction counters.
// Attributes admit READONLY/HIDDEN/SYSTEM/DIRECTORY/ARCHIVE/TEMPORARY/
// NOT_CONTENT_INDEXED only. NORMAL is normalized to zero at the OS boundary.
inline constexpr std::uint32_t kNativeBasicAttributeMask=0x2137;
struct NativeBasicMetadata {
  std::uint64_t creation_time=0,last_access_time=0,last_write_time=0,change_time=0;
  std::uint32_t attributes=0;
  bool operator==(const NativeBasicMetadata&) const = default;
};
// Opaque self-relative Windows descriptor bytes. The CPU core checks bounded
// framing only; Windows admission/access checks remain the adapter's job.
inline constexpr std::size_t kNativeMaxSecurityBytes=16384;
using NativeSecurityDescriptor=std::vector<std::byte>;
bool native_security_descriptor_framed(std::span<const std::byte>) noexcept;
struct NativeSecurityMutation {
  std::uint64_t inode=0;
  std::uint32_t created_ordinal=0; // Exactly one selector, as for basic metadata.
  NativeSecurityDescriptor value;
};
struct NativeBasicMutation {
  std::uint64_t inode=0;
  // Exactly one selector: existing inode, or 1-based creation in THIS batch.
  std::uint32_t created_ordinal=0;
  NativeBasicMetadata value;
};


// Trusted dispatcher Cleanup side effects, not an explicit user SetBasicInfo.
// One UTC value is sampled for requested times; no hidden clock/timer exists
// in the persistence core. Archive is automatic only for regular files.
struct NativeCleanupMetadata {
  std::uint64_t utc_time=0;
  bool set_archive=false,set_access_time=false,set_write_time=false,set_change_time=false;
  bool any() const noexcept {
    return set_archive || set_access_time || set_write_time || set_change_time;
  }
  bool same_requests(const NativeCleanupMetadata& other) const noexcept {
    return set_archive==other.set_archive && set_access_time==other.set_access_time &&
        set_write_time==other.set_write_time && set_change_time==other.set_change_time;
  }
};
bool native_cleanup_metadata_valid(const NativeCleanupMetadata&) noexcept;
// The same bounded trusted effects apply to data mutations. Retain the
// historical Cleanup type/layout/symbols; this alias adds no encoding or ABI.
using NativeAutomaticMetadata=NativeCleanupMetadata;
// Separate trusted event so the historical metadata layout and overloads stay
// intact. Trim releases a tracked native reservation to aligned EOF only.
struct NativeCleanupEvent {
  NativeCleanupMetadata metadata;
  bool trim_allocation=false;
  // Minimum change for an automatic access-only timestamp update, in UTC
  // 100-nanosecond ticks. Zero requests the original exact-time behavior.
  std::uint64_t minimum_access_interval=0;
};

// Trusted overwrite event policy: explicit canonical request attributes and
// one sampled nonnegative UTC value. Allocation/EA/stream policy is separate.
struct NativeOverwriteMetadata {
  std::uint64_t utc_time=0;
  std::uint32_t attributes=0;
  bool replace_attributes=false;
};
bool native_overwrite_metadata_valid(const NativeOverwriteMetadata&) noexcept;

enum class NativeFileOperation {create_file,create_directory,write,truncate,rename,remove};
struct NativeFileMutation {
  NativeFileOperation operation=NativeFileOperation::create_file;
  std::string path,target;
  std::uint64_t offset=0,size=0;
  std::vector<std::byte> data;
  bool replace=false;
};
struct NativeInodeState {
  NativeFileInfo info;
  bool delete_pending=false;
  bool unlinked=false; // No name/parent; payloads remain live until explicit retirement.
};
struct NativeInodeWriteOptions {
  bool append=false;       // Choose the latest EOF inside the single-control-thread call.
  bool constrained=false;  // Never extend logical EOF; a range beyond EOF writes zero bytes.
  // Explicit raw format-3 existing-group overwrite experiment. Default and unsupported paths are unchanged.
  bool experimental_retain_grouped_overwrite=false;
};
// Trusted monotonic workload provenance, not mutable learned policy or credit.
// Disabled legacy images have no historical count. Saturation stops further
// accrual; metadata work, truncate, recovery and image rewrites grant no input.
struct NativeWorkloadInfo {
  bool enabled=false;
  std::uint64_t committed_input_bytes=0;
  bool operator==(const NativeWorkloadInfo&) const = default;
};
struct NativeSharedBaseInfo {bool enabled=false;std::size_t members=0,bases=0;};
struct NativeExtentSelection {std::uint64_t inode=0,extent_index=0;};
struct NativeSharedBaseCopyRange {
  std::uint32_t member_offset=0,base_offset=0,length=0;
};
// A verified window owns only CPU-decoded bytes. It can outlive the source
// writer, but its identity is useful for advice only while that work is active.
enum class NativeSharedBaseSearchPurpose {advice,section_comparison};
class NativeSharedBaseSearchWindow final {
 public:
  NativeSharedBaseSearchWindow() noexcept=default;
  explicit operator bool() const noexcept{return bool(payload_);}
  bool operator==(const NativeSharedBaseSearchWindow&) const noexcept=default;
  bool permits_reference_change() const noexcept {return payload_ && payload_->whole_new_group;}
  std::span<const std::byte> base() const & noexcept {
    return payload_?std::span<const std::byte>(payload_->base):std::span<const std::byte>{};
  }
  std::span<const std::vector<std::byte>> members() const & noexcept {
    return payload_?std::span<const std::vector<std::byte>>(payload_->members):std::span<const std::vector<std::byte>>{};
  }
  std::span<const std::byte> base() const && = delete;
  std::span<const std::vector<std::byte>> members() const && = delete;
 private:
  friend class detail::IndexedSharedBasePreparation;
  struct Payload {
    std::vector<std::byte> base;
    std::vector<std::vector<std::byte>> members;
    bool whole_new_group=false;
  };
  std::shared_ptr<const Payload> payload_;
};
enum class NativePackedGroupCheck : std::uint8_t {pending,verified,invalid};
using NativePackedXorCheck=NativePackedGroupCheck;
enum class NativePackedGroupMethod : std::uint8_t {xor_planes,modular_delta,sparse_xor,collective};
struct NativeSharedBaseSearchReply {
  NativeSharedBaseSearchWindow window;
  // The caller retains these spans for the synchronous preparation step.
  std::span<const std::vector<NativeSharedBaseCopyRange>> copies{};
  std::span<const std::vector<std::byte>> packed_bodies{};
  // Optional CPU verdicts, indexed by the exact staged member.
  std::span<NativePackedGroupCheck> packed_checks{};
  NativePackedGroupMethod body_method=NativePackedGroupMethod::xor_planes;
  // Zero retains the nominated base. Other values are one-based staged members.
  std::uint32_t reference_member=0;
};
struct NativeContentToken {
  NativeExtentSelection extent;
  // An unlinked or pending inode advances the indexed cursor with object zero.
  std::uint64_t object=0,revision=0,content_revision=0;
  bool grouped=false,exact_base=false; // A sampled extent can nominate its verified shared base.
  bool packed_slice=false;
  std::uint32_t standalone_bytes=0;
  std::uint32_t stored_payload_bytes=0; // Checked active record size for candidate pricing.
};
namespace detail {
enum class IndexedContentLookup {first,after,exact,published_reference};
struct IndexedContentSample {
  NativeContentToken token;
  // An absent payload was skipped. An empty payload was checked but offers no sample.
  std::optional<std::vector<std::byte>> payload;
};
}
struct NativeIndexedAppend {
  StoreIdentity image{};
  std::uint64_t protected_bytes=0;
  PagedStoreAppendComponents components{};
  std::uint64_t name_index_record_bytes=0; // Subset of record_bytes for native name-index frames and copies.
  std::uint32_t retired_group_members=0; // Shared-base member references removed by the mutation.
  std::uint32_t retired_group_bases=0;   // Shared-base objects whose last references were removed.
};
struct NativeFsCommit {
  StoreCommitInfo storage;
  std::uint64_t sequence=0; // Namespace transaction sequence, distinct from root repair generation.
  std::vector<std::uint64_t> created_inodes;
  // Growth from the pre-commit append floor through the published end,
  // including padding, metadata and replicas of a native indexed mutation.
  std::optional<NativeIndexedAppend> indexed_append{};
};
struct NativeSharedBaseCommit {
  NativeFsCommit transaction;
  bool applied=false;
  std::uint64_t before_compacted_lower_bound=0,after_compacted_upper_bound=0;
  std::size_t members=0;
  NativeExtentSelection reference{}; // Linked extent that bears the published shared-base reference.
  bool section_reference=false;
  bool packed_reference=false;
  std::size_t prefixed_zstd_members=0,advised_members=0;
  std::vector<std::uint64_t> skipped_objects; // Sorted, unmodified automatic candidates.
};
enum class NativeSharedBasePhase {reading_base,encoding_members,ready,declined,completed,cancelled,failed};
struct NativeSharedBaseProgress {
  NativeSharedBasePhase phase=NativeSharedBasePhase::failed;
  std::size_t completed_members=0,total_members=0;
  std::uint64_t owned_payload_bytes=0;
  std::size_t selected_advice_members=0;
  bool reference_changed=false,section_comparison=false,packed_pair_comparison=false;
};

struct NativeInodeWriteCommit {
  NativeFsCommit transaction;
  std::uint64_t inode=0,offset=0; // Actual selected offset, including append EOF.
  std::uint32_t bytes=0;         // Durable transferred count; no result on failure.
};

// String-free facts copied from the validated private staged inode before
// publication, exposed only after durable success or a verified no-op.
// These are not allocation reservations or physical compressed-byte counts.
struct NativeInodeCommitInfo {
  std::uint64_t inode=0,logical_bytes=0,modified_sequence=0;
  std::optional<NativeBasicMetadata> basic;
  bool directory=false,delete_pending=false,unlinked=false;
};
// One newly created inode, with all facts captured before durable publication.
struct NativeInodeCreateCommit {
  NativeFsCommit transaction;
  NativeInodeCommitInfo info;
};
struct NativeInodeMutationCommit {
  NativeFsCommit transaction;
  NativeInodeCommitInfo info;
  std::uint64_t offset=0;
  std::uint32_t bytes=0; // Durable write count; truncate returns zero.
};

// Native live-object capacity reservation, NOT host clusters or compressed
// physical bytes. Absence retains the historical sparse/unreserved contract.
inline constexpr std::uint64_t kNativeAllocationUnit=4096;
inline constexpr std::uint64_t kNativeAllocationCapacity=kNativeMaxExtents*std::uint64_t(kNativeExtentBytes);
struct NativeInodeAllocationInfo {
  NativeInodeCommitInfo info;
  std::optional<std::uint64_t> reserved_bytes;
};
/// Outstanding indexed inode retirement at one immutable checkpoint.
struct NativeRetirementBacklog {
  std::uint64_t queued_inodes=0,inspected_inodes=0;
  /// Required reaper commits when every queued inode was inspected. Otherwise a lower bound.
  std::uint64_t minimum_batches=0;
  bool operator==(const NativeRetirementBacklog&) const = default;
};
namespace detail {
// Startup can validate platform metadata from each checked, reachable inode.
// The decoded fields are borrowed only for the duration of the call.
using IndexedReopenAdmission=std::function<void(const NativeInodeAllocationInfo&,
    const std::optional<NativeSecurityDescriptor>&)>;
}
struct NativePathLookup {
  NativeInodeAllocationInfo state;
  std::optional<NativeSecurityDescriptor> security;
};
struct NativeInodeAllocationCommit {
  NativeFsCommit transaction;
  NativeInodeAllocationInfo state;
};
struct NativeInodeStorageMutationCommit {
  NativeFsCommit transaction;
  NativeInodeAllocationInfo state;
  std::uint64_t offset=0;
  std::uint32_t bytes=0;
};
struct NativeAllocationUsage {
  std::size_t charged_extents=0,live_extents=0;
};

class NativeDirectoryCursor final {
 public:
  NativeDirectoryCursor() noexcept=default;
 private:
  friend class NativeFilesystemSnapshot;
  std::weak_ptr<const void> owner_;
  std::uint64_t directory_=0;
  std::string after_;
  bool initialized_=false;
};
struct NativeDirectoryPage {
  std::vector<NativeFileInfo> entries;
  std::optional<NativeDirectoryCursor> next;
};
struct NativeInodeReadRange {
  std::uint64_t inode,offset;
  std::uint32_t bytes;
};
// Explicit read policy; the original single-argument API remains unchanged.
enum class NativeBatchReadPolicy {ordered,packed_query_cache_r0};
struct NativeDirectoryRecord {
  std::string name;
  NativeInodeAllocationInfo state;
};
struct NativeDirectoryRecordPage {
  std::vector<NativeDirectoryRecord> entries;
  bool more=false;
};
class NativeFilesystemSnapshot final {
 public:
  /// Open and verify the complete bounded native namespace and its references.
  /// @param[in] objects Checked flat object snapshot whose ownership is transferred.
  /// @return Immutable native snapshot retaining the backing.
  static NativeFilesystemSnapshot open(ObjectStoreSnapshot objects);
  /// Open a paged native image. Bounded layouts verify the full namespace;
  /// indexed layouts check the roots and root inode, then verify records on access.
  /// @param[in] objects Paged object snapshot whose ownership is transferred.
  /// @return Immutable native snapshot. Use verify_all for a complete indexed audit.
  static NativeFilesystemSnapshot open(PagedObjectStoreSnapshot objects);
  /// Open and bind an image through its declared storage format.
  /// @param[in] image Readable backing to retain in the snapshot.
  /// @param[in] storage Expected image kind and its applicable physical byte limit.
  /// @return Snapshot bound to the declared format.
  /// @throws NativeFsError If the descriptor is invalid or the native capability differs.
  static NativeFilesystemSnapshot open_image(std::shared_ptr<StoreByteIo> image,NativeImageStorage storage);
  /// Build a sealed read-only image from a closed mirrored indexed snapshot.
  /// @param[in,out] empty_workspace New backing for the intermediate single-stream image.
  /// @param[in,out] empty_output Distinct new backing for the sealed image.
  /// @param[in] new_identity Nonzero identity distinct from the source image.
  /// @param[in] maximum_physical_bytes Physical byte limit for the sealed output.
  /// @param[in] compression CPU encoding policy for the intermediate image.
  /// @return Independently verified sealed snapshot retaining the output backing.
  NativeFilesystemSnapshot create_sealed_indexed_copy(std::shared_ptr<StoreByteIo> empty_workspace,
      std::shared_ptr<StoreByteIo> empty_output,StoreIdentity new_identity,
      std::uint64_t maximum_physical_bytes,StoreCompressionOptions compression={}) const;
  /// Export a legacy snapshot with resolved lifetimes to a new indexed image.
  /// @param[in,out] empty_target New backing for the mirrored indexed copy.
  /// @param[in] new_identity Nonzero identity distinct from the source image.
  /// @param[in] limits Admitted physical byte limit for the copy.
  /// @param[in] compression CPU encoding policy for the target.
  /// @return Independently verified indexed snapshot. Existing volume selectors keep their source.
  NativeFilesystemSnapshot create_indexed_copy(std::shared_ptr<StoreByteIo> empty_target,
      StoreIdentity new_identity,PagedStoreLimits limits,StoreCompressionOptions compression={}) const;
  /// Transfer a snapshot and its cursor ownership.
  /// @param[in,out] other Source snapshot.
  NativeFilesystemSnapshot(NativeFilesystemSnapshot&& other) noexcept;
  /// Replace the current snapshot with an existing snapshot.
  /// @param[in,out] other Source whose snapshot and cursor ownership are transferred.
  /// @return This snapshot after the transfer.
  NativeFilesystemSnapshot& operator=(NativeFilesystemSnapshot&& other) noexcept;
  NativeFilesystemSnapshot(const NativeFilesystemSnapshot&)=delete;
  NativeFilesystemSnapshot& operator=(const NativeFilesystemSnapshot&)=delete;
  /// Release the retained snapshot and backing reference.
  ~NativeFilesystemSnapshot();
  /// @return Volume image identity, or a zero identity for a moved-from snapshot.
  StoreIdentity identity() const noexcept;
  /// @return Image kind and applicable physical byte limit, or the default descriptor after a move.
  NativeImageStorage image_storage() const noexcept;
  /// @return Selected storage checkpoint, including observed degradation, or default information after a move.
  StoreCommitInfo storage_info() const noexcept;
  /// @return Native namespace transaction sequence, or zero for a moved-from snapshot.
  std::uint64_t sequence() const noexcept;
  /// @return Cached workload accounting, disabled for unsupported layouts or after a move.
  NativeWorkloadInfo workload_info() const noexcept;
  /// @return Shared-base capability and reference counts at this checkpoint.
  NativeSharedBaseInfo shared_base_info() const noexcept;
  /// Resolve a file or directory using the selected image's naming rules.
  /// @param[in] path Root-relative path. The empty path selects the root directory.
  /// @return Metadata for the resolved entry.
  NativeFileInfo stat(std::string_view path) const;
  /// Look up a stable inode in this snapshot without resolving a pathname.
  /// @param[in] inode Inode ID from this image.
  /// @return Metadata for the exact inode.
  /// @throws NativeFsError With not_found if the inode is missing or retired.
  NativeFileInfo stat_inode(std::uint64_t inode) const;
  /// Look up an inode's metadata and persisted lifecycle state.
  /// @param[in] inode Inode ID from this image.
  /// @return File metadata with delete-pending and unlinked flags.
  NativeInodeState inode_state(std::uint64_t inode) const;
  /// Read the stored basic metadata tuple.
  /// @param[in] inode Inode ID from this image.
  /// @return Stored metadata, or an empty result for a legacy or unstamped inode.
  std::optional<NativeBasicMetadata> basic_metadata(std::uint64_t inode) const;
  std::optional<NativeSecurityDescriptor> security_descriptor(std::uint64_t inode) const;
  /// Read an inode's file state and optional logical allocation reservation.
  /// @param[in] inode Inode ID from this image.
  /// @return Inode metadata and allocation accounting.
  NativeInodeAllocationInfo allocation_info(std::uint64_t inode) const;
  /// @return Charged and live extent counts for the selected namespace.
  NativeAllocationUsage allocation_usage() const;
  /// @return Whether persisted delete-pending or detached inodes need session recovery.
  bool needs_session_recovery() const noexcept;
  /// Price the remaining reaper batches using checked metadata from this snapshot.
  /// @param[in] maximum_inodes Number of queued inodes to inspect in reaper order. Zero uses the cached count.
  /// @return Backlog for an indexed snapshot, or an empty result for other layouts or after a move.
  /// The backlog remains bound to this immutable checkpoint.
  /// @throws NativeFsError If a retiring inode, marker or extent count cannot be verified.
  std::optional<NativeRetirementBacklog> retirement_backlog(std::size_t maximum_inodes) const;
  /// Enumerate a directory's direct children.
  /// @param[in] directory Root-relative path, empty for root.
  /// @return Owned list of entries in canonical name order.
  std::vector<NativeFileInfo> list(std::string_view directory="") const;
  /// Enumerate direct children by stable directory inode.
  /// @param[in] directory Directory inode from this image.
  /// @return Owned list of entries in canonical name order.
  std::vector<NativeFileInfo> list_inode(std::uint64_t directory) const;
  /// Read a page of direct children in canonical name order from this immutable snapshot.
  /// Moving the snapshot preserves cursor ownership. A reopen creates a new ownership scope.
  /// @param[in] directory Directory inode from this image.
  /// @param[in] after Cursor returned for this snapshot and directory, or default to start at the first entry.
  /// @param[in] maximum Maximum entries to return, from 1 through 1,024.
  /// @return Owned entries and an optional cursor for the following page.
  /// @throws NativeFsError With invalid_operation for a mismatched cursor, or limit for an invalid page size.
  NativeDirectoryPage list_inode_page(std::uint64_t directory,
      const NativeDirectoryCursor& after={},std::size_t maximum=128) const;
  /// Read a verified byte range from a file selected by path.
  /// @param[in] path Root-relative file path under the image's naming rules.
  /// @param[in] offset Starting logical byte offset.
  /// @param[in] bytes Requested byte count, at most kNativeMaxReadBytes.
  /// @return Owned bytes, shortened at EOF, with zeros for holes.
  std::vector<std::byte> read(std::string_view path,std::uint64_t offset,std::uint32_t bytes) const;
  /// Read a verified byte range from a file selected by inode.
  /// @param[in] inode File inode from this image.
  /// @param[in] offset Starting logical byte offset.
  /// @param[in] bytes Requested byte count, at most kNativeMaxReadBytes.
  /// @return Owned bytes, shortened at EOF, with zeros for holes.
  std::vector<std::byte> read_inode(std::uint64_t inode,
      std::uint64_t offset,std::uint32_t bytes) const;
  /// Read a batch with the same EOF, hole and integrity rules as read_inode.
  /// Within an indexed batch, repeated references can reuse a verified shared base.
  /// @param[in] ranges Up to 1,024 requests totaling at most kNativeMaxReadBytes requested bytes.
  /// @return Owned buffers in request order, after every range succeeds.
  /// @throws NativeFsError With limit if the batch exceeds either request budget.
  std::vector<std::vector<std::byte>> read_inode_ranges(std::span<const NativeInodeReadRange> ranges) const;
  /// Explicitly opt into bounded, query-local packed metadata reuse.
  /// Known unavailable cache admission uses the ordinary ordered path.
  /// A changed or unknown admitted provider revision fails without returning a partial batch.
  std::vector<std::vector<std::byte>> read_inode_ranges(std::span<const NativeInodeReadRange> ranges,
      NativeBatchReadPolicy policy) const;
  /// Audit the complete selected native inventory, including sealed backing when present.
  void verify_all() const;
 private:
  friend class NativeFilesystemWriter;
  friend class NativeVolumeHeadView;
  friend class NativeVolumeHeadWriter;
  friend class NativeVolumeFile;
  friend class NativeFileSession;
  friend class NativeHybridBacking;
  friend class detail::PagedPhysicalInspection;
  detail::FoldedCheckpoint build_folded_workspace(std::shared_ptr<StoreByteIo>,StoreIdentity,
      StoreCompressionOptions) const;
  void verify_all(const detail::IndexedReopenAdmission&) const;
  void recheck_verified_indexed_mirrors(const NativeFilesystemSnapshot& audited) const;
  std::shared_ptr<StoreByteIo> backing_for_volume_head() const;
  void verify_compacted_equivalent_for_volume_head(const NativeFilesystemSnapshot&) const;
  // Compare indexed snapshots backed by complete native inventory audits.
  void compare_audited_indexed_compaction(const NativeFilesystemSnapshot&,bool closed_indexed) const;
  void verify_reopened_compaction_checkpoint(const NativeFilesystemSnapshot& audited) const;
  bool has_degraded_indexed_payloads() const noexcept;
  bool matches_indexed_checkpoint(const NativeFilesystemSnapshot&) const noexcept;
  std::optional<detail::PagedObjectDifference> compare_indexed_ownership(const NativeFilesystemSnapshot&,
      std::size_t,std::uint64_t,std::uint64_t) const;
  std::optional<NativeContentToken> indexed_extent_token(NativeExtentSelection) const;
  struct Impl;
  static NativeFilesystemSnapshot open_storage(detail::NativeObjectSnapshot);
  explicit NativeFilesystemSnapshot(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};

class NativeFilesystemWriter final {
 public:
  class SharedBaseWork;
  /// Publish an empty bounded namespace over a flat object store.
  /// @param[in] objects New empty generation-zero writer whose lease is transferred.
  /// @return Native writer with the initial root directory published.
  static NativeFilesystemWriter initialize(ObjectStoreWriter objects);
  /// Publish an empty bounded namespace over a paged object store.
  /// @param[in] objects New empty generation-two writer whose lease is transferred.
  /// @return Native writer with the initial root directory published.
  static NativeFilesystemWriter initialize(PagedObjectStoreWriter objects);
  /// Publish a bounded namespace with a fixed namespace root and individual inode records.
  /// The format includes workload accounting and support for exact shared extent references.
  /// @param[in] objects New empty paged writer whose lease is transferred.
  /// @return Native writer with the initial root and inode record published atomically.
  static NativeFilesystemWriter initialize_inode_records(PagedObjectStoreWriter objects);
  /// Publish a bounded inode-record namespace with a separate canonical directory name index.
  /// @param[in] objects New empty paged writer whose lease is transferred.
  /// @return Native writer for the directory-indexed bounded layout.
  static NativeFilesystemWriter initialize_indexed_names(PagedObjectStoreWriter objects);
  /// Publish a mirrored indexed namespace with on-demand metadata and path transactions.
  /// NativeFileSession owns file contexts and selector handoff.
  /// @param[in] objects New empty mirrored paged writer whose lease is transferred.
  /// @param[in] data_layout Initial small-file storage policy.
  /// @return Native writer for the indexed layout.
  static NativeFilesystemWriter initialize_indexed(PagedObjectStoreWriter objects,
      NativeIndexedDataLayout data_layout=NativeIndexedDataLayout::extents);
  /// @return The writer's underlying native image kind.
  /// @throws NativeFsError If the writer is unavailable.
  NativeImageKind image_kind() const;
  // Capability-3 namespace on a NEW empty mirrored paged store. Ordinary
  // writes stay independent; explicit shared-base work is separately selected.
  static NativeFilesystemWriter initialize_shared_bases(PagedObjectStoreWriter objects);
  // Explicit CPU primitive, not an idle scheduler/GPU route. Atomically install
  // position-aligned shared-base patches only when conservative COMPLETE
  // compacted-image bounds prove a reduction. Existing frontend limits remain.
  NativeSharedBaseCommit compress_shared_base(NativeExtentSelection base,
      std::span<const NativeExtentSelection> members);
  // Cooperative CPU preparation for both shared-base namespace layouts.
  // Prepare performs no backing I/O. Advance checks one extent and its
  // decode dependency at a time. Selected mutations invalidate the work.
  // Finish reconciles the live mappings and uses the synchronous transaction.
  SharedBaseWork prepare_shared_base(NativeExtentSelection base,
      std::span<const NativeExtentSelection> members);
  // Stage at most one member from the private indexed snapshot. The grant
  // counts non-base members. False leaves the ordinary CPU step available.
  bool stage_shared_base_search(SharedBaseWork&,std::size_t maximum_members);
  bool stage_shared_base_search(SharedBaseWork&,std::size_t maximum_members,NativeSharedBaseSearchPurpose);
  // Advisory copies describe the next indexed member. Invalid or larger hints
  // leave the independent CPU encoder eligible for that member.
  bool advance_shared_base(SharedBaseWork&,std::span<const NativeSharedBaseCopyRange> advice={},
      const NativeSharedBaseSearchReply* reply=nullptr);
  NativeSharedBaseCommit finish_shared_base(SharedBaseWork&);
  // Explicit sticky namespace capability; legacy initialization is unchanged.
  // Start at zero without crediting old files. Commit through the same
  // replicated metadata transaction. Repeated enable never resets the count.
  NativeFsCommit enable_workload_accounting();
  // Explicit bounded CPU maintenance, never invoked automatically by I/O.
  // Share exactly equal verified 64-KiB extents across files/offsets in one
  // replicated transaction. Format 7 is emitted only if new sharing occurs;
  // legacy formats remain readable and unchanged. Subsequent data mutations
  // detach privately. Old records remain until a new-image compaction, so a
  // live-payload saving is not an immediate total-image saving. No GPU work.
  NativeFsCommit coalesce_equal_extents();
  // Cached diagnostic only; disabled after move/fencing. No I/O/allocation.
  NativeWorkloadInfo workload_info() const noexcept;
  /// Resume a bounded flat namespace after storage recovery.
  /// @param[in] objects Recovered writer holding the qualified backend lease and recovery fence.
  /// @return Native writer admitted for ordinary mutations.
  /// @throws NativeFsError If the namespace is unverified or persisted file contexts need recovery.
  static NativeFilesystemWriter resume(ObjectStoreWriter objects);
  /// Resume a paged native namespace after storage recovery.
  /// @param[in] objects Recovered writer holding the qualified backend lease and recovery fence.
  /// @return Native writer admitted for ordinary mutations.
  /// @throws NativeFsError If the namespace is unverified or persisted file contexts need recovery.
  static NativeFilesystemWriter resume(PagedObjectStoreWriter objects);
  /// Resume a flat namespace after independently confirming retirement of all old file contexts.
  /// @param[in] objects Recovered, exclusively owned writer whose lease is transferred.
  /// @return Native writer after verified transactions complete persisted deletions and inode retirement.
  static NativeFilesystemWriter resume_closed_session(ObjectStoreWriter objects);
  /// Resume a paged namespace after independently confirming retirement of all old file contexts.
  /// @param[in] objects Recovered, exclusively owned writer whose lease is transferred.
  /// @return Native writer after verified transactions complete persisted deletions and inode retirement.
  static NativeFilesystemWriter resume_closed_session(PagedObjectStoreWriter objects);
  /// Copy the latest source into a new image and preserve live payload encodings.
  /// @param[in] source Verified snapshot of a quiescent source with resolved file lifetimes.
  /// @param[in,out] empty_target Empty qualified backing, disjoint from the source.
  /// @param[in] new_identity Fresh nonzero image identity.
  /// @param[in] compression Codec policy for the new root and future writes to the target.
  /// @return Owning writer of the verified copy. The source and its snapshots remain available.
  /// @throws NativeFsError If admission, copy verification or target publication fails.
  static NativeFilesystemWriter compact(const NativeFilesystemSnapshot& source,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      StoreCompressionOptions compression={});
  /// Copy the latest source with explicit flat checkpoint options.
  /// @param[in] source Verified snapshot of a quiescent source with resolved file lifetimes.
  /// @param[in,out] empty_target Empty qualified backing, disjoint from the source.
  /// @param[in] new_identity Fresh nonzero image identity.
  /// @param[in] compression Codec policy for the new root and future writes to the target.
  /// @param[in] checkpoints Publication options. Compact metadata applies to flat sources.
  /// @return Owning writer of the verified copy. Paged targets retain their source capacity limit.
  /// @throws NativeFsError If admission, copy verification or target publication fails.
  static NativeFilesystemWriter compact(const NativeFilesystemSnapshot& source,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      StoreCompressionOptions compression,StoreCheckpointOptions checkpoints);
  /// Copy the latest source while decoding and re-encoding live payload records on the CPU.
  /// @param[in] source Verified snapshot of a quiescent source with resolved file lifetimes.
  /// @param[in,out] empty_target Empty qualified backing, disjoint from the source.
  /// @param[in] new_identity Fresh nonzero image identity.
  /// @param[in] compression Codec policy for the copy and future writes.
  /// @param[in] checkpoints Publication options. Compact metadata applies to flat sources.
  /// @return Owning writer of the verified copy with preserved logical bytes and namespace sequence.
  /// @throws NativeFsError If admission, copy verification or target publication fails.
  static NativeFilesystemWriter recompress(const NativeFilesystemSnapshot& source,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      StoreCompressionOptions compression={},StoreCheckpointOptions checkpoints={});
  /// Reserve an empty target for a staged native rebuild from this paged writer.
  /// @param[in,out] target Empty qualified backing leased by the candidate.
  /// @param[in] new_identity Fresh nonzero image identity.
  /// @param[in] compression Codec policy for re-encoded records and future writes.
  /// @param[in] reencode Decode and re-encode live records when true. Inode packing preserves payload encodings.
  /// @param[in] mode Exact checkpoint or an eligible indexed evolution mode.
  /// @return Candidate bound to this writer. Exact mode becomes stale after a source commit.
  /// @throws NativeFsError For unsupported layouts or modes, unresolved file lifetimes, or failed admission.
  PagedObjectStoreWriter::Rewrite prepare_paged_recompression(std::shared_ptr<StoreByteIo> target,
      StoreIdentity new_identity,StoreCompressionOptions compression={},bool reencode=true,
      PagedRewriteMode mode=PagedRewriteMode::exact_checkpoint) const;
  /// Advance one bounded step through copy, verification or target publication.
  /// @param[in,out] candidate Prepared rebuild bound to this writer.
  /// @return Whether the target is verified against the current source checkpoint.
  /// @throws NativeFsError On stale source or failed work. A failed advance can discard the candidate.
  bool advance_paged_recompression(PagedObjectStoreWriter::Rewrite& candidate) const;
  /// @param[in] candidate Prepared rebuild whose source binding and ready phase are checked.
  /// @return Whether the target is ready for adoption against the current checkpoint.
  bool paged_recompression_ready(const PagedObjectStoreWriter::Rewrite& candidate) const noexcept;
  /// Adopt an independently verified target as a new writer. The caller owns volume selection.
  /// @param[in,out] candidate Ready rebuild consumed by successful adoption.
  /// @return Owning writer of the new image.
  /// @throws NativeFsError If the candidate is invalid or its verified source is stale.
  NativeFilesystemWriter finish_paged_recompression(PagedObjectStoreWriter::Rewrite& candidate) const;
  NativeFilesystemWriter(NativeFilesystemWriter&&) noexcept;
  NativeFilesystemWriter& operator=(NativeFilesystemWriter&&) noexcept;
  NativeFilesystemWriter(const NativeFilesystemWriter&)=delete;
  NativeFilesystemWriter& operator=(const NativeFilesystemWriter&)=delete;
  ~NativeFilesystemWriter();
  /// Commit ordered namespace mutations and changed extents in one publication.
  /// Legacy layouts allow 16 operations and 1 MiB per write. Indexed layouts
  /// allow kStoreMaxObjects operations. Both cap batch data at kStoreMaxTransactionBytes.
  /// Zero extents can be omitted. Identical nonempty writes reuse unchanged
  /// extent records while still publishing metadata. Earlier snapshots retain their records.
  /// @param[in] mutations Nonempty ordered batch subject to dirty extent and backing limits.
  /// @return The committed file transaction and selected storage checkpoint.
  /// @throws NativeFsError If admission, staging, or publication fails.
  NativeFsCommit apply(std::span<const NativeFileMutation> mutations);
  // File operations and metadata replacements share the layout's batch limit.
  // File operations run first; metadata selectors address stable IDs or this
  // batch's creations. One atomic publication, no unbounded clock/query.
  // Generic file operations preserve basic fields; the Windows adapter must
  // supply correctly authorized/stamped values in this SAME transaction.
  NativeFsCommit apply_with_basic(std::span<const NativeFileMutation>,
      std::span<const NativeBasicMutation>);
  // File, basic metadata and descriptor operations share the batch limit.
  // A descriptor operation supplies the full replacement.
  NativeFsCommit apply_with_metadata(std::span<const NativeFileMutation>,
      std::span<const NativeBasicMutation>,std::span<const NativeSecurityMutation>);
  // Trusted Windows-engine creation: NEW name, canonical basic tuple and full
  // framed descriptor in ONE publication. Optional delete intent is persisted
  // in that same Stage, never by a second transaction. No ACL decision is made.
  NativeInodeCreateCommit create_inode_result(std::string_view path,bool directory,
      const NativeBasicMetadata&,std::span<const std::byte> security,
      bool delete_pending=false);
  // Optional aligned regular-file reservation in the SAME creation commit.
  // Directories require absence. No host preallocation is implied.
  NativeInodeAllocationCommit create_inode_storage_result(std::string_view path,bool directory,
      const NativeBasicMetadata&,std::span<const std::byte> security,
      std::optional<std::uint64_t> reservation={},bool delete_pending=false);
  NativeFsCommit set_security_descriptor(std::uint64_t inode,std::span<const std::byte>);
  std::optional<NativeSecurityDescriptor> inspect_security_descriptor(std::uint64_t inode) const;
  NativeFsCommit set_basic_metadata(std::uint64_t inode,const NativeBasicMetadata&);
  std::optional<NativeBasicMetadata> inspect_basic_metadata(std::uint64_t inode) const;
  /// Publish a write against the selected live or detached inode on the writer's control thread.
  /// A detached inode stays addressable until retirement. Use NativeFileSession for owned file contexts.
  /// @param[in] inode Stable inode ID in this volume, resolved against the last acknowledged namespace.
  /// @param[in] offset Requested logical byte offset. Append uses the current EOF.
  /// @param[in] bytes Input limited to 1 MiB for legacy layouts or kStoreMaxTransactionBytes for indexed layouts.
  /// @param[in] options Append and constrained-write policy. A constrained write may accept fewer bytes.
  /// @return Actual offset, accepted byte count and transaction result. A zero-byte result preserves the checkpoint.
  NativeInodeWriteCommit write_inode(std::uint64_t inode,std::uint64_t offset,
      std::span<const std::byte> bytes,NativeInodeWriteOptions options={});
  /// Set EOF on a file inode, releasing truncated extent references or extending with zeros.
  /// @param[in] inode Stable file inode ID in this volume.
  /// @param[in] bytes New logical file length in bytes.
  /// @return The native transaction result for the resulting file length.
  NativeFsCommit truncate_inode(std::uint64_t inode,std::uint64_t bytes);
  // Trusted requested effects, not explicit user SetBasicInfo. One data/basic
  // transaction; preserve original creation/untouched values and require a
  // present tuple for meaningful effects. Invalid clocks reject before I/O.
  // Zero accepted write bytes never apply effects. Truncate may explicitly
  // request effects even at unchanged EOF. No clock or policy is invented.
  NativeInodeWriteCommit write_inode_with_metadata(std::uint64_t inode,std::uint64_t offset,
      std::span<const std::byte>,NativeInodeWriteOptions,const NativeAutomaticMetadata&);
  NativeFsCommit truncate_inode_with_metadata(std::uint64_t inode,std::uint64_t bytes,
      const NativeAutomaticMetadata&);
  // Commit-bound output for the future Windows callback. No post-publication
  // allocation, snapshot, pathname lookup or backing query forms these facts.
  NativeInodeMutationCommit write_inode_result(std::uint64_t inode,std::uint64_t offset,
      std::span<const std::byte>,NativeInodeWriteOptions options={},
      const NativeAutomaticMetadata& effect={});
  NativeInodeMutationCommit truncate_inode_result(std::uint64_t inode,std::uint64_t bytes,
      const NativeAutomaticMetadata& effect={});
  NativeInodeStorageMutationCommit write_inode_storage_result(std::uint64_t inode,std::uint64_t offset,
      std::span<const std::byte>,NativeInodeWriteOptions options={},
      const NativeAutomaticMetadata& effect={});
  // Same committed count/metadata contract as the ordinary inode write. Hints
  // apply only to this inode's changed extents, never namespace or other files.
  // Invalid, stale, duplicate and non-saving payloads keep CPU encoding.
  NativeInodeStorageMutationCommit write_inode_storage_with_lz4(std::uint64_t inode,
      std::uint64_t offset,std::span<const std::byte>,
      std::span<const NativeLz4ExtentCandidate>,NativeInodeWriteOptions options={},
      const NativeAutomaticMetadata& effect={});
  NativeInodeStorageMutationCommit truncate_inode_storage_result(std::uint64_t inode,std::uint64_t bytes,
      const NativeAutomaticMetadata& effect={});
  NativeInodeAllocationCommit overwrite_inode_storage_result(std::uint64_t inode,
      const NativeOverwriteMetadata&,std::optional<std::uint64_t> reservation={});
  // Existing regular inode: truncate to zero + merge/replace request attrs,
  // archive and access/write/change time in ONE publication. Preserve original
  // creation time, descriptor, inode and name. Requires a present basic tuple;
  // no allocation reservation or complete Windows FileInfo is implied.
  NativeInodeMutationCommit overwrite_inode_result(std::uint64_t inode,
      const NativeOverwriteMetadata&);
  // Persistent deletion primitives for the future owning Windows engine.
  // Eligibility/cancel changes intent only; it never unlinks. Unlink requires
  // pending intent, removes the name, and retains every payload. Retirement
  // requires detached state AND the caller's proof of no remaining file context.
  // No public ordinary-file reopen, open-context proof, or mount is added.
  NativeFsCommit set_delete_pending(std::uint64_t inode,bool pending);
  NativeFsCommit unlink_inode(std::uint64_t inode);
  // Trusted Cleanup event: optional unlink and requested automatic metadata
  // share ONE replicated transaction. Creation/untouched fields stay exact.
  // Any effective metadata change requires an already present basic tuple.
  NativeFsCommit cleanup_inode(std::uint64_t inode,bool delete_file,
      const NativeCleanupMetadata&);
  // Trusted initial FILE_DELETE_ON_CLOSE becomes effective only at Cleanup.
  // Arm pending + requested metadata + optional unlink in one Stage. Nonempty
  // directories are retained without creating an unsafe durable delete intent.
  // Captured facts let the owner update runtime latches without post-commit I/O.
  NativeInodeMutationCommit cleanup_initial_delete_result(std::uint64_t inode,bool delete_file,
      const NativeCleanupMetadata&);
  // Trusted metadata + optional tracked-reservation trim + optional unlink in
  // ONE Stage. initial_delete selects the existing directory-preserving policy.
  // Trim rejects untracked regular files; directories need no reservation.
  NativeInodeAllocationCommit cleanup_inode_storage_result(std::uint64_t inode,bool delete_file,
      bool initial_delete,const NativeCleanupEvent&);
  // Explicit aligned native reservation. Shrinking below EOF truncates/zeros
  // tails in the SAME transaction. Growth preserves EOF/data. Tracked writes
  // and EOF growth extend reservations; ordinary EOF shrink retains them.
  // Every live inode (including detached) shares the unchanged extent budget.
  // This does NOT preallocate host file/disk space or guarantee future history.
  NativeInodeAllocationCommit reserve_inode_result(std::uint64_t inode,
      std::uint64_t aligned_bytes,const NativeAutomaticMetadata& effect={});
  NativeInodeAllocationInfo inspect_allocation(std::uint64_t inode) const;
  NativeAllocationUsage inspect_allocation_usage() const;
  NativeFsCommit retire_inode(std::uint64_t inode);
  // Advance one indexed reclamation transaction for an already retired inode.
  // Returns false when there is no queued work. Old snapshots remain readable.
  bool retirement_pending() const noexcept; // Cached, with no backing I/O.
  bool reclaim_retired_inode();
  bool directory_backfill_pending() const noexcept; // Cached, with no backing I/O.
  NativeDirectoryBackfillStep advance_directory_backfill();
  void cancel_directory_backfill() noexcept;
  // Revisit one inode-page range on the live checkpoint. Start after zero,
  // then pass scanned_through; a capacity refusal leaves the cursor unchanged.
  // Only mirrored inline-capable images are eligible. The grant includes
  // appended bytes and both root writes. This never changes the namespace sequence.
  NativePackedInodeMigrationStep advance_packed_inode_migration(
      std::uint64_t after,std::uint64_t maximum_write_bytes);
  // Single-control-thread committed view for the owning Windows engine.
  // Verify namespace against the last acknowledged model; reads privately
  // verify every touched record. These do not expose an unchecked snapshot.
  NativeInodeState inspect_path(std::string_view path) const;
  NativeInodeState inspect_inode(std::uint64_t inode) const;
  std::vector<NativeFileInfo> inspect_directory(std::uint64_t inode) const;
  std::vector<std::byte> read_inode(std::uint64_t inode,
      std::uint64_t offset,std::uint32_t bytes,detail::NativeLz4ReadRoute* route=nullptr,
      detail::NativeGroupReadRoute* groups=nullptr) const;
  bool capture_native_lz4(std::uint64_t inode,std::uint64_t offset,std::size_t maximum_encoded,
      detail::NativeLz4CapturedFrame&) const;
  // Real shared-image barrier; pre/post namespace verification, no publication.
  NativeFsCommit flush();
  NativeFilesystemSnapshot snapshot() const;
  bool poisoned() const noexcept;
 private:
  friend class NativeFileSession;
  friend class NativeGroupMaintenance;
  friend class NativeHybridBacking;
  friend class NativeVolumeHeadWriter;
  friend class detail::NativeVolumeFileReclaimer;
  friend class detail::PagedPhysicalInspection;
  bool matches_current_indexed_checkpoint(const NativeFilesystemSnapshot&) const;
  bool supports_leased_lz4_capture() const noexcept;
  std::unique_ptr<detail::NativeLz4CaptureLease> lease_native_lz4_capture(
      std::uint64_t inode,std::uint64_t offset,std::size_t maximum_encoded) const;
  std::unique_ptr<detail::NativeGroupCaptureLease> lease_native_group_capture(
      std::uint64_t inode,std::uint64_t offset) const;
  std::unique_ptr<detail::NativeWriteCaptureLease> lease_committed_write_capture() const;
  NativeInodeAllocationInfo inspect_allocation(std::uint64_t inode,bool verify_ancestry) const;
  std::optional<NativeRetirementBacklog> retirement_backlog(
      std::size_t maximum_inodes,const std::function<bool()>& should_yield) const;
  PagedObjectStoreWriter::Rewrite prepare_folded_recompression(std::shared_ptr<StoreByteIo>,StoreIdentity,
      StoreCompressionOptions,std::function<void(std::uint64_t)> admission) const;
  bool advance_folded_recompression(PagedObjectStoreWriter::Rewrite&,detail::FoldedCheckpoint&) const;
  void verify_folded_recompression_source(const PagedObjectStoreWriter::Rewrite&) const;
  PagedObjectStoreWriter::Rewrite prepare_paged_recompression_impl(std::shared_ptr<StoreByteIo>,
      StoreIdentity,StoreCompressionOptions,bool reencode,PagedRewriteMode,
      std::optional<std::uint64_t> cold_after_generation,
      std::function<bool(std::uint64_t)> reserve_writes={},std::uint64_t publication_limit=0) const;
  std::optional<NativeContentToken> maintenance_next(NativeExtentSelection,bool first) const;
  std::optional<NativeContentToken> maintenance_token(NativeExtentSelection);
  std::optional<detail::IndexedContentSample> maintenance_sample(NativeExtentSelection,
      detail::IndexedContentLookup,const std::function<bool(const NativeContentToken&)>& read_payload={},
      std::shared_ptr<detail::PagedReadMetadata>* retained_metadata=nullptr);
  bool maintenance_matches(const NativeContentToken&) const noexcept;
  std::vector<std::byte> maintenance_read(const NativeContentToken&);
  std::uint64_t maintenance_content_sequence() const noexcept;
  std::optional<std::size_t> maintenance_changes_since(std::uint64_t,std::span<NativeExtentSelection>) const noexcept;
  bool maintenance_indexed() const noexcept;
  bool maintenance_has_candidates() const noexcept;
  bool maintenance_group_floor_reached() const noexcept;
  /// @return Selected indexed mirror isolation bytes, or zero without a mirrored indexed checkpoint.
  std::uint32_t maintenance_mirrored_isolation_unit() const noexcept;
  /// @return Whether the selected indexed checkpoint mirrors at the full commit-unit spacing.
  bool maintenance_pack_floor_preferred() const noexcept;
  bool maintenance_pack_floor_reached(std::span<const NativeContentToken>);
  std::uint64_t maintenance_sequence() const noexcept;
  StoreIdentity maintenance_identity() const noexcept;
  std::uint64_t maintenance_physical_end() const noexcept;
  bool maintenance_busy() const noexcept;
  bool maintenance_supported() const noexcept;
  enum class SharedBaseMode { compare,pack,compare_packed_pair };
  SharedBaseWork prepare_shared_base(NativeExtentSelection,std::span<const NativeExtentSelection>,
      std::span<const NativeContentToken>,bool batch=false,bool allow_subset=false,SharedBaseMode=SharedBaseMode::compare);
  bool stage_shared_base_search(SharedBaseWork&,std::size_t maximum_members,std::size_t retained_extents,
      NativeSharedBaseSearchPurpose=NativeSharedBaseSearchPurpose::advice);
  bool price_shared_base_reference(SharedBaseWork&);
  void admit_shared_base_variants(SharedBaseWork&,bool packing,bool staged_reference,bool automatic,
      bool assembled_prefix) noexcept;

  using Recompression=ObjectStoreWriter::Rewrite;
  Recompression prepare_recompression(std::shared_ptr<StoreByteIo>,StoreIdentity,
      StoreCompressionOptions,StoreCheckpointOptions) const;
  bool matches_recompression(const Recompression&) const noexcept;
  bool matches_paged_recompression(const PagedObjectStoreWriter::Rewrite&) const noexcept;
  std::uint64_t recompression_generation() const noexcept;
  static std::optional<StoreRecompressionInput> next_recompression_input(const Recompression&);
  static std::optional<StoreRecompressionFeedback> recompression_feedback(const Recompression&) noexcept;
  static bool advance_recompression(Recompression&,std::uint64_t,std::span<const StoreMatchProposal>);
  static void finish_recompression(Recompression&);
  struct Impl;
  void check_shared_base(SharedBaseWork&) const;
  bool shared_base_step(SharedBaseWork&,std::span<const NativeSharedBaseCopyRange>,
      const NativeSharedBaseSearchReply*,std::size_t search_members,std::size_t retained_extents=0,bool price_reference=false,
      NativeSharedBaseSearchPurpose=NativeSharedBaseSearchPurpose::advice);
  Impl& checked_impl() const;
  detail::NativeObjectSnapshot checked_namespace() const;
  NativePathLookup inspect_path_lookup(std::string_view path) const;
  std::optional<NativeDirectoryRecordPage> inspect_directory_page(std::uint64_t directory,
      std::string_view after,std::size_t maximum,
      const std::function<bool(const NativeInodeState&)>& admit,
      std::shared_ptr<detail::PagedReadMetadata>* metadata) const;
  bool supports_file_contexts() const noexcept;
  std::optional<NativeManagedForeground> indexed_foreground(StoreCompressionOptions) const noexcept;
  std::uint64_t indexed_append_floor() const noexcept;
  /// @return Cached upper bound in bytes for a smaller same-layout copy that preserves stored encodings, or zero.
  std::uint64_t indexed_compacted_end_bound() const noexcept;
  std::uint64_t packed_folded_end_bound(std::uint32_t failure_unit) const noexcept;
  std::uint64_t indexed_obsolete_bytes() const noexcept;
  bool indexed_payload_repair_pending() const noexcept;
  std::uint64_t indexed_capacity_repair_generation() const noexcept;
  PagedPayloadRepairProgress repair_indexed_payload();
  bool indexed_payload_scrub_eligible() const noexcept;
  PagedPayloadScrubResult scrub_indexed_payload(const PagedPayloadScrubBudget&);
  bool restore_indexed_payload_scrub(const PagedPayloadScrubPosition&) noexcept;
  using InodeAction=detail::NativeInodeAction;
  NativeFsCommit transact(std::span<const NativeFileMutation>,InodeAction,std::uint64_t,
      std::span<const NativeBasicMutation> basic={},
      const NativeAutomaticMetadata* automatic=nullptr,bool delete_requested=false,
      NativeInodeCommitInfo* published=nullptr,
      std::span<const NativeSecurityMutation> security={},
      const NativeOverwriteMetadata* overwrite=nullptr,
      const std::uint64_t* reservation=nullptr,NativeInodeAllocationInfo* allocation=nullptr,
      bool trim_allocation=false,std::span<const NativeLz4ExtentCandidate> lz4_candidates={});
  static NativeFilesystemWriter copy_image(const NativeFilesystemSnapshot&,
      std::shared_ptr<StoreByteIo>,StoreIdentity,StoreCompressionOptions,
      StoreCheckpointOptions,bool reencode);
  static PagedObjectStoreWriter copy_indexed_image(const NativeFilesystemSnapshot&,
      std::shared_ptr<StoreByteIo>,StoreIdentity,StoreCompressionOptions,bool reencode);
  static NativeFilesystemWriter initialize_storage(detail::NativeObjectWriter,bool inode_records=false,
      bool indexed_names=false,bool shared_bases=false);
  static NativeFilesystemWriter resume_impl(detail::NativeObjectWriter,bool closed_session);
  // The head owner supplies a verified closed-session view and checks both
  // leases and barriers before admitting the image writer to the session.
  static NativeFilesystemWriter lease_verified_indexed_reopen(const NativeFilesystemSnapshot&,StoreCompressionOptions);
  explicit NativeFilesystemWriter(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
class NativeFilesystemWriter::SharedBaseWork final {
 public:
  SharedBaseWork(SharedBaseWork&&) noexcept;
  SharedBaseWork& operator=(SharedBaseWork&&) noexcept;
  ~SharedBaseWork();
  NativeSharedBaseProgress progress() const noexcept;
  NativeSharedBaseSearchWindow search_window() const noexcept;
  void cancel() noexcept;
 private:
  friend class NativeFilesystemWriter;
  struct Impl;
  explicit SharedBaseWork(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
}
