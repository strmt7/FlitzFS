#include "new_file_writer.hpp"
#include "flitzfs/container.hpp"
#include "flitzfs/windows_path.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>

#ifdef _WIN32
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#else
  #include <cerrno>
  #include <cstring>
  #include <fcntl.h>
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
  const auto s = path.lexically_normal().string();
  if (s == "/dev" || s.rfind("/dev/", 0) == 0 ||
      s == "/proc" || s.rfind("/proc/", 0) == 0 ||
      s == "/sys" || s.rfind("/sys/", 0) == 0)
    fail("device and virtual-system outputs are forbidden");
#endif
}

} // namespace

void ensure_capacity_for_new_file(const std::filesystem::path& output, std::uint64_t maximum_output_bytes) {
  validate_output_path(output);
  const auto parent = output.parent_path().empty() ? std::filesystem::current_path() : output.parent_path();
  std::error_code ec;
  const auto stats = std::filesystem::space(parent, ec);
  if (ec || stats.available == static_cast<std::uintmax_t>(-1))
    fail("unable to verify backing-volume free space; refusing to write");
  if (maximum_output_bytes > (std::numeric_limits<std::uint64_t>::max)() - kFreeSpaceReserveBytes ||
      stats.available < maximum_output_bytes + kFreeSpaceReserveBytes)
    fail("insufficient available space with 1 GiB protected headroom; refusing to write");
}

NewFileWriter::NewFileWriter(const std::filesystem::path& path) {
  validate_output_path(path);
#ifdef _WIN32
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
  fd_ = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
  if (fd_ < 0) fail("cannot create output exclusively: " + std::string(std::strerror(errno)));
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
