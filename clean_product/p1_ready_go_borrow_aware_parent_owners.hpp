#pragma once
// Original prospective separate parent graph. Capture originals are borrowed
// identities only, never parent owner slots. Historical Owners20 unchanged.
#include "p1_ready_go_capture_owner_join.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <initializer_list>

namespace flitzfs::p1_borrow_parent {
namespace loan = p1_capture_join;
enum class Role : std::size_t {
    parent_thread_check, parent_token, ready_parent, go_parent, stdin_read, stdin_write,
    ready_child, go_child, stdin_child, stdout_child, stderr_child,
    process, primary_thread, child_token, child_thread_check, parent_thread_repeat, count
};
inline constexpr auto count = static_cast<std::size_t>(Role::count);
inline constexpr std::array<Role, 5> inherited{{Role::ready_child, Role::go_child, Role::stdin_child,
                                                Role::stdout_child, Role::stderr_child}};
static_assert(count == 16U && static_cast<std::size_t>(Role::process) == 11U);
enum class State : unsigned char { empty, reserved, live, no_owner, close_attempted, closed, unknown };
enum class Inherit : unsigned char { unseen, plain, inheritable };
struct Slot {
    std::uint64_t raw{};
    State state{State::empty};
    Inherit inherit{Inherit::unseen};
};
[[nodiscard]] constexpr std::size_t ix(Role role) noexcept { return static_cast<std::size_t>(role); }
[[nodiscard]] constexpr bool paired(Role a, Role b) noexcept {
    return (a == Role::stdin_read && b == Role::stdin_write) ||
           (a == Role::process && b == Role::primary_thread);
}
[[nodiscard]] constexpr bool pair_member(Role role) noexcept {
    return role == Role::stdin_read || role == Role::stdin_write ||
           role == Role::process || role == Role::primary_thread;
}
class Owners {
  public:
    [[nodiscard]] constexpr Slot observe(Role r) const noexcept {
        return ix(r) < count ? slots_[ix(r)] : Slot{};
    }
    [[nodiscard]] constexpr bool unknown() const noexcept { return unknown_; }
    [[nodiscard]] constexpr bool capture_view_matches(const loan::Preallocated& actual) const noexcept {
        return !unknown_ && view_ && *view_ == actual;
    }
    [[nodiscard]] constexpr std::size_t used() const noexcept { return used_; }
    [[nodiscard]] constexpr bool bind_capture_view(const loan::Preallocated& view) noexcept {
        if (unknown_ || held_attempt() || view_ || used_ != ix(Role::ready_child) || !loan::shape(view))
            return false;
        // Exact pre-output seam. No existing parent owner can be a capture
        // original raw handle or any of its stable metadata storage IDs.
        if (observe(Role::parent_thread_check).state != State::no_owner)
            return false;
        for (const auto r : {Role::parent_token, Role::ready_parent, Role::go_parent,
                             Role::stdin_read, Role::stdin_write}) {
            const auto v = observe(r);
            if (v.state != State::live || v.inherit != Inherit::plain)
                return false;
            if (capture_alias(view, v.raw)) {
                fence();
                return false;
            }
        }
        view_ = view; // metadata only, never a parent owner
        return true;
    }
    [[nodiscard]] constexpr bool reserve(Role r) noexcept {
        if (unknown_ || held_attempt() || ix(r) != used_ || used_ >= count || pair_member(r) ||
            (used_ >= ix(Role::ready_child) && !view_) ||
            (used_ >= ix(Role::child_token) && (observe(Role::process).state != State::live ||
                                               observe(Role::primary_thread).state != State::live)))
            return false;
        slots_[used_++].state = State::reserved;
        return true;
    }
    [[nodiscard]] constexpr bool reserve_pair(Role first, Role second) noexcept {
        if (first != Role::stdin_read || second != Role::stdin_write)
            return false;
        return reserve_exact_pair(first,second);
    }
    [[nodiscard]] constexpr bool reserve_process(const loan::Controller& separate,
                                                  const loan::Preallocated& actual) noexcept {
        if (!inherit_list(separate,actual))
            return false;
        return reserve_exact_pair(Role::process,Role::primary_thread);
    }
    [[nodiscard]] constexpr bool bind(Role r, std::uint64_t raw, bool success) noexcept {
        const auto i=ix(r);
        if (unknown_ || i>=used_ || pair_member(r) || slots_[i].state != State::reserved)
            return false;
        auto& s=slots_[i];s.raw=raw;s.state=State::unknown;
        if (!success && raw==0U) {s.state=State::no_owner;return false;}
        if (!success || !loan::raw_handle(raw) || occupied(raw,i,count)) {fence();return false;}
        s.state=State::live;
        return true;
    }
    [[nodiscard]] constexpr bool bind_pair(Role first,Role second,std::uint64_t a,
                                            std::uint64_t b,bool success) noexcept {
        const auto i=ix(first),j=ix(second);
        if (unknown_ || !paired(first,second) || i>=used_ || j>=used_ ||
            slots_[i].state!=State::reserved || slots_[j].state!=State::reserved)
            return false;
        slots_[i].raw=a;slots_[j].raw=b;slots_[i].state=slots_[j].state=State::unknown;
        if (!success && a==0U && b==0U) {slots_[i].state=slots_[j].state=State::no_owner;return false;}
        if (!success || !loan::raw_handle(a) || !loan::raw_handle(b) || a==b ||
            occupied(a,i,j) || occupied(b,i,j)) {fence();return false;}
        slots_[i].state=slots_[j].state=State::live;
        return true;
    }
    [[nodiscard]] constexpr bool flags(Role r,bool known,bool inheritable) noexcept {
        const auto i=ix(r);
        if (unknown_ || held_attempt() || i>=used_ || slots_[i].state!=State::live ||
            slots_[i].inherit!=Inherit::unseen)
            return false;
        if (!known) {fence();return false;}
        slots_[i].inherit=inheritable?Inherit::inheritable:Inherit::plain;
        return true; // exact expected role checked separately in list
    }
    [[nodiscard]] constexpr bool begin_close(Role r) noexcept {
        const auto i=ix(r);
        if (unknown_ || held_attempt() || i>=used_ || slots_[i].state!=State::live)
            return false;
        slots_[i].state=State::close_attempted;
        return true;
    }
    [[nodiscard]] constexpr bool finish_close(Role r,bool known) noexcept {
        const auto i=ix(r);
        if (unknown_ || i>=used_ || slots_[i].state!=State::close_attempted)
            return false;
        slots_[i].state=known?State::closed:State::unknown;
        if (!known) fence();
        return known;
    }
    [[nodiscard]] constexpr std::optional<Role> reverse_live() const noexcept {
        if (unknown_ || held_attempt()) return std::nullopt;
        for (auto i=used_;i>0U;--i)
            if (slots_[i-1U].state==State::live) return static_cast<Role>(i-1U);
        return std::nullopt;
    }
    [[nodiscard]] constexpr bool retired() const noexcept {
        if (unknown_ || held_attempt()) return false;
        for (std::size_t i=0U;i<used_;++i)
            if (slots_[i].state!=State::closed && slots_[i].state!=State::no_owner) return false;
        return true;
    }
    [[nodiscard]] constexpr std::optional<std::array<std::uint64_t,5>>
    inherit_list(const loan::Controller& separate,const loan::Preallocated& actual) const noexcept {
        if (unknown_ || held_attempt() || !view_ || *view_!=actual ||
            used_!=ix(Role::process) || !separate.pre_spawn(actual) ||
            observe(Role::parent_thread_check).state!=State::no_owner)
            return std::nullopt;
        for (const auto r : {Role::parent_token,Role::ready_parent,Role::go_parent}) {
            const auto s=observe(r);
            if (s.state!=State::live || s.inherit!=Inherit::plain) return std::nullopt;
        }
        for (const auto r : {Role::stdin_read,Role::stdin_write})
            if (observe(r).state!=State::closed) return std::nullopt;
        std::array<std::uint64_t,5> result{};
        for (std::size_t i=0U;i<inherited.size();++i) {
            const auto s=observe(inherited[i]);
            if (s.state!=State::live || s.inherit!=Inherit::inheritable ||
                !loan::raw_handle(s.raw) || capture_alias(actual,s.raw)) return std::nullopt;
            result[i]=s.raw;
            for (std::size_t j=0U;j<i;++j) if (result[j]==result[i]) return std::nullopt;
        }
        if (separate.duplicate(loan::Lane::out).raw!=result[3] ||
            separate.duplicate(loan::Lane::err).raw!=result[4])
            return std::nullopt;
        return result; // pure exact list, not CreateProcess/GO authority
    }
  private:
    [[nodiscard]] constexpr bool reserve_exact_pair(Role first,Role second) noexcept {
        if (unknown_ || held_attempt() || !paired(first,second) || used_ > count-2U ||
            ix(first) != used_ || ix(second) != used_+1U)
            return false;
        slots_[used_++].state=State::reserved;
        slots_[used_++].state=State::reserved;
        return true;
    }
    constexpr void fence() noexcept {unknown_=true;}
    [[nodiscard]] constexpr bool held_attempt() const noexcept {
        for (std::size_t i=0U;i<used_;++i)
            if (slots_[i].state==State::reserved || slots_[i].state==State::close_attempted ||
                slots_[i].state==State::unknown) return true;
        return false;
    }
    [[nodiscard]] static constexpr bool capture_alias(const loan::Preallocated& p,
                                                       std::uint64_t raw) noexcept {
        if (raw==p.process_record || raw==p.thread_record || raw==p.deadline_record || raw==p.join_record)
            return true;
        for (const auto& l:p.output)
            if (raw==l.capture.pipe || raw==l.capture.event || raw==l.capture.overlapped ||
                raw==l.capture.buffer || raw==l.writer || raw==l.writer_record) return true;
        return false;
    }
    [[nodiscard]] constexpr bool occupied(std::uint64_t raw,std::size_t a,std::size_t b) const noexcept {
        if (view_ && capture_alias(*view_,raw)) return true;
        for (std::size_t i=0U;i<used_;++i)
            if (i!=a && i!=b && slots_[i].state==State::live && slots_[i].raw==raw) return true;
        return false;
    }
    std::array<Slot,count> slots_{};
    std::optional<loan::Preallocated> view_{};
    std::size_t used_{};
    bool unknown_{};
};
} // namespace flitzfs::p1_borrow_parent
