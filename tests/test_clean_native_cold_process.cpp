// Original native two-direct producer/reader engineering fixture.
// The authority line is captured privately by the bounded native host.
// No provider, network, mount, crash injection or owner-file operation.
#include "clean_native_cold_process.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace nc = flitz::clean_native_cold_process;
namespace nt = nc::nt;
namespace cg = nc::cg;
namespace cc = nc::cc;

namespace {
void check(bool value) { nt::need(value, "COLD_TEST_CONTROL"); }

// Exact original independently authored prior portable cold-ticket KAT
// construction; no legacy native core or supplier compression source.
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

nc::Input input() {
    const auto old = raw0();
    auto next = old;
    for (std::size_t at = 0; at < 4096; ++at)
        next[8192 + at] = static_cast<cg::Byte>((at * 13) % 251);
    auto g0 = cg::build_generation(cg::View(old), 1, cg::Digest{});
    auto g1 = cg::build_generation(cg::View(next), 2, initial_anchor().manifest_sha);
    auto c0 = from_hex("464c545a4748303101000000c000000001000000000000000510020000000000a001000025010100ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000");
    auto c1 = from_hex("464c545a4748303101000000c000000002000000000000000510020000000000a0010000190201005cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c981496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501000000000000000000000000000000000000000000000000");
    return {std::move(g0), std::move(g1), {std::move(c0), std::move(c1)}};
}

// The exact current source is designed only for a private hosted actor
// with redirected output. Never expose the native authority at a terminal.
void pipe_text(std::string_view text) {
    check(!text.empty() && text.size() <= 1024);
    HANDLE pipe = GetStdHandle(STD_OUTPUT_HANDLE);
    check(pipe != INVALID_HANDLE_VALUE && pipe != nullptr && GetFileType(pipe) == FILE_TYPE_PIPE);
    DWORD actual = 0;
    const auto expected = static_cast<DWORD>(text.size());
    nt::win(WriteFile(pipe, text.data(), expected, &actual, nullptr), "COLD_TEST_PIPE");
    check(actual == expected);
    // Inherited process output pipe is not a caller-owned file handle.
    // The parent proves EOF, natural exit and its own reader retirement.
}

std::string checked_hex_argument(const wchar_t* raw, std::size_t width) {
    check(raw != nullptr && width > 0 && width <= 64);
    std::string result;
    result.reserve(width);
    for (std::size_t at = 0; at < width; ++at) {
        const auto ch = raw[at];
        check((ch >= L'0' && ch <= L'9') || (ch >= L'a' && ch <= L'f'));
        result.push_back(static_cast<char>(ch));
    }
    check(raw[width] == L'\0');
    return result;
}
void hosted() {
    check(nt::env(L"GITHUB_ACTIONS") == L"true" &&
          nt::env(L"RUNNER_ENVIRONMENT") == L"github-hosted" &&
          nt::env(L"GITHUB_REPOSITORY") == L"strmt7/FlitzFS" &&
          nt::env(L"RUNNER_OS") == L"Windows" &&
          nt::env(L"RUNNER_ARCH") == L"X64" &&
          nt::env(L"GITHUB_REF") == L"refs/heads/main" &&
          nt::env(L"GITHUB_EVENT_NAME") == L"push" &&
          nt::env(L"GITHUB_RUN_ATTEMPT") == L"1" &&
          nt::env(L"GITHUB_ACTOR") == L"strmt7" &&
          nt::env(L"GITHUB_TRIGGERING_ACTOR") == L"strmt7");
}
int produce() {
    const auto generated = input();
    const auto result = nc::produce(generated, initial_anchor(), next_anchor());
    check(result.roles == 24 && result.writer_closes == 25 && result.cold_reads == 50 &&
          result.cold_closes == 25 && result.guard_reads == 40 && result.guard_closes == 20 &&
          result.identities == 32);
    const auto authority = nc::encode_external(result.external);
    check(authority.size() == nc::authority_bytes &&
          nc::decode_external(authority) == result.external);
    // Exactly two lines, LF via WriteFile. The private second line must not
    // be emitted by the wrapper; it is an out-of-band authority for a new
    // process only after known producer/pipe retirement.
    const std::string receipt =
        "FLITZ_CLEAN_NATIVE_COLD_PRODUCER_R1 PASS fixtures=5 body_roles=24 ticket_bytes=1024 "
        "identities=32 writer_flush_close=25 cold_reads=50 cold_closes=25 guard_reads=40 "
        "guard_closes=20 authority_bytes=198 authority_refused=11 known_close=1 "
        "no_delete=1 no_overwrite=1 physical_powerloss=0 provider=0 owner_data=0\n";
    pipe_text(receipt + authority);
    return 0;
}
int reopen(wchar_t** argv) {
    constexpr std::array<std::size_t, 5> widths{{16, 32, 32, 32, 64}};
    std::string text = "FLITZ_COLD_AUTH1";
    for (std::size_t at = 0; at < widths.size(); ++at) {
        text.push_back(' ');
        text += checked_hex_argument(argv[at + 2], widths[at]);
    }
    text.push_back('\n');
    const auto external = nc::decode_external(text);
    check(nc::encode_external(external) == text);
    const auto result = nc::reopen_all(external, initial_anchor(), next_anchor());
    check(result.fixtures == 5 && result.present == 24 && result.absent == 6 &&
          result.full_reads == 44 && result.orphan_metadata == 3 && result.selections == 4 &&
          result.holds == 1 && result.fragments == 12 && result.compared == 540692 &&
          result.identities == 32 && result.file_closes == 25);
    pipe_text("FLITZ_CLEAN_NATIVE_COLD_READER_R1 PASS fixtures=5 present=24 absent=6 "
              "ticket_bytes=1024 identities=32 full_reads=44 orphan_metadata=3 "
              "selections=4 deliberate_hold=1 hold_reader_refused=1 fragments=12 "
              "logical_compared=540692 file_closes=25 authority_refused=11 known_close=1 "
              "prior_flush_evidence=0 no_delete=1 physical_powerloss=0 provider=0 owner_data=0\n");
    return 0;
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    try {
        hosted();
        check(argc >= 2 && argv != nullptr && argv[1] != nullptr);
        const std::wstring_view mode(argv[1]);
        if (argc == 2 && mode == L"--produce") return produce();
        if (argc == 7 && mode == L"--cold-known") return reopen(argv);
        nt::stop("COLD_TEST_ARGC");
    } catch (const nt::Failure& fault) {
        std::fprintf(stderr, "FLITZ_CLEAN_NATIVE_COLD_R1 HOLD phase=%s code=0x%08lx no_retry=1 no_delete=1 known_cleanup=0\n",
                     fault.phase, static_cast<unsigned long>(fault.code));
        return 78;
    } catch (...) {
        std::fputs("FLITZ_CLEAN_NATIVE_COLD_R1 HOLD phase=UNEXPECTED no_retry=1 no_delete=1 known_cleanup=0\n",
                   stderr);
        return 78;
    }
}
