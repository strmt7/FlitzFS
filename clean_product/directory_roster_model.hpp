#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace flitz::clean::native_fixture {

// Inert fixed18 directory-roster parser only. The prospective Win32 adapter
// must qualify the actual SDK structure offsets before use; no I/O here.
inline constexpr std::size_t directory_buffer_bytes = 16'384;
inline constexpr std::size_t directory_name_offset = 104;
inline constexpr std::size_t directory_attributes_offset = 56;
inline constexpr std::size_t directory_name_bytes_offset = 60;
inline constexpr std::size_t max_ordinary_members = 4;
inline constexpr std::size_t max_records = 6;
inline constexpr std::size_t max_name_chars = 32;

struct DirectoryBuffer {
    alignas(8) std::array<std::uint8_t, directory_buffer_bytes> bytes{};
};

enum class MemberKind : std::uint8_t { file, directory };
enum class RosterState : std::uint8_t {
    fresh,
    collecting,
    complete,
    known_hold,
    unknown_hold,
};
enum class RosterReason : std::uint8_t {
    none,
    wrong_state,
    expected_shape,
    call_cap,
    header,
    name_extent,
    next_extent,
    name_encoding,
    unknown_name,
    duplicate,
    attributes,
    record_cap,
    missing_member,
    native_unknown,
};

struct ExpectedMember {
    std::string_view name;
    MemberKind kind;
};

struct OwnedMember {
    std::array<char, max_name_chars> spelling{};
    std::size_t length{};
    MemberKind kind{};

    constexpr bool operator==(const OwnedMember&) const noexcept = default;
};

class DirectoryRosterPass;
class RosterEvidence {
  public:
    constexpr RosterEvidence() noexcept = default;
    [[nodiscard]] constexpr bool is_complete() const noexcept {
        return complete_;
    }
    [[nodiscard]] constexpr std::size_t member_count() const noexcept {
        return count_;
    }
    [[nodiscard]] constexpr std::size_t call_count() const noexcept {
        return calls_;
    }
    [[nodiscard]] constexpr std::size_t record_count() const noexcept {
        return records_;
    }

  private:
    friend class DirectoryRosterPass;
    friend constexpr bool same_closed_roster(const RosterEvidence&, const RosterEvidence&) noexcept;
    constexpr RosterEvidence(std::array<OwnedMember, max_ordinary_members> expected, std::size_t count,
                             std::uint8_t ordinary, std::uint8_t dots, std::size_t calls, std::size_t records) noexcept
        : expected_(expected), count_(count), ordinary_(ordinary), dots_(dots), calls_(calls), records_(records),
          complete_(true) {}

    std::array<OwnedMember, max_ordinary_members> expected_{};
    std::size_t count_{};
    std::uint8_t ordinary_{};
    std::uint8_t dots_{};
    std::size_t calls_{};
    std::size_t records_{};
    bool complete_{};
};

class DirectoryRosterPass {
  public:
    constexpr DirectoryRosterPass() noexcept = default;
    DirectoryRosterPass(const DirectoryRosterPass&) = delete;
    DirectoryRosterPass& operator=(const DirectoryRosterPass&) = delete;
    DirectoryRosterPass(DirectoryRosterPass&&) = delete;
    DirectoryRosterPass& operator=(DirectoryRosterPass&&) = delete;

    [[nodiscard]] constexpr RosterState state() const noexcept {
        return state_;
    }
    [[nodiscard]] constexpr RosterReason reason() const noexcept {
        return reason_;
    }

    [[nodiscard]] constexpr bool begin(std::span<const ExpectedMember> expected) noexcept {
        if (state_ != RosterState::fresh) {
            return refuse(RosterReason::wrong_state);
        }
        if (expected.size() > max_ordinary_members) {
            return refuse(RosterReason::expected_shape);
        }
        std::array<OwnedMember, max_ordinary_members> local{};
        for (std::size_t i = 0; i < expected.size(); ++i) {
            const auto item = expected[i];
            if (item.name.empty() || item.name.size() > max_name_chars || item.name == "." || item.name == ".." ||
                (item.kind != MemberKind::file && item.kind != MemberKind::directory)) {
                return refuse(RosterReason::expected_shape);
            }
            if (item.name.back() == '.') {
                return refuse(RosterReason::expected_shape);
            }
            for (std::size_t k = 0; k < item.name.size(); ++k) {
                const auto c = item.name[k];
                if (!basename_char(c)) {
                    return refuse(RosterReason::expected_shape);
                }
                local[i].spelling[k] = c;
            }
            local[i].length = item.name.size();
            local[i].kind = item.kind;
            for (std::size_t p = 0; p < i; ++p) {
                if (same_name_folded(local[i], local[p])) {
                    return refuse(RosterReason::expected_shape);
                }
            }
        }
        expected_ = local;
        count_ = expected.size();
        state_ = RosterState::collecting;
        return true;
    }

    // Only call for a separately known successful directory enumeration API
    // result. The API has no returned byte count; stop at the documented zero
    // next offset and deliberately make no claim about trailing buffer bytes.
    [[nodiscard]] constexpr bool accept_success_buffer(const DirectoryBuffer& buffer) noexcept {
        if (state_ != RosterState::collecting) {
            return refuse(RosterReason::wrong_state);
        }
        if (calls_ >= max_records) {
            return refuse(RosterReason::call_cap);
        }

        auto ordinary = ordinary_;
        auto dots = dots_;
        auto records = records_;
        std::size_t offset = 0;
        for (;;) {
            if (offset > directory_buffer_bytes - directory_name_offset || offset % 8 != 0) {
                return refuse(RosterReason::header);
            }
            const auto next = read_u32(buffer, offset);
            const auto attributes = read_u32(buffer, offset + directory_attributes_offset);
            const auto name_bytes = read_u32(buffer, offset + directory_name_bytes_offset);
            if (name_bytes == 0 || name_bytes % 2 != 0 || name_bytes > 2 * max_name_chars ||
                name_bytes > directory_buffer_bytes - offset - directory_name_offset) {
                return refuse(RosterReason::name_extent);
            }
            const auto minimum = align8(directory_name_offset + name_bytes);
            if (next != 0 &&
                (next % 8 != 0 || next < minimum || next > directory_buffer_bytes - offset - directory_name_offset)) {
                return refuse(RosterReason::next_extent);
            }
            if (records >= max_records) {
                return refuse(RosterReason::record_cap);
            }

            OwnedMember observed{};
            observed.length = static_cast<std::size_t>(name_bytes / 2);
            for (std::size_t i = 0; i < observed.length; ++i) {
                const auto pos = offset + directory_name_offset + 2 * i;
                const auto low = buffer.bytes[pos];
                const auto high = buffer.bytes[pos + 1];
                if (high != 0 || low < 0x21 || low > 0x7e) {
                    return refuse(RosterReason::name_encoding);
                }
                observed.spelling[i] = static_cast<char>(low);
            }
            const bool directory = (attributes & 0x10U) != 0;
            const bool reparse = (attributes & 0x400U) != 0;
            if (reparse) {
                return refuse(RosterReason::attributes);
            }

            const auto dot = dot_member(observed);
            if (dot != 0) {
                if (!directory) {
                    return refuse(RosterReason::attributes);
                }
                if ((dots & dot) != 0) {
                    return refuse(RosterReason::duplicate);
                }
                dots = static_cast<std::uint8_t>(dots | dot);
            } else {
                std::size_t role = count_;
                for (std::size_t i = 0; i < count_; ++i) {
                    if (same_name(observed, expected_[i])) {
                        role = i;
                        break;
                    }
                }
                if (role == count_) {
                    return refuse(RosterReason::unknown_name);
                }
                if (directory != (expected_[role].kind == MemberKind::directory)) {
                    return refuse(RosterReason::attributes);
                }
                const auto bit = static_cast<std::uint8_t>(1U << role);
                if ((ordinary & bit) != 0) {
                    return refuse(RosterReason::duplicate);
                }
                ordinary = static_cast<std::uint8_t>(ordinary | bit);
            }
            ++records;
            if (next == 0) {
                break;
            }
            offset += next;
        }
        ordinary_ = ordinary;
        dots_ = dots;
        records_ = records;
        ++calls_;
        return true;
    }

    // Only a separately known native no-more-files result is terminal.
    [[nodiscard]] constexpr bool accept_known_no_more() noexcept {
        if (state_ != RosterState::collecting) {
            return refuse(RosterReason::wrong_state);
        }
        if (ordinary_ != expected_mask(count_)) {
            return refuse(RosterReason::missing_member);
        }
        state_ = RosterState::complete;
        return true;
    }

    constexpr void retain_unknown() noexcept {
        state_ = RosterState::unknown_hold;
        reason_ = RosterReason::native_unknown;
    }

    // Evidence is intentionally unavailable while collecting or on HOLD.
    [[nodiscard]] constexpr RosterEvidence evidence() const noexcept {
        if (state_ != RosterState::complete) {
            return {};
        }
        return RosterEvidence{expected_, count_, ordinary_, dots_, calls_, records_};
    }

  private:
    static constexpr bool basename_char(char c) noexcept {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
               c == '.';
    }
    static constexpr bool same_name(const OwnedMember& a, const OwnedMember& b) noexcept {
        if (a.length != b.length) {
            return false;
        }
        for (std::size_t i = 0; i < a.length; ++i) {
            if (a.spelling[i] != b.spelling[i]) {
                return false;
            }
        }
        return true;
    }
    static constexpr char fold_ascii(char c) noexcept {
        return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }
    static constexpr bool same_name_folded(const OwnedMember& a, const OwnedMember& b) noexcept {
        if (a.length != b.length) {
            return false;
        }
        for (std::size_t i = 0; i < a.length; ++i) {
            if (fold_ascii(a.spelling[i]) != fold_ascii(b.spelling[i])) {
                return false;
            }
        }
        return true;
    }
    static constexpr std::uint8_t dot_member(const OwnedMember& item) noexcept {
        if (item.spelling[0] != '.') {
            return 0;
        }
        if (item.length == 1) {
            return 1;
        }
        if (item.length == 2 && item.spelling[1] == '.') {
            return 2;
        }
        return 0;
    }
    static constexpr std::uint8_t expected_mask(std::size_t count) noexcept {
        return static_cast<std::uint8_t>((1U << count) - 1U);
    }
    static constexpr std::size_t align8(std::size_t n) noexcept {
        return (n + 7U) & ~std::size_t{7U};
    }
    static constexpr std::uint32_t read_u32(const DirectoryBuffer& buffer, std::size_t offset) noexcept {
        return static_cast<std::uint32_t>(buffer.bytes[offset]) |
               (static_cast<std::uint32_t>(buffer.bytes[offset + 1]) << 8U) |
               (static_cast<std::uint32_t>(buffer.bytes[offset + 2]) << 16U) |
               (static_cast<std::uint32_t>(buffer.bytes[offset + 3]) << 24U);
    }
    constexpr bool refuse(RosterReason reason) noexcept {
        if (state_ != RosterState::unknown_hold && state_ != RosterState::known_hold) {
            state_ = RosterState::known_hold;
            reason_ = reason;
        }
        return false;
    }

    std::array<OwnedMember, max_ordinary_members> expected_{};
    std::size_t count_{};
    std::uint8_t ordinary_{};
    std::uint8_t dots_{};
    std::size_t calls_{};
    std::size_t records_{};
    RosterState state_{RosterState::fresh};
    RosterReason reason_{RosterReason::none};
};

// Only compares closed repeated name/type rosters, not file or volume identity.
// Evidence is sealed by the parser, not constructible as an arbitrary
// complete roster by callers. Independently validate the fixed geometry.
[[nodiscard]] constexpr bool same_closed_roster(const RosterEvidence& a, const RosterEvidence& b) noexcept {
    const auto valid = [](const RosterEvidence& e) constexpr noexcept {
        if (!e.complete_ || e.count_ > max_ordinary_members || e.calls_ > max_records || e.records_ > max_records ||
            e.calls_ > e.records_ || e.dots_ > 3) {
            return false;
        }
        const auto mask = static_cast<std::uint8_t>((1U << e.count_) - 1U);
        const auto dots_count =
            static_cast<std::size_t>((e.dots_ & 1U) != 0) + static_cast<std::size_t>((e.dots_ & 2U) != 0);
        if (e.ordinary_ != mask || e.records_ != e.count_ + dots_count || (e.records_ != 0 && e.calls_ == 0)) {
            return false;
        }
        for (std::size_t i = 0; i < e.count_; ++i) {
            if (e.expected_[i].length == 0 || e.expected_[i].length > max_name_chars ||
                (e.expected_[i].kind != MemberKind::file && e.expected_[i].kind != MemberKind::directory)) {
                return false;
            }
        }
        return true;
    };
    return valid(a) && valid(b) && a.count_ == b.count_ && a.expected_ == b.expected_ && a.ordinary_ == b.ordinary_ &&
           a.dots_ == b.dots_ && a.records_ == b.records_;
}

}  // namespace flitz::clean::native_fixture
