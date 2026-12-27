// Original private hosted multiple-direct ordinary file ingestion fixture.
// Parent must never log the private authority line or invoke an unrecognized mode.
#include "clean_ordinary_ingest.hpp"
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>

namespace ci = flitz::clean_ordinary_ingest;
namespace nt = ci::nt;

namespace {
void check(bool value) { nt::need(value, "INGEST_TEST_CONTROL"); }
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
[[nodiscard]] ci::Authority argument(const wchar_t* body) {
    check(body != nullptr);
    std::string text;
    text.reserve(ci::authority_extent);
    for (std::size_t at = 0; at < ci::authority_extent; ++at) {
        const auto ch = body[at];
        check(ch >= 32 && ch <= 126);
        text.push_back(static_cast<char>(ch));
    }
    check(body[ci::authority_extent] == L'\0');
    return ci::decode(text);
}
void pipe_text(std::string_view text) {
    check(!text.empty() && text.size() <= 2048);
    HANDLE pipe = GetStdHandle(STD_OUTPUT_HANDLE);
    check(pipe != INVALID_HANDLE_VALUE && pipe != nullptr && GetFileType(pipe) == FILE_TYPE_PIPE);
    DWORD actual = 0;
    const auto expected = static_cast<DWORD>(text.size());
    nt::win(WriteFile(pipe, text.data(), expected, &actual, nullptr), "INGEST_PRIVATE_PIPE");
    check(actual == expected);
}
[[nodiscard]] std::string amounts(const ci::Receipt& result, bool view_observed, bool vault_observed) {
    return " view_file_alloc_observed=" + std::to_string(static_cast<unsigned>(view_observed)) +
        " view_file_alloc=" + std::to_string(result.projected_allocation) +
        " vault_body_alloc_observed=" + std::to_string(static_cast<unsigned>(vault_observed)) +
        " vault_body_alloc=" + std::to_string(result.vault_allocation);
}
void stage_receipt(std::string text, const ci::Receipt& result, bool view_observed, bool vault_observed) {
    check(text.size() <= 1024);
    // Private next line passed by parent only after independent direct process,
    // both EOFs and explicit caller pipe-reader owners are known retired.
    pipe_text(text + amounts(result, view_observed, vault_observed) + "\n" + ci::encode(result.next) + "\n");
}
void prepared() {
    const auto r = ci::prepare();
    check(r.next.stage == 1 && r.projected_allocation == 0 && r.vault_allocation == 0);
    stage_receipt("FLITZ_CFAPI_ORDINARY_INGEST_PREPARE_R1 PASS root_registered=1 "
                  "disconnected=1 view_empty=1 vault_empty=1 own_dirs=3 "
                  "known_close=1 authority_bytes=362 authority_refused=16", r, false, false);
}
void written(const ci::Authority& input) {
    const auto r = ci::ordinary_write(input);
    check(r.next.stage == 2 && r.view_reads == 1 && r.writer_closes == 1 &&
          r.cold_closes == 1 && r.vault_allocation == 0);
    stage_receipt("FLITZ_CFAPI_ORDINARY_INGEST_WRITE_R1 PASS ordinary_create_new=1 "
                  "logical=135173 eof_short=4101 writer_flush_close=1 "
                  "settled_cold_close=1 same_id_acl=1 positive_usn=1 known_close=1 authority_bytes=362 authority_refused=16", r, true, false);
}
void converted(const ci::Authority& input) {
    const auto r = ci::convert(input);
    check(r.next.stage == 3 && r.view_reads == 4 && r.writer_closes == 3 &&
          r.cold_closes == 3 && r.guard_closes == 3 && r.vault_cold_reads == 3 &&
          r.vault_guard_reads == 11 && r.contention_denials == 23);
    stage_receipt("FLITZ_CFAPI_ORDINARY_INGEST_CONVERT_R1 PASS original_capture=1 "
                  "view_reads=4 immutable_g0=1 payload=65829 manifest=416 commit=192 complete_encoded=66437 "
                  "writer_flush_close=3 cold_reads_close=3 guard_reads=11 guard_closes=3 "
                  "share_denials=23 same_held_id_acl=1 capture_usn_repeat=1 conversion_held_usn_repeat=1 "
                  "conversion_api_usn_output=NOT_REQUESTED convert_once=1 mark_in_sync_only=1 compare_usn=0 "
                  "full_ondisk=135173 modified=0 "
                  "reclaim=0 disconnected=1 known_close=1 authority_bytes=362 authority_refused=16", r, true, true);
}
void read_app(const ci::Authority& input) {
    const auto r = ci::ordinary_read(input);
    check(r.next.stage == 4 && r.view_reads == 1 && r.vault_allocation == 0);
    stage_receipt("FLITZ_CFAPI_ORDINARY_INGEST_READ_R1 PASS ordinary_open_read=1 "
                  "logical=135173 eof_short=4101 full_ondisk=135173 modified=0 same_id_acl=1 "
                  "positive_usn_repeat=1 disconnected=1 known_close=1 authority_bytes=362 authority_refused=16", r, true, false);
}
void finished(const ci::Authority& input) {
    const auto r = ci::finish(input);
    check(r.next == input && r.view_reads == 2 && r.vault_guard_reads == 9 &&
          r.guard_closes == 3 && r.contention_denials == 3 &&
          r.vault_cold_reads == 3 && r.cold_closes == 3);
    pipe_text("FLITZ_CFAPI_ORDINARY_INGEST_FINISH_R1 PASS full_hydrated_clean_before=1 "
              "unregister_once=1 survivor_same_id_acl_bytes=1 post_vault=1 guard_reads=9 "
              "guard_closes=3 fresh_named_vault_reads_close=3 share_denials=3 logical=135173 eof_short=4101 known_close=1 "
              "no_delete=1 no_overwrite=1 no_force=1 dehydrate=0 provider_connection=0 network=0 "
              "distinct_volume=0 physical_powerloss=0 medium_store=0 owner_data=0 authority_refused=16" +
              amounts(r, true, true) + "\n");
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    try {
        hosted();
        check(argc >= 2 && argv != nullptr && argv[1] != nullptr);
        const std::wstring_view mode(argv[1]);
        if (argc == 2 && mode == L"--prepare") { prepared(); return 0; }
        if (argc == 3 && mode == L"--ordinary-write") { written(argument(argv[2])); return 0; }
        if (argc == 3 && mode == L"--convert") { converted(argument(argv[2])); return 0; }
        if (argc == 3 && mode == L"--ordinary-read") { read_app(argument(argv[2])); return 0; }
        if (argc == 3 && mode == L"--finish") { finished(argument(argv[2])); return 0; }
        nt::stop("INGEST_TEST_ARGC");
    } catch (const nt::Failure& fault) {
        std::fprintf(stderr, "FLITZ_CFAPI_ORDINARY_INGEST_R1 HOLD phase=%s code=0x%08lx no_retry=1 no_delete=1 known_cleanup=0\n",
                     fault.phase, static_cast<unsigned long>(fault.code));
        return 78;
    } catch (...) {
        std::fputs("FLITZ_CFAPI_ORDINARY_INGEST_R1 HOLD phase=UNEXPECTED no_retry=1 no_delete=1 known_cleanup=0\n",
                   stderr);
        return 78;
    }
}
