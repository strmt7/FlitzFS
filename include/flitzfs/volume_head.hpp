#pragma once
#include "flitzfs/native_filesystem.hpp"
#include <functional>
namespace flitzfs {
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
using NativeVolumeImageResolver=std::function<std::shared_ptr<StoreByteIo>(const StoreIdentity&)>;
class NativeVolumeHeadView final {
 public:
  // Read the checked selector alone. Without an expected identity at
  // bootstrap, intact peers still have to agree on the volume identity.
  static NativeVolumeHeadInfo inspect_selector(const StoreByteIo& head,
      std::optional<StoreIdentity> expected_volume=std::nullopt);
  // Resolver must own an immutable, globally unambiguous image-ID mapping.
  // The view owns its independently verified native image; never falls back.
  static NativeVolumeHeadView open(std::shared_ptr<StoreByteIo> head,StoreIdentity expected_volume,
      const NativeVolumeImageResolver&);
  // Read and scrub the selected indexed image, including unresolved lifetimes.
  // This grants no permission to discard old contexts or modify the backing.
  static NativeVolumeHeadView open_indexed_recovery(std::shared_ptr<StoreByteIo> head,
      StoreIdentity expected_volume,const NativeVolumeImageResolver&);
  NativeVolumeHeadView(NativeVolumeHeadView&&) noexcept;
  NativeVolumeHeadView& operator=(NativeVolumeHeadView&&) noexcept;
  ~NativeVolumeHeadView();
  NativeVolumeHeadInfo info() const noexcept;
  const NativeFilesystemSnapshot& filesystem() const;
 private:
  friend class NativeFileSession;
  friend class NativeVolumeHeadWriter;
  friend class NativeVolumeFile;
  void admit_writable_provider(const StoreByteIo&) const;
  static NativeFilesystemSnapshot open_bound_image(const NativeVolumeSelection&,std::shared_ptr<StoreByteIo>,
      bool indexed_recovery,std::uint64_t* revision=nullptr);
  static NativeVolumeHeadView open_impl(std::shared_ptr<StoreByteIo>,StoreIdentity,
      const NativeVolumeImageResolver&,bool indexed_recovery,const detail::IndexedReopenAdmission& admission={});
  struct Impl;explicit NativeVolumeHeadView(std::unique_ptr<Impl>) noexcept;
  std::unique_ptr<Impl> impl_;
};
class NativeVolumeHeadWriter final {
 public:
  // NEW empty head; source image must already be durable and quiescent.
  // A per-instance head lease is NOT global volume/provider authentication.
  static NativeVolumeHeadWriter create(std::shared_ptr<StoreByteIo> empty_head,
      StoreIdentity volume_identity,const NativeFilesystemSnapshot& source,
      NativeVolumePlacement placement=NativeVolumePlacement::external,
      NativeVolumeHeadLayout layout=NativeVolumeHeadLayout::legacy);
  // Exact epoch lease, actual old owner retirement and provider-wide exclusive
  // control required. Repair only this selected head, never an older image.
  static NativeVolumeHeadWriter resume(std::shared_ptr<StoreByteIo> head,
      StoreIdentity volume_identity,std::uint64_t expected_epoch,
      const NativeFilesystemSnapshot& selected_image);
  NativeVolumeHeadWriter(NativeVolumeHeadWriter&&) noexcept;
  NativeVolumeHeadWriter& operator=(NativeVolumeHeadWriter&&) noexcept;
  ~NativeVolumeHeadWriter();
  // Independently compare a current quiescent source and NEW compacted target.
  // Flush target BEFORE two separately flushed head publications. No source
  // writes, deletion, name replacement, same-ID fork or automatic retry.
  NativeVolumeHeadInfo publish_compacted(const NativeFilesystemSnapshot& source,
      const NativeFilesystemSnapshot& target);
  NativeVolumeHeadInfo info() const noexcept;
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
