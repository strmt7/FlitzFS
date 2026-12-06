"""Reconcile exact selected-group section placement shadows and complete prices."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from evaluate_advice_cadence import fields,require
from evaluate_cold_trial_reuse import frozen_large_sample_references

MIXED = ("training-8192-named-first", "training-16384-named-last", "holdout-16384-interleave",
         "holdout-28672-named-first", "third-8192-interleave", "third-28672-interleave")
MULTIVERSION = ("version-major", "family-major")
UNITS = (4096,65536)


def validate_group(group):
    """Require exact per-base portfolio closure and the non-expanding choice."""
    require(group["exact"]==1 and group["base"]>0 and group["members"]>0 and group["original"]>0 and
            all(group[k]>=0 for k in ("same","heuristic","tail","head")) and
            0<=group["shared_bytes"]<=65536, "invalid exact shared-base receipt")
    control=min(x for x in (group["original"],group["same"],group["heuristic"]) if x>0)
    tail=min(control,group["tail"]) if group["tail"] else control
    head=min(control,group["head"]) if group["head"] else control
    best=min(tail,head)
    require((control,best)==(group["control"],group["best"]) and
            0<=group["original_base"]<=group["original"] and 0<=group["control_base"]<=control and
            0<=group["best_base"]<=best, "group portfolio price differs")
    return dict(original_charge=group["original"],control_charge=control,tail_charge=tail,
                head_charge=head,best_charge=best,groups=1,members=group["members"],
                control_gains=int(control<group["original"]),tail_wins=int(tail<control),
                head_wins=int(head<control),any_wins=int(best<control))


def validate_profile(summary, groups, previous=None):
    """Reconcile every group receipt and the complete mirrored image frontier."""
    ids=[g["base"] for g in groups]
    require(summary["exact"]==1 and ids==sorted(set(ids)), "unordered, duplicate or unverified group")
    totals=Counter()
    for group in groups:totals.update(validate_group(group))
    keys=("original_charge","control_charge","tail_charge","head_charge","best_charge","groups","members",
          "control_gains","tail_wins","head_wins","any_wins")
    require(all(summary[k]==totals[k] for k in keys),"group profile totals differ")
    require(summary["selected_end"]>=summary["original_end"]>=summary["control_end"]>=
            max(summary["tail_end"],summary["head_end"])>=min(summary["tail_end"],summary["head_end"])>=summary["best_end"],
            "complete protected image cost differs")
    if previous is not None:
        require(summary["arm"]==previous["arm"] and summary["unit"]==previous["unit"] and
                summary["selected_end"]==previous["original"] and summary["groups"]+summary["packed"]==previous["bases"] and
                summary["members"]+summary["packed_members"]==previous["grouped_records"], "selected group inventory drift")
    return totals


def evaluate(directory, names, previous=None):
    """Bind the exact frozen profile inventory, selected arms, prices and timing."""
    expected={f"{name}-{unit}.log" for name in names for unit in UNITS}
    require({p.name for p in directory.glob("*.log")}==expected,"section profile inventory differs")
    totals={str(unit):Counter() for unit in UNITS};histogram=Counter();reports=[]
    for name in sorted(expected):
        path=directory/name;lines=path.read_text().splitlines()
        require(lines and lines[-1].startswith("section_complete retained_exact=1 selected_exact=1 ") and
                sum(l.startswith("section_complete ") for l in lines)==1,"missing or repeated selected readback")
        arms=[];groups=[]
        for line in lines:
            if line.startswith("section_group "):
                groups.append(fields(line))
            elif line.startswith("section_profile "):
                summary=fields(line);require(len(arms)<2 and summary["arm"]==("independent" if not arms else "grouped"),"incorrect selected arm")
                old=previous[name][len(arms)] if previous is not None else None
                validate_profile(summary,groups,old)
                arms.append(dict(summary=summary,groups=groups));groups=[]
                if summary["arm"]=="grouped":
                    totals[str(summary["unit"])].update({k:v for k,v in summary.items() if isinstance(v,int) and k not in ("unit","exact")})
                    histogram.update(str(g["members"]) for g in arms[-1]["groups"])
            elif line.startswith("section_cpu "):
                require(arms and "timing" not in arms[-1],"invalid section timing")
                timing=fields(line);require(timing["ticks"]>=0 and timing["ticks_per_second"]>0,"invalid process clock")
                arms[-1]["timing"]=timing
        require(not groups and len(arms)==2 and all("timing" in a for a in arms),"incomplete selected arms")
        if previous is not None:
            require(fields(lines[-1])["published"]==previous[name][1]["groups"],"ordinary grouping receipt drift")
        reports.append(dict(name=name,sha256=sha256(path.read_bytes()).hexdigest(),arms=arms))
    return dict(totals=totals,member_count_histogram=histogram,reports=reports)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mixed",type=Path);parser.add_argument("multiversion",type=Path)
    args=parser.parse_args();previous,_=frozen_large_sample_references()
    print(json.dumps(dict(mixed=evaluate(args.mixed,MIXED,previous),
                          multiversion=evaluate(args.multiversion,MULTIVERSION)),indent=2))


if __name__ == "__main__":
    main()
