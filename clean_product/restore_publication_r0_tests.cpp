// Frozen invented restore publication side-effect controls (no Windows APIs).
#include "restore_publication_r0.hpp"

#include <cstdio>
#include <cstdlib>

namespace {
namespace rp = flitz::fs::research::restore_publication;

void need(bool good) {
    if (!good) {
        std::fputs("FLITZ_FS_RESTORE_PUBLICATION_FAKE_R0 HOLD\n", stderr);
        std::exit(78);
    }
}

[[nodiscard]] rp::Basis basis() {
    rp::Basis b{};
    b.ticket.ticket = 1U;
    b.ticket.attempt = 2U;
    for (std::size_t i = 0; i < b.ticket.commit.size(); ++i) {
        b.ticket.commit[i] = static_cast<std::uint8_t>(i + 1U);
        b.ticket.logical_digest[i] = static_cast<std::uint8_t>(255U - i);
    }
    for (std::size_t i = 0; i < b.ticket.logical.size(); ++i) {
        b.ticket.logical[i] = static_cast<std::uint8_t>((i * 13U + 7U) & 255U);
    }
    b.slots = {10U, 11U, 12U, 13U, 14U, 15U};
    b.event = 20U;
    b.parent_volume = 21U;
    b.parent_file = 22U;
    return b;
}

[[nodiscard]] rp::WriterWitness writer(const rp::Basis& b) {
    return {b, b.slots.writer, {b.parent_volume, 23U}, b.ticket.logical,
            true, true, true, true, true};
}

[[nodiscard]] rp::RenameRequest request(const rp::Basis& b) {
    return {b, b.slots.writer, writer(b).identity, true};
}

[[nodiscard]] rp::ReturnWitness success(const rp::Basis& b) {
    return {request(b), rp::Returned::success, false, 0U};
}

[[nodiscard]] rp::ReturnWitness failure(const rp::Basis& b) {
    return {request(b), rp::Returned::failure, true, 183U};
}

[[nodiscard]] rp::PostWitness post(const rp::Basis& b) {
    const auto id = writer(b).identity;
    return {b, b.slots.writer, b.slots.cold, id, id, b.ticket.logical,
            true, true, true, true, true, true};
}

[[nodiscard]] rp::FinalWitness final(const rp::Basis& b) {
    return {b, true, true, true};
}

[[nodiscard]] rp::Reconciliation observed(const rp::Basis& b) {
    return {b, b.event + 1U, true, true, true, rp::Observation::exact,
            writer(b).identity, b.ticket.logical};
}

[[nodiscard]] rp::Transport transport(const rp::Basis& b, const rp::Snapshot& child) {
    return {b, child, true, true, 0, true, true, true, true};
}

void check(const rp::Controller& c, rp::Water water, rp::State state,
           std::size_t issued, std::size_t retire_attempts, bool known_retirement) {
    const auto o = c.snapshot();
    need(o.water == water && o.state == state && o.issued == issued &&
         o.retire_attempts == retire_attempts && o.known_retirement == known_retirement);
}

void entered(rp::Controller& c, const rp::Basis& b) {
    need(c.begin(b) && c.writer_ready(writer(b)) && c.issue(request(b)));
    check(c, rp::Water::call_entered_unknown, rp::State::call_pending, 1U, 0U, false);
}

void reported(rp::Controller& c, const rp::Basis& b) {
    entered(c, b);
    need(c.observe_return(success(b)));
    check(c, rp::Water::success_returned, rp::State::post_pending, 1U, 0U, false);
}

void verified(rp::Controller& c, const rp::Basis& b) {
    reported(c, b);
    need(c.observe_post(post(b)));
    check(c, rp::Water::held_destination_verified, rp::State::verified, 1U, 0U, false);
}

[[nodiscard]] rp::RetirementRequest retirement(const rp::Basis& b, rp::Role r) {
    switch (r) {
        case rp::Role::cold: return {b, r, b.slots.cold};
        case rp::Role::writer: return {b, r, b.slots.writer};
        case rp::Role::parent: return {b, r, b.slots.parent};
        case rp::Role::token: return {b, r, b.slots.token};
    }
    return {};
}

[[nodiscard]] bool close(rp::Controller& c, const rp::Basis& b, rp::Role role,
                         bool returned_known) {
    const auto request = retirement(b, role);
    if (!c.reserve_retirement(request)) {
        return false;
    }
    need(c.snapshot().retirement_pending && !c.snapshot().known_retirement);
    return c.observe_retirement({request, returned_known});
}

void retire_known(rp::Controller& c, const rp::Basis& b, bool cold) {
    if (cold) {
        need(close(c, b, rp::Role::cold, true));
    }
    need(close(c, b, rp::Role::writer, true));
    need(close(c, b, rp::Role::parent, true));
    need(close(c, b, rp::Role::token, true));
    need(c.snapshot().known_retirement && !c.snapshot().retirement_pending);
}

void complete(rp::Controller& c, const rp::Basis& b) {
    verified(c, b);
    need(c.final_checks(final(b)));
    retire_known(c, b, true);
    need(c.complete_child());
    check(c, rp::Water::complete_known, rp::State::child_complete, 1U, 4U, true);
}

void sticky_unknown(rp::Controller& c, const rp::Basis& b, rp::Water water,
                    std::size_t retires = 0U) {
    check(c, water, rp::State::hold_unknown, 1U, retires, false);
    need(!c.issue(request(b)) && !c.observe_return(success(b)) &&
         !c.observe_post(post(b)) &&
         !c.reserve_retirement(retirement(b, rp::Role::parent)) &&
         !c.complete_child() && c.reconcile(observed(b)).result == rp::Observed::refused);
    check(c, water, rp::State::hold_unknown, 1U, retires, false);
}

[[nodiscard]] std::size_t positives(const rp::Basis& b) {
    std::size_t count = 0U;
    {
        rp::Controller c(b);
        complete(c, b);
        need(rp::external_complete(b, transport(b, c.snapshot())) == rp::External::complete_known);
        need(!c.issue(request(b)));
        check(c, rp::Water::complete_known, rp::State::child_complete, 1U, 4U, true);
        ++count;
    }
    {
        rp::Controller c(b);
        entered(c, b);
        need(!c.observe_return(failure(b)));
        check(c, rp::Water::returned_failure_no_success, rp::State::hold_known, 1U, 0U, false);
        retire_known(c, b, false);
        const auto seen = c.reconcile(observed(b));
        need(seen.result == rp::Observed::matches_current && !seen.matched_returned_identity);
        check(c, rp::Water::returned_failure_no_success, rp::State::hold_known, 1U, 3U, true);
        ++count;
    }
    {
        rp::Controller c(b);
        reported(c, b);
        auto p = post(b);
        p.private_acl = false;
        need(!c.observe_post(p));
        retire_known(c, b, true);
        const auto seen = c.reconcile(observed(b));
        need(seen.result == rp::Observed::matches_current && seen.matched_returned_identity);
        check(c, rp::Water::success_returned, rp::State::hold_known, 1U, 4U, true);
        ++count;
    }
    {
        rp::Controller c(b);
        verified(c, b);
        auto f = final(b);
        f.token_repeat = false;
        need(!c.final_checks(f));
        retire_known(c, b, true);
        auto o = observed(b);
        o.result = rp::Observation::absent;
        o.current = {};
        const auto seen = c.reconcile(o);
        need(seen.result == rp::Observed::observed_absent && !seen.matched_returned_identity);
        check(c, rp::Water::held_destination_verified, rp::State::hold_known, 1U, 4U, true);
        ++count;
    }
    return count;
}

[[nodiscard]] std::size_t refusals(const rp::Basis& b) {
    std::size_t count = 0U;
    // 1. Binding mismatch before any owned mutation.
    {
        rp::Controller c(b);
        auto foreign = b;
        foreign.ticket.attempt += 1U;
        need(!c.begin(foreign) && !c.issue(request(b)));
        check(c, rp::Water::no_rename_call, rp::State::hold_known, 0U, 0U, false);
        ++count;
    }
    // 2. Source preflight insists on false ReplaceIfExists.
    {
        rp::Controller c(b);
        auto w = writer(b);
        w.no_replace = false;
        need(c.begin(b) && !c.writer_ready(w));
        need(c.snapshot().temporary_may_remain && !c.issue(request(b)));
        check(c, rp::Water::no_rename_call, rp::State::hold_known, 0U, 0U, false);
        ++count;
    }
    // 3. Known pre-rename writer quality failure after owned creation.
    {
        rp::Controller c(b);
        auto w = writer(b);
        w.quality_known = false;
        need(c.begin(b) && !c.writer_ready(w));
        need(c.snapshot().temporary_may_remain);
        check(c, rp::Water::no_rename_call, rp::State::hold_known, 0U, 0U, false);
        ++count;
    }
    // 4. Lost exact return.
    {
        rp::Controller c(b);
        entered(c, b);
        need(!c.lose_return());
        sticky_unknown(c, b, rp::Water::call_entered_unknown);
        ++count;
    }
    // 5. Foreign event in a nominal success return.
    {
        rp::Controller c(b);
        entered(c, b);
        auto r = success(b);
        ++r.request.basis.event;
        need(!c.observe_return(r));
        sticky_unknown(c, b, rp::Water::call_entered_unknown);
        ++count;
    }
    // 6. False without immediate valid error.
    {
        rp::Controller c(b);
        entered(c, b);
        auto r = failure(b);
        r.immediate_error = false;
        need(!c.observe_return(r));
        sticky_unknown(c, b, rp::Water::call_entered_unknown);
        ++count;
    }
    // 7. Returned source owner mismatch.
    {
        rp::Controller c(b);
        entered(c, b);
        auto r = success(b);
        r.request.owner = b.slots.token;
        need(!c.observe_return(r));
        sticky_unknown(c, b, rp::Water::call_entered_unknown);
        ++count;
    }
    // 8. Success returned, same held writer identity differs: unknown owner.
    {
        rp::Controller c(b);
        reported(c, b);
        auto p = post(b);
        ++p.writer_id.file;
        need(!c.observe_post(p));
        sticky_unknown(c, b, rp::Water::success_returned);
        ++count;
    }
    // 9. Success returned, known ACL failure.
    {
        rp::Controller c(b);
        reported(c, b);
        auto p = post(b);
        p.private_acl = false;
        need(!c.observe_post(p));
        check(c, rp::Water::success_returned, rp::State::hold_known, 1U, 0U, false);
        ++count;
    }
    // 10. Success returned, cold open outcome unknown (and known no-owner distinct).
    {
        rp::Controller c(b);
        reported(c, b);
        auto p = post(b);
        p.owner_known = false;
        p.cold_acquired = false;
        p.cold_owner = 0U;
        need(!c.observe_post(p));
        sticky_unknown(c, b, rp::Water::success_returned);
        rp::Controller known(b);
        reported(known, b);
        p.owner_known = true;
        need(!known.observe_post(p));
        check(known, rp::Water::success_returned, rp::State::hold_known, 1U, 0U, false);
        retire_known(known, b, false);
        ++count;
    }
    // 11. Success returned, independent cold identity differs.
    {
        rp::Controller c(b);
        reported(c, b);
        auto p = post(b);
        ++p.cold_id.file;
        need(!c.observe_post(p));
        check(c, rp::Water::success_returned, rp::State::hold_known, 1U, 0U, false);
        ++count;
    }
    // 12. Success returned, exact independent logical bytes differ.
    {
        rp::Controller c(b);
        reported(c, b);
        auto p = post(b);
        p.bytes[0] ^= 1U;
        need(!c.observe_post(p));
        check(c, rp::Water::success_returned, rp::State::hold_known, 1U, 0U, false);
        ++count;
    }
    // 13. Success returned, cold raw owner aliases writer.
    {
        rp::Controller c(b);
        reported(c, b);
        auto p = post(b);
        p.cold_owner = p.writer_owner;
        need(!c.observe_post(p));
        sticky_unknown(c, b, rp::Water::success_returned);
        ++count;
    }
    // 14. Success returned, unknown close before qualification.
    {
        rp::Controller c(b);
        reported(c, b);
        need(!c.fail_unknown());
        sticky_unknown(c, b, rp::Water::success_returned);
        ++count;
    }
    // 15. Verified historical evidence survives later known parent failure.
    {
        rp::Controller c(b);
        verified(c, b);
        auto f = final(b);
        f.parent_repeat = false;
        need(!c.final_checks(f));
        check(c, rp::Water::held_destination_verified, rp::State::hold_known, 1U, 0U, false);
        ++count;
    }
    // 16. Verified historical evidence survives later known token mismatch.
    {
        rp::Controller c(b);
        verified(c, b);
        auto f = final(b);
        f.token_repeat = false;
        need(!c.final_checks(f));
        check(c, rp::Water::held_destination_verified, rp::State::hold_known, 1U, 0U, false);
        ++count;
    }
    // 17. First unknown retirement is sticky; later owner operations refused.
    {
        rp::Controller c(b);
        verified(c, b);
        need(c.final_checks(final(b)) && close(c, b, rp::Role::cold, true));
        need(!close(c, b, rp::Role::writer, false));
        need(c.snapshot().retirement_pending);
        sticky_unknown(c, b, rp::Water::held_destination_verified, 2U);
        ++count;
    }
    // 18. Out-of-order completion cannot fabricate a rename or known close.
    {
        rp::Controller c(b);
        need(c.begin(b) && !c.complete_child());
        check(c, rp::Water::no_rename_call, rp::State::hold_known, 0U, 0U, false);
        ++count;
    }
    // 19. A second rename attempt is refused without rerunning the call.
    {
        rp::Controller c(b);
        reported(c, b);
        need(!c.issue(request(b)));
        check(c, rp::Water::success_returned, rp::State::hold_known, 1U, 0U, false);
        ++count;
    }
    // 20. Prior unknown owner forbids even new read-only reconciliation.
    {
        rp::Controller c(b);
        entered(c, b);
        need(!c.lose_return());
        need(c.reconcile(observed(b)).result == rp::Observed::refused);
        sticky_unknown(c, b, rp::Water::call_entered_unknown);
        ++count;
    }
    // 21. Foreign independent read-only event cannot be accepted or retried.
    {
        rp::Controller c(b);
        entered(c, b);
        need(!c.observe_return(failure(b)));
        retire_known(c, b, false);
        auto o = observed(b);
        o.basis.ticket.commit[0] ^= 1U;
        need(c.reconcile(o).result == rp::Observed::refused &&
             c.reconcile(observed(b)).result == rp::Observed::refused);
        check(c, rp::Water::returned_failure_no_success, rp::State::hold_known, 1U, 3U, true);
        ++count;
    }
    // 22. Observed matching current bytes without rename event witness.
    {
        rp::Controller c(b);
        auto w = writer(b);
        w.quality_known = false;
        need(c.begin(b) && !c.writer_ready(w));
        retire_known(c, b, false);
        const auto o = c.reconcile(observed(b));
        need(o.result == rp::Observed::matches_current && !o.matched_returned_identity);
        check(c, rp::Water::no_rename_call, rp::State::hold_known, 0U, 3U, true);
        need(rp::external_complete(b, transport(b, c.snapshot())) == rp::External::unknown);
        ++count;
    }
    // 23. Actual child complete but external receipt missing or truncated.
    {
        rp::Controller c(b);
        complete(c, b);
        auto t = transport(b, c.snapshot());
        t.exact_receipt = false;
        need(rp::external_complete(b, t) == rp::External::unknown);
        ++count;
    }
    // 24. Child typed hold after reported success and incomplete parent join.
    {
        rp::Controller c(b);
        reported(c, b);
        need(!c.fail_known());
        retire_known(c, b, false);
        auto t = transport(b, c.snapshot());
        t.exit_code = 78;
        t.stderr_eof = false;
        need(rp::external_complete(b, t) == rp::External::unknown);
        ++count;
    }
    // 25. Child complete but foreign exact-looking ticket.
    {
        rp::Controller c(b);
        complete(c, b);
        auto t = transport(b, c.snapshot());
        ++t.child.basis.ticket.attempt;
        need(rp::external_complete(b, t) == rp::External::unknown);
        ++count;
    }
    // 26. Wrong actual process/EOF/retirement join.
    {
        rp::Controller c(b);
        complete(c, b);
        auto t = transport(b, c.snapshot());
        t.actual_process_bound = false;
        need(rp::external_complete(b, t) == rp::External::unknown);
        t = transport(b, c.snapshot());
        t.stdout_eof = false;
        need(rp::external_complete(b, t) == rp::External::unknown);
        t = transport(b, c.snapshot());
        t.owners_known_retired = false;
        need(rp::external_complete(b, t) == rp::External::unknown);
        t = transport(b, c.snapshot());
        t.child.retirement_pending = true;
        need(rp::external_complete(b, t) == rp::External::unknown);
        ++count;
    }
    // 27. Foreign acquired writer witness with the same numeric owner.
    {
        rp::Controller c(b);
        need(c.begin(b));
        auto w = writer(b);
        ++w.basis.ticket.attempt;
        need(!c.writer_ready(w) && c.snapshot().temporary_may_remain);
        check(c, rp::Water::no_rename_call, rp::State::hold_unknown, 0U, 0U, false);
        need(!c.reserve_retirement(retirement(b, rp::Role::parent)));
        ++count;
    }
    // 28. Foreign post basis invalidates the apparent live-writer/cold pair.
    {
        rp::Controller c(b);
        reported(c, b);
        auto p = post(b);
        ++p.basis.event;
        need(!c.observe_post(p));
        sticky_unknown(c, b, rp::Water::success_returned);
        ++count;
    }
    // 29. Foreign retirement result after exact reservation.
    {
        rp::Controller c(b);
        verified(c, b);
        need(c.final_checks(final(b)));
        const auto r = retirement(b, rp::Role::cold);
        need(c.reserve_retirement(r));
        auto foreign = r;
        ++foreign.basis.event;
        need(!c.observe_retirement({foreign, true}) && c.snapshot().retirement_pending);
        sticky_unknown(c, b, rp::Water::held_destination_verified, 1U);
        need(!c.observe_retirement({r, true}));
        ++count;
    }
    // 30. Wrong-role result after exact retirement reservation.
    {
        rp::Controller c(b);
        verified(c, b);
        need(c.final_checks(final(b)) && c.reserve_retirement(retirement(b, rp::Role::cold)));
        need(!c.observe_retirement({retirement(b, rp::Role::writer), true}));
        sticky_unknown(c, b, rp::Water::held_destination_verified, 1U);
        ++count;
    }
    // 31. Lost reserved retirement result.
    {
        rp::Controller c(b);
        verified(c, b);
        need(c.final_checks(final(b)) && c.reserve_retirement(retirement(b, rp::Role::cold)));
        need(!c.lose_retirement() && c.snapshot().retirement_pending);
        sticky_unknown(c, b, rp::Water::held_destination_verified, 1U);
        ++count;
    }
    // 32. Unreserved apparent close result cannot manufacture retirement.
    {
        rp::Controller c(b);
        verified(c, b);
        need(c.final_checks(final(b)));
        need(!c.observe_retirement({retirement(b, rp::Role::cold), true}));
        sticky_unknown(c, b, rp::Water::held_destination_verified);
        ++count;
    }
    // 33. Second close reservation while the first result is unresolved.
    {
        rp::Controller c(b);
        verified(c, b);
        need(c.final_checks(final(b)) && c.reserve_retirement(retirement(b, rp::Role::cold)));
        need(!c.reserve_retirement(retirement(b, rp::Role::writer)) &&
             c.snapshot().retirement_pending);
        sticky_unknown(c, b, rp::Water::held_destination_verified, 1U);
        ++count;
    }
    return count;
}
}  // namespace

int main() {
    const auto b = basis();
    const auto positive = positives(b);
    const auto refused = refusals(b);
    need(positive == 4U && refused == 33U);
    std::printf("FLITZ_FS_RESTORE_PUBLICATION_FAKE_R0b positive=%zu refused=%zu "
                "exact_mutation_highwater=YES known_hold_not_retirement=YES "
                "read_only_observation_not_authority=YES external_unknown=YES "
                "no_retry_or_delete=YES native=NO durability=UNASSESSED\n",
                positive, refused);
    return 0;
}
