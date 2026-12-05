"""Compare checked representation portfolios on the frozen numeric scale matrix."""

import argparse
from collections import Counter
import json
from pathlib import Path

from evaluate_advice_cadence import require
from evaluate_numeric_scale import read_profile
from evaluate_ordinal_deferred import PRIOR, VARIABLE, RAW, POLICIES, UNITS, ORDERS, compare_deferred


DELTA_FIELDS = (
    "grouped", "grouped_head", "members", "bases", "published", "attempted",
    "maintenance_reads", "maintenance_calls", "maintenance_writes",
    "peak_grant", "peak_granted_bytes", "peak_history_grant", "peak_history_bytes",
    "peak_history", "sampled", "history_samples",
)


def compare_arm(original, candidate, relation):
    """Return signed candidate-minus-original costs and preserve unrelated controls."""
    require(all(original[k] == candidate[k] for k in
                ("input_digest", "independent", "independent_head", "ingested")),
            "independent representation control changed")
    exact = original["sha256"] == candidate["sha256"]
    if relation == "unrelated":
        require(exact, "unrelated profile changed")
    delta = {k: candidate[k] - original[k] for k in DELTA_FIELDS}
    delta["size"] = delta["grouped"] + delta["grouped_head"]
    return dict(delta=delta, exact=exact, before_sha256=original["sha256"], after_sha256=candidate["sha256"])


def aggregate(rows):
    """Keep all measured wins, ties, losses and provider/grant deltas."""
    total = Counter()
    for row in rows:
        total.update(row["delta"])
    return dict(profiles=len(rows), wins=sum(r["delta"]["size"] < 0 for r in rows),
                ties=sum(r["delta"]["size"] == 0 for r in rows),
                losses=sum(r["delta"]["size"] > 0 for r in rows),
                exact=sum(r["exact"] for r in rows), delta=dict(total))


def evaluate(baseline, candidate, raw_mode=False):
    """Validate every actual arm and the candidate's eager/delayed control pairs."""
    rows, relative = [], []
    expected = set()
    for cohort, families, width in (RAW if raw_mode else (*PRIOR, *VARIABLE)):
        for unit in UNITS:
            for relation in ("related", "unrelated"):
                for order in ORDERS:
                    scope = dict(cohort=cohort, families=families, members_per_family=width,
                                 unit=unit, relation=relation, order=order)
                    arms = {}
                    for policy in POLICIES:
                        name = f"{cohort}-{families}-{width}-{unit}-{relation}-{order}-{policy}.log"
                        expected.add(name)
                        args = (cohort, families, unit, relation, order, policy, width, raw_mode)
                        original = read_profile((baseline / name).read_bytes(), *args)
                        fresh = read_profile((candidate / name).read_bytes(), *args)
                        arms[policy] = fresh
                        rows.append(dict(file=name, scope={**scope, "policy": policy},
                                         **compare_arm(original, fresh, relation)))
                    relative.append(dict(scope=scope, delta=compare_deferred(
                        arms["ordinal_history"], arms["ordinal_deferred"], relation, unit, raw_mode)))
    require(all({p.name for p in directory.glob("*.log")} == expected
                for directory in (baseline, candidate)), "different or incomplete frozen profile scope")
    return dict(raw=raw_mode, all=aggregate(rows),
                by_unit={str(u): aggregate([r for r in rows if r["scope"]["unit"] == u]) for u in UNITS},
                by_policy={p: aggregate([r for r in rows if r["scope"]["policy"] == p]) for p in POLICIES},
                losses=[r for r in rows if r["delta"]["size"] > 0],
                relative_losses=[r for r in relative if r["delta"]["size_saved"] < 0],
                rows=rows, relative=relative)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--raw", action="store_true")
    parser.add_argument("--require-nonregression", action="store_true")
    args = parser.parse_args()
    result = evaluate(args.baseline, args.candidate, args.raw)
    print(json.dumps(result, indent=2))
    if args.require_nonregression:
        require(not result["losses"] and not result["relative_losses"], "selected portfolio size regression")


if __name__ == "__main__":
    main()
