// Original finite UI CLI receipt bridge fixture. Exact preregistered source
// stream bytes only; no native capture, token, process, file, GO or UI toolkit.
#include "p1_clean_file_ui_cli_receipt.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ui = flitzfs::clean_product::ui;
namespace cli = ui::cli;
namespace cg = ui::cg;

namespace {
void require(bool ok) {
    if (!ok) {
        throw std::runtime_error("clean UI CLI receipt fixture");
    }
}
[[nodiscard]] cg::Digest digest(std::string_view text) {
    const auto parsed = ui::parse_expected(text);
    require(parsed.has_value());
    return *parsed;
}
[[nodiscard]] cg::Digest hash(std::string_view text) {
    cg::Bytes raw;
    raw.reserve(text.size());
    for (const char c : text) {
        raw.push_back(static_cast<cg::Byte>(static_cast<unsigned char>(c)));
    }
    return cg::sha256(raw);
}
[[nodiscard]] std::string complete(ui::Action action, std::string_view logical,
                                  std::string_view expected) {
    return "FLITZ_CLEAN_WINDOWS COMPLETE operation=" + std::string(cli::name(action)) +
           " logical=" + std::string(logical) + " expected=" + std::string(expected) +
           " known_close=YES overwrite=NO physical_durability=UNASSESSED store=NO\r\n";
}
[[nodiscard]] std::string hold(std::string_view reason, bool known) {
    std::string result = "FLITZ_CLEAN_WINDOWS HOLD ";
    if (!reason.empty()) {
        result += "reason=" + std::string(reason) + " ";
    }
    result += known ? "owner=KNOWN\r\n" : "owner=UNKNOWN\r\n";
    return result;
}
[[nodiscard]] std::string replaced(std::string text, std::string_view old,
                                  std::string_view replacement) {
    const auto pos = text.find(old);
    require(pos != std::string::npos && text.find(old, pos + old.size()) == std::string::npos);
    text.replace(pos, old.size(), replacement);
    return text;
}
struct Pos {
    ui::Action action;
    std::size_t logical;
    std::string_view expected;
    std::size_t bytes;
    std::string_view sha;
};
constexpr std::array<Pos, 12U> positives{{
    Pos{ui::Action::create, 0U,
        "60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de", 200U,
        "0b9b1a572d2547b82fe1ef347e6d11d93fe630a39718b5ca88a4064141de7ab8"},
    Pos{ui::Action::verify, 0U,
        "60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de", 201U,
        "f030219ce2b2bd2cb27fc447a9354437af57755c5d04a3125c5df55a43ce9d6e"},
    Pos{ui::Action::restore, 0U,
        "60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de", 201U,
        "90a602a4e8c9017cd013b6ed9f6697ccb169aa9c71f68f661681e6438b012edf"},
    Pos{ui::Action::create, 1U,
        "0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807", 200U,
        "1a7dddb4d8256ee0fe455b844281ffa94c8d774c3881227c3e25e8e414a204a9"},
    Pos{ui::Action::verify, 1U,
        "0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807", 201U,
        "fdef9951316e2c68b977f2876aa65f9224e104e57fa82df09893f40840bc37e8"},
    Pos{ui::Action::restore, 1U,
        "0e2138b19802f6e5aba8132204db5e29611920c4b33e523acc201a00dfab6807", 201U,
        "79e6543a196b2330e51d450acb1755300debceffe2d364138ca39122f07875e2"},
    Pos{ui::Action::create, 4097U,
        "2cfe0ccb95fb4d3bba94fdc42ed6655c3df8c2cae09ef57f2abea692a3db5508", 203U,
        "b110c9fb66c30c0a6174464d06607ef5a5e5cdb8b80eedc66b050b1e05fe8a95"},
    Pos{ui::Action::verify, 4097U,
        "2cfe0ccb95fb4d3bba94fdc42ed6655c3df8c2cae09ef57f2abea692a3db5508", 204U,
        "8d524a3a2a710a093cdec09eb419e3f1eacce037407bfa6b439f19e5561627ea"},
    Pos{ui::Action::restore, 4097U,
        "2cfe0ccb95fb4d3bba94fdc42ed6655c3df8c2cae09ef57f2abea692a3db5508", 204U,
        "736a3a654f4905ca19e71fa3132be7d918c047fd211e0b7262b0e6e280320e1f"},
    Pos{ui::Action::create, 65537U,
        "f23dd08217adc79c6d0c3b1e33153e3faa1ff057a420773e51d84b50281a980d", 204U,
        "e6aefc56bda69ef05e4ddb325bf02fc5a1a0c17b808669c5c2622b9c8581a679"},
    Pos{ui::Action::verify, 65537U,
        "f23dd08217adc79c6d0c3b1e33153e3faa1ff057a420773e51d84b50281a980d", 205U,
        "7d4ea6d987aced1298ba7c62dbaeea06d403a1fd80116a60b9f95b38b0ed9dd9"},
    Pos{ui::Action::restore, 65537U,
        "f23dd08217adc79c6d0c3b1e33153e3faa1ff057a420773e51d84b50281a980d", 205U,
        "4cc39f0cd9a21b6941e14fad54e41ff95daf1e7d919ab53167f80e28af2ad583"},
}};
struct Neg {
    std::string_view reason;
    std::size_t bytes;
    std::string_view sha;
};
constexpr std::array<Neg, 6U> negatives{{
    Neg{"CLEAN_WIN_DIRECTORY_CREATE_NEW", 76U,
        "19fc2b82e74809fc66ec7f38092e0b4048ba907840c1bfe5993848fd692834bf"},
    Neg{"CLEAN_WIN_RESTORE_TARGET_EXISTS_OR_UNKNOWN", 88U,
        "33cf95fe4f7bd3b5c295634b4ad04f701cb68fedb429dcef0f574e052df793bb"},
    Neg{"CLEAN_WIN_OPEN", 60U,
        "de331e147f10aad8103287eba325c8c78e31940f5243386fb7445f6922826c3e"},
    Neg{"CORE_OR_ALLOCATION", 64U,
        "c66958c6951bb1fca653225117046d065be9fbcebf9672897e7531bc5f336bce"},
    Neg{"CLEAN_WIN_DIGEST_TEXT", 67U,
        "fbff5af64e97e07d107f83c23b2b39d62ad184b7904d4e8afc7cf1e3b8f79aca"},
    Neg{"CLEAN_WIN_BUNDLE_RELATION", 71U,
        "fb18d3478eaef292bf9d48cc5d23516bb7b4a6124d29b2b09f268b594801d423"},
}};
constexpr std::string_view expected =
    "1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026";
[[nodiscard]] cli::Ticket ticket(ui::Action action, std::optional<std::size_t> logical) {
    return {71U, action, action == ui::Action::create ? cg::Digest{} : digest(expected), logical};
}
[[nodiscard]] constexpr cli::TerminalCustody all_custody() noexcept {
    return {true, true, true, true, true, true, true, true, true, true, true, true, true};
}
void assert_no_authority(const cli::Display& d) {
    require(d.publication_unassessed && d.residual_unassessed &&
            d.physical_durability_unassessed && !d.native_actual &&
            !d.go_actual && !d.successor_authorized);
}
}  // namespace

int main() {
    try {
        require(std::is_sorted(cli::reason_roster.begin(), cli::reason_roster.end()) &&
                std::adjacent_find(cli::reason_roster.begin(), cli::reason_roster.end()) ==
                    cli::reason_roster.end());
        std::size_t fixed_positive = 0U;
        for (const auto& k : positives) {
            const auto body = complete(k.action, std::to_string(k.logical), k.expected);
            require(body.size() == k.bytes && hash(body) == digest(k.sha));
            const cli::Ticket t{1U, k.action,
                k.action == ui::Action::create ? cg::Digest{} : digest(k.expected), k.logical};
            const auto report = cli::parse(t, 0, body, {});
            require(report.kind == cli::SyntaxKind::complete_report &&
                    report.logical == k.logical && report.reported_commit == digest(k.expected) &&
                    report.owner_reported_known && report.reason == cli::no_reason);
            ++fixed_positive;
        }
        const auto verify = ticket(ui::Action::verify, 0U);
        std::size_t fixed_hold = 0U;
        for (const auto& k : negatives) {
            const auto body = hold(k.reason, true);
            require(body.size() == k.bytes && hash(body) == digest(k.sha));
            const auto report = cli::parse(verify, 78, {}, body);
            require(report.kind == cli::SyntaxKind::known_hold_report &&
                    report.owner_reported_known && report.reason == cli::reason_index(k.reason) &&
                    report.logical == 0U && report.reported_commit == cg::Digest{});
            ++fixed_hold;
        }
        require(fixed_positive == 12U && fixed_hold == 6U);
        std::size_t known_labels = 0U;
        std::size_t unknown_labels = 0U;
        for (std::size_t i = 0; i != cli::reason_roster.size(); ++i) {
            for (const bool known : {false, true}) {
                const auto report = cli::parse(verify, 78, {}, hold(cli::reason_roster[i], known));
                require(report.reason == i && report.owner_reported_known == known &&
                        report.kind == (known ? cli::SyntaxKind::known_hold_report :
                                                 cli::SyntaxKind::unknown_hold_report) &&
                        report.logical == 0U && report.reported_commit == cg::Digest{});
                if (known) {
                    ++known_labels;
                } else {
                    ++unknown_labels;
                }
            }
        }
        for (const bool known : {false, true}) {
            const auto report = cli::parse(verify, 78, {}, hold({}, known));
            require(report.reason == cli::no_reason && report.owner_reported_known == known &&
                    report.kind == (known ? cli::SyntaxKind::known_hold_report :
                                             cli::SyntaxKind::unknown_hold_report));
            if (known) {
                ++known_labels;
            } else {
                ++unknown_labels;
            }
        }
        require(known_labels == 84U && unknown_labels == 84U);
        require(cli::parse(verify, 78, {}, {}).kind == cli::SyntaxKind::no_product_report);
        const auto good = complete(ui::Action::verify, "0", expected);
        const auto cap = complete(ui::Action::verify, "16777216", expected);
        require(cli::parse(ticket(ui::Action::verify, cg::max_logical), 0, cap, {}).logical ==
                cg::max_logical);
        require(cli::parse(ticket(ui::Action::verify, std::nullopt), 0, cap, {}).kind ==
                cli::SyntaxKind::complete_report);
        require(cli::parse(verify, 0, good, {}).kind == cli::SyntaxKind::complete_report);

        std::size_t malformed = 0U;
        const auto bad = [&](const cli::Ticket& t, int code, std::string_view out,
                             std::string_view err) {
            const auto report = cli::parse(t, code, out, err);
            require(report.kind == cli::SyntaxKind::malformed && !report.owner_reported_known &&
                    report.reason == cli::no_reason && report.logical == 0U &&
                    report.reported_commit == cg::Digest{});
            ++malformed;
        };
        bad(verify, 0, replaced(good, "\r\n", "\n"), {});
        bad(verify, 0, replaced(good, "\r\n", "\r"), {});
        bad(verify, 0, good + "\r\n", {});
        bad(verify, 0, std::string("\xef\xbb\xbf") + good, {});
        auto nul = good;
        nul[1U] = '\0';
        bad(verify, 0, nul, {});
        bad(verify, 0, replaced(good, "FLITZ", "flitz"), {});
        bad(verify, 0, replaced(good, "operation=inspect", "operation=verify"), {});
        bad(verify, 0, replaced(good, "operation=inspect", "operation=restore"), {});
        bad(verify, 0, replaced(good, "logical=0", "logical=00"), {});
        bad(verify, 0, replaced(good, "logical=0", "logical=-1"), {});
        bad(verify, 0, replaced(good, "logical=0", "logical=+1"), {});
        bad(ticket(ui::Action::verify, std::nullopt), 0,
            replaced(good, "logical=0", "logical=16777217"), {});
        bad(ticket(ui::Action::verify, std::nullopt), 0,
            replaced(good, "logical=0", "logical=999999999"), {});
        bad(verify, 0, replaced(good, "logical=0", "logical=1a"), {});
        bad(verify, 0, replaced(good, "logical=0", "logical= 0"), {});
        bad(verify, 0, replaced(good, "logical=0", "logical="), {});
        bad(verify, 0, replaced(good, " expected=", " digest="), {});
        auto upper = std::string(expected);
        upper[1U] = 'A';
        bad(verify, 0, replaced(good, expected, upper), {});
        bad(verify, 0, replaced(good, expected, std::string(64U, '0')), {});
        bad(verify, 0, replaced(good, expected, expected.substr(1U)), {});
        auto wrong = std::string(expected);
        wrong[0U] = '2';
        bad(verify, 0, replaced(good, expected, wrong), {});
        bad(verify, 0, replaced(good, "logical=0", "logical=1"), {});
        bad(verify, 0, replaced(good, "known_close=YES", "known_close=NO"), {});
        bad(verify, 0, replaced(good, "overwrite=NO", "overwrite=YES"), {});
        bad(verify, 0, replaced(good, "physical_durability=UNASSESSED", "physical_durability=YES"), {});
        bad(verify, 0, replaced(good, "store=NO", "store=YES"), {});
        bad(verify, 0, replaced(good, "store=NO", "store=NO extra=1"), {});
        bad(verify, 0, good, "x");
        bad(verify, 0, std::string(cli::max_stdout + 1U, 'x'), {});
        bad(verify, 78, {}, std::string(cli::max_stderr + 1U, 'x'));
        bad(verify, 78, {}, hold("CLEAN_WIN_NOT_A_ROLE", true));
        bad(verify, 78, {}, hold("clean_win_open", true));
        bad(verify, 78, {}, replaced(hold("CLEAN_WIN_OPEN", true), "owner=KNOWN", "owner=OTHER"));
        bad(verify, 78, {}, replaced(hold("CLEAN_WIN_OPEN", true), " owner=", "  owner="));
        bad(verify, 78, good, hold("CLEAN_WIN_OPEN", true));
        bad(verify, 79, {}, {});
        bad(verify, 0, {}, {});
        auto invalid = verify;
        invalid.id = 0U;
        bad(invalid, 0, good, {});
        invalid = verify;
        invalid.action = ui::Action::create;
        bad(invalid, 0, good, {});
        invalid = verify;
        invalid.external_expected = {};
        bad(invalid, 0, good, {});
        invalid = verify;
        invalid.independently_expected_logical = cg::max_logical + 1U;
        bad(invalid, 0, good, {});
        invalid = verify;
        invalid.action = static_cast<ui::Action>(99U);
        bad(invalid, 0, good, {});
        require(malformed == 42U);

        cli::Bridge complete_bridge;
        require(complete_bridge.begin(verify) && !complete_bridge.begin(verify));
        assert_no_authority(complete_bridge.view());
        require(cli::status(complete_bridge.view()) == "Waiting for the owned operation report...");
        cli::Terminal event{verify.id, verify.action, all_custody(), 0, good, {}};
        auto stale = event;
        ++stale.ticket;
        stale.custody = {};
        require(complete_bridge.finish(stale) == cli::JoinResult::ignored &&
                complete_bridge.view().state == cli::State::awaiting);
        require(complete_bridge.finish(event) == cli::JoinResult::report_sealed &&
                complete_bridge.view().state == cli::State::complete_report &&
                complete_bridge.view().reported_commit == verify.external_expected &&
                complete_bridge.view().reported_logical == 0U &&
                complete_bridge.view().reported_owner_known);
        require(cli::status(complete_bridge.view()) ==
                "Operation reported complete. Independent file confirmation pending.");
        require(!complete_bridge.begin(verify) &&
                complete_bridge.finish(event) == cli::JoinResult::ignored);
        assert_no_authority(complete_bridge.view());

        cli::Bridge held;
        require(held.begin(verify));
        const auto known_body = hold("CLEAN_WIN_RESTORE_TARGET_EXISTS_OR_UNKNOWN", true);
        const cli::Terminal known{verify.id, verify.action, all_custody(), 78, {}, known_body};
        require(held.finish(known) == cli::JoinResult::report_sealed &&
                held.view().state == cli::State::known_hold &&
                held.view().closed_reason == cli::reason_index("CLEAN_WIN_RESTORE_TARGET_EXISTS_OR_UNKNOWN") &&
                held.view().reported_owner_known && !held.begin(verify));
        require(cli::status(held.view()) ==
                "Operation reported held. Residual output unassessed; do not retry or remove it.");
        assert_no_authority(held.view());

        constexpr std::array<bool cli::TerminalCustody::*, 13U> cuts{{
            &cli::TerminalCustody::exact_image_source,
            &cli::TerminalCustody::direct_relationship,
            &cli::TerminalCustody::natural_terminal,
            &cli::TerminalCustody::stdout_eof,
            &cli::TerminalCustody::stderr_eof,
            &cli::TerminalCustody::capture_retired,
            &cli::TerminalCustody::direct_retired,
            &cli::TerminalCustody::actual_child_standard_token,
            &cli::TerminalCustody::parent_self_child_join,
            &cli::TerminalCustody::explicit_go_transition,
            &cli::TerminalCustody::module_roster_qualified,
            &cli::TerminalCustody::no_extra_child,
            &cli::TerminalCustody::held_path_authority
        }};
        std::size_t sticky_unknown = 0U;
        const auto fence = [&](const cli::Terminal& bad_event) {
            cli::Bridge bridge;
            require(bridge.begin(verify) && bridge.finish(bad_event) == cli::JoinResult::sticky_unknown &&
                    bridge.view().state == cli::State::fenced_unknown &&
                    bridge.view().ticket == verify.id && bridge.view().reported_commit == cg::Digest{} &&
                    !bridge.view().reported_owner_known && !bridge.begin(verify) &&
                    bridge.finish(event) == cli::JoinResult::ignored);
            require(cli::status(bridge.view()) ==
                    "Operation held: retirement or receipt unknown. Further work disabled.");
            assert_no_authority(bridge.view());
            ++sticky_unknown;
        };
        for (const auto cut : cuts) {
            auto broken = event;
            broken.custody.*cut = false;
            fence(broken);
        }
        auto broken = event;
        broken.action = ui::Action::restore;
        fence(broken);
        const auto unknown_body = hold("CLEAN_WIN_OPEN", false);
        fence({verify.id, verify.action, all_custody(), 78, {}, unknown_body});
        fence({verify.id, verify.action, all_custody(), 78, {}, {}});
        fence({verify.id, verify.action, all_custody(), 0, "malformed", {}});
        require(sticky_unknown == 17U);

        std::puts("FLITZ_FS_CLEAN_UI_CLI_RECEIPT_BRIDGE_PURE PASS fixed_complete=12 fixed_hold=6 "
                  "known_labels=84 unknown_labels=84 malformed=42 stale_ticket=1 "
                  "sticky_unknown=17 no_successor=YES publication=UNASSESSED residual=UNASSESSED "
                  "physical_durability=UNASSESSED native=NO go=NO");
        return 0;
    } catch (...) {
        std::fputs("FLITZ_FS_CLEAN_UI_CLI_RECEIPT_BRIDGE_PURE HOLD\n", stderr);
        return 78;
    }
}
