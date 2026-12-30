#pragma once
#include "flitzfs/paged_store.hpp"
#include <compare>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace flitzfs { struct NativeIndexedAppend; }

namespace flitzfs::detail {

// Reserved in the new indexed namespace. Existing namespace layouts have
// separate object-domain rules and do not admit this index.
inline constexpr std::uint64_t kNativeNameIndexObject = 3ULL << 61;
inline constexpr std::uint64_t kNativeIndexedInodeLimit = 1ULL << 61;
inline constexpr std::uint64_t kNativeIndexedDataObject = 1ULL << 61;
enum class NativeIndexKind : std::uint32_t { names=1, names_and_extents=2, names_extents_and_references=3 };

struct NativeNameKey {
  std::uint64_t parent = 0;
  std::string name;
  auto operator<=>(const NativeNameKey&) const = default;
};
struct NativeNameEntry {
  NativeNameKey key;
  std::uint64_t value = 0;
  bool operator==(const NativeNameEntry&) const = default;
};
struct NativeNameEdit {
  NativeNameKey key;
  std::optional<std::uint64_t> expected;
  std::optional<std::uint64_t> replacement;
};
struct NativeNameIndexRoot {
  std::uint64_t page = 0, next_page = 1, entries = 0;
  std::uint32_t height = 0;
  NativeIndexKind kind=NativeIndexKind::names;
};
NativeNameKey native_extent_key(std::uint64_t inode,std::uint64_t block);
std::uint64_t native_extent_block(std::string_view key);
NativeNameKey native_group_reference_key(std::uint64_t base,std::uint64_t member);

// Checked ordered names in one immutable paged-store snapshot. Borrow the
// snapshot on its control thread. Names supplied here are already canonical;
// Windows name policy and inode/parent consistency belong to the namespace.
class NativeNameIndex final {
  struct AuditPages;
  class QueryReader;
 public:
  class AuditScope final {
   public:
    ~AuditScope();
    AuditScope(const AuditScope&) = delete;
    AuditScope& operator=(const AuditScope&) = delete;
   private:
    friend class NativeNameIndex;
    explicit AuditScope(const NativeNameIndex&);
    const NativeNameIndex& owner_;
    AuditPages* previous_;
    std::unique_ptr<AuditPages> pages_;
  };
  explicit NativeNameIndex(const PagedObjectStoreSnapshot&);
  NativeNameIndex(PagedObjectStoreSnapshot&&) = delete;
  NativeNameIndex(const NativeNameIndex&) noexcept;
  NativeNameIndex& operator=(const NativeNameIndex&) = delete;
  // One immutable audit phase. The independent mirror walk reads backing data
  // directly, including when it verifies pages cached in this scope.
  AuditScope scoped_audit() const;
  std::optional<std::uint64_t> find(const NativeNameKey&) const;
  std::vector<NativeNameEntry> list(std::uint64_t parent, std::string_view after,
      std::size_t maximum,bool* more=nullptr) const;
  // Walk in key order and report the end of the current consecutive inode
  // run. The name view remains valid during nested queries and directory walks.
  void visit_directory(std::uint64_t parent,
      const std::function<void(std::string_view,std::uint64_t,std::uint64_t)>& visit) const;
  std::optional<NativeNameEntry> next_extent(const std::optional<NativeNameKey>& after) const;
  std::uint64_t extent_count(std::uint64_t inode) const;
  std::uint64_t group_reference_count(std::uint64_t base) const;
  // Return old pages an insertion after all existing parents may replace.
  std::optional<std::vector<std::uint64_t>> append_frontier(std::uint64_t parent) const;
  std::uint64_t size() const noexcept { return root_.entries; }
  NativeIndexKind kind() const noexcept { return root_.kind; }
  // Verify the reachable tree, then account for each stored page during a
  // complete object walk. The caller requires a zero remainder at the end.
  std::uint64_t verify_reachable_pages() const;
  void account_verified_page(std::uint64_t id,std::uint64_t& remaining) const;
  void verify_all() const;
  // Check a changed page's route and report its leaf bindings or child links.
  // The root record contributes the incoming link to the tree's top page.
  void audit_changed_page(std::uint64_t id,std::span<const std::byte>,
      const std::function<void(const NativeNameKey&,std::uint64_t)>& visit_entry,
      const std::function<void(std::uint64_t)>& visit_child) const;

  // Initialize the reserved object domain in a new namespace.
  static PagedStoreInfo initialize(PagedObjectStoreWriter&,
      std::vector<StoreMutation> accompanying = {},NativeIndexKind kind=NativeIndexKind::names);
  // Compare each name with its expected binding, then publish the name edits
  // and the caller's owned inode/data records together. An absent expected
  // binding requires an unused name. An absent replacement erases a name.
  // An empty edit list publishes only the staged object records. On success,
  // append receives the components and native name-index bytes of that span.
  static PagedStoreInfo commit(PagedObjectStoreWriter&, std::span<const NativeNameEdit>,
      std::vector<StoreMutation> accompanying = {},NativeIndexedAppend* append=nullptr,
      const PagedStoreAppendProjection* retained_projection=nullptr);
  // Narrow transaction-local alternative: exact raw writer, old mirror pair
  // verification, and two complete pre-publication append prices.
  static bool raw_retention_available(const PagedObjectStoreWriter&,const PagedObjectStoreSnapshot&) noexcept;
  static void require_retained_group_copies(const PagedObjectStoreSnapshot&,std::uint64_t object,
      std::uint64_t generation,std::size_t maximum_decoded);
  static std::array<PagedStoreAppendProjection,2> price_raw_retention(const PagedObjectStoreWriter&,
      const PagedObjectStoreSnapshot&,std::span<const StoreMutation> stock,
      std::span<const StoreMutation> alternative);
  // Prepare the identical COW mutations for size comparison before publication.
  // The caller may promote an existing mixed index when publishing a grouped root.
  static std::vector<StoreMutation> prepare_commit(const PagedObjectStoreSnapshot&,
      std::span<const NativeNameEdit>,std::vector<StoreMutation>,bool promote_references=false);

 private:
  std::span<const std::byte> query_page(std::uint64_t,std::vector<std::byte>& scratch) const;
  std::uint64_t count_parent(std::uint64_t parent) const;
  const PagedObjectStoreSnapshot& store_;
  NativeNameIndexRoot root_;
  mutable AuditPages* audit_pages_=nullptr;
};

} // namespace flitzfs::detail
