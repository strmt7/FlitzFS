#pragma once
#include "flitzfs/native_session.hpp"
#include <filesystem>
#include <memory>
#include <optional>
#include <string_view>

namespace flitzfs {

// The existing indexed head declares the identity and capacity of the data
// behind the two fixed metadata regions.
inline constexpr std::uint64_t kNativeVolumeFileImageOffset=kVolumeHeadBytes+kOptimizationAreaBytes;

// Explicit range-placement provider. The allocation bound is relative to the
// requested range and aligned to kStoreCommitUnit. Failed reclamation may
// affect only that range. A successful flush persists the resulting allocation.
class NativeVolumeRangeIo : public StoreByteIo {
 public:
  virtual bool supports_reclaimable_ranges() const noexcept=0;
  virtual std::uint64_t allocated_extent(std::uint64_t offset,std::uint64_t bytes) const=0;
  virtual void admit_range_write(std::uint64_t projected_file_extent,std::uint64_t additional_bytes)=0;
  virtual void admit_contiguous_growth(std::uint64_t projected_file_extent,std::uint64_t begin,std::uint64_t end) {
    admit_range_write(projected_file_extent,end-begin);
  }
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
    RecoveryFile(RecoveryFile&&) noexcept;
    RecoveryFile& operator=(RecoveryFile&&) noexcept;
    ~RecoveryFile();
    const NativeFileInfo& entry() const;
    std::vector<std::byte> read(std::uint64_t offset,std::uint32_t bytes) const;
    // Recheck the retained source after reading and before reporting success.
    void verify_source() const;
   private:
    friend class NativeVolumeFile;
    struct Impl;
    explicit RecoveryFile(std::unique_ptr<Impl>) noexcept;
    std::unique_ptr<Impl> impl_;
  };

  // Fit both image ranges and the reserved catalog within the backing extent.
  // Packed files also reserve their outer anchors and allocation directories.
  static std::optional<PagedStoreLimits> paired_image_limits(std::uint64_t backing_bytes,bool packed);

  static NativeFileSession create(std::shared_ptr<StoreByteIo> empty,StoreIdentity volume,
      StoreIdentity image,PagedStoreLimits,StoreCompressionOptions foreground={},
      NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  // Packed allocation for a new, exclusively owned ordinary byte stream.
  // The physical limit comes from the caller's qualified backing geometry.
  static NativeFileSession create_dense(std::shared_ptr<StoreByteIo> empty,
      std::uint64_t physical_limit,StoreIdentity volume,StoreIdentity image,PagedStoreLimits,
      StoreCompressionOptions foreground={},NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  static NativeFileSession resume(std::shared_ptr<StoreByteIo> existing,
      std::optional<StoreIdentity> expected_volume=std::nullopt,StoreCompressionOptions foreground={},
      NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      const std::function<StoreIdentity()>& startup_repair_identity={});
  static NativeVolumeHeadView inspect(std::shared_ptr<StoreByteIo> existing,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  // Read an existing closed volume using the ordinary file adapter and CPU recovery.
  static NativeVolumeHeadView inspect(const std::filesystem::path&,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  // Return the checked read-only volume and its outer allocation status
  // when the backing uses packed allocation.
  static NativeVolumeFileInspection inspect_recovery(std::shared_ptr<StoreByteIo> existing,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  static NativeVolumeFileInspection inspect_recovery(const std::filesystem::path&,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  // The selected-file scope verifies the selected checkpoint, path and
  // every dependency read for this entry. The provider must remain stable.
  static RecoveryFile open_recovery_file(std::shared_ptr<StoreByteIo> existing,
      std::string_view path,NativeRecoveryScope,std::optional<StoreIdentity> expected_volume=std::nullopt);
  static RecoveryFile open_recovery_file(const std::filesystem::path&,
      std::string_view path,NativeRecoveryScope,std::optional<StoreIdentity> expected_volume=std::nullopt);
#ifdef _WIN32
  // Exclusive OS creation and reopen of an explicit local file. The contract
  // comes from independent provider qualification and must fit live geometry.
  static NativeFileSession create(const std::filesystem::path&,StoreIoContract,StoreIdentity volume,
      StoreIdentity image,PagedStoreLimits,StoreCompressionOptions foreground={},
      NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  static NativeFileSession create_dense(const std::filesystem::path&,StoreIoContract,
      std::uint64_t physical_limit,StoreIdentity volume,StoreIdentity image,PagedStoreLimits,
      StoreCompressionOptions foreground={},NativeDispositionPolicy=NativeDispositionPolicy::aggregate,
      std::optional<NativeVolumeRootMetadata> root={});
  static NativeFileSession resume(const std::filesystem::path&,StoreIoContract,
      std::optional<StoreIdentity> expected_volume=std::nullopt,StoreCompressionOptions foreground={},
      NativeDispositionPolicy=NativeDispositionPolicy::aggregate);
#endif

 private:
  friend class WinFspNativeWritable;
  friend class WinFspVolumeAttachment;
  friend class detail::NativeVolumeFileReclaimer;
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
      StoreCompressionOptions,NativeDispositionPolicy,std::optional<NativeVolumeRootMetadata>);
  static Regions open_regions(std::shared_ptr<StoreByteIo>,bool writable,std::optional<StoreIdentity> expected,
      bool retain_read_authority=false);
  static Regions open_ranges(const std::shared_ptr<Owner>&,std::optional<StoreIdentity> expected);
  static NativeFileSession resume_regions(Regions,StoreCompressionOptions,NativeDispositionPolicy,
      const std::function<StoreIdentity()>& startup_repair_identity,const detail::IndexedReopenAdmission& admission={},
      const std::function<void(StoreIdentity)>& retain_verified={});
#ifdef _WIN32
  static std::shared_ptr<StoreByteIo> create_backing(const std::filesystem::path&,StoreIoContract,PagedStoreLimits,
      std::wstring_view expected_volume={},std::optional<std::uint64_t> dense_physical_limit={});
  static std::shared_ptr<StoreByteIo> reopen_backing(const std::filesystem::path&,StoreIoContract,
      std::wstring_view expected_volume={});
#endif
};

} // namespace flitzfs
