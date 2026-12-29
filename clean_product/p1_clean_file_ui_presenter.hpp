#pragma once
// Original clean-file UI presentation controller. No OS, filesystem, native
// token, process, provider, GUI toolkit, Store or driver authority. Its result
// is a view of one separately owned operation, never an I/O authorization.
#include "clean_file_core.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace flitzfs::clean_product::ui {
namespace cg = flitzfs::clean_generation;

// These small fixture selectors are not paths or file handles. A future native
// adapter must bind an exact selected path/owner separately before dispatch.
using FixtureSlot = std::uint8_t;
inline constexpr FixtureSlot slot_count = 8U;
enum class Action : std::uint8_t { create, verify, restore };
enum class State : std::uint8_t {
    ready, running, created, verified, restored, refused, owner_unknown
};
enum class Refusal : std::uint8_t {
    none, bad_request, input_missing, target_present, invalid_bundle
};
enum class Settlement : std::uint8_t { complete_known, refuse_known, unknown };
enum class Join : std::uint8_t { accepted, ignored, sticky_unknown };

struct Request {
    Action action{};
    FixtureSlot input{};
    FixtureSlot target{};
    std::string_view expected_text{};
};
struct Dispatch {
    std::uint64_t ticket{};
    Action action{};
    FixtureSlot input{};
    FixtureSlot target{};
    cg::Digest expected{};
};
struct Completion {
    std::uint64_t ticket{};
    Action action{};
    Settlement settlement{};
    Refusal refusal{};
    std::size_t logical{};
    cg::Digest expected{};
    bool known_retirement{};
    bool no_overwrite{};
    bool target_published{};  // In the portable fixture only.
};
struct View {
    State state{State::ready};
    Action action{Action::create};
    Refusal refusal{Refusal::none};
    std::uint64_t ticket{};
    std::size_t logical{};
    cg::Digest expected{};
    bool controls_enabled{true};
    bool portable_fixture_only{true};
    bool physical_durability_unassessed{true};
    bool native_run{false};
    bool mounted_volume{false};
    bool store{false};
};
[[nodiscard]] constexpr bool valid_slot(FixtureSlot id) noexcept {
    return id > 0U && id <= slot_count;
}
[[nodiscard]] constexpr bool valid_action(Action action) noexcept {
    return action == Action::create || action == Action::verify || action == Action::restore;
}
[[nodiscard]] constexpr bool known_refusal(Refusal reason) noexcept {
    return reason == Refusal::bad_request || reason == Refusal::input_missing ||
           reason == Refusal::target_present || reason == Refusal::invalid_bundle;
}
[[nodiscard]] inline std::optional<cg::Digest> parse_expected(std::string_view text) noexcept {
    if (text.size() != 64U) {
        return std::nullopt;
    }
    const auto nibble = [](char c) noexcept -> int {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'a' && c <= 'f') {
            return c - 'a' + 10;
        }
        return -1;
    };
    cg::Digest digest{};
    for (std::size_t i = 0; i != digest.size(); ++i) {
        const auto high = nibble(text[i * 2U]);
        const auto low = nibble(text[i * 2U + 1U]);
        if (high < 0 || low < 0) {
            return std::nullopt;
        }
        digest[i] = static_cast<cg::Byte>(high * 16 + low);
    }
    if (digest == cg::Digest{}) {
        return std::nullopt;
    }
    return digest;
}
[[nodiscard]] constexpr bool exact_dispatch(const Dispatch& d) noexcept {
    if (!d.ticket || !valid_action(d.action) || !valid_slot(d.input)) {
        return false;
    }
    if (d.action == Action::verify) {
        return d.target == 0U && d.expected != cg::Digest{};
    }
    return valid_slot(d.target) && d.input != d.target &&
           (d.action == Action::create ? d.expected == cg::Digest{} : d.expected != cg::Digest{});
}
[[nodiscard]] constexpr std::string_view status_text(const View& view) noexcept {
    switch (view.state) {
        case State::ready: return "Choose Create bundle, Verify bundle or Restore new file.";
        case State::running:
            switch (view.action) {
                case Action::create: return "Creating bundle...";
                case Action::verify: return "Verifying against expected commit digest...";
                case Action::restore: return "Restoring to a new file...";
            }
            return "Operation unavailable.";
        case State::created: return "Fixture bundle created. Save the expected commit digest separately.";
        case State::verified: return "Fixture bundle verified against the supplied digest.";
        case State::restored: return "Fixture bytes restored to a new file. Existing file not replaced.";
        case State::refused:
            switch (view.refusal) {
                case Refusal::bad_request: return "Request refused: invalid selection or digest.";
                case Refusal::input_missing: return "Request refused: selected input unavailable.";
                case Refusal::target_present: return "Request refused: target already exists.";
                case Refusal::invalid_bundle: return "Request refused: bundle did not match the expected digest.";
                case Refusal::none: break;
            }
            return "Request refused.";
        case State::owner_unknown: return "Operation held: retirement is unknown. Further work disabled.";
    }
    return "Operation unavailable.";
}
class Presenter {
public:
    Presenter() = default;
    Presenter(const Presenter&) = delete;
    Presenter& operator=(const Presenter&) = delete;
    [[nodiscard]] const View& view() const noexcept { return view_; }

    [[nodiscard]] std::optional<Dispatch> begin(const Request& request) noexcept {
        if (active_ || view_.state == State::owner_unknown ||
            last_ticket_ == std::numeric_limits<std::uint64_t>::max()) {
            return std::nullopt;
        }
        // The text is borrowed only here. A dispatch contains an owned digest,
        // never a path string, and never implicitly adopts a preceding result.
        cg::Digest expected{};
        if (request.action == Action::create) {
            if (!request.expected_text.empty()) {
                return std::nullopt;
            }
        } else {
            const auto parsed = parse_expected(request.expected_text);
            if (!parsed) {
                return std::nullopt;
            }
            expected = *parsed;
        }
        const Dispatch d{last_ticket_ + 1U, request.action, request.input,
                         request.target, expected};
        if (!exact_dispatch(d)) {
            return std::nullopt;
        }
        active_ = d;
        last_ticket_ = d.ticket;
        view_ = View{};
        view_.state = State::running;
        view_.action = d.action;
        view_.ticket = d.ticket;
        view_.controls_enabled = false;
        return d;
    }

    // Only the separately owned direct backend may supply this typed result.
    // Unknown or contradictory matching results fence successors; a stale
    // other-ticket result cannot retire the current operation.
    [[nodiscard]] Join finish(const Completion& receipt) noexcept {
        if (!active_ || view_.state == State::owner_unknown ||
            receipt.ticket != active_->ticket) {
            return Join::ignored;
        }
        const auto& d = *active_;
        if (receipt.action != d.action || !receipt.known_retirement ||
            !receipt.no_overwrite) {
            return fence();
        }
        if (receipt.settlement == Settlement::complete_known) {
            const bool publishes = d.action != Action::verify;
            if (receipt.refusal != Refusal::none || receipt.logical > cg::max_logical ||
                receipt.expected == cg::Digest{} || receipt.target_published != publishes ||
                (d.action != Action::create && receipt.expected != d.expected)) {
                return fence();
            }
            view_.state = d.action == Action::create ? State::created :
                          d.action == Action::verify ? State::verified : State::restored;
            view_.logical = receipt.logical;
            view_.expected = receipt.expected;
        } else if (receipt.settlement == Settlement::refuse_known) {
            if (!known_refusal(receipt.refusal) || receipt.logical != 0U ||
                receipt.expected != cg::Digest{} || receipt.target_published) {
                return fence();
            }
            view_.state = State::refused;
            view_.refusal = receipt.refusal;
        } else {
            return fence();
        }
        active_.reset();
        view_.controls_enabled = true;
        return Join::accepted;
    }

private:
    [[nodiscard]] Join fence() noexcept {
        // The active record remains retained. This pure view neither clears
        // backend owners nor promises no partial target after unknown.
        view_.state = State::owner_unknown;
        view_.controls_enabled = false;
        view_.logical = 0U;
        view_.expected = {};
        view_.refusal = Refusal::none;
        return Join::sticky_unknown;
    }
    std::optional<Dispatch> active_{};
    std::uint64_t last_ticket_{};
    View view_{};
};
}  // namespace flitzfs::clean_product::ui
