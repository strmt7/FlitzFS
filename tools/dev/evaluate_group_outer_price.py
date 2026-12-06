"""Compare exact same-base foreground inner-length and outer-stored method costs."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

from build_frozen_corpus import ROOT
from evaluate_advice_cadence import fields,require


def validate_member(row):
    """Reconcile actual, minimum-inner and exact outer price for one member."""
    require(row["exact"]==1 and row["base"]>0 and row["object"]>0 and
            all(1<=row[k]<=6 for k in ("actual_method","inner_method","outer_method")) and
            0<row["inner_bytes"]<=row["actual_inner"] and row["outer_inner"]>0,
            "invalid member method receipt")
    control=min(row["actual_stored"],row["inner_stored"])
    require(0<=row["outer_stored"]<=row["control_stored"]==control and
            (row["outer_stored"]==control or row["outer_inner"]>row["inner_bytes"]),"outer method price differs")
    win=row["outer_stored"]<control
    return dict(members=1,control_wins=int(control<row["actual_stored"]),outer_wins=int(win),
                actual_stored=row["actual_stored"],control_stored=control,outer_stored=row["outer_stored"],
                extra_inner=row["outer_inner"]-row["inner_bytes"] if win else 0)


def validate_arm(summary,members,prior,columns):
    """Bind the earlier selected inventory and the exact whole-image frontier."""
    old=prior["summary"]
    for key in ("arm","unit","groups","members","packed","packed_members"):
        require(summary[key]==old[key],"selected group inventory drift")
    require(summary["actual_end"]==old["selected_end"] and summary["actual_end"]>=summary["control_end"]>=summary["outer_end"] and
            summary["exact"]==1,"complete mirrored price differs")
    expected={dict(zip(columns,r))["base"]:dict(zip(columns,r))["members"] for r in prior["group_rows"]}
    require(len({r["object"] for r in members})==len(members) and Counter(r["base"] for r in members)==expected,
            "selected member inventory differs")
    totals=Counter();won=set()
    for row in members:
        item=validate_member(row);totals.update(item)
        if item["outer_wins"]:won.add(row["base"])
    require(all(summary[k]==totals[k] for k in ("members","control_wins","outer_wins","actual_stored","control_stored","outer_stored","extra_inner")) and
            summary["groups_won"]==len(won) and 0<=summary["trials"]<=6*summary["members"],"member price totals differ")
    return totals


def evaluate(directory,prior,columns):
    """Require exact prior grouped profile inventory and separate timing."""
    expected={f["name"]:f for f in prior["reports"]}
    require({p.name for p in directory.glob("*.log")}==set(expected),"outer profile inventory differs")
    totals={"4096":Counter(),"65536":Counter()};control_transitions=Counter();outer_transitions=Counter();reports=[]
    for name,f in sorted(expected.items()):
        p=directory/name;lines=p.read_text().splitlines()
        require(lines and lines[-1].startswith("outer_complete retained_exact=1 selected_exact=1 ") and
                sum(l.startswith("outer_complete ") for l in lines)==1,"missing exact retained readback")
        arms=[];members=[]
        for line in lines:
            if line.startswith("outer_member "):members.append(fields(line))
            elif line.startswith("outer_profile "):
                summary=fields(line);require(len(arms)<2,"duplicate selected arm")
                validate_arm(summary,members,f["arms"][len(arms)],columns)
                if summary["arm"]=="grouped":
                    totals[str(summary["unit"])].update({k:v for k,v in summary.items() if isinstance(v,int) and k not in ("unit","exact")})
                    for row in members:
                        if row["control_stored"]<row["actual_stored"]:
                            key=f'{row["actual_method"]}/{row["inner_method"]}'
                            control_transitions[key]+=1
                        if row["outer_stored"]<row["control_stored"]:
                            key=f'{row["inner_method"]}/{row["outer_method"]}'
                            outer_transitions[key]+=1
                arms.append(dict(summary=summary,members=members));members=[]
            elif line.startswith("outer_cpu "):
                require(arms and "timing" not in arms[-1],"unexpected profile timing")
                timing=fields(line);require(timing["ticks"]>=0 and timing["ticks_per_second"]>0,"invalid process clock")
                arms[-1]["timing"]=timing
        require(not members and len(arms)==2 and all("timing" in a for a in arms),"incomplete selected arms")
        reports.append(dict(name=name,sha256=sha256(p.read_bytes()).hexdigest(),arms=arms))
    return dict(totals=totals,control_transitions=control_transitions,outer_transitions=outer_transitions,reports=reports)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mixed",type=Path);parser.add_argument("multiversion",type=Path);args=parser.parse_args()
    prior=json.loads((ROOT/"docs/evidence/cloud-group-section-placement-2026-12-06.json").read_text())
    print(json.dumps({k:evaluate(getattr(args,k),v,prior["group_columns"]) for k,v in prior["report"].items()},indent=2))


if __name__=="__main__":main()
