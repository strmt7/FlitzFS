// Original fixed synthetic Windows read-only cancellation fixture.
// Separate producer and observer processes; no CFAPI calls, mount, alias,
// user path, driver, product data, deletion, overwrite or publication.
#include "clean_native_cancel_fixture_win32.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <new>
#include <optional>
#include <span>
#include <string_view>

namespace f = flitzfs::clean_product::native_cancel_fixture;
namespace w = flitzfs::clean_product::native_cancel_fixture::win32;
namespace m = flitzfs::clean_product::native_cancel_model;
namespace st = flitz::standalone_cfapi;

namespace {
using w::need;
constexpr DWORD fixture_size = f::fixture_extent;
struct Stage {
    std::array<unsigned char, m::max_request> bytes{};
    DWORD extent{};
    f::Digest digest{};
};
struct Request {
    explicit Request(const f::PhaseSpec& spec) noexcept
        : phase(spec), file_slot(w::request_slots[static_cast<std::size_t>(spec.phase)]), event_slot(file_slot + 1U),
          final_slot(file_slot + 2U) {
        const auto base = static_cast<m::Tag>(static_cast<unsigned>(spec.phase) + 1U) * 16U;
        owners = {base + 1U, base + 2U, base + 3U, base + 4U, base + 5U};
        stage_tag = base + 6U;
    }
    const f::PhaseSpec phase;
    const std::size_t file_slot, event_slot, final_slot;
    m::Machine machine{};
    m::Owners owners{};
    m::Tag stage_tag{};
    OVERLAPPED* overlapped{};
    unsigned char* buffer{};
    Stage* stage{};
    bool pending_observed{}, body_verified{}, staged_once{}, stage_disposed{};
    bool final_named{}, native_cancel_attempted{}, direct_eof{};
    unsigned buffers_retired{}, overlapped_retired{};
};

// Process-lifetime quarantine, intentionally not a smart pointer/destructor.
// On unknown acquisition, request or close, no successor, no automatic
// cancellation/close/free of an outstanding request. The future isolated
// direct parent must observe the actual process terminal separately.
w::Context* context_owner = nullptr;
Request* request_owner = nullptr;

[[nodiscard]] m::Tick now() noexcept {
    return static_cast<m::Tick>(GetTickCount64());
}
[[nodiscard]] const char* phase_name(f::Phase phase) noexcept {
    switch (phase) {
    case f::Phase::a:
        return "A";
    case f::Phase::b:
        return "B";
    case f::Phase::c:
        return "C";
    case f::Phase::d:
        return "D";
    case f::Phase::e:
        return "E";
    }
    return "UNKNOWN";
}
[[nodiscard]] const char* terminal_name(m::Terminal terminal) noexcept {
    switch (terminal) {
    case m::Terminal::none:
        return "UNOBSERVED";
    case m::Terminal::no_request:
        return "NO_REQUEST";
    case m::Terminal::exact_body:
        return "EXACT_BODY_COUNT";
    case m::Terminal::exact_eof:
        return "EXACT_EOF";
    case m::Terminal::bad_shape:
        return "BAD_SHAPE";
    case m::Terminal::error:
        return "ERROR_TERMINAL";
    case m::Terminal::aborted:
        return "OPERATION_ABORTED";
    }
    return "UNKNOWN";
}
[[nodiscard]] const char* cancel_name(m::CancelReturn result) noexcept {
    switch (result) {
    case m::CancelReturn::none:
        return "NONE";
    case m::CancelReturn::accepted:
        return "ACCEPTED_REQUEST";
    case m::CancelReturn::not_found:
        return "NOT_FOUND";
    case m::CancelReturn::other_error:
        return "OTHER_ERROR";
    }
    return "UNKNOWN";
}
inline void unknown(w::Context& c, const char* why) {
    c.unknown = true;
    st::stop(why);
}
inline void model_need(w::Context& c, bool accepted, const char* why) {
    if (!accepted)
        unknown(c, why);
}
[[nodiscard]] bool native_owners(const w::Context& c, const Request& r) {
    return r.file_slot < c.raw.size() && r.event_slot < c.raw.size() && w::known_handle(c.raw[r.file_slot]) &&
           w::known_handle(c.raw[r.event_slot]) && c.raw[r.file_slot].value != c.raw[r.event_slot].value &&
           r.overlapped != nullptr && r.buffer != nullptr && r.overlapped->hEvent == c.raw[r.event_slot].value &&
           r.overlapped->Offset == r.phase.offset && r.overlapped->OffsetHigh == 0U && m::valid_owners(r.owners);
}

[[nodiscard]] f::Digest authored_body(w::Context& c) {
    need(f::generate(c.authored), "AUTHORED_EXTENT");
    const auto digest = st::sha(c.authored.data(), fixture_size);
    need(f::digest_text(digest, f::expected_body_sha), "AUTHORED_BODY_DIGEST");
    return digest;
}
[[nodiscard]] f::Expected producer(w::Context& c, const f::Digest& digest) {
    c.phase = "PRODUCER_ROOT";
    w::open_root(c, true);
    w::members(c, 0U, false);
    c.phase = "PRODUCER_WRITE";
    {
        w::Security security(c.caller.token, false);
        w::open_file(c, w::writer_slot, w::file_path, GENERIC_READ | GENERIC_WRITE | READ_CONTROL, 0U, CREATE_NEW,
                     FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, security.attributes());
    }
    const auto birth = w::file_mark(c, w::writer_slot, 0U, nullptr);
    const auto written = st::persist_new_held(w::handle(c, w::writer_slot), c.caller.token, birth, c.authored);
    const auto held = w::file_mark(c, w::writer_slot, fixture_size, nullptr);
    need(st::stable(held, written), "PRODUCER_FIRST_REPEAT");
    // A second same-held full read and explicit EOF, independently compared
    // to the original authored body and digest, not a second write.
    st::read_verified_held(w::handle(c, w::writer_slot), c.caller.token, held, c.cold, digest);
    need(c.cold == c.authored && st::stable(w::file_mark(c, w::writer_slot, fixture_size, nullptr), held),
         "PRODUCER_SECOND_REPEAT");
    need(w::close_raw(c, c.raw[w::writer_slot]), "PRODUCER_WRITER_CLOSE");

    c.phase = "PRODUCER_COLD";
    c.cold.fill(0U);
    w::open_file(c, w::cold_slot, w::file_path, GENERIC_READ | READ_CONTROL, FILE_SHARE_READ, OPEN_EXISTING,
                 FILE_FLAG_OPEN_REPARSE_POINT);
    const auto reopened = w::file_mark(c, w::cold_slot, fixture_size, nullptr);
    need(st::stable(reopened, held), "PRODUCER_COLD_MARK");
    st::read_verified_held(w::handle(c, w::cold_slot), c.caller.token, reopened, c.cold, digest);
    need(c.cold == c.authored && st::stable(w::file_mark(c, w::cold_slot, fixture_size, nullptr), reopened),
         "PRODUCER_COLD_BODY");
    need(w::close_raw(c, c.raw[w::cold_slot]), "PRODUCER_COLD_CLOSE");
    w::members(c, 1U, true);
    w::root_recheck(c, nullptr);
    const auto root = c.directories.back();
    f::Expected expected{};
    expected.authentication = c.caller.authentication;
    expected.volume = root.key.VolumeSerialNumber;
    expected.root = w::identity(root.key);
    expected.file = w::identity(reopened.key);
    expected.root_mark = w::convert(root.b);
    expected.file_mark = w::convert(reopened.b);
    expected.body_digest = digest;
    need(f::valid(expected) && root.key.VolumeSerialNumber == reopened.key.VolumeSerialNumber,
         "PRODUCER_EXPECTED_SHAPE");
    c.phase = "PRODUCER_RETIRE";
    const bool scope = w::close_scope(c);
    need(scope && !c.unknown && !c.request_possible && c.raw_closed == 7U &&
             c.finds[1].state == w::OwnerState::closed &&
             (c.finds[0].state == w::OwnerState::closed || c.finds[0].state == w::OwnerState::no_handle) &&
             (c.find_closed == 1U || c.find_closed == 2U),
         "PRODUCER_CLOSE_ROSTER");
    return expected;
}

inline void acquire(w::Context& c, Request& r, const f::Expected& expected) {
    model_need(c, r.machine.authorize_acquire(now()), "REQUEST_ACQUIRE_GATE");
    // All raw owner slots and the request context exist before the first
    // acquisition. Native buffer and OVERLAPPED are separate allocations,
    // kept in stable raw slots until known terminal/no-request retirement.
    r.overlapped = new (std::nothrow) OVERLAPPED{};
    r.buffer = new (std::nothrow) unsigned char[r.phase.requested]{};
    if (r.overlapped == nullptr || r.buffer == nullptr) {
        static_cast<void>(r.machine.attach(r.owners, false, now()));
        unknown(c, "REQUEST_MEMORY_ACQUIRE");
    }
    w::open_file(c, r.file_slot, w::file_path, GENERIC_READ | READ_CONTROL, FILE_SHARE_READ, OPEN_EXISTING,
                 FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_OVERLAPPED);
    static_cast<void>(w::file_mark(c, r.file_slot, fixture_size, &expected));
    w::open_event(c, r.event_slot);
    r.overlapped->Offset = r.phase.offset;
    r.overlapped->OffsetHigh = 0U;
    r.overlapped->hEvent = w::handle(c, r.event_slot);
    const bool exact = native_owners(c, r);
    model_need(c, r.machine.attach(r.owners, exact, now()), "REQUEST_ATTACH");
}
[[nodiscard]] m::ReadObservation get_result(w::Context& c, const Request& r, m::Signal signal) {
    if (!native_owners(c, r))
        unknown(c, "REQUEST_GOR_OWNER");
    DWORD transferred = 0xffffffffU;
    const BOOL success = GetOverlappedResult(w::handle(c, r.file_slot), r.overlapped, &transferred, FALSE);
    const DWORD error = success ? 0U : GetLastError();
    return f::result(success != FALSE, error, transferred, r.phase.mode, signal);
}
inline void submit_request(w::Context& c, Request& r) {
    if (!native_owners(c, r))
        unknown(c, "REQUEST_SUBMIT_OWNER");
    model_need(c, r.machine.begin(now()), "REQUEST_BEGIN");
    // From before this exact one call onwards, every unjoined failure
    // preserves all request owners. A failed/late/cancelled call never
    // permits a guessed CloseHandle or buffer reuse.
    c.request_possible = true;
    const BOOL success = ReadFile(w::handle(c, r.file_slot), r.buffer, r.phase.requested, nullptr, r.overlapped);
    const DWORD error = success ? 0U : GetLastError();
    const auto kind = f::submit(success != FALSE, error, r.phase.mode);
    m::ReadObservation observation{m::Result::unknown, 0U, m::Signal::not_observed};
    switch (kind) {
    case f::SubmitKind::immediate:
        observation = get_result(c, r, m::Signal::not_observed);
        if (observation.result == m::Result::pending)
            observation = {m::Result::unknown, 0U, m::Signal::not_observed};
        break;
    case f::SubmitKind::pending:
        r.pending_observed = true;
        observation = {m::Result::pending, 0U, m::Signal::not_observed};
        break;
    case f::SubmitKind::eof_terminal:
        // Documented asynchronous ReadFile immediate ERROR_HANDLE_EOF at
        // the exact EOF geometry is a terminal observation, no buffer
        // credit. Do not query a never-pending OVERLAPPED by guessing.
        r.direct_eof = true;
        observation = {m::Result::eof, 0U, m::Signal::not_observed};
        break;
    case f::SubmitKind::unknown:
        break;
    }
    model_need(c, r.machine.submit_return(r.owners, now(), observation), "REQUEST_SUBMIT_RETURN");
    if (r.machine.receipt().state == m::State::terminal)
        c.request_possible = false;
}
inline void issue_cancellation(w::Context& c, Request& r) {
    if (!native_owners(c, r) || r.native_cancel_attempted)
        unknown(c, "REQUEST_CANCEL_OWNER");
    model_need(c, r.machine.issue_cancel(r.owners, now()), "REQUEST_CANCEL_GATE");
    // No all-I/O/null cancellation, no second attempt or fallback. This
    // does not join completion, even if the request was accepted.
    r.native_cancel_attempted = true;
    const BOOL success = CancelIoEx(w::handle(c, r.file_slot), r.overlapped);
    const DWORD error = success ? 0U : GetLastError();
    model_need(c, r.machine.cancel_return(r.owners, now(), f::cancel_result(success != FALSE, error)),
               "REQUEST_CANCEL_RETURN");
}
inline void drain(w::Context& c, Request& r) {
    if (r.machine.receipt().state != m::State::pending)
        return;
    if (r.phase.pending_cancel) {
        model_need(c, r.machine.cancel(now()), "REQUEST_USER_CANCEL");
        issue_cancellation(c, r);
    }
    for (unsigned round = 0U; round < 32U && r.machine.receipt().state == m::State::pending; ++round) {
        model_need(c, r.machine.advance(now()), "REQUEST_DRAIN_CLOCK");
        if (r.machine.receipt().deadline_sticky && !r.native_cancel_attempted)
            issue_cancellation(c, r);
        if (!native_owners(c, r))
            unknown(c, "REQUEST_WAIT_OWNER");
        const auto first = f::signal(WaitForSingleObject(w::handle(c, r.event_slot), 200U));
        if (first == m::Signal::unknown)
            unknown(c, "REQUEST_WAIT_UNKNOWN");
        auto observation = get_result(c, r, first);
        if (observation.result == m::Result::unknown) {
            static_cast<void>(r.machine.poll(r.owners, now(), observation));
            unknown(c, "REQUEST_GOR_UNKNOWN");
        }
        if (observation.result != m::Result::pending && first == m::Signal::not_signaled) {
            // Terminal GOR observed after a wait timeout is admitted only
            // when the same manual-reset event is freshly observed signaled.
            if (!native_owners(c, r))
                unknown(c, "REQUEST_FRESH_WAIT_OWNER");
            const auto joined = f::signal(WaitForSingleObject(w::handle(c, r.event_slot), 0U));
            if (joined != m::Signal::signaled)
                unknown(c, "REQUEST_SIGNAL_UNJOINED");
            observation.signal = joined;
        }
        model_need(c, r.machine.poll(r.owners, now(), observation), "REQUEST_POLL_RETURN");
        if (r.machine.receipt().state == m::State::terminal) {
            c.request_possible = false;
            return;
        }
        if (first == m::Signal::signaled) {
            // A signaled event plus IO_INCOMPLETE remains outstanding. Do
            // not reset it or busy-spin; finite cadence within model grace.
            Sleep(10U);
        }
    }
    if (r.machine.receipt().state != m::State::terminal)
        unknown(c, "REQUEST_DRAIN_CAP");
}
inline void dispose_stage(Request& r) noexcept {
    if (r.stage != nullptr) {
        Stage* old = r.stage;
        r.stage = nullptr;
        delete old;
        r.stage_disposed = true;
    }
}
inline void verify_and_stage(w::Context& c, Request& r) {
    const auto& receipt = r.machine.receipt();
    need(receipt.state == m::State::terminal && !c.request_possible, "REQUEST_STAGE_TERMINAL");
    if (r.phase.pending_cancel || receipt.cancel_sticky || receipt.deadline_sticky ||
        !m::good_terminal(receipt.terminal))
        return;
    // Only the two normal body phases and exact EOF may read/credit the
    // private I/O buffer. E never reads it, even after a late success.
    const DWORD extent = r.phase.mode == m::Mode::body ? r.phase.requested : 0U;
    if (extent != 0U)
        need(std::memcmp(r.buffer, c.authored.data() + r.phase.offset, extent) == 0, "REQUEST_BODY_EXPECTED");
    const auto digest = st::sha(extent ? r.buffer : nullptr, extent);
    need(f::digest_text(digest, r.phase.expected_sha), "REQUEST_RANGE_DIGEST");
    r.body_verified = true;
    r.stage = new (std::nothrow) Stage{};
    need(r.stage != nullptr, "REQUEST_STAGE_ACQUIRE");
    r.stage->extent = extent;
    r.stage->digest = digest;
    if (extent != 0U)
        std::memcpy(r.stage->bytes.data(), r.buffer, extent);
    need(st::sha(extent ? r.stage->bytes.data() : nullptr, extent) == digest, "REQUEST_STAGE_REPEAT");
    const bool staged = r.machine.stage(r.owners, r.stage_tag, extent, true, now());
    if (!staged) {
        dispose_stage(r);
        st::stop("REQUEST_STAGE_VETO");
    }
    r.staged_once = true;
}
inline void retire_request(w::Context& c, Request& r) {
    need(!c.request_possible && r.machine.receipt().state == m::State::terminal && native_owners(c, r),
         "REQUEST_RETIRE_TERMINAL");
    // Each observed owner retirement is one actual action. Stop the
    // entire local retirement sequence on the first unknown close;
    // all still-owned raw and memory slots remain quarantined, no retry.
    const bool event = w::close_raw(c, c.raw[r.event_slot]);
    const bool event_recorded = r.machine.retire(r.owners, m::Resource::event, event, now());
    if (!event)
        unknown(c, "REQUEST_RETIRE_EVENT_UNKNOWN");
    model_need(c, event_recorded, "REQUEST_RETIRE_EVENT");
    auto* ov = r.overlapped;
    r.overlapped = nullptr;
    delete ov;
    ++r.overlapped_retired;
    model_need(c, r.machine.retire(r.owners, m::Resource::overlapped, true, now()), "REQUEST_RETIRE_OV");
    auto* buffer = r.buffer;
    r.buffer = nullptr;
    delete[] buffer;
    ++r.buffers_retired;
    model_need(c, r.machine.retire(r.owners, m::Resource::buffer, true, now()), "REQUEST_RETIRE_BUFFER");
    const bool file = w::close_raw(c, c.raw[r.file_slot]);
    const bool file_recorded = r.machine.retire(r.owners, m::Resource::file, file, now());
    if (!file)
        unknown(c, "REQUEST_RETIRE_FILE_UNKNOWN");
    model_need(c, file_recorded, "REQUEST_RETIRE_FILE");
    if (r.machine.receipt().retire_known != m::all_retired)
        unknown(c, "REQUEST_RETIRE_UNKNOWN");
}
inline void final_named(w::Context& c, Request& r, const f::Expected& expected, std::size_t find_slot) {
    need(!c.unknown && !c.request_possible && r.machine.receipt().state == m::State::retired, "REQUEST_FINAL_GATE");
    w::open_file(c, r.final_slot, w::file_path, FILE_READ_ATTRIBUTES | READ_CONTROL, FILE_SHARE_READ, OPEN_EXISTING,
                 FILE_FLAG_OPEN_REPARSE_POINT);
    // Metadata-only separately owned re-observation. No ReadFile, no
    // borrowed prior read handle, no new data or snapshot authority.
    static_cast<void>(w::file_mark(c, r.final_slot, fixture_size, &expected));
    need(w::close_raw(c, c.raw[r.final_slot]), "REQUEST_FINAL_CLOSE");
    w::members(c, find_slot, true);
    w::root_recheck(c, &expected);
    r.final_named = true;
}
inline void report_phase(const Request& r) {
    const auto receipt = r.machine.receipt();
    need(std::printf("FLITZ_NATIVE_CANCEL_PHASE_R1 phase=%s pending_observed=%u direct_eof=%u cancel_calls=%u "
                     "cancel_return=%s terminal=%s range_verified=%u staged_once=%u stage_invalidated=%u "
                     "stage_disposed=%u retire_attempts=%u retire_known=%u final_named=%u eligibility=%u "
                     "deadline_sticky=%u late_terminal=%u polls=%u publication=NO\n",
                     phase_name(r.phase.phase), r.pending_observed ? 1U : 0U, r.direct_eof ? 1U : 0U,
                     r.native_cancel_attempted ? 1U : 0U, cancel_name(receipt.cancel_result),
                     terminal_name(receipt.terminal), r.body_verified ? 1U : 0U, r.staged_once ? 1U : 0U,
                     receipt.stage_invalidated ? 1U : 0U, r.stage_disposed ? 1U : 0U,
                     static_cast<unsigned>(receipt.retire_attempts), static_cast<unsigned>(receipt.retire_known),
                     r.final_named ? 1U : 0U, receipt.publication_eligible ? 1U : 0U, receipt.deadline_sticky ? 1U : 0U,
                     receipt.late_terminal ? 1U : 0U, static_cast<unsigned>(receipt.polls)) > 0,
         "FIXTURE_PHASE_PRINT");
}
struct PhaseResult {
    bool pending{}, cancel_attempted{}, eligible{};
    m::Terminal terminal{m::Terminal::none};
    m::CancelReturn cancel{m::CancelReturn::none};
};
[[nodiscard]] PhaseResult read_phase(w::Context& c, const f::Expected& expected, const f::PhaseSpec& spec,
                                     std::size_t find_slot) {
    need(request_owner == nullptr && !c.unknown && !c.request_possible && !spec.pre_cancel, "REQUEST_PROCESS_SLOT");
    request_owner = new (std::nothrow) Request(spec);
    need(request_owner != nullptr, "REQUEST_CONTEXT_ACQUIRE");
    auto& r = *request_owner;
    c.phase = phase_name(spec.phase);
    model_need(c, r.machine.prepare(f::plan(spec, now())), "REQUEST_PLAN");
    acquire(c, r, expected);
    submit_request(c, r);
    drain(c, r);
    need(r.machine.receipt().state == m::State::terminal && !c.request_possible, "REQUEST_TERMINAL");
    verify_and_stage(c, r);
    if (spec.late_cancel && !r.machine.receipt().cancel_sticky) {
        model_need(c, r.machine.cancel(now()), "REQUEST_LATE_CANCEL");
        // This is a logical policy veto on a known terminal result. D had
        // a real private stage, E immediate never had one. No OS cancel.
        dispose_stage(r);
    }
    retire_request(c, r);
    final_named(c, r, expected, find_slot);
    const auto tag = r.machine.receipt().staged ? r.stage_tag : 0U;
    const bool eligible = r.machine.finish(now(), tag, r.final_named, true);
    const auto receipt = r.machine.receipt();
    if (r.stage != nullptr)
        dispose_stage(r);
    const bool positive = spec.phase == f::Phase::a || spec.phase == f::Phase::b;
    const bool normal_body = spec.phase == f::Phase::a || spec.phase == f::Phase::d;
    if (positive || normal_body) {
        need(receipt.terminal == (spec.phase == f::Phase::b ? m::Terminal::exact_eof : m::Terminal::exact_body) &&
                 r.body_verified && r.staged_once && r.stage_disposed && !receipt.deadline_sticky &&
                 !r.native_cancel_attempted && receipt.cancel_calls == 0U && receipt.cancel_returns == 0U,
             "REQUEST_NORMAL_RECEIPT");
    }
    if (positive) {
        need(eligible && receipt.state == m::State::complete && receipt.publication_eligible &&
                 !receipt.cancel_sticky && !receipt.stage_invalidated,
             "REQUEST_POSITIVE_ELIGIBILITY");
    } else {
        need(!eligible && receipt.state == m::State::refused && !receipt.publication_eligible &&
                 receipt.cancel_sticky && (spec.phase == f::Phase::e || !receipt.deadline_sticky),
             "REQUEST_CANCEL_VETO");
        if (spec.phase == f::Phase::d)
            need(receipt.stage_invalidated && !r.native_cancel_attempted, "REQUEST_D_VETO");
        if (spec.phase == f::Phase::e) {
            need(!r.body_verified && !r.staged_once && !r.stage_disposed && !receipt.stage_invalidated,
                 "REQUEST_E_NO_STAGE");
            if (r.pending_observed) {
                need(r.native_cancel_attempted && receipt.cancel_calls == 1U && receipt.cancel_returns == 1U &&
                         receipt.cancel_result != m::CancelReturn::none && receipt.late_terminal &&
                         (receipt.terminal == m::Terminal::exact_body || receipt.terminal == m::Terminal::aborted),
                     "REQUEST_E_PENDING_TERMINAL");
            } else {
                need(!r.native_cancel_attempted && receipt.cancel_calls == 0U && receipt.cancel_returns == 0U &&
                         receipt.cancel_result == m::CancelReturn::none && receipt.terminal == m::Terminal::exact_body,
                     "REQUEST_E_IMMEDIATE_TERMINAL");
            }
        }
    }
    need(receipt.retire_attempts == 4U && receipt.retire_known == m::all_retired && r.final_named &&
             r.buffers_retired == 1U && r.overlapped_retired == 1U && !c.unknown && r.buffer == nullptr &&
             r.overlapped == nullptr && r.stage == nullptr,
         "REQUEST_FINAL_ROSTER");
    report_phase(r);
    const PhaseResult result{r.pending_observed, r.native_cancel_attempted, eligible, receipt.terminal,
                             receipt.cancel_result};
    Request* old = request_owner;
    request_owner = nullptr;
    delete old;
    return result;
}
inline void early_cancel() {
    // No native file/event/read/cancel API, no request memory owner.
    m::Machine machine;
    need(machine.prepare(f::plan(f::phases[2], now())), "EARLY_PLAN");
    need(!machine.cancel(now()), "EARLY_CANCEL_RESULT");
    const auto r = machine.receipt();
    need(r.state == m::State::refused && r.cancel_sticky && r.acquisitions == 0U && r.submissions == 0U &&
             r.cancel_calls == 0U && r.retire_attempts == 0U && !r.publication_eligible && !r.deadline_sticky &&
             r.reason == m::Reason::user_cancel,
         "EARLY_CANCEL_RECEIPT");
    need(std::printf("FLITZ_NATIVE_CANCEL_PHASE_R1 phase=C pending_observed=0 direct_eof=0 cancel_calls=0 "
                     "cancel_return=NONE terminal=NO_REQUEST range_verified=0 staged_once=0 stage_invalidated=0 "
                     "stage_disposed=0 retire_attempts=0 retire_known=0 final_named=0 eligibility=0 deadline_sticky=0 "
                     "late_terminal=0 polls=0 publication=NO\n") > 0,
         "FIXTURE_EARLY_PRINT");
}
[[nodiscard]] bool observer(w::Context& c, const f::Expected& expected, const f::Digest& digest) {
    c.phase = "OBSERVER_ROOT";
    need(expected.authentication == c.caller.authentication && expected.body_digest == digest && f::valid(expected),
         "OBSERVER_EXTERNAL_EXPECTED");
    w::open_root(c, false);
    w::root_recheck(c, &expected);
    w::members(c, 0U, true);
    const auto a = read_phase(c, expected, f::phases[0], 1U);
    const auto b = read_phase(c, expected, f::phases[1], 2U);
    c.phase = "C";
    early_cancel();
    const auto d = read_phase(c, expected, f::phases[3], 3U);
    const auto e = read_phase(c, expected, f::phases[4], 4U);
    c.phase = "OBSERVER_RETIRE";
    need(a.eligible && b.eligible && !d.eligible && !e.eligible && !a.cancel_attempted && !b.cancel_attempted &&
             !d.cancel_attempted && e.cancel_attempted == e.pending,
         "OBSERVER_PHASE_ROSTER");
    w::root_recheck(c, &expected);
    const bool scope = w::close_scope(c);
    need(scope && !c.unknown && !c.request_possible && request_owner == nullptr && c.raw_closed == 17U &&
             c.find_closed == 5U,
         "OBSERVER_CLOSE_ROSTER");
    need(std::printf("FLITZ_NATIVE_CANCEL_OBSERVER_R1 PASS phases=5 normal_eligible=2 early_veto=1 late_veto=2 "
                     "regular_pending_E=%u actual_cancel_E=%u cancel_return_E=%s terminal_E=%s "
                     "request_files=4 request_events=4 overlap_retired=4 buffers_retired=4 final_named=4 "
                     "raw_known_close=17 find_known_close=5 unknown=0 publication=NO forced_pending=NO "
                     "mount=NO cfapi=NO alias=NO owner_data=NO product=NO\n",
                     e.pending ? 1U : 0U, e.cancel_attempted ? 1U : 0U, cancel_name(e.cancel),
                     terminal_name(e.terminal)) > 0,
         "FIXTURE_OBSERVER_PRINT");
    return true;
}

[[nodiscard]] std::optional<f::Expected> private_argument(const wchar_t* value) noexcept {
    if (value == nullptr)
        return std::nullopt;
    f::TokenText text{};
    for (std::size_t i = 0; i < f::token_extent; ++i) {
        const auto c = value[i];
        if (c == L'\0' || c > 0x7f)
            return std::nullopt;
        text[i] = static_cast<char>(c);
    }
    if (value[f::token_extent] != L'\0')
        return std::nullopt;
    return f::decode(std::string_view(text.data(), f::token_extent));
}
inline void retain_or_retire_failure(w::Context& c) noexcept {
    // Unknown request, acquisition or close is process-lifetime quarantine.
    // Known no-request failures may retire independently owned slots once;
    // do not manufacture model, terminal, durability or publication evidence.
    if (c.unknown || c.request_possible)
        return;
    if (request_owner != nullptr) {
        auto& r = *request_owner;
        if (r.event_slot < c.raw.size() && w::known_handle(c.raw[r.event_slot]) &&
            !w::close_raw(c, c.raw[r.event_slot]))
            return;
        dispose_stage(r);
        if (r.overlapped != nullptr) {
            auto* ov = r.overlapped;
            r.overlapped = nullptr;
            delete ov;
        }
        if (r.buffer != nullptr) {
            auto* buffer = r.buffer;
            r.buffer = nullptr;
            delete[] buffer;
        }
        if (r.file_slot < c.raw.size() && w::known_handle(c.raw[r.file_slot]) && !w::close_raw(c, c.raw[r.file_slot]))
            return;
        Request* old = request_owner;
        request_owner = nullptr;
        delete old;
    }
    w::retire_known_failure(c);
}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    const bool producing = argc == 2 && std::wcscmp(argv[1], L"--produce") == 0;
    const bool observing = argc == 3 && std::wcscmp(argv[1], L"--observe") == 0;
    const auto expected = observing ? private_argument(argv[2]) : std::optional<f::Expected>{};
    if ((!producing && !observing) || (observing && !expected.has_value()) || context_owner != nullptr) {
        std::printf("FLITZ_NATIVE_CANCEL_FIXTURE_R1 HOLD phase=ARGS class=ARGUMENT unknown=0 successor=NO\n");
        return 78;
    }
    context_owner = new (std::nothrow) w::Context{};
    if (context_owner == nullptr) {
        std::printf("FLITZ_NATIVE_CANCEL_FIXTURE_R1 HOLD phase=INIT class=RESERVE unknown=0 successor=NO\n");
        return 78;
    }
    auto& c = *context_owner;
    try {
        c.phase = "CALLER";
        w::caller(c);
        c.phase = "AUTHORED";
        const auto digest = authored_body(c);
        if (producing) {
            const auto retained = producer(c, digest);
            const auto token = f::encode(retained);
            need(token.has_value(), "PRODUCER_TOKEN");
            // This line is private to the future qualified parent. It
            // contains only synthetic fixture identity expectations, no
            // pathname/raw SID/SID digest/handle/body or customer data. Never relay
            // it to public logs. The parent must admit the exact grammar.
            need(std::printf("FLITZ_NATIVE_CANCEL_PRIVATE_TOKEN_R1 %s\n", token->data()) > 0,
                 "FIXTURE_PRIVATE_TOKEN_PRINT");
            need(std::printf("FLITZ_NATIVE_CANCEL_PRODUCER_R1 PASS bytes=131073 same_held_readbacks=2 cold=1 "
                             "flush=1 raw_known_close=7 find_known_close=%u token_bytes=294 "
                             "publication=NO mount=NO cfapi=NO alias=NO owner_data=NO product=NO\n",
                             c.find_closed) > 0,
                 "FIXTURE_PRODUCER_PRINT");
        } else {
            need(observer(c, *expected, digest), "OBSERVER_RESULT");
        }
        need(std::fflush(stdout) == 0, "FIXTURE_OUTPUT");
        w::Context* old = context_owner;
        context_owner = nullptr;
        delete old;
        return 0;
    } catch (const st::Failure& failure) {
        // Original donor helper close/free uncertainty is sticky. Do not
        // infer a known local retirement merely from this exception.
        if (failure.phase != nullptr &&
            (std::strcmp(failure.phase, "HASH_CLOSE") == 0 || std::strcmp(failure.phase, "HASH_OPEN") == 0 ||
             std::strcmp(failure.phase, "ACL_READ") == 0 || std::strcmp(failure.phase, "ACL_FREE") == 0))
            c.unknown = true;
        retain_or_retire_failure(c);
        std::printf("FLITZ_NATIVE_CANCEL_FIXTURE_R1 HOLD phase=%s class=WIN32 code=%08lX "
                    "unknown=%u request_possible=%u raw_known_close=%u find_known_close=%u successor=NO\n",
                    c.phase, static_cast<unsigned long>(failure.code), c.unknown ? 1U : 0U,
                    c.request_possible ? 1U : 0U, c.raw_closed, c.find_closed);
    } catch (...) {
        c.unknown = true;
        // Unexpected exception cannot prove which native return occurred.
        std::printf("FLITZ_NATIVE_CANCEL_FIXTURE_R1 HOLD phase=%s class=UNEXPECTED code=NONE "
                    "unknown=1 request_possible=%u raw_known_close=%u find_known_close=%u successor=NO\n",
                    c.phase, c.request_possible ? 1U : 0U, c.raw_closed, c.find_closed);
    }
    // Never delete/close a quarantined request or retry a failed operation.
    // Known child exit is not per-owner native retirement proof.
    return 78;
}
