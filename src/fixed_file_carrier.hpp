#pragma once

#include "flitzfs/native_session.hpp"
#include "record_digest.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace flitzfs {
struct NativeMaintenanceObservation;
}

namespace flitzfs::detail {

// Fixed-length, single-file carrier over the existing mirrored native image.
// The caller separately admits exclusive backing, physical worst-case capacity,
// a current image/namespace checkpoint, and a validated virtual-disk trailer.
// This is not a VHD parser, OS share/access check, mount, or provider activation.
struct FixedCarrierBinding {
  StoreIdentity image{};
  std::uint64_t inode = 0;
  std::uint64_t sequence = 0;
  std::uint64_t generation = 0;
  std::uint64_t data_bytes = 0;
  std::array<std::byte, 512> trailer{};
};

// Source identity is independently admitted by the caller, not derived from
// a path or asserted by the backing. Digest is the ordinary, unkeyed BLAKE3
// of the complete fixed seed (payload and opaque trailer), not authentication.
struct FixedCarrierSeedBinding {
  StoreIdentity source{};
  std::uint64_t revision = 0;
  std::uint64_t data_bytes = 0;
  std::array<std::byte, 512> trailer{};
  Digest digest{};
};

struct FixedCarrierProvisionReceipt {
  FixedCarrierBinding accepted;
  StoreIdentity source{};
  std::uint64_t source_revision = 0;
  Digest seed_digest{};
};

// An explicitly detached recovery export is never a premium entitlement.
// These are separate caller-qualified owner and held backing identity
// tokens, not paths, native handles, proof of physical distinctness or
// authentication. The controller must keep the actual full identities and
// source immutability, target exclusivity and retirement independently.
struct FixedCarrierSeedExportAuthority {
  StoreIdentity source_owner{}, target_owner{};
  Digest source_backing{}, target_backing{};
  std::uint64_t source_extent=0, source_revision=0, target_capacity=0;
  Digest logical_digest{};
};
enum class FixedCarrierSeedExportState { fresh, pending_cold, verified, held };
enum class FixedCarrierSeedExportFailure {
  none, target_authority, source_preflight, capacity, transfer, barrier,
  source_repeat, cold_authority, cold_verify
};
struct FixedCarrierSeedExportReceipt {
  FixedCarrierBinding accepted;
  FixedCarrierSeedExportAuthority authority;
  Digest source_backing_digest{};
  std::uint64_t target_extent=0, cold_revision=0;
};
// Internal raw export writer lease only. It admits the same existing
// StoreByteIo process-local writer exclusion; it does not open/close an OS
// file, assert physical durability or transfer external target authority.
// Also used by the maintained synthetic active-lease refusal fixture.
class FixedCarrierSeedExportWriter final {
 public:
  explicit FixedCarrierSeedExportWriter(std::shared_ptr<StoreByteIo> target);
  FixedCarrierSeedExportWriter(const FixedCarrierSeedExportWriter&)=delete;
  FixedCarrierSeedExportWriter& operator=(const FixedCarrierSeedExportWriter&)=delete;
  FixedCarrierSeedExportWriter(FixedCarrierSeedExportWriter&&)=delete;
  FixedCarrierSeedExportWriter& operator=(FixedCarrierSeedExportWriter&&)=delete;
  ~FixedCarrierSeedExportWriter()noexcept;
 private:
  const std::shared_ptr<StoreByteIo> target_;
};


// Caller-owned, non-reentrant collector for actual serialized maintenance
// opportunities. It must supply a fresh observation and its observation-time
// clock or decline. The fixture uses explicitly modeled observations instead;
// this is not authentication, real OS idle time, or a memory reservation.
struct FixedCarrierGroupOpportunity {
  void* context = nullptr;
  bool (*next)(void*, NativeMaintenanceObservation&, std::uint64_t&) = nullptr;
};

struct FixedCarrierGroupedCopyReceipt {
  FixedCarrierBinding accepted;
  Digest source_backing_digest{};
  Digest logical_digest{};
  std::uint64_t source_extent = 0;
  std::uint64_t baseline_extent = 0;
  std::uint64_t staged_extent = 0;
  std::uint64_t compacted_extent = 0;
  std::uint64_t published_groups = 0;
  std::uint64_t minimum_compacted_bytes_saved = 0;
  std::size_t grouped_members = 0;
  std::size_t grouped_bases = 0;
};

struct FixedCarrierReceipt {
  std::uint64_t inode = 0;
  std::uint64_t sequence = 0;
  std::uint64_t generation = 0;
  std::uint64_t checkpoint_generation = 0;
  std::uint32_t transferred = 0;
  bool operator==(const FixedCarrierReceipt&) const = default;
};

class FixedFileCarrier final {
 public:
  static constexpr std::uint64_t trailer_bytes = 512;
  static constexpr std::uint64_t minimum_data_bytes = 4ULL * 1024 * 1024;
  static constexpr std::uint32_t maximum_read_bytes = kNativeMaxReadBytes;
  static constexpr std::uint32_t maximum_write_bytes = kStoreMaxTransactionBytes;

  // Takes the only control owner of an existing admitted native session.
  // A refused binding consumes the transferred session without publishing
  // a replacement or attempting any recovery. No pathname or handle escapes.
  FixedFileCarrier(NativeFileSession session, std::string_view path, FixedCarrierBinding binding)
      : session_(std::move(session)), binding_(std::move(binding)) {
    if (!valid_binding(path, binding_) || session_.stats().contexts != 0 || session_.poisoned()) {
      throw std::invalid_argument("fixed carrier binding");
    }
    try {
      const auto snapshot = session_.snapshot();
      const auto storage = snapshot.storage_info();
      if (snapshot.identity() != binding_.image ||
          snapshot.image_storage().kind != NativeImageKind::indexed_paged ||
          snapshot.sequence() != binding_.sequence || storage.generation != binding_.generation ||
          !healthy(storage)) {
        throw std::invalid_argument("fixed carrier checkpoint");
      }
      const auto declared = snapshot.stat(path);
      if (declared.inode != binding_.inode || declared.directory ||
          declared.path != path || declared.logical_bytes != size()) {
        throw std::invalid_argument("fixed carrier file");
      }
      handle_ = session_.open(path, {true, true, false}, NativeOpenKind::file);
      const auto state = session_.info(handle_);
      if (state.info.inode != binding_.inode || state.info.logical_bytes != size() ||
          state.info.directory || state.delete_pending || state.unlinked ||
          state.info.path != path) {
        throw std::invalid_argument("fixed carrier context");
      }
      const auto footer = session_.read(handle_, binding_.data_bytes,
                                        static_cast<std::uint32_t>(trailer_bytes));
      if (!std::ranges::equal(footer, binding_.trailer)) {
        throw std::invalid_argument("fixed carrier trailer");
      }
      last_ = receipt(snapshot.sequence(), storage, 0);
    } catch (...) {
      fence_locked();
      throw;
    }
  }

  // This is the one fixed internal name, not a host pathname.
  static constexpr std::string_view seed_file_name = "carrier.vhd";
  static constexpr std::uint32_t seed_piece_bytes = 1024U * 1024;
  static_assert(seed_piece_bytes % kNativeExtentBytes == 0 &&
                seed_piece_bytes / kNativeExtentBytes <= kNativeMaxDirtyExtents);

  // The trusted controller separately admits source identity and a strict
  // read-only, immutable backing pin (including a nonzero continuity
  // revision), validated trailer, physically disjoint empty target with
  // exclusive writer ownership, and worst-case physical capacity including
  // mirror/metadata/history reserves. Pointer identity and a declared cap
  // alone cannot establish that external authority or physical durability.
  //
  // Fully verify the source before the first target mutation, then create
  // only the fixed native file in a new mirrored indexed image. Verify an
  // independent cold target with complete byte and standard BLAKE3 parity.
  // Never write/delete the seed, mount, select or activate a target, or retry
  // an interrupted publication. A failed candidate is held, not erased.
  static FixedCarrierProvisionReceipt provision_verified_seed(
      std::shared_ptr<const StoreByteIo> immutable_seed,
      std::shared_ptr<StoreByteIo> empty_target,
      FixedCarrierSeedBinding seed, StoreIdentity new_identity,
      PagedStoreLimits limits, StoreCompressionOptions encoding = {});

  // Two-phase bounded raw seed export. Stage creates a full raw copy and
  // obtains the ordinary target flush, but NEVER acknowledges cold success.
  // The caller must retire the writer, keep the target (even on failure),
  // and supply a separately admitted read-only cold view of the same target.
  // Source remains read-only and held for the life of this one-shot object.
  // No automatic cleanup, retry, mount, replacement or selection.
  // One serialized controller thread owns the entire attempt, including
  // state/failure inspection, stage, cold verification, receipt and destruction.
  // The target lease excludes competing StoreByteIo writers; it does not make
  // this object's state safe for concurrent calls.
  static constexpr std::uint64_t maximum_seed_export_data_bytes=64ULL*1024*1024;
  static constexpr std::uint64_t maximum_seed_export_backing_bytes=512ULL*1024*1024;
  class SeedExport final {
   public:
    SeedExport(std::shared_ptr<const StoreByteIo> source, FixedCarrierBinding accepted,
               FixedCarrierSeedExportAuthority authority, PagedStoreLimits limits);
    SeedExport(const SeedExport&)=delete;
    SeedExport& operator=(const SeedExport&)=delete;
    SeedExport(SeedExport&&)=delete;
    SeedExport& operator=(SeedExport&&)=delete;
    FixedCarrierSeedExportState state()const noexcept{return state_;}
    FixedCarrierSeedExportFailure failure()const noexcept{return failure_;}
    void stage(std::shared_ptr<StoreByteIo> empty_target);
    void verify_cold(std::shared_ptr<const StoreByteIo> cold_target,
                     StoreIdentity target_owner, Digest target_backing,
                     std::uint64_t cold_revision, bool known_writer_retired);
    std::optional<FixedCarrierSeedExportReceipt> take_verified()noexcept;
   private:
    NativeFilesystemSnapshot open_source()const;
    void source_exact()const;
    const std::shared_ptr<const StoreByteIo> source_;
    const FixedCarrierBinding accepted_;
    const FixedCarrierSeedExportAuthority authority_;
    const PagedStoreLimits limits_;
    std::weak_ptr<StoreByteIo> writer_;
    Digest source_raw_{};
    std::uint64_t cold_revision_=0;
    FixedCarrierSeedExportState state_=FixedCarrierSeedExportState::fresh;
    FixedCarrierSeedExportFailure failure_=FixedCarrierSeedExportFailure::none;
    bool consumed_=false;
  };

  // Explicit detached CPU-only group optimization of an exact healthy,
  // ungrouped singleton carrier into two separately reserved empty backings.
  // The admitted original is never used as a writer. The first target
  // supplies the ordinary compacted comparison and exclusive group workspace;
  // the second supplies an independently cold, compacted candidate. No
  // provider, guest-name view, mount, automatic selection, erase, or retry.
  // Both outputs remain held (possibly partial) on every failed operation.
  // The caller must independently prove retirement, immutability and all
  // three physically distinct backing identities and worst-case capacity.
  // This bounded research lane does not alter ordinary carrier limits.
  static constexpr std::uint64_t maximum_group_data_bytes = 64ULL * 1024 * 1024;
  static constexpr std::uint64_t maximum_group_backing_bytes = 512ULL * 1024 * 1024;
  static constexpr std::uint32_t maximum_group_opportunities = 6000;
  static FixedCarrierGroupedCopyReceipt group_retired_healthy(
      std::shared_ptr<StoreByteIo> cold_source,
      std::shared_ptr<StoreByteIo> empty_workspace,
      std::shared_ptr<StoreByteIo> empty_candidate,
      FixedCarrierBinding accepted, StoreIdentity workspace_identity,
      StoreIdentity candidate_identity, PagedStoreLimits limits,
      StoreCompressionOptions encoding, FixedCarrierGroupOpportunity opportunities);

  // Explicit admission of a *previously accepted exact* healthy checkpoint.
  // The caller must independently prove retirement of the previous provider,
  // controller, contexts and writer lease, and qualify this cold backing.
  // No automatic latest-generation selection, repair, retry or acknowledgement
  // of an interrupted write is permitted. The existing healthy store admission
  // fully verifies/fences the same checkpoint without rewriting its roots.
  // Unresolved persisted native lifetimes are refused, not silently retired.
  static std::unique_ptr<FixedFileCarrier> resume_retired_healthy(
      std::shared_ptr<StoreByteIo> cold_backing, std::string_view path,
      FixedCarrierBinding accepted, PagedStoreLimits limits,
      StoreCompressionOptions encoding = {}) {
    if (!cold_backing || !valid_binding(path, accepted)) {
      throw std::invalid_argument("fixed carrier recovery binding");
    }
    auto objects = PagedObjectStoreWriter::resume_healthy(
        std::move(cold_backing), accepted.image, accepted.generation, limits, encoding);
    {
      // Check the exact indexed image under the acquired exclusive writer
      // lease before invoking NativeFilesystemWriter::resume. That general
      // API can upgrade legacy, nonreplicated namespaces; this route cannot.
      const auto checkpoint = NativeFilesystemSnapshot::open(objects.snapshot());
      verify_retired_binding(checkpoint, path, accepted, true);
    }
    auto writer = NativeFilesystemWriter::resume(std::move(objects));
    return std::make_unique<FixedFileCarrier>(
        NativeFileSession::create(std::move(writer)), path, std::move(accepted));
  }

  // Explicit copy-forward from a *previously accepted exact*, fully
  // readable but degraded retired checkpoint. The caller must independently
  // establish exclusive/quiescent source custody, retirement of all former
  // contexts/writer, and a physically disjoint empty target with reserved
  // worst-case capacity. Distinct pointers/control blocks cannot prove that
  // separate arbitrary backend wrappers address different physical storage.
  //
  // Never repair the source, select the latest generation automatically,
  // reuse its identity, or activate a replacement in an external owner.
  // Any failed copy leaves the separate target held, not retried or erased.
  // The returned carrier controls only the verified new candidate backing.
  static std::unique_ptr<FixedFileCarrier> copy_retired_degraded(
      std::shared_ptr<StoreByteIo> cold_source, std::shared_ptr<StoreByteIo> empty_target,
      std::string_view path, FixedCarrierBinding accepted, StoreIdentity new_identity,
      PagedStoreLimits limits, StoreCompressionOptions encoding = {}) {
    return copy_retired_checkpoint(std::move(cold_source), std::move(empty_target), path,
                                   std::move(accepted), new_identity, limits, encoding, false);
  }

  // Compact a previously accepted *healthy* retired source to a separately
  // reserved empty candidate. This is the same fully checked copy path, not
  // in-place garbage collection; the source and its accepted identity remain
  // untouched. The controller must decide external selection separately.
  // A degraded source requires the distinctly authorized degraded API.
  static std::unique_ptr<FixedFileCarrier> compact_retired_healthy(
      std::shared_ptr<StoreByteIo> cold_source, std::shared_ptr<StoreByteIo> empty_target,
      std::string_view path, FixedCarrierBinding accepted, StoreIdentity new_identity,
      PagedStoreLimits limits, StoreCompressionOptions encoding = {}) {
    return copy_retired_checkpoint(std::move(cold_source), std::move(empty_target), path,
                                   std::move(accepted), new_identity, limits, encoding, true);
  }

 private:
  static std::unique_ptr<FixedFileCarrier> copy_retired_checkpoint(
      std::shared_ptr<StoreByteIo> cold_source, std::shared_ptr<StoreByteIo> empty_target,
      std::string_view path, FixedCarrierBinding accepted, StoreIdentity new_identity,
      PagedStoreLimits limits, StoreCompressionOptions encoding, bool require_healthy) {
    if (!cold_source || !empty_target || cold_source == empty_target ||
        (!cold_source.owner_before(empty_target) && !empty_target.owner_before(cold_source)) ||
        !valid_binding(path, accepted) || new_identity == StoreIdentity{} ||
        new_identity == accepted.image ||
        accepted.generation > (std::numeric_limits<std::uint64_t>::max)() - 2 ||
        !valid_store_io_contract(empty_target->contract()) || empty_target->extent() != 0) {
      throw std::invalid_argument("fixed carrier copy-forward admission");
    }
    const auto source_extent = cold_source->extent();
    const auto source_revision = cold_source->content_revision();
    auto objects = PagedObjectStoreSnapshot::open(cold_source, limits);
    objects.verify_all();
    const auto replicas = objects.info();
    const bool degraded = replicas.degraded_roots || replicas.degraded_metadata ||
                          replicas.degraded_payloads;
    if (!replicas.mirrored_payloads || replicas.generation != accepted.generation ||
        degraded == require_healthy) {
      throw std::invalid_argument(require_healthy ? "fixed carrier requires exact healthy mirrored source" :
                                                   "fixed carrier requires exact degraded mirrored source");
    }
    const auto checkpoint = NativeFilesystemSnapshot::open(std::move(objects));
    if (checkpoint.needs_session_recovery()) {
      throw std::invalid_argument("fixed carrier copy-forward pending native lifetime");
    }
    checkpoint.verify_all();
    verify_retired_binding(checkpoint, path, accepted, require_healthy);

    // The existing indexed compaction takes the frozen exclusive source
    // and target-writer leases, rechecks source identity/current checkpoint,
    // validates every decoded record (only the root identity may change),
    // verifies the independently published healthy target, and rechecks
    // the unchanged source before target publication.
    const auto source_storage = checkpoint.image_storage();
    auto writer = NativeFilesystemWriter::compact(checkpoint, empty_target, new_identity, encoding);
    auto next = accepted;
    next.image = new_identity;
    next.generation += 2;
    {
      // Independently reopen the newly written target under its still-held
      // writer lifetime. Full native and mirrored payload audits must agree,
      // not merely its file header, returned identity, or logical extent.
      auto copied = PagedObjectStoreSnapshot::open(empty_target, limits);
      copied.verify_all();
      const auto target_replicas = copied.info();
      if (!target_replicas.mirrored_payloads || target_replicas.degraded_roots ||
          target_replicas.degraded_metadata || target_replicas.degraded_payloads ||
          target_replicas.generation != next.generation) {
        throw std::runtime_error("fixed carrier copied target mirror audit");
      }
      const auto verified = NativeFilesystemSnapshot::open(std::move(copied));
      verified.verify_all();
      verify_retired_binding(verified, path, next, true);
      if (verified.image_storage() != source_storage) {
        throw std::runtime_error("fixed carrier copied target storage geometry");
      }
    }
    checkpoint.verify_all();
    verify_retired_binding(checkpoint, path, accepted, require_healthy);
    if (cold_source->extent() != source_extent || cold_source->content_revision() != source_revision) {
      throw std::runtime_error("fixed carrier source changed during copy-forward");
    }
    return std::make_unique<FixedFileCarrier>(
        NativeFileSession::create(std::move(writer)), path, std::move(next));
  }

 public:

  FixedFileCarrier(const FixedFileCarrier&) = delete;
  FixedFileCarrier& operator=(const FixedFileCarrier&) = delete;
  FixedFileCarrier(FixedFileCarrier&&) = delete;
  FixedFileCarrier& operator=(FixedFileCarrier&&) = delete;

  // No implicit I/O in destruction. Normal callers explicitly close();
  // a lost or uncertain caller cannot manufacture a successful barrier.
  ~FixedFileCarrier() = default;

  std::uint64_t size() const noexcept { return binding_.data_bytes + trailer_bytes; }
  std::uint64_t data_bytes() const noexcept { return binding_.data_bytes; }

  bool fenced() const {
    const std::lock_guard lock(mutex_);
    return state_ == State::fenced || session_.poisoned();
  }

  std::vector<std::byte> read(std::uint64_t offset, std::uint32_t count) {
    const std::lock_guard lock(mutex_);
    require_active();
    if (offset > size() || count > maximum_read_bytes || count > size() - offset) {
      throw std::out_of_range("fixed carrier read range");
    }
    if (!count) {
      return {};
    }
    try {
      auto data = session_.read(handle_, offset, count);
      if (data.size() != count) {
        throw std::runtime_error("fixed carrier short read");
      }
      return data;
    } catch (...) {
      fence_locked();
      throw;
    }
  }

  // No append, resize, or mutation of the externally validated trailer.
  // Admit the complete affected native-extent set before the real mutation.
  // A zero-size request is only a checked no-op; it is not a fresh flush.
  FixedCarrierReceipt write(std::uint64_t offset, std::span<const std::byte> bytes) {
    const std::lock_guard lock(mutex_);
    require_active();
    if (offset > binding_.data_bytes || bytes.size() > maximum_write_bytes ||
        bytes.size() > binding_.data_bytes - offset) {
      throw std::out_of_range("fixed carrier write range");
    }
    if (bytes.empty()) {
      auto result = last_;
      result.transferred = 0;
      return result;
    }
    const auto first = offset / kNativeExtentBytes;
    const auto last = (offset + bytes.size() - 1) / kNativeExtentBytes;
    if (last - first + 1 > kNativeMaxDirtyExtents) {
      throw std::out_of_range("fixed carrier write extent budget");
    }
    try {
      const auto result = session_.write_result(handle_, offset, bytes, {false, true});
      if (result.info.inode != binding_.inode || result.info.logical_bytes != size() ||
          result.info.directory || result.info.delete_pending || result.info.unlinked ||
          result.offset != offset || result.bytes != bytes.size() ||
          !healthy(result.transaction.storage) ||
          result.transaction.sequence < last_.sequence ||
          result.transaction.storage.generation < last_.generation) {
        throw std::runtime_error("fixed carrier write receipt");
      }
      last_ = receipt(result.transaction.sequence, result.transaction.storage, result.bytes);
      return last_;
    } catch (...) {
      // The lower commit may have taken effect. Never retry, undo, or
      // return a synthetic success after uncertainty.
      fence_locked();
      throw;
    }
  }

  // An actual named-file checkpoint barrier even when no write is pending.
  FixedCarrierReceipt flush() {
    const std::lock_guard lock(mutex_);
    require_active();
    return flush_locked();
  }

  // Only a healthy explicit flush followed by ordinary Cleanup/Close can
  // retire this context. No automatic reopen or unverified OS acknowledgement.
  FixedCarrierReceipt close() {
    const std::lock_guard lock(mutex_);
    require_active();
    try {
      const auto result = flush_locked();
      session_.cleanup(handle_, false);
      session_.close(handle_);
      if (session_.stats().contexts != 0 || session_.poisoned()) {
        throw std::runtime_error("fixed carrier close receipt");
      }
      state_ = State::closed;
      return result;
    } catch (...) {
      fence_locked();
      throw;
    }
  }

 private:
  enum class State { active, fenced, closed };

  static bool valid_binding(std::string_view path, const FixedCarrierBinding& binding) {
    return !path.empty() && binding.inode && binding.sequence && binding.generation &&
           binding.data_bytes >= minimum_data_bytes && binding.data_bytes % trailer_bytes == 0 &&
           binding.data_bytes <= kNativeMaxFileBytes - trailer_bytes &&
           !std::ranges::all_of(binding.image, [](std::byte b) { return b == std::byte{}; }) &&
           !std::ranges::all_of(binding.trailer, [](std::byte b) { return b == std::byte{}; });
  }

  static bool healthy(const StoreCommitInfo& storage) noexcept {
    return storage.replicated_checkpoint && !storage.degraded_root &&
           !storage.degraded_checkpoint && storage.checkpoint_generation != 0 &&
           storage.checkpoint_generation < std::numeric_limits<std::uint64_t>::max() &&
           storage.generation == storage.checkpoint_generation + 1;
  }

  static void verify_retired_binding(const NativeFilesystemSnapshot& checkpoint,
                                     std::string_view path, const FixedCarrierBinding& accepted,
                                     bool require_healthy) {
    const auto storage = checkpoint.storage_info();
    const auto health = require_healthy ? healthy(storage) :
        (storage.replicated_checkpoint && (storage.degraded_root || storage.degraded_checkpoint));
    if (checkpoint.image_storage().kind != NativeImageKind::indexed_paged ||
        checkpoint.identity() != accepted.image || checkpoint.sequence() != accepted.sequence ||
        storage.generation != accepted.generation || !health || checkpoint.needs_session_recovery()) {
      throw std::invalid_argument("fixed carrier recovery checkpoint");
    }
    const auto file = checkpoint.stat(path);
    if (file.inode != accepted.inode || file.directory || file.path != path ||
        file.logical_bytes != accepted.data_bytes + trailer_bytes) {
      throw std::invalid_argument("fixed carrier recovery file");
    }
    const auto footer = checkpoint.read(
        path, accepted.data_bytes, static_cast<std::uint32_t>(trailer_bytes));
    if (!std::ranges::equal(footer, accepted.trailer)) {
      throw std::invalid_argument("fixed carrier recovery trailer");
    }
  }

  FixedCarrierReceipt receipt(std::uint64_t sequence, const StoreCommitInfo& storage,
                              std::uint32_t count) const noexcept {
    return {binding_.inode, sequence, storage.generation, storage.checkpoint_generation, count};
  }

  void require_active() const {
    if (state_ != State::active || session_.poisoned()) {
      throw std::logic_error("fixed carrier not active");
    }
  }

  void fence_locked() noexcept {
    state_ = State::fenced;
    session_.fence();
  }

  FixedCarrierReceipt flush_locked() {
    try {
      const auto result = session_.flush(handle_);
      if (!healthy(result.storage) || result.sequence != last_.sequence ||
          result.storage.generation != last_.generation) {
        throw std::runtime_error("fixed carrier flush receipt");
      }
      last_ = receipt(result.sequence, result.storage, 0);
      return last_;
    } catch (...) {
      fence_locked();
      throw;
    }
  }

  NativeFileSession session_;
  const FixedCarrierBinding binding_;
  NativeFileHandle handle_{};
  FixedCarrierReceipt last_{};
  State state_ = State::active;
  mutable std::mutex mutex_;
};

}  // namespace flitzfs::detail
