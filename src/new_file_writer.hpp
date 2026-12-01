#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>

namespace flitzfs::detail {

void ensure_capacity_for_new_file(const std::filesystem::path&, std::uint64_t maximum_output_bytes);

class NewFileWriter final {
 public:
  explicit NewFileWriter(const std::filesystem::path&);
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
