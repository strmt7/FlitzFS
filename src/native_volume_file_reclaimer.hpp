#pragma once
#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/native_hybrid_backing.hpp"

namespace flitzfs::detail {

// The last image owner may release its pin outside the storage control thread.
// Waking the controller performs no storage I/O.
class NativeVolumeRangeWake {
 public:
  virtual ~NativeVolumeRangeWake()=default;
  virtual void signal() noexcept=0;
};

// Private workspace for an unselected build. All retained pages belong to
// this lease. The selected base and tail never retain its store.
class NativeSealScratch {
 public:
  virtual ~NativeSealScratch()=default;
  virtual const std::shared_ptr<StoreByteIo>& store() const noexcept=0;
  virtual bool retire_step()=0; // A bounded release after all build references retire.
};

// The two image aliases and the selector refer to one exclusive backing.
// Engine snapshots pin the exact Region that was active when they opened.
class NativeVolumeFileReclaimer final {
 public:
  NativeVolumeFileReclaimer(std::shared_ptr<StoreByteIo> head,
      std::shared_ptr<NativeVolumeFile::Region> active,
      std::shared_ptr<NativeVolumeFile::Region> spare,bool recover_spare,
      std::shared_ptr<NativeVolumeFile::CatalogRanges> catalog);
  bool pending(const NativeFileSession&,NativeVolumeReclaimMode,std::uint64_t private_workspace_bytes) const;
  bool inactive_image_retirement_ready() const noexcept {
    return phase_==Phase::retiring && !scratch_ && spare_.use_count()==1;
  }
  std::optional<NativeDenseFileSpace> dense_file_space() const;
  std::optional<NativeDenseProviderSpace> observe_dense_provider_space() const;
  std::optional<NativeDenseOwnershipBinding> dense_ownership_binding(const NativeVolumeHeadInfo&,
      const std::shared_ptr<StoreByteIo>&,NativeDenseInteriorSource) const;
  std::optional<NativeDenseOwnershipState> observe_dense_ownership_state(const NativeVolumeHeadInfo&,
      const std::shared_ptr<StoreByteIo>&,NativeDenseInteriorSource,NativeDenseOwnershipBinding) const;
  NativeDenseSealWorkspaceQuotes compare_dense_seal_workspaces(const NativeFileSession&,bool include_file,
      std::uint64_t private_workspace_bytes,std::optional<std::uint64_t> maximum_run_visits) const;
  std::optional<NativeDenseReclaimEstimate> estimate_dense_reclaim(std::uint64_t append_end,
      std::uint64_t copy_end_bound,std::uint32_t source_unit,std::uint64_t protected_growth,
      std::optional<std::uint64_t> maximum_run_visits) const;
  /// Price a checkpoint-validated append in the active dense region without provider I/O.
  /// @param[in] demand Refused append plan for the current writer.
  /// @param[in] maximum_run_visits Budget for counting allocation runs.
  /// @param[in] provider_space Optional ceiling and its associated physical EOF.
  /// @return Configured-capacity estimate and optional retirement lower bound, or empty when the active map cannot be priced.
  std::optional<NativeDenseAppendEstimate> estimate_dense_append(const PagedStoreAppendDemand& demand,
      std::uint64_t maximum_run_visits,std::optional<NativeDenseProviderSpace> provider_space) const;
  std::optional<NativeDenseAppendObservation> observe_dense_append(const PagedStoreAppendDemand& demand,
      std::uint64_t maximum_run_visits,const std::function<bool()>& can_sample) const;
  std::optional<NativeDenseInteriorEstimate> estimate_dense_interior_reclaim(const NativeFilesystemWriter&,
      const NativeVolumeHeadInfo&,const std::shared_ptr<StoreByteIo>&,NativeDenseInteriorSource,std::uint64_t work) const;
  NativeDenseInteriorStep advance_dense_interior_reclaim(const NativeFilesystemWriter&,const NativeVolumeHeadInfo&,
      const std::shared_ptr<StoreByteIo>&,NativeDenseInteriorSource,NativeDenseInteriorScan&,
      std::uint64_t maximum_work,std::size_t maximum_intervals,bool allow_current_readers) const;
  NativeDenseInteriorRetirementStep advance_dense_interior_retirement(const NativeFilesystemWriter&,
      const NativeVolumeHeadInfo&,const std::shared_ptr<StoreByteIo>&,NativeDenseInteriorSource,NativeDenseInteriorScan&,
      std::uint64_t maximum_work,std::size_t maximum_intervals,std::uint64_t maximum_retired_units) const;
  std::optional<NativeDenseReaderOwnership> observe_dense_reader_ownership(const NativeFilesystemWriter&,
      const std::shared_ptr<StoreByteIo>&,NativeDenseInteriorSource) const;
  bool seal_preparation_pending(const NativeFileSession&) const noexcept;
  std::uint64_t projected_seal_writes(const NativeVolumeSelection&,const NativeFilesystemWriter&) const noexcept;
  bool cold_target_available() const noexcept {return phase_==Phase::idle && spare_.use_count()==1;}
  void bind_wake(const std::shared_ptr<NativeVolumeRangeWake>&) noexcept;
  NativeVolumeReclaimStep advance(NativeFileSession&,const std::function<StoreIdentity()>&,NativeVolumeReclaimMode,
      NativeSealScratchOffer);
  bool shed_scratch(std::uint64_t retained_bytes) noexcept;
  void cancel(NativeFileSession&) noexcept;
  NativeStartupRepairImage startup_repair_image(const NativeVolumeHeadInfo&,const std::function<StoreIdentity()>&);
  void adopt_startup_repair(const NativeVolumeSelection& original,const NativeVolumeSelection& repaired);
  void settle_recovery(std::uint64_t previous_epoch,const NativeVolumeSelection& selected);

 private:
  friend struct NativeVolumeFile::Regions;
  enum class Phase {idle,copying,ready,retiring,uncertain,failed};
  struct SealPlan {std::uint64_t workspace,staging,backing,writes,sealed;};
  struct SealPlans {
    std::optional<SealPlan> file,private_memory;
    bool available() const noexcept {return file || private_memory;}
  };
  enum class ImageWorkKind {none,ongoing,reclaim,cold};
  struct ImageWork {
    ImageWorkKind kind=ImageWorkKind::none;
    std::uint64_t repair_generation=0,obsolete_bytes=0;
    bool cold_copy_funded=false;
    SealPlans seal{};
  };
  ImageWork image_work(const NativeFileSession&,bool allow_cold,std::uint64_t private_workspace_bytes=0) const;
  std::optional<std::uint64_t> dense_append_end(const PagedStoreAppendDemand&) const;
  bool dense_work_pending(const NativeFileSession&,NativeVolumeReclaimMode) const;
  bool dense_interior_source_ready(const NativeFilesystemWriter&,const std::shared_ptr<StoreByteIo>&) const;
  NativeDenseInteriorStep advance_dense_interior_scan(const NativeFilesystemWriter&,const NativeVolumeHeadInfo&,
      const std::shared_ptr<StoreByteIo>&,NativeDenseInteriorSource,NativeDenseInteriorScan&,
      std::uint64_t maximum_work,std::size_t maximum_intervals,bool allow_current_readers,
      std::uint64_t maximum_retired_units,NativeDenseInteriorScan* confirmed) const;
  std::optional<SealPlan> seal_plan(const NativeVolumeSelection&,std::uint64_t packed_end_bound,
      std::uint64_t private_workspace_bytes=0) const noexcept;
  SealPlans seal_plans(const NativeFileSession&,bool include_file,std::uint64_t private_workspace_bytes) const;
  SealPlans funded_seal_plans(const NativeFileSession&,std::uint64_t private_workspace_bytes) const;
  NativeVolumeReclaimProgress begin_seal(NativeFileSession&,const std::function<StoreIdentity()>&,
      const SealPlans&,NativeSealScratchOffer,StoreCompressionOptions);
  NativeVolumeReclaimStep advance_seal(NativeFileSession&);
  void check_inactive(const NativeVolumeHeadInfo&) const;
  NativeVolumeReclaimProgress retire(const NativeVolumeHeadInfo&);
  NativeVolumeReclaimProgress advance_dense(const NativeVolumeHeadInfo&);
  void adopt_selection() noexcept;
  void discard_seal() noexcept;
  void abandon(NativeFileSession&) noexcept;
  void retire_scratch();
  std::shared_ptr<StoreByteIo> head_;
  std::shared_ptr<NativeVolumeFile::Region> active_,spare_;
  std::shared_ptr<NativeVolumeFile::CatalogRanges> catalog_;
  std::unique_ptr<NativeSealScratch> scratch_;
  std::optional<NativeHybridBacking::Build> seal_;
  std::shared_ptr<NativeVolumeFile::Region> workspace_;
  std::uint64_t base_bytes_=0,scratch_bytes_=0;
  Phase phase_;
  std::uint64_t attempted_obsolete_=0,abandoned_bytes_=0,attempted_repair_=0;
  bool packed_copy_attempted_=false;
};

} // namespace flitzfs::detail
