"""Pure exact selection/argv boundary; no compiler/source scan or hosted execution."""
import copy
import hashlib
import json
from pathlib import Path
import sys
import types

ACTOR_PIN=(23982,"f9a273b2cbe7909a1fd561c44a3397820c43a9931cfa7a9b062f85d72a2d5208")
POLICY_PIN=(164932,"2ec82aedc845f3aff3aecc4bebbac54eb5bbc4e80d60658fc61af3e123e16b4b")


def need(ok):
    if not ok:raise AssertionError("selected analyzer test")


def read(path,pin):
    p=Path(path);need(p.is_file() and not p.is_symlink())
    b=p.read_bytes();need((len(b),hashlib.sha256(b).hexdigest())==pin)
    return b


def refuse(fn):
    try:fn()
    except ValueError:return 1
    raise AssertionError("directed selected admission accepted")


def main():
    need(len(sys.argv)==3 and sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode and not sys.flags.optimize)
    raw=read(sys.argv[1],ACTOR_PIN);m=types.ModuleType("exact_analyzer_selection")
    exec(compile(raw,sys.argv[1],"exec",dont_inherit=True,optimize=0),m.__dict__)
    policy=json.loads(read(sys.argv[2],POLICY_PIN).decode("utf-8"))["configured"]
    source="/fixture/source";build=source+"/build-portable";reports="/fixture/reports"
    compiler={"c":"/fixture/llvm/bin/clang","cxx":"/fixture/llvm/bin/clang++"}
    rows=[]
    for target,src,lang,obj,flags in policy:
        args=[compiler[lang],*(x.replace("@SOURCE@",source) for x in flags)]
        rows.append({"source":source+"/"+src,"target":target,"object":build+"/"+obj,"directory":build,"report":"","argv":args})
    rows.sort(key=lambda r:r["object"])
    for i,r in enumerate(rows):
        r["report"]=reports+f"/unit-{i:05d}.sarif"
        r["argv"]+=["--analyze","-Xanalyzer","-analyzer-output=sarif","-o",r["report"],r["source"]]
    pilot=m.select("pilot",rows,policy,source,build)
    need(len(pilot)==3 and {(rows[i]["target"],rows[i]["source"][len(source)+1:]) for i in pilot}==set(m.PILOT))
    all_shards=[m.select(str(i),rows,policy,source,build) for i in range(8)]
    need([len(x) for x in all_shards]==[21]*7+[18] and [i for x in all_shards for i in x]==list(range(165)))
    for i,r in enumerate(rows):
        dep=f"/fixture/work/unit-{i:05d}.d"
        d,a,t=m.commands(r,i,dep,compiler)
        need(a==r["argv"] and d==a[:-6]+["-M","-MF",dep,"-MT",t,r["source"]]
             and t==f"flitz_clang_unit_{i:04d}" and "--analyze" not in d and "-c" not in d)
    bad=0
    for value in ("off","8","-1","00","1\n","pilot ","all",True,None):
        bad+=refuse(lambda value=value:m.select(value,rows,policy,source,build))
    for mutation in ("duplicate","source","object","order","short"):
        changed=copy.deepcopy(rows)
        if mutation=="duplicate":changed[0]=copy.deepcopy(changed[1])
        elif mutation=="source":changed[0]["source"]="/foreign.cpp"
        elif mutation=="object":changed[0]["object"]=build+"/foreign.o"
        elif mutation=="order":changed[0],changed[1]=changed[1],changed[0]
        else:changed.pop()
        bad+=refuse(lambda changed=changed:m.select("pilot",changed,policy,source,build))
    i=pilot[0];dep=f"/fixture/work/unit-{i:05d}.d"
    for mutation in ("compiler","mode","output","source","extra","index","deps"):
        r=copy.deepcopy(rows[i]);j=i;d=dep
        if mutation=="compiler":r["argv"][0]="/foreign/bin/clang"
        elif mutation=="mode":r["argv"][-6]="-c"
        elif mutation=="output":r["argv"][-2]="/foreign.sarif"
        elif mutation=="source":r["argv"][-1]="/foreign.cpp"
        elif mutation=="extra":r["foreign"]=True
        elif mutation=="index":j=-1
        else:d="/fixture/work/wrong.d"
        bad+=refuse(lambda r=r,j=j,d=d:m.commands(r,j,d,compiler))
    need(bad==21)
    print("CLANG_FS_L0_ANALYZER_SELECTION_R2 synthetic_rows=165 shards=8 pilot=3 command_rows=165 refused=21 compiler=NO analysis=NO coverage=UNASSESSED")


if __name__=="__main__":
    main()
