// Original integrated clean-file UI fixture. This memory backend exercises real
// clean core/commit bytes only. Witness booleans are explicitly invented test
// premises (no file flush, close, NTFS, process, UI toolkit or native authority).
#include "p1_clean_file_ui_presenter.hpp"
#include "clean_generation_recovery.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace p = flitzfs::clean_product;
namespace ui = p::ui;
namespace cg = p::cg;
namespace rec = cg::recovery;

namespace {
void require(bool condition) {
    if (!condition) {
        throw std::runtime_error("clean UI fixture failure");
    }
}
enum class Kind : std::uint8_t { empty, file, bundle };
struct Bundle {
    cg::Generation generation;
    rec::Commit commit;
};
static_assert(std::is_nothrow_move_constructible_v<Bundle>);
static_assert(std::is_nothrow_move_assignable_v<cg::Bytes>);
struct Entry {
    Kind kind{Kind::empty};
    cg::Bytes file{};
    std::optional<Bundle> bundle{};
};
[[nodiscard]] rec::Witness invented_memory_witness(cg::View body) {
    // Rec::issue checks the exact bytes/geometry and its represented premises.
    // Only the private in-memory fixture supplies these invented true values.
    return {body.size(), cg::sha256(body), true, true, true, true, true, true};
}
[[nodiscard]] cg::Bytes full(const cg::Reader& reader) {
    cg::Bytes out;
    out.reserve(reader.size());
    for (std::size_t offset = 0; offset < reader.size();) {
        const auto count = std::min(cg::chunk_bytes, reader.size() - offset);
        const auto part = p::read_range(reader, offset, count);
        require(part.size() == count);
        out.insert(out.end(), part.begin(), part.end());
        offset += count;
    }
    require(out.size() == reader.size());
    return out;
}
[[nodiscard]] cg::Bytes checked(const Bundle& bundle, const cg::Digest& external_expected) {
    const auto record = rec::decode(bundle.commit.body, external_expected);
    cg::need(record.generation == 1U && record.previous_commit == cg::Digest{} &&
             record.previous_manifest == cg::Digest{}, "UI_FIXTURE_PROFILE");
    const auto& gen = bundle.generation;
    cg::need(gen.manifest.size() == record.manifest_extent &&
             gen.payload.size() == record.payload_extent &&
             cg::sha256(gen.manifest) == record.manifest_sha &&
             cg::sha256(gen.payload) == record.payload_sha, "UI_FIXTURE_BODY");
    const auto reader = p::open_candidate(gen.manifest, gen.payload,
                                          {1U, record.manifest_sha, cg::Digest{}});
    cg::need(reader.size() == record.logical, "UI_FIXTURE_LOGICAL");
    return full(reader);
}
class MemoryFixture {
public:
    void seed(ui::FixtureSlot id, const cg::Bytes& body) {
        require(ui::valid_slot(id) && at(id).kind == Kind::empty &&
                body.size() <= cg::max_logical);
        at(id).file = body;
        at(id).kind = Kind::file;
    }
    [[nodiscard]] const Entry& see(ui::FixtureSlot id) const {
        require(ui::valid_slot(id));
        return rows_[static_cast<std::size_t>(id - 1U)];
    }
    // Own invented copies only; never mutates the selected original bundle.
    void corrupt_copy(ui::FixtureSlot origin, ui::FixtureSlot target, unsigned which) {
        require(ui::valid_slot(origin) && ui::valid_slot(target) && origin != target &&
                at(target).kind == Kind::empty && see(origin).kind == Kind::bundle);
        auto copy = *see(origin).bundle;
        switch (which) {
            case 0U: copy.commit.body[0] ^= 1U; break;
            case 1U: copy.generation.manifest[0] ^= 1U; break;
            case 2U:
                require(!copy.generation.payload.empty());
                copy.generation.payload[0] ^= 1U; break;
            default: throw std::runtime_error("bad corruption selector");
        }
        at(target).bundle.emplace(std::move(copy));
        at(target).kind = Kind::bundle;
    }
    [[nodiscard]] ui::Completion execute(const ui::Dispatch& d) noexcept {
        if (!ui::exact_dispatch(d)) {
            return refused(d, ui::Refusal::bad_request);
        }
        try {
            const auto& input = see(d.input);
            if (d.action == ui::Action::create) {
                if (input.kind != Kind::file) {
                    return refused(d, ui::Refusal::input_missing);
                }
                if (see(d.target).kind != Kind::empty) {
                    return refused(d, ui::Refusal::target_present);
                }
                // Prepare and fully reopen with both exact bodies before a
                // single no-replace memory publication. No existing entry is
                // mutated on any failure.
                const cg::Digest zero{};
                auto gen = p::build_candidate(input.file, 1U, zero);
                const auto commit = rec::issue(gen, 1U, zero, zero,
                                               invented_memory_witness(gen.manifest),
                                               invented_memory_witness(gen.payload));
                Bundle bundle{std::move(gen), commit};
                require(checked(bundle, commit.sha) == input.file);
                const auto logical = input.file.size();
                at(d.target).bundle.emplace(std::move(bundle));
                at(d.target).kind = Kind::bundle;
                return completed(d, logical, commit.sha, true);
            }
            if (input.kind != Kind::bundle || !input.bundle) {
                return refused(d, ui::Refusal::input_missing);
            }
            if (d.action == ui::Action::restore && see(d.target).kind != Kind::empty) {
                return refused(d, ui::Refusal::target_present);
            }
            // Explicit expected commit is supplied by the caller, never
            // extracted from the possibly altered bundle storage.
            auto bytes = checked(*input.bundle, d.expected);
            const auto logical = bytes.size();
            if (d.action == ui::Action::restore) {
                at(d.target).file = std::move(bytes);
                at(d.target).kind = Kind::file;
            }
            return completed(d, logical, d.expected, d.action == ui::Action::restore);
        } catch (const std::invalid_argument&) {
            return refused(d, ui::Refusal::invalid_bundle);
        } catch (...) {
            return {d.ticket, d.action, ui::Settlement::unknown, ui::Refusal::none,
                    0U, {}, false, false, false};
        }
    }

private:
    [[nodiscard]] Entry& at(ui::FixtureSlot id) {
        require(ui::valid_slot(id));
        return rows_[static_cast<std::size_t>(id - 1U)];
    }
    [[nodiscard]] static ui::Completion completed(const ui::Dispatch& d,
                                                  std::size_t logical,
                                                  const cg::Digest& expected,
                                                  bool published) noexcept {
        return {d.ticket, d.action, ui::Settlement::complete_known, ui::Refusal::none,
                logical, expected, true, true, published};
    }
    [[nodiscard]] static ui::Completion refused(const ui::Dispatch& d,
                                                ui::Refusal reason) noexcept {
        return {d.ticket, d.action, ui::Settlement::refuse_known, reason,
                0U, {}, true, true, false};
    }
    std::array<Entry, ui::slot_count> rows_{};
};
// Recreate the prior original deterministic three-chunk recovery fixture. The
// independently pinned commit digest/geometry is from the exact maintained
// recovery KAT, not produced or guessed from the presenter result.
[[nodiscard]] cg::Bytes known_source() {
    cg::Bytes body(2U * cg::chunk_bytes + 4101U, 0U);
    for (std::size_t i = 0; i < cg::chunk_bytes; ++i) {
        body[i] = static_cast<cg::Byte>(1U + i % 7U);
    }
    std::uint32_t x = 0x9e3779b9U;
    for (std::size_t i = cg::chunk_bytes; i < 2U * cg::chunk_bytes; ++i) {
        x ^= x << 13U;
        x ^= x >> 17U;
        x ^= x << 5U;
        body[i] = static_cast<cg::Byte>(x & 255U);
    }
    constexpr std::array<cg::Byte, 5U> tail{9U, 0U, 9U, 0U, 0U};
    std::copy(tail.begin(), tail.end(), body.end() - 5);
    return body;
}
constexpr std::string_view expected_text =
    "1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026";
[[nodiscard]] ui::Dispatch start(ui::Presenter& presenter, const ui::Request& request) {
    const auto dispatch = presenter.begin(request);
    require(dispatch.has_value() && presenter.view().state == ui::State::running &&
            !presenter.view().controls_enabled && presenter.view().ticket == dispatch->ticket);
    require(!presenter.begin(request));  // exact concurrent/reentrant refusal
    return *dispatch;
}
void assert_non_native(const ui::View& view) {
    require(view.portable_fixture_only && view.physical_durability_unassessed &&
            !view.native_run && !view.mounted_volume && !view.store);
}
void finish(ui::Presenter& presenter, MemoryFixture& memory, const ui::Request& request,
            ui::State expected_state, ui::Refusal reason = ui::Refusal::none) {
    const auto d = start(presenter, request);
    const auto expected_running_text = request.action == ui::Action::create ? "Creating bundle..." :
        request.action == ui::Action::verify ? "Verifying against expected commit digest..." :
        "Restoring to a new file...";
    require(ui::status_text(presenter.view()) == expected_running_text);
    const auto result = memory.execute(d);
    require(presenter.finish(result) == ui::Join::accepted &&
            presenter.view().state == expected_state && presenter.view().refusal == reason &&
            presenter.view().controls_enabled && presenter.view().ticket == d.ticket);
    require(presenter.finish(result) == ui::Join::ignored);  // second settlement refused
    assert_non_native(presenter.view());
}
}  // namespace

int main() {
    try {
        MemoryFixture memory;
        ui::Presenter presenter;
        const auto source = known_source();
        const auto expected = ui::parse_expected(expected_text);
        require(expected && source.size() == 135173U);
        require(presenter.view().state == ui::State::ready &&
                ui::status_text(presenter.view()) ==
                    "Choose Create bundle, Verify bundle or Restore new file.");
        memory.seed(1U, source);
        const ui::Request create{ui::Action::create, 1U, 2U, {}};
        const auto d = start(presenter, create);
        require(ui::status_text(presenter.view()) == "Creating bundle...");
        const auto made = memory.execute(d);
        require(made.logical == source.size() && made.expected == *expected);
        auto stale = made;
        ++stale.ticket;
        require(presenter.finish(stale) == ui::Join::ignored &&
                presenter.view().state == ui::State::running);
        require(presenter.finish(made) == ui::Join::accepted &&
                presenter.view().state == ui::State::created &&
                presenter.view().logical == source.size() &&
                presenter.view().expected == *expected &&
                ui::status_text(presenter.view()) ==
                    "Fixture bundle created. Save the expected commit digest separately.");
        require(presenter.finish(made) == ui::Join::ignored);
        assert_non_native(presenter.view());
        require(memory.see(1U).file == source && memory.see(2U).kind == Kind::bundle);
        const auto& b = *memory.see(2U).bundle;
        const auto record = rec::decode(b.commit.body, *expected);
        require(record.logical == 135173U && record.manifest_extent == 416U &&
                record.payload_extent == 65829U && b.commit.sha == *expected);
        const auto expected_manifest = ui::parse_expected(
            "ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501");
        const auto expected_payload = ui::parse_expected(
            "a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe");
        require(expected_manifest && expected_payload && record.manifest_sha == *expected_manifest &&
                record.payload_sha == *expected_payload);
        // No implicit trust of the just-created digest; the user must enter it.
        require(!presenter.begin({ui::Action::verify, 2U, 0U, {}}));
        finish(presenter, memory, {ui::Action::verify, 2U, 0U, expected_text},
               ui::State::verified);
        require(ui::status_text(presenter.view()) ==
                "Fixture bundle verified against the supplied digest.");
        finish(presenter, memory, {ui::Action::restore, 2U, 3U, expected_text},
               ui::State::restored);
        require(ui::status_text(presenter.view()) ==
                "Fixture bytes restored to a new file. Existing file not replaced.");
        require(memory.see(3U).file == source && memory.see(1U).file == source &&
                memory.see(2U).bundle->commit.sha == *expected);

        std::size_t refused = 0U;
        const auto decline = [&](const ui::Request& request, ui::Refusal reason) {
            finish(presenter, memory, request, ui::State::refused, reason);
            require(presenter.view().logical == 0U &&
                    presenter.view().expected == cg::Digest{});
            ++refused;
        };
        decline(create, ui::Refusal::target_present);
        decline({ui::Action::restore, 2U, 3U, expected_text}, ui::Refusal::target_present);
        decline({ui::Action::restore, 2U, 1U, expected_text}, ui::Refusal::target_present);
        decline({ui::Action::create, 2U, 7U, {}}, ui::Refusal::input_missing);
        decline({ui::Action::verify, 1U, 0U, expected_text}, ui::Refusal::input_missing);
        decline({ui::Action::verify, 7U, 0U, expected_text}, ui::Refusal::input_missing);
        auto wrong = std::string(expected_text);
        wrong[0] = '2';
        decline({ui::Action::verify, 2U, 0U, wrong}, ui::Refusal::invalid_bundle);
        decline({ui::Action::restore, 2U, 7U, wrong}, ui::Refusal::invalid_bundle);
        for (ui::FixtureSlot id = 4U; id <= 6U; ++id) {
            memory.corrupt_copy(2U, id, static_cast<unsigned>(id - 4U));
            decline({ui::Action::verify, id, 0U, expected_text}, ui::Refusal::invalid_bundle);
            decline({ui::Action::restore, id, 7U, expected_text}, ui::Refusal::invalid_bundle);
            require(memory.see(7U).kind == Kind::empty);
        }
        require(refused == 14U && memory.see(1U).file == source &&
                memory.see(3U).file == source && memory.see(2U).bundle->commit.sha == *expected);

        std::size_t bad_requests = 0U;
        const auto bad = [&](const ui::Request& request) {
            const auto prior = presenter.view().ticket;
            require(!presenter.begin(request) && presenter.view().ticket == prior &&
                    presenter.view().state == ui::State::refused &&
                    presenter.view().controls_enabled);
            ++bad_requests;
        };
        bad({ui::Action::create, 0U, 2U, {}});
        bad({ui::Action::create, 9U, 2U, {}});
        bad({ui::Action::create, 1U, 1U, {}});
        bad({ui::Action::create, 1U, 0U, {}});
        bad({ui::Action::create, 1U, 9U, {}});
        bad({ui::Action::create, 1U, 2U, expected_text});
        bad({ui::Action::verify, 2U, 1U, expected_text});
        bad({ui::Action::verify, 2U, 0U, {}});
        bad({ui::Action::restore, 2U, 2U, expected_text});
        bad({ui::Action::restore, 2U, 0U, expected_text});
        bad({static_cast<ui::Action>(99U), 1U, 2U, expected_text});
        std::string altered(expected_text);
        altered[1] = 'A';
        bad({ui::Action::verify, 2U, 0U, altered});
        altered = std::string(expected_text);
        altered[1] = 'g';
        bad({ui::Action::verify, 2U, 0U, altered});
        bad({ui::Action::verify, 2U, 0U, expected_text.substr(1U)});
        bad({ui::Action::verify, 2U, 0U, std::string(64U, '0')});
        altered = std::string(expected_text);
        altered[1] = '\0';
        bad({ui::Action::verify, 2U, 0U, altered});
        require(bad_requests == 16U);
        // Unknown/contradictory matching receipts retain the active identity
        // and disable all later actions. No actual backend work in these cuts.
        std::size_t unknown = 0U;
        for (unsigned cut = 0U; cut < 10U; ++cut) {
            ui::Presenter held;
            const auto dispatch = start(held, {ui::Action::verify, 2U, 0U, expected_text});
            ui::Completion result{dispatch.ticket, dispatch.action,
                ui::Settlement::complete_known, ui::Refusal::none, source.size(),
                *expected, true, true, false};
            switch (cut) {
                case 0U: result.known_retirement = false; break;
                case 1U: result.no_overwrite = false; break;
                case 2U: result.action = ui::Action::restore; break;
                case 3U: result.settlement = ui::Settlement::unknown; break;
                case 4U: result.logical = cg::max_logical + 1U; break;
                case 5U: result.expected[0] ^= 1U; break;
                case 6U: result.target_published = true; break;
                case 7U: result.refusal = ui::Refusal::target_present; break;
                case 8U:
                    result.settlement = ui::Settlement::refuse_known;
                    result.refusal = ui::Refusal::invalid_bundle; break;
                case 9U: result.expected = {}; break;
                default: throw std::runtime_error("bad cut");
            }
            require(held.finish(result) == ui::Join::sticky_unknown &&
                    held.view().state == ui::State::owner_unknown &&
                    held.view().ticket == dispatch.ticket && !held.view().controls_enabled &&
                    held.view().expected == cg::Digest{} && !held.begin(create) &&
                    held.finish(result) == ui::Join::ignored);
            require(ui::status_text(held.view()) ==
                    "Operation held: retirement is unknown. Further work disabled.");
            assert_non_native(held.view());
            ++unknown;
        }
        require(unknown == 10U && memory.see(7U).kind == Kind::empty);
        std::puts("FLITZ_FS_CLEAN_FILE_UI_FIXTURE PASS create=1 verify=1 restore=1 "
                  "logical=135173 commit=1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026 "
                  "known_refused=14 invalid_requests=16 sticky_unknown=10 no_overwrite=YES "
                  "native=NO physical_durability=UNASSESSED mounted=NO store=NO");
        return 0;
    } catch (...) {
        std::fputs("FLITZ_FS_CLEAN_FILE_UI_FIXTURE HOLD\n", stderr);
        return 78;
    }
}
