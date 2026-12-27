// Original two-generation cold-read relation. Every identity and custody
// premise in this file is synthetic, not a native/flush/restart observation.
#include "clean_cold_reopen.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace cg = flitzfs::clean_generation;
namespace cc = flitzfs::clean_generation::cold;
namespace rc = flitzfs::clean_generation::recovery;
namespace {
void check(bool value) { if (!value) throw std::runtime_error("clean cold reopen fixture"); }
unsigned nibble(char value) {
    if (value >= '0' && value <= '9') return static_cast<unsigned>(value - '0');
    if (value >= 'a' && value <= 'f') return 10U + static_cast<unsigned>(value - 'a');
    throw std::runtime_error("fixture hex");
}
cg::Bytes from_hex(std::string_view value) {
    check(value.size() % 2 == 0);
    cg::Bytes result(value.size() / 2);
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = static_cast<cg::Byte>(16U * nibble(value[2 * i]) + nibble(value[2 * i + 1]));
    return result;
}
cg::Digest digest(std::string_view value) {
    const auto body = from_hex(value);
    cg::Digest result{};
    check(body.size() == result.size());
    std::copy(body.begin(), body.end(), result.begin());
    return result;
}
cg::Bytes body0() {
    cg::Bytes body(2 * cg::chunk_bytes + 4101, 0);
    for (std::size_t i = 0; i < cg::chunk_bytes; ++i)
        body[i] = static_cast<cg::Byte>(1 + i % 7);
    std::uint32_t x = 0x9e3779b9U;
    for (std::size_t i = cg::chunk_bytes; i < 2 * cg::chunk_bytes; ++i) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        body[i] = static_cast<cg::Byte>(x & 255U);
    }
    const std::array<cg::Byte, 5> tail{{9, 0, 9, 0, 0}};
    std::copy(tail.begin(), tail.end(), cg::Mut(body).last(5).begin());
    return body;
}
cg::Bytes body1(const cg::Bytes& old) {
    auto next = old;
    for (std::size_t i = 0; i < 4096; ++i)
        next[8192 + i] = static_cast<cg::Byte>((i * 13) % 251);
    return next;
}
cc::Anchor initial_anchor() {
    return {1, 135173, 416, 65829,
        digest("9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0"),
        digest("ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501"),
        digest("a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe"),
        digest("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026"),
        cg::Digest{}, cg::Digest{}};
}
cc::Anchor next_anchor() {
    return {2, 135173, 416, 66073,
        digest("d9467d23538b7f5dfa6491692b12965edea4d0ff76414929e744cf402284aea1"),
        digest("5cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41"),
        digest("af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c98"),
        digest("219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239"),
        digest("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026"), digest("ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501")};
}
cc::Anchor empty_anchor() {
    return {1, 0, 128, 0,
        digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        digest("a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6"),
        digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
        digest("60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de"),
        cg::Digest{}, cg::Digest{}};
}
constexpr cc::Identity file_id(std::size_t at) {
    cc::Identity result{0x1234, {}};
    result.key[0] = static_cast<cg::Byte>(at + 1);
    result.key[15] = 0x5aU;
    return result;
}
constexpr cc::Identity vault_id() { return file_id(7); }
cc::ScopeFacts scope() { return {vault_id(), true, true, true, true, true, true}; }
cc::ColdFile absent() { return {cc::Visibility::known_absent, {}, {}, cc::AbsenceFacts{true, true, true, true}}; }
cc::ColdFile selected(std::size_t at, cg::View body) {
    return {cc::Visibility::present, body,
        cc::ColdWitness{file_id(at), body.size(), cg::sha256(body), true, true, true, true, true, true}, {}};
}
cc::ColdFile metadata(std::size_t at, std::size_t extent) {
    return {cc::Visibility::present, {},
        cc::ColdWitness{file_id(at), extent, {}, true, true, true, true, true, false}, {}};
}
cc::Authority authority(std::size_t prefix) {
    cc::Authority out;
    out.vault = vault_id();
    out.prior = initial_anchor();
    out.prepared_next = next_anchor();
    for (std::size_t at = 0; at < prefix; ++at) out.existing_identities[at] = file_id(at);
    return out;
}

struct Fixture final {
    cg::Bytes raw0{body0()}, raw1{body1(raw0)};
    cg::Generation g0{cg::build_generation(cg::View(raw0), 1, cg::Digest{})};
    cg::Generation g1{cg::build_generation(cg::View(raw1), 2, initial_anchor().manifest_sha)};
    cg::Bytes c0{from_hex("464c545a4748303101000000c000000001000000000000000510020000000000a001000025010100ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000")};
    cg::Bytes c1{from_hex("464c545a4748303101000000c000000002000000000000000510020000000000a0010000190201005cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c981496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501000000000000000000000000000000000000000000000000")};
    Fixture() {
        const auto a = initial_anchor(), b = next_anchor();
        check(cg::sha256(cg::View(raw0)) == a.logical_sha && cg::sha256(cg::View(raw1)) == b.logical_sha &&
            g0.manifest_sha == a.manifest_sha && g1.manifest_sha == b.manifest_sha &&
            cg::sha256(cg::View(g0.payload)) == a.payload_sha && cg::sha256(cg::View(g1.payload)) == b.payload_sha &&
            cg::sha256(cg::View(c0)) == a.commit_sha && cg::sha256(cg::View(c1)) == b.commit_sha &&
            rc::decode(cg::View(c0), a.commit_sha).logical == 135173 &&
            rc::decode(cg::View(c1), b.commit_sha).logical == 135173);
    }
    [[nodiscard]] cc::Files files(std::size_t prefix) const {
        cc::Files result;
        result.fill(absent());
        const std::array<cg::View, 6> body{{cg::View(g0.payload), cg::View(g0.manifest), cg::View(c0),
                                           cg::View(g1.payload), cg::View(g1.manifest), cg::View(c1)}};
        for (std::size_t at = 0; at < prefix; ++at)
            result[at] = at >= 3 && prefix < 6 ? metadata(at, 17) : selected(at, body[at]);
        return result;
    }
};
struct Counts {
    std::size_t prior{}, next{}, holds{}, hold_reader_refusals{}, second_reader_refusals{};
    std::size_t orphan_retained{}, logical_compares{}, logical_bytes{}, fragments{};
};
template<class Op> void refuse(Op&& operation) {
    try { operation(); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("cold refusal accepted");
}
void expect_hold(const cc::Authority& a, const cc::ScopeFacts& s, const cc::Files& f,
                 cc::Reason reason, bool prior_readable, Counts& counts, bool orphan = false) {
    auto observed = cc::reopen(a, s, f);
    const auto& r = observed.receipt();
    check(r.decision == cc::Decision::hold && r.reason == reason && r.current == 0 &&
          r.current_commit == cg::Digest{} && r.prior_readable == prior_readable &&
          r.orphan_retained == orphan && r.no_delete && !observed.has_reader());
    refuse([&] { static_cast<void>(std::move(observed).take_reader()); });
    ++counts.hold_reader_refusals;
    ++counts.holds;
}
void expect_selected(cc::Selection&& observed, cc::Decision decision, const cc::Anchor& anchor,
                     cg::View expected, Counts& counts, bool orphan = false) {
    const auto r = observed.receipt();
    check(r.decision == decision && r.reason == cc::Reason::none && r.current == anchor.generation &&
          r.current_commit == anchor.commit_sha && r.prior_readable && r.orphan_retained == orphan &&
          r.no_delete && observed.has_reader());
    auto moved = std::move(observed);
    check(!observed.has_reader() && observed.receipt().decision == cc::Decision::hold);
    const auto reader = std::move(moved).take_reader();
    check(!moved.has_reader() && reader.generation() == anchor.generation &&
          reader.manifest_sha() == anchor.manifest_sha && reader.size() == expected.size());
    refuse([&] { static_cast<void>(std::move(moved).take_reader()); });
    ++counts.second_reader_refusals;
    if (decision == cc::Decision::prior) ++counts.prior;
    else ++counts.next;
    if (orphan) ++counts.orphan_retained;
    std::size_t offset = 0;
    while (offset < expected.size()) {
        const auto length = std::min(cg::chunk_bytes, expected.size() - offset);
        const auto raw = reader.read(offset, length);
        const auto fragment = expected.subspan(offset, length);
        check(raw.size() == fragment.size() && std::equal(raw.begin(), raw.end(), fragment.begin()));
        offset += length;
        ++counts.fragments;
    }
    if (expected.empty()) check(reader.read(0, 0).empty());
    else {
        const auto cross = reader.read(65535, 2);
        check(cross.size() == 2 && cross[0] == expected[65535] && cross[1] == expected[65536]);
    }
    ++counts.logical_compares;
    counts.logical_bytes += expected.size();
}
void positives(const Fixture& v, Counts& counts) {
    for (std::size_t prefix = 3; prefix <= 6; ++prefix) {
        auto a = authority(prefix);
        const auto f = v.files(prefix);
        const bool next = prefix == 6;
        expect_selected(cc::reopen(a, scope(), f), next ? cc::Decision::next : cc::Decision::prior,
                        next ? *a.prepared_next : a.prior, next ? cg::View(v.raw1) : cg::View(v.raw0),
                        counts, prefix == 4 || prefix == 5);
    }
    auto a = authority(3);
    a.prepared_next.reset();
    expect_selected(cc::reopen(a, scope(), v.files(3)), cc::Decision::prior, a.prior, cg::View(v.raw0), counts);
    a = authority(6);
    a.next_required = true;
    expect_selected(cc::reopen(a, scope(), v.files(6)), cc::Decision::next, *a.prepared_next, cg::View(v.raw1), counts);
    a = authority(5);
    auto f = v.files(5);
    f[3] = metadata(3, v.g1.payload.size());
    f[4] = metadata(4, v.g1.manifest.size());
    expect_selected(cc::reopen(a, scope(), f), cc::Decision::prior, a.prior, cg::View(v.raw0), counts, true);
    a = authority(3);
    a.prior = empty_anchor();
    a.prepared_next.reset();
    const cg::Bytes plain;
    const auto empty = cg::build_generation(cg::View(plain), 1, cg::Digest{});
    const auto commit = from_hex("464c545a4748303101000000c0000000010000000000000000000000000000008000000000000000a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b85500000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000");
    check(empty.manifest_sha == a.prior.manifest_sha && empty.payload.empty() &&
          cg::sha256(cg::View(commit)) == a.prior.commit_sha &&
          rc::decode(cg::View(commit), a.prior.commit_sha).logical == 0);
    f = v.files(3);
    f[0] = selected(0, cg::View(empty.payload));
    f[1] = selected(1, cg::View(empty.manifest));
    f[2] = selected(2, cg::View(commit));
    expect_selected(cc::reopen(a, scope(), f), cc::Decision::prior, a.prior, cg::View(plain), counts);
}
void transaction_refusals(const Fixture& v, Counts& counts) {
    for (std::size_t prefix = 0; prefix < 3; ++prefix)
        expect_hold(authority(prefix), scope(), v.files(prefix), cc::Reason::prior_missing, false, counts);
    for (std::size_t prefix = 3; prefix < 6; ++prefix) {
        auto a = authority(prefix);
        a.next_required = true;
        expect_hold(a, scope(), v.files(prefix), cc::Reason::next_required_missing, true, counts, prefix > 3);
    }
    auto a = authority(6);
    a.prepared_next.reset();
    expect_hold(a, scope(), v.files(6), cc::Reason::next_unauthorized, true, counts);
    a.next_required = true;
    expect_hold(a, scope(), v.files(6), cc::Reason::authority, false, counts);
    a = authority(6);
    auto bad = v.c1;
    bad[168] = 1;
    check(cg::sha256(cg::View(bad)) == digest("9183162d65b8dca2ec70a62fd1a6e96c66989c74a6d2b316bfce4da8e6ec4252"));
    auto files = v.files(6);
    files[5] = selected(5, cg::View(bad));
    expect_hold(a, scope(), files, cc::Reason::next_invalid, true, counts);
    files[5] = selected(5, cg::View(v.c1).first(17));
    expect_hold(a, scope(), files, cc::Reason::next_invalid, true, counts);
    files = v.files(5);
    files[3] = selected(3, cg::View(v.g1.payload)); // unselected bytes cannot be promoted
    expect_hold(authority(5), scope(), files, cc::Reason::roster, true, counts);
    files = v.files(5);
    files[4].present->extent = cg::max_manifest + 1;
    expect_hold(authority(5), scope(), files, cc::Reason::witness, false, counts);
}
void mutate_anchor(cc::Anchor& a, unsigned field) {
    switch (field) {
    case 0: a.generation = 0; break;
    case 1: a.logical = cg::max_logical + 1; break;
    case 2: ++a.manifest_extent; break;
    case 3: a.payload_extent = a.logical + 1; break;
    case 4: a.logical_sha[0] ^= 1U; break;
    case 5: a.manifest_sha[0] ^= 1U; break;
    case 6: a.payload_sha[0] ^= 1U; break;
    case 7: a.commit_sha[0] ^= 1U; break;
    case 8: a.previous_commit[0] ^= 1U; break;
    case 9: a.previous_manifest[0] ^= 1U; break;
    default: throw std::runtime_error("fixture field");
    }
}
void authority_refusals(const Fixture& v, Counts& counts) {
    for (unsigned field = 0; field < 10; ++field) {
        auto a = authority(3);
        a.prepared_next.reset();
        mutate_anchor(a.prior, field);
        const bool body = field >= 4 && field <= 7;
        expect_hold(a, scope(), v.files(3), body ? cc::Reason::prior_invalid : cc::Reason::authority,
                    false, counts);
        a = authority(6);
        mutate_anchor(*a.prepared_next, field);
        expect_hold(a, scope(), v.files(6), body ? cc::Reason::next_invalid : cc::Reason::authority,
                    body, counts);
    }
    for (unsigned field = 0; field < 6; ++field) {
        auto a = authority(6);
        switch (field) {
        case 0: a.vault.volume = 0; break;
        case 1: a.vault.key = {}; break;
        case 2: a.existing_identities[1] = a.existing_identities[0]; break;
        case 3: a.existing_identities[0] = a.vault; break;
        case 4: a.existing_identities[0]->volume ^= 1U; break;
        case 5: a.prepared_next->commit_sha = a.prior.commit_sha; break;
        default: throw std::runtime_error("fixture identity");
        }
        expect_hold(a, scope(), v.files(6), cc::Reason::authority, false, counts);
    }
    auto a = authority(6);
    a.existing_identities[0].reset();
    expect_hold(a, scope(), v.files(6), cc::Reason::identity, false, counts);
    for (unsigned field = 0; field < 7; ++field) {
        auto s = scope();
        switch (field) {
        case 0: s.private_scope = false; break;
        case 1: s.same_held_directory = false; break;
        case 2: s.ordinary_local_ntfs = false; break;
        case 3: s.exact_role_roster = false; break;
        case 4: s.repeated_scope = false; break;
        case 5: s.known_close = false; break;
        case 6: s.observed_vault.key[0] ^= 1U; break;
        default: throw std::runtime_error("fixture scope");
        }
        expect_hold(authority(6), s, v.files(6), cc::Reason::scope, false, counts);
    }
}
void observation_refusals(const Fixture& v, Counts& counts) {
    for (std::size_t at = 0; at < cc::role_count; ++at) {
        auto f = v.files(6);
        f[at].visibility = cc::Visibility::unknown;
        expect_hold(authority(6), scope(), f, cc::Reason::visibility, false, counts);
        f = v.files(6);
        f[at].present->observed_identity.key[3] ^= 1U;
        expect_hold(authority(6), scope(), f, cc::Reason::identity, false, counts);
        f = v.files(6);
        f[at].present.reset();
        expect_hold(authority(6), scope(), f, cc::Reason::visibility, false, counts);
        f = v.files(6);
        f[at].absent = cc::AbsenceFacts{true, true, true, true};
        expect_hold(authority(6), scope(), f, cc::Reason::visibility, false, counts);
        for (unsigned field = 0; field < 8; ++field) {
            f = v.files(6);
            auto& w = *f[at].present;
            switch (field) {
            case 0: w.private_scope = false; break;
            case 1: w.ordinary_single_link = false; break;
            case 2: w.read_share_only = false; break;
            case 3: w.repeated_mark = false; break;
            case 4: w.known_close = false; break;
            case 5: w.body_sha.reset(); break;
            case 6: w.repeated_body = false; break;
            case 7: ++w.extent; break;
            default: throw std::runtime_error("fixture witness");
            }
            expect_hold(authority(6), scope(), f, cc::Reason::witness, false, counts);
        }
    }
    for (std::size_t at = 3; at < cc::role_count; ++at) {
        for (unsigned field = 0; field < 7; ++field) {
            auto f = v.files(3);
            auto a = authority(3);
            switch (field) {
            case 0: f[at].body = cg::View(v.c1); break;
            case 1: f[at].present = metadata(at, 17).present; break;
            case 2: f[at].absent.reset(); break;
            case 3: f[at].absent->fixed_open_not_found = false; break;
            case 4: f[at].absent->repeat_before_after = false; break;
            case 5: f[at].absent->known_close = false; break;
            case 6: a.existing_identities[at] = file_id(at); break;
            default: throw std::runtime_error("fixture absence");
            }
            expect_hold(a, scope(), f, cc::Reason::visibility, false, counts);
        }
    }
    auto f = v.files(5);
    auto a = authority(5);
    f[3] = absent();
    a.existing_identities[3].reset();
    expect_hold(a, scope(), f, cc::Reason::roster, false, counts);
}
void body_refusals(const Fixture& v, Counts& counts) {
    for (std::size_t at = 0; at < cc::role_count; ++at) {
        auto f = v.files(6);
        const auto original = *f[at].body;
        cg::Bytes wrong(original.begin(), original.end());
        wrong[0] ^= 1U;
        f[at] = selected(at, cg::View(wrong)); // self-consistent cold digest is not external authority
        expect_hold(authority(6), scope(), f, at < 3 ? cc::Reason::prior_invalid : cc::Reason::next_invalid,
                    at >= 3, counts);
    }
    for (const auto offset : std::array<std::size_t, 4>{{40, 72, 104, 136}}) {
        auto a = authority(6);
        auto f = v.files(6);
        auto wrong = v.c1;
        wrong[offset] ^= 1U;
        a.prepared_next->commit_sha = cg::sha256(cg::View(wrong));
        f[5] = selected(5, cg::View(wrong));
        expect_hold(a, scope(), f, cc::Reason::next_invalid, true, counts);
    }
}
void stream_controls(const Fixture& v) {
    const std::array<std::pair<std::size_t, std::string_view>, 8> boundary{{
        {1, "e7cf46a078fed4fafd0b5e3aff144802b853f8ae459a4f0c14add3314b7cc3a6"},
        {55, "2900465fcb533e05a158fd2b3be0e5e3b03740d83060aa3580e0d98a96bf2384"},
        {56, "31454ff48ef36af2f08fd511bdc37d9d5855ac23e992e5ff5445cb6b7674a674"},
        {63, "5f6401b96532c36de4e65beec0409b69b1d181864c8009b7a04f43e5d56350d1"},
        {64, "94eb5de4943613fd048dc93393ab06877405faa39c11f53e9386083339833e7e"},
        {65, "fc518669b6eb4b4dd91827ecacef86689c725bd5bab888fd3b26dbb196eec954"},
        {65536, "6fc179cfd193754e6109ad043f56d146c7e7d7c3623ffceae318266286f58388"},
        {65537, "3123afca912e156e19bcd2055eb92e944cf6e6fdb0eef16d65464342ad1f5a1a"}
    }};
    for (const auto& row : boundary) {
        cg::Bytes pattern(row.first);
        for (std::size_t i = 0; i < pattern.size(); ++i)
            pattern[i] = static_cast<cg::Byte>((i * 37 + 11) & 255U);
        cg::LogicalDigest hash(pattern.size());
        for (std::size_t offset = 0; offset < pattern.size();) {
            const auto length = std::min(cg::chunk_bytes, pattern.size() - offset);
            hash.append(cg::View(pattern).subspan(offset, length));
            offset += length;
        }
        check(hash.finish() == digest(row.second) && cg::sha256(cg::View(pattern)) == digest(row.second));
    }
    cg::LogicalDigest empty(0);
    check(empty.finish() == empty_anchor().logical_sha);
    refuse([&] { static_cast<void>(empty.finish()); });
    refuse([&] { empty.append(cg::View{}); });
    for (unsigned at = 0; at < 2; ++at) {
        const cg::View body(at == 0 ? v.raw0 : v.raw1);
        cg::LogicalDigest hash(body.size());
        hash.append(body.first(cg::chunk_bytes));
        hash.append(body.subspan(cg::chunk_bytes, cg::chunk_bytes));
        hash.append(body.last(4101));
        check(hash.finish() == (at == 0 ? initial_anchor().logical_sha : next_anchor().logical_sha));
    }
    refuse([] { const cg::LogicalDigest oversized(cg::max_logical + 1); static_cast<void>(oversized); });
    const cg::View raw(v.raw0);
    for (unsigned mode = 0; mode < 4; ++mode) {
        cg::LogicalDigest hash(raw.size() + (mode == 1 ? 1U : 0U));
        refuse([&] {
            if (mode == 3) hash.append(raw.first(cg::chunk_bytes + 1));
            else {
                hash.append(raw.first(cg::chunk_bytes));
                hash.append(raw.subspan(cg::chunk_bytes, cg::chunk_bytes));
                if (mode == 2) static_cast<void>(hash.finish());
                else hash.append(raw.last(mode == 0 ? 4100U : 4101U));
            }
        });
        refuse([&] { static_cast<void>(hash.finish()); }); // sticky, no restart
    }
}
} // namespace
int main() {
    try {
        const Fixture v;
        stream_controls(v);
        Counts counts;
        positives(v, counts);
        transaction_refusals(v, counts);
        authority_refusals(v, counts);
        observation_refusals(v, counts);
        body_refusals(v, counts);
        check(counts.prior == 6 && counts.next == 2 && counts.logical_compares == 8 &&
              counts.logical_bytes == 946211 && counts.fragments == 21 && counts.orphan_retained == 3 &&
              counts.holds == 150 && counts.hold_reader_refusals == 150 && counts.second_reader_refusals == 8);
        std::printf("FLITZFS_CLEAN_COLD_REOPEN_R1 PASS commit_kats=3 commit_bytes=192 stream_kats=11"
            " stream_refusals=11 prior=%zu next=%zu hold=%zu orphan_retained=%zu fragments=%zu"
            " compared=%zu crossings=7 empty_selected=1 refused_hold_reader=%zu refused_second_reader=%zu no_delete=1"
            " prior_flush_evidence=0 native=0 restart=0 physical_powerloss=0 authority=EXTERNAL rights=UNASSESSED\n",
            counts.prior, counts.next, counts.holds, counts.orphan_retained, counts.fragments,
            counts.logical_bytes, counts.hold_reader_refusals, counts.second_reader_refusals);
        return 0;
    } catch (const std::exception&) {
        std::fputs("FLITZFS_CLEAN_COLD_REOPEN_R1 HOLD\n", stderr);
        return 2;
    }
}
