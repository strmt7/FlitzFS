#include "flitzfs/container.hpp"
#include "flitzfs/catalog_manifest.hpp"
#include "flitzfs/native_volume_file.hpp"
#include "new_file_writer.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
// Render the complete exception at its terminal boundary, without changing
// arguments, paths or failure classes. Preserve ordinary UTF-8 bytes and
// escape both ASCII controls and literal \xHH markers exactly once.
void report_cli_error(std::string_view text) {
  constexpr std::size_t maximum = 1024U * 1024U;
  constexpr char hex[] = "0123456789ABCDEF";
  const auto is_hex = [](char ch) noexcept {
    return (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F') ||
           (ch >= 'a' && ch <= 'f');
  };
  std::cerr << "ERROR: ";
  if (text.size() > maximum) {
    std::cerr << "[over-budget diagnostic text omitted]\n";
    return;
  }
  // No allocation in the exception path, and bounded writes instead of a
  // separate unit-buffered stream flush for each input byte.
  std::array<char, 4096> buffer{};
  std::size_t used = 0;
  const auto flush = [&] {
    if (used != 0) {
      std::cerr.write(buffer.data(), static_cast<std::streamsize>(used));
      used = 0;
    }
  };
  const auto append = [&](char ch) {
    if (used == buffer.size()) flush();
    buffer[used++] = ch;
  };
  const auto escape = [&](unsigned char byte) {
    append('\\');
    append('x');
    append(hex[byte >> 4U]);
    append(hex[byte & 0x0FU]);
  };
  // Preserve ordinary well-formed UTF-8. Escape all bytes of line and
  // directional controls, and recover from invalid UTF-8 one byte at a
  // time so a subsequent valid character is never swallowed. This does
  // not attempt identifier-confusable or general invisible-glyph filtering.
  const auto unsafe_scalar = [](std::uint32_t scalar) noexcept {
    return (scalar >= 0x80U && scalar <= 0x9FU) ||
        scalar == 0x061CU || scalar == 0x200EU || scalar == 0x200FU ||
        (scalar >= 0x2028U && scalar <= 0x202EU) ||
        (scalar >= 0x2066U && scalar <= 0x206FU);
  };
  for (std::size_t i = 0; i < text.size();) {
    const auto byte = static_cast<unsigned char>(text[i]);
    if (byte < 0x80U) {
      const bool marker = text.size() - i >= 4U && text[i] == '\\' &&
          text[i + 1U] == 'x' && is_hex(text[i + 2U]) && is_hex(text[i + 3U]);
      if (byte < 0x20U || byte == 0x7FU || marker) escape(byte);
      else append(text[i]);
      ++i;
      continue;
    }
    std::size_t length = 0;
    std::uint32_t scalar = 0;
    std::uint32_t minimum = 0;
    if (byte >= 0xC2U && byte <= 0xDFU) {
      length = 2; scalar = byte & 0x1FU; minimum = 0x80U;
    } else if (byte >= 0xE0U && byte <= 0xEFU) {
      length = 3; scalar = byte & 0x0FU; minimum = 0x800U;
    } else if (byte >= 0xF0U && byte <= 0xF4U) {
      length = 4; scalar = byte & 0x07U; minimum = 0x10000U;
    }
    bool valid = length != 0 && length <= text.size() - i;
    if (valid) {
      for (std::size_t j = 1; j < length; ++j) {
        const auto continuation = static_cast<unsigned char>(text[i + j]);
        if ((continuation & 0xC0U) != 0x80U) {
          valid = false;
          break;
        }
        scalar = (scalar << 6U) | (continuation & 0x3FU);
      }
      valid = valid && scalar >= minimum && scalar <= 0x10FFFFU &&
          !(scalar >= 0xD800U && scalar <= 0xDFFFU);
    }
    if (!valid) {
      escape(byte);
      ++i;
      continue;
    }
    for (std::size_t j = 0; j < length; ++j) {
      if (unsafe_scalar(scalar)) escape(static_cast<unsigned char>(text[i + j]));
      else append(text[i + j]);
    }
    i += length;
  }
  flush();
  std::cerr.put('\n');
}
// Windows argv is converted from UTF-16 once; paths must then be interpreted as
// UTF-8 rather than through the machine's active ANSI code page.
// POSIX native filenames retain their original bytes, including non-UTF-8 names.
std::filesystem::path os_path(const char* text) {
#ifdef _WIN32
  const std::string_view bytes(text);
  std::u8string utf8;
  utf8.reserve(bytes.size());
  for (const char byte : bytes)
    utf8.push_back(static_cast<char8_t>(static_cast<unsigned char>(byte)));
  return std::filesystem::path(utf8);
#else
  return std::filesystem::path(text);
#endif
}
void usage() {
  std::cout <<
    "FlitzFS experimental filesystem-image diagnostics (NOT a mounted filesystem)\n"
    "Operations never overwrite, format, partition, delete, or modify input files.\n"
    "This executable has no GPU, encryption, driver-install or mount commands.\n\n"
    "Usage:\n"
    "  flitzfs pack    <existing-input-file> <NEW-output.flfs> [--chunk-kib N] [--level N] [--max-mib N]\n"
    "  flitzfs info    <existing-input.flfs>\n"
    "  flitzfs verify  <existing-input.flfs> [--max-mib N]\n"
    "  flitzfs probe   <existing-input.flfs> <offset> <length>\n"
    "  flitzfs extract <existing-input.flfs> <NEW-output-file> [--max-mib N]\n\n"
    "  flitzfs catalog-list   <existing.flcatalog> [virtual-directory]\n"
    "  flitzfs catalog-verify <existing.flcatalog>\n"
    "  flitzfs catalog-probe  <existing.flcatalog> <virtual-file> <offset> <length>\n\n"
    "  flitzfs volume-verify  <existing-native-volume>\n"
    "  flitzfs volume-list    <existing-native-volume> [virtual-directory]\n"
    "  flitzfs volume-extract <existing-native-volume> <virtual-file> <NEW-output-file> [--max-mib N]\n"
    "  flitzfs volume-salvage <existing-native-volume> <virtual-file> <NEW-output-file> [--range OFFSET LENGTH] [--max-mib N]\n\n"
    "Catalog manifests: at most 8 KiB, 16 sibling .flfs files; plaintext, NOT authenticated.\n"
    "Maximum probe length: 4 MiB. Pack chunk size: 4..1024 KiB, power of two.\n"
    "Default pack/extract budget: 256 MiB. Explicit cap: 4096 MiB.\n"
    "Requires at least 1 GiB of free disk space after projected output size.\n"
    "A failed pack may leave a PARTIAL NEW file; it will never replace an old one.\n";
}
int complete_command(const char* output_error = "cannot write command output") {
  if (!std::cout.flush()) throw std::runtime_error(output_error);
  return 0;
}
std::uint64_t parse_u64(std::string_view text) {
  std::uint64_t value = 0;
  const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value, 10);
  if (ec != std::errc{} || end != text.data() + text.size())
    throw std::runtime_error("expected a nonnegative integer: " + std::string(text));
  return value;
}
std::uint64_t extraction_limit(std::string_view option, std::string_view value) {
  if (option != "--max-mib") throw std::runtime_error("unknown extraction option");
  const auto mib = parse_u64(value);
  if (mib == 0 || mib > 4096) throw std::runtime_error("max-mib must be 1..4096");
  return mib * 1024ULL * 1024ULL;
}
struct NativeExportRange {
  std::uint64_t offset, length;
};
struct NativeExportOptions {
  std::uint64_t maximum_output_bytes = flitzfs::kDefaultMaxInputBytes;
  std::optional<NativeExportRange> range;
};
NativeExportOptions native_export_options(int count, const char* const* args, bool selected_file) {
  NativeExportOptions options;
  bool has_limit = false;
  for (int position = 0; position < count;) {
    const std::string_view option = args[position++];
    if (option == "--max-mib" && !has_limit && position < count) {
      options.maximum_output_bytes = extraction_limit(option, args[position++]);
      has_limit = true;
    } else if (option == "--range" && selected_file && !options.range && count - position >= 2) {
      options.range = NativeExportRange{parse_u64(args[position]), parse_u64(args[position + 1])};
      position += 2;
      if (!options.range->length) throw std::runtime_error("native salvage range length must be positive");
    } else {
      throw std::runtime_error("invalid native extraction option: " + std::string(option));
    }
  }
  return options;
}
void print_info(const flitzfs::ContainerInfo& info) {
  std::cout << "Logical bytes: " << info.logical_bytes << "\n"
            << "Container bytes: " << info.container_bytes << "\n"
            << "Chunk bytes: " << info.chunk_bytes << "\n"
            << "Chunk count: " << info.chunk_count << "\n"
            << "CPU Zstandard chunks: " << info.zstd_chunk_count << "\n";
  if (info.logical_bytes != 0) {
    std::cout << "Stored/original: " << std::fixed << std::setprecision(3)
              << static_cast<double>(info.container_bytes) / static_cast<double>(info.logical_bytes) << "\n";
  }
}
void verify_native_volume(const std::filesystem::path& path) {
  const auto inspected = flitzfs::NativeVolumeFile::inspect_recovery(path);
  const auto& view = inspected.view;
  const auto selector = view.info();
  const auto& filesystem = view.filesystem();
  const auto storage = filesystem.storage_info();
  const bool degraded = selector.degraded || storage.degraded_root || storage.degraded_checkpoint;
  std::cout << "Verified native volume using CPU recovery\n"
            << "Selector epoch " << selector.selection.epoch << '\n'
            << "Image checkpoint " << storage.checkpoint_generation << '\n'
            << "Namespace sequence " << filesystem.sequence() << '\n'
            << "Selected protection " << (degraded ? "degraded" : "healthy") << '\n';
  if (inspected.packed_allocation_health) {
    const bool settled = inspected.packed_allocation_health == flitzfs::NativePackedAllocationHealth::settled;
    std::cout << "Packed allocation " << (settled ? "settled" : "recovery pending") << '\n';
  }
  if (filesystem.needs_session_recovery())
    std::cout << "Unresolved file contexts require writable recovery\n";
}
void print_native_entry(const flitzfs::NativeFileInfo& entry) {
  const std::string line = (entry.directory ? "directory\t" : "file\t") +
      std::to_string(entry.logical_bytes) + '\t' + entry.path + '\n';
#ifdef _WIN32
  const auto output = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD mode = 0;
  if (GetConsoleMode(output, &mode)) {
    const auto length = static_cast<int>(line.size());
    const auto units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line.data(), length, nullptr, 0);
    if (units <= 0) throw std::runtime_error("cannot encode native directory listing");
    std::wstring wide(static_cast<std::size_t>(units), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line.data(), length, wide.data(), units) != units)
      throw std::runtime_error("cannot encode native directory listing");
    wide.back() = L'\r';
    wide.push_back(L'\n');
    const auto count = static_cast<DWORD>(wide.size());
    DWORD written = 0;
    if (!WriteConsoleW(output, wide.data(), count, &written, nullptr) || written != count)
      throw std::runtime_error("cannot write native directory listing");
    return;
  }
#endif
  if (!(std::cout << line)) throw std::runtime_error("cannot write native directory listing");
}
void list_native_volume(const std::filesystem::path& path, std::string_view directory) {
  const auto view = flitzfs::NativeVolumeFile::inspect(path);
  const auto& filesystem = view.filesystem();
  const auto inode = filesystem.stat(directory).inode;
  flitzfs::NativeDirectoryCursor cursor;
  for (;;) {
    auto page = filesystem.list_inode_page(inode, cursor);
    for (const auto& entry : page.entries)
      print_native_entry(entry);
    if (!page.next) break;
    cursor = std::move(*page.next);
  }
}
using NativeRecoveryFile = flitzfs::NativeVolumeFile::RecoveryFile;

std::vector<std::byte> read_native_range(const NativeRecoveryFile& source, std::uint64_t offset,
    std::uint32_t count) {
  auto bytes = source.read(offset, count);
  if (bytes.size() != count) throw std::runtime_error("short native file read during extraction");
  return bytes;
}
bool salvage_read_failure(const flitzfs::NativeFsError& error) noexcept {
  return error.code() == flitzfs::NativeFsErrorCode::storage_failure ||
      error.code() == flitzfs::NativeFsErrorCode::corrupt;
}
void retain_native_salvage_prefix(const NativeRecoveryFile& source, flitzfs::detail::NewFileWriter& target,
    std::uint64_t offset, std::uint32_t failed_bytes) {
  constexpr auto extent = flitzfs::kNativeExtentBytes;
  static_assert(flitzfs::kNativeMaxReadBytes % extent == 0);
  // The first verified segment may start partway through an extent.
  // Count boundaries strictly before the end of the failed read.
  auto first = extent - static_cast<std::uint32_t>(offset % extent);
  if (failed_bytes <= first) return;
  auto remaining = 1 + (failed_bytes - first - 1) / extent;
  std::vector<std::vector<std::byte>> prefix;
  while (remaining) {
    const auto probe = (remaining + 1) / 2;
    const auto bytes = first + (probe - 1) * extent;
    try {
      prefix.push_back(read_native_range(source, offset, bytes));
    } catch (const flitzfs::NativeFsError& error) {
      if (!salvage_read_failure(error)) throw;
      remaining = probe - 1;
      continue;
    }
    offset += bytes;
    remaining -= probe;
    first = extent;
  }
  if (prefix.empty()) return;
  source.verify_source();
  for (const auto& bytes : prefix) target.write(bytes.data(), bytes.size());
  target.flush();
  source.verify_source();
}
enum class NativeExportPhase {
  read_source,
  retain_selected_prefix,
  write_output,
  check_output_count,
  flush_output,
  recheck_source,
};

constexpr const char* native_export_phase_name(NativeExportPhase phase) noexcept {
  switch (phase) {
    case NativeExportPhase::read_source: return "source-read";
    case NativeExportPhase::retain_selected_prefix: return "selected-prefix";
    case NativeExportPhase::write_output: return "output-write";
    case NativeExportPhase::check_output_count: return "output-count";
    case NativeExportPhase::flush_output: return "output-flush";
    case NativeExportPhase::recheck_source: return "source-recheck";
  }
  return "unknown";
}

void extract_native_file(const std::filesystem::path& volume, std::string_view file,
    const std::filesystem::path& output, const NativeExportOptions& options, flitzfs::NativeRecoveryScope scope) {
  const auto source = flitzfs::NativeVolumeFile::open_recovery_file(volume, file, scope);
  const auto& entry = source.entry();
  const auto range = options.range.value_or(NativeExportRange{0, entry.logical_bytes});
  if (range.offset > entry.logical_bytes || range.length > entry.logical_bytes - range.offset)
    throw std::runtime_error("native salvage range extends beyond the file");
  if (range.length > options.maximum_output_bytes)
    throw std::runtime_error(options.range ? "native salvage range exceeds extraction size cap"
                                          : "native file exceeds extraction size cap");
  const auto end = range.offset + range.length;
  flitzfs::detail::ensure_capacity_for_new_file(output, range.length);
  flitzfs::detail::NewFileWriter target(output,range.length);
  // This writer owns a NEW output. A failed operation retains that output as
  // today, but an acknowledged write count does not prove verified completion.
  auto phase = NativeExportPhase::read_source;
  try {
    for (auto offset = range.offset; offset < end;) {
      const auto read_budget = flitzfs::kNativeMaxReadBytes - offset % flitzfs::kNativeExtentBytes;
      const auto count = static_cast<std::uint32_t>((std::min)(end - offset, read_budget));
      std::vector<std::byte> bytes;
      phase = NativeExportPhase::read_source;
      try {
        bytes = read_native_range(source, offset, count);
      } catch (const flitzfs::NativeFsError& error) {
        if (scope == flitzfs::NativeRecoveryScope::selected_file && salvage_read_failure(error)) {
          phase = NativeExportPhase::retain_selected_prefix;
          retain_native_salvage_prefix(source, target, offset, count);
          phase = NativeExportPhase::read_source; // Retention never completes the request.
        }
        throw;
      }
      phase = NativeExportPhase::write_output;
      target.write(bytes.data(), bytes.size());
      offset += count;
    }
    phase = NativeExportPhase::check_output_count;
    if (target.written_bytes() != range.length)
      throw std::runtime_error("output byte count does not match the requested range");
    phase = NativeExportPhase::flush_output;
    target.flush();
    phase = NativeExportPhase::recheck_source;
    source.verify_source();
  } catch (const std::exception& error) {
    throw std::runtime_error("incomplete native extraction. New output retained after " +
        std::to_string(target.written_bytes()) + " bytes written. " + error.what() +
        " [phase=" + native_export_phase_name(phase) +
        "; output completion unconfirmed; byte count is not a durability claim]");
  }
  std::cout << "Recovered " << range.length << " bytes to a new file\n";
  if (options.range)
    std::cout << "Checked the requested range at byte " << range.offset << " and its dependencies\n";
  else if (scope == flitzfs::NativeRecoveryScope::selected_file)
    std::cout << "Checked the selected file and its dependencies\n";
}
} // namespace

int run_cli(int argc, const char* const* argv) {
  try {
    if (argc <= 1 || std::string_view(argv[1]) == "--help" || std::string_view(argv[1]) == "help") {
      usage();
      return complete_command();
    }
    const auto command = std::string_view(argv[1]);
    if (command == "volume-verify" && argc == 3) {
      verify_native_volume(os_path(argv[2]));
      return complete_command();
    }
    if (command == "volume-list" && (argc == 3 || argc == 4)) {
      list_native_volume(os_path(argv[2]), argc == 4 ? argv[3] : "");
      return complete_command("cannot write native directory listing");
    }
    if ((command == "volume-extract" || command == "volume-salvage") && argc >= 5) {
      const bool selected_file = command == "volume-salvage";
      const auto options = native_export_options(argc - 5, argv + 5, selected_file);
      const auto scope = selected_file ? flitzfs::NativeRecoveryScope::selected_file : flitzfs::NativeRecoveryScope::whole_image;
      extract_native_file(os_path(argv[2]), argv[3], os_path(argv[4]), options, scope);
      return complete_command("Recovered the native entry to a new file. Cannot write command output.");
    }
    if (command == "catalog-list" && (argc == 3 || argc == 4)) {
      auto catalog = flitzfs::load_catalog_manifest(os_path(argv[2]));
      for (const auto& entry : catalog.list(argc == 4 ? argv[3] : ""))
        std::cout << (entry.directory ? "directory" : "file") << '\t'
                  << entry.logical_bytes << '\t' << entry.path << '\n';
      std::cout << "Metadata only; use catalog-verify for bounded payload verification.\n";
      return complete_command();
    }
    if (command == "catalog-verify" && argc == 3) {
      auto catalog = flitzfs::load_catalog_manifest(os_path(argv[2]));
      catalog.verify_all();
      std::cout << "Catalog payloads verified under the 32 MiB total budget; NOT authenticated.\n";
      return complete_command();
    }
    if (command == "catalog-probe" && argc == 6) {
      const auto offset = parse_u64(argv[4]);
      const auto size = parse_u64(argv[5]);
      if (size > flitzfs::kMaxSingleReadBytes) throw std::runtime_error("probe length exceeds 4 MiB");
      auto catalog = flitzfs::load_catalog_manifest(os_path(argv[2]));
      const auto bytes = catalog.read(argv[3], offset, static_cast<std::uint32_t>(size));
      std::cout << "Read and CRC-checked " << bytes.size() << " catalog bytes.\n";
      return complete_command();
    }
    if (command == "pack") {
      if (argc < 4) { usage(); return 2; }
      flitzfs::PackOptions options;
      for (int i = 4; i < argc; i += 2) {
        if (i + 1 >= argc) throw std::runtime_error("option requires a value");
        const auto key = std::string_view(argv[i]);
        const auto raw = parse_u64(argv[i+1]);
        if (key == "--chunk-kib") {
          if (raw > (std::numeric_limits<std::uint32_t>::max)() / 1024ULL)
            throw std::runtime_error("chunk size overflow");
          options.chunk_bytes = static_cast<std::uint32_t>(raw * 1024ULL);
        } else if (key == "--max-mib") {
          if (raw == 0 || raw > 4096) throw std::runtime_error("max-mib must be 1..4096");
          options.max_input_bytes = raw * 1024ULL * 1024ULL;
        } else if (key == "--level") {
          if (raw > 5) throw std::runtime_error("level out of range");
          options.zstd_level = static_cast<int>(raw);
        } else throw std::runtime_error("unknown option: " + std::string(key));
      }
      print_info(flitzfs::pack_new(os_path(argv[2]), os_path(argv[3]), options));
      std::cout << "Created NEW container successfully.\n";
      return complete_command("Created the new archive. Cannot write command output.");
    }
    if (command == "info" && argc == 3) {
      print_info(flitzfs::Reader::open(os_path(argv[2])).info());
      std::cout << "Note: info validates metadata, not all compressed payloads. Use verify.\n";
      return complete_command();
    }
    if (command == "verify" && (argc == 3 || argc == 5)) {
      auto reader = flitzfs::Reader::open(os_path(argv[2]));
      auto max_bytes = flitzfs::kDefaultMaxInputBytes;
      if (argc == 5) {
        if (std::string_view(argv[3]) != "--max-mib") throw std::runtime_error("unknown verify option");
        const auto n = parse_u64(argv[4]);
        if (n == 0 || n > 4096) throw std::runtime_error("max-mib must be 1..4096");
        max_bytes = n * 1024ULL * 1024ULL;
      }
      if (reader.info().logical_bytes > max_bytes)
        throw std::runtime_error("verification exceeds explicitly configured size budget");
      reader.verify_all();
      std::cout << "Every chunk decoded and checked (CRC32 detects accidental corruption, NOT tampering).\n";
      return complete_command();
    }
    if (command == "probe" && argc == 5) {
      auto reader = flitzfs::Reader::open(os_path(argv[2]));
      const auto offset = parse_u64(argv[3]);
      const auto size = parse_u64(argv[4]);
      if (size > flitzfs::kMaxSingleReadBytes) throw std::runtime_error("probe length exceeds 4 MiB");
      const auto bytes = reader.read(offset, static_cast<std::uint32_t>(size));
      std::cout << "Read and integrity-checked " << bytes.size() << " logical bytes.\n";
      return complete_command();
    }
    if (command == "extract" && (argc == 4 || argc == 6)) {
      auto reader = flitzfs::Reader::open(os_path(argv[2]));
      const auto max_bytes = argc == 6 ? extraction_limit(argv[4], argv[5]) : flitzfs::kDefaultMaxInputBytes;
      reader.extract_new(os_path(argv[3]), max_bytes);
      std::cout << "Extracted to a NEW file; no existing file was replaced.\n";
      return complete_command("Extracted the archive to a new file. Cannot write command output.");
    }
    usage();
    return 2;
  } catch (const std::exception& e) {
    report_cli_error(e.what());
    return 1;
  }
}

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
  try {
    if (argc < 0 || argc > 64) throw std::runtime_error("too many command arguments");
    std::vector<std::string> arguments;
    arguments.reserve(static_cast<std::size_t>(argc));
    for (int i = 0; i < argc; ++i) {
      const int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
                                           argv[i], -1, nullptr, 0, nullptr, nullptr);
      if (count <= 0 || count > 131072)
        throw std::runtime_error("invalid or oversized Unicode command argument");
      std::string text(static_cast<std::size_t>(count), '\0');
      if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, argv[i], -1,
                              text.data(), count, nullptr, nullptr) != count)
        throw std::runtime_error("Unicode command argument conversion failed");
      text.pop_back(); // The conversion included its terminal NUL.
      arguments.push_back(std::move(text));
    }
    std::vector<const char*> pointers;
    pointers.reserve(arguments.size());
    for (const auto& argument : arguments) pointers.push_back(argument.c_str());
    return run_cli(argc, pointers.data());
  } catch (const std::exception& error) {
    report_cli_error(error.what());
    return 1;
  }
}
#else
int main(int argc, char** argv) {
  return run_cli(argc, argv);
}
#endif
