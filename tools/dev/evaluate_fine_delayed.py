"""Validate qualified mirror delayed settlement, checked price retries and eager controls."""

import argparse
from collections import Counter
import json
from pathlib import Path

from evaluate_advice_cadence import require
from evaluate_numeric_scale import read_profile
from evaluate_ordinal_deferred import PRIOR, VARIABLE, RAW, POLICIES, UNITS, ORDERS

PRICE_FIELDS = ("price_ties", "price_retries")
DELAY_FIELDS = ("deferred_groups", "history_only_groups", *PRICE_FIELDS)
DUAL = tuple(("crossed_dual", 64, width) for width in (2, 3, 0))
DELTA_FIELDS = ("grouped", "grouped_head", "maintenance_reads", "maintenance_calls",
                "maintenance_writes", "published", "attempted", "postings")


def same_fields(first, second, excluded):
    """Compare all receipt fields except explicitly named policy-only fields."""
    return {k: v for k, v in first.items() if k not in excluded} == {
        k: v for k, v in second.items() if k not in excluded}


def compare_qualified(eager, delayed, unit, relation, raw_mode=False):
    """Return signed savings; enforce exact unsupported and unrelated controls."""
    require(eager["input_digest"] == delayed["input_digest"] and all(
        eager[k] == delayed[k] for k in ("independent", "independent_head", "ingested")),
        "independent selected control changed")
    for arm in (eager, delayed):
        require(0 <= arm["peak_history"] <= arm["peak_history_grant"] <= 373
                and bool(arm["peak_history_grant"]) == bool(arm["peak_history_bytes"])
                and arm["history_groups"] <= arm["nominations"], "invalid history grant")
        require(arm["peak_history_bytes"] * arm["peak_grant"] ==
                arm["peak_granted_bytes"] * arm["peak_history_grant"], "invalid scratch charge")
    require(delayed["history_only_groups"] <= delayed["history_groups"] and
            0 <= delayed["price_retries"] <= delayed["price_ties"] <= delayed["attempted"],
            "unbound history-only or repeated price retry")
    qualified = not raw_mode and unit in UNITS
    if not qualified or relation == "unrelated":
        require(same_fields(eager, delayed, {"sha256", *DELAY_FIELDS}) and
                not any(delayed[k] for k in DELAY_FIELDS), "eager fallback or unrelated control changed")
    if relation == "unrelated":
        require(not delayed["nominations"] and not delayed["history_groups"], "unrelated ordinal nomination")
    delta = {k: eager[k] - delayed[k] for k in DELTA_FIELDS}
    delta["size_saved"] = delta["grouped"] + delta["grouped_head"]
    delta["members_added"] = delayed["members"] - eager["members"]
    delta["bases_added"] = delayed["bases"] - eager["bases"]
    return delta


def aggregate(rows):
    """Preserve physical wins/losses and separate maintenance work."""
    total = Counter()
    for row in rows:
        total.update(row["delta"])
    return dict(pairs=len(rows), wins=sum(r["delta"]["size_saved"] > 0 for r in rows),
                ties=sum(r["delta"]["size_saved"] == 0 for r in rows),
                losses=sum(r["delta"]["size_saved"] < 0 for r in rows), delta=dict(total))


def evaluate(logs, baseline=None, raw_mode=False, unqualified=False):
    """Check complete frozen matrix and, when supplied, each prior selected arm."""
    require(not (raw_mode and unqualified), "ambiguous matrix")
    cohorts = (("crossed_dual", 8, 3),) if unqualified else (
        (*RAW, ("crossed_dual", 64, 0)) if raw_mode else (*PRIOR, *VARIABLE, *DUAL))
    units = (8192, 16384, 32768) if unqualified else UNITS
    expected, reports, prior_deltas = set(), [], []
    for cohort, families, width in cohorts:
        for unit in units:
            for relation in ("related", "unrelated"):
                for order in ORDERS:
                    scope = dict(cohort=cohort, families=families, width=width, unit=unit,
                                 relation=relation, order=order)
                    arms = {}
                    for policy in POLICIES:
                        name = f"{cohort}-{families}-{width}-{unit}-{relation}-{order}-{policy}.log"
                        expected.add(name)
                        args = (cohort, families, unit, relation, order, policy, width, raw_mode)
                        fresh = read_profile((logs / name).read_bytes(), *args)
                        arms[policy] = fresh
                        if baseline is not None and cohort != "crossed_dual":
                            original = read_profile((baseline / name).read_bytes(), *args)
                            require(all(original[k] == fresh[k] for k in
                                ("input_digest", "independent", "independent_head", "ingested")),
                                "prior independent control changed")
                            if policy == "ordinal_history":
                                require(original["sha256"] == fresh["sha256"], "prior eager changed")
                            if raw_mode:
                                require(same_fields(original, fresh, {"sha256", *PRICE_FIELDS}),
                                        "prior raw receipt changed")
                            prior_deltas.append(dict(file=name,
                                size_saved=original["grouped"]+original["grouped_head"]-fresh["grouped"]-fresh["grouped_head"],
                                reads_saved=original["maintenance_reads"]-fresh["maintenance_reads"],
                                writes_saved=original["maintenance_writes"]-fresh["maintenance_writes"],
                                before_sha256=original["sha256"], after_sha256=fresh["sha256"]))
                    delta = compare_qualified(arms["ordinal_history"], arms["ordinal_deferred"], unit, relation, raw_mode)
                    reports.append(dict(scope=scope, delta=delta, arms=arms))
    require({p.name for p in logs.glob("*.log")} == expected, "incomplete or mixed profile matrix")
    return dict(raw=raw_mode, unqualified=unqualified, all=aggregate(reports),
                related_by_unit={str(u): aggregate([r for r in reports
                    if r["scope"]["unit"] == u and r["scope"]["relation"] == "related"]) for u in units},
                unrelated=aggregate([r for r in reports if r["scope"]["relation"] == "unrelated"]),
                losses=[r for r in reports if r["delta"]["size_saved"] < 0],
                prior_losses=[r for r in prior_deltas if r["size_saved"] < 0],
                prior_deltas=prior_deltas, reports=reports)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path)
    parser.add_argument("--baseline", type=Path)
    parser.add_argument("--raw", action="store_true")
    parser.add_argument("--unqualified", action="store_true")
    parser.add_argument("--require-nonregression", action="store_true")
    args = parser.parse_args()
    report = evaluate(args.logs, args.baseline, args.raw, args.unqualified)
    print(json.dumps(report, indent=2))
    if args.require_nonregression:
        require(not report["losses"] and not report["prior_losses"], "selected delayed size regression")


if __name__ == "__main__":
    main()
