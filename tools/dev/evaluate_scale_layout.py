"""Attribute actual complete selected-image size differences to verified records."""
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import re

from evaluate_advice_cadence import fields, require
from evaluate_numeric_collective import keyed
from evaluate_numeric_scale import read_profile


def read_layout(raw):
    """Validate a full inventory, its frozen scale scope and physical reconciliation."""
    lines=raw.decode("utf-8").splitlines()
    receipt=[line for line in lines if line.startswith(("numeric_scale ","numeric_scale_profile "))]
    require(len(receipt)==2,"missing exact scale receipt")
    scope=fields(receipt[0])
    profile=read_profile(("\n".join(receipt)+"\n").encode(),scope["cohort"],scope["families"],scope["unit"],
        "related" if scope["related"] else "unrelated",scope["order"],scope["policy"],scope["members_per_family"])
    layout,=[fields(line) for line in lines if line.startswith("scale_layout ")]
    members=keyed([fields(x) for x in lines if x.startswith("scale_member ")],("family","member"))
    bases=keyed([fields(x) for x in lines if x.startswith("scale_base ")],("object",))
    families=keyed([fields(x) for x in lines if x.startswith("scale_family ")],("family",))
    require(len(lines)==3+len(members)+len(bases)+len(families),"unexpected or duplicate layout row")
    def nonnegative(row,keys):
        require(all(isinstance(row[k],int) and row[k]>=0 for k in keys),"invalid layout charge or identity")
    nonnegative(layout,("image","data_payload","metadata_payload","overhead","data_marginal","objects"))
    for base in bases.values():
        base["source_family"]=int(base["source_family"])
        base["source_member"]=int(base["source_member"])
        require(isinstance(base["base_digest"],str) and re.fullmatch("[0-9a-f]{64}",base["base_digest"]),
                "invalid base digest")
        nonnegative(base,("object","stored","families","family"))
        source=(base["source_family"],base["source_member"])
        require(source==(-1,-1) or source in members,"invalid base source")
    require(profile["cpu_exact"]==profile["retained_exact"]==1 and profile["idle_io"]==0,
            "missing exact selected receipt")
    require(len(members)==scope["files"] and len(families)==scope["families"],
            "incomplete selected file/family inventory")
    width=scope["members_per_family"]
    require(set(families)==set(range(scope["families"])) and set(members)==
        {(f,m) for f in families for m in range(width or 2+f%4)},"different selected coordinates")
    occupied={r["object"] for r in members.values()}
    require(len(occupied)==len(members) and not occupied.intersection(bases) and 0 not in occupied and 0 not in bases,
            "duplicate or invalid selected object identity")
    used=defaultdict(set)
    for (family,_),member in members.items():
        nonnegative(member,("object","method","base","frame_bytes","stored"))
        require(0<member["stored"]<=member["frame_bytes"] and member["method"]<=6,"invalid member representation")
        if member["base"]:
            require(member["base"] in bases and member["method"]>0,"missing checked member dependency")
            used[member["base"]].add(family)
        else:require(member["method"]==0,"ordinary member has a group method")
    require(set(used)==set(bases) and all(bases[k]["families"]==len(v) and bases[k]["family"]==min(v)
            for k,v in used.items()),"base dependency census differs")
    require(profile["members"]==sum(bool(r["base"]) for r in members.values())
            and profile["bases"]==len(bases),"selected shared-base counts differ")
    require(2*(sum(r["stored"] for r in members.values())+sum(r["stored"] for r in bases.values()))
            ==layout["data_payload"],"data payload charges differ")
    require(layout["image"]==profile["grouped"]==layout["data_payload"]+
            layout["metadata_payload"]+layout["overhead"],"complete selected allocation differs")
    require(0<=layout["data_marginal"]<=layout["image"],"invalid all-data marginal")
    for family,row in families.items():
        nonnegative(row,("objects","mirrored_payload","marginal"))
        own=[r for (f,_),r in members.items() if f==family]
        ids={r["base"] for r in own if r["base"]}
        require(row["objects"]==len(own)+len(ids)
                and row["mirrored_payload"]==2*(sum(r["stored"] for r in own)+sum(bases[i]["stored"] for i in ids))
                and 0<=row["marginal"]<=layout["image"],"family charge differs")
    return dict(sha256=hashlib.sha256(raw).hexdigest(),scope=scope,profile=profile,layout=layout,
                members=members,bases=bases,families=families)


def compare(eager, delayed):
    """Return signed complete, base, member and per-family differences; positive means larger."""
    es,ds=eager["scope"],delayed["scope"]
    require({k:v for k,v in es.items() if k!="policy"}=={k:v for k,v in ds.items() if k!="policy"},
            "different logical file set")
    require(set(eager["members"])==set(delayed["members"]) and set(eager["families"])==set(delayed["families"]),
            "different selected inventory")
    global_delta={k:delayed["layout"][k]-eager["layout"][k] for k in
                  ("image","data_payload","metadata_payload","overhead","data_marginal","objects")}
    selector_delta=delayed["profile"]["grouped_head"]-eager["profile"]["grouped_head"]
    base_delta=2*(sum(r["stored"] for r in delayed["bases"].values())-sum(r["stored"] for r in eager["bases"].values()))
    member_delta=2*(sum(r["stored"] for r in delayed["members"].values())-sum(r["stored"] for r in eager["members"].values()))
    require(base_delta+member_delta==global_delta["data_payload"],"data delta differs")
    changes=[]
    for family in sorted(eager["families"]):
        def details(arm):
            members=[r for (f,_),r in sorted(arm["members"].items()) if f==family]
            ids={r["base"] for r in members if r["base"]}
            bases=sorted((arm["bases"][i]["base_digest"],arm["bases"][i]["stored"],
                          arm["bases"][i]["source_family"],arm["bases"][i]["source_member"]) for i in ids)
            return dict(bases=bases,members=[(r["member"],r["method"],r["frame_bytes"],r["stored"]) for r in members],
                        mirrored_payload=arm["families"][family]["mirrored_payload"],
                        marginal=arm["families"][family]["marginal"])
        a,b=details(eager),details(delayed)
        if a!=b:
            changes.append(dict(family=family,eager=a,delayed=b,
                  base_digest_changed={x[0] for x in a["bases"]}!={x[0] for x in b["bases"]}))
    return dict(scope={k:v for k,v in es.items() if k!="policy"},global_delta=global_delta,
                selector_delta=selector_delta,complete_delta=global_delta["image"]+selector_delta,
                base_payload_delta=base_delta,member_payload_delta=member_delta,
                families_changed=len(changes),base_digest_changed=sum(r["base_digest_changed"] for r in changes),
                families=changes,log_sha256=[eager["sha256"],delayed["sha256"]])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("eager",type=Path);parser.add_argument("delayed",type=Path)
    args=parser.parse_args()
    print(json.dumps(compare(read_layout(args.eager.read_bytes()),read_layout(args.delayed.read_bytes())),indent=2))
if __name__=="__main__":main()
