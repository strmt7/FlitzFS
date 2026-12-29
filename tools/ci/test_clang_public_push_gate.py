"""Pure authored push event/commit/complete changed-role boundary controls."""
import ast
import copy
import hashlib
import io
import json
from pathlib import Path
import sys
import types
import textwrap
import unittest

PIN=(28116,"f65306636786ceab6c7e8a53f7bb2683e2fefc37dae067cff2ecd9f314ca23e0")

def need(ok):
    if not ok:
        raise AssertionError("fixed synthetic push gate test")

def inline_join(raw):
    """Only parse the precise workflow Python block; never execute it."""
    text=raw.decode("utf-8","strict")
    step="      - name: Verify genuine approved singleton push before publisher acquisition\n"
    end="      - name: Verify source and synthetic known-case report guards\n"
    start="          /usr/bin/python3 -I -B -S - <<'PY'\n"
    finish="          PY\n"
    need(text.count(step)==1 and text.count(end)==1)
    chunk=text.split(step,1)[1].split(end,1)[0]
    need(chunk.count(start)==1 and chunk.count(finish)==1)
    body=ast.parse(textwrap.dedent(chunk.split(start,1)[1].split(finish,1)[0]))
    expected=ast.parse('''if os.environ.get("GITHUB_EVENT_NAME") == "push":
    try:
        result = mod.verify_push(os.environ, material_gate=material,
                                 route_gate=route, static_raw=bodies[enrollment],
                                 route_raw=bodies[route_policy])
        marker = route.marker(result, mod)
    except mod.PushHold as error:
        print("CLANG_PUBLIC_PUSH_GATE state=HOLD reason=" + error.reason)
        raise SystemExit(78) from None
    print(marker)
    if os.environ.get("GITHUB_JOB") == "automatic-shard0":
        row = result["result"]
        assert row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and row["decision"] == "PILOT"
        assert row["before"] == "d09c9ab00f6a553ed29100cf561fe7e4912b7bb9" and row["shape_changed"] is False
        assert row["changed"] == row["selected"] == 4 and row["docs"] == 0
        assert row["roster"] == [
            [".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"],
            ["tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"],
            ["tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"],
            ["tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"],
        ]
        print("CLANG_FS_AUTOMATIC_SHARD_ZERO_PULSE state=ADMITTED indices=0-20 supplier=PENDING")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") == "automatic-all-configured":
        shard = os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD")
        windows = {"0":"0-20","1":"21-41","2":"42-62","3":"63-83",
                   "4":"84-104","5":"105-125","6":"126-146","7":"147-165"}
        assert type(shard) is str and shard in windows
        row = result["result"]
        assert row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and row["decision"] == "PILOT"
        assert row["before"] == "3363664d3a53aeb2ed778d10d051b4c893e1243a" and row["shape_changed"] is False
        assert row["changed"] == 4 and row["selected"] == 4 and row["docs"] == 0
        assert row["roster"] == [
            [".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"],
            ["tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"],
            ["tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"],
            ["tools/ci/test_clang_public_push_gate.py","GATE_INPUT"],
        ]
        print("CLANG_FS_AUTOMATIC_ALL_SHARDS_PULSE state=ADMITTED shard="+shard+
              " indices="+windows[shard]+" supplier=PENDING")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") == "automatic-finding-recheck":
        shard = os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD")
        recheck_windows = {"2":"42-62","6":"126-146","7":"147-165"}
        assert type(shard) is str and shard in recheck_windows
        row = result["result"]
        assert row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and row["decision"] == "PILOT"
        assert row["before"] == "874307e215a11b57915d9f132bd1668c6ff3301b" and row["shape_changed"] is False
        assert row["changed"] == row["selected"] == 28 and row["docs"] == 0
        recheck_roster = (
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
        assert row["roster"] == [list(pair) for pair in recheck_roster]
        print("CLANG_FS_FINDING_RECHECK_PULSE state=ADMITTED shard="+shard+
              " indices="+recheck_windows[shard]+" supplier=PENDING")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") in tuple("automatic-dashboard-"+str(i) for i in range(8)) or os.environ.get("GITHUB_JOB") == "automatic-dashboard-merge":
        job = os.environ.get("GITHUB_JOB")
        shard = os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD")
        dashboard_jobs = tuple("automatic-dashboard-"+str(i) for i in range(8))
        dashboard_windows = ("0-20","21-41","42-62","63-83","84-104","105-125","126-146","147-165")
        assert (job=="automatic-dashboard-merge" and shard=="") or (job in dashboard_jobs and shard==str(dashboard_jobs.index(job)))
        row = result["result"]
        assert row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and row["decision"] == "PILOT"
        assert row["before"] == "89a99bd2568f8d17e2538dee6d2c085afec9a292" and row["shape_changed"] is False
        assert row["before_shape_sha256"] == "d5918125524e8e380820b34cadb7172bee30a13c2d856cc0937666db902d8472"
        assert row["current_shape_sha256"] == "d5918125524e8e380820b34cadb7172bee30a13c2d856cc0937666db902d8472"
        assert row["changed"] == row["selected"] == 6 and row["docs"] == 0
        dashboard_roster = (
            (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
            ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
            ("tools/ci/flitz_full_configured_sarif.py","GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
            ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
            ("tools/ci/test_flitz_full_configured_sarif.py","GATE_INPUT"),
        )
        assert row["roster"] == [list(pair) for pair in dashboard_roster]
        if job=="automatic-dashboard-merge":
            print("CLANG_FS_DASHBOARD_MERGE_PULSE state=ADMITTED shards=8 supplier=PENDING upload=NO")
        else:
            print("CLANG_FS_DASHBOARD_SHARD_PULSE state=ADMITTED shard="+shard+
                  " indices="+dashboard_windows[int(shard)]+" supplier=PENDING upload=NO")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") in tuple("automatic-current-full8-"+str(i) for i in range(8)) or os.environ.get("GITHUB_JOB") == "automatic-current-full8-merge":
        job = os.environ.get("GITHUB_JOB")
        shard = os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD")
        full8_jobs = tuple("automatic-current-full8-"+str(i) for i in range(8))
        full8_windows = ("0-20","21-41","42-62","63-83","84-104","105-125","126-146","147-165")
        assert (job=="automatic-current-full8-merge" and shard=="") or (job in full8_jobs and shard==str(full8_jobs.index(job)))
        full8_row = result["result"]
        assert full8_row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and full8_row["decision"] == "PILOT"
        assert full8_row["before"] == "70f134741fb135081d0903b74afa00a08ef1a82a" and full8_row["shape_changed"] is False
        assert full8_row["before_shape_sha256"] == "ba4e9d1a15cf27ce1020d450dfc40dcfc460e0d7cf3959b1b59bb0b382b85582"
        assert full8_row["current_shape_sha256"] == "ba4e9d1a15cf27ce1020d450dfc40dcfc460e0d7cf3959b1b59bb0b382b85582"
        assert type(full8_row["changed"]) is int and type(full8_row["selected"]) is int and type(full8_row["docs"]) is int
        assert full8_row["changed"] == full8_row["selected"] == 4 and full8_row["docs"] == 0
        full8_roster = (
            (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
            ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
            ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
        )
        assert full8_row["roster"] == [list(pair) for pair in full8_roster]
        if job=="automatic-current-full8-merge":
            print("CLANG_FS_CURRENT_FULL8_MERGE_PULSE state=ADMITTED shards=8 supplier=PENDING upload=NO")
        else:
            print("CLANG_FS_CURRENT_FULL8_SHARD_PULSE state=ADMITTED shard="+shard+
                  " indices="+full8_windows[int(shard)]+" supplier=PENDING upload=NO")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") in tuple("automatic-v29-dashboard-"+str(i) for i in range(8)) or os.environ.get("GITHUB_JOB") == "automatic-v29-dashboard-merge":
        job = os.environ.get("GITHUB_JOB")
        shard = os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD")
        v29_jobs = tuple("automatic-v29-dashboard-"+str(i) for i in range(8))
        v29_windows = ("0-20","21-41","42-62","63-83","84-104","105-125","126-146","147-165")
        assert (job=="automatic-v29-dashboard-merge" and shard=="") or (job in v29_jobs and shard==str(v29_jobs.index(job)))
        v29_row = result["result"]
        assert v29_row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and v29_row["decision"] == "PILOT"
        assert v29_row["before"] == "2a880b340bc11c4f746505eea4fba685ddd957f5" and v29_row["shape_changed"] is False
        assert v29_row["before_shape_sha256"] == "2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed"
        assert v29_row["current_shape_sha256"] == "2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed"
        assert type(v29_row["changed"]) is int and type(v29_row["selected"]) is int and type(v29_row["docs"]) is int
        assert v29_row["changed"] == v29_row["selected"] == 6 and v29_row["docs"] == 0
        v29_roster = (
            (".github/workflows/clang-fs-l0-configuration.yml","GATE_INPUT"),
            ("tools/ci/clang_fs_l0_analyzer.py","GATE_INPUT"),
            ("tools/ci/flitz_full_configured_sarif.py", "GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_analyzer.py","GATE_INPUT"),
            ("tools/ci/test_clang_public_push_gate.py","GATE_INPUT"),
            ("tools/ci/test_flitz_full_configured_sarif.py","GATE_INPUT"),
        )
        assert v29_row["roster"] == [list(pair) for pair in v29_roster]
        if job=="automatic-v29-dashboard-merge":
            print("CLANG_FS_V29_DASHBOARD_MERGE_PULSE state=ADMITTED shards=8 supplier=PENDING upload=NO")
        else:
            print("CLANG_FS_V29_DASHBOARD_SHARD_PULSE state=ADMITTED shard="+shard+
                  " indices="+v29_windows[int(shard)]+" supplier=PENDING upload=NO")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") in tuple("automatic-extended-dashboard-"+str(i) for i in range(9)) or os.environ.get("GITHUB_JOB") == "automatic-extended-dashboard-merge":
        job = os.environ.get("GITHUB_JOB")
        shard = os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD")
        extended_jobs = tuple("automatic-extended-dashboard-"+str(i) for i in range(9))
        extended_windows = ("0-20","21-41","42-62","63-83","84-104","105-125","126-146","147-167","168-169")
        assert (job=="automatic-extended-dashboard-merge" and shard=="") or (job in extended_jobs and shard==str(extended_jobs.index(job)))
        row = result["result"]
        assert row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and row["decision"] == "PILOT"
        assert row["before"] == "d4564a8f5c00d312de0bfc2fadd919c204e63c78" and row["shape_changed"] is False
        assert row.get("before_shape_sha256") == row.get("current_shape_sha256") == "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"
        assert all(type(row.get(key)) is int for key in ("changed","selected","docs"))
        assert row["changed"] == row["selected"] == 8 and row["docs"] == 0
        extended_dashboard_roster = (
            (".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"),
            ("tools/ci/flitz_full_configured_sarif.py", "GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"),
            ("tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"),
            ("tools/ci/test_flitz_full_configured_sarif.py", "GATE_INPUT"),
        )
        assert row["roster"] == [list(pair) for pair in extended_dashboard_roster]
        if job=="automatic-extended-dashboard-merge":
            print("CLANG_FS_EXTENDED_DASHBOARD_MERGE_PULSE state=ADMITTED shards=9 supplier=PENDING upload=NO")
        else:
            print("CLANG_FS_EXTENDED_DASHBOARD_SHARD_PULSE state=ADMITTED shard="+shard+
                  " indices="+extended_windows[int(shard)]+" supplier=PENDING upload=NO")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") in tuple("automatic-receipt-dashboard-"+str(i) for i in range(9)) or os.environ.get("GITHUB_JOB") == "automatic-receipt-dashboard-merge":
        job = os.environ.get("GITHUB_JOB")
        shard = os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD")
        receipt_dashboard_jobs = tuple("automatic-receipt-dashboard-"+str(i) for i in range(9))
        receipt_dashboard_windows = ("0-20","21-41","42-62","63-83","84-104","105-125","126-146","147-167","168-171")
        assert (job=="automatic-receipt-dashboard-merge" and shard=="") or (job in receipt_dashboard_jobs and shard==str(receipt_dashboard_jobs.index(job)))
        row = result["result"]
        assert row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and row["decision"] == "PILOT"
        assert row["before"] == "685824dc4baf45f4b8498ff7cb898df05b3e9370" and row["shape_changed"] is False
        assert row.get("before_shape_sha256") == row.get("current_shape_sha256") == "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f"
        assert all(type(row.get(key)) is int for key in ("changed","selected","docs"))
        assert 8 == row["changed"] == row["selected"] and row["docs"] == 0
        receipt_dashboard_roster = (
            (".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"),
            ("tools/ci/flitz_full_configured_sarif.py", "GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"),
            ("tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"),
            ("tools/ci/test_flitz_full_configured_sarif.py", "GATE_INPUT"),
        )
        assert row["roster"] == [list(pair) for pair in receipt_dashboard_roster]
        if job=="automatic-receipt-dashboard-merge":
            print("CLANG_FS_RECEIPT_DASHBOARD_MERGE_PULSE state=ADMITTED shards=9 supplier=PENDING upload=NO")
        else:
            print("CLANG_FS_RECEIPT_DASHBOARD_SHARD_PULSE state=ADMITTED shard="+shard+
                  " indices="+receipt_dashboard_windows[int(shard)]+" supplier=PENDING upload=NO")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") == "automatic-extended-portable":
        row = result["result"]
        assert os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD") == ""
        assert row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and row["decision"] == "PILOT"
        assert row["before"] == "aa0683af348e2fdd15fd7657abed68c5aa2ab058" and row["shape_changed"] is False
        assert row["before_shape_sha256"] == "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"
        assert row["current_shape_sha256"] == "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"
        assert row["changed"] == row["selected"] == 7 and row["docs"] == 0
        extended_roster = (
            (".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_profile.py", "GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"),
            ("tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"),
        )
        assert row["roster"] == [list(pair) for pair in extended_roster]
        print("CLANG_FS_EXTENDED_PORTABLE_PULSE state=ADMITTED base_rows=166 prospective_rows=170 supplier=PENDING "
              "analyzer=NO upload=NO")
        write_route("continue")
    elif os.environ.get("GITHUB_JOB") == "automatic-extended-receipts-portable":
        row = result["result"]
        assert os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD", "missing") == ""
        assert row["subject"] == "CURRENT_NATIVE_ROUTE_ONLY" and row["decision"] == "PILOT"
        assert row["before"] == "a07b11413089189bdd28348e0a5f25beea3165e5" and row["shape_changed"] is False
        assert row.get("before_shape_sha256") == row.get("current_shape_sha256") == "cd1369b9d0186f2be17fb7c26802df0c7c36ccd8dd16ac07a144715616ad03e8"
        assert all(type(row.get(key)) is int for key in ("changed","selected","docs"))
        assert row["changed"] == row["selected"] == 33 and row["docs"] == 0
        receipts_roster = (
            (".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"),
            (".github/workflows/p0-dokan-fixed-vhd-arm64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-dokan-fixed-vhd.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-fixed-carrier-detached-group.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-fixed-carrier-seed-export-push.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml", "OTHER_SELECTED"),
            (".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml", "OTHER_SELECTED"),
            ("CMakeLists.txt", "MATERIAL"),
            ("tools/ci/build_windows_h10_local_bridge_stage_b2.ps1", "OTHER_SELECTED"),
            ("tools/ci/build_windows_h10_local_bridge_stage_c1.ps1", "OTHER_SELECTED"),
            ("tools/ci/build_windows_h10_local_bridge_stage_c2.ps1", "OTHER_SELECTED"),
            ("tools/ci/build_windows_h10_local_bridge_stage_c3.ps1", "OTHER_SELECTED"),
            ("tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1", "OTHER_SELECTED"),
            ("tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"),
            ("tools/ci/clang_fs_l0_profile.py", "GATE_INPUT"),
            ("tools/ci/qualify_hosted_durable_receipt_stage_c4b.py", "OTHER_SELECTED"),
            ("tools/ci/qualify_hosted_output_transfer_stage_b1.py", "OTHER_SELECTED"),
            ("tools/ci/qualify_hosted_protected_witness_stage_c4d.py", "OTHER_SELECTED"),
            ("tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"),
            ("tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"),
            ("tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"),
        )
        assert row["roster"] == [list(pair) for pair in receipts_roster]
        print("CLANG_FS_EXTENDED_RECEIPTS_PORTABLE_PULSE state=ADMITTED base_rows=166 prospective_rows=172 "
              "supplier=PENDING analyzer=NO upload=NO")
        write_route("continue")
    else:
        assert os.environ.get("GITHUB_JOB") == "calibration"
        write_route("continue" if result["result"]["decision"] == "PILOT" else "skip")
else:
    assert os.environ.get("GITHUB_EVENT_NAME") == "workflow_dispatch"
    print("CLANG_PUBLIC_PUSH_GATE state=MANUAL_SCOPE selection=EXPLICIT scanner=NO")
    write_route("continue")
''').body[0]
    branches=[n for n in body.body if isinstance(n,ast.If)]
    need(len(branches)==1 and ast.dump(branches[0])==ast.dump(expected))

def matrix_join(raw):
    """Exact fixed eight-job matrix shape and two selection joins; no YAML execution."""
    text=raw.decode("utf-8","strict")
    first="  automatic-all-configured:\n"
    last="  automatic-finding-recheck:\n"
    manual="  manual-selected-upload:\n"
    need(text.count(first)==1 and text.count(last)==1 and text.count(manual)==1)
    expected='''    name: Clang one-shot configured shard ${{ matrix.shard }} (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '3363664d3a53aeb2ed778d10d051b4c893e1243a' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    strategy:
      fail-fast: false
      max-parallel: 2
      matrix:
        shard: ['0','1','2','3','4','5','6','7']
    env:
      FLITZ_MATRIX_SHARD_INPUT: ${{ matrix.shard }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

'''
    need(text.split(first,1)[1].split(last,1)[0]==expected)
    expected_recheck='''    name: Clang one-shot finding recheck shard ${{ matrix.shard }} (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '874307e215a11b57915d9f132bd1668c6ff3301b' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    strategy:
      fail-fast: false
      max-parallel: 2
      matrix:
        shard: ['2','6','7']
    env:
      FLITZ_MATRIX_SHARD_INPUT: ${{ matrix.shard }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

'''
    first_dashboard="  automatic-dashboard-0:\n"
    need(text.count(first_dashboard)==1 and text.index(last)<text.index(first_dashboard)<text.index(manual))
    need(text.split(last,1)[1].split(first_dashboard,1)[0]==expected_recheck)
    dashboard_expected='''  automatic-dashboard-0:
    name: Clang complete configured dry-run shard 0 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    env:
      FLITZ_DASHBOARD_SELECTION: '0'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-dashboard-1:
    name: Clang complete configured dry-run shard 1 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    env:
      FLITZ_DASHBOARD_SELECTION: '1'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-dashboard-2:
    name: Clang complete configured dry-run shard 2 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-dashboard-0]
    env:
      FLITZ_DASHBOARD_SELECTION: '2'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-dashboard-3:
    name: Clang complete configured dry-run shard 3 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-dashboard-1]
    env:
      FLITZ_DASHBOARD_SELECTION: '3'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-dashboard-4:
    name: Clang complete configured dry-run shard 4 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-dashboard-2]
    env:
      FLITZ_DASHBOARD_SELECTION: '4'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-dashboard-5:
    name: Clang complete configured dry-run shard 5 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-dashboard-3]
    env:
      FLITZ_DASHBOARD_SELECTION: '5'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-dashboard-6:
    name: Clang complete configured dry-run shard 6 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-dashboard-4]
    env:
      FLITZ_DASHBOARD_SELECTION: '6'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-dashboard-7:
    name: Clang complete configured dry-run shard 7 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-dashboard-5]
    env:
      FLITZ_DASHBOARD_SELECTION: '7'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-dashboard-merge:
    name: Clang complete configured SARIF dry-run merge (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '89a99bd2568f8d17e2538dee6d2c085afec9a292' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-dashboard-0, automatic-dashboard-1, automatic-dashboard-2, automatic-dashboard-3, automatic-dashboard-4, automatic-dashboard-5, automatic-dashboard-6, automatic-dashboard-7]
    env:
      FLITZ_DASHBOARD_SELECTION: 'off'
      FLITZ_DASHBOARD_PAYLOAD_0: ${{ needs.automatic-dashboard-0.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_1: ${{ needs.automatic-dashboard-1.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_2: ${{ needs.automatic-dashboard-2.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_3: ${{ needs.automatic-dashboard-3.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_4: ${{ needs.automatic-dashboard-4.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_5: ${{ needs.automatic-dashboard-5.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_6: ${{ needs.automatic-dashboard-6.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-dashboard-7.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

'''
    first_extended="  automatic-extended-dashboard-0:\n"
    need(text.count(first_extended)==1 and text.index(first_dashboard)<text.index(first_extended)<text.index(manual))
    need(text.split(first_dashboard,1)[1].split(first_extended,1)[0]==dashboard_expected[len(first_dashboard):])
    need(text.count("      - name: Observe actual exact selected FS L0 Clang dependencies and analyzer reports\n        id: dashboard_analysis\n")==1)
    need(text.count("    permissions:\n      security-events: write")==0)
    need(text.count("      security-events: write")==3)
    need(text.count("github.event_name == 'push' && ((github.job == 'automatic-extended-portable' || github.job == 'automatic-extended-receipts-portable') && 'off' || env.FLITZ_DASHBOARD_SELECTION || (github.job == 'automatic-all-configured' || github.job == 'automatic-finding-recheck') && env.FLITZ_MATRIX_SHARD_INPUT || github.job == 'automatic-shard0' && '0' || 'pilot') || inputs.analysis_selection") == 2)
    need(text.count("FLITZ_AUTOMATIC_MATRIX_SHARD: ${{ env.FLITZ_DASHBOARD_SELECTION != 'off' && env.FLITZ_DASHBOARD_SELECTION || (github.job == 'automatic-all-configured' || github.job == 'automatic-finding-recheck') && env.FLITZ_MATRIX_SHARD_INPUT || '' }}") == 2)
    need(text.count("\nenv:\n  FLITZ_MATRIX_SHARD_INPUT: ''\n  FLITZ_DASHBOARD_SELECTION: ''\n  FLITZ_EXTENDED_DASHBOARD_PROFILE: ''\n  FLITZ_RECEIPT_DASHBOARD_PROFILE: ''\n\njobs:\n") == 1)
    need(text.count("matrix.shard") == 4)


def extended_join(raw):
    """Check the separate configuration-only job and both analysis exclusions."""
    text=raw.decode("utf-8","strict")
    first="  automatic-extended-portable:\n"
    last="  automatic-shard0:\n"
    need(text.count(first)==1 and text.count(last)==1 and text.index(first)<text.index(last))
    expected='''  automatic-extended-portable:
    name: Clang one-shot extended portable configuration (Linux x64; no analyzer or upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'aa0683af348e2fdd15fd7657abed68c5aa2ab058' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

'''
    need(text.split(first,1)[1].split(last,1)[0]==expected[len(first):])
    need(text.count("        if: steps.route.outputs.selection == 'continue' && github.job != 'automatic-extended-portable' && github.job != 'automatic-extended-receipts-portable' && (github.event_name == 'push' || inputs.analysis_selection != 'off')\n")==2)
    need(text.count("          FLITZ_L0_PROFILE_SELECTION: ${{ env.FLITZ_RECEIPT_DASHBOARD_PROFILE || env.FLITZ_EXTENDED_DASHBOARD_PROFILE || github.job == 'automatic-extended-portable' && 'extended-portable' || github.job == 'automatic-extended-receipts-portable' && 'extended-receipts' || 'baseline' }}\n")==1)
    step="      - name: Observe actual exact FS L0 CMake and compile-command configuration\n"
    end="      - name: Observe actual exact selected FS L0 Clang dependencies and analyzer reports\n"
    need(text.count(step)==1 and text.count(end)==1)
    need("          FLITZ_L0_PROFILE_SELECTION: ${{ env.FLITZ_RECEIPT_DASHBOARD_PROFILE || env.FLITZ_EXTENDED_DASHBOARD_PROFILE || github.job == 'automatic-extended-portable' && 'extended-portable' || github.job == 'automatic-extended-receipts-portable' && 'extended-receipts' || 'baseline' }}\n" in text.split(step,1)[1].split(end,1)[0])
    need(text.count("      security-events: write")==3)


def receipts_join(raw):
    """Exact separate 172-context configuration-only job; no analyzer or upload."""
    text=raw.decode("utf-8","strict")
    first="  automatic-extended-receipts-portable:\n"
    last="  automatic-extended-portable:\n"
    need(text.count(first)==1 and text.count(last)==1 and text.index(first)<text.index(last))
    expected='''  automatic-extended-receipts-portable:
    name: Clang one-shot extended portable receipt configuration (Linux x64; no analyzer or upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'a07b11413089189bdd28348e0a5f25beea3165e5' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

'''
    need(text.split(first,1)[1].split(last,1)[0]==expected[len(first):])
    need(text.count("if: steps.route.outputs.selection == 'continue' && github.job != 'automatic-extended-portable' && github.job != 'automatic-extended-receipts-portable' && (github.event_name == 'push' || inputs.analysis_selection != 'off')\n")==2)
    need(text.count("FLITZ_L0_PROFILE_SELECTION: ${{ env.FLITZ_RECEIPT_DASHBOARD_PROFILE || env.FLITZ_EXTENDED_DASHBOARD_PROFILE || github.job == 'automatic-extended-portable' && 'extended-portable' || github.job == 'automatic-extended-receipts-portable' && 'extended-receipts' || 'baseline' }}")==1)
    need(text.count("github.event_name == 'push' && ((github.job == 'automatic-extended-portable' || github.job == 'automatic-extended-receipts-portable') && 'off' || env.FLITZ_DASHBOARD_SELECTION || (github.job == 'automatic-all-configured' || github.job == 'automatic-finding-recheck') && env.FLITZ_MATRIX_SHARD_INPUT || github.job == 'automatic-shard0' && '0' || 'pilot') || inputs.analysis_selection")==2)
    need(text.count("      security-events: write")==3)


def extended_dashboard_join(raw):
    """Exact nine new named jobs, two closed chains and a read-only all-nine merge."""
    text=raw.decode("utf-8","strict")
    first="  automatic-extended-dashboard-0:\n"
    last="  automatic-receipt-dashboard-0:\n"
    need(text.count(first)==1 and text.count(last)==1 and text.index(first)<text.index(last))
    expected='''  automatic-extended-dashboard-0:
    name: Clang extended complete configured dry-run shard 0 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '0'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-1:
    name: Clang extended complete configured dry-run shard 1 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '1'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-2:
    name: Clang extended complete configured dry-run shard 2 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-extended-dashboard-0]
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '2'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-3:
    name: Clang extended complete configured dry-run shard 3 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-extended-dashboard-1]
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '3'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-4:
    name: Clang extended complete configured dry-run shard 4 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-extended-dashboard-2]
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '4'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-5:
    name: Clang extended complete configured dry-run shard 5 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-extended-dashboard-3]
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '5'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-6:
    name: Clang extended complete configured dry-run shard 6 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-extended-dashboard-4]
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '6'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-7:
    name: Clang extended complete configured dry-run shard 7 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-extended-dashboard-5]
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '7'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-8:
    name: Clang extended complete configured dry-run shard 8 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-extended-dashboard-6]
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: '8'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-extended-dashboard-merge:
    name: Clang extended complete configured SARIF dry-run merge (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-extended-dashboard-0, automatic-extended-dashboard-1, automatic-extended-dashboard-2, automatic-extended-dashboard-3, automatic-extended-dashboard-4, automatic-extended-dashboard-5, automatic-extended-dashboard-6, automatic-extended-dashboard-7, automatic-extended-dashboard-8]
    env:
      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'
      FLITZ_DASHBOARD_SELECTION: 'off'
      FLITZ_DASHBOARD_PAYLOAD_0: ${{ needs.automatic-extended-dashboard-0.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_1: ${{ needs.automatic-extended-dashboard-1.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_2: ${{ needs.automatic-extended-dashboard-2.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_3: ${{ needs.automatic-extended-dashboard-3.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_4: ${{ needs.automatic-extended-dashboard-4.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_5: ${{ needs.automatic-extended-dashboard-5.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_6: ${{ needs.automatic-extended-dashboard-6.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-extended-dashboard-7.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_8: ${{ needs.automatic-extended-dashboard-8.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

'''
    need(text.split(first,1)[1].split(last,1)[0]==expected[len(first):])
    need(text.count("      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'")==10)
    need(text.count("  FLITZ_EXTENDED_DASHBOARD_PROFILE: ''")==1)
    need(text.count("      security-events: write")==3)
    need(text.count("""            8) [[ "${GITHUB_EVENT_NAME:-}" == push &&
                  ( ( "${GITHUB_JOB:-}" == automatic-extended-dashboard-8 &&
                      "$FLITZ_EXTENDED_DASHBOARD_PROFILE" == extended-dashboard &&
                      -z "$FLITZ_RECEIPT_DASHBOARD_PROFILE" ) ||
                    ( "${GITHUB_JOB:-}" == automatic-receipt-dashboard-8 &&
                      "$FLITZ_RECEIPT_DASHBOARD_PROFILE" == receipt-dashboard &&
                      -z "$FLITZ_EXTENDED_DASHBOARD_PROFILE" ) ) ]] || exit 78 ;;
""")==1)
    need(text.count("FLITZ_L0_PROFILE_SELECTION: ${{ env.FLITZ_RECEIPT_DASHBOARD_PROFILE || env.FLITZ_EXTENDED_DASHBOARD_PROFILE || github.job == 'automatic-extended-portable' && 'extended-portable' || github.job == 'automatic-extended-receipts-portable' && 'extended-receipts' || 'baseline' }}")==1)


def receipt_dashboard_join(raw):
    """Exact nine new named jobs, two closed chains and a read-only all-nine merge."""
    text=raw.decode("utf-8","strict")
    first="  automatic-receipt-dashboard-0:\n"
    last="  manual-selected-upload:\n"
    need(text.count(first)==1 and text.count(last)==1 and text.index(first)<text.index(last))
    expected='''  automatic-receipt-dashboard-0:
    name: Clang receipt complete configured dry-run shard 0 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '0'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-1:
    name: Clang receipt complete configured dry-run shard 1 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '1'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-2:
    name: Clang receipt complete configured dry-run shard 2 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-receipt-dashboard-0]
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '2'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-3:
    name: Clang receipt complete configured dry-run shard 3 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-receipt-dashboard-1]
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '3'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-4:
    name: Clang receipt complete configured dry-run shard 4 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-receipt-dashboard-2]
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '4'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-5:
    name: Clang receipt complete configured dry-run shard 5 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-receipt-dashboard-3]
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '5'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-6:
    name: Clang receipt complete configured dry-run shard 6 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-receipt-dashboard-4]
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '6'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-7:
    name: Clang receipt complete configured dry-run shard 7 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-receipt-dashboard-5]
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '7'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-8:
    name: Clang receipt complete configured dry-run shard 8 (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-receipt-dashboard-6]
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: '8'
    outputs:
      shard_payload: ${{ steps.dashboard_analysis.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

  automatic-receipt-dashboard-merge:
    name: Clang receipt complete configured SARIF dry-run merge (Linux x64; no upload)
    if: >-
      ${{ github.event_name == 'push' &&
          github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370' &&
          github.event.after == github.sha &&
          github.workflow_sha == github.sha &&
          github.actor == 'strmt7' && github.triggering_actor == 'strmt7' &&
          github.repository == 'strmt7/FlitzFS' &&
          github.ref == 'refs/heads/main' &&
          github.run_attempt == '1' &&
          github.event.repository.visibility == 'public' &&
          toJSON(github.event.repository.private) == 'false' }}
    permissions:
      contents: read
      attestations: read
    needs: [automatic-receipt-dashboard-0, automatic-receipt-dashboard-1, automatic-receipt-dashboard-2, automatic-receipt-dashboard-3, automatic-receipt-dashboard-4, automatic-receipt-dashboard-5, automatic-receipt-dashboard-6, automatic-receipt-dashboard-7, automatic-receipt-dashboard-8]
    env:
      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'
      FLITZ_DASHBOARD_SELECTION: 'off'
      FLITZ_DASHBOARD_PAYLOAD_0: ${{ needs.automatic-receipt-dashboard-0.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_1: ${{ needs.automatic-receipt-dashboard-1.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_2: ${{ needs.automatic-receipt-dashboard-2.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_3: ${{ needs.automatic-receipt-dashboard-3.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_4: ${{ needs.automatic-receipt-dashboard-4.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_5: ${{ needs.automatic-receipt-dashboard-5.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_6: ${{ needs.automatic-receipt-dashboard-6.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-receipt-dashboard-7.outputs.shard_payload }}
      FLITZ_DASHBOARD_PAYLOAD_8: ${{ needs.automatic-receipt-dashboard-8.outputs.shard_payload }}
    runs-on: ubuntu-24.04
    timeout-minutes: 150
    steps: *calibration_steps

'''
    need(text.split(first,1)[1].split(last,1)[0]==expected[len(first):])
    need(text.count("      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'")==10)
    need(text.count("  FLITZ_RECEIPT_DASHBOARD_PROFILE: ''")==1)
    need(text.count("      security-events: write")==3)
    need(text.count("""            8) [[ "${GITHUB_EVENT_NAME:-}" == push &&
                  ( ( "${GITHUB_JOB:-}" == automatic-extended-dashboard-8 &&
                      "$FLITZ_EXTENDED_DASHBOARD_PROFILE" == extended-dashboard &&
                      -z "$FLITZ_RECEIPT_DASHBOARD_PROFILE" ) ||
                    ( "${GITHUB_JOB:-}" == automatic-receipt-dashboard-8 &&
                      "$FLITZ_RECEIPT_DASHBOARD_PROFILE" == receipt-dashboard &&
                      -z "$FLITZ_EXTENDED_DASHBOARD_PROFILE" ) ) ]] || exit 78 ;;
""")==1)
    need(text.count("FLITZ_L0_PROFILE_SELECTION: ${{ env.FLITZ_RECEIPT_DASHBOARD_PROFILE || env.FLITZ_EXTENDED_DASHBOARD_PROFILE || github.job == 'automatic-extended-portable' && 'extended-portable' || github.job == 'automatic-extended-receipts-portable' && 'extended-receipts' || 'baseline' }}")==1)


def automatic_projection_join(raw):
    """The fixed owner ordinary push and unchanged manual pilot, plus separately checked V29 merge."""
    text=raw.decode("utf-8","strict")
    start="      - name: Produce exact scoped automatic first-party SARIF receipt\n"
    upload="      - name: Upload the sole completed automatic scoped first-party SARIF\n"
    end="      - name: Project only completed owner manual pilot first-party findings\n"
    need(text.count(start)==text.count(upload)==text.count(end)==1)
    left=text.index(start);mid=text.index(upload);right=text.index(end)
    need(left<mid<right)
    selected=text[left:mid].encode("utf-8")
    uploader=text[mid:right].encode("utf-8")
    need(len(selected)==19194 and hashlib.sha256(selected).hexdigest()=="b9e227f552a8bc1975090390bd824112798d36a43216a799cb8f58e16ad6df3a")
    need(len(uploader)==918 and hashlib.sha256(uploader).hexdigest()=="51edda65a7ad19f82f05afa7d27734a9175542129ac3157e11c6c711ab1788c4")
    need(text.count("      security-events: write")==3)
    need(text.count("uses: github/codeql-action/upload-sarif@536ab0cf61cdc964bbc218ac93b5274e7c297b2c")==3)
    need("github/codeql-action/init@" not in text and "uses:" not in text[left:mid])
    calibration="  calibration:\n"
    steps="    steps: &calibration_steps\n"
    manual="  manual-configuration:\n"
    next_job="  automatic-extended-receipts-portable:\n"
    manual_upload="  manual-selected-upload:\n"
    full="  automatic-current-full8-0:\n"
    need(all(text.count(marker)==1 for marker in (calibration,steps,manual,next_job,manual_upload,full)))
    a=text.index(calibration);b=text.index(steps);c=text.index(manual);d=text.index(next_job);e=text.index(manual_upload);f=text.index(full)
    need(a<b<left<mid<right<c<d<e<f and text[f-1:f]=="\n")
    header=text[a:b].encode("utf-8")
    config=text[c:d].encode("utf-8")
    manual_body=text[e:f-1].encode("utf-8")
    need(len(header)==633 and hashlib.sha256(header).hexdigest()=="f289153d755a86e64564c6b05c5c6c9203226b8ce77e642a9145f163c808c03e")
    need(len(config)==703 and hashlib.sha256(config).hexdigest()=="9da9d2136791c642a45c730bb354f80e3e342960e56222dbeddadc4b82149888")
    need(len(manual_body)==719 and hashlib.sha256(manual_body).hexdigest()=="edc078b56a41746a3c8fa34d8d6c3acf382ad3585e57626a56b80e3ab53baf55")



def v29_dashboard_join(raw):
    """Fixed eight same-run shard definitions, merge privilege and exact held upload source; no execution."""
    text=raw.decode("utf-8","strict")
    first="  automatic-v29-dashboard-0:\n"
    merge="  automatic-v29-dashboard-merge:\n"
    start="      - name: Admit exactly completed same-job V29 full configured first-party SARIF\n"
    upload="      - name: Upload the sole complete V29 configured first-party SARIF\n"
    end="      - name: Produce exact scoped automatic first-party SARIF receipt\n"
    markers=(first,merge,start,upload,end)
    need(all(text.count(x)==1 for x in markers))
    j=text.index(first);m=text.index(merge);a=text.index(start);b=text.index(upload);c=text.index(end)
    need(a<b<c<j<m)
    jobs=text[j:].encode("utf-8");steps=text[a:c].encode("utf-8")
    need(len(jobs)==10037 and hashlib.sha256(jobs).hexdigest()=="4af067c3c7a22e5fce2d1a611088c8058e07c7a58e8d2b5399e6ff79f04a2311")
    need(len(steps)==8109 and hashlib.sha256(steps).hexdigest()=="12af6776391d7f820402af13b14a89a6039c423291b968028ded1a2434be8599")
    need(text.count("      security-events: write")==3
         and text.count("uses: github/codeql-action/upload-sarif@536ab0cf61cdc964bbc218ac93b5274e7c297b2c")==3
         and "github/codeql-action/init@" not in text)
    need(jobs.count(b"    steps: *calibration_steps\n")==9
         and jobs.count(b"      FLITZ_V29_SCOPE: 'current-v29'\n")==9
         and jobs[:m-j].count(b"      security-events: write")==0
         and jobs[m-j:].count(b"      security-events: write")==1)
    body=text[a:b]
    p="          python -I -B -S - <<'PY'\n"
    q="          PY\n"
    need(body.count(p)==body.count(q)==1)
    actor=ast.parse(textwrap.dedent(body.split(p,1)[1].split(q,1)[0]))
    need(any(isinstance(n,ast.Try) for n in actor.body))
    need("uses:" not in body)


def current_full8_dashboard_join(raw):
    """Private-only current full8 route; historical upload authority unchanged."""
    text=raw.decode("utf-8","strict")
    first="  automatic-current-full8-0:\n"
    old="  automatic-v29-dashboard-0:\n"
    need(text.count(first)==text.count(old)==1)
    jobs=text[text.index(first):text.index(old)].encode("utf-8")
    need(len(jobs)==12651 and hashlib.sha256(jobs).hexdigest()=="e31a2f988bcfb1d0c6af56dcce101a6f7acfb22fb408e957b9d96f280c9f2fc1")
    need(jobs.count(b"    steps: *calibration_steps\n")==9
         and jobs.count(b"      FLITZ_FULL8_SCOPE: 'current-full8-v1'\n")==9
         and jobs.count(b"github.event.before == '70f134741fb135081d0903b74afa00a08ef1a82a'")==9
         and jobs.count(b"github.event.before != github.event.after")==9
         and jobs.count(b"github.workflow_ref == 'strmt7/FlitzFS/.github/workflows/clang-fs-l0-configuration.yml@refs/heads/main'")==9
         and jobs.count(b"github.event.created == false && github.event.deleted == false && github.event.forced == false")==9
         and jobs.count(b"      security-events: write")==0
         and b"uses:" not in jobs)
    need(text.count("      security-events: write")==3
         and text.count("uses: github/codeql-action/upload-sarif@536ab0cf61cdc964bbc218ac93b5274e7c297b2c")==3
         and "github.job == 'automatic-current-full8-merge'" not in text)


# Original qualified closed-roster invented fixture tests; existing gate controls remain separate.
H = None
fixture_serial = 0
GOOD = b"""import unittest
class Fixture(unittest.TestCase):
    def test_b(self):
        for number in (1, 2):
            with self.subTest(number=number):
                self.assertGreater(number, 0)
    def test_a(self):
        self.assertEqual(2 + 2, 4)
"""


def make_module(raw, name=None):
    global fixture_serial
    if name is None:
        fixture_serial += 1
        name = "invented_fixture_" + str(fixture_serial)
    obj = types.ModuleType(name)
    assert name not in sys.modules
    sys.modules[name] = obj
    exec(compile(raw, "<invented fixture>", "exec", dont_inherit=True, optimize=0),
         obj.__dict__)
    return obj


def fixture_source(body):
    return ("import unittest\nclass Fixture(unittest.TestCase):\n"
            "    def test_a(self):\n        " + body + "\n").encode()


class ClosedRosterTests(unittest.TestCase):
    def test_exact_source_roster_and_limit(self):
        self.assertEqual(H.source_roster(GOOD, "Fixture"), ("test_a", "test_b"))
        maximum = b"import unittest\nclass Fixture(unittest.TestCase):\n" + b"".join(
            ("    def test_%03d(self): pass\n" % i).encode() for i in range(256))
        names = H.source_roster(maximum, "Fixture")
        self.assertEqual(len(names), 256)
        self.assertEqual(names[0], "test_000")
        self.assertEqual(names[-1], "test_255")
        with self.assertRaisesRegex(H.RosterError, "TEST_COUNT"):
            H.source_roster(maximum + b"    def test_256(self): pass\n", "Fixture")

    def test_invented_source_refusal_matrix(self):
        cases = (
            (b"", "Fixture", "SOURCE_EXTENT"),
            ("not bytes", "Fixture", "SOURCE_EXTENT"),
            (b"x" * (1024 * 1024 + 1), "Fixture", "SOURCE_EXTENT"),
            (GOOD, "Fixture.bad", "CLASS_NAME"),
            (b"not valid:", "Fixture", "SOURCE_AST"),
            (GOOD + b"class Extra: pass\n", "Fixture", "CLASS_ROSTER"),
            (GOOD, "Wrong", "CLASS_SHAPE"),
            (GOOD.replace(b"class Fixture", b"@staticmethod\nclass Fixture"),
             "Fixture", "CLASS_SHAPE"),
            (GOOD.replace(b"unittest.TestCase", b"object"),
             "Fixture", "CLASS_BASE"),
            (GOOD.replace(b"unittest.TestCase", b"unittest.TestCase, object"),
             "Fixture", "CLASS_SHAPE"),
            (GOOD.replace(b"unittest.TestCase", b"unittest.TestCase, metaclass=type"),
             "Fixture", "CLASS_SHAPE"),
            (GOOD + b"def load_tests(*args): pass\n", "Fixture", "LOAD_TESTS"),
            (GOOD + b"    def test_a(self): pass\n", "Fixture", "METHOD_ROSTER"),
            (GOOD + b"    def run(self): pass\n", "Fixture", "METHOD_ROSTER"),
            (GOOD.replace(b"    def test_b", b"    @staticmethod\n    def test_b"),
             "Fixture", "TEST_SHAPE"),
            (GOOD.replace(b"    def test_b", b"    async def test_b"),
             "Fixture", "TEST_SHAPE"),
            (GOOD.replace(b"test_b", b"testBad"), "Fixture", "TEST_SHAPE"),
            (GOOD.replace(b"test_b", "test_é".encode()), "Fixture", "TEST_SHAPE"),
            (GOOD.replace(b"test_b(self)", b"test_b(self, extra)"),
             "Fixture", "TEST_ARGS"),
            (GOOD.replace(b"test_b(self)", b"test_b(self=0)"),
             "Fixture", "TEST_ARGS"),
            (GOOD.replace(b"test_b(self)", b"test_b(self, *args)"),
             "Fixture", "TEST_ARGS"),
            (GOOD.replace(b"test_b(self)", b"test_b(self, **kwargs)"),
             "Fixture", "TEST_ARGS"),
            (GOOD.replace(b"test_b(self)", b"test_b(self, *, extra=1)"),
             "Fixture", "TEST_ARGS"),
            (GOOD.replace(b"test_b(self)", b"test_b(self, /)"),
             "Fixture", "TEST_ARGS"),
            (GOOD.replace(b"test_b", b"check_b").replace(b"test_a", b"check_a"),
             "Fixture", "TEST_COUNT"),
        )
        self.assertEqual(len(cases), 25)
        for raw, name, reason in cases:
            with self.subTest(reason=reason), self.assertRaisesRegex(H.RosterError, reason):
                H.source_roster(raw, name)

    def test_exact_runtime_roster_positive_and_identity_digest(self):
        fixture = make_module(GOOD, "invented_fixture")
        stream = io.StringIO()
        receipt = H.run_closed_fixture(GOOD, fixture, "Fixture", stream=stream, verbosity=0)
        expected = b"invented_fixture.Fixture.test_a\ninvented_fixture.Fixture.test_b\n"
        self.assertEqual(receipt, {
            "tests": 2, "sourceBytes": len(GOOD),
            "sourceSHA256": hashlib.sha256(GOOD).hexdigest(),
            "rosterSHA256": hashlib.sha256(expected).hexdigest(),
        })
        self.assertIn("Ran 2 tests", stream.getvalue())
        other = make_module(GOOD, "other_fixture")
        other_receipt = H.run_closed_fixture(
            GOOD, other, "Fixture", stream=io.StringIO(), verbosity=0)
        self.assertEqual(other_receipt["tests"], 2)
        self.assertNotEqual(other_receipt["rosterSHA256"], receipt["rosterSHA256"])

    def test_invented_runtime_identity_refusals(self):
        wrong_method = make_module(GOOD.replace(b"test_b", b"test_c"))
        loader = make_module(GOOD)
        loader.load_tests = None
        duplicate = make_module(GOOD)
        duplicate.Alias = duplicate.Fixture
        wrong_module = make_module(GOOD, "wrong-name")
        class_module = make_module(GOOD)
        class_module.Fixture.__module__ = "other"
        orphan = make_module(GOOD)
        del sys.modules[orphan.__name__]
        extra = make_module(GOOD)
        extra.Fixture.test_extra = extra.Fixture.test_a
        missing = make_module(GOOD)
        del missing.Fixture.test_b
        swapped = make_module(GOOD)
        swapped.Fixture.test_a = swapped.Fixture.test_b
        foreign = make_module(GOOD)
        foreign.Fixture.test_a = make_module(GOOD, "foreign_fixture").Fixture.test_a
        generator_raw = fixture_source("yield 1")
        generator = make_module(generator_raw)
        cases = (
            (GOOD, {}, "MODULE_SHAPE"),
            (GOOD, wrong_method, "RUNTIME_METHODS"),
            (GOOD, loader, "MODULE_SHAPE"),
            (GOOD, duplicate, "RUNTIME_CLASSES"),
            (GOOD, wrong_module, "MODULE_NAME"),
            (GOOD, class_module, "RUNTIME_CLASS"),
            (GOOD, orphan, "MODULE_REGISTRY"),
            (GOOD, extra, "RUNTIME_METHODS"),
            (GOOD, missing, "RUNTIME_METHODS"),
            (GOOD, swapped, "RUNTIME_METHOD_SHAPE"),
            (GOOD, foreign, "RUNTIME_METHOD_SHAPE"),
            (generator_raw, generator, "RUNTIME_METHOD_SHAPE"),
        )
        self.assertEqual(len(cases), 12)
        for raw, fixture, reason in cases:
            with self.subTest(reason=reason), self.assertRaisesRegex(H.RosterError, reason):
                H.run_closed_fixture(raw, fixture, "Fixture", stream=io.StringIO(), verbosity=0)

    def test_exact_suite_leaf_shape_and_identity(self):
        fixture = make_module(GOOD)
        klass, functions, expected = H._bind(GOOD, fixture, "Fixture")
        a, b = klass("test_a"), klass("test_b")
        good = unittest.TestSuite([unittest.TestSuite([b]), a])
        leaves = H._suite_leaves(good, klass, functions, expected)
        self.assertEqual({entry[1] for entry in leaves.values()}, set(expected))
        self.assertEqual(len(leaves), 2)
        other = make_module(GOOD, "outside").Fixture("test_a")
        cyclic = unittest.TestSuite()
        cyclic._tests.append(cyclic)
        deep = unittest.TestSuite([a, b])
        for _ in range(5):
            deep = unittest.TestSuite([deep])
        bad = unittest.TestSuite()
        bad._tests = [object()]

        class OtherSuite(unittest.TestSuite):
            pass

        cases = (
            (unittest.TestSuite(), "SUITE_CONTAINER"),
            (unittest.TestSuite([a]), "LEAF_ROSTER"),
            (unittest.TestSuite([a, a]), "LEAF_DUPLICATE"),
            (unittest.TestSuite([a, klass("test_a")]), "LEAF_ROSTER"),
            (unittest.TestSuite([a, other]), "LEAF_CLASS"),
            (cyclic, "SUITE_CONTAINER"),
            (deep, "SUITE_BOUNDS"),
            (bad, "LEAF_CLASS"),
            (OtherSuite([a, b]), "LEAF_CLASS"),
        )
        self.assertEqual(len(cases), 9)
        for suite, reason in cases:
            with self.subTest(reason=reason), self.assertRaisesRegex(H.RosterError, reason):
                H._suite_leaves(suite, klass, functions, expected)

    def test_trace_exact_positive_and_finite_refusals(self):
        expected = ("a", "b")
        trace = H._Trace(expected)
        for name in ("b", "a"):
            trace.start(name)
            trace.subtest(name)
            trace.success(name)
            trace.stop(name)
        trace.complete()
        cases = (
            ((("start", "a"), ("start", "b")), "START_ROSTER"),
            ((("start", "outside"),), "START_ROSTER"),
            ((("start", "a"), ("stop", "a"), ("start", "a")), "START_ROSTER"),
            ((("success", "a"),), "SUCCESS_ROSTER"),
            ((("success", None),), "SUCCESS_ROSTER"),
            ((("start", "a"), ("success", "b")), "SUCCESS_ROSTER"),
            ((("start", "a"), ("success", "a"), ("success", "a")), "SUCCESS_ROSTER"),
            ((("stop", None),), "STOP_ROSTER"),
            ((("start", "a"), ("stop", "b")), "STOP_ROSTER"),
            ((("subtest", None),), "SUBTEST_OWNER"),
            ((("start", "a"), ("subtest", "b")), "SUBTEST_OWNER"),
            ((("start", "a"), ("success", "a"), ("subtest", "a")), "SUBTEST_OWNER"),
            ((("start", "a"), ("stop", "a"), ("complete", None)), "TRACE_INCOMPLETE"),
            ((("start", "a"), ("success", "a"), ("complete", None)), "TRACE_INCOMPLETE"),
            ((("start", "a"), ("success", "a"), ("stop", "a"), ("complete", None)),
             "TRACE_INCOMPLETE"),
        )
        self.assertEqual(len(cases), 15)
        for ops, reason in cases:
            trace = H._Trace(expected)
            with self.subTest(reason=reason), self.assertRaisesRegex(H.RosterError, reason):
                for call, name in ops:
                    action = getattr(trace, call)
                    action() if call == "complete" else action(name)
        for bad in ((), ("a", "a"), ("b", "a"), (None,), ["a"]):
            with self.subTest(bad=bad), self.assertRaisesRegex(H.RosterError, "TRACE_EXPECTED"):
                H._Trace(bad)

    def test_invented_failure_skip_error_subtest_and_expected_failures(self):
        failure_raw = fixture_source("self.fail('invented')")
        fail_fixture = make_module(failure_raw)
        skip_raw = fixture_source("self.skipTest('invented')")
        error_raw = fixture_source("raise RuntimeError('invented')")
        sub_raw = fixture_source("with self.subTest(i=1): self.fail('invented')")
        setup_raw = (b"import unittest\nclass Fixture(unittest.TestCase):\n"
                     b"    @classmethod\n    def setUpClass(cls): raise RuntimeError('invented')\n"
                     b"    def test_a(self): pass\n")
        expected_fail = make_module(failure_raw)
        expected_fail.Fixture.test_a.__unittest_expecting_failure__ = True
        unexpected_success_raw = fixture_source("pass")
        unexpected_success = make_module(unexpected_success_raw)
        unexpected_success.Fixture.test_a.__unittest_expecting_failure__ = True
        cases = (
            (failure_raw, fail_fixture),
            (skip_raw, make_module(skip_raw)),
            (error_raw, make_module(error_raw)),
            (sub_raw, make_module(sub_raw)),
            (setup_raw, make_module(setup_raw)),
            (failure_raw, expected_fail),
            (unexpected_success_raw, unexpected_success),
        )
        self.assertEqual(len(cases), 7)
        for raw, fixture in cases:
            with self.subTest(raw=hashlib.sha256(raw).hexdigest()), self.assertRaisesRegex(
                    H.RosterError, "RESULT_INCOMPLETE"):
                H.run_closed_fixture(raw, fixture, "Fixture", stream=io.StringIO(), verbosity=0)

    def test_runtime_leaf_mutation_or_unexpected_verbosity_refuses(self):
        mutation_raw = fixture_source("self._testMethodName = 'outside'")
        with self.assertRaisesRegex(H.RosterError, "LEAF_METHOD"):
            H.run_closed_fixture(mutation_raw, make_module(mutation_raw), "Fixture",
                                 stream=io.StringIO(), verbosity=0)
        for verbosity in (False, -1, 3, "0"):
            with self.subTest(verbosity=verbosity), self.assertRaisesRegex(H.RosterError, "VERBOSITY"):
                H.run_closed_fixture(GOOD, make_module(GOOD), "Fixture", stream=io.StringIO(),
                                     verbosity=verbosity)


def main():
    need(len(sys.argv)==3 and sys.flags.isolated and sys.flags.dont_write_bytecode and sys.flags.no_site)
    file=Path(sys.argv[1])
    raw=file.read_bytes()
    need((len(raw),hashlib.sha256(raw).hexdigest())==PIN)
    mod=types.ModuleType("exact_public_push_gate")
    exec(compile(raw,str(file),"exec",dont_inherit=True,optimize=0),mod.__dict__)
    tree="1"*40
    newtree="2"*40
    previous=("tree "+tree+"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              "committer Fixture <fixture@example.invalid> 1 +0000\n\nOld synthetic.\n").encode("ascii")
    before=mod.native_commit(previous)
    def commit(parents):
        return ("tree "+newtree+"\n"+"".join("parent "+v+"\n" for v in parents)+
                "author Fixture <fixture@example.invalid> 2 +0000\n"
                "committer Fixture <fixture@example.invalid> 2 +0000\n\nNew synthetic.\n").encode("ascii")
    current=commit([before])
    head=mod.native_commit(current)
    paths=mod.APPROVED_PATHS
    diff=b"".join(p.encode("ascii")+b"\0" for p in paths)
    event={"repository":{"full_name":mod.REPO,"private":False,"visibility":"public"},
           "ref":mod.BRANCH,"before":before,"after":head,
           "created":False,"deleted":False,"forced":False,
           "commits":[{"id":head,"distinct":True}],"head_commit":{"id":head,"distinct":True}}
    parsed=mod.strict_event(json.dumps(event).encode())
    need(mod.event_claim(parsed,head,before)=={"head":head,"before":before,"commits":1})
    want={"head":head,"before":before,"tree":newtree,"before_tree":tree,"changed":len(paths)}
    need(mod.commit_join(current,previous,head,before,tree,diff,paths)==want)
    # The same exact roster may be ordered differently by native Git.
    need(mod.commit_join(current,previous,head,before,tree,b"".join(p.encode()+b"\0" for p in reversed(paths)),paths)==want)
    observed=0
    def refuse(label,fn):
        nonlocal observed
        try:
            fn()
        except mod.PushHold as e:
            need(e.reason==label)
            observed+=1
        else:
            need(False)
    for raw,reason in (
        (b"{}",None),(b'{"before":"x","before":"y"}',"event-json"),(b'{"x":NaN}',"event-json"),
        (b"\xff","event-json"),(b"[]","event-json"),(b"","event-extent"),
        (b"x"*(mod.CAP+1),"event-extent"),
    ):
        if reason is None:need(mod.strict_event(raw)=={})
        else:refuse(reason,lambda raw=raw:mod.strict_event(raw))
    changes=(
        ("repository",{"full_name":"another/repo","private":False,"visibility":"public"},"event-context"),
        ("repository",{"full_name":mod.REPO,"private":True,"visibility":"private"},"event-context"),
        ("repository",{"full_name":mod.REPO,"private":False,"visibility":"internal"},"event-context"),
        ("ref","refs/heads/another","event-context"),("before","3"*40,"event-before-head"),
        ("after","3"*40,"event-before-head"),("created",True,"event-flags"),("deleted",True,"event-flags"),
        ("forced",True,"event-flags"),("forced",0,"event-flags"),("commits",[],"event-singleton"),
        ("commits",[{"id":head,"distinct":True},{"id":head,"distinct":True}],"event-singleton"),
        ("commits",[{"id":head,"distinct":False}],"event-singleton"),
        ("head_commit",{"id":"3"*40,"distinct":True},"event-singleton"),
        ("head_commit",None,"event-singleton"),
    )
    for name,value,reason in changes:
        x=copy.deepcopy(event)
        x[name]=value
        refuse(reason,lambda x=x:mod.event_claim(x,head,before))
    def joined(cur=current,prev=previous,h=head,b=before,t=tree,d=diff,p=paths):
        return mod.commit_join(cur,prev,h,b,t,d,p)
    refuse("commit-identity",lambda:joined(cur=current+b"x"))
    refuse("commit-identity",lambda:joined(prev=previous+b"x"))
    refuse("commit-before-tree",lambda:joined(t="3"*40))
    merge=commit([before,"3"*40])
    refuse("commit-parent",lambda:joined(cur=merge,h=mod.native_commit(merge)))
    other=commit(["3"*40])
    refuse("commit-parent",lambda:joined(cur=other,h=mod.native_commit(other)))
    invalid=current.replace(b"\n\n",b"\n",1)
    refuse("commit-header",lambda:joined(cur=invalid,h=mod.native_commit(invalid)))
    refuse("changed-format",lambda:joined(d=diff[:-1]))
    refuse("changed-format",lambda:joined(d=diff+paths[0].encode()+b"\0"))
    refuse("changed-format",lambda:joined(d=diff+b"\0"))
    refuse("changed-exact",lambda:joined(d=diff+b"other.py\0"))
    refuse("changed-exact",lambda:joined(d=diff[len(paths[0])+1:]))
    refuse("changed-exact",lambda:joined(d=diff.replace(paths[0].encode(),b"../outside",1)))
    refuse("changed-roster",lambda:joined(p=tuple(reversed(paths))))
    refuse("changed-roster",lambda:joined(p=paths+(paths[-1],)))
    refuse("changed-roster",lambda:joined(p=paths+("x/../y",)))
    need(observed==36)
    print("CLANG_PUBLIC_PUSH_GATE_SYNTHETIC positives=4 refusals="+str(observed)+" git=NO workflow=NO scanner=NO")
    # Exercise exact marker and actual launcher AST, including prior stale 10.
    raw=Path(sys.argv[2]).read_bytes()
    inline_join(raw)
    automatic_projection_join(raw)
    auto_refused=0
    start=b"      - name: Produce exact scoped automatic first-party SARIF receipt\n"
    end=b"      - name: Upload the sole completed automatic scoped first-party SARIF\n"
    left=raw.index(start);right=raw.index(end);selected=raw[left:right]
    for old,new in (
        (b"steps.dashboard_analysis.outcome == 'success' &&",b""),
        (b"github.event_name == 'push'",b"github.event_name == 'workflow_dispatch'"),
        (b"github.job == 'calibration'",b"github.job == 'foreign'"),
        (b"FLITZ_AUTO_EXPECTED_BEFORE: ${{ github.event.before }}",b"FLITZ_AUTO_EXPECTED_BEFORE: ${{ github.sha }}"),
        (b"automatic-selected-first-party.sarif",b"foreign-selected-first-party.sarif"),
        (b"        run: |",b"        uses: github/codeql-action/upload-sarif@536ab0cf61cdc964bbc218ac93b5274e7c297b2c\n        run: |"),
    ):
        need(selected.count(old)==1)
        try:
            automatic_projection_join(raw[:left]+selected.replace(old,new,1)+raw[right:])
        except AssertionError:
            auto_refused+=1
        else:
            need(False)
    write=b"      security-events: write"
    need(raw.count(write)==3)
    try:
        automatic_projection_join(raw.replace(write,write+b"\n"+write,1))
    except AssertionError:
        auto_refused+=1
    else:
        need(False)
    need(auto_refused==7)
    print("FLITZ_FS_AUTOMATIC_SCOPED_SARIF_WORKFLOW_SYNTHETIC positives=1 producer_refused=7 upload_execution=NO scanner=NO")
    upload_start=b"      - name: Upload the sole completed automatic scoped first-party SARIF\n"
    upload_end=b"      - name: Project only completed owner manual pilot first-party findings\n"
    left=raw.index(upload_start);right=raw.index(upload_end);uploader=raw[left:right]
    upload_refused=0
    for old,new in (
        (b"steps.automatic_scoped_sarif.outcome == 'success' &&",b""),
        (b"github.event_name == 'push'",b"github.event_name == 'workflow_dispatch'"),
        (b"github.job == 'calibration'",b"github.job == 'foreign'"),
        (b"536ab0cf61cdc964bbc218ac93b5274e7c297b2c",b"0"*40),
        (b"automatic-selected-first-party.sarif",b""),
        (b"category: ${{ steps.automatic_scoped_sarif.outputs.category }}",b"category: unqualified"),
        (b"checkout_path: ${{ github.workspace }}",b"checkout_path: ${{ runner.temp }}"),
        (b"wait-for-processing: true",b"wait-for-processing: false"),
    ):
        need(uploader.count(old)==1)
        try:
            automatic_projection_join(raw[:left]+uploader.replace(old,new,1)+raw[right:])
        except AssertionError:
            upload_refused+=1
        else:
            need(False)
    job_refused=0
    for start,end,old,new in (
        (b"  calibration:\n",b"    steps: &calibration_steps\n",
         b"github.event_name == 'push'",b"github.event_name == 'workflow_dispatch'"),
        (b"  calibration:\n",b"    steps: &calibration_steps\n",
         b"      security-events: write",b"      security-events: read"),
        (b"  manual-configuration:\n",b"  automatic-extended-receipts-portable:\n",
         b"      attestations: read",b"      attestations: read\n      security-events: write"),
        (b"  manual-configuration:\n",b"  automatic-extended-receipts-portable:\n",
         b"inputs.analysis_selection != 'pilot'",b"inputs.analysis_selection == 'pilot'"),
    ):
        left=raw.index(start);right=raw.index(end);section=raw[left:right]
        need(section.count(old)==1)
        try:
            automatic_projection_join(raw[:left]+section.replace(old,new,1)+raw[right:])
        except AssertionError:
            job_refused+=1
        else:
            need(False)
    need(upload_refused==8 and job_refused==4)
    print("FLITZ_FS_AUTOMATIC_SCOPED_SARIF_UPLOAD_WORKFLOW_SYNTHETIC upload_refused=8 jobs_refused=4 upload_execution=NO scanner=NO")
    need(mod.approved_push_marker({"result":want})==
         "CLANG_PUBLIC_PUSH_GATE state=OBSERVED_SINGLETON changed="+str(len(paths))+" selection=pilot scanner=NO")
    for wrong in ({"result":{"changed":10}},{"result":{"changed":len(paths)+1}},
                  {"result":{"changed":True}},{"result":{}},{}):
        refuse("changed-exact",lambda wrong=wrong:mod.approved_push_marker(wrong))
    inline_refused=0
    needle=b"              print(marker)\n"
    need(raw.count(needle)==1)
    for bad in (raw.replace(needle,b'              assert result["result"]["changed"] == 10\n'+needle,1),
                raw.replace(needle,b'              print("hardcoded-marker")\n',1)):
        try:
            inline_join(bad)
        except AssertionError:
            inline_refused+=1
        else:
            need(False)
    # Exact one-shot job, parent and complete roster are part of the parsed contract.
    directed=(
        (b'os.environ.get("GITHUB_JOB") == "automatic-shard0"', b'os.environ.get("GITHUB_JOB") == "foreign"'),
        (b'row["before"] == "d09c9ab00f6a553ed29100cf561fe7e4912b7bb9"', b'row["before"] == "b9b1649e192e5851fbe853a1ba683238cc53d8eb"'),
        (b'row["changed"] == row["selected"] == 4', b'row["changed"] == row["selected"] == 3'),
        (b'["tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"]', b'["tools/ci/foreign.py", "GATE_INPUT"]'),
    )
    for needle_before,needle_after in directed:
        need(raw.count(needle_before)==1)
        try:
            inline_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            inline_refused+=1
        else:
            need(False)
    matrix_join(raw)
    matrix_refused=0
    matrix_mutations=(
        (b"max-parallel: 2", b"max-parallel: 3"),
        (b"FLITZ_MATRIX_SHARD_INPUT: ''", b"FLITZ_MATRIX_SHARD_INPUT: '0'"),
        (b"FLITZ_MATRIX_SHARD_INPUT: ${{ matrix.shard }}", b"FLITZ_MATRIX_SHARD_INPUT: '0'"),
        (b"fail-fast: false", b"fail-fast: true"),
        (b"shard: ['0','1','2','3','4','5','6','7']", b"shard: ['0','1','2','3','4','5','6']"),
        (b"shard: ['0','1','2','3','4','5','6','7']", b"shard: ['0','1','2','3','4','5','6','6']"),
        (b"github.event.before == '3363664d3a53aeb2ed778d10d051b4c893e1243a'", b"github.event.before == '0000000000000000000000000000000000000000'"),
    )
    for needle_before,needle_after in matrix_mutations:
        count=2 if needle_before in (b"max-parallel: 2", b"fail-fast: false",
            b"FLITZ_MATRIX_SHARD_INPUT: ${{ matrix.shard }}") else 1
        need(raw.count(needle_before)==count)
        try:
            matrix_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            matrix_refused+=1
        else:
            need(False)
    selection_needle=b"github.event_name == 'push' && ((github.job == 'automatic-extended-portable' || github.job == 'automatic-extended-receipts-portable') && 'off' || env.FLITZ_DASHBOARD_SELECTION || (github.job == 'automatic-all-configured' || github.job == 'automatic-finding-recheck') && env.FLITZ_MATRIX_SHARD_INPUT || github.job == 'automatic-shard0' && '0' || 'pilot') || inputs.analysis_selection"
    need(raw.count(selection_needle)==2)
    try:
        matrix_join(raw.replace(selection_needle,b"inputs.analysis_selection",1))
    except AssertionError:
        matrix_refused+=1
    else:
        need(False)
    shared_shard=b"FLITZ_AUTOMATIC_MATRIX_SHARD: ${{ env.FLITZ_DASHBOARD_SELECTION != 'off' && env.FLITZ_DASHBOARD_SELECTION || (github.job == 'automatic-all-configured' || github.job == 'automatic-finding-recheck') && env.FLITZ_MATRIX_SHARD_INPUT || '' }}"
    need(raw.count(shared_shard)==2)
    try:
        matrix_join(raw.replace(shared_shard,shared_shard.replace(b"env.FLITZ_MATRIX_SHARD_INPUT",b"matrix.shard"),1))
    except AssertionError:
        matrix_refused+=1
    else:
        need(False)
    all_directed=(
        (b'os.environ.get("GITHUB_JOB") == "automatic-all-configured"', b'os.environ.get("GITHUB_JOB") == "foreign"'),
        (b'row["before"] == "3363664d3a53aeb2ed778d10d051b4c893e1243a"', b'row["before"] == "0000000000000000000000000000000000000000"'),
        (b'row["changed"] == 4 and row["selected"] == 4', b'row["changed"] == 3 and row["selected"] == 4'),
        (b'["tools/ci/test_clang_public_push_gate.py","GATE_INPUT"]', b'["tools/ci/foreign.py","GATE_INPUT"]'),
        (b'assert type(shard) is str and shard in windows', b'assert type(shard) is str'),
    )
    for needle_before,needle_after in all_directed:
        need(raw.count(needle_before)==1)
        try:
            inline_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            inline_refused+=1
        else:
            need(False)
    need(matrix_refused==9 and observed==41 and inline_refused==11)
    print("CLANG_PUBLIC_PUSH_INLINE_SYNTHETIC positives=2 refusals=16 roster="+str(len(paths))+" workflow=NO scanner=NO")
    print("CLANG_FS_AUTOMATIC_ALL_SHARDS_MATRIX_SYNTHETIC positives=1 refused=9 shards=8 max_parallel=2 upload=NO")
    recheck_inline=0
    for needle_before,needle_after in (
        (b'os.environ.get("GITHUB_JOB") == "automatic-finding-recheck"', b'os.environ.get("GITHUB_JOB") == "foreign"'),
        (b'row["before"] == "874307e215a11b57915d9f132bd1668c6ff3301b"', b'row["before"] == "0000000000000000000000000000000000000000"'),
        (b'row["changed"] == row["selected"] == 28', b'row["changed"] == row["selected"] == 27'),
        (b'assert type(shard) is str and shard in recheck_windows', b'assert type(shard) is str'),
        (b'("tests/test_native_volume_file.cpp","MATERIAL")', b'("tests/foreign.cpp","MATERIAL")'),
    ):
        need(raw.count(needle_before)==1)
        try:
            inline_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            recheck_inline+=1
        else:
            need(False)
    recheck_matrix=0
    for needle_before,needle_after in (
        (b"shard: ['2','6','7']", b"shard: ['2','6','6']"),
        (b"shard: ['2','6','7']", b"shard: ['0','2','6','7']"),
        (b"github.event.before == '874307e215a11b57915d9f132bd1668c6ff3301b'", b"github.event.before == '0000000000000000000000000000000000000000'"),
        (b"Clang one-shot finding recheck shard", b"Clang arbitrary shard"),
    ):
        need(raw.count(needle_before)==1)
        try:
            matrix_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            recheck_matrix+=1
        else:
            need(False)
    need(recheck_inline==5 and recheck_matrix==4)
    print("CLANG_FS_FINDING_RECHECK_ROUTE_SYNTHETIC inline_refused=5 matrix_refused=4 shards=3 max_parallel=2 upload=NO")
    dashboard_inline=0
    for needle_before,needle_after in (
        (b'row["before"] == "89a99bd2568f8d17e2538dee6d2c085afec9a292"', b'row["before"] == "0000000000000000000000000000000000000000"'),
        (b'row["before_shape_sha256"] == "d5918125524e8e380820b34cadb7172bee30a13c2d856cc0937666db902d8472"', b'row["before_shape_sha256"] == "'+b'0'*64+b'"'),
        (b'row["current_shape_sha256"] == "d5918125524e8e380820b34cadb7172bee30a13c2d856cc0937666db902d8472"', b'row["current_shape_sha256"] == "'+b'0'*64+b'"'),
        (b'row["changed"] == row["selected"] == 6', b'row["changed"] == row["selected"] == 5'),
        (b'("tools/ci/flitz_full_configured_sarif.py","GATE_INPUT")', b'("tools/ci/flitz_full_configured_sarif.py","ENROLLED_TRANSITION")'),
        (b'row["before"] == "89a99bd2568f8d17e2538dee6d2c085afec9a292" and row["shape_changed"] is False', b'row["before"] == "89a99bd2568f8d17e2538dee6d2c085afec9a292" and row["shape_changed"] is True'),
        (b'job=="automatic-dashboard-merge" and shard==""', b'job=="automatic-dashboard-merge"'),
        (b'shard==str(dashboard_jobs.index(job))', b'shard in dashboard_windows'),
    ):
        need(raw.count(needle_before)==1)
        try:
            inline_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            dashboard_inline+=1
        else:
            need(False)
    dashboard_jobs_refused=0
    for needle_before,needle_after in (
        (b"    needs: [automatic-dashboard-0]\n", b"    needs: [automatic-dashboard-1]\n"),
        (b"    needs: [automatic-dashboard-1]\n", b"    needs: []\n"),
        (b"    env:\n      FLITZ_DASHBOARD_SELECTION: '7'\n", b"    env:\n      FLITZ_DASHBOARD_SELECTION: '0'\n"),
        (b"    env:\n      FLITZ_DASHBOARD_SELECTION: 'off'\n", b"    env:\n      FLITZ_DASHBOARD_SELECTION: 'pilot'\n"),
        (b"      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-dashboard-7.outputs.shard_payload }}", b"      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-dashboard-6.outputs.shard_payload }}"),
        (b"        id: dashboard_analysis\n", b"        id: unrelated\n"),
        (b"    needs: [automatic-dashboard-0, automatic-dashboard-1, automatic-dashboard-2, automatic-dashboard-3, automatic-dashboard-4, automatic-dashboard-5, automatic-dashboard-6, automatic-dashboard-7]", b"    needs: [automatic-dashboard-0]"),
        (b"Clang complete configured SARIF dry-run merge (Linux x64; no upload)", b"Clang complete configured SARIF upload"),
    ):
        need(raw.count(needle_before)==1)
        try:
            matrix_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            dashboard_jobs_refused+=1
        else:
            need(False)
    need(dashboard_inline==8 and dashboard_jobs_refused==8)
    print("CLANG_FS_DASHBOARD_ROUTE_SYNTHETIC inline_refused=8 jobs_refused=8 shards=8 chains=2 merge=1 upload=NO")


    extended_inline=0
    for needle_before,needle_after in (
        (b'os.environ.get("GITHUB_JOB") == "automatic-extended-portable"', b'os.environ.get("GITHUB_JOB") == "foreign"'),
        (b'row["before"] == "aa0683af348e2fdd15fd7657abed68c5aa2ab058"', b'row["before"] == "'+b'0'*40+b'"'),
        (b'row["before_shape_sha256"] == "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"', b'row["before_shape_sha256"] == "'+b'0'*64+b'"'),
        (b'row["current_shape_sha256"] == "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"', b'row["current_shape_sha256"] == "'+b'0'*64+b'"'),
        (b'row["changed"] == row["selected"] == 7', b'row["changed"] == row["selected"] == 6'),
        (b'assert row["roster"] == [list(pair) for pair in extended_roster]', b'assert row["roster"]'),
        (b'assert os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD") == ""',
         b'assert os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD") == "0"'),
    ):
        need(raw.count(needle_before)==1)
        try:
            inline_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            extended_inline+=1
        else:
            need(False)
    extended_join(raw)
    extended_jobs=0
    for needle_before,needle_after,count in (
        (b"automatic-extended-portable:\n", b"automatic-foreign:\n", 1),
        (b"github.event.before == 'aa0683af348e2fdd15fd7657abed68c5aa2ab058'", b"github.event.before == '"+b'0'*40+b"'", 1),
        (b"Clang one-shot extended portable configuration (Linux x64; no analyzer or upload)",
         b"Clang arbitrary extended configuration", 1),
        (b"github.job != 'automatic-extended-portable'", b"github.job != 'foreign'", 2),
        (b"FLITZ_L0_PROFILE_SELECTION: ${{ env.FLITZ_RECEIPT_DASHBOARD_PROFILE || env.FLITZ_EXTENDED_DASHBOARD_PROFILE || github.job == 'automatic-extended-portable' && 'extended-portable' || github.job == 'automatic-extended-receipts-portable' && 'extended-receipts' || 'baseline' }}",
         b"FLITZ_L0_PROFILE_SELECTION: 'extended-portable'", 1),
    ):
        need(raw.count(needle_before)==count)
        try:
            extended_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            extended_jobs+=1
        else:
            need(False)
    need(extended_inline==7 and extended_jobs==5)
    print("CLANG_FS_EXTENDED_PORTABLE_ROUTE_SYNTHETIC inline_refused=7 jobs_refused=5 analyzer=NO upload=NO")
    receipts_inline=0
    for needle_before,needle_after in (
        (b'os.environ.get("GITHUB_JOB") == "automatic-extended-receipts-portable"',
         b'os.environ.get("GITHUB_JOB") == "foreign"'),
        (b'row["before"] == "a07b11413089189bdd28348e0a5f25beea3165e5"', b'row["before"] == "'+b'0'*40+b'"'),
        (b'row.get("before_shape_sha256") == row.get("current_shape_sha256") == "cd1369b9d0186f2be17fb7c26802df0c7c36ccd8dd16ac07a144715616ad03e8"',
         b'row.get("before_shape_sha256") == row.get("current_shape_sha256")'),
        (b'row["changed"] == row["selected"] == 33', b'row["changed"] == row["selected"] == 32'),
        (b'assert row["roster"] == [list(pair) for pair in receipts_roster]', b'assert row["roster"]'),
        (b'os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD", "missing") == ""',
         b'os.environ.get("FLITZ_AUTOMATIC_MATRIX_SHARD", "missing") == "0"'),
        (b'("CMakeLists.txt", "MATERIAL"),', b'("CMakeLists.txt", "OTHER_SELECTED"),'),
    ):
        need(raw.count(needle_before)==1)
        try:
            inline_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            receipts_inline+=1
        else:
            need(False)
    receipts_join(raw)
    receipts_jobs=0
    for needle_before,needle_after,count in (
        (b"automatic-extended-receipts-portable:\n",b"automatic-foreign-receipts:\n",1),
        (b"github.event.before == 'a07b11413089189bdd28348e0a5f25beea3165e5'",b"github.event.before == '"+b'0'*40+b"'",1),
        (b"Clang one-shot extended portable receipt configuration (Linux x64; no analyzer or upload)",
         b"Clang arbitrary receipt configuration",1),
        (b"github.job != 'automatic-extended-receipts-portable'",b"github.job != 'foreign'",2),
        (b"github.job == 'automatic-extended-receipts-portable' && 'extended-receipts'",
         b"github.job == 'automatic-extended-receipts-portable' && 'extended-portable'",1),
        (b"github.job == 'automatic-extended-receipts-portable') && 'off'",
         b"github.job == 'automatic-extended-receipts-portable') && 'pilot'",2),
    ):
        need(raw.count(needle_before)==count)
        try:
            receipts_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            receipts_jobs+=1
        else:
            need(False)
    need(receipts_inline==7 and receipts_jobs==6)
    print("CLANG_FS_EXTENDED_RECEIPTS_PORTABLE_ROUTE_SYNTHETIC inline_refused=7 jobs_refused=6 analyzer=NO upload=NO")
    full_inline=0
    for needle_before,needle_after in (
        (b'os.environ.get("GITHUB_JOB") in tuple("automatic-extended-dashboard-"+str(i) for i in range(9))',
         b'os.environ.get("GITHUB_JOB") in tuple("foreign-"+str(i) for i in range(9))'),
        (b'row["before"] == "d4564a8f5c00d312de0bfc2fadd919c204e63c78"', b'row["before"] == "'+b'0'*40+b'"'),
        (b'row.get("before_shape_sha256") == row.get("current_shape_sha256") == "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a"',
         b'row.get("before_shape_sha256") == row.get("current_shape_sha256")'),
        (b'row["changed"] == row["selected"] == 8', b'row["changed"] == row["selected"] == 7'),
        (b'assert row["roster"] == [list(pair) for pair in extended_dashboard_roster]', b'assert row["roster"]'),
        (b'shard==str(extended_jobs.index(job))', b'shard in extended_windows'),
        (b'"147-167","168-169"', b'"147-165","166-169"'),
        (b'job=="automatic-extended-dashboard-merge" and shard==""', b'job=="automatic-extended-dashboard-merge"'),
    ):
        need(raw.count(needle_before)==1)
        try:
            inline_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            full_inline+=1
        else:
            need(False)
    extended_dashboard_join(raw)
    full_jobs=0
    for needle_before,needle_after,count in (
        (b"automatic-extended-dashboard-8:\n",b"automatic-foreign-dashboard-8:\n",1),
        (b"    needs: [automatic-extended-dashboard-6]\n",b"    needs: [automatic-extended-dashboard-5]\n",1),
        (b"      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'\n      FLITZ_DASHBOARD_SELECTION: '8'\n",
         b"      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'\n      FLITZ_DASHBOARD_SELECTION: '7'\n",1),
        (b"      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'\n",b"      FLITZ_EXTENDED_DASHBOARD_PROFILE: 'baseline'\n",10),
        (b"      FLITZ_DASHBOARD_PAYLOAD_8: ${{ needs.automatic-extended-dashboard-8.outputs.shard_payload }}",
         b"      FLITZ_DASHBOARD_PAYLOAD_8: ${{ needs.automatic-extended-dashboard-7.outputs.shard_payload }}",1),
        (b"automatic-extended-dashboard-6, automatic-extended-dashboard-7, automatic-extended-dashboard-8]",
         b"automatic-extended-dashboard-6, automatic-extended-dashboard-7]",1),
        (b"github.event.before == 'd4564a8f5c00d312de0bfc2fadd919c204e63c78'",b"github.event.before == '"+b'0'*40+b"'",10),
        (b'"${GITHUB_JOB:-}" == automatic-extended-dashboard-8', b'"${GITHUB_JOB:-}" == foreign',1),
        (b"  FLITZ_EXTENDED_DASHBOARD_PROFILE: ''\n",b"  FLITZ_EXTENDED_DASHBOARD_PROFILE: 'extended-dashboard'\n",1),
    ):
        need(raw.count(needle_before)==count)
        try:
            extended_dashboard_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            full_jobs+=1
        else:
            need(False)
    need(full_inline==8 and full_jobs==9)
    print("CLANG_FS_EXTENDED_DASHBOARD_ROUTE_SYNTHETIC inline_refused=8 jobs_refused=9 shards=9 chains=2 merge=1 upload=NO")

    receipt_dashboard_inline=0
    for needle_before,needle_after in (
        (b'os.environ.get("GITHUB_JOB") in tuple("automatic-receipt-dashboard-"+str(i) for i in range(9))',
         b'os.environ.get("GITHUB_JOB") in tuple("foreign-"+str(i) for i in range(9))'),
        (b'row["before"] == "685824dc4baf45f4b8498ff7cb898df05b3e9370"', b'row["before"] == "'+b'0'*40+b'"'),
        (b'row.get("before_shape_sha256") == row.get("current_shape_sha256") == "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f"',
         b'row.get("before_shape_sha256") == row.get("current_shape_sha256")'),
        (b'8 == row["changed"] == row["selected"]', b'7 == row["changed"] == row["selected"]'),
        (b'assert row["roster"] == [list(pair) for pair in receipt_dashboard_roster]', b'assert row["roster"]'),
        (b'shard==str(receipt_dashboard_jobs.index(job))', b'shard in receipt_dashboard_windows'),
        (b'"147-167","168-171"', b'"147-165","166-171"'),
        (b'job=="automatic-receipt-dashboard-merge" and shard==""', b'job=="automatic-receipt-dashboard-merge"'),
    ):
        need(raw.count(needle_before)==1)
        try:
            inline_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            receipt_dashboard_inline+=1
        else:
            need(False)
    receipt_dashboard_join(raw)
    receipt_dashboard_jobs=0
    for needle_before,needle_after,count in (
        (b"automatic-receipt-dashboard-8:\n",b"automatic-foreign-dashboard-8:\n",1),
        (b"    needs: [automatic-receipt-dashboard-6]\n",b"    needs: [automatic-receipt-dashboard-5]\n",1),
        (b"      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'\n      FLITZ_DASHBOARD_SELECTION: '8'\n",
         b"      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'\n      FLITZ_DASHBOARD_SELECTION: '7'\n",1),
        (b"      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'\n",b"      FLITZ_RECEIPT_DASHBOARD_PROFILE: 'baseline'\n",10),
        (b"      FLITZ_DASHBOARD_PAYLOAD_8: ${{ needs.automatic-receipt-dashboard-8.outputs.shard_payload }}",
         b"      FLITZ_DASHBOARD_PAYLOAD_8: ${{ needs.automatic-receipt-dashboard-7.outputs.shard_payload }}",1),
        (b"automatic-receipt-dashboard-6, automatic-receipt-dashboard-7, automatic-receipt-dashboard-8]",
         b"automatic-receipt-dashboard-6, automatic-receipt-dashboard-7]",1),
        (b"github.event.before == '685824dc4baf45f4b8498ff7cb898df05b3e9370'",b"github.event.before == '"+b'0'*40+b"'",10),
        (b'"${GITHUB_JOB:-}" == automatic-receipt-dashboard-8', b'"${GITHUB_JOB:-}" == foreign',1),
        (b"  FLITZ_RECEIPT_DASHBOARD_PROFILE: ''\n",b"  FLITZ_RECEIPT_DASHBOARD_PROFILE: 'receipt-dashboard'\n",1),
    ):
        need(raw.count(needle_before)==count)
        try:
            receipt_dashboard_join(raw.replace(needle_before,needle_after,1))
        except AssertionError:
            receipt_dashboard_jobs+=1
        else:
            need(False)
    need(receipt_dashboard_inline==8 and receipt_dashboard_jobs==9)
    print("CLANG_FS_RECEIPT_DASHBOARD_ROUTE_SYNTHETIC inline_refused=8 jobs_refused=9 shards=9 chains=2 merge=1 upload=NO")



    v29_dashboard_join(raw)
    v29_inline=0
    for old,new in (
        (b'v29_row["before"] == "2a880b340bc11c4f746505eea4fba685ddd957f5"', b'v29_row["before"] == "'+b'0'*40+b'"'),
        (b'v29_row["before_shape_sha256"] == "2a63fc96057c47fa6d5e0fea57d0852fd9c1210809d988015cbb484e87bacbed"',b'v29_row["before_shape_sha256"] == "'+b'0'*64+b'"'),
        (b'v29_row["changed"] == v29_row["selected"] == 6',b'v29_row["changed"] == v29_row["selected"] == 5'),
        (b'v29_row["roster"] == [list(pair) for pair in v29_roster]',b'v29_row["roster"] != [list(pair) for pair in v29_roster]'),
        (b'shard==str(v29_jobs.index(job))',b'shard in v29_windows'),
    ):
        need(raw.count(old)==1)
        try:
            inline_join(raw.replace(old,new,1))
        except AssertionError:
            v29_inline+=1
        else:
            need(False)
    v29_jobs_refused=0
    start=raw.index(b"  automatic-v29-dashboard-0:\n")
    v29_jobs=raw[start:]
    for old,new in (
        (b"    needs: [automatic-v29-dashboard-0]\n",b"    needs: []\n"),
        (b"    needs: [automatic-v29-dashboard-1]\n",b"    needs: [automatic-v29-dashboard-0]\n"),
        (b"      FLITZ_DASHBOARD_SELECTION: '7'\n",b"      FLITZ_DASHBOARD_SELECTION: '6'\n"),
        (b"      FLITZ_V29_SCOPE: 'current-v29'\n",b"      FLITZ_V29_SCOPE: 'baseline'\n"),
        (b"      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-v29-dashboard-7.outputs.shard_payload }}",
         b"      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-v29-dashboard-6.outputs.shard_payload }}"),
        (b"automatic-v29-dashboard-6, automatic-v29-dashboard-7]",b"automatic-v29-dashboard-6]"),
        (b"      security-events: write\n",b"      security-events: read\n"),
        (b"github.event.before == '2a880b340bc11c4f746505eea4fba685ddd957f5'",b"github.event.before == '"+b'0'*40+b"'"),
    ):
        need(v29_jobs.count(old)>=1)
        try:
            v29_dashboard_join(raw[:start]+v29_jobs.replace(old,new,1))
        except AssertionError:
            v29_jobs_refused+=1
        else:
            need(False)
    v29_upload_refused=0
    start=raw.index(b"      - name: Admit exactly completed same-job V29 full configured first-party SARIF\n")
    end=raw.index(b"      - name: Produce exact scoped automatic first-party SARIF receipt\n")
    v29_upload=raw[start:end]
    for old,new in (
        (b"steps.v29_full_merge_admission.outcome == 'success' &&",b""),
        (b"steps.dashboard_analysis.outcome == 'success' &&",b""),
        (b"github.job == 'automatic-v29-dashboard-merge'",b"github.job == 'calibration'"),
        (b"FLITZ_V29_MERGE_RECEIPT: ${{ steps.dashboard_analysis.outputs.shard_payload }}",b"FLITZ_V29_MERGE_RECEIPT: forged"),
        (b"complete-configured-first-party.sarif",b"other.sarif"),
        (b"category: flitz-clang-fs-linux-cpu-configured-v29-first-party-v1",b"category: unqualified"),
        (b"536ab0cf61cdc964bbc218ac93b5274e7c297b2c",b"0"*40),
        (b"wait-for-processing: true",b"wait-for-processing: false"),
        (b"and held(report, 1024 * 1024) == observed",b"and True"),
    ):
        need(v29_upload.count(old)>=1)
        try:
            v29_dashboard_join(raw[:start]+v29_upload.replace(old,new,1)+raw[end:])
        except AssertionError:
            v29_upload_refused+=1
        else:
            need(False)
    need((v29_inline,v29_jobs_refused,v29_upload_refused)==(5,8,9))
    print("CLANG_FS_V29_FULL_CONFIGURED_ROUTE_SYNTHETIC positives=1 inline_refused=5 jobs_refused=8 upload_refused=9 shards=8 chains=2 merge=1 scanner=NO upload_execution=NO")

    current_full8_dashboard_join(raw)
    full8_refused=0
    start=raw.index(b"  automatic-current-full8-0:\n")
    end=raw.index(b"  automatic-v29-dashboard-0:\n")
    block=raw[start:end]
    for old,new in (
        (b"    needs: [automatic-current-full8-0]\n",b"    needs: []\n"),
        (b"    needs: [automatic-current-full8-1]\n",b"    needs: [automatic-current-full8-0]\n"),
        (b"      FLITZ_DASHBOARD_SELECTION: '7'\n",b"      FLITZ_DASHBOARD_SELECTION: '6'\n"),
        (b"      FLITZ_FULL8_SCOPE: 'current-full8-v1'\n",b"      FLITZ_FULL8_SCOPE: 'baseline'\n"),
        (b"      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-current-full8-7.outputs.shard_payload }}",
         b"      FLITZ_DASHBOARD_PAYLOAD_7: ${{ needs.automatic-current-full8-6.outputs.shard_payload }}"),
        (b"automatic-current-full8-6, automatic-current-full8-7]",b"automatic-current-full8-6]"),
        (b"      attestations: read\n",b"      attestations: read\n      security-events: write\n"),
        (b"github.event.before == '70f134741fb135081d0903b74afa00a08ef1a82a'",b"github.event.before == '"+b"0"*40+b"'"),
    ):
        need(block.count(old)>=1)
        try:
            current_full8_dashboard_join(raw[:start]+block.replace(old,new,1)+raw[end:])
        except AssertionError:
            full8_refused+=1
        else:
            need(False)
    full8_inline_refused=0
    for old,new in (
        (b'full8_row["before_shape_sha256"] == "ba4e9d1a15cf27ce1020d450dfc40dcfc460e0d7cf3959b1b59bb0b382b85582"',b'full8_row["before_shape_sha256"] == "'+b'0'*64+b'"'),
        (b'full8_row["changed"] == full8_row["selected"] == 4',b'full8_row["changed"] == full8_row["selected"] == 6'),
        (b'full8_row["roster"] == [list(pair) for pair in full8_roster]',b'full8_row["roster"] != [list(pair) for pair in full8_roster]'),
        (b'shard==str(full8_jobs.index(job))',b'shard in full8_windows'),
    ):
        need(raw.count(old)==1)
        try:
            inline_join(raw.replace(old,new,1))
        except AssertionError:
            full8_inline_refused+=1
        else:
            need(False)
    need((full8_refused,full8_inline_refused)==(8,4))
    print("CLANG_FS_CURRENT_FULL8_PRIVATE_ROUTE_SYNTHETIC positives=1 job_refused=8 inline_refused=4 shards=8 merge=1 scanner=NO upload=NO")

    # Later ordinary pushes use both actual native commits and the complete
    # native diff, not nonexistent GitHub Actions commit path arrays.
    later=("LICENSING.md","src/new.cpp")
    later_diff=b"".join(p.encode("ascii")+b"\0" for p in later)
    actual=mod.current_commit_join(current,previous,head,before,later_diff)
    need(actual["roster"]==list(later) and actual["triggers"]==["LICENSING.md"]
         and actual["before_tree"]==tree and actual["tree"]==newtree
         and actual["subject"]=="CURRENT_SINGLETON_MATERIAL_GATE_REQUIRED")
    need(mod.current_commit_join(current,previous,head,before,
         b"".join(p.encode()+b"\0" for p in reversed(later)))==actual)
    # Same-job receipt crosses JSON without type drift.
    receipt=json.loads(json.dumps({"result":actual}))
    need(receipt=={"result":actual})
    need(mod.current_push_marker(receipt)==
         "CLANG_PUBLIC_PUSH_GATE state=OBSERVED_CURRENT_SINGLETON changed=2 selection=pilot material=PENDING scanner=NO")
    before_new=observed
    refuse("commit-identity",lambda:mod.current_commit_join(current+b"x",previous,head,before,later_diff))
    refuse("commit-parent",lambda:mod.current_commit_join(merge,previous,mod.native_commit(merge),before,later_diff))
    refuse("changed-format",lambda:mod.current_commit_join(current,previous,head,before,later_diff[:-1]))
    refuse("changed-format",lambda:mod.current_commit_join(current,previous,head,before,later_diff+b"LICENSING.md\0"))
    refuse("changed-roster",lambda:mod.current_commit_join(current,previous,head,before,b"LICENSING.md\0../other\0"))
    refuse("changed-roster",lambda:mod.current_commit_join(current,previous,head,before,b"LICENSING.md\0\xff\0"))
    refuse("changed-exact",lambda:mod.current_commit_join(current,previous,head,before,b"src/new.cpp\0"))
    refuse("changed-exact",lambda:mod.current_push_marker({"result":{**actual,"triggers":[]}}))
    refuse("changed-exact",lambda:mod.current_push_marker({"result":{**actual,"changed":True}}))
    refuse("changed-exact",lambda:mod.current_push_marker({"result":{**actual,"subject":"CLEAN"}}))
    need(observed-before_new==10)
    print("CLANG_CURRENT_PUSH_SYNTHETIC positives=4 refusals=10 material=PENDING scanner=NO")

    # The helper's own eight fixed invented tests are an exact direct-class
    # fixture. No discovered additions or custom module loader are accepted.
    global H
    H = mod
    expected_methods = (
        "test_exact_runtime_roster_positive_and_identity_digest",
        "test_exact_source_roster_and_limit",
        "test_exact_suite_leaf_shape_and_identity",
        "test_invented_failure_skip_error_subtest_and_expected_failures",
        "test_invented_runtime_identity_refusals",
        "test_invented_source_refusal_matrix",
        "test_runtime_leaf_mutation_or_unexpected_verbosity_refuses",
        "test_trace_exact_positive_and_finite_refusals",
    )
    loader = unittest.TestLoader()
    need(type(loader) is unittest.TestLoader and not loader.errors
         and tuple(loader.getTestCaseNames(ClosedRosterTests)) == expected_methods)
    suite = loader.loadTestsFromTestCase(ClosedRosterTests)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    need(result.testsRun == len(expected_methods) and result.wasSuccessful()
         and not result.shouldStop and not result.skipped and not result.errors
         and not result.failures and not result.expectedFailures and not result.unexpectedSuccesses)
    print("FLITZ_CLOSED_UNITTEST_ROSTER_HELPER_PURE tests=" + str(len(expected_methods))
          + " invented_fixture=YES git=NO scanner=NO upload=NO")

if __name__=="__main__":
    main()
