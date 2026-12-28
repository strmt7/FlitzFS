// Original committed read-only facade fixture. Fixed synthetic inputs only.
#include "clean_committed_readonly_snapshot.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
namespace cg = flitzfs::clean_generation;
namespace pv = cg::persistent;
namespace dj = cg::dirty_journal;
namespace rc = cg::recovery;
namespace cs = flitzfs::clean_product::committed_snapshot;
using cg::Byte;
using cg::Digest;
using cg::View;

static_assert(!std::is_copy_constructible_v<cs::Snapshot>);
static_assert(!std::is_copy_assignable_v<cs::Snapshot>);
static_assert(std::is_nothrow_move_constructible_v<cs::Snapshot>);
static_assert(!std::is_move_assignable_v<cs::Snapshot>);
template <class T>
concept BareReader = requires(T&& value) { std::move(value).take_current_reader(); };
static_assert(!BareReader<cs::Snapshot>);

void check(bool good, const char* why) {
    if (!good)
        throw std::runtime_error(why);
}
Byte nibble(char c) {
    if (c >= '0' && c <= '9')
        return static_cast<Byte>(c - '0');
    if (c >= 'a' && c <= 'f')
        return static_cast<Byte>(c - 'a' + 10);
    throw std::runtime_error("CS_TEST_HEX");
}
Digest digest(std::string_view text) {
    check(text.size() == 64, "CS_TEST_DIGEST");
    Digest out{};
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = static_cast<Byte>((nibble(text[i * 2]) << 4U) | nibble(text[i * 2 + 1]));
    return out;
}
Digest label(std::string_view text) {
    cg::Bytes raw;
    for (char c : text)
        raw.push_back(static_cast<Byte>(static_cast<unsigned char>(c)));
    return cg::sha256(View(raw));
}
pv::Identity id(std::uint64_t volume, std::uint64_t number) {
    pv::Identity out{volume, {}};
    for (std::size_t i = 0; i < 8; ++i)
        out.key[15 - i] = static_cast<Byte>((number >> static_cast<unsigned>(i * 8)) & 255U);
    return out;
}
dj::IdBytes id16(Byte first) {
    dj::IdBytes b{};
    for (std::size_t i = 0; i < b.size(); ++i)
        b[i] = static_cast<Byte>(static_cast<unsigned>(first) + i);
    return b;
}
std::string name(char prefix, std::uint64_t number, std::string_view suffix) {
    constexpr std::string_view hex = "0123456789abcdef";
    std::string out(17, '0');
    out[0] = prefix;
    for (std::size_t i = 0; i < 16; ++i)
        out[i + 1] = hex[static_cast<std::size_t>((number >> static_cast<unsigned>((15 - i) * 4)) & 15U)];
    out += suffix;
    return out;
}
constexpr std::uint64_t vault_volume = 0x1020304050607080ULL;
constexpr std::uint64_t index_volume = 0x8877665544332211ULL;
const auto vault_root = id(vault_volume, 1), index_root = id(index_volume, 2);
const pv::Correlation dataset = id16(0x20U);
const dj::Identity projection{id16(0x40U), 0x1122334455667788ULL, id16(0x60U), id16(0x80U)};
constexpr std::size_t two_chunk_first = cg::chunk_bytes + 257U;
constexpr std::size_t two_chunk_second = cg::chunk_bytes + 4097U;
const std::array<Digest, 3> logical_kat{digest("667c42837db2ab1066e07b48bc58e6e1474971e3d141f67340338cff335e677f"),
                                        digest("4fa78491b3d4848a83c7418a9d9f9e88cf576fe81c9d6e9e2d3c06441792ffe2"),
                                        digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")};
const std::array<Digest, 2> cross_kat{digest("8a4d0453cfd5eff739e9eea1a5eeab5697efe0f94cd131f97031aab656417691"),
                                      digest("960060341c9328dff5ec9f2af32d96c5f4b1aaf2e725d7465856403ceb41f22c")};

struct WireKat {
    std::size_t manifest_bytes{}, payload_bytes{};
    std::string_view manifest, payload, commit, authority;
};
constexpr std::array<WireKat, 3> wire_kats{
    {{320U, 4497U, "fd4cc8186891222370770d972ca8b8a88435f10db512e84bce20cc52bedf32c6",
      "a283f8a45ea030eedacc0269b639b526e91f5529a4c2b1e4536076fec2ee324b",
      "84478e3b9fcb91c124ec549d733be0a3e098c6fbd29774b89ca8f4a633c69c51",
      "fcbb5ca52cf8dd4d5257aea17eb54d8f35fb2ff58988b5d9ed3eddc524d0877b"},
     {320U, 433U, "72610f7cca99987d08cf0971acab5384d562e76acb44b090c61d278df8d98050",
      "e5616f6e7c4a970ee594bb4320e0a21fb2507a01ac849f1a0c8479d09b1d51a7",
      "2eae476611dcdba4468001a576addc12867488ed42a1af359e5d7f85c907d40f",
      "0e7bcf10b8b184ccc1920170dad37338b6b80a51e853a9b590b81caca78a8d98"},
     {128U, 0U, "23c138aedccb712933b10784512691b68f45a0d547c9c6d55b9e53566b88870a",
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
      "c21df919535c6a7b36107967e05a0af8407d5f68934ee5612707693ef5ddf9d3",
      "5b6687ef664083e6f660035d1e46aee779cf192a4f398789c58f2cfd3234b3fa"}}};
constexpr std::array<std::array<std::string_view, 9>, 5> journal_kats{
    {{{"e88b3b503923f51c3d825aaba7da4e8d279bcd2de11c600e83ba1ea422383c08",
       "8597f676b32c8183120f64991c8202914604700e33cadef4004ed7d98228ec6e",
       "7dd3d63f2cf92131ae3875d25ab9559e1c111444adcdb367b6067a9519d50ed6",
       "b1c8e000547897c4b13653bfef62d1ee227a7d37d19c3c2d48509b2abca924f0",
       "f84e42f8d57d8e03333d73a2f39bbd5d9c7365d0b076c4ba482f0e013b1c530d",
       "be5e8435c67f2708422d6e868071e457f171980663f595e501f3f5bc7e38a9a4",
       "68889aefd2b5b53247b9578c37522e4106232f4846d57979bf0946f1aa1798fa",
       "8b5b6717643e83418aeddeb96b706fc1243d9c57ca7f3e36bd25050b1f8ca2b1",
       "7de09ead6612ea2d489576583d762505563d04141f08ba4ab94caa9db39bacd6"}},
     {{"0d49146a5c5d673da6238a01c04b763ebf36cd61592a7578f2f0a284fcd3e919",
       "55e8ebad9ef1f9068aa50d25dd2f66e8fc0c843d097e30501ee329781ce9bbac",
       "39c7907815569a3e756f3880c1f07f39202744eb1135364358311d1eccc668b0",
       "bbeff3e3c5ea2ba28baa7bc9155c8efb822357af6b2dc9f4e08c2199ac92b579",
       "48d0e5262cdba5a05e9e86fe9ea4204162045f50cb706acdd43f96bc557b3e2e",
       "afef2d722de121e8e088d826e329ac826c757a181fc1a6b56dfb1574a955445c",
       "46742bc42995cc13397d8883b6f334f6bbed593a0c8e1d816edd4dc77a777068",
       "c1e732f7feb97a7d037fca20602411232c0c8b4983eeff635217dbefed4eac91",
       "8ff354d9527a3bdc1c2a1c93de4ef123e312a702600b91eae7aa300153d0f79d"}},
     {{"e88b3b503923f51c3d825aaba7da4e8d279bcd2de11c600e83ba1ea422383c08",
       "7179b034d10e2e9873dc4178ecfe00647e7a3e695edda4434152fb0eeaf0019a",
       "b50c88bd8932fdd3b6616c7ab83e75c146eca8e4035f3e2ab7bf8ff1dbf565f2",
       "87adb336710f8234f8e9d6b6bca6c34fbabbf817b2db5ac5e88f9780852b97d6",
       "9d59057ad0b1fdfca2da0f058c599dfa75e9705431e19c7bb11c4f8099a59365",
       "85fe8a199191f6d145462f81600d009c791d54578e3cc22d84786bf02a224164",
       "6a3f530eb38ca407ce0611896f807f451b22c52397d0d6050753ca9c075db104",
       "f818c5b5870f1fba138385cf9f85ba1a24af759b2d51f630f6c3858386549632",
       "676a4840db047af11aac24bbdab8e461148f3b8ba60840b7e64f4aa7dd644984"}},
     {{"e88b3b503923f51c3d825aaba7da4e8d279bcd2de11c600e83ba1ea422383c08",
       "8597f676b32c8183120f64991c8202914604700e33cadef4004ed7d98228ec6e",
       "7dd3d63f2cf92131ae3875d25ab9559e1c111444adcdb367b6067a9519d50ed6",
       "b1c8e000547897c4b13653bfef62d1ee227a7d37d19c3c2d48509b2abca924f0",
       "d48fd2464fcd8bb8d021c9ef87ee5ee26a260f29d81474d7e29dacf6b4178f16",
       "be9f24490a72f925f8f67bd5dbd0fe71f682533e9829e7fe3f4973c7bf87d100",
       "869f5aacbfabe3d3522bfe4b65314999404cb52262c13b59f72b3db33199f600",
       "0995eefb202b4f01d64392f688789f20515a295d6733739982aacb0094424a33",
       "1fe37d88f10d99e12b56e9b1840112f6e4bc77a8b843056e957044784d6693cb"}},
     {{"e88b3b503923f51c3d825aaba7da4e8d279bcd2de11c600e83ba1ea422383c08",
       "8597f676b32c8183120f64991c8202914604700e33cadef4004ed7d98228ec6e",
       "7dd3d63f2cf92131ae3875d25ab9559e1c111444adcdb367b6067a9519d50ed6",
       "b1c8e000547897c4b13653bfef62d1ee227a7d37d19c3c2d48509b2abca924f0",
       "6f23df85f102039fa65a48b0deab99b044b50f2bf45029e64c9ac87787e26f48",
       "3f8ddfc858f403de57380b3b4362704173a6f4a8af760bd6d659b99a4f1a6b9b",
       "89055eff51db8b072e005fdee533adf1f9af743a4d6856fa6f60ed0b5a3bc380",
       "ca5f13e1ae3c784e8857285c1bd803a386d86e02f3d586ce9a1235764cf3ee42",
       "04543963bb027b511dbd8d865581b42c9e6c34795b7aa9697f5e71e42d1ce55f"}}}};

cg::Bytes fixed_raw(std::size_t row) {
    check(row < 3, "CS_TEST_ROW");
    cg::Bytes raw(row == 0 ? two_chunk_first : row == 1 ? two_chunk_second : 0U);
    for (std::size_t i = 0; i < raw.size(); ++i)
        raw[i] = row == 0              ? static_cast<Byte>((i * 37U + 11U) & 255U)
                 : i < cg::chunk_bytes ? Byte{0}
                                       : static_cast<Byte>(((i - cg::chunk_bytes) * 13U + 7U) & 255U);
    check(cg::sha256(View(raw)) == logical_kat[row], "CS_TEST_RAW_KAT");
    return raw;
}
rc::Witness fixture_witness(View body) {
    // Constructor facts, not real native owner/close/durability evidence.
    return {body.size(), cg::sha256(body), true, true, true, true, true, true};
}
struct Owned {
    cg::Bytes raw{};
    cg::Generation generation{};
    rc::Commit commit{};
    pv::Record record{};
    pv::RecordBytes authority{};
    Digest authority_sha{};
    std::array<std::string, 4> names{};
};
using Log = std::array<dj::Encoded, 9>;
using Auths = std::array<Digest, 3>;
struct Fixture {
    std::array<Owned, 3> rows{};
    std::array<std::array<std::string, 2>, 3> orphan_names{};
    Auths authorities{};
    Log journal{};
    Fixture() {
        Digest previous_manifest{}, previous_commit{}, previous_authority{};
        for (std::size_t i = 0; i < rows.size(); ++i) {
            auto& x = rows[i];
            const auto number = static_cast<std::uint64_t>(i) + 1U;
            x.raw = fixed_raw(i);
            x.generation = cg::build_generation(View(x.raw), number, previous_manifest);
            x.commit =
                rc::issue(x.generation, number, previous_commit, previous_manifest,
                          fixture_witness(View(x.generation.manifest)), fixture_witness(View(x.generation.payload)));
            x.record = {number,
                        x.raw.size(),
                        x.generation.manifest.size(),
                        x.generation.payload.size(),
                        logical_kat[i],
                        x.generation.manifest_sha,
                        cg::sha256(View(x.generation.payload)),
                        x.commit.sha,
                        previous_manifest,
                        previous_commit,
                        previous_authority,
                        vault_root,
                        index_root,
                        id(index_volume, 100U + number),
                        id(vault_volume, 200U + number * 3U),
                        id(vault_volume, 201U + number * 3U),
                        id(vault_volume, 202U + number * 3U),
                        dataset};
            x.authority = pv::encode_record(x.record);
            x.authority_sha = cg::sha256(View(x.authority));
            check(pv::decode_record(View(x.authority)) == x.record, "CS_TEST_AUTHORITY");
            const auto& known = wire_kats[i];
            check(x.generation.manifest.size() == known.manifest_bytes &&
                      x.generation.payload.size() == known.payload_bytes &&
                      x.generation.manifest_sha == digest(known.manifest) &&
                      cg::sha256(View(x.generation.payload)) == digest(known.payload) &&
                      x.commit.sha == digest(known.commit) && x.authority_sha == digest(known.authority),
                  "CS_TEST_FULL_WIRE_KAT");
            // Independent fixed expected fixture digest, not a promotion of
            // this constructor's calculated digest into native authority.
            authorities[i] = digest(known.authority);
            x.names = {name('a', number, ".auth"), name('g', number, ".payload"), name('g', number, ".manifest"),
                       name('g', number, ".commit")};
            orphan_names[i] = {name('g', number + 1U, ".payload"), name('g', number + 1U, ".manifest")};
            previous_manifest = x.record.manifest_sha;
            previous_commit = x.commit.sha;
            previous_authority = x.authority_sha;
        }
        journal = make_log(authorities);
        check_log(journal, 0);
    }
    static void check_log(const Log& log, std::size_t ordinal) {
        check(ordinal < journal_kats.size(), "CS_TEST_LOG_ORDINAL");
        for (std::size_t i = 0; i < log.size(); ++i)
            check(log[i].whole_sha == digest(journal_kats[ordinal][i]) &&
                      cg::sha256(View(log[i].wire)) == digest(journal_kats[ordinal][i]),
                  "CS_TEST_JOURNAL_KAT");
    }
    [[nodiscard]] Log make_log(const Auths& auths, std::size_t foreign_logical = 0) const {
        check(foreign_logical <= 2, "CS_TEST_FOREIGN_LOGICAL");
        Log out{};
        Digest previous{};
        for (std::size_t tx = 0; tx < 3; ++tx) {
            const auto prior = static_cast<std::uint64_t>(tx) + 1U;
            const auto logical = tx < 2 ? tx + 1U : 0U;
            const auto stages = tx < 2 ? 4U : 1U;
            dj::Record row{};
            row.prior_generation = prior;
            row.logical_extent = rows[logical].raw.size();
            row.identity = projection;
            row.metadata = {1000U, 2000U + static_cast<std::uint64_t>(tx), label("snapshot-synthetic-acl")};
            row.logical_sha = logical_kat[logical];
            row.prior_authority = auths[tx];
            if (tx == 1U && foreign_logical != 0) {
                if (foreign_logical == 1U)
                    row.logical_extent = 1U;
                else
                    row.logical_sha = digest("df7e70e5021544f4834bbee64a9e3789febc4be81470df629cad6ddb03320a5c");
            }
            for (std::size_t st = 0; st < stages; ++st) {
                row.stage = static_cast<dj::Stage>(st + 1U);
                row.previous_record = previous;
                row.next_authority = st == 0 ? Digest{} : auths[tx + 1U];
                const auto issued = dj::encode_record(row);
                check(issued.has_value(), "CS_TEST_JOURNAL_ISSUE");
                out[tx * 4U + st] = *issued;
                previous = issued->whole_sha;
            }
        }
        return out;
    }
    [[nodiscard]] cs::Expected expected(std::size_t selected, std::size_t tail, pv::Mode mode, std::size_t cut,
                                        const Log& log, const Auths& journal_auths) const {
        check(selected >= 1 && selected <= tail && tail <= rows.size() && cut >= 1 && cut <= log.size(),
              "CS_TEST_EXPECTED_SHAPE");
        const auto provenance = mode == pv::Mode::retained_current ? pv::Provenance::independently_retained
                                                                   : pv::Provenance::explicitly_reviewed;
        return {{mode, provenance, vault_root, index_root, dataset, selected, tail, authorities[selected - 1],
                 authorities[tail - 1]},
                {projection, journal_auths[0], log[cut - 1].whole_sha, tail, journal_auths[tail - 1]}};
    }
    [[nodiscard]] cs::Expected expected(std::size_t selected, std::size_t tail, pv::Mode mode, std::size_t cut) const {
        return expected(selected, tail, mode, cut, journal, authorities);
    }
};
pv::File file(std::string_view name0, const pv::Identity& id0, std::size_t extent, std::optional<View> body = {}) {
    return {name0, id0, extent, true, true, true, true, true, true, true, true, body.has_value(), body};
}
struct Observed {
    pv::Scope scope{};
    std::vector<pv::ObservedGeneration> history{};
    std::vector<pv::File> orphans{};
};
Observed observed(const Fixture& f, std::size_t selected, std::size_t tail, std::size_t orphan_count = 0) {
    check(selected >= 1 && selected <= tail && tail <= f.rows.size() && orphan_count <= 2, "CS_TEST_OBSERVED");
    Observed o;
    o.scope.vault = vault_root;
    o.scope.index = index_root;
    o.scope.index_roles = tail;
    o.scope.data_roles = 3U * tail + orphan_count;
    o.scope.vault_depth = 2;
    o.scope.index_depth = 3;
    o.scope.private_scope = o.scope.ordinary_local_ntfs = o.scope.known_root_chains = o.scope.root_disjoint = true;
    o.scope.outside_projection_and_package = o.scope.roots_user_selected = o.scope.own_acl = true;
    o.scope.exact_rosters = o.scope.repeated_rosters = o.scope.all_guards_held_through_join = true;
    o.scope.all_known_close = o.scope.final_named_repeat = true;
    o.scope.next_authority_absent = o.scope.next_commit_absent = true;
    o.scope.next_payload_absent = orphan_count == 0;
    o.scope.next_manifest_absent = orphan_count < 2;
    for (std::size_t i = 0; i < tail; ++i) {
        const auto& x = f.rows[i];
        const bool chosen = i + 1U == selected;
        const auto body = [&](View v) -> std::optional<View> {
            if (chosen)
                return v;
            return {};
        };
        o.history.push_back(
            {file(x.names[0], x.record.authority, pv::record_bytes, View(x.authority)),
             {file(x.names[1], x.record.payload, x.record.payload_extent, body(View(x.generation.payload))),
              file(x.names[2], x.record.manifest, x.record.manifest_extent, body(View(x.generation.manifest))),
              file(x.names[3], x.record.commit, rc::commit_bytes, body(View(x.commit.body)))}});
    }
    for (std::size_t i = 0; i < orphan_count; ++i)
        o.orphans.push_back(file(f.orphan_names[tail - 1][i], id(vault_volume, 800U + i), 7U));
    return o;
}
std::vector<dj::Witness> witness(const Log& log, std::size_t cut) {
    check(cut <= log.size(), "CS_TEST_CUT");
    std::vector<dj::Witness> result;
    result.reserve(cut);
    for (std::size_t i = 0; i < cut; ++i)
        result.push_back({View(log[i].wire), log[i].whole_sha});
    return result;
}
cs::Snapshot open(const cs::Expected& expected, const Observed& observed0, std::span<const dj::Witness> journal) {
    return cs::reopen_read_only(expected, observed0.scope, observed0.history, observed0.orphans, journal);
}
template <class F> void refuses(F fn) {
    bool held = false;
    try {
        fn();
    } catch (const std::invalid_argument&) {
        held = true;
    }
    check(held, "CS_TEST_RANGE_HOLD");
}
void receipt_limits(const cs::Receipt& r) {
    check(r.needs_fresh_revalidation && r.read_only && r.no_delete, "CS_TEST_ALWAYS_DIRTY");
}
std::size_t holds = 0, reads = 0;
void hold(const cs::Snapshot& snapshot, cs::Reason reason, dj::HoldReason jr = dj::HoldReason::none,
          pv::Reason vr = pv::Reason::none) {
    const auto r = snapshot.receipt();
    receipt_limits(r);
    check(r.decision == cs::Decision::hold && r.reason == reason && r.journal_reason == jr && r.vault_reason == vr &&
              r.selected == 0 && r.tail == 0 && r.logical_extent == 0 && r.verified_journal_records == 0 &&
              r.journal_tail_stage == dj::Stage{} && cg::zero(View(r.selected_authority)) &&
              cg::zero(View(r.tail_authority)) && !snapshot.has_snapshot(),
          "CS_TEST_HOLD");
    refuses([&] { (void)snapshot.size(); });
    refuses([&] { (void)snapshot.read(0, 0); });
    refuses([&] { (void)snapshot.read_digest(0, 0); });
    ++holds;
}
void range(const cs::Snapshot& snapshot, View expected, std::size_t offset, std::size_t extent) {
    check(std::ranges::equal(snapshot.read(offset, extent), expected.subspan(offset, extent)) &&
              snapshot.read_digest(offset, extent) == cg::sha256(expected.subspan(offset, extent)),
          "CS_TEST_RANGE");
    ++reads;
}
void positive(const cs::Snapshot& snapshot, const Fixture& f, std::size_t selected, std::size_t tail, std::size_t cut,
              cs::Decision decision) {
    const auto r = snapshot.receipt();
    receipt_limits(r);
    const auto& raw = f.rows[selected - 1].raw;
    check(snapshot.has_snapshot() && snapshot.size() == raw.size() && r.decision == decision &&
              r.reason == cs::Reason::none && r.journal_reason == dj::HoldReason::none &&
              r.vault_reason == pv::Reason::none && r.selected == selected && r.tail == tail &&
              r.logical_extent == raw.size() && r.verified_journal_records == cut &&
              r.journal_tail_stage == static_cast<dj::Stage>((cut - 1U) % 4U + 1U) &&
              r.selected_authority == f.authorities[selected - 1] && r.tail_authority == f.authorities[tail - 1],
          "CS_TEST_RECEIPT");
    range(snapshot, View(raw), 0U, 0U);
    range(snapshot, View(raw), raw.size(), 0U);
    if (!raw.empty()) {
        range(snapshot, View(raw), 0U, cg::chunk_bytes);
        range(snapshot, View(raw), cg::chunk_bytes - 19U, 64U);
        range(snapshot, View(raw), raw.size() - 17U, 17U);
        check(snapshot.read_digest(cg::chunk_bytes - 19U, 64U) == cross_kat[selected - 1], "CS_TEST_CROSS_KAT");
    }
}
}  // namespace

int main() {
    const Fixture f;
    const std::array<std::size_t, 9> tails{1, 1, 2, 2, 2, 2, 3, 3, 3};
    // Every journal cut stays read-only and requires fresh projection revalidation.
    for (std::size_t cut = 1; cut <= f.journal.size(); ++cut) {
        const auto tail = tails[cut - 1];
        const auto e = f.expected(tail, tail, pv::Mode::retained_current, cut);
        const auto o = observed(f, tail, tail);
        const auto w = witness(f.journal, cut);
        const auto snapshot = open(e, o, w);
        positive(snapshot, f, tail, tail, cut, cs::Decision::retained_current_dirty_read_only);
    }
    {
        const auto w = witness(f.journal, 9);
        auto e = f.expected(1, 3, pv::Mode::explicit_read_only, 9);
        auto o = observed(f, 1, 3, 2);
        auto p = open(e, o, w);
        positive(p, f, 1, 3, 9, cs::Decision::explicitly_reviewed_prior_read_only);
        e = f.expected(2, 3, pv::Mode::explicit_read_only, 9);
        o = observed(f, 2, 3);
        auto q = open(e, o, w);
        positive(q, f, 2, 3, 9, cs::Decision::explicitly_reviewed_prior_read_only);
        e = f.expected(3, 3, pv::Mode::explicit_read_only, 9);
        o = observed(f, 3, 3);
        auto t = open(e, o, w);
        positive(t, f, 3, 3, 9, cs::Decision::explicitly_reviewed_tail_read_only);
    }
    // A real move-only snapshot owns the private Reader; caller vectors,
    // spans, strings and journal observations all retire before later reads.
    {
        auto detached = [] {
            Fixture local;
            const auto e = local.expected(2, 2, pv::Mode::retained_current, 4);
            const auto o = observed(local, 2, 2);
            const auto w = witness(local.journal, 4);
            return open(e, o, w);
        }();
        const auto copied_receipt = detached.receipt();
        cs::Snapshot moved(std::move(detached));
        check(copied_receipt.selected == 2 && copied_receipt.logical_extent == two_chunk_second,
              "CS_TEST_RECEIPT_COPY");
        hold(detached, cs::Reason::expected);
        const auto raw = fixed_raw(1);
        range(moved, View(raw), cg::chunk_bytes - 19U, 64U);
        check(moved.read_digest(cg::chunk_bytes - 19U, 64U) == cross_kat[1], "CS_TEST_DETACHED");
        const auto max = std::numeric_limits<std::size_t>::max();
        refuses([&] { (void)moved.read(max, 0); });
        refuses([&] { (void)moved.read(0, max); });
        refuses([&] { (void)moved.read(0, cg::chunk_bytes + 1U); });
        refuses([&] { (void)moved.read(moved.size() + 1U, 0); });
        refuses([&] { (void)moved.read(moved.size() - 1U, 2U); });
        refuses([&] { (void)moved.read_digest(moved.size(), 1U); });
    }

    const auto base = f.expected(2, 2, pv::Mode::retained_current, 4);
    const auto original = observed(f, 2, 2);
    const auto normal = witness(f.journal, 4);
    // Exact independent expected anchors and explicit provenance shape.
    for (std::size_t i = 0; i < 11; ++i) {
        auto e = base;
        switch (i) {
        case 0:
            e.vault.mode = pv::Mode::none;
            break;
        case 1:
            e.vault.selected = 1;
            break;
        case 2:
            e.vault.provenance = pv::Provenance::explicitly_reviewed;
            break;
        case 3:
            e.vault.selected = 0;
            break;
        case 4:
            e.vault.tail = pv::max_generations + 1U;
            break;
        case 5:
            e.vault.dataset = {};
            break;
        case 6:
            e.vault.index = e.vault.vault;
            break;
        case 7:
            e.vault.selected_authority_sha = {};
            break;
        case 8:
            e.journal.identity.serial = 0;
            break;
        case 9:
            e.journal.genesis_prior = {};
            break;
        default:
            e.journal.expected_tail = {};
            break;
        }
        hold(open(e, original, normal), cs::Reason::expected);
    }
    for (std::size_t i = 0; i < 3; ++i) {
        auto e = base;
        if (i == 0)
            e.journal.current_generation = 1;
        if (i == 1)
            e.journal.current_authority = label("wrong-current");
        if (i == 2)
            e.vault.selected_authority_sha = label("wrong-selected");
        hold(open(e, original, normal), cs::Reason::authority_join);
    }
    {
        auto o = original;
        o.history.clear();
        hold(open(base, o, normal), cs::Reason::roster);
        o = original;
        o.history.resize(pv::max_generations + 1U);
        hold(open(base, o, normal), cs::Reason::roster);
        o = original;
        o.history.pop_back();
        hold(open(base, o, normal), cs::Reason::roster);
        o = original;
        o.orphans.resize(3);
        hold(open(base, o, normal), cs::Reason::roster);
        hold(open(base, original, {}), cs::Reason::roster);
        std::vector<dj::Witness> excessive(dj::max_records + 1U);
        hold(open(base, original, excessive), cs::Reason::roster);
    }
    {
        auto w = normal;
        w[0].expected_whole = label("wrong-row");
        hold(open(base, original, w), cs::Reason::journal, dj::HoldReason::record);
        w = normal;
        std::swap(w[0], w[1]);
        hold(open(base, original, w), cs::Reason::journal, dj::HoldReason::chain);
        auto e = base;
        e.journal.expected_tail = label("wrong-tail");
        hold(open(e, original, normal), cs::Reason::journal, dj::HoldReason::chain);
        e = base;
        e.journal.expected_tail = f.journal[0].whole_sha;
        w = witness(f.journal, 1);
        hold(open(e, original, w), cs::Reason::journal, dj::HoldReason::current_mismatch);
    }
    // Two internally consistent journal histories can assert the same tail
    // but belong to different genesis or intermediate authority chains.
    // Individually valid is NOT sufficient for the joined read-only snapshot.
    for (std::size_t altered = 0; altered < 2; ++altered) {
        auto auths = f.authorities;
        auths[altered] = label(altered == 0 ? "foreign-genesis" : "foreign-intermediate");
        const auto bad = f.make_log(auths);
        Fixture::check_log(bad, altered + 1U);
        const auto e = f.expected(3, 3, pv::Mode::retained_current, 9, bad, auths);
        const auto o = observed(f, 3, 3);
        const auto w = witness(bad, 9);
        const auto independently = dj::inspect_history(w, e.journal);
        check(independently.state == dj::RestartState::dirty_fresh_revalidation_required &&
                  independently.current_generation == 3,
              "CS_TEST_FOREIGN_JOURNAL_VALID");
        hold(open(e, o, w), cs::Reason::authority_join);
    }
    // Even exact genesis, every authority digest and tail are insufficient
    // if a committed capture's logical extent or digest is inconsistent.
    for (std::size_t field = 1; field <= 2; ++field) {
        const auto bad = f.make_log(f.authorities, field);
        Fixture::check_log(bad, field + 2U);
        const auto e = f.expected(3, 3, pv::Mode::retained_current, 9, bad, f.authorities);
        const auto o = observed(f, 3, 3);
        const auto w = witness(bad, 9);
        const auto independently = dj::inspect_history(w, e.journal);
        check(independently.state == dj::RestartState::dirty_fresh_revalidation_required &&
                  independently.current_generation == 3,
              "CS_TEST_FOREIGN_LOGICAL_VALID");
        hold(open(e, o, w), cs::Reason::authority_join);
    }
    {
        auto e = f.expected(1, 3, pv::Mode::explicit_read_only, 9);
        const auto o = observed(f, 1, 3);
        const auto w = witness(f.journal, 9);
        e.vault.selected_authority_sha = label("wrong-prior-selected");
        hold(open(e, o, w), cs::Reason::authority_join);
    }
    {
        auto o = original;
        o.history[0].authority.repeated_body = false;
        hold(open(base, o, normal), cs::Reason::authority_join);
        auto corrupted = f.rows[0].authority;
        corrupted[100] ^= Byte{1};
        o = original;
        o.history[0].authority.body = View(corrupted);
        hold(open(base, o, normal), cs::Reason::authority_join);
    }
    // Vault conflicts cannot fall back to another generation.
    {
        auto o = original;
        o.scope.own_acl = false;
        hold(open(base, o, normal), cs::Reason::vault, dj::HoldReason::none, pv::Reason::scope);
        o = original;
        o.scope.index_roles = 1;
        hold(open(base, o, normal), cs::Reason::vault, dj::HoldReason::none, pv::Reason::roster);
        o = original;
        o.history[0].authority.name = "wrong";
        hold(open(base, o, normal), cs::Reason::vault, dj::HoldReason::none, pv::Reason::roster);
        o = original;
        o.history[1].data[0].identity = o.history[0].data[0].identity;
        hold(open(base, o, normal), cs::Reason::vault, dj::HoldReason::none, pv::Reason::identity);
        o = original;
        o.history[1].data[0].body.reset();
        o.history[1].data[0].repeated_body = false;
        hold(open(base, o, normal), cs::Reason::vault, dj::HoldReason::none, pv::Reason::selected_body);
        o = original;
        o.history[0].data[0].body = View(f.rows[0].generation.payload);
        o.history[0].data[0].repeated_body = true;
        hold(open(base, o, normal), cs::Reason::vault, dj::HoldReason::none, pv::Reason::selected_body);
        auto payload = f.rows[1].generation.payload;
        check(!payload.empty(), "CS_TEST_PAYLOAD");
        payload[0] ^= Byte{1};
        o = original;
        o.history[1].data[0].body = View(payload);
        hold(open(base, o, normal), cs::Reason::vault, dj::HoldReason::none, pv::Reason::selected_body);
        o = observed(f, 2, 2, 1);
        hold(open(base, o, normal), cs::Reason::vault, dj::HoldReason::none, pv::Reason::roster);
    }
    check(holds == 40, "CS_TEST_HOLD_COUNT");
    check(reads == 49, "CS_TEST_READ_COUNT");
    std::cout << "FLITZFS_COMMITTED_READONLY_SNAPSHOT PASS cuts=9 prior=2 reviewed_tail=1 detached=1 "
              << "holds=" << holds << " verified_ranges=" << reads << " foreign_join_refused=4 "
              << "range_refused=6 dirty=ALWAYS read_only=YES bare_reader=NO fallback=NO "
              << "mark=NO reclaim=NO delete=NO native=NO authority=UNASSESSED product=NO\n";
}
