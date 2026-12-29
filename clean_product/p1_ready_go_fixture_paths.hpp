#pragma once
// Original closed private P1 test-only role paths. No filesystem operation.
// Relative role names are an explicit adapter mapping to the fixed18 ordinals.
#include "p1_fixed18_owner_model.hpp"
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace flitzfs::p1_native_fixture {
namespace model = flitzfs::p1_fixture;
inline constexpr std::wstring_view root_prefix = L"flitz-p1-owned-fixture-";
inline constexpr std::array<std::wstring_view, 37> relative_paths{{
    L"", L"inputs", L"bundles", L"restores", L"refusals", L"refusals\\corrupt_bundle",
    L"bundles\\bundle_0", L"bundles\\bundle_1", L"bundles\\bundle_2", L"bundles\\bundle_3",
    L"inputs\\input_0.bin", L"inputs\\input_1.bin", L"inputs\\input_2.bin", L"inputs\\input_3.bin",
    L"refusals\\corrupt_bundle\\manifest.cg1", L"refusals\\corrupt_bundle\\payload.cg1",
    L"refusals\\corrupt_bundle\\commit.cg1", L"refusals\\stale.bin.flitz-incomplete",
    L"bundles\\bundle_0\\manifest.cg1", L"bundles\\bundle_0\\payload.cg1", L"bundles\\bundle_0\\commit.cg1",
    L"bundles\\bundle_1\\manifest.cg1", L"bundles\\bundle_1\\payload.cg1", L"bundles\\bundle_1\\commit.cg1",
    L"bundles\\bundle_2\\manifest.cg1", L"bundles\\bundle_2\\payload.cg1", L"bundles\\bundle_2\\commit.cg1",
    L"bundles\\bundle_3\\manifest.cg1", L"bundles\\bundle_3\\payload.cg1", L"bundles\\bundle_3\\commit.cg1",
    L"restores\\restore_0.bin", L"restores\\restore_1.bin", L"restores\\restore_2.bin", L"restores\\restore_3.bin",
    L"", L"refusals\\stale.bin", L"refusals\\corrupt-restore.bin"
}};
inline constexpr std::array<std::wstring_view, 7> forbidden_paths{{
    L"restores\\restore_0.bin.flitz-incomplete", L"restores\\restore_1.bin.flitz-incomplete",
    L"restores\\restore_2.bin.flitz-incomplete", L"restores\\restore_3.bin.flitz-incomplete",
    L"refusals\\stale.bin", L"refusals\\corrupt-restore.bin", L"refusals\\corrupt-restore.bin.flitz-incomplete"
}};
static_assert(relative_paths.size() == model::role_count + 3U);
static_assert(model::none == 34U && model::stale_target == 35U && model::corrupt_target == 36U);
[[nodiscard]] constexpr wchar_t upper_ascii(wchar_t c) noexcept {
    return c >= L'a' && c <= L'z' ? static_cast<wchar_t>(c - L'a' + L'A') : c;
}
[[nodiscard]] constexpr bool reserved(std::wstring_view part) noexcept {
    const auto dot = part.find(L'.');
    const auto base = part.substr(0, dot);
    auto eq = [base](std::wstring_view x) constexpr {
        if (base.size() != x.size())
            return false;
        for (std::size_t i = 0; i < x.size(); ++i)
            if (upper_ascii(base[i]) != x[i])
                return false;
        return true;
    };
    if (eq(L"CON") || eq(L"PRN") || eq(L"AUX") || eq(L"NUL") || eq(L"CONIN$") ||
        eq(L"CONOUT$") || eq(L"CLOCK$"))
        return true;
    if (base.size() == 4U &&
        ((upper_ascii(base[0]) == L'C' && upper_ascii(base[1]) == L'O' && upper_ascii(base[2]) == L'M') ||
         (upper_ascii(base[0]) == L'L' && upper_ascii(base[1]) == L'P' && upper_ascii(base[2]) == L'T')) &&
        base[3] >= L'1' && base[3] <= L'9')
        return true;
    return false;
}
[[nodiscard]] constexpr bool component(std::wstring_view part) noexcept {
    if (part.empty() || part.size() > 128U || part == L"." || part == L".." ||
        part.back() == L'.' || reserved(part))
        return false;
    for (const auto c : part)
        if (!((c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') ||
              (c >= L'0' && c <= L'9') || c == L'_' || c == L'-' || c == L'.'))
            return false;
    return true;
}
[[nodiscard]] constexpr bool root_name(std::wstring_view path) noexcept {
    // Conservative short ASCII DOS path. Native held local-NTFS proof is separate.
    if (path.size() < 4U || path.size() > 170U || path[0] < L'A' || path[0] > L'Z' ||
        path[1] != L':' || path[2] != L'\\' || path.back() == L'\\')
        return false;
    std::wstring_view last{};
    std::size_t parts = 0U, at = 3U;
    while (at < path.size()) {
        const auto end = path.find(L'\\', at);
        const auto next = end == std::wstring_view::npos ? path.size() : end;
        last = path.substr(at, next - at);
        if (!component(last) || ++parts > 9U)
            return false;
        if (next == path.size())
            break;
        at = next + 1U;
    }
    if (last.size() != root_prefix.size() + 32U || !last.starts_with(root_prefix))
        return false;
    for (const auto c : last.substr(root_prefix.size()))
        if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f')))
            return false;
    return true;
}
[[nodiscard]] inline std::optional<std::wstring> role_path(std::wstring_view root, std::size_t role) {
    if (!root_name(root) || role >= relative_paths.size() || role == model::none)
        return std::nullopt;
    std::wstring out(root);
    if (!relative_paths[role].empty()) {
        out.push_back(L'\\');
        out.append(relative_paths[role]);
    }
    if (out.size() > 240U)
        return std::nullopt;
    return out;
}
[[nodiscard]] constexpr bool role_map_valid() noexcept {
    for (std::size_t i = 1U; i < model::role_count; ++i) {
        const auto p = relative_paths[i];
        const auto split = p.rfind(L'\\');
        const auto parent = split == std::wstring_view::npos ? std::wstring_view{} : p.substr(0, split);
        if (p.empty() || model::roles[i].parent >= i || parent != relative_paths[model::roles[i].parent])
            return false;
        for (std::size_t j = 0; j < i; ++j)
            if (p == relative_paths[j])
                return false;
    }
    for (std::size_t i = 0; i < forbidden_paths.size(); ++i) {
        for (std::size_t j = 0; j < model::role_count; ++j)
            if (forbidden_paths[i] == relative_paths[j])
                return false;
        for (std::size_t j = 0; j < i; ++j)
            if (forbidden_paths[i] == forbidden_paths[j])
                return false;
    }
    return true;
}
static_assert(role_map_valid());
struct FixedArgv {
    std::array<std::wstring, 5> rows{};
    std::size_t argc{};
};
[[nodiscard]] inline std::optional<FixedArgv> fixed_argv(std::wstring_view executable,
                                                         std::wstring_view root, std::size_t ordinal) {
    if (!root_name(root) || ordinal >= model::steps.size() || executable.empty() || executable.size() > 240U)
        return std::nullopt;
    const auto& step = model::steps[ordinal].arguments;
    FixedArgv out{};
    out.rows[0] = executable;
    out.argc = step.argc;
    if (step.op == model::Op::create) {
        const auto in = role_path(root, step.source);
        const auto bundle = role_path(root, step.bundle);
        if (!in || !bundle || step.argc != 4U || step.destination != model::none || step.expected.extent != 0U)
            return std::nullopt;
        out.rows[1] = L"create";
        out.rows[2] = *in;
        out.rows[3] = *bundle;
    } else {
        const auto bundle = role_path(root, step.bundle);
        if (!bundle || step.source != model::none || step.expected.extent > step.expected.body.size())
            return std::nullopt;
        out.rows[1] = step.op == model::Op::inspect ? L"inspect" : L"restore";
        out.rows[2] = *bundle;
        for (std::size_t i = 0; i < step.expected.extent; ++i) {
            const auto c = step.expected.body[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
                return std::nullopt;
            out.rows[3].push_back(static_cast<wchar_t>(c));
        }
        if (step.op == model::Op::restore) {
            const auto dest = role_path(root, step.destination);
            if (!dest || step.argc != 5U)
                return std::nullopt;
            out.rows[4] = *dest;
        } else if (step.op != model::Op::inspect || step.argc != 4U || step.destination != model::none) {
            return std::nullopt;
        }
    }
    return out;
}
} // namespace flitzfs::p1_native_fixture
