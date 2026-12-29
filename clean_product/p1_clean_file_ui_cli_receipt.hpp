#pragma once
// Original exact clean Windows CLI receipt syntax and UI display join.
// This pure source never launches a process, owns a native handle, executes
// GO, inspects a file or grants release/cleanup authority. Reports remain
// separate from actual publication and file ownership evidence.
#include "p1_clean_file_ui_presenter.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace flitzfs::clean_product::ui::cli {
namespace cg = flitzfs::clean_generation;
inline constexpr std::size_t max_stdout = 512U;
inline constexpr std::size_t max_stderr = 256U;
inline constexpr std::array<std::string_view, 83U> reason_roster{{
    "CLEAN_WIN_ACL_CLOSE_UNKNOWN",
    "CLEAN_WIN_ARGV",
    "CLEAN_WIN_BACKUP_RESTORE_ENABLED",
    "CLEAN_WIN_BODY_CAP",
    "CLEAN_WIN_BODY_CHANGED",
    "CLEAN_WIN_BUNDLE_CHANGED",
    "CLEAN_WIN_BUNDLE_READER",
    "CLEAN_WIN_BUNDLE_RELATION",
    "CLEAN_WIN_CANDIDATE_PARITY",
    "CLEAN_WIN_CLOSE_UNKNOWN",
    "CLEAN_WIN_COLD_WRITE",
    "CLEAN_WIN_CREATED_BUNDLE",
    "CLEAN_WIN_DIGEST_TEXT",
    "CLEAN_WIN_DIGEST_ZERO",
    "CLEAN_WIN_DIRECTORY_ACL",
    "CLEAN_WIN_DIRECTORY_ACL_OWNER",
    "CLEAN_WIN_DIRECTORY_ALIAS",
    "CLEAN_WIN_DIRECTORY_CHANGED",
    "CLEAN_WIN_DIRECTORY_CREATE_NEW",
    "CLEAN_WIN_DIRECTORY_VOLUME",
    "CLEAN_WIN_DRIVE",
    "CLEAN_WIN_ELEVATION",
    "CLEAN_WIN_EOF",
    "CLEAN_WIN_FILE_IDENTITY",
    "CLEAN_WIN_FILE_LINKS_OR_EXTENT",
    "CLEAN_WIN_FILE_SHAPE",
    "CLEAN_WIN_FINAL_PATH",
    "CLEAN_WIN_FLUSH",
    "CLEAN_WIN_GENERATION_PROFILE",
    "CLEAN_WIN_IMPERSONATION",
    "CLEAN_WIN_INPUT_CAP",
    "CLEAN_WIN_INPUT_CHANGED",
    "CLEAN_WIN_NEW_FILE",
    "CLEAN_WIN_NTFS",
    "CLEAN_WIN_OPEN",
    "CLEAN_WIN_OUTPUT_ALIAS",
    "CLEAN_WIN_OUTPUT_CAP",
    "CLEAN_WIN_OWNER_ALIAS",
    "CLEAN_WIN_OWNER_CAP",
    "CLEAN_WIN_OWNER_INVALID",
    "CLEAN_WIN_OWNER_UNKNOWN",
    "CLEAN_WIN_PATH_ABSOLUTE",
    "CLEAN_WIN_PATH_CAP",
    "CLEAN_WIN_PATH_CHARACTER",
    "CLEAN_WIN_PATH_COMPONENT",
    "CLEAN_WIN_PATH_DEPTH",
    "CLEAN_WIN_PATH_ROOT",
    "CLEAN_WIN_PATH_TRAILING",
    "CLEAN_WIN_PATH_UTF16",
    "CLEAN_WIN_PRIVATE_ACE",
    "CLEAN_WIN_PRIVATE_ACE_DUPLICATE",
    "CLEAN_WIN_PRIVATE_ACE_SID",
    "CLEAN_WIN_PRIVATE_ACE_UNEXPECTED",
    "CLEAN_WIN_PRIVATE_DACL",
    "CLEAN_WIN_PRIVATE_DIRECTORY",
    "CLEAN_WIN_PRIVATE_USER_MISSING",
    "CLEAN_WIN_PRIVILEGE_LOOKUP",
    "CLEAN_WIN_PRIVILEGE_READ",
    "CLEAN_WIN_PRIVILEGE_SHAPE",
    "CLEAN_WIN_PROCESS_TOKEN",
    "CLEAN_WIN_READ",
    "CLEAN_WIN_READER_EXTENT",
    "CLEAN_WIN_RENAME_EXTENT",
    "CLEAN_WIN_RENAME_NO_REPLACE",
    "CLEAN_WIN_RENAME_OWNED",
    "CLEAN_WIN_RENAME_RESULT",
    "CLEAN_WIN_RESTORE_ALIAS",
    "CLEAN_WIN_RESTORE_COLD",
    "CLEAN_WIN_RESTORE_TARGET_EXISTS_OR_UNKNOWN",
    "CLEAN_WIN_RETIRE_STATE",
    "CLEAN_WIN_REWIND",
    "CLEAN_WIN_SLOT",
    "CLEAN_WIN_STREAM_INFO",
    "CLEAN_WIN_STREAM_SHAPE",
    "CLEAN_WIN_SYSTEM_SID",
    "CLEAN_WIN_THREAD_TOKEN_UNKNOWN",
    "CLEAN_WIN_USER_CHANGED",
    "CLEAN_WIN_USER_SID_RANGE",
    "CLEAN_WIN_USER_SID_SHAPE",
    "CLEAN_WIN_USER_TOKEN",
    "CLEAN_WIN_WRITE",
    "CLEAN_WIN_WRITE_RESULT",
    "CORE_OR_ALLOCATION",
}};
inline constexpr std::size_t no_reason = reason_roster.size();
static_assert(reason_roster.size() == 83U);

enum class SyntaxKind : std::uint8_t {
    malformed, complete_report, known_hold_report, unknown_hold_report, no_product_report
};
struct Ticket {
    std::uint64_t id{};
    Action action{};
    cg::Digest external_expected{};
    std::optional<std::size_t> independently_expected_logical{};
};
[[nodiscard]] constexpr bool exact_ticket(const Ticket& t) noexcept {
    return t.id != 0U && valid_action(t.action) &&
           (!t.independently_expected_logical || *t.independently_expected_logical <= cg::max_logical) &&
           (t.action == Action::create ? t.external_expected == cg::Digest{} :
                                        t.external_expected != cg::Digest{});
}
struct Syntax {
    SyntaxKind kind{SyntaxKind::malformed};
    std::size_t logical{};
    cg::Digest reported_commit{};
    std::size_t reason{no_reason};
    bool owner_reported_known{};
};
[[nodiscard]] constexpr std::string_view name(Action action) noexcept {
    if (action == Action::create) {
        return "create";
    }
    if (action == Action::verify) {
        return "inspect";
    }
    if (action == Action::restore) {
        return "restore";
    }
    return {};
}
[[nodiscard]] constexpr bool consume(std::string_view& text, std::string_view prefix) noexcept {
    if (text.size() > max_stdout || prefix.size() > max_stdout || !text.starts_with(prefix)) {
        return false;
    }
    text.remove_prefix(prefix.size());
    return true;
}
[[nodiscard]] constexpr std::optional<std::string_view> single_crlf(std::string_view bytes) noexcept {
    // Exact preregistered Windows CRT text stream boundary. No LF fallback,
    // BOM, embedded controls or second line. Syntax is not runtime evidence.
    if (bytes.size() > max_stdout || !bytes.ends_with("\r\n")) {
        return std::nullopt;
    }
    bytes.remove_suffix(2U);
    for (const char c : bytes) {
        const auto v = static_cast<unsigned char>(c);
        if (v < 0x20U || v > 0x7eU) {
            return std::nullopt;
        }
    }
    return bytes;
}
[[nodiscard]] constexpr std::optional<std::size_t> decimal(std::string_view text) noexcept {
    if (text.empty() || text.size() > 8U || (text.size() > 1U && text.front() == '0')) {
        return std::nullopt;
    }
    std::size_t value = 0U;
    for (const char c : text) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        const auto digit = static_cast<std::size_t>(c - '0');
        if (value > (cg::max_logical - digit) / 10U) {
            return std::nullopt;
        }
        value = value * 10U + digit;
    }
    return value;
}
[[nodiscard]] constexpr std::optional<std::size_t> reason_index(std::string_view text) noexcept {
    for (std::size_t i = 0; i != reason_roster.size(); ++i) {
        if (text == reason_roster[i]) {
            return i;
        }
    }
    return std::nullopt;
}
[[nodiscard]] inline Syntax parse(const Ticket& ticket, int natural_exit,
                                  std::string_view stdout_bytes,
                                  std::string_view stderr_bytes) noexcept {
    if (!exact_ticket(ticket) || stdout_bytes.size() > max_stdout ||
        stderr_bytes.size() > max_stderr) {
        return {};
    }
    if (natural_exit == 0) {
        if (!stderr_bytes.empty()) {
            return {};
        }
        const auto line = single_crlf(stdout_bytes);
        if (!line) {
            return {};
        }
        auto t = *line;
        if (!consume(t, "FLITZ_CLEAN_WINDOWS COMPLETE operation=") ||
            !consume(t, name(ticket.action)) || !consume(t, " logical=")) {
            return {};
        }
        const auto space = t.find(' ');
        if (space == std::string_view::npos) {
            return {};
        }
        const auto logical = decimal(t.substr(0U, space));
        if (!logical || (ticket.independently_expected_logical &&
                         *logical != *ticket.independently_expected_logical)) {
            return {};
        }
        t.remove_prefix(space);
        if (!consume(t, " expected=") || t.size() < 64U) {
            return {};
        }
        const auto expected = parse_expected(t.substr(0U, 64U));
        if (!expected || (ticket.action != Action::create &&
                          *expected != ticket.external_expected)) {
            return {};
        }
        t.remove_prefix(64U);
        if (t != " known_close=YES overwrite=NO physical_durability=UNASSESSED store=NO") {
            return {};
        }
        return {SyntaxKind::complete_report, *logical, *expected, no_reason, true};
    }
    if (natural_exit != 78 || !stdout_bytes.empty()) {
        return {};
    }
    if (stderr_bytes.empty()) {
        // The test-only wrapper can refuse before product entry. Empty streams
        // never imply a product command, its output, or file retirement.
        return {SyntaxKind::no_product_report, 0U, {}, no_reason, false};
    }
    const auto line = single_crlf(stderr_bytes);
    if (!line) {
        return {};
    }
    auto t = *line;
    if (!consume(t, "FLITZ_CLEAN_WINDOWS HOLD ")) {
        return {};
    }
    auto reason = no_reason;
    if (consume(t, "reason=")) {
        const auto space = t.find(' ');
        if (space == std::string_view::npos) {
            return {};
        }
        const auto found = reason_index(t.substr(0U, space));
        if (!found) {
            return {};
        }
        reason = *found;
        t.remove_prefix(space);
        if (!consume(t, " ")) {
            return {};
        }
    }
    if (t == "owner=KNOWN") {
        // The source reports known registered-owner retirement only. It may
        // still leave a new partial directory/file or .flitz-incomplete.
        return {SyntaxKind::known_hold_report, 0U, {}, reason, true};
    }
    if (t == "owner=UNKNOWN") {
        return {SyntaxKind::unknown_hold_report, 0U, {}, reason, false};
    }
    return {};
}

// The caller must independently own all actual direct process/capture/token/
// image and path evidence. This struct is a finite pure witness premise, not
// a native observation or a substitute for the actual parent controller.
struct TerminalCustody {
    bool exact_image_source{};
    bool direct_relationship{};
    bool natural_terminal{};
    bool stdout_eof{};
    bool stderr_eof{};
    bool capture_retired{};
    bool direct_retired{};
    bool actual_child_standard_token{};
    bool parent_self_child_join{};
    bool explicit_go_transition{};
    bool module_roster_qualified{};
    bool no_extra_child{};
    bool held_path_authority{};
};
[[nodiscard]] constexpr bool complete_custody(const TerminalCustody& c) noexcept {
    return c.exact_image_source && c.direct_relationship && c.natural_terminal &&
           c.stdout_eof && c.stderr_eof && c.capture_retired && c.direct_retired &&
           c.actual_child_standard_token && c.parent_self_child_join &&
           c.explicit_go_transition && c.module_roster_qualified && c.no_extra_child &&
           c.held_path_authority;
}
struct Terminal {
    std::uint64_t ticket{};
    Action action{};
    TerminalCustody custody{};
    int natural_exit{};
    std::string_view stdout_bytes{};
    std::string_view stderr_bytes{};
};
enum class State : std::uint8_t { idle, awaiting, complete_report, known_hold, fenced_unknown };
enum class JoinResult : std::uint8_t { ignored, report_sealed, sticky_unknown };
struct Display {
    State state{State::idle};
    std::uint64_t ticket{};
    Action action{};
    std::size_t reported_logical{};
    cg::Digest reported_commit{};
    std::size_t closed_reason{no_reason};
    bool reported_owner_known{};
    bool publication_unassessed{true};
    bool residual_unassessed{true};
    bool physical_durability_unassessed{true};
    bool native_actual{false};
    bool go_actual{false};
    bool successor_authorized{false};
};
[[nodiscard]] constexpr std::string_view status(const Display& view) noexcept {
    switch (view.state) {
        case State::idle: return "No owned operation report.";
        case State::awaiting: return "Waiting for the owned operation report...";
        case State::complete_report: return "Operation reported complete. Independent file confirmation pending.";
        case State::known_hold: return "Operation reported held. Residual output unassessed; do not retry or remove it.";
        case State::fenced_unknown: return "Operation held: retirement or receipt unknown. Further work disabled.";
    }
    return "Operation unavailable.";
}
class Bridge {
public:
    Bridge() = default;
    Bridge(const Bridge&) = delete;
    Bridge& operator=(const Bridge&) = delete;

    [[nodiscard]] const Display& view() const noexcept { return display_; }
    // Exact read-only retained ticket identity. A match is not live or
    // retirement authority and does not authorize resetting this one-shot bridge.
    [[nodiscard]] bool matches_ticket(const Ticket& t) const noexcept {
        return ticket_ && exact_ticket(t) && ticket_->id==t.id && ticket_->action==t.action &&
            ticket_->external_expected==t.external_expected &&
            ticket_->independently_expected_logical==t.independently_expected_logical;
    }
    [[nodiscard]] bool begin(const Ticket& t) noexcept {
        if (ticket_ || display_.state != State::idle || !exact_ticket(t)) {
            return false;
        }
        ticket_ = t;
        display_.ticket = t.id;
        display_.action = t.action;
        display_.state = State::awaiting;
        return true;
    }
    [[nodiscard]] JoinResult finish(const Terminal& event) noexcept {
        if (!ticket_ || display_.state != State::awaiting || event.ticket != ticket_->id) {
            return JoinResult::ignored;
        }
        // Matching contradictory or unretired results are sticky. Neither
        // syntax nor a reported success can replace the actual custody join.
        if (event.action != ticket_->action || !complete_custody(event.custody)) {
            return fence();
        }
        const auto report = parse(*ticket_, event.natural_exit,
                                  event.stdout_bytes, event.stderr_bytes);
        if (report.kind == SyntaxKind::complete_report) {
            display_.state = State::complete_report;
            display_.reported_logical = report.logical;
            display_.reported_commit = report.reported_commit;
            display_.reported_owner_known = true;
            return JoinResult::report_sealed;
        }
        if (report.kind == SyntaxKind::known_hold_report) {
            display_.state = State::known_hold;
            display_.closed_reason = report.reason;
            display_.reported_owner_known = true;
            return JoinResult::report_sealed;
        }
        return fence();
    }

private:
    // Retain the active identity. No release, reset, auto-retry or successor
    // API exists in this source even after a known terminal report; a future
    // native adapter must separately prove actual file result/owner authority.
    [[nodiscard]] JoinResult fence() noexcept {
        display_.state = State::fenced_unknown;
        display_.reported_logical = 0U;
        display_.reported_commit = {};
        display_.closed_reason = no_reason;
        display_.reported_owner_known = false;
        return JoinResult::sticky_unknown;
    }
    std::optional<Ticket> ticket_{};
    Display display_{};
};
}  // namespace flitzfs::clean_product::ui::cli
