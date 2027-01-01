#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>

namespace flitzfs::detail {

void ensure_capacity_for_new_file(const std::filesystem::path&, std::uint64_t maximum_output_bytes);

class NewFileWriter final {
 public:
  // An admitted production output budget is rechecked immediately before
  // exclusive creation on the same held POSIX parent. Zero is a valid budget.
  // Omission retains the internal unbudgeted fixture API; Windows preserves
  // its existing separate volume preflight until native parent qualification.
  explicit NewFileWriter(const std::filesystem::path&,
                         std::optional<std::uint64_t> maximum_output_bytes = std::nullopt);
  NewFileWriter(const NewFileWriter&) = delete;
  NewFileWriter& operator=(const NewFileWriter&) = delete;
  ~NewFileWriter();

  void write(const void*, std::size_t);
  void flush();
  std::uint64_t written_bytes() const noexcept { return written_bytes_; }

 private:
  std::uint64_t written_bytes_ = 0;
#ifdef _WIN32
  void* handle_ = nullptr;
#else
  int fd_ = -1;
#endif
};

} // namespace flitzfs::detail
