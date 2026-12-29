#pragma once
// Original private P1 STARTUPINFOEX handle-list and exact command contract.
// Portable invented handle values only; no operating-system operation or GO authority.
#include "p1_ready_go_fixture_paths.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace flitzfs::p1_parent_launch {
namespace fx = flitzfs::p1_native_fixture;
enum class Role : std::size_t {
    parent_thread_check, parent_token, ready_parent, go_parent,
    stdin_read, stdin_write, stdout_read, stdout_write, stderr_read, stderr_write,
    ready_child, go_child, stdin_child, stdout_child, stderr_child,
    process, primary_thread, child_token, child_thread_check, parent_thread_repeat, count
};
inline constexpr std::size_t count = static_cast<std::size_t>(Role::count);
inline constexpr std::array<Role, 5> inherited_roles{{
    Role::ready_child, Role::go_child, Role::stdin_child, Role::stdout_child, Role::stderr_child
}};
static_assert(count == 20U && static_cast<std::size_t>(Role::process) == 15U);
enum class State : unsigned char { empty, reserved, live, no_owner, attempted, known, unknown };
enum class Inheritance : unsigned char { unobserved, plain, inheritable };
struct Slot {
    std::uintptr_t raw{};
    State state{State::empty};
    Inheritance inherit{Inheritance::unobserved};
};
[[nodiscard]] constexpr std::size_t index(Role role) noexcept {
    return static_cast<std::size_t>(role);
}
[[nodiscard]] constexpr bool valid_raw(std::uintptr_t raw) noexcept {
    // Includes no pseudo/invalid high-end handle, no null.
    return raw != 0U && raw < std::numeric_limits<std::uintptr_t>::max() - 15U;
}
[[nodiscard]] constexpr bool paired(Role first, Role second) noexcept {
    return (first == Role::stdin_read && second == Role::stdin_write) ||
           (first == Role::stdout_read && second == Role::stdout_write) ||
           (first == Role::stderr_read && second == Role::stderr_write) ||
           (first == Role::process && second == Role::primary_thread);
}
[[nodiscard]] constexpr bool pair_member(Role role) noexcept {
    return role == Role::stdin_read || role == Role::stdin_write ||
           role == Role::stdout_read || role == Role::stdout_write ||
           role == Role::stderr_read || role == Role::stderr_write ||
           role == Role::process || role == Role::primary_thread;
}
class Owners {
  public:
    [[nodiscard]] constexpr bool reserve(Role role) noexcept {
        if (unknown_ || index(role) != used_ || used_ >= count || pair_member(role))
            return false;
        slots_[used_++].state = State::reserved;
        return true;
    }
    [[nodiscard]] constexpr bool reserve_pair(Role first, Role second) noexcept {
        if (unknown_ || !paired(first, second) || used_ > count - 2U || index(first) != used_ ||
            index(second) != used_ + 1U)
            return false;
        slots_[used_++].state = State::reserved;
        slots_[used_++].state = State::reserved;
        return true;
    }
    constexpr void fence() noexcept { unknown_ = true; }
    [[nodiscard]] constexpr bool unknown() const noexcept { return unknown_; }
    [[nodiscard]] constexpr std::size_t used() const noexcept { return used_; }
    [[nodiscard]] constexpr Slot observation(Role role) const noexcept {
        return index(role) < count ? slots_[index(role)] : Slot{};
    }
    [[nodiscard]] constexpr std::uintptr_t live(Role role) const noexcept {
        const auto i = index(role);
        return !unknown_ && i < used_ && slots_[i].state == State::live ? slots_[i].raw : 0U;
    }
    [[nodiscard]] constexpr bool bind(Role role, std::uintptr_t raw, bool success) noexcept {
        const auto i = index(role);
        if (unknown_ || pair_member(role) || i >= used_ || slots_[i].state != State::reserved)
            return false;
        slots_[i].raw = raw;
        slots_[i].state = State::unknown;
        if (!success) {
            if (raw != 0U) {
                fence();
                return false;
            }
            slots_[i].state = State::no_owner;
            return false;
        }
        if (!valid_raw(raw) || occupied(raw, i, count)) {
            fence();
            return false;
        }
        slots_[i].state = State::live;
        return true;
    }
    [[nodiscard]] constexpr bool bind_pair(Role first, Role second,
                                           std::uintptr_t a, std::uintptr_t b, bool success) noexcept {
        const auto i = index(first), j = index(second);
        if (unknown_ || !paired(first, second) || i >= used_ || j >= used_ ||
            slots_[i].state != State::reserved || slots_[j].state != State::reserved)
            return false;
        // Both actual raw returns are retained before any shape/refusal decision.
        slots_[i].raw = a;
        slots_[j].raw = b;
        slots_[i].state = slots_[j].state = State::unknown;
        if (!success) {
            if (a != 0U || b != 0U) {
                fence();
                return false;
            }
            slots_[i].state = slots_[j].state = State::no_owner;
            return false;
        }
        if (!valid_raw(a) || !valid_raw(b) || a == b ||
            occupied(a, i, j) || occupied(b, i, j)) {
            fence();
            return false;
        }
        slots_[i].state = slots_[j].state = State::live;
        return true;
    }
    [[nodiscard]] constexpr bool inherit_observed(Role role, bool observed, bool inheritable) noexcept {
        const auto i = index(role);
        if (unknown_ || i >= used_ || slots_[i].state != State::live ||
            slots_[i].inherit != Inheritance::unobserved)
            return false;
        if (!observed) {
            fence();
            return false;
        }
        slots_[i].inherit = inheritable ? Inheritance::inheritable : Inheritance::plain;
        return true;
    }
    [[nodiscard]] constexpr bool begin_close(Role role) noexcept {
        const auto i = index(role);
        if (!resolved() || i >= used_ || slots_[i].state != State::live)
            return false;
        slots_[i].state = State::attempted;
        return true;
    }
    [[nodiscard]] constexpr bool finish_close(Role role, bool known) noexcept {
        const auto i = index(role);
        if (unknown_ || i >= used_ || slots_[i].state != State::attempted)
            return false;
        slots_[i].state = known ? State::known : State::unknown;
        if (!known)
            fence();
        return known;
    }
    [[nodiscard]] constexpr std::optional<Role> reverse_live() const noexcept {
        if (!resolved())
            return std::nullopt;
        for (auto i = used_; i > 0U; --i)
            if (slots_[i - 1U].state == State::live)
                return static_cast<Role>(i - 1U);
        return std::nullopt;
    }
    [[nodiscard]] constexpr bool retired() const noexcept {
        if (unknown_)
            return false;
        for (std::size_t i = 0; i < used_; ++i)
            if (slots_[i].state != State::known && slots_[i].state != State::no_owner)
                return false;
        return true;
    }
    [[nodiscard]] constexpr std::optional<std::array<std::uintptr_t, 5>> inherit_list() const noexcept {
        if (unknown_ || used_ != index(Role::process) ||
            observation(Role::parent_thread_check).state != State::no_owner)
            return std::nullopt;
        for (const auto role : {Role::parent_token, Role::ready_parent, Role::go_parent,
                                Role::stdout_read, Role::stderr_read}) {
            const auto slot = observation(role);
            if (slot.state != State::live || slot.inherit != Inheritance::plain)
                return std::nullopt;
        }
        for (const auto role : {Role::stdin_read, Role::stdin_write, Role::stdout_write,
                                Role::stderr_write})
            if (observation(role).state != State::known)
                return std::nullopt;
        std::array<std::uintptr_t, inherited_roles.size()> list{};
        for (std::size_t i = 0; i < list.size(); ++i) {
            const auto slot = observation(inherited_roles[i]);
            if (slot.state != State::live || slot.inherit != Inheritance::inheritable ||
                !valid_raw(slot.raw))
                return std::nullopt;
            list[i] = slot.raw;
            for (std::size_t j = 0; j < i; ++j)
                if (list[j] == list[i])
                    return std::nullopt;
        }
        return list;
    }
  private:
    [[nodiscard]] constexpr bool resolved() const noexcept {
        if (unknown_)
            return false;
        for (std::size_t i = 0; i < used_; ++i)
            if (slots_[i].state != State::live && slots_[i].state != State::known &&
                slots_[i].state != State::no_owner)
                return false;
        return true;
    }
    [[nodiscard]] constexpr bool occupied(std::uintptr_t raw, std::size_t a,
                                          std::size_t b) const noexcept {
        for (std::size_t i = 0; i < used_; ++i)
            if (i != a && i != b && slots_[i].state == State::live && slots_[i].raw == raw)
                return true;
        return false;
    }
    std::array<Slot, count> slots_{};
    std::size_t used_{};
    bool unknown_{};
};

inline constexpr std::wstring_view image_leaf = L"flitz-p1-ready-go-test.exe";
inline constexpr std::wstring_view profile_arg = L"--flitz-private-ready-go-v1";
[[nodiscard]] constexpr bool short_dos_path(std::wstring_view path, bool image) noexcept {
    if (path.size() < 4U || path.size() > 240U || path[0] < L'A' || path[0] > L'Z' ||
        path[1] != L':' || path[2] != L'\\' || path.back() == L'\\')
        return false;
    std::wstring_view last{};
    std::size_t parts = 0U, at = 3U;
    while (at < path.size()) {
        const auto end = path.find(L'\\', at);
        const auto next = end == std::wstring_view::npos ? path.size() : end;
        last = path.substr(at, next - at);
        if (!fx::component(last) || ++parts > 12U)
            return false;
        if (next == path.size())
            break;
        at = next + 1U;
    }
    return !image || last == image_leaf;
}
[[nodiscard]] constexpr std::wstring_view parent_of(std::wstring_view path) noexcept {
    const auto at = path.rfind(L'\\');
    return at == std::wstring_view::npos ? std::wstring_view{} : path.substr(0U, at);
}
[[nodiscard]] constexpr std::wstring_view leaf_of(std::wstring_view path) noexcept {
    const auto at = path.rfind(L'\\');
    return at == std::wstring_view::npos ? std::wstring_view{} : path.substr(at + 1U);
}
[[nodiscard]] constexpr bool same_event_root(std::wstring_view event_root,
                                           std::wstring_view fixture) noexcept {
    constexpr std::wstring_view prefix = L"flitz-p1-owned-event-";
    if (!short_dos_path(event_root, false) || !fx::root_name(fixture))
        return false;
    const auto event_name = leaf_of(event_root);
    const auto fixture_name = leaf_of(fixture);
    if (!event_name.starts_with(prefix) || event_name.size() != prefix.size() + 32U ||
        !fixture_name.starts_with(fx::root_prefix) ||
        fixture_name.size() != fx::root_prefix.size() + 32U)
        return false;
    const auto suffix = event_name.substr(prefix.size());
    for (const auto c : suffix)
        if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'f')))
            return false;
    return suffix == fixture_name.substr(fx::root_prefix.size()) && parent_of(fixture) == event_root;
}
[[nodiscard]] constexpr bool event_paths(std::wstring_view image, std::wstring_view image_directory,
                                         std::wstring_view scratch_directory,
                                         std::wstring_view fixture_root) noexcept {
    const auto event_root = parent_of(image_directory);
    return short_dos_path(image, true) && short_dos_path(image_directory, false) &&
           short_dos_path(scratch_directory, false) && fx::root_name(fixture_root) &&
           leaf_of(image_directory) == L"image" && leaf_of(scratch_directory) == L"scratch" &&
           parent_of(image) == image_directory && same_event_root(event_root, fixture_root) &&
           parent_of(scratch_directory) == event_root &&
           image_directory != scratch_directory && image_directory != fixture_root &&
           scratch_directory != fixture_root;
}

struct Command {
    std::array<wchar_t, 1024U> value{};
    std::size_t units{}; // excluding one terminal null
};
[[nodiscard]] constexpr bool append(Command& c, wchar_t x) noexcept {
    if (c.units >= c.value.size() - 1U || x == L'\0')
        return false;
    c.value[c.units++] = x;
    return true;
}
[[nodiscard]] constexpr bool append_quoted(Command& c, std::wstring_view text) noexcept {
    if (text.empty() || (c.units != 0U && !append(c, L' ')) || !append(c, L'"'))
        return false;
    // The closed path grammar excludes quotes, spaces and terminal separators.
    // These are simple literal quoted argv elements, no escape or shell grammar.
    for (const auto x : text)
        if (x == L'"' || x == L'\0' || !append(c, x))
            return false;
    return append(c, L'"');
}
[[nodiscard]] constexpr bool append_decimal(Command& c, std::uintptr_t value) noexcept {
    std::array<wchar_t, 20U> digits{};
    std::size_t used = 0U;
    do {
        if (used == digits.size())
            return false;
        digits[used++] = static_cast<wchar_t>(L'0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    for (std::size_t i = 0; i < used / 2U; ++i) {
        const auto x = digits[i];
        digits[i] = digits[used - 1U - i];
        digits[used - 1U - i] = x;
    }
    return append_quoted(c, std::wstring_view(digits.data(), used));
}
[[nodiscard]] constexpr std::optional<Command> command(std::wstring_view image,
                                                        std::wstring_view root,
                                                        std::size_t ordinal,
                                                        std::uintptr_t ready,
                                                        std::uintptr_t go) noexcept {
    if (!short_dos_path(image, true) || !fx::root_name(root) ||
        ordinal >= fx::model::direct_count || !valid_raw(ready) || !valid_raw(go) || ready == go)
        return std::nullopt;
    Command out{};
    if (!append_quoted(out, image) || !append_quoted(out, profile_arg) ||
        !append_decimal(out, static_cast<std::uintptr_t>(ordinal)) ||
        !append_decimal(out, ready) || !append_decimal(out, go) || !append_quoted(out, root))
        return std::nullopt;
    return out;
}
} // namespace flitzfs::p1_parent_launch
