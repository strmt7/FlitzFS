"""Compare bounded deferred publication with eager cross-window discovery."""

import argparse
import json
from pathlib import Path

from evaluate_advice_cadence import require
from evaluate_numeric_scale import GRANT_FIELDS, ORDERS, UNITS, read_profile
from evaluate_ordinal_history import HISTORY

PRIOR = (("stride8",32,4),("crossed",64,4),("crossed_alt",96,4))
VARIABLE = tuple((cohort,families,width) for cohort,families in
                 (("stride8_var",32),("crossed_var",64),("crossed_final",64)) for width in (2,3,0))
RAW = (("stride8_var",32,3),("crossed_final",64,0))
POLICIES = ("ordinal_history","ordinal_deferred")
DEFERRED = ("deferred_groups","history_only_groups")


def compare_deferred(eager, delayed, relation, unit=65536, raw_mode=False):
    """Retain exact controls and report size/work wins and losses separately."""
    require(eager["input_digest"] == delayed["input_digest"]
            and all(eager[k] == delayed[k] for k in ("independent","independent_head","ingested")),
            "deferred publication changed independent control")
    for arm in (eager,delayed):
        require(0 <= arm["peak_history"] <= arm["peak_history_grant"] <= 373
                and bool(arm["peak_history_grant"]) == bool(arm["peak_history_bytes"])
                and arm["history_groups"] <= arm["nominations"], "invalid history grant")
        if arm["peak_history_grant"] and arm["peak_grant"]:
            require(arm["peak_history_bytes"]*arm["peak_grant"] ==
                    arm["peak_granted_bytes"]*arm["peak_history_grant"],"invalid scratch charge")
    require(delayed["history_only_groups"] <= delayed["history_groups"],"prior-only groups exceed history groups")
    if unit==4096 or raw_mode:
        excluded={"sha256",*DEFERRED}
        require({k:v for k,v in eager.items() if k not in excluded} ==
                {k:v for k,v in delayed.items() if k not in excluded}
                and not any(delayed[k] for k in DEFERRED), "fine-geometry or raw eager fallback changed")
    if relation=="unrelated":
        excluded={"sha256",*GRANT_FIELDS,*HISTORY,*DEFERRED}
        require({k:v for k,v in eager.items() if k not in excluded} ==
                {k:v for k,v in delayed.items() if k not in excluded}
                and not any(delayed[k] for k in ("nominations","history_groups",*DEFERRED)),
                "unrelated selected or provider control changed")
    return dict(size_saved=eager["grouped"]+eager["grouped_head"]-delayed["grouped"]-delayed["grouped_head"],
        reads_saved=eager["maintenance_reads"]-delayed["maintenance_reads"],
        calls_saved=eager["maintenance_calls"]-delayed["maintenance_calls"],
        writes_saved=eager["maintenance_writes"]-delayed["maintenance_writes"],
        publications_saved=eager["published"]-delayed["published"],
        attempts_saved=eager["attempted"]-delayed["attempted"],
        members_delta=delayed["members"]-eager["members"],bases_delta=delayed["bases"]-eager["bases"])


def evaluate(logs, baseline=None, raw_mode=False):
    reports=[]
    for cohort,families,width in (RAW if raw_mode else (*PRIOR,*VARIABLE)):
        for unit in UNITS:
            for relation in ("related","unrelated"):
                for order in ORDERS:
                    arms={}
                    for policy in POLICIES:
                        name=f"{cohort}-{families}-{width}-{unit}-{relation}-{order}-{policy}.log"
                        raw=(logs/name).read_bytes()
                        if baseline and not raw_mode and (cohort,families,width) in PRIOR and policy==POLICIES[0]:
                            prior=baseline/f"{cohort}-{families}-{unit}-{relation}-{order}-{policy}.log"
                            require(raw==prior.read_bytes(),f"previous eager profile changed: {name}")
                        arms[policy]=read_profile(raw,cohort,families,unit,relation,order,policy,width,raw_mode)
                    delta=compare_deferred(arms[POLICIES[0]],arms[POLICIES[1]],relation,unit,raw_mode)
                    reports.append(dict(cohort=cohort,families=families,width=width,unit=unit,relation=relation,
                                        order=order,arms=arms,delta=delta))
    return dict(schema=1,prior_eager_exact=bool(baseline) and not raw_mode,raw_mode=raw_mode,reports=reports,
                size_regressions=sum(r["delta"]["size_saved"]<0 for r in reports))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs",type=Path)
    parser.add_argument("--baseline",type=Path)
    parser.add_argument("--require-nonregression",action="store_true")
    parser.add_argument("--raw-controls",action="store_true")
    args=parser.parse_args()
    result=evaluate(args.logs,args.baseline,args.raw_controls)
    print(json.dumps(result,indent=2))
    if args.require_nonregression:require(not result["size_regressions"],"deferred size regression")


if __name__=="__main__":
    main()
