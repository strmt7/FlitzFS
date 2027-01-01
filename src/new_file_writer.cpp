#include "new_file_writer.hpp"
#include "flitzfs/container.hpp"
#include "flitzfs/windows_path.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#ifdef _WIN32
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#else
  #include <cerrno>
  #include <cstring>
  #include <fcntl.h>
  #include <sys/stat.h>
  #include <sys/statvfs.h>
  #include <unistd.h>
#endif

namespace flitzfs::detail {
namespace {

[[noreturn]] void fail(const std::string& message) {
  throw std::runtime_error("FlitzFS: " + message);
}

void validate_output_path(const std::filesystem::path& path) {
  if (path.empty() || path.filename().empty() || path == path.root_path())
    fail("output must be a specific new ordinary file");
#ifdef _WIN32
  if (!ordinary_windows_file_path(path.native()))
    fail("unsafe Windows output path rejected before OS creation");
#else
  if (path.native().find(char(0)) != std::string::npos) fail("embedded NUL in output path");
  // The POSIX held-parent walk validates exact absolute path components.
#endif
}

#ifndef _WIN32
// One original POSIX descriptor per path component. Never retry a close,
// even on EINTR; the descriptor may already have been retired/reused.
class OwnedFd final {
 public:
  explicit OwnedFd(int fd) noexcept : fd_(fd) {}
  OwnedFd(const OwnedFd&) = delete;
  OwnedFd& operator=(const OwnedFd&) = delete;
  OwnedFd(OwnedFd&& other) noexcept : fd_(other.release()) {}
  ~OwnedFd() { if (fd_ >= 0) { const int held=release(); (void)::close(held); } }
  int get() const noexcept { return fd_; }
  int release() noexcept { return std::exchange(fd_,-1); }
  void close_checked() {
    if (fd_ >= 0) {
      const int held=release();
      if (::close(held) != 0) fail("unable to retire held output directory");
    }
  }
  void adopt_next(OwnedFd&& next) {
    close_checked();
    fd_=next.release();
  }
 private:
  int fd_;
};

std::filesystem::path absolute_output_path(const std::filesystem::path& path) {
  // Reject traversal in the caller's exact spelling BEFORE forming an
  // absolute path. A leading "./" and other ordinary "." components are fine.
  for (const auto& component : path)
    if (component == "..") fail("parent traversal in output path");
  if (path.filename() == "." || path.filename() == "..")
    fail("output must be a specific new ordinary file");
  const auto absolute = path.is_absolute() ? path : std::filesystem::current_path()/path;
  if (!absolute.is_absolute() || absolute.root_directory() != "/")
    fail("unable to establish ordinary output root");
  bool first=true;
  for (const auto& component : absolute.relative_path()) {
    if (component == "..") fail("parent traversal in output path");
    if (component == "." || component.empty()) continue;
    if (first && (component == "dev" || component == "proc" || component == "sys"))
      fail("device and virtual-system outputs are forbidden");
    first=false;
  }
  if (first) fail("output must be a specific new ordinary file");
  return absolute;
}

OwnedFd open_output_parent(const std::filesystem::path& absolute) {
#ifdef __linux__
  // O_PATH avoids requiring directory read permission where traversal alone
  // is sufficient. O_DIRECTORY/O_NOFOLLOW plus fstat reject even symlink
  // handles that O_PATH could otherwise open.
  constexpr int flags=O_PATH|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC;
#else
  constexpr int flags=O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC;
#endif
  OwnedFd current(::open("/", flags));
  struct stat st{};
  if (current.get()<0 || ::fstat(current.get(),&st)!=0 || !S_ISDIR(st.st_mode))
    fail("unable to own ordinary output root");
  for (const auto& component : absolute.parent_path().relative_path()) {
    if (component == "." || component.empty()) continue;
    if (component == "..") fail("parent traversal in output path");
    OwnedFd next(::openat(current.get(),component.c_str(),flags));
    if (next.get()<0 || ::fstat(next.get(),&st)!=0 || !S_ISDIR(st.st_mode))
      fail("output parent is not an ordinary non-link directory");
    current.adopt_next(std::move(next));
  }
  return current;
}

void ensure_held_parent_capacity(int parent, std::uint64_t maximum_output_bytes) {
  if (maximum_output_bytes > (std::numeric_limits<std::uint64_t>::max)() - kFreeSpaceReserveBytes)
    fail("insufficient available space with 1 GiB protected headroom; refusing to write");
  struct statvfs stats{};
  if (::fstatvfs(parent,&stats)!=0 || stats.f_frsize==0 ||
      stats.f_bavail==static_cast<fsblkcnt_t>(-1))
    fail("unable to verify backing-volume free space; refusing to write");
  // Avoid multiplying potentially large filesystem counters. Compare the
  // number of available blocks to the rounded-up required block count.
  const std::uintmax_t unit=stats.f_frsize;
  const std::uintmax_t required=maximum_output_bytes+kFreeSpaceReserveBytes;
  const std::uintmax_t blocks=required/unit+(required%unit!=0 ? 1U : 0U);
  if (static_cast<std::uintmax_t>(stats.f_bavail)<blocks)
    fail("insufficient available space with 1 GiB protected headroom; refusing to write");
}
#endif

} // namespace

void ensure_capacity_for_new_file(const std::filesystem::path& output, std::uint64_t maximum_output_bytes) {
  validate_output_path(output);
#ifdef _WIN32
  const auto parent = output.parent_path().empty() ? std::filesystem::current_path() : output.parent_path();
  std::error_code ec;
  const auto stats = std::filesystem::space(parent, ec);
  if (ec || stats.available == static_cast<std::uintmax_t>(-1))
    fail("unable to verify backing-volume free space; refusing to write");
  if (maximum_output_bytes > (std::numeric_limits<std::uint64_t>::max)() - kFreeSpaceReserveBytes ||
      stats.available < maximum_output_bytes + kFreeSpaceReserveBytes)
    fail("insufficient available space with 1 GiB protected headroom; refusing to write");
#else
  auto parent=open_output_parent(absolute_output_path(output));
  ensure_held_parent_capacity(parent.get(),maximum_output_bytes);
  parent.close_checked();
#endif
}

NewFileWriter::NewFileWriter(const std::filesystem::path& path,
                             std::optional<std::uint64_t> maximum_output_bytes) {
  validate_output_path(path);
#ifdef _WIN32
  // Preserve the existing Windows preflight; this does not assert POSIX
  // parent-descriptor semantics for Win32 reparse-point ancestors.
  if (maximum_output_bytes) ensure_capacity_for_new_file(path,*maximum_output_bytes);
  const auto handle = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (handle == INVALID_HANDLE_VALUE)
    fail("cannot create output exclusively (Windows error " + std::to_string(GetLastError()) + ")");
  FILE_ATTRIBUTE_TAG_INFO attr{};
  if (GetFileType(handle) != FILE_TYPE_DISK ||
      !GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &attr, sizeof(attr)) ||
      (attr.FileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
    CloseHandle(handle);
    fail("created output is not an ordinary regular file");
  }
  handle_ = handle;
#else
  const auto absolute=absolute_output_path(path);
  auto parent=open_output_parent(absolute);
  if (maximum_output_bytes) ensure_held_parent_capacity(parent.get(),*maximum_output_bytes);
  // Only the original held parent authorizes exclusive creation. No caller
  // path is resolved again for mutation, and there is no overwrite fallback.
  OwnedFd candidate(::openat(parent.get(),absolute.filename().c_str(),
                             O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600));
  if (candidate.get()<0)
    fail("cannot create output exclusively: " + std::string(std::strerror(errno)));
  struct stat st{};
  if (::fstat(candidate.get(),&st)!=0 || !S_ISREG(st.st_mode) || st.st_nlink!=1 || st.st_size!=0)
    fail("created output is not an ordinary new regular file");
  parent.close_checked();
  // Even if an earlier close failed, the new partial name is never deleted.
  fd_=candidate.release();
#endif
}

NewFileWriter::~NewFileWriter() {
#ifdef _WIN32
  if (handle_ != nullptr) CloseHandle(handle_);
#else
  if (fd_ >= 0) ::close(fd_);
#endif
}

void NewFileWriter::write(const void* input, std::size_t n) {
  auto* data = static_cast<const std::byte*>(input);
  while (n != 0) {
#ifdef _WIN32
    const auto amount = static_cast<DWORD>((std::min)(n, static_cast<std::size_t>(0x7ffff000U)));
    DWORD actual = 0;
    if (!WriteFile(handle_, data, amount, &actual, nullptr) || actual == 0) fail("output write failed");
    const std::size_t used = actual;
#else
    const auto amount = (std::min)(n, static_cast<std::size_t>(0x7ffff000U));
    const auto actual = ::write(fd_, data, amount);
    if (actual < 0 && errno == EINTR) continue;
    if (actual <= 0) fail("output write failed");
    const auto used = static_cast<std::size_t>(actual);
#endif
    written_bytes_ += used;
    data += used;
    n -= used;
  }
}

void NewFileWriter::flush() {
#ifdef _WIN32
  if (!FlushFileBuffers(handle_)) fail("failed to flush output");
#else
  if (::fsync(fd_) != 0) fail("failed to fsync output");
#endif
}

} // namespace flitzfs::detail
