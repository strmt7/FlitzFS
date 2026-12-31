"""Pure exact selection/argv boundary; no compiler/source scan or hosted execution."""
import copy
import hashlib
import json
from pathlib import Path
import sys
import types

ACTOR_PIN=(77587,"1bd5c4f068acbe3192bc5e4f3c5c2a4fa5959a8bd0d45466b91565a71a274c65")
POLICY_PIN=(166483,"d9230cab8b266e14527cdfff834a12f35111d67600b41ac394e8748ee86455d2")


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
        need(a==r["argv"][:-6]+["-fno-caret-diagnostics"]+r["argv"][-6:]
             and d==r["argv"][:-6]+["-M","-MF",dep,"-MT",t,r["source"]] and "-fno-caret-diagnostics" not in d
             and t==f"flitz_clang_unit_{i:04d}" and "--analyze" not in d and "-c" not in d)
    # Retain all historical 165-row controls; separately exercise the explicit
    # prospective provision row and exact current 166-row shard enumeration.
    provision=copy.deepcopy(next(r for r in policy if r[0]=="flitzfs_core" and r[1]=="src/new_file_writer.cpp"))
    provision[1]="src/fixed_file_carrier_seed.cpp"
    provision[3]="CMakeFiles/flitzfs_core.dir/src/fixed_file_carrier_seed.cpp.o"
    current=sorted([*policy,provision])
    current_rows=[]
    for target,src,lang,obj,flags in sorted(current,key=lambda x:x[3]):
        i=len(current_rows)
        report=reports+f"/unit-{i:05d}.sarif"
        current_rows.append({"source":source+"/"+src,"target":target,"object":build+"/"+obj,
                             "directory":build,"report":report,
                             "argv":[compiler[lang],*(x.replace("@SOURCE@",source) for x in flags),
                                     "--analyze","-Xanalyzer","-analyzer-output=sarif","-o",report,source+"/"+src]})
    current_pilot=m.select("pilot",current_rows,current,source,build)
    need(len(current_pilot)==3 and {(current_rows[i]["target"],current_rows[i]["source"][len(source)+1:]) for i in current_pilot}==set(m.PILOT))
    current_shards=[m.select(str(i),current_rows,current,source,build) for i in range(8)]
    need([len(x) for x in current_shards]==[21]*7+[19]
         and [i for x in current_shards for i in x]==list(range(166)))
    for i,r in enumerate(current_rows):
        dep=f"/fixture/work/unit-{i:05d}.d"
        d,a,t=m.commands(r,i,dep,compiler)
        need(a==r["argv"][:-6]+["-fno-caret-diagnostics"]+r["argv"][-6:]
             and d==r["argv"][:-6]+["-M","-MF",dep,"-MT",t,r["source"]])
    bad_current=copy.deepcopy(current)
    next(r for r in bad_current if r[1]==provision[1])[1]="src/unenrolled.cpp"
    need(refuse(lambda:m.select("pilot",current_rows,bad_current,source,build))==1)
    print("CLANG_FS_L0_PROVISION_DELTA_SYNTHETIC rows=166 shards=8 last=19 pilot=3 command_rows=166 refused=1 compiler=NO analysis=NO coverage=UNASSESSED")
    # Separate exact one-shot source publication and job context; no supplier or analyzer.
    pulse={"result":{"subject":"CURRENT_NATIVE_ROUTE_ONLY","decision":"PILOT",
                     "before":m.AUTO_SHARD_ZERO_BEFORE,"shape_changed":False,
                     "changed":4,"selected":4,"docs":0,
                     "roster":[list(x) for x in m.AUTO_SHARD_ZERO_ROSTER]}}
    m.push_selection("pilot","calibration",None)
    m.push_selection("0","automatic-shard0",pulse)
    refused=refuse(lambda:m.push_selection("pilot","automatic-shard0",pulse))
    refused+=refuse(lambda:m.push_selection("0","calibration",pulse))
    refused+=refuse(lambda:m.push_selection("0","foreign",pulse))
    refused+=refuse(lambda:m.push_selection("0","automatic-shard0",None))
    for key,value in (
        ("subject","OLD_ROUTE"),("decision","NOT_SELECTED"),("before","0"*40),
        ("shape_changed",True),("changed",5),("selected",2),("docs",1),
        ("roster",list(reversed(pulse["result"]["roster"]))),
        ("roster",[[x[0],"OTHER_SELECTED"] for x in pulse["result"]["roster"]]),
        ("roster",pulse["result"]["roster"]+[["tools/ci/foreign.py","OTHER_SELECTED"]]),
    ):
        altered=copy.deepcopy(pulse)
        altered["result"][key]=value
        refused+=refuse(lambda altered=altered:m.push_selection("0","automatic-shard0",altered))
    need(refused==14)
    print("CLANG_FS_AUTOMATIC_SHARD_ZERO_SYNTHETIC positives=2 refused=14 supplier=NO compiler=NO analysis=NO")
    all_pulse={"result":{"subject":"CURRENT_NATIVE_ROUTE_ONLY","decision":"PILOT",
                         "before":m.AUTO_ALL_SHARDS_BEFORE,"shape_changed":False,
                         "changed":4,"selected":4,"docs":0,
                         "roster":[list(x) for x in m.AUTO_ALL_SHARDS_ROSTER]}}
    need(m.AUTO_ALL_SHARDS_SELECTIONS==tuple(str(i) for i in range(8)))
    for shard in m.AUTO_ALL_SHARDS_SELECTIONS:
        m.push_selection(shard,"automatic-all-configured",all_pulse,shard)
    rejected=0
    for selection,job,receipt,matrix_shard in (
        ("8","automatic-all-configured",all_pulse,"8"),
        ("00","automatic-all-configured",all_pulse,"00"),
        ("off","automatic-all-configured",all_pulse,"off"),
        ("pilot","automatic-all-configured",all_pulse,"pilot"),
        ("0","automatic-all-configured",all_pulse,"1"),
        ("0","automatic-all-configured",all_pulse,None),
        ("0","automatic-all-configured",all_pulse,0),
        (0,"automatic-all-configured",all_pulse,"0"),
        ("0","automatic-shard0",all_pulse,None),
        ("0","automatic-all-configured",pulse,"0"),
        ("pilot","calibration",None,"0"),
        ("0","foreign",all_pulse,"0"),
        ("0","automatic-all-configured",None,"0"),
    ):
        rejected+=refuse(lambda selection=selection,job=job,receipt=receipt,matrix_shard=matrix_shard:
                         m.push_selection(selection,job,receipt,matrix_shard))
    for key,value in (
        ("subject","OLD_ROUTE"),("decision","NOT_SELECTED"),("before","0"*40),
        ("shape_changed",True),("changed",5),("selected",3),("docs",1),
        ("roster",list(reversed(all_pulse["result"]["roster"]))),
        ("roster",[[x[0],"OTHER_SELECTED"] for x in all_pulse["result"]["roster"]]),
        ("roster",all_pulse["result"]["roster"]+[["tools/ci/foreign.py","OTHER_SELECTED"]]),
    ):
        altered=copy.deepcopy(all_pulse)
        altered["result"][key]=value
        rejected+=refuse(lambda altered=altered:m.push_selection("0","automatic-all-configured",altered,"0"))
    need(rejected==23)
    print("CLANG_FS_AUTOMATIC_ALL_SHARDS_SYNTHETIC positives=8 refused=23 indices=166 supplier=NO compiler=NO analysis=NO")
    recheck={"result":{"subject":"CURRENT_NATIVE_ROUTE_ONLY","decision":"PILOT",
                       "before":m.AUTO_FINDING_RECHECK_BEFORE,"shape_changed":False,
                       "changed":28,"selected":28,"docs":0,
                       "roster":[list(x) for x in m.AUTO_FINDING_RECHECK_ROSTER]}}
    need(m.AUTO_FINDING_RECHECK_SELECTIONS==("2","6","7") and len(m.AUTO_FINDING_RECHECK_ROSTER)==28)
    need(tuple((x[0],x[1],x[2],x[3]) for x in m.AUTO_FINDING_RECHECK_TARGETS)==(
        (62,"flitzfs_core","src/native_session.cpp","CMakeFiles/flitzfs_core.dir/src/native_session.cpp.o"),
        (137,"flitzfs_native_volume_file_tests","tests/test_native_volume_file.cpp","CMakeFiles/flitzfs_native_volume_file_tests.dir/tests/test_native_volume_file.cpp.o"),
        (153,"flitzfs_staged_paged_rebuild_tests","tests/test_staged_paged_rebuild.cpp","CMakeFiles/flitzfs_staged_paged_rebuild_tests.dir/tests/test_staged_paged_rebuild.cpp.o"),
    ))
    for shard in m.AUTO_FINDING_RECHECK_SELECTIONS:
        m.push_selection(shard,"automatic-finding-recheck",recheck,shard)
        m.finding_recheck_indices(shard,current_rows,source,build,current_shards[int(shard)])
    rejected=0
    for selection,job,receipt,matrix_shard in (
        ("0","automatic-finding-recheck",recheck,"0"),
        ("5","automatic-finding-recheck",recheck,"5"),
        ("2","automatic-finding-recheck",recheck,"6"),
        ("2","automatic-finding-recheck",recheck,None),
        ("2","automatic-finding-recheck",recheck,2),
        (2,"automatic-finding-recheck",recheck,"2"),
        ("2","automatic-finding-recheck",all_pulse,"2"),
        ("2","automatic-all-configured",recheck,"2"),
        ("2","automatic-finding-recheck",None,"2"),
    ):
        rejected+=refuse(lambda selection=selection,job=job,receipt=receipt,matrix_shard=matrix_shard:
                         m.push_selection(selection,job,receipt,matrix_shard))
    for key,value in (
        ("subject","OLD_ROUTE"),("decision","NOT_SELECTED"),("before","0"*40),
        ("shape_changed",True),("changed",27),("selected",27),("docs",1),
        ("roster",list(reversed(recheck["result"]["roster"]))),
        ("roster",recheck["result"]["roster"][:-1]),
    ):
        altered=copy.deepcopy(recheck)
        altered["result"][key]=value
        rejected+=refuse(lambda altered=altered:m.push_selection("2","automatic-finding-recheck",altered,"2"))
    for index,_,_,_ in m.AUTO_FINDING_RECHECK_TARGETS:
        for field in ("target","source","object"):
            altered=copy.deepcopy(current_rows)
            altered[index][field]+=".foreign"
            rejected+=refuse(lambda altered=altered:
                m.finding_recheck_indices("2",altered,source,build,current_shards[2]))
    rejected+=refuse(lambda:m.finding_recheck_indices("2",rows,source,build,all_shards[2]))
    rejected+=refuse(lambda:m.finding_recheck_indices("2",current_rows,source,build,current_shards[6]))
    rejected+=refuse(lambda:m.finding_recheck_indices("0",current_rows,source,build,current_shards[0]))
    need(rejected==30 and sum(len(current_shards[int(shard)]) for shard in m.AUTO_FINDING_RECHECK_SELECTIONS)==61)
    print("CLANG_FS_FINDING_RECHECK_SYNTHETIC positives=3 refused=30 indices=61 targets=3 supplier=NO compiler=NO analysis=NO")
    dashboard={"result":{"subject":"CURRENT_NATIVE_ROUTE_ONLY","decision":"PILOT",
                         "before":m.AUTO_DASHBOARD_BEFORE,"shape_changed":False,
                         "before_shape_sha256":m.AUTO_DASHBOARD_BEFORE_SHAPE,
                         "current_shape_sha256":m.AUTO_DASHBOARD_CURRENT_SHAPE,
                         "changed":6,"selected":6,"docs":0,
                         "roster":[list(x) for x in m.AUTO_DASHBOARD_ROSTER]}}
    need(m.AUTO_DASHBOARD_JOBS==tuple("automatic-dashboard-"+str(i) for i in range(8)))
    need(m.AUTO_DASHBOARD_MERGE_JOB=="automatic-dashboard-merge")
    need(len(m.AUTO_DASHBOARD_ROSTER)==6
         and all(role=="GATE_INPUT" for _,role in m.AUTO_DASHBOARD_ROSTER))
    for i,job in enumerate(m.AUTO_DASHBOARD_JOBS):
        m.push_selection(str(i),job,dashboard,str(i))
    m.push_selection("off",m.AUTO_DASHBOARD_MERGE_JOB,dashboard)
    dashboard_refused=0
    for selection,job,receipt,matrix_shard in (
        ("pilot","automatic-dashboard-0",dashboard,"0"),
        ("off","automatic-dashboard-0",dashboard,"0"),
        ("0","automatic-dashboard-8",dashboard,"0"),
        ("0","automatic-dashboard-1",dashboard,"0"),
        ("0","automatic-dashboard-0",dashboard,"1"),
        ("0","automatic-dashboard-0",dashboard,0),
        (0,"automatic-dashboard-0",dashboard,"0"),
        ("0","automatic-dashboard-0",dashboard,None),
        ("0","automatic-dashboard-0",None,"0"),
        ("0","automatic-dashboard-0",all_pulse,"0"),
        ("off","automatic-dashboard-merge",dashboard,"0"),
        ("0","automatic-dashboard-merge",dashboard,None),
        ("pilot","automatic-dashboard-merge",dashboard,None),
        ("off","automatic-dashboard-merge",None,None),
        ("0","automatic-all-configured",dashboard,"0"),
        ("0","automatic-finding-recheck",dashboard,"0"),
        ("off","calibration",dashboard,None),
    ):
        dashboard_refused+=refuse(lambda selection=selection,job=job,receipt=receipt,matrix_shard=matrix_shard:
                                  m.push_selection(selection,job,receipt,matrix_shard))
    for key,value in (
        ("subject","OLD_ROUTE"),("decision","NOT_SELECTED"),("before","0"*40),
        ("shape_changed",True),("shape_changed",1),("before_shape_sha256","0"*64),
        ("current_shape_sha256","0"*64),("changed",5),("selected",5),("docs",1),
        ("roster",list(reversed(dashboard["result"]["roster"]))),
        ("roster",dashboard["result"]["roster"][:-1]),
        ("roster",[[x[0],"ENROLLED_TRANSITION"] for x in dashboard["result"]["roster"]]),
    ):
        altered=copy.deepcopy(dashboard)
        altered["result"][key]=value
        dashboard_refused+=refuse(lambda altered=altered:
                                  m.push_selection("0","automatic-dashboard-0",altered,"0"))
        dashboard_refused+=refuse(lambda altered=altered:
                                  m.push_selection("off","automatic-dashboard-merge",altered,None))
    need(dashboard_refused==43)
    print("CLANG_FS_DASHBOARD_SELECTION_SYNTHETIC positives=9 refused=43 indices=166 shards=8 merge=1 supplier=NO compiler=NO analysis=NO upload=NO")
    m.phase="dashboard-producer"
    m.dashboard_checkpoint("material-census")
    need(m.dashboard_hold_marker()=="CLANG_FS_L0_ANALYZER_V2 state=HOLD phase=dashboard-producer predicate=material-census unit=-1 repository_coverage=UNASSESSED")
    m.dashboard_checkpoint("unit-route",165)
    need(m.dashboard_hold_marker()=="CLANG_FS_L0_ANALYZER_V2 state=HOLD phase=dashboard-producer predicate=unit-route unit=165 repository_coverage=UNASSESSED")
    refused=0
    for label,unit in (("bad",0),("unit-route",-1),("unit-route",166),("unit-route",True),
                       ("material-census",0),("unit-roster",0),("output-path",1),("merge-custody",False)):
        refused+=refuse(lambda label=label,unit=unit:m.dashboard_checkpoint(label,unit))
    need(refused==8)
    m.phase="host";m.dashboard_predicate="unclassified";m.dashboard_unit=-1
    print("CLANG_FS_DASHBOARD_HOLD_SYNTHETIC positives=2 refused=8 raw=NO scanner=NO upload=NO")
    # Separate exact extended 170-context graph and current job authority.
    additions=(
        ("flitzfs_fixed_file_carrier_tests","tests/test_fixed_file_carrier.cpp"),
        ("flitzfs_legacy_migration_compressed_tests","tests/test_legacy_migration_compressed.cpp"),
        ("flitzfs_store_comparison","tests/store_comparison.cpp"),
        ("flitzfs_store_crash_probe","tests/store_crash_probe.cpp"),
    )
    extended=sorted([*current,*[[target,src,"cxx",f"CMakeFiles/{target}.dir/{src}.o",["-std=gnu++20"]]
                                for target,src in additions]])
    extended_rows=[]
    for target,src,lang,obj,flags in sorted(extended,key=lambda x:x[3]):
        i=len(extended_rows)
        report=reports+f"/unit-{i:05d}.sarif"
        extended_rows.append({"source":source+"/"+src,"target":target,"object":build+"/"+obj,
                              "directory":build,"report":report,
                              "argv":[compiler[lang],*(x.replace("@SOURCE@",source) for x in flags),
                                      "--analyze","-Xanalyzer","-analyzer-output=sarif","-o",report,source+"/"+src]})
    extended_shards=[m.select_extended(str(i),extended_rows,extended,source,build) for i in range(9)]
    need([len(x) for x in extended_shards]==[21]*8+[2]
         and [i for x in extended_shards for i in x]==list(range(170)))
    for i,r in enumerate(extended_rows):
        dep=f"/fixture/work/unit-{i:05d}.d"
        d,a,t=m.commands(r,i,dep,compiler,extended=True)
        need(a==r["argv"][:-6]+["-fno-caret-diagnostics"]+r["argv"][-6:]
             and d==r["argv"][:-6]+["-M","-MF",dep,"-MT",t,r["source"]])
    graph_refused=0
    for value in ("pilot","off","9","08","-1",True,8,None):
        graph_refused+=refuse(lambda value=value:m.select_extended(value,extended_rows,extended,source,build))
    graph_refused+=refuse(lambda:m.select_extended("0",current_rows,current,source,build))
    graph_refused+=refuse(lambda:m.select("0",extended_rows,extended,source,build))
    for mutation in ("duplicate","source","object","order","short","target"):
        changed=copy.deepcopy(extended_rows)
        if mutation=="duplicate":changed[0]=copy.deepcopy(changed[1])
        elif mutation=="source":changed[0]["source"]="/foreign.cpp"
        elif mutation=="object":changed[0]["object"]=build+"/foreign.o"
        elif mutation=="order":changed[0],changed[1]=changed[1],changed[0]
        elif mutation=="short":changed.pop()
        else:changed[0]["target"]="foreign"
        graph_refused+=refuse(lambda changed=changed:m.select_extended("0",changed,extended,source,build))
    for value in (166,167,168,169):
        graph_refused+=refuse(lambda value=value:m.commands(extended_rows[value],value,
                                    f"/fixture/work/unit-{value:05d}.d",compiler))
    graph_refused+=refuse(lambda:m.commands(extended_rows[169],170,"/fixture/work/unit-00170.d",compiler,extended=True))
    graph_refused+=refuse(lambda:m.commands(extended_rows[169],169,"/fixture/work/unit-00169.d",compiler,extended=1))
    need(graph_refused==22)
    print("CLANG_FS_EXTENDED_DASHBOARD_GRAPH_SYNTHETIC rows=170 shards=9 final=2 command_rows=170 refused=22 compiler=NO analysis=NO")
    full={"result":{"subject":"CURRENT_NATIVE_ROUTE_ONLY","decision":"PILOT",
                    "before":m.AUTO_EXTENDED_DASHBOARD_BEFORE,"shape_changed":False,
                    "before_shape_sha256":m.AUTO_EXTENDED_DASHBOARD_SHAPE,
                    "current_shape_sha256":m.AUTO_EXTENDED_DASHBOARD_SHAPE,
                    "changed":8,"selected":8,"docs":0,
                    "roster":[list(x) for x in m.AUTO_EXTENDED_DASHBOARD_ROSTER]}}
    jobs=tuple("automatic-extended-dashboard-"+str(i) for i in range(9))
    merge="automatic-extended-dashboard-merge"
    need(m.AUTO_EXTENDED_DASHBOARD_JOBS==jobs and m.AUTO_EXTENDED_DASHBOARD_MERGE_JOB==merge
         and len(m.AUTO_EXTENDED_DASHBOARD_ROSTER)==8)
    for i,job in enumerate(jobs):m.push_selection(str(i),job,full,str(i))
    m.push_selection("off",merge,full)
    full_refused=0
    for selection,job,receipt,matrix_shard in (
        ("pilot",jobs[0],full,"0"),("off",jobs[0],full,"0"),("8",jobs[0],full,"8"),
        ("0",jobs[8],full,"0"),("8",jobs[8],full,"7"),("8",jobs[8],full,8),
        (8,jobs[8],full,"8"),("8",jobs[8],full,None),("8",jobs[8],None,"8"),
        ("0","automatic-dashboard-0",full,"0"),("8","automatic-extended-dashboard-9",full,"8"),
        ("0",jobs[0],dashboard,"0"),("off",merge,full,"0"),("8",merge,full,None),
        ("pilot",merge,full,None),("off",merge,None,None),("0","automatic-all-configured",full,"0"),
    ):
        full_refused+=refuse(lambda selection=selection,job=job,receipt=receipt,matrix_shard=matrix_shard:
                             m.push_selection(selection,job,receipt,matrix_shard))
    for key,value in (
        ("subject","OLD_ROUTE"),("decision","NOT_SELECTED"),("before","0"*40),
        ("shape_changed",True),("shape_changed",0),("changed",7),("changed",True),
        ("selected",7),("selected",True),("docs",1),("docs",False),
        ("before_shape_sha256","0"*64),("current_shape_sha256","0"*64),
        ("roster",list(reversed(full["result"]["roster"]))),
        ("roster",full["result"]["roster"][:-1]),
        ("roster",[[x[0],"OTHER_SELECTED"] for x in full["result"]["roster"]]),
    ):
        altered=copy.deepcopy(full);altered["result"][key]=value
        full_refused+=refuse(lambda altered=altered:m.push_selection("0",jobs[0],altered,"0"))
        full_refused+=refuse(lambda altered=altered:m.push_selection("off",merge,altered,None))
    need(full_refused==49)
    print("CLANG_FS_EXTENDED_DASHBOARD_SELECTION_SYNTHETIC positives=10 refused=49 indices=170 shards=9 merge=1 supplier=NO compiler=NO analysis=NO upload=NO")
    m.dashboard_extended=True;m.phase="dashboard-producer"
    m.dashboard_checkpoint("unit-route",169)
    need(m.dashboard_hold_marker()=="CLANG_FS_L0_ANALYZER_V2 state=HOLD phase=dashboard-producer predicate=unit-route unit=169 repository_coverage=UNASSESSED")
    extended_hold=0
    for label,unit in (("unit-route",170),("unit-route",True),("unit-route",-1),("material-census",169)):
        extended_hold+=refuse(lambda label=label,unit=unit:m.dashboard_checkpoint(label,unit))
    need(extended_hold==4)
    m.dashboard_extended=False;m.phase="host";m.dashboard_predicate="unclassified";m.dashboard_unit=-1
    print("CLANG_FS_EXTENDED_DASHBOARD_HOLD_SYNTHETIC positive=1 refused=4 raw=NO scanner=NO upload=NO")
    # Separate exact receipt 172-context graph and current job authority.
    receipt_additions=(
        ("flitzfs_h10_c4_durable_receipt_controls","tests/hosted_h10_c4_durable_receipt_controls.cpp"),
        ("flitzfs_h10_c4d_witness_model_controls","tests/hosted_h10_c4d_witness_model_controls.cpp"),
    )
    receipt_policy=sorted([*extended,*[[target,src,"cxx",f"CMakeFiles/{target}.dir/{src}.o",["-std=gnu++20"]]
                                for target,src in receipt_additions]])
    receipt_rows=[]
    for target,src,lang,obj,flags in sorted(receipt_policy,key=lambda x:x[3]):
        i=len(receipt_rows)
        report=reports+f"/unit-{i:05d}.sarif"
        receipt_rows.append({"source":source+"/"+src,"target":target,"object":build+"/"+obj,
                              "directory":build,"report":report,
                              "argv":[compiler[lang],*(x.replace("@SOURCE@",source) for x in flags),
                                      "--analyze","-Xanalyzer","-analyzer-output=sarif","-o",report,source+"/"+src]})
    receipt_shards=[m.select_receipt_dashboard(str(i),receipt_rows,receipt_policy,source,build) for i in range(9)]
    need([len(x) for x in receipt_shards]==[21]*8+[4]
         and [i for x in receipt_shards for i in x]==list(range(172)))
    for i,r in enumerate(receipt_rows):
        dep=f"/fixture/work/unit-{i:05d}.d"
        d,a,t=m.commands(r,i,dep,compiler,receipt_dashboard=True)
        need(a==r["argv"][:-6]+["-fno-caret-diagnostics"]+r["argv"][-6:]
             and d==r["argv"][:-6]+["-M","-MF",dep,"-MT",t,r["source"]])
    graph_refused=0
    for value in ("pilot","off","9","08","-1",True,8,None):
        graph_refused+=refuse(lambda value=value:m.select_receipt_dashboard(value,receipt_rows,receipt_policy,source,build))
    graph_refused+=refuse(lambda:m.select_receipt_dashboard("0",current_rows,current,source,build))
    graph_refused+=refuse(lambda:m.select("0",receipt_rows,receipt_policy,source,build))
    for mutation in ("duplicate","source","object","order","short","target"):
        changed=copy.deepcopy(receipt_rows)
        if mutation=="duplicate":changed[0]=copy.deepcopy(changed[1])
        elif mutation=="source":changed[0]["source"]="/foreign.cpp"
        elif mutation=="object":changed[0]["object"]=build+"/foreign.o"
        elif mutation=="order":changed[0],changed[1]=changed[1],changed[0]
        elif mutation=="short":changed.pop()
        else:changed[0]["target"]="foreign"
        graph_refused+=refuse(lambda changed=changed:m.select_receipt_dashboard("0",changed,receipt_policy,source,build))
    for value in (170,171):
        graph_refused+=refuse(lambda value=value:m.commands(receipt_rows[value],value,
                                    f"/fixture/work/unit-{value:05d}.d",compiler,extended=True))
    graph_refused+=refuse(lambda:m.commands(receipt_rows[171],172,"/fixture/work/unit-00172.d",compiler,receipt_dashboard=True))
    graph_refused+=refuse(lambda:m.commands(receipt_rows[171],171,"/fixture/work/unit-00171.d",compiler,receipt_dashboard=1))
    graph_refused+=refuse(lambda:m.select_receipt_dashboard("0",extended_rows,extended,source,build))
    graph_refused+=refuse(lambda:m.select_extended("0",receipt_rows,receipt_policy,source,build))
    graph_refused+=refuse(lambda:m.commands(receipt_rows[171],171,"/fixture/work/unit-00171.d",compiler,extended=True,receipt_dashboard=True))
    need(graph_refused==23)
    print("CLANG_FS_RECEIPT_DASHBOARD_GRAPH_SYNTHETIC rows=172 shards=9 final=4 command_rows=172 refused=23 compiler=NO analysis=NO")
    receipt_full={"result":{"subject":"CURRENT_NATIVE_ROUTE_ONLY","decision":"PILOT",
                    "before":m.AUTO_RECEIPT_DASHBOARD_BEFORE,"shape_changed":False,
                    "before_shape_sha256":m.AUTO_RECEIPT_DASHBOARD_SHAPE,
                    "current_shape_sha256":m.AUTO_RECEIPT_DASHBOARD_SHAPE,
                    "changed":8,"selected":8,"docs":0,
                    "roster":[list(x) for x in m.AUTO_RECEIPT_DASHBOARD_ROSTER]}}
    jobs=tuple("automatic-receipt-dashboard-"+str(i) for i in range(9))
    merge="automatic-receipt-dashboard-merge"
    need(m.AUTO_RECEIPT_DASHBOARD_JOBS==jobs and m.AUTO_RECEIPT_DASHBOARD_MERGE_JOB==merge
         and len(m.AUTO_RECEIPT_DASHBOARD_ROSTER)==8)
    for i,job in enumerate(jobs):m.push_selection(str(i),job,receipt_full,str(i))
    m.push_selection("off",merge,receipt_full)
    receipt_refused=0
    for selection,job,receipt,matrix_shard in (
        ("pilot",jobs[0],receipt_full,"0"),("off",jobs[0],receipt_full,"0"),("8",jobs[0],receipt_full,"8"),
        ("0",jobs[8],receipt_full,"0"),("8",jobs[8],receipt_full,"7"),("8",jobs[8],receipt_full,8),
        (8,jobs[8],receipt_full,"8"),("8",jobs[8],receipt_full,None),("8",jobs[8],None,"8"),
        ("0","automatic-dashboard-0",receipt_full,"0"),("8","automatic-receipt-dashboard-9",receipt_full,"8"),
        ("0",jobs[0],dashboard,"0"),("0",jobs[0],full,"0"),("0","automatic-extended-dashboard-0",receipt_full,"0"),("off",merge,receipt_full,"0"),("8",merge,receipt_full,None),
        ("pilot",merge,receipt_full,None),("off",merge,None,None),("0","automatic-all-configured",receipt_full,"0"),
    ):
        receipt_refused+=refuse(lambda selection=selection,job=job,receipt=receipt,matrix_shard=matrix_shard:
                             m.push_selection(selection,job,receipt,matrix_shard))
    for key,value in (
        ("subject","OLD_ROUTE"),("decision","NOT_SELECTED"),("before","0"*40),
        ("shape_changed",True),("shape_changed",0),("changed",7),("changed",True),
        ("selected",7),("selected",True),("docs",1),("docs",False),
        ("before_shape_sha256","0"*64),("current_shape_sha256","0"*64),
        ("roster",list(reversed(receipt_full["result"]["roster"]))),
        ("roster",receipt_full["result"]["roster"][:-1]),
        ("roster",[[x[0],"OTHER_SELECTED"] for x in receipt_full["result"]["roster"]]),
    ):
        altered=copy.deepcopy(receipt_full);altered["result"][key]=value
        receipt_refused+=refuse(lambda altered=altered:m.push_selection("0",jobs[0],altered,"0"))
        receipt_refused+=refuse(lambda altered=altered:m.push_selection("off",merge,altered,None))
    need(receipt_refused==51)
    print("CLANG_FS_RECEIPT_DASHBOARD_SELECTION_SYNTHETIC positives=10 refused=51 indices=172 shards=9 merge=1 supplier=NO compiler=NO analysis=NO upload=NO")
    m.dashboard_receipt=True;m.phase="dashboard-producer"
    m.dashboard_checkpoint("unit-route",171)
    need(m.dashboard_hold_marker()=="CLANG_FS_L0_ANALYZER_V2 state=HOLD phase=dashboard-producer predicate=unit-route unit=171 repository_coverage=UNASSESSED")
    receipt_hold=0
    for label,unit in (("unit-route",172),("unit-route",True),("unit-route",-1),("material-census",171)):
        receipt_hold+=refuse(lambda label=label,unit=unit:m.dashboard_checkpoint(label,unit))
    need(receipt_hold==4)
    m.dashboard_receipt=False;m.phase="host";m.dashboard_predicate="unclassified";m.dashboard_unit=-1
    print("CLANG_FS_RECEIPT_DASHBOARD_HOLD_SYNTHETIC positive=1 refused=4 raw=NO scanner=NO upload=NO")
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
    for mutation in ("compiler","mode","output","source","extra","index","deps","presentation"):
        r=copy.deepcopy(rows[i]);j=i;d=dep
        if mutation=="compiler":r["argv"][0]="/foreign/bin/clang"
        elif mutation=="mode":r["argv"][-6]="-c"
        elif mutation=="output":r["argv"][-2]="/foreign.sarif"
        elif mutation=="source":r["argv"][-1]="/foreign.cpp"
        elif mutation=="extra":r["foreign"]=True
        elif mutation=="index":j=-1
        elif mutation=="presentation":r["argv"].insert(-6,"-fno-caret-diagnostics")
        else:d="/fixture/work/wrong.d"
        bad+=refuse(lambda r=r,j=j,d=d:m.commands(r,j,d,compiler))
    need(bad==22)
    candidate=("/fixture/source/file.cpp",3,5,"core.NullDereference")
    alias={"/work/link.cpp":candidate[0]}
    console=(b"/fixture/source/file.cpp:3:5: warning: authored [core.NullDereference]\n"
             b"/work/link.cpp:3:5: warning: same candidate not duplicate closure [core.NullDereference]\n"
             b"/fixture/source/file.cpp:4:5: warning: wrong coordinate [core.NullDereference]\n"
             b"/fixture/source/file.cpp:3:5: warning: wrong rule [other.Check]\n"
             b"/fixture/source/file.cpp:3:5: note: inert note\n"
             b"/fixture/source/file.cpp:8:2: error: inert error\n"
             b"/fixture/source/file.cpp:9:3: fatal error: inert fatal\n"
             b"/fixture/source/file.cpp:2:1: remark: inert remark\n"
             b" 3 | source excerpt never emitted\n    | ^~~\n4 warnings generated.\n\n"
             b"In file included from /fixture/source/main.cpp:1:\n"
             b"In file included from /fixture/source/outer.hpp:1:\n"
             b"other text never emitted\n")
    got=m.console_counts(console,[candidate],alias)
    need(got=={"classification":"OBSERVED_TYPED_LINES","blank":1,"warning":4,"error":1,"fatal":1,
               "note":1,"remark":1,"summary":1,"excerpt":2,"other":1,"include_context_candidate":2,"coord_rule_candidate":1})
    need(m.console_counts(console,[candidate,candidate],alias)["coord_rule_candidate"]==2)
    need(m.console_counts(console,[],alias)["coord_rule_candidate"]==0)
    need(m.console_counts(b"\xff")["classification"]=="UNASSESSED")
    need(m.console_counts(b"raw\0embedded")["classification"]=="UNASSESSED")
    need(m.console_counts(b"line\n"*(m.DIAG_LIMIT+1))["classification"]=="UNASSESSED")
    need(m.console_counts(b"")["other"]==0)
    need(m.console_counts(b"/out:1:1: warning: inert [core.NullDereference]\n",[candidate],alias)["coord_rule_candidate"]==0)
    need(m.console_counts(b"1 warning generated.\n")["summary"]==1)
    need(m.console_counts(b"In file included from /fixture/source/main.cpp:0:\n")["other"]==1)
    need(m.console_counts(b"In file included from /fixture/source/main.cpp:1:\n")["include_context_candidate"]==1)
    # Separate typed first-party location routing; no real source or SARIF.
    approved="tests/routed.cpp";header="include/flitzfs/routed.hpp";vendor="third_party/routed.cpp"
    nested="src/vendor/not_public.cpp";h={"bytes":7,"sha256":"a"*64}
    pins={p:h for p in (approved,header,vendor,nested)}
    census=[[header,"header",7,"b"*40],[approved,"potential-TU",7,"c"*40],
            [vendor,"potential-TU",7,"d"*40],[nested,"potential-TU",7,"e"*40]]
    dep={"roles":{source+"/"+p:{"kind":"project","identity":h} for p in pins}}
    dep["roles"]["/fixture/system/header.h"]={"kind":"system","identity":h}
    dep["roles"]["/fixture/llvm/header.h"]={"kind":"llvm","identity":h}
    one=(source+"/"+approved,3,5,"core.NullDereference")
    two=(source+"/"+header,1,2,"unix.Malloc")
    hidden=[(source+"/"+vendor,1,1,"core.NullDereference"),(source+"/"+nested,1,1,"core.NullDereference"),
            ("/fixture/system/header.h",1,1,"core.NullDereference"),("/fixture/llvm/header.h",1,1,"core.NullDereference")]
    def route(candidates,observed=dep,project=pins,roster=census,count=None):
        return m.public_finding_routes(candidates,observed,source,project,roster,
                                       len(candidates) if count is None else count)
    got=route([one,*hidden,two,one])
    first={"source_role_index":0,"path":header,"line":1,"column":2,"rule":"unix.Malloc"}
    second={"source_role_index":1,"path":approved,"line":3,"column":5,"rule":"core.NullDereference"}
    need(got=={"state":"OBSERVED_TYPED_ROUTE","producer_findings":7,"withheld_by_policy":4,
               "routes":[first,second,second]})
    need(route([])=={"state":"OBSERVED_TYPED_ROUTE","producer_findings":0,"withheld_by_policy":0,"routes":[]})
    need(route(hidden)["withheld_by_policy"]==4 and not route(hidden)["routes"])
    need(route([one],count=2)["state"]=="HOLD_TYPED_ROUTE")
    need(route([(one[0],True,5,one[3])])["state"]=="HOLD_TYPED_ROUTE")
    need(route([(one[0],3,0,one[3])])["state"]=="HOLD_TYPED_ROUTE")
    need(route([(one[0],3,5,"checker\\nraw")])["state"]=="HOLD_TYPED_ROUTE")
    need(route([("/unobserved",3,5,one[3])])["state"]=="HOLD_TYPED_ROUTE")
    need(route([one],project={approved:{"bytes":7,"sha256":"f"*64}})["state"]=="HOLD_TYPED_ROUTE")
    need(route([one],roster=census[:1])["state"]=="HOLD_TYPED_ROUTE")
    need(route([one],roster=[*census,census[1]])["state"]=="HOLD_TYPED_ROUTE")
    changed=copy.deepcopy(dep);changed["roles"][one[0]]["kind"]="system"
    need(route([one],observed=changed)["state"]=="HOLD_TYPED_ROUTE")
    changed=copy.deepcopy(dep);changed["roles"][one[0]]["identity"]={"bytes":8,"sha256":"a"*64}
    need(route([one],observed=changed,project={approved:changed["roles"][one[0]]["identity"]})["state"]=="HOLD_TYPED_ROUTE")
    unsafe=source+"/tests/../bad.cpp";changed=copy.deepcopy(dep)
    changed["roles"][unsafe]={"kind":"project","identity":h}
    need(route([(unsafe,1,1,one[3])],observed=changed)["state"]=="HOLD_TYPED_ROUTE")
    need(route([one],count=True)["state"]=="UNASSESSED")
    big=route([one]*64)
    need(len(big["routes"])==64 and route([one]*65)["state"]=="HOLD_UNIT_LIMIT")
    records=[{"unit":1,**big},{"unit":2,**big}]
    need(m.public_job_routes(records)==records)
    records.append({"unit":3,**route([one])})
    need(all(r["state"]=="HOLD_JOB_LIMIT" and not r["routes"] for r in m.public_job_routes(records)))
    records.append({"unit":4,**m.route_hold("UNASSESSED")})
    need(m.public_job_routes(records)[-1]==records[-1])
    # Exact current V29 one-event route; historical authorized jobs remain disjoint.
    v29=copy.deepcopy(dashboard)
    v29["result"].update(before=m.AUTO_V29_DASHBOARD_BEFORE,
                         before_shape_sha256=m.AUTO_V29_DASHBOARD_SHAPE,
                         current_shape_sha256=m.AUTO_V29_DASHBOARD_SHAPE)
    need(m.AUTO_V29_DASHBOARD_JOBS==tuple("automatic-v29-dashboard-"+str(i) for i in range(8))
         and m.AUTO_V29_DASHBOARD_MERGE_JOB=="automatic-v29-dashboard-merge"
         and m.AUTO_V29_DASHBOARD_ROSTER==m.AUTO_DASHBOARD_ROSTER)
    for i,job in enumerate(m.AUTO_V29_DASHBOARD_JOBS):
        m.push_selection(str(i),job,v29,str(i))
    m.push_selection("off",m.AUTO_V29_DASHBOARD_MERGE_JOB,v29)
    refused_v29=0
    for selection,job,receipt,shard in (
        ("pilot",m.AUTO_V29_DASHBOARD_JOBS[0],v29,"0"),
        ("0",m.AUTO_V29_DASHBOARD_JOBS[1],v29,"0"),
        ("0",m.AUTO_V29_DASHBOARD_JOBS[0],v29,"1"),
        ("0",m.AUTO_V29_DASHBOARD_JOBS[0],dashboard,"0"),
        ("off",m.AUTO_V29_DASHBOARD_MERGE_JOB,v29,"0"),
        ("0",m.AUTO_V29_DASHBOARD_MERGE_JOB,v29,None),
        ("0",m.AUTO_DASHBOARD_JOBS[0],v29,"0"),
        ("off",m.AUTO_DASHBOARD_MERGE_JOB,v29,None),
    ):
        refused_v29+=refuse(lambda selection=selection,job=job,receipt=receipt,shard=shard:
                           m.push_selection(selection,job,receipt,shard))
    for key,value in (("subject","FOREIGN"),("before","f"*40),("changed",True),("selected",5),("docs",True),
                      ("shape_changed",True),("before_shape_sha256","f"*64),("current_shape_sha256","f"*64),
                      ("roster",list(reversed(v29["result"]["roster"])))):
        altered=copy.deepcopy(v29);altered["result"][key]=value
        refused_v29+=refuse(lambda altered=altered:m.push_selection("0",m.AUTO_V29_DASHBOARD_JOBS[0],altered,"0"))
        refused_v29+=refuse(lambda altered=altered:m.push_selection("off",m.AUTO_V29_DASHBOARD_MERGE_JOB,altered))
    need(refused_v29==26)
    other="tools/dev/routed.cpp"
    extra_dep=copy.deepcopy(dep);extra_dep["roles"][source+"/"+other]={"kind":"project","identity":h}
    result=m.public_finding_routes([one,*hidden,two,one,(source+"/"+other,1,1,"core.NullDereference")],
                                   extra_dep,source,{**pins,other:h},census,8,current_v29=True)
    need(result=={"state":"OBSERVED_TYPED_ROUTE","producer_findings":8,"withheld_by_policy":5,
                 "routes":[first,second,second],
                 "scope_exclusions":{"vendor_or_external":2,"other_project":1,"compiler_or_system":2}})
    empty=m.public_finding_routes([],dep,source,pins,census,0,current_v29=True)
    need(empty["scope_exclusions"]==dict.fromkeys(("vendor_or_external","other_project","compiler_or_system"),0))
    need(refuse(lambda:m.public_finding_routes([],dep,source,pins,census,0,current_v29=1))==1)
    print("CLANG_FS_V29_COMPLETE_SELECTION_SYNTHETIC positive=9 refused=26 exclusion_positive=2 refused_scope=1 raw=NO compiler=NO analysis=NO upload=NO")
    # Separate current full8 one-event route; exact reviewed parent.
    need(m.AUTO_FULL8_BEFORE=="70f134741fb135081d0903b74afa00a08ef1a82a" and m.AUTO_FULL8_SHAPE=="2aae7ddd096e956d144c0cf3afc2271a23f2a48adc3a82a809f9f6710eefb935")
    full8=copy.deepcopy(v29)
    full8["result"].update(before=m.AUTO_FULL8_BEFORE,
        before_shape_sha256=m.AUTO_FULL8_SHAPE,current_shape_sha256=m.AUTO_FULL8_SHAPE,
        changed=4,selected=4,roster=[list(x) for x in m.AUTO_FULL8_ROSTER])
    need(m.AUTO_FULL8_JOBS==tuple("automatic-current-full8-"+str(i) for i in range(8))
         and m.AUTO_FULL8_MERGE_JOB=="automatic-current-full8-merge"
         and m.AUTO_FULL8_ROSTER==(
            (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
            ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
            ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
         ))
    for i,job in enumerate(m.AUTO_FULL8_JOBS):
        m.push_selection(str(i),job,full8,str(i))
    m.push_selection("off",m.AUTO_FULL8_MERGE_JOB,full8)
    refused_full8=0
    for selection,job,receipt,shard in (
        ("pilot",m.AUTO_FULL8_JOBS[0],full8,"0"),
        ("0",m.AUTO_FULL8_JOBS[1],full8,"0"),
        ("0",m.AUTO_FULL8_JOBS[0],full8,"1"),
        ("0",m.AUTO_FULL8_JOBS[0],v29,"0"),
        ("off",m.AUTO_FULL8_MERGE_JOB,full8,"0"),
        ("0",m.AUTO_FULL8_MERGE_JOB,full8,None),
        ("0",m.AUTO_V29_DASHBOARD_JOBS[0],full8,"0"),
        ("off",m.AUTO_V29_DASHBOARD_MERGE_JOB,full8,None),
    ):
        refused_full8+=refuse(lambda selection=selection,job=job,receipt=receipt,shard=shard:
                              m.push_selection(selection,job,receipt,shard))
    for key,value in (("subject","FOREIGN"),("before","f"*40),("changed",True),("selected",6),
                      ("docs",True),("shape_changed",True),
                      ("before_shape_sha256",m.AUTO_V29_DASHBOARD_SHAPE),
                      ("current_shape_sha256",m.AUTO_V29_DASHBOARD_SHAPE),
                      ("roster",list(reversed(full8["result"]["roster"])))):
        altered=copy.deepcopy(full8);altered["result"][key]=value
        refused_full8+=refuse(lambda altered=altered:m.push_selection("0",m.AUTO_FULL8_JOBS[0],altered,"0"))
        refused_full8+=refuse(lambda altered=altered:m.push_selection("off",m.AUTO_FULL8_MERGE_JOB,altered))
    need(refused_full8==26)
    print("CLANG_FS_CURRENT_FULL8_SELECTION_SYNTHETIC positive=9 refused=26 scanner=NO upload=NO")
    # New separate R2 selection: two invented distinct parents, all eight windows plus merge.
    positive=0
    for parent in ("a"*40,"b"*40):
        route=copy.deepcopy(full8)
        route["result"].update(before=parent,before_shape_sha256=m.AUTO_FULL8_R2_SHAPE,
                               current_shape_sha256=m.AUTO_FULL8_R2_SHAPE,changed=1,selected=1,
                               roster=[list(x) for x in m.AUTO_FULL8_R2_ROSTER])
        for i,job in enumerate(m.AUTO_FULL8_R2_JOBS):
            m.push_selection_r2(str(i),job,route,str(i),parent);positive+=1
        m.push_selection_r2("off",m.AUTO_FULL8_R2_MERGE_JOB,route,None,parent);positive+=1
    bad=0
    for selection,job,receipt,shard,parent in (
        ("pilot",m.AUTO_FULL8_R2_JOBS[0],route,"0","b"*40),
        ("0",m.AUTO_FULL8_R2_JOBS[1],route,"0","b"*40),
        ("0",m.AUTO_FULL8_R2_JOBS[0],route,"1","b"*40),
        ("0",m.AUTO_FULL8_JOBS[0],route,"0","b"*40),
        ("0",m.AUTO_FULL8_R2_JOBS[0],full8,"0","b"*40),
        ("off",m.AUTO_FULL8_R2_MERGE_JOB,route,"0","b"*40),
        ("0",m.AUTO_FULL8_R2_MERGE_JOB,route,None,"b"*40),
        ("0",m.AUTO_FULL8_R2_JOBS[0],route,"0","0"*40),
        ("0",m.AUTO_FULL8_R2_JOBS[0],route,"0",m.AUTO_FULL8_BEFORE),
        ("0",m.AUTO_FULL8_R2_JOBS[0],route,"0","B"*40),
    ):
        bad+=refuse(lambda: m.push_selection_r2(selection,job,receipt,shard,parent))
    for key,value in (("subject","FOREIGN"),("before","a"*40),("changed",True),("selected",2),
                      ("docs",True),("shape_changed",True),("before_shape_sha256","0"*64),
                      ("current_shape_sha256","0"*64),("roster",[[m.AUTO_FULL8_R2_ROSTER[0][0],"OTHER_SELECTED"]])):
        altered=copy.deepcopy(route);altered["result"][key]=value
        bad+=refuse(lambda: m.push_selection_r2("0",m.AUTO_FULL8_R2_JOBS[0],altered,"0","b"*40))
        bad+=refuse(lambda: m.push_selection_r2("off",m.AUTO_FULL8_R2_MERGE_JOB,altered,None,"b"*40))
    need(positive==18 and bad==28)
    print("CLANG_FS_FULL8_R2_SELECTION_SYNTHETIC positives=18 refused=28 scanner=NO upload=NO")
    print("CLANG_FS_PUBLIC_FINDING_ROUTE_SYNTHETIC_R9 assertions=19 raw_report=NO compiler=NO analysis=NO")
    print("CLANG_FS_L0_PILOT_DIAGNOSTIC_SYNTHETIC_R6 assertions=11 raw_output=NO compiler=NO analysis=NO")
    print("CLANG_FS_L0_ANALYZER_SELECTION_R4 synthetic_rows=165 shards=8 pilot=3 command_rows=165 refused=22 compiler=NO analysis=NO coverage=UNASSESSED")


if __name__=="__main__":
    main()
