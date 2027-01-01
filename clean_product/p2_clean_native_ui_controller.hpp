#pragma once
// Original clean native-file UI controller boundary. Portable state only;
// no path authority, Win32 I/O, worker launch, mount, driver or Store claim.
#include "p1_clean_file_ui_presenter.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace flitzfs::clean_product::native_ui {
namespace cg = flitzfs::clean_generation;
using Action = ui::Action;
inline constexpr std::size_t path_cap = 240U;

enum class Outcome : std::uint8_t { complete_known, refuse_untouched, closed_failure_partial_possible, unknown };
enum class Target : std::uint8_t { untouched, complete_new, partial_possible, unknown };
enum class State : std::uint8_t { ready, running, complete, refused_untouched, partial_possible, owner_unknown };
enum class Join : std::uint8_t { accepted, ignored, sticky_unknown };
enum class Close : std::uint8_t { now, wait_for_owned_worker, warn_unknown_then_close };
enum class WorkerRetirementResult : std::uint8_t { ignored, warning_close_only };

// Own the bounded text before any worker dispatch. This intentionally does
// not authorize a path, assert NTFS identity or resolve case/reparse/aliasing.
struct OwnedPath {
    std::array<wchar_t, path_cap + 1U> text{};
    std::size_t size{};
    [[nodiscard]] std::wstring_view view() const noexcept { return {text.data(), size}; }
};
[[nodiscard]] inline std::optional<OwnedPath> copy_path(std::wstring_view path) noexcept {
    if (path.empty() || path.size() > path_cap) {
        return std::nullopt;
    }
    OwnedPath result{};
    for (std::size_t i = 0; i != path.size(); ++i) {
        if (path[i] < L' ' || path[i] == L'\x7f') {
            return std::nullopt;
        }
        result.text[i] = path[i];
    }
    result.size = path.size();
    return result;
}
struct Request {
    Action action{};
    std::wstring_view input{};
    std::wstring_view target{};
    std::string_view expected_text{};
};
struct Dispatch {
    std::uint64_t ticket{};
    Action action{};
    OwnedPath input{};
    OwnedPath target{};
    cg::Digest expected{};
};
struct Completion {
    std::uint64_t ticket{};
    Action action{};
    Outcome outcome{};
    Target target{};
    bool owner_known_closed{};
    // Supplied only by the independent outer worker owner after actual join;
    // a worker message or in-band result alone cannot establish this fact.
    bool worker_known_joined{};
    bool no_overwrite{};
    std::size_t logical{};
    cg::Digest expected{};
};
// This is not an operation receipt. Only the independent outer worker
// owner after an actual exact join can supply this retirement fact.
struct WorkerRetirement {
    std::uint64_t ticket{};
    Action action{};
    bool worker_known_joined{};
};
struct View {
    State state{State::ready};
    std::uint64_t ticket{};
    Action action{Action::create};
    bool controls_enabled{true};
    bool close_requested{};
    bool worker_known_joined{true};
    Target target{Target::untouched};
    std::size_t logical{};
    cg::Digest expected{};
};
[[nodiscard]] constexpr bool publishes(Action action) noexcept {
    return action == Action::create || action == Action::restore;
}
[[nodiscard]] constexpr std::string_view status_text(const View& view) noexcept {
    switch (view.state) {
        case State::ready: return "Choose Create bundle, Verify bundle or Restore new file.";
        case State::running: return "Operation in progress. Waiting for the owned worker to finish.";
        case State::complete:
            switch (view.action) {
                case Action::create: return "Bundle created. Save the expected commit digest separately.";
                case Action::verify: return "Bundle verified against the supplied digest.";
                case Action::restore: return "New file restored. Existing files were not replaced.";
            }
            return "Operation unavailable.";
        case State::refused_untouched: return "Operation refused before touching the target.";
        case State::partial_possible: return "Operation stopped. A partial target may remain; nothing was deleted automatically.";
        case State::owner_unknown: return "Operation ownership is uncertain. Further work is disabled; no output success is claimed.";
    }
    return "Operation unavailable.";
}
class Controller {
  public:
    Controller() = default;
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;
    [[nodiscard]] const View& view() const noexcept { return view_; }
    [[nodiscard]] std::optional<Dispatch> begin(const Request& request) noexcept {
        if (active_ || view_.state == State::owner_unknown || view_.close_requested ||
            !ui::valid_action(request.action) || last_ticket_ == std::numeric_limits<std::uint64_t>::max()) {
            return std::nullopt;
        }
        const auto input = copy_path(request.input);
        if (!input) {
            return std::nullopt;
        }
        OwnedPath target{};
        if (publishes(request.action)) {
            const auto checked = copy_path(request.target);
            if (!checked || checked->view() == input->view()) {
                return std::nullopt;
            }
            target = *checked;
        } else if (!request.target.empty()) {
            return std::nullopt;
        }
        cg::Digest expected{};
        if (request.action == Action::create) {
            if (!request.expected_text.empty()) {
                return std::nullopt;
            }
        } else {
            const auto parsed = ui::parse_expected(request.expected_text);
            if (!parsed) {
                return std::nullopt;
            }
            expected = *parsed;
        }
        const Dispatch dispatch{last_ticket_ + 1U, request.action, *input, target, expected};
        active_ = dispatch;
        last_ticket_ = dispatch.ticket;
        view_ = View{};
        view_.state = State::running;
        view_.ticket = dispatch.ticket;
        view_.action = dispatch.action;
        view_.controls_enabled = false;
        view_.worker_known_joined = false;
        view_.target = Target::unknown;
        return dispatch;
    }

    // No implicit per-test/native evidence or raw OS result is inferred here.
    // Only the independently owned adapter may supply a matching typed receipt.
    [[nodiscard]] Join finish(const Completion& receipt) noexcept {
        if (!active_ || view_.state == State::owner_unknown || receipt.ticket != active_->ticket) {
            return Join::ignored;
        }
        // A contradictory action cannot identify the active worker, even
        // when an in-band flag claims it was joined. Keep that worker pending.
        if (receipt.action != active_->action) {
            return fence();
        }
        view_.worker_known_joined = receipt.worker_known_joined;
        if (!receipt.worker_known_joined || !receipt.owner_known_closed || !receipt.no_overwrite) {
            return fence();
        }
        const cg::Digest zero{};
        switch (receipt.outcome) {
            case Outcome::complete_known:
                if (receipt.logical > cg::max_logical || receipt.expected == zero ||
                    (receipt.action != Action::create && receipt.expected != active_->expected) ||
                    receipt.target != (publishes(receipt.action) ? Target::complete_new : Target::untouched)) {
                    return fence();
                }
                view_.state = State::complete;
                view_.logical = receipt.logical;
                view_.expected = receipt.expected;
                break;
            case Outcome::refuse_untouched:
                if (receipt.target != Target::untouched || receipt.logical != 0U || receipt.expected != zero) {
                    return fence();
                }
                view_.state = State::refused_untouched;
                break;
            case Outcome::closed_failure_partial_possible:
                if (!publishes(receipt.action) || receipt.target != Target::partial_possible ||
                    receipt.logical != 0U || receipt.expected != zero) {
                    return fence();
                }
                view_.state = State::partial_possible;
                break;
            case Outcome::unknown: return fence();
            default: return fence();
        }
        view_.target = receipt.target;
        active_.reset();
        view_.controls_enabled = !view_.close_requested;
        return Join::accepted;
    }

    // A previously fenced operation can never accept a result or successor.
    // The independently proven join only permits warning/close. Retain the
    // active operation identity and unknown owner; do not adopt any output.
    [[nodiscard]] WorkerRetirementResult retire_unknown_worker(const WorkerRetirement& retirement) noexcept {
        if (!active_ || view_.state != State::owner_unknown || view_.worker_known_joined ||
            retirement.ticket != active_->ticket || retirement.action != active_->action ||
            !retirement.worker_known_joined) {
            return WorkerRetirementResult::ignored;
        }
        view_.worker_known_joined = true;
        return WorkerRetirementResult::warning_close_only;
    }

    // A close request never kills or detaches a worker. An unjoined worker
    // keeps the window/controller alive. Known join plus uncertain operation
    // ownership permits only an explicit warning/close, never a successor.
    [[nodiscard]] Close request_close() noexcept {
        view_.close_requested = true;
        view_.controls_enabled = false;
        if (!view_.worker_known_joined) {
            return Close::wait_for_owned_worker;
        }
        return view_.state == State::owner_unknown ? Close::warn_unknown_then_close : Close::now;
    }
  private:
    [[nodiscard]] Join fence() noexcept {
        view_.state = State::owner_unknown;
        view_.controls_enabled = false;
        view_.target = Target::unknown;
        view_.logical = 0U;
        view_.expected = {};
        return Join::sticky_unknown;
    }
    View view_{};
    std::optional<Dispatch> active_{};
    std::uint64_t last_ticket_{};
};
}  // namespace flitzfs::clean_product::native_ui
