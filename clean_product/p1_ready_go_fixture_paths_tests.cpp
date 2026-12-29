// Original portable checks for the private fixed18 role-path adapter.
// No filesystem, process, Win32 token, runtime, or loader behavior.
#include "p1_ready_go_fixture_paths.hpp"
#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>

namespace fx = flitzfs::p1_native_fixture;
namespace model = flitzfs::p1_fixture;
namespace {
constexpr std::wstring_view root = L"C:\\private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef";
constexpr std::wstring_view image = L"C:\\private\\flitz-p1-test.exe";
constexpr std::array<std::wstring_view, 18> op{{
    L"create", L"inspect", L"restore", L"create", L"inspect", L"restore",
    L"create", L"inspect", L"restore", L"create", L"inspect", L"restore",
    L"create", L"restore", L"restore", L"inspect", L"inspect", L"restore"
}};
constexpr std::array<std::wstring_view, 18> target1{{
    L"inputs\\input_0.bin", L"bundles\\bundle_0", L"bundles\\bundle_0",
    L"inputs\\input_1.bin", L"bundles\\bundle_1", L"bundles\\bundle_1",
    L"inputs\\input_2.bin", L"bundles\\bundle_2", L"bundles\\bundle_2",
    L"inputs\\input_3.bin", L"bundles\\bundle_3", L"bundles\\bundle_3",
    L"inputs\\input_1.bin", L"bundles\\bundle_1", L"bundles\\bundle_1",
    L"bundles\\bundle_1", L"bundles\\bundle_1", L"refusals\\corrupt_bundle"
}};
constexpr std::array<std::wstring_view, 18> target2{{
    L"bundles\\bundle_0", L"", L"restores\\restore_0.bin",
    L"bundles\\bundle_1", L"", L"restores\\restore_1.bin",
    L"bundles\\bundle_2", L"", L"restores\\restore_2.bin",
    L"bundles\\bundle_3", L"", L"restores\\restore_3.bin",
    L"bundles\\bundle_1", L"restores\\restore_1.bin", L"refusals\\stale.bin",
    L"", L"", L"refusals\\corrupt-restore.bin"
}};
constexpr std::array<std::wstring_view, 18> digest{{
    L"", L"60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de",
    L"60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de",
    L"", L"0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807",
    L"0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807",
    L"", L"2cfe0ccb95fb4d3bba94fdc42ed6655c3df8c2cae09ef57f2abea692a3db5508",
    L"2cfe0ccb95fb4d3bba94fdc42ed6655c3df8c2cae09ef57f2abea692a3db5508",
    L"", L"f23dd08217adc79c6d0c3b1e33153e3faa1ff057a420773e51d84b50281a980d",
    L"f23dd08217adc79c6d0c3b1e33153e3faa1ff057a420773e51d84b50281a980d",
    L"", L"0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807",
    L"0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807",
    L"fe2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807",
    L"0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab680",
    L"0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807"
}};
[[nodiscard]] std::wstring joined(std::wstring_view r, std::wstring_view p) {
    std::wstring out(r);
    if (!p.empty()) {
        out.push_back(L'\\');
        out.append(p);
    }
    return out;
}
} // namespace

int main() {
    if (!fx::root_name(root) || !fx::role_map_valid())
        return 1;
    std::size_t argv_rows = 0U, paths = 0U, refusal = 0U;
    for (std::size_t i = 0; i < model::steps.size(); ++i) {
        const auto args = fx::fixed_argv(image, root, i);
        const auto count = op[i] == L"restore" ? 5U : 4U;
        if (!args || args->argc != count || args->rows[0] != image || args->rows[1] != op[i] ||
            args->rows[2] != joined(root, target1[i]))
            return 2;
        if (op[i] == L"create") {
            if (args->rows[3] != joined(root, target2[i]) || !args->rows[4].empty())
                return 3;
        } else {
            if (args->rows[3] != digest[i] || (op[i] == L"restore" &&
                args->rows[4] != joined(root, target2[i])) ||
                (op[i] == L"inspect" && !args->rows[4].empty()))
                return 4;
        }
        argv_rows += args->argc;
    }
    for (std::size_t i = 0U; i < fx::relative_paths.size(); ++i) {
        const auto p = fx::role_path(root, i);
        if (i == model::none) {
            if (p) return 5;
            ++refusal;
        } else {
            if (!p || *p != joined(root, fx::relative_paths[i])) return 6;
            ++paths;
        }
    }
    constexpr std::array<std::wstring_view, 17> bad_roots{{
        L"", L"relative", L"c:\\private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:\\\\private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:\\..\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:\\.\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:\\space here\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:\\private.\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:\\CON\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:\\COM1.txt\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"C:\\private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdeF",
        L"C:\\private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcde",
        L"C:\\private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef\\",
        L"C:\\private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdeg",
        L"C:\\a\\b\\c\\d\\e\\f\\g\\h\\i\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef",
        L"\\\\?\\C:\\private\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef"
    }};
    for (const auto p : bad_roots) {
        if (fx::root_name(p) || fx::role_path(p, 0U) || fx::fixed_argv(image, p, 0U))
            return 7;
        ++refusal;
    }
    if (fx::role_path(root, fx::relative_paths.size()) ||
        fx::fixed_argv(image, root, model::direct_count) || fx::fixed_argv(L"", root, 0U))
        return 8;
    refusal += 3U;
    if (argv_rows != 79U || paths != 36U || refusal != 21U)
        return 9;
    std::printf("FLITZ_P1_READY_GO_PATHS_PURE state=PASS fixed18=18 argv_rows=%zu roles=%zu "
                "refused=%zu forbidden=7 win32=NO fixture=NO process=NO token=NO\n", argv_rows, paths, refusal);
    return 0;
}
