#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace flitzfs {
namespace detail {class NativeObjectWriter;class NativeLz4ReadRoute;class NativeLz4CapturedFrame;}
// Experimental immutable-object transaction core. No filesystem/GPU/driver routing.
using StoreIdentity = std::array<std::byte,16>;
inline constexpr std::uint64_t kStoreMaxPhysicalBytes=64ULL*1024*1024;
inline constexpr std::uint32_t kStoreMaxObjectBytes=1024*1024;
inline constexpr std::uint32_t kStoreMaxTransactionBytes=4*1024*1024;
inline constexpr std::size_t kStoreMaxObjects=256;
inline constexpr std::uint64_t kStoreMaxLogicalBytes=16ULL*1024*1024;
inline constexpr std::uint64_t kStoreCommitUnit=65536;

// These are externally qualified BACKEND ASSUMPTIONS, not hardware attestation.
// Zero/unknown is rejected before writing. A successful flush must persist prior
// writes; damage during a failed write must stay within its failure units.
// The file adapter cannot discover/guarantee a device's power-loss failure unit.
struct StoreIoContract {
  std::uint32_t write_failure_unit_bytes=0;
  bool successful_flush_persists=false;
  // Range reclamation affects only the specified reserved region. Successful
  // flush also persists its new allocation state for independent reopen.
  bool isolated_range_reclamation=false;
  // Shortening a qualified ordinary file affects only the retired suffix,
  // including on interruption. A successful flush persists the shorter EOF.
  bool isolated_tail_truncation=false;
};

/// Check the declared geometry and persistence prerequisites for writes.
/// @param[in] contract Provider's independently qualified I/O contract.
/// @return Whether the contract declares durable flush and a supported power-of-two failure unit.
bool valid_store_io_contract(StoreIoContract contract) noexcept;

// Positional exact I/O; implementations throw on any short/failed operation.
// One control thread owns writes and reclamation. Independent captures can
// share exact reads only when the backing explicitly supports that access.
namespace detail {class ProtectedStripeImage;class FixedCarrierSeedExportWriter;}
class StoreByteIo {
 public:
  /// Release the backing provider.
  virtual ~StoreByteIo()=default;
  /// @return Current logical backing length in bytes.
  virtual std::uint64_t extent() const=0;
  /// Read an exact range. A failed operation may leave a prefix in the destination.
  /// @param[in] offset Zero-based backing byte offset.
  /// @param[out] output Caller-owned storage to fill.
  virtual void read_exact(std::uint64_t offset,std::span<std::byte> output) const=0;
  /// Write an exact range. Treat a failed write as a possible mutation within its failure units.
  /// @param[in] offset Zero-based backing byte offset.
  /// @param[in] input Bytes to write. The caller retains ownership during the call.
  virtual void write_exact(std::uint64_t offset,std::span<const std::byte> input)=0;
  /// Persist preceding writes according to the provider's declared contract.
  virtual void flush()=0;
  /// Preflight growth while preserving the stream bytes and extent.
  /// @param[in] projected_extent Required logical length in backing bytes.
  virtual void admit_write(std::uint64_t projected_extent)=0;
  /// @return The backing provider's declared failure and persistence contract.
  virtual StoreIoContract contract() const noexcept=0;
  /// @return Whether exact reads, extent and damage observations can run beside one writer.
  /// Hold a strong provider reference to prevent retirement during concurrent reads.
  virtual bool concurrent_reads_supported() const noexcept {return false;}
  /// A provider changes its revision after every possible mutation, including a failed operation.
  /// @return Revision binding all readable bytes and extent, or zero when continuity is unknown.
  virtual std::uint64_t content_revision() const {return 0;}
  /// @return Whether the backing reports degraded protection.
  virtual bool backing_degraded() const noexcept {return false;}
  /// Audit independently protected backing at explicit verification and writable recovery boundaries.
  virtual void verify_backing() const {}
 protected:
  // A provider may permanently close writer admission after its last writer
  // retires. The provider's ordinary control-thread rule also governs closure.
  virtual bool allows_writer() const noexcept {return true;}
  bool has_writer() const noexcept {return writer_owned_.load(std::memory_order_acquire);}
 private:
  friend class ObjectStoreWriter;
  friend class PagedObjectStoreWriter;
  friend class NativeVolumeHeadWriter;
  friend class NativeVolumeFile;
  friend class NativeHybridBacking;
  friend class OptimizationStateWriter;
  friend class detail::ProtectedStripeImage;
  friend class detail::FixedCarrierSeedExportWriter;
  bool acquire_writer() noexcept {
    return allows_writer() && acquire_exclusive_use();
  }
  bool acquire_exclusive_use() noexcept {
    bool expected=false;
    return writer_owned_.compare_exchange_strong(expected,true,std::memory_order_acquire,std::memory_order_relaxed);
  }
  void release_writer() noexcept {writer_owned_.store(false,std::memory_order_release);}
  std::atomic<bool> writer_owned_{false};
};

enum class StoreCompressionMode { raw,automatic,fast };
struct StoreCompressionOptions {
  StoreCompressionMode mode=StoreCompressionMode::automatic;
  int zstd_level=6; // 1..9, bounded single-threaded tables; no GPU dependency.
  bool require_zstd=false; // Fail before creation if bounded codec support is absent.
  // Explicit experiment for staged native indexed cold copies and folded sealing.
  bool experimental_cold_byte_planes=false;
};
// Opt-in metadata density; unit derives ONLY from the explicitly qualified
// backend contract, never guessed device geometry. Default bytes stay fixed.
struct StoreCheckpointOptions { bool compact_metadata=false; };
bool store_zstd_available() noexcept;
// Fast ingestion uses bounded CPU LZ4, or raw/pattern fallback when unavailable.
bool store_lz4_available() noexcept;
std::uint32_t store_zstd_version() noexcept; // Runtime library version, zero if not compiled.

struct StoreObjectInfo {
  std::uint64_t id=0,generation=0;
  std::uint32_t logical_bytes=0,stored_payload_bytes=0;
};
// Optional compression hints. These are never written to the store format.
struct StoreMatchProposal {
  std::uint32_t position=0,distance=0,length=0;
};
// Provisional telemetry for ONE successfully copied candidate record. Not a
// durable commit, GPU attestation, codec ratio for the whole image, or authority
// to publish/reclaim. Fixed-size, advisory and never serialized to storage.
struct StoreRecompressionFeedback {
  StoreIdentity source_image{};
  std::uint64_t object_id=0,source_generation=0,supplied_matches=0,forwarded_matches=0;
  std::uint32_t logical_bytes=0,original_stored_bytes=0,stored_bytes=0,codec=0;
  std::uint32_t cpu_baseline_bytes=0; // Meaningful only when reencoded=true.
  bool reencoded=false,match_encoding_selected=false;
  bool operator==(const StoreRecompressionFeedback&) const = default;
};
struct StoreRecompressionInput {
  std::uint64_t object_id=0;
  std::vector<std::byte> bytes;
};
struct StoreMutation {
  std::uint64_t id=0;
  bool erase=false;
  std::vector<std::byte> bytes;
  // Optional independent LZ4 block. A retained prefix is emitted as literals
  // after the block has been decoded against the exact suffix of bytes.
  // Invalid advice falls back to ordinary CPU encoding before any I/O.
  std::vector<std::byte> lz4_candidate{};
  std::uint32_t lz4_literal_prefix_bytes=0;
};
struct StoreCommitInfo {
  std::uint64_t generation=0,physical_end=0,logical_bytes=0;
  std::size_t objects=0;
  bool degraded_root=false; // Only one valid root: report explicitly; no mounted routing.
  std::uint64_t stored_payload_bytes=0; // Active payload only; excludes metadata/padding/history.
  std::uint64_t checkpoint_generation=0; // Stable first publication of a replicated object set.
  bool replicated_checkpoint=false; // Replicated format; inspect degraded_checkpoint.
  bool degraded_checkpoint=false; // Missing/stale root or damaged manifest replica.
  // Logical objects published using supplied LZ4 candidates in this commit.
  // Snapshot and checkpoint queries return zero.
  std::uint32_t stored_lz4_candidates=0,stored_lz4_without_cpu_comparison=0;
};

class ObjectStoreSnapshot final {
 public:
  /// Open and verify all objects reachable from the selected checkpoint.
  /// @param[in] image Readable backing to retain in the snapshot.
  /// @return An owned read-only reference to the checked checkpoint.
  static ObjectStoreSnapshot open(std::shared_ptr<StoreByteIo> image);
  /// Open an ordinary file and verify its selected checkpoint and objects.
  /// @param[in] path Path to the existing image file.
  /// @return The verified snapshot retaining the read-only file.
  static ObjectStoreSnapshot open_file(const std::filesystem::path& path);
  /// Take ownership of an existing snapshot.
  /// @param[in,out] other Source snapshot.
  ObjectStoreSnapshot(ObjectStoreSnapshot&& other) noexcept;
  /// Replace the current snapshot with an existing snapshot.
  /// @param[in,out] other Source snapshot whose ownership is transferred.
  /// @return This snapshot after the transfer.
  ObjectStoreSnapshot& operator=(ObjectStoreSnapshot&& other) noexcept;
  ObjectStoreSnapshot(const ObjectStoreSnapshot&)=delete;
  ObjectStoreSnapshot& operator=(const ObjectStoreSnapshot&)=delete;
  /// Release the retained image reference.
  ~ObjectStoreSnapshot();
  /// @return Selected image identity, or a zero identity after a move.
  StoreIdentity identity() const noexcept;
  /// @return Selected checkpoint information, or default information after a move.
  StoreCommitInfo info() const noexcept;
  /// @return Logical backing length in bytes, including retained and orphaned tails.
  /// @throws std::runtime_error If the backing extent is outside the admitted range or the snapshot was moved from.
  std::uint64_t source_bytes() const;
  /// @return An owned list of live object metadata ordered by object ID.
  std::vector<StoreObjectInfo> list() const;
  /// Verify the selected object's header, identity and content for this read.
  /// @param[in] id ID of a live object at the selected checkpoint.
  /// @return The complete decoded object, up to 1 MiB, in an owned buffer.
  /// @throws std::runtime_error If the object is absent or fails verification.
  std::vector<std::byte> read(std::uint64_t id) const;
  /// Reverify the selected checkpoint's complete live object inventory.
  void verify_all() const;
 private:
  friend class ObjectStoreWriter;
  friend class NativeVolumeHeadWriter;
  std::shared_ptr<StoreByteIo> backing_for_volume_head() const;
  friend class NativeFilesystemSnapshot;
  struct Impl;
  explicit ObjectStoreSnapshot(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};

class ObjectStoreWriter final {
 public:
  /// Create an object store on exclusively owned empty backing with the default checkpoint layout.
  /// @param[in,out] empty_image New backing that receives the initial checkpoint.
  /// @param[in] id Unique nonzero image identity.
  /// @param[in] compression CPU encoding policy for new objects.
  /// @return Writer owning the new store's lease.
  static ObjectStoreWriter create(std::shared_ptr<StoreByteIo> empty_image,StoreIdentity id,
      StoreCompressionOptions compression={});
  /// Create an object store with explicit checkpoint layout options.
  /// @param[in,out] empty_image New, exclusively owned backing for the initial checkpoint.
  /// @param[in] id Unique nonzero image identity.
  /// @param[in] compression CPU encoding policy for new objects.
  /// @param[in] checkpoints Metadata layout preference, subject to the provider contract.
  /// @return Writer owning the new store's lease.
  static ObjectStoreWriter create(std::shared_ptr<StoreByteIo> empty_image,StoreIdentity id,
      StoreCompressionOptions compression,StoreCheckpointOptions checkpoints);
  /// Verify and resume an exclusively owned custom backing after the previous writer is destroyed.
  /// Resume persists the recovery baseline, repairs a missing root and prepares to append beyond orphan bytes.
  /// @param[in,out] image Backing to verify, fence and repair if required.
  /// @param[in] expected_identity Identity recovered by the caller.
  /// @param[in] expected_generation Exact publication generation recovered by the caller.
  /// @param[in] compression CPU encoding policy for subsequent writes.
  /// @return Resumed writer holding the recovered image lease.
  static ObjectStoreWriter resume(std::shared_ptr<StoreByteIo> image,StoreIdentity expected_identity,
      std::uint64_t expected_generation,StoreCompressionOptions compression={});
  /// Copy live records to a new backing with the default checkpoint layout.
  /// Native filesystem clients use their own compaction API to rebind namespace identity.
  /// @param[in] source Quiescent source snapshot whose writer has been destroyed.
  /// @param[in,out] empty_target New backing that receives the copy. A failure retains partial output.
  /// @param[in] new_identity Distinct identity for the copied image.
  /// @param[in] compression CPU encoding policy for subsequent writes.
  /// @return Writer for the verified copy with the original object bytes and codecs.
  static ObjectStoreWriter compact(const ObjectStoreSnapshot& source,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      StoreCompressionOptions compression={});
  /// Copy live records to a new backing with explicit checkpoint layout options.
  /// @param[in] source Quiescent source snapshot whose writer has been destroyed.
  /// @param[in,out] empty_target New backing that receives the copy. A failure retains partial output.
  /// @param[in] new_identity Distinct identity for the copied image.
  /// @param[in] compression CPU encoding policy for subsequent writes.
  /// @param[in] checkpoints Metadata layout preference for the copied image.
  /// @return Writer for the verified copy with the original object bytes and codecs.
  static ObjectStoreWriter compact(const ObjectStoreSnapshot& source,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      StoreCompressionOptions compression,StoreCheckpointOptions checkpoints);
  /// Re-encode live objects under a CPU policy and independently check decoded bytes before publication.
  /// Capacity admission accounts for a raw-size copy.
  /// @param[in] source Quiescent source snapshot. The operation reads its backing.
  /// @param[in,out] empty_target New backing for the re-encoded image.
  /// @param[in] new_identity Distinct identity for the re-encoded image.
  /// @param[in] compression CPU encoding policy for the copy and subsequent writes.
  /// @param[in] checkpoints Metadata layout preference for the re-encoded image.
  /// @return Writer for the replicated target with the original object IDs and generations.
  static ObjectStoreWriter recompress(const ObjectStoreSnapshot& source,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      StoreCompressionOptions compression={},StoreCheckpointOptions checkpoints={});
  /// Exclusively create a new ordinary file using the default checkpoint layout.
  /// @param[in] path Unused path for the image. A failed initialization can leave partial output.
  /// @param[in] id Unique nonzero image identity.
  /// @param[in] contract Provider's independently qualified failure and flush contract.
  /// @param[in] compression CPU encoding policy for new objects.
  /// @return Writer retaining the new file and its lease.
  static ObjectStoreWriter create_file(const std::filesystem::path& path,
      StoreIdentity id,StoreIoContract contract,StoreCompressionOptions compression={});
  /// Exclusively create a new ordinary file with explicit checkpoint layout options.
  /// @param[in] path Unused path for the image. A failed initialization can leave partial output.
  /// @param[in] id Unique nonzero image identity.
  /// @param[in] contract Provider's independently qualified failure and flush contract.
  /// @param[in] compression CPU encoding policy for new objects.
  /// @param[in] checkpoints Metadata layout preference for the image.
  /// @return Writer retaining the new file and its lease.
  static ObjectStoreWriter create_file(const std::filesystem::path& path,
      StoreIdentity id,StoreIoContract contract,StoreCompressionOptions compression,
      StoreCheckpointOptions checkpoints);
  /// Take ownership of an existing writer's lease.
  /// @param[in,out] other Source writer whose ownership is transferred.
  ObjectStoreWriter(ObjectStoreWriter&& other) noexcept;
  /// Release the current writer and take ownership from another writer.
  /// @param[in,out] other Source of the writer lease.
  /// @return This writer after the transfer.
  ObjectStoreWriter& operator=(ObjectStoreWriter&& other) noexcept;
  ObjectStoreWriter(const ObjectStoreWriter&)=delete;
  ObjectStoreWriter& operator=(const ObjectStoreWriter&)=delete;
  /// Release the writer lease, including a lease held by a poisoned writer.
  ~ObjectStoreWriter();
  /// Publish an atomic mutation batch and preserve replicated publication if already enabled.
  /// Input and inventory checks precede writes. An I/O failure can make the writer terminal.
  /// @param[in] mutations Up to 256 unique nonzero IDs and 4 MiB of new data.
  ///                     The live inventory is bounded to 256 objects and 16 MiB decoded.
  /// @return The published checkpoint after the declared backing flush completes.
  StoreCommitInfo commit(std::span<const StoreMutation> mutations);
  /// Publish with two roots, separately sealed manifests and three flush barriers.
  /// @param[in] mutations Atomic batch with the same input and inventory bounds as commit().
  /// @return The published checkpoint after two publication generations. Both roots bind its checkpoint generation.
  StoreCommitInfo commit_replicated(std::span<const StoreMutation> mutations);
  /// Flush the current checkpoint, checking metadata and extent before and after the barrier.
  /// Preflight allocation failure leaves a healthy writer. Metadata or I/O failure and any failure
  /// after barrier entry fence it.
  /// @return The checked checkpoint at its existing generation.
  StoreCommitInfo flush_checkpoint();
  /// Verify the live objects at the writer's last published checkpoint.
  /// @return An owned snapshot retaining that checkpoint's backing.
  ObjectStoreSnapshot snapshot() const;
  /// @return Whether this writer is unable to continue publication.
  bool poisoned() const noexcept;
 private:
  friend class NativeFilesystemWriter;
  friend class detail::NativeObjectWriter;
  class Rewrite;
  std::uint64_t generation_for_staging() const noexcept;
  Rewrite prepare_recompression(std::shared_ptr<StoreByteIo>,StoreIdentity,
      std::uint64_t,std::span<const std::byte>,StoreCompressionOptions,StoreCheckpointOptions) const;
  StoreCommitInfo commit_impl(std::span<const StoreMutation> mutations,bool replicated);
  static ObjectStoreWriter compact_replacing(const ObjectStoreSnapshot& source,
      std::shared_ptr<StoreByteIo> empty_target,StoreIdentity new_identity,
      std::uint64_t replacement_id,std::span<const std::byte> replacement,
      StoreCompressionOptions compression,StoreCheckpointOptions checkpoints={},bool reencode=false);
  // Internal cached last-ack view only. Reads still verify complete records;
  // public snapshot/open always verify all reachable records before exposure.
  ObjectStoreSnapshot snapshot_for_staging() const;
  struct Impl;
  explicit ObjectStoreWriter(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
// Internal shared rewrite engine. The synchronous route holds the source lease.
// A staged native rewrite shares the source control thread and validates the
// active writer state at every boundary. It never writes through the source.
class ObjectStoreWriter::Rewrite final {
 public:
  Rewrite(Rewrite&&) noexcept;
  Rewrite& operator=(Rewrite&&) noexcept;
  ~Rewrite();
  bool matches(const ObjectStoreWriter& writer) const noexcept;
  bool ready() const noexcept;
  bool saves_space() const;
  std::optional<StoreRecompressionInput> next_input() const;
  std::optional<StoreRecompressionFeedback> feedback() const noexcept;
  bool advance(std::uint64_t object_id=0,std::span<const StoreMatchProposal> matches={}); // At most one object.
  ObjectStoreWriter finish();
 private:
  friend class ObjectStoreWriter;
  struct Impl;
  explicit Rewrite(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
} // namespace flitzfs
