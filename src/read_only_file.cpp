#include "flitzfs/read_only_file.hpp"
#include "flitzfs/windows_path.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

#ifdef _WIN32
  #define NOMINMAX
  #include <windows.h>
#else
  #include <cerrno>
  #include <cstring>
  #include <fcntl.h>
  #include <sys/stat.h>
  #include <sys/file.h>
  #include <sys/types.h>
  #include <unistd.h>
#endif

namespace flitzfs {
namespace {
[[noreturn]] void fail(const char* reason) {
  throw std::runtime_error(std::string("FlitzFS: ") + reason);
}
}

#ifdef _WIN32
ReadOnlyFile::ReadOnlyFile(void* h, std::uint64_t n) noexcept : handle_(h), size_(n) {}
ReadOnlyFile ReadOnlyFile::open(const std::filesystem::path& path) {
  if (path.empty() || path.filename().empty()) fail("read path must refer to a file");
  if (!ordinary_windows_file_path(path.native()))
    fail("unsafe Windows file path rejected before OS open");

  // No write/delete access. Reparse points remain reparse points at the opened handle.
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                         OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (h == INVALID_HANDLE_VALUE) fail("unable to open existing read-only file");
  FILE_ATTRIBUTE_TAG_INFO attr{};
  LARGE_INTEGER sz{};
  const bool valid = GetFileType(h) == FILE_TYPE_DISK &&
      GetFileInformationByHandleEx(h, FileAttributeTagInfo, &attr, sizeof(attr)) != 0 &&
      (attr.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0 &&
      GetFileSizeEx(h, &sz) != 0 && sz.QuadPart >= 0;
  if (!valid) { CloseHandle(h); fail("input handle is not an ordinary regular file"); }
  return ReadOnlyFile(h, static_cast<std::uint64_t>(sz.QuadPart));
}
ReadOnlyFile::ReadOnlyFile(ReadOnlyFile&& other) noexcept
    : handle_(std::exchange(other.handle_, nullptr)), size_(std::exchange(other.size_, 0)),
      shared_pin_(std::exchange(other.shared_pin_, std::nullopt)),
      read_budget_(std::exchange(other.read_budget_, std::nullopt)) {}
ReadOnlyFile& ReadOnlyFile::operator=(ReadOnlyFile&& other) noexcept {
  if (this != &other) {
    if (handle_ != nullptr) CloseHandle(static_cast<HANDLE>(handle_));
    handle_ = std::exchange(other.handle_, nullptr);
    size_ = std::exchange(other.size_, 0);
    shared_pin_ = std::exchange(other.shared_pin_, std::nullopt);
    read_budget_ = std::exchange(other.read_budget_, std::nullopt);
  }
  return *this;
}
ReadOnlyFile::~ReadOnlyFile() { if (handle_ != nullptr) CloseHandle(static_cast<HANDLE>(handle_)); }

ReadOnlyFile::SharedState ReadOnlyFile::observe_shared_state() const {
  LARGE_INTEGER size{};
  if(!GetFileSizeEx(static_cast<HANDLE>(handle_),&size) || size.QuadPart<0)
    fail("cannot qualify shared store reader extent");
  return {static_cast<std::uint64_t>(size.QuadPart),{}};
}
void ReadOnlyFile::read_exact_at(std::uint64_t offset, void* dst, std::size_t length) const {
  if (handle_ == nullptr) fail("moved-from read-only file");
  if (offset > size_ || length > size_ - offset) fail("read is outside the pinned file length");
  if (length != 0 && dst == nullptr) fail("null destination");
  charge_read(length);
  auto* p = static_cast<std::uint8_t*>(dst);
  while (length != 0) {
    LARGE_INTEGER pos{};
    if (offset > static_cast<std::uint64_t>((std::numeric_limits<LONGLONG>::max)()))
      fail("read offset too large");
    pos.QuadPart = static_cast<LONGLONG>(offset);
    if (!SetFilePointerEx(static_cast<HANDLE>(handle_), pos, nullptr, FILE_BEGIN)) fail("seek failed");
    const DWORD request = static_cast<DWORD>((std::min)(length, std::size_t{0x7ffff000}));
    DWORD actual = 0;
    if (!ReadFile(static_cast<HANDLE>(handle_), p, request, &actual, nullptr) || actual == 0)
      fail("short read or modified backing file");
    p += actual;
    offset += actual;
    length -= actual;
  }
}
#else
ReadOnlyFile::ReadOnlyFile(int fd, std::uint64_t n) noexcept : fd_(fd), size_(n) {}
ReadOnlyFile ReadOnlyFile::open(const std::filesystem::path& path) {
  if (path.empty() || path.filename().empty()) fail("read path must refer to a file");
  if (path.native().find(char(0)) != std::string::npos) fail("embedded NUL in read path");
  // O_NONBLOCK avoids an attacker-controlled FIFO/other special file freezing open().
  // O_NOFOLLOW validates the exact final path component at open time.
  const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (fd < 0) fail("unable to open ordinary read-only file without following links");
  struct stat st{};
  if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0) {
    ::close(fd);
    fail("opened file is not an ordinary regular file");
  }
  return ReadOnlyFile(fd, static_cast<std::uint64_t>(st.st_size));
}
ReadOnlyFile::ReadOnlyFile(ReadOnlyFile&& other) noexcept
    : fd_(std::exchange(other.fd_, -1)), size_(std::exchange(other.size_, 0)),
      shared_pin_(std::exchange(other.shared_pin_, std::nullopt)),
      read_budget_(std::exchange(other.read_budget_, std::nullopt)) {}
ReadOnlyFile& ReadOnlyFile::operator=(ReadOnlyFile&& other) noexcept {
  if (this != &other) {
    if (fd_ >= 0) ::close(fd_);
    fd_ = std::exchange(other.fd_, -1);
    size_ = std::exchange(other.size_, 0);
    shared_pin_ = std::exchange(other.shared_pin_, std::nullopt);
    read_budget_ = std::exchange(other.read_budget_, std::nullopt);
  }
  return *this;
}
ReadOnlyFile::~ReadOnlyFile() { if (fd_ >= 0) ::close(fd_); }

ReadOnlyFile::SharedState ReadOnlyFile::observe_shared_state() const {
  struct stat st{};
  if(::fstat(fd_,&st)!=0 || !S_ISREG(st.st_mode) || st.st_size<0)
    fail("cannot qualify shared store reader extent");
#ifdef __APPLE__
  const auto modified=st.st_mtimespec,changed=st.st_ctimespec;
#else
  const auto modified=st.st_mtim,changed=st.st_ctim;
#endif
  return {static_cast<std::uint64_t>(st.st_size),
      {modified.tv_sec,modified.tv_nsec,changed.tv_sec,changed.tv_nsec}};
}
void ReadOnlyFile::read_exact_at(std::uint64_t offset, void* dst, std::size_t length) const {
  if (fd_ < 0) fail("moved-from read-only file");
  if (offset > size_ || length > size_ - offset) fail("read is outside the pinned file length");
  if (length != 0 && dst == nullptr) fail("null destination");
  charge_read(length);
  auto* p = static_cast<std::uint8_t*>(dst);
  while (length != 0) {
    if (offset > static_cast<std::uint64_t>((std::numeric_limits<off_t>::max)()))
      fail("read offset too large");
    const auto request = (std::min)(length, static_cast<std::size_t>((std::numeric_limits<ssize_t>::max)()));
    const auto received = ::pread(fd_, p, request, static_cast<off_t>(offset));
    if (received < 0 && errno == EINTR) continue;
    if (received <= 0) fail("short read or modified backing file");
    const auto used = static_cast<std::size_t>(received);
    p += used;
    offset += used;
    length -= used;
  }
}
#endif

void ReadOnlyFile::lock_shared_nonblocking() {
#ifndef _WIN32
  if(::flock(fd_,LOCK_SH|LOCK_NB)!=0)fail("store reader cannot acquire a shared lock");
#endif
  shared_pin_=observe_shared_state();
  size_=shared_pin_->size;
}
void ReadOnlyFile::limit_reads(std::uint64_t bytes, std::uint64_t calls) {
  verify_shared_pin();
  if (read_budget_ || !bytes || !calls) fail("invalid or already assigned read budget");
  read_budget_.emplace(ReadBudget{bytes, calls});
}
void ReadOnlyFile::charge_read(std::size_t length) const {
  if (!read_budget_) return;
  auto& budget = *read_budget_;
  if (budget.denied || !budget.calls || length > budget.bytes) {
    budget.denied = true;
    fail("ordinary-file inspection read budget exceeded");
  }
  --budget.calls;
  budget.bytes -= length;
}
void ReadOnlyFile::verify_shared_pin() const {
  if (read_budget_ && read_budget_->denied) fail("ordinary-file inspection read budget exhausted");
  if(!shared_pin_)fail("shared store reader has no pin");
  if(observe_shared_state()!=*shared_pin_)fail("shared store reader changed");
}
}  // namespace flitzfs
