"""Compare exact cold preset receipts and actual retained output-vector capacities."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import re

from build_frozen_corpus import ROOT
from evaluate_advice_cadence import fields, require


def validate_arm(summary, records, capacity, timing, prior, candidate):
    """Bind complete source/recipe/price receipts and optional output growth counts."""
    require(summary["exact"] == 1 and summary["unit"] == prior["unit"] and summary["arm"] == prior["arm"] and
            summary["baseline"] == prior["baseline"] and summary["cold"] == prior["ordinary_cold"] and
            summary["records"] == prior["data_records"] and summary["stored_saved"] == prior["ordinary_before"]-prior["ordinary_after"],
            "prior complete cold price differs")
    require(len(records)==summary["attempted"]<=summary["records"] and len({r["object"] for r in records})==len(records),
            "cold buffer record inventory differs")
    totals=Counter()
    for r in records:
        require(r["exact"]==1 and r["object"]>0 and 16<r["old"]<=r["logical"] and 0<r["stored"]<=r["old"] and
                r["calls"]>0 and re.fullmatch(r"[0-9a-f]{64}",r["digest"]), "invalid cold buffer record")
        win=r["stored"]<r["old"]
        if win:
            require(r["codec"] in (1,5,6) and r["level"]>0 and r["stored"]<r["limit"]<=r["old"] and r["digest"]!="0"*64,
                    "winning recipe differs")
            totals.update(wins=1,winning_stored=r["stored"])
        else:
            require(r["codec"]==r["level"]==r["limit"]==0 and r["digest"]=="0"*64,"non-winning recipe differs")
        totals.update(calls=r["calls"],stored_saved=r["old"]-r["stored"])
    require(all(summary[k]==totals[k] for k in ("wins","calls","stored_saved")),"cold buffer totals differ")
    require(capacity["exact"]==1 and capacity["winner_capacity"]>=totals["winning_stored"] and
            0<=capacity["largest_winner"]<=max((r["old"]-1 for r in records),default=0),"invalid winner capacity")
    if candidate:
        require(summary["attempted"]<=capacity["growths"]<=min(3*summary["attempted"],summary["calls"]) and
                capacity["largest_winner"]<=capacity["peak_output"]<=2*max((r["old"]-1 for r in records),default=0),
                "reusable output buffer capacity or growth bound differs")
        if "copied_output" in capacity:
            require(0<=capacity["copied_output"]<=totals["winning_stored"],"final right-size copy bound differs")
    require(timing["full_ticks"]>=0 and timing["replay_ticks"]>=0 and timing["ticks_per_second"]>0,
            "invalid cold buffer timing")


def read_profile(path, prior, candidate):
    """Read exact ordered record receipts, arm summary, capacity and timing."""
    lines=path.read_text().splitlines()
    require(lines and lines[-1].startswith("buffer_complete retained_exact=1 selected_exact=1 ") and
            sum(x.startswith("buffer_complete ") for x in lines)==1,"missing retained reader")
    arms=[];record_lines=[];records=[];summary=None;capacity=None
    for line in lines[:-1]:
        if line.startswith("buffer_record "):
            require(summary is None,"record after arm summary")
            r=fields(line)
            # The all-zero digest is a string, not a decimal integer.
            r["digest"]=next(x.split("=",1)[1] for x in line.split() if x.startswith("digest="))
            records.append(r);record_lines.append(line)
        elif line.startswith("buffer_profile "):
            require(summary is None and len(arms)<2,"duplicate arm summary");summary=fields(line)
        elif line.startswith("buffer_capacity "):
            require(summary is not None and capacity is None,"capacity out of order");capacity=fields(line)
        elif line.startswith("buffer_cpu "):
            require(summary is not None and capacity is not None,"orphan arm timing")
            timing=fields(line)
            validate_arm(summary,records,capacity,timing,prior["arms"][len(arms)]["summary"],candidate)
            digest=sha256(("\n".join(record_lines)+"\n").encode()).hexdigest()
            arms.append(dict(summary=summary,record_sha256=digest,capacity=capacity,timing=timing))
            records=[];record_lines=[];summary=None;capacity=None
        else:raise ValueError("unexpected cold buffer receipt")
    require(len(arms)==2 and not records and summary is None,"incomplete cold buffer profile")
    return dict(name=path.name,sha256=sha256(path.read_bytes()).hexdigest(),arms=arms,complete=lines[-1])


def evaluate(baseline,candidate,prior):
    """Compare every exact receipt and summarize actual buffer counts separately."""
    expected={r["name"]:r for r in prior["reports"]}
    require({p.name for p in baseline.glob("*.log")}==set(expected)=={p.name for p in candidate.glob("*.log")},
            "cold buffer frozen profile inventory differs")
    reports=[];a=Counter();b=Counter()
    for name,profile in sorted(expected.items()):
        old=read_profile(baseline/name,profile,False);new=read_profile(candidate/name,profile,True)
        require(old["complete"]==new["complete"],"retained selection changed")
        for x,y in zip(old["arms"],new["arms"]):
            require(x["summary"]==y["summary"] and x["record_sha256"]==y["record_sha256"],"cold preset bytes or decisions differ")
            for arm,total in ((x,a),(y,b)):
                total.update({k:arm["summary"][k] for k in ("records","attempted","wins","calls","stored_saved","baseline","cold")})
                total["winner_capacity"]+=arm["capacity"]["winner_capacity"]
                total["largest_winner"]=max(total["largest_winner"],arm["capacity"]["largest_winner"])
                for k in ("full_ticks","replay_ticks"):total[k]+=arm["timing"][k]
            b["growths"]+=y["capacity"]["growths"]
            b["copied_output"]+=y["capacity"].get("copied_output",0)
            b["peak_output"]=max(b["peak_output"],y["capacity"]["peak_output"])
        reports.append(dict(name=name,baseline=old,candidate=new))
    return dict(baseline=a,candidate=b,reports=reports)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("baseline_prior","candidate_prior","baseline_holdout","candidate_holdout"):
        parser.add_argument(key,type=Path)
    args=parser.parse_args()
    receipt=json.loads((ROOT/"docs/evidence/cloud-group-settled-cold-2026-12-06.json").read_text())
    print(json.dumps({k:evaluate(getattr(args,"baseline_"+k),getattr(args,"candidate_"+k),v)
                      for k,v in receipt["report"].items()},indent=2))


if __name__=="__main__":main()
