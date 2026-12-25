#pragma once

#include "flitzfs/native_session.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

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
    if (path.empty() || !binding_.inode || !binding_.sequence || !binding_.generation ||
        binding_.data_bytes < minimum_data_bytes || binding_.data_bytes % trailer_bytes ||
        binding_.data_bytes > kNativeMaxFileBytes - trailer_bytes ||
        std::ranges::all_of(binding_.image, [](std::byte b) { return b == std::byte{}; }) ||
        std::ranges::all_of(binding_.trailer, [](std::byte b) { return b == std::byte{}; }) ||
        session_.stats().contexts != 0 || session_.poisoned()) {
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

  static bool healthy(const StoreCommitInfo& storage) noexcept {
    return storage.replicated_checkpoint && !storage.degraded_root &&
           !storage.degraded_checkpoint && storage.checkpoint_generation != 0 &&
           storage.checkpoint_generation < std::numeric_limits<std::uint64_t>::max() &&
           storage.generation == storage.checkpoint_generation + 1;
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
