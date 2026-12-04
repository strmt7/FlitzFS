#pragma once

#include <cstdint>
#include <functional>
#include <memory>

namespace flitzfs {
class NativeFilesystemSnapshot;
class PagedObjectStoreSnapshot;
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
  /// Verify both outer selectors and the published paged roots of their ordinary dense images.
  /// @param[in] backing Closed dense file backing retained under a read inspection lease.
  /// @param[in] visitor Receives each checked record with its enclosing selector and image offset.
  /// Discard observations on failure. Windows in an unselected image can still belong to a durable selector.
  static void visit_dense_volume_roots(std::shared_ptr<StoreByteIo> backing,const DenseRootVisitor& visitor);
  /// Expand a checked record into its exact byte ranges, including every replica segment.
  /// @param[in] record Record received from a physical inspection visitor.
  /// @param[in] visitor Receives the start and length of each contiguous segment.
  static void visit_record_ranges(const PagedPhysicalRecord& record,const RangeVisitor& visitor);
};

} // namespace detail
} // namespace flitzfs
