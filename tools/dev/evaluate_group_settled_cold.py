"""Reconcile settled member prefix candidates with the existing exact outer cold portfolio."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from build_frozen_corpus import ROOT
from evaluate_advice_cadence import fields, require


def validate_arm(summary, members, prior, timing):
    """Bind prior actual compact sizes and every independent competing member price."""
    for key, old in (("arm","arm"), ("unit","unit"), ("bases","bases"), ("packed","packed"),
                     ("members","members"), ("packed_members","packed_members"), ("trials","trials"),
                     ("foreground_wins","wins"), ("baseline","baseline"), ("prefix_foreground","actual"),
                     ("capability_before","capability_before"), ("capability_fixed","capability_after")):
        require(summary[key] == prior[old], f"prior settled {key} differs")
    require(summary["exact"] == 1 and summary["foreground_wins"] == len(members) ==
            len({r["object"] for r in members}), "settled cold member inventory differs")
    totals = Counter()
    for r in members:
        require(r["exact"] == 1 and r["object"] > 0 and
                0 < r["ordinary_cold"] <= r["foreground"] and
                0 < r["prefix_cold"] <= r["prefix_foreground"] < r["foreground"] and
                r["competing"] == min(r["ordinary_cold"], r["prefix_cold"]), "competing member price differs")
        totals.update(baseline_stored=r["ordinary_cold"], prefix_stored=r["prefix_cold"], chosen_stored=r["competing"],
                      kept=int(r["prefix_cold"] < r["ordinary_cold"]), tied=int(r["prefix_cold"] == r["ordinary_cold"]),
                      lost=int(r["prefix_cold"] > r["ordinary_cold"]), foreground_saved=r["foreground"]-r["prefix_foreground"])
    require(totals["foreground_saved"] == prior["stored_saved"] and
            all(summary[k] == totals[k] for k in ("baseline_stored","prefix_stored","chosen_stored","kept","tied","lost")),
            "settled cold price totals differ")
    require(summary["capability_competing"] == (summary["capability_fixed"] if totals["kept"] else summary["capability_before"]) and
            0 <= summary["ordinary_after"] <= summary["ordinary_before"] and
            0 < summary["ordinary_cold"] <= summary["baseline"] and
            0 < summary["fixed_cold"] <= summary["prefix_foreground"] and
            0 < summary["selected_cold"] == min(summary["ordinary_cold"],summary["competing_cold"]) <= summary["fixed_cold"],
            "settled cold complete allocation differs")
    if totals["kept"] == len(members):
        require(summary["competing_cold"] == summary["fixed_cold"], "identical member choices repriced")
    if not totals["kept"]:
        require(summary["competing_cold"] == summary["ordinary_cold"], "unchanged cold control repriced")
    require(all(timing[k] >= 0 for k in ("ordinary_ticks","prefix_ticks","competing_ticks")) and
            timing["ticks_per_second"] > 0, "invalid process clock")


def evaluate(directory, prior):
    """Match both preselected arms and exact complete/individual cost receipts."""
    expected = {r["name"]: r for r in prior["reports"]}
    require({p.name for p in directory.glob("*.log")} == set(expected), "settled cold profile inventory differs")
    totals = {str(u):Counter() for u in (4096,65536)}; reports=[]
    for name, profile in sorted(expected.items()):
        p=directory/name; lines=p.read_text().splitlines()
        require(lines and lines[-1].startswith("settled_cold_complete retained_exact=1 selected_exact=1 ") and
                sum(l.startswith("settled_cold_complete ") for l in lines)==1,"missing retained reader")
        arms=[]; members=[]; summary=None
        for line in lines[:-1]:
            if line.startswith("settled_cold_member "):
                require(summary is None,"member out of order");members.append(fields(line))
            elif line.startswith("settled_cold arm="):
                require(summary is None and len(arms)<2,"duplicate selected arm");summary=fields(line)
            elif line.startswith("settled_cold_cpu "):
                require(summary is not None,"orphan timing")
                timing=fields(line)
                validate_arm(summary,members,profile["arms"][len(arms)]["summary"],timing)
                if summary["arm"]=="grouped":
                    totals[str(summary["unit"])].update({k:summary[k] for k in (
                        "trials","foreground_wins","kept","tied","lost","baseline_stored","prefix_stored","chosen_stored",
                        "baseline","prefix_foreground","ordinary_cold","fixed_cold","competing_cold","selected_cold")})
                    totals[str(summary["unit"])].update({k:timing[k] for k in ("ordinary_ticks","prefix_ticks","competing_ticks")})
                arms.append(dict(summary=summary,members=members,timing=timing));members=[];summary=None
            else:
                raise ValueError("unexpected settled cold receipt")
        require(len(arms)==2 and summary is None and not members,"incomplete selected arms")
        reports.append(dict(name=name,sha256=sha256(p.read_bytes()).hexdigest(),arms=arms))
    return dict(totals=totals,reports=reports)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prior",type=Path);parser.add_argument("holdout",type=Path);args=parser.parse_args()
    receipt=json.loads((ROOT/"docs/evidence/cloud-group-settled-prefix-2026-12-06.json").read_text())
    print(json.dumps({k:evaluate(getattr(args,k),v) for k,v in receipt["report"].items()},indent=2))


if __name__=="__main__":main()
