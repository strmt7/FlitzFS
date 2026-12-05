"""Verify matched current-window and cross-window actual collective selections."""

import argparse
import json
from pathlib import Path

from evaluate_advice_cadence import require
from evaluate_numeric_scale import GRANT_FIELDS, MATRIX, ORDERS, POLICIES, UNITS, compare, read_profile

HOLDOUT = ("crossed_alt", 96)
HISTORY = ("history_samples", "history_groups", "peak_history", "peak_history_grant", "peak_history_bytes")


def compare_history(current, history, relation):
    """Check history funding and compare actual complete selections/provider work."""
    require(current["input_digest"] == history["input_digest"]
            and all(current[k] == history[k] for k in ("independent", "independent_head", "ingested")),
            "history changed independent control")
    require(0 <= history["peak_history"] <= history["peak_history_grant"] <= 373
            and bool(history["peak_history_grant"]) == bool(history["peak_history_bytes"])
            and history["history_groups"] <= history["nominations"], "invalid history grant or groups")
    if history["peak_history_grant"] and history["peak_grant"]:
        require(history["peak_history_bytes"]*history["peak_grant"] ==
                history["peak_granted_bytes"]*history["peak_history_grant"],
                "history scratch charge differs from current observation charge")
    difference = current["grouped"]+current["grouped_head"]-history["grouped"]-history["grouped_head"]
    require(difference >= 0, "history complete selected size regression")
    if relation == "unrelated":
        excluded = {"sha256", *GRANT_FIELDS, *HISTORY}
        require({k:v for k,v in current.items() if k not in excluded} ==
                {k:v for k,v in history.items() if k not in excluded}
                and history["nominations"] == history["history_groups"] == 0,
                "history changed unrelated selected/provider control")
    return dict(saving=difference, members=history["members"]-current["members"],
                bases=history["bases"]-current["bases"],
                reads=history["maintenance_reads"]-current["maintenance_reads"],
                calls=history["maintenance_calls"]-current["maintenance_calls"],
                writes=history["maintenance_writes"]-current["maintenance_writes"],
                publications=history["published"]-current["published"])


def evaluate(logs, baseline=None):
    reports = []
    for cohort, families in (*MATRIX, HOLDOUT):
        for unit in UNITS:
            for relation in ("related", "unrelated"):
                arms = {}
                for order in ORDERS:
                    for policy in (*POLICIES, "ordinal_history"):
                        name=f"{cohort}-{families}-{unit}-{relation}-{order}-{policy}.log"
                        raw=(logs/name).read_bytes()
                        if baseline and (cohort,families) in MATRIX and policy in POLICIES:
                            require(raw == (baseline/name).read_bytes(), f"previous selected profile changed: {name}")
                        arms[order,policy]=read_profile(raw,cohort,families,unit,relation,order,policy)
                current=compare({k:v for k,v in arms.items() if k[1] in POLICIES},relation)
                delta={order:compare_history(arms[order,"ordinal"],arms[order,"ordinal_history"],relation)
                       for order in ORDERS}
                reports.append(dict(cohort=cohort,families=families,unit=unit,relation=relation,
                    arms={o+"/"+p:v for (o,p),v in arms.items()},current=current,history_delta=delta))
    return dict(schema=1,prior_profiles_exact=bool(baseline),reports=reports)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs",type=Path)
    parser.add_argument("--baseline",type=Path)
    args=parser.parse_args()
    print(json.dumps(evaluate(args.logs,args.baseline),indent=2))


if __name__=="__main__":
    main()
