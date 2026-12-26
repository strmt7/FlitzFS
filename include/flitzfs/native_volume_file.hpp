#pragma once
#include "flitzfs/native_session.hpp"
#include "flitzfs/read_only_file.hpp"
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>

namespace flitzfs {
namespace detail { struct ClassifiedNativeInspection; }

// The existing indexed head declares the identity and capacity of the data
// behind the two fixed metadata regions.
inline constexpr std::uint64_t kNativeVolumeFileImageOffset=kVolumeHeadBytes+kOptimizationAreaBytes;

// Explicit range-placement provider. The allocation bound is relative to the
// requested range and aligned to kStoreCommitUnit. Failed reclamation may
// affect only that range. A successful flush persists the resulting allocation.
class NativeVolumeRangeIo : public StoreByteIo {
 public:
  /// @return Whether this backing can reclaim isolated ranges under its I/O contract.
  virtual bool supports_reclaimable_ranges() const noexcept=0;
  /// Query the allocated suffix boundary within a commit-unit-aligned range.
  /// @param[in] offset Absolute range start in bytes.
  /// @param[in] bytes Range length in bytes.
  /// @return Range-relative upper bound on the last allocated byte, aligned to kStoreCommitUnit. Zero means no allocation.
  virtual std::uint64_t allocated_extent(std::uint64_t offset,std::uint64_t bytes) const=0;
  /// Admit a proposed range write against the backing's current capacity.
  /// @param[in] projected_file_extent Absolute file end after the write, in bytes.
  /// @param[in] additional_bytes Upper bound on new allocation, in bytes.
  /// @throws std::runtime_error If the backing cannot admit the projected write.
  virtual void admit_range_write(std::uint64_t projected_file_extent,std::uint64_t additional_bytes)=0;
  /// Admit growth of an existing contiguous range.
  /// @param[in] projected_file_extent Absolute file end after growth, in bytes.
  /// @param[in] begin Absolute start of the added span, at or before end.
  /// @param[in] end Exclusive end of the added span, at or before projected_file_extent.
  virtual void admit_contiguous_growth(std::uint64_t projected_file_extent,std::uint64_t begin,std::uint64_t end) {
    admit_range_write(projected_file_extent,end-begin);
  }
  /// Retire the given aligned range. A subsequent successful flush persists reclamation.
  /// @param[in] offset Absolute range start in bytes.
  /// @param[in] bytes Range length in bytes. The caller must retire all readers of the range first.
  /// @throws std::runtime_error If reclamation fails. Its effects are confined to the requested range.
  virtual void reclaim_range(std::uint64_t offset,std::uint64_t bytes)=0;
};

enum class NativePackedAllocationHealth { settled, recovery_pending };
enum class NativeRecoveryScope { whole_image, selected_file };
struct NativeVolumeFileInspection {
  NativeVolumeHeadView view;
  std::optional<NativePackedAllocationHealth> packed_allocation_health;
};

// Composes the indexed engine over a single qualified byte-I/O owner. The
// provider must pin the exact backing and exclude other writable handles.
// Inspection requires stable backing and performs no recovery writes.
class NativeVolumeFile final {
 public:
  class RecoveryFile final {
   public:
    /// Construct an empty recovery handle without acquiring a backing or checkpoint.
    RecoveryFile() noexcept;
    /// Transfer the retained backing and selected checkpoint.
    /// @param[in,out] other Source handle, left empty after the move.
    RecoveryFile(RecoveryFile&& other) noexcept;
    /// Release the current pin and transfer the other recovery handle.
    /// @param[in,out] other Source handle, left empty after the move.
    /// @return This handle.
    RecoveryFile& operator=(RecoveryFile&& other) noexcept;
    ~RecoveryFile();
    /// @return Whether this handle owns no selected checkpoint or backing pin.
    /// A valid recovery handle for a zero-length file is not empty.
    [[nodiscard]] bool empty() const noexcept;
    /// @return Borrowed file identity and metadata, valid while this handle owns the selected entry.
    /// @throws NativeFsError When the handle is empty.
    const NativeFileInfo& entry() const;
    /// Read and verify the requested bytes through the retained CPU snapshot.
    /// @param[in] offset Logical file byte offset.
    /// @param[in] bytes Requested byte count, at most kNativeMaxReadBytes.
    /// @return Owned bytes through the end of the file, possibly empty.
    /// @throws NativeFsError For an empty handle, invalid or unsupported reads, or failed dependency verification.
    std::vector<std::byte> read(std::uint64_t offset,std::uint32_t bytes) const;
    /// Recheck the retained backing, packed allocation, selector and image checkpoint.
    /// Call after reading and before reporting a recovered output as complete.
    /// @throws NativeFsError If the handle is empty or the checked selection has changed.
    void verify_source() const;
   private:
    friend class NativeVolumeFile;
    struct Impl;
    explicit RecoveryFile(std::unique_ptr<Impl>) noexcept;
    std::unique_ptr<Impl> impl_;
  };

  /// Compute an image limit that fits both ranges and the reserved catalog.
  /// @param[in] backing_bytes Physical backing limit in bytes.
  /// @param[in] packed Reserve the outer packed anchors and allocation directories when true.
  /// @return Maximum aligned bytes per image, or no value if the layout cannot fit.
  static std::optional<PagedStoreLimits> paired_image_limits(std::uint64_t backing_bytes,bool packed);

  /// Create and publish an indexed volume on an exclusively leased empty backing.
  /// An interruption or I/O failure can leave a partially initialized backing.
  /// @param[in,out] empty Empty qualified byte stream retained by the session.
  /// @param[in] volume Identity of the persistent selector.
  /// @param[in] image Identity of the initial indexed image.
  /// @param[in] limits Maximum physical bytes per image.
  /// @param[in] foreground CPU codec policy for ordinary writes.
  /// @param[in] disposition Policy for delete requests on live handles.
  /// @param[in] root Optional initial root metadata.
  /// @return Owning writable session. A qualified range provider enables paired placement.
  static NativeFileSession create(std::shared_ptr<StoreByteIo> empty,StoreIdentity volume,
      StoreIdentity image,PagedStoreLimits limits,StoreCompressionOptions foreground={},
      NativeDispositionPolicy disposition=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  /// Create a paired indexed volume using packed allocation on ordinary backing.
  /// An interruption or I/O failure can leave a partially initialized backing.
  /// @param[in,out] empty Empty qualified byte stream retained by the session.
  /// @param[in] physical_limit Maximum size of the outer file in bytes.
  /// @param[in] volume Identity of the persistent selector.
  /// @param[in] image Identity of the initial indexed image.
  /// @param[in] limits Maximum bytes per virtual image range.
  /// @param[in] foreground CPU codec policy for ordinary writes.
  /// @param[in] disposition Policy for delete requests on live handles.
  /// @param[in] root Optional initial root metadata.
  /// @param[in] advice Explicit advisory policy; eager remains default, and the opt-in scrub mode can seed a verified cursor.
  /// @return Owning writable session bound to the packed allocation map.
  static NativeFileSession create_dense(std::shared_ptr<StoreByteIo> empty,
      std::uint64_t physical_limit,StoreIdentity volume,StoreIdentity image,PagedStoreLimits limits,
      StoreCompressionOptions foreground={},NativeDispositionPolicy disposition=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={},NativeDenseAdvicePolicy advice=NativeDenseAdvicePolicy::eager);
  /// Reopen the selected indexed image for writes after retirement of the previous owner.
  /// @param[in,out] existing Qualified backing retained by the new session.
  /// @param[in] expected_volume Required identity when supplied.
  /// @param[in] foreground CPU codec policy for ordinary writes.
  /// @param[in] disposition Policy for delete requests on live handles.
  /// @param[in] startup_repair_identity Optional source of a fresh image identity for paired rebuild repair.
  /// @param[in] advice Either deferred mode starts an unmapped dense area from current committed input on reopen.
  /// @return Owning writable session after any required startup recovery and verification.
  static NativeFileSession resume(std::shared_ptr<StoreByteIo> existing,
      std::optional<StoreIdentity> expected_volume=std::nullopt,StoreCompressionOptions foreground={},
      NativeDispositionPolicy disposition=NativeDispositionPolicy::aggregate,
      const std::function<StoreIdentity()>& startup_repair_identity={},NativeDenseAdvicePolicy advice=NativeDenseAdvicePolicy::eager);
  /// Audit the selected volume through the independent read-only path.
  /// @param[in] existing Stable backing retained by the returned view.
  /// @param[in] expected_volume Required identity when supplied.
  /// @return Verified head and selected filesystem with any degraded protection indicated.
  static NativeVolumeHeadView inspect(std::shared_ptr<StoreByteIo> existing,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  /// Audit a closed volume file through the ordinary read-only file adapter.
  /// @param[in] path Native path to the stable source volume file.
  /// @param[in] expected_volume Required identity when supplied.
  /// @return Verified head and selected filesystem retaining the opened source.
  static NativeVolumeHeadView inspect(const std::filesystem::path& path,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  /// Audit the selected volume and report the packed allocation status when present.
  /// @param[in] existing Stable backing retained by the returned view.
  /// @param[in] expected_volume Required identity when supplied.
  /// @return Verified view and optional outer allocation health observed at open.
  static NativeVolumeFileInspection inspect_recovery(std::shared_ptr<StoreByteIo> existing,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  /// Audit a closed volume file and report its packed allocation status when present.
  /// @param[in] path Native path to the stable source volume file.
  /// @param[in] expected_volume Required identity when supplied.
  /// @return Verified view owning the opened source and any observed outer allocation health.
  static NativeVolumeFileInspection inspect_recovery(const std::filesystem::path& path,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  /// Inspect a previously pinned, ordinary native volume file without reopening its pathname.
  /// @param[in] file Read-only handle pinned before format selection; ownership is transferred.
  /// @param[in] expected_volume Required identity when supplied.
  /// @return Existing recovery view, backed only by the owned read-only handle.
  static NativeVolumeFileInspection inspect_recovery_pinned(ReadOnlyFile file,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  /// Open one regular file for independent CPU recovery.
  /// @param[in] existing Stable source backing, pinned by the returned handle.
  /// @param[in] path Root-relative path inside the volume.
  /// @param[in] scope Audit the whole image first or verify the selected path and each dependency when read.
  /// @param[in] expected_volume Required identity when supplied.
  /// @return Read-only handle retaining the selected checkpoint for reads and a final source recheck.
  /// @throws NativeFsError If the starting selection or requested entry cannot be verified.
  static RecoveryFile open_recovery_file(std::shared_ptr<StoreByteIo> existing,
      std::string_view path,NativeRecoveryScope scope,std::optional<StoreIdentity> expected_volume=std::nullopt);
  /// Open one regular file from a closed volume for independent CPU recovery.
  /// @param[in] volume Native path to the stable source volume file.
  /// @param[in] path Root-relative path inside the volume.
  /// @param[in] scope Whole-image audit or selected-file verification.
  /// @param[in] expected_volume Required identity when supplied.
  /// @return Read-only handle retaining the opened source and selected checkpoint.
  static RecoveryFile open_recovery_file(const std::filesystem::path& volume,
      std::string_view path,NativeRecoveryScope scope,std::optional<StoreIdentity> expected_volume=std::nullopt);
#ifdef _WIN32
  /// Exclusively create a new local Windows volume file and publish its initial image.
  /// A failure after exclusive creation can leave the destination file present.
  /// @param[in] path Native destination path, which must be absent.
  /// @param[in] contract Independently qualified I/O promises that fit live file geometry.
  /// @param[in] volume Identity of the persistent selector.
  /// @param[in] image Identity of the initial indexed image.
  /// @param[in] limits Maximum physical bytes per image.
  /// @param[in] foreground CPU codec policy for ordinary writes.
  /// @param[in] disposition Policy for delete requests on live handles.
  /// @param[in] root Optional initial root metadata.
  /// @return Owning session retaining the exclusive file handle.
  static NativeFileSession create(const std::filesystem::path& path,StoreIoContract contract,StoreIdentity volume,
      StoreIdentity image,PagedStoreLimits limits,StoreCompressionOptions foreground={},
      NativeDispositionPolicy disposition=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  /// Exclusively create a new local Windows volume file with packed allocation.
  /// A failure after exclusive creation can leave the destination file present.
  /// @param[in] path Native destination path, which must be absent.
  /// @param[in] contract Independently qualified ordinary-file I/O promises matching live file geometry.
  /// @param[in] physical_limit Maximum size of the outer file in bytes.
  /// @param[in] volume Identity of the persistent selector.
  /// @param[in] image Identity of the initial indexed image.
  /// @param[in] limits Maximum bytes per virtual image range.
  /// @param[in] foreground CPU codec policy for ordinary writes.
  /// @param[in] disposition Policy for delete requests on live handles.
  /// @param[in] root Optional initial root metadata.
  /// @param[in] advice Explicit policy for the optional dense advisory area.
  /// @return Owning session retaining the exclusive ordinary-file handle and packed allocation map.
  static NativeFileSession create_dense(const std::filesystem::path& path,StoreIoContract contract,
      std::uint64_t physical_limit,StoreIdentity volume,StoreIdentity image,PagedStoreLimits limits,
      StoreCompressionOptions foreground={},NativeDispositionPolicy disposition=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={},NativeDenseAdvicePolicy advice=NativeDenseAdvicePolicy::eager);
  /// Reopen a closed local Windows volume through an exclusive file handle.
  /// @param[in] path Native path to the existing volume file.
  /// @param[in] contract Independently qualified I/O promises that fit live file geometry.
  /// @param[in] expected_volume Required identity when supplied.
  /// @param[in] foreground CPU codec policy for ordinary writes.
  /// @param[in] disposition Policy for delete requests on live handles.
  /// @param[in] advice Optional deferred funding policy for an unmapped dense area.
  /// @return Owning session after verification and admitted startup recovery.
  static NativeFileSession resume(const std::filesystem::path& path,StoreIoContract contract,
      std::optional<StoreIdentity> expected_volume=std::nullopt,StoreCompressionOptions foreground={},
      NativeDispositionPolicy disposition=NativeDispositionPolicy::aggregate,NativeDenseAdvicePolicy advice=NativeDenseAdvicePolicy::eager);
#endif

 private:
  friend class WinFspNativeWritable;
  friend class WinFspVolumeAttachment;
  friend class detail::NativeVolumeFileReclaimer;
  friend class detail::PagedPhysicalInspection;
  friend struct detail::ClassifiedNativeInspection;
  struct Owner;
  struct Region;
  struct CatalogRanges;
  struct Regions {
    std::shared_ptr<StoreByteIo> head,image,advice;
    NativeVolumeSelection selection;
    std::shared_ptr<detail::NativeVolumeFileReclaimer> reclaimer;
    NativeVolumeImageResolver resolver() const;
    std::uint64_t advice_sequence() const;
    void configure_catalog(NativeFileSession&) const noexcept;
  };
  static Regions new_regions(std::shared_ptr<StoreByteIo>,StoreIdentity,PagedStoreLimits,
      std::optional<std::uint64_t> dense_physical_limit={});
  static NativeFileSession create_regions(Regions,StoreIdentity,StoreIdentity,PagedStoreLimits,
      StoreCompressionOptions,NativeDispositionPolicy,std::optional<NativeVolumeRootMetadata>,
      NativeDenseAdvicePolicy=NativeDenseAdvicePolicy::eager);
  static Regions open_regions(std::shared_ptr<StoreByteIo>,bool writable,std::optional<StoreIdentity> expected,
      bool retain_read_authority=false,std::optional<bool> classified_dense={});
  static NativeVolumeFileInspection inspect_regions(Regions);
  static Regions open_ranges(const std::shared_ptr<Owner>&,std::optional<StoreIdentity> expected);
  static NativeFileSession resume_regions(Regions,StoreCompressionOptions,NativeDispositionPolicy,
      const std::function<StoreIdentity()>& startup_repair_identity,const detail::IndexedReopenAdmission& admission={},
      const std::function<void(StoreIdentity)>& retain_verified={},NativeDenseAdvicePolicy=NativeDenseAdvicePolicy::eager);
#ifdef _WIN32
  static std::shared_ptr<StoreByteIo> create_backing(const std::filesystem::path&,StoreIoContract,PagedStoreLimits,
      std::wstring_view expected_volume={},std::optional<std::uint64_t> dense_physical_limit={});
  static std::shared_ptr<StoreByteIo> reopen_backing(const std::filesystem::path&,StoreIoContract,
      std::wstring_view expected_volume={});
#endif
};

} // namespace flitzfs
