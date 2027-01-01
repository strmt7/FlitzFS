#include "flitzfs/windows_path.hpp"
#include <cstddef>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace flitzfs {
namespace {
bool separator(wchar_t c) noexcept { return c == L'/' || c == L'\\'; }
wchar_t upper(wchar_t c) noexcept {
  return c >= L'a' && c <= L'z' ? static_cast<wchar_t>(c - L'a' + L'A') : c;
}
bool equal_ascii(std::wstring_view value, std::wstring_view expected) noexcept {
  if (value.size() != expected.size()) return false;
  for (std::size_t i = 0; i < value.size(); ++i) if (upper(value[i]) != expected[i]) return false;
  return true;
}
bool reserved(std::wstring_view component) noexcept {
  auto stem = component.substr(0, component.find(L'.'));
  while (!stem.empty() && stem.back() == L' ') stem.remove_suffix(1);
  for (const auto* name : {L"CON", L"PRN", L"AUX", L"NUL", L"CONIN$", L"CONOUT$", L"CLOCK$"})
    if (equal_ascii(stem, name)) return true;
  if (stem.size() != 4 || (!equal_ascii(stem.substr(0, 3), L"COM") &&
                           !equal_ascii(stem.substr(0, 3), L"LPT"))) return false;
  const auto digit = stem[3];
  return (digit >= L'0' && digit <= L'9') || digit == L'\u00b9' ||
      digit == L'\u00b2' || digit == L'\u00b3';
}
} // namespace
bool ordinary_windows_file_path(std::wstring_view path) noexcept {
  if (path.empty() || path.size() > 32767 || separator(path.back())) return false;
  std::size_t start = 0;
  if (path.size() >= 2 && path[1] == L':') {
    const auto drive = upper(path[0]);
    if (drive < L'A' || drive > L'Z' || path.size() < 4 || !separator(path[2])) return false;
    start = 3;
  } else if (separator(path[0])) {
    // Reject UNC/device/extended prefixes, including mixed slash spellings.
    if (path.size() < 2 || separator(path[1])) return false;
    start = 1;
  }
  while (start < path.size()) {
    auto stop = start;
    for (; stop < path.size() && !separator(path[stop]); ++stop) {
      const auto c = path[stop];
      if (c < 0x20 || c == L':' || c == L'"' || c == L'<' || c == L'>' ||
          c == L'|' || c == L'?' || c == L'*') return false;
    }
    const auto part = path.substr(start, stop - start);
    if (part.empty() || part.size() > 255) return false;
    if (part == L"." || part == L"..") {
      if (stop == path.size()) return false;
    } else if (part.back() == L'.' || part.back() == L' ' || reserved(part)) return false;
    start = stop + 1;
  }
  return true;
}

namespace {
bool absolute_drive(std::wstring_view path) noexcept {
  return path.size() >= 3 && upper(path[0]) >= L'A' && upper(path[0]) <= L'Z' &&
      path[1] == L':' && separator(path[2]);
}
bool append_output_parts(std::vector<std::wstring>& parts, std::wstring_view path,
                         std::size_t start, bool permit_dot) {
  while (start < path.size()) {
    auto stop = start;
    while (stop < path.size() && !separator(path[stop])) ++stop;
    const auto part = path.substr(start, stop - start);
    if (part.empty() || part == L".." || (part == L"." && !permit_dot)) return false;
    if (part != L".") parts.emplace_back(part);
    start = stop + 1;
  }
  return true;
}
} // namespace

std::optional<WindowsOutputPlan> plan_windows_new_output(
    std::wstring_view output, std::wstring_view current_directory) {
  // Preserve the generic existing gate for source paths. An output is more
  // restrictive: we do not normalize any caller-supplied parent traversal.
  if (!ordinary_windows_file_path(output)) return std::nullopt;
  std::vector<std::wstring> parts;
  std::wstring root = L"X:\\";
  std::size_t start = 0;
  if (absolute_drive(output)) {
    root[0] = upper(output[0]);
    start = 3;
  } else {
    if (!absolute_drive(current_directory) ||
        (current_directory.size() != 3 && !ordinary_windows_file_path(current_directory)))
      return std::nullopt;
    root[0] = upper(current_directory[0]);
    if (separator(output[0])) {
      // A single leading slash uses the snapshotted current DRIVE, not its
      // current parent path. UNC and extended/device prefixes were refused.
      start = 1;
    } else {
      if (!append_output_parts(parts, current_directory, 3, false)) return std::nullopt;
    }
  }
  // Also reject an unordinary current directory snapshot for rooted output:
  // a mutable caller directory is not an implicit authorization to resolve '..'.
  if (!absolute_drive(output) && start == 1) {
    std::vector<std::wstring> checked_snapshot;
    if (!append_output_parts(checked_snapshot, current_directory, 3, false))
      return std::nullopt;
  }
  if (!append_output_parts(parts, output, start, true) || parts.empty()) return std::nullopt;
  constexpr std::size_t maximum_path_units = 32767;
  std::size_t units = root.size();
  for (std::size_t i = 0; i < parts.size(); ++i) {
    const auto extra_separator = i + 1 < parts.size() ? std::size_t{1} : std::size_t{0};
    if (parts[i].size() > maximum_path_units - units ||
        extra_separator > maximum_path_units - units - parts[i].size())
      return std::nullopt;
    units += parts[i].size() + extra_separator;
  }
  auto leaf = std::move(parts.back());
  parts.pop_back();
  return WindowsOutputPlan{std::move(root), std::move(parts), std::move(leaf)};
}
} // namespace flitzfs
