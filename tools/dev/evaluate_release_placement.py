"""Evaluate observed protected-record release and bounded region placement."""
from bisect import bisect_left
from collections import defaultdict
from dataclasses import dataclass,field
from statistics import median_low
import math
import json
from pathlib import Path
import argparse
import collections
import hashlib

from evaluate_advice_cadence import require



KEY=("image","begin","object","primary","peer","header","stored","stream")
FIELDS=("kind","inode","block","base","generation")

def fields(line):
    """Decode an exact census row without coercing hexadecimal identities."""
    out={}
    for word in line.split()[1:]:
        key,value=word.split("=",1)
        out[key]=value if key=="image" else int(value)
    return out

def load(path):
    """Load a complete frozen 56-event paired edit trace."""
    events=[]; records=[]; metadata=[]
    for line in path.read_text().splitlines():
        if line.startswith("release_event "):
            event=fields(line)
            require(event["event"]==len(events), 'invalid release observation or region accounting')
            events.append(event);records.append({});metadata.append(None)
        elif line.startswith("release_record "):
            row=fields(line);i=row["event"]
            require(i==len(events)-1 and metadata[i] is None, 'invalid release observation or region accounting')
            key=tuple(row[k] for k in KEY)
            require(key not in records[i] and row["mask"] and row["mask"]<=31, 'invalid release observation or region accounting')
            require(row["peer"] and row["stream"] and row["protected"]==2*(row["header"]+row["stored"]),
                    "invalid mirrored record charge")
            records[i][key]=row
        elif line.startswith("release_metadata "):
            row=fields(line);i=row["event"];require(i==len(events)-1 and metadata[i] is None, 'invalid release observation or region accounting')
            metadata[i]=row
        else:
            raise ValueError("non-census or failure output: "+line[:120])
    require(len(events)==56 and all(metadata), "incomplete paired release trace")
    phases=[phase for cycle in range(8) for phase in ([0]+[1]*8+[2,3] if cycle<4 else [0,2,3])]
    require([e["phase"] for e in events]==phases, "changed observation schedule")
    require([e["edits"] for e in events if e["phase"]==1]==list(range(1,33)), 'invalid release observation or region accounting')
    require([e["cycle"] for e in events if e["phase"]==0]==list(range(1,9)), 'invalid release observation or region accounting')
    require(len([e for e in events if e["phase"]==2])==8, 'invalid release observation or region accounting')
    require(all(e["logical"]==e["edits"]*3119 for e in events), 'invalid release observation or region accounting')
    for i,e in enumerate(events):
        require(len(records[i])+metadata[i]["count"]==e["records"], 'invalid release observation or region accounting')
        require((e["pinned"]>0)==(e["phase"] in (0,1)), 'invalid release observation or region accounting')
        require(all(bool(r["mask"]&16)<=bool(e["pinned"]) for r in records[i].values()), 'invalid release observation or region accounting')
    return events,records,metadata

def analyze(path):
    """Derive first observed release with separate left and right censoring."""
    events,observations,metadata=load(path)
    lives={};previous=set()
    for i,records in enumerate(observations):
        for key in previous-records.keys():
            require(lives[key]["released"] is None, 'invalid release observation or region accounting')
            lives[key]["released"]=i
        for key,row in records.items():
            if key not in lives:
                lives[key]=dict(key=key,birth=i,last=i,released=None,charge=row["protected"],cls=tuple(row[k] for k in FIELDS),
                    selected_last=None,published_last=None,pinned_last=None)
            life=lives[key]
            require(life["released"] is None, "record reappeared after inferred release")
            require(row["protected"]==life["charge"], 'invalid release observation or region accounting')
            cls=tuple(row[k] for k in FIELDS)
            if cls[0]:
                require(life["cls"][0]==0 or life["cls"]==cls, 'invalid release observation or region accounting')
                life["cls"]=cls
            life["last"]=i
            for name,mask in (("selected_last",1),("published_last",15),("pinned_last",16)):
                if row["mask"]&mask:life[name]=i
        previous=set(records)
    counts=collections.Counter();charges=collections.Counter()
    for life in lives.values():
        left=life["birth"]==0
        right=life["released"] is None
        kind=life["cls"][0]
        label=(kind,left,right)
        counts[label]+=1;charges[label]+=life["charge"]
    peak=max(sum(r["protected"] for r in obs.values()) for obs in observations)
    return events,observations,lives,dict(records=len(lives),events=len(events),peak_live_data=peak,
        charge_by_kind_and_censor=[[*k,n,charges[k]] for k,n in sorted(counts.items())],
        metadata_peak=max(r["protected"] for r in metadata))


CUTS={1:(),2:(4,),4:(1,4,8),8:(1,2,4,8,16,24,32)}
UNITS=(256*1024,1024*1024,4*1024*1024)

@dataclass
class Region:
    used:int=0
    records:dict=field(default_factory=dict)
    @property
    def live(self):return sum(self.records.values())

class Regions:
    """Fixed-capacity append/reset/copy shadow with one reserved scratch region."""

    def __init__(self,size,count,streams):
        self.size=size;self.count=count;self.streams=streams
        self.regions=[Region() for _ in range(count)]
        self.open={};self.location={}
        self.copy_bytes=0;self.copy_records=0;self.closed_padding=0
        self.peak=1;self.peak_records=0;self.new_bytes=0;self.cleanings=0
    def close(self,stream):
        i=self.open.pop(stream,None)
        if i is not None:
            self.closed_padding+=self.size-self.regions[i].used
            if not self.regions[i].records:self.regions[i]=Region()
    def append(self,key,charge,stream):
        if charge>self.size:return False
        i=self.open.get(stream)
        if i is not None and self.regions[i].used+charge>self.size:
            self.close(stream);i=None
        if i is None:
            free=[n for n,r in enumerate(self.regions) if not r.used]
            if len(free)>1:i=free[0]
            elif len(free)==1:
                opened=set(self.open.values())
                victims=[(r.live,n) for n,r in enumerate(self.regions)
                         if r.used and n not in opened and r.live+charge<=self.size]
                if not victims:return False
                _,victim=min(victims);i=free[0]
                old=self.regions[victim]
                self.regions[i]=Region(old.live,dict(old.records))
                for k in old.records:self.location[k]=i
                self.copy_bytes+=old.live;self.copy_records+=len(old.records);self.cleanings+=1
                self.regions[victim]=Region()
            else:return False
            self.open[stream]=i
        region=self.regions[i]
        region.records[key]=charge;region.used+=charge
        self.location[key]=i;self.new_bytes+=charge
        self.peak=max(self.peak,sum(bool(r.used) for r in self.regions)+1)
        self.peak_records=max(self.peak_records,len(self.location))
        require(self.peak<=self.count and len(self.open)<=self.streams, 'invalid release observation or region accounting')
        return True
    def release(self,key):
        i=self.location.pop(key);r=self.regions[i];del r.records[key]
        if not r.records:
            for s,where in list(self.open.items()):
                if where==i:del self.open[s]
            self.regions[i]=Region()
    def finish(self):
        return dict(new_bytes=self.new_bytes,copy_read_bytes=self.copy_bytes,copy_write_bytes=self.copy_bytes,
                    copied_records=self.copy_records,cleanings=self.cleanings,closed_padding=self.closed_padding,
                    peak_regions_including_reserve=self.peak,peak_map_records=self.peak_records,
                    final_allocated_bytes=sum(bool(r.used) for r in self.regions)*self.size,
                    final_live_bytes=sum(r.live for r in self.regions),final_open=len(self.open))

def interval(events,life,to):
    return events[to]["edits"]-events[life["birth"]]["edits"]

def order(k):
    # Within an event this is observed virtual order, not provider writes.
    return k[1],k[3],k[4],k[2]

def simulate(events,obs,lives,size,count,streams,policy):
    """Apply a causal policy, or the clearly marked future-known comparison."""
    alloc=Regions(size,count,streams)
    prior=set();last_birth={};revisit=defaultdict(list);effective=defaultdict(list);roles=defaultdict(list)
    cuts=CUTS[streams]
    failures=[]
    for i,event in enumerate(events):
        current=set(obs[i])
        born=sorted(current-prior,key=order)
        released=prior-current
        if i and policy.startswith("order_"):
            def rank(key):
                row=obs[i][key]
                role,owner,block,base=(row[k] for k in ("kind","inode","block","base"))
                owner_key=(owner,block)
                closure=(key[0],key[1],base if base else row["object"])
                if policy=="order_closure":
                    return (closure,order(key))
                if policy=="order_predicted":
                    if role==4:dist=math.inf
                    elif owner and effective[owner_key]:dist=median_low(effective[owner_key])
                    elif role and roles[role]:dist=median_low(roles[role])
                    else:dist=math.inf
                elif policy=="order_oracle":
                    life=lives[key]
                    dist=interval(events,life,life["released"]) if life["released"] is not None else math.inf
                else:raise ValueError(policy)
                return (dist,closure,order(key))
            # Keep original initial order; reorder only within one observed
            # publication batch. No new region or payload buffer is granted.
            born.sort(key=rank)
        for key in born:
            life=lives[key]
            row=obs[i][key]
            # Do not classify an initially alternate-only record using a later selected observation.
            role,owner,block=(row[k] for k in ("kind","inode","block"))
            owner_key=(owner,block)
            if i==0 or policy=="single" or policy.startswith("order_"):stream=0
            elif policy=="oracle":
                dist=(interval(events,life,life["released"]) if life["released"] is not None else math.inf)
                stream=bisect_left(cuts,dist)
            elif policy=="recency":
                dist=median_low(revisit[owner_key]) if owner and revisit[owner_key] else math.inf
                stream=bisect_left(cuts,dist)
            elif policy=="dependency":
                if role==4:dist=math.inf
                elif owner and effective[owner_key]:dist=median_low(effective[owner_key])
                elif role and roles[role]:dist=median_low(roles[role])
                else:dist=math.inf
                stream=bisect_left(cuts,dist)
            else:raise ValueError(policy)
            if not alloc.append(key,life["charge"],stream):
                result=alloc.finish();result.update(admitted=False,failure_event=i,failed_record=key)
                return result
        # Histories become visible only at the acknowledgement boundary.
        for key in born:
            row=obs[i][key];owner_key=(row["inode"],row["block"])
            if owner_key[0]:
                if owner_key in last_birth and event["edits"]>last_birth[owner_key]:
                    revisit[owner_key].append(event["edits"]-last_birth[owner_key])
                last_birth[owner_key]=event["edits"]
        for key in sorted(released,key=order):
            life=lives[key]
            alloc.release(key)
            if life["birth"]!=0:
                role,owner,block,_,_=life["cls"]
                dist=interval(events,life,i)
                if owner:effective[owner,block].append(dist)
                if role:roles[role].append(dist)
        require(set(alloc.location)==current, 'invalid release observation or region accounting')
        prior=current
    result=alloc.finish();result.update(admitted=True,failure_event=None)
    return result

def compare(path):
    """Check preserved dependency closure, then replay all capacity-matched arms."""
    events,obs,lives,summary=analyze(path)
    # A record release is first effective absence, not merely no longer selected.
    charge_delay=0;delay_rows=0;pin_only=0
    for i,records in enumerate(obs):
        bases=defaultdict(int)
        for key,r in records.items():
            if r["kind"]==4:bases[key[0],key[1],r["object"]]|=r["mask"]
        for key,r in records.items():
            if r["kind"] in (2,3):
                require((bases[key[0],key[1],r["base"]]&r["mask"])==r["mask"], "published or pinned group lacks observed base")
            if r["mask"]==16:pin_only+=r["protected"]
    for life in lives.values():
        if life["selected_last"] is not None and life["released"] is not None:
            first_missing=life["selected_last"]+1
            if first_missing<life["released"]:
                delay_rows+=1
                charge_delay+=life["charge"]*(events[life["released"]]["edits"]-events[first_missing]["edits"])
    peak_union=max(sum(lives[k]["charge"] for k in set(obs[i-1])|set(obs[i]))
                   for i in range(1,len(obs)))
    rows=[]
    for size in UNITS:
        for slack in (1,2,4,8):
            count=(peak_union+size-1)//size+1+slack
            for streams in (1,2,4,8):
                for policy in (("single","order_closure","order_predicted","order_oracle") if streams==1 else ("recency","dependency","oracle")):
                    result=simulate(events,obs,lives,size,count,streams,policy)
                    rows.append(dict(region=size,count=count,slack=slack,streams=streams,policy=policy,**result))
    return dict(file=path.name,summary=summary,peak_adjacent_union=peak_union,delayed_release_records=delay_rows,
                delayed_release_byte_edits=charge_delay,pin_only_byte_observations=pin_only,comparisons=rows)



def evaluate(folder):
    """Require all actual paired outputs unchanged before interpreting the shadow."""
    datasets=("cmake","sqlite","go-postgresql")
    scopes={f"{d}-{u}-{o}-pairs-{a}" for d in datasets for u in (4096,65536)
            for o in ("clustered","alternating") for a in ("independent","grouped")}
    require({p.name.removesuffix(".census.log") for p in folder.glob("*.census.log")}==scopes,
            "release profile inventory changed")
    results=[]
    for scope in sorted(scopes):
        census=folder/f"{scope}.census.log"
        baseline=(folder/f"{scope}.baseline.log").read_bytes()
        selected=(folder/f"{scope}.stdout.log").read_bytes()
        require(baseline==selected and b"PASS selected_cpu_exact=1 retained_cpu_exact=1 independent_reopen_writes=0" in selected,
                "census changed the selected or retained profile")
        report=compare(census)
        report["census_sha256"]=hashlib.sha256(census.read_bytes()).hexdigest()
        report["selected_sha256"]=hashlib.sha256(selected).hexdigest()
        results.append(report)
    return results


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs",type=Path)
    args=parser.parse_args()
    print(json.dumps(evaluate(args.logs),indent=2))


if __name__=="__main__":
    main()
