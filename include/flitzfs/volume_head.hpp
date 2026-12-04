#pragma once
#include "flitzfs/native_filesystem.hpp"
#include <functional>
namespace flitzfs {
namespace detail { class NativeVolumeFileReclaimer; }
// Experimental custom-backend control record. No path/mount/worker/deletion API.
inline constexpr std::uint64_t kVolumeHeadBytes=2*kStoreCommitUnit;
enum class NativeVolumeHeadLayout {legacy,compact};
enum class NativeVolumePlacement {external, paired_file_ranges, paired_file_catalog_ranges};
constexpr bool paired_volume_file(NativeVolumePlacement placement) noexcept {
  return placement==NativeVolumePlacement::paired_file_ranges ||
      placement==NativeVolumePlacement::paired_file_catalog_ranges;
}
// Selected image geometry inside one owned paired file range. The tail starts
// at base_bytes and overlays the writable roots and bytes after indexed_end.
struct NativePairedSealedRange {
  std::uint64_t base_bytes=0,indexed_end=0;
  std::uint32_t tail_slot_bytes=kStoreCommitUnit;
  /// @return Combined byte length of the four writable tail slots.
  std::uint64_t tail_prefix_bytes() const noexcept {return 4ULL*tail_slot_bytes;}
  bool operator==(const NativePairedSealedRange&) const = default;
};
struct NativeVolumeSelection {
  StoreIdentity volume_identity{},image_identity{},parent_identity{};
  std::uint64_t epoch=0,minimum_checkpoint=0,namespace_sequence=0,parent_checkpoint=0;
  NativeImageStorage storage{};
  NativeVolumePlacement placement=NativeVolumePlacement::external;
  std::optional<NativePairedSealedRange> sealed_range;
  bool operator==(const NativeVolumeSelection&) const = default;
};
struct NativeVolumeHeadInfo {NativeVolumeSelection selection;bool degraded=false;};
/// Maps an immutable image identity to its backing for a selector open.
using NativeVolumeImageResolver=std::function<std::shared_ptr<StoreByteIo>(const StoreIdentity&)>;
class NativeVolumeHeadView final {
 public:
  /// Read the checked selector without opening its selected image.
  /// A single readable and valid slot is reported as degraded.
  /// @param[in] head Backing for both selector slots.
  /// @param[in] expected_volume Required identity, or an empty value for bootstrap. Intact peers must agree.
  /// @return The selected identity, placement and checkpoint floors, with selector health.
  /// @throws NativeFsError If no slot can be verified or intact slots conflict.
  static NativeVolumeHeadInfo inspect_selector(const StoreByteIo& head,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  /// Verify the selected image and retain it in a read-only view.
  /// Verify the surviving slot's image if its peer cannot be read.
  /// @param[in] head Backing that holds the current selector.
  /// @param[in] expected_volume Identity the selector must match.
  /// @param[in] resolve Immutable mapping from image IDs to their backing.
  /// @return The selector and its independently verified image.
  /// @throws NativeFsError If selector admission, image binding or verification fails.
  static NativeVolumeHeadView open(std::shared_ptr<StoreByteIo> head,StoreIdentity expected_volume,
      const NativeVolumeImageResolver& resolve);
  /// Verify the selected indexed image for read-only inspection of unresolved lifetimes.
  /// Verify the surviving slot's image if its peer cannot be read.
  /// @param[in] head Backing that holds the current selector.
  /// @param[in] expected_volume Identity the selector must match.
  /// @param[in] resolve Immutable mapping from image IDs to their backing.
  /// @return A view that retains the independently verified indexed image.
  /// @throws NativeFsError If the image kind, binding or verification fails.
  static NativeVolumeHeadView open_indexed_recovery(std::shared_ptr<StoreByteIo> head,
      StoreIdentity expected_volume,const NativeVolumeImageResolver& resolve);
  /// Take ownership of a verified view.
  /// @param[in,out] other Verified view whose ownership is transferred.
  NativeVolumeHeadView(NativeVolumeHeadView&& other) noexcept;
  /// Replace the current view with another verified selection.
  /// @param[in,out] other Source view whose ownership is transferred.
  /// @return This view after the transfer.
  NativeVolumeHeadView& operator=(NativeVolumeHeadView&& other) noexcept;
  /// Release the retained image view.
  ~NativeVolumeHeadView();
  /// @return The checked selector, or default information from a moved-from view.
  NativeVolumeHeadInfo info() const noexcept;
  /// @return Borrowed snapshot that remains valid while this view owns it.
  /// @throws NativeFsError If the view has been moved from.
  const NativeFilesystemSnapshot& filesystem() const;
 private:
  friend class NativeFileSession;
  friend class NativeVolumeHeadWriter;
  friend class NativeVolumeFile;
  friend class detail::NativeVolumeFileReclaimer;
  friend class detail::PagedPhysicalInspection;
  void admit_writable_provider(const StoreByteIo&) const;
  static NativeVolumeHeadInfo inspect_selector_impl(const StoreByteIo&,std::optional<StoreIdentity>,
      bool allow_unreadable_peer,std::optional<NativeVolumeSelection>* alternate=nullptr);
  // Reclamation requires both complete slots to match the retained selection.
  static void verify_paired_file_selection(const StoreByteIo&,const NativeVolumeSelection&);
  static NativeFilesystemSnapshot open_bound_image(const NativeVolumeSelection&,std::shared_ptr<StoreByteIo>,
      bool indexed_recovery,std::uint64_t* revision=nullptr);
  static NativeVolumeHeadView open_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,
      const NativeVolumeImageResolver&,bool indexed_recovery,bool allow_unreadable_peer,
      const detail::IndexedReopenAdmission& admission={});
  struct Impl;explicit NativeVolumeHeadView(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
class NativeVolumeHeadWriter final {
 public:
  /// Publish and own the initial selector under the provider's exclusive volume control.
  /// Creation fences the source through its backing. Provider I/O exceptions can propagate.
  /// @param[in,out] empty_head New empty backing that receives the selector slots.
  /// @param[in] volume_identity Stable identity of the volume.
  /// @param[in] source Durable, quiescent native image to select.
  /// @param[in] placement Location of the selected image relative to the selector.
  /// @param[in] layout Selector slot encoding supported by the backing.
  /// @return The writer holding the head lease and the initial selection.
  /// @throws NativeFsError If FlitzFS rejects the layout, backing or image binding.
  static NativeVolumeHeadWriter create(std::shared_ptr<StoreByteIo> empty_head,
      StoreIdentity volume_identity,const NativeFilesystemSnapshot& source,
      NativeVolumePlacement placement=NativeVolumePlacement::external,
      NativeVolumeHeadLayout layout=NativeVolumeHeadLayout::legacy);
  /// Resume the exact selected epoch after previous owner retirement under provider-wide exclusive control.
  /// Resume fences the selected image through its backing. Provider I/O exceptions can propagate.
  /// @param[in,out] head Current selector backing, eligible for selected-head repair.
  /// @param[in] volume_identity Required identity of the volume.
  /// @param[in] expected_epoch Handoff epoch previously observed on the selector.
  /// @param[in] selected_image Verified image selected at that epoch.
  /// @return The resumed writer holding the head lease.
  /// @throws NativeFsError If FlitzFS rejects the selection, backing or image binding.
  static NativeVolumeHeadWriter resume(std::shared_ptr<StoreByteIo> head,
      StoreIdentity volume_identity,std::uint64_t expected_epoch,
      const NativeFilesystemSnapshot& selected_image);
  /// Take ownership of another writer's selector lease.
  /// @param[in,out] other Writer whose selector lease is transferred.
  NativeVolumeHeadWriter(NativeVolumeHeadWriter&& other) noexcept;
  /// Release the current writer and take ownership from another writer.
  /// @param[in,out] other Source of the head lease.
  /// @return This writer after the transfer.
  NativeVolumeHeadWriter& operator=(NativeVolumeHeadWriter&& other) noexcept;
  /// Release the writer and its selector lease.
  ~NativeVolumeHeadWriter();
  /// Publish a distinct, verified compacted image after fencing the target and both selector slots.
  /// The caller retains both images for recovery and retirement.
  /// @param[in] source Current quiescent image. Publication reads its backing.
  /// @param[in] target Independently verified compacted image whose backing is flushed.
  /// @return The new durable selection and handoff epoch.
  /// @throws NativeFsError If admission, comparison, fencing or publication fails.
  NativeVolumeHeadInfo publish_compacted(const NativeFilesystemSnapshot& source,
      const NativeFilesystemSnapshot& target);
  /// @return The last published selection, or degraded information from an unavailable writer.
  NativeVolumeHeadInfo info() const noexcept;
  /// @return Whether this writer is unable to continue publication.
  bool poisoned() const noexcept;
 private:
  friend class NativeFileSession;
  std::uint64_t occupied_bytes() const noexcept;
  static NativeVolumeHeadWriter resume_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,
      std::uint64_t,const NativeFilesystemSnapshot&,bool closed_indexed);
  struct IndexedReopen;
  static std::optional<IndexedReopen> retain_indexed_reopen(std::shared_ptr<StoreByteIo>,
      const NativeVolumeHeadView& audited,StoreCompressionOptions);
  NativeVolumeHeadInfo publish_compacted_impl(const NativeFilesystemSnapshot&,
      const NativeFilesystemSnapshot&,bool closed_indexed);
  // Only an owned, completed indexed rewrite can reach this path. Both image
  // writer leases remain held by the session until selection is known.
  NativeVolumeHeadInfo publish_indexed_rebuild(const NativeFilesystemSnapshot& source,
      const NativeFilesystemSnapshot& verified_target,std::optional<NativePairedSealedRange>);
  struct Impl;explicit NativeVolumeHeadWriter(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};

struct NativeVolumeHeadWriter::IndexedReopen {
  NativeVolumeHeadWriter head;
  NativeFilesystemWriter image;
};
} // namespace flitzfs
