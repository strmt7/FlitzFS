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

PIN=(57966,"ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274")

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
        assert full8_row["before_shape_sha256"] == "b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa"
        assert full8_row["current_shape_sha256"] == "b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa"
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



def dynamic_workflow_join(raw):
    """Fixed historical checkout and exact live job dispatch; no workflow execution."""
    first=b"  historical-calibration-anchor:\n"
    last=b"  calibration:\n"
    need(raw.count(first)==raw.count(last)==1 and raw.index(first)<raw.index(last))
    anchor=raw[raw.index(first):raw.index(last)]
    need(len(anchor)==6663 and hashlib.sha256(anchor).hexdigest()=="680529c963282bc89f62ed76fd96a2b35db2b48dfa5a0dcfe7e4084987725146")
    before=b"      - name: Verify the exact L0 source and synthetic guard\n"
    after=b"      - name: Verify synthetic selected dependency and analyzer report boundaries\n"
    need(raw.count(before)==raw.count(after)==1 and raw.index(before)<raw.index(after))
    dispatch=raw[raw.index(before):raw.index(after)]
    need(len(dispatch)==1599 and hashlib.sha256(dispatch).hexdigest()=="5f986ea120d4b86188682b6bef20c2cb789fcb8146351036bdb3626dfed37de4")
    dependency=b"    needs: historical-calibration-anchor\n"
    need(raw.count(dependency)==3)
    for job in (b"calibration",b"manual-configuration",b"manual-selected-upload"):
        need(raw.count(b"  "+job+b":\n"+dependency)==1)


def dynamic_workflow_controls(raw):
    dynamic_workflow_join(raw)
    refused=0
    cases=(
        (b"          ref: f7450aaaf5fa769ca31d97e91d6a5bddc11ecd60\n",
         b"          ref: 0000000000000000000000000000000000000000\n"),
        (b"      contents: read\n    runs-on: ubuntu-24.04\n    timeout-minutes: 20\n",
         b"      contents: read\n      security-events: write\n    runs-on: ubuntu-24.04\n    timeout-minutes: 20\n"),
        (b'          assert os.environ["GITHUB_SHA"] == live\n',
         b'          os.environ["GITHUB_SHA"] = anchor\n'),
        (b'          ordinary = ("calibration", "manual-configuration", "manual-selected-upload")\n',
         b'          ordinary = ("calibration", "manual-configuration", "automatic-shard0")\n'),
        (b"  calibration:\n    needs: historical-calibration-anchor\n",b"  calibration:\n"),
        (b"  manual-selected-upload:\n    needs: historical-calibration-anchor\n",b"  manual-selected-upload:\n"),
    )
    for old,new in cases:
        need(raw.count(old)==1)
        try:
            dynamic_workflow_join(raw.replace(old,new,1))
        except AssertionError:
            refused+=1
        else:
            need(False)
    need(refused==6)
    print("CLANG_FS_DYNAMIC_ANCHOR_WORKFLOW_SYNTHETIC positives=1 refused=6 workflow=NO scanner=NO")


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
    # Current V78 role pins are exact. Reconstruct the frozen historical
    # producer block only, preserving all old negative control assertions.
    need(len(selected)==19194 and hashlib.sha256(selected).hexdigest()=="6573d44d304f854f86166425c8d94fe04af6e53868fea72f924f13139517db43")
    current=selected
    role_rebind=(
        (b'              "tools/ci/clang_fs_l0_analyzer.py": (77587, "1bd5c4f068acbe3192bc5e4f3c5c2a4fa5959a8bd0d45466b91565a71a274c65", "5cb6daec9ae947eaea98289f953d1ecb3e17a511"),\n',
         b'              "tools/ci/clang_fs_l0_analyzer.py": (77587, "c632d046ed3d09a07cd8c23e3174ae2d40b640e06b48b5fcf380e370e4f66500", "cab4cb48eeb18dec49c4a8ad3802ee7667b59153"),\n'),
        (b'              "tools/ci/clang_fs_l0_configure.py": (37371, "8c35946ee91d8d46f6203ee6a8493d75ac4b893c3958df91db5839b48d9b7b7e", "f63d02f972881c1e37a9ef774f0c7316597288f2"),\n',
         b'              "tools/ci/clang_fs_l0_configure.py": (37371, "506fdddfe6374a48442bd9e5d6cf92e0aca3fe9f22937fa773b0338d54f5f7c8", "c537bf034a8f51153053ba1a581248dced5c8a42"),\n'),
        (b'              "tools/ci/clang_known_calibration.py": (42450, "87cf7266db0d59e3d91a83ee3ab91c542fb77ed9b3f8322e5851b80df26d4926", "6800b1932a7fedf08b149db5fad647828bc2439f"),\n',
         b'              "tools/ci/clang_known_calibration.py": (42450, "7c2832df24b0ff8616b2bd90f1ea9f10274c12272b2090517eaa1996606c1b98", "56ae59749891a8f3abe52bab8b6f60bfd6adb24d"),\n'),
        (b'              "tools/ci/clang_public_push_route_policy.json": (247757, "2191e563501d1ccf38d26d14cb16e9ce71589b569e8a3993e75bfced741f761a", "b7a81f6a525f8959c388b1d22e2cfd9a84688677"),\n',
         b'              "tools/ci/clang_public_push_route_policy.json": (246932, "8974d9e45ad7d2a552e1cc33747f55a95fda81e6a05e3af3f4a97904a1f3e8d2", "8da89906643343e1fe89663bbb9c684f7e096961"),\n'),
    )
    for current_row,prior_row in role_rebind:
        need(selected.count(current_row)==1 and prior_row not in selected)
        selected=selected.replace(current_row,prior_row,1)
    restored=selected
    for current_row,prior_row in reversed(role_rebind):
        need(restored.count(prior_row)==1 and current_row not in restored)
        restored=restored.replace(prior_row,current_row,1)
    need(restored==current)
    need(len(selected)==19194 and hashlib.sha256(selected).hexdigest()=="cc38d3f45b8596578c002b7d76edc332e1d55d94281a0eae3784c26920f70d6c")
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
    dependency=b"    needs: historical-calibration-anchor\n"
    need(all(section.count(dependency)==1 for section in (header,config,manual_body)))
    header,config,manual_body=(section.replace(dependency,b"",1) for section in (header,config,manual_body))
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




FULL8_R2_OLD_ROUTE_PIN = (20940,
 '55420020df689818a7356f886e549bca77137f472b4fad55e86bbf7e1bd83263',
 '301c5e54d6f59a42b3650a4c8f68f0be3b56cdda',
 'dc8756467b13072bfeabdbb2bb34efaff02339d724f360523c3a196a69568adf')
FULL8_R2_OLD_RAW_PIN = (23910,
 'e78daf6001ad7dbeb26d7524677583083def9e763d684e3fda606eb74f22b124',
 'eb0a5ccd1ba4d2dfeb3721e14a74eea29f45f1fa',
 '951bb76b18aebc798a5504dc5a155769365782a5c6f593568b6a30143d803247')
FULL8_R2_OLD_AST = '7defe4e751f821da85a1b0c1fa41c07f8303c4325b77786f6e08f706d565041c'
FULL8_R2_ACTIVE_PINS = ((13500,
  'd902d6530b198b5e7a6bcf99c032a3f5e46367044682feb57c4f6681c013a6e8',
  '29deab28383e55ec93340e35bb1f6f53b0fc62ff',
  'c716b51634babe82bdb4fc6455b556f582d787bcb26386c6a27336aa8b8cd9b8'),
 (13500,
  'e4e81b8f76b3f01b0bfa102384ee88da0a46eb1e248274ac1fde2d70e429f06c',
  'c079ab3c584738bc23447ee06f8f06898344f522',
  '3324925724c501ae19f2bde99dd7698ccd97926b84569b1d059ab42457b1c048'))
FULL8_R2_SYNTHETIC_RAW_PINS = ((13530,
  '4ab979e36737a6ab3f892836c45cd19f5ca7909a5ca7c9c52fbb0eda2d8d5dcc',
  '60dc61fe8ff9bc113604c2febf0fb9485599bbd3',
  '7875a78385a8fa9791a5605ef803e82ce9aa405950ac54ec6e457a8d00260c95'),
 (13530,
  '233ec835b7770801f0a85954ba896aed406042099d1e20108aaf248eb6736957',
  '4b45a54c8b8f6573d4fb1269737d40634c9e3d1e',
  '06f140668520dbd82c027624dd0a63409da7cd623d3213b4a818a9473ed201ba'))
FULL8_R2_SYNTHETIC_DORMANT_ROW = ('100644', 'blob', '2005bdbea1ec8ee7b8b48a1f22459e6c1701d6c5')
FULL8_R2_BLOCK_REFUSALS = ((4328,
  b"github.event.before == 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa'",
  b"github.event.before == 'bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb'",
  'R2_PARENT_BINDING',
  (13500,
   'bda1e60259fc46707e1d0b5cd3507b9b2602348df802dce165b2a673380d4eba',
   'ffd0ed0d5c0f60849d351f3f8a0daef888ab6aca',
   'd969f7910b880e63a63515b4d1c3b9c4870e8eaae64f0a849980d9eabeb96e4d')),
 (6679,
  b"FLITZ_FULL8_R2_EXPECTED_PARENT: 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa'",
  b"FLITZ_FULL8_R2_EXPECTED_PARENT: 'bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb'",
  'R2_PARENT_BINDING',
  (13500,
   '09ee3ab5ae7a397303393bfe4411dddb240b9e1a25cc71dfe4f704ef74103bce',
   '4574a02c5371b384a1566fb46e020083c05b2dc2',
   '9592e795e4e80dd5e5bce5284229ac634395f8d620322606d926ad5dcbc095f7')),
 (9919,
  b"${{ github.event_name == 'push'",
  b"${{ false && github.event_name == 'push'",
  'R2_GUARD_SHAPE',
  (13509,
   '1046430536dad3754a5e2e0b8db1670527546399b6274da126591d5deced6991',
   '5c3fff178e4071d5cda559f74217821fb9e6b4ae',
   '6abfa89dee8292485396f760dd8ee6843c5d6cce1101c8caf579109019b70965')),
 (185,
  b"github.event.before == 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa'",
  b"github.event.before == 'AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA'",
  'R2_PARENT_BINDING',
  (13500,
   '5bc860af44bbd8e0cbe086b25985c8408464f76d57a672a9e81d9db96b585eb5',
   'dc5bee489d508d64b3be83a8548fd5fd6db2497b',
   '012f87e91f039c9f57b279c2a6c23facf8aa366963e03c410e83ef6e124e5aa1')),
 (3714,
  b'      contents: read\n',
  b'      contents: write\n',
  'R2_BLOCK_PIN',
  (13501,
   '2bef031067df4f3cd4a41f9e92d4648f6aaa3fb1702cce81723de8c43fe4af89',
   'ddbeb862f87cc9d21a224f5528e877ea8198a22b',
   '862fab949f0715a6799f72af8abccc4c5755c279d1120bcf19d116e549fe1386')),
 (3817,
  b"FLITZ_FULL8_SCOPE: 'current-full8-r2'",
  b"FLITZ_FULL8_SCOPE: 'current-full8-v1'",
  'R2_BLOCK_PIN',
  (13500,
   '32b9b145770c5bc7f5af87d9c1de853cc7db38e24ead175c622dbd42d9c64c98',
   '363ef26291151d29d80bf99ff26d446422605486',
   'fd80135108ac99a956ff1f20060ea2880b2ad1e538acab94f58d5ad4e793c3e0')),
 (5351,
  b"FLITZ_DASHBOARD_SELECTION: '3'",
  b"FLITZ_DASHBOARD_SELECTION: '4'",
  'R2_BLOCK_PIN',
  (13500,
   '875a24aa3290950ae23ebc156734b01ed0af3a80de041e176af24ede5abf9f8a',
   '51c00205576a2e88a8f8cbcaa8d997b1aaafc68b',
   '81f64b6c169a9e7d6b257f4042142aa616f78a5b30086daf91e06b8d9afd5edf')),
 (3760,
  b'    needs: [automatic-current-full8-r2-0]\n',
  b'    needs: [automatic-current-full8-r2-1]\n',
  'R2_BLOCK_PIN',
  (13500,
   '66ded38cd80b39ae685551b7d25bbb1601562a91ec7c2816c5d7f081c4a04a9a',
   'cf8f126cfbe9ff8061d8e15375c47c4ccbce2b16',
   '9f3c246618f4698713a51d5ebbaa8670ab8fd8fa0b48d52069016f5ef58f59ef')),
 (13358,
  b'needs.automatic-current-full8-r2-7.outputs.shard_payload',
  b'needs.automatic-current-full8-r2-6.outputs.shard_payload',
  'R2_BLOCK_PIN',
  (13500,
   '36475b2200a614e5ee71648960a3a11534ba5efebca72d18d742b75b97df6622',
   'fe5eb7c1803639f40e2cb82da1593f81a46c8f99',
   '48d19a1a8c724292e96dee1591f56fa00a258ae3823a40ee945c32a0b22f3a01')),
 (12192,
  b'      attestations: read\n',
  b'      attestations: read\n      security-events: write\n',
  'R2_BLOCK_PIN',
  (13529,
   'aba25ceafa25d4db859d563accbd291809b9b2e7ef663f32616b1287e3f642da',
   'ea21142aa2ec9611ae758a7c1abf9783cbf6dee3',
   'a373092da3ebcfe831c0397f354f821e7f6f9cf448eae06dadd1a23173dda564')),
 (1285,
  b'    runs-on: ubuntu-24.04\n',
  b'    runs-on: ubuntu-latest\n',
  'R2_BLOCK_PIN',
  (13501,
   'e2d1e536b55b3c5fa668c7c061a1f36758eeb3eaa1cc994c4a2e6404efc33f5b',
   'e81428529b5c30b999984ceb0167a0a948581dd3',
   '9a5b9fcf82b0d5a2cb806a1556ae54dc80b94e178bbbbe89c7589b7794ad494e')),
 (12001,
  b"github.run_attempt == '1'",
  b"github.run_attempt == '2'",
  'R2_BLOCK_PIN',
  (13500,
   '187287f3a9e83a56507e534f5d14540039abfb343965d003b09995c0f288d6ea',
   'd60703bba2d2beed032b7022856b98df60198aaf',
   '36cddf8b48fc55cdc1789216cb823cbd5debfa53c4ac2164b801ac1c5de69479')),
 (185,
  b"github.event.before == 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa'",
  b"github.event.before == '70f134741fb135081d0903b74afa00a08ef1a82a'",
  'R2_PARENT_BINDING',
  (13500,
   '5f3d70b8d5ab8cf79e53b03422d2e71ee29187497b35a22ceb975a14088d60d3',
   '93e68b229e1143bdf5976a3383beaa6655efcea0',
   '548907b19a8bec193d9bc8bda1c89326c4a5279df8073f01165bb919a1e03fd2')))
FULL8_R2_EVENT_REFUSALS = (('environment', 'GITHUB_EVENT_NAME', 'workflow_dispatch', 'R2_EVENT'),
 ('environment', 'GITHUB_JOB', 'automatic-current-full8-r2-1', 'R2_EVENT'),
 ('environment', 'GITHUB_JOB', 'automatic-current-full8-0', 'R2_EVENT'),
 ('environment', 'GITHUB_ACTOR', 'foreign', 'R2_EVENT'),
 ('environment', 'GITHUB_TRIGGERING_ACTOR', 'foreign', 'R2_EVENT'),
 ('environment', 'GITHUB_REPOSITORY', 'other/repo', 'R2_EVENT'),
 ('environment', 'GITHUB_REF', 'refs/heads/other', 'R2_EVENT'),
 ('environment', 'GITHUB_WORKFLOW_REF', 'foreign', 'R2_EVENT'),
 ('environment', 'GITHUB_WORKFLOW_SHA', '9999999999999999999999999999999999999999', 'R2_EVENT'),
 ('environment', 'GITHUB_SHA', '9999999999999999999999999999999999999999', 'R2_EVENT'),
 ('environment', 'GITHUB_RUN_ATTEMPT', '2', 'R2_EVENT'),
 ('environment', 'FLITZ_FULL8_SCOPE', 'current-full8-v1', 'R2_EVENT'),
 ('environment',
  'FLITZ_FULL8_R2_EXPECTED_PARENT',
  '0000000000000000000000000000000000000000',
  'R2_PARENT_BINDING'),
 ('environment',
  'FLITZ_FULL8_R2_EXPECTED_PARENT',
  'BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB',
  'R2_PARENT_BINDING'),
 ('environment',
  'FLITZ_FULL8_R2_EXPECTED_PARENT',
  'bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb',
  'R2_PARENT_BINDING'),
 ('environment',
  'FLITZ_FULL8_R2_EXPECTED_PARENT',
  '70f134741fb135081d0903b74afa00a08ef1a82a',
  'R2_PARENT_BINDING'),
 ('environment', 'FLITZ_DASHBOARD_SELECTION', '1', 'R2_EVENT'),
 ('result', 'before', 'bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb', 'R2_PARENT_BINDING'),
 ('result', 'head', 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa', 'R2_EVENT'),
 ('result', 'subject', 'CURRENT_SINGLETON_MATERIAL_GATE_REQUIRED', 'R2_EVENT'),
 ('result', 'decision', 'NOT_SELECTED', 'R2_EVENT'),
 ('result', 'shape_changed', True, 'R2_EVENT'),
 ('result',
  'before_shape_sha256',
  '0000000000000000000000000000000000000000000000000000000000000000',
  'R2_EVENT'),
 ('result',
  'current_shape_sha256',
  '0000000000000000000000000000000000000000000000000000000000000000',
  'R2_EVENT'),
 ('result', 'changed', True, 'R2_EVENT'),
 ('result', 'selected', 2, 'R2_EVENT'),
 ('result', 'docs', 1, 'R2_EVENT'),
 ('result',
  'roster',
  [['.github/workflows/clang-fs-l0-configuration.yml', 'OTHER_SELECTED']],
  'R2_EVENT'),
 ('result',
  'roster',
  [['.github/workflows/clang-fs-l0-configuration.yml', 'GATE_INPUT'], ['src/foo.cpp', 'MATERIAL']],
  'R2_EVENT'),
 ('row',
  'currentRow',
  ['100644', 'blob', '0000000000000000000000000000000000000000'],
  'R2_WORKFLOW_NATIVE'),
 ('row',
  'currentRow',
  ['100755', 'blob', '60dc61fe8ff9bc113604c2febf0fb9485599bbd3'],
  'R2_WORKFLOW_NATIVE'),
 ('row',
  'beforeRow',
  ['100644', 'blob', '0000000000000000000000000000000000000000'],
  'R2_WORKFLOW_NATIVE'),
 ('row', 'beforeRow', None, 'R2_WORKFLOW_NATIVE'),
 ('result',
  'before_shape_sha256',
  'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa',
  'R2_EVENT'),
 ('result',
  'current_shape_sha256',
  'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa',
  'R2_EVENT'))
FULL8_R2_WRAPPER = b'          mod.full8_r2_dispatch(mod, material, route, bodies, enrollment, route_policy, write_route)\n'


def full8_r2_legacy_fixture(raw, gate_raw, mod):
    """Check actual R2 source first; reconstruct historical raw for old pure tests only."""
    nodes = [node for node in ast.parse(gate_raw).body if isinstance(node, ast.FunctionDef)
             and node.name == "historical_push_dispatch"]
    need(len(nodes) == 1 and len(nodes[0].body) == 1 and isinstance(nodes[0].body[0], ast.If))
    node = nodes[0].body[0]
    dumped = (ast.dump(node, include_attributes=False, show_empty=True)
              if sys.version_info >= (3, 13) else ast.dump(node, include_attributes=False))
    need(hashlib.sha256(dumped.encode()).hexdigest() == FULL8_R2_OLD_AST)
    lines = gate_raw.splitlines(keepends=True)[node.lineno - 1:node.end_lineno]
    need(all(line.startswith(b"    ") for line in lines))
    old_python = b"".join(line[4:] for line in lines)
    need(mod.full8_r2_pin(old_python) == FULL8_R2_OLD_ROUTE_PIN)
    old_yaml = b"".join(b"          " + line for line in old_python.splitlines(keepends=True))
    need(mod.full8_r2_pin(old_yaml) == FULL8_R2_OLD_RAW_PIN)
    need(raw.count(mod.FULL8_R2_MARKER) == raw.count(FULL8_R2_WRAPPER) == 1 and old_yaml not in raw)
    first = raw.index(mod.FULL8_R2_MARKER)
    block = raw[first:]
    parents = mod.re.findall(rb"github\.event\.before == '([^'\n]*)'", block)
    need(len(parents) == 9 and all(p == parents[0] for p in parents))
    parent = parents[0].decode("ascii")
    dormant = mod.full8_r2_block_history(block, parent)
    need(mod.full8_r2_pin(dormant) == mod.FULL8_R2_DORMANT_PIN)
    active = []
    for i, p in enumerate(("a" * 40, "b" * 40)):
        changed = dormant.replace(b"${{ false && github.event_name == 'push'", b"${{ github.event_name == 'push'")
        for stem in (b"github.event.before == '", b"FLITZ_FULL8_R2_EXPECTED_PARENT: '"):
            old = stem + b"0" * 40 + b"'"
            need(changed.count(old) == 9)
            changed = changed.replace(old, stem + p.encode("ascii") + b"'")
        need(mod.full8_r2_pin(changed) == FULL8_R2_ACTIVE_PINS[i]
             and mod.full8_r2_block_history(changed, p) == dormant)
        active.append(changed)
    bad = 0
    for offset, old, new, reason, want in FULL8_R2_BLOCK_REFUSALS:
        prior = active[0]
        need(prior[offset:offset + len(old)] == old)
        changed = prior[:offset] + new + prior[offset + len(old):]
        need(mod.full8_r2_pin(changed) == want)
        try:
            mod.full8_r2_block_history(changed, "a" * 40)
        except mod.PushHold as error:
            need(error.reason == reason); bad += 1
        else:
            need(False)
    need(bad == 13)
    print("CLANG_FS_FULL8_R2_BLOCK_SYNTHETIC positives=3 refused=13 event_admission=NO")
    full8_r2_event_fixture(mod, dormant, active)
    # Old fixture assertions, including the original V29 EOF span, see only
    # the exact extracted historical route and original job roster.
    legacy = raw[:first].replace(FULL8_R2_WRAPPER, old_yaml, 1)
    need(legacy.count(old_yaml) == 1 and mod.FULL8_R2_MARKER not in legacy)
    return legacy


def full8_r2_event_fixture(mod, dormant, active):
    prefix = b"invented-only workflow prefix\n"
    before_row = ("100644", "blob", mod.full8_r2_pin(prefix + dormant)[2])
    need(before_row == FULL8_R2_SYNTHETIC_DORMANT_ROW)
    jobs = (*mod.FULL8_R2_JOBS, mod.FULL8_R2_MERGE)
    positives = 0; first_case = None; merge_case = None
    for i, (parent, head) in enumerate((("a" * 40, "c" * 40), ("b" * 40, "d" * 40))):
        raw = prefix + active[i]
        need(mod.full8_r2_pin(raw) == FULL8_R2_SYNTHETIC_RAW_PINS[i])
        current_row = ("100644", "blob", mod.full8_r2_pin(raw)[2])
        for j, job in enumerate(jobs):
            selection = "off" if j == 8 else str(j)
            env = {"GITHUB_EVENT_NAME": "push", "GITHUB_JOB": job, "GITHUB_ACTOR": "strmt7",
                   "GITHUB_TRIGGERING_ACTOR": "strmt7", "GITHUB_REPOSITORY": mod.REPO,
                   "GITHUB_REF": mod.BRANCH, "GITHUB_WORKFLOW_REF": mod.REPO + "/" + mod.FULL8_R2_ROLE + "@" + mod.BRANCH,
                   "GITHUB_WORKFLOW_SHA": head, "GITHUB_SHA": head, "GITHUB_RUN_ATTEMPT": "1",
                   "FLITZ_FULL8_SCOPE": "current-full8-r2", "FLITZ_FULL8_R2_EXPECTED_PARENT": parent,
                   "FLITZ_DASHBOARD_SELECTION": selection}
            result = {"head": head, "before": parent, "subject": "CURRENT_NATIVE_ROUTE_ONLY", "decision": "PILOT",
                      "shape_changed": False, "before_shape_sha256": mod.FULL8_R2_SHAPE,
                      "current_shape_sha256": mod.FULL8_R2_SHAPE, "changed": 1, "selected": 1, "docs": 0,
                      "roster": [[mod.FULL8_R2_ROLE, "GATE_INPUT"]]}
            need(mod.full8_r2_admission(env, result, raw, current_row, before_row) == selection)
            if i == 0 and j == 0: first_case = (env, result, raw, current_row, before_row)
            if i == 0 and j == 8: merge_case = (env, result, raw, current_row, before_row)
            positives += 1
    need(first_case is not None and merge_case is not None)
    bad = 0
    def refuse(case, reason):
        nonlocal bad
        try:
            mod.full8_r2_admission(*case)
        except mod.PushHold as error:
            need(error.reason == reason); bad += 1
        else:
            need(False)
    for where, key, value, reason in FULL8_R2_EVENT_REFUSALS:
        altered = list(copy.deepcopy(first_case))
        if where == "environment": altered[0][key] = value
        elif where == "result": altered[1][key] = value
        elif where == "row": altered[3 if key == "currentRow" else 4] = None if value is None else tuple(value)
        else: need(False)
        refuse(altered, reason)
    altered = list(copy.deepcopy(merge_case)); altered[0]["FLITZ_DASHBOARD_SELECTION"] = "0"
    refuse(altered, "R2_EVENT")
    altered = list(copy.deepcopy(first_case)); altered[2] = b"invented-only workflow changed\n" + active[0]
    refuse(altered, "R2_WORKFLOW_NATIVE")
    need(positives == 18 and bad == 37)
    print("CLANG_FS_FULL8_R2_EVENT_SYNTHETIC positives=18 refused=37 git=NO scanner=NO upload=NO")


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


def v59_sparse_material_join(raw, inputs):
    """Live checkout closure: exact positive non-cone roster, full material, native body pins."""
    expected = {'clean_product/p2_clean_native_ui_controller.hpp': (10301, '30807a686d9a0602d6c60a0a3d06d40eacc60e69f47ac2d25c80145820956ccc', 'a11598d0fcd14081d95bde612f39a88b98aceca0'), 'clean_product/p2_clean_native_ui_controller_tests.cpp': (10600, '9fea0f40f9e3c8e77ffdc4a5bf339e5ee1805e7e6f940a7483c11e2ea1afa1ab', 'c49765daf351df737067d16078aacb9e6b345ab9')}
    need(type(inputs) is dict and set(inputs) == {"enrollment", "roles", "pins"})
    enrollment = inputs["enrollment"]
    need(type(enrollment) is bytes and (len(enrollment), hashlib.sha256(enrollment).hexdigest()) ==
         (122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df"))
    admitted = json.loads(enrollment)
    need(admitted["schema"] == "flitz-fs-clang-l0-material-enrollment-v59"
         and type(admitted["material"]) is list and len(admitted["material"]) == 704)
    material = set()
    for row in admitted["material"]:
        need(type(row) is list and len(row) == 4 and type(row[0]) is str and row[0] not in material)
        role = row[0]
        need(role and not role.startswith("/") and all(part not in ("", ".", "..") for part in role.split("/")))
        material.add(role)
    need(set(expected) <= material and type(inputs["roles"]) is dict and set(inputs["roles"]) == set(expected)
         and inputs["pins"] == expected)
    for role, pin in expected.items():
        body = inputs["roles"][role]
        need(type(body) is bytes and (len(body), hashlib.sha256(body).hexdigest(),
             hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                          usedforsecurity=False).hexdigest()) == pin)
    start = b"      - name: Checkout reviewed public calibration and configuration source\n"
    end = b"      - name: Require fresh immutable route-policy fixture path\n"
    marker = b"          sparse-checkout-cone-mode: false\n          sparse-checkout: |\n"
    need(type(raw) is bytes and raw.count(start) == raw.count(end) == 1 and raw.index(start) < raw.index(end))
    section = raw[raw.index(start):raw.index(end)]
    need(section.count(marker) == 1)
    scalar = section.split(marker, 1)[1]
    need(scalar.endswith(b"\n") and all(line.startswith(b"            /") for line in scalar.splitlines()))
    paths = [line[12:].decode("ascii", "strict") for line in scalar.splitlines()]
    need(len(paths) == len(set(paths)) == 174 and all(
        path.startswith("/") and all(c.isascii() and (c.isalnum() or c in "._/-") for c in path)
        and all(part not in ("", ".", "..") for part in path.strip("/").split("/")) for path in paths))
    directories = {path for path in paths if path.endswith("/")}
    need(directories == {"/LICENSES/", "/cmake/", "/include/", "/src/", "/tests/", "/third_party/blake3/"})
    need(all("/" + role in paths or any(("/" + role).startswith(prefix) for prefix in directories)
             for role in material))
    need(all("/" + role in paths for role in expected))
    wire = ("\n".join(paths) + "\n").encode("ascii")
    need(hashlib.sha256(wire).hexdigest() == "95a598e3bf1c24661ebc36089bade538582202610adbfc3e9691f3a4e973e2c4")
    return (len(paths), len(material), len(expected))


def v59_sparse_material_controls(raw, inputs):
    need(v59_sparse_material_join(raw, inputs) == (174, 704, 2))
    roles = tuple(inputs["roles"])
    patterns = [b"            /" + role.encode("ascii") + b"\n" for role in roles]
    patterns.append(b"            /include/\n")
    cases = [(raw.replace(line, b"", 1), inputs) for line in patterns]
    cases.extend(((raw.replace(patterns[0], patterns[0] + b"            /clean_product/foreign.hpp\n", 1), inputs),
                  (raw.replace(patterns[1], patterns[1] + patterns[1], 1), inputs)))
    role = roles[0]
    wrong_pins = dict(inputs["pins"])
    wrong_pins[role] = (*wrong_pins[role][:2], "0" * 40)
    cases.append((raw, {**inputs, "pins": wrong_pins}))
    wrong_bodies = dict(inputs["roles"])
    body = wrong_bodies[role]
    wrong_bodies[role] = bytes([body[0] ^ 1]) + body[1:]
    cases.append((raw, {**inputs, "roles": wrong_bodies}))
    cases.append((raw, {**inputs, "enrollment": inputs["enrollment"] + b"x"}))
    refused = 0
    for candidate, source in cases:
        try:
            v59_sparse_material_join(candidate, source)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 8)
    print("CLANG_FS_V59_SPARSE_MATERIAL_SYNTHETIC positives=1 refused=8 patterns=174 material=704 gui_native=2 scanner=NO")


def v60_sparse_material_join(raw, inputs):
    """Live checkout closure: exact positive non-cone roster, full material, native body pins."""
    expected = {'clean_product/p2_clean_native_ui_controller.hpp': (10301, '30807a686d9a0602d6c60a0a3d06d40eacc60e69f47ac2d25c80145820956ccc', 'a11598d0fcd14081d95bde612f39a88b98aceca0'), 'clean_product/p2_clean_native_ui_controller_tests.cpp': (10600, '9fea0f40f9e3c8e77ffdc4a5bf339e5ee1805e7e6f940a7483c11e2ea1afa1ab', 'c49765daf351df737067d16078aacb9e6b345ab9'), 'tests/coverage_clean_portable/CMakeLists.txt': (5334, '5beeb2f5697fd91f4746d1e6b029ecf322369a05d69dac27ebde5dd086d6e2aa', '2d7c75be6c8558bbe2bc667485e26d2f561f01d2')}
    need(type(inputs) is dict and set(inputs) == {"enrollment", "roles", "pins"})
    enrollment = inputs["enrollment"]
    need(type(enrollment) is bytes and (len(enrollment), hashlib.sha256(enrollment).hexdigest()) ==
         (122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636"))
    admitted = json.loads(enrollment)
    need(admitted["schema"] == "flitz-fs-clang-l0-material-enrollment-v60"
         and type(admitted["material"]) is list and len(admitted["material"]) == 705)
    material = set()
    for row in admitted["material"]:
        need(type(row) is list and len(row) == 4 and type(row[0]) is str and row[0] not in material)
        role = row[0]
        need(role and not role.startswith("/") and all(part not in ("", ".", "..") for part in role.split("/")))
        material.add(role)
    need(set(expected) <= material and type(inputs["roles"]) is dict and set(inputs["roles"]) == set(expected)
         and inputs["pins"] == expected)
    for role, pin in expected.items():
        body = inputs["roles"][role]
        need(type(body) is bytes and (len(body), hashlib.sha256(body).hexdigest(),
             hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                          usedforsecurity=False).hexdigest()) == pin)
    start = b"      - name: Checkout reviewed public calibration and configuration source\n"
    end = b"      - name: Require fresh immutable route-policy fixture path\n"
    marker = b"          sparse-checkout-cone-mode: false\n          sparse-checkout: |\n"
    need(type(raw) is bytes and raw.count(start) == raw.count(end) == 1 and raw.index(start) < raw.index(end))
    section = raw[raw.index(start):raw.index(end)]
    need(section.count(marker) == 1)
    scalar = section.split(marker, 1)[1]
    need(scalar.endswith(b"\n") and all(line.startswith(b"            /") for line in scalar.splitlines()))
    paths = [line[12:].decode("ascii", "strict") for line in scalar.splitlines()]
    need(len(paths) == len(set(paths)) == 178 and all(
        path.startswith("/") and all(c.isascii() and (c.isalnum() or c in "._/-") for c in path)
        and all(part not in ("", ".", "..") for part in path.strip("/").split("/")) for path in paths))
    directories = {path for path in paths if path.endswith("/")}
    need(directories == {"/LICENSES/", "/cmake/", "/include/", "/src/", "/tests/", "/third_party/blake3/"})
    need(all("/" + role in paths or any(("/" + role).startswith(prefix) for prefix in directories)
             for role in material))
    need(all("/" + role in paths for role in expected))
    wire = ("\n".join(paths) + "\n").encode("ascii")
    need(hashlib.sha256(wire).hexdigest() == "91daeb9526a2c466c95856eb2842a371498e65efa5d4392c568972d37512dba7")
    return (len(paths), len(material), len(expected))


def v60_sparse_material_controls(raw, inputs):
    need(v60_sparse_material_join(raw, inputs) == (178, 705, 3))
    roles = tuple(inputs["roles"])
    patterns = [b"            /" + role.encode("ascii") + b"\n" for role in roles]
    patterns.append(b"            /include/\n")
    cases = [(raw.replace(line, b"", 1), inputs) for line in patterns]
    cases.extend(((raw.replace(patterns[0], patterns[0] + b"            /clean_product/foreign.hpp\n", 1), inputs),
                  (raw.replace(patterns[1], patterns[1] + patterns[1], 1), inputs)))
    role = roles[0]
    wrong_pins = dict(inputs["pins"])
    wrong_pins[role] = (*wrong_pins[role][:2], "0" * 40)
    cases.append((raw, {**inputs, "pins": wrong_pins}))
    wrong_bodies = dict(inputs["roles"])
    body = wrong_bodies[role]
    wrong_bodies[role] = bytes([body[0] ^ 1]) + body[1:]
    cases.append((raw, {**inputs, "roles": wrong_bodies}))
    cases.append((raw, {**inputs, "enrollment": inputs["enrollment"] + b"x"}))
    refused = 0
    for candidate, source in cases:
        try:
            v60_sparse_material_join(candidate, source)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 9)
    print("CLANG_FS_V60_SPARSE_MATERIAL_SYNTHETIC positives=1 refused=9 patterns=178 material=705 current_native=3 scanner=NO")


def v61_sparse_material_join(raw, inputs):
    """Live checkout closure: exact positive non-cone roster, full material, native body pins."""
    expected = {'clean_product/p2_clean_native_ui_controller.hpp': (10301, '30807a686d9a0602d6c60a0a3d06d40eacc60e69f47ac2d25c80145820956ccc', 'a11598d0fcd14081d95bde612f39a88b98aceca0'), 'clean_product/p2_clean_native_ui_controller_tests.cpp': (10600, '9fea0f40f9e3c8e77ffdc4a5bf339e5ee1805e7e6f940a7483c11e2ea1afa1ab', 'c49765daf351df737067d16078aacb9e6b345ab9'), 'tests/coverage_clean_portable/CMakeLists.txt': (5564, 'e86ca0cafec6c702e84c99ce51881ed13db440f6b54d2ad2ea4545bf12f35290', 'a14fc1a355500737c269f95086a0e176f30f9421'), 'src/clean_cfapi_detach_evidence.hpp': (17527, '6f24265b36da21890f08fb49a5c627e7e0c7c9478a410bb91cb6268dfeeda6b2', 'f8c4d02f8d1f190b87e449c9706d8ffc4ce55ff4'), 'tests/test_clean_cfapi_detach_evidence.cpp': (17297, '51f7c536b17938a2e3b9f21310f4ce24fb293d652754b470bf7720288f1fc163', '2f624ddf72118177188b0e44fcbb72c1e757cb1a')}
    need(type(inputs) is dict and set(inputs) == {"enrollment", "roles", "pins"})
    enrollment = inputs["enrollment"]
    need(type(enrollment) is bytes and (len(enrollment), hashlib.sha256(enrollment).hexdigest()) ==
         (123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716"))
    admitted = json.loads(enrollment)
    need(admitted["schema"] == "flitz-fs-clang-l0-material-enrollment-v61"
         and type(admitted["material"]) is list and len(admitted["material"]) == 707)
    material = set()
    for row in admitted["material"]:
        need(type(row) is list and len(row) == 4 and type(row[0]) is str and row[0] not in material)
        role = row[0]
        need(role and not role.startswith("/") and all(part not in ("", ".", "..") for part in role.split("/")))
        material.add(role)
    need(set(expected) <= material and type(inputs["roles"]) is dict and set(inputs["roles"]) == set(expected)
         and inputs["pins"] == expected)
    for role, pin in expected.items():
        body = inputs["roles"][role]
        need(type(body) is bytes and (len(body), hashlib.sha256(body).hexdigest(),
             hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                          usedforsecurity=False).hexdigest()) == pin)
    start = b"      - name: Checkout reviewed public calibration and configuration source\n"
    end = b"      - name: Require fresh immutable route-policy fixture path\n"
    marker = b"          sparse-checkout-cone-mode: false\n          sparse-checkout: |\n"
    need(type(raw) is bytes and raw.count(start) == raw.count(end) == 1 and raw.index(start) < raw.index(end))
    section = raw[raw.index(start):raw.index(end)]
    need(section.count(marker) == 1)
    scalar = section.split(marker, 1)[1]
    need(scalar.endswith(b"\n") and all(line.startswith(b"            /") for line in scalar.splitlines()))
    paths = [line[12:].decode("ascii", "strict") for line in scalar.splitlines()]
    need(len(paths) == len(set(paths)) == 180 and all(
        path.startswith("/") and all(c.isascii() and (c.isalnum() or c in "._/-") for c in path)
        and all(part not in ("", ".", "..") for part in path.strip("/").split("/")) for path in paths))
    directories = {path for path in paths if path.endswith("/")}
    need(directories == {"/LICENSES/", "/cmake/", "/include/", "/src/", "/tests/", "/third_party/blake3/"})
    need(all("/" + role in paths or any(("/" + role).startswith(prefix) for prefix in directories)
             for role in material))
    need(all("/" + role in paths for role in expected))
    wire = ("\n".join(paths) + "\n").encode("ascii")
    need(hashlib.sha256(wire).hexdigest() == "befe44d1112cf46a38f7846b992953c45d6a8d8113bba60fd6852ae5042c925a")
    return (len(paths), len(material), len(expected))


def v61_sparse_material_controls(raw, inputs):
    need(v61_sparse_material_join(raw, inputs) == (180, 707, 5))
    roles = tuple(inputs["roles"])
    patterns = [b"            /" + role.encode("ascii") + b"\n" for role in roles]
    patterns.append(b"            /include/\n")
    cases = [(raw.replace(line, b"", 1), inputs) for line in patterns]
    cases.extend(((raw.replace(patterns[0], patterns[0] + b"            /clean_product/foreign.hpp\n", 1), inputs),
                  (raw.replace(patterns[1], patterns[1] + patterns[1], 1), inputs)))
    role = roles[0]
    wrong_pins = dict(inputs["pins"])
    wrong_pins[role] = (*wrong_pins[role][:2], "0" * 40)
    cases.append((raw, {**inputs, "pins": wrong_pins}))
    wrong_bodies = dict(inputs["roles"])
    body = wrong_bodies[role]
    wrong_bodies[role] = bytes([body[0] ^ 1]) + body[1:]
    cases.append((raw, {**inputs, "roles": wrong_bodies}))
    cases.append((raw, {**inputs, "enrollment": inputs["enrollment"] + b"x"}))
    refused = 0
    for candidate, source in cases:
        try:
            v61_sparse_material_join(candidate, source)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 11)
    print("CLANG_FS_V61_SPARSE_MATERIAL_SYNTHETIC positives=1 refused=11 patterns=180 material=707 current_native=5 scanner=NO")


def v65_pin_usn_source_inverse(raw, inputs, projections):
    """Admit current known pin/positive USN geometry and reconstruct frozen v64 source."""
    changes = {'src/clean_cfapi_directory_path_plan.hpp': (((8614, 'b90eb0f2f80ebb27b18f664831857daba16a6f8014f7420250a4d0973a1ac36e', '9f9dce74a8e700f41d625a3affdbda65afc7f5bf'), (9212, '859e2b1677f927f871ddd07df4850ea6705c3a2457a2024773b745c00832f939', 'fc69ea179e3169dda5716568f80f9faf71a56ee8'), ((569, b'inline constexpr std::uint32_t attr_directory=0x00000010u;', b'// Exact observed non-pinned state for the original disposable clean\n// placeholder fixture. An unpin request is not proof of dehydration;\n// hydration/range/content/USN/retirement authority remains separate.\ninline constexpr std::uint32_t pin_unspecified=0u;\ninline constexpr std::uint32_t pin_pinned=1u;\ninline constexpr std::uint32_t pin_unpinned=2u;\ninline constexpr std::uint32_t pin_excluded=3u;\ninline constexpr std::uint32_t pin_inherit=4u;\n[[nodiscard]] constexpr bool known_nonpinned_fixture_state(std::uint32_t state) noexcept {\n    return state==pin_unspecified||state==pin_unpinned;\n}\ninline constexpr std::uint32_t attr_directory=0x00000010u;'),)), ((9212, '859e2b1677f927f871ddd07df4850ea6705c3a2457a2024773b745c00832f939', 'fc69ea179e3169dda5716568f80f9faf71a56ee8'), (9969, '2d8174cdf511478a7cc2c31b117cc7d430a989e77c9d3e322dbcf059c563c6a3', '005c0ee4630d76f196c63e5a79560f1876da81d8'), ((1167, b'inline constexpr std::uint32_t attr_directory=0x00000010u;\n', b'// Positive per-file USN relation only. A floor permits normal journal\n// advancement across handle close/registration transitions; it is not an\n// equality substitute within one held read or a change-journal epoch proof.\nenum class FixtureUsnRelation : std::uint8_t { exact, at_least };\ninline constexpr std::uint64_t fixture_usn_max=0x7fffffffffffffffULL;\n[[nodiscard]] constexpr bool fixture_usn_matches(std::uint64_t prior,std::uint64_t observed,\n    FixtureUsnRelation relation) noexcept {\n    if(prior==0||observed==0||prior>fixture_usn_max||observed>fixture_usn_max)return false;\n    switch(relation) {\n    case FixtureUsnRelation::exact:return prior==observed;\n    case FixtureUsnRelation::at_least:return prior<=observed;\n    }\n    return false;\n}\ninline constexpr std::uint32_t attr_directory=0x00000010u;\n'),))), 'tests/test_clean_cfapi_detach_evidence.cpp': (((32380, '13c80c538d3feb10744cfc846825b07cfaaabec31f93c79c5d8c28c686648c5b', '526d6a4c01b7279c0ebbfa003ee202975d485fbc'), (33267, '2093e1d6c4a1d20c0a16f4744f1dde1df67093a42c6f8cde25df23728c953628', '33ccd6ed34760e5b82a7394950b76eb1cd46833d'), ((31864, b'\n} // namespace\nint main(){', b'\n// Exact non-pinned fixture intent is not actual on-disk hydration,\n// dirty-state or native API evidence. Unknown/other states are refused.\nvoid pin_state_geometry() {\n    namespace dp=flitz::clean_cfapi::directory_path;\n    unsigned admitted=0,refused=0;\n    for(auto state:std::array<std::uint32_t,2>{dp::pin_unspecified,dp::pin_unpinned}){\n        require(dp::known_nonpinned_fixture_state(state),"PIN_STATE_KNOWN_NONPINNED");++admitted;\n    }\n    for(auto state:std::array<std::uint32_t,6>{dp::pin_pinned,dp::pin_excluded,\n            dp::pin_inherit,5u,0x80000000u,0xffffffffu}){\n        require(!dp::known_nonpinned_fixture_state(state),"PIN_STATE_REFUSED");++refused;\n    }\n    require(admitted==2U&&refused==6U,"PIN_STATE_GEOMETRY_COUNTS");\n    std::cout<<"FLITZ_CFAPI_PIN_STATE_GEOMETRY_R0 PASS admitted=2 refused=6 synthetic=YES native=NO\\n";\n}\n\n} // namespace\nint main(){'), (32831, b'        handle_retirement_geometry();\n        stop_and_prepare();', b'        handle_retirement_geometry();\n        pin_state_geometry();\n        stop_and_prepare();'))), ((33267, '2093e1d6c4a1d20c0a16f4744f1dde1df67093a42c6f8cde25df23728c953628', '33ccd6ed34760e5b82a7394950b76eb1cd46833d'), (35012, '90fd4b2b0ec0aeb8d60c36efa0ab735dfd9e07fdce156154557e65c0ddf295a4', '2ce301bdfb166b735fa1179328e757b0a35b3d8c'), ((32721, b'\n} // namespace\nint main(){\n', b'\n// Same positive, signed per-file USN geometry used by the native fixture.\n// Exact within one held read; a lower bound across admitted transitions.\n// This does not observe a journal ID, native file, or actual mutation.\nvoid fixture_usn_geometry() {\n    namespace dp=flitz::clean_cfapi::directory_path;\n    using Relation=dp::FixtureUsnRelation;\n    constexpr auto max=dp::fixture_usn_max;\n    static_assert(max==static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()));\n    struct Case { std::uint64_t prior,observed; Relation relation; bool allowed; };\n    const std::array<Case,15> cases{{\n        {1u,1u,Relation::exact,true},\n        {max,max,Relation::exact,true},\n        {17u,17u,Relation::at_least,true},\n        {17u,18u,Relation::at_least,true},\n        {max-1u,max,Relation::at_least,true},\n        {17u,18u,Relation::exact,false},\n        {18u,17u,Relation::exact,false},\n        {18u,17u,Relation::at_least,false},\n        {0u,17u,Relation::at_least,false},\n        {17u,0u,Relation::at_least,false},\n        {0u,0u,Relation::exact,false},\n        {max+1u,max,Relation::at_least,false},\n        {max,max+1u,Relation::at_least,false},\n        {max+1u,max+1u,Relation::exact,false},\n        {17u,17u,static_cast<Relation>(255u),false}\n    }};\n    unsigned admitted=0,refused=0;\n    for(const auto& item:cases){\n        require(dp::fixture_usn_matches(item.prior,item.observed,item.relation)==item.allowed,\n                "FIXTURE_USN_RELATION");\n        if(item.allowed)++admitted;else ++refused;\n    }\n    require(admitted==5U&&refused==10U,"FIXTURE_USN_GEOMETRY_COUNTS");\n    std::cout<<"FLITZ_CFAPI_FIXTURE_USN_GEOMETRY_R0 PASS admitted=5 refused=10 synthetic=YES native=NO\\n";\n}\n\n} // namespace\nint main(){\n'), (34582, b'        pin_state_geometry();\n', b'        pin_state_geometry();\n        fixture_usn_geometry();\n'))))}
    live_pins = {'src/clean_cfapi_directory_path_plan.hpp': (9969, '2d8174cdf511478a7cc2c31b117cc7d430a989e77c9d3e322dbcf059c563c6a3', '005c0ee4630d76f196c63e5a79560f1876da81d8'), 'tests/test_clean_cfapi_detach_evidence.cpp': (35012, '90fd4b2b0ec0aeb8d60c36efa0ab735dfd9e07fdce156154557e65c0ddf295a4', '2ce301bdfb166b735fa1179328e757b0a35b3d8c')}
    prior_pins = {'src/clean_cfapi_directory_path_plan.hpp': (8614, 'b90eb0f2f80ebb27b18f664831857daba16a6f8014f7420250a4d0973a1ac36e', '9f9dce74a8e700f41d625a3affdbda65afc7f5bf'), 'tests/test_clean_cfapi_detach_evidence.cpp': (32380, '13c80c538d3feb10744cfc846825b07cfaaabec31f93c79c5d8c28c686648c5b', '526d6a4c01b7279c0ebbfa003ee202975d485fbc')}
    intermediate_pins = {'src/clean_cfapi_directory_path_plan.hpp': (9212, '859e2b1677f927f871ddd07df4850ea6705c3a2457a2024773b745c00832f939', 'fc69ea179e3169dda5716568f80f9faf71a56ee8'), 'tests/test_clean_cfapi_detach_evidence.cpp': (33267, '2093e1d6c4a1d20c0a16f4744f1dde1df67093a42c6f8cde25df23728c953628', '33ccd6ed34760e5b82a7394950b76eb1cd46833d')}
    prior_gate = (301860, '486e1e6ff2ce254674731298c6020b4faebcd3ca5da6ae40d89c14cc2f4c6ac0', '4395a78b03419d9643d0e6c21e92a249e3312bfc')
    prior_workflow = (150551, 'e078a8cd09d3050a7578def0df022d7ca97cbc969a91ed3922b917d3ea7314ad', '7f500446ee5d5af814e2e6fd25e0c456853a03ab')
    gate = "tools/ci/test_clang_public_push_gate.py"
    def scalar(body):
        need(type(body) is bytes)
        return (len(body), hashlib.sha256(body).hexdigest(),
                hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                             usedforsecurity=False).hexdigest())
    def line(path, p):
        return ('            "%s": (%d, "%s", "%s"),\n' % (path, *p)).encode("ascii")
    current_gate = scalar(Path(__file__).read_bytes())
    transitions = tuple((line(p, prior_pins[p]), line(p, live_pins[p])) for p in changes) + ((line(gate, prior_gate), line(gate, current_gate)),)
    def verified(live, source):
        need(type(live) is bytes and type(source) is dict and set(source) == {"enrollment", "roles", "pins"}
             and type(source["roles"]) is type(source["pins"]) is dict and set(source["roles"]) == set(source["pins"])
             and set(changes) <= set(source["roles"]))
        roles = dict(source["roles"]); pins = dict(source["pins"])
        for p, stages in changes.items():
            body = roles[p]
            need(pins[p] == live_pins[p] and scalar(body) == live_pins[p])
            result = body
            for before, after, edits in reversed(stages):
                need(scalar(result) == after)
                for i, older, newer in reversed(edits):
                    need(result[i:i+len(newer)] == newer)
                    result = result[:i] + older + result[i+len(newer):]
                need(scalar(result) == before)
            need(scalar(result) == prior_pins[p])
            check = result
            for before, after, edits in stages:
                need(scalar(check) == before)
                for i, older, newer in edits:
                    need(check[i:i+len(older)] == older)
                    check = check[:i] + newer + check[i+len(older):]
                need(scalar(check) == after)
            need(check == body)
            roles[p] = result; pins[p] = prior_pins[p]
        previous = live
        for older, newer in reversed(transitions):
            need(previous.count(newer) == 1)
            previous = previous.replace(newer, older, 1)
        need(scalar(previous) == prior_workflow)
        check = previous
        for older, newer in transitions:
            need(check.count(older) == 1)
            check = check.replace(older, newer, 1)
        need(check == live)
        return previous, {"enrollment": source["enrollment"], "roles": roles, "pins": pins}
    previous, old_inputs = verified(raw, inputs)
    h, t = tuple(changes)
    # Exact self-consistent intermediate pin-only source is still not the live
    # final USN-qualified body. Independently reconstruct it from late edits.
    intermediate = inputs["roles"][t]
    before, after, edits = changes[t][-1]
    need(scalar(intermediate) == after)
    for i, older, newer in reversed(edits):
        need(intermediate[i:i+len(newer)] == newer)
        intermediate = intermediate[:i] + older + intermediate[i+len(newer):]
    need(scalar(intermediate) == intermediate_pins[t] == before)
    wrong = inputs["roles"][t] + b"x"
    cases = (
        (raw, {**inputs, "roles": {**inputs["roles"], h: inputs["roles"][h] + b"x"}}),
        (raw, {**inputs, "pins": {**inputs["pins"], t: prior_pins[t]}}),
        (raw, {**inputs, "roles": {p: b for p, b in inputs["roles"].items() if p != h},
               "pins": {p: v for p, v in inputs["pins"].items() if p != h}}),
        (raw, {**inputs, "roles": {**inputs["roles"], t: intermediate},
               "pins": {**inputs["pins"], t: intermediate_pins[t]}}),
        (raw, {**inputs, "roles": {**inputs["roles"], t: wrong},
               "pins": {**inputs["pins"], t: scalar(wrong)}}),
        (raw.replace(transitions[0][1], transitions[0][0], 1), inputs),
        (raw.replace(transitions[-1][1], transitions[-1][1] + transitions[-1][1], 1), inputs),
        (raw.replace(transitions[1][1], b"", 1), inputs),
    )
    refused = 0
    for candidate, source in cases:
        try:
            verified(candidate, source)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 8)
    print("CLANG_FS_V65_PIN_USN_SOURCE_INVERSE_SYNTHETIC positives=1 refused=8 current=YES historical_v64=EXACT scanner=NO")
    return previous, old_inputs, projections


def v64_ordinary_lifecycle_source_inverse(raw, inputs, projections, *, prior_fixture=False):
    """Admit current ordinary metadata and explicit handle retirement sources; exact v63 inverse."""
    changes = {'src/clean_cfapi_directory_path_plan.hpp': (((5556, 'bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992', 'a804d3bcd1bb69f9e39ec99a6f196c72e1844a97'), (6430, '551e8a9265e170ce8cca3ee302a1b6c07b8ee3ff4affde86374b3feb2d1ac2fd', 'f4f2c48c7c4ec89889fd42dd59166e96d2e7381e'), ((456, b'inline constexpr std::uint32_t attr_directory=0x00000010u;', b'inline constexpr std::uint32_t file_type_disk=0x00000001u;\ninline constexpr std::uint32_t attr_directory=0x00000010u;'), (987, b'inline constexpr std::uint32_t bad_directory_attributes=attr_reparse|attr_offline|\n    attr_device|attr_normal|attr_encrypted|attr_recall_open_or_ea|attr_recall_data;', b'inline constexpr std::uint32_t bad_ordinary_attributes=attr_reparse|attr_offline|\n    attr_device|attr_encrypted|attr_recall_open_or_ea|attr_recall_data;\ninline constexpr std::uint32_t bad_directory_attributes=bad_ordinary_attributes|attr_normal;\n\n// Only the documented disk-file type may proceed to ordinary metadata.\n// This includes a disk directory handle, not pipes, devices, remote/unknown\n// type codes, or an identity obtained through a different handle.\n[[nodiscard]] constexpr bool ordinary_disk_type(std::uint32_t type) noexcept {\n    return type==file_type_disk;\n}\n[[nodiscard]] constexpr bool classify_ordinary_metadata(std::uint32_t type,\n        std::uint32_t attrs,bool standard_directory,bool requested_directory) noexcept {\n    return ordinary_disk_type(type)&&standard_directory==requested_directory&&\n        ((attrs&attr_directory)!=0)==requested_directory&&\n        (attrs&bad_ordinary_attributes)==0&&\n        ((attrs&attr_normal)==0||attrs==attr_normal);\n}'))), ((6430, '551e8a9265e170ce8cca3ee302a1b6c07b8ee3ff4affde86374b3feb2d1ac2fd', 'f4f2c48c7c4ec89889fd42dd59166e96d2e7381e'), (6437, 'ffbd08efaebb53f84da2029f48428f28749d00d609ecbd9b7053898803ad0060', '874a9c85a778c9c73ecd610a7a9ac8b7835b64dc'), ((1307, b'// This includes a disk directory handle, not pipes, devices, remote/unknown\n// type codes, or an identity obtained through a different handle.', b'// A disk directory handle can proceed too; character, pipe, remote/unknown\n// type codes cannot. This is not a standalone device/path/identity proof.'),)), ((6437, 'ffbd08efaebb53f84da2029f48428f28749d00d609ecbd9b7053898803ad0060', '874a9c85a778c9c73ecd610a7a9ac8b7835b64dc'), (8614, 'b90eb0f2f80ebb27b18f664831857daba16a6f8014f7420250a4d0973a1ac36e', '9f9dce74a8e700f41d625a3affdbda65afc7f5bf'), ((456, b'inline constexpr std::uint32_t file_type_disk=0x00000001u;', b'inline constexpr std::size_t directory_handle_cap=32;\ninline constexpr std::uint32_t file_type_disk=0x00000001u;'), (6440, b'\n} // namespace flitz::clean_cfapi::directory_path', b"\n// Checked one-shot retirement evidence; only the caller's independently\n// acquired, still-owned slots can be submitted. Unknown retirement is sticky.\nstruct RetirementEvidence {\n    std::size_t unknown_attempts{};\n    std::size_t known_owned_residual{};\n};\n\n// The action cannot retire or transfer the slot until its final successful\n// result. On refusal, retire once; a retirement exception supersedes a\n// previously known qualification refusal. Successful transfer/checked close\n// is explicit, never a silent exception-swallowing destructor.\ntemplate<class Action,class Retire>\ndecltype(auto) qualify_owned_or_retire(Action& action,Retire& retire) {\n    try{return action();}\n    catch(...){retire();throw;}\n}\n\n// Call only inside the catch of an active local prefix owner. That owner has\n// already bounded its distinct independently acquired slots to directory_handle_cap.\n// Close each original slot at most once, reverse acquisition order. A checked\n// close must invalidate its slot before contact. Stop on the first additional\n// failure, retaining the first earlier unknown and the untouched known residual.\n// This is cleanup only: no path, body, callback, or borrowed handle contact.\ntemplate<class Failure,class Slots,class Retire>\n[[noreturn]] void retire_owned_prefix_after_failure(Slots& owned,Retire& retire) {\n    const auto cleanup=[&](const Failure* prior){\n        std::size_t remaining=owned.size();\n        try{while(remaining!=0)retire(owned[--remaining]);}\n        catch(const Failure& failure){\n            Failure terminal=failure;\n            terminal.retirement.known_owned_residual+=remaining;\n            if(prior&&prior->retirement.unknown_attempts!=0){\n                Failure first=*prior;\n                first.retirement.unknown_attempts+=terminal.retirement.unknown_attempts;\n                first.retirement.known_owned_residual+=terminal.retirement.known_owned_residual;\n                throw first;\n            }\n            throw terminal;\n        }\n    };\n    try{throw;}\n    catch(const Failure& original){cleanup(&original);throw;}\n    catch(...){cleanup(nullptr);throw;}\n}\n\n} // namespace flitz::clean_cfapi::directory_path")))), 'tests/test_clean_cfapi_detach_evidence.cpp': (((23514, '434f22faf17100e5b65126922307c8ff796f5f6602384ed9928d77056cf7845a', '84061062ac870e0799174e53b30342ef94d257e3'), (26056, '86599aee29f706094b61b8206e4d8c79c3fcbfee2b26e17b4bd5e8a791a747ae', '779505d1b15943f8f83292b392333016ae1308dc'), ((23074, b'\n} // namespace\nint main(){', b'\n// Direct positives and contradictions in the exact ordinary-body classifier.\n// Synthetic only: no Win32 call, open, body byte or filesystem state.\nvoid ordinary_metadata_geometry() {\n    namespace dp=flitz::clean_cfapi::directory_path;\n    unsigned admitted=0,refused=0;\n    const auto disk=dp::file_type_disk;\n    const auto dir=dp::attr_directory;\n    const auto normal=dp::attr_normal;\n    constexpr std::uint32_t archive=0x20u,hidden=0x2u,read_only=0x1u;\n    auto classify=[&](std::uint32_t type,std::uint32_t attrs,bool standard_dir,\n                      bool requested_dir,bool want) {\n        require(dp::classify_ordinary_metadata(type,attrs,standard_dir,requested_dir)==want,\n                "ORDINARY_METADATA");\n        if(want)++admitted;else ++refused;\n    };\n    require(dp::ordinary_disk_type(disk),"ORDINARY_DISK_TYPE");\n    classify(disk,normal,false,false,true);\n    classify(disk,0,false,false,true); // unchanged legacy attribute acceptance\n    classify(disk,archive,false,false,true);\n    classify(disk,archive|hidden|read_only,false,false,true);\n    classify(disk,dir,true,true,true);\n    classify(disk,dir|hidden,true,true,true);\n    for(auto type:std::array<std::uint32_t,5>{0u,2u,3u,0x8000u,0x8001u}){\n        require(!dp::ordinary_disk_type(type),"ORDINARY_NONDISK_TYPE");\n        classify(type,normal,false,false,false);\n        classify(type,dir,true,true,false);\n    }\n    // Every nonmatching combination of the requested directory role,\n    // FileStandardInfo.Directory, and FileBasicInfo attribute bit.\n    for(bool attrs_dir:{false,true})for(bool standard_dir:{false,true})\n        for(bool requested_dir:{false,true}){\n            if(attrs_dir==standard_dir&&standard_dir==requested_dir)continue;\n            classify(disk,attrs_dir?dir:archive,standard_dir,requested_dir,false);\n        }\n    classify(disk,normal|archive,false,false,false);\n    classify(disk,normal|hidden,false,false,false);\n    classify(disk,normal|dir,true,true,false);\n    classify(disk,normal|0x80000000u,false,false,false);\n    for(auto bit:std::array<std::uint32_t,6>{dp::attr_reparse,dp::attr_offline,\n         dp::attr_device,dp::attr_encrypted,dp::attr_recall_open_or_ea,dp::attr_recall_data}){\n        classify(disk,archive|bit,false,false,false);\n        classify(disk,dir|bit,true,true,false);\n    }\n    require(admitted==6U&&refused==32U,"ORDINARY_GEOMETRY_COUNTS");\n    std::cout<<"FLITZ_CFAPI_ORDINARY_METADATA_GEOMETRY_R0 PASS admitted=6 refused=32 synthetic=YES native=NO\\n";\n}\n\n} // namespace\nint main(){'), (25615, b'        directory_path_geometry();\n        stop_and_prepare();', b'        directory_path_geometry();\n        ordinary_metadata_geometry();\n        stop_and_prepare();'))), ((26056, '86599aee29f706094b61b8206e4d8c79c3fcbfee2b26e17b4bd5e8a791a747ae', '779505d1b15943f8f83292b392333016ae1308dc'), (30854, '12f5548822e5063ff56fc249e8b364bf990b6a584fba720c84d202a9768c3da4', '3d0f6af8269af6ce88597f2bc7e1ee832b881213'), ((25578, b'\n} // namespace\nint main(){', b'\n// Direct invented owner-retirement controls of the exact native adapter\n// helpers. Every mock close invalidates its slot before its one attempt;\n// no actual HANDLE, path, body, deletion or filesystem is contacted.\nvoid handle_retirement_geometry() {\n    namespace dp=flitz::clean_cfapi::directory_path;\n    struct Fault {unsigned code;dp::RetirementEvidence retirement{};};\n    struct Unexpected {};\n    struct Retirer {\n        std::vector<unsigned> calls;\n        unsigned fail_first{},fail_second{};\n        void operator()(unsigned& slot){\n            require(slot!=0,"HANDLE_RETIRE_NO_RETRY");\n            const auto prior=slot;slot=0;calls.push_back(prior);\n            if(prior==fail_first||prior==fail_second)throw Fault{1000U+prior,{1,0}};\n        }\n    };\n    unsigned cases=0;\n    {\n        unsigned slot=7;\n        Retirer retire;\n        auto transfer=[&](){const auto own=slot;slot=0;return own;};\n        auto cleanup=[&](){retire(slot);};\n        require(dp::qualify_owned_or_retire(transfer,cleanup)==7U&&slot==0&&retire.calls.empty(),\n                "HANDLE_TRANSFER_NO_RETIRE");++cases;\n    }\n    {\n        unsigned borrowed=17,slot=9;\n        Retirer retire;\n        auto qualify=[&](){require(borrowed==17U,"HANDLE_BORROWED_ORIGINAL");throw Fault{90};};\n        auto cleanup=[&](){retire(slot);};\n        bool refused=false;\n        try{dp::qualify_owned_or_retire(qualify,cleanup);}\n        catch(const Fault& f){refused=f.code==90U&&f.retirement.unknown_attempts==0;}\n        require(refused&&borrowed==17U&&slot==0&&retire.calls==std::vector<unsigned>{9},\n                "HANDLE_KNOWN_REFUSAL_ONE_OWNED_RETIRE");++cases;\n    }\n    {\n        unsigned slot=9;Retirer retire;\n        auto qualify=[](){throw Unexpected{};};\n        auto cleanup=[&](){retire(slot);};\n        bool refused=false;\n        try{dp::qualify_owned_or_retire(qualify,cleanup);}catch(const Unexpected&){refused=true;}\n        require(refused&&slot==0&&retire.calls==std::vector<unsigned>{9},\n                "HANDLE_UNEXPECTED_REFUSAL_ONE_RETIRE");++cases;\n    }\n    {\n        unsigned slot=9;Retirer retire;retire.fail_first=9;\n        auto qualify=[](){throw Fault{90};};\n        auto cleanup=[&](){retire(slot);};\n        bool unknown=false;\n        try{dp::qualify_owned_or_retire(qualify,cleanup);}\n        catch(const Fault& f){unknown=f.code==1009U&&f.retirement.unknown_attempts==1&&\n                                    f.retirement.known_owned_residual==0;}\n        require(unknown&&slot==0&&retire.calls==std::vector<unsigned>{9},\n                "HANDLE_UNKNOWN_CLOSE_SUPERSEDES_REFUSAL");++cases;\n    }\n    {\n        unsigned slot=9;Retirer retire;retire.fail_first=9;\n        auto qualify=[](){};\n        auto cleanup=[&](){retire(slot);};\n        bool unknown=false;\n        try{dp::qualify_owned_or_retire(qualify,cleanup);retire(slot);}\n        catch(const Fault& f){unknown=f.code==1009U&&f.retirement.unknown_attempts==1;}\n        require(unknown&&slot==0&&retire.calls==std::vector<unsigned>{9},\n                "HANDLE_SUCCESS_EXPLICIT_CLOSE_NO_RETRY");++cases;\n    }\n    // Same nested ownership/cleanup shape as original native hold_chain:\n    // child qualification, then previously accepted distinct prefix slots.\n    auto prefix_control=[&](unsigned fail_child,unsigned fail_prefix,unsigned code,\n                            std::size_t unknown_count,std::size_t residual,\n                            const std::vector<unsigned>& expected){\n        std::array<unsigned,3> parents{1,2,3};unsigned child=4;\n        Retirer retire;retire.fail_first=fail_child;retire.fail_second=fail_prefix;\n        bool refused=false;\n        try{\n            try{\n                auto qualify=[](){throw Fault{90};};\n                auto cleanup=[&](){retire(child);};\n                dp::qualify_owned_or_retire(qualify,cleanup);\n            }catch(...){dp::retire_owned_prefix_after_failure<Fault>(parents,retire);}\n        }catch(const Fault& f){\n            refused=f.code==code&&f.retirement.unknown_attempts==unknown_count&&\n                     f.retirement.known_owned_residual==residual;\n        }\n        require(refused&&child==0&&retire.calls==expected,\n                "HANDLE_PREFIX_FIRST_UNKNOWN_AND_ORDER");\n        for(std::size_t i=0;i<parents.size();++i)\n            require(parents[i]==(i<residual?static_cast<unsigned>(i)+1U:0U),\n                    "HANDLE_PREFIX_RESIDUAL_SLOTS");\n        ++cases;\n    };\n    prefix_control(0,0,90,0,0,{4,3,2,1});\n    prefix_control(4,0,1004,1,0,{4,3,2,1});\n    prefix_control(4,2,1004,2,1,{4,3,2});\n    prefix_control(0,2,1002,1,1,{4,3,2});\n    require(cases==9U,"HANDLE_RETIREMENT_COUNTS");\n    std::cout<<"FLITZ_CFAPI_HANDLE_RETIREMENT_GEOMETRY_R0 PASS cases=9 synthetic=YES native=NO\\n";\n}\n\n} // namespace\nint main(){'), (30410, b'        ordinary_metadata_geometry();\n        stop_and_prepare();', b'        ordinary_metadata_geometry();\n        handle_retirement_geometry();\n        stop_and_prepare();'))), ((30854, '12f5548822e5063ff56fc249e8b364bf990b6a584fba720c84d202a9768c3da4', '3d0f6af8269af6ce88597f2bc7e1ee832b881213'), (32380, '13c80c538d3feb10744cfc846825b07cfaaabec31f93c79c5d8c28c686648c5b', '526d6a4c01b7279c0ebbfa003ee202975d485fbc'), ((30186, b'    require(cases==9U,"HANDLE_RETIREMENT_COUNTS");\n    std::cout<<"FLITZ_CFAPI_HANDLE_RETIREMENT_GEOMETRY_R0 PASS cases=9 synthetic=YES native=NO\\n";', b'    // Exact production directory prefix capacity, including generic original\n    // exceptions. A failed newest retirement leaves every earlier original\n    // slot known-owned and untouched, never a partial success.\n    for(const bool fail_newest:{false,true}){\n        std::array<unsigned,dp::directory_handle_cap> parents{};\n        for(std::size_t i=0;i<parents.size();++i)parents[i]=static_cast<unsigned>(i)+1U;\n        Retirer retire;\n        if(fail_newest)retire.fail_first=static_cast<unsigned>(parents.size());\n        bool refused=false;\n        try{\n            try{throw Unexpected{};}\n            catch(...){dp::retire_owned_prefix_after_failure<Fault>(parents,retire);}\n        }catch(const Unexpected&){refused=!fail_newest;}\n        catch(const Fault& f){\n            refused=fail_newest&&f.code==1000U+static_cast<unsigned>(parents.size())&&\n                f.retirement.unknown_attempts==1&&\n                f.retirement.known_owned_residual==parents.size()-1U;\n        }\n        require(refused&&retire.calls.size()==(fail_newest?1U:parents.size()),\n                "HANDLE_PREFIX_CAP_TERMINAL");\n        for(std::size_t i=0;i<retire.calls.size();++i)\n            require(retire.calls[i]==static_cast<unsigned>(parents.size()-i),\n                    "HANDLE_PREFIX_CAP_REVERSE");\n        for(std::size_t i=0;i<parents.size();++i)\n            require(parents[i]==(fail_newest&&i+1U<parents.size()?static_cast<unsigned>(i)+1U:0U),\n                    "HANDLE_PREFIX_CAP_RESIDUAL");\n        ++cases;\n    }\n    require(cases==11U,"HANDLE_RETIREMENT_COUNTS");\n    std::cout<<"FLITZ_CFAPI_HANDLE_RETIREMENT_GEOMETRY_R0 PASS cases=11 synthetic=YES native=NO\\n";'),)))}
    live_pins = {'src/clean_cfapi_directory_path_plan.hpp': (8614, 'b90eb0f2f80ebb27b18f664831857daba16a6f8014f7420250a4d0973a1ac36e', '9f9dce74a8e700f41d625a3affdbda65afc7f5bf'), 'tests/test_clean_cfapi_detach_evidence.cpp': (32380, '13c80c538d3feb10744cfc846825b07cfaaabec31f93c79c5d8c28c686648c5b', '526d6a4c01b7279c0ebbfa003ee202975d485fbc')}
    prior_pins = {'src/clean_cfapi_directory_path_plan.hpp': (5556, 'bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992', 'a804d3bcd1bb69f9e39ec99a6f196c72e1844a97'), 'tests/test_clean_cfapi_detach_evidence.cpp': (23514, '434f22faf17100e5b65126922307c8ff796f5f6602384ed9928d77056cf7845a', '84061062ac870e0799174e53b30342ef94d257e3')}
    prior_gate = (281230, 'bb68c4f2ba0bd71b26ce731e48cb0309e1f5108ca34d38bc7393534d947cf9db', '9e80cd87d436073382feaee88d5fad8025eb9b9a')
    prior_workflow = (150551, 'c29ed0e7010bc9b9f44d17d18f458504c7a7f2075fd3208714637572eacfbeb6', '4b568260425894e0aecd7e147906b81ba074614c')
    gate = "tools/ci/test_clang_public_push_gate.py"
    def scalar(body):
        need(type(body) is bytes)
        return (len(body), hashlib.sha256(body).hexdigest(),
                hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                             usedforsecurity=False).hexdigest())
    def line(path, p):
        return ('            "%s": (%d, "%s", "%s"),\n' % (path, *p)).encode("ascii")
    current_gate = (301860, '486e1e6ff2ce254674731298c6020b4faebcd3ca5da6ae40d89c14cc2f4c6ac0', '4395a78b03419d9643d0e6c21e92a249e3312bfc') if prior_fixture else scalar(Path(__file__).read_bytes())
    transitions = tuple((line(p, prior_pins[p]), line(p, live_pins[p])) for p in changes) + ((line(gate, prior_gate), line(gate, current_gate)),)
    def verified(live, source):
        need(type(live) is bytes and type(source) is dict and set(source) == {"enrollment", "roles", "pins"}
             and type(source["roles"]) is type(source["pins"]) is dict and set(source["roles"]) == set(source["pins"])
             and set(changes) <= set(source["roles"]))
        roles = dict(source["roles"]); pins = dict(source["pins"])
        for p, stages in changes.items():
            body = roles[p]
            need(pins[p] == live_pins[p] and scalar(body) == live_pins[p])
            result = body
            for before, after, edits in reversed(stages):
                need(scalar(result) == after)
                for i, older, newer in reversed(edits):
                    need(result[i:i+len(newer)] == newer)
                    result = result[:i] + older + result[i+len(newer):]
                need(scalar(result) == before)
            need(scalar(result) == prior_pins[p])
            check = result
            for before, after, edits in stages:
                need(scalar(check) == before)
                for i, older, newer in edits:
                    need(check[i:i+len(older)] == older)
                    check = check[:i] + newer + check[i+len(older):]
                need(scalar(check) == after)
            need(check == body)
            roles[p] = result; pins[p] = prior_pins[p]
        previous = live
        for older, newer in reversed(transitions):
            need(previous.count(newer) == 1)
            previous = previous.replace(newer, older, 1)
        need(scalar(previous) == prior_workflow)
        check = previous
        for older, newer in transitions:
            need(check.count(older) == 1)
            check = check.replace(older, newer, 1)
        need(check == live)
        return previous, {"enrollment": source["enrollment"], "roles": roles, "pins": pins}
    previous, old_inputs = verified(raw, inputs)
    h, t = tuple(changes)
    cases = (
        (raw, {**inputs, "roles": {**inputs["roles"], h: inputs["roles"][h] + b"x"}}),
        (raw, {**inputs, "pins": {**inputs["pins"], t: prior_pins[t]}}),
        (raw, {**inputs, "roles": {p: b for p, b in inputs["roles"].items() if p != h},
               "pins": {p: v for p, v in inputs["pins"].items() if p != h}}),
        (raw, {**inputs, "roles": {**inputs["roles"], t: inputs["roles"][t] + b"x"}}),
        (raw.replace(transitions[0][1], transitions[0][0], 1), inputs),
        (raw.replace(transitions[-1][1], transitions[-1][1] + transitions[-1][1], 1), inputs),
    )
    refused = 0
    for candidate, source in cases:
        try:
            verified(candidate, source)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 6)
    print("CLANG_FS_V64_ORDINARY_LIFECYCLE_SOURCE_INVERSE_SYNTHETIC positives=1 refused=6 current=YES historical_v63=EXACT scanner=NO")
    return previous, old_inputs, projections


def v63_directory_path_source_inverse(raw, inputs, projections, *, prior_fixture=False):
    """Admit current shared path role and exact live pins, then reconstruct frozen v62 fixture."""
    header = "src/clean_cfapi_directory_path_plan.hpp"
    selected = "tests/test_clean_cfapi_detach_evidence.cpp"
    header_pin = (5556, "bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992", "a804d3bcd1bb69f9e39ec99a6f196c72e1844a97")
    old_test_pin = (18875, "3a387141f28a3b693b6be1074cbba1396dfe437f0f46a70a0305e1dd50f8c37e", "731526e082710c3e7fcefef52bc20fcaad76b2a4")
    selected_test_pin = (23514, "434f22faf17100e5b65126922307c8ff796f5f6602384ed9928d77056cf7845a", "84061062ac870e0799174e53b30342ef94d257e3")
    old_enrollment_pin = (123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5")
    enrollment_pin = (123667, "fcb739b0cc3de49b8a592702393789cb3a50170d0fd53f6c0254d35cbcb020e6", "d64f7a82371d79d774abb00f3e1533e72ace6be1")
    old_gate_pin = (250987, "fe564d5c485af0d5082bb3cd1280091f63e42da118ae2e867b927054c5d83b48", "772be41c2bba9adb4615cd1167fe16a15ae0017d")
    old_workflow_pin = (150116, "72c64b77475134c354ef19ee89061784071a692c08b63d893251a939717f8221", "435cdefb5efb18560bcca4d6a7261aec4ea17175")
    expected_roles = {"clean_product/p2_clean_native_ui_controller.hpp",
                      "clean_product/p2_clean_native_ui_controller_tests.cpp",
                      "tests/coverage_clean_portable/CMakeLists.txt",
                      "src/clean_cfapi_detach_evidence.hpp", header, selected}
    wf_changes = ((b'            /src/clean_cfapi_detach_evidence.hpp\n', b'            /src/clean_cfapi_detach_evidence.hpp\n            /src/clean_cfapi_directory_path_plan.hpp\n'), (b'            "tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py": (16284, "ae64739d3854dc47ff9de12f34ef1798986a9e3da44e95096f80ffb43d14ed22", "10c6d6645230408e2c2cbc777dbde02eaa23b3d4"),\n', b'            "tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py": (16284, "54c31ccb25e1864056c46e1b0ad07df9a82aa1532c853d922c465c9c4a113bea", "90ddac29a65c3e1d94b9559f22e261fe207f5c1c"),\n'), (b'            "tools/ci/clang_fs_l0_manual_selected_receipt_payload.py": (7991, "f8af912b56a962ec1b21303d6e71c5acc84df153806c5ad05ef80ffe34a7c784", "b959d403f9e90b280ce792eabb5d9d3315dfef44"),\n', b'            "tools/ci/clang_fs_l0_manual_selected_receipt_payload.py": (7991, "9af426b5d993fde992fe4a8aab2f509af0d83a19264a4903e39fed1b43d4bd25", "bc5bd4c5cdc95ace5cb6a81d1a9b6c4ea97c534d"),\n'), (b'            "tools/ci/clang_fs_l0_material.py": (128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990", "01761c3ee17242d37461888706334731a5851160"),\n', b'            "tools/ci/clang_fs_l0_material.py": (130335, "4c5acab017fbaa3fd2edba8563426b7156d3ae1a2d1131b52fc9999dd09d87e8", "b2d85a870d8dfdbc7dd7890ad98135e45edcb17b"),\n'), (b'            "tools/ci/test_clang_fs_l0_material.py": (389517, "217cabc239ab883eaad50dadeee516cfdf7f23a78b3388c247ea907c5c40761c", "1090e9163547fb43a6d797dc0246486cad38533e"),\n', b'            "tools/ci/test_clang_fs_l0_material.py": (395384, "c4dffc42fc2103e2b83e2ea07d79c9b7336630d99ec8d7c36b8088ac9b207ace", "83904cbcefc58053e5c35e2ecb4d218fca4778ad"),\n'), (b'            "tools/ci/clang_fs_l0_material_enrollment.json": (123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5"),\n', b'            "tools/ci/clang_fs_l0_material_enrollment.json": (123667, "fcb739b0cc3de49b8a592702393789cb3a50170d0fd53f6c0254d35cbcb020e6", "d64f7a82371d79d774abb00f3e1533e72ace6be1"),\n'), (b'            "tools/ci/clang_fs_l0_profile.py": (168828, "1253f1b9d84992870d4eab2521d169eb438b25c072f3f1b88627b32de0128e55", "9f046e849f5882fdff628687106f6a538c513b34"),\n', b'            "tools/ci/clang_fs_l0_profile.py": (170860, "79f0020204363e69fe226e5f54d4b17d02ebc075b0ad49937fa4cae00bf23fa1", "7957454dfaaadc6ef84fb3d796fd747bc9dbea5e"),\n'), (b'            "tools/ci/clang_fs_l0_material_current.py": (32744, "f98e2c1ab2d1ebd65ca1b88d4a4336567721e70001968e0b85b0b0a4dd32f1e8", "355d95d483084d13024d61236138e96524c29eb6"),\n', b'            "tools/ci/clang_fs_l0_material_current.py": (33127, "6515d0c33c7b61a1708bafc85daea8149c116f6e0ab4e2880d5eba9e8dfa2f6c", "e5dc574d1d3472975ab7969bf1ee2f6e8f673de6"),\n'), (b'            "src/clean_cfapi_detach_evidence.hpp": (17527, "6f24265b36da21890f08fb49a5c627e7e0c7c9478a410bb91cb6268dfeeda6b2", "f8c4d02f8d1f190b87e449c9706d8ffc4ce55ff4"),\n', b'            "src/clean_cfapi_detach_evidence.hpp": (17527, "6f24265b36da21890f08fb49a5c627e7e0c7c9478a410bb91cb6268dfeeda6b2", "f8c4d02f8d1f190b87e449c9706d8ffc4ce55ff4"),\n            "src/clean_cfapi_directory_path_plan.hpp": (5556, "bffe432eadc6b479c00863594512b8d7e60e767763bec45a8979974ddd080992", "a804d3bcd1bb69f9e39ec99a6f196c72e1844a97"),\n'), (b'            "tests/test_clean_cfapi_detach_evidence.cpp": (18875, "3a387141f28a3b693b6be1074cbba1396dfe437f0f46a70a0305e1dd50f8c37e", "731526e082710c3e7fcefef52bc20fcaad76b2a4"),\n', b'            "tests/test_clean_cfapi_detach_evidence.cpp": (23514, "434f22faf17100e5b65126922307c8ff796f5f6602384ed9928d77056cf7845a", "84061062ac870e0799174e53b30342ef94d257e3"),\n'), (b'              "src/clean_cfapi_detach_evidence.hpp",\n', b'              "src/clean_cfapi_detach_evidence.hpp",\n              "src/clean_cfapi_directory_path_plan.hpp",\n'), (b'          # live dispatch below still owns the complete current v61 material body.\n', b'          # live dispatch below still owns the complete current v62 material body.\n'), (b'                  fixture_material.historical_v60_from_live(bodies[enrollment])))\n', b'                  fixture_material.historical_v60_from_live(\n                      fixture_material.historical_v61_from_live(bodies[enrollment]))))\n'), (b'                  "tools/ci/clang_fs_l0_material.py": (128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990"),\n', b'                  "tools/ci/clang_fs_l0_material.py": (130335, "4c5acab017fbaa3fd2edba8563426b7156d3ae1a2d1131b52fc9999dd09d87e8"),\n'), (b'              "tools/ci/clang_fs_l0_material.py": (128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990"),\n', b'              "tools/ci/clang_fs_l0_material.py": (130335, "4c5acab017fbaa3fd2edba8563426b7156d3ae1a2d1131b52fc9999dd09d87e8"),\n'), (b'              "tools/ci/test_clang_fs_l0_material.py": (389517, "217cabc239ab883eaad50dadeee516cfdf7f23a78b3388c247ea907c5c40761c"),\n', b'              "tools/ci/test_clang_fs_l0_material.py": (395384, "c4dffc42fc2103e2b83e2ea07d79c9b7336630d99ec8d7c36b8088ac9b207ace"),\n'), (b'              "tools/ci/clang_fs_l0_material_enrollment.json": (123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716"),\n', b'              "tools/ci/clang_fs_l0_material_enrollment.json": (123667, "fcb739b0cc3de49b8a592702393789cb3a50170d0fd53f6c0254d35cbcb020e6"),\n'), (b'          fixture.V61_STATIC = bodies[enrollment]\n', b'          fixture.V62_STATIC = bodies[enrollment]\n          fixture.V61_STATIC = fixture.historical_v61_from_live(fixture.V62_STATIC)\n'), (b'          assert len(raw) == 1037938 and hashlib.sha256(raw).hexdigest() == "4f13b656b6341c98e9a6bff8bff9256869386595815806b9f336923fad2a479e"\n', b'          assert len(raw) == 1039164 and hashlib.sha256(raw).hexdigest() == "88c51138c86538f3d365de9d3b421da1444dbf3598801b28a4e5a1fa95e30a52"\n'), (b"              pin = (16284, 'ae64739d3854dc47ff9de12f34ef1798986a9e3da44e95096f80ffb43d14ed22', '10c6d6645230408e2c2cbc777dbde02eaa23b3d4')\n", b"              pin = (16284, '54c31ccb25e1864056c46e1b0ad07df9a82aa1532c853d922c465c9c4a113bea', '90ddac29a65c3e1d94b9559f22e261fe207f5c1c')\n"), (b"              pin = (7991, 'f8af912b56a962ec1b21303d6e71c5acc84df153806c5ad05ef80ffe34a7c784', 'b959d403f9e90b280ce792eabb5d9d3315dfef44')\n", b"              pin = (7991, '9af426b5d993fde992fe4a8aab2f509af0d83a19264a4903e39fed1b43d4bd25', 'bc5bd4c5cdc95ace5cb6a81d1a9b6c4ea97c534d')\n"), (b'\n            paths[calibration_role] = (47348, "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8", "65d2727d04adc754f094406bc3ba6d195fe9ecbe")\n', b'\n            paths[calibration_role] = (47348, "a065f8f18731ccfd96f6428058f96759eb384fe84bffc03d8bee56208c15498c", "f2ba86f4ac9187316d3c66f817029d273082766a")\n'), (b'\n              "tools/ci/clang_known_calibration.py": (47348, "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8"),\n', b'\n              "tools/ci/clang_known_calibration.py": (47348, "a065f8f18731ccfd96f6428058f96759eb384fe84bffc03d8bee56208c15498c"),\n'), (b'\n          assert len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8"\n', b'\n          assert len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "a065f8f18731ccfd96f6428058f96759eb384fe84bffc03d8bee56208c15498c"\n'), (b'\n          assert len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "682daf007777b14a7f3d42ff0af0423f74d8e86803c07c76b987b9c1df589092"\n', b'\n          assert len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "20d11e4ff0898831fd2efb34901c635f62d423c35ca4c0f8603f6aec310e0e03"\n'), (b'\n            "tools/ci/flitz_selected_sarif.py": (39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69", "0211ec9779d6984f4e64872d9300ee92195ba375"),\n', b'\n            "tools/ci/flitz_selected_sarif.py": (39939, "4afe7664abd9398da18cb4a7133b3cb44138bb9804ead2dc64648cf1fdb6c00a", "c7b5eb416fbe82478291a0b46cce5d08349694d2"),\n'), (b'\n              "tools/ci/flitz_selected_sarif.py": (39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69"),\n', b'\n              "tools/ci/flitz_selected_sarif.py": (39939, "4afe7664abd9398da18cb4a7133b3cb44138bb9804ead2dc64648cf1fdb6c00a"),\n'), (b'\n              "tools/ci/clang_fs_l0_analyzer.py": (78110, "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b"),\n', b'\n              "tools/ci/clang_fs_l0_analyzer.py": (78110, "024b50fda568782a81ea82b0a3c8757e5682c83d43abcfbec46bb1c844f6e2eb"),\n'), (b'\n          assert len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b"\n', b'\n          assert len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "024b50fda568782a81ea82b0a3c8757e5682c83d43abcfbec46bb1c844f6e2eb"\n'), (b'\n              "tools/ci/test_clang_fs_l0_analyzer.py": (44395, "626f2681e2268f43bbd87b86261f00b506d62c815f06112864ab65cf348ba70c"),\n', b'\n              "tools/ci/test_clang_fs_l0_analyzer.py": (44395, "2716af72a85d47f1d48313b957fd00c0de2f11dd43c19f52f9caa56f96c0a84f"),\n'), (b'\n              "tools/ci/test_clang_known_calibration.py": (23475, "f14b9570206c51d99dc7a0dc19d2ad313c6af339572995d460e72c29f2bde902"),\n', b'\n              "tools/ci/test_clang_known_calibration.py": (23475, "beee1cb026dcd959fdc835772abcf40fa83979061c34456f136c097e5f31d332"),\n'), (b'\n          assert len(raw) == 1039164 and hashlib.sha256(raw).hexdigest() == "88c51138c86538f3d365de9d3b421da1444dbf3598801b28a4e5a1fa95e30a52"\n', b'\n          assert len(raw) == 1039164 and hashlib.sha256(raw).hexdigest() == "22b99db9962266f9c0ac917be32c3b66a3db6ff2c54c2a405b6cbca8e3ee6c15"\n'), (b'\n            "tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py": (16284, "54c31ccb25e1864056c46e1b0ad07df9a82aa1532c853d922c465c9c4a113bea", "90ddac29a65c3e1d94b9559f22e261fe207f5c1c"),\n', b'\n            "tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py": (16284, "51f353150613949476c1d2cfc371d871d8a805e41220fa4f505d37e41afbdf41", "349672d6d2d6eff2a88b99abaccbed9449b5f9fe"),\n'), (b"\n              pin = (16284, '54c31ccb25e1864056c46e1b0ad07df9a82aa1532c853d922c465c9c4a113bea', '90ddac29a65c3e1d94b9559f22e261fe207f5c1c')\n", b"\n              pin = (16284, '51f353150613949476c1d2cfc371d871d8a805e41220fa4f505d37e41afbdf41', '349672d6d2d6eff2a88b99abaccbed9449b5f9fe')\n"), (b'\n            "tools/ci/clang_fs_l0_manual_selected_receipt_payload.py": (7991, "9af426b5d993fde992fe4a8aab2f509af0d83a19264a4903e39fed1b43d4bd25", "bc5bd4c5cdc95ace5cb6a81d1a9b6c4ea97c534d"),\n', b'\n            "tools/ci/clang_fs_l0_manual_selected_receipt_payload.py": (7991, "7329c87f9d0e13362643b748270137d87e37e5ec4c2cee08aba29a4a72d2f5c7", "86bf0717234b76d342eabbe18b7ca6370a3cfadd"),\n'), (b"\n              pin = (7991, '9af426b5d993fde992fe4a8aab2f509af0d83a19264a4903e39fed1b43d4bd25', 'bc5bd4c5cdc95ace5cb6a81d1a9b6c4ea97c534d')\n", b"\n              pin = (7991, '7329c87f9d0e13362643b748270137d87e37e5ec4c2cee08aba29a4a72d2f5c7', '86bf0717234b76d342eabbe18b7ca6370a3cfadd')\n"))
    test_changes = ((b"#include \"clean_cfapi_detach_evidence.hpp\"\n", b"#include \"clean_cfapi_detach_evidence.hpp\"\n#include \"clean_cfapi_directory_path_plan.hpp\"\n"),
        (b"} // namespace\nint main(){\n", b"\n// Direct portable tests of the exact production directory-path helper used\n// by the native standalone transport. All metadata and paths are invented;\n// no Windows API, file, mount, registration or data source is contacted.\nvoid directory_path_geometry() {\n    namespace dp=flitz::clean_cfapi::directory_path;\n    using Kind=dp::DirectoryKind;\n    constexpr auto dir=dp::attr_directory;\n    constexpr auto reparse=dir|dp::attr_reparse;\n    constexpr auto root=dp::required_cloud_root_state;\n    unsigned metadata=0,lexical=0,prefix=0;\n    auto classify=[&](std::uint32_t attrs,std::uint32_t tag,std::uint32_t state,bool cloud,Kind want){\n        require(dp::classify_directory_metadata(attrs,tag,state,cloud)==want,\"PATH_METADATA\");\n        ++metadata;\n    };\n    classify(dir,0xA000000Cu,dp::state_invalid,false,Kind::ordinary);\n    classify(dir,0x9000001Au,root,true,Kind::ordinary);\n    for(std::uint32_t ordinal=0;ordinal<16;++ordinal){\n        const std::uint32_t tag=0x9000001Au|(ordinal<<12U);\n        classify(reparse,tag,root,true,Kind::cloud_root_candidate);\n        classify(reparse,tag,dp::permitted_cloud_root_state,true,Kind::cloud_root_candidate);\n        classify(reparse,tag,root,false,Kind::refused);\n    }\n    constexpr std::array<std::uint32_t,7> foreign{0xA0000003u,0xA000000Cu,0x80000015u,\n        0x80000017u,0x9000001Cu,0x9001001Au,0x9000001Bu};\n    for(auto tag:foreign)classify(reparse,tag,root,true,Kind::refused);\n    constexpr std::array<std::uint32_t,7> bad_state{0u,dp::state_placeholder,dp::state_sync_root,\n        root|dp::state_partial,root|dp::state_partially_on_disk,dp::state_invalid,root|0x40u};\n    for(auto state:bad_state)classify(reparse,0x9000001Au,state,true,Kind::refused);\n    for(auto bit:std::array<std::uint32_t,5>{dp::attr_offline,dp::attr_device,dp::attr_encrypted,\n                                           dp::attr_recall_open_or_ea,dp::attr_recall_data}){\n        classify(dir|bit,0,0,false,Kind::refused);\n        classify(reparse|bit,0x9000001Au,root,true,Kind::refused);\n    }\n    classify(0,0,0,false,Kind::refused);\n    classify(dp::attr_reparse,0x9000001Au,root,true,Kind::refused);\n    for(const wchar_t* name:{L\"C:\\\\normal\",L\"D:\\\\COM10\\\\Program Files\",L\"C:\\\\abc\\\\NULx.txt\",L\"E:\\\\.hidden\\\\LPT10\"}){\n        require(dp::local_name(name),\"PATH_LEXICAL_POSITIVE\");++lexical;\n    }\n    constexpr std::array<const wchar_t*,13> refused{L\"C:\\\\CON\",L\"C:\\\\safe\\\\AUX\",L\"C:\\\\nUl.tar.gz\",\n        L\"C:\\\\PRN\",L\"C:\\\\coM9.ext\",L\"C:\\\\LPT1.txt\",L\"C:\\\\COM1 .txt\",L\"C:\\\\ CON.txt\",\n        L\"C:\\\\safe\\\\..\\\\leaf\",L\"\\\\\\\\server\\\\share\",L\"C:\\\\a:stream\",L\"C:\\\\a\\\\\\\\b\",L\"C:\\\\a.\\\\b\"};\n    auto no_contact=[&](const std::wstring& path){\n        unsigned contacts=0;\n        auto rejoin=[&](){++contacts;};\n        auto append=[&](const std::wstring&){++contacts;};\n        require(!dp::local_name(path)&&!dp::walk_local_directory_prefixes(path,rejoin,append)&&contacts==0,\n                \"PATH_LEXICAL_NO_CONTACT\");\n        ++lexical;\n    };\n    for(const auto* name:refused)no_contact(name);\n    std::wstring too_deep=L\"C:\\\\\";\n    for(unsigned i=0;i<32U;++i){if(i)too_deep+=L'\\\\';too_deep+=L'a';}\n    no_contact(too_deep);\n    const std::wstring path=L\"C:\\\\one\\\\two\\\\three\";\n    const std::vector<std::wstring> expected{L\"C:\\\\one\",L\"C:\\\\one\\\\two\",L\"C:\\\\one\\\\two\\\\three\"};\n    {\n        unsigned joins=0;\n        std::vector<std::wstring> opened;\n        auto rejoin=[&](){++joins;};\n        auto append=[&](const std::wstring& name){opened.push_back(name);};\n        require(dp::walk_local_directory_prefixes(path,rejoin,append)&&joins==6U&&opened==expected,\n                \"PATH_PREFIX_ROSTER\");\n        ++prefix;\n    }\n    struct InventedParentDrift{};\n    for(unsigned fail_at=1U;fail_at<=6U;++fail_at){\n        unsigned joins=0;\n        bool refused_drift=false;\n        std::vector<std::wstring> opened;\n        auto rejoin=[&](){if(++joins==fail_at)throw InventedParentDrift{};};\n        auto append=[&](const std::wstring& name){opened.push_back(name);};\n        try{(void)dp::walk_local_directory_prefixes(path,rejoin,append);}\n        catch(const InventedParentDrift&){refused_drift=true;}\n        require(refused_drift&&joins==fail_at&&opened.size()==fail_at/2U&&\n                std::equal(opened.begin(),opened.end(),expected.begin()),\"PATH_PREFIX_NO_SUCCESSOR\");\n        ++prefix;\n    }\n    require(metadata==76U&&lexical==18U&&prefix==7U,\"PATH_GEOMETRY_COUNTS\");\n    std::cout<<\"FLITZ_CFAPI_DIRECTORY_PATH_GEOMETRY_R0 PASS metadata=76 lexical=18 prefix=7 synthetic=YES native=NO\\n\";\n}\n\n} // namespace\nint main(){\n"),
        (b"        stop_and_prepare();original_root_and_roster();dirty_and_body_proof();disconnect_rejoin_and_survivors();\n", b"        directory_path_geometry();\n        stop_and_prepare();original_root_and_roster();dirty_and_body_proof();disconnect_rejoin_and_survivors();\n"),
        (b"    for(auto bit:std::array<std::uint32_t,5>{dp::attr_offline,dp::attr_device,dp::attr_encrypted,\n", b"    for(auto bit:std::array<std::uint32_t,6>{dp::attr_offline,dp::attr_device,dp::attr_normal,dp::attr_encrypted,\n"),
        (b"    require(metadata==76U&&lexical==18U&&prefix==7U,\"PATH_GEOMETRY_COUNTS\");\n    std::cout<<\"FLITZ_CFAPI_DIRECTORY_PATH_GEOMETRY_R0 PASS metadata=76 lexical=18 prefix=7 synthetic=YES native=NO\\n\";\n", b"    require(metadata==78U&&lexical==18U&&prefix==7U,\"PATH_GEOMETRY_COUNTS\");\n    std::cout<<\"FLITZ_CFAPI_DIRECTORY_PATH_GEOMETRY_R0 PASS metadata=78 lexical=18 prefix=7 synthetic=YES native=NO\\n\";\n"),)
    enrollment_changes = ((b"\"clean_cfapi_detach_evidence_r0a_additions\":[[\"src/clean_cfapi_detach_evidence.hpp\",\"header\"],[\"tests/test_clean_cfapi_detach_evidence.cpp\",\"potential-TU\"]],", b"\"clean_cfapi_detach_evidence_r0a_additions\":[[\"src/clean_cfapi_detach_evidence.hpp\",\"header\"],[\"tests/test_clean_cfapi_detach_evidence.cpp\",\"potential-TU\"]],\"clean_cfapi_directory_path_plan_r0_additions\":[[\"src/clean_cfapi_directory_path_plan.hpp\",\"header\"]],"),
        (b"[\"src/clean_cfapi_detach_evidence.hpp\",\"header\",\"100644\"],", b"[\"src/clean_cfapi_detach_evidence.hpp\",\"header\",\"100644\"],[\"src/clean_cfapi_directory_path_plan.hpp\",\"header\",\"100644\"],"),
        (b"[\"src/clean_cfapi_detach_evidence.hpp\",\"header\",\"100644\",\"current-native-body\"],", b"[\"src/clean_cfapi_detach_evidence.hpp\",\"header\",\"100644\",\"current-native-body\"],[\"src/clean_cfapi_directory_path_plan.hpp\",\"header\",\"100644\",\"current-native-body\"],"),
        (b"flitz-fs-clang-l0-material-enrollment-v61", b"flitz-fs-clang-l0-material-enrollment-v62"),)
    payload_changes = {'tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py': ((16284, 'ae64739d3854dc47ff9de12f34ef1798986a9e3da44e95096f80ffb43d14ed22', '10c6d6645230408e2c2cbc777dbde02eaa23b3d4'), (16284, '51f353150613949476c1d2cfc371d871d8a805e41220fa4f505d37e41afbdf41', '349672d6d2d6eff2a88b99abaccbed9449b5f9fe'), ((b'(168828, "1253f1b9d84992870d4eab2521d169eb438b25c072f3f1b88627b32de0128e55", "9f046e849f5882fdff628687106f6a538c513b34")', b'(170860, "79f0020204363e69fe226e5f54d4b17d02ebc075b0ad49937fa4cae00bf23fa1", "7957454dfaaadc6ef84fb3d796fd747bc9dbea5e")'), (b'(128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990", "01761c3ee17242d37461888706334731a5851160")', b'(130335, "4c5acab017fbaa3fd2edba8563426b7156d3ae1a2d1131b52fc9999dd09d87e8", "b2d85a870d8dfdbc7dd7890ad98135e45edcb17b")'), (b'(32744, "f98e2c1ab2d1ebd65ca1b88d4a4336567721e70001968e0b85b0b0a4dd32f1e8", "355d95d483084d13024d61236138e96524c29eb6")', b'(33127, "6515d0c33c7b61a1708bafc85daea8149c116f6e0ab4e2880d5eba9e8dfa2f6c", "e5dc574d1d3472975ab7969bf1ee2f6e8f673de6")'), (b'(123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5")', b'(123667, "fcb739b0cc3de49b8a592702393789cb3a50170d0fd53f6c0254d35cbcb020e6", "d64f7a82371d79d774abb00f3e1533e72ace6be1")'), (b'\n    "tools/ci/clang_known_calibration.py": (47348, "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8", "65d2727d04adc754f094406bc3ba6d195fe9ecbe"),\n', b'\n    "tools/ci/clang_known_calibration.py": (47348, "a065f8f18731ccfd96f6428058f96759eb384fe84bffc03d8bee56208c15498c", "f2ba86f4ac9187316d3c66f817029d273082766a"),\n'), (b'\n    "tools/ci/clang_fs_l0_configure.py": (37901, "682daf007777b14a7f3d42ff0af0423f74d8e86803c07c76b987b9c1df589092", "48aec691cc9512c7773e75f62ccee04ee2502dd7"),\n', b'\n    "tools/ci/clang_fs_l0_configure.py": (37901, "20d11e4ff0898831fd2efb34901c635f62d423c35ca4c0f8603f6aec310e0e03", "a38e3d9067ef3a3e92894cae3bbf4971c2976dca"),\n'), (b'\n    "tools/ci/clang_fs_l0_analyzer.py": (78110, "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b", "f6afc50c0c5a8b123640b26e829017122301b4a4"),\n', b'\n    "tools/ci/clang_fs_l0_analyzer.py": (78110, "024b50fda568782a81ea82b0a3c8757e5682c83d43abcfbec46bb1c844f6e2eb", "1445dcb8142c570fcc1045786bb58212ec020d52"),\n'), (b'\n    "tools/ci/flitz_selected_sarif.py": (39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69", "0211ec9779d6984f4e64872d9300ee92195ba375"),\n', b'\n    "tools/ci/flitz_selected_sarif.py": (39939, "4afe7664abd9398da18cb4a7133b3cb44138bb9804ead2dc64648cf1fdb6c00a", "c7b5eb416fbe82478291a0b46cce5d08349694d2"),\n'))), 'tools/ci/clang_fs_l0_manual_selected_receipt_payload.py': ((7991, 'f8af912b56a962ec1b21303d6e71c5acc84df153806c5ad05ef80ffe34a7c784', 'b959d403f9e90b280ce792eabb5d9d3315dfef44'), (7991, '7329c87f9d0e13362643b748270137d87e37e5ec4c2cee08aba29a4a72d2f5c7', '86bf0717234b76d342eabbe18b7ca6370a3cfadd'), ((b'(168828, "1253f1b9d84992870d4eab2521d169eb438b25c072f3f1b88627b32de0128e55", "9f046e849f5882fdff628687106f6a538c513b34")', b'(170860, "79f0020204363e69fe226e5f54d4b17d02ebc075b0ad49937fa4cae00bf23fa1", "7957454dfaaadc6ef84fb3d796fd747bc9dbea5e")'), (b'(128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990", "01761c3ee17242d37461888706334731a5851160")', b'(130335, "4c5acab017fbaa3fd2edba8563426b7156d3ae1a2d1131b52fc9999dd09d87e8", "b2d85a870d8dfdbc7dd7890ad98135e45edcb17b")'), (b'(32744, "f98e2c1ab2d1ebd65ca1b88d4a4336567721e70001968e0b85b0b0a4dd32f1e8", "355d95d483084d13024d61236138e96524c29eb6")', b'(33127, "6515d0c33c7b61a1708bafc85daea8149c116f6e0ab4e2880d5eba9e8dfa2f6c", "e5dc574d1d3472975ab7969bf1ee2f6e8f673de6")'), (b'(123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5")', b'(123667, "fcb739b0cc3de49b8a592702393789cb3a50170d0fd53f6c0254d35cbcb020e6", "d64f7a82371d79d774abb00f3e1533e72ace6be1")'), (b'\n    "tools/ci/clang_fs_l0_analyzer.py": (78110, "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b", "f6afc50c0c5a8b123640b26e829017122301b4a4"),\n', b'\n    "tools/ci/clang_fs_l0_analyzer.py": (78110, "024b50fda568782a81ea82b0a3c8757e5682c83d43abcfbec46bb1c844f6e2eb", "1445dcb8142c570fcc1045786bb58212ec020d52"),\n'), (b'\n    "tools/ci/flitz_selected_sarif.py": (39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69", "0211ec9779d6984f4e64872d9300ee92195ba375"),\n', b'\n    "tools/ci/flitz_selected_sarif.py": (39939, "4afe7664abd9398da18cb4a7133b3cb44138bb9804ead2dc64648cf1fdb6c00a", "c7b5eb416fbe82478291a0b46cce5d08349694d2"),\n')))}

    def scalar(body):
        need(type(body) is bytes)
        return (len(body), hashlib.sha256(body).hexdigest(),
                hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                             usedforsecurity=False).hexdigest())

    def invert(body, expected, changes, prior):
        need(scalar(body) == expected)
        result = body
        for older, newer in reversed(changes):
            need(result.count(newer) == 1)
            result = result.replace(newer, older, 1)
        need(scalar(result) == prior)
        check = result
        for older, newer in changes:
            need(check.count(older) == 1)
            check = check.replace(older, newer, 1)
        need(check == body)
        return result

    def line(path, pin):
        return ('            "%s": (%d, "%s", "%s"),\n' % (path, *pin)).encode("ascii")

    live_gate_pin = (281230, 'bb68c4f2ba0bd71b26ce731e48cb0309e1f5108ca34d38bc7393534d947cf9db', '9e80cd87d436073382feaee88d5fad8025eb9b9a') if prior_fixture else scalar(Path(__file__).read_bytes())
    transitions = wf_changes + ((line("tools/ci/test_clang_public_push_gate.py", old_gate_pin),
                                 line("tools/ci/test_clang_public_push_gate.py", live_gate_pin)),)

    def verified(live, source, payloads):
        need(type(live) is bytes and type(source) is dict and set(source) == {"enrollment", "roles", "pins"}
             and type(source["roles"]) is type(source["pins"]) is dict
             and set(source["roles"]) == set(source["pins"]) == expected_roles
             and source["pins"][header] == header_pin and scalar(source["roles"][header]) == header_pin
             and source["pins"][selected] == selected_test_pin)
        prior_enrollment = invert(source["enrollment"], enrollment_pin, enrollment_changes, old_enrollment_pin)
        prior_test = invert(source["roles"][selected], selected_test_pin, test_changes, old_test_pin)
        need(type(payloads) is dict and set(payloads) == set(payload_changes) |
             {"tools/ci/clang_fs_l0_v29_merge_receipt_payload.py"})
        prior_payloads = dict(payloads)
        for path, (old_pin, new_pin, changes) in payload_changes.items():
            prior_payloads[path] = invert(payloads[path], new_pin, changes, old_pin)
        # Reviewed sequential offsets disambiguate identical nested
        # material pin lines at different indentation depths.
        offsets = (22086, 25283, 25476, 26561, 26731, 26906, 28503, 28672, 27643, 27990, 33729, 36959, 37309, 43688, 45229, 45357, 45490, 46833, 48782, 65764, 71235, 31155, 42808, 55189, 56465, 29023, 51044, 50241, 58368, 50368, 42938, 48781, 25282, 65763, 25475, 71234, 25852)
        need(len(offsets) == len(transitions))
        result = live
        for i, (older, newer) in reversed(tuple(zip(offsets, transitions))):
            need(result[i:i+len(newer)] == newer)
            result = result[:i] + older + result[i+len(newer):]
        need(scalar(result) == old_workflow_pin)
        check = result
        for i, (older, newer) in zip(offsets, transitions):
            need(check[i:i+len(older)] == older)
            check = check[:i] + newer + check[i+len(older):]
        need(check == live)
        roles = {p: b for p, b in source["roles"].items() if p != header}
        pins = {p: v for p, v in source["pins"].items() if p != header}
        roles[selected] = prior_test
        pins[selected] = old_test_pin
        return result, {"enrollment": prior_enrollment, "roles": roles, "pins": pins}, prior_payloads

    previous, old_inputs, old_payloads = verified(raw, inputs, projections)
    changed_roles = {**inputs["roles"], header: inputs["roles"][header] + b"x"}
    changed_pins = {**inputs["pins"], selected: old_test_pin}
    missing_roles = {p: b for p, b in inputs["roles"].items() if p != header}
    missing_pins = {p: v for p, v in inputs["pins"].items() if p != header}
    wrong_payload = {**projections, "tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py": projections["tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py"] + b"x"}
    cases = ((raw, {**inputs, "roles": changed_roles}, projections),
             (raw, {**inputs, "pins": changed_pins}, projections),
             (raw, {**inputs, "roles": missing_roles, "pins": missing_pins}, projections),
             (raw, {**inputs, "enrollment": inputs["enrollment"] + b"x"}, projections),
             (raw, inputs, wrong_payload),
             (raw.replace(transitions[0][1], transitions[0][0], 1), inputs, projections),
             (raw.replace(transitions[-1][1], transitions[-1][1] + transitions[-1][1], 1), inputs, projections),
             (raw, {**inputs, "roles": {**inputs["roles"], selected: inputs["roles"][selected] + b"x"}}, projections))
    cases += ((raw, inputs, {**projections, "tools/ci/clang_fs_l0_manual_selected_receipt_payload.py":
                            projections["tools/ci/clang_fs_l0_manual_selected_receipt_payload.py"] + b"x"}),
              (raw.replace(transitions[21][1], transitions[21][0], 1),
               inputs, projections))
    refused = 0
    for candidate, source, payloads in cases:
        try:
            verified(candidate, source, payloads)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 10)
    print("CLANG_FS_V63_DIRECTORY_PATH_SOURCE_INVERSE_SYNTHETIC positives=1 refused=10 current=YES historical_v62=EXACT scanner=NO")
    return previous, old_inputs, old_payloads


def v62_post_unregister_continuity_inverse(raw, inputs, projections, *, prior_fixture=False):
    """Admit current test continuity additions, then reconstruct exact frozen v61 source."""
    selected_path = 'tests/test_clean_cfapi_detach_evidence.cpp'
    old_test_pin = (17297, '51f7c536b17938a2e3b9f21310f4ce24fb293d652754b470bf7720288f1fc163', '2f624ddf72118177188b0e44fcbb72c1e757cb1a')
    selected_test_pin = (18875, '3a387141f28a3b693b6be1074cbba1396dfe437f0f46a70a0305e1dd50f8c37e', '731526e082710c3e7fcefef52bc20fcaad76b2a4')
    old_gate_pin = (244559, '4e92995c785c4f2366e3fcc3b2596903754685f1b0a744a28fa85eb8102a89d8', 'c33d512841a5612e02b0698495fbbe1fe5765c33')
    old_workflow_pin = (150116, '4572ef4726ced7192019b466a107463b2d5f841d41c5b562cb4779627ed60edb', '74fc93a2e09a6d3e0c8e6ecce69c7100de09ab11')
    old_span = b'    rows=f.survivor;rows[0].kind=de::ViewKind::placeholder;\n    no(de::after_unregister(a,before,after,f.snap(rows,unregistered),detach,de::UnregisterResult::known_success),de::Reason::view);\n'
    selected_span = b'    rows=f.survivor;rows[0].kind=de::ViewKind::placeholder;\n    no(de::after_unregister(a,before,after,f.snap(rows,unregistered),detach,de::UnregisterResult::known_success),de::Reason::view);\n    // A surviving plain view and matching hashes are insufficient if the\n    // external durable object or export owner relationship changed after\n    // disconnect. Each replacement is otherwise independently admissible:\n    // same volume, fresh nonalias ID, same bytes and generation.\n    std::size_t changed_index=0;\n    while(changed_index<f.survivor.size()&&f.survivor[changed_index].extent==0)++changed_index;\n    require(changed_index<f.survivor.size(),"DETACH_CONTINUITY_NONEMPTY");\n    const auto refuses_survivor_substitution=[&](const Rows& candidate){\n        const auto snapshot=f.snap(candidate,unregistered);\n        std::uint64_t bytes{};\n        require(de::base(a,snapshot,unregistered,true,bytes)==de::Reason::none&&bytes==4114ULL,\n            "DETACH_CONTINUITY_BASE");\n        require(de::complete_export(a,snapshot,de::ViewProof::fresh_full)==de::Reason::none,\n            "DETACH_CONTINUITY_EXPORT");\n        require(de::directory_evidence(a,snapshot,de::DirectoryProof::ordinary_survivors)==de::Reason::none,\n            "DETACH_CONTINUITY_DIRECTORY");\n        no(de::after_unregister(a,before,after,snapshot,detach,de::UnregisterResult::known_success),\n            de::Reason::continuity);\n    };\n    rows=f.survivor;rows[changed_index].export_copy=native(3,44U);\n    refuses_survivor_substitution(rows);\n    rows=f.survivor;rows[changed_index].backing_object=native(2,45U);\n    refuses_survivor_substitution(rows);\n    result(de::after_unregister(a,before,after,end,detach,de::UnregisterResult::known_success),\n        de::State::survivor_relation);\n'

    def scalar(body):
        return (len(body), hashlib.sha256(body).hexdigest(),
                hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                             usedforsecurity=False).hexdigest())

    def line(path, pin):
        return ('            "%s": (%d, "%s", "%s"),\n' % (path, *pin)).encode("ascii")

    live_gate_pin = (250987, "fe564d5c485af0d5082bb3cd1280091f63e42da118ae2e867b927054c5d83b48", "772be41c2bba9adb4615cd1167fe16a15ae0017d") if prior_fixture else scalar(Path(__file__).read_bytes())
    transitions = ((line(selected_path, old_test_pin), line(selected_path, selected_test_pin)),
                   (line("tools/ci/test_clang_public_push_gate.py", old_gate_pin),
                    line("tools/ci/test_clang_public_push_gate.py", live_gate_pin)))

    def verified(live, source):
        need(type(live) is bytes and type(source) is dict and set(source) == {"enrollment", "roles", "pins"}
             and type(source["roles"]) is type(source["pins"]) is dict
             and selected_path in source["roles"] and selected_path in source["pins"])
        body = source["roles"][selected_path]
        need(type(body) is bytes and source["pins"][selected_path] == selected_test_pin
             and scalar(body) == selected_test_pin and body.count(selected_span) == 1)
        previous_body = body.replace(selected_span, old_span, 1)
        need(scalar(previous_body) == old_test_pin and previous_body.count(old_span) == 1
             and previous_body.replace(old_span, selected_span, 1) == body)
        previous = live
        for older, newer in reversed(transitions):
            need(previous.count(newer) == 1)
            previous = previous.replace(newer, older, 1)
        need(scalar(previous) == old_workflow_pin)
        check = previous
        for older, newer in transitions:
            need(check.count(older) == 1)
            check = check.replace(older, newer, 1)
        need(check == live)
        old_inputs = {"enrollment": source["enrollment"], "roles": {**source["roles"], selected_path: previous_body},
                      "pins": {**source["pins"], selected_path: old_test_pin}}
        return previous, old_inputs

    previous, old_inputs = verified(raw, inputs)
    wrong_pins = {**inputs["pins"], selected_path: old_test_pin}
    wrong_roles = {**inputs["roles"], selected_path: inputs["roles"][selected_path] + b"x"}
    missing_roles = {p: b for p, b in inputs["roles"].items() if p != selected_path}
    cases = ((raw, {**inputs, "pins": wrong_pins}), (raw, {**inputs, "roles": wrong_roles}),
             (raw, {**inputs, "roles": missing_roles}),
             (raw.replace(transitions[0][1], transitions[0][0], 1), inputs),
             (raw.replace(transitions[1][1], transitions[1][1] + transitions[1][1], 1), inputs))
    refused = 0
    for candidate, source in cases:
        try:
            verified(candidate, source)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 5)
    print("CLANG_FS_V62_CONTINUITY_SOURCE_INVERSE_SYNTHETIC positives=1 refused=5 current=YES historical_v61=EXACT scanner=NO")
    return previous, old_inputs, projections


def v61_current_workflow_inverse(raw, inputs, projections, *, prior_fixture=False):
    """Prove exact v61 fixture and invert to the frozen v60 source."""
    need(type(prior_fixture) is bool)
    v61_sparse_material_controls(raw, inputs)
    if prior_fixture:
        live_pin = b'            "tools/ci/test_clang_public_push_gate.py": (244559, "4e92995c785c4f2366e3fcc3b2596903754685f1b0a744a28fa85eb8102a89d8", "c33d512841a5612e02b0698495fbbe1fe5765c33"),\n'
    else:
        own = Path(__file__).read_bytes()
        native = hashlib.sha1(b"blob " + str(len(own)).encode("ascii") + b"\0" + own,
                              usedforsecurity=False).hexdigest()
        live_pin = ('            "tools/ci/test_clang_public_push_gate.py": (%d, "%s", "%s"),\n'
                    % (len(own), hashlib.sha256(own).hexdigest(), native)).encode("ascii")
    wf_changes = ((b'(78110, "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e")', b'(78110, "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b")', 1), (b'len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e"', b'len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b"', 1), (b'len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "54a6992406f874c110a417899d12d957549ad5be672d051bae63c578ceeb7701"', b'len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "682daf007777b14a7f3d42ff0af0423f74d8e86803c07c76b987b9c1df589092"', 1), (b'(127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2", "b72fae69712602c15317e9976584e3b4a13120af")', b'(128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990", "01761c3ee17242d37461888706334731a5851160")', 1), (b'(127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2")', b'(128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990")', 2), (b'(32379, "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a", "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe")', b'(32744, "f98e2c1ab2d1ebd65ca1b88d4a4336567721e70001968e0b85b0b0a4dd32f1e8", "355d95d483084d13024d61236138e96524c29eb6")', 1), (b'(122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507")', b'(123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5")', 1), (b'(122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636")', b'(123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716")', 1), (b'(166699, "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765", "e6ac3903aedd03f2663e89851d0735f793f41ba3")', b'(168828, "1253f1b9d84992870d4eab2521d169eb438b25c072f3f1b88627b32de0128e55", "9f046e849f5882fdff628687106f6a538c513b34")', 1), (b'(47348, "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8", "b298e65d65520118a0f53b8cae1d6c8e9b856996")', b'(47348, "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8", "65d2727d04adc754f094406bc3ba6d195fe9ecbe")', 1), (b'(47348, "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8")', b'(47348, "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8")', 1), (b'len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8"', b'len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8"', 1), (b'(39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7", "40a7adc72f7dd15bc6dddbd985683f9847ef886b")', b'(39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69", "0211ec9779d6984f4e64872d9300ee92195ba375")', 1), (b'(39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7")', b'(39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69")', 1), (b'(44395, "7ed8f2671632412a72ceb5ca5956f4ef1a10b89f0a94277823ab1a2692a2e08e")', b'(44395, "626f2681e2268f43bbd87b86261f00b506d62c815f06112864ab65cf348ba70c")', 1), (b'len(raw) == 1036551 and hashlib.sha256(raw).hexdigest() == "7099ebc604449e259484ad522b371e29d83442c51cdcb91b1eaca7ec308339c2"', b'len(raw) == 1037938 and hashlib.sha256(raw).hexdigest() == "4f13b656b6341c98e9a6bff8bff9256869386595815806b9f336923fad2a479e"', 1), (b'(23475, "b3b78138277abfb4b1ae89d4f9873b9c86a612f52fa09c42b93d539e15ab7d1a")', b'(23475, "f14b9570206c51d99dc7a0dc19d2ad313c6af339572995d460e72c29f2bde902")', 1), (b'(383482, "6882a53455ed822d34f15c3dd5dfb2fe5f998571af2dae8748745ca5b4c7f174", "a4776501025bfd0ca25ebf54d6c8c358e337f91b")', b'(389517, "217cabc239ab883eaad50dadeee516cfdf7f23a78b3388c247ea907c5c40761c", "1090e9163547fb43a6d797dc0246486cad38533e")', 1), (b'(383482, "6882a53455ed822d34f15c3dd5dfb2fe5f998571af2dae8748745ca5b4c7f174")', b'(389517, "217cabc239ab883eaad50dadeee516cfdf7f23a78b3388c247ea907c5c40761c")', 1), (b'(16284, "542b90030b2f07198295dda7423a5a1536972fb3d31f2aaf1c8defaa0c07764d", "65a296ebf1e38dfe448b759b8d7a458c49ae6a10")', b'(16284, "ae64739d3854dc47ff9de12f34ef1798986a9e3da44e95096f80ffb43d14ed22", "10c6d6645230408e2c2cbc777dbde02eaa23b3d4")', 1), (b"(16284, '542b90030b2f07198295dda7423a5a1536972fb3d31f2aaf1c8defaa0c07764d', '65a296ebf1e38dfe448b759b8d7a458c49ae6a10')", b"(16284, 'ae64739d3854dc47ff9de12f34ef1798986a9e3da44e95096f80ffb43d14ed22', '10c6d6645230408e2c2cbc777dbde02eaa23b3d4')", 1), (b'(7991, "0005a69e87a1e2f946920ba479e00e4a891adfbd18f80700fdee7ef19204478f", "a2dcb03d45a42219915a486f6724db9e96e8c514")', b'(7991, "f8af912b56a962ec1b21303d6e71c5acc84df153806c5ad05ef80ffe34a7c784", "b959d403f9e90b280ce792eabb5d9d3315dfef44")', 1), (b"(7991, '0005a69e87a1e2f946920ba479e00e4a891adfbd18f80700fdee7ef19204478f', 'a2dcb03d45a42219915a486f6724db9e96e8c514')", b"(7991, 'f8af912b56a962ec1b21303d6e71c5acc84df153806c5ad05ef80ffe34a7c784', 'b959d403f9e90b280ce792eabb5d9d3315dfef44')", 1), (b'            "clean_product/p2_clean_native_ui_controller_tests.cpp": (10600, "9fea0f40f9e3c8e77ffdc4a5bf339e5ee1805e7e6f940a7483c11e2ea1afa1ab", "c49765daf351df737067d16078aacb9e6b345ab9"),\n            "tests/coverage_clean_portable/CMakeLists.txt": (5334, "5beeb2f5697fd91f4746d1e6b029ecf322369a05d69dac27ebde5dd086d6e2aa", "2d7c75be6c8558bbe2bc667485e26d2f561f01d2"),\n', b'            "clean_product/p2_clean_native_ui_controller_tests.cpp": (10600, "9fea0f40f9e3c8e77ffdc4a5bf339e5ee1805e7e6f940a7483c11e2ea1afa1ab", "c49765daf351df737067d16078aacb9e6b345ab9"),\n            "tests/coverage_clean_portable/CMakeLists.txt": (5564, "e86ca0cafec6c702e84c99ce51881ed13db440f6b54d2ad2ea4545bf12f35290", "a14fc1a355500737c269f95086a0e176f30f9421"),\n', 1), (b'            /src/\n', b'            /src/\n            /src/clean_cfapi_detach_evidence.hpp\n', 1), (b'            /tests/coverage_clean_portable/CMakeLists.txt\n', b'            /tests/coverage_clean_portable/CMakeLists.txt\n            /tests/test_clean_cfapi_detach_evidence.cpp\n', 1), (b'            "tests/coverage_clean_portable/CMakeLists.txt": (5564, "e86ca0cafec6c702e84c99ce51881ed13db440f6b54d2ad2ea4545bf12f35290", "a14fc1a355500737c269f95086a0e176f30f9421"),\n', b'            "tests/coverage_clean_portable/CMakeLists.txt": (5564, "e86ca0cafec6c702e84c99ce51881ed13db440f6b54d2ad2ea4545bf12f35290", "a14fc1a355500737c269f95086a0e176f30f9421"),\n            "src/clean_cfapi_detach_evidence.hpp": (17527, "6f24265b36da21890f08fb49a5c627e7e0c7c9478a410bb91cb6268dfeeda6b2", "f8c4d02f8d1f190b87e449c9706d8ffc4ce55ff4"),\n            "tests/test_clean_cfapi_detach_evidence.cpp": (17297, "51f7c536b17938a2e3b9f21310f4ce24fb293d652754b470bf7720288f1fc163", "2f624ddf72118177188b0e44fcbb72c1e757cb1a"),\n', 1), (b'              "tests/coverage_clean_portable/CMakeLists.txt")\n', b'              "tests/coverage_clean_portable/CMakeLists.txt",\n              "src/clean_cfapi_detach_evidence.hpp",\n              "tests/test_clean_cfapi_detach_evidence.cpp")\n', 1), (b'          # live dispatch below still owns the complete current v60 material body.\n', b'          # live dispatch below still owns the complete current v61 material body.\n', 1), (b'          fixture.STATIC = fixture_material.historical_v58_from_live(\n              fixture_material.historical_v59_from_live(bodies[enrollment]))\n', b'          fixture.STATIC = fixture_material.historical_v58_from_live(\n              fixture_material.historical_v59_from_live(\n                  fixture_material.historical_v60_from_live(bodies[enrollment])))\n', 1), (b'          fixture.CURRENT_STATIC = bodies[enrollment]\n          fixture.LIVE_STATIC = fixture.historical_v59_from_live(fixture.CURRENT_STATIC)\n', b'          fixture.V61_STATIC = bodies[enrollment]\n          fixture.CURRENT_STATIC = fixture.historical_v60_from_live(fixture.V61_STATIC)\n          fixture.LIVE_STATIC = fixture.historical_v59_from_live(fixture.CURRENT_STATIC)\n', 1)) + ((b'            "tools/ci/test_clang_public_push_gate.py": (221674, "6ba2878250e3f9653c247426b2734b759385607b23cb701caaca7f98b941376c", "7afb439e7c5f9ab29756153588c75667eeca7b40"),\n', live_pin, 1),)
    payload_changes = {'tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py': ((b'(78110, "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e", "46ad5ba047950de2967caddc6c8019881a95a2f9")', b'(78110, "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b", "f6afc50c0c5a8b123640b26e829017122301b4a4")', 1), (b'(37901, "54a6992406f874c110a417899d12d957549ad5be672d051bae63c578ceeb7701", "bd9b51057793885fd8aef0481ac2db5fd176f3e1")', b'(37901, "682daf007777b14a7f3d42ff0af0423f74d8e86803c07c76b987b9c1df589092", "48aec691cc9512c7773e75f62ccee04ee2502dd7")', 1), (b'(127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2", "b72fae69712602c15317e9976584e3b4a13120af")', b'(128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990", "01761c3ee17242d37461888706334731a5851160")', 1), (b'(32379, "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a", "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe")', b'(32744, "f98e2c1ab2d1ebd65ca1b88d4a4336567721e70001968e0b85b0b0a4dd32f1e8", "355d95d483084d13024d61236138e96524c29eb6")', 1), (b'(122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507")', b'(123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5")', 1), (b'(166699, "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765", "e6ac3903aedd03f2663e89851d0735f793f41ba3")', b'(168828, "1253f1b9d84992870d4eab2521d169eb438b25c072f3f1b88627b32de0128e55", "9f046e849f5882fdff628687106f6a538c513b34")', 1), (b'(47348, "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8", "b298e65d65520118a0f53b8cae1d6c8e9b856996")', b'(47348, "b8d1251140b40251a30c04e8b88fc80b14c1585f80431df7beb87a6709cee2d8", "65d2727d04adc754f094406bc3ba6d195fe9ecbe")', 1), (b'(39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7", "40a7adc72f7dd15bc6dddbd985683f9847ef886b")', b'(39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69", "0211ec9779d6984f4e64872d9300ee92195ba375")', 1)), 'tools/ci/clang_fs_l0_manual_selected_receipt_payload.py': ((b'(78110, "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e", "46ad5ba047950de2967caddc6c8019881a95a2f9")', b'(78110, "49a64c2206da199e84ff7fd40c3c7d4d46c25dd97dc4e4dd9af19c2935ffb04b", "f6afc50c0c5a8b123640b26e829017122301b4a4")', 1), (b'(127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2", "b72fae69712602c15317e9976584e3b4a13120af")', b'(128701, "5dc35adaf73635bf4aa9d274a3cb2c98d8b7ccfb6037c7f8c8d868dc062aa990", "01761c3ee17242d37461888706334731a5851160")', 1), (b'(32379, "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a", "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe")', b'(32744, "f98e2c1ab2d1ebd65ca1b88d4a4336567721e70001968e0b85b0b0a4dd32f1e8", "355d95d483084d13024d61236138e96524c29eb6")', 1), (b'(122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507")', b'(123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5")', 1), (b'(166699, "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765", "e6ac3903aedd03f2663e89851d0735f793f41ba3")', b'(168828, "1253f1b9d84992870d4eab2521d169eb438b25c072f3f1b88627b32de0128e55", "9f046e849f5882fdff628687106f6a538c513b34")', 1), (b'(39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7", "40a7adc72f7dd15bc6dddbd985683f9847ef886b")', b'(39939, "af2859e30b177e075ad02b5168bfbdc2fb28cac55f7b0cf82a00a49f4f105e69", "0211ec9779d6984f4e64872d9300ee92195ba375")', 1))}
    old_payload_pins = {'tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py': [16284, '542b90030b2f07198295dda7423a5a1536972fb3d31f2aaf1c8defaa0c07764d', '65a296ebf1e38dfe448b759b8d7a458c49ae6a10'], 'tools/ci/clang_fs_l0_manual_selected_receipt_payload.py': [7991, '0005a69e87a1e2f946920ba479e00e4a891adfbd18f80700fdee7ef19204478f', 'a2dcb03d45a42219915a486f6724db9e96e8c514']}
    new_payload_pins = {'tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py': [16284, 'ae64739d3854dc47ff9de12f34ef1798986a9e3da44e95096f80ffb43d14ed22', '10c6d6645230408e2c2cbc777dbde02eaa23b3d4'], 'tools/ci/clang_fs_l0_manual_selected_receipt_payload.py': [7991, 'f8af912b56a962ec1b21303d6e71c5acc84df153806c5ad05ef80ffe34a7c784', 'b959d403f9e90b280ce792eabb5d9d3315dfef44']}
    old_wf_pin = [149401, '7b0d9766bb8e3f6d5ad50b074a611129cd511d841b0b0db11997cb37bf3242dc', 'dc16013b697a74d9afbb8dd4a54e0da6bc1a0bd0']

    def scalar(body):
        return [len(body), hashlib.sha256(body).hexdigest(),
                hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                             usedforsecurity=False).hexdigest()]

    def inverse(selected, changes):
        original = selected
        for older, newer, copies in reversed(changes):
            need(selected.count(newer) == copies)
            selected = selected.replace(newer, older)
        check = selected
        for older, newer, copies in changes:
            need(check.count(older) == copies)
            check = check.replace(older, newer)
        need(check == original)
        return selected

    previous = inverse(raw, wf_changes)
    need(scalar(previous) == old_wf_pin)
    old_projections = dict(projections)
    for path, steps in payload_changes.items():
        need(scalar(projections[path]) == new_payload_pins[path])
        old_projections[path] = inverse(projections[path], steps)
        need(scalar(old_projections[path]) == old_payload_pins[path])
    doc = json.loads(inputs["enrollment"])
    roles = [['src/clean_cfapi_detach_evidence.hpp', 'header'], ['tests/test_clean_cfapi_detach_evidence.cpp', 'potential-TU']]
    need(doc["schema"] == "flitz-fs-clang-l0-material-enrollment-v61" and doc["configuration"].pop("clean_cfapi_detach_evidence_r0a_additions") == roles)
    doc["schema"] = "flitz-fs-clang-l0-material-enrollment-v60"
    paths = {path for path, _ in roles}
    for ledger in ("material", "conventional"):
        doc[ledger] = [row for row in doc[ledger] if row[0] not in paths]
    prior_enrollment = (json.dumps(doc, sort_keys=True, separators=(",", ":")) + "\n").encode()
    need(scalar(prior_enrollment) == [122960, '3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636', '2211cdd3436ae8bbf29b1215489e7493d0876507'])
    cmake = inputs["roles"]["tests/coverage_clean_portable/CMakeLists.txt"]
    suffix = b'\n# Portable multi-file/directory detach evidence model only; no Cloud Files API or mount.\nflitz_clean_qa_case(flitzfs_clean_cfapi_detach_evidence\n  clean_cfapi_detach_evidence\n  "tests/test_clean_cfapi_detach_evidence.cpp" FALSE)\n'
    need(cmake.endswith(suffix) and cmake.count(suffix) == 1)
    prior_cmake = cmake[:-len(suffix)]
    need(scalar(prior_cmake) == [5334, '5beeb2f5697fd91f4746d1e6b029ecf322369a05d69dac27ebde5dd086d6e2aa', '2d7c75be6c8558bbe2bc667485e26d2f561f01d2'])
    role_map = {name: body for name, body in inputs["roles"].items() if name not in paths}
    role_map["tests/coverage_clean_portable/CMakeLists.txt"] = prior_cmake
    pin_map = {name: value for name, value in inputs["pins"].items() if name not in paths}
    pin_map["tests/coverage_clean_portable/CMakeLists.txt"] = (5334, '5beeb2f5697fd91f4746d1e6b029ecf322369a05d69dac27ebde5dd086d6e2aa', '2d7c75be6c8558bbe2bc667485e26d2f561f01d2')
    old_inputs = {"enrollment": prior_enrollment, "roles": role_map, "pins": pin_map}
    # Every exact v61 workflow edit is a separately meaningful frozen-wire refusal.
    for _old, newest, _copies in wf_changes:
        mutated = raw.replace(newest, newest + b"# invented mutation", 1)
        need(mutated != raw)
        try:
            need(scalar(inverse(mutated, wf_changes)) == old_wf_pin)
        except AssertionError:
            pass
        else:
            need(False)
    print("CLANG_FS_V61_WORKFLOW_INVERSE_SYNTHETIC current="+("NO" if prior_fixture else "YES")+" historical_v60=EXACT payloads=2 scanner=NO")
    return previous, old_inputs, old_projections


def v60_current_workflow_inverse(raw, inputs, projections, *, prior_fixture=False):
    """Check current source and invert only the exact reviewed v60 deltas for historical pure fixtures."""
    v60_sparse_material_controls(raw, inputs)
    own = Path(__file__).read_bytes()
    native = hashlib.sha1(b"blob " + str(len(own)).encode("ascii") + b"\0" + own,
                          usedforsecurity=False).hexdigest()
    live_pin = ('            "tools/ci/test_clang_public_push_gate.py": (%d, "%s", "%s"),\n'
                % (len(own), hashlib.sha256(own).hexdigest(), native)).encode("ascii")
    wf_changes = ((b'(78110, "22eda1db1599bf6247eb90daaf6ca87608a22423e18ce83f0d696eb85ff690d6")', b'(78110, "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e")', 1), (b'len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "22eda1db1599bf6247eb90daaf6ca87608a22423e18ce83f0d696eb85ff690d6"', b'len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e"', 1), (b'len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "fe37dfefe052dbea2fef8bc5c961464e6e668c212a4619258c16197b83d59eeb"', b'len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "54a6992406f874c110a417899d12d957549ad5be672d051bae63c578ceeb7701"', 1), (b'(125422, "2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c", "32b125c550e93dba95705783f9276f763e3df3c0")', b'(127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2", "b72fae69712602c15317e9976584e3b4a13120af")', 1), (b'(125422, "2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c")', b'(127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2")', 2), (b'(32005, "ed20d9a6c4d0781a1654adc215c5c3391f75f9abdc082f465aab0151ce42fb77", "86c47a635ffcc069717878ea4a4fc020e070bff3")', b'(32379, "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a", "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe")', 1), (b'(122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df", "56c9960aa4ea89b3047680f92d6d8f3b0cd24648")', b'(122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507")', 1), (b'(122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df")', b'(122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636")', 1), (b'(164722, "c81c44239e5a07c39109c06dcc0da20a9463eb97c5c9c0283d17168bd3f0c8e8", "a98e1828ca60349e81aeb1c796da5923f79251a7")', b'(166699, "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765", "e6ac3903aedd03f2663e89851d0735f793f41ba3")', 1), (b'(47348, "8a27999e7ecfa5164bb74258c5654e303f723b6abc55d951562438add57a5f29", "3ee3b15f6e49aeaca248a6973c865e56ecf76feb")', b'(47348, "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8", "b298e65d65520118a0f53b8cae1d6c8e9b856996")', 1), (b'(47348, "8a27999e7ecfa5164bb74258c5654e303f723b6abc55d951562438add57a5f29")', b'(47348, "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8")', 1), (b'len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "8a27999e7ecfa5164bb74258c5654e303f723b6abc55d951562438add57a5f29"', b'len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8"', 1), (b'(39939, "4a456932963fa42be6ae02a7f702d6168947e0cb9f389a952388947c0a807e5b", "2ff327d0353c284f4cfb58b54f054db6b93011eb")', b'(39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7", "40a7adc72f7dd15bc6dddbd985683f9847ef886b")', 1), (b'(39939, "4a456932963fa42be6ae02a7f702d6168947e0cb9f389a952388947c0a807e5b")', b'(39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7")', 1), (b'(44395, "672962856cd1344ba5169e160c1c9797507a919b907d57c7a221bc8909590db6")', b'(44395, "7ed8f2671632412a72ceb5ca5956f4ef1a10b89f0a94277823ab1a2692a2e08e")', 1), (b'len(raw) == 1035571 and hashlib.sha256(raw).hexdigest() == "85be18a967f0e0684f5a046a1ed69604928c4f835996f2e43d9658121fb4552d"', b'len(raw) == 1036551 and hashlib.sha256(raw).hexdigest() == "7099ebc604449e259484ad522b371e29d83442c51cdcb91b1eaca7ec308339c2"', 1), (b'(23475, "0ccfdbf80f9b73f4a1a38b2ea78c0cba94055a6693d54d7186e5577dfcf5733c")', b'(23475, "b3b78138277abfb4b1ae89d4f9873b9c86a612f52fa09c42b93d539e15ab7d1a")', 1), (b'(378234, "13c238c4900cf87820e9a3649dee68447dbec1abaa345e0c7bd1671b0301f4e0", "d9970d55a6aca338ab666fd2e2cad27276bb5291")', b'(383482, "6882a53455ed822d34f15c3dd5dfb2fe5f998571af2dae8748745ca5b4c7f174", "a4776501025bfd0ca25ebf54d6c8c358e337f91b")', 1), (b'(378234, "13c238c4900cf87820e9a3649dee68447dbec1abaa345e0c7bd1671b0301f4e0")', b'(383482, "6882a53455ed822d34f15c3dd5dfb2fe5f998571af2dae8748745ca5b4c7f174")', 1), (b'(16284, "3e8d68dc36dd00d2a81bfe4eea8f23417124098cb97b0f0ad2dcba37ccf02075", "8e566de19d13b4d3e70693ef9fbbd8856f2d1ed2")', b'(16284, "542b90030b2f07198295dda7423a5a1536972fb3d31f2aaf1c8defaa0c07764d", "65a296ebf1e38dfe448b759b8d7a458c49ae6a10")', 1), (b"(16284, '3e8d68dc36dd00d2a81bfe4eea8f23417124098cb97b0f0ad2dcba37ccf02075', '8e566de19d13b4d3e70693ef9fbbd8856f2d1ed2')", b"(16284, '542b90030b2f07198295dda7423a5a1536972fb3d31f2aaf1c8defaa0c07764d', '65a296ebf1e38dfe448b759b8d7a458c49ae6a10')", 1), (b'(7991, "b3f919a19365a5bbf3e1409376be4be96ab4fc40a8e734a2d7f33672a0e6cc7e", "6c7451e17a0bdcaa10bb1e61eb3682c4aa34f683")', b'(7991, "0005a69e87a1e2f946920ba479e00e4a891adfbd18f80700fdee7ef19204478f", "a2dcb03d45a42219915a486f6724db9e96e8c514")', 1), (b"(7991, 'b3f919a19365a5bbf3e1409376be4be96ab4fc40a8e734a2d7f33672a0e6cc7e', '6c7451e17a0bdcaa10bb1e61eb3682c4aa34f683')", b"(7991, '0005a69e87a1e2f946920ba479e00e4a891adfbd18f80700fdee7ef19204478f', 'a2dcb03d45a42219915a486f6724db9e96e8c514')", 1), (b'            /tests/\n', b'            /tests/\n            /tests/coverage_clean_portable/CMakeLists.txt\n', 1), (b'            "clean_product/p2_clean_native_ui_controller_tests.cpp": (10600, "9fea0f40f9e3c8e77ffdc4a5bf339e5ee1805e7e6f940a7483c11e2ea1afa1ab", "c49765daf351df737067d16078aacb9e6b345ab9"),\n', b'            "clean_product/p2_clean_native_ui_controller_tests.cpp": (10600, "9fea0f40f9e3c8e77ffdc4a5bf339e5ee1805e7e6f940a7483c11e2ea1afa1ab", "c49765daf351df737067d16078aacb9e6b345ab9"),\n            "tests/coverage_clean_portable/CMakeLists.txt": (5334, "5beeb2f5697fd91f4746d1e6b029ecf322369a05d69dac27ebde5dd086d6e2aa", "2d7c75be6c8558bbe2bc667485e26d2f561f01d2"),\n', 1), (b'              "clean_product/p2_clean_native_ui_controller_tests.cpp")\n', b'              "clean_product/p2_clean_native_ui_controller_tests.cpp",\n              "tests/coverage_clean_portable/CMakeLists.txt")\n', 1), (b'          # live dispatch below still owns the complete current v59 material body.\n', b'          # live dispatch below still owns the complete current v60 material body.\n', 1), (b'          fixture.STATIC = fixture_material.historical_v58_from_live(bodies[enrollment])\n', b'          fixture.STATIC = fixture_material.historical_v58_from_live(\n              fixture_material.historical_v59_from_live(bodies[enrollment]))\n', 1), (b'          fixture.LIVE_STATIC = bodies[enrollment]\n          fixture.REAL_STATIC = fixture.historical_v58_from_live(fixture.LIVE_STATIC)\n', b'          fixture.CURRENT_STATIC = bodies[enrollment]\n          fixture.LIVE_STATIC = fixture.historical_v59_from_live(fixture.CURRENT_STATIC)\n          fixture.REAL_STATIC = fixture.historical_v58_from_live(fixture.LIVE_STATIC)\n', 1)) + ((b'            "tools/ci/test_clang_public_push_gate.py": (201007, "c602abdba9792b1c7158a667efd41393d63c457a755c0478c2322f3e6e3edee2", "5f8f283e58d44e2f575c7baaa0fa8e2a727870e0"),\n', live_pin, 1),)
    if prior_fixture:
        frozen_pin = b'            "tools/ci/test_clang_public_push_gate.py": (221674, "6ba2878250e3f9653c247426b2734b759385607b23cb701caaca7f98b941376c", "7afb439e7c5f9ab29756153588c75667eeca7b40"),\n'
        need(sum(newer == live_pin for _, newer, _ in wf_changes) == 1)
        wf_changes = tuple((older, frozen_pin if newer == live_pin else newer, count)
                           for older, newer, count in wf_changes)
    # The current route test change must invert to the exact v60 frozen workflow fixture.
    wf_changes += ((b'(479535, "95b967be21a06704c71a635457c9b626cb9e81a3889d7fb2a635b3a1c60a2d3e", "cf581b65ab3cde2b80e8257a8cc282b348e40f27")', b'(481898, "0456422bdc26be85b45f2bafb51e027c322f2129aae7d7e06ea2434e40033496", "f2dabc6d5557967c5c6553186376b0673b176a91")', 1),)
    payload_changes = {'tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py': ((b'(78110, "22eda1db1599bf6247eb90daaf6ca87608a22423e18ce83f0d696eb85ff690d6", "7cdb1813d96c3b43068a5970e6e502a5edf24452")', b'(78110, "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e", "46ad5ba047950de2967caddc6c8019881a95a2f9")', 1), (b'(37901, "fe37dfefe052dbea2fef8bc5c961464e6e668c212a4619258c16197b83d59eeb", "7913bcf7eac60ff51a99e3f25e0b295f82252618")', b'(37901, "54a6992406f874c110a417899d12d957549ad5be672d051bae63c578ceeb7701", "bd9b51057793885fd8aef0481ac2db5fd176f3e1")', 1), (b'(125422, "2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c", "32b125c550e93dba95705783f9276f763e3df3c0")', b'(127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2", "b72fae69712602c15317e9976584e3b4a13120af")', 1), (b'(32005, "ed20d9a6c4d0781a1654adc215c5c3391f75f9abdc082f465aab0151ce42fb77", "86c47a635ffcc069717878ea4a4fc020e070bff3")', b'(32379, "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a", "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe")', 1), (b'(122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df", "56c9960aa4ea89b3047680f92d6d8f3b0cd24648")', b'(122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507")', 1), (b'(164722, "c81c44239e5a07c39109c06dcc0da20a9463eb97c5c9c0283d17168bd3f0c8e8", "a98e1828ca60349e81aeb1c796da5923f79251a7")', b'(166699, "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765", "e6ac3903aedd03f2663e89851d0735f793f41ba3")', 1), (b'(47348, "8a27999e7ecfa5164bb74258c5654e303f723b6abc55d951562438add57a5f29", "3ee3b15f6e49aeaca248a6973c865e56ecf76feb")', b'(47348, "90d8217fe7eb42045b160b93820f4f8fc3dc60cbb495fa48a166a2f69ee02dc8", "b298e65d65520118a0f53b8cae1d6c8e9b856996")', 1), (b'(39939, "4a456932963fa42be6ae02a7f702d6168947e0cb9f389a952388947c0a807e5b", "2ff327d0353c284f4cfb58b54f054db6b93011eb")', b'(39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7", "40a7adc72f7dd15bc6dddbd985683f9847ef886b")', 1)), 'tools/ci/clang_fs_l0_manual_selected_receipt_payload.py': ((b'(78110, "22eda1db1599bf6247eb90daaf6ca87608a22423e18ce83f0d696eb85ff690d6", "7cdb1813d96c3b43068a5970e6e502a5edf24452")', b'(78110, "6c65817699e97f17c8efb91ff29358b4176f4bb41cca51eacab936c1ccb27e2e", "46ad5ba047950de2967caddc6c8019881a95a2f9")', 1), (b'(125422, "2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c", "32b125c550e93dba95705783f9276f763e3df3c0")', b'(127009, "4c2c16db9c2ab9e6e9f73eb4be992280875ea3cc6b1e07d38bcdf861da21f4f2", "b72fae69712602c15317e9976584e3b4a13120af")', 1), (b'(32005, "ed20d9a6c4d0781a1654adc215c5c3391f75f9abdc082f465aab0151ce42fb77", "86c47a635ffcc069717878ea4a4fc020e070bff3")', b'(32379, "c4f03ed05492693f6cb95de75dcb06adfdd8bcb9afb0f7874c5318687ea31b5a", "c49bb73e2cf0e817519be5cee64fa50c8f1d8cbe")', 1), (b'(122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df", "56c9960aa4ea89b3047680f92d6d8f3b0cd24648")', b'(122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507")', 1), (b'(164722, "c81c44239e5a07c39109c06dcc0da20a9463eb97c5c9c0283d17168bd3f0c8e8", "a98e1828ca60349e81aeb1c796da5923f79251a7")', b'(166699, "8dda5d17f47c38615200da2411742ae0fdf41339bb511204c6b1e96f75500765", "e6ac3903aedd03f2663e89851d0735f793f41ba3")', 1), (b'(39939, "4a456932963fa42be6ae02a7f702d6168947e0cb9f389a952388947c0a807e5b", "2ff327d0353c284f4cfb58b54f054db6b93011eb")', b'(39939, "5a4f667aaf81403871757f2850e13c4e95107829b32e9d9fe9143f8c4ce5fdb7", "40a7adc72f7dd15bc6dddbd985683f9847ef886b")', 1))}
    old_payload_pins = {'tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py': [16284, '3e8d68dc36dd00d2a81bfe4eea8f23417124098cb97b0f0ad2dcba37ccf02075', '8e566de19d13b4d3e70693ef9fbbd8856f2d1ed2'], 'tools/ci/clang_fs_l0_manual_selected_receipt_payload.py': [7991, 'b3f919a19365a5bbf3e1409376be4be96ab4fc40a8e734a2d7f33672a0e6cc7e', '6c7451e17a0bdcaa10bb1e61eb3682c4aa34f683']}
    new_payload_pins = {'tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py': [16284, '542b90030b2f07198295dda7423a5a1536972fb3d31f2aaf1c8defaa0c07764d', '65a296ebf1e38dfe448b759b8d7a458c49ae6a10'], 'tools/ci/clang_fs_l0_manual_selected_receipt_payload.py': [7991, '0005a69e87a1e2f946920ba479e00e4a891adfbd18f80700fdee7ef19204478f', 'a2dcb03d45a42219915a486f6724db9e96e8c514']}
    old_wf_pin = [148951, '3b6d4acfc091dc9ce4629390ba73972b703d59e91c3da1e0560885b1c7f35dfd', '8098d8f083f2747ba407b715f3551be595e3144d']

    def scalar(body):
        return [len(body), hashlib.sha256(body).hexdigest(),
                hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                             usedforsecurity=False).hexdigest()]

    def inverse(selected, changes):
        original = selected
        for older, newer, copies in reversed(changes):
            need(selected.count(newer) == copies)
            selected = selected.replace(newer, older)
        check = selected
        for older, newer, copies in changes:
            need(check.count(older) == copies)
            check = check.replace(older, newer)
        need(check == original)
        return selected

    previous = inverse(raw, wf_changes)
    need(scalar(previous) == old_wf_pin)
    old_projections = dict(projections)
    for path, steps in payload_changes.items():
        need(scalar(projections[path]) == new_payload_pins[path])
        old_projections[path] = inverse(projections[path], steps)
        need(scalar(old_projections[path]) == old_payload_pins[path])
    # Build only the exact canonical old enrollment bytes from the current source.
    doc = json.loads(inputs["enrollment"])
    path = "tests/coverage_clean_portable/CMakeLists.txt"
    need(doc["schema"] == "flitz-fs-clang-l0-material-enrollment-v60"
         and doc["configuration"].pop("clean_portable_qa17_coverage_r0_additions") == [[path, "cmake"]])
    doc["schema"] = "flitz-fs-clang-l0-material-enrollment-v59"
    for ledger in ("material", "cmake"):
        doc[ledger] = [row for row in doc[ledger] if row[0] != path]
    prior_enrollment = (json.dumps(doc, sort_keys=True, separators=(",", ":")) + "\n").encode()
    need(scalar(prior_enrollment) == [122711, 'b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df', '56c9960aa4ea89b3047680f92d6d8f3b0cd24648'])

    old_inputs = {"enrollment": prior_enrollment,
                  "roles": {name: body for name, body in inputs["roles"].items() if name != path},
                  "pins": {name: value for name, value in inputs["pins"].items() if name != path}}
    # Tampered new live wrapper/payload refusals are separate from all inherited controls.
    for _old, newest, _copies in wf_changes:
        mutated = raw.replace(newest, newest + b"# invented mutation", 1)
        need(mutated != raw)
        try:
            need(scalar(inverse(mutated, wf_changes)) == old_wf_pin)
        except AssertionError:
            pass
        else:
            need(False)
    print("CLANG_FS_V60_WORKFLOW_INVERSE_SYNTHETIC current=YES historical_v59=EXACT payloads=2 scanner=NO")
    return previous, old_inputs, old_projections


def workflow_payload_extraction_join(raw, inputs, *, prior_fixture=False):
    """Prove exact guarded extraction, not arbitrary restoration or actor execution."""
    entries = (('tools/ci/clang_fs_l0_v29_merge_receipt_payload.py', (5112, '1e4c95c9a2809ee561d084f5f80aa1a1ee5c3fe5cbe90dbbf4259f907823f299', '49f44f222e070c9c96da4b28d9c62f903b9927c7'), 3874, '9f43833527e699731401778bbb50d4ade7150beef7f5644c136037b0165f9359', 'Admit exactly completed same-job V29 full configured first-party SARIF', 'Upload the sole complete V29 configured first-party SARIF'), ('tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py', (16284, '3e8d68dc36dd00d2a81bfe4eea8f23417124098cb97b0f0ad2dcba37ccf02075', '8e566de19d13b4d3e70693ef9fbbd8856f2d1ed2'), 3882, '966ce91e4efcd38e8497d2de9423d8794a6d72942c3ef4550d86fe48956745fa', 'Produce exact scoped automatic first-party SARIF receipt', 'Upload the sole completed automatic scoped first-party SARIF'), ('tools/ci/clang_fs_l0_manual_selected_receipt_payload.py', (7991, 'b3f919a19365a5bbf3e1409376be4be96ab4fc40a8e734a2d7f33672a0e6cc7e', '6c7451e17a0bdcaa10bb1e61eb3682c4aa34f683'), 3880, 'fb495220b2f904666eb44f344adacf3b6069eea2d112f309b041f9a0b6136e19', 'Project only completed owner manual pilot first-party findings', 'Upload the sole completed selected first-party third-party SARIF'))
    need(type(raw) is bytes and type(inputs) is dict and set(inputs) == {row[0] for row in entries})
    for path, expected, size, digest, name, following in entries:
        body = inputs[path]
        need(type(body) is bytes and (len(body), hashlib.sha256(body).hexdigest(),
             hashlib.sha1(b"blob " + str(len(body)).encode("ascii") + b"\0" + body,
                          usedforsecurity=False).hexdigest()) == expected)
        ast.parse(body)
        start = ("      - name: " + name + "\n").encode("ascii")
        end = ("      - name: " + following + "\n").encode("ascii")
        need(raw.count(start) == raw.count(end) == 1 and raw.index(start) < raw.index(end))
        chunk = raw[raw.index(start):raw.index(end)]
        marker = b"        run: |\n"
        need(chunk.count(marker) == 1)
        launcher = chunk.split(marker, 1)[1]
        need((len(launcher), hashlib.sha256(launcher).hexdigest()) == (size, digest))
    original = raw
    changes = []
    for path, expected, size, digest, name, following in entries:
        start = ("      - name: " + name + "\n").encode("ascii")
        end = ("      - name: " + following + "\n").encode("ascii")
        launcher = raw[raw.index(start):raw.index(end)].split(b"        run: |\n", 1)[1]
        run = b"set -euo pipefail\npython -I -B -S - <<'PY'\n" + inputs[path] + b"PY\n"
        prior = b"".join(b"          " + line if line != b"\n" else line
                         for line in run.splitlines(keepends=True))
        changes.append((prior, launcher))
    changes += [(b'            /tools/ci/clang_public_push_gate.py\n', b'            /tools/ci/clang_public_push_gate.py\n            /tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py\n            /tools/ci/clang_fs_l0_manual_selected_receipt_payload.py\n            /tools/ci/clang_fs_l0_v29_merge_receipt_payload.py\n'), (b'            "tools/ci/clang_public_push_gate.py": (57966, "ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274", "a055d9ff1ab5cdee1661c1f0b84aa42182a60c45"),\n', b'            "tools/ci/clang_public_push_gate.py": (57966, "ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274", "a055d9ff1ab5cdee1661c1f0b84aa42182a60c45"),\n            "tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py": (16284, "3e8d68dc36dd00d2a81bfe4eea8f23417124098cb97b0f0ad2dcba37ccf02075", "8e566de19d13b4d3e70693ef9fbbd8856f2d1ed2"),\n            "tools/ci/clang_fs_l0_manual_selected_receipt_payload.py": (7991, "b3f919a19365a5bbf3e1409376be4be96ab4fc40a8e734a2d7f33672a0e6cc7e", "6c7451e17a0bdcaa10bb1e61eb3682c4aa34f683"),\n            "tools/ci/clang_fs_l0_v29_merge_receipt_payload.py": (5112, "1e4c95c9a2809ee561d084f5f80aa1a1ee5c3fe5cbe90dbbf4259f907823f299", "49f44f222e070c9c96da4b28d9c62f903b9927c7"),\n'), (b'          exec(compile(bodies[test], test, "exec", dont_inherit=True, optimize=0),\n             {"__name__": "__main__", "__file__": test, "SPARSE_MATERIAL_INPUTS": sparse_inputs})\n', b'          projection_roles = (\'tools/ci/clang_fs_l0_automatic_scoped_receipt_payload.py\', \'tools/ci/clang_fs_l0_manual_selected_receipt_payload.py\', \'tools/ci/clang_fs_l0_v29_merge_receipt_payload.py\')\n          projection_inputs = {name: bodies[name] for name in projection_roles}\n          exec(compile(bodies[test], test, "exec", dont_inherit=True, optimize=0),\n             {"__name__": "__main__", "__file__": test, "SPARSE_MATERIAL_INPUTS": sparse_inputs,\n              "PROJECTION_EXTRACTION_INPUTS": projection_inputs})\n')]
    own = Path(__file__).read_bytes()
    native = hashlib.sha1(b"blob " + str(len(own)).encode("ascii") + b"\0" + own,
                          usedforsecurity=False).hexdigest()
    live_pin = ('            "tools/ci/test_clang_public_push_gate.py": (%d, "%s", "%s"),\n'
                % (len(own), hashlib.sha256(own).hexdigest(), native)).encode("ascii")
    if prior_fixture:
        live_pin = b'            "tools/ci/test_clang_public_push_gate.py": (201007, "c602abdba9792b1c7158a667efd41393d63c457a755c0478c2322f3e6e3edee2", "5f8f283e58d44e2f575c7baaa0fa8e2a727870e0"),\n'
    changes.append((b'            "tools/ci/test_clang_public_push_gate.py": (192824, "d04823785cd1cefb10682fba26679f6ebf2cc7e7ab25d220fc87a69df244c083", "3062eb6be98864b50f2aeed3fb0c1f5aafb00637"),\n', live_pin))
    for before, after in reversed(changes):
        need(raw.count(after) == 1)
        raw = raw.replace(after, before, 1)
    need((len(raw), hashlib.sha256(raw).hexdigest(),
         hashlib.sha1(b"blob " + str(len(raw)).encode("ascii") + b"\0" + raw,
                      usedforsecurity=False).hexdigest()) == (170342, '625e2091d98c25da7442fd1bfdabf74d4e789667719791d5a6f9e0cbf85d7f43', '0bcd31e47d0915449b489b483c6d5d2e845043d7'))
    forward = raw
    for before, after in changes:
        need(forward.count(before) == 1)
        forward = forward.replace(before, after, 1)
    need(forward == original)
    return raw


def workflow_payload_extraction_controls(raw, inputs, *, prior_fixture=False):
    previous = workflow_payload_extraction_join(raw, inputs, prior_fixture=prior_fixture)
    cases = []
    for path in sorted(inputs):
        body = inputs[path]
        changed = dict(inputs)
        changed[path] = bytes([body[0] ^ 1]) + body[1:]
        cases.append((raw, changed))
        changed = dict(inputs)
        del changed[path]
        cases.append((raw, changed))
        line = b"            /" + path.encode("ascii") + b"\n"
        need(raw.count(line) == 1)
        cases.append((raw.replace(line, b"", 1), inputs))
    cases.append((raw, {**inputs, "tools/ci/foreign.py": b"x"}))
    for path in sorted(inputs):
        old = repr(path).encode("ascii")
        need(raw.count(old) >= 1)
        cases.append((raw.replace(old, repr("tools/ci/foreign.py").encode("ascii"), 1), inputs))
    marker = b"            /tools/ci/clang_public_push_gate.py\n"
    cases.append((raw.replace(marker, marker + b"            /tools/ci/foreign.py\n", 1), inputs))
    ancestor = b"                      assert mark(directory.lstat()) == expected and directory.resolve(strict=True) == directory\n"
    need(raw.count(ancestor) == 3)
    cases.append((raw.replace(ancestor, b"                      assert True\n", 1), inputs))
    refused = 0
    for changed, body_map in cases:
        try:
            workflow_payload_extraction_join(changed, body_map, prior_fixture=prior_fixture)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 15)
    print("CLANG_FS_WORKFLOW_PAYLOAD_EXTRACTION_SYNTHETIC positives=1 refused=15 payloads=3 historical_inverse=EXACT scanner=NO upload=NO")
    return previous


def portable_ui_v59_workflow_controls(raw, *, prior_fixture=False):
    """Prove the exact current pin cascade and historical v58 fixture-only inverse."""
    own = Path(__file__).read_bytes()
    native = hashlib.sha1(b"blob " + str(len(own)).encode("ascii") + b"\0" + own,
                          usedforsecurity=False).hexdigest()
    live_pin = ('            "tools/ci/test_clang_public_push_gate.py": (%d, "%s", "%s"),\n'
                % (len(own), hashlib.sha256(own).hexdigest(), native)).encode("ascii")
    need(type(prior_fixture) is bool)
    if prior_fixture:
        live_pin = b'            "tools/ci/test_clang_public_push_gate.py": (192824, "d04823785cd1cefb10682fba26679f6ebf2cc7e7ab25d220fc87a69df244c083", "3062eb6be98864b50f2aeed3fb0c1f5aafb00637"),\n'
    changes = (
        (b'(123510, "16b9218336d80c033f2d7ecebe3096baec65afd392ff90f5d5446f71128753aa", "80ab3171870acb881cd97d304ce61827e7fea2a1")', b'(125422, "2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c", "32b125c550e93dba95705783f9276f763e3df3c0")', 3),
        (b'(123510, "16b9218336d80c033f2d7ecebe3096baec65afd392ff90f5d5446f71128753aa")', b'(125422, "2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c")', 2),
        (b'(31590, "f1d1dfda56ecc42f60f1ed2930c8cd4371df75b9ac2a06b44266bb32e6f1d355", "9301a9c5395895662c76296fabbb4fcb601dde81")', b'(32005, "ed20d9a6c4d0781a1654adc215c5c3391f75f9abdc082f465aab0151ce42fb77", "86c47a635ffcc069717878ea4a4fc020e070bff3")', 3),
        (b'(162406, "9ebba58dd7c3b8f606c52bf9866a3db47ee20ff54ee7fb30239da95a3012c64f", "3d30c83a9ad881e2530df1ed3423377b1e972c32")', b'(164722, "c81c44239e5a07c39109c06dcc0da20a9463eb97c5c9c0283d17168bd3f0c8e8", "a98e1828ca60349e81aeb1c796da5923f79251a7")', 3),
        (b'(47348, "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92", "eaa9e572a3799b3cd1e3863110f0411ef9338346")', b'(47348, "8a27999e7ecfa5164bb74258c5654e303f723b6abc55d951562438add57a5f29", "3ee3b15f6e49aeaca248a6973c865e56ecf76feb")', 2),
        (b'(47348, "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92")', b'(47348, "8a27999e7ecfa5164bb74258c5654e303f723b6abc55d951562438add57a5f29")', 1),
        (b'assert len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92"', b'assert len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "8a27999e7ecfa5164bb74258c5654e303f723b6abc55d951562438add57a5f29"', 1),
        (b'(37901, "969425161f4b1214d84f06c24249b54589cd1b272e5d5c76c21f4ad3b05920c1", "62b948b45d853b74ae33f254728f7e9186eebffa")', b'(37901, "fe37dfefe052dbea2fef8bc5c961464e6e668c212a4619258c16197b83d59eeb", "7913bcf7eac60ff51a99e3f25e0b295f82252618")', 1),
        (b'assert len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "969425161f4b1214d84f06c24249b54589cd1b272e5d5c76c21f4ad3b05920c1"', b'assert len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "fe37dfefe052dbea2fef8bc5c961464e6e668c212a4619258c16197b83d59eeb"', 1),
        (b'(78110, "2dfeebdd2ddd4360548819e5fbb95c1b67889f212ef5d652c989690f60670e14", "b333ac9e190ea9be627a777bb09d048decb43850")', b'(78110, "22eda1db1599bf6247eb90daaf6ca87608a22423e18ce83f0d696eb85ff690d6", "7cdb1813d96c3b43068a5970e6e502a5edf24452")', 2),
        (b'(78110, "2dfeebdd2ddd4360548819e5fbb95c1b67889f212ef5d652c989690f60670e14")', b'(78110, "22eda1db1599bf6247eb90daaf6ca87608a22423e18ce83f0d696eb85ff690d6")', 1),
        (b'assert len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "2dfeebdd2ddd4360548819e5fbb95c1b67889f212ef5d652c989690f60670e14"', b'assert len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "22eda1db1599bf6247eb90daaf6ca87608a22423e18ce83f0d696eb85ff690d6"', 1),
        (b'(39939, "38da4035ff48705ada3ef56803176c9911bd83ae58f409990d6598e92e3bb403", "c3de1c68f5954ef00045a9223a972f56079f6588")', b'(39939, "4a456932963fa42be6ae02a7f702d6168947e0cb9f389a952388947c0a807e5b", "2ff327d0353c284f4cfb58b54f054db6b93011eb")', 3),
        (b'(39939, "38da4035ff48705ada3ef56803176c9911bd83ae58f409990d6598e92e3bb403")', b'(39939, "4a456932963fa42be6ae02a7f702d6168947e0cb9f389a952388947c0a807e5b")', 1),
        (b'(373008, "2e811cc24df134a177e56df2b6edd51cd4f763478b89e6ddeb5c879b22fc43e3")', b'(378234, "13c238c4900cf87820e9a3649dee68447dbec1abaa345e0c7bd1671b0301f4e0")', 1),
        (b'(23475, "8cfeb430733872cf0e189ace77b5b66d3e6644134a9888559e3ca23dfbaa047e")', b'(23475, "0ccfdbf80f9b73f4a1a38b2ea78c0cba94055a6693d54d7186e5577dfcf5733c")', 1),
        (b'(44395, "28fc4b1a7fa04c85076c3b62adde4836d2abc8d617b2a94e2619f3564fbc2a21")', b'(44395, "672962856cd1344ba5169e160c1c9797507a919b907d57c7a221bc8909590db6")', 1),
        (b'assert len(raw) == 1033763 and hashlib.sha256(raw).hexdigest() == "f430df5f95f39c50069aa2b07643ee4d104887e2670e4c94a48759a17677e78b"', b'assert len(raw) == 1035571 and hashlib.sha256(raw).hexdigest() == "85be18a967f0e0684f5a046a1ed69604928c4f835996f2e43d9658121fb4552d"', 1),
        (b'(122174, "43b2e462ce30f550747933e5814118167da2f3ec2e8778f80e2157efd6aab6ba", "e31d6859f887a4d99f505d0fd9e029fad853420d")', b'(122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df", "56c9960aa4ea89b3047680f92d6d8f3b0cd24648")', 3),
        (b'(122174, "43b2e462ce30f550747933e5814118167da2f3ec2e8778f80e2157efd6aab6ba")', b'(122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df")', 1),
        (b'            "tools/ci/clang_public_push_route_policy.json": (247768, "962302036bd514f7485bd45b9cd41e37ac5be4f4224403da8393039d052eba30", "0b26f4ed3fec55e9913a0ded4f69e34c52551fd9"),\n            "tools/ci/clang_fs_l0_material.py": (125422, "2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c", "32b125c550e93dba95705783f9276f763e3df3c0"),\n', b'            "tools/ci/clang_public_push_route_policy.json": (247768, "962302036bd514f7485bd45b9cd41e37ac5be4f4224403da8393039d052eba30", "0b26f4ed3fec55e9913a0ded4f69e34c52551fd9"),\n            "tools/ci/clang_fs_l0_material.py": (125422, "2585c3c7ac8586d4e6d8744670c66c44fda682494d355b8b53273b0114c59a3c", "32b125c550e93dba95705783f9276f763e3df3c0"),\n            "tools/ci/test_clang_fs_l0_material.py": (378234, "13c238c4900cf87820e9a3649dee68447dbec1abaa345e0c7bd1671b0301f4e0", "d9970d55a6aca338ab666fd2e2cad27276bb5291"),\n', 1),
        (b'          fixture.STATIC = bodies[enrollment]\n', b'          # Pure historical route fixtures retain their exact prior enrollment;\n          # live dispatch below still owns the complete current v59 material body.\n          fixture_material = module("exact_first_party_historical_material_fixture",\n              "tools/ci/test_clang_fs_l0_material.py")\n          fixture.STATIC = fixture_material.historical_v58_from_live(bodies[enrollment])\n', 1),
        (b'          fixture.REAL_STATIC = bodies[enrollment]\n', b'          fixture.LIVE_STATIC = bodies[enrollment]\n          fixture.REAL_STATIC = fixture.historical_v58_from_live(fixture.LIVE_STATIC)\n', 1),
        (b'            "tools/ci/test_clang_public_push_gate.py": (177560, "1c4876982b54658883b674e7dfa04446d0248a512b88252e931b0a786089fedf", "02d1de0b4b4b182ff60951bc4f3b5fd83ffff7e1"),\n', live_pin, 1),
        (b'            /clean_product/p1_clean_file_ui_presenter_tests.cpp\n', b'            /clean_product/p1_clean_file_ui_presenter_tests.cpp\n            /clean_product/p2_clean_native_ui_controller.hpp\n            /clean_product/p2_clean_native_ui_controller_tests.cpp\n', 1),
        (b'            "tools/ci/clang_fs_l0_material_enrollment.json": (122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df", "56c9960aa4ea89b3047680f92d6d8f3b0cd24648"),\n            "tools/ci/flitz_source_historical_authority.json": ', b'            "tools/ci/clang_fs_l0_material_enrollment.json": (122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df", "56c9960aa4ea89b3047680f92d6d8f3b0cd24648"),\n            "clean_product/p2_clean_native_ui_controller.hpp": (10301, "30807a686d9a0602d6c60a0a3d06d40eacc60e69f47ac2d25c80145820956ccc", "a11598d0fcd14081d95bde612f39a88b98aceca0"),\n            "clean_product/p2_clean_native_ui_controller_tests.cpp": (10600, "9fea0f40f9e3c8e77ffdc4a5bf339e5ee1805e7e6f940a7483c11e2ea1afa1ab", "c49765daf351df737067d16078aacb9e6b345ab9"),\n            "tools/ci/flitz_source_historical_authority.json": ', 1),
        (b'          exec(compile(bodies[test], test, "exec", dont_inherit=True, optimize=0),\n             {"__name__": "__main__", "__file__": test})\n', b'          sparse_roles = ("clean_product/p2_clean_native_ui_controller.hpp",\n              "clean_product/p2_clean_native_ui_controller_tests.cpp")\n          sparse_inputs = {"enrollment": bodies[enrollment],\n              "roles": {name: bodies[name] for name in sparse_roles},\n              "pins": {name: paths[name] for name in sparse_roles}}\n          exec(compile(bodies[test], test, "exec", dont_inherit=True, optimize=0),\n             {"__name__": "__main__", "__file__": test, "SPARSE_MATERIAL_INPUTS": sparse_inputs})\n', 1),
    )

    def inverse(selected):
        original = selected
        for older, newer, copies in reversed(changes):
            need(selected.count(newer) == copies)
            selected = selected.replace(newer, older)
        need((len(selected), hashlib.sha256(selected).hexdigest()) ==
             (168845, "633fc2518863bd40ddef9fdcaab32ca9a511f7f99a95d5f68a097759d3306735"))
        check = selected
        for older, newer, copies in changes:
            need(check.count(older) == copies)
            check = check.replace(older, newer)
        need(check == original)
        return selected

    previous = inverse(raw)
    refused = 0
    for _old, newest, _copies in changes:
        mutated = raw.replace(newest, newest + b"# invented mutation", 1)
        need(mutated != raw)
        try:
            inverse(mutated)
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == len(changes))
    print("CLANG_FS_V59_UI_MATERIAL_WORKFLOW_SYNTHETIC positives=1 refused=" + str(refused)
          + " old_enrollment=EXACT historical_only=YES configured=NO")
    return previous


def frozen_policy_anchor_workflow_controls(raw, mod, projected_prior=False):
    """Keep the old literal workflow tests frozen and test the new ordinary boundary."""
    own = Path(__file__).read_bytes()
    native = hashlib.sha1(b"blob " + str(len(own)).encode("ascii") + b"\0" + own,
                          usedforsecurity=False).hexdigest()
    live_pin = ('            "tools/ci/test_clang_public_push_gate.py": (%d, "%s", "%s"),\n'
                % (len(own), hashlib.sha256(own).hexdigest(), native)).encode("ascii")
    old_pin = b'            "tools/ci/test_clang_public_push_gate.py": (166078, "2a1257d2bdea49b65ccb19e33b366fcd71127a37120664157c01e8ab2f6626f2", "5453a49751943c70c6c82ac6f0ade9f90a62f80e"),\n'
    if projected_prior:
        need((len(raw), hashlib.sha256(raw).hexdigest()) == (168845, "633fc2518863bd40ddef9fdcaab32ca9a511f7f99a95d5f68a097759d3306735"))
        live_pin = b'            "tools/ci/test_clang_public_push_gate.py": (177560, "1c4876982b54658883b674e7dfa04446d0248a512b88252e931b0a786089fedf", "02d1de0b4b4b182ff60951bc4f3b5fd83ffff7e1"),\n'
    changes = (
        (b"      - name: Require fresh immutable route-policy fixture path\n        if: github.job == 'calibration' && github.event_name == 'push'\n        shell: bash\n        run: |\n          set -euo pipefail\n          test ! -e __flitz_route_policy_fixture && test ! -L __flitz_route_policy_fixture\n      - name: Checkout immutable route policy for historical synthetic controls only\n        if: github.job == 'calibration' && github.event_name == 'push'\n        uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1\n        with:\n          ref: 241e11dbdce26787172eae3fab1a1c0fa9472cea\n          path: __flitz_route_policy_fixture\n          fetch-depth: 1\n          persist-credentials: false\n          clean: false\n          set-safe-directory: false\n          sparse-checkout-cone-mode: false\n          sparse-checkout: |\n            /tools/ci/clang_public_push_route_policy.json\n      - name: Verify genuine approved singleton push before publisher acquisition\n", b'      - name: Verify genuine approved singleton push before publisher acquisition\n'),
        (b'          import tempfile\n          import types\n          import unittest\n\n          assert sys.version_info[:3] == (3, 12, 3)\n', b'          import types\n          import unittest\n\n          assert sys.version_info[:3] == (3, 12, 3)\n'),
        (b'          stock_sha = hashlib.sha256(stock_raw).hexdigest()\n          ordinary = os.environ.get("GITHUB_JOB") == "calibration" and os.environ.get("GITHUB_EVENT_NAME") == "push"\n          anchor = workspace / "__flitz_route_policy_fixture"\n          policy_role = "tools/ci/clang_public_push_route_policy.json"\n          calibration_role = "tools/ci/clang_known_calibration.py"\n          if ordinary:\n            assert anchor.resolve(strict=True) == anchor and anchor.is_dir() and not anchor.is_symlink()\n            assert (anchor / ".git").is_dir() and (anchor / ".git").resolve(strict=True) == anchor / ".git"\n            paths[calibration_role] = (47348, "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92", "eaa9e572a3799b3cd1e3863110f0411ef9338346")\n\n          def fixture_role_path(name):\n            return (anchor if ordinary and name == policy_role else workspace) / name\n\n          def frozen_policy_anchor_identity(mod, head_raw, commit_raw, leaf_raw):\n            assert head_raw == b"241e11dbdce26787172eae3fab1a1c0fa9472cea\\n"\n            assert mod.native_commit(commit_raw) == "241e11dbdce26787172eae3fab1a1c0fa9472cea"\n            assert mod.commit_header(commit_raw) == ("d472423a900eee776fc5d5cff0c1510531185714",\n                ["a6eefed07d4f36b6c078a48d3b42f2053d7b72c9"])\n            assert leaf_raw == b"100644 blob 0b26f4ed3fec55e9913a0ded4f69e34c52551fd9\\ttools/ci/clang_public_push_route_policy.json\\0"\n\n          bodies = {name: read_role(fixture_role_path(name), 1024 * 1024, os.geteuid(), True, pin)\n                for name, pin in paths.items()}\n', b'          stock_sha = hashlib.sha256(stock_raw).hexdigest()\n          bodies = {name: read_role(workspace / name, 1024 * 1024, os.geteuid(), True, pin)\n                for name, pin in paths.items()}\n'),
        (b'          route = module("exact_first_party_public_route", route_name)\n          live_state = None\n          dispatch_route, dispatch_bodies = route, bodies\n\n          def rejoin_frozen_anchor():\n            git = Path("/usr/bin/git")\n            git_sha = mod.tool(git)\n            work = Path(tempfile.mkdtemp(prefix="flitz-route-policy-anchor-", dir=temp))\n            home = work / "home"\n            home.mkdir(mode=0o700)\n            head = "241e11dbdce26787172eae3fab1a1c0fa9472cea"\n            def one(label, args):\n              raw, receipt = mod.git_command(git, args, anchor, home, work, label)\n              assert receipt["retired"] is True and receipt["rc"] == 0 and receipt["stderr_bytes"] == 0\n              return raw\n            frozen_policy_anchor_identity(mod, one("head", ["rev-parse", "--verify", "HEAD"]),\n                one("commit", ["cat-file", "commit", head]),\n                one("leaf", ["ls-tree", "-z", "--full-tree", head, "--", policy_role]))\n            assert mod.tool(git) == git_sha\n            assert read_role(fixture_role_path(policy_role), 1024 * 1024, os.geteuid(), True,\n                paths[policy_role]) == bodies[policy_role]\n\n          if ordinary:\n            rejoin_frozen_anchor()\n            cal = module("exact_first_party_current_route_calibration", calibration_role)\n            assert cal.ordinary_live_policy(os.environ)\n            live_state = cal.read_current_route_policy(workspace)\n            live_owner = cal.live_policy_route(material, route, mod, live_state)\n            dispatch_route = types.SimpleNamespace(classify=live_owner.classify, marker=route.marker)\n\n          fixture = module("exact_first_party_public_route_test", route_test)\n', b'          route = module("exact_first_party_public_route", route_name)\n          fixture = module("exact_first_party_public_route_test", route_test)\n'),
        (b'            assert all(read_role(fixture_role_path(name), 1024 * 1024, os.geteuid(), True, pin)\n                   == bodies[name] for name, pin in paths.items())\n            if ordinary:\n              rejoin_frozen_anchor()\n              cal.rejoin_current_route_policy(workspace, live_state)\n            assert read_role(stock, 128 * 1024 * 1024, 0, False) == stock_raw\n', b'            assert all(read_role(workspace / name, 1024 * 1024, os.geteuid(), True, pin)\n                   == bodies[name] for name, pin in paths.items())\n            assert read_role(stock, 128 * 1024 * 1024, 0, False) == stock_raw\n'),
        (b'          if ordinary:\n            dispatch_bodies = dict(bodies)\n            dispatch_bodies[route_policy] = live_state["body"]\n          mod.full8_r2_dispatch(mod, material, dispatch_route, dispatch_bodies, enrollment, route_policy, write_route)\n', b'          mod.full8_r2_dispatch(mod, material, route, bodies, enrollment, route_policy, write_route)\n'),
        (b'          phase = "SOURCE"\n          try:\n              anchor = workspace / "__flitz_route_policy_fixture"\n              assert anchor.resolve(strict=True) == anchor and anchor.is_dir() and not anchor.is_symlink()\n              policy_role = "tools/ci/clang_public_push_route_policy.json"\n              def projection_role_path(name):\n                  return (anchor if name == policy_role else workspace) / name\n              original = {name: held(projection_role_path(name), pin[0], pin) for name, pin in roles.items()}\n', b'          phase = "SOURCE"\n          try:\n              original = {name: held(workspace / name, pin[0], pin) for name, pin in roles.items()}\n'),
        (b'                  assert all(held(projection_role_path(name), pin[0], pin) == original[name] for name, pin in roles.items())\n', b'                  assert all(held(workspace / name, pin[0], pin) == original[name] for name, pin in roles.items())\n'),

        (live_pin, old_pin),
    )

    def inverse(selected):
        original = selected
        for newer, older in reversed(changes):
            need(selected.count(newer) == 1)
            offset = selected.index(newer)
            selected = selected[:offset] + older + selected[offset + len(newer):]
        need((len(selected), hashlib.sha256(selected).hexdigest()) ==
             (164294, "b77833ead5e0b01f48141a9c6e51659787551c925ce12f6919c536ecc1d6efca"))
        check = selected
        for newer, older in changes:
            need(check.count(older) == 1)
            offset = check.index(older)
            check = check[:offset] + newer + check[offset + len(older):]
        need(check == original)
        return selected

    previous = inverse(raw)
    refused = 0
    for new, _old in changes:
        try:
            inverse(raw.replace(new, new + b" ", 1))
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == len(changes))

    start = b"          /usr/bin/python3 -I -B -S - <<'PY'\n"
    section = raw.split(b"      - name: Verify genuine approved singleton push before publisher acquisition\n", 1)[1]
    code = textwrap.dedent(section.split(start, 1)[1].split(b"          PY\n", 1)[0].decode("utf-8"))
    seen = ast.parse(code)
    names = {"fixture_role_path", "frozen_policy_anchor_identity"}
    selected = [node for node in seen.body if isinstance(node, ast.FunctionDef) and node.name in names]
    need(len(selected) == 2 and {node.name for node in selected} == names)
    workspace = Path("/synthetic/current")
    anchor = workspace / "__flitz_route_policy_fixture"
    policy = "tools/ci/clang_public_push_route_policy.json"
    scope = {"workspace": workspace, "anchor": anchor, "ordinary": True, "policy_role": policy}
    # These two AST-extracted functions are pure. The fixture policy is not the live dispatch body.
    exec(compile(ast.Module(body=selected, type_ignores=[]), "<frozen-policy-controls>", "exec",
                 dont_inherit=True, optimize=0), scope)
    path_owner, identity = scope["fixture_role_path"], scope["frozen_policy_anchor_identity"]
    need(path_owner(policy) == anchor / policy and path_owner("tools/ci/other.py") == workspace / "tools/ci/other.py")
    scope["ordinary"] = False
    need(path_owner(policy) == workspace / policy)
    head = b"241e11dbdce26787172eae3fab1a1c0fa9472cea\n"
    leaf = b"100644 blob 0b26f4ed3fec55e9913a0ded4f69e34c52551fd9\ttools/ci/clang_public_push_route_policy.json\0"
    commit = b'tree d472423a900eee776fc5d5cff0c1510531185714\nparent a6eefed07d4f36b6c078a48d3b42f2053d7b72c9\nauthor Stratos <28989754+strmt7@users.noreply.github.com> 1798762062 +0200\ncommitter Stratos <28989754+strmt7@users.noreply.github.com> 1798762062 +0200\n\nGroup LLVM coverage profiles by binary and restore quality workflow'
    identity(mod, head, commit, leaf)
    bad = 0
    for h, c, l in ((b"7936f1537b80e1f089681378a5a08d5be713a87e\n", commit, leaf),
                    (head, commit + b" ", leaf), (head, commit, leaf.replace(b"100644", b"100755")),
                    (head, commit, leaf.replace(b"0b26f4ed3fec55e9913a0ded4f69e34c52551fd9",
                                               b"5978321e5a4400b6c0f8e609be2b23af32de0bde")),
                    (head, commit, leaf + b"foreign\0")):
        try:
            identity(mod, h, c, l)
        except (AssertionError, mod.PushHold):
            bad += 1
        else:
            need(False)
    need(bad == 5)
    print("CLANG_FS_FROZEN_ROUTE_POLICY_ANCHOR_SYNTHETIC positives=3 refusals=" + str(refused + bad)
          + " historical_policy=SEPARATE current_dispatch=LIVE supplier=NO")
    return previous


def live_dynamic_policy_workflow_fixture(raw):
    """Restore only the prior b79 live supplier fixture; the f745 history remains fixed."""
    changes = (
        (b'      - name: Verify source and synthetic known-case report guards\n        if: steps.route.outputs.selection == \'continue\'\n        shell: bash\n        run: |\n          set -euo pipefail\n          python -I -B -S - <<\'PY\'\n          import hashlib\n          import os\n          from pathlib import Path\n          import sys\n          import types\n\n          assert sys.version_info[:3] == (3, 15, 3)\n          files = {\n              "tools/ci/prepare_hosted_tools.py": (23773, "d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),\n              "tools/ci/clang_sarif_observation.py": (9569, "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"),\n              "tools/ci/clang_known_calibration.py": (47348, "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92"),\n              "tools/ci/test_clang_known_calibration.py": (23475, "8cfeb430733872cf0e189ace77b5b66d3e6644134a9888559e3ca23dfbaa047e"),\n              "tools/ci/flitz_unreaped_direct_child.py": (4186, "ff987c3019b1f5d5d15e553754bfe34636dbb4273f0629c582ba9acad3c649ff"),\n          }\n          live_policy = (os.environ.get("GITHUB_JOB") == "calibration"\n                         and os.environ.get("GITHUB_EVENT_NAME") == "push")\n          if live_policy:\n              files.update({\n                  "tools/ci/clang_public_push_gate.py": (57966, "ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274"),\n                  "tools/ci/clang_public_push_route.py": (18676, "9adc5f39da8d8b7e91dcdfdf915810bb220eff6dc4bb61ca45f40515f51ded96"),\n                  "tools/ci/clang_fs_l0_material.py": (123510, "16b9218336d80c033f2d7ecebe3096baec65afd392ff90f5d5446f71128753aa"),\n              })\n          for name, (size, digest) in files.items():\n              p = Path(name)\n              assert p.is_file() and not p.is_symlink() and p.resolve() == Path.cwd() / p\n              raw = p.read_bytes()\n              assert len(raw) == size and hashlib.sha256(raw).hexdigest() == digest\n              compile(raw, name, "exec", dont_inherit=True, optimize=0)\n          name = "tools/ci/test_clang_known_calibration.py"\n          raw = Path(name).read_bytes()\n          assert (len(raw), hashlib.sha256(raw).hexdigest()) == files[name]\n          sys.argv = [name, "tools/ci/clang_known_calibration.py", "tools/ci/clang_sarif_observation.py"]\n          if live_policy:\n              sys.argv += [\'tools/ci/clang_public_push_gate.py\', \'tools/ci/clang_public_push_route.py\', \'tools/ci/clang_fs_l0_material.py\']\n          scope = {"__name__": "__main__", "__file__": name}\n          exec(compile(raw, name, "exec", dont_inherit=True, optimize=0), scope)\n          PY\n', b'      - name: Verify source and synthetic known-case report guards\n        if: steps.route.outputs.selection == \'continue\'\n        shell: bash\n        run: |\n          set -euo pipefail\n          python -I -B -S - <<\'PY\'\n          import hashlib\n          from pathlib import Path\n          import sys\n          import types\n\n          assert sys.version_info[:3] == (3, 15, 3)\n          files = {\n              "tools/ci/prepare_hosted_tools.py": (23773, "d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),\n              "tools/ci/clang_sarif_observation.py": (9569, "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"),\n              "tools/ci/clang_known_calibration.py": (42450, "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec"),\n              "tools/ci/test_clang_known_calibration.py": (16210, "115ff77fc17ae2d9572ee49608d243ad4351d00425c9cf03e42faddf22b8e370"),\n              "tools/ci/flitz_unreaped_direct_child.py": (4186, "ff987c3019b1f5d5d15e553754bfe34636dbb4273f0629c582ba9acad3c649ff"),\n          }\n          for name, (size, digest) in files.items():\n              p = Path(name)\n              assert p.is_file() and not p.is_symlink() and p.resolve() == Path.cwd() / p\n              raw = p.read_bytes()\n              assert len(raw) == size and hashlib.sha256(raw).hexdigest() == digest\n              compile(raw, name, "exec", dont_inherit=True, optimize=0)\n          name = "tools/ci/test_clang_known_calibration.py"\n          raw = Path(name).read_bytes()\n          assert (len(raw), hashlib.sha256(raw).hexdigest()) == files[name]\n          sys.argv = [name, "tools/ci/clang_known_calibration.py", "tools/ci/clang_sarif_observation.py"]\n          scope = {"__name__": "__main__", "__file__": name}\n          exec(compile(raw, name, "exec", dont_inherit=True, optimize=0), scope)\n          PY\n', 1),
        (b'          assert len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92"\n', b'          assert len(raw) == 42450 and hashlib.sha256(raw).hexdigest() == "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec"\n', 1),
        (b'              "tools/ci/clang_known_calibration.py": (47348, "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92", "eaa9e572a3799b3cd1e3863110f0411ef9338346"),\n', b'              "tools/ci/clang_known_calibration.py": (42450, "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec", "69cf56cafe38f95dc3c764e8fedbf3c10e64e2ed"),\n', 1),
        (b'          assert len(raw) == 37901 and hashlib.sha256(raw).hexdigest() == "969425161f4b1214d84f06c24249b54589cd1b272e5d5c76c21f4ad3b05920c1"\n', b'          assert len(raw) == 37371 and hashlib.sha256(raw).hexdigest() == "28d9b71e742edb965a55d515ce9568f3c4f07894668adf7696d8a4aa46b73556"\n', 1),
        (b'              "tools/ci/clang_fs_l0_configure.py": (37901, "969425161f4b1214d84f06c24249b54589cd1b272e5d5c76c21f4ad3b05920c1", "62b948b45d853b74ae33f254728f7e9186eebffa"),\n', b'              "tools/ci/clang_fs_l0_configure.py": (37371, "28d9b71e742edb965a55d515ce9568f3c4f07894668adf7696d8a4aa46b73556", "30bf3ac84ebdce52eaa69a1a386a6927ff439a00"),\n', 1),
        (b'              "tools/ci/clang_fs_l0_analyzer.py": (78110, "2dfeebdd2ddd4360548819e5fbb95c1b67889f212ef5d652c989690f60670e14"),\n', b'              "tools/ci/clang_fs_l0_analyzer.py": (77587, "0633caec0aaed700aeaa3931114898568fdf2b11d0ca000ea386c3495150cc96"),\n', 1),
        (b'          assert len(raw) == 78110 and hashlib.sha256(raw).hexdigest() == "2dfeebdd2ddd4360548819e5fbb95c1b67889f212ef5d652c989690f60670e14"\n', b'          assert len(raw) == 77587 and hashlib.sha256(raw).hexdigest() == "0633caec0aaed700aeaa3931114898568fdf2b11d0ca000ea386c3495150cc96"\n', 1),
        (b'              "tools/ci/clang_fs_l0_analyzer.py": (78110, "2dfeebdd2ddd4360548819e5fbb95c1b67889f212ef5d652c989690f60670e14", "b333ac9e190ea9be627a777bb09d048decb43850"),\n', b'              "tools/ci/clang_fs_l0_analyzer.py": (77587, "0633caec0aaed700aeaa3931114898568fdf2b11d0ca000ea386c3495150cc96", "32492dbe9e45d6d9da01d60146986ebf69e10dc4"),\n', 2),
        (b'              "tools/ci/test_clang_fs_l0_analyzer.py": (44395, "28fc4b1a7fa04c85076c3b62adde4836d2abc8d617b2a94e2619f3564fbc2a21"),\n', b'              "tools/ci/test_clang_fs_l0_analyzer.py": (44395, "c50aa7c71cfc479bd577a69a6fcfe0111758c077176bcda17e3601d39137e70e"),\n', 1),
        (b'          assert len(raw) == 1033763 and hashlib.sha256(raw).hexdigest() == "f430df5f95f39c50069aa2b07643ee4d104887e2670e4c94a48759a17677e78b"\n', b'          assert len(raw) == 1033763 and hashlib.sha256(raw).hexdigest() == "bd572e133980e5c0a3837f1ef541c437a34d5dd135159a5ac89fe3ebb469af70"\n', 1),
    )
    current = raw
    for new, old, copies in changes:
        need(raw.count(new) == copies and old not in raw)
        raw = raw.replace(new, old)
    reverse = raw
    for new, old, copies in reversed(changes):
        need(reverse.count(old) == copies and new not in reverse)
        reverse = reverse.replace(old, new)
    need(reverse == current)
    return raw


def live_dynamic_policy_workflow_controls(raw):
    projected = live_dynamic_policy_workflow_fixture(raw)
    refused = 0
    controls = (
        (b'      - name: Verify source and synthetic known-case report guards\n        if: steps.route.outputs.selection == \'continue\'\n        shell: bash\n        run: |\n          set -euo pipefail\n          python -I -B -S - <<\'PY\'\n          import hashlib\n          import os\n          from pathlib import Path\n          import sys\n          import types\n\n          assert sys.version_info[:3] == (3, 15, 3)\n          files = {\n              "tools/ci/prepare_hosted_tools.py": (23773, "d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),\n              "tools/ci/clang_sarif_observation.py": (9569, "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"),\n              "tools/ci/clang_known_calibration.py": (47348, "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92"),\n              "tools/ci/test_clang_known_calibration.py": (23475, "8cfeb430733872cf0e189ace77b5b66d3e6644134a9888559e3ca23dfbaa047e"),\n              "tools/ci/flitz_unreaped_direct_child.py": (4186, "ff987c3019b1f5d5d15e553754bfe34636dbb4273f0629c582ba9acad3c649ff"),\n          }\n          live_policy = (os.environ.get("GITHUB_JOB") == "calibration"\n                         and os.environ.get("GITHUB_EVENT_NAME") == "push")\n          if live_policy:\n              files.update({\n                  "tools/ci/clang_public_push_gate.py": (57966, "ccdfbe0d2357b4528c43a341223b43043c84ff048ea2e8498061d5b057dd9274"),\n                  "tools/ci/clang_public_push_route.py": (18676, "9adc5f39da8d8b7e91dcdfdf915810bb220eff6dc4bb61ca45f40515f51ded96"),\n                  "tools/ci/clang_fs_l0_material.py": (123510, "16b9218336d80c033f2d7ecebe3096baec65afd392ff90f5d5446f71128753aa"),\n              })\n          for name, (size, digest) in files.items():\n              p = Path(name)\n              assert p.is_file() and not p.is_symlink() and p.resolve() == Path.cwd() / p\n              raw = p.read_bytes()\n              assert len(raw) == size and hashlib.sha256(raw).hexdigest() == digest\n              compile(raw, name, "exec", dont_inherit=True, optimize=0)\n          name = "tools/ci/test_clang_known_calibration.py"\n          raw = Path(name).read_bytes()\n          assert (len(raw), hashlib.sha256(raw).hexdigest()) == files[name]\n          sys.argv = [name, "tools/ci/clang_known_calibration.py", "tools/ci/clang_sarif_observation.py"]\n          if live_policy:\n              sys.argv += [\'tools/ci/clang_public_push_gate.py\', \'tools/ci/clang_public_push_route.py\', \'tools/ci/clang_fs_l0_material.py\']\n          scope = {"__name__": "__main__", "__file__": name}\n          exec(compile(raw, name, "exec", dont_inherit=True, optimize=0), scope)\n          PY\n', b'      - name: Verify source and synthetic known-case report guards\n        if: steps.route.outputs.selection == \'continue\'\n        shell: bash\n        run: |\n          set -euo pipefail\n          python -I -B -S - <<\'PY\'\n          import hashlib\n          from pathlib import Path\n          import sys\n          import types\n\n          assert sys.version_info[:3] == (3, 15, 3)\n          files = {\n              "tools/ci/prepare_hosted_tools.py": (23773, "d2eb427d71c56a30e1d477da2aa3d2796be799a6716167467150554d0833cf15"),\n              "tools/ci/clang_sarif_observation.py": (9569, "b1be943f135e60fee3916b4050ed476176148a6221a0500ea8c46f5b8b043c09"),\n              "tools/ci/clang_known_calibration.py": (42450, "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec"),\n              "tools/ci/test_clang_known_calibration.py": (16210, "115ff77fc17ae2d9572ee49608d243ad4351d00425c9cf03e42faddf22b8e370"),\n              "tools/ci/flitz_unreaped_direct_child.py": (4186, "ff987c3019b1f5d5d15e553754bfe34636dbb4273f0629c582ba9acad3c649ff"),\n          }\n          for name, (size, digest) in files.items():\n              p = Path(name)\n              assert p.is_file() and not p.is_symlink() and p.resolve() == Path.cwd() / p\n              raw = p.read_bytes()\n              assert len(raw) == size and hashlib.sha256(raw).hexdigest() == digest\n              compile(raw, name, "exec", dont_inherit=True, optimize=0)\n          name = "tools/ci/test_clang_known_calibration.py"\n          raw = Path(name).read_bytes()\n          assert (len(raw), hashlib.sha256(raw).hexdigest()) == files[name]\n          sys.argv = [name, "tools/ci/clang_known_calibration.py", "tools/ci/clang_sarif_observation.py"]\n          scope = {"__name__": "__main__", "__file__": name}\n          exec(compile(raw, name, "exec", dont_inherit=True, optimize=0), scope)\n          PY\n'),
        (b'          assert len(raw) == 47348 and hashlib.sha256(raw).hexdigest() == "6a4803348666bc08127d3d1cf587321fedf17b0fa090d054502bc3360362df92"\n', b'          assert len(raw) == 42450 and hashlib.sha256(raw).hexdigest() == "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec"\n'),
    )
    for live, previous in controls:
        need(raw.count(live) >= 1)
        try:
            live_dynamic_policy_workflow_fixture(raw.replace(live, previous, 1))
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 2)
    print("CLANG_FS_CURRENT_NATIVE_POLICY_WORKFLOW_SYNTHETIC positives=1 refused=2 supplier=NO")
    return projected


def supplier_policy_workflow_fixture(raw):
    """Exact current live supplier pin lines; restore only the prior qualified fixture."""
    changes = (
        (b'              "tools/ci/clang_known_calibration.py": (42450, "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec"),\n', b'              "tools/ci/clang_known_calibration.py": (42450, "87cf7266db0d59e3d91a83ee3ab91c542fb77ed9b3f8322e5851b80df26d4926"),\n', 1),
        (b'              "tools/ci/clang_known_calibration.py": (42450, "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec", "69cf56cafe38f95dc3c764e8fedbf3c10e64e2ed"),\n', b'              "tools/ci/clang_known_calibration.py": (42450, "87cf7266db0d59e3d91a83ee3ab91c542fb77ed9b3f8322e5851b80df26d4926", "6800b1932a7fedf08b149db5fad647828bc2439f"),\n', 1),
        (b'          assert len(raw) == 42450 and hashlib.sha256(raw).hexdigest() == "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec"\n', b'          assert len(raw) == 42450 and hashlib.sha256(raw).hexdigest() == "87cf7266db0d59e3d91a83ee3ab91c542fb77ed9b3f8322e5851b80df26d4926"\n', 1),
        (b'              "tools/ci/clang_fs_l0_configure.py": (37371, "28d9b71e742edb965a55d515ce9568f3c4f07894668adf7696d8a4aa46b73556", "30bf3ac84ebdce52eaa69a1a386a6927ff439a00"),\n', b'              "tools/ci/clang_fs_l0_configure.py": (37371, "8c35946ee91d8d46f6203ee6a8493d75ac4b893c3958df91db5839b48d9b7b7e", "f63d02f972881c1e37a9ef774f0c7316597288f2"),\n', 1),
        (b'          assert len(raw) == 37371 and hashlib.sha256(raw).hexdigest() == "28d9b71e742edb965a55d515ce9568f3c4f07894668adf7696d8a4aa46b73556"\n', b'          assert len(raw) == 37371 and hashlib.sha256(raw).hexdigest() == "8c35946ee91d8d46f6203ee6a8493d75ac4b893c3958df91db5839b48d9b7b7e"\n', 1),
        (b'              "tools/ci/clang_fs_l0_analyzer.py": (77587, "0633caec0aaed700aeaa3931114898568fdf2b11d0ca000ea386c3495150cc96"),\n', b'              "tools/ci/clang_fs_l0_analyzer.py": (77587, "1bd5c4f068acbe3192bc5e4f3c5c2a4fa5959a8bd0d45466b91565a71a274c65"),\n', 1),
        (b'              "tools/ci/clang_fs_l0_analyzer.py": (77587, "0633caec0aaed700aeaa3931114898568fdf2b11d0ca000ea386c3495150cc96", "32492dbe9e45d6d9da01d60146986ebf69e10dc4"),\n', b'              "tools/ci/clang_fs_l0_analyzer.py": (77587, "1bd5c4f068acbe3192bc5e4f3c5c2a4fa5959a8bd0d45466b91565a71a274c65", "5cb6daec9ae947eaea98289f953d1ecb3e17a511"),\n', 2),
        (b'          assert len(raw) == 77587 and hashlib.sha256(raw).hexdigest() == "0633caec0aaed700aeaa3931114898568fdf2b11d0ca000ea386c3495150cc96"\n', b'          assert len(raw) == 77587 and hashlib.sha256(raw).hexdigest() == "1bd5c4f068acbe3192bc5e4f3c5c2a4fa5959a8bd0d45466b91565a71a274c65"\n', 1),
        (b'              "tools/ci/test_clang_known_calibration.py": (16210, "115ff77fc17ae2d9572ee49608d243ad4351d00425c9cf03e42faddf22b8e370"),\n', b'              "tools/ci/test_clang_known_calibration.py": (16210, "ae8efc3222fd20548c8c288bc93622fc941a4df88b98bc4ebbabc297419a1db0"),\n', 1),
        (b'              "tools/ci/test_clang_fs_l0_analyzer.py": (44395, "c50aa7c71cfc479bd577a69a6fcfe0111758c077176bcda17e3601d39137e70e"),\n', b'              "tools/ci/test_clang_fs_l0_analyzer.py": (44395, "2a74b63bd46c28f05be96d43bfd61d22a08cad89ca0036516db580bb54110c94"),\n', 1),
        (b'          assert len(raw) == 1033763 and hashlib.sha256(raw).hexdigest() == "bd572e133980e5c0a3837f1ef541c437a34d5dd135159a5ac89fe3ebb469af70"\n', b'          assert len(raw) == 1033557 and hashlib.sha256(raw).hexdigest() == "029377ed2b5b5e77dd8971089bc58693199efebf2906c4d7ab411e85d870cdb6"\n', 1),
    )
    current = raw
    for new, old, copies in changes:
        need(raw.count(new) == copies and old not in raw)
        raw = raw.replace(new, old)
    reverse = raw
    for new, old, copies in reversed(changes):
        need(reverse.count(old) == copies and new not in reverse)
        reverse = reverse.replace(old, new)
    need(reverse == current)
    return raw


def supplier_policy_workflow_controls(raw):
    projected = supplier_policy_workflow_fixture(raw)
    refused = 0
    for live, previous in (
        (b'              "tools/ci/clang_known_calibration.py": (42450, "5a14a18ef60689c2971a7aa6290d963077754418c1a54b1c15516de691135fec"),\n', b'              "tools/ci/clang_known_calibration.py": (42450, "87cf7266db0d59e3d91a83ee3ab91c542fb77ed9b3f8322e5851b80df26d4926"),\n'),
        (b'          assert len(raw) == 1033763 and hashlib.sha256(raw).hexdigest() == "bd572e133980e5c0a3837f1ef541c437a34d5dd135159a5ac89fe3ebb469af70"\n', b'          assert len(raw) == 1033557 and hashlib.sha256(raw).hexdigest() == "029377ed2b5b5e77dd8971089bc58693199efebf2906c4d7ab411e85d870cdb6"\n'),
    ):
        need(raw.count(live) == 1)
        try:
            supplier_policy_workflow_fixture(raw.replace(live, previous, 1))
        except AssertionError:
            refused += 1
        else:
            need(False)
    need(refused == 2)
    print("CLANG_FS_CURRENT_SUPPLIER_POLICY_WORKFLOW_SYNTHETIC positives=1 refused=2 supplier=NO")
    return projected


def summary_workflow_fixture(raw):
    """Validate the live summary shape inputs, then restore only the frozen fixture spans."""
    # The preceding fixture inverse independently verified the exact prior workflow.
    own_pin = b'(166078, "2a1257d2bdea49b65ccb19e33b366fcd71127a37120664157c01e8ab2f6626f2", "5453a49751943c70c6c82ac6f0ade9f90a62f80e")'
    changes = (
        (b'(247768, "962302036bd514f7485bd45b9cd41e37ac5be4f4224403da8393039d052eba30", "0b26f4ed3fec55e9913a0ded4f69e34c52551fd9")', b'(247757, "2191e563501d1ccf38d26d14cb16e9ce71589b569e8a3993e75bfced741f761a", "b7a81f6a525f8959c388b1d22e2cfd9a84688677")', 2),
        (b'(479535, "95b967be21a06704c71a635457c9b626cb9e81a3889d7fb2a635b3a1c60a2d3e", "cf581b65ab3cde2b80e8257a8cc282b348e40f27")', b'(474327, "b44b38f02601d02f863dc067f05a214759d184fa9845e54b0bb9c510f21a893e", "620bda7c54842fe05035805d04e5eac96f335c52")', 1),
        (own_pin, b'(145559, "840c4cbf8dc930d6e0622136cdb2cc233988cb3257d636f3aabefda201a76b96", "08e9989981a663c715f3554cec16458350f086f7")', 1),
        (b'          fixture.SUMMARY_POLICY = bodies[route_policy]\n          fixture.POLICY = fixture.summary_qa_prior_route_policy(fixture.SUMMARY_POLICY)\n', b'          fixture.POLICY = bodies[route_policy]\n', 1),
    )
    current = raw
    for new, old, copies in changes:
        need(raw.count(new) == copies and old not in raw)
        raw = raw.replace(new, old)
    reverse = raw
    for new, old, copies in reversed(changes):
        need(reverse.count(old) == copies and new not in reverse)
        reverse = reverse.replace(old, new)
    need(reverse == current)
    return raw


def main(sparse_inputs=None, projections=None):
    need(len(sys.argv)==3 and sys.flags.isolated and sys.flags.dont_write_bytecode and sys.flags.no_site)
    file=Path(sys.argv[1])
    raw=file.read_bytes()
    need((len(raw),hashlib.sha256(raw).hexdigest())==PIN)
    gate_raw=raw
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
    live_workflow = Path(sys.argv[2]).read_bytes()
    prior_v64_raw, prior_v64_sparse, prior_v64_payloads = v65_pin_usn_source_inverse(
        live_workflow, sparse_inputs, projections)
    prior_v63_raw, prior_v63_sparse, prior_v63_payloads = v64_ordinary_lifecycle_source_inverse(
        prior_v64_raw, prior_v64_sparse, prior_v64_payloads, prior_fixture=True)
    prior_v62_raw, prior_v62_sparse, prior_v62_payloads = v63_directory_path_source_inverse(
        prior_v63_raw, prior_v63_sparse, prior_v63_payloads, prior_fixture=True)
    prior_v61_raw, prior_v61_sparse, prior_v61_payloads = v62_post_unregister_continuity_inverse(
        prior_v62_raw, prior_v62_sparse, prior_v62_payloads, prior_fixture=True)
    prior_v60_raw, prior_v60_sparse, prior_v60_payloads = v61_current_workflow_inverse(
        prior_v61_raw, prior_v61_sparse, prior_v61_payloads, prior_fixture=True)
    prior_v59_raw, prior_v59_sparse, prior_v59_payloads = v60_current_workflow_inverse(
        prior_v60_raw, prior_v60_sparse, prior_v60_payloads, prior_fixture=True)
    previous_workflow = workflow_payload_extraction_controls(prior_v59_raw, prior_v59_payloads, prior_fixture=True)
    v59_sparse_material_controls(previous_workflow, prior_v59_sparse)
    prior_workflow = portable_ui_v59_workflow_controls(previous_workflow, prior_fixture=True)
    workflow_raw=summary_workflow_fixture(supplier_policy_workflow_controls(live_dynamic_policy_workflow_controls(frozen_policy_anchor_workflow_controls(prior_workflow, mod, projected_prior=True))))
    raw=full8_r2_legacy_fixture(workflow_raw, gate_raw, mod)
    inline_join(raw)
    dynamic_workflow_controls(raw)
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
        (b'full8_row["before_shape_sha256"] == "b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa"',b'full8_row["before_shape_sha256"] == "'+b'0'*64+b'"'),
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
    main(globals().get("SPARSE_MATERIAL_INPUTS"), globals().get("PROJECTION_EXTRACTION_INPUTS"))
