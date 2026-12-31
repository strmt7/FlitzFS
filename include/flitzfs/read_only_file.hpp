#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>

namespace flitzfs {

// Privately owned, strictly read-only operating-system file handle.
// Opens without following a final symlink/reparse point; validates the opened
// object is a regular disk file rather than trusting a pre-open path check.
// This single-reader building block does not support concurrent reads.
class ReadOnlyFile final {
 public:
  /// Open and inspect the same operating-system file handle.
  /// @param[in] path Path to an existing regular file.
  /// @return The owned read-only handle and its initial size.
  /// @throws std::runtime_error If the path or opened object is unsuitable.
  static ReadOnlyFile open(const std::filesystem::path& path);
  ReadOnlyFile(const ReadOnlyFile&) = delete;
  ReadOnlyFile& operator=(const ReadOnlyFile&) = delete;
  /// Take ownership of an existing reader.
  /// @param[in,out] other Source handle and pin, transferred to this object.
  ReadOnlyFile(ReadOnlyFile&& other) noexcept;
  /// Release the current handle and take ownership from another reader.
  /// @param[in,out] other Source handle and pin.
  /// @return This reader after the transfer.
  ReadOnlyFile& operator=(ReadOnlyFile&& other) noexcept;
  /// Release the owned operating-system handle.
  ~ReadOnlyFile();

  /// @return Length in bytes from open or the most recent shared pin, or zero for a moved-from reader.
  std::uint64_t size() const noexcept { return size_; }
  /// Fill a caller-owned buffer from a bounded file range.
  /// A moved-from reader has no file owner and rejects even an empty read.
  /// @param[in] offset Zero-based byte offset.
  /// @param[out] destination Writable storage for length bytes. An empty read permits null.
  /// @param[in] length Number of bytes to read.
  /// @throws std::runtime_error If there is no file owner, the range is invalid, or the read fails.
  /// The buffer may contain a prefix after a failing nonempty read.
  void read_exact_at(std::uint64_t offset, void* destination, std::size_t length) const;
  /// Refresh the size and pin the open handle against cooperating writers.
  /// POSIX acquires a nonblocking advisory lock. Windows uses the sharing mode set at open.
  /// @throws std::runtime_error If the lock or the file observation fails.
  void lock_shared_nonblocking();
  /// Check the pinned size through the same handle. POSIX also checks write and metadata change times.
  /// @throws std::runtime_error If the pin is absent, changed, or unreadable.
  void verify_shared_pin() const;
  // Set a one-shot, strict aggregate read-call and requested-byte ceiling for the lifetime of this pin.
  // A denied read makes the pin unusable even if a storage decoder recovers using a redundant copy.
  void limit_reads(std::uint64_t bytes, std::uint64_t calls);

 private:
  struct SharedState {
    std::uint64_t size;
    std::array<std::int64_t,4> modification_times{};
    bool operator==(const SharedState&) const = default;
  };
  SharedState observe_shared_state() const;
#ifdef _WIN32
  explicit ReadOnlyFile(void* handle, std::uint64_t bytes) noexcept;
  void* handle_ = nullptr;
#else
  explicit ReadOnlyFile(int fd, std::uint64_t bytes) noexcept;
  int fd_ = -1;
#endif
  std::uint64_t size_ = 0;
  std::optional<SharedState> shared_pin_;
  struct ReadBudget { std::uint64_t bytes, calls; bool denied = false; };
  mutable std::optional<ReadBudget> read_budget_;
  void charge_read(std::size_t length) const;
};

}  // namespace flitzfs
