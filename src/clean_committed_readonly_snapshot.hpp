#pragma once
// Original independent committed-vault read-only snapshot facade. The
// underlying journal and authority inputs are separately expected facts, not
// title, freshness, persistence, authentication or writer permission.
#include "clean_dirty_writeback_journal.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

namespace flitzfs::clean_product::committed_snapshot {
namespace cg = flitzfs::clean_generation;
namespace pv = cg::persistent;
namespace dj = cg::dirty_journal;

// The journal current anchor always joins the *vault tail*, never an
// explicitly reviewed older selected generation. Neither expectation may be
// synthesized from the observed histories by this facade.
struct Expected {
    pv::External vault{};
    dj::ExternalAnchor journal{};
};

enum class Decision : std::uint8_t {
    hold,
    retained_current_dirty_read_only,
    explicitly_reviewed_prior_read_only,
    explicitly_reviewed_tail_read_only
};

enum class Reason : std::uint8_t {
    none,
    expected,
    authority_join,
    roster,
    journal,
    vault,
    selected_repeat,
    unexpected
};

struct Receipt {
    Decision decision{Decision::hold};
    Reason reason{Reason::expected};
    dj::HoldReason journal_reason{dj::HoldReason::none};
    pv::Reason vault_reason{pv::Reason::none};
    std::uint64_t selected{}, tail{};
    std::size_t logical_extent{}, verified_journal_records{};
    dj::Stage journal_tail_stage{};
    cg::Digest selected_authority{}, tail_authority{};
    // Even a retained-current committed vault is not a clean projection.
    // These are permanent limitations of this interface, not success flags.
    bool needs_fresh_revalidation{true};
    bool read_only{true};
    bool no_delete{true};
};

class Snapshot;
[[nodiscard]] Snapshot reopen_read_only(const Expected&, const pv::Scope&, std::span<const pv::ObservedGeneration>,
                                        std::span<const pv::File>, std::span<const dj::Witness>);

class Snapshot final {
  public:
    Snapshot(const Snapshot&) = delete;
    Snapshot& operator=(const Snapshot&) = delete;
    Snapshot(Snapshot&& other) noexcept : receipt_(other.receipt_), selected_(std::move(other.selected_)) {
        other.selected_.reset();
        other.receipt_ = Receipt{};
    }
    Snapshot& operator=(Snapshot&&) = delete;

    // Copy only typed scalars/digests; no borrowed receipt or reader escapes.
    [[nodiscard]] Receipt receipt() const noexcept {
        return receipt_;
    }
    [[nodiscard]] bool has_snapshot() const noexcept {
        return selected_.has_value() && selected_->has_reader() && receipt_.decision != Decision::hold;
    }
    [[nodiscard]] std::size_t size() const {
        cg::need(has_snapshot(), "CS_SNAPSHOT_STATE");
        return receipt_.logical_extent;
    }

    // One bounded range, fully verified by the owned immutable Selection.
    // No naked Reader handoff, even for independently retained current.
    [[nodiscard]] cg::Bytes read(std::size_t offset, std::size_t length) const {
        cg::need(has_snapshot(), "CS_SNAPSHOT_STATE");
        cg::need(offset <= receipt_.logical_extent && length <= cg::chunk_bytes &&
                     length <= receipt_.logical_extent - offset,
                 "CS_READ_RANGE");
        return selected_->read(offset, length);
    }
    [[nodiscard]] cg::Digest read_digest(std::size_t offset, std::size_t length) const {
        const auto verified = read(offset, length);
        return cg::sha256(cg::View(verified));
    }

  private:
    Snapshot() = default;
    friend Snapshot reopen_read_only(const Expected&, const pv::Scope&, std::span<const pv::ObservedGeneration>,
                                     std::span<const pv::File>, std::span<const dj::Witness>);
    Receipt receipt_{};
    std::optional<pv::Selection> selected_{};
};

namespace detail {
[[nodiscard]] inline Decision provenance(const pv::External& e) noexcept {
    if (e.selected == 0 || e.tail == 0 || e.selected > e.tail || e.tail > pv::max_generations)
        return Decision::hold;
    if (e.mode == pv::Mode::retained_current && e.provenance == pv::Provenance::independently_retained &&
        e.selected == e.tail)
        return Decision::retained_current_dirty_read_only;
    if (e.mode == pv::Mode::explicit_read_only && e.provenance == pv::Provenance::explicitly_reviewed)
        return e.selected < e.tail ? Decision::explicitly_reviewed_prior_read_only
                                   : Decision::explicitly_reviewed_tail_read_only;
    return Decision::hold;
}
}  // namespace detail

// The caller owns all observations and their independently retained exact
// expectations, including native level identity, guards and known closes.
// Histories are bounded and immutable for this call. No path, owner write,
// provider operation, promotion, journal repair, deletion or fallback occurs.
[[nodiscard]] inline Snapshot reopen_read_only(const Expected& expected, const pv::Scope& scope,
                                               std::span<const pv::ObservedGeneration> history,
                                               std::span<const pv::File> orphans,
                                               std::span<const dj::Witness> journal_rows) {
    Snapshot out;
    auto stop = [&](Reason reason, dj::HoldReason jr = dj::HoldReason::none, pv::Reason vr = pv::Reason::none) {
        // Never publish selected fields on a refusal.
        out.selected_.reset();
        out.receipt_ = Receipt{};
        out.receipt_.reason = reason;
        out.receipt_.journal_reason = jr;
        out.receipt_.vault_reason = vr;
        return std::move(out);
    };
    Reason phase = Reason::expected;
    try {
        const auto& vault = expected.vault;
        const auto& anchor = expected.journal;
        const auto classification = detail::provenance(vault);
        if (classification == Decision::hold || !pv::valid_identity(vault.vault) || !pv::valid_identity(vault.index) ||
            vault.vault == vault.index || cg::zero(cg::View(vault.dataset)) ||
            !pv::valid_digest(vault.selected_authority_sha) || !pv::valid_digest(vault.tail_authority_sha) ||
            !dj::valid_identity(anchor.identity) || !pv::valid_digest(anchor.genesis_prior) ||
            !pv::valid_digest(anchor.expected_tail) || !pv::valid_digest(anchor.current_authority))
            return stop(phase);
        phase = Reason::authority_join;
        if (anchor.current_generation != vault.tail || anchor.current_authority != vault.tail_authority_sha ||
            (classification == Decision::retained_current_dirty_read_only &&
             vault.selected_authority_sha != vault.tail_authority_sha))
            return stop(phase);
        phase = Reason::roster;
        if (history.empty() || history.size() > pv::max_generations || history.size() != vault.tail ||
            orphans.size() > 2 || journal_rows.empty() || journal_rows.size() > dj::max_records)
            return stop(phase);
        // Inspect the entire bounded journal prefix before a vault Reader is
        // constructed. A dirty state is not a clean/current-view decision.
        phase = Reason::journal;
        const auto journal = dj::inspect_history(journal_rows, anchor);
        if (journal.state != dj::RestartState::dirty_fresh_revalidation_required ||
            journal.reason != dj::HoldReason::none || journal.current_generation != vault.tail ||
            journal.verified_records != journal_rows.size())
            return stop(phase, journal.reason);
        // Independently join the full authority-record roster to every
        // earlier journal prior/retained-next before a selected Reader.
        // A pending immutable preparation beyond the retained tail may
        // name a proposed next digest, but never a committed generation.
        phase = Reason::authority_join;
        std::array<cg::Digest, pv::max_generations> authorities{}, logical_digests{};
        std::array<std::size_t, pv::max_generations> logical_extents{};
        for (std::size_t i = 0; i < history.size(); ++i) {
            const auto& file = history[i].authority;
            if (file.extent != pv::record_bytes || !file.repeated_body || !file.body.has_value() ||
                file.body->size() != pv::record_bytes)
                return stop(phase);
            authorities[i] = cg::sha256(*file.body);
            const auto record = pv::decode_record(*file.body);
            logical_digests[i] = record.logical_sha;
            logical_extents[i] = record.logical;
        }
        const auto selected_index = static_cast<std::size_t>(vault.selected - 1);
        if (authorities[0] != anchor.genesis_prior || authorities[history.size() - 1] != vault.tail_authority_sha ||
            authorities[selected_index] != vault.selected_authority_sha)
            return stop(phase);
        for (const auto& witness : journal_rows) {
            const auto decoded = dj::decode_record(witness.wire, witness.expected_whole);
            if (!decoded)
                return stop(phase);
            const auto& row = decoded->fields;
            if (row.prior_generation < 1 || row.prior_generation > vault.tail)
                return stop(phase);
            const auto at = static_cast<std::size_t>(row.prior_generation - 1);
            if (row.prior_authority != authorities[at])
                return stop(phase);
            if (at + 1 < history.size()) {
                // Committed next-generation body expectations must match
                // the capture as well as the retained authority digest.
                if (row.logical_extent != logical_extents[at + 1] || row.logical_sha != logical_digests[at + 1] ||
                    (row.stage != dj::Stage::dirty_capture && row.next_authority != authorities[at + 1]))
                    return stop(phase);
            } else if (row.stage != dj::Stage::dirty_capture && row.stage != dj::Stage::immutable_prepared)
                return stop(phase);
        }
        phase = Reason::vault;
        auto selected = pv::reopen(vault, scope, history, orphans);
        const auto receipt = selected.receipt();
        const auto expected_decision = classification == Decision::retained_current_dirty_read_only
                                           ? pv::Decision::current_selected
                                           : pv::Decision::recovery_read_only;
        if (!selected.has_reader() || receipt.decision != expected_decision || receipt.reason != pv::Reason::none ||
            receipt.selected != vault.selected || receipt.tail != vault.tail ||
            receipt.selected_authority_sha != vault.selected_authority_sha ||
            receipt.tail_authority_sha != vault.tail_authority_sha || receipt.indexed != history.size() ||
            receipt.selected_data != 3 || receipt.metadata_only_data != 3 * (history.size() - 1) ||
            receipt.orphan_roles != orphans.size() || !receipt.no_delete)
            return stop(phase, dj::HoldReason::none, receipt.reason);
        // The underlying reader is private and deliberately has no public
        // handoff. Obtain the logical extent from the exact selected authority
        // record already joined by the verifier, not by opening any other body.
        phase = Reason::selected_repeat;
        const auto& authority = history[selected_index].authority;
        if (!authority.body.has_value() || !authority.repeated_body || authority.body->size() != pv::record_bytes ||
            cg::sha256(*authority.body) != vault.selected_authority_sha)
            return stop(phase);
        const auto row = pv::decode_record(*authority.body);
        if (row.generation != vault.selected || row.dataset != vault.dataset || row.vault != vault.vault ||
            row.index != vault.index || row.authority != authority.identity || row.logical > cg::max_logical)
            return stop(phase);
        out.selected_.emplace(std::move(selected));
        out.receipt_ = {classification,
                        Reason::none,
                        dj::HoldReason::none,
                        pv::Reason::none,
                        vault.selected,
                        vault.tail,
                        row.logical,
                        journal.verified_records,
                        journal.tail_stage,
                        vault.selected_authority_sha,
                        vault.tail_authority_sha,
                        true,
                        true,
                        true};
        return out;
    } catch (const std::invalid_argument&) {
        return stop(phase);
    } catch (...) {
        return stop(Reason::unexpected);
    }
}
}  // namespace flitzfs::clean_product::committed_snapshot
