"""Compare actual selected scale images over frozen logical read requests."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

from evaluate_advice_cadence import fields, require
from evaluate_numeric_collective import keyed
from evaluate_numeric_scale import read_profile
from evaluate_ordinal_read_trace import MODES
from evaluate_ordinal_deferred import PRIOR, VARIABLE, UNITS, ORDERS, POLICIES
from evaluate_fine_delayed import DUAL

TRACES = ("whole", "hot", "family", "interleaved")
COUNTERS = ("open_read_bytes", "open_read_calls", "open_fences", "range_read_bytes", "range_read_calls")
WRITES = ("open_write_bytes", "range_write_bytes", "range_fences")


def traces(raw, families):
    """Validate one exact selected image's complete read-only API/trace matrix."""
    rows=keyed([fields(line) for line in raw.decode("utf-8").splitlines() if line.startswith("read_trace ")],
               ("mode","trace"))
    require(set(rows)=={(m,t) for m in MODES for t in TRACES},"read trace matrix incomplete")
    for (mode,trace),row in rows.items():
        requests=2*min(families,16) if trace=="whole" else 256
        logical=requests*(65536 if trace=="whole" else 128)
        require(row["arm"]=="selected" and (row["requests"],row["logical_bytes"])==(requests,logical),
                "logical selected read workload differs")
        require(row["exact"]==1 and not any(row[k] for k in WRITES) and
                row["open_fences"]==int(mode=="retained"),"read trace changed data/backing or admission fence")
        require(all(isinstance(row[k],int) and row[k]>=0 for k in COUNTERS),"invalid provider read accounting")
    return rows


def compare(eager, delayed, relation):
    """Return signed read-work savings, explicitly retaining every regression."""
    require(eager.keys()==delayed.keys(),"changed trace matrix")
    result={}
    for key,a in eager.items():
        b=delayed[key]
        require(a.keys()==b.keys() and all(a[k]==b[k] for k in a if k not in COUNTERS),
                "changed logical trace or read-only contract")
        if relation=="unrelated":require(a==b,"unrelated selected read control changed")
        result["/".join(key)]={k:a[k]-b[k] for k in COUNTERS}
    return result


def evaluate(logs, baseline):
    """Require original selected rows byte-identical before interpreting trace counters."""
    reports=[];aggregate={};expected=set()
    for cohort,families,width in (*PRIOR,*VARIABLE,*DUAL):
        for unit in UNITS:
            for relation in ("related","unrelated"):
                if relation=="unrelated" and not (cohort=="crossed_dual" and width==0):continue
                for order in ORDERS:
                    scope=dict(cohort=cohort,families=families,width=width,unit=unit,relation=relation,order=order)
                    arms=[];read_rows=[];hashes=[]
                    for policy in POLICIES:
                        name=f"{cohort}-{families}-{width}-{unit}-{relation}-{order}-{policy}.log"
                        expected.add(name)
                        raw=(logs/name).read_bytes();hashes.append(hashlib.sha256(raw).hexdigest())
                        selected=b"".join(line for line in raw.splitlines(keepends=True)
                            if line.startswith((b"numeric_scale ",b"numeric_scale_profile ")))
                        require(selected==(baseline/name).read_bytes(),"instrumentation changed selected profile")
                        arms.append(read_profile(selected,cohort,families,unit,relation,order,policy,width))
                        read_rows.append(traces(raw,families))
                    savings=compare(*read_rows,relation)
                    for key,row in savings.items():
                        if relation!="related":continue
                        target=aggregate.setdefault(str(unit)+"/"+key,Counter())
                        target.update(row)
                        target["wins"]+=row["range_read_bytes"]>0
                        target["losses"]+=row["range_read_bytes"]<0
                        target["ties"]+=row["range_read_bytes"]==0
                    reports.append(dict(scope=scope,hashes=hashes,savings=savings,
                        eager_reads={"/".join(k):[v[c] for c in COUNTERS] for k,v in read_rows[0].items()},
                        delayed_reads={"/".join(k):[v[c] for c in COUNTERS] for k,v in read_rows[1].items()},
                        selected=[{k:a[k] for k in ("grouped","grouped_head","members","bases","sha256")} for a in arms]))
    require({p.name for p in logs.glob("*.log")}==expected,"unexpected profile scope")
    return dict(schema=1,provider_counter_columns=COUNTERS,profiles=2*len(reports),trace_rows=24*len(reports),
                reports=reports,related_savings=aggregate)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs",type=Path)
    parser.add_argument("baseline",type=Path)
    args=parser.parse_args()
    print(json.dumps(evaluate(args.logs,args.baseline),indent=2))


if __name__=="__main__":
    main()
