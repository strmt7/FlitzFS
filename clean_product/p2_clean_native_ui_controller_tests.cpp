// Original portable controls for the distinctly owned native UI boundary.
#include "p2_clean_native_ui_controller.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
namespace ni = flitzfs::clean_product::native_ui;
namespace cg = flitzfs::clean_generation;
constexpr auto create = ni::Action::create;
constexpr auto verify = ni::Action::verify;
constexpr auto restore = ni::Action::restore;
constexpr std::string_view expected_text = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
const auto expected = *flitzfs::clean_product::ui::parse_expected(expected_text);
void check(bool yes) {
    if (!yes) {
        std::fputs("CLEAN_NATIVE_UI_CONTROL_HOLD\n", stderr);
        std::exit(1);
    }
}
ni::Request create_request() { return {create, L"C:\\owned\\in", L"C:\\owned\\bundle", {}}; }
ni::Request verify_request() { return {verify, L"C:\\owned\\bundle", {}, expected_text}; }
ni::Request restore_request() { return {restore, L"C:\\owned\\bundle", L"C:\\owned\\out", expected_text}; }
ni::Completion complete(const ni::Dispatch& d, std::size_t logical = 4U) {
    return {d.ticket, d.action, ni::Outcome::complete_known,
            ni::publishes(d.action) ? ni::Target::complete_new : ni::Target::untouched,
            true, true, true, logical, expected};
}
void copied_path_and_busy_gate() {
    ni::Controller c;
    std::wstring path = L"C:\\owned\\in";
    auto req = create_request();
    req.input = path;
    const auto d = c.begin(req);
    check(d.has_value());
    path[0] = L'Z';
    check(d->input.view() == L"C:\\owned\\in" && d->input.text[d->input.size] == L'\0');
    check(!c.view().controls_enabled && !c.view().worker_known_joined && !c.begin(req));
    check(c.finish(complete(*d)) == ni::Join::accepted && c.view().controls_enabled);
    check(c.view().target == ni::Target::complete_new && c.view().logical == 4U && c.view().expected == expected);
}
void request_refusals() {
    ni::Controller c;
    auto req = create_request();
    req.target = req.input;
    check(!c.begin(req));
    req = create_request();
    std::wstring oversized(ni::path_cap + 1U, L'a');
    req.input = oversized;
    check(!c.begin(req));
    const std::array<wchar_t, 4U> nul{{L'a', L'\0', L'b', L'c'}};
    req.input = {nul.data(), nul.size()};
    check(!c.begin(req));
    req = create_request();
    req.expected_text = expected_text;
    check(!c.begin(req));
    req = verify_request();
    req.target = L"C:\\owned\\out";
    check(!c.begin(req));
    req = verify_request();
    req.expected_text = "00";
    check(!c.begin(req));
    req = verify_request();
    req.action = static_cast<ni::Action>(255U);
    check(!c.begin(req));
    check(c.view().state == ni::State::ready && c.view().controls_enabled);
}
void independent_digest() {
    ni::Controller c;
    auto d = c.begin(create_request());
    check(d.has_value() && c.finish(complete(*d)) == ni::Join::accepted);
    auto req = verify_request();
    req.expected_text = {};
    check(!c.begin(req));  // a previous create result never becomes input authority
    d = c.begin(verify_request());
    check(d.has_value() && d->expected == expected && d->target.size == 0U);
    check(c.finish(complete(*d, 0U)) == ni::Join::accepted && c.view().logical == 0U &&
          c.view().target == ni::Target::untouched);
    d = c.begin(restore_request());
    check(d.has_value() && c.finish(complete(*d, cg::max_logical)) == ni::Join::accepted);
    check(c.view().target == ni::Target::complete_new);
}
void stale_completion() {
    ni::Controller c;
    auto d = c.begin(create_request());
    check(d.has_value());
    const auto old = complete(*d);
    check(c.finish(old) == ni::Join::accepted);
    d = c.begin(restore_request());
    check(d.has_value() && d->ticket == old.ticket + 1U);
    check(c.finish(old) == ni::Join::ignored && c.view().state == ni::State::running &&
          !c.view().worker_known_joined);
    check(c.finish(complete(*d)) == ni::Join::accepted);
}
void known_refused_and_partial() {
    ni::Controller c;
    auto d = c.begin(create_request());
    check(d.has_value());
    ni::Completion r{d->ticket, d->action, ni::Outcome::refuse_untouched, ni::Target::untouched,
                     true, true, true, 0U, {}};
    check(c.finish(r) == ni::Join::accepted && c.view().state == ni::State::refused_untouched);
    d = c.begin(restore_request());
    check(d.has_value());
    r = {d->ticket, d->action, ni::Outcome::closed_failure_partial_possible, ni::Target::partial_possible,
         true, true, true, 0U, {}};
    check(c.finish(r) == ni::Join::accepted && c.view().state == ni::State::partial_possible &&
          c.view().controls_enabled && c.view().target == ni::Target::partial_possible);
    check(ni::status_text(c.view()).find("partial target") != std::string_view::npos);
}
void contradictory_known_receipts() {
    for (unsigned i = 0; i != 6U; ++i) {
        ni::Controller c;
        const auto d = c.begin(verify_request());
        check(d.has_value());
        auto r = complete(*d);
        switch (i) {
            case 0U: r.expected = {}; break;
            case 1U: r.logical = cg::max_logical + 1U; break;
            case 2U: r.target = ni::Target::complete_new; break;
            case 3U: r.outcome = ni::Outcome::closed_failure_partial_possible; r.target = ni::Target::partial_possible;
                     r.logical = 0U; r.expected = {}; break;
            case 4U: r.action = restore; break;
            case 5U: r.outcome = static_cast<ni::Outcome>(255U); break;
            default: check(false);
        }
        check(c.finish(r) == ni::Join::sticky_unknown && c.view().state == ni::State::owner_unknown &&
              !c.view().controls_enabled && !c.begin(verify_request()));
        check(c.request_close() == (i == 4U ? ni::Close::wait_for_owned_worker : ni::Close::warn_unknown_then_close));
        check(c.view().worker_known_joined == (i != 4U));
    }
}
void worker_unknown_fences() {
    ni::Controller c;
    const auto d = c.begin(create_request());
    check(d.has_value());
    auto r = complete(*d);
    r.worker_known_joined = false;
    check(c.finish(r) == ni::Join::sticky_unknown && !c.view().worker_known_joined);
    check(c.finish(complete(*d)) == ni::Join::ignored && !c.begin(create_request()));
    check(c.request_close() == ni::Close::wait_for_owned_worker);
}
void owner_unknown_fences() {
    for (unsigned i = 0; i != 3U; ++i) {
        ni::Controller c;
        const auto d = c.begin(restore_request());
        check(d.has_value());
        auto r = complete(*d);
        if (i == 0U) r.owner_known_closed = false;
        if (i == 1U) r.no_overwrite = false;
        if (i == 2U) r.outcome = ni::Outcome::unknown;
        check(c.finish(r) == ni::Join::sticky_unknown && c.view().target == ni::Target::unknown &&
              c.view().logical == 0U && c.view().expected == cg::Digest{} && !c.begin(create_request()));
        check(c.request_close() == ni::Close::warn_unknown_then_close);
    }
}
void independent_unknown_worker_retirement() {
    using Retirement = ni::WorkerRetirementResult;
    ni::Controller idle;
    check(idle.retire_unknown_worker({1U, create, true}) == Retirement::ignored);
    check(idle.view().state == ni::State::ready && idle.view().controls_enabled);
    for (unsigned i = 0; i != 2U; ++i) {
        ni::Controller c;
        const auto d = c.begin(create_request());
        check(d.has_value());
        const ni::WorkerRetirement known{d->ticket, d->action, true};
        check(c.retire_unknown_worker(known) == Retirement::ignored &&
              c.view().state == ni::State::running && !c.view().worker_known_joined);
        auto r = complete(*d);
        if (i == 0U) r.worker_known_joined = false;
        if (i == 1U) r.action = restore;
        check(c.finish(r) == ni::Join::sticky_unknown && !c.view().worker_known_joined);
        check(c.retire_unknown_worker({d->ticket + 1U, d->action, true}) == Retirement::ignored);
        check(c.retire_unknown_worker({d->ticket, restore, true}) == Retirement::ignored);
        check(c.retire_unknown_worker({d->ticket, d->action, false}) == Retirement::ignored);
        check(c.finish(complete(*d)) == ni::Join::ignored && !c.view().worker_known_joined);
        if (i == 0U) check(c.request_close() == ni::Close::wait_for_owned_worker);
        check(c.retire_unknown_worker(known) == Retirement::warning_close_only && c.view().worker_known_joined);
        check(c.view().state == ni::State::owner_unknown && c.view().ticket == d->ticket &&
              c.view().action == d->action && c.view().target == ni::Target::unknown &&
              c.view().logical == 0U && c.view().expected == cg::Digest{} && !c.view().controls_enabled);
        check(c.retire_unknown_worker(known) == Retirement::ignored);
        check(c.finish(complete(*d)) == ni::Join::ignored && !c.begin(create_request()));
        check(c.request_close() == ni::Close::warn_unknown_then_close);
        check(!c.begin(verify_request()));
    }
    ni::Controller already_joined;
    const auto d = already_joined.begin(restore_request());
    check(d.has_value());
    auto r = complete(*d);
    r.owner_known_closed = false;
    check(already_joined.finish(r) == ni::Join::sticky_unknown && already_joined.view().worker_known_joined);
    check(already_joined.retire_unknown_worker({d->ticket, d->action, true}) == Retirement::ignored);
    check(already_joined.request_close() == ni::Close::warn_unknown_then_close);
}
void close_while_running() {
    ni::Controller c;
    const auto d = c.begin(create_request());
    check(d.has_value() && c.request_close() == ni::Close::wait_for_owned_worker);
    check(c.view().close_requested && !c.view().controls_enabled && !c.begin(create_request()));
    check(c.finish(complete(*d)) == ni::Join::accepted && !c.view().controls_enabled);
    check(c.request_close() == ni::Close::now && !c.begin(create_request()));
}
void close_before_dispatch() {
    ni::Controller c;
    check(c.request_close() == ni::Close::now && !c.begin(create_request()));
}
}  // namespace
int main() {
    copied_path_and_busy_gate();
    request_refusals();
    independent_digest();
    stale_completion();
    known_refused_and_partial();
    contradictory_known_receipts();
    worker_unknown_fences();
    owner_unknown_fences();
    independent_unknown_worker_retirement();
    close_while_running();
    close_before_dispatch();
    std::puts("FLITZ_CLEAN_NATIVE_UI_CONTROLLER PASS groups=11 portable=YES native=NO mount=NO store=NO");
    return 0;
}
