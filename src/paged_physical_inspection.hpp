#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace flitzfs {
class NativeFilesystemSnapshot;
class NativeFilesystemWriter;
class PagedObjectStoreSnapshot;
class PagedObjectStoreWriter;
class StoreByteIo;
struct NativeVolumeSelection;

namespace detail {

struct PagedPhysicalRecord {
  std::uint64_t object_id, primary, peer;
  std::uint32_t header_bytes, stored_bytes;
  std::uint32_t stream_unit=0;
};

struct PagedPhysicalLayout {
  std::uint64_t root_region_bytes, end;
};
struct PagedReaderOwnership {
  std::uint64_t current=0,superseded=0;
  bool untracked=false;
};

struct PagedPhysicalRoot {
  PagedPhysicalLayout layout;
  std::uint64_t generation, checkpoint;
  bool selected;
};

struct DensePublishedImage {
  const NativeVolumeSelection& selection;
  std::uint64_t logical_begin;
  bool selected;
};

// Diagnostic walk of an independently audited image. Object ID zero denotes
// an index page. Addresses are virtual on a hybrid backing; a zero peer is absent.
class PagedPhysicalInspection final {
 public:
  using Visitor=std::function<void(const PagedPhysicalRecord&)>;
  using RootVisitor=std::function<void(const PagedPhysicalRoot&,const PagedPhysicalRecord&)>;
  using DenseRootVisitor=std::function<void(const DensePublishedImage&,const PagedPhysicalRoot&,const PagedPhysicalRecord&)>;
  using RangeVisitor=std::function<void(std::uint64_t offset,std::uint64_t bytes)>;
  enum class MetadataProgress {unavailable,pending,complete};
  struct MetadataStep {
    MetadataProgress progress=MetadataProgress::unavailable;
    std::optional<PagedPhysicalLayout> layout;
  };
  class MetadataCursor {
   public:
    MetadataCursor() noexcept;
    ~MetadataCursor();
    MetadataCursor(MetadataCursor&&) noexcept;
    MetadataCursor& operator=(MetadataCursor&&) noexcept;
   private:
    friend class PagedPhysicalInspection;
    struct Impl;
    std::unique_ptr<Impl> impl_;
  };
  static PagedPhysicalLayout visit(const NativeFilesystemSnapshot&,const Visitor&);
  static PagedPhysicalLayout visit(const PagedObjectStoreSnapshot&,const Visitor&);
  /// Walk the selected root and any distinct, intact alternate root of a stable ordinary image.
  /// @param[in] snapshot The current selected snapshot on the pinned backing.
  /// @param[in] visitor Receives each checked index page and record, keyed by its published root.
  /// @throws std::runtime_error If the backing, root selection or reachable records fail verification.
  /// Discard observations on failure. The walk supplies no allocator or reclamation authority.
  static void visit_published_roots(const PagedObjectStoreSnapshot& snapshot,const RootVisitor& visitor);
  /// Walk the published paged roots of a stable ordinary indexed image.
  /// @param[in] snapshot The current native snapshot. Hold its backing stable throughout the walk.
  /// @param[in] visitor Receives each checked index page and record, keyed by its published root.
  static void visit_published_roots(const NativeFilesystemSnapshot& snapshot,const RootVisitor& visitor);
  /// Collect the next checked address ranges from a healthy paired checkpoint.
  /// @param[in] writer Ordinary indexed writer on its serialized owner.
  /// @param[in] active Managed image alias owned by that session.
  /// @param[in,out] cursor Caller-owned continuation with no strong image pin.
  /// @param[in,out] work Remaining work for root probes, pages, records and replica segments.
  /// @param[in] visitor Receives each protected segment once across successful turns. Keep the writer serialized throughout the call.
  /// @param[in] allow_current_readers Admit accounted readers of this exact checkpoint.
  /// @return Pending with the cursor retained, complete with the layout, or unavailable with the cursor cleared.
  /// @throws std::exception On failed metadata inspection or visitor failure. Clear accumulated observations on failure.
  /// A completed cursor retains its binding for confirmation. Advancing it starts a new walk.
  /// Payloads are not read and the result grants no reuse authority.
  static MetadataStep advance_paired_metadata(const NativeFilesystemWriter& writer,
      const std::shared_ptr<StoreByteIo>& active,MetadataCursor& cursor,std::uint64_t& work,const RangeVisitor& visitor,
      bool allow_current_readers=false);
  /// Advance the same inspection on the underlying paged writer.
  /// @param[in] writer Ordinary mirrored store writer on its serialized owner.
  /// @param[in] active Managed alias shared by the writer and session.
  /// @param[in,out] cursor Non-owning continuation of this checkpoint's walk.
  /// @param[in,out] work Remaining work for root probes, pages, records and replica segments.
  /// @param[in] visitor Receives protected segments without modifying the writer.
  /// @param[in] allow_current_readers Admit accounted readers of this exact checkpoint.
  /// @return Complete layout, or a status indicating suspension or invalidation.
  static MetadataStep advance_paired_metadata(const PagedObjectStoreWriter& writer,
      const std::shared_ptr<StoreByteIo>& active,MetadataCursor& cursor,std::uint64_t& work,const RangeVisitor& visitor,
      bool allow_current_readers=false);
  /// Confirm a completed walk before publishing a combined advisory estimate.
  /// @param[in] writer Ordinary indexed writer on its serialized owner.
  /// @param[in] active Managed image alias owned by that session.
  /// @param[in] cursor Completed metadata continuation to confirm.
  /// @param[in,out] work Remaining allowance for both roots and their top metadata page.
  /// @param[in] allow_current_readers Admit accounted readers of this exact checkpoint.
  /// @return Complete for a confirmed binding, pending for insufficient work, or unavailable for a stale or degraded source.
  static MetadataProgress confirm_paired_metadata(const NativeFilesystemWriter& writer,
      const std::shared_ptr<StoreByteIo>& active,const MetadataCursor& cursor,std::uint64_t& work,bool allow_current_readers);
  /// @return Fixed allowance required to confirm a paired metadata checkpoint.
  static std::uint64_t paired_confirmation_work() noexcept;
  /// Observe accounted snapshot readers without reading the backing.
  /// @param[in] writer Ordinary indexed writer on its serialized owner.
  /// @param[in] active Managed alias shared by the writer and session.
  /// @return Counts for the checked current generation and any older generation, or empty for an unbound writer.
  static std::optional<PagedReaderOwnership> reader_ownership(const NativeFilesystemWriter& writer,
      const std::shared_ptr<StoreByteIo>& active);
  /// Verify both outer selectors and the published paged roots of their ordinary dense images.
  /// @param[in] backing Closed dense file backing retained under a read inspection lease.
  /// @param[in] visitor Receives each checked record with its enclosing selector and image offset.
  /// Discard observations on failure. Windows in an unselected image can still belong to a durable selector.
  static void visit_dense_volume_roots(std::shared_ptr<StoreByteIo> backing,const DenseRootVisitor& visitor);
  /// Expand a checked record into its exact byte ranges, including every replica segment.
  /// @param[in] record Record received from a physical inspection visitor.
  /// @param[in] visitor Receives the start and length of each contiguous segment.
  static void visit_record_ranges(const PagedPhysicalRecord& record,const RangeVisitor& visitor);
 private:
  static MetadataProgress confirm_paired_metadata(const PagedObjectStoreWriter& writer,
      const std::shared_ptr<StoreByteIo>& active,const MetadataCursor& cursor,std::uint64_t& work,bool allow_current_readers);
  static std::optional<PagedReaderOwnership> reader_ownership(const PagedObjectStoreWriter& writer,
      const std::shared_ptr<StoreByteIo>& active);
  static bool matches_managed_image(const PagedObjectStoreWriter&,const std::shared_ptr<StoreByteIo>&) noexcept;
  static bool owns_paired_metadata(const PagedObjectStoreWriter&,const std::shared_ptr<StoreByteIo>&,bool allow_current_readers);
};

} // namespace detail
} // namespace flitzfs
