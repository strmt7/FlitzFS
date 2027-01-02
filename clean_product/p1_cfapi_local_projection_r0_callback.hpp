#pragma once
// Original private native Cloud Files callback epoch for the fixed, disposable
// hosted clean-generation R0 fixture. No independent volume/product dispatch.
// The future R0HostedFixture is the only constructor and control authority.
// This header does not register a sync root, acquire files, or expose a path API.
// Native runtime and its caller are separately source/stock/lifetime qualified.
#if !defined(FLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY) || FLITZ_FS_CFAPI_CLEAN_R0_COMPILE_ONLY != 1
#error "private hosted CFAPI clean generation R0 only"
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_NO_STATUS
#include <windows.h>
#undef WIN32_NO_STATUS
#include <winternl.h>
#include <ntstatus.h>
#include <cfapi.h>
#include "clean_cfapi_emit_claim_bridge.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

namespace flitz::clean_local_cfapi_r0 {
namespace cc = flitz::clean_cfapi;
namespace cg = flitzfs::clean_generation;
inline constexpr std::uint32_t logical = 135173;
inline constexpr std::size_t identity_bytes = 80;
inline constexpr std::size_t root_identity_bytes = 32;
inline constexpr std::size_t native_path_cap = 512;
inline constexpr std::uint32_t callback_cap = 64;
inline constexpr std::uint32_t active_cap = 8;
inline constexpr std::uint32_t cancel_cap = 256;
inline constexpr auto wall_bound = std::chrono::seconds(45);
static_assert(logical == 2 * cc::transfer_extent_cap + 4101);
static_assert(sizeof(CF_CONNECTION_KEY) == sizeof(cc::LedgerOpaqueKey));
static_assert(sizeof(CF_TRANSFER_KEY) == sizeof(cc::LedgerOpaqueKey));
static_assert(sizeof(CF_REQUEST_KEY) == sizeof(cc::LedgerOpaqueKey));
static_assert(cc::native_claim_fixture_cap == callback_cap);
static_assert(cc::ledger_active_cap == active_cap);

class R0HostedFixture;
enum class CallbackFault : std::uint8_t {
    none, root_scope, early_or_foreign, active_cap, request_cap, request_shape,
    connection_return, binding, ledger_admit, ledger_claim, direct_unknown,
    cancel_shape, cancel_ledger, deadline, disconnect, internal
};
struct CallbackCounts {
    std::uint32_t fetch{};
    std::uint32_t cancel{};
    std::uint32_t direct_positive_returns{};
    std::uint32_t active{};
    std::uint32_t static_entries{};
    bool static_overflow{};
    bool fatal{};
    bool connect_attempted{};
    bool connected{};
    bool disconnect_attempted{};
    bool disconnected{};
    bool pointer_detached{};
    bool payloads_released{};
    CallbackFault first_fault{CallbackFault::none};
};

// This is a private native-shaped adapter, not an external authority token.
// The fixture must bind these exact observations from distinct held native
// root and placeholder roles, before allowing a callback or exposing a read.
class CallbackEpoch final {
    friend class R0HostedFixture;
    using Clock = std::chrono::steady_clock;
    enum class Phase : std::uint8_t { cold, connect_pending, connected_closed,
                                     reading, disconnect_pending, disconnected };
    struct Root {
        std::wstring absolute;
        std::wstring volume_guid;
        std::wstring volume_dos;
        DWORD serial{};
        std::uint64_t legacy_id{};
        std::array<cg::Byte, root_identity_bytes> identity{};
        DWORD own_pid{};
    };
    struct File {
        std::wstring normalized_native;
        std::uint64_t legacy_id{};
        std::array<cg::Byte, identity_bytes> identity{};
    };
    // Process-lifetime entry ownership must start BEFORE loading the raw
    // object pointer. Otherwise a preloaded pointer could outlive a member
    // active-count zero observation and external object retirement.
    // These atomics never belong to an epoch, are never reset on retry, and
    // remain valid after detach. Seq-cst reservation/load/detach/count is the
    // precise ordering join: an entrant that can observe this pointer is
    // counted until its full callback return; any later load sees null.
    struct StaticEntered {
        bool held{};
        StaticEntered() noexcept {
            auto current=static_entries_.load(std::memory_order_seq_cst);
            while(current<active_cap) {
                if(static_entries_.compare_exchange_weak(current,current+1U,
                                                          std::memory_order_seq_cst)) {
                    held=true;
                    return;
                }
            }
            // No object pointer loaded on the overflowing path; persistent
            // process-lifetime latch is independently observable by owner.
            static_overflow_.store(true,std::memory_order_seq_cst);
        }
        StaticEntered(const StaticEntered&)=delete;
        StaticEntered& operator=(const StaticEntered&)=delete;
        ~StaticEntered() {if(held) static_entries_.fetch_sub(1,std::memory_order_seq_cst);}
    };
    struct CallbackEntered {
        CallbackEpoch& q;
        bool entered{};
        explicit CallbackEntered(CallbackEpoch& value) noexcept : q(value) {
            entered = bounded_increment(q.active_, active_cap);
            if (!entered) q.fail(CallbackFault::active_cap);
        }
        CallbackEntered(const CallbackEntered&) = delete;
        CallbackEntered& operator=(const CallbackEntered&) = delete;
        ~CallbackEntered() { if (entered) q.active_.fetch_sub(1, std::memory_order_acq_rel); }
    };

    struct DirectSlot {
        std::atomic<std::uint8_t> state{0}; // 0 unused, 1 entered, 2 raw return retained
        cc::LedgerRequestKey key{};
        cc::LedgerClaim claim{};
        HRESULT returned{E_UNEXPECTED};
    };
    [[nodiscard]] static bool bounded_increment(std::atomic<std::uint32_t>& counter,
                                                 std::uint32_t cap) noexcept {
        auto current = counter.load(std::memory_order_acquire);
        while (current < cap) {
            if (counter.compare_exchange_weak(current, current + 1U,
                                              std::memory_order_acq_rel)) return true;
        }
        return false;
    }

    explicit CallbackEpoch(Clock::time_point deadline) noexcept : deadline_(deadline) {}
    CallbackEpoch(const CallbackEpoch&) = delete;
    CallbackEpoch& operator=(const CallbackEpoch&) = delete;
    CallbackEpoch(CallbackEpoch&&) = delete;
    CallbackEpoch& operator=(CallbackEpoch&&) = delete;
    // The fixture retains this owner through all direct observations. On any
    // unknown it must not delete this object, callback memory or bridge owner.
    ~CallbackEpoch() = default;

    template<class T>
    [[nodiscard]] static cc::LedgerOpaqueKey key_bytes(const T& value) noexcept {
        static_assert(sizeof(T) == sizeof(cc::LedgerOpaqueKey));
        static_assert(std::is_trivially_copyable_v<T>);
        cc::LedgerOpaqueKey bytes{};
        std::memcpy(bytes.data(), &value, bytes.size());
        return bytes;
    }
    template<class T>
    [[nodiscard]] static bool nonzero(const T& value) noexcept {
        for (auto byte : value) if (byte != 0) return true;
        return false;
    }
    [[nodiscard]] bool before_deadline() const noexcept { return Clock::now() < deadline_; }
    [[nodiscard]] bool live() const noexcept {
        return !fatal_.load(std::memory_order_acquire) &&
               !static_overflow_.load(std::memory_order_seq_cst) && before_deadline() &&
               phase_.load(std::memory_order_acquire) == Phase::reading;
    }
    void fail(CallbackFault fault = CallbackFault::internal) noexcept {
        // The atomic latch alone denies every subsequent native arm, including
        // callbacks received before a bridge has been safely published.
        fatal_.store(true, std::memory_order_release);
        auto first = CallbackFault::none;
        static_cast<void>(first_fault_.compare_exchange_strong(first, fault, std::memory_order_acq_rel));
        if (bridge_ready_.load(std::memory_order_acquire)) bridge_->fence_bad();
    }
    [[nodiscard]] static bool equal_wide(const wchar_t* actual,
                                         const std::wstring& expected) noexcept {
        if (!actual || expected.empty() || expected.size() >= native_path_cap ||
            expected.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)())) return false;
        // The platform owns callback strings for this callback lifetime only.
        // Never retain them; read at most the exact admitted extent plus NUL.
        std::size_t n = 0;
        while (n <= expected.size() && actual[n] != L'\0') ++n;
        if (n != expected.size()) return false;
        return CompareStringOrdinal(actual, static_cast<int>(n), expected.data(),
                                    static_cast<int>(expected.size()), TRUE) == CSTR_EQUAL;
    }
    [[nodiscard]] bool exact_context(const CF_CALLBACK_INFO* i) const noexcept {
        if (!i || i->StructSize < sizeof(CF_CALLBACK_INFO) || i->CallbackContext != this ||
            !bridge_ready_.load(std::memory_order_acquire) || !live()) return false;
        if (key_bytes(i->ConnectionKey) != authority_.connection ||
            i->VolumeSerialNumber != root_.serial ||
            static_cast<std::uint64_t>(i->SyncRootFileId.QuadPart) != root_.legacy_id ||
            static_cast<std::uint64_t>(i->FileId.QuadPart) != file_.legacy_id ||
            i->FileSize.QuadPart != static_cast<LONGLONG>(logical)) return false;
        if (i->SyncRootIdentityLength != root_.identity.size() || !i->SyncRootIdentity ||
            std::memcmp(i->SyncRootIdentity, root_.identity.data(), root_.identity.size()) != 0 ||
            i->FileIdentityLength != file_.identity.size() || !i->FileIdentity ||
            std::memcmp(i->FileIdentity, file_.identity.data(), file_.identity.size()) != 0) return false;
        if (!equal_wide(i->NormalizedPath, file_.normalized_native) ||
            !equal_wide(i->VolumeGuidName, root_.volume_guid) ||
            !equal_wide(i->VolumeDosName, root_.volume_dos)) return false;
        if (!i->ProcessInfo ||
            i->ProcessInfo->StructSize < offsetof(CF_PROCESS_INFO, ProcessId) +
                                             sizeof(i->ProcessInfo->ProcessId) ||
            i->ProcessInfo->ProcessId != root_.own_pid) return false;
        return nonzero(key_bytes(i->TransferKey)) && nonzero(key_bytes(i->RequestKey));
    }

    // Only the private fixture calls connect, after verified registration of
    // its fresh empty root, while the callback gate is closed.
    [[nodiscard]] bool connect(Root root) noexcept {
        if (phase_.load() != Phase::cold || fatal_.load() || !before_deadline() ||
            static_overflow_.load(std::memory_order_seq_cst) || static_entries_.load(std::memory_order_seq_cst)!=0 ||
            root.absolute.empty() || root.absolute.size() >= native_path_cap ||
            root.volume_guid.empty() || root.volume_guid.size() >= native_path_cap ||
            root.volume_dos.size() != 2 || root.serial == 0 || root.legacy_id == 0 ||
            root.own_pid == 0 || !nonzero(root.identity)) { fail(CallbackFault::root_scope); return false; }
        try { root_ = std::move(root); } catch (...) { fail(); return false; }
        CallbackEpoch* empty = nullptr;
        if (!active_epoch_.compare_exchange_strong(empty, this, std::memory_order_seq_cst)) {
            fail(); return false;
        }
        phase_.store(Phase::connect_pending, std::memory_order_release);
        connected_attempted_ = true;
        connect_result_ = CfConnectSyncRoot(root_.absolute.c_str(), callbacks_, this,
            static_cast<CF_CONNECT_FLAGS>(CF_CONNECT_FLAG_REQUIRE_PROCESS_INFO |
                                          CF_CONNECT_FLAG_REQUIRE_FULL_FILE_PATH),
            &connection_);  // exact native raw result retained before interpretation
        connected_known_ = connect_result_ == S_OK; // actual highwater before later checks
        if (!connected_known_ || !nonzero(key_bytes(connection_)) ||
            fatal_.load() || static_overflow_.load(std::memory_order_seq_cst) || !before_deadline()) { fail(CallbackFault::connection_return); return false; }
        phase_.store(Phase::connected_closed, std::memory_order_release);
        return true;
    }

    // Only a freshly observed exact placeholder and independent cold-verified
    // immutable generation can make the single closed connection readable.
    [[nodiscard]] bool bind(File file, cc::BoundGeneration::Owner generation) noexcept {
        if (phase_.load() != Phase::connected_closed || !connected_known_ ||
            fatal_.load() || static_overflow_.load(std::memory_order_seq_cst) ||
            static_entries_.load(std::memory_order_seq_cst)!=0 || !before_deadline() || active_.load() != 0 || bridge_ ||
            file.legacy_id == 0 || file.legacy_id == root_.legacy_id ||
            file.normalized_native.empty() || file.normalized_native.size() >= native_path_cap ||
            !nonzero(file.identity) || !generation ||
            generation->authority().generation != 1 ||
            generation->authority().logical_extent != logical) { fail(CallbackFault::binding); return false; }
        try {
            file_ = std::move(file);
            authority_ = cc::LedgerAuthority{
                1, key_bytes(connection_), static_cast<std::uint32_t>(root_.serial), root_.legacy_id,
                file_.legacy_id, cg::sha256(cg::View(file_.identity)), 1,
                generation->authority().manifest_sha, logical
            };
            bridge_ = std::make_unique<cc::EmitClaimBridge>(authority_, std::move(generation));
        } catch (...) { fail(); return false; }
        bridge_ready_.store(true, std::memory_order_release);
        if (fatal_.load() || static_overflow_.load(std::memory_order_seq_cst) ||
            static_entries_.load(std::memory_order_seq_cst)!=0 || !before_deadline() || active_.load() != 0) { fail(); return false; }
        phase_.store(Phase::reading, std::memory_order_release);
        return live();
    }
    void handle_fetch(const CF_CALLBACK_INFO* i, const CF_CALLBACK_PARAMETERS* p) noexcept {
        CallbackEntered entered(*this);
        if (!entered.entered || !bounded_increment(fetch_, callback_cap)) { fail(CallbackFault::request_cap); return; }
        if (!exact_context(i)) { fail(CallbackFault::early_or_foreign); return; }
        if (!p ||
            p->ParamSize < offsetof(CF_CALLBACK_PARAMETERS, FetchData) +
                               offsetof(decltype(p->FetchData), RequiredLength) + sizeof(p->FetchData.RequiredLength) ||
            p->ParamSize > sizeof(CF_CALLBACK_PARAMETERS) ||
            p->FetchData.Flags != CF_CALLBACK_FETCH_DATA_FLAG_NONE) { fail(CallbackFault::request_shape); return; }
        const cc::Request request{logical, p->FetchData.RequiredFileOffset.QuadPart,
                                  p->FetchData.RequiredLength.QuadPart};
        const cc::LedgerRequestKey key{key_bytes(i->TransferKey), key_bytes(i->RequestKey)};
        if (!bridge_->admit(authority_, key, request, cc::LedgerFetch::normal)) { fail(CallbackFault::ledger_admit); return; }
        auto deadline = [this]() noexcept { return live(); };
        for (std::size_t attempt = 0; attempt <= cc::native_claim_fixture_cap; ++attempt) {
            if (!live()) { fail(CallbackFault::deadline); return; }
            const auto next = bridge_->next(authority_, key);
            if (next.kind == cc::ClaimNextKind::terminal) return;
            if (next.kind != cc::ClaimNextKind::ready) { fail(CallbackFault::ledger_claim); return; }
            const auto claim = next.claim;
            auto direct = [this, i, key, claim](cc::TransferRange range, cc::TransferPayload payload) noexcept {
                if (!live() || !payload || payload->size() != range.length ||
                    claim.token == 0 || claim.token > direct_.size() || claim.range != range ||
                    !cc::valid_transfer(logical, range.offset, range.length) ||
                    key != cc::LedgerRequestKey{key_bytes(i->TransferKey), key_bytes(i->RequestKey)})
                    return cc::DirectClaimResult::unknown;
                auto& slot = direct_[static_cast<std::size_t>(claim.token - 1U)];
                std::uint8_t empty = 0;
                if (!slot.state.compare_exchange_strong(empty, 1U, std::memory_order_acq_rel))
                    return cc::DirectClaimResult::unknown;
                slot.key = key; slot.claim = claim;
                if (!live()) return cc::DirectClaimResult::unknown;
                CF_OPERATION_INFO op{};
                op.StructSize = sizeof(op);
                op.Type = CF_OPERATION_TYPE_TRANSFER_DATA;
                op.ConnectionKey = i->ConnectionKey;
                op.TransferKey = i->TransferKey;
                op.CorrelationVector = i->CorrelationVector;  // borrowed only in this callback
                op.RequestKey = i->RequestKey;
                CF_OPERATION_PARAMETERS params{};
                params.ParamSize = static_cast<ULONG>(offsetof(CF_OPERATION_PARAMETERS, TransferData) +
                                                      sizeof(params.TransferData));
                params.TransferData.Flags = CF_OPERATION_TRANSFER_DATA_FLAG_NONE;
                params.TransferData.CompletionStatus = STATUS_SUCCESS;
                // SDK expects an input Buffer. The exact immutable shared owner
                // was retained by EmitClaimBridge before it armed this direct call.
                params.TransferData.Buffer = const_cast<cg::Byte*>(payload->data());
                params.TransferData.Offset.QuadPart = range.offset;
                params.TransferData.Length.QuadPart = range.length;
                slot.returned = CfExecute(&op, &params);
                slot.state.store(2, std::memory_order_release); // raw result retained before interpretation
                if (slot.returned != S_OK || !bounded_increment(positive_claims_, callback_cap) ||
                    !live()) return cc::DirectClaimResult::unknown;
                return cc::DirectClaimResult::positive;
            };
            const auto emitted = bridge_->emit(authority_, key, next.claim, direct, deadline);
            if (emitted.kind != cc::ClaimEmitKind::positive &&
                emitted.kind != cc::ClaimEmitKind::stale_discarded) { fail(CallbackFault::direct_unknown); return; }
        }
        fail();
    }
    void handle_cancel(const CF_CALLBACK_INFO* i, const CF_CALLBACK_PARAMETERS* p) noexcept {
        CallbackEntered entered(*this);
        if (!entered.entered || !bounded_increment(cancel_, cancel_cap)) { fail(CallbackFault::request_cap); return; }
        if (!exact_context(i)) { fail(CallbackFault::early_or_foreign); return; }
        if (!p ||
            p->ParamSize < offsetof(CF_CALLBACK_PARAMETERS, Cancel) +
                             offsetof(decltype(p->Cancel), FetchData) + sizeof(p->Cancel.FetchData) ||
            p->ParamSize > sizeof(CF_CALLBACK_PARAMETERS)) { fail(CallbackFault::cancel_shape); return; }
        cc::LedgerCancel reason{};
        if (p->Cancel.Flags == CF_CALLBACK_CANCEL_FLAG_NONE) reason = cc::LedgerCancel::unspecified;
        else if (p->Cancel.Flags == CF_CALLBACK_CANCEL_FLAG_IO_TIMEOUT) reason = cc::LedgerCancel::io_timeout;
        else if (p->Cancel.Flags == CF_CALLBACK_CANCEL_FLAG_IO_ABORTED) reason = cc::LedgerCancel::io_aborted;
        else { fail(CallbackFault::cancel_shape); return; }
        const cc::LedgerRequestKey key{key_bytes(i->TransferKey), key_bytes(i->RequestKey)};
        if (!bridge_->cancel(authority_, key, p->Cancel.FetchData.FileOffset.QuadPart,
                             p->Cancel.FetchData.Length.QuadPart, reason)) fail(CallbackFault::cancel_ledger);
    }
    static void CALLBACK fetch_callback(const CF_CALLBACK_INFO* i,
                                        const CF_CALLBACK_PARAMETERS* p) noexcept {
        StaticEntered lease;
        if(!lease.held) return; // independent sticky overflow, no pointer load
        CallbackEpoch* q=active_epoch_.load(std::memory_order_seq_cst);
        if(!q) return; // detached: no object access
        if(static_overflow_.load(std::memory_order_seq_cst)) {q->fail(CallbackFault::active_cap);return;}
        q->handle_fetch(i,p);
        // Lease retires only as the entire static callback returns.
    }
    static void CALLBACK cancel_callback(const CF_CALLBACK_INFO* i,
                                         const CF_CALLBACK_PARAMETERS* p) noexcept {
        StaticEntered lease;
        if(!lease.held) return;
        CallbackEpoch* q=active_epoch_.load(std::memory_order_seq_cst);
        if(!q) return;
        if(static_overflow_.load(std::memory_order_seq_cst)) {q->fail(CallbackFault::active_cap);return;}
        q->handle_cancel(i,p);
    }

    [[nodiscard]] bool quiet() noexcept {
        if (!live() || active_.load() != 0 || static_entries_.load(std::memory_order_seq_cst)!=0) return false;
        auto observation = bridge_->observe();
        if (observation.fatal || observation.disconnect_fenced || observation.uncertain != 0 ||
            observation.ledger.active != 0 || observation.ledger.outstanding_owners != 0 ||
            active_.load() != 0 || static_entries_.load(std::memory_order_seq_cst)!=0 || !live()) return false;
        std::size_t direct_known = 0;
        for (const auto& slot : direct_) {
            const auto state = slot.state.load(std::memory_order_acquire);
            if (state == 0) continue;
            if (state != 2 || slot.returned != S_OK) return false;
            ++direct_known;
        }
        return direct_known == positive_claims_.load() &&
               direct_known == observation.known_positive &&
               active_.load() == 0 && static_entries_.load(std::memory_order_seq_cst)==0 && live();
    }
    // Called only after the fixture's independent full hydrated survivor and
    // vault proof, no owned app reader and closed request ledger. A callback
    // during the disconnect can fence this fixture; no cleanup on that path.
    [[nodiscard]] bool disconnect() noexcept {
        if (!quiet() || !bridge_->fence_disconnect()) { fail(); return false; }
        phase_.store(Phase::disconnect_pending, std::memory_order_release);
        if (fatal_.load() || static_overflow_.load(std::memory_order_seq_cst) ||
            static_entries_.load(std::memory_order_seq_cst)!=0 || active_.load() != 0 ||
            !before_deadline()) { fail(); return false; }
        disconnect_attempted_ = true;
        disconnect_result_ = CfDisconnectSyncRoot(connection_);
        if (disconnect_result_ != S_OK) { fail(); return false; }
        disconnected_known_ = true;
        // A known disconnect result does not by itself prove already-entered
        // static callback functions have retired. FIRST detach the exact raw
        // pointer. With sequentially consistent reservation before every
        // pointer load, any reader which could have captured this epoch is
        // still counted until its entire callback returns. Later entrants can
        // only see null. Unknown or overflow retains the object and payloads.
        CallbackEpoch* expected=this;
        if(!active_epoch_.compare_exchange_strong(expected,nullptr,std::memory_order_seq_cst)) {
            fail();return false;
        }
        pointer_detached_=true;
        if(fatal_.load()||static_overflow_.load(std::memory_order_seq_cst)||
           static_entries_.load(std::memory_order_seq_cst)!=0||active_.load()!=0||
           !before_deadline()) {fail();return false;}
        if(!bridge_->retire_payloads(true,true)) {fail();return false;}
        payloads_released_ = true;
        phase_.store(Phase::disconnected, std::memory_order_release);
        return !fatal_.load();
    }
    [[nodiscard]] CallbackCounts observe() const noexcept {
        return {fetch_.load(),cancel_.load(),positive_claims_.load(),active_.load(),
                static_entries_.load(std::memory_order_seq_cst),static_overflow_.load(std::memory_order_seq_cst),
                fatal_.load(),connected_attempted_,connected_known_,
                disconnect_attempted_,disconnected_known_,pointer_detached_,payloads_released_,first_fault_.load()};
    }

    inline static std::atomic<CallbackEpoch*> active_epoch_{nullptr};
    inline static std::atomic<std::uint32_t> static_entries_{0};
    inline static std::atomic<bool> static_overflow_{false};
    inline static const CF_CALLBACK_REGISTRATION callbacks_[] = {
        {CF_CALLBACK_TYPE_FETCH_DATA, fetch_callback},
        {CF_CALLBACK_TYPE_CANCEL_FETCH_DATA, cancel_callback},
        CF_CALLBACK_REGISTRATION_END
    };
    const Clock::time_point deadline_;
    Root root_{};
    File file_{};
    CF_CONNECTION_KEY connection_{};
    HRESULT connect_result_{E_UNEXPECTED};
    HRESULT disconnect_result_{E_UNEXPECTED};
    cc::LedgerAuthority authority_{};
    std::unique_ptr<cc::EmitClaimBridge> bridge_{};
    std::array<DirectSlot, callback_cap> direct_{};
    std::atomic<bool> bridge_ready_{false};
    std::atomic<bool> fatal_{false};
    std::atomic<CallbackFault> first_fault_{CallbackFault::none};
    std::atomic<Phase> phase_{Phase::cold};
    std::atomic<std::uint32_t> active_{0},fetch_{0},cancel_{0},positive_claims_{0};
    bool connected_attempted_{},connected_known_{},disconnect_attempted_{},
         disconnected_known_{},pointer_detached_{},payloads_released_{};
};
} // namespace flitz::clean_local_cfapi_r0
