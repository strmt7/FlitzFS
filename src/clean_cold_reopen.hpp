#pragma once
// Original read-only cold reopen relation for two fixed generations. Cold
// observations do not imply any prior write, flush, close, acknowledgement,
// restart, power-loss endurance or authenticated external authority.
#include "clean_generation_recovery.hpp"
#include "clean_logical_digest.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace flitzfs::clean_generation::cold {
namespace rc = flitzfs::clean_generation::recovery;
inline constexpr std::size_t role_count = 6;
enum class Role : std::size_t { g0_payload, g0_manifest, g0_commit, g1_payload, g1_manifest, g1_commit };
struct Identity {
    std::uint64_t volume{};
    std::array<Byte, 16> key{};
    friend bool operator==(const Identity&, const Identity&) = default;
};
struct Anchor {
    std::uint64_t generation{};
    std::size_t logical{}, manifest_extent{}, payload_extent{};
    Digest logical_sha{}, manifest_sha{}, payload_sha{}, commit_sha{};
    Digest previous_commit{}, previous_manifest{};
};
struct Authority {
    // All values are independently trusted caller facts, never inferred
    // from the untrusted vault. This pure relation authenticates nothing.
    Identity vault{};
    std::array<std::optional<Identity>, role_count> existing_identities{};
    Anchor prior{};
    std::optional<Anchor> prepared_next{};
    bool next_required{};
};
struct ScopeFacts {
    Identity observed_vault{};
    bool private_scope{}, same_held_directory{}, ordinary_local_ntfs{}, exact_role_roster{};
    bool repeated_scope{}, known_close{};
};
struct AbsenceFacts {
    bool exact_roster{}, fixed_open_not_found{}, repeat_before_after{}, known_close{};
};
struct ColdWitness {
    Identity observed_identity{};
    std::size_t extent{};
    std::optional<Digest> body_sha{};
    bool private_scope{}, ordinary_single_link{}, read_share_only{}, repeated_mark{}, known_close{};
    bool repeated_body{};
};
using Visibility = rc::Visibility;
struct ColdFile {
    Visibility visibility{Visibility::unknown};
    std::optional<View> body{};
    std::optional<ColdWitness> present{};
    std::optional<AbsenceFacts> absent{};
};
using Files = std::array<ColdFile, role_count>;
enum class Decision : std::uint8_t { hold, prior, next };
enum class Reason : std::uint8_t {
    none, authority, scope, visibility, identity, witness, roster, prior_missing, prior_invalid,
    next_required_missing, next_unauthorized, next_invalid
};
struct Receipt {
    Decision decision{Decision::hold};
    Reason reason{Reason::scope};
    std::uint64_t current{};
    Digest current_commit{};
    bool prior_readable{}, orphan_retained{};
    bool no_delete{true};
    // Deliberately no prior writer, flush or durability evidence field.
};

class Selection;
[[nodiscard]] Selection reopen(const Authority& external, const ScopeFacts& scope, const Files& files);
class Selection final {
public:
    Selection(const Selection&) = delete;
    Selection& operator=(const Selection&) = delete;
    Selection(Selection&& other) noexcept :
        receipt_(other.receipt_), selected_(std::move(other.selected_)) {
        other.selected_.reset();
        other.receipt_ = Receipt{};
    }
    Selection& operator=(Selection&&) = delete;
    [[nodiscard]] const Receipt& receipt() const noexcept { return receipt_; }
    [[nodiscard]] bool has_reader() const noexcept { return selected_.has_value(); }
    // Return the independently verified immutable compressed Reader only
    // once. No selected Reader exists on HOLD, even if prior is readable.
    [[nodiscard]] Reader take_reader() && {
        need(receipt_.decision != Decision::hold && selected_.has_value(), "CG_COLD_SELECTION_STATE");
        auto result = std::move(*selected_);
        selected_.reset();
        return result;
    }
private:
    friend Selection reopen(const Authority&, const ScopeFacts&, const Files&);
    Selection() = default;
    Receipt receipt_{};
    std::optional<Reader> selected_{};
};

namespace detail {
inline bool valid_identity(const Identity& id) {
    return id.volume != 0 && !zero(View(id.key));
}
inline bool nonzero(const Digest& digest) { return !zero(View(digest)); }
inline bool anchor_valid(const Anchor& a, std::uint64_t expected_number,
                         const Digest& previous_commit, const Digest& previous_manifest) {
    return a.generation == expected_number && a.logical <= max_logical &&
        a.manifest_extent == manifest_header + entry_bytes * chunk_count(a.logical) &&
        a.manifest_extent <= max_manifest && a.payload_extent <= a.logical &&
        nonzero(a.logical_sha) && nonzero(a.manifest_sha) && nonzero(a.payload_sha) &&
        nonzero(a.commit_sha) && a.previous_commit == previous_commit &&
        a.previous_manifest == previous_manifest &&
        rc::predecessors_valid(a.generation, a.previous_commit, a.previous_manifest);
}
inline bool facts(const ColdWitness& witness) {
    return witness.private_scope && witness.ordinary_single_link && witness.read_share_only &&
        witness.repeated_mark && witness.known_close;
}
inline bool facts(const AbsenceFacts& witness) {
    return witness.exact_roster && witness.fixed_open_not_found && witness.repeat_before_after &&
        witness.known_close;
}
inline bool facts(const ScopeFacts& scope) {
    return scope.private_scope && scope.same_held_directory && scope.ordinary_local_ntfs &&
        scope.exact_role_roster && scope.repeated_scope && scope.known_close;
}
inline std::size_t cap(std::size_t role) {
    switch (role % 3) {
    case 0: return max_logical;
    case 1: return max_manifest;
    default: return rc::commit_bytes;
    }
}
inline bool selected_body(const ColdFile& file, std::size_t extent, const Digest& expected) {
    return file.visibility == Visibility::present && file.body && file.present && !file.absent &&
        file.present->body_sha && file.present->repeated_body && file.body->size() == extent &&
        file.present->extent == extent && *file.present->body_sha == expected &&
        sha256(*file.body) == expected;
}
inline bool orphan(const ColdFile& file) {
    // A retained unselected orphan may be a partial body. No commit exists;
    // bounds and owner/identity/lifetime were checked before this predicate.
    return file.visibility == Visibility::present && file.present && !file.absent &&
        !file.body && !file.present->body_sha && !file.present->repeated_body;
}
inline Reader verified(const Files& files, std::size_t base, const Anchor& a) {
    need(base == 0 || base == 3, "CG_COLD_ROLE");
    need(selected_body(files[base], a.payload_extent, a.payload_sha) &&
         selected_body(files[base + 1], a.manifest_extent, a.manifest_sha) &&
         selected_body(files[base + 2], rc::commit_bytes, a.commit_sha), "CG_COLD_BODY");
    const auto record = rc::decode(*files[base + 2].body, a.commit_sha);
    need(record.generation == a.generation && record.logical == a.logical &&
         record.manifest_extent == a.manifest_extent && record.payload_extent == a.payload_extent &&
         record.manifest_sha == a.manifest_sha && record.payload_sha == a.payload_sha &&
         record.previous_commit == a.previous_commit && record.previous_manifest == a.previous_manifest,
         "CG_COLD_RECORD");
    auto reader = Reader::open(*files[base + 1].body, *files[base].body, a.generation,
                               a.manifest_sha, a.previous_manifest);
    need(reader.generation() == a.generation && reader.manifest_sha() == a.manifest_sha,
         "CG_COLD_READER");
    verify_logical_digest(reader, a.logical, a.logical_sha);
    return reader;
}
} // namespace detail

inline Selection reopen(const Authority& external, const ScopeFacts& scope, const Files& files) {
    Selection result;
    auto& receipt = result.receipt_;
    receipt.reason = Reason::authority;
    if (!detail::valid_identity(external.vault) ||
        !detail::anchor_valid(external.prior, 1, Digest{}, Digest{}) ||
        (external.next_required && !external.prepared_next)) return result;
    if (external.prepared_next &&
        (!detail::anchor_valid(*external.prepared_next, 2, external.prior.commit_sha,
                               external.prior.manifest_sha) ||
         external.prepared_next->commit_sha == external.prior.commit_sha)) return result;
    for (std::size_t at = 0; at < role_count; ++at) {
        const auto& id = external.existing_identities[at];
        if (!id) continue;
        if (!detail::valid_identity(*id) || id->volume != external.vault.volume || *id == external.vault)
            return result;
        for (std::size_t prior = 0; prior < at; ++prior)
            if (external.existing_identities[prior] == id) return result;
    }
    receipt.reason = Reason::scope;
    if (!detail::facts(scope) || scope.observed_vault != external.vault) return result;

    std::size_t prefix = 0;
    bool saw_absent = false;
    for (std::size_t at = 0; at < role_count; ++at) {
        const auto& f = files[at];
        const auto& expected = external.existing_identities[at];
        receipt.reason = Reason::visibility;
        if (f.visibility == Visibility::known_absent) {
            if (f.body || f.present || !f.absent || expected || !detail::facts(*f.absent)) return result;
            saw_absent = true;
        } else if (f.visibility == Visibility::present) {
            if (f.absent || !f.present) return result;
            receipt.reason = Reason::roster;
            if (saw_absent) return result;
            receipt.reason = Reason::identity;
            if (!expected || f.present->observed_identity != *expected) return result;
            receipt.reason = Reason::witness;
            if (!detail::facts(*f.present) || f.present->extent > detail::cap(at) ||
                ((f.body.has_value() != f.present->body_sha.has_value()) ||
                 (f.body.has_value() != f.present->repeated_body)) ||
                (f.body && f.body->size() != f.present->extent)) return result;
            ++prefix;
        } else return result;
    }
    receipt.reason = Reason::prior_missing;
    if (prefix < 3) return result;

    receipt.reason = Reason::prior_invalid;
    std::optional<Reader> old;
    try {
        old.emplace(detail::verified(files, 0, external.prior));
    } catch (const std::invalid_argument&) {
        return result;
    }
    receipt.prior_readable = true;

    if (prefix < 6) {
        receipt.reason = Reason::roster;
        for (std::size_t at = 3; at < prefix; ++at)
            if (!detail::orphan(files[at])) return result;
        receipt.orphan_retained = prefix > 3;
        receipt.reason = Reason::next_required_missing;
        if (external.next_required) return result;
        result.selected_.emplace(std::move(*old));
        receipt.decision = Decision::prior;
        receipt.reason = Reason::none;
        receipt.current = 1;
        receipt.current_commit = external.prior.commit_sha;
        return result;
    }
    // No silent rollback for a visible next commit. Retire the private
    // old compressed Reader before opening the candidate; prior diagnostic
    // readability remains a Boolean, no selected old bytes on HOLD.
    old.reset();
    receipt.reason = Reason::next_unauthorized;
    if (!external.prepared_next) return result;
    receipt.reason = Reason::next_invalid;
    try {
        result.selected_.emplace(detail::verified(files, 3, *external.prepared_next));
    } catch (const std::invalid_argument&) {
        return result;
    }
    receipt.decision = Decision::next;
    receipt.reason = Reason::none;
    receipt.current = 2;
    receipt.current_commit = external.prepared_next->commit_sha;
    return result;
}
} // namespace flitzfs::clean_generation::cold
