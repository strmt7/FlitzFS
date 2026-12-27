// Original two fresh private NTFS vaults. No provider, mount, owner data,
// replacement, deletion, or power-loss claim. The separate malformed fixture
// has known persisted wrong bytes; it is not an unknown native failure retry.
#include "clean_native_vault_transaction.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <utility>

namespace nv = flitz::clean_native_vault;
namespace ct = flitz::standalone_cfapi;
namespace cg = flitzfs::clean_generation;
namespace rc = flitzfs::clean_generation::recovery;

namespace {
unsigned nibble(char value) {
    if (value >= '0' && value <= '9') return static_cast<unsigned>(value - '0');
    if (value >= 'a' && value <= 'f') return 10u + static_cast<unsigned>(value - 'a');
    ct::stop("VAULT_FIXTURE_HEX");
}
cg::Digest digest(std::string_view value) {
    cg::Digest result{};
    ct::need(value.size() == result.size() * 2, "VAULT_FIXTURE_HEX");
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = static_cast<cg::Byte>(16u * nibble(value[2 * i]) + nibble(value[2 * i + 1]));
    return result;
}
nv::Anchors fixture_anchors() {
    const auto m0 = digest("ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501");
    const auto c0 = digest("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026");
    return {{
        {1, 135173, 416, 65829,
         digest("9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0"),
         m0, digest("a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe"),
         c0, cg::Digest{}, cg::Digest{}},
        {2, 135173, 416, 66073,
         digest("d9467d23538b7f5dfa6491692b12965edea4d0ff76414929e744cf402284aea1"),
         digest("5cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41"),
         digest("af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c98"),
         digest("219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239"),
         m0, c0}
    }};
}
cg::Bytes body0() {
    cg::Bytes result(2 * cg::chunk_bytes + 4101, 0);
    for (std::size_t i = 0; i < cg::chunk_bytes; ++i)
        result[i] = static_cast<cg::Byte>(1 + i % 7);
    std::uint32_t x = 0x9e3779b9u;
    for (std::size_t i = cg::chunk_bytes; i < 2 * cg::chunk_bytes; ++i) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        result[i] = static_cast<cg::Byte>(x & 255u);
    }
    const std::array<cg::Byte, 5> tail{{9, 0, 9, 0, 0}};
    std::copy(tail.begin(), tail.end(), cg::Mut(result).last(5).begin());
    return result;
}
void streaming_controls(const cg::Bytes& raw0, const cg::Bytes& raw1,
                        const nv::Anchors& anchors) {
    for (std::size_t i = 0; i < anchors.size(); ++i) {
        const cg::View body(i == 0 ? raw0 : raw1);
        nv::LogicalDigest stream(body.size());
        stream.append(body.first(cg::chunk_bytes));
        stream.append(body.subspan(cg::chunk_bytes, cg::chunk_bytes));
        stream.append(body.last(4101));
        ct::need(stream.finish() == anchors[i].logical_sha, "VAULT_STREAM_KAT");
    }
    nv::LogicalDigest empty(0);
    ct::need(empty.finish() == digest("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
             "VAULT_STREAM_EMPTY");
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
            pattern[i] = static_cast<cg::Byte>((i * 37 + 11) & 255u);
        nv::LogicalDigest stream(pattern.size());
        std::size_t offset = 0;
        while (offset < pattern.size()) {
            const auto count = (std::min)(cg::chunk_bytes, pattern.size() - offset);
            stream.append(cg::View(pattern).subspan(offset, count));
            offset += count;
        }
        const auto expected = digest(row.second);
        ct::need(stream.finish() == expected && cg::sha256(cg::View(pattern)) == expected,
                 "VAULT_STREAM_BOUNDARY_KAT");
    }
    const cg::View body(raw0);
    unsigned refusals = 0;
    for (unsigned mode = 0; mode < 4; ++mode) {
        nv::LogicalDigest stream(body.size() + (mode == 1 ? 1u : 0u));
        try {
            if (mode == 3) {
                stream.append(body.first(cg::chunk_bytes + 1));
            } else {
                stream.append(body.first(cg::chunk_bytes));
                stream.append(body.subspan(cg::chunk_bytes, cg::chunk_bytes));
                if (mode == 2) static_cast<void>(stream.finish());
                else stream.append(body.last(mode == 0 ? 4100u : 4101u));
            }
        } catch (const ct::Failure& fault) {
            ct::need(std::string_view(fault.phase) ==
                     (mode == 2 ? "VAULT_LOGICAL_TOTAL" : "VAULT_LOGICAL_FRAGMENT_EXTENT"),
                     "VAULT_STREAM_REFUSAL");
            ++refusals;
        }
    }
    ct::need(refusals == 4, "VAULT_STREAM_REFUSAL_TOTAL");
}
struct Counts {
    std::size_t prior{}, next{}, hold{}, complete_readbacks{}, compared{};
    std::size_t refused_next{};
};
void compare(const nv::Snapshot& snapshot, std::uint64_t generation,
             const cg::Bytes& expected, Counts& counts) {
    const auto actual = snapshot.read(generation);
    ct::need(actual == expected, "VAULT_FIXTURE_FULL_LOGICAL");
    ++counts.complete_readbacks;
    counts.compared += actual.size();
}
void expect(const nv::Snapshot& snapshot, rc::Decision expected,
            const nv::Anchors& anchors, Counts& counts) {
    const auto& receipt = snapshot.receipt();
    ct::need(receipt.prior_readable && receipt.no_delete && receipt.decision == expected,
             "VAULT_FIXTURE_DECISION");
    switch (expected) {
    case rc::Decision::prior:
        ct::need(receipt.current == 1 && receipt.current_commit == anchors[0].commit_sha,
                 "VAULT_FIXTURE_PRIOR");
        ++counts.prior;
        break;
    case rc::Decision::next:
        ct::need(receipt.current == 2 && receipt.current_commit == anchors[1].commit_sha,
                 "VAULT_FIXTURE_NEXT");
        ++counts.next;
        break;
    case rc::Decision::hold:
        ct::need(receipt.current == 0 && receipt.current_commit == cg::Digest{},
                 "VAULT_FIXTURE_HOLD");
        ++counts.hold;
        break;
    default:
        ct::stop("VAULT_FIXTURE_DECISION");
    }
}
} // namespace

namespace flitz::clean_native_vault {
// Defined only in this separately linked synthetic executable. This does
// not participate in the ordinary Vault::persist_commit method.
struct SyntheticMalformedCommitAccess {
    static void persist(Vault& vault, const cg::Generation& generation) {
        const auto candidate = vault.candidate(generation);
        ct::need(vault.stage_ == 5 && candidate.body[168] == 0 &&
                 vault.directory_.name == vault.outer_.name + L"\\bad_commit",
                 "VAULT_FIXTURE_BAD_SCOPE");
        auto malformed = candidate.body;
        malformed[168] = 1;
        const auto wrong = digest("9183162d65b8dca2ec70a62fd1a6e96c66989c74a6d2b316bfce4da8e6ec4252");
        ct::need(cg::sha256(cg::View(malformed)) == wrong && wrong != candidate.sha,
                 "VAULT_FIXTURE_BAD_ANCHOR");
        vault.open_commit_guards();
        vault.persist_one(Role::g1_commit, cg::View(malformed), wrong);
    }
};
} // namespace flitz::clean_native_vault

namespace {
void exercise(nv::Vault& vault, const cg::Generation& g0, const cg::Generation& g1,
              const cg::Bytes& raw0, const cg::Bytes& raw1,
              const nv::Anchors& anchors, bool malformed, Counts& counts) {
    vault.persist_bodies(g0);
    vault.persist_commit(g0);
    {
        const auto initial = vault.observe();
        expect(initial, rc::Decision::prior, anchors, counts);
        compare(initial, 1, raw0, counts);
    }
    vault.persist_bodies(g1);
    {
        const auto orphan = vault.observe();
        expect(orphan, rc::Decision::prior, anchors, counts);
        compare(orphan, 1, raw0, counts);
    }
    if (malformed) nv::SyntheticMalformedCommitAccess::persist(vault, g1);
    else vault.persist_commit(g1);
    const auto final = vault.observe();
    expect(final, malformed ? rc::Decision::hold : rc::Decision::next, anchors, counts);
    compare(final, 1, raw0, counts);
    if (!malformed) {
        compare(final, 2, raw1, counts);
    } else {
        bool refused = false;
        try {
            static_cast<void>(final.read(2));
        } catch (const ct::Failure& fault) {
            ct::need(std::string_view(fault.phase) == "VAULT_READ_AUTHORITY", "VAULT_FIXTURE_REFUSAL");
            refused = true;
        }
        ct::need(refused, "VAULT_FIXTURE_NEXT_UNAUTHORIZED");
        ++counts.refused_next;
    }
    ct::need(vault.terminal() && vault.held() == malformed &&
             vault.persisted() == 6 && vault.initial_cold_reads() == 6 &&
             vault.snapshot_reads() == 14 && vault.guard_reads() == 7 &&
             vault.guard_repeats() == 7 && vault.guard_denials() == 4, "VAULT_FIXTURE_COUNTS");
}
int run() {
    ct::need(ct::env(L"GITHUB_ACTIONS") == L"true" &&
             ct::env(L"RUNNER_ENVIRONMENT") == L"github-hosted" &&
             ct::env(L"GITHUB_REPOSITORY") == L"strmt7/FlitzFS" &&
             ct::env(L"RUNNER_OS") == L"Windows" &&
             ct::env(L"RUNNER_ARCH") == L"X64" &&
             ct::env(L"GITHUB_REF") == L"refs/heads/main" &&
             ct::env(L"GITHUB_EVENT_NAME") == L"push" &&
             ct::env(L"GITHUB_RUN_ATTEMPT") == L"1" &&
             ct::env(L"GITHUB_ACTOR") == L"strmt7" &&
             ct::env(L"GITHUB_TRIGGERING_ACTOR") == L"strmt7", "VAULT_HOSTED_SCOPE");
    ct::Token principal = ct::token();
    const auto temp = ct::env(L"RUNNER_TEMP");
    auto ancestors = ct::hold_chain(temp);
    nv::IdentityLedger identities(ancestors);
    auto outer = ct::create_dir(temp + L"\\flitz-clean-native-vault-r1", principal);
    identities.admit(outer.key);
    ct::members(outer.name, nullptr);
    auto good = ct::create_dir(outer.name + L"\\good", principal);
    identities.admit(good.key);
    auto malformed = ct::create_dir(outer.name + L"\\bad_commit", principal);
    identities.admit(malformed.key);
    nv::verify_outer_roster(outer, principal);

    const auto anchors = fixture_anchors();
    const auto raw0 = body0();
    auto raw1 = raw0;
    for (std::size_t i = 0; i < 4096; ++i) raw1[8192 + i] = static_cast<cg::Byte>((i * 13) % 251);
    ct::need(cg::sha256(cg::View(raw0)) == anchors[0].logical_sha &&
             cg::sha256(cg::View(raw1)) == anchors[1].logical_sha, "VAULT_FIXTURE_RAW_KAT");
    streaming_controls(raw0, raw1, anchors);
    const auto g0 = cg::build_generation(cg::View(raw0), 1, cg::Digest{});
    const auto g1 = cg::build_generation(cg::View(raw1), 2, anchors[0].manifest_sha);
    nv::Vault good_vault(outer, good, ancestors, principal, identities, anchors);
    nv::Vault bad_vault(outer, malformed, ancestors, principal, identities, anchors);
    Counts counts;
    exercise(good_vault, g0, g1, raw0, raw1, anchors, false, counts);
    exercise(bad_vault, g0, g1, raw0, raw1, anchors, true, counts);
    ct::need(counts.prior == 4 && counts.next == 1 && counts.hold == 1 &&
             counts.refused_next == 1 && counts.complete_readbacks == 7 &&
             counts.compared == 946211 && identities.count() == nv::own_id_count,
             "VAULT_FIXTURE_TOTAL");
    good_vault.verify_retained();
    bad_vault.verify_retained();
    nv::verify_outer_roster(outer, principal);
    ct::repeat_owned_dir(malformed, principal);
    ct::close(malformed.h);
    ct::repeat_owned_dir(good, principal);
    ct::close(good.h);
    ct::repeat_owned_dir(outer, principal);
    ct::close(outer.h);
    for (auto at = ancestors.rbegin(); at != ancestors.rend(); ++at) {
        ct::repeat_dir(*at);
        ct::close(at->h);
    }
    const auto births = good_vault.initial_cold_reads() + bad_vault.initial_cold_reads();
    const auto snapshots = good_vault.snapshot_reads() + bad_vault.snapshot_reads();
    const auto guards = good_vault.guard_reads() + bad_vault.guard_reads();
    const auto repeats = good_vault.guard_repeats() + bad_vault.guard_repeats();
    const auto denied = good_vault.guard_denials() + bad_vault.guard_denials();
    ct::need(births == 12 && snapshots == 28 && guards == 14 && repeats == 14 && denied == 8,
             "VAULT_FIXTURE_READ_TOTAL");
    std::printf("FLITZ_CLEAN_NATIVE_VAULT_R1 TOKEN elevation=%lu integrity=%lu type=%u\n",
                static_cast<unsigned long>(principal.elevation),
                static_cast<unsigned long>(principal.integrity), static_cast<unsigned>(principal.type));
    std::puts("FLITZ_CLEAN_NATIVE_VAULT_R1 PASS vaults=2 identities=15 roles=12 created_bytes=266236 "
              "writers_flush_close=12 cold_birth=12 snapshot_reads=28 guard_reads=14 guard_repeats=14 "
              "guard_denials=8 independent_read_handles=54 full_read_passes=68 max_simultaneous=6 decisions_prior=4 "
              "decisions_next=1 deliberate_hold=1 refused_unselected_next=1 logical_compares=7 logical_bytes=946211 "
              "stream_digest_kats=11 stream_refusals=4 logical_fragment_cap=65536 "
              "known_close=1 no_delete=1 no_overwrite=1 physical_powerloss=0 restart=0 owner_data=0 provider=0 store=0");
    return 0;
}
} // namespace
int wmain(int argc, wchar_t**) {
    try {
        ct::need(argc == 1, "VAULT_ARGC");
        return run();
    } catch (const ct::Failure& fault) {
        std::printf("FLITZ_CLEAN_NATIVE_VAULT_R1 HOLD phase=%s code=0x%08lx no_retry=1 no_delete=1 known_cleanup=0\n",
                    fault.phase, static_cast<unsigned long>(fault.code));
        return 78;
    } catch (...) {
        std::puts("FLITZ_CLEAN_NATIVE_VAULT_R1 HOLD phase=UNEXPECTED code=0x0000000d no_retry=1 no_delete=1 known_cleanup=0");
        return 78;
    }
}
