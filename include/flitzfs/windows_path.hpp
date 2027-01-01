#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace flitzfs {
// Pure lexical check for host Windows file paths, NOT virtual catalog names.
// No file/device is opened. Parent reparse points and concurrent path mutation
// are outside this check; callers must still validate the actual opened handle.
bool ordinary_windows_file_path(std::wstring_view path) noexcept;
// A lexical plan for creating one ordinary new output, not proof of any
// filesystem, path, volume, permissions, handle or native API result.
// Root is an ASCII drive root. Parent components and leaf are single names;
// dot parent components disappear, while any caller spelling of ".." refuses.
// The separate current_directory snapshot is required only for drive-rooted
// or relative paths and must itself be an ordinary absolute drive directory.
struct WindowsOutputPlan {
  std::wstring drive_root;
  std::vector<std::wstring> parent_components;
  std::wstring leaf;
};
std::optional<WindowsOutputPlan> plan_windows_new_output(
    std::wstring_view output, std::wstring_view current_directory);
} // namespace flitzfs
