#pragma once
// Original bounded portable evidence controller for the P1 fixed18 private
// Windows command fixture. No OS, Win32, process, path or file operation.
// Caller facts are externally supplied; this model never mints authority.
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace flitzfs::p1_fixture {
using Byte = std::uint8_t;
using Digest = std::array<Byte, 32>;
using Mask = std::uint64_t;
inline constexpr std::size_t role_count = 34U;
inline constexpr std::size_t directory_count = 10U;
inline constexpr std::size_t direct_count = 18U;
inline constexpr std::size_t positive_count = 12U;
inline constexpr std::size_t none = role_count;
inline constexpr std::size_t stale_target = 35U;
inline constexpr std::size_t corrupt_target = 36U;
inline constexpr Mask forbidden_mask = (Mask{1} << 7U) - 1U;
inline constexpr Mask role_mask = (Mask{1} << role_count) - 1U;
inline constexpr std::uint64_t stdout_cap = 512U;
inline constexpr std::uint64_t stderr_cap = 256U;
constexpr Mask bit(std::size_t i) noexcept {
    return i < role_count ? (Mask{1} << i) : Mask{0};
}
consteval Byte nibble(char c) {
    if (c >= '0' && c <= '9')
        return static_cast<Byte>(c - '0');
    if (c >= 'a' && c <= 'f')
        return static_cast<Byte>(c - 'a' + 10);
    throw "invalid fixed digest";
}
consteval Digest digest(std::string_view s) {
    if (s.size() != 64U)
        throw "invalid fixed digest extent";
    Digest out{};
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = static_cast<Byte>((nibble(s[2U * i]) << 4U) | nibble(s[2U * i + 1U]));
    return out;
}
struct Text64 {
    std::size_t extent{};
    std::array<char, 64> body{};
    friend constexpr bool operator==(const Text64&, const Text64&) = default;
};
consteval Text64 text64(std::string_view s) {
    if (s.size() > 64U)
        throw "invalid fixed text extent";
    Text64 out{};
    out.extent = s.size();
    for (std::size_t i = 0; i < s.size(); ++i)
        out.body[i] = s[i];
    return out;
}
struct RoleSpec {
    bool directory{};
    std::size_t parent{};
    std::uint64_t extent{};
    Digest body{};
};
inline constexpr std::array<RoleSpec, role_count> roles{{
    RoleSpec{true, 34U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},  // root
    RoleSpec{true, 0U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},   // inputs
    RoleSpec{true, 0U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},   // bundles
    RoleSpec{true, 0U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},   // restores
    RoleSpec{true, 0U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},   // refusals
    RoleSpec{true, 4U, 0U,
             digest("0000000000000000000000000000000000000000000000000000000000000000")},  // corrupt_bundle
    RoleSpec{true, 2U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},      // bundle_0
    RoleSpec{true, 2U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},      // bundle_1
    RoleSpec{true, 2U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},      // bundle_2
    RoleSpec{true, 2U, 0U, digest("0000000000000000000000000000000000000000000000000000000000000000")},      // bundle_3
    RoleSpec{false, 1U, 0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},     // input_0
    RoleSpec{false, 1U, 1U, digest("6922e93e3827642ce4b883c756b31abf80036649d3614bf5fcb3adda43b8ea32")},     // input_1
    RoleSpec{false, 1U, 4097U, digest("a3ace4f5dbf4dc3bae46e1238ad12a31308d57b7a310b1011d5ccfb7b80959dc")},  // input_2
    RoleSpec{false, 1U, 65537U, digest("9fd1c19fa591536d8fefd626b320b41fdcb2ddf6558281296b2d2374a620ae24")},  // input_3
    RoleSpec{false, 5U, 224U,
             digest("108fd233176ae4c659fdf254dddf27cc5f42e51fb4c4f74c894d5dc9c2dfecf3")},  // corrupt_manifest
    RoleSpec{false, 5U, 1U,
             digest("88aa3e3b1f22c616b1817981215e7d1e75fa32b22233ebb8477f64600a5ace1f")},  // corrupt_payload
    RoleSpec{false, 5U, 192U,
             digest("0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807")},  // corrupt_commit
    RoleSpec{false, 4U, 3U, digest("08d2eb20ba68a2bf98f4b9718c779c2d254b88b67019e710f3065e03063de2bd")},  // stale_temp
    RoleSpec{false, 6U, 128U,
             digest("a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6")},                 // manifest_0
    RoleSpec{false, 6U, 0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},  // payload_0
    RoleSpec{false, 6U, 192U, digest("60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de")},  // commit_0
    RoleSpec{false, 7U, 224U,
             digest("108fd233176ae4c659fdf254dddf27cc5f42e51fb4c4f74c894d5dc9c2dfecf3")},                 // manifest_1
    RoleSpec{false, 7U, 1U, digest("6922e93e3827642ce4b883c756b31abf80036649d3614bf5fcb3adda43b8ea32")},  // payload_1
    RoleSpec{false, 7U, 192U, digest("0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807")},  // commit_1
    RoleSpec{false, 8U, 224U,
             digest("d26c13936160e4a4298b110f2d70c3c6bb1b7a527b16661b182f59e8efea3fa2")},                  // manifest_2
    RoleSpec{false, 8U, 33U, digest("536a0f12b21b6b06e0d538aa025eca17f91a610cd5daeadf4e933ecb93636231")},  // payload_2
    RoleSpec{false, 8U, 192U, digest("2cfe0ccb95fb4d3bba94fdc42ed6655c3df8c2cae09ef57f2abea692a3db5508")},  // commit_2
    RoleSpec{false, 9U, 320U,
             digest("e4df0267f380a5d9b77585b7198aed913c312c1b1e2bef465223bce896c097fa")},  // manifest_3
    RoleSpec{false, 9U, 169U, digest("ac9fc23b892aee6f3f54b56cc207263919518cd59387d4cc054e77fe5848e534")},  // payload_3
    RoleSpec{false, 9U, 192U, digest("f23dd08217adc79c6d0c3b1e33153e3faa1ff057a420773e51d84b50281a980d")},  // commit_3
    RoleSpec{false, 3U, 0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},    // restore_0
    RoleSpec{false, 3U, 1U, digest("6922e93e3827642ce4b883c756b31abf80036649d3614bf5fcb3adda43b8ea32")},    // restore_1
    RoleSpec{false, 3U, 4097U,
             digest("a3ace4f5dbf4dc3bae46e1238ad12a31308d57b7a310b1011d5ccfb7b80959dc")},  // restore_2
    RoleSpec{false, 3U, 65537U,
             digest("9fd1c19fa591536d8fefd626b320b41fdcb2ddf6558281296b2d2374a620ae24")},  // restore_3
}};
enum class Op : Byte { create, inspect, restore };
struct Arguments {
    Op op{};
    std::size_t source{none};
    std::size_t bundle{none};
    std::size_t destination{none};
    Text64 expected{};
    std::size_t argc{};
    friend constexpr bool operator==(const Arguments&, const Arguments&) = default;
};
struct StreamPin {
    std::uint64_t extent{};
    Digest body{};
    friend constexpr bool operator==(const StreamPin&, const StreamPin&) = default;
};
struct Step {
    Arguments arguments{};
    int code{};
    StreamPin out{};
    StreamPin err{};
};
inline constexpr std::array<Step, direct_count> steps{{
    Step{Arguments{Op::create, 10U, 6U, 34U, text64(""), 4U}, 0,
         StreamPin{200U, digest("0b9b1a572d2547b82fe1ef347e6d11d93fe630a39718b5ca88a4064141de7ab8")},
         StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 0 EMPTY
    Step{Arguments{Op::inspect, 34U, 6U, 34U,
                   text64("60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de"), 4U},
         0, StreamPin{201U, digest("f030219ce2b2bd2cb27fc447a9354437af57755c5d04a3125c5df55a43ce9d6e")},
         StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 1 EMPTY
    Step{Arguments{Op::restore, 34U, 6U, 30U,
                   text64("60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de"), 5U},
         0, StreamPin{201U, digest("90a602a4e8c9017cd013b6ed9f6697ccb169aa9c71f68f661681e6438b012edf")},
         StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 2 EMPTY
    Step{Arguments{Op::create, 11U, 7U, 34U, text64(""), 4U}, 0,
         StreamPin{200U, digest("1a7dddb4d8256ee0fe455b844281ffa94c8d774c3881227c3e25e8e414a204a9")},
         StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 3 RAW1
    Step{Arguments{Op::inspect, 34U, 7U, 34U,
                   text64("0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807"), 4U},
         0, StreamPin{201U, digest("fdef9951316e2c68b977f2876aa65f9224e104e57fa82df09893f40840bc37e8")},
         StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 4 RAW1
    Step{Arguments{Op::restore, 34U, 7U, 31U,
                   text64("0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807"), 5U},
         0, StreamPin{201U, digest("79e6543a196b2330e51d450acb1755300debceffe2d364138ca39122f07875e2")},
         StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 5 RAW1
    Step{
        Arguments{Op::create, 12U, 8U, 34U, text64(""), 4U}, 0,
        StreamPin{203U, digest("b110c9fb66c30c0a6174464d06607ef5a5e5cdb8b80eedc66b050b1e05fe8a95")},
        StreamPin{
            0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 6 ZERO_BLOCK_PLUS_TAIL
    Step{
        Arguments{Op::inspect, 34U, 8U, 34U, text64("2cfe0ccb95fb4d3bba94fdc42ed6655c3df8c2cae09ef57f2abea692a3db5508"),
                  4U},
        0, StreamPin{204U, digest("8d524a3a2a710a093cdec09eb419e3f1eacce037407bfa6b439f19e5561627ea")},
        StreamPin{
            0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 7 ZERO_BLOCK_PLUS_TAIL
    Step{
        Arguments{Op::restore, 34U, 8U, 32U, text64("2cfe0ccb95fb4d3bba94fdc42ed6655c3df8c2cae09ef57f2abea692a3db5508"),
                  5U},
        0, StreamPin{204U, digest("736a3a654f4905ca19e71fa3132be7d918c047fd211e0b7262b0e6e280320e1f")},
        StreamPin{
            0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 8 ZERO_BLOCK_PLUS_TAIL
    Step{Arguments{Op::create, 13U, 9U, 34U, text64(""), 4U}, 0,
         StreamPin{204U, digest("e6aefc56bda69ef05e4ddb325bf02fc5a1a0c17b808669c5c2622b9c8581a679")},
         StreamPin{
             0U,
             digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 9 MIXED_CHUNK_PLUS_TAIL
    Step{Arguments{Op::inspect, 34U, 9U, 34U,
                   text64("f23dd08217adc79c6d0c3b1e33153e3faa1ff057a420773e51d84b50281a980d"), 4U},
         0, StreamPin{205U, digest("7d4ea6d987aced1298ba7c62dbaeea06d403a1fd80116a60b9f95b38b0ed9dd9")},
         StreamPin{
             0U,
             digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 10 MIXED_CHUNK_PLUS_TAIL
    Step{Arguments{Op::restore, 34U, 9U, 33U,
                   text64("f23dd08217adc79c6d0c3b1e33153e3faa1ff057a420773e51d84b50281a980d"), 5U},
         0, StreamPin{205U, digest("4cc39f0cd9a21b6941e14fad54e41ff95daf1e7d919ab53167f80e28af2ad583")},
         StreamPin{
             0U,
             digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")}},  // 11 MIXED_CHUNK_PLUS_TAIL
    Step{Arguments{Op::create, 11U, 7U, 34U, text64(""), 4U}, 78,
         StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{76U,
                   digest("19fc2b82e74809fc66ec7f38092e0b4048ba907840c1bfe5993848fd692834bf")}},  // 12 duplicate-create
    Step{Arguments{Op::restore, 34U, 7U, 31U,
                   text64("0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807"), 5U},
         78, StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{88U,
                   digest("33cf95fe4f7bd3b5c295634b4ad04f701cb68fedb429dcef0f574e052df793bb")}},  // 13 existing-restore
    Step{Arguments{Op::restore, 34U, 7U, 35U,
                   text64("0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807"), 5U},
         78, StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{60U,
                   digest("de331e147f10aad8103287eba325c8c78e31940f5243386fb7445f6922826c3e")}},  // 14 stale-temporary
    Step{Arguments{Op::inspect, 34U, 7U, 34U,
                   text64("fe2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807"), 4U},
         78, StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{
             64U,
             digest("c66958c6951bb1fca653225117046d065be9fbcebf9672897e7531bc5f336bce")}},  // 15 wrong-external-digest
    Step{Arguments{Op::inspect, 34U, 7U, 34U, text64("0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab680"),
                   4U},
         78, StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{
             67U,
             digest(
                 "fbff5af64e97e07d107f83c23b2b39d62ad184b7904d4e8afc7cf1e3b8f79aca")}},  // 16 malformed-external-digest
    Step{Arguments{Op::restore, 34U, 5U, 36U,
                   text64("0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807"), 5U},
         78, StreamPin{0U, digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")},
         StreamPin{
             71U,
             digest(
                 "fb18d3478eaef292bf9d48cc5d23516bb7b4a6124d29b2b09f268b594801d423")}},  // 17 corrupt-authored-payload
}};
// All names, including seven separately forbidden temporary/target leaves,
// are resolved by the external exact roster owner. The portable model uses
// only fixed ordinals; no arbitrary path material can enter it.
constexpr Mask initial_mask() noexcept {
    Mask out = 0;
    for (std::size_t i = 0; i < 6U; ++i)
        out |= bit(i);
    for (std::size_t i = 10U; i < 18U; ++i)
        out |= bit(i);
    return out;
}
constexpr Mask expected_mask(std::size_t completed) noexcept {
    Mask out = initial_mask();
    if (completed > direct_count)
        return 0;
    for (std::size_t i = 0; i < completed && i < positive_count; ++i) {
        const auto group = i / 3U;
        if (i % 3U == 0U) {
            out |= bit(6U + group);
            for (std::size_t q = 0; q < 3U; ++q)
                out |= bit(18U + 3U * group + q);
        } else if (i % 3U == 2U)
            out |= bit(30U + group);
    }
    return out;
}
constexpr Mask children(Mask present, std::size_t parent) noexcept {
    Mask out = 0;
    for (std::size_t i = 1U; i < role_count; ++i)
        if ((present & bit(i)) != 0U && roles[i].parent == parent)
            out |= bit(i);
    return out;
}
struct Geometry {
    std::uint64_t files{};
    std::uint64_t dirs{};
    std::uint64_t bytes{};
};
constexpr Geometry geometry(Mask present) noexcept {
    Geometry out{};
    for (std::size_t i = 0; i < role_count; ++i)
        if ((present & bit(i)) != 0U) {
            if (roles[i].directory)
                ++out.dirs;
            else {
                ++out.files;
                out.bytes += roles[i].extent;
            }
        }
    return out;
}
struct Count {
    std::uint64_t observations{};
    std::uint64_t files{};
    std::uint64_t dirs{};
    std::uint64_t body_reads{};
    std::uint64_t body_bytes{};
    std::uint64_t directs{};
    std::uint64_t positives{};
    std::uint64_t refusals{};
    friend constexpr bool operator==(const Count&, const Count&) = default;
};
inline constexpr Count final_count{37U, 696U, 326U, 1392U, 7134162U, 18U, 12U, 6U};
constexpr Count independently_scheduled_geometry() noexcept {
    Count n{};
    auto account = [&n](Mask present) constexpr {
        const auto g = geometry(present);
        ++n.observations;
        n.files += g.files;
        n.dirs += g.dirs;
        n.body_reads += 2U * g.files;
        n.body_bytes += 2U * g.bytes;
    };
    account(initial_mask());
    for (std::size_t i = 0; i < direct_count; ++i) {
        account(expected_mask(i));
        account(expected_mask(i + 1U));
        ++n.directs;
        if (i < positive_count)
            ++n.positives;
        else
            ++n.refusals;
    }
    return n;
}
static_assert(independently_scheduled_geometry() == final_count);
static_assert(geometry(initial_mask()).files == 8U && geometry(initial_mask()).dirs == 6U &&
              geometry(initial_mask()).bytes == 70055U);
static_assert(geometry(expected_mask(direct_count)).files == 24U && geometry(expected_mask(direct_count)).dirs == 10U &&
              geometry(expected_mask(direct_count)).bytes == 141557U);

struct Identity {
    std::uint64_t volume{};
    std::uint64_t low{};
    std::uint64_t high{};
    [[nodiscard]] constexpr bool valid() const noexcept {
        return volume != 0U && (low != 0U || high != 0U);
    }
    friend constexpr bool operator==(const Identity&, const Identity&) = default;
};
enum class Presence : Byte { unknown, absent, present };
struct Entry {
    Presence presence{Presence::unknown};
    Identity identity{};
    std::uint64_t extent{};
    Digest first_body{};
    Digest second_body{};
    Mask directory_children{};
    std::uint32_t unexpected_entries{};
    // Known acquisition/retirement and observations are distinct from their
    // semantic equality. The caller has sole custody of the actual owners.
    bool acquisition_known{};
    bool close_known{};
    bool named_repeat_known{};
    bool name_exact{};
    bool marks_equal{};
    bool private_acl{};
    bool ordinary_attrs{};
    bool single_link{};
    bool default_stream{};
    bool first_read_known{};
    bool first_eof{};
    bool second_read_known{};
    bool second_eof{};
    bool reads_equal{};
    bool directory_roster_known{};
    friend constexpr bool operator==(const Entry&, const Entry&) = default;
};
struct Snapshot {
    bool observation_known{};
    bool auth_context_known{};
    bool auth_context_same{};
    Mask forbidden_known{};
    Mask forbidden_absent{};
    std::array<Entry, role_count> entries{};
};
struct Authority {
    bool source_pins{};
    bool link_qualified{};
    bool standard_provenance{};
    bool non_elevated_default_no_linked{};
    bool no_admin_group{};
    bool no_restrictions_or_appcontainer{};
    bool no_impersonation{};
    bool backup_restore_disabled{};
    bool same_auth_context{};
    bool local_ntfs{};
    bool own_private_path{};
    bool known_preflight{};
};
struct DirectEvidence {
    std::size_t ordinal{};
    Arguments arguments{};
    int code{};
    StreamPin out{};
    StreamPin err{};
    bool process_observed{};
    bool natural_terminal{};
    bool stdout_eof{};
    bool stderr_eof{};
    bool direct_close_known{};
    bool capture_retired{};
    bool source_and_executable_repeat_known{};
    bool source_and_executable_repeat{};
};
enum class Verdict : Byte { clear, known_hold, unknown_hold };
enum class State : Byte {
    unstarted,
    authorized,
    ready,
    direct_pending,
    awaiting_post,
    complete,
    known_hold,
    unknown_hold
};
constexpr Verdict merge(Verdict a, Verdict b) noexcept {
    if (a == Verdict::unknown_hold || b == Verdict::unknown_hold)
        return Verdict::unknown_hold;
    if (a == Verdict::known_hold || b == Verdict::known_hold)
        return Verdict::known_hold;
    return Verdict::clear;
}
constexpr Verdict need(bool ok) noexcept {
    return ok ? Verdict::clear : Verdict::known_hold;
}
constexpr Verdict known(bool ok) noexcept {
    return ok ? Verdict::clear : Verdict::unknown_hold;
}
constexpr Verdict authority(const Authority& a) noexcept {
    if (!a.known_preflight)
        return Verdict::unknown_hold;
    return need(a.source_pins && a.link_qualified && a.standard_provenance && a.non_elevated_default_no_linked &&
                a.no_admin_group && a.no_restrictions_or_appcontainer && a.no_impersonation &&
                a.backup_restore_disabled && a.same_auth_context && a.local_ntfs && a.own_private_path);
}
constexpr Verdict entry_verdict(const Entry& e, std::size_t role, Mask expected) noexcept {
    if (e.presence != Presence::absent && e.presence != Presence::present)
        return Verdict::unknown_hold;
    // The free helper is callable independently of Controller's fixed loop.
    // Reject invalid ordinals before any array indexing, preserving unresolved
    // owned observation precedence even for malformed caller shape.
    if (role >= role_count) {
        if (e.presence == Presence::present && !(e.acquisition_known && e.close_known && e.named_repeat_known))
            return Verdict::unknown_hold;
        return Verdict::known_hold;
    }
    const auto mask_ok = need((expected & ~role_mask) == 0U);
    const bool must = (expected & bit(role)) != 0U;
    if (e.presence == Presence::absent) {
        Entry absent{};
        absent.presence = Presence::absent;
        return merge(mask_ok, need(!must && e == absent));
    }
    Verdict v = merge(mask_ok, known(e.acquisition_known && e.close_known && e.named_repeat_known));
    v = merge(v, need(must && e.identity.valid() && e.name_exact && e.marks_equal && e.private_acl &&
                      e.ordinary_attrs && e.unexpected_entries == 0U));
    const auto& spec = roles[role];
    v = merge(v, need(e.extent == spec.extent && e.first_body == spec.body && e.second_body == spec.body));
    if (spec.directory) {
        v = merge(v, known(e.directory_roster_known));
        v = merge(v,
                  need(e.directory_children == children(expected, role) && !e.single_link && !e.default_stream &&
                       !e.first_read_known && !e.first_eof && !e.second_read_known && !e.second_eof && !e.reads_equal));
    } else {
        v = merge(v, known(e.first_read_known && e.first_eof && e.second_read_known && e.second_eof));
        v = merge(v, need(e.single_link && e.default_stream && e.reads_equal && !e.directory_roster_known &&
                          e.directory_children == 0U));
    }
    return v;
}
using Ids = std::array<Identity, role_count>;
constexpr Verdict snapshot_verdict(const Snapshot& s, Mask present, const Ids* retained, Mask retained_mask) noexcept {
    Verdict v = known(s.observation_known && s.auth_context_known && s.forbidden_known == forbidden_mask);
    v = merge(v, need(s.auth_context_same && s.forbidden_absent == forbidden_mask));
    v = merge(v, need((present & ~role_mask) == 0U && (retained_mask & ~role_mask) == 0U &&
                      (retained != nullptr || retained_mask == 0U)));
    const auto root_id = s.entries[0].identity;
    for (std::size_t i = 0; i < role_count; ++i) {
        const auto& e = s.entries[i];
        v = merge(v, entry_verdict(e, i, present));
        if (e.presence == Presence::present) {
            v = merge(v, need(root_id.valid() && e.identity.volume == root_id.volume));
            if (retained != nullptr && (retained_mask & bit(i)) != 0U)
                v = merge(v, need(e.identity == (*retained)[i]));
            for (std::size_t q = 0; q < i; ++q)
                if (s.entries[q].presence == Presence::present)
                    v = merge(v, need(e.identity != s.entries[q].identity));
        } else if (retained != nullptr && (retained_mask & bit(i)) != 0U)
            v = merge(v, need(false));
    }
    return v;
}
constexpr Verdict direct_verdict(const DirectEvidence& e, std::size_t ordinal) noexcept {
    Verdict v = known(e.process_observed && e.natural_terminal && e.stdout_eof && e.stderr_eof &&
                      e.direct_close_known && e.capture_retired && e.source_and_executable_repeat_known);
    if (ordinal >= direct_count)
        return merge(v, need(false));
    const auto& step = steps[ordinal];
    return merge(v, need(e.ordinal == ordinal && e.arguments == step.arguments && e.code == step.code &&
                         e.out.extent <= stdout_cap && e.err.extent <= stderr_cap && e.out == step.out &&
                         e.err == step.err && e.source_and_executable_repeat));
}

class Controller {
  public:
    Controller() = default;
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;
    Controller(Controller&&) = delete;
    Controller& operator=(Controller&&) = delete;
    ~Controller() = default;  // no native owners or destructor work
    [[nodiscard]] State state() const noexcept {
        return state_;
    }
    [[nodiscard]] Count count() const noexcept {
        return count_;
    }
    [[nodiscard]] std::optional<Step> next() const noexcept {
        if (state_ != State::ready || ordinal_ >= direct_count)
            return std::nullopt;
        return steps[ordinal_];
    }
    // This first phase authorizes fixture creation only after externally
    // qualified source/link/token/path evidence. No snapshot or direct
    // authority can be admitted before it.
    [[nodiscard]] bool authorize(const Authority& a) noexcept {
        if (state_ != State::unstarted)
            return order_hold();
        if (!admit(authority(a)))
            return false;
        state_ = State::authorized;
        return true;
    }
    [[nodiscard]] bool start(const Snapshot& initial) noexcept {
        if (state_ != State::authorized)
            return order_hold();
        if (!admit(snapshot_verdict(initial, initial_mask(), nullptr, 0U)))
            return false;
        remember(initial);
        if (!account(initial_mask()))
            return false;
        state_ = State::ready;
        return true;
    }
    [[nodiscard]] bool begin(const Snapshot& pre) noexcept {
        if (state_ != State::ready || ordinal_ >= direct_count)
            return order_hold();
        const auto expected = expected_mask(ordinal_);
        if (!admit(snapshot_verdict(pre, expected, &retained_, expected)))
            return false;
        if (!account(expected))
            return false;
        state_ = State::direct_pending;
        return true;
    }
    [[nodiscard]] bool accept_direct(const DirectEvidence& observed) noexcept {
        if (state_ != State::direct_pending)
            return order_hold();
        if (!admit(direct_verdict(observed, ordinal_)))
            return false;
        ++count_.directs;
        if (ordinal_ < positive_count)
            ++count_.positives;
        else
            ++count_.refusals;
        state_ = State::awaiting_post;
        return true;
    }
    [[nodiscard]] bool post(const Snapshot& after) noexcept {
        if (state_ != State::awaiting_post || ordinal_ >= direct_count)
            return order_hold();
        const auto prior = expected_mask(ordinal_);
        const auto expected = expected_mask(ordinal_ + 1U);
        if (!admit(snapshot_verdict(after, expected, &retained_, prior)))
            return false;
        if (!account(expected))
            return false;
        remember(after);
        ++ordinal_;
        if (ordinal_ == direct_count) {
            if (!admit(need(count_ == final_count)))
                return false;
            state_ = State::complete;
        } else
            state_ = State::ready;
        return true;
    }

  private:
    [[nodiscard]] bool terminal() const noexcept {
        return state_ == State::known_hold || state_ == State::unknown_hold || state_ == State::complete;
    }
    [[nodiscard]] bool admit(Verdict v) noexcept {
        if (v == Verdict::clear)
            return true;
        if (!terminal())
            state_ = v == Verdict::unknown_hold ? State::unknown_hold : State::known_hold;
        return false;
    }
    [[nodiscard]] bool order_hold() noexcept {
        if (terminal())
            return false;
        // Pending direct authority with no joined terminal cannot imply a
        // known disposition, even if a caller attempts the wrong operation.
        return admit(state_ == State::direct_pending ? Verdict::unknown_hold : Verdict::known_hold);
    }
    [[nodiscard]] bool account(Mask present) noexcept {
        const auto g = geometry(present);
        if (count_.observations >= final_count.observations || count_.files > final_count.files ||
            count_.dirs > final_count.dirs || count_.body_reads > final_count.body_reads ||
            count_.body_bytes > final_count.body_bytes || g.files > final_count.files - count_.files ||
            g.dirs > final_count.dirs - count_.dirs || 2U * g.files > final_count.body_reads - count_.body_reads ||
            2U * g.bytes > final_count.body_bytes - count_.body_bytes)
            return admit(Verdict::known_hold);
        ++count_.observations;
        count_.files += g.files;
        count_.dirs += g.dirs;
        count_.body_reads += 2U * g.files;
        count_.body_bytes += 2U * g.bytes;
        return true;
    }
    void remember(const Snapshot& s) noexcept {
        for (std::size_t i = 0; i < role_count; ++i)
            retained_[i] = s.entries[i].identity;
    }
    State state_{State::unstarted};
    std::size_t ordinal_{};
    Count count_{};
    Ids retained_{};
};

// Independent finite raw-owner retirement evidence model. The injected
// failure index or fact is invented; no handles, OS calls or disposal occur.
// Unknown dominates malformed geometry and no subsequent explicit close is
// attempted. Reserved slots denote known no-owner, not a close authority.
inline constexpr std::size_t raw_owner_cap = 64U;
enum class RawSlotState : Byte { empty, reserved, live, retired, unknown };
struct RawLedger {
    std::array<RawSlotState, raw_owner_cap> slots{};
    std::size_t used{};
    bool unknown{};
};
struct RawRetirement {
    RawLedger retained{};
    std::array<std::size_t, raw_owner_cap> attempts{};
    std::size_t attempted{};
    Verdict verdict{Verdict::known_hold};
};
constexpr Verdict raw_ledger_verdict(const RawLedger& ledger) noexcept {
    if (ledger.unknown)
        return Verdict::unknown_hold;
    for (const auto slot : ledger.slots)
        if (slot == RawSlotState::unknown)
            return Verdict::unknown_hold;
    if (ledger.used > raw_owner_cap)
        return Verdict::known_hold;
    for (std::size_t i = 0; i < raw_owner_cap; ++i) {
        const auto slot = ledger.slots[i];
        if (i < ledger.used) {
            if (slot != RawSlotState::reserved && slot != RawSlotState::live && slot != RawSlotState::retired)
                return Verdict::known_hold;
        } else if (slot != RawSlotState::empty)
            return Verdict::known_hold;
    }
    return Verdict::clear;
}
constexpr RawRetirement raw_retire_all(RawLedger before, std::optional<std::size_t> unknown_close) noexcept {
    RawRetirement out{};
    out.retained = before;
    out.verdict = raw_ledger_verdict(before);
    if (out.verdict != Verdict::clear) {
        if (out.verdict == Verdict::unknown_hold)
            out.retained.unknown = true;
        return out;
    }
    if (unknown_close && (*unknown_close >= before.used || before.slots[*unknown_close] != RawSlotState::live)) {
        out.verdict = Verdict::known_hold;
        return out;
    }
    for (std::size_t at = before.used; at != 0U; --at) {
        const auto i = at - 1U;
        if (out.retained.slots[i] != RawSlotState::live)
            continue;
        out.attempts[out.attempted++] = i;
        if (unknown_close && *unknown_close == i) {
            out.retained.slots[i] = RawSlotState::unknown;
            out.retained.unknown = true;
            out.verdict = Verdict::unknown_hold;
            return out;
        }
        out.retained.slots[i] = RawSlotState::retired;
    }
    return out;
}
constexpr RawRetirement raw_retire_one(RawLedger before, std::size_t index, bool close_known) noexcept {
    RawRetirement out{};
    out.retained = before;
    out.verdict = raw_ledger_verdict(before);
    if (out.verdict != Verdict::clear) {
        if (out.verdict == Verdict::unknown_hold)
            out.retained.unknown = true;
        return out;
    }
    if (index >= before.used || before.slots[index] != RawSlotState::live) {
        out.verdict = Verdict::known_hold;
        return out;
    }
    out.attempts[0] = index;
    out.attempted = 1U;
    if (!close_known) {
        out.retained.slots[index] = RawSlotState::unknown;
        out.retained.unknown = true;
        out.verdict = Verdict::unknown_hold;
    } else {
        out.retained.slots[index] = RawSlotState::retired;
    }
    return out;
}
}  // namespace flitzfs::p1_fixture
