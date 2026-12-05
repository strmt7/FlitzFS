"""Compare equal-work cold screening policies on exact selected record prices."""

from pathlib import Path
from fractions import Fraction as F
from collections import Counter
from bisect import bisect_right
from itertools import accumulate
import argparse
import hashlib
import json
from evaluate_advice_cadence import fields,require

def strata(length,n):
    """Split the ordinal or protected-byte domain into disjoint intervals."""
    require(0 < n <= length, "invalid sample domain")
    return [((length//n)*i+min(i,length%n)+(length//n+(i<length%n))//2,
             length//n+(i<length%n)) for i in range(n)]

def policies(rows,n):
    """Return existing and alternative gates, exact fractions and unique work."""
    require(2 <= n <= len(rows) and all(0 <= r["cold"] <= r["stored"] and r["logical"] > 0 for r in rows),
            "invalid selected data price")
    charge=[r['stored']+128 for r in rows]
    saved=[r['stored']-r['cold'] for r in rows]
    total=sum(charge);ends=list(accumulate(charge))
    rank=lambda k:[(at,width) for at,width in strata(len(rows),k)]
    byte=lambda k:[(bisect_right(ends,at),width) for at,width in strata(total,k)]
    def ratio_rank(samples,weighted=False):
        return F(sum(saved[i]*(w if weighted else 1) for i,w in samples),
                 sum(charge[i]*(w if weighted else 1) for i,w in samples))
    def ratio_byte(samples):
        return sum(F(saved[i]*w,charge[i]) for i,w in samples)/total
    def receipt(samples,ratio):
        indices=sorted({i for i,_ in samples})
        return dict(admit=int(ratio>=F(1,32)),ratio_ppm=int(ratio*1000000),
            unique=len(indices),decoded=sum(rows[i]['logical'] for i in indices if rows[i]['stored']>16),
            indices=indices,slots=samples)
    r=rank(n);b=byte(n);hr=rank((n+1)//2);hb=byte(n//2)
    r1=ratio_rank(hr,True);b1=ratio_byte(hb)
    return dict(rank=receipt(r,ratio_rank(r)),rank_width=receipt(r,ratio_rank(r,True)),
        byte=receipt(b,ratio_byte(b)),hybrid_mean=receipt(hr+hb,(r1+b1)/2),
        hybrid_min=receipt(hr+hb,min(r1,b1))),F(sum(saved),total)

def evaluate(directory, sizes, cohorts=("training", "holdout")):
    """Require the full named matrix and reconcile every exact selected record."""
    reports=[]
    files=[directory/f"{cohort}-{size}-{order}-{unit}.log"
           for cohort in cohorts for size in sizes
           for order in ("named-first","named-last","interleave") for unit in (4096,65536)]
    for f in sorted(files):
        lines=f.read_text().splitlines()
        require(any(l.startswith('cold_sampling_complete retained_exact=1 selected_exact=1 ') for l in lines),'missing exact selection')
        arms=[];summary=None;rows=[]
        def arm():
            require(summary and summary["exact"] == 1 and len(rows)==summary["data_records"],
                    "incomplete selected inventory")
            require(summary["original"] >= summary["shadow"] and
                    sum(r["marker"] in ("FLTXPD01","FLTXPD02") for r in rows)==summary["grouped_records"],
                    "invalid selected allocation or roles")
            require(len({r['object'] for r in rows})==len(rows) and all(rows[i]['object']<rows[i+1]['object'] for i in range(len(rows)-1)),'record order')
            require(sum(r['stored'] for r in rows)==summary['original_charge'] and sum(r['cold'] for r in rows)==summary['shadow_charge'],'charge closure')
            n=summary['rank_samples'];require(n==min(len(rows),2*len(rows).bit_length()),'sample inventory')
            s=strata(len(rows),n)
            require(sum(rows[i]['stored']+128 for i,_ in s)==summary['rank_compared'] and sum(rows[i]['stored']-rows[i]['cold'] for i,_ in s)==summary['rank_saved'],'rank baseline')
            p,ratio=policies(rows,n)
            require(p['rank']['admit']==summary['rank_admit'],'rank gate drift')
            gain=summary['original']-summary['shadow']
            material=ratio>=F(1,32) and gain>=max(summary['unit']*2,(summary['original']+31)//32)
            return dict(summary=summary,exact_ratio_ppm=int(ratio*1000000),complete_gain=gain,material=int(material),policies=p,rows=rows)
        for l in lines:
            if l.startswith('cold_sampling '):
                if summary:arms.append(arm())
                summary=fields(l);rows=[]
            elif l.startswith('cold_sample_trial '):rows.append(fields(l))
        if summary:arms.append(arm())
        require([a['summary']['arm'] for a in arms]==['independent','grouped'],'missing arms')
        reports.append(dict(name=f.name,sha256=hashlib.sha256(f.read_bytes()).hexdigest(),arms=arms))
    totals={}
    for cohort in cohorts:
        t={}
        for r in reports:
            if not r['name'].startswith(cohort+'-'):continue
            for a in r['arms']:
                for k,v in a['policies'].items():
                    c=t.setdefault(k,Counter());c.update(arms=1,material=a['material'],admitted=v['admit'],
                        material_missed=a['material'] and not v['admit'],nonmaterial_admit=not a['material'] and v['admit'],
                        bytes_missed=a['complete_gain'] if a['material'] and not v['admit'] else 0,
                        unique=v['unique'],decoded=v['decoded'],abs_error_ppm=abs(a['exact_ratio_ppm']-v['ratio_ppm']))
        totals[cohort]=t
    return dict(schema=1,totals=totals,reports=reports)
def stage_rows(path):
    """Read the exact two real funded-stage arms in their selected order."""
    raw = path.read_bytes()
    rows = [fields(line) for line in raw.decode().splitlines() if line.startswith("cold_stage ")]
    require([r["arm"] for r in rows] == ["independent", "grouped"], "missing actual stage arms")
    return rows, hashlib.sha256(raw).hexdigest()


def compare_stage_arm(shadow, before, after):
    """Check fixed source/funding identity, integer byte gate and actual publication."""
    s = shadow["summary"]
    for k in ("original", "shadow", "data_records", "grouped_records", "rank_samples",
              "rank_compared", "rank_saved", "rank_admit"):
        require(before[k] == after[k] == s[k], f"actual stage source drift: {k}")
    for k in ("arm", "unit", "input", "settled", "funded", "groups", "members", "bases"):
        require(before[k] == after[k], f"actual stage funding or binding drift: {k}")
    require(before["exact"] == after["exact"] == 1 and s["data_records"] > 64, "invalid actual selected stage")
    rows = shadow["rows"]
    byte = shadow["policies"]["byte"]
    charge = sum(r["stored"]+128 for r in rows)
    saving = sum(width*(rows[i]["stored"]-rows[i]["cold"])//(rows[i]["stored"]+128)
                 for i, width in byte["slots"])
    admit = int(saving >= (charge+31)//32)
    require(admit == byte["admit"] and after["byte_admit"] == admit and
            after["byte_compared"] == charge and after["byte_saved"] == saving and
            after["byte_unique"] == byte["unique"] and after["byte_decoded"] == byte["decoded"],
            "checked protected-byte gate differs from frozen price")
    for r, policy in ((before, before["rank_admit"]), (after, admit)):
        expected = int(r["funded"] and policy and r["shadow"] < r["original"])
        require(r["published"] == expected == r["ready"] and
                r["selected"] == (r["shadow"] if expected else r["original"]), "actual selected decision differs")
        require(not r["source_writes"] and not r["source_fences"], "source was modified during stage")
        require(r["phase11"] == (r["rank_samples"] if r["funded"] else 0), "nominal sample count changed")
        if not expected:
            require(r["next_settlement"] == r["settled"] and
                    all(not r[f"{area}_{metric}"] for area in ("target", "advice", "head")
                        for metric in ("writes", "fences")), "decline crossed write boundary")
    if before["published"] and after["published"]:
        for k in ("target_writes", "advice_writes", "head_writes", "next_settlement"):
            require(before[k] == after[k], f"unchanged publication work drift: {k}")
    delta = {key: before[key]-after[key] for key in ("selected", "source_reads", "source_calls", "target_reads",
             "target_calls", "target_writes", "advice_reads", "advice_writes", "head_reads", "head_writes",
             "next_settlement")}
    kind = "tie"
    if before["published"] != after["published"]:
        kind = ("material_" if shadow["material"] else "nonmaterial_")+("gain" if after["published"] else "loss")
    return dict(delta=delta, kind=kind)


def compare_stages(reports, baseline, candidate):
    """Reconcile real rank and protected-byte stage receipts for every frozen arm."""
    totals, changes, files = Counter(), Counter(), []
    for f in reports:
        before, before_hash = stage_rows(baseline/f["name"])
        after, after_hash = stage_rows(candidate/f["name"])
        arms = []
        for shadow, old, new in zip(f["arms"], before, after):
            result = compare_stage_arm(shadow, old, new)
            totals.update(result["delta"])
            changes.update([result["kind"]])
            arms.append(dict(arm=old["arm"], material=shadow["material"], before=old, after=new, **result))
        files.append(dict(name=f["name"], baseline_sha256=before_hash, candidate_sha256=after_hash, arms=arms))
    return dict(schema=1, receipts=len(files)*2, totals=totals, changes=changes, reports=files)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("primary",type=Path)
    parser.add_argument("boundary",type=Path)
    parser.add_argument("--confirmation",type=Path)
    parser.add_argument("--funded-baseline",type=Path)
    parser.add_argument("--funded-candidate",type=Path)
    args=parser.parse_args()
    require(bool(args.funded_baseline) == bool(args.funded_candidate), "both actual stage directories required")
    result=dict(primary=evaluate(args.primary,(8192,65536)),boundary=evaluate(args.boundary,(16384,28672)))
    if args.confirmation:
        result["confirmation"]=evaluate(args.confirmation,(8192,16384,28672,65536),("third",))
    if args.funded_baseline:
        result["actual_stages"]=compare_stages([f for v in result.values() for f in v["reports"]],
                                               args.funded_baseline,args.funded_candidate)
    print(json.dumps(result,indent=2))


if __name__=="__main__":
    main()
