#pragma once

#include <cstdint>
#include <functional>

namespace flitzfs {
class NativeFilesystemSnapshot;
class PagedObjectStoreSnapshot;

namespace detail {

struct PagedPhysicalRecord {
  std::uint64_t object_id, primary, peer;
  std::uint32_t header_bytes, stored_bytes;
};

struct PagedPhysicalLayout {
  std::uint64_t root_region_bytes, end;
};

// Diagnostic walk of an independently audited image. Object ID zero denotes
// an index page. Addresses are virtual on a hybrid backing; a zero peer is absent.
class PagedPhysicalInspection final {
 public:
  using Visitor=std::function<void(const PagedPhysicalRecord&)>;
  static PagedPhysicalLayout visit(const NativeFilesystemSnapshot&,const Visitor&);
  static PagedPhysicalLayout visit(const PagedObjectStoreSnapshot&,const Visitor&);
};

} // namespace detail
} // namespace flitzfs
