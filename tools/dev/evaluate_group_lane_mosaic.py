"""Validate the frozen coordinate-preserving lane mosaic shadow and strongest existing control."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from build_frozen_corpus import ROOT
from evaluate_advice_cadence import fields, require

NUMERIC = ("stride8","crossed","crossed_alt","stride8_var","crossed_var","crossed_final","crossed_dual","mosaic","mosaic_block")
UNRELATED = ("crossed_dual","mosaic","mosaic_block")
UNITS = (4096,65536)


def validate(summary, groups, timing):
    """Require strict incumbent groups, exact method capability and whole-image prices."""
    require(summary["exact"]==1 and summary["unit"] in UNITS and
            len(groups)==summary["bases"]==len({r["base"] for r in groups}), "mosaic group inventory differs")
    totals=Counter();capabilities={k:summary["capability_before"] for k in ("control","whole","blocked","best")}
    for r in groups:
        require(r["exact"]==1 and r["base"]>0 and r["members"]>0 and
                0<r["best"]==min(r["whole"],r["blocked"])<=r["whole"]<=r["control"]<=r["original"] and
                r["blocked"]<=r["control"] and 0<r["base_control"]<=r["control"] and 0<r["base_best"]<=r["best"],
                "mosaic group price expands")
        for prefix,limit in (("whole",4),("block",64)):
            require(0<=r[f"{prefix}_zero"]<=r[f"{prefix}_lanes"]<=limit and
                    bool(r[f"{prefix}_score"])==bool(r[f"{prefix}_lanes"]) and
                    r[f"{prefix}_valid"] in (0,1) and (not r[f"{prefix}_valid"] or r[f"{prefix}_lanes"]),
                    "mosaic lane receipt differs")
        require((r["whole"]==r["control"] or r["whole_valid"]) and
                (r["blocked"]==r["control"] or r["block_valid"]), "unpriced mosaic selected")
        totals.update(members=r["members"],original_stored=r["original"],control_stored=r["control"],
                      whole_stored=r["whole"],block_stored=r["blocked"],best_stored=r["best"],
                      whole_trials=bool(r["whole_lanes"]),block_trials=bool(r["block_lanes"]),
                      whole_wins=r["whole"]<r["control"],block_wins=r["blocked"]<r["control"],any_wins=r["best"]<r["control"])
        for key in ("whole_lanes","block_lanes","whole_score","block_score","whole_zero","block_zero"):
            totals[key]+=r[key]
        for key in capabilities:
            require(3<=r[f"capability_{key}"]<=9,"invalid mosaic wire capability")
            capabilities[key]=max(capabilities[key],r[f"capability_{key}"])
    require(all(summary[k]==v for k,v in totals.items()) and
            all(summary[f"capability_{k}"]==v for k,v in capabilities.items()),"mosaic aggregate differs")
    if not groups:
        require(all(summary[k]==0 for k in ("members","original_stored","control_stored","whole_stored","block_stored",
                    "best_stored","whole_trials","block_trials","whole_wins","block_wins","any_wins")),"empty group receipt")
    prices=[summary[k] for k in ("ordinary_cold","control_end","whole_end","block_end","best_end")]
    require(all(p>0 for p in prices) and summary["ordinary_cold"]<=summary["baseline"] and
            summary["incumbent_end"]==min(prices[:2]) and summary["selected_end"]==min(prices),
            "mosaic complete allocation differs")
    require(timing["cold_ticks"]>=0 and timing["mosaic_ticks"]>=0 and timing["ticks_per_second"]>0,
            "invalid process clock")


def read_profile(path, prior=None):
    """Bind actual selected images or exact previous named cold control."""
    groups=[]; summary=None; timing=None; actual=None; identity=None; complete=None
    for line in path.read_text().splitlines():
        if line.startswith("mosaic_group "):groups.append(fields(line))
        elif line.startswith("mosaic_profile "):
            require(summary is None,"duplicate mosaic summary");summary=fields(line)
        elif line.startswith("mosaic_cpu "):
            require(timing is None,"duplicate mosaic timing");timing=fields(line)
        elif line.startswith("numeric_scale cohort="):identity=fields(line)
        elif line.startswith("numeric_scale_profile "):actual=fields(line)
        elif line.startswith("mosaic_complete "):complete=fields(line)
        else:raise ValueError("unexpected mosaic receipt")
    require(summary is not None and timing is not None,"missing mosaic receipt")
    validate(summary,groups,timing)
    if prior is not None:
        for k in ("unit","bases","packed","members","packed_members","baseline","ordinary_cold"):
            require(summary[k]==prior[k],f"prior named {k} differs")
        require(complete and complete["retained_exact"]==complete["selected_exact"]==1,"missing named readback")
    else:
        require(identity and actual and actual["cpu_exact"]==actual["retained_exact"]==1 and
                actual["grouped"]==summary["baseline"] and actual["bases"]==summary["bases"]+summary["packed"] and
                actual["members"]==summary["members"]+summary["packed_members"],"actual numeric selected inventory differs")
        cohort,unit,relation=path.stem.rsplit("-",2)
        order="clustered" if cohort in ("stride8","crossed","mosaic") and relation=="related" else "spread"
        require(identity["cohort"]==cohort and identity["unit"]==int(unit)==summary["unit"] and
                identity["related"]==int(relation=="related") and identity["order"]==order and
                identity["families"]==identity["members_per_family"]==4 and identity["policy"]=="ordinal_deferred",
                "numeric frozen profile differs")
        if relation=="unrelated":require(not actual["bases"] and not summary["any_wins"],"unrelated grouping regressed")
    return dict(name=path.name,sha256=sha256(path.read_bytes()).hexdigest(),summary=summary,groups=groups,timing=timing,
                identity=identity,actual=actual,complete=complete)


def evaluate(numeric, named):
    """Require the complete frozen actual numerical and publisher profile matrix."""
    nfiles={f"{c}-{u}-related.log" for c in NUMERIC for u in UNITS}|{f"{c}-{u}-unrelated.log" for c in UNRELATED for u in UNITS}
    require({p.name for p in numeric.glob("*.log")}==nfiles,"numeric mosaic profile inventory differs")
    receipt=json.loads((ROOT/"docs/evidence/cloud-group-settled-cold-2026-12-06.json").read_text())
    prior={f"section-{r['name']}":r["arms"][1]["summary"] for r in receipt["report"]["prior"]["reports"]
           if r["name"].startswith(("version-major","family-major"))}
    prior.update({f"holdout-{r['name']}":r["arms"][1]["summary"] for r in receipt["report"]["holdout"]["reports"]})
    prior.update({r["name"]:r["arms"][1]["summary"] for r in receipt["report"]["prior"]["reports"]
                  if r["name"] in ("holdout-28672-named-first-4096.log","third-8192-interleave-4096.log")})
    require({p.name for p in named.glob("*.log")}==set(prior),"named mosaic profile inventory differs")
    return dict(numeric=[read_profile(numeric/name) for name in sorted(nfiles)],
                named=[read_profile(named/name,previous) for name,previous in sorted(prior.items())])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("numeric",type=Path);parser.add_argument("named",type=Path);args=parser.parse_args()
    print(json.dumps(evaluate(args.numeric,args.named),indent=2))


if __name__=="__main__":main()
