// Original P1 private test-only entry rendezvous.
// The exact original CLI TU is included unchanged under a private entry name.
// No DEFAULT product, Store, package, driver, mount, or account/token mutation.
#if !defined(FLITZ_P1_READY_GO_TEST_ONLY) || FLITZ_P1_READY_GO_TEST_ONLY != 1
#error This distinct test-only image must never enter a default product target
#endif
#define wmain flitz_fixture_product_entry
#include "windows_file_cli.cpp"
#undef wmain
#include "p1_ready_go_native_token.hpp"
#include "p1_ready_go_fixture_paths.hpp"

namespace {
namespace fx = flitzfs::p1_native_fixture;
constexpr DWORD go_timeout_ms = 60000U;
enum class Kind : unsigned char { none, inherited_event, queried_token };
enum class State : unsigned char { empty, reserved, live, no_owner, attempted, known, unknown };
struct RendezvousSlot {
    HANDLE value{nullptr};
    Kind kind{Kind::none};
    State state{State::empty};
};
// Six fixed raw-owner slots. No destructor closes any native object.
// An unknown result retains all still-live raw values and fences all future APIs.
class FixtureOwners {
  public:
    FixtureOwners() = default;
    FixtureOwners(const FixtureOwners&) = delete;
    FixtureOwners& operator=(const FixtureOwners&) = delete;
    ~FixtureOwners() = default;
    [[nodiscard]] bool reserve(std::size_t i, Kind kind) noexcept {
        if (unknown_ || i != used_ || i >= slots_.size() || kind == Kind::none)
            return false;
        slots_[i] = RendezvousSlot{nullptr, kind, State::reserved};
        ++used_;
        return true;
    }
    void fence() noexcept { unknown_ = true; }
    [[nodiscard]] bool unknown() const noexcept { return unknown_; }
    [[nodiscard]] bool bind(std::size_t i, HANDLE raw, bool success) noexcept {
        if (unknown_ || i >= used_ || slots_[i].state != State::reserved)
            return false;
        auto& s = slots_[i];
        s.value = raw; // retain the exact observed return before any other native action
        s.state = State::unknown;
        if (!success) {
            if (raw != nullptr) {
                fence();
                return false;
            }
            s.state = State::no_owner;
            return false;
        }
        if (raw == nullptr || raw == INVALID_HANDLE_VALUE) {
            fence();
            return false;
        }
        for (std::size_t j = 0; j < used_; ++j)
            if (i != j && slots_[j].state == State::live && slots_[j].value == raw) {
                fence();
                return false;
            }
        s.state = State::live;
        return true;
    }
    [[nodiscard]] bool stage_events(HANDLE ready, HANDLE go) noexcept {
        // Both received raw values are retained before any native observation.
        // These are inherited through the exact external parent handle-list
        // protocol. A numeric string alone does not establish that authority.
        if (!reserve(0U, Kind::inherited_event) || !reserve(1U, Kind::inherited_event))
            return false;
        slots_[0U].value = ready;
        slots_[1U].value = go;
        if (ready == nullptr || go == nullptr || ready == INVALID_HANDLE_VALUE ||
            go == INVALID_HANDLE_VALUE || ready == go) {
            slots_[0U].state = State::unknown;
            slots_[1U].state = State::unknown;
            fence();
            return false;
        }
        return true;
    }
    [[nodiscard]] bool validate_event(std::size_t i) noexcept {
        if (unknown_ || i >= 2U || i >= used_ || slots_[i].state != State::reserved ||
            slots_[i].kind != Kind::inherited_event)
            return false;
        auto& s = slots_[i];
        s.state = State::unknown;
        DWORD flags = 0;
        if (GetHandleInformation(s.value, &flags) == FALSE) {
            fence();
            return false;
        }
        s.state = State::live;
        // Known valid handle with wrong flags is a known HOLD, never GO.
        return flags == HANDLE_FLAG_INHERIT;
    }
    [[nodiscard]] HANDLE get(std::size_t i, Kind expected) const noexcept {
        if (unknown_ || i >= used_ || slots_[i].state != State::live || slots_[i].kind != expected)
            return nullptr;
        return slots_[i].value;
    }
    [[nodiscard]] bool close(std::size_t i) noexcept {
        if (unknown_ || i >= used_ || slots_[i].state != State::live)
            return false;
        auto& s = slots_[i];
        s.state = State::attempted;
        if (CloseHandle(s.value) == FALSE) {
            s.state = State::unknown;
            fence();
            return false;
        }
        s.state = State::known;
        return true;
    }
    [[nodiscard]] bool retire_all() noexcept {
        if (unknown_)
            return false;
        for (std::size_t i = used_; i > 0U; --i) {
            const auto state = slots_[i - 1U].state;
            if (state == State::live) {
                if (!close(i - 1U))
                    return false;
            } else if (state != State::no_owner && state != State::known) {
                fence();
                return false;
            }
        }
        return true;
    }
  private:
    std::array<RendezvousSlot, 6> slots_{};
    std::size_t used_{};
    bool unknown_{};
};
FixtureOwners fixture_owners; // retain raw unknown owners until natural process terminal
[[nodiscard]] int held_failure() noexcept {
    // Pre-operation HOLD emits no product stream. Parent cannot confuse it
    // with an intentional fixed18 product refusal (nonempty pinned stderr).
    return fixture_owners.retire_all() ? 78 : 79;
}
[[nodiscard]] std::optional<std::uintptr_t> decimal(std::wstring_view text) noexcept {
    if (text.empty() || (text.size() > 1U && text.front() == L'0') || text.size() > 20U)
        return std::nullopt;
    std::uintptr_t value = 0U;
    for (const auto c : text) {
        if (c < L'0' || c > L'9')
            return std::nullopt;
        const auto digit = static_cast<std::uintptr_t>(c - L'0');
        if (value > (std::numeric_limits<std::uintptr_t>::max() - digit) / 10U)
            return std::nullopt;
        value = value * 10U + digit;
    }
    return value;
}
[[nodiscard]] std::optional<fx::Witness> observe_self(std::size_t thread_slot, std::size_t token_slot) noexcept {
    if (!fixture_owners.reserve(thread_slot, Kind::queried_token))
        return std::nullopt;
    HANDLE raw = nullptr;
    const auto thread_result = OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &raw);
    const auto thread_error = thread_result == FALSE ? GetLastError() : ERROR_SUCCESS;
    const bool thread_bound = fixture_owners.bind(thread_slot, raw, thread_result != FALSE);
    if (fixture_owners.unknown())
        return std::nullopt;
    if (thread_bound) {
        // Any actual thread token, including an identification/impersonation
        // token, is refused. Retire only the known returned token.
        (void)fixture_owners.close(thread_slot);
        return std::nullopt;
    }
    if (thread_error != ERROR_NO_TOKEN)
        return std::nullopt;
    if (!fixture_owners.reserve(token_slot, Kind::queried_token))
        return std::nullopt;
    raw = nullptr;
    const auto process_result = OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw);
    if (!fixture_owners.bind(token_slot, raw, process_result != FALSE))
        return std::nullopt;
    const auto token = fixture_owners.get(token_slot, Kind::queried_token);
    if (token == nullptr) {
        fixture_owners.fence();
        return std::nullopt;
    }
    const auto witness = fx::observe_standard(token);
    if (!fixture_owners.close(token_slot))
        return std::nullopt;
    return witness;
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    // Fixed external arguments: argv0, profile, ordinal, READY handle, GO handle, fixture root.
    // Product argument paths and even the intentional malformed digest derive solely from
    // fixed18 model ordinals. No arbitrary product command or caller output path enters.
    if (argc != 6 || argv == nullptr)
        return 78;
    for (int i = 0; i < argc; ++i)
        if (argv[i] == nullptr)
            return 78;
    try {
        if (std::wstring_view(argv[1]) != L"--flitz-private-ready-go-v1")
            return 78;
        const auto ordinal = decimal(argv[2]);
        const auto ready_code = decimal(argv[3]);
        const auto go_code = decimal(argv[4]);
        if (!ordinal || *ordinal >= fx::model::direct_count || !ready_code || !go_code ||
            *ready_code == 0U || *go_code == 0U || *ready_code == *go_code ||
            *ready_code >= std::numeric_limits<std::uintptr_t>::max() - 15U ||
            *go_code >= std::numeric_limits<std::uintptr_t>::max() - 15U)
            return 78;
        const auto ready = reinterpret_cast<HANDLE>(*ready_code);
        const auto go = reinterpret_cast<HANDLE>(*go_code);
        if (!fixture_owners.stage_events(ready, go))
            return held_failure();
        const bool ready_flags = fixture_owners.validate_event(0U);
        if (fixture_owners.unknown())
            return 79;
        const bool go_flags = fixture_owners.validate_event(1U);
        if (!ready_flags || !go_flags || fixture_owners.unknown())
            return held_failure();

        auto fixed = fx::fixed_argv(argv[0], argv[5], static_cast<std::size_t>(*ordinal));
        if (!fixed)
            return held_failure();
        // Original CLI lexical path check, no Win32 or fixture touch.
        (void)parse_path(fixed->rows[2]);
        if (fixed->rows[1] == L"create")
            (void)parse_path(fixed->rows[3]);
        if (fixed->rows[1] == L"restore")
            (void)parse_path(fixed->rows[4]);
        // Parent proves these are two distinct unsignaled manual-reset events,
        // restricted to this child by the explicit inherited-handle list.
        if (fixture_owners.get(0U, Kind::inherited_event) != ready ||
            fixture_owners.get(1U, Kind::inherited_event) != go) {
            fixture_owners.fence();
            return 79;
        }
        const auto initial_go = WaitForSingleObject(go, 0U);
        if (initial_go != WAIT_TIMEOUT) {
            if (initial_go != WAIT_OBJECT_0)
                fixture_owners.fence();
            return held_failure();
        }
        const auto before = observe_self(2U, 3U);
        if (!before || fixture_owners.unknown())
            return held_failure();
        // No product call or fixture file operation precedes READY. The
        // external parent now observes this exact actual child token and
        // loaded-module roster before it may issue one GO.
        if (SetEvent(ready) == FALSE) {
            fixture_owners.fence();
            return 79;
        }
        const auto waited = WaitForSingleObject(go, go_timeout_ms);
        if (waited != WAIT_OBJECT_0) {
            if (waited != WAIT_TIMEOUT)
                fixture_owners.fence();
            return held_failure();
        }
        const auto after = observe_self(4U, 5U);
        if (!after || *after != *before || fixture_owners.unknown())
            return held_failure();
        // Every adapter owner must be known retired before original product
        // entry. Exactly one product command is admitted, no later retry.
        if (!fixture_owners.retire_all())
            return 79;
        std::array<wchar_t*, 6> product{};
        for (std::size_t i = 0; i < fixed->argc; ++i)
            product[i] = fixed->rows[i].data();
        return flitz_fixture_product_entry(static_cast<int>(fixed->argc), product.data());
    } catch (...) {
        // No raw exception or path output; do not retire after unknown.
        return held_failure();
    }
}
