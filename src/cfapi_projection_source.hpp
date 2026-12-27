#pragma once
#include "flitzfs/native_volume_file.hpp"
#include "record_digest.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace flitzfs::detail::projection {
// Private P1 bounded core adapter. No Windows, registration, writer, or native
// custody authority. The native owner is separately responsible for retaining
// the exact physical file and explicit known-close retirement.
inline constexpr std::uint64_t maximum_physical=32ULL*1024*1024;
inline constexpr std::uint64_t maximum_logical=16ULL*1024*1024;
inline constexpr std::size_t maximum_piece=64U*1024U;
inline constexpr std::size_t maximum_source_request=8U*1024U*1024U;
inline constexpr std::uint64_t maximum_source_reads=262144;
inline constexpr std::uint64_t maximum_source_read_bytes=512ULL*1024*1024;
using Identity=std::array<std::byte,160>;
using Birth=std::array<std::byte,16>;
struct Row {
  NativeVolumeSelection selection;
  StoreCommitInfo storage;
  NativeFileInfo file;
  std::uint64_t namespace_sequence=0,source_extent=0;
  Digest physical_digest{},logical_digest{};
  Birth birth{};
};
bool same_row(const Row&,const Row&) noexcept;
Identity identity(const Row&);
bool matches_identity(const Row&,std::span<const std::byte>) noexcept;

// One private bounded read-only forwarding owner; its distinct underlying
// provider may be used only by this object for the admitted operation. This is
// the portable budget, not the native file-handle/physical-identity authority.
struct Counters {std::uint64_t calls=0,bytes=0;bool fenced=false;};
enum class SourceUse {audit,reader};
class BoundedSource final : public StoreByteIo {
 public:
  explicit BoundedSource(std::unique_ptr<StoreByteIo> immutable,SourceUse);
  BoundedSource(const BoundedSource&)=delete;
  BoundedSource& operator=(const BoundedSource&)=delete;
  std::uint64_t extent() const override;
  void read_exact(std::uint64_t,std::span<std::byte>) const override;
  void write_exact(std::uint64_t,std::span<const std::byte>) override;
  void flush() override;
  void admit_write(std::uint64_t) override;
  StoreIoContract contract() const noexcept override {return {};}
  bool concurrent_reads_supported() const noexcept override {return false;}
  std::uint64_t content_revision() const override;
  bool backing_degraded() const noexcept override;
  void verify_backing() const override;
  Counters counters() const noexcept {return counts_;}
  bool core_owner_present() const noexcept {return has_writer();}
 protected:
  bool allows_writer() const noexcept override {return false;}
 private:
  friend Row admit(const std::shared_ptr<BoundedSource>&,std::string_view,const StoreIdentity&,const Birth&);
  friend class Reader;
  bool claim(SourceUse) noexcept;
  std::unique_ptr<StoreByteIo> source_;
  SourceUse use_;
  bool claimed_=false;
  std::uint64_t extent_=0,revision_=0;
  mutable Counters counts_{};
};

// Full immutable native-source and selected-file audit, bounded before inspect.
// The input is consumed as a private reader role; its external owner must not
// mutate or access its underlying provider concurrently. Data-only result.
Row admit(const std::shared_ptr<BoundedSource>&,std::string_view selected_path,
    const StoreIdentity& expected_volume,const Birth&);

// A separate exact bounded provider object per reader. No sharing cursor,
// source path reopening, or public raw native handle, and no writer admission.
// This private P1 source adapter is externally serialized, one borrower only.
class Reader final {
 public:
  static std::unique_ptr<Reader> open(std::shared_ptr<BoundedSource>,const Row&);
  Reader(const Reader&)=delete;
  Reader& operator=(const Reader&)=delete;
  Reader(Reader&&)=delete;
  Reader& operator=(Reader&&)=delete;
  ~Reader()=default;
  // Returns an owned exact segment only after fresh same-source verification.
  // Never extends past logical EOF. Empty request is metadata-only outside read.
  std::vector<std::byte> read(std::span<const std::byte> supplied_identity,
    std::uint64_t offset,std::uint32_t count);
  bool verify();
  // Releases the core recovery view, NOT a known kernel handle close.
  bool retire() noexcept;
  const Row& row() const noexcept {return row_;}
  bool fenced() const noexcept {return fenced_;}
 private:
  Reader(std::shared_ptr<BoundedSource>,NativeVolumeFile::RecoveryFile,Row);
  std::shared_ptr<BoundedSource> source_;
  NativeVolumeFile::RecoveryFile recover_;
  Row row_;
  bool fenced_=false,retired_=false;
};
} // namespace flitzfs::detail::projection
