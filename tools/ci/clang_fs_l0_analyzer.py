"""First-party exact selected Clang analyzer lane, after genuine same-job L0 configuration.
No product build, execution, install, upload or repository-wide coverage conclusion.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import resource
import shutil
import stat
import subprocess
import sys
import time
import types

MIB=1024**2
GIB=1024**3
PINS={
    "clang_fs_l0_configure.py":(37901,"fe37dfefe052dbea2fef8bc5c961464e6e668c212a4619258c16197b83d59eeb"),
    "clang_known_calibration.py":(47348,"8a27999e7ecfa5164bb74258c5654e303f723b6abc55d951562438add57a5f29"),
    "prepare_hosted_tools.py":(23773,"d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),
    "clang_sarif_observation.py":(9569,"b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"),
    "clang_compile_admission.py":(11788,"dccbdfd5c37eb2b3ca9ae062a798a017219dbe01067303c1e2656a297a17e2cb"),
    "clang_cmake_roster.py":(8231,"420b88fa5e46dfa2a105b1864d41da58703c3deac72aeee6e8cdc2992ef4744f"),
    "clang_configuration_capture.py":(7316,"07afb6160acc3ab9a4659714babbd05051983cfa0c3367a062db915b295e0601"),
    "clang_fs_l0_profile.py":(164722,"c81c44239e5a07c39109c06dcc0da20a9463eb97c5c9c0283d17168bd3f0c8e8"),
    "clang_fs_l0_material.py":(125422,"2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c"),
    "clang_fs_l0_material_current.py":(32005,"ed20d9a6c4d0781a1654adc215c5c3391f75f9abdc082f465aab0151ce42fb77"),
    "clang_fs_l0_material_enrollment.json":(122711,"b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df"),
    "clang_fs_l0_policy.json":(166483,"d9230cab8b266e14527cdfff834a12f35111d67600b41ac394e8748ee86455d2"),
    "clang_public_push_gate.py":(57966,"ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274"),
    "clang_public_push_route.py":(18676,"9adc5f39da8d8b7e91dcdfdf915810bb220eff6dc4bb61ca45f40515f51ded96"),
    "clang_public_push_route_policy.json":(247768,"962302036bd514f7485bd45b9cd41e37ac5be4f4224403da8393039d052eba30"),
    "clang_l0_dependency_report.py":(15434,"9f24b16653b256d1b4f3b42c7bb5bdddd8dc40d433226f44a798b0c8789e6063"),
    "flitz_full_configured_sarif.py":(36605,"267de5d84c3a10e9cab2f409bfe6e095c18989e6a0f235edc42edce06b7c2ba4"),
    "flitz_selected_sarif.py":(39939,"4a456932963fa42be6ae02a7f702d6168947e0cb9f389a952388947c0a807e5b"),
}
PILOT=(
    ("flitzfs_blake3","third_party/blake3/c/blake3.c"),
    ("flitzfs_block_iscsi_controlled_authority_tests","tests/test_block_iscsi_controlled_authority_v1.cpp"),
    ("flitzfs_core","src/native_security.cpp"),
)
SELECTIONS=("pilot","0","1","2","3","4","5","6","7")
AUTO_SHARD_ZERO_BEFORE="d09c9ab00f6a553ed29100cf561fe7e4912b7bb9"
AUTO_SHARD_ZERO_ROSTER=(
    (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
    ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
)
AUTO_ALL_SHARDS_BEFORE="3363664d3a53aeb2ed778d10d051b4c893e1243a"
AUTO_ALL_SHARDS_ROSTER=(
    (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
    ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
)
AUTO_ALL_SHARDS_SELECTIONS=("0","1","2","3","4","5","6","7")
AUTO_FINDING_RECHECK_BEFORE="874307e215a11b57915d9f132bd1668c6ff3301b"
AUTO_FINDING_RECHECK_SELECTIONS=("2","6","7")
AUTO_FINDING_RECHECK_ROSTER=(
    (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
    (".github/workflows/p0-dokan-fixed-vhd-arm64.yml","OTHER_SELECTED"),
    (".github/workflows/p0-dokan-fixed-vhd.yml","OTHER_SELECTED"),
    (".github/workflows/p0-fixed-carrier-detached-group.yml","OTHER_SELECTED"),
    (".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml","OTHER_SELECTED"),
    (".github/workflows/p0-fixed-carrier-seed-export-push.yml","OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml","OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml","OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml","OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml","OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml","OTHER_SELECTED"),
    (".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml","OTHER_SELECTED"),
    ("include/flitzfs/native_volume_file.hpp","MATERIAL"),
    ("include/flitzfs/paged_store.hpp","MATERIAL"),
    ("src/native_maintenance_source.hpp","MATERIAL"),
    ("src/native_session.cpp","MATERIAL"),
    ("src/native_volume_file.cpp","MATERIAL"),
    ("src/paged_store.cpp","MATERIAL"),
    ("tests/test_native_session.cpp","MATERIAL"),
    ("tests/test_native_volume_file.cpp","MATERIAL"),
    ("tests/test_staged_paged_rebuild.cpp","MATERIAL"),
    ("tools/ci/build_windows_h10_local_bridge_stage_b2.ps1","OTHER_SELECTED"),
    ("tools/ci/build_windows_h10_local_bridge_stage_c1.ps1","OTHER_SELECTED"),
    ("tools/ci/build_windows_h10_local_bridge_stage_c2.ps1","OTHER_SELECTED"),
    ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/qualify_hosted_output_transfer_stage_b1.py","OTHER_SELECTED"),
    ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
)
AUTO_FINDING_RECHECK_TARGETS=(
    (62,"flitzfs_core","src/native_session.cpp","CMakeFiles/flitzfs_core.dir/src/native_session.cpp.o"),
    (137,"flitzfs_native_volume_file_tests","tests/test_native_volume_file.cpp","CMakeFiles/flitzfs_native_volume_file_tests.dir/tests/test_native_volume_file.cpp.o"),
    (153,"flitzfs_staged_paged_rebuild_tests","tests/test_staged_paged_rebuild.cpp","CMakeFiles/flitzfs_staged_paged_rebuild_tests.dir/tests/test_staged_paged_rebuild.cpp.o"),
)
AUTO_DASHBOARD_BEFORE="89a99bd2568f8d17e2538dee6d2c085afec9a292"
AUTO_DASHBOARD_BEFORE_SHAPE="d5918125524e8e380820b34cadb7172bee30a13c2d856cc0937666db902d8472"
AUTO_DASHBOARD_CURRENT_SHAPE="d5918125524e8e380820b34cadb7172bee30a13c2d856cc0937666db902d8472"
AUTO_DASHBOARD_JOBS=tuple("automatic-dashboard-"+str(i) for i in range(8))
AUTO_DASHBOARD_MERGE_JOB="automatic-dashboard-merge"
AUTO_DASHBOARD_ROSTER=(
    (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
    ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/flitz_full_configured_sarif.py","GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
    ("tools/ci/test_flitz_full_configured_sarif.py","GATE_INPUT"),
)
AUTO_V29_DASHBOARD_BEFORE="2a880b340bc11c4f746505eea4fba685ddd957f5"
AUTO_V29_DASHBOARD_SHAPE="2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed"
AUTO_V29_DASHBOARD_JOBS=tuple("automatic-v29-dashboard-"+str(i) for i in range(8))
AUTO_V29_DASHBOARD_MERGE_JOB="automatic-v29-dashboard-merge"
AUTO_V29_DASHBOARD_ROSTER=AUTO_DASHBOARD_ROSTER
# A separate dormant, private-only current full8 route. The source enrollment
# itself is not a pulse; only an independently admitted future exact four-path
# normal owner commit may rebind the zero parent.
AUTO_FULL8_BEFORE="70f134741fb135081d0903b74afa00a08ef1a82a"
AUTO_FULL8_SHAPE="2aae7ddd096e956d144c0cf3afc2271a23f2a48adc3a82a809f9f6710eefb935"
AUTO_FULL8_JOBS=tuple("automatic-current-full8-"+str(i) for i in range(8))
AUTO_FULL8_MERGE_JOB="automatic-current-full8-merge"
AUTO_FULL8_ROSTER=(
    (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
    ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
)
AUTO_FULL8_R2_JOBS=tuple("automatic-current-full8-r2-"+str(i) for i in range(8))
AUTO_FULL8_R2_MERGE_JOB="automatic-current-full8-r2-merge"
AUTO_FULL8_R2_SHAPE="9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677"
AUTO_FULL8_R2_ROSTER=((".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),)
AUTO_EXTENDED_DASHBOARD_BEFORE="d4564a8f5c00d312de0bfc2fadd919c204e63c78"
AUTO_EXTENDED_DASHBOARD_SHAPE="f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"
AUTO_EXTENDED_DASHBOARD_JOBS=tuple("automatic-extended-dashboard-"+str(i) for i in range(9))
AUTO_EXTENDED_DASHBOARD_MERGE_JOB="automatic-extended-dashboard-merge"
AUTO_EXTENDED_DASHBOARD_ROSTER=(
    (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
    ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/clang_fs_l0_configure.py","GATE_INPUT"),
    ("tools/ci/flitz_full_configured_sarif.py","GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
    ("tools/ci/test_clang_fs_l0_profile.py","GATE_INPUT"),
    ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
    ("tools/ci/test_flitz_full_configured_sarif.py","GATE_INPUT"),
)
AUTO_RECEIPT_DASHBOARD_BEFORE="685824dc4baf45f4b8498ff7cb898df05b3e9370"
AUTO_RECEIPT_DASHBOARD_SHAPE="749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f"
AUTO_RECEIPT_DASHBOARD_JOBS=tuple("automatic-receipt-dashboard-"+str(i) for i in range(9))
AUTO_RECEIPT_DASHBOARD_MERGE_JOB="automatic-receipt-dashboard-merge"
AUTO_RECEIPT_DASHBOARD_ROSTER=AUTO_EXTENDED_DASHBOARD_ROSTER
PHASES=("host","source","calibration","retained-configuration","current-configuration",
        "selection","dependency","analysis","producer","final-custody","receipt","dashboard-producer","dashboard-merge")
phase="host"
DASHBOARD_PREDICATES=(
    "route-complete","load-module","basis","receipt-read","receipt-binding","receipt-authority","policy-counts",
    "census-graph","material-census","unit-roster","unit-identity","unit-commands","unit-producer","unit-route",
    "aggregate","encode","receipt-repeat","output-path","output-write","output-repeat",
    "merge-authority","merge-basis","merge-payload","merge-custody",
)
dashboard_predicate="unclassified"
dashboard_unit=-1
dashboard_extended=False
dashboard_receipt=False


def dashboard_limit():
    need(type(dashboard_extended) is bool and type(dashboard_receipt) is bool
         and not (dashboard_extended and dashboard_receipt))
    return 172 if dashboard_receipt else 170 if dashboard_extended else 166


def dashboard_checkpoint(label, unit=-1):
    global dashboard_predicate,dashboard_unit
    need(label in DASHBOARD_PREDICATES and type(unit) is int
         and ((0<=unit<dashboard_limit()) if label.startswith("unit-") and label!="unit-roster" else unit==-1))
    dashboard_predicate,dashboard_unit=label,unit


def dashboard_hold_marker():
    need(phase in ("dashboard-producer","dashboard-merge")
         and dashboard_predicate in (*DASHBOARD_PREDICATES,"unclassified")
         and type(dashboard_unit) is int and -1<=dashboard_unit<dashboard_limit())
    return ("CLANG_FS_L0_ANALYZER_V2 state=HOLD phase="+phase
            +" predicate="+dashboard_predicate+" unit="+str(dashboard_unit)+" repository_coverage=UNASSESSED")


def need(ok):
    if not ok:
        raise ValueError("fixed selected analyzer admission")


def push_selection(selection,job,push_admission,matrix_shard=None):
    # The ordinary pilot and historical shard zero retain their exact branches.
    # A separate fixed singleton matrix may select only its exact string shard.
    if job=="calibration":
        need(selection=="pilot" and matrix_shard in (None,""))
        return
    dashboard_job=job in AUTO_DASHBOARD_JOBS or job==AUTO_DASHBOARD_MERGE_JOB
    extended_job=job in AUTO_EXTENDED_DASHBOARD_JOBS or job==AUTO_EXTENDED_DASHBOARD_MERGE_JOB
    receipt_job=job in AUTO_RECEIPT_DASHBOARD_JOBS or job==AUTO_RECEIPT_DASHBOARD_MERGE_JOB
    v29_job=job in AUTO_V29_DASHBOARD_JOBS or job==AUTO_V29_DASHBOARD_MERGE_JOB
    full8_job=job in AUTO_FULL8_JOBS or job==AUTO_FULL8_MERGE_JOB
    if full8_job:
        if job==AUTO_FULL8_MERGE_JOB:
            need(selection=="off" and matrix_shard in (None,""))
        else:
            need(type(selection) is str and selection==str(AUTO_FULL8_JOBS.index(job))
                 and type(matrix_shard) is str and matrix_shard==selection)
        expected_before=AUTO_FULL8_BEFORE
        expected_roster=AUTO_FULL8_ROSTER
    elif v29_job:
        if job==AUTO_V29_DASHBOARD_MERGE_JOB:
            need(selection=="off" and matrix_shard in (None,""))
        else:
            need(type(selection) is str and selection==str(AUTO_V29_DASHBOARD_JOBS.index(job))
                 and type(matrix_shard) is str and matrix_shard==selection)
        expected_before=AUTO_V29_DASHBOARD_BEFORE
        expected_roster=AUTO_V29_DASHBOARD_ROSTER
    elif receipt_job:
        if job==AUTO_RECEIPT_DASHBOARD_MERGE_JOB:
            need(selection=="off" and matrix_shard in (None,""))
        else:
            need(type(selection) is str and selection==str(AUTO_RECEIPT_DASHBOARD_JOBS.index(job))
                 and type(matrix_shard) is str and matrix_shard==selection)
        expected_before=AUTO_RECEIPT_DASHBOARD_BEFORE
        expected_roster=AUTO_RECEIPT_DASHBOARD_ROSTER
    elif extended_job:
        if job==AUTO_EXTENDED_DASHBOARD_MERGE_JOB:
            need(selection=="off" and matrix_shard in (None,""))
        else:
            need(type(selection) is str and selection==str(AUTO_EXTENDED_DASHBOARD_JOBS.index(job))
                 and type(matrix_shard) is str and matrix_shard==selection)
        expected_before=AUTO_EXTENDED_DASHBOARD_BEFORE
        expected_roster=AUTO_EXTENDED_DASHBOARD_ROSTER
    elif dashboard_job:
        if job==AUTO_DASHBOARD_MERGE_JOB:
            need(selection=="off" and matrix_shard in (None,""))
        else:
            need(type(selection) is str and selection==str(AUTO_DASHBOARD_JOBS.index(job))
                 and type(matrix_shard) is str and matrix_shard==selection)
        expected_before=AUTO_DASHBOARD_BEFORE
        expected_roster=AUTO_DASHBOARD_ROSTER
    elif job=="automatic-shard0":
        need(selection=="0" and matrix_shard in (None,""))
        expected_before=AUTO_SHARD_ZERO_BEFORE
        expected_roster=AUTO_SHARD_ZERO_ROSTER
    elif job=="automatic-finding-recheck":
        need(type(selection) is str and selection in AUTO_FINDING_RECHECK_SELECTIONS
             and type(matrix_shard) is str and matrix_shard==selection)
        expected_before=AUTO_FINDING_RECHECK_BEFORE
        expected_roster=AUTO_FINDING_RECHECK_ROSTER
    else:
        need(job=="automatic-all-configured" and type(selection) is str
             and selection in AUTO_ALL_SHARDS_SELECTIONS and type(matrix_shard) is str
             and matrix_shard==selection)
        expected_before=AUTO_ALL_SHARDS_BEFORE
        expected_roster=AUTO_ALL_SHARDS_ROSTER
    need(type(push_admission) is dict and type(push_admission.get("result")) is dict)
    result=push_admission["result"]
    need(result.get("subject")=="CURRENT_NATIVE_ROUTE_ONLY" and result.get("decision")=="PILOT"
         and result.get("before")==expected_before and result.get("shape_changed") is False
         and result.get("changed")==result.get("selected")==len(expected_roster)
         and result.get("docs")==0 and result.get("roster")==[list(x) for x in expected_roster])
    if full8_job:
        need(type(result.get("changed")) is int and type(result.get("selected")) is int
             and type(result.get("docs")) is int
             and result.get("before_shape_sha256")==result.get("current_shape_sha256")==AUTO_FULL8_SHAPE)
    if v29_job:
        need(type(result.get("changed")) is int and type(result.get("selected")) is int
             and type(result.get("docs")) is int
             and result.get("before_shape_sha256")==result.get("current_shape_sha256")==AUTO_V29_DASHBOARD_SHAPE)
    if dashboard_job:
        need(result.get("before_shape_sha256")==AUTO_DASHBOARD_BEFORE_SHAPE
             and result.get("current_shape_sha256")==AUTO_DASHBOARD_CURRENT_SHAPE)
    if extended_job:
        need(type(result.get("changed")) is int and type(result.get("selected")) is int
             and type(result.get("docs")) is int
             and result.get("before_shape_sha256")==result.get("current_shape_sha256")==AUTO_EXTENDED_DASHBOARD_SHAPE)
    if receipt_job:
        need(type(result.get("changed")) is int and type(result.get("selected")) is int
             and type(result.get("docs")) is int
             and result.get("before_shape_sha256")==result.get("current_shape_sha256")==AUTO_RECEIPT_DASHBOARD_SHAPE)


def push_selection_r2(selection,job,push_admission,matrix_shard,expected_parent):
    """New exact current private route; old full8 selection is unchanged."""
    need(type(expected_parent) is str and re.fullmatch(r"[0-9a-f]{40}",expected_parent) is not None
         and expected_parent not in ("0"*40,AUTO_FULL8_BEFORE))
    if job==AUTO_FULL8_R2_MERGE_JOB:
        need(selection=="off" and matrix_shard in (None,""))
    else:
        need(job in AUTO_FULL8_R2_JOBS and type(selection) is str
             and selection==str(AUTO_FULL8_R2_JOBS.index(job))
             and type(matrix_shard) is str and matrix_shard==selection)
    need(type(push_admission) is dict and type(push_admission.get("result")) is dict)
    result=push_admission["result"]
    need(result.get("subject")=="CURRENT_NATIVE_ROUTE_ONLY" and result.get("decision")=="PILOT"
         and result.get("before")==expected_parent and result.get("shape_changed") is False
         and all(type(result.get(key)) is int for key in ("changed","selected","docs"))
         and result["changed"]==result["selected"]==1 and result["docs"]==0
         and result.get("roster")==[list(x) for x in AUTO_FULL8_R2_ROSTER]
         and result.get("before_shape_sha256")==result.get("current_shape_sha256")==AUTO_FULL8_R2_SHAPE)


def dashboard_basis(full,head,run,policy,tracked,manifest_pin,derived_pin,initial_receipt,config_pin,push_admission,
                    cal,llvm_files,banner):
    need(type(push_admission) is dict and push_admission["result"]["head"]==head
         and push_admission["result"]["tree"]==tracked["tree"])
    graph=hashlib.sha256(full.canonical(policy["configured"])).hexdigest()
    census=hashlib.sha256(full.canonical(policy["sourceCensus"])).hexdigest()
    compiler=hashlib.sha256(full.canonical({
        "schema":"flitz-fs-dashboard-compiler-inventory/1","llvm":list(cal.LLVM),
        "bundle":list(cal.LLVM_BUNDLE),"inventory":llvm_files,"banner":banner})).hexdigest()
    expected={"head":head,"tree":tracked["tree"],"manifest":manifest_pin["sha256"],
              "graph":graph,"compiler":compiler,"census":census,
              "route_shape":push_admission["result"]["current_shape_sha256"],"run":run,"attempt":1}
    full.binding(expected)
    current={"tree":tracked["tree"],"manifest":manifest_pin,"policy":derived_pin,
             "initial":initial_receipt,"configuration":config_pin,"graph":graph,
             "compiler":compiler,"census":census,"route_shape":expected["route_shape"]}
    return expected,current


def dashboard_output(temporary, encoded, limit):
    need(type(encoded) is str and encoded.isascii() and 0<len(encoded)<=limit
         and re.fullmatch(r"[A-Za-z0-9+/]+={0,2}",encoded) is not None)
    dashboard_checkpoint("output-path")
    path=Path(os.environ["GITHUB_OUTPUT"])
    need(path.is_absolute() and path.is_relative_to(temporary) and path.resolve(strict=True)==path)
    def stamp(st):
        return (st.st_dev,st.st_ino,st.st_mode,st.st_uid,st.st_gid,st.st_nlink,st.st_size,st.st_mtime_ns,st.st_ctime_ns)
    before=path.lstat()
    need(stat.S_ISREG(before.st_mode) and before.st_nlink==1 and before.st_uid==os.geteuid()
         and not before.st_mode&0o022 and before.st_size==0)
    body=("shard_payload="+encoded+"\n").encode("ascii")
    fd=os.open(path,os.O_RDWR|os.O_APPEND|os.O_NOFOLLOW|os.O_NONBLOCK)
    try:
        need(stamp(os.fstat(fd))==stamp(before))
        dashboard_checkpoint("output-write")
        need(os.write(fd,body)==len(body))
        os.fsync(fd)
        current=os.fstat(fd)
        need(current.st_dev==before.st_dev and current.st_ino==before.st_ino
             and current.st_mode==before.st_mode and current.st_nlink==1 and current.st_size==len(body)
             and stamp(path.lstat())==stamp(current))
        dashboard_checkpoint("output-repeat")
        need(os.lseek(fd,0,os.SEEK_SET)==0)
        observed=bytearray()
        while len(observed)<=len(body):
            block=os.read(fd,len(body)+1-len(observed))
            if not block:break
            observed.extend(block)
        need(bytes(observed)==body and stamp(os.fstat(fd))==stamp(current)==stamp(path.lstat()))
    finally:
        os.close(fd)


def mark(value):
    global phase
    need(value in PHASES)
    phase=value


def normalized(value):
    return json.loads(json.dumps(value,sort_keys=True,separators=(",",":")))


def below(value,root):
    need(type(value) is str and type(root) is str and value.startswith(root+"/"))
    rel=value[len(root)+1:]
    need(re.fullmatch(r"[A-Za-z0-9._+@=,/-]+",rel) and all(x not in ("",".","..") for x in rel.split("/")))
    return rel


def select(selection,admission,policy,source,build):
    # The existing profile gate independently proves all admission rows and
    # semantic flags match the retained actual current configured graph.
    need(selection in SELECTIONS and type(admission) is list and type(policy) is list
         and len(admission)==len(policy) and len(policy) in (165,166))
    count=len(policy)
    by_role={(p[0],p[1],p[3]) for p in policy}
    provision=("flitzfs_core","src/fixed_file_carrier_seed.cpp","CMakeFiles/flitzfs_core.dir/src/fixed_file_carrier_seed.cpp.o")
    need(len(by_role)==count and (provision in by_role)==(count==166))
    actual=[(r["target"],below(r["source"],source),below(r["object"],build)) for r in admission]
    need(len(set(actual))==count and set(actual)==by_role and [r["object"] for r in admission]==sorted(r["object"] for r in admission))
    if selection=="pilot":
        out=[i for i,(target,src,_) in enumerate(actual) if (target,src) in PILOT]
        need(len(out)==3 and {(actual[i][0],actual[i][1]) for i in out}==set(PILOT))
    else:
        shard=int(selection)
        out=list(range(shard*21,min(shard*21+21,count)))
        need(len(out)==(count-147 if shard==7 else 21))
    return out


def select_extended(selection,admission,policy,source,build):
    # The separately verified extended profile has exactly 170 configured
    # contexts. Never use this selection for the historical profile/manual pilot.
    need(type(selection) is str and selection in tuple(str(i) for i in range(9))
         and type(admission) is list and type(policy) is list and len(admission)==len(policy)==170)
    by_role={(p[0],p[1],p[3]) for p in policy}
    actual=[(r["target"],below(r["source"],source),below(r["object"],build)) for r in admission]
    need(len(by_role)==170 and len(set(actual))==170 and set(actual)==by_role
         and [r["object"] for r in admission]==sorted(r["object"] for r in admission)
         and len({r[1] for r in actual})==162 and len({r[0] for r in actual})==111)
    shard=int(selection)
    out=list(range(shard*21,min(shard*21+21,170)))
    need(len(out)==(2 if shard==8 else 21))
    return out


def select_receipt_dashboard(selection,admission,policy,source,build):
    # The separately verified receipt dashboard profile has exactly 172 configured
    # contexts. Never use this selection for the historical profile/manual pilot.
    need(type(selection) is str and selection in tuple(str(i) for i in range(9))
         and type(admission) is list and type(policy) is list and len(admission)==len(policy)==172)
    by_role={(p[0],p[1],p[3]) for p in policy}
    actual=[(r["target"],below(r["source"],source),below(r["object"],build)) for r in admission]
    need(len(by_role)==172 and len(set(actual))==172 and set(actual)==by_role
         and [r["object"] for r in admission]==sorted(r["object"] for r in admission)
         and len({r[1] for r in actual})==164 and len({r[0] for r in actual})==113)
    shard=int(selection)
    out=list(range(shard*21,min(shard*21+21,172)))
    need(len(out)==(4 if shard==8 else 21))
    return out


def finding_recheck_indices(selection,rows,source,build,indices):
    need(type(selection) is str and selection in AUTO_FINDING_RECHECK_SELECTIONS
         and type(rows) is list and len(rows)==166 and type(indices) is list)
    expected=list(range(int(selection)*21,min((int(selection)+1)*21,166)))
    need(indices==expected)
    for index,target,src,obj in AUTO_FINDING_RECHECK_TARGETS:
        row=rows[index]
        need((row["target"],below(row["source"],source),below(row["object"],build))==(target,src,obj))
    need(sum(index in indices for index,_,_,_ in AUTO_FINDING_RECHECK_TARGETS)==1)


def commands(row,i,dep,compiler,*,extended=False,receipt_dashboard=False):
    need(type(extended) is bool and type(receipt_dashboard) is bool and not (extended and receipt_dashboard)
         and type(i) is int and 0<=i<(172 if receipt_dashboard else 170 if extended else 166) and type(row) is dict and set(row)=={"source","target","object","directory","report","argv"})
    args=row["argv"]
    lang="c" if row["source"].endswith(".c") else "cxx"
    need(type(args) is list and len(args)>7 and args[0]==compiler[lang]
         and args[-6:]==["--analyze","-Xanalyzer","-analyzer-output=sarif","-o",row["report"],row["source"]]
         and "-fno-caret-diagnostics" not in args
         and dep.endswith(f"/unit-{i:05d}.d") and row["report"].endswith(f"/unit-{i:05d}.sarif"))
    token=f"flitz_clang_unit_{i:04d}"
    return [*args[:-6],"-M","-MF",dep,"-MT",token,row["source"]], [*args[:-6],"-fno-caret-diagnostics",*args[-6:]],token


def local_command(cfg,cal,argv,cwd,work,env,label,timeout,deadline):
    need(type(argv) is list and all(type(a) is str and 0<len(a)<=4096 for a in argv)
         and re.fullmatch(r"unit-[0-9]{5}-(?:dependency|analyze)",label)
         and 0<timeout<=180 and time.monotonic()<deadline)
    out,err=work/(label+".stdout"),work/(label+".stderr")
    def limits():
        resource.setrlimit(resource.RLIMIT_CORE,(0,0))
        resource.setrlimit(resource.RLIMIT_FSIZE,(32*MIB,32*MIB))
        resource.setrlimit(resource.RLIMIT_AS,(5*GIB,5*GIB))
        resource.setrlimit(resource.RLIMIT_CPU,(timeout,timeout))
    owner=cal.direct_owner()
    until=min(deadline,time.monotonic()+timeout)
    with out.open("xb") as so,err.open("xb") as se:
        try:
            owner.before_launch()
            proc=subprocess.Popen(argv,cwd=cwd,env=env,stdin=subprocess.DEVNULL,stdout=so,stderr=se,
                                  close_fds=True,start_new_session=True,preexec_fn=limits)
        except (OSError,ValueError,subprocess.SubprocessError):
            record={"argv":argv,"cwd":cwd,"label":label,"pid":None,"rc":None,"reason":"launch",
                    "retired":False,"observer":[],"streams":"UNASSESSED","descendants":"UNASSESSED"}
            cfg.save(work/(label+".receipt.json"),(json.dumps(record,sort_keys=True)+"\n").encode())
            need(False)
        try:
            rc,evidence=owner.wait_natural(proc,until)
        except (OSError,owner.DirectHold,subprocess.SubprocessError):
            record={"argv":argv,"cwd":cwd,"label":label,"pid":proc.pid,"rc":None,"reason":"retirement",
                    "retired":False,"observer":["direct-terminal-unconfirmed"],"streams":"UNASSESSED",
                    "descendants":"UNASSESSED"}
            cfg.save(work/(label+".receipt.json"),(json.dumps(record,sort_keys=True)+"\n").encode())
            need(False)
    need(evidence=={"pidfdObservation":True,"knownDirectClose":True,"descendants":"UNASSESSED"})
    record={"argv":argv,"cwd":cwd,"label":label,"pid":proc.pid,"rc":rc,"reason":"natural",
            "retired":True,"observer":[],**evidence}
    try:
        out_identity=cfg.exact(out,32*MIB)
        err_identity=cfg.exact(err,32*MIB)
        record.update(stdout=out_identity,stderr=err_identity)
    except (OSError,ValueError):
        record.update(reason="stream-observation",streams="UNASSESSED")
        cfg.save(work/(label+".receipt.json"),(json.dumps(record,sort_keys=True)+"\n").encode())
        raise
    cfg.save(work/(label+".receipt.json"),(json.dumps(record,sort_keys=True)+"\n").encode())
    return record


def dependency_observation(cfg,geo,raw,target,row,source,llvm,project_pins,llvm_pins):
    tokens=geo.parse_dependencies(raw,target)
    occurrence=[]
    roles={}
    absolute={}
    for token in tokens:
        requested=token if token.startswith("/") else row["directory"]+"/"+token
        p=Path(requested).resolve(strict=True)
        need(p.is_absolute() and p.is_file() and not p.is_symlink() and p.stat().st_size<=geo.FILE_LIMIT)
        if p.is_relative_to(source):
            name=p.relative_to(source).as_posix()
            kind="project";pin=project_pins.get(name)
            need(pin is not None)
        elif p.is_relative_to(llvm):
            name=p.relative_to(llvm).as_posix()
            kind="llvm";pin=llvm_pins.get(name)
            need(pin is not None)
        else:
            need(any(p.is_relative_to(Path(r)) for r in geo.SYSTEM_ROOTS))
            st=p.stat()
            need(st.st_uid==0 and stat.S_ISREG(st.st_mode) and not st.st_mode&0o022 and not os.access(p,os.W_OK))
            kind="system";pin=None
        identity=cfg.exact(p,geo.FILE_LIMIT)
        need(pin is None or pin==identity)
        key=str(p)
        record={"kind":kind,"identity":identity}
        need(key not in roles or roles[key]==record)
        roles[key]=record
        absolute[requested]=key
        occurrence.append({"token":token,"requested":requested,"resolved":key})
    joined=geo.dependency_join(raw,target,row["source"],row["directory"],{"project":str(source),"llvm":str(llvm)},
                               occurrence,roles,project_pins,llvm_pins)
    return {"join":joined,"occurrences":occurrence,"roles":roles,"requested":absolute}


def recheck_dependencies(cfg,geo,dep):
    for requested,canonical in dep["requested"].items():
        need(str(Path(requested).resolve(strict=True))==canonical)
    for name,row in dep["roles"].items():
        p=Path(name)
        if row["kind"]=="system":
            st=p.stat()
            need(st.st_uid==0 and not st.st_mode&0o022 and not os.access(p,os.W_OK))
        need(cfg.exact(p,geo.FILE_LIMIT)==row["identity"])


def report_bodies(cfg,geo,base,raw,banner,dep):
    # Base producer envelope counts are preserved even if geometry admission
    # holds; the caller records the base counts independently before this join.
    base.report(raw,banner)
    doc=json.loads(raw.decode("utf-8"),object_pairs_hook=base.unique,parse_constant=base.refuse_constant)
    bodies={}
    for entry in doc["runs"][0]["artifacts"]:
        name=geo.file_uri(entry["location"]["uri"])
        need(name not in bodies and name in dep["roles"])
        pin,body=cfg.exact(Path(name),geo.FILE_LIMIT,True)
        need(pin==dep["roles"][name]["identity"])
        bodies[name]=body
    return geo.report_join(raw,banner,dep["join"],bodies,base.report)


# Public diagnostic observations use only the fixed integer class census
# below. The native SARIF and raw terminal bytes stay private. Exact
# coordinate+checker candidates are observations, not semantic equivalence.
DIAG_KEYS=("blank","warning","error","fatal","note","remark","summary","excerpt","other","include_context_candidate","coord_rule_candidate")
DIAG_LIMIT=65536
CONSOLE_HEADER=re.compile(r"([^:\r\n]+):([1-9][0-9]{0,8}):([1-9][0-9]{0,8}): (fatal error|warning|error|note|remark): (.*)")
CONSOLE_CHECKER=re.compile(r" \[([A-Za-z0-9._-]{1,128})\]$")


def unknown_console():
    return {"classification":"UNASSESSED",**{k:-1 for k in DIAG_KEYS}}


def console_counts(raw,expected=(),aliases=None):
    if type(raw) is not bytes or len(raw)>32*MIB or b"\0" in raw:
        return unknown_console()
    try:
        lines=raw.decode("utf-8","strict").splitlines()
    except UnicodeError:
        return unknown_console()
    if len(lines)>DIAG_LIMIT:
        return unknown_console()
    aliases={} if aliases is None else aliases
    remaining={}
    for key in expected:
        remaining[key]=remaining.get(key,0)+1
    counts={k:0 for k in DIAG_KEYS}
    for line in lines:
        if not line.strip():
            counts["blank"]+=1
            continue
        header=CONSOLE_HEADER.fullmatch(line)
        if header is not None:
            path,l,c,kind,message=header.groups()
            label="fatal" if kind=="fatal error" else kind
            counts[label]+=1
            checker=CONSOLE_CHECKER.search(message)
            if kind=="warning" and checker is not None:
                key=(aliases.get(path,path),int(l),int(c),checker.group(1))
                if remaining.get(key,0)>0:
                    counts["coord_rule_candidate"]+=1
                    remaining[key]-=1
            continue
        if re.fullmatch(r"In file included from [^:\r\n]+:[1-9][0-9]{0,8}:",line):
            counts["include_context_candidate"]+=1
        elif re.fullmatch(r"[0-9]+ (?:warning|warnings|error|errors) generated\.",line):
            counts["summary"]+=1
        elif re.match(r"^\s*(?:[0-9]+\s*)?\|",line):
            counts["excerpt"]+=1
        else:
            counts["other"]+=1
    return {"classification":"OBSERVED_TYPED_LINES",**counts}


def primary_candidates(geo,base,rb,observation,result):
    if rb is None or observation is None or result.get("geometry",{}).get("state")!="OBSERVED_PRODUCER_LOCATION_JOIN":
        return [],{}
    try:
        doc=json.loads(rb.decode("utf-8"),object_pairs_hook=base.unique,parse_constant=base.refuse_constant)
        expected=[]
        for finding in doc["runs"][0]["results"]:
            p=finding["locations"][0]["physicalLocation"]
            uri=geo.file_uri(p["artifactLocation"]["uri"])
            region=p["region"]
            expected.append((uri,region["startLine"],region["startColumn"],finding["ruleId"]))
        aliases={**{p:p for p in observation["roles"]},**observation["requested"]}
        return expected,aliases
    except (ValueError,TypeError,KeyError,UnicodeError,IndexError):
        return [],{}



# Private analyzer report bodies and messages remain private. Route only the
# already-joined primary location of an enrolled public first-party source.
# The receipt is not a scanner dismissal, coverage claim, or severity change.
PUBLIC_ROUTE_UNIT_LIMIT=64
PUBLIC_ROUTE_JOB_LIMIT=128
PUBLIC_ROUTE_ROOTS=("src/","include/flitzfs/","tests/")
PUBLIC_ROUTE_EXCLUDED=frozenset(("third_party","vendor","external","vendored"))


def route_hold(state,expected=None):
    need(state in ("UNASSESSED","HOLD_TYPED_ROUTE","HOLD_UNIT_LIMIT","HOLD_JOB_LIMIT"))
    return {"state":state,"producer_findings":expected,"withheld_by_policy":None,"routes":[]}


def public_finding_routes(candidates,observation,source_root,project_pins,census,expected,*,current_v29=False):
    """Pure bounded projection; preserve multiplicity and fail closed."""
    need(type(current_v29) is bool)
    if type(expected) is not int or expected<0:
        return route_hold("UNASSESSED")
    if expected>PUBLIC_ROUTE_UNIT_LIMIT:
        return route_hold("HOLD_UNIT_LIMIT",expected)
    try:
        need(type(candidates) is list and len(candidates)==expected
             and type(observation) is dict and type(observation.get("roles")) is dict
             and type(source_root) is str and source_root.startswith("/") and not source_root.endswith("/")
             and type(project_pins) is dict and type(census) is list and 0<len(census)<=1024)
        by_name={}
        for i,row in enumerate(census):
            need(type(row) is list and len(row)==4 and type(row[0]) is str and row[0] not in by_name
                 and row[1] in ("header","potential-TU") and type(row[2]) is int and row[2]>=0
                 and type(row[3]) is str and re.fullmatch(r"[0-9a-f]{40}",row[3]))
            by_name[row[0]]=(i,row[2])
        roles=observation["roles"]
        out=[]
        withheld=0
        exclusions=dict.fromkeys(("vendor_or_external","other_project","compiler_or_system"),0)
        for item in candidates:
            need(type(item) is tuple and len(item)==4)
            absolute,line,column,rule=item
            need(type(absolute) is str and absolute.startswith("/") and len(absolute)<=4096
                 and type(line) is int and 1<=line<=999999999
                 and type(column) is int and 1<=column<=999999999
                 and type(rule) is str and re.fullmatch(r"[A-Za-z0-9._-]{1,128}",rule))
            role=roles.get(absolute)
            need(type(role) is dict and set(role)=={"kind","identity"}
                 and role["kind"] in ("project","llvm","system"))
            identity=role["identity"]
            need(type(identity) is dict and set(identity)=={"bytes","sha256"}
                 and type(identity["bytes"]) is int and identity["bytes"]>=0
                 and type(identity["sha256"]) is str and re.fullmatch(r"[0-9a-f]{64}",identity["sha256"]))
            if role["kind"]!="project":
                need(not absolute.startswith(source_root+"/"))
                withheld+=1
                exclusions["compiler_or_system"]+=1
                continue
            rel=below(absolute,source_root)
            need(project_pins.get(rel)==identity)
            # Other project roles (including vendor and build-system inputs)
            # remain private even when the genuine analyzer reports them.
            excluded_component=any(p in PUBLIC_ROUTE_EXCLUDED for p in rel.split("/"))
            if not rel.startswith(PUBLIC_ROUTE_ROOTS) or excluded_component:
                withheld+=1
                exclusions["vendor_or_external" if excluded_component else "other_project"]+=1
                continue
            need(len(rel)<=300 and re.fullmatch(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*",rel)
                 and rel in by_name)
            index,size=by_name[rel]
            need(size==identity["bytes"])
            out.append({"source_role_index":index,"path":rel,"line":line,"column":column,"rule":rule})
        need(len(out)+withheld==expected)
        out.sort(key=lambda r:(r["source_role_index"],r["line"],r["column"],r["rule"]))
        result={"state":"OBSERVED_TYPED_ROUTE","producer_findings":expected,
                "withheld_by_policy":withheld,"routes":out}
        if current_v29:
            need(sum(exclusions.values())==withheld)
            result["scope_exclusions"]=exclusions
        return result
    except (ValueError,TypeError,KeyError,IndexError):
        return route_hold("HOLD_TYPED_ROUTE",expected)


def public_job_routes(records):
    """No prefix truncation if the job-wide coordinate bound is exceeded."""
    need(type(records) is list and len(records)<=21)
    if sum(len(r["routes"]) for r in records)>PUBLIC_ROUTE_JOB_LIMIT:
        return [{"unit":r["unit"],**route_hold("HOLD_JOB_LIMIT",r["producer_findings"])}
                if r["state"]=="OBSERVED_TYPED_ROUTE" else r for r in records]
    return records


def selected_include_context(cfg,cal,row,source,project_pins,observation):
    """Only physically joined project roles, exact admitted include roots."""
    paths={str(source/name) for name in project_pins}
    bodies={}
    for name,role in observation["roles"].items():
        if role["kind"]!="project":continue
        need(name in paths)
        ident,body=cfg.exact(Path(name),cal.FILE_CAP,True)
        need(ident==role["identity"])
        bodies[name]=body
    args=row["argv"][1:-6]
    includes=[]
    i=0
    while i<len(args):
        arg=args[i]
        if arg=="-I":
            need(i+1<len(args))
            q=Path(args[i+1])
            need(q.is_absolute() and q.resolve(strict=True)==q and q.is_relative_to(source) and q.is_dir())
            includes.append(str(q))
            i+=2
        else:
            need(not arg.startswith(("-I","-isystem","-iquote","-idirafter","-include","-imacros","-F","-fmodule")))
            i+=1
    return cal.include_context(row["source"],bodies,paths,includes)


def selected_textminimal(cfg,cal,base,rb,banner,work,prefix,result,observation,row,source,project_pins):
    """Both genuine retired stream pairs are retained, never omit a warning."""
    streams={}
    for label,field in (("dependency","dependency_command"),("analyze","analyzer_command")):
        command=result[field]
        need(command["reason"]=="natural" and command["rc"]==0 and command["retired"] is True)
        for stream in ("stdout","stderr"):
            ident,body=cfg.exact(work/(prefix+"-"+label+"."+stream),32*MIB,True)
            need(ident==command[stream])
            streams[(label,stream)]=body
    need(not streams[("dependency","stdout")] and not streams[("dependency","stderr")])
    aliases={**{p:p for p in observation["roles"]},**observation["requested"]}
    context=selected_include_context(cfg,cal,row,source,project_pins,observation)
    joined=cal.textminimal_join(rb,base,banner,streams[("analyze","stdout")],streams[("analyze","stderr")],aliases,context)
    need(joined["warning_headers"]==result["producer_findings"])
    return joined


def pilot_diagnostic(cfg,geo,base,selection,row,source,work,prefix,result,observation=None,rb=None):
    if selection!="pilot":
        return
    key=(row["target"],below(row["source"],str(source)))
    need(key in PILOT)
    role=PILOT.index(key)
    index=result["index"]
    expected,aliases=primary_candidates(geo,base,rb,observation,result)
    details={}
    for label,field in (("dependency","dependency_command"),("analyze","analyzer_command")):
        cmd=result.get(field)
        command={"rc":-999,"retired":0,"reason":"NOT_ATTEMPTED","streams":{}}
        if type(cmd) is dict:
            command["rc"]=cmd["rc"] if type(cmd.get("rc")) is int else -999
            command["retired"]=int(cmd.get("retired") is True)
            command["reason"]=cmd.get("reason") if cmd.get("reason") in (
                "natural","timeout","wait-observation","retirement","stream-observation","launch") else "UNASSESSED"
        for stream in ("stdout","stderr"):
            info=cmd.get(stream) if type(cmd) is dict else None
            bcount=info["bytes"] if type(info) is dict and type(info.get("bytes")) is int else -1
            summary=unknown_console()
            if command["retired"] and bcount>=0:
                try:
                    identity,body=cfg.exact(work/(prefix+"-"+label+"."+stream),32*MIB,True)
                    if identity==info:
                        summary=console_counts(body,expected if label=="analyze" else (),aliases)
                except (OSError,ValueError,TypeError,KeyError):
                    pass
            command["streams"][stream]={"bytes":bcount,**summary}
        details[label]=command
        fields=(["CLANG_FS_L0_PILOT_DIAGNOSTIC_R6","role="+str(role),"index="+str(index),
                 "command="+label,"rc="+str(command["rc"]),"retired="+str(command["retired"]),"reason="+command["reason"]])
        for stream in ("stdout","stderr"):
            fields.extend(stream+"_"+k+"="+str(command["streams"][stream][k]) for k in ("bytes","classification",*DIAG_KEYS))
        print(" ".join(fields),flush=True)
    state=result["state"] if result["state"] in ("HOLD","OBSERVED","HOLD_DIAGNOSTICS","HOLD_INDEX_ORDER","HOLD_REPORT_SHAPE") else "UNASSESSED"
    geom=result.get("geometry",{})
    geometry=geom.get("state") if geom.get("state") in ("OBSERVED_PRODUCER_LOCATION_JOIN","HOLD_INDEX_ORDER_DISAGREEMENT") else "UNASSESSED"
    findings=result["producer_findings"] if type(result["producer_findings"]) is int else -1
    print("CLANG_FS_L0_PILOT_UNIT_R6 role="+str(role)+" index="+str(index)+" state="+state+
          " producer_findings="+str(findings)+" geometry="+geometry+" candidate_coord_rule_matches_are_not_equivalence=YES",flush=True)
    textual=result.get("textminimal",{})
    tstate=textual.get("state") if textual.get("state") in ("OBSERVED_TEXTMINIMAL_SARIF_JOIN","HOLD_TEXTMINIMAL_CONSISTENCY") else "UNASSESSED"
    twarnings=textual.get("warning_headers") if type(textual.get("warning_headers")) is int else -1
    tframes=textual.get("include_context_frames") if type(textual.get("include_context_frames")) is int else -1
    print("CLANG_FS_L0_TEXTMINIMAL_R6 role="+str(role)+" index="+str(index)+" state="+tstate+
          " warning_headers="+str(twarnings)+" include_frames="+str(tframes)+" reported_findings="+str(findings)+
          " presentation=NO_CARET_SUMMARY finding_suppression=NO",flush=True)
    result["pilot_diagnostic_observation"]={"role":role,"commands":details,"geometry":geometry,
                                            "candidate_coordinates_not_equivalence":True}


def main():
    global dashboard_extended,dashboard_receipt
    need(sys.flags.isolated and sys.flags.no_site and sys.flags.dont_write_bytecode and not sys.flags.optimize
         and sys.version_info[:3]==(3,15,3) and sys.platform=="linux" and os.uname().machine=="x86_64")
    def field(name):
        s=os.environ.get(name)
        need(type(s) is str and 0<len(s)<=4096 and "\n" not in s and "\0" not in s)
        return s
    need(field("RUNNER_ENVIRONMENT")=="github-hosted" and field("RUNNER_ARCH")=="X64" and field("RUNNER_OS")=="Linux"
         and field("GITHUB_REPOSITORY")=="strmt7/FlitzFS" and field("GITHUB_EVENT_NAME") in ("workflow_dispatch","push")
         and field("GITHUB_REF")=="refs/heads/main" and field("GITHUB_RUN_ATTEMPT")=="1"
         and field("FLITZ_L0_PUBLIC")=="public:false"
         and field("GITHUB_ACTOR")==field("GITHUB_TRIGGERING_ACTOR")=="strmt7" and "GH_TOKEN" not in os.environ and "GITHUB_TOKEN" not in os.environ
         and field("GITHUB_WORKFLOW_REF")=="strmt7/FlitzFS/.github/workflows/clang-fs-l0-configuration.yml@refs/heads/main")
    head,run,selection=field("GITHUB_SHA"),field("GITHUB_RUN_ID"),field("FLITZ_ANALYSIS_SELECTION")
    job=field("GITHUB_JOB")
    push=field("GITHUB_EVENT_NAME")=="push"
    extended_dashboard=push and (job in AUTO_EXTENDED_DASHBOARD_JOBS or job==AUTO_EXTENDED_DASHBOARD_MERGE_JOB)
    receipt_dashboard=push and (job in AUTO_RECEIPT_DASHBOARD_JOBS or job==AUTO_RECEIPT_DASHBOARD_MERGE_JOB)
    current_v29=push and (job in AUTO_V29_DASHBOARD_JOBS or job==AUTO_V29_DASHBOARD_MERGE_JOB)
    need(os.environ.get("FLITZ_V29_SCOPE") == ("current-v29" if current_v29 else None))
    current_full8_r2=push and (job in AUTO_FULL8_R2_JOBS or job==AUTO_FULL8_R2_MERGE_JOB)
    current_full8=push and (job in AUTO_FULL8_JOBS or job==AUTO_FULL8_MERGE_JOB)
    full8_scope=current_full8 or current_full8_r2
    need(os.environ.get("FLITZ_FULL8_SCOPE") == ("current-full8-r2" if current_full8_r2
         else "current-full8-v1" if current_full8 else None))
    dashboard_shard=push and (job in AUTO_DASHBOARD_JOBS or job in AUTO_EXTENDED_DASHBOARD_JOBS or job in AUTO_RECEIPT_DASHBOARD_JOBS or job in AUTO_V29_DASHBOARD_JOBS or job in AUTO_FULL8_JOBS or job in AUTO_FULL8_R2_JOBS)
    dashboard_merge=push and job in (AUTO_DASHBOARD_MERGE_JOB,AUTO_EXTENDED_DASHBOARD_MERGE_JOB,AUTO_RECEIPT_DASHBOARD_MERGE_JOB,AUTO_V29_DASHBOARD_MERGE_JOB,AUTO_FULL8_MERGE_JOB,AUTO_FULL8_R2_MERGE_JOB)
    need(head==field("EXPECTED_HEAD")==field("GITHUB_WORKFLOW_SHA") and re.fullmatch(r"[0-9a-f]{40}",head)
         and re.fullmatch(r"[0-9]{1,32}",run)
         and (selection in SELECTIONS or ((extended_dashboard or receipt_dashboard) and selection=="8")
              or (dashboard_merge and selection=="off")))
    temp,src=map(Path,(field("RUNNER_TEMP"),field("GITHUB_WORKSPACE")))
    need(temp.resolve(strict=True)==temp and src.resolve(strict=True)==src and not temp.is_relative_to(src)
         and not src.is_relative_to(temp) and shutil.disk_usage(temp).free>=2*GIB)
    cfgwork=temp/("flitz-clang-fs-l0-"+run)
    known=temp/("flitz-clang-calibration-"+run)
    work=temp/("flitz-clang-fs-l0-analysis-"+run)
    need(not os.path.lexists(work))
    work.mkdir(mode=0o700)
    for name in ("home","tmp"):(work/name).mkdir(mode=0o700)
    ci=src/"tools/ci"
    mark("source")
    def pin(name):
        n,h=PINS[name]
        p=ci/name
        need(p.resolve(strict=True)==p and p.is_file() and not p.is_symlink())
        b=p.read_bytes()
        need(len(b)==n and hashlib.sha256(b).hexdigest()==h)
        return b
    def load(name):
        b=pin(name)
        m=types.ModuleType("exact_l0_analysis_"+name.replace(".","_"))
        m.__file__=str(ci/name);sys.modules[m.__name__]=m
        exec(compile(b,m.__file__,"exec",dont_inherit=True,optimize=0),m.__dict__)
        return m
    cfg=load("clang_fs_l0_configure.py")
    cal=load("clang_known_calibration.py")
    base=load("clang_sarif_observation.py")
    guard=load("clang_compile_admission.py")
    joiner=load("clang_cmake_roster.py")
    capture=load("clang_configuration_capture.py")
    profile_guard=load("clang_fs_l0_profile.py")
    geo=load("clang_l0_dependency_report.py")
    policy_raw=pin("clang_fs_l0_policy.json")
    reference=profile_guard.load_policy(policy_raw)
    material_gate=load("clang_fs_l0_material.py")
    observer=load("clang_fs_l0_material_current.py")
    static_raw=pin("clang_fs_l0_material_enrollment.json")
    push_admission=push_route=push_gate=None
    live_policy_state=None
    if field("GITHUB_EVENT_NAME")=="push":
        push_gate=load("clang_public_push_gate.py")
        push_route=load("clang_public_push_route.py")
        route_owner=push_route
        if cal.ordinary_live_policy(os.environ):
            live_policy_state=cal.read_current_route_policy(src)
            route_raw=live_policy_state["body"]
            route_owner=cal.live_policy_route(material_gate,push_route,push_gate,live_policy_state)
        else:
            route_raw=pin("clang_public_push_route_policy.json")
        push_admission=push_gate.verify_push(os.environ,material_gate=material_gate,
                                             route_gate=route_owner,static_raw=static_raw,
                                             route_raw=route_raw)
        cfg.push_basis(push_admission,push_route,push_gate)
        if current_full8_r2:
            push_selection_r2(selection,job,push_admission,os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD"),
                              field("FLITZ_FULL8_R2_EXPECTED_PARENT"))
        else:
            push_selection(selection,job,push_admission,os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD"))
    if extended_dashboard:
        need(cfg.extended_selection("extended-dashboard",job,field("GITHUB_EVENT_NAME"),push_admission) is True)
    if receipt_dashboard:
        need(cfg.extended_selection("receipt-dashboard",job,field("GITHUB_EVENT_NAME"),push_admission)=="extended-receipts")
    dashboard_extended=extended_dashboard
    dashboard_receipt=receipt_dashboard
    need(list(PILOT)==[tuple(x) for x in material_gate.SELECTION_REFERENCE["pilot"]]
         and list(SELECTIONS)==material_gate.SELECTION_REFERENCE["selections"])
    mark("calibration")
    prior,llvm,llvm_files,compiler,llvm_archive,llvm_bundle=cfg.previous_llvm(cal,base,known,head,run)
    banner=cfg.retained_command(cal,known,"clang-c-version",prior["commands"][3]).decode("utf-8").splitlines()[0]
    need(banner==cfg.retained_command(cal,known,"clang-cxx-version",prior["commands"][4]).decode("utf-8").splitlines()[0])
    mark("retained-configuration")
    config_pin,config_body=cfg.exact(cfgwork/"private-receipt.json",64*MIB,True)
    receipt=json.loads(config_body.decode("utf-8"),object_pairs_hook=guard.no_duplicates,parse_constant=base.refuse_constant)
    expected_config_schema=("flitz-clang-fs-l0-receipt-extended-configuration-private/1" if receipt_dashboard
                            else "flitz-clang-fs-l0-extended-configuration-private/1" if extended_dashboard
                            else "flitz-clang-fs-l0-configuration-private/2")
    need(receipt["schema"]==expected_config_schema and receipt["head"]==head
         and receipt["run"]==run and receipt["coverage"]=="UNASSESSED" and receipt["compiler"]==compiler
         and receipt["source_policy_commit"]==head
         and receipt["historical_policy_commit"]==reference["sourceCommit"]
         and receipt["historical_policy_tree"]==reference["sourceTree"]
         and receipt["known_controls_receipt"]==cfg.exact(known/"private-receipt.json",32*MIB)
         and tuple(receipt["cmake_release"])==cfg.CMAKE)
    need(cfg.push_basis(push_admission,push_route,push_gate)==
         cfg.push_basis(prior.get("push_admission"),push_route,push_gate)==
         cfg.push_basis(receipt.get("push_admission"),push_route,push_gate))
    names=("tracked-source-format","tracked-source-head","tracked-source-commit","tracked-source-tree",
           "cmake-version","make-version","configure","final-tracked-source-format",
           "final-tracked-source-head","final-tracked-source-commit","final-tracked-source-tree")
    need(len(receipt["commands"])==len(names))
    for label,row in zip(names,receipt["commands"],strict=True):cfg.retained_command(cal,cfgwork,label,row)
    source=cfg.root(str(cfgwork/"source"));build=cfg.root(str(source/"build-portable"));reports=cfg.root(str(cfgwork/"reports"))
    need(not any(reports.iterdir()))
    cmake=Path(receipt["cmake_actor"]["path"]);cmake_root=cfg.root(str(cmake.parent.parent))
    need(cmake_root.is_relative_to(cfgwork/"cmake") and cfg.exact(cmake,256*MIB)=={k:receipt["cmake_actor"][k] for k in ("bytes","sha256")})
    cmake_files=cal.inventory(cmake_root,receipt["extraction"])
    need(cmake_files==receipt["cmake_inventory"])
    attempt=receipt["download"]["download_attempts"]
    need(type(attempt) is int and 1<=attempt<=3)
    cmake_archive=cfgwork/"cmake.tar.gz"
    if attempt!=1:cmake_archive=cmake_archive.with_stem(f"{cmake_archive.stem}.attempt-{attempt}")
    need(cfg.exact(cmake_archive,cfg.CMAKE[1])=={"bytes":cfg.CMAKE[1],"sha256":cfg.CMAKE[2]})
    py=Path(sys.executable).resolve(strict=True)
    need(receipt["python"]=={"path":str(py),**cfg.exact(py,128*MIB)}
         and all(cfg.system_tool(n)==p for n,p in receipt["system"].items()) and cfg.system_tool("git")==receipt["tracked_git"])
    mark("current-configuration")
    initial,initial_receipt=observer.read_initial(material_gate,static_raw,src,temp,head,run)
    need(initial_receipt==receipt["initial_material_receipt"])
    env={"HOME":str(work/"home"),"TMPDIR":str(work/"tmp"),"PATH":"/usr/bin:/bin","LC_ALL":"C","LANG":"C",
         "RUNNER_TRACKING_ID":field("RUNNER_TRACKING_ID"),"NO_COLOR":"1"}
    metadata_commands=[]
    deadline=time.monotonic()+95*60
    tracked=cfg.tracked_source(cal,observer,material_gate,static_raw,receipt["tracked_git"],src,head,
                               work,env,metadata_commands,"analysis-tracked",deadline)
    need(observer.same_observation(initial,tracked)
         and observer.observation_identity(tracked)==receipt["tracked_source"]==receipt["tracked_source_final"]
         and tracked["tree"]==receipt["source_policy_tree"])
    derive=(profile_guard.derive_receipt_extended_current_policy if receipt_dashboard else
            profile_guard.derive_extended_current_policy if extended_dashboard else profile_guard.derive_current_policy)
    policy=derive(policy_raw,static_raw,tracked,material_gate)
    material=tracked["bodies"]
    manifest_pin,manifest_raw=cfg.exact(cfgwork/"current-manifest.json",2*MIB,True)
    derived_pin,derived_raw=cfg.exact(cfgwork/"current-policy.json",MIB,True)
    need(manifest_raw==tracked["manifest"] and manifest_pin==receipt["material_manifest"]
         and derived_raw==material_gate.canonical_json(policy) and derived_pin==receipt["current_policy"])
    need(observer.selected_bodies(material_gate,static_raw,source)
         ==cfg.source_bytes(source,policy)==material)
    profile={"source_root":str(source),"build_root":str(build),"report_root":str(reports),"compiler":compiler,
             "include_roots":[str(source/p) for p in policy["includes"]],"generator":"Unix Makefiles","configuration":"Release"}
    current=capture.capture(profile,receipt["cmake_actor"],guard,joiner)
    need(normalized(current)==receipt["configuration_capture"])
    _,cache=cfg.exact(build/"CMakeCache.txt",MIB,True)
    verify=(profile_guard.verify_receipt_extended_current_configured if receipt_dashboard else
            profile_guard.verify_extended_current_configured if extended_dashboard
            else profile_guard.verify_current_configured)
    composition=verify(current,policy_raw,static_raw,tracked,material_gate,cache)
    need(composition==receipt["composition"])
    if receipt_dashboard:
        need(composition["state"]=="FS_RECEIPT_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY"
             and (composition["selected_rows"],composition["selected_targets"],composition["selected_distinct_tu"],
                  composition["not_configured_tu"],composition["headers_dependency_coverage_unassessed"])
                 in ((172,113,164,93,239),(172,113,164,95,240),(172,113,164,97,242),(172,113,164,99,244)))
    elif extended_dashboard:
        need(composition["state"]=="FS_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY"
             and (composition["selected_rows"],composition["selected_targets"],composition["selected_distinct_tu"],
                  composition["not_configured_tu"],composition["headers_dependency_coverage_unassessed"])
                 ==(170,111,162,91,231))
    else:
        need(composition["selected_rows"]==166 and composition["selected_distinct_tu"]==158)
        if current_v29:
            need((composition["selected_rows"],composition["selected_targets"],composition["selected_distinct_tu"],
                  composition["not_configured_tu"],composition["headers_dependency_coverage_unassessed"])
                 ==(166,107,158,126,258))
        if full8_scope:
            need((composition["selected_rows"],composition["selected_targets"],composition["selected_distinct_tu"],
                  composition["not_configured_tu"],composition["headers_dependency_coverage_unassessed"])
                 ==(166,107,158,176,333))
    rows=current["configuration"]["admission"]["rows"]
    mark("selection")
    select_profile=select_receipt_dashboard if receipt_dashboard else select_extended if extended_dashboard else select
    indices=[] if dashboard_merge else select_profile(selection,rows,policy["configured"],str(source),str(build))
    if field("GITHUB_EVENT_NAME")=="push" and field("GITHUB_JOB")=="automatic-finding-recheck":
        finding_recheck_indices(selection,rows,str(source),str(build),indices)
        print("CLANG_FS_FINDING_RECHECK_PLAN state=ADMITTED shard="+selection+
              " selected="+str(len(indices))+" fixed_targets=3 upload=NO repository_coverage=UNASSESSED",flush=True)
    need(all(not os.path.lexists(r["object"]) for r in rows))
    project_pins={n:{"bytes":b,"sha256":h} for n,b,h,_ in policy["material"]}
    # Full LLVM inventory separately verified. Only admissible physically
    # bounded regular source/header file identities are eligible dependencies.
    # An actual reference to any excluded role is HOLD, never omitted.
    llvm_pins={}
    for n,p in llvm_files.items():
        if "bytes" not in p or p["bytes"]>geo.FILE_LIMIT:continue
        try:geo.path(n,absolute=False,canonical=True)
        except ValueError:continue
        llvm_pins[n]=p
    need(llvm_pins)
    unit_receipts=[]
    for i in indices:
        row=rows[i]
        mark("dependency")
        dep=work/f"unit-{i:05d}.d"
        sarif=Path(row["report"])
        need(not os.path.lexists(dep) and not os.path.lexists(sarif) and not os.path.lexists(row["object"])
             and shutil.disk_usage(temp).free>=GIB)
        dep_argv,scan_argv,target=commands(row,i,str(dep),compiler,extended=extended_dashboard,receipt_dashboard=receipt_dashboard)
        prefix=f"unit-{i:05d}"
        result={"index":i,"target":row["target"],"source":row["source"],"object":row["object"],
                "state":"HOLD","producer_findings":None}
        first=local_command(cfg,cal,dep_argv,row["directory"],work,env,prefix+"-dependency",60,deadline)
        result["dependency_command"]=first
        if first["reason"]!="natural":
            pilot_diagnostic(cfg,geo,base,selection,row,source,work,prefix,result)
            cal.save_json(work/(prefix+".unit.json"),result)
            need(False)
        if first["rc"]!=0 or not dep.is_file():
            pilot_diagnostic(cfg,geo,base,selection,row,source,work,prefix,result)
            cal.save_json(work/(prefix+".unit.json"),result)
            unit_receipts.append(result)
            continue
        _,raw=cfg.exact(dep,geo.DEP_LIMIT,True)
        observation=dependency_observation(cfg,geo,raw,target,row,source,llvm,project_pins,llvm_pins)
        result["dependencies"]=observation
        cal.save_json(work/(prefix+".dependency-roles.json"),observation)
        recheck_dependencies(cfg,geo,observation)
        mark("analysis")
        second=local_command(cfg,cal,scan_argv,row["directory"],work,env,prefix+"-analyze",180,deadline)
        result["analyzer_command"]=second
        recheck_dependencies(cfg,geo,observation)
        need(cfg.exact(dep,geo.DEP_LIMIT)==observation["join"]["raw"] and not os.path.lexists(row["object"]))
        if second["reason"]!="natural":
            pilot_diagnostic(cfg,geo,base,selection,row,source,work,prefix,result,observation)
            cal.save_json(work/(prefix+".unit.json"),result)
            need(False)
        if second["rc"]!=0 or not sarif.is_file():
            pilot_diagnostic(cfg,geo,base,selection,row,source,work,prefix,result,observation)
            cal.save_json(work/(prefix+".unit.json"),result)
            unit_receipts.append(result)
            continue
        mark("producer")
        ri,rb=cfg.exact(sarif,base.REPORT_LIMIT,True)
        result["report"]=ri
        result["diagnostics"]=sum(int(c[k]["bytes"]>0) for c in (first,second) for k in ("stdout","stderr"))
        try:
            counts=base.report(rb,banner)
            result["producer_findings"]=counts["findings"]
            result["base_report"]=counts
            joined=report_bodies(cfg,geo,base,rb,banner,observation)
            result["geometry"]=joined
            if joined["state"]=="OBSERVED_PRODUCER_LOCATION_JOIN":
                try:
                    result["textminimal"]=selected_textminimal(cfg,cal,base,rb,banner,work,prefix,result,observation,row,source,project_pins)
                    result["state"]="OBSERVED"
                except (OSError,ValueError,TypeError,KeyError,UnicodeError,IndexError):
                    result["textminimal"]={"state":"HOLD_TEXTMINIMAL_CONSISTENCY","warning_headers":None}
                    result["state"]="HOLD_DIAGNOSTICS"
            else:
                result["state"]="HOLD_INDEX_ORDER"
        except (ValueError,TypeError,KeyError,UnicodeError):
            result["state"]="HOLD_REPORT_SHAPE"
        pilot_diagnostic(cfg,geo,base,selection,row,source,work,prefix,result,observation,rb)
        cal.save_json(work/(prefix+".unit.json"),result)
        unit_receipts.append(result)
    mark("final-custody")
    need(len(unit_receipts)==len(indices) and all(not os.path.lexists(r["object"]) for r in rows)
         and cfg.source_bytes(src,policy)==cfg.source_bytes(source,policy)==material
         and observer.selected_bodies(material_gate,static_raw,src)
             ==observer.selected_bodies(material_gate,static_raw,source)==material
         and cfg.exact(cfgwork/"current-manifest.json",2*MIB)==manifest_pin
         and cfg.exact(cfgwork/"current-policy.json",MIB)==derived_pin
         and cal.inventory(llvm,prior["extraction"])==llvm_files
         and cal.inventory(cmake_root,receipt["extraction"])==cmake_files
         and cfg.exact(llvm_archive,cal.LLVM[1])["sha256"]==cal.LLVM[2]
         and cfg.exact(llvm_bundle,cal.LLVM_BUNDLE[1])["sha256"]==cal.LLVM_BUNDLE[2]
         and cfg.exact(cmake_archive,cfg.CMAKE[1])["sha256"]==cfg.CMAKE[2]
         and cfg.exact(cfgwork/"private-receipt.json",64*MIB)==config_pin
         and normalized(capture.capture(profile,receipt["cmake_actor"],guard,joiner))==receipt["configuration_capture"]
         and all(cfg.system_tool(n)==p for n,p in receipt["system"].items()))
    for r in unit_receipts:
        if "dependencies" in r:recheck_dependencies(cfg,geo,r["dependencies"])
        if "report" in r:need(cfg.exact(Path(rows[r["index"]]["report"]),base.REPORT_LIMIT)==r["report"])
        for label,field in (("dependency","dependency_command"),("analyze","analyzer_command")):
            if field in r:
                cmd=r[field]
                for stream in ("stdout","stderr"):
                    need(cfg.exact(work/(f"unit-{r['index']:05d}-"+label+"."+stream),32*MIB)==cmd[stream])
    # No raw analyzer reports, messages, source excerpts, or absolute paths leave the private job.
    final_tracked=cfg.tracked_source(cal,observer,material_gate,static_raw,receipt["tracked_git"],src,head,
                                    work,env,metadata_commands,"analysis-final-tracked",deadline)
    initial_final,final_initial_receipt=observer.read_initial(material_gate,static_raw,src,temp,head,run)
    need(observer.same_observation(final_tracked,tracked)
         and observer.same_observation(initial_final,tracked)
         and final_initial_receipt==initial_receipt and cfg.system_tool("git")==receipt["tracked_git"])
    for name in PINS:
        if live_policy_state is not None and name=="clang_public_push_route_policy.json":
            cal.rejoin_current_route_policy(src,live_policy_state)
        else:
            pin(name)
    mark("receipt")
    if dashboard_merge:
        mark("dashboard-merge")
        dashboard_checkpoint("merge-authority")
        need(indices==[] and unit_receipts==[])
        full,selected=load("flitz_full_configured_sarif.py"),load("flitz_selected_sarif.py")
        dashboard_checkpoint("merge-basis")
        expected,_=dashboard_basis(full,head,run,policy,tracked,manifest_pin,derived_pin,initial_receipt,
                                  config_pin,push_admission,cal,llvm_files,banner)
        dashboard_checkpoint("merge-payload")
        outputs=[os.environ.get("FLITZ_DASHBOARD_PAYLOAD_"+str(i)) for i in range(9 if extended_dashboard or receipt_dashboard else 8)]
        def read_verified(name):
            need(name in project_pins and name in material)
            observed,body=cfg.exact(source/name,selected.CAP,True)
            need(observed==project_pins[name] and body==material[name])
            return body
        doc=full.merge_shards(outputs,expected,policy["sourceCensus"],project_pins,read_verified,selected,extended=extended_dashboard,receipt_dashboard=receipt_dashboard,current_v29=current_v29, current_full8=current_full8, current_full8_r2=current_full8_r2)
        dashboard_checkpoint("merge-custody")
        raw=full.canonical(doc)
        out=work/("complete-configured-full8-r2-current-scoped-locations.sarif" if current_full8_r2
                  else "complete-configured-current-scoped-locations.sarif" if current_full8
                  else "complete-configured-first-party.sarif")
        cfg.save(out,raw)
        need(cfg.exact(out,MIB,True)[1]==raw
             and cfg.source_bytes(src,policy)==cfg.source_bytes(source,policy)==material
             and cfg.exact(cfgwork/"current-manifest.json",2*MIB)==manifest_pin
             and cfg.exact(cfgwork/"current-policy.json",MIB)==derived_pin
             and cfg.exact(cfgwork/"private-receipt.json",64*MIB)==config_pin
             and cal.inventory(llvm,prior["extraction"])==llvm_files
             and cal.inventory(cmake_root,receipt["extraction"])==cmake_files)
        props=doc["runs"][0]["properties"]
        if current_v29:
            encoded=full.encode_v29_merge(raw,expected)
            dashboard_output(temp,encoded,full.V29_MERGE_OUTPUT_LIMIT)
            need(cfg.exact(out,MIB,True)[1]==raw
                 and cfg.source_bytes(src,policy)==cfg.source_bytes(source,policy)==material
                 and cfg.exact(cfgwork/"current-manifest.json",2*MIB)==manifest_pin
                 and cfg.exact(cfgwork/"current-policy.json",MIB)==derived_pin)
        marker=("FLITZ_FS_FULL8_R2_CONFIGURED_PRIVATE_DRY_RUN state=OBSERVED configured_contexts=166 distinct_tu=158 unconfigured=176 headers_unassessed=333 source_rights=UNASSESSED containment=UNASSESSED" if current_full8_r2
                else "FLITZ_FS_CURRENT_FULL8_CONFIGURED_PRIVATE_DRY_RUN state=OBSERVED configured_contexts=166 distinct_tu=158 unconfigured=176 headers_unassessed=333 source_rights=UNASSESSED containment=UNASSESSED" if current_full8
                else "FLITZ_FS_V29_COMPLETE_CONFIGURED_SARIF_DRY_RUN state=OBSERVED configured_contexts=166 distinct_tu=158 unconfigured=126 headers_unassessed=258" if current_v29
                else "FLITZ_FS_RECEIPT_COMPLETE_CONFIGURED_SARIF_DRY_RUN state=OBSERVED configured_contexts=172"
                +f" distinct_tu=164 unconfigured={composition['not_configured_tu']} "
                f"headers_unassessed={composition['headers_dependency_coverage_unassessed']}" if receipt_dashboard
                else "FLITZ_FS_EXTENDED_COMPLETE_CONFIGURED_SARIF_DRY_RUN state=OBSERVED configured_contexts=170"
                +" distinct_tu=162 unconfigured=91 headers_unassessed=231" if extended_dashboard
                else "FLITZ_FS_COMPLETE_CONFIGURED_SARIF_DRY_RUN state=OBSERVED configured_contexts=166"
                +" distinct_tu=158 unconfigured=95 headers_unassessed=223")
        print(marker
              +" producer_findings="+str(props["producerFindings"])
              +" routed="+str(props["routedOccurrences"])+" unique="+str(props["firstPartyResults"])
              +" withheld="+str(props["outsideSelectedFirstPartyScope"])
              +" manifest_sha256="+expected["manifest"]+" sarif_sha256="+hashlib.sha256(raw).hexdigest()
              +" upload=NO repository_coverage=UNASSESSED",flush=True)
        if current_v29 or full8_scope:
            counts=props["scopeExclusions"]
            print(("FLITZ_FS_FULL8_R2_SCOPE_EXCLUSIONS " if current_full8_r2
                   else "FLITZ_FS_CURRENT_FULL8_SCOPE_EXCLUSIONS " if current_full8 else "FLITZ_FS_V29_COMPLETE_SCOPE_EXCLUSIONS ")
                  +"vendor_or_external="+str(counts["vendor_or_external"])
                  +" other_project="+str(counts["other_project"])+" compiler_or_system="+str(counts["compiler_or_system"])
                  +" raw=NO repository_coverage=UNASSESSED",flush=True)
        return
    # Read only the already verified retained producer reports. Routing is a
    # separate bounded projection after all existing final custody gates.
    route_records=[]
    for r in unit_receipts:
        route=route_hold("UNASSESSED",r["producer_findings"])
        if r["state"]=="OBSERVED":
            try:
                ident,body=cfg.exact(Path(rows[r["index"]]["report"]),base.REPORT_LIMIT,True)
                need(ident==r["report"] and r.get("textminimal",{}).get("state")=="OBSERVED_TEXTMINIMAL_SARIF_JOIN")
                candidates,aliases=primary_candidates(geo,base,body,r["dependencies"],r)
                need(aliases)
                route=public_finding_routes(candidates,r["dependencies"],str(source),project_pins,
                                            policy["sourceCensus"],r["producer_findings"],current_v29=current_v29 or full8_scope)
            except (OSError,ValueError,TypeError,KeyError,UnicodeError,IndexError):
                route=route_hold("HOLD_TYPED_ROUTE",r["producer_findings"])
        route_records.append({"unit":r["index"],**route})
    route_records=public_job_routes(route_records)
    attempted=sum("analyzer_command" in r for r in unit_receipts)
    dependency_closed=sum("dependencies" in r for r in unit_receipts)
    producer_reports=sum(r["producer_findings"] is not None for r in unit_receipts)
    findings=sum(r["producer_findings"] for r in unit_receipts if r["producer_findings"] is not None)
    held=sum(r["state"]!="OBSERVED" for r in unit_receipts)
    diagnostics=sum(r.get("diagnostics",0)>0 for r in unit_receipts)
    aggregate={"selected":len(indices),"analyzer_attempted":attempted,"dependency_closed":dependency_closed,
               "producer_reports":producer_reports,"reported_findings":findings,"held":held,"diagnostic_units":diagnostics,
               "textminimal_joined":sum(r.get("textminimal",{}).get("state")=="OBSERVED_TEXTMINIMAL_SARIF_JOIN" for r in unit_receipts),
               "textminimal_warning_headers":sum(r["textminimal"]["warning_headers"] for r in unit_receipts
                                                 if r.get("textminimal",{}).get("state")=="OBSERVED_TEXTMINIMAL_SARIF_JOIN")}
    cal.save_json(work/"private-receipt.json",{"schema":("flitz-clang-fs-l0-receipt-dashboard-analyzer-private/1" if receipt_dashboard else
        "flitz-clang-fs-l0-extended-analyzer-private/1" if extended_dashboard else "flitz-clang-fs-l0-analyzer-private/2"),"head":head,"run":run,
        "selection":selection,"configuration_receipt":config_pin,"material_manifest":manifest_pin,
        "current_policy":derived_pin,"current_tree":tracked["tree"],
        "initial_material_receipt":initial_receipt,"indices":indices,"aggregate":aggregate,"units":unit_receipts,
        "metadata":metadata_commands,"push_admission":push_admission,"public_finding_routes":route_records,
        "product_build":False,"repository_coverage":"UNASSESSED"})
    state="OBSERVED_SELECTED" if held==0 and producer_reports==len(indices) else "HOLD_SELECTED"
    print("CLANG_FS_L0_ANALYZER_V2 state="+state+" selection="+selection+" "
          +" ".join(k+"="+str(v) for k,v in aggregate.items())
          +f" configured_rows={composition['selected_rows']} distinct_tu={composition['selected_distinct_tu']} headers_unassessed={policy['counts']['headers']} manifest_sha256="+manifest_pin["sha256"]
          +" product_build=NO repository_coverage=UNASSESSED")
    # Log only the limited public typed route after the private receipt is durable.
    for r in route_records:
        for location in r["routes"]:
            print("CLANG_FS_PUBLIC_FINDING_R9 "+json.dumps({"unit":r["unit"],**location},
                                                          sort_keys=True,separators=(",",":")))
    route_summary={"observed_units":sum(r["state"]=="OBSERVED_TYPED_ROUTE" for r in route_records),
                   "unassessed_units":sum(r["state"]=="UNASSESSED" for r in route_records),
                   "held_units":sum(r["state"].startswith("HOLD_") for r in route_records),
                   "routed":sum(len(r["routes"]) for r in route_records),
                   "withheld_by_policy":sum(r["withheld_by_policy"] or 0 for r in route_records)}
    print("CLANG_FS_PUBLIC_FINDING_ROUTE_R9 "+" ".join(k+"="+str(v) for k,v in route_summary.items())
          +" raw_report=NO repository_coverage=UNASSESSED")
    if state=="HOLD_SELECTED":raise SystemExit(78)
    if dashboard_shard:
        mark("dashboard-producer")
        dashboard_checkpoint("route-complete")
        need(state=="OBSERVED_SELECTED" and route_summary["observed_units"]==len(indices)
             and route_summary["unassessed_units"]==route_summary["held_units"]==0)
        dashboard_checkpoint("load-module")
        full,selected=load("flitz_full_configured_sarif.py"),load("flitz_selected_sarif.py")
        dashboard_checkpoint("basis")
        expected,current_identity=dashboard_basis(full,head,run,policy,tracked,manifest_pin,derived_pin,
                                                  initial_receipt,config_pin,push_admission,cal,llvm_files,banner)
        dashboard_checkpoint("receipt-read")
        result_pin,result_body=cfg.exact(work/"private-receipt.json",selected.CAP,True)
        locked_excluded=material_gate.decode_static(static_raw)["excluded"]
        encoded=full.from_verified_receipt(result_body,expected,current_identity,policy,str(source),str(build),
                                           int(selection),locked_excluded,selected,dashboard_checkpoint,extended=extended_dashboard,receipt_dashboard=receipt_dashboard,current_v29=current_v29, current_full8=current_full8, current_full8_r2=current_full8_r2)
        dashboard_checkpoint("receipt-repeat")
        need(cfg.exact(work/"private-receipt.json",selected.CAP)==result_pin
             and cfg.source_bytes(src,policy)==cfg.source_bytes(source,policy)==material
             and cfg.exact(cfgwork/"current-manifest.json",2*MIB)==manifest_pin
             and cfg.exact(cfgwork/"current-policy.json",MIB)==derived_pin)
        dashboard_output(temp,encoded,full.OUTPUT_LIMIT)
        marker=("FLITZ_FS_FULL8_R2_CONFIGURED_PRIVATE_SHARD" if current_full8_r2
                else "FLITZ_FS_CURRENT_FULL8_CONFIGURED_PRIVATE_SHARD" if current_full8
                else "FLITZ_FS_V29_COMPLETE_CONFIGURED_SARIF_SHARD" if current_v29
                else "FLITZ_FS_RECEIPT_COMPLETE_CONFIGURED_SARIF_SHARD" if receipt_dashboard
                else "FLITZ_FS_EXTENDED_COMPLETE_CONFIGURED_SARIF_SHARD" if extended_dashboard
                else "FLITZ_FS_COMPLETE_CONFIGURED_SARIF_SHARD")
        print(marker+" state=OBSERVED shard="+selection
              +" units="+str(len(indices))+" manifest_sha256="+expected["manifest"]
              +" payload_sha256="+hashlib.sha256(encoded.encode("ascii")).hexdigest()
              +" upload=NO raw_report=NO repository_coverage=UNASSESSED",flush=True)



if __name__=="__main__":
    try:main()
    except Exception:
        need(phase in PHASES)
        if phase in ("dashboard-producer","dashboard-merge"):
            print(dashboard_hold_marker(),flush=True)
        else:
            print("CLANG_FS_L0_ANALYZER_V2 state=HOLD phase="+phase+" repository_coverage=UNASSESSED",flush=True)
        raise SystemExit(78) from None
