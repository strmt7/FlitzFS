"""Reconcile exact successful preset replay and real staged-copy receipts."""
import argparse
from pathlib import Path
from collections import Counter
import hashlib
import json
from evaluate_advice_cadence import fields, require
from build_frozen_corpus import ROOT
from evaluate_cold_trial_reuse import frozen_large_sample_references, frozen_references, rows
from evaluate_cold_sampling import strata


def evaluate_shadow(directory):
    """Validate every actual selected sample and exact winning-preset replay."""
    base=json.loads((ROOT/'docs/evidence/cloud-cold-success-capacity-2026-12-06.json').read_text())
    stages, _ = frozen_large_sample_references()
    columns=base['sample_columns']
    names={f['name']:f for f in base['reports']}
    require({p.name for p in directory.glob('*.log')}==set(names),'profile inventory mismatch')
    totals=Counter();all_totals=Counter();portfolio=Counter();reports=[]
    for name,f in sorted(names.items()):
        path=directory/name
        lines=path.read_text().splitlines()
        require(lines and lines[-1].startswith('recipe_profile_complete retained_exact=1 selected_exact=1 ') and
                sum(l.startswith('recipe_profile_complete ') for l in lines)==1, 'missing or repeated exact profile completion')
        require(fields(lines[-1])['published']==stages[name][1]['groups'], 'ordinary grouping receipt differs')
        arms, summary, sample_rows = [], None, []
        for line in lines:
            if line.startswith('recipe_shadow '):
                require(summary is None and len(arms)<2,'duplicate header')
                summary, sample_rows = fields(line), []
            elif line.startswith('recipe_sample '):
                require(summary is not None,'orphan sample')
                sample_rows.append(fields(line))
            elif line.startswith('recipe_complete '):
                require(summary is not None,'orphan completion')
                complete=fields(line)
                old=f['arms'][len(arms)]
                for key in ('arm','unit','original','shadow','data_records','grouped_records','rank_samples','byte_admit','exact'):
                    require(summary[key]==old['summary'][key],f'{name} selected drift: {key}')
                reference=[dict(zip(columns,row)) for row in old['sample_rows']]
                require(len(sample_rows)==len(reference)==complete['unique']==old['complete']['unique'],'sample length mismatch')
                win_rows=[]
                for row,prior in zip(sample_rows,reference):
                    prior['object']=prior['object_delta']+base['object_domain_base']
                    require(all(row[k]==prior[k] for k in ('ordinal','object','logical','old','cold')) and row['exact']==1,'sample identity or price drift')
                    if row['cold']<row['old']:
                        require(row['stored']==row['cold']<row['limit']<=row['old'] and row['codec'] in (1,5,6) and row['level']>0 and row['calls']>0,'invalid recipe')
                        win_rows.append(row)
                    else:
                        require(not any(row[k] for k in ('stored','limit','codec','level')),'no-win receipt')
                        require(row['calls']>0 or row['old']<=16,'missing trial')
                expected=dict(wins=len(win_rows),replays=len(win_rows),calls=sum(r['calls'] for r in sample_rows),winning_calls=sum(r['calls'] for r in win_rows),logical=sum(r['logical'] for r in win_rows))
                require(all(complete[k]==v for k,v in expected.items()) and complete['exact']==1,'recipe work closure')
                require(max(complete['encoder_peak'],complete['replay_peak'])<=16*1024*1024,'memory limit')
                if old['actual_published']:
                    totals.update(expected)
                    totals['unique']+=len(sample_rows)
                    for r in win_rows:portfolio[(r['codec'],r['level'])]+=1
                all_totals.update(expected);all_totals['unique']+=len(sample_rows)
                arms.append(dict(summary=summary,complete=complete,published=old['actual_published'],samples=sample_rows))
                summary=None
            elif line.startswith('recipe_cpu '):
                require(summary is None and arms and 'timing' not in arms[-1],'unexpected timing')
                timing=fields(line)
                require(timing['ticks_per_sec']>0,'invalid time base')
                arms[-1]['timing']=timing
                if arms[-1]['published']:
                    totals.update(full_ticks=timing['full_ticks'],replay_ticks=timing['replay_ticks'])
        require(summary is None and len(arms)==2 and all('timing' in a for a in arms),'incomplete profile')
        reports.append(dict(name=name,sha256=hashlib.sha256(path.read_bytes()).hexdigest(),arms=arms))
    require(totals['wins']==470 and all_totals['wins']==518,'published winning cohort differs')
    return dict(totals=totals,all_totals=all_totals,portfolio={f'{k[0]}/{k[1]}':v for k,v in sorted(portfolio.items())},reports=reports)


def frozen_stage_references():
    """Derive winning sample counts from independently priced large/small data."""
    previous, _ = frozen_references()
    _, large_samples = frozen_large_sample_references()
    prior = json.loads((ROOT/"docs/evidence/cloud-cold-no-gain-reuse-2026-12-06.json").read_text())
    winners = {key: sum(r["cold"] < r["old"] for r in records) for key, records in large_samples.items()}
    small = prior["small_independent_price"]
    for f in small["reports"]:
        for a, stage in zip(f["arms"], previous["small"][f["name"]]):
            records = [dict(zip(small["record_columns"], row)) for row in a["record_rows"]]
            require(len(records) == stage["data_records"], "small selected record inventory differs")
            indices = (range(len(records)) if stage.get("phase11", 0) > stage["rank_samples"] else
                       [i for i, _ in strata(len(records), stage["rank_samples"])])
            winners[(f["name"], stage["arm"])] = sum(records[i]["cold"] < records[i]["stored"] for i in indices)
    evidence = {group: {(r["name"], r["arm"]): r for r in section["receipts"]}
                for group, section in prior["actual_reuse"].items()}
    return previous, winners, evidence


def compare_stage(before, after, expected):
    """Require unchanged complete stage receipts except counted portfolio reuse."""
    require(all(after.get(k) == v for k, v in before.items() if k != "cold_trials"),
            "old provider/selection/funding receipt changed")
    if not before["ready"]:
        require(before == after, "declined stage gained a completed receipt")
        return dict(full_before=0, full_after=0, recipe_attempts=0, recipe_reused=0)
    fields = ("cold_recipe_attempts", "cold_recipe_reused")
    require(set(after) == set(before)|set(fields), "unexpected stage receipt fields")
    require(after["cold_recipe_attempts"] == after["cold_recipe_reused"] == expected and
            before["cold_trials"]-after["cold_trials"] == expected, "portfolio reduction differs from exact sample inventory")
    return dict(full_before=before["cold_trials"], full_after=after["cold_trials"],
                recipe_attempts=after["cold_recipe_attempts"], recipe_reused=after["cold_recipe_reused"])


def evaluate_stage(baseline, candidate):
    """Compare all frozen published/declined stages and separate CPU timing."""
    previous, expected, evidence = frozen_stage_references()
    result = {}
    for group, selection in previous.items():
        totals, timings, receipts = Counter(), Counter(), []
        require({p.name for p in (candidate/group).glob("*.log")} == set(selection), "candidate profile inventory differs")
        for name, prior in sorted(selection.items()):
            left, right = baseline/group/name, candidate/group/name
            old, new = rows(left, "cold_stage"), rows(right, "cold_stage")
            require(len(old)==len(new)==len(prior)==2, "missing exact stage arms")
            clocks = [{r["arm"]:r for r in rows(p,"cold_stage_time")} for p in (left,right)]
            require(clocks[0].keys()==clocks[1].keys(), "changed timing inventory")
            hashes = [hashlib.sha256(p.read_bytes()).hexdigest() for p in (left,right)]
            for source, before, after in zip(prior, old, new):
                key = name, source["arm"]
                known = evidence[group][key]
                require(hashes[0]==known["hashes"][1], "baseline differs from committed stage log")
                require(all(before.get(k)==v for k,v in source.items()), "baseline changed original stage fields")
                require(before.get("cold_trials",0)==known.get("candidate_trials",0) and
                        before.get("cold_reused",0)==known.get("reused",0), "baseline no-gain receipt differs")
                counts = compare_stage(before, after, expected[key])
                totals.update(counts)
                totals.update(arms=1, funded=source["funded"], published=source["published"])
                item = dict(name=name, arm=source["arm"], hashes=hashes, **counts)
                if source["arm"] in clocks[0]:
                    x,y = [c[source["arm"]] for c in clocks]
                    require(x["ticks_per_second"]==y["ticks_per_second"]>0, "changed process clock")
                    label = "published" if source["published"] else "declined"
                    item.update(cpu_ticks=[x["cpu_ticks"],y["cpu_ticks"]], wall_ns=[x["wall_ns"],y["wall_ns"]],
                                ticks_per_second=x["ticks_per_second"])
                    timings.update({label+"_base_cpu_ticks":x["cpu_ticks"],label+"_candidate_cpu_ticks":y["cpu_ticks"],
                                    label+"_count":1,label+"_faster":int(y["cpu_ticks"]<x["cpu_ticks"])})
                receipts.append(item)
        result[group] = dict(totals=totals, timing=timings, receipts=receipts)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="mode", required=True)
    shadow = sub.add_parser("shadow")
    shadow.add_argument("directory",type=Path)
    stage = sub.add_parser("stage")
    stage.add_argument("baseline",type=Path)
    stage.add_argument("candidate",type=Path)
    args = parser.parse_args()
    print(json.dumps(evaluate_shadow(args.directory) if args.mode=="shadow" else
                     evaluate_stage(args.baseline,args.candidate),indent=2))


if __name__ == "__main__":
    main()
