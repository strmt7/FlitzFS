// Original fixed synthetic two-process ticket math and cold relation controls.
// No actual native identity, process restart, write, flush or authority.
#include "clean_cold_ticket.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace cg = flitzfs::clean_generation;
namespace cc = flitzfs::clean_generation::cold;
namespace ct = flitzfs::clean_generation::cold::ticket;
namespace {
std::size_t refuses = 0;
void check(bool value) { if (!value) throw std::runtime_error("clean cold ticket fixture"); }
template<class Op> void reject(std::string_view reason, Op&& operation) {
    try { operation(); }
    catch (const std::invalid_argument& failure) {
        check(reason == failure.what());
        ++refuses;
        return;
    }
    throw std::runtime_error("cold ticket refusal accepted");
}
unsigned nibble(char value) {
    if (value >= '0' && value <= '9') return static_cast<unsigned>(value - '0');
    if (value >= 'a' && value <= 'f') return 10U + static_cast<unsigned>(value - 'a');
    throw std::runtime_error("fixture hex");
}
cg::Bytes from_hex(std::string_view value) {
    check(value.size() % 2 == 0);
    cg::Bytes result(value.size() / 2);
    for (std::size_t at = 0; at < result.size(); ++at)
        result[at] = static_cast<cg::Byte>(16U * nibble(value[2 * at]) + nibble(value[2 * at + 1]));
    return result;
}
cg::Digest digest(std::string_view value) {
    const auto body = from_hex(value);
    cg::Digest result{};
    check(body.size() == result.size());
    std::copy(body.begin(), body.end(), result.begin());
    return result;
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
constexpr cc::Identity identity(std::size_t ordinal) {
    cc::Identity out{0x0102030405060708ULL, {}};
    out.key[0] = static_cast<cg::Byte>(ordinal);
    out.key[15] = 0x5aU;
    for (std::size_t i = 1; i < 15; ++i)
        out.key[i] = static_cast<cg::Byte>((ordinal * 17 + i * 13) & 255U);
    return out;
}
constexpr std::array<std::size_t, 5> prefix{{3, 4, 5, 6, 6}};
constexpr std::array<cc::Decision, 5> expected{{cc::Decision::prior, cc::Decision::prior,
    cc::Decision::prior, cc::Decision::next, cc::Decision::hold}};
ct::Facts facts() {
    ct::Facts out;
    std::size_t ordinal = 1;
    out.outer = identity(ordinal++);
    out.ticket_parent = identity(ordinal++);
    for (std::size_t fixture = 0; fixture < prefix.size(); ++fixture) {
        auto& row = out.rows[fixture];
        row.vault = identity(ordinal++);
        for (std::size_t at = 0; at < prefix[fixture]; ++at)
            row.existing_identities[at] = identity(ordinal++);
    }
    check(ordinal == 32);
    return out;
}
ct::External external() {
    return {identity(1), identity(2), digest("f1ac09511191aa88cea1eca2f9cd4b2a1c539c210dcc6ab2546ff0462903289d"), initial_anchor(), next_anchor()};
}
void facts_exact(const ct::Parsed& parsed, const ct::Facts& source, const ct::External& anchor) {
    check(parsed.outer() == source.outer && parsed.ticket_parent() == source.ticket_parent &&
          parsed.ticket_sha() == anchor.ticket_sha);
    std::size_t present = 0;
    for (std::size_t fixture = 0; fixture < prefix.size(); ++fixture) {
        const auto row = parsed.fixture(fixture);
        check(row.authority.vault == source.rows[fixture].vault &&
              row.authority.existing_identities == source.rows[fixture].existing_identities &&
              row.authority.prior.commit_sha == anchor.prior.commit_sha &&
              row.authority.prior.manifest_sha == anchor.prior.manifest_sha &&
              row.authority.prior.payload_sha == anchor.prior.payload_sha &&
              row.authority.prior.logical_sha == anchor.prior.logical_sha &&
              row.authority.prepared_next &&
              row.authority.prepared_next->commit_sha == anchor.prepared_next.commit_sha &&
              row.authority.prepared_next->manifest_sha == anchor.prepared_next.manifest_sha &&
              row.authority.prepared_next->payload_sha == anchor.prepared_next.payload_sha &&
              row.authority.prepared_next->logical_sha == anchor.prepared_next.logical_sha &&
              row.authority.prepared_next->previous_commit == anchor.prior.commit_sha &&
              row.authority.prepared_next->previous_manifest == anchor.prior.manifest_sha &&
              row.authority.next_required == (fixture == 3) &&
              row.expected_fixture_decision == expected[fixture]);
        for (std::size_t role = 0; role < cc::role_count; ++role) {
            check(row.authority.existing_identities[role].has_value() == (role < prefix[fixture]));
            if (row.authority.existing_identities[role]) ++present;
        }
    }
    check(present == 24);
}
void changed(const ct::Encoded& good, std::size_t position, std::string_view reason) {
    auto wrong = good.body;
    wrong[position] ^= 1U;
    auto e = external();
    e.ticket_sha = cg::sha256(cg::View(wrong)); // synthetic independently supplied changed expected hash
    reject(reason, [&] { static_cast<void>(ct::decode(cg::View(wrong), e)); });
}
void overwrite_key(cg::Mut body, std::size_t position, const cc::Identity& id) {
    std::copy(id.key.begin(), id.key.end(), body.subspan(position, id.key.size()).begin());
}
void changed_key(const ct::Encoded& good, std::size_t position, const cc::Identity& id,
                 std::string_view reason) {
    auto wrong = good.body;
    overwrite_key(cg::Mut(wrong), position, id);
    auto e = external();
    e.ticket_sha = cg::sha256(cg::View(wrong));
    reject(reason, [&] { static_cast<void>(ct::decode(cg::View(wrong), e)); });
}
void decode_refusals(const ct::Encoded& good, const ct::Facts& exact) {
    auto e = external();
    e.ticket_sha[0] ^= 1U;
    reject("CG_TICKET_EXPECTED", [&] { static_cast<void>(ct::decode(cg::View(good.body), e)); });
    e = external();
    reject("CG_TICKET_EXPECTED", [&] { static_cast<void>(ct::decode(cg::View(good.body).first(1023), e)); });
    auto extra = cg::Bytes(good.body.begin(), good.body.end());
    extra.push_back(0);
    reject("CG_TICKET_EXPECTED", [&] { static_cast<void>(ct::decode(cg::View(extra), e)); });
    for (const auto offset : std::array<std::size_t, 6>{{0, 8, 12, 16, 20, 24}})
        changed(good, offset, "CG_TICKET_HEADER");
    for (const auto offset : std::array<std::size_t, 2>{{32, 48}})
        changed(good, offset, "CG_TICKET_SCOPE");
    for (std::size_t fixture = 0; fixture < prefix.size(); ++fixture) {
        const auto offset = 64 + fixture * 192;
        for (const auto field : std::array<std::size_t, 6>{{0, 4, 8, 12, 128, 160}})
            changed(good, offset + field, "CG_TICKET_RECORD");
        for (std::size_t role = 0; role < cc::role_count; ++role) {
            const auto key_offset = offset + 32 + 16 * role;
            const auto replacement = role < prefix[fixture] ? cc::Identity{} : identity(32);
            changed_key(good, key_offset, replacement, "CG_TICKET_ROLE_MASK");
        }
        changed_key(good, offset + 16, cc::Identity{}, "CG_TICKET_IDENTITY");
        changed_key(good, offset + 16, exact.outer, "CG_TICKET_ALIAS");
        for (std::size_t role = 0; role < prefix[fixture]; ++role)
            changed_key(good, offset + 32 + 16 * role, exact.rows[fixture].vault, "CG_TICKET_ALIAS");
    }
    changed_key(good, 64 + 4 * 192 + 32, *exact.rows[0].existing_identities[0], "CG_TICKET_ALIAS");
    changed_key(good, 64 + 4 * 192 + 16, exact.rows[0].vault, "CG_TICKET_ALIAS");
}
void encode_refusals(const ct::Facts& exact) {
    for (unsigned field = 0; field < 10; ++field) {
        auto f = exact;
        switch (field) {
        case 0: f.outer.volume = 0; break;
        case 1: f.ticket_parent.volume ^= 1U; break;
        case 2: f.outer.key = {}; break;
        case 3: f.rows[0].existing_identities[0]->volume ^= 1U; break;
        case 4: f.rows[0].existing_identities[0]->key = {}; break;
        case 5: f.ticket_parent = f.outer; break;
        case 6: f.rows[1].vault = f.outer; break;
        case 7: f.rows[1].existing_identities[0] = f.rows[0].existing_identities[0]; break;
        case 8: f.rows[0].existing_identities[0].reset(); break;
        case 9: f.rows[0].existing_identities[3] = identity(32); break;
        default: throw std::runtime_error("fixture field");
        }
        const auto reason = field < 5 ? "CG_TICKET_IDENTITY" :
                            field < 8 ? "CG_TICKET_ALIAS" : "CG_TICKET_ROLE_MASK";
        reject(reason, [&] { static_cast<void>(ct::encode(f, initial_anchor(), next_anchor())); });
    }
    auto next = next_anchor();
    next.generation = 1;
    reject("CG_TICKET_ANCHOR", [&] { static_cast<void>(ct::encode(exact, initial_anchor(), next)); });
    next = next_anchor();
    next.previous_commit[0] ^= 1U;
    reject("CG_TICKET_ANCHOR", [&] { static_cast<void>(ct::encode(exact, initial_anchor(), next)); });
}
void external_refusals(const ct::Encoded& good) {
    for (unsigned field = 0; field < 8; ++field) {
        auto e = external();
        switch (field) {
        case 0: e.outer.key[0] ^= 1U; break;
        case 1: e.ticket_parent.volume ^= 1U; break;
        case 2: e.outer.key = {}; break;
        case 3: e.ticket_sha = {}; break;
        case 4:
            e.prior.commit_sha[0] ^= 1U;
            e.prepared_next.previous_commit = e.prior.commit_sha;
            break;
        case 5: e.prepared_next.previous_manifest[0] ^= 1U; break;
        case 6: e.prepared_next.commit_sha[0] ^= 1U; break;
        case 7: e.prior.generation = 0; break;
        default: throw std::runtime_error("fixture field");
        }
        const auto reason = field < 4 ? "CG_TICKET_SCOPE" :
                            field == 4 || field == 6 ? "CG_TICKET_RECORD" : "CG_TICKET_ANCHOR";
        reject(reason, [&] { static_cast<void>(ct::decode(cg::View(good.body), e)); });
    }
}
cg::Bytes raw0() {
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
cc::ColdFile absent() { return {cc::Visibility::known_absent, {}, {}, cc::AbsenceFacts{true, true, true, true}}; }
cc::ColdFile present(const cc::Identity& identity_value, cg::View body) {
    return {cc::Visibility::present, body,
        cc::ColdWitness{identity_value, body.size(), cg::sha256(body), true, true, true, true, true, true}, {}};
}
cc::ColdFile orphan(const cc::Identity& identity_value) {
    return {cc::Visibility::present, {},
        cc::ColdWitness{identity_value, 17, {}, true, true, true, true, true, false}, {}};
}
cc::ScopeFacts scope(const cc::Authority& a) { return {a.vault, true, true, true, true, true, true}; }
void hold(cc::Selection&& result, cc::Reason reason) {
    check(result.receipt().decision == cc::Decision::hold && result.receipt().reason == reason &&
          result.receipt().current == 0 && result.receipt().current_commit == cg::Digest{} &&
          result.receipt().no_delete && !result.has_reader());
    reject("CG_COLD_SELECTION_STATE", [&] { static_cast<void>(std::move(result).take_reader()); });
}
void relation(const ct::Parsed& parsed) {
    const auto old = raw0();
    auto next = old;
    for (std::size_t at = 0; at < 4096; ++at) next[8192 + at] = static_cast<cg::Byte>((at * 13) % 251);
    const auto g0 = cg::build_generation(cg::View(old), 1, cg::Digest{});
    const auto g1 = cg::build_generation(cg::View(next), 2, initial_anchor().manifest_sha);
    const auto c0 = from_hex("464c545a4748303101000000c000000001000000000000000510020000000000a001000025010100ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000");
    const auto c1 = from_hex("464c545a4748303101000000c000000002000000000000000510020000000000a0010000190201005cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c981496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501000000000000000000000000000000000000000000000000");
    auto malformed = c1;
    malformed[168] = 1;
    const std::array<cg::View, 6> body{{cg::View(g0.payload), cg::View(g0.manifest), cg::View(c0),
                                       cg::View(g1.payload), cg::View(g1.manifest), cg::View(c1)}};
    std::size_t selected_count = 0, holds = 0, fragments = 0, compared = 0;
    for (std::size_t fixture = 0; fixture < prefix.size(); ++fixture) {
        const auto a = parsed.fixture(fixture);
        cc::Files files;
        files.fill(absent());
        for (std::size_t role = 0; role < prefix[fixture]; ++role) {
            const auto id = *a.authority.existing_identities[role];
            if (fixture < 3 && role >= 3) files[role] = orphan(id);
            else files[role] = present(id, fixture == 4 && role == 5 ? cg::View(malformed) : body[role]);
        }
        auto result = cc::reopen(a.authority, scope(a.authority), files);
        check(result.receipt().decision == a.expected_fixture_decision);
        if (result.receipt().decision == cc::Decision::hold) {
            hold(std::move(result), cc::Reason::next_invalid);
            ++holds;
        } else {
            const auto reader = std::move(result).take_reader();
            const auto logical = fixture == 3 ? cg::View(next) : cg::View(old);
            check(reader.size() == logical.size());
            for (std::size_t at = 0; at < logical.size();) {
                const auto n = std::min(cg::chunk_bytes, logical.size() - at);
                const auto got = reader.read(at, n);
                const auto want = logical.subspan(at, n);
                check(got.size() == want.size() && std::equal(got.begin(), got.end(), want.begin()));
                at += n;
                ++fragments;
                compared += n;
            }
            ++selected_count;
        }
        // Even a ticket label for NEXT does not authorize missing/changed
        // cold observations; nor does a PRIOR label authorize bad bytes.
        if (fixture == 3) {
            files[5] = absent();
            hold(cc::reopen(a.authority, scope(a.authority), files), cc::Reason::visibility);
            ++holds;
        } else if (fixture == 0) {
            auto bad = g0.payload;
            bad[0] ^= 1U;
            files[0] = present(*a.authority.existing_identities[0], cg::View(bad));
            hold(cc::reopen(a.authority, scope(a.authority), files), cc::Reason::prior_invalid);
            ++holds;
        }
    }
    check(selected_count == 4 && holds == 3 && fragments == 12 && compared == 540692);
}
} // namespace
int main() {
    try {
        const auto exact = facts();
        const auto e = external();
        const auto encoded = ct::encode(exact, e.prior, e.prepared_next);
        const auto kat = from_hex("464c54434c443031010000000004000005000000c00000000807060504030201011e2b3845525f6c798693a0adbac75a022f3c495663707d8a97a4b1becbd85a0000000007000000010000000000000003404d5a6774818e9ba8b5c2cfdce95a04515e6b7885929facb9c6d3e0edfa5a05626f7c8996a3b0bdcad7e4f1fe0b5a0673808d9aa7b4c1cedbe8f5020f1c5a0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000001496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239010000000f00000001000000000000000784919eabb8c5d2dfecf90613202d5a0895a2afbcc9d6e3f0fd0a1724313e5a09a6b3c0cddae7f4010e1b2835424f5a0ab7c4d1deebf805121f2c394653605a0bc8d5e2effc091623303d4a5764715a00000000000000000000000000000000000000000000000000000000000000001496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239020000001f00000001000000000000000cd9e6f3000d1a2734414e5b6875825a0deaf704111e2b3845525f6c7986935a0efb0815222f3c495663707d8a97a45a0f0c192633404d5a6774818e9ba8b55a101d2a3744515e6b7885929facb9c65a112e3b4855626f7c8996a3b0bdcad75a000000000000000000000000000000001496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239030000003f0000000200000001000000123f4c596673808d9aa7b4c1cedbe85a13505d6a7784919eabb8c5d2dfecf95a14616e7b8895a2afbcc9d6e3f0fd0a5a15727f8c99a6b3c0cddae7f4010e1b5a1683909daab7c4d1deebf805121f2c5a1794a1aebbc8d5e2effc091623303d5a18a5b2bfccd9e6f3000d1a2734414e5a1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239040000003f000000000000000000000019b6c3d0ddeaf704111e2b3845525f5a1ac7d4e1eefb0815222f3c495663705a1bd8e5f2ff0c192633404d5a6774815a1ce9f603101d2a3744515e6b7885925a1dfa0714212e3b4855626f7c8996a35a1e0b1825323f4c596673808d9aa7b45a1f1c293643505d6a7784919eabb8c55a1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239");
        check(kat.size() == ct::bytes && encoded.sha == e.ticket_sha &&
              cg::sha256(cg::View(kat)) == e.ticket_sha &&
              std::equal(encoded.body.begin(), encoded.body.end(), kat.begin()));
        const auto parsed = ct::decode(cg::View(kat), e);
        facts_exact(parsed, exact, e);
        decode_refusals(encoded, exact);
        encode_refusals(exact);
        external_refusals(encoded);
        reject("CG_TICKET_ORDINAL", [&] { static_cast<void>(parsed.fixture(5)); });
        reject("CG_TICKET_ORDINAL", [&] { static_cast<void>(parsed.fixture(std::numeric_limits<std::size_t>::max())); });
        check(refuses == 129);
        relation(parsed);
        check(refuses == 132);
        std::printf("FLITZFS_CLEAN_COLD_TICKET_R1 PASS bytes=1024 fixtures=5 present_roles=24 absent_roles=6"
            " identities=31 wire_kat=1 ticket_refusals=129 relation_selected=4 relation_holds=3"
            " fragments=12 compared=540692 total_refusals=%zu prior_flush_evidence=0 native=0 restart=0"
            " physical_powerloss=0 authority=EXTERNAL rights=UNASSESSED\n", refuses);
        return 0;
    } catch (const std::exception&) {
        std::fputs("FLITZFS_CLEAN_COLD_TICKET_R1 HOLD\n", stderr);
        return 2;
    }
}
