#pragma once
// Original fixed synthetic two-process cold reopen authority-ticket relation.
// Encoding creates only a byte candidate, not an installed or authenticated
// authority. A trusted parent supplies the exact independent expected ticket
// digest and expected directory identities. No native IO, prior flush,
// crash/power loss, mount, writer or commercial-rights claim.
#include "clean_cold_reopen.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace flitzfs::clean_generation::cold::ticket {
inline constexpr std::size_t bytes = 1024;
inline constexpr std::size_t header = 64;
inline constexpr std::size_t record = 192;
inline constexpr std::size_t fixtures = 5;
inline constexpr std::size_t identity_count = 31;
inline constexpr std::array<Byte, 8> magic{{'F', 'L', 'T', 'C', 'L', 'D', '0', '1'}};
inline constexpr std::array<std::uint32_t, fixtures> masks{{7, 15, 31, 63, 63}};
inline constexpr std::array<Decision, fixtures> decisions{{
    Decision::prior, Decision::prior, Decision::prior, Decision::next, Decision::hold
}};
static_assert(header + fixtures * record == bytes);
static_assert(role_count == 6);

struct FixtureFacts {
    Identity vault{};
    std::array<std::optional<Identity>, role_count> existing_identities{};
};
struct Facts {
    Identity outer{}, ticket_parent{};
    std::array<FixtureFacts, fixtures> rows{};
};
struct Encoded {
    std::array<Byte, bytes> body{};
    Digest sha{};
};
struct External {
    // All values were admitted independently of the untrusted ticket.
    // The parent must establish/retain native custody separately.
    Identity outer{}, ticket_parent{};
    Digest ticket_sha{};
    Anchor prior{}, prepared_next{};
};
struct FixtureAuthority {
    Authority authority{};
    Decision expected_fixture_decision{Decision::hold};
};

namespace detail {
inline bool role_present(std::size_t fixture, std::size_t role) {
    return fixture < fixtures && role < role_count &&
        (masks[fixture] & (std::uint32_t{1} << role)) != 0;
}
inline void anchors(const Anchor& prior, const Anchor& next) {
    need(cold::detail::anchor_valid(prior, 1, Digest{}, Digest{}) &&
         cold::detail::anchor_valid(next, 2, prior.commit_sha, prior.manifest_sha) &&
         prior.commit_sha != next.commit_sha, "CG_TICKET_ANCHOR");
}
inline void validate(const Facts& facts) {
    std::array<Identity, identity_count> ledger{};
    std::size_t count = 0;
    auto admit = [&](const Identity& id) {
        need(count < ledger.size() && cold::detail::valid_identity(id) &&
             id.volume == facts.outer.volume, "CG_TICKET_IDENTITY");
        for (std::size_t at = 0; at < count; ++at)
            need(ledger[at] != id, "CG_TICKET_ALIAS");
        ledger[count++] = id;
    };
    admit(facts.outer);
    admit(facts.ticket_parent);
    for (std::size_t fixture = 0; fixture < fixtures; ++fixture) {
        const auto& row = facts.rows[fixture];
        admit(row.vault);
        for (std::size_t role = 0; role < role_count; ++role) {
            const auto& id = row.existing_identities[role];
            need(id.has_value() == role_present(fixture, role), "CG_TICKET_ROLE_MASK");
            if (id) admit(*id);
        }
    }
    need(count == identity_count, "CG_TICKET_IDENTITY_COUNT");
}
inline void put_key(Mut body, std::size_t offset, const Identity& id) {
    need(offset <= body.size() && id.key.size() <= body.size() - offset, "CG_TICKET_RANGE");
    std::copy(id.key.begin(), id.key.end(), body.subspan(offset, id.key.size()).begin());
}
inline Identity key(View body, std::size_t offset, std::uint64_t volume) {
    Identity out{volume, {}};
    need(offset <= body.size() && out.key.size() <= body.size() - offset, "CG_TICKET_RANGE");
    std::copy_n(body.subspan(offset, out.key.size()).begin(), out.key.size(), out.key.begin());
    return out;
}
} // namespace detail

[[nodiscard]] inline Encoded encode(const Facts& facts, const Anchor& prior, const Anchor& next) {
    detail::anchors(prior, next);
    detail::validate(facts);
    Encoded result;
    Mut body(result.body);
    std::copy(magic.begin(), magic.end(), body.begin());
    put(body, 8, 4, 1);
    put(body, 12, 4, bytes);
    put(body, 16, 4, fixtures);
    put(body, 20, 4, record);
    put(body, 24, 8, facts.outer.volume);
    detail::put_key(body, 32, facts.outer);
    detail::put_key(body, 48, facts.ticket_parent);
    for (std::size_t fixture = 0; fixture < fixtures; ++fixture) {
        const auto offset = header + fixture * record;
        const auto& row = facts.rows[fixture];
        put(body, offset, 4, fixture);
        put(body, offset + 4, 4, masks[fixture]);
        put(body, offset + 8, 4, static_cast<std::uint8_t>(decisions[fixture]));
        put(body, offset + 12, 4, fixture == 3 ? 1U : 0U);
        detail::put_key(body, offset + 16, row.vault);
        for (std::size_t role = 0; role < role_count; ++role)
            if (const auto& id = row.existing_identities[role])
                detail::put_key(body, offset + 32 + 16 * role, *id);
        put_digest(body, offset + 128, prior.commit_sha);
        put_digest(body, offset + 160, next.commit_sha);
    }
    result.sha = sha256(View(result.body));
    return result;
}

class Parsed final {
public:
    Parsed(const Parsed&) = delete;
    Parsed& operator=(const Parsed&) = delete;
    Parsed(Parsed&&) noexcept = default;
    Parsed& operator=(Parsed&&) = delete;
    [[nodiscard]] const Identity& outer() const noexcept { return facts_.outer; }
    [[nodiscard]] const Identity& ticket_parent() const noexcept { return facts_.ticket_parent; }
    [[nodiscard]] const Digest& ticket_sha() const noexcept { return sha_; }
    // Expected fixture decision is a test label only. Reopen must verify
    // actual cold scope/body evidence independently; labels authorize nothing.
    [[nodiscard]] FixtureAuthority fixture(std::size_t ordinal) const {
        need(ordinal < fixtures, "CG_TICKET_ORDINAL");
        const auto& row = facts_.rows[ordinal];
        Authority a{row.vault, row.existing_identities, prior_, next_, ordinal == 3};
        return {a, decisions[ordinal]};
    }
private:
    friend Parsed decode(View, const External&);
    Parsed(const Facts& facts, const External& external) :
        facts_(facts), prior_(external.prior), next_(external.prepared_next), sha_(external.ticket_sha) {}
    Facts facts_{};
    Anchor prior_{}, next_{};
    Digest sha_{};
};

[[nodiscard]] inline Parsed decode(View body, const External& external) {
    detail::anchors(external.prior, external.prepared_next);
    need(cold::detail::valid_identity(external.outer) && cold::detail::valid_identity(external.ticket_parent) &&
         external.outer.volume == external.ticket_parent.volume && external.outer != external.ticket_parent &&
         cold::detail::nonzero(external.ticket_sha), "CG_TICKET_SCOPE");
    need(body.size() == bytes && sha256(body) == external.ticket_sha, "CG_TICKET_EXPECTED");
    need(std::equal(magic.begin(), magic.end(), body.begin()) &&
         get(body, 8, 4) == 1 && get(body, 12, 4) == bytes &&
         get(body, 16, 4) == fixtures && get(body, 20, 4) == record &&
         get(body, 24, 8) == external.outer.volume, "CG_TICKET_HEADER");
    const auto volume = external.outer.volume;
    Facts facts;
    facts.outer = detail::key(body, 32, volume);
    facts.ticket_parent = detail::key(body, 48, volume);
    need(facts.outer == external.outer && facts.ticket_parent == external.ticket_parent, "CG_TICKET_SCOPE");
    for (std::size_t fixture = 0; fixture < fixtures; ++fixture) {
        const auto offset = header + fixture * record;
        need(get(body, offset, 4) == fixture && get(body, offset + 4, 4) == masks[fixture] &&
             get(body, offset + 8, 4) == static_cast<std::uint8_t>(decisions[fixture]) &&
             get(body, offset + 12, 4) == (fixture == 3 ? 1U : 0U) &&
             digest_at(body, offset + 128) == external.prior.commit_sha &&
             digest_at(body, offset + 160) == external.prepared_next.commit_sha, "CG_TICKET_RECORD");
        auto& row = facts.rows[fixture];
        row.vault = detail::key(body, offset + 16, volume);
        for (std::size_t role = 0; role < role_count; ++role) {
            const auto id = detail::key(body, offset + 32 + 16 * role, volume);
            if (!zero(View(id.key))) row.existing_identities[role] = id;
        }
    }
    detail::validate(facts);
    const auto repeat = encode(facts, external.prior, external.prepared_next);
    need(repeat.sha == external.ticket_sha &&
         std::equal(repeat.body.begin(), repeat.body.end(), body.begin()), "CG_TICKET_CANONICAL");
    return Parsed(facts, external);
}
} // namespace flitzfs::clean_generation::cold::ticket
