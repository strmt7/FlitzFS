#pragma once
// Original distinct new17 private first-party fixture authority. No OS, owner or
// execution admission. Prior fixed18 paths, role table and lifecycle stay exact.
#include "p1_ready_go_fixture_paths.hpp"
#include "directory_roster_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace flitzfs::p1_fixture17 {
namespace model = flitzfs::p1_fixture;
namespace old_paths = flitzfs::p1_native_fixture;
namespace roster = flitz::clean::native_fixture;
using Byte = model::Byte;
using Digest = model::Digest;
using Mask = model::Mask;
using Op = model::Op;
using Text64 = model::Text64;
using StreamPin = model::StreamPin;

inline constexpr std::size_t role_count = 29U;
inline constexpr std::size_t directory_count = 9U;
inline constexpr std::size_t direct_count = 17U;
inline constexpr std::size_t positive_count = 9U;
inline constexpr std::size_t forbidden_count = 9U;
inline constexpr std::size_t none = role_count + forbidden_count;
inline constexpr Mask initial_mask = 0x0001fe3fULL;
inline constexpr Mask final_mask = 0x1fffffffULL;
inline constexpr std::size_t exact_body_cap = 65537U;
struct RoleSpec {
    std::string_view relative{};
    std::size_t parent{};
    bool directory{};
    std::size_t extent{};
    Digest body{};
};
inline constexpr std::array<RoleSpec, role_count> roles{{
    RoleSpec{"", none, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"inputs", 0U, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"bundles", 0U, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"restores", 0U, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"refusals", 0U, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"refusals\\corrupt", 4U, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"bundles\\bundle1", 2U, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"bundles\\bundle2", 2U, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"bundles\\bundle3", 2U, true, 0U,
             model::digest("0000000000000000000000000000000000000000000000000000000000000000")},
    RoleSpec{"inputs\\input1.bin", 1U, false, 0U,
             model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
    RoleSpec{"inputs\\input2.bin", 1U, false, 17U,
             model::digest("42a2d96f37f383b8077e6448f3bcbc61981be3ee758414f6363e0a9a5c12a84f")},
    RoleSpec{"inputs\\input3.bin", 1U, false, 65537U,
             model::digest("2398f6ce52619c343f89bf0d17ea2e3e7061460c609db6270aa49c491cb76d5c")},
    RoleSpec{"refusals\\corrupt\\manifest.cg1", 5U, false, 224U,
             model::digest("e90bfb70cd1345b45215ace24d78eaa3b2bee55e6e561235c77215a9c9866a4c")},
    RoleSpec{"refusals\\corrupt\\payload.cg1", 5U, false, 17U,
             model::digest("2c1c32773ba972351c73b73639e767167fe1ac490d1ebaa81f87853e14deb5f7")},
    RoleSpec{"refusals\\corrupt\\commit.cg1", 5U, false, 192U,
             model::digest("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b")},
    RoleSpec{"refusals\\target.bin", 4U, false, 19U,
             model::digest("77c48f02aa2062b8934f11857cd78a849a794fef4c6b7f5577c1efe4044d4b5d")},
    RoleSpec{"refusals\\temp.bin.flitz-incomplete", 4U, false, 22U,
             model::digest("1c84e8f6dd47b37086e976d7a0780c3c1d81d295339af822fc602ffd244cfaa2")},
    RoleSpec{"bundles\\bundle1\\manifest.cg1", 6U, false, 128U,
             model::digest("a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6")},
    RoleSpec{"bundles\\bundle1\\payload.cg1", 6U, false, 0U,
             model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
    RoleSpec{"bundles\\bundle1\\commit.cg1", 6U, false, 192U,
             model::digest("60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de")},
    RoleSpec{"bundles\\bundle2\\manifest.cg1", 7U, false, 224U,
             model::digest("e90bfb70cd1345b45215ace24d78eaa3b2bee55e6e561235c77215a9c9866a4c")},
    RoleSpec{"bundles\\bundle2\\payload.cg1", 7U, false, 17U,
             model::digest("42a2d96f37f383b8077e6448f3bcbc61981be3ee758414f6363e0a9a5c12a84f")},
    RoleSpec{"bundles\\bundle2\\commit.cg1", 7U, false, 192U,
             model::digest("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b")},
    RoleSpec{"bundles\\bundle3\\manifest.cg1", 8U, false, 320U,
             model::digest("68ed17a00d94b2f274ed48e7181e05b8f16ae56ee0643a65a3416e2c89e962f9")},
    RoleSpec{"bundles\\bundle3\\payload.cg1", 8U, false, 145U,
             model::digest("58cafbc639a73547f5a8a7f591f598c979efae3a837a3fb65eb76e85df66f356")},
    RoleSpec{"bundles\\bundle3\\commit.cg1", 8U, false, 192U,
             model::digest("7058591d7f420ebebb1dd2d806adc3eb069b8b1c981d81c30831d08e21582861")},
    RoleSpec{"restores\\restored1.bin", 3U, false, 0U,
             model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
    RoleSpec{"restores\\restored2.bin", 3U, false, 17U,
             model::digest("42a2d96f37f383b8077e6448f3bcbc61981be3ee758414f6363e0a9a5c12a84f")},
    RoleSpec{"restores\\restored3.bin", 3U, false, 65537U,
             model::digest("2398f6ce52619c343f89bf0d17ea2e3e7061460c609db6270aa49c491cb76d5c")},
}};
inline constexpr std::array<std::string_view, forbidden_count> forbidden{{
    "restores\\restored1.bin.flitz-incomplete",
    "restores\\restored2.bin.flitz-incomplete",
    "restores\\restored3.bin.flitz-incomplete",
    "refusals\\wrong.bin",
    "refusals\\wrong.bin.flitz-incomplete",
    "refusals\\target.bin.flitz-incomplete",
    "refusals\\temp.bin",
    "refusals\\corrupt.bin",
    "refusals\\corrupt.bin.flitz-incomplete",
}};
struct Arguments {
    Op op{};
    std::size_t source{none}, bundle{none}, destination{none};
    Text64 expected{};
    std::size_t argc{};
};
struct Step {
    Arguments arguments{};
    int code{};
    StreamPin out{}, err{};
    Mask before{}, after{};
};
inline constexpr std::array<Step, direct_count> steps{{
    Step{Arguments{Op::create, 9U, 6U, none,
                    model::text64(""), 4U},
         0, StreamPin{200U, model::digest("0b9b1a572d2547b82fe1ef347e6d11d93fe630a39718b5ca88a4064141de7ab8")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x0001fe3fULL, 0x000ffe7fULL},
    Step{Arguments{Op::inspect, none, 6U, none,
                    model::text64("60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de"), 4U},
         0, StreamPin{201U, model::digest("f030219ce2b2bd2cb27fc447a9354437af57755c5d04a3125c5df55a43ce9d6e")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x000ffe7fULL, 0x000ffe7fULL},
    Step{Arguments{Op::restore, none, 6U, 26U,
                    model::text64("60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de"), 5U},
         0, StreamPin{201U, model::digest("90a602a4e8c9017cd013b6ed9f6697ccb169aa9c71f68f661681e6438b012edf")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x000ffe7fULL, 0x040ffe7fULL},
    Step{Arguments{Op::create, 10U, 7U, none,
                    model::text64(""), 4U},
         0, StreamPin{201U, model::digest("9b356f118488f7ce9bb4f4338e7f904894f7f2c797a5e5fcc480edd1db2718e1")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x040ffe7fULL, 0x047ffeffULL},
    Step{Arguments{Op::inspect, none, 7U, none,
                    model::text64("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b"), 4U},
         0, StreamPin{202U, model::digest("a9669e7c982f4c3001dd4f075a879f1d4d326e5471e87dafd33fec918c4d9377")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x047ffeffULL, 0x047ffeffULL},
    Step{Arguments{Op::restore, none, 7U, 27U,
                    model::text64("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b"), 5U},
         0, StreamPin{202U, model::digest("f7f5925ecc308a7c8e6ba51da5f93278cd1277ccf880427f784c1cdf9c6397b6")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x047ffeffULL, 0x0c7ffeffULL},
    Step{Arguments{Op::create, 11U, 8U, none,
                    model::text64(""), 4U},
         0, StreamPin{204U, model::digest("97219502df73129b9050d9f9be9a041277e1b569183cd2d200ffe09dc6b05f3f")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x0c7ffeffULL, 0x0fffffffULL},
    Step{Arguments{Op::inspect, none, 8U, none,
                    model::text64("7058591d7f420ebebb1dd2d806adc3eb069b8b1c981d81c30831d08e21582861"), 4U},
         0, StreamPin{205U, model::digest("ce92d4fc4f9be833f5f6605330817002025b70b64df00d9e55168dc1ab925489")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x0fffffffULL, 0x0fffffffULL},
    Step{Arguments{Op::restore, none, 8U, 28U,
                    model::text64("7058591d7f420ebebb1dd2d806adc3eb069b8b1c981d81c30831d08e21582861"), 5U},
         0, StreamPin{205U, model::digest("068e1b8792965243845b952e0573e257ad0b1922e3dc5a7f2ca7e1e0ac70049a")},
         StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         0x0fffffffULL, 0x1fffffffULL},
    Step{Arguments{Op::create, 10U, 7U, none,
                    model::text64(""), 4U},
         78, StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{76U, model::digest("19fc2b82e74809fc66ec7f38092e0b4048ba907840c1bfe5993848fd692834bf")},
         0x1fffffffULL, 0x1fffffffULL},
    Step{Arguments{Op::inspect, none, 7U, none,
                    model::text64("0b00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b"), 4U},
         78, StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{64U, model::digest("c66958c6951bb1fca653225117046d065be9fbcebf9672897e7531bc5f336bce")},
         0x1fffffffULL, 0x1fffffffULL},
    Step{Arguments{Op::restore, none, 7U, 32U,
                    model::text64("0b00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b"), 5U},
         78, StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{64U, model::digest("c66958c6951bb1fca653225117046d065be9fbcebf9672897e7531bc5f336bce")},
         0x1fffffffULL, 0x1fffffffULL},
    Step{Arguments{Op::restore, none, 7U, 15U,
                    model::text64("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b"), 5U},
         78, StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{88U, model::digest("33cf95fe4f7bd3b5c295634b4ad04f701cb68fedb429dcef0f574e052df793bb")},
         0x1fffffffULL, 0x1fffffffULL},
    Step{Arguments{Op::restore, none, 7U, 35U,
                    model::text64("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b"), 5U},
         78, StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{60U, model::digest("de331e147f10aad8103287eba325c8c78e31940f5243386fb7445f6922826c3e")},
         0x1fffffffULL, 0x1fffffffULL},
    Step{Arguments{Op::inspect, none, 5U, none,
                    model::text64("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b"), 4U},
         78, StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{71U, model::digest("fb18d3478eaef292bf9d48cc5d23516bb7b4a6124d29b2b09f268b594801d423")},
         0x1fffffffULL, 0x1fffffffULL},
    Step{Arguments{Op::restore, none, 5U, 36U,
                    model::text64("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368b"), 5U},
         78, StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{71U, model::digest("fb18d3478eaef292bf9d48cc5d23516bb7b4a6124d29b2b09f268b594801d423")},
         0x1fffffffULL, 0x1fffffffULL},
    Step{Arguments{Op::inspect, none, 7U, none,
                    model::text64("cb00fc65d04838d145d746c84ba4a352ed8cb08a502996c3d2340e620fd2368"), 4U},
         78, StreamPin{0U, model::digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{67U, model::digest("fbff5af64e97e07d107f83c23b2b39d62ad184b7904d4e8afc7cf1e3b8f79aca")},
         0x1fffffffULL, 0x1fffffffULL},
}};
[[nodiscard]] constexpr Mask bit(std::size_t role) noexcept {
    return role < role_count ? (Mask{1} << role) : Mask{0};
}
[[nodiscard]] constexpr std::string_view relative(std::size_t id) noexcept {
    if (id < role_count)
        return roles[id].relative;
    if (id < none)
        return forbidden[id-role_count];
    return {};
}
[[nodiscard]] constexpr std::string_view leaf(std::string_view path) noexcept {
    const auto at = path.rfind('\\');
    return at == std::string_view::npos ? path : path.substr(at+1U);
}
[[nodiscard]] constexpr std::string_view parent_path(std::string_view path) noexcept {
    const auto at = path.rfind('\\');
    return at == std::string_view::npos ? std::string_view{} : path.substr(0U, at);
}
struct DirectoryMembers {
    std::array<roster::ExpectedMember, roster::max_ordinary_members> rows{};
    std::size_t count{};
};
[[nodiscard]] constexpr std::optional<DirectoryMembers> members(Mask mask, std::size_t id) noexcept {
    if ((mask & ~final_mask) != 0U || (mask & 1U) == 0U || id >= role_count ||
        !roles[id].directory || (mask & bit(id)) == 0U)
        return std::nullopt;
    DirectoryMembers result{};
    for (std::size_t i = 1U; i < role_count; ++i) {
        if ((mask & bit(i)) == 0U)
            continue;
        if ((mask & bit(roles[i].parent)) == 0U)
            return std::nullopt;
        if (roles[i].parent != id)
            continue;
        const auto name = leaf(roles[i].relative);
        if (result.count == result.rows.size() || name.empty() || name.size() > roster::max_name_chars)
            return std::nullopt;
        result.rows[result.count++] = {name, roles[i].directory ? roster::MemberKind::directory : roster::MemberKind::file};
    }
    return result;
}
[[nodiscard]] constexpr bool legal_component(std::string_view name) noexcept {
    if (name.empty() || name.size() > roster::max_name_chars || name == "." || name == ".." ||
        name.back() == '.')
        return false;
    for (const auto c : name) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.'))
            return false;
    }
    return true;
}
[[nodiscard]] constexpr bool valid_shape() noexcept {
    if (!roles[0].relative.empty() || roles[0].parent != none || !roles[0].directory)
        return false;
    std::size_t dirs = 0U;
    for (std::size_t i = 0U; i < none; ++i) {
        if (i != 0U && (!legal_component(leaf(relative(i))) || relative(i).empty()))
            return false;
        for (std::size_t j = 0U; j < i; ++j)
            if (relative(i) == relative(j))
                return false;
        if (i >= role_count) {
            bool parent_found = false;
            for (const auto& candidate : roles)
                if (candidate.directory && candidate.relative == parent_path(relative(i)))
                    parent_found = true;
            if (!parent_found)
                return false;
            continue;
        }
        if (roles[i].directory) {
            ++dirs;
            if (roles[i].extent != 0U || roles[i].body != Digest{})
                return false;
        } else if (roles[i].extent > exact_body_cap)
            return false;
        if (i != 0U && (roles[i].parent >= i || !roles[roles[i].parent].directory ||
            roles[roles[i].parent].relative != parent_path(roles[i].relative)))
            return false;
    }
    if (dirs != directory_count)
        return false;
    Mask previous = initial_mask;
    for (std::size_t i = 0U; i < direct_count; ++i) {
        const auto& s = steps[i];
        if (s.before != previous || (s.before & s.after) != s.before || (s.after & ~final_mask) != 0U)
            return false;
        if ((i < positive_count && s.code != 0) || (i >= positive_count && (s.code != 78 || s.after != s.before)))
            return false;
        if (s.out.extent > model::stdout_cap || s.err.extent > model::stderr_cap ||
            (s.code == 0 && s.err.extent != 0U) || (s.code == 78 && s.out.extent != 0U))
            return false;
        const auto& a = s.arguments;
        if (a.bundle >= role_count || !roles[a.bundle].directory)
            return false;
        if (a.op == Op::create) {
            if (a.source >= role_count || roles[a.source].directory || a.destination != none ||
                a.expected.extent != 0U || a.argc != 4U)
                return false;
        } else {
            if (a.source != none ||
                (a.expected.extent != 64U && !(i == direct_count-1U && a.expected.extent == 63U &&
                    a.op == Op::inspect && s.code == 78)))
                return false;
            if (a.op == Op::inspect) {
                if (a.destination != none || a.argc != 4U)
                    return false;
            } else if (a.op != Op::restore || a.destination >= none || a.argc != 5U)
                return false;
        }
        if (s.code == 0) {
            Mask added = 0U;
            if (a.op == Op::create) {
                if ((s.before & bit(a.source)) == 0U || (s.before & bit(a.bundle)) != 0U)
                    return false;
                added = bit(a.bundle);
                std::size_t children = 0U;
                for (std::size_t k = 1U; k < role_count; ++k)
                    if (roles[k].parent == a.bundle) {
                        if (roles[k].directory || (s.before & bit(k)) != 0U)
                            return false;
                        added |= bit(k);
                        ++children;
                    }
                if (children != 3U)
                    return false;
            } else {
                if ((s.before & bit(a.bundle)) == 0U)
                    return false;
                if (a.op == Op::restore) {
                    if (a.destination >= role_count || roles[a.destination].directory ||
                        (s.before & bit(a.destination)) != 0U)
                        return false;
                    added = bit(a.destination);
                }
            }
            if (s.after != (s.before | added))
                return false;
        }
        for (std::size_t id = 0U; id < role_count; ++id) {
            if (roles[id].directory && (s.after & bit(id)) != 0U && !members(s.after,id))
                return false;
            if (id != 0U && (s.after & bit(id)) != 0U && (s.after & bit(roles[id].parent)) == 0U)
                return false;
        }
        previous = s.after;
    }
    return previous == final_mask;
}
static_assert(valid_shape());
[[nodiscard]] inline std::optional<std::wstring> role_path(std::wstring_view root, std::size_t id) {
    if (!old_paths::root_name(root) || id == 0U || id >= none)
        return std::nullopt;
    const auto rel = relative(id);
    std::wstring out(root);
    out.push_back(L'\\');
    for (const auto c : rel)
        out.push_back(static_cast<wchar_t>(c));
    if (out.size() > 240U)
        return std::nullopt;
    return out;
}
[[nodiscard]] inline std::optional<old_paths::FixedArgv> fixed_argv(std::wstring_view image,
                                                                std::wstring_view root, std::size_t ordinal) {
    if (!old_paths::root_name(root) || image.empty() || image.size() > 240U || ordinal >= direct_count)
        return std::nullopt;
    const auto& a = steps[ordinal].arguments;
    const auto bundle = role_path(root,a.bundle);
    if (!bundle)
        return std::nullopt;
    old_paths::FixedArgv out{};
    out.rows[0] = image;
    out.argc = a.argc;
    if (a.op == Op::create) {
        const auto input = role_path(root,a.source);
        if (!input)
            return std::nullopt;
        out.rows[1] = L"create";
        out.rows[2] = *input;
        out.rows[3] = *bundle;
    } else {
        out.rows[1] = a.op == Op::inspect ? L"inspect" : L"restore";
        out.rows[2] = *bundle;
        for (std::size_t i = 0U; i < a.expected.extent; ++i) {
            const auto c = a.expected.body[i];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
                return std::nullopt;
            out.rows[3].push_back(static_cast<wchar_t>(c));
        }
        if (a.op == Op::restore) {
            const auto dst = role_path(root,a.destination);
            if (!dst)
                return std::nullopt;
            out.rows[4] = *dst;
        }
    }
    return out;
}
// Exact independently frozen expected bytes; no digest reversal, product output
// acceptance or file authority. Large source is a fixed zero prefix and one tail.
template <std::size_t N> consteval std::array<Byte,N> hex_bytes(std::string_view text) {
    if (text.size() != 2U*N)
        throw "new17 hex extent";
    std::array<Byte,N> out{};
    for (std::size_t i = 0U; i < N; ++i)
        out[i] = static_cast<Byte>((model::nibble(text[i*2U])<<4U) | model::nibble(text[i*2U+1U]));
    return out;
}
inline constexpr std::array<Byte,0U> empty{};
inline constexpr auto binary17 = hex_bytes<17U>("00ff807f0123456789abcdef00465a0a00");
inline constexpr auto zero_tail = [] {
    std::array<Byte,exact_body_cap> out{};
    out.back() = 0x7dU;
    return out;
}();
inline constexpr auto manifest1 = hex_bytes<128U>(
    "464c545a43473031010000008000000001000000000000000000000000000000000000006000000000000000"
    "000000000000000000000000000000000000000000000000000000000000000000000000e3b0c44298fc1c14"
    "9afbf4c8996fb92427ae41e4649b934ca495991b7852b85500000000000000000000000000000000");
inline constexpr auto commit1 = hex_bytes<192U>(
    "464c545a4748303101000000c0000000010000000000000000000000000000008000000000000000a973840f"
    "cdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6e3b0c44298fc1c149afbf4c8996fb924"
    "27ae41e4649b934ca495991b7852b85500000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000");
inline constexpr auto manifest2 = hex_bytes<224U>(
    "464c545a43473031010000008000000001000000000000001100000000000000010000006000000011000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000042a2d96f37f383b8"
    "077e6448f3bcbc61981be3ee758414f6363e0a9a5c12a84f0000000000000000000000000000000000000000"
    "0000000011000000000000000000000000000000110000000000000042a2d96f37f383b8077e6448f3bcbc61"
    "981be3ee758414f6363e0a9a5c12a84f42a2d96f37f383b8077e6448f3bcbc61981be3ee758414f6363e0a9a"
    "5c12a84f");
inline constexpr auto commit2 = hex_bytes<192U>(
    "464c545a4748303101000000c000000001000000000000001100000000000000e000000011000000e90bfb70"
    "cd1345b45215ace24d78eaa3b2bee55e6e561235c77215a9c9866a4c42a2d96f37f383b8077e6448f3bcbc61"
    "981be3ee758414f6363e0a9a5c12a84f00000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000");
inline constexpr auto manifest3 = hex_bytes<320U>(
    "464c545a43473031010000008000000001000000000000000100010000000000020000006000000091000000"
    "00000000000000000000000000000000000000000000000000000000000000000000000058cafbc639a73547"
    "f5a8a7f591f598c979efae3a837a3fb65eb76e85df66f3560000000000000000000000000000000000000000"
    "00000000000001000100000000000000000000009000000000000000de2f256064a0af797747c2b97505dc0b"
    "9f3df0de4f489eac731c23ae9ca9cc31930ef63d057d932106e5214cd1f0cf3c461ae2ca20c33d9542b56ebf"
    "69e9bdfc0000010000000000010000000000000090000000000000000100000000000000d10b36aa74a59bcf"
    "4a88185837f658afaf3646eff2bb16c3928d0e9335e945d2d10b36aa74a59bcf4a88185837f658afaf3646ef"
    "f2bb16c3928d0e9335e945d2");
inline constexpr auto payload3 = hex_bytes<145U>(
    "46434746524d3031000001001000080000100000010000000010000001000000001000000100000000100000"
    "0100000000100000010000000010000001000000001000000100000000100000010000000010000001000000"
    "0010000001000000001000000100000000100000010000000010000001000000001000000100000000100000"
    "0100000000100000010000007d");
inline constexpr auto commit3 = hex_bytes<192U>(
    "464c545a4748303101000000c000000001000000000000000100010000000000400100009100000068ed17a0"
    "0d94b2f274ed48e7181e05b8f16ae56ee0643a65a3416e2c89e962f958cafbc639a73547f5a8a7f591f598c9"
    "79efae3a837a3fb65eb76e85df66f35600000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000");
inline constexpr auto corrupt_payload = hex_bytes<17U>("01ff807f0123456789abcdef00465a0a00");
inline constexpr auto target_sentinel = hex_bytes<19U>("46535f7461726765745f73656e74696e656c0a");
inline constexpr auto temp_sentinel = hex_bytes<22U>("46535f74656d706f726172795f73656e74696e656c0a");
using View = std::span<const Byte>;
[[nodiscard]] constexpr std::optional<View> body(std::size_t role) noexcept {
    switch (role) {
        case 9U: case 18U: case 26U: return View(empty);
        case 10U: case 21U: case 27U: return View(binary17);
        case 11U: case 28U: return View(zero_tail);
        case 12U: case 20U: return View(manifest2);
        case 13U: return View(corrupt_payload);
        case 14U: case 22U: return View(commit2);
        case 15U: return View(target_sentinel);
        case 16U: return View(temp_sentinel);
        case 17U: return View(manifest1);
        case 19U: return View(commit1);
        case 23U: return View(manifest3);
        case 24U: return View(payload3);
        case 25U: return View(commit3);
        default: return std::nullopt;
    }
}
[[nodiscard]] constexpr bool bodies_shape() noexcept {
    for (std::size_t i = 0U; i < role_count; ++i) {
        const auto b = body(i);
        if (roles[i].directory ? b.has_value() : (!b || b->size() != roles[i].extent))
            return false;
    }
    return !body(role_count) && !body(none);
}
static_assert(bodies_shape());
} // namespace flitzfs::p1_fixture17
