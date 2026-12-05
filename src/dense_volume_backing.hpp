#pragma once

#include "flitzfs/native_volume_file.hpp"
#include <utility>

namespace flitzfs::detail {

struct DenseLogicalRange {
  std::uint64_t offset, bytes;
};
struct DenseInteriorReclaimQuote {
  std::uint64_t current_file_bytes, retired_mapped_bytes, minimum_packed_file_bytes;
  bool operator==(const DenseInteriorReclaimQuote&) const = default;
};
class DenseVolumeBacking;
class DenseInteriorReclaimCursor final {
 public:
  /// Own candidate ranges for a resumable allocation count.
  /// @param[in] ranges Ordered, disjoint, aligned logical ranges to price.
  /// @param[in] maximum_retirement_slots Units to retain from one directory for retirement. Zero collects only an estimate.
  explicit DenseInteriorReclaimCursor(std::vector<DenseLogicalRange> ranges,std::uint64_t maximum_retirement_slots=0) noexcept
      :ranges_(std::move(ranges)),maximum_retirement_slots_(maximum_retirement_slots) {}
  DenseInteriorReclaimCursor(DenseInteriorReclaimCursor&&) noexcept=default;
  DenseInteriorReclaimCursor& operator=(DenseInteriorReclaimCursor&&) noexcept=default;
  /// @return Number of retained retirement intervals besides the inline first interval.
  std::size_t additional_retirement_ranges() const noexcept {return additional_retirement_.size();}
 private:
  friend class DenseVolumeBacking;
  std::vector<DenseLogicalRange> ranges_;
  std::weak_ptr<const DenseVolumeBacking> owner_;
  std::optional<std::uint64_t> revision_,next_slot_,retirement_group_;
  DenseLogicalRange first_retirement_{};
  std::vector<DenseLogicalRange> additional_retirement_;
  std::size_t next_range_=0;
  std::uint64_t previous_end_=0,retired_slots_=0;
  std::uint64_t maximum_retirement_slots_,retirement_slots_=0;
};
enum class DenseInteriorReclaimProgress {unavailable,pending,complete};
struct DenseInteriorReclaimStep {
  DenseInteriorReclaimProgress progress=DenseInteriorReclaimProgress::unavailable;
  std::optional<DenseInteriorReclaimQuote> quote;
};
struct DenseSealCandidate {
  std::uint64_t sealed_bytes,staging_bytes;
};

// Run-mapped virtual stream over an exclusively owned ordinary file. The
// owner of the inner filesystem remains responsible for retiring logical
// ranges and preventing reads through any checkpoint that still uses them.
class DenseVolumeBacking final : public NativeVolumeRangeIo, public std::enable_shared_from_this<DenseVolumeBacking> {
 public:
  static std::uint64_t payload_capacity(std::uint64_t backing_bytes) noexcept;
  static bool recognizes(const StoreByteIo&);
  static std::shared_ptr<DenseVolumeBacking> create(std::shared_ptr<StoreByteIo>,
      StoreIdentity volume, std::uint64_t logical_limit, std::uint64_t physical_limit);
  // Managed writers check physical allocation peers through reopen fences.
  // Readers can retain the same observation for a final source check.
  static std::shared_ptr<DenseVolumeBacking> open(std::shared_ptr<StoreByteIo>, bool writable,
      bool retain_authority=false);
  void finish_reopen();
  void verify_read_allocation() const;
  ~DenseVolumeBacking() override;

  // Present for read-only inspection. The status describes the checked
  // allocation metadata at open, including unresolved relocation.
  std::optional<NativePackedAllocationHealth> read_only_allocation_health() const noexcept;

  StoreIdentity volume_identity() const noexcept;
  std::uint64_t logical_limit() const noexcept;
  std::uint64_t extent() const override;
  void read_exact(std::uint64_t, std::span<std::byte>) const override;
  void write_exact(std::uint64_t, std::span<const std::byte>) override;
  void flush() override;
  void admit_write(std::uint64_t) override;
  StoreIoContract contract() const noexcept override;
  bool concurrent_reads_supported() const noexcept override;
  bool supports_reclaimable_ranges() const noexcept override;
  std::uint64_t allocated_extent(std::uint64_t offset, std::uint64_t bytes) const override;
  // Count mapped bytes within an aligned range on a settled allocation map.
  std::uint64_t mapped_bytes(std::uint64_t offset, std::uint64_t bytes) const;
  /// Estimate an unextended dense seal, with or without materializing advice.
  /// @param[in] source Aligned logical range to drop after the replacement is published.
  /// @param[in] advice Disjoint aligned logical range to materialize in the second arm.
  /// @param[in] sealed_bytes Upper bound on the new contiguous base and empty writable tail.
  /// @param[in] staging_bytes Upper bound on candidate bytes while retaining the source.
  /// @param[in] maximum_run_visits Shared count budget for the source and advice ranges, or empty for a full scan if needed.
  /// @return Complete in-memory estimate, or empty during allocation work or when the budget is zero or exhausted.
  std::optional<NativeDenseSealFootprint> estimate_seal_footprint(DenseLogicalRange source,
      DenseLogicalRange advice, std::uint64_t sealed_bytes, std::uint64_t staging_bytes,
      std::optional<std::uint64_t> maximum_run_visits = {}) const;
  /// Project both seal candidates using one settled allocation count.
  /// @param[in] source Aligned logical range to drop after publication.
  /// @param[in] advice Disjoint aligned logical range to materialize in the advice bounds.
  /// @param[in] file File-backed plan geometry, or empty to omit this quote.
  /// @param[in] private_memory Private workspace plan geometry, or empty to omit this quote.
  /// @param[in] maximum_run_visits Work allowed for the allocation count, or empty for a full scan if needed.
  /// @return Complete quotes for supplied plans, or both empty when the count is unavailable.
  NativeDenseSealWorkspaceQuotes estimate_seal_footprints(DenseLogicalRange source, DenseLogicalRange advice,
      std::optional<DenseSealCandidate> file, std::optional<DenseSealCandidate> private_memory,
      std::optional<std::uint64_t> maximum_run_visits) const;
  /// Estimate appends in place and after a copy using the settled allocation map.
  /// @param[in] source Aligned selected image range. The alternate range must be empty and equally sized.
  /// @param[in] append_end Source append position relative to its range.
  /// @param[in] copy_end_bound Upper bound on the alternate image length before foreground writes.
  /// @param[in] protected_growth Upper bound on subsequent protected append bytes.
  /// @param[in] maximum_run_visits Shared budget for counting allocation runs, or empty for a full scan if needed.
  /// @return Complete estimates, or empty for unsettled input, unsupported geometry or exhausted work.
  std::optional<NativeDenseReclaimEstimate> estimate_reclaim(DenseLogicalRange source,std::uint64_t append_end,
      std::uint64_t copy_end_bound,std::uint64_t protected_growth,std::optional<std::uint64_t> maximum_run_visits={}) const;
  /// Price the same logical interval used by the active region's write admission.
  /// @param[in] source Aligned extent reserved for the active image.
  /// @param[in] current_end Current image-region extent relative to its start.
  /// @param[in] required_end Planned image end relative to its start.
  /// @param[in] maximum_run_visits Budget for counting overlapping allocation runs.
  /// @param[in] provider_space Optional absolute file-end ceiling sampled at the current EOF.
  /// @return In-place estimate with the retirement lower bound when available, or empty for an unsettled or unavailable map.
  std::optional<NativeDenseAppendEstimate> estimate_append(DenseLogicalRange source,std::uint64_t current_end,
      std::uint64_t required_end,std::uint64_t maximum_run_visits,
      std::optional<NativeDenseProviderSpace> provider_space={}) const;
  // Fit the append first. The sampling predicate runs under the backing observation lock.
  std::optional<NativeDenseAppendObservation> observe_append(DenseLogicalRange source,std::uint64_t current_end,
      std::uint64_t required_end,std::uint64_t maximum_run_visits,const std::function<bool()>& can_sample) const;
  /// Price interior retirement using the current settled allocator map without provider I/O.
  /// @param[in] ranges Ordered, disjoint, aligned logical ranges supplied by the owning filesystem.
  /// @param[in] maximum_work Shared budget for inspecting input ranges and visiting allocation runs.
  /// @return Reclaimed mapped bytes and the geometry floor after complete packing, or no quote.
  /// The owner must independently establish reachability and revalidate the state before any write.
  std::optional<DenseInteriorReclaimQuote> estimate_interior_reclaim(std::span<const DenseLogicalRange> ranges,
      std::uint64_t maximum_work) const;
  /// Count candidate mappings in bounded steps without reading the provider.
  /// @param[in,out] cursor Owns ordered, disjoint, aligned ranges and their partial count.
  /// @param[in,out] work Remaining allowance for candidate ranges and overlapping mapping runs.
  /// @param[in] maximum_additional_ranges Workspace after charging the original candidate ranges.
  /// @return Complete quote, pending work, or unavailable for stale ownership, unsettled state or invalid ranges.
  /// Discard an unavailable cursor. A pending cursor holds no lock or strong backing reference.
  DenseInteriorReclaimStep advance_interior_reclaim(DenseInteriorReclaimCursor& cursor,std::uint64_t& work,
      std::size_t maximum_additional_ranges=0) const;
  /// Commit the mapped ranges of one directory from a completed and still-current interior census.
  /// @param[in] cursor Checked census belonging to this allocator. The serialized owner must confirm live and durable roots in this turn.
  /// @return Released bytes after two directory fences, unavailable before any write, or failed with the backing fenced.
  NativeDenseInteriorRetirementStep retire_interior_batch(const DenseInteriorReclaimCursor& cursor);
  // A contiguous suffix contained in one mapped run and physical directory.
  std::uint64_t trailing_run_start(std::uint64_t begin, std::uint64_t end) const;
  void admit_range_write(std::uint64_t projected, std::uint64_t additional) override;
  void admit_contiguous_growth(std::uint64_t projected, std::uint64_t begin, std::uint64_t end) override;
  void check_contiguous_growth(std::uint64_t projected, std::uint64_t begin, std::uint64_t end) const;
  void reclaim_range(std::uint64_t offset, std::uint64_t bytes) override;
  NativeDenseFileSpace file_space() const;
  std::optional<NativeDenseProviderSpace> observe_provider_space() const;
  // Observe the settled map and live provider under the same allocator lock.
  // The revision binds only this live allocator and is advisory.
  std::optional<NativeDenseOwnershipBinding> ownership_binding() const;
  std::optional<NativeDenseOwnershipState> observe_ownership_state(NativeDenseOwnershipBinding) const;
  bool tail_work_pending(std::uint64_t budget) const;
  bool tail_shorten_pending(std::uint64_t budget) const;
  bool advance_tail(std::uint64_t budget);

 private:
  struct Impl;
  explicit DenseVolumeBacking(std::unique_ptr<Impl>);
  bool allows_writer() const noexcept override;
  std::unique_ptr<Impl> state_;
};

} // namespace flitzfs::detail
