"""Synthetic configured-row composition plus actual retained source-data qualification.
No CMake, compiler, scanner or application execution.
"""
import copy
import hashlib
import json
import pathlib
import os
import re
import sys
import types

GATE_BYTES = 162406
GATE_SHA = "9ebba58dd7c3b8f606c52bf9866a3db47ee20ff54ee7fb30239da95a3012c64f"
MATERIAL_PIN = (123510, "16b9218336d80c033f2d7ecebe3096baec65afd392ff90f5d5446f71128753aa")
OBSERVER_PIN = (31590, "f1d1dfda56ecc42f60f1ed2930c8cd4371df75b9ac2a06b44266bb32e6f1d355")
V54_ENROLLMENT_PIN = (120178, "7f0636da0e87038a94f6e3842277c12f34e655c226a4883ef484e26adb93fe80")
V55_ENROLLMENT_PIN = (120668, "bb847077eb28c764d2ecfc282248c34a557a159ed4938f703caadfabbd064bf0")
V56_ENROLLMENT_PIN = (121542, "12195d65ff42fe1c1921e88fd023c7daa1998a350c1d80c020f2fa5723723132")
V57_ENROLLMENT_PIN = (121894, "090ffda7b84dde7d65b344ceec674a2a66599f4779db2f11b2d035614915c8ef")
ENROLLMENT_PIN = (122174, "43b2e462ce30f550747933e5814118167da2f3ec2e8778f80e2157efd6aab6ba")
CALIBRATION_PIN = (42450, "7c2832df24b0ff8616b2bd90f1ea9f10274c12272b2090517eaa1996606c1b98")
CONFIGURE_PIN = (37371, "506fdddfe6374a48442bd9e5d6cf92e0aca3fe9f22937fa773b0338d54f5f7c8")


def need(ok):
    if not ok:
        raise AssertionError("L0 profile fixture")


def exact_source(path, pin):
    need(path.is_absolute() and path.resolve(strict=True) == path and path.is_file()
         and not path.is_symlink() and path.stat().st_size == pin[0])
    raw = path.read_bytes()
    need(len(raw) == pin[0] and hashlib.sha256(raw).hexdigest() == pin[1])
    return raw


def load_gate(path, pin, name):
    raw = exact_source(path, pin)
    mod = types.ModuleType(name)
    mod.__file__ = str(path)
    sys.modules[name] = mod
    exec(compile(raw, str(path), "exec", dont_inherit=True, optimize=0), mod.__dict__)
    return mod


def synthetic_capture(doc, *, extended=False, receipts=False):
    need(type(extended) is bool and type(receipts) is bool and not (extended and receipts))
    targets, units = (113, 172) if receipts else (111, 170) if extended else (107, 166)
    src, build, reports = "/owned/source", "/owned/source/build-portable", "/owned/reports"
    compiler = {"c": "/qualified/llvm/bin/clang", "cxx": "/qualified/llvm/bin/clang++"}
    subject = {"source_root": src, "build_root": build, "report_root": reports,
               "compiler": compiler, "include_roots": [src + "/" + x for x in doc["includes"]],
               "expected": []}
    rows = []
    for number, (target, path, lang, obj, flags) in enumerate(sorted(doc["configured"], key=lambda r:r[3])):
        source, output = src + "/" + path, build + "/" + obj
        report = reports + f"/unit-{number:05d}.sarif"
        subject["expected"].append({"source": source, "output": output, "language": lang, "target": target})
        argv = [compiler[lang], *[x.replace("@SOURCE@", src) for x in flags],
                "--analyze", "-Xanalyzer", "-analyzer-output=sarif", "-o", report, source]
        rows.append({"source": source, "target": target, "object": output, "directory": build,
                     "report": report, "argv": argv})
    cfg = {"state": "SELECTED_CMAKE_CONFIGURATION_CONSISTENCY_ONLY",
           "complete_repository_coverage": "UNASSESSED", "selected_targets": targets,
           "selected_units": units, "all_configured_targets": targets, "subject": subject,
           "admission": {"state": "ADMISSION_CONSISTENCY_ONLY_NO_EXECUTION",
                         "whole_repository_coverage": "UNASSESSED", "selected_units": units,
                         "rows": rows}}
    cap = {"state": "SELECTED_FS_CONFIGURATION_SOURCE_CUSTODY_ONLY",
           "repository_coverage": "UNASSESSED", "configuration": cfg}
    cache = {name: ("BOOL", value) for name, value in doc["options"].items()}
    cache.update({"FLITZFS_DOKAN_SDK": ("PATH", ""),
                  "CMAKE_EXPORT_COMPILE_COMMANDS": ("BOOL", "ON"),
                  "CMAKE_BUILD_TYPE": ("STRING", "Release"),
                  "CMAKE_GENERATOR": ("INTERNAL", "Unix Makefiles"),
                  "CMAKE_HOME_DIRECTORY": ("INTERNAL", src),
                  "CMAKE_CACHEFILE_DIR": ("INTERNAL", build),
                  "CMAKE_C_COMPILER": ("FILEPATH", compiler["c"]),
                  "CMAKE_CXX_COMPILER": ("FILEPATH", compiler["cxx"])})
    raw_cache = "".join(name + ":" + kind + "=" + value + "\n" for name,(kind,value) in cache.items()).encode()
    return cap, raw_cache


def synthetic_controls(gate, raw, static_raw, obs, material_gate):
    material = obs["bodies"]
    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    capture, cache = synthetic_capture(doc)
    result = gate.verify_current_configured(capture, raw, static_raw, obs, material_gate, cache)
    need(result["selected_rows"] == 166 and result["selected_targets"] == 107
         and result["source_material_bytes"] == doc["counts"]["materialBytes"]
         and result["selected_distinct_tu"] == 158
         and result["not_configured_tu"] == 99 and result["headers_dependency_coverage_unassessed"] == 239
         and result["source_material_roles"] == 527
         and result["dispositions"]["tests/store_entitlement_gate_tests.cpp"] == "NOT_CONFIGURED_IN_L0"
         and result["dispositions"]["include/flitz/commerce/store_entitlement_gate.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["src/windows/fixed_carrier_worker_transport.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and "tests/commerce/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["tests/aead_envelope_preflight_tests.cpp"] == "NOT_CONFIGURED_IN_L0"
         and result["dispositions"]["include/flitz/research/aead_envelope_preflight.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and "tests/aead/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["src/windows/fixed_carrier_bridge.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_transfer_stage_a_fixture.cpp"] == "NOT_CONFIGURED_IN_L0"
         and result["dispositions"]["tests/h10_transfer_stage_a.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and "tests/h10/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["src/windows/fixed_carrier_output_transfer.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_transfer_output_stage_b1.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_transfer_output_stage_b1_fixture.cpp"] == "NOT_CONFIGURED_IN_L0"
         and "tests/h10b/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["tests/h10_transfer_stage_b2_backing.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_transfer_stage_b2_fixture.cpp"] == "NOT_CONFIGURED_IN_L0"
         and result["dispositions"]["tests/h10_transfer_stage_b2_trace.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_transfer_stage_b2_trace_controls.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_transfer_stage_b2_transport.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and "tests/h10b2/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["src/windows/fixed_carrier_controller_observer.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_transfer_stage_c1_controls.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_transfer_stage_c1_transport.hpp"]
             == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and "tests/h10c1/CMakeLists.txt" not in result["dispositions"]
         and "tests/h10c2/CMakeLists.txt" not in result["dispositions"]
         and "tests/h10c3/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["tests/h10_c4_durable_receipt.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4b_journal_transport.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4b_native_journal.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/hosted_h10_c4_durable_receipt_controls.cpp"] == "NOT_CONFIGURED_IN_L0"
         and result["dispositions"]["tests/hosted_h10_c4b_native_journal.cpp"] == "NOT_CONFIGURED_IN_L0"
         and "tests/h10c4b/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["tests/h10_c4c_controller_side.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4c_controller_transport.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4c_final_cold.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4c_initial_cold.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4c_journal_process.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4c_journal_roles.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4c_journal_transport.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4c_mounted_journal.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and "tests/h10c4c/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["tests/h10_c4d_native_protected_witness.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4d_native_witness_scenario.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4d_protected_witness_transport.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/h10_c4d_witness_model.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and "tests/h10c4d/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["tests/hosted_h10_c4d_native_protected_witness.cpp"] == "NOT_CONFIGURED_IN_L0"
         and result["dispositions"]["tests/hosted_h10_c4d_witness_model_controls.cpp"] == "NOT_CONFIGURED_IN_L0"
         and result["dispositions"]["tests/h10_c4e_anchor_model.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/hosted_h10_c4e_anchor_model_controls.cpp"] == "NOT_CONFIGURED_IN_L0"
         and all(result["dispositions"][path] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
                 for path, kind in gate.H10_STAGE_C4E_B1_AUTHORITY if kind == "header")
         and result["dispositions"]["tests/hosted_h10_c4e_native_anchor.cpp"] == "NOT_CONFIGURED_IN_L0"
         and "tests/h10c4e/CMakeLists.txt" not in result["dispositions"]
         and result["actors_executed_by_this_gate"] is False
         and result["repository_coverage"] == result["analyzer_coverage"] == "UNASSESSED")
    refused = 0

    def reject(c=capture, p=raw, x=cache, m=material):
        nonlocal refused
        try:
            gate.verify_current_configured(c, p, static_raw, {**obs, "bodies": m},
                                           material_gate, x)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible profile")

    def change(parts, value):
        c = copy.deepcopy(capture)
        row = c
        for key in parts[:-1]:
            row = row[key]
        row[parts[-1]] = value
        reject(c=c)

    cfg = capture["configuration"]
    subj = cfg["subject"]
    a = cfg["admission"]["rows"]
    reject(p=raw[:-1] + b" ")
    reject(m={k:v for k,v in material.items() if k != "CMakeLists.txt"})
    reject(m={k:v for k,v in material.items() if k != "tests/test_legacy_migration_compressed.cpp"})
    reject(m={k:v for k,v in material.items() if k != "src/block_iscsi_controlled_authority_v1.hpp"})
    reject(m={k:v for k,v in material.items() if k != "src/windows/fixed_carrier_vhd.hpp"})
    reject(m={k:v for k,v in material.items() if k != "tests/test_block_iscsi_controlled_authority_v1.cpp"})
    reject(m={**material, "CMakeLists.txt": material["CMakeLists.txt"] + b"\n"})
    reject(m={**material, "extra.cpp": b"x"})
    reject(x=cache.replace(b"FLITZFS_WITH_ZSTD:BOOL=OFF", b"FLITZFS_WITH_ZSTD:BOOL=ON"))
    reject(x=cache.replace(b"FLITZFS_BUILD_LEGACY_CODEC_RESEARCH:BOOL=OFF",
                           b"FLITZFS_BUILD_LEGACY_CODEC_RESEARCH:BOOL=ON"))
    reject(x=cache + b"CMAKE_TOOLCHAIN_FILE:FILEPATH=/foreign\n")
    reject(x=cache + b"CMAKE_BUILD_TYPE:STRING=Release\n")
    reject(x=cache.replace(b"CMAKE_CXX_COMPILER:FILEPATH=/qualified/llvm/bin/clang++",
                           b"CMAKE_CXX_COMPILER:FILEPATH=/foreign/clang++"))
    reject(x=cache.replace(b"CMAKE_EXPORT_COMPILE_COMMANDS:BOOL=ON", b"CMAKE_EXPORT_COMPILE_COMMANDS:BOOL=OFF"))
    change(("state",), "OBSERVED")
    change(("configuration", "selected_units"), True)
    change(("configuration", "selected_targets"), 103)
    change(("configuration", "subject", "include_roots"), subj["include_roots"][:-1])
    change(("configuration", "subject", "expected"), subj["expected"][:-1] + [subj["expected"][0]])
    change(("configuration", "admission", "rows"), a[:-1])
    change(("configuration", "admission", "rows", 0, "target"), "foreign")
    change(("configuration", "admission", "rows", 0, "object"), a[1]["object"])
    change(("configuration", "admission", "rows", 0, "directory"), "/outside")
    change(("configuration", "admission", "rows", 0, "report"), a[1]["report"])
    change(("configuration", "admission", "rows", 0, "argv"), [*a[0]["argv"][:1], "-Wno-everything", *a[0]["argv"][1:]])
    change(("configuration", "admission", "rows", 0, "argv"), [*a[0]["argv"][:-6], "-c", *a[0]["argv"][-5:]])
    reject(x=cache.replace(b"FLITZFS_BUILD_FIXED_CARRIER_RESEARCH:BOOL=OFF",
                           b"FLITZFS_BUILD_FIXED_CARRIER_RESEARCH:BOOL=ON"))
    reject(x=cache.replace(b"FLITZFS_BUILD_HOSTED_DOKAN_CARRIER:BOOL=OFF",
                           b"FLITZFS_BUILD_HOSTED_DOKAN_CARRIER:BOOL=ON"))
    reject(x=cache.replace(b"FLITZFS_DOKAN_SDK:PATH=", b"FLITZFS_DOKAN_SDK:PATH=/foreign"))
    # Each newly enrolled body is mandatory despite being outside this selected
    # configured graph. A fully coherent forged capture still cannot select it.
    standalone_paths = {path for path, _ in gate.STANDALONE_AUTHORITY}
    need(standalone_paths == {"include/flitz/commerce/store_entitlement_gate.hpp",
                              "tests/commerce/CMakeLists.txt",
                              "tests/store_entitlement_gate_tests.cpp"})
    for path in sorted(standalone_paths):
        reject(m={k:v for k,v in material.items() if k != path})
    one = "tests/store_entitlement_gate_tests.cpp"
    body = material[one]
    reject(m={**material, one: bytes([body[0] ^ 1]) + body[1:]})
    def reject_forged_source(path):
        forged = copy.deepcopy(doc)
        for row in forged["configured"]:
            if row[2] == "cxx":
                row[1] = path
                row[3] = "CMakeFiles/" + row[0] + ".dir/" + path + ".o"
                break
        bad_capture, _ = synthetic_capture(forged)
        reject(c=bad_capture)

    reject_forged_source(one)
    worker = "src/windows/fixed_carrier_worker_transport.hpp"
    need(gate.WORKER_TRANSPORT_HEADER_AUTHORITY == (worker,))
    reject(m={k:v for k,v in material.items() if k != worker})
    body = material[worker]
    reject(m={**material, worker: bytes([body[0] ^ 1]) + body[1:]})
    reject_forged_source(worker)
    aead_paths = {path for path, _ in gate.AEAD_STRUCTURAL_AUTHORITY}
    need(gate.AEAD_STRUCTURAL_AUTHORITY == (
        ("include/flitz/research/aead_envelope_preflight.hpp", "header"),
        ("tests/aead/CMakeLists.txt", "cmake"),
        ("tests/aead_envelope_preflight_tests.cpp", "potential-TU"),
    ))
    for path in sorted(aead_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    bridge = "src/windows/fixed_carrier_bridge.hpp"
    need(gate.BRIDGE_HEADER_AUTHORITY == (bridge,))
    reject(m={k:v for k,v in material.items() if k != bridge})
    body = material[bridge]
    reject(m={**material, bridge: bytes([body[0] ^ 1]) + body[1:]})
    reject_forged_source(bridge)
    h10_paths = {path for path, _ in gate.H10_STAGE_A_AUTHORITY}
    need(gate.H10_STAGE_A_AUTHORITY == (
        ("tests/h10/CMakeLists.txt", "cmake"),
        ("tests/h10_transfer_stage_a.hpp", "header"),
        ("tests/h10_transfer_stage_a_fixture.cpp", "potential-TU"),
    ))
    for path in sorted(h10_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    h10b_paths = {path for path, _ in gate.H10_STAGE_B1_AUTHORITY}
    need(gate.H10_STAGE_B1_AUTHORITY == (
        ("src/windows/fixed_carrier_output_transfer.hpp", "header"),
        ("tests/h10_transfer_output_stage_b1.hpp", "header"),
        ("tests/h10_transfer_output_stage_b1_fixture.cpp", "potential-TU"),
        ("tests/h10b/CMakeLists.txt", "cmake"),
    ))
    for path in sorted(h10b_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    h10b2_paths = {path for path, _ in gate.H10_STAGE_B2_AUTHORITY}
    need(gate.H10_STAGE_B2_AUTHORITY == (
        ("tests/h10_transfer_stage_b2_backing.hpp", "header"),
        ("tests/h10_transfer_stage_b2_fixture.cpp", "potential-TU"),
        ("tests/h10_transfer_stage_b2_trace.hpp", "header"),
        ("tests/h10_transfer_stage_b2_trace_controls.hpp", "header"),
        ("tests/h10_transfer_stage_b2_transport.hpp", "header"),
        ("tests/h10b2/CMakeLists.txt", "cmake"),
    ))
    for path in sorted(h10b2_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    h10c1_paths = {path for path, _ in gate.H10_STAGE_C1_AUTHORITY}
    need(gate.H10_STAGE_C1_AUTHORITY == (
        ("src/windows/fixed_carrier_controller_observer.hpp", "header"),
        ("tests/h10_transfer_stage_c1_controls.hpp", "header"),
        ("tests/h10_transfer_stage_c1_transport.hpp", "header"),
        ("tests/h10c1/CMakeLists.txt", "cmake"),
    ))
    for path in sorted(h10c1_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    h10c2_paths = {path for path, _ in gate.H10_STAGE_C2_AUTHORITY}
    need(gate.H10_STAGE_C2_AUTHORITY == (("tests/h10c2/CMakeLists.txt", "cmake"),))
    for path in sorted(h10c2_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    h10c3_paths = {path for path, _ in gate.H10_STAGE_C3_AUTHORITY}
    need(gate.H10_STAGE_C3_AUTHORITY == (("tests/h10c3/CMakeLists.txt", "cmake"),))
    for path in sorted(h10c3_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    h10c4b_paths = {path for path, _ in gate.H10_STAGE_C4B_AUTHORITY}
    need(gate.H10_STAGE_C4B_AUTHORITY == (
        ("tests/h10_c4_durable_receipt.hpp", "header"),
        ("tests/h10_c4b_journal_transport.hpp", "header"),
        ("tests/h10_c4b_native_journal.hpp", "header"),
        ("tests/h10c4b/CMakeLists.txt", "cmake"),
        ("tests/hosted_h10_c4_durable_receipt_controls.cpp", "potential-TU"),
        ("tests/hosted_h10_c4b_native_journal.cpp", "potential-TU"),
    ))
    for path in sorted(h10c4b_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    h10c4c_paths = {path for path, _ in gate.H10_STAGE_C4C_AUTHORITY}
    need(gate.H10_STAGE_C4C_AUTHORITY == (
        ("tests/h10_c4c_controller_side.hpp", "header"),
        ("tests/h10_c4c_controller_transport.hpp", "header"),
        ("tests/h10_c4c_final_cold.hpp", "header"),
        ("tests/h10_c4c_initial_cold.hpp", "header"),
        ("tests/h10_c4c_journal_process.hpp", "header"),
        ("tests/h10_c4c_journal_roles.hpp", "header"),
        ("tests/h10_c4c_journal_transport.hpp", "header"),
        ("tests/h10_c4c_mounted_journal.hpp", "header"),
        ("tests/h10c4c/CMakeLists.txt", "cmake"),
    ))
    for path in sorted(h10c4c_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    need(refused == 151)
    h10c4d_paths = {path for path, _ in gate.H10_STAGE_C4D_AUTHORITY}
    need(gate.H10_STAGE_C4D_AUTHORITY == (
        ("tests/h10_c4d_native_protected_witness.hpp", "header"),
        ("tests/h10_c4d_native_witness_scenario.hpp", "header"),
        ("tests/h10_c4d_protected_witness_transport.hpp", "header"),
        ("tests/h10_c4d_witness_model.hpp", "header"),
        ("tests/h10c4d/CMakeLists.txt", "cmake"),
        ("tests/hosted_h10_c4d_native_protected_witness.cpp", "potential-TU"),
        ("tests/hosted_h10_c4d_witness_model_controls.cpp", "potential-TU"),
    ))
    for path in sorted(h10c4d_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    need(refused == 172)
    h10c4e_a1_paths = {path for path, _ in gate.H10_STAGE_C4E_A1_AUTHORITY}
    need(gate.H10_STAGE_C4E_A1_AUTHORITY == (
        ("tests/h10_c4e_anchor_model.hpp", "header"),
        ("tests/hosted_h10_c4e_anchor_model_controls.cpp", "potential-TU"),
    ))
    for path in sorted(h10c4e_a1_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    need(refused == 178)
    h10c4e_b1_paths = {path for path, _ in gate.H10_STAGE_C4E_B1_AUTHORITY}
    need(gate.H10_STAGE_C4E_B1_AUTHORITY == (
        ("tests/h10_c4e_anchor_transport.hpp", "header"),
        ("tests/h10_c4e_native_anchor.hpp", "header"),
        ("tests/h10_c4e_native_anchor_scenario.hpp", "header"),
        ("tests/h10c4e/CMakeLists.txt", "cmake"),
        ("tests/hosted_h10_c4e_native_anchor.cpp", "potential-TU"),
    ))
    for path in sorted(h10c4e_b1_paths):
        reject(m={k:v for k,v in material.items() if k != path})
        body = material[path]
        reject(m={**material, path: bytes([body[0] ^ 1]) + body[1:]})
        reject_forged_source(path)
    need(refused == 193)

    # Reconstruct the preceding v18 base, extended, and receipt graphs
    # synthetically; none is a claim of historical native custody.
    preceding_v18 = copy.deepcopy(doc)
    preceding_v18["material"] = [row for row in doc["material"] if row[0] not in h10c4e_b1_paths]
    preceding_v18["sourceCensus"] = [row for row in doc["sourceCensus"] if row[0] not in h10c4e_b1_paths]
    preceding_v18["cmakeCensus"] = [row for row in doc["cmakeCensus"] if row[0] not in h10c4e_b1_paths]
    preceding_v18_material = {k:v for k,v in material.items() if k not in h10c4e_b1_paths}
    preceding_v18["counts"].update(material=522, materialBytes=sum(len(v) for v in preceding_v18_material.values()),
                                    sourceRoles=492, potentialTU=256, headers=236, notConfiguredTU=98,
                                    stagedConventional=491, cmakeRoles=18, stagedCmake=16)
    prior_v18_authority = (
        gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
        gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
        gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY,
        gate.H10_STAGE_C1_AUTHORITY, gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
        gate.H10_STAGE_C4B_AUTHORITY, gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY,
        gate.H10_STAGE_C4E_A1_AUTHORITY)
    previous_v18 = gate._verify_configured(capture, preceding_v18, cache, preceding_v18_material,
                                           *prior_v18_authority)
    need(previous_v18["source_material_roles"] == 522 and previous_v18["not_configured_tu"] == 98
         and previous_v18["headers_dependency_coverage_unassessed"] == 236
         and previous_v18["selected_distinct_tu"] == 158
         and not h10c4e_b1_paths.intersection(previous_v18["dispositions"]))
    for previous_policy, mode, graph in (
        (gate.extended_policy(preceding_v18), "extended", (170, 111, 162, 94)),
        (gate.receipt_extended_policy(preceding_v18), "receipts", (172, 113, 164, 92)),
    ):
        prior_capture, prior_cache = synthetic_capture(previous_policy, extended=mode == "extended",
                                                        receipts=mode == "receipts")
        previous_graph = gate._verify_configured(prior_capture, preceding_v18, prior_cache, preceding_v18_material,
                                                  *prior_v18_authority, extended=mode == "extended",
                                                  receipts=mode == "receipts")
        need(tuple(previous_graph[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                                    "not_configured_tu")) == graph
             and previous_graph["source_material_roles"] == 522
             and previous_graph["headers_dependency_coverage_unassessed"] == 236
             and not h10c4e_b1_paths.intersection(previous_graph["dispositions"]))

    # Reconstruct the preceding v17 base, extended, and receipt graphs
    # synthetically; none is a claim of historical native custody.
    preceding_v17 = copy.deepcopy(preceding_v18)
    preceding_v17["material"] = [row for row in preceding_v18["material"] if row[0] not in h10c4e_a1_paths]
    preceding_v17["sourceCensus"] = [row for row in preceding_v18["sourceCensus"] if row[0] not in h10c4e_a1_paths]
    preceding_v17["cmakeCensus"] = [row for row in preceding_v18["cmakeCensus"] if row[0] not in h10c4e_a1_paths]
    preceding_v17_material = {k:v for k,v in preceding_v18_material.items() if k not in h10c4e_a1_paths}
    preceding_v17["counts"].update(material=520, materialBytes=sum(len(v) for v in preceding_v17_material.values()),
                                    sourceRoles=490, potentialTU=255, headers=235, notConfiguredTU=97,
                                    stagedConventional=489, cmakeRoles=18, stagedCmake=16)
    prior_v17_authority = (
        gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
        gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
        gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY,
        gate.H10_STAGE_C1_AUTHORITY, gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
        gate.H10_STAGE_C4B_AUTHORITY, gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY)
    previous_v17 = gate._verify_configured(capture, preceding_v17, cache, preceding_v17_material,
                                           *prior_v17_authority)
    need(previous_v17["source_material_roles"] == 520 and previous_v17["not_configured_tu"] == 97
         and previous_v17["headers_dependency_coverage_unassessed"] == 235
         and previous_v17["selected_distinct_tu"] == 158
         and not h10c4e_a1_paths.intersection(previous_v17["dispositions"]))
    for previous_policy, mode, graph in (
        (gate.extended_policy(preceding_v17), "extended", (170, 111, 162, 93)),
        (gate.receipt_extended_policy(preceding_v17), "receipts", (172, 113, 164, 91)),
    ):
        prior_capture, prior_cache = synthetic_capture(previous_policy, extended=mode == "extended",
                                                        receipts=mode == "receipts")
        previous_graph = gate._verify_configured(prior_capture, preceding_v17, prior_cache, preceding_v17_material,
                                                  *prior_v17_authority, extended=mode == "extended",
                                                  receipts=mode == "receipts")
        need(tuple(previous_graph[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                                    "not_configured_tu")) == graph
             and previous_graph["source_material_roles"] == 520
             and previous_graph["headers_dependency_coverage_unassessed"] == 235
             and not h10c4e_a1_paths.intersection(previous_graph["dispositions"]))

    # Reconstruct preceding v16 through v4 composition geometries from current
    # held bodies. This is synthetic projection, not historical custody.
    preceding_v16 = copy.deepcopy(preceding_v17)
    preceding_v16["material"] = [row for row in preceding_v17["material"] if row[0] not in h10c4d_paths]
    preceding_v16["sourceCensus"] = [row for row in preceding_v17["sourceCensus"] if row[0] not in h10c4d_paths]
    preceding_v16["cmakeCensus"] = [row for row in preceding_v17["cmakeCensus"] if row[0] not in h10c4d_paths]
    preceding_v16_material = {k:v for k,v in preceding_v17_material.items() if k not in h10c4d_paths}
    preceding_v16["counts"].update(material=513, materialBytes=sum(len(v) for v in preceding_v16_material.values()),
                                    sourceRoles=484, potentialTU=253, headers=231, notConfiguredTU=95,
                                    stagedConventional=483, cmakeRoles=17, stagedCmake=15)
    previous_v16 = gate._verify_configured(capture, preceding_v16, cache, preceding_v16_material,
                                           gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                           gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                           gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                           gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                           gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                           gate.H10_STAGE_C4B_AUTHORITY, gate.H10_STAGE_C4C_AUTHORITY)
    need(previous_v16["source_material_roles"] == 513 and previous_v16["not_configured_tu"] == 95
         and previous_v16["headers_dependency_coverage_unassessed"] == 231
         and previous_v16["selected_distinct_tu"] == 158
         and not h10c4d_paths.intersection(previous_v16["dispositions"]))

    # Preserve the exact prior C18 extended graph without pretending that the
    # preceding synthetic material projection is historical native custody.
    preceding_v16_extended = gate.extended_policy(preceding_v16)
    previous_ext_capture, previous_ext_cache = synthetic_capture(preceding_v16_extended, extended=True)
    previous_ext = gate._verify_configured(
        previous_ext_capture, preceding_v16, previous_ext_cache, preceding_v16_material,
        gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
        gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
        gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY,
        gate.H10_STAGE_C1_AUTHORITY, gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
        gate.H10_STAGE_C4B_AUTHORITY, gate.H10_STAGE_C4C_AUTHORITY, extended=True)
    need(previous_ext["state"] == "FS_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY"
         and previous_ext["source_material_roles"] == 513
         and previous_ext["headers_dependency_coverage_unassessed"] == 231
         and previous_ext["selected_rows"] == 170 and previous_ext["selected_targets"] == 111
         and previous_ext["selected_distinct_tu"] == 162 and previous_ext["not_configured_tu"] == 91
         and all(previous_ext["dispositions"][path] == "CONFIGURED_TU"
                 for _, path, _, _, _ in gate.EXTENDED_CONFIGURED)
         and not h10c4d_paths.intersection(previous_ext["dispositions"]))

    preceding_v15 = copy.deepcopy(preceding_v16)
    preceding_v15["material"] = [row for row in preceding_v16["material"] if row[0] not in h10c4c_paths]
    preceding_v15["sourceCensus"] = [row for row in preceding_v16["sourceCensus"] if row[0] not in h10c4c_paths]
    preceding_v15["cmakeCensus"] = [row for row in preceding_v16["cmakeCensus"] if row[0] not in h10c4c_paths]
    preceding_v15_material = {k:v for k,v in preceding_v16_material.items() if k not in h10c4c_paths}
    preceding_v15["counts"].update(material=504, materialBytes=sum(len(v) for v in preceding_v15_material.values()),
                                    sourceRoles=476, potentialTU=253, headers=223, notConfiguredTU=95,
                                    stagedConventional=475, cmakeRoles=16, stagedCmake=14)
    previous_v15 = gate._verify_configured(capture, preceding_v15, cache, preceding_v15_material,
                                           gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                           gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                           gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                           gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                           gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                           gate.H10_STAGE_C4B_AUTHORITY)
    need(previous_v15["source_material_roles"] == 504 and previous_v15["not_configured_tu"] == 95
         and previous_v15["headers_dependency_coverage_unassessed"] == 223
         and previous_v15["selected_distinct_tu"] == 158
         and not h10c4c_paths.intersection(previous_v15["dispositions"]))

    preceding_v14 = copy.deepcopy(preceding_v15)
    preceding_v14["material"] = [row for row in preceding_v15["material"] if row[0] not in h10c4b_paths]
    preceding_v14["sourceCensus"] = [row for row in preceding_v15["sourceCensus"] if row[0] not in h10c4b_paths]
    preceding_v14["cmakeCensus"] = [row for row in preceding_v15["cmakeCensus"] if row[0] not in h10c4b_paths]
    preceding_v14_material = {k:v for k,v in preceding_v15_material.items() if k not in h10c4b_paths}
    preceding_v14["counts"].update(material=498, materialBytes=sum(len(v) for v in preceding_v14_material.values()),
                                    sourceRoles=471, potentialTU=251, headers=220, notConfiguredTU=93,
                                    stagedConventional=470, cmakeRoles=15, stagedCmake=13)
    previous_v14 = gate._verify_configured(capture, preceding_v14, cache, preceding_v14_material,
                                           gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                           gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                           gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                           gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                           gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY)
    need(previous_v14["source_material_roles"] == 498 and previous_v14["not_configured_tu"] == 93
         and previous_v14["headers_dependency_coverage_unassessed"] == 220
         and previous_v14["selected_distinct_tu"] == 158
         and not h10c4b_paths.intersection(previous_v14["dispositions"]))

    preceding_v13 = copy.deepcopy(preceding_v14)
    preceding_v13["material"] = [row for row in preceding_v14["material"] if row[0] not in h10c3_paths]
    preceding_v13["sourceCensus"] = [row for row in preceding_v14["sourceCensus"] if row[0] not in h10c3_paths]
    preceding_v13["cmakeCensus"] = [row for row in preceding_v14["cmakeCensus"] if row[0] not in h10c3_paths]
    preceding_v13_material = {k:v for k,v in preceding_v14_material.items() if k not in h10c3_paths}
    preceding_v13["counts"].update(material=497, materialBytes=sum(len(v) for v in preceding_v13_material.values()),
                                   sourceRoles=471, potentialTU=251, headers=220, notConfiguredTU=93,
                                   stagedConventional=470, cmakeRoles=14, stagedCmake=12)
    previous_v13 = gate._verify_configured(capture, preceding_v13, cache, preceding_v13_material,
                                          gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                          gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                          gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                          gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                          gate.H10_STAGE_C2_AUTHORITY)
    need(previous_v13["source_material_roles"] == 497 and previous_v13["not_configured_tu"] == 93
         and previous_v13["headers_dependency_coverage_unassessed"] == 220
         and previous_v13["selected_distinct_tu"] == 158
         and not h10c3_paths.intersection(previous_v13["dispositions"]))

    preceding_v12 = copy.deepcopy(preceding_v13)
    preceding_v12["material"] = [row for row in preceding_v13["material"] if row[0] not in h10c2_paths]
    preceding_v12["sourceCensus"] = [row for row in preceding_v13["sourceCensus"] if row[0] not in h10c2_paths]
    preceding_v12["cmakeCensus"] = [row for row in preceding_v13["cmakeCensus"] if row[0] not in h10c2_paths]
    preceding_v12_material = {k:v for k,v in preceding_v13_material.items() if k not in h10c2_paths}
    preceding_v12["counts"].update(material=496, materialBytes=sum(len(v) for v in preceding_v12_material.values()),
                                   sourceRoles=471, potentialTU=251, headers=220, notConfiguredTU=93,
                                   stagedConventional=470, cmakeRoles=13, stagedCmake=11)
    previous_v12 = gate._verify_configured(capture, preceding_v12, cache, preceding_v12_material,
                                          gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                          gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                          gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                          gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY)
    need(previous_v12["source_material_roles"] == 496 and previous_v12["not_configured_tu"] == 93
         and previous_v12["headers_dependency_coverage_unassessed"] == 220
         and previous_v12["selected_distinct_tu"] == 158
         and not h10c2_paths.intersection(previous_v12["dispositions"]))

    preceding_v11 = copy.deepcopy(preceding_v12)
    preceding_v11["material"] = [row for row in preceding_v12["material"] if row[0] not in h10c1_paths]
    preceding_v11["sourceCensus"] = [row for row in preceding_v12["sourceCensus"] if row[0] not in h10c1_paths]
    preceding_v11["cmakeCensus"] = [row for row in preceding_v12["cmakeCensus"] if row[0] not in h10c1_paths]
    preceding_v11_material = {k:v for k,v in preceding_v12_material.items() if k not in h10c1_paths}
    preceding_v11["counts"].update(material=492, materialBytes=sum(len(v) for v in preceding_v11_material.values()),
                                   sourceRoles=468, potentialTU=251, headers=217, notConfiguredTU=93,
                                   stagedConventional=467, cmakeRoles=12, stagedCmake=10)
    previous_v11 = gate._verify_configured(capture, preceding_v11, cache, preceding_v11_material,
                                          gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                          gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                          gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                          gate.H10_STAGE_B2_AUTHORITY)
    need(previous_v11["source_material_roles"] == 492 and previous_v11["not_configured_tu"] == 93
         and previous_v11["headers_dependency_coverage_unassessed"] == 217
         and previous_v11["selected_distinct_tu"] == 158
         and not h10c1_paths.intersection(previous_v11["dispositions"]))

    preceding_v10 = copy.deepcopy(preceding_v11)
    preceding_v10["material"] = [row for row in preceding_v11["material"] if row[0] not in h10b2_paths]
    preceding_v10["sourceCensus"] = [row for row in preceding_v11["sourceCensus"] if row[0] not in h10b2_paths]
    preceding_v10["cmakeCensus"] = [row for row in preceding_v11["cmakeCensus"] if row[0] not in h10b2_paths]
    preceding_v10_material = {k:v for k,v in preceding_v11_material.items() if k not in h10b2_paths}
    preceding_v10["counts"].update(material=486, materialBytes=sum(len(v) for v in preceding_v10_material.values()),
                                   sourceRoles=463, potentialTU=250, headers=213, notConfiguredTU=92,
                                   stagedConventional=462, cmakeRoles=11, stagedCmake=9)
    previous_v10 = gate._verify_configured(capture, preceding_v10, cache, preceding_v10_material,
                                          gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                          gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                          gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY)
    need(previous_v10["source_material_roles"] == 486 and previous_v10["not_configured_tu"] == 92
         and previous_v10["headers_dependency_coverage_unassessed"] == 213
         and previous_v10["selected_distinct_tu"] == 158
         and not h10b2_paths.intersection(previous_v10["dispositions"]))

    preceding_v9 = copy.deepcopy(preceding_v10)
    preceding_v9["material"] = [row for row in preceding_v10["material"] if row[0] not in h10b_paths]
    preceding_v9["sourceCensus"] = [row for row in preceding_v10["sourceCensus"] if row[0] not in h10b_paths]
    preceding_v9["cmakeCensus"] = [row for row in preceding_v10["cmakeCensus"] if row[0] not in h10b_paths]
    preceding_v9_material = {k:v for k,v in preceding_v10_material.items() if k not in h10b_paths}
    preceding_v9["counts"].update(material=482, materialBytes=sum(len(v) for v in preceding_v9_material.values()),
                                  sourceRoles=460, potentialTU=249, headers=211, notConfiguredTU=91,
                                  stagedConventional=459, cmakeRoles=10, stagedCmake=8)
    previous_v9 = gate._verify_configured(capture, preceding_v9, cache, preceding_v9_material,
                                         gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                         gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                         gate.H10_STAGE_A_AUTHORITY)
    need(previous_v9["source_material_roles"] == 482 and previous_v9["not_configured_tu"] == 91
         and previous_v9["headers_dependency_coverage_unassessed"] == 211
         and previous_v9["selected_distinct_tu"] == 158
         and not h10b_paths.intersection(previous_v9["dispositions"]))

    preceding_v8 = copy.deepcopy(preceding_v9)
    preceding_v8["material"] = [row for row in preceding_v9["material"] if row[0] not in h10_paths]
    preceding_v8["sourceCensus"] = [row for row in preceding_v9["sourceCensus"] if row[0] not in h10_paths]
    preceding_v8["cmakeCensus"] = [row for row in preceding_v9["cmakeCensus"] if row[0] not in h10_paths]
    preceding_v8_material = {k:v for k,v in preceding_v9_material.items() if k not in h10_paths}
    preceding_v8["counts"].update(material=479, materialBytes=sum(len(v) for v in preceding_v8_material.values()),
                                  sourceRoles=458, potentialTU=248, headers=210, notConfiguredTU=90,
                                  stagedConventional=457, cmakeRoles=9, stagedCmake=7)
    previous_v8 = gate._verify_configured(capture, preceding_v8, cache, preceding_v8_material,
                                         gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                         gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY)
    need(previous_v8["source_material_roles"] == 479 and previous_v8["not_configured_tu"] == 90
         and previous_v8["headers_dependency_coverage_unassessed"] == 210
         and previous_v8["selected_distinct_tu"] == 158
         and not h10_paths.intersection(previous_v8["dispositions"]))

    preceding_v7 = copy.deepcopy(preceding_v8)
    preceding_v7["material"] = [row for row in preceding_v8["material"] if row[0] != bridge]
    preceding_v7["sourceCensus"] = [row for row in preceding_v8["sourceCensus"] if row[0] != bridge]
    preceding_v7_material = {k:v for k,v in preceding_v8_material.items() if k != bridge}
    preceding_v7["counts"].update(material=478, materialBytes=sum(len(v) for v in preceding_v7_material.values()),
                                  sourceRoles=457, potentialTU=248, headers=209, notConfiguredTU=90,
                                  stagedConventional=456, cmakeRoles=9, stagedCmake=7)
    previous_v7 = gate._verify_configured(capture, preceding_v7, cache, preceding_v7_material,
                                         gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                         gate.AEAD_STRUCTURAL_AUTHORITY)
    need(previous_v7["source_material_roles"] == 478 and previous_v7["not_configured_tu"] == 90
         and previous_v7["headers_dependency_coverage_unassessed"] == 209
         and previous_v7["selected_distinct_tu"] == 158 and bridge not in previous_v7["dispositions"])

    preceding_v6 = copy.deepcopy(preceding_v7)
    preceding_v6["material"] = [row for row in preceding_v7["material"] if row[0] not in aead_paths]
    preceding_v6["sourceCensus"] = [row for row in preceding_v7["sourceCensus"] if row[0] not in aead_paths]
    preceding_v6["cmakeCensus"] = [row for row in preceding_v7["cmakeCensus"] if row[0] not in aead_paths]
    preceding_v6_material = {k:v for k,v in preceding_v7_material.items() if k not in aead_paths}
    preceding_v6["counts"].update(material=475, materialBytes=sum(len(v) for v in preceding_v6_material.values()),
                                  sourceRoles=455, potentialTU=247, headers=208, notConfiguredTU=89,
                                  stagedConventional=454, cmakeRoles=8, stagedCmake=6)
    previous_v6 = gate._verify_configured(capture, preceding_v6, cache, preceding_v6_material,
                                         gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY)
    need(previous_v6["source_material_roles"] == 475 and previous_v6["not_configured_tu"] == 89
         and previous_v6["headers_dependency_coverage_unassessed"] == 208
         and previous_v6["selected_distinct_tu"] == 158
         and not aead_paths.intersection(previous_v6["dispositions"]))

    preceding_v5 = copy.deepcopy(preceding_v6)
    preceding_v5["material"] = [row for row in preceding_v6["material"] if row[0] != worker]
    preceding_v5["sourceCensus"] = [row for row in preceding_v6["sourceCensus"] if row[0] != worker]
    preceding_v5_material = {k:v for k,v in preceding_v6_material.items() if k != worker}
    preceding_v5["counts"].update(material=474, materialBytes=sum(len(v) for v in preceding_v5_material.values()),
                                  sourceRoles=454, potentialTU=247, headers=207, notConfiguredTU=89,
                                  stagedConventional=453, cmakeRoles=8, stagedCmake=6)
    previous_v5 = gate._verify_configured(capture, preceding_v5, cache, preceding_v5_material,
                                         gate.STANDALONE_AUTHORITY)
    need(previous_v5["source_material_roles"] == 474 and previous_v5["not_configured_tu"] == 89
         and previous_v5["headers_dependency_coverage_unassessed"] == 207
         and previous_v5["selected_distinct_tu"] == 158 and worker not in previous_v5["dispositions"])

    preceding = copy.deepcopy(preceding_v5)
    preceding["material"] = [row for row in preceding_v5["material"] if row[0] not in standalone_paths]
    preceding["sourceCensus"] = [row for row in preceding_v5["sourceCensus"] if row[0] not in standalone_paths]
    preceding["cmakeCensus"] = [row for row in preceding_v5["cmakeCensus"] if row[0] not in standalone_paths]
    preceding_material = {k:v for k,v in preceding_v5_material.items() if k not in standalone_paths}
    preceding["counts"].update(material=471, materialBytes=sum(len(v) for v in preceding_material.values()),
                               sourceRoles=452, potentialTU=246, headers=206, notConfiguredTU=88,
                               stagedConventional=451, cmakeRoles=7, stagedCmake=5)
    previous = gate._verify_configured(capture, preceding, cache, preceding_material)
    need(previous["source_material_roles"] == 471 and previous["not_configured_tu"] == 88
         and previous["headers_dependency_coverage_unassessed"] == 206
         and previous["selected_distinct_tu"] == 158)
    for authority in ((), gate.STANDALONE_AUTHORITY[:-1]):
        try:
            gate._verify_configured(capture, doc, cache, material, authority,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY,
                                    gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                    gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible standalone authority")
    for authority in ((), ("foreign/worker.hpp",), (*gate.WORKER_TRANSPORT_HEADER_AUTHORITY, "foreign/worker.hpp")):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY, authority,
                                    gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                    gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                    gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                    gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible worker transport header authority")
    try:
        gate._verify_configured(capture, preceding_v5, cache, preceding_v5_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v6 authority in preceding v5 geometry")
    for authority in ((), gate.AEAD_STRUCTURAL_AUTHORITY[:-1], tuple(reversed(gate.AEAD_STRUCTURAL_AUTHORITY)),
                      (("include/flitz/research/aead_envelope_preflight.hpp", "potential-TU"),
                       *gate.AEAD_STRUCTURAL_AUTHORITY[1:]),
                      (*gate.AEAD_STRUCTURAL_AUTHORITY, ("foreign/aead.hpp", "header"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, authority,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY,
                                    gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                    gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible AEAD structural authority")
    try:
        gate._verify_configured(capture, preceding_v6, cache, preceding_v6_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v7 authority in preceding v6 geometry")
    for authority in ((), ("foreign/bridge.hpp",), (*gate.BRIDGE_HEADER_AUTHORITY, "foreign/bridge.hpp")):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    authority, gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                    gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                    gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible bridge header authority")
    try:
        gate._verify_configured(capture, preceding_v7, cache, preceding_v7_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v8 authority in preceding v7 geometry")
    for authority in ((), gate.H10_STAGE_A_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_A_AUTHORITY)),
                      (("tests/h10/CMakeLists.txt", "header"), *gate.H10_STAGE_A_AUTHORITY[1:]),
                      (*gate.H10_STAGE_A_AUTHORITY, ("foreign/h10.hpp", "header"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, authority, gate.H10_STAGE_B1_AUTHORITY,
                                    gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                    gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage A authority")
    try:
        gate._verify_configured(capture, preceding_v8, cache, preceding_v8_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v9 authority in preceding v8 geometry")
    for authority in ((), gate.H10_STAGE_B1_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_B1_AUTHORITY)),
                      (("src/windows/fixed_carrier_output_transfer.hpp", "potential-TU"),
                       *gate.H10_STAGE_B1_AUTHORITY[1:]),
                      (*gate.H10_STAGE_B1_AUTHORITY, ("foreign/h10b.hpp", "header"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                    gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                    gate.H10_STAGE_A_AUTHORITY, authority,
                                    gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                    gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage B1 authority")
    try:
        gate._verify_configured(capture, preceding_v9, cache, preceding_v9_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v10 authority in preceding v9 geometry")
    for authority in ((), gate.H10_STAGE_B2_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_B2_AUTHORITY)),
                      (("tests/h10_transfer_stage_b2_backing.hpp", "potential-TU"),
                       *gate.H10_STAGE_B2_AUTHORITY[1:]),
                      (*gate.H10_STAGE_B2_AUTHORITY, ("foreign/h10b2.hpp", "header"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY, authority, gate.H10_STAGE_C1_AUTHORITY,
                                    gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage B2 authority")
    try:
        gate._verify_configured(capture, preceding_v10, cache, preceding_v10_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                gate.H10_STAGE_B2_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v11 authority in preceding v10 geometry")
    for authority in ((), gate.H10_STAGE_C1_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_C1_AUTHORITY)),
                      (("src/windows/fixed_carrier_controller_observer.hpp", "potential-TU"),
                       *gate.H10_STAGE_C1_AUTHORITY[1:]),
                      (*gate.H10_STAGE_C1_AUTHORITY, ("foreign/h10c1.hpp", "header"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY, authority,
                                    gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage C1 authority")
    try:
        gate._verify_configured(capture, preceding_v11, cache, preceding_v11_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v12 authority in preceding v11 geometry")
    for authority in ((), (("tests/h10c2/CMakeLists.txt", "header"),),
                      (("foreign/h10c2/CMakeLists.txt", "cmake"),),
                      (*gate.H10_STAGE_C2_AUTHORITY, *gate.H10_STAGE_C2_AUTHORITY),
                      (*gate.H10_STAGE_C2_AUTHORITY, ("foreign/CMakeLists.txt", "cmake"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY,
                                    gate.H10_STAGE_C1_AUTHORITY, authority, gate.H10_STAGE_C3_AUTHORITY,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage C2 authority")
    try:
        gate._verify_configured(capture, preceding_v12, cache, preceding_v12_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                gate.H10_STAGE_C2_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v13 authority in preceding v12 geometry")
    for authority in ((), (("tests/h10c3/CMakeLists.txt", "header"),),
                      (("foreign/h10c3/CMakeLists.txt", "cmake"),),
                      (*gate.H10_STAGE_C3_AUTHORITY, *gate.H10_STAGE_C3_AUTHORITY),
                      (*gate.H10_STAGE_C3_AUTHORITY, ("foreign/CMakeLists.txt", "cmake"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY,
                                    gate.H10_STAGE_C1_AUTHORITY, gate.H10_STAGE_C2_AUTHORITY, authority,
                                    gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage C3 authority")
    try:
        gate._verify_configured(capture, preceding_v13, cache, preceding_v13_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v14 authority in preceding v13 geometry")
    for authority in ((), gate.H10_STAGE_C4B_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_C4B_AUTHORITY)),
                      ((gate.H10_STAGE_C4B_AUTHORITY[0][0], "potential-TU"), *gate.H10_STAGE_C4B_AUTHORITY[1:]),
                      (*gate.H10_STAGE_C4B_AUTHORITY, ("foreign/CMakeLists.txt", "cmake"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY,
                                    gate.H10_STAGE_C1_AUTHORITY, gate.H10_STAGE_C2_AUTHORITY,
                                    gate.H10_STAGE_C3_AUTHORITY, authority,
                                    gate.H10_STAGE_C4C_AUTHORITY, gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage C4b authority")
    try:
        gate._verify_configured(capture, preceding_v14, cache, preceding_v14_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                gate.H10_STAGE_C4B_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v15 authority in preceding v14 geometry")
    for authority in ((), gate.H10_STAGE_C4C_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_C4C_AUTHORITY)),
                      ((gate.H10_STAGE_C4C_AUTHORITY[0][0], "potential-TU"), *gate.H10_STAGE_C4C_AUTHORITY[1:]),
                      (*gate.H10_STAGE_C4C_AUTHORITY, ("foreign/CMakeLists.txt", "cmake"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY,
                                    gate.H10_STAGE_C1_AUTHORITY, gate.H10_STAGE_C2_AUTHORITY,
                                    gate.H10_STAGE_C3_AUTHORITY, gate.H10_STAGE_C4B_AUTHORITY, authority,
                                    gate.H10_STAGE_C4D_AUTHORITY, gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage C4c authority")
    try:
        gate._verify_configured(capture, preceding_v15, cache, preceding_v15_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                gate.H10_STAGE_C4B_AUTHORITY, gate.H10_STAGE_C4C_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v16 authority in preceding v15 geometry")
    need(refused == 257)
    for authority in ((), gate.H10_STAGE_C4D_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_C4D_AUTHORITY)),
                      ((gate.H10_STAGE_C4D_AUTHORITY[0][0], "potential-TU"), *gate.H10_STAGE_C4D_AUTHORITY[1:]),
                      (*gate.H10_STAGE_C4D_AUTHORITY, ("foreign/CMakeLists.txt", "cmake"))):
        try:
            gate._verify_configured(capture, doc, cache, material, gate.STANDALONE_AUTHORITY,
                                    gate.WORKER_TRANSPORT_HEADER_AUTHORITY, gate.AEAD_STRUCTURAL_AUTHORITY,
                                    gate.BRIDGE_HEADER_AUTHORITY, gate.H10_STAGE_A_AUTHORITY,
                                    gate.H10_STAGE_B1_AUTHORITY, gate.H10_STAGE_B2_AUTHORITY,
                                    gate.H10_STAGE_C1_AUTHORITY, gate.H10_STAGE_C2_AUTHORITY,
                                    gate.H10_STAGE_C3_AUTHORITY, gate.H10_STAGE_C4B_AUTHORITY,
                                    gate.H10_STAGE_C4C_AUTHORITY, authority,
                                    gate.H10_STAGE_C4E_A1_AUTHORITY,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage C4d authority")
    try:
        gate._verify_configured(capture, preceding_v16, cache, preceding_v16_material,
                                gate.STANDALONE_AUTHORITY, gate.WORKER_TRANSPORT_HEADER_AUTHORITY,
                                gate.AEAD_STRUCTURAL_AUTHORITY, gate.BRIDGE_HEADER_AUTHORITY,
                                gate.H10_STAGE_A_AUTHORITY, gate.H10_STAGE_B1_AUTHORITY,
                                gate.H10_STAGE_B2_AUTHORITY, gate.H10_STAGE_C1_AUTHORITY,
                                gate.H10_STAGE_C2_AUTHORITY, gate.H10_STAGE_C3_AUTHORITY,
                                gate.H10_STAGE_C4B_AUTHORITY, gate.H10_STAGE_C4C_AUTHORITY,
                                gate.H10_STAGE_C4D_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v17 authority in preceding v16 geometry")
    need(refused == 263)
    for authority in ((), gate.H10_STAGE_C4E_A1_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_C4E_A1_AUTHORITY)),
                      ((gate.H10_STAGE_C4E_A1_AUTHORITY[0][0], "potential-TU"), *gate.H10_STAGE_C4E_A1_AUTHORITY[1:]),
                      (*gate.H10_STAGE_C4E_A1_AUTHORITY, ("foreign/CMakeLists.txt", "cmake"))):
        try:
            gate._verify_configured(capture, doc, cache, material, *prior_v17_authority, authority,
                                    gate.H10_STAGE_C4E_B1_AUTHORITY)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage C4e A1 authority")
    try:
        gate._verify_configured(capture, preceding_v17, cache, preceding_v17_material,
                                *prior_v17_authority, gate.H10_STAGE_C4E_A1_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v18 authority in preceding v17 geometry")
    need(refused == 269)
    for authority in ((), gate.H10_STAGE_C4E_B1_AUTHORITY[:-1], tuple(reversed(gate.H10_STAGE_C4E_B1_AUTHORITY)),
                      ((gate.H10_STAGE_C4E_B1_AUTHORITY[0][0], "potential-TU"), *gate.H10_STAGE_C4E_B1_AUTHORITY[1:]),
                      (*gate.H10_STAGE_C4E_B1_AUTHORITY, ("foreign/CMakeLists.txt", "cmake"))):
        try:
            gate._verify_configured(capture, doc, cache, material, *prior_v18_authority, authority)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible H10 stage C4e B1 authority")
    try:
        gate._verify_configured(capture, preceding_v18, cache, preceding_v18_material,
                                *prior_v18_authority, gate.H10_STAGE_C4E_B1_AUTHORITY)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("admitted v19 authority in preceding v18 geometry")
    need(refused == 275)

    # Fabricated tracked-tree records use actual independently enrolled source
    # identities. This tests the metadata join, not a live Git process.
    roles = {path: (count, oid) for path, count, sha, oid in doc["material"]}
    roles.update({path: (count, oid) for path, kind, count, oid in doc["sourceCensus"]})
    roles.update({path: (count, oid) for path, count, oid in doc["cmakeCensus"]})
    rows = {path: ("100644 blob " + oid + "\t" + path + "\0").encode()
            for path, (count, oid) in roles.items()}
    tracked = b"".join(rows[path] for path in sorted(rows))
    got = gate.verify_tracked_tree(tracked, doc)
    need(got["conventional"] == 496 and got["cmake"] == 19 and got["material"] == 527
         and got["repository_coverage"] == "UNASSESSED")
    fixture = "tests/test_legacy_migration_compressed.cpp"
    bad = [tracked[:-1], tracked + rows[fixture],
           tracked + b"100644 blob " + b"0"*40 + b"\tforeign/new.cxx\0",
           tracked.replace(rows[fixture], b"", 1),
           tracked.replace(rows["src/block_iscsi_controlled_authority_v1.hpp"], b"", 1),
           tracked.replace(rows["src/windows/fixed_carrier_vhd.hpp"], b"", 1),
           tracked.replace(rows[fixture], rows[fixture].replace(b"100644 ", b"120000 ", 1), 1),
           tracked.replace(rows["CMakeLists.txt"], rows["CMakeLists.txt"].replace(
               roles["CMakeLists.txt"][1].encode(), b"0"*40, 1), 1)]
    bad.extend(tracked.replace(rows[path], b"", 1) for path in sorted(standalone_paths))
    bad.extend((tracked.replace(rows[worker], b"", 1),
                tracked.replace(rows[worker], rows[worker].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(aead_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    bad.extend((tracked.replace(rows[bridge], b"", 1),
                tracked.replace(rows[bridge], rows[bridge].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10b_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10b2_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10c1_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10c2_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10c3_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10c4b_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10c4c_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10c4d_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10c4e_a1_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                    tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for path in sorted(h10c4e_b1_paths):
        bad.extend((tracked.replace(rows[path], b"", 1),
                     tracked.replace(rows[path], rows[path].replace(b"100644 ", b"120000 ", 1), 1)))
    for candidate in bad:
        try:
            gate.verify_tracked_tree(candidate, doc)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible tracked tree")
    need(refused == 392)
    return doc


def extended_controls(gate, raw, static_raw, obs, material_gate, base):
    base_before = copy.deepcopy(base)
    doc = gate.derive_extended_current_policy(raw, static_raw, obs, material_gate)
    need(base == base_before
         and {key for key, value in doc["options"].items() if base["options"][key] != value}
             == set(gate.EXTENDED_OPTIONS)
         and all(doc["options"][key] == "ON" and base["options"][key] == "OFF" for key in gate.EXTENDED_OPTIONS)
         and [row for row in doc["configured"] if row not in base["configured"]]
             == [[target, path, language, obj, list(flags)]
                 for target, path, language, obj, flags in gate.EXTENDED_CONFIGURED]
         and all(row in doc["configured"] for row in base["configured"])
         and tuple(doc["counts"][key] for key in ("configuredRows", "configuredTargets", "configuredDistinctTU",
                                                 "notConfiguredTU", "headers")) == (170, 111, 162, 95, 239))
    capture, cache = synthetic_capture(doc, extended=True)
    material = obs["bodies"]
    result = gate.verify_extended_current_configured(capture, raw, static_raw, obs, material_gate, cache)
    need(result["state"] == "FS_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY"
         and result["selected_rows"] == 170 and result["selected_targets"] == 111
         and result["selected_distinct_tu"] == 162 and result["not_configured_tu"] == 95
         and result["headers_dependency_coverage_unassessed"] == 239
         and result["source_material_roles"] == 527
         and result["dispositions"]["tests/h10_c4e_anchor_model.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
         and result["dispositions"]["tests/hosted_h10_c4e_anchor_model_controls.cpp"] == "NOT_CONFIGURED_IN_L0"
         and all(result["dispositions"][path] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
                 for path, kind in gate.H10_STAGE_C4E_B1_AUTHORITY if kind == "header")
         and result["dispositions"]["tests/hosted_h10_c4e_native_anchor.cpp"] == "NOT_CONFIGURED_IN_L0"
         and "tests/h10c4e/CMakeLists.txt" not in result["dispositions"]
         and result["dispositions"]["tools/dev/packed_inode_compatibility.cpp"] == "NOT_CONFIGURED_IN_L0"
         and all(result["dispositions"][path] == "CONFIGURED_TU"
                 for _, path, _, _, _ in gate.EXTENDED_CONFIGURED)
         and result["repository_coverage"] == result["analyzer_coverage"] == "UNASSESSED"
         and result["actors_executed_by_this_gate"] is False)
    refused = 0

    def reject(c=capture, x=cache, m=material):
        nonlocal refused
        try:
            gate.verify_extended_current_configured(c, raw, static_raw, {**obs, "bodies": m}, material_gate, x)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible extended profile")

    baseline_capture, baseline_cache = synthetic_capture(base)
    reject(c=baseline_capture, x=baseline_cache)
    try:
        gate.verify_current_configured(capture, raw, static_raw, obs, material_gate, cache)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("extended profile admitted as default")
    for key in gate.EXTENDED_OPTIONS:
        reject(x=cache.replace(key.encode() + b":BOOL=ON", key.encode() + b":BOOL=OFF"))
    for _, path, _, _, _ in gate.EXTENDED_CONFIGURED:
        reject(m={k: v for k, v in material.items() if k != path})
    reject(x=cache.replace(b"FLITZFS_BUILD_WINFSP:BOOL=OFF", b"FLITZFS_BUILD_WINFSP:BOOL=ON"))
    for key, value in (("selected_units", True), ("selected_targets", 107)):
        bad = copy.deepcopy(capture)
        bad["configuration"][key] = value
        reject(c=bad)
    bad = copy.deepcopy(capture)
    bad["configuration"]["subject"]["expected"].pop()
    reject(c=bad)
    bad = copy.deepcopy(capture)
    bad["configuration"]["admission"]["rows"].pop()
    reject(c=bad)
    bad = copy.deepcopy(capture)
    bad["configuration"]["admission"]["rows"][0]["argv"].insert(1, "-Wno-everything")
    reject(c=bad)
    for target, path, _, _, _ in gate.EXTENDED_CONFIGURED:
        for key, value in (("target", "foreign"), ("object", "/owned/source/build-portable/foreign.o"),
                           ("source", "/owned/source/tests/foreign.cpp")):
            bad = copy.deepcopy(capture)
            chosen = next(row for row in bad["configuration"]["admission"]["rows"] if row["target"] == target)
            need(chosen["source"].endswith("/" + path))
            chosen[key] = value
            reject(c=bad)
    need(refused == 28)
    # Exact current and preceding extended cases each require their own base
    # material geometry; neither cross-generation hybrid may be admitted.
    for field, value in (("material", 513), ("notConfiguredTU", 95),
                         ("material", 520), ("notConfiguredTU", 97),
                          ("material", 522), ("notConfiguredTU", 98)):
        bad = copy.deepcopy(base)
        bad["counts"][field] = value
        try:
            gate.extended_policy(bad)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted mixed C18/C19/C20/C21 extended geometry")
    need(refused == 34)
    print("CLANG_FS_EXTENDED_PORTABLE_CONFIGURATION_PURE state=PASS base_rows=166 prospective_rows=170 "
          "targets=111 distinct_tu=162 not_configured_tu=95 refused=34 configure=NO analysis=NO")



def receipt_extended_controls(gate, raw, static_raw, obs, material_gate, base):
    """Exact current root, two already enrolled receipt sources, no configure."""
    before = copy.deepcopy(base)
    preceding = gate.derive_extended_current_policy(raw, static_raw, obs, material_gate)
    doc = gate.derive_receipt_extended_current_policy(raw, static_raw, obs, material_gate)
    option = "FLITZFS_BUILD_PORTABLE_RECEIPT_RESEARCH"
    expected = (
        ("flitzfs_h10_c4_durable_receipt_controls", "tests/hosted_h10_c4_durable_receipt_controls.cpp", "cxx",
         "CMakeFiles/flitzfs_h10_c4_durable_receipt_controls.dir/tests/hosted_h10_c4_durable_receipt_controls.cpp.o",
         ("-O3", "-DNDEBUG", "-std=gnu++20")),
        ("flitzfs_h10_c4d_witness_model_controls", "tests/hosted_h10_c4d_witness_model_controls.cpp", "cxx",
         "CMakeFiles/flitzfs_h10_c4d_witness_model_controls.dir/tests/hosted_h10_c4d_witness_model_controls.cpp.o",
         ("-O3", "-DNDEBUG", "-std=gnu++20")),
    )
    need(base == before and gate.RECEIPT_OPTION == option and gate.RECEIPT_CONFIGURED == expected and
         gate.RECEIPT_ROOT_PIN == (136486, "48e94db9ceb2b6b17e5ada7afba43a4f4363755f48b16c406bf9261931b3a90f",
                                   "b3964d9669c7f0b3454d1c98fa09e7e9d36d8e01") and
         base["options"][option] == preceding["options"][option] == "OFF" and doc["options"][option] == "ON" and
         {key for key, value in doc["options"].items() if preceding["options"][key] != value} == {option} and
         [row for row in doc["configured"] if row not in preceding["configured"]] ==
             [[target, path, language, obj, list(flags)] for target, path, language, obj, flags in expected] and
         all(row in doc["configured"] for row in preceding["configured"]) and
         tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU", "headers", "cmakeRoles",
                                               "configuredRows", "configuredTargets", "configuredDistinctTU",
                                               "notConfiguredTU")) == (527, 496, 257, 239, 19, 172, 113, 164, 93))
    capture, cache = synthetic_capture(doc, receipts=True)
    material = obs["bodies"]
    need(gate.receipt_root_observed(material))
    result = gate.verify_receipt_extended_current_configured(capture, raw, static_raw, obs, material_gate, cache)
    need(result["state"] == "FS_RECEIPT_EXTENDED_SELECTED_CONFIGURATION_COMPOSITION_ONLY" and
         result["selected_rows"] == 172 and result["selected_targets"] == 113 and
         result["selected_distinct_tu"] == 164 and result["not_configured_tu"] == 93 and
         result["headers_dependency_coverage_unassessed"] == 239 and result["source_material_roles"] == 527 and
         result["dispositions"]["tests/h10_c4e_anchor_model.hpp"] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED" and
         result["dispositions"]["tests/hosted_h10_c4e_anchor_model_controls.cpp"] == "NOT_CONFIGURED_IN_L0" and
         all(result["dispositions"][path] == "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"
             for path, kind in gate.H10_STAGE_C4E_B1_AUTHORITY if kind == "header") and
         result["dispositions"]["tests/hosted_h10_c4e_native_anchor.cpp"] == "NOT_CONFIGURED_IN_L0" and
         "tests/h10c4e/CMakeLists.txt" not in result["dispositions"] and
         all(result["dispositions"][path] == "CONFIGURED_TU" for _, path, _, _, _ in expected) and
         result["dispositions"]["tests/hosted_h10_c4b_native_journal.cpp"] == "NOT_CONFIGURED_IN_L0" and
         result["dispositions"]["tests/hosted_h10_c4d_native_protected_witness.cpp"] == "NOT_CONFIGURED_IN_L0" and
         result["repository_coverage"] == result["analyzer_coverage"] == "UNASSESSED" and
         result["actors_executed_by_this_gate"] is False)
    refused = 0

    def reject(c=capture, x=cache, m=material, st=static_raw):
        nonlocal refused
        try:
            gate.verify_receipt_extended_current_configured(c, raw, st, {**obs, "bodies": m}, material_gate, x)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible receipt profile")

    def reject_old(verifier, c, x):
        nonlocal refused
        try:
            verifier(c, raw, static_raw, obs, material_gate, x)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("receipt configuration admitted through older mode")

    base_capture, base_cache = synthetic_capture(base)
    preceding_capture, preceding_cache = synthetic_capture(preceding, extended=True)
    reject(c=base_capture, x=base_cache)
    reject(c=preceding_capture, x=preceding_cache)
    row = option.encode() + b":BOOL=ON"
    reject(x=cache.replace(row, option.encode() + b":BOOL=OFF"))
    reject(x=cache.replace(row + b"\n", b""))
    reject(x=cache + row + b"\n")
    reject(x=cache.replace(row, option.encode() + b":STRING=ON"))
    for key in gate.EXTENDED_OPTIONS:
        reject(x=cache.replace(key.encode() + b":BOOL=ON", key.encode() + b":BOOL=OFF"))
    for _, path, _, _, _ in expected:
        reject(m={k: v for k, v in material.items() if k != path})
    reject(m={**material, "CMakeLists.txt": material["CMakeLists.txt"] + b"\n"})
    reject(x=cache.replace(b"FLITZFS_BUILD_WINFSP:BOOL=OFF", b"FLITZFS_BUILD_WINFSP:BOOL=ON"))
    for key, value in (("selected_units", True), ("selected_targets", 111)):
        bad = copy.deepcopy(capture)
        bad["configuration"][key] = value
        reject(c=bad)
    bad = copy.deepcopy(capture)
    bad["configuration"]["subject"]["expected"].pop()
    reject(c=bad)
    bad = copy.deepcopy(capture)
    bad["configuration"]["admission"]["rows"].pop()
    reject(c=bad)
    bad = copy.deepcopy(capture)
    bad["configuration"]["admission"]["rows"][0]["argv"].insert(1, "-Wno-everything")
    reject(c=bad)
    for target, path, _, _, _ in expected:
        for key, value in (("target", "foreign"), ("object", "/owned/source/build-portable/foreign.o"),
                           ("source", "/owned/source/tests/foreign.cpp")):
            bad = copy.deepcopy(capture)
            chosen = next(r for r in bad["configuration"]["admission"]["rows"] if r["target"] == target)
            need(chosen["source"].endswith("/" + path))
            chosen[key] = value
            reject(c=bad)
    reject_old(gate.verify_current_configured, capture, cache)
    reject_old(gate.verify_extended_current_configured, capture, cache)
    off = option.encode() + b":BOOL=OFF"
    reject_old(gate.verify_current_configured, base_capture, base_cache.replace(off, row))
    reject_old(gate.verify_extended_current_configured, preceding_capture, preceding_cache.replace(off, row))
    need(refused == 29)

    def reject_policy(bad):
        nonlocal refused
        try:
            gate.receipt_extended_policy(bad)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted incompatible receipt authority")

    for field, value in (("material", 513), ("notConfiguredTU", 95), ("configuredRows", 165),
                         ("material", 520), ("notConfiguredTU", 97),
                          ("material", 522), ("notConfiguredTU", 98)):
        bad = copy.deepcopy(base)
        bad["counts"][field] = value
        reject_policy(bad)
    bad = copy.deepcopy(base)
    next(r for r in bad["material"] if r[0] == "CMakeLists.txt")[3] = "0" * 40
    reject_policy(bad)
    bad = copy.deepcopy(base)
    del bad["options"][option]
    reject_policy(bad)
    bad = copy.deepcopy(base)
    bad["options"][option] = "ON"
    reject_policy(bad)
    bad = copy.deepcopy(base)
    next(r for r in bad["sourceCensus"] if r[0] == expected[0][1])[1] = "header"
    reject_policy(bad)
    bad = copy.deepcopy(base)
    bad["configured"][0][0] = expected[0][0]
    reject_policy(bad)
    st = json.loads(static_raw.decode("ascii"))
    st["configuration"]["h10_stage_c4d_additions"] = []
    reject(st=material_gate.canonical_json(st))
    st = json.loads(static_raw.decode("ascii"))
    st["configuration"]["h10_stage_c4e_a1_additions"] = []
    reject(st=material_gate.canonical_json(st))
    st = json.loads(static_raw.decode("ascii"))
    st["configuration"]["h10_stage_c4e_b1_additions"] = []
    reject(st=material_gate.canonical_json(st))
    # The historical option roster remains exact when the older root did not
    # declare this option; an extra even-OFF receipt row is not its authority.
    old_options = {key: value for key, value in base["options"].items() if key != option}
    sub = base_capture["configuration"]["subject"]
    old_cache = base_cache.replace(off + b"\n", b"")
    need(gate.exact_cache(old_cache, sub["source_root"], sub["build_root"], sub["compiler"], old_options)
         == {"bytes": len(old_cache), "sha256": hashlib.sha256(old_cache).hexdigest()})
    try:
        gate.exact_cache(base_cache, sub["source_root"], sub["build_root"], sub["compiler"], old_options)
    except ValueError:
        refused += 1
    else:
        raise AssertionError("foreign receipt option admitted in historical cache")
    need(refused == 45)
    print("CLANG_FS_RECEIPTS_EXTENDED_CONFIGURATION_PURE state=PASS base_rows=166 preceding_rows=170 "
          "prospective_rows=172 targets=113 distinct_tu=164 not_configured_tu=93 refused=45 configure=NO analysis=NO")


def receipt_selection_controls(configure):
    """The distinct prospective C19 route cannot be reused as other modes."""
    roster = [
        [".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"],
        [".github/workflows/p0-dokan-fixed-vhd-arm64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-dokan-fixed-vhd.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-fixed-carrier-detached-group.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4b.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-fixed-carrier-durable-receipt-stage-c4d.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-fixed-carrier-output-transfer-stage-b1.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-fixed-carrier-seed-export-push.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-b2-arm64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-b2-x64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-c1-arm64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-c1-x64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-c2-arm64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-c2-x64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-c3-arm64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-c3-x64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-c4c-arm64.yml", "OTHER_SELECTED"],
        [".github/workflows/p0-h10-local-bridge-stage-c4c-x64.yml", "OTHER_SELECTED"],
        ["CMakeLists.txt", "MATERIAL"],
        ["tools/ci/build_windows_h10_local_bridge_stage_b2.ps1", "OTHER_SELECTED"],
        ["tools/ci/build_windows_h10_local_bridge_stage_c1.ps1", "OTHER_SELECTED"],
        ["tools/ci/build_windows_h10_local_bridge_stage_c2.ps1", "OTHER_SELECTED"],
        ["tools/ci/build_windows_h10_local_bridge_stage_c3.ps1", "OTHER_SELECTED"],
        ["tools/ci/build_windows_h10_local_bridge_stage_c4c.ps1", "OTHER_SELECTED"],
        ["tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_profile.py", "GATE_INPUT"],
        ["tools/ci/qualify_hosted_durable_receipt_stage_c4b.py", "OTHER_SELECTED"],
        ["tools/ci/qualify_hosted_output_transfer_stage_b1.py", "OTHER_SELECTED"],
        ["tools/ci/qualify_hosted_protected_witness_stage_c4d.py", "OTHER_SELECTED"],
        ["tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"],
        ["tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"],
        ["tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"],
    ]
    job = "automatic-extended-receipts-portable"
    receipt = {"result": {
        "subject": "CURRENT_NATIVE_ROUTE_ONLY", "decision": "PILOT",
        "before": "a07b11413089189bdd28348e0a5f25beea3165e5", "shape_changed": False,
        "before_shape_sha256": "cd1369b9d0186f2be17fb7c26802df0c7c36ccd8dd16ac07a144715616ad03e8",
        "current_shape_sha256": "cd1369b9d0186f2be17fb7c26802df0c7c36ccd8dd16ac07a144715616ad03e8",
        "changed": 33, "selected": 33, "docs": 0, "roster": roster,
    }}
    mode = "extended-receipts"
    select = configure.extended_selection
    need(configure.RECEIPTS_JOB == job and configure.RECEIPTS_ROSTER == tuple(tuple(r) for r in roster) and
         select(mode, job, "push", receipt) == mode and
         select("baseline", "calibration", "push", receipt) is False)
    refused = 0

    def reject(m, j, event, result):
        nonlocal refused
        try:
            select(m, j, event, result)
        except ValueError:
            refused += 1
        else:
            need(False)

    for m, j, event, result in (
        ("baseline", job, "push", receipt), ("extended-portable", job, "push", receipt),
        ("extended-dashboard", job, "push", receipt), (mode, "calibration", "push", receipt),
        (mode, "automatic-extended-portable", "push", receipt),
        (mode, "automatic-extended-dashboard-0", "push", receipt),
        (mode, job, "workflow_dispatch", receipt), (mode, job, "push", None),
        (mode, job, "push", {"result": []}),
    ):
        reject(m, j, event, result)
    for key, value in (
        ("subject", "HISTORICAL"), ("decision", "NOT_SELECTED"), ("before", "0" * 40),
        ("shape_changed", True), ("shape_changed", 0), ("before_shape_sha256", "0" * 64),
        ("current_shape_sha256", "0" * 64), ("changed", 32), ("changed", True),
        ("selected", 32), ("selected", True), ("docs", 1), ("docs", False),
        ("roster", roster[:-1]), ("roster", list(reversed(roster))),
        ("roster", roster[:-1] + [roster[0]]), ("roster", roster[:-1] + [[roster[-1][0], "OTHER_SELECTED"]]),
    ):
        bad = copy.deepcopy(receipt)
        bad["result"][key] = value
        reject(mode, job, "push", bad)
    need(refused == 26 and receipt["result"]["roster"] == roster)
    print("CLANG_FS_RECEIPTS_EXTENDED_MODE_PURE state=PASS positive=2 refused=26 configure=NO analysis=NO upload=NO")


def extended_selection_controls(configure):
    """The new exact one-shot role is never a generic alternate analysis mode."""
    roster = [
        [".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_profile.py", "GATE_INPUT"],
        ["tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"],
        ["tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"],
        ["tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"],
    ]
    receipt = {"result": {
        "subject": "CURRENT_NATIVE_ROUTE_ONLY", "decision": "PILOT",
        "before": "aa0683af348e2fdd15fd7657abed68c5aa2ab058", "shape_changed": False,
        "before_shape_sha256": "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a",
        "current_shape_sha256": "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a",
        "changed": 7, "selected": 7, "docs": 0, "roster": roster,
    }}
    select = configure.extended_selection
    need(select("baseline", "calibration", "push", receipt) is False)
    need(select("baseline", "manual-selected-upload", "workflow_dispatch", None) is False)
    need(select("extended-portable", "automatic-extended-portable", "push", receipt) is True)
    refused = 0

    def reject(mode, job, event, result):
        nonlocal refused
        try:
            select(mode, job, event, result)
        except ValueError:
            refused += 1
        else:
            need(False)

    for mode, job, event, result in (
        ("other", "automatic-extended-portable", "push", receipt),
        ("baseline", "automatic-extended-portable", "push", receipt),
        ("extended-portable", "calibration", "push", receipt),
        ("extended-portable", "automatic-extended-portable", "workflow_dispatch", receipt),
        ("extended-portable", "automatic-extended-portable", "push", None),
        ("extended-portable", "automatic-extended-portable", "push", {"result": []}),
    ):
        reject(mode, job, event, result)
    for key, value in (
        ("subject", "HISTORICAL"),
        ("decision", "NOT_SELECTED"),
        ("before", "0" * 40),
        ("shape_changed", True),
        ("shape_changed", 0),
        ("before_shape_sha256", "0" * 64),
        ("current_shape_sha256", "0" * 64),
        ("changed", 6),
        ("selected", 6),
        ("docs", 1),
        ("docs", False),
        ("roster", roster[:-1]),
        ("roster", list(reversed(roster))),
        ("roster", roster[:-1] + [roster[0]]),
        ("roster", roster[:-1] + [[roster[-1][0], "OTHER_SELECTED"]]),
    ):
        bad = copy.deepcopy(receipt)
        bad["result"][key] = value
        reject("extended-portable", "automatic-extended-portable", "push", bad)
    need(refused == 21 and receipt["result"]["roster"] == roster)
    print("CLANG_FS_EXTENDED_PORTABLE_MODE_PURE state=PASS positive=3 refused=21 configure=NO analysis=NO")

    full_roster = [
        [".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"],
        ["tools/ci/flitz_full_configured_sarif.py", "GATE_INPUT"],
        ["tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"],
        ["tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"],
        ["tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"],
        ["tools/ci/test_flitz_full_configured_sarif.py", "GATE_INPUT"],
    ]
    full_receipt = {"result": {
        "subject": "CURRENT_NATIVE_ROUTE_ONLY", "decision": "PILOT",
        "before": "d4564a8f5c00d312de0bfc2fadd919c204e63c78", "shape_changed": False,
        "before_shape_sha256": "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a",
        "current_shape_sha256": "f45d160134bb95eaab5b1088656f5790de3324c64b34881f20f04503d5db914a",
        "changed": 8, "selected": 8, "docs": 0, "roster": full_roster,
    }}
    jobs = tuple("automatic-extended-dashboard-" + str(i) for i in range(9))
    merge = "automatic-extended-dashboard-merge"
    need(configure.EXTENDED_DASHBOARD_JOBS == jobs and configure.EXTENDED_DASHBOARD_MERGE_JOB == merge)
    for job in (*jobs, merge):
        need(select("extended-dashboard", job, "push", full_receipt) is True)
    refused = 0
    for mode, job, event, result in (
        ("baseline", jobs[0], "push", full_receipt),
        ("baseline", merge, "push", full_receipt),
        ("extended-portable", jobs[0], "push", full_receipt),
        ("extended-dashboard", "automatic-extended-portable", "push", receipt),
        ("extended-dashboard", "automatic-dashboard-0", "push", full_receipt),
        ("extended-dashboard", "automatic-extended-dashboard-9", "push", full_receipt),
        ("extended-dashboard", merge, "workflow_dispatch", full_receipt),
        ("extended-dashboard", jobs[0], "push", None),
        ("extended-dashboard", jobs[0], "push", {"result": []}),
        ("extended-dashboard", jobs[0], "push", receipt),
    ):
        reject(mode, job, event, result)
    for key, value in (
        ("subject", "HISTORICAL"),
        ("decision", "NOT_SELECTED"),
        ("before", "0" * 40),
        ("shape_changed", True),
        ("shape_changed", 0),
        ("before_shape_sha256", "0" * 64),
        ("current_shape_sha256", "0" * 64),
        ("changed", 7),
        ("changed", True),
        ("selected", 7),
        ("selected", True),
        ("docs", 1),
        ("docs", False),
        ("roster", full_roster[:-1]),
        ("roster", list(reversed(full_roster))),
        ("roster", full_roster[:-1] + [full_roster[0]]),
        ("roster", full_roster[:-1] + [[full_roster[-1][0], "OTHER_SELECTED"]]),
    ):
        bad = copy.deepcopy(full_receipt)
        bad["result"][key] = value
        reject("extended-dashboard", jobs[0], "push", bad)
    need(refused == 27 and full_receipt["result"]["roster"] == full_roster)
    print("CLANG_FS_EXTENDED_DASHBOARD_MODE_PURE state=PASS positive=10 refused=27 configure=NO analysis=NO upload=NO")


def receipt_dashboard_selection_controls(configure):
    """Separate current exact dashboard; prior receipt and dashboard modes remain closed."""
    select = configure.extended_selection
    refused = 0

    def reject(mode, job, event, result):
        nonlocal refused
        try:
            select(mode, job, event, result)
        except ValueError:
            refused += 1
        else:
            need(False)

    full_roster = [
        [".github/workflows/clang-fs-l0-configuration.yml", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_analyzer.py", "GATE_INPUT"],
        ["tools/ci/clang_fs_l0_configure.py", "GATE_INPUT"],
        ["tools/ci/flitz_full_configured_sarif.py", "GATE_INPUT"],
        ["tools/ci/test_clang_fs_l0_analyzer.py", "GATE_INPUT"],
        ["tools/ci/test_clang_fs_l0_profile.py", "GATE_INPUT"],
        ["tools/ci/test_clang_public_push_gate.py", "GATE_INPUT"],
        ["tools/ci/test_flitz_full_configured_sarif.py", "GATE_INPUT"],
    ]
    full_receipt = {"result": {
        "subject": "CURRENT_NATIVE_ROUTE_ONLY", "decision": "PILOT",
        "before": "685824dc4baf45f4b8498ff7cb898df05b3e9370", "shape_changed": False,
        "before_shape_sha256": "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f",
        "current_shape_sha256": "749723f1c6d6dbb3cf2376c7d0300ef0baf4186d3fbcab93acf4034c0850447f",
        "changed": 8, "selected": 8, "docs": 0, "roster": full_roster,
    }}
    jobs = tuple("automatic-receipt-dashboard-" + str(i) for i in range(9))
    merge = "automatic-receipt-dashboard-merge"
    need(configure.RECEIPT_DASHBOARD_JOBS == jobs and configure.RECEIPT_DASHBOARD_MERGE_JOB == merge)
    for job in (*jobs, merge):
        need(select("receipt-dashboard", job, "push", full_receipt) == "extended-receipts")
    refused = 0
    for mode, job, event, result in (
        ("baseline", jobs[0], "push", full_receipt),
        ("baseline", merge, "push", full_receipt),
        ("extended-portable", jobs[0], "push", full_receipt),
        ("receipt-dashboard", "automatic-extended-portable", "push", full_receipt),
        ("receipt-dashboard", "automatic-extended-receipts-portable", "push", full_receipt),
        ("receipt-dashboard", "automatic-extended-dashboard-0", "push", full_receipt),
        ("extended-receipts", jobs[0], "push", full_receipt),
        ("extended-dashboard", jobs[0], "push", full_receipt),
        ("receipt-dashboard", "automatic-dashboard-0", "push", full_receipt),
        ("receipt-dashboard", "automatic-receipt-dashboard-9", "push", full_receipt),
        ("receipt-dashboard", merge, "workflow_dispatch", full_receipt),
        ("receipt-dashboard", jobs[0], "push", None),
        ("receipt-dashboard", jobs[0], "push", {"result": []}),
        ("receipt-dashboard", jobs[0], "push", {"result": {}}),
    ):
        reject(mode, job, event, result)
    for key, value in (
        ("subject", "HISTORICAL"),
        ("decision", "NOT_SELECTED"),
        ("before", "0" * 40),
        ("shape_changed", True),
        ("shape_changed", 0),
        ("before_shape_sha256", "0" * 64),
        ("current_shape_sha256", "0" * 64),
        ("changed", 7),
        ("changed", True),
        ("selected", 7),
        ("selected", True),
        ("docs", 1),
        ("docs", False),
        ("roster", full_roster[:-1]),
        ("roster", list(reversed(full_roster))),
        ("roster", full_roster[:-1] + [full_roster[0]]),
        ("roster", full_roster[:-1] + [[full_roster[-1][0], "OTHER_SELECTED"]]),
    ):
        bad = copy.deepcopy(full_receipt)
        bad["result"][key] = value
        reject("receipt-dashboard", jobs[0], "push", bad)
    need(refused == 31 and full_receipt["result"]["roster"] == full_roster)
    print("CLANG_FS_RECEIPT_DASHBOARD_MODE_PURE state=PASS positive=10 refused=31 configure=NO analysis=NO upload=NO")



def observer_body_controls(observer, material_gate, static_raw):
    # Exercise the actual selected_bodies decoder and count guard. Only the
    # already separate held-file reader is replaced with authored fixture bytes;
    # all selected path, mode, order and remaining-budget arguments are checked.
    current = material_gate.decode_static(static_raw)
    b1_paths = {path for path, _ in material_gate.H10_STAGE_C4E_B1_ADDITIONS}
    need(len(b1_paths) == 5 and len(current["material"]) == 527 and b1_paths <= current["material"].keys())
    prior_v18 = json.loads(static_raw)
    prior_v18["schema"] = "flitz-fs-clang-l0-material-enrollment-v18"
    del prior_v18["configuration"]["h10_stage_c4e_b1_additions"]
    for key in ("material", "conventional", "cmake"):
        prior_v18[key] = [row for row in prior_v18[key] if row[0] not in b1_paths]
    prior_v18_raw = material_gate.canonical_json(prior_v18)
    previous_v18 = material_gate.decode_static(prior_v18_raw)
    need(len(previous_v18["material"]) == 522 and
         set(current["material"]) - set(previous_v18["material"]) == b1_paths)
    anchor_paths = {path for path, _ in material_gate.H10_STAGE_C4E_A1_ADDITIONS}
    need(len(anchor_paths) == 2 and anchor_paths <= previous_v18["material"].keys())
    prior_v17 = json.loads(prior_v18_raw)
    prior_v17["schema"] = "flitz-fs-clang-l0-material-enrollment-v17"
    del prior_v17["configuration"]["h10_stage_c4e_a1_additions"]
    for key in ("material", "conventional", "cmake"):
        prior_v17[key] = [row for row in prior_v17[key] if row[0] not in anchor_paths]
    prior_v17_raw = material_gate.canonical_json(prior_v17)
    previous_v17 = material_gate.decode_static(prior_v17_raw)
    need(len(previous_v17["material"]) == 520 and
         set(previous_v18["material"]) - set(previous_v17["material"]) == anchor_paths)
    paths = {path for path, _ in material_gate.H10_STAGE_C4D_ADDITIONS}
    need(len(paths) == 7 and paths <= previous_v17["material"].keys())
    prior = json.loads(prior_v17_raw)
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v16"
    del prior["configuration"]["h10_stage_c4d_additions"]
    for key in ("material", "conventional", "cmake"):
        prior[key] = [row for row in prior[key] if row[0] not in paths]
    prior_raw = material_gate.canonical_json(prior)
    previous = material_gate.decode_static(prior_raw)
    need(len(previous["material"]) == 513 and set(previous_v17["material"]) - set(previous["material"]) == paths)
    sentinel = pathlib.Path("/authored-selected-material-only")
    saved_reader = observer.held_body

    def exercise(raw, expected, count, omit=None):
        calls = []
        total = 0
        bodies = {role: ("authored held body:" + role + "\n").encode() for role in expected}
        ordered = tuple(expected)

        def read_body(root, role, mode, remaining):
            nonlocal total
            need(root == sentinel and len(calls) < count and role == ordered[len(calls)]
                 and mode == expected[role][1] and remaining == material_gate.MATERIAL_LIMIT - total)
            observer.need(role != omit)
            value = bodies[role]
            total += len(value)
            calls.append(role)
            return value

        observer.held_body = read_body
        result = observer.selected_bodies(material_gate, raw, sentinel)
        need(omit is None and len(calls) == count and tuple(calls) == ordered and result == bodies)

    refused = 0
    try:
        exercise(static_raw, current["material"], 527)
        exercise(prior_v18_raw, previous_v18["material"], 522)
        exercise(prior_v17_raw, previous_v17["material"], 520)
        exercise(prior_raw, previous["material"], 513)
        for mutation in ("missing", "empty", "extra", "wrong-kind", "prior-claim"):
            bad = json.loads(prior_v17_raw)
            cfg = bad["configuration"]
            if mutation == "missing":
                del cfg["h10_stage_c4d_additions"]
            elif mutation == "empty":
                cfg["h10_stage_c4d_additions"].clear()
            elif mutation == "extra":
                cfg["h10_stage_c4d_additions"].append(["include/foreign.hpp", "header"])
            elif mutation == "wrong-kind":
                cfg["h10_stage_c4d_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v16"
                del cfg["h10_stage_c4d_additions"]

            def forbidden_reader(*args):
                raise AssertionError("malformed authority reached selected body reader")

            observer.held_body = forbidden_reader
            try:
                observer.selected_bodies(material_gate, material_gate.canonical_json(bad), sentinel)
            except ValueError:
                refused += 1
            else:
                raise AssertionError("admitted malformed C4d material authority")
        try:
            exercise(prior_v17_raw, previous_v17["material"], 520, omit=sorted(paths)[-1])
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted missing held C4d body")
        need(refused == 6)
        for mutation in ("missing", "empty", "extra", "wrong-kind", "prior-claim"):
            bad = json.loads(prior_v18_raw)
            cfg = bad["configuration"]
            if mutation == "missing":
                del cfg["h10_stage_c4e_a1_additions"]
            elif mutation == "empty":
                cfg["h10_stage_c4e_a1_additions"].clear()
            elif mutation == "extra":
                cfg["h10_stage_c4e_a1_additions"].append(["include/foreign.hpp", "header"])
            elif mutation == "wrong-kind":
                cfg["h10_stage_c4e_a1_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v17"
                del cfg["h10_stage_c4e_a1_additions"]
            observer.held_body = forbidden_reader
            try:
                observer.selected_bodies(material_gate, material_gate.canonical_json(bad), sentinel)
            except ValueError:
                refused += 1
            else:
                raise AssertionError("admitted malformed C4e A1 material authority")
        try:
            exercise(prior_v18_raw, previous_v18["material"], 522, omit=sorted(anchor_paths)[-1])
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted missing held C4e A1 body")
        need(refused == 12)
        for mutation in ("missing", "empty", "extra", "wrong-kind", "prior-claim"):
            bad = json.loads(static_raw)
            cfg = bad["configuration"]
            if mutation == "missing":
                del cfg["h10_stage_c4e_b1_additions"]
            elif mutation == "empty":
                cfg["h10_stage_c4e_b1_additions"].clear()
            elif mutation == "extra":
                cfg["h10_stage_c4e_b1_additions"].append(["include/foreign.hpp", "header"])
            elif mutation == "wrong-kind":
                cfg["h10_stage_c4e_b1_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v18"
                del cfg["h10_stage_c4e_b1_additions"]
            observer.held_body = forbidden_reader
            try:
                observer.selected_bodies(material_gate, material_gate.canonical_json(bad), sentinel)
            except ValueError:
                refused += 1
            else:
                raise AssertionError("admitted malformed C4e B1 material authority")
        try:
            exercise(static_raw, current["material"], 527, omit=sorted(b1_paths)[-1])
        except ValueError:
            refused += 1
        else:
            raise AssertionError("admitted missing held C4e B1 body")
    finally:
        observer.held_body = saved_reader
    need(refused == 18 and observer.held_body is saved_reader)
    print("CLANG_FS_CURRENT_MATERIAL_BODY_GUARD_PURE state=PASS current=527 historical_v18=522 historical_v17=520 "
          "historical_v16=513 positive=4 refused=18 physical=NO git=NO scanner=NO")


def project_cfapi_p1_v19(gate, raw, static_raw, obs, material_gate):
    """Explicit synthetic prior fixture; never a current repository receipt."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 530)
    paths = {path for path, _ in material_gate.CFAPI_P1_ADDITIONS}
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v20"
         and len(paths) == 3)
    del prior["configuration"]["cfapi_p1_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v19"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (80267, "aabf5f1cb7c45d4e957a6927517893bdd94d12c35e12f82ee63481a354c7967d"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (79662, "4254949b982989579d572c17abf7efb3cf54c673a9ec05e07420cedc8890c0c6"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake = bodies["CMakeLists.txt"]
    for selected, preceding in (
        (b"  if(FLITZFS_BUILD_LOCAL_PROJECTION_RESEARCH)\n    add_executable(flitzfs_cfapi_projection_source_tests tests/test_cfapi_projection_source.cpp\n      src/cfapi_projection_source.cpp)\n    target_include_directories(flitzfs_cfapi_projection_source_tests PRIVATE src)\n    target_link_libraries(flitzfs_cfapi_projection_source_tests PRIVATE flitzfs_core)\n    if(MSVC)\n      target_compile_options(flitzfs_cfapi_projection_source_tests PRIVATE /W4 /permissive-)\n    else()\n      target_compile_options(flitzfs_cfapi_projection_source_tests PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)\n    endif()\n    add_test(NAME bounded_cfapi_projection_core COMMAND flitzfs_cfapi_projection_source_tests)\n    set_tests_properties(bounded_cfapi_projection_core PROPERTIES\n      TIMEOUT 180 LABELS local-projection-research RUN_SERIAL TRUE)\n  endif()\n  add_executable(flitzfs_native_volume_file_tests tests/test_native_volume_file.cpp)\n",
         b"  add_executable(flitzfs_native_volume_file_tests tests/test_native_volume_file.cpp)\n"),
        (b"option(FLITZFS_BUILD_HIP_ROUTE_PROBE \"Build explicit AMD runtime and adapter acquisition probe\" OFF)\noption(FLITZFS_BUILD_LOCAL_PROJECTION_RESEARCH \"Build isolated first-party native linear recovery projection source tests (no provider)\" OFF)\nif(FLITZFS_BUILD_LOCAL_PROJECTION_RESEARCH AND\n   (NOT FLITZFS_BUILD_TESTS OR FLITZFS_WITH_ZSTD OR FLITZFS_WITH_LZ4 OR\n    FLITZFS_BUILD_WINFSP OR FLITZFS_BUILD_EXPLORER_APP OR FLITZFS_EXPLORER_FILE_BACKING OR\n    FLITZFS_BUILD_NATIVE_WRITE_CONTROL OR FLITZFS_BUILD_MOUNT_PROBE OR FLITZFS_BUILD_WRITE_PROBE OR\n    FLITZFS_BUILD_HOSTED_DOKAN_CARRIER OR FLITZFS_BUILD_VOLUME_APP))\n  message(FATAL_ERROR \"Local projection source research requires isolated built-in-codec tests without other providers or GUI\")\nendif()\n",
         b"option(FLITZFS_BUILD_HIP_ROUTE_PROBE \"Build explicit AMD runtime and adapter acquisition probe\" OFF)\n"),
    ):
        need(cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
    bodies["CMakeLists.txt"] = cmake
    need(gate.root_observed(bodies, gate.RECEIPT_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    rows["CMakeLists.txt"] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V19 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def p1_current_controls(gate, raw, static_raw, obs, material_gate):
    """Three closed synthetic configured profiles for the enrolled-but-OFF source."""
    def refused(call):
        try:
            call()
        except ValueError:
            return
        raise AssertionError("P1 directed fixture admitted")
    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = {path: role for path, role in material_gate.CFAPI_P1_ADDITIONS}
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (530, 499, 259, 240, 19, 166, 107, 158, 101))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 101)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 97)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 95))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 240
             and result["source_material_roles"] == 530)
        for path, kind in paths.items():
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing", "extra", "wrong"):
        changed = json.loads(static_raw)
        rows = changed["configuration"]["cfapi_p1_additions"]
        if change == "missing":
            rows.clear()
        elif change == "extra":
            rows.append(["src/foreign.cpp", "potential-TU"])
        else:
            rows[0][1] = "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
    print("CLANG_FS_P1_CURRENT_OFF_PURE state=PASS material=530 conventional=499 "
          "profiles=3 new_tu=2 unconfigured new_header=1 dependency_unassessed refused=15 configure=NO analysis=NO")
    return doc


def project_native_cancel_model_v34(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V34 predecessor; remove only two new portable cancel source roles and exact standalone CMake insertion."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 594)
    paths = {path for path, _ in material_gate.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS}
    need(paths == {"src/clean_native_cancel_model.hpp", "tests/test_clean_native_cancel_model.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v35")
    del prior["configuration"]["clean_native_cancel_model_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v34"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (93839, "9f2df213ee160a9973196e2c0a56389dff45583305edb25700c9d10210823aab"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (93398, "8fc3da1ba0a77a36a013deb67a4f262baa1ef5217699aae5c73a8e19304ab3c5"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def cmake_pin(value):
        header=b"blob "+str(len(value)).encode("ascii")+b"\0"
        return (len(value),hashlib.sha256(value).hexdigest(),
                material_gate.native("blob",value),hashlib.sha256(header+value).hexdigest())
    position=6224
    selected=b"# The original portable cancellation owner is an inert synthetic model.\n# Explicit standalone opt-in only: no Win32 I/O, native authority or product target.\noption(FLITZ_CLEAN_NATIVE_CANCEL_MODEL \"Build isolated portable cancellation model\" OFF)\nif(FLITZ_CLEAN_NATIVE_CANCEL_MODEL)\n  add_executable(flitzfs_clean_native_cancel_model_tests\n    \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_native_cancel_model.cpp\")\n  target_include_directories(flitzfs_clean_native_cancel_model_tests PRIVATE \"${FLITZFS_CLEAN_SOURCE_ROOT}/src\")\n  target_compile_features(flitzfs_clean_native_cancel_model_tests PRIVATE cxx_std_20)\n  set_target_properties(flitzfs_clean_native_cancel_model_tests PROPERTIES CXX_EXTENSIONS OFF)\n  if(MSVC)\n    target_compile_options(flitzfs_clean_native_cancel_model_tests PRIVATE /W4 /WX /EHsc /permissive- /utf-8)\n  elseif(CMAKE_CXX_COMPILER_ID MATCHES \"^(GNU|Clang)$\")\n    target_compile_options(flitzfs_clean_native_cancel_model_tests PRIVATE -Wall -Wextra -Wpedantic -Werror\n      -Wconversion -Wsign-conversion -Wshadow)\n  else()\n    message(FATAL_ERROR \"Clean native cancellation model compiler is not qualified\")\n  endif()\n  add_test(NAME bounded_clean_native_cancel_model COMMAND flitzfs_clean_native_cancel_model_tests)\n  set_tests_properties(bounded_clean_native_cancel_model PROPERTIES\n    TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)\nendif()\n\n# The native fixture executables are opt-in and not CTest cases: the fixed\n"
    preceding=b"# The native fixture executables are opt-in and not CTest cases: the fixed\n"
    need(cmake_pin(cmake)==(11769, "04092d09535b8c1c9e5cccde7202b13b39b0db7114cf7b99f95af96900593f75", "313fb6fd96178c307cd1ebe01905f06d81f23033", "94ed36bd0efd2ad17615690ab1a43bbd944839f5223e1f9eefbac8e8ce8d4214") and cmake.count(selected)==1
         and cmake[position:position+len(selected)]==selected)
    cmake=cmake[:position]+preceding+cmake[position+len(selected):]
    need(cmake_pin(cmake)==(10381, "9767f918955028a986eaaef43579bcd7a21431429226fc006e154b141b6b3150", "3f8e76e7270ab061da8986053d7965fb7c414afa", "c382aab848a1f84d8f3ceeaf997299391464cc37a606745432d38f8cfb5dba2e"))
    bodies[cmake_path]=cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob",cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V34 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def project_native_snapshot_combined_v35(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V35 predecessor; remove only two new independent native snapshot combined TUs, no CMake or configured graph change."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 596)
    paths = {path for path, _ in material_gate.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS}
    need(paths == {"tests/test_clean_native_committed_snapshot.cpp", "tests/test_clean_native_snapshot_journal_producer.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v36")
    del prior["configuration"]["clean_native_snapshot_combined_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v35"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == V54_ENROLLMENT_PIN:
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (93839, "9f2df213ee160a9973196e2c0a56389dff45583305edb25700c9d10210823aab"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V35 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs






def project_store_provider_owner_v36(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V36 predecessor; remove two Store provider owner roles and restore the prior standalone correctness CMake body, not the configured root graph."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 598)
    paths = {path for path, _ in material_gate.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS}
    need(paths == {"include/flitz/commerce/store_provider_owner_model.hpp", "tests/store_provider_owner_model_tests.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v37")
    del prior["configuration"]["clean_store_provider_owner_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v36"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (94889, "16bbc2015e79908e9db8dce2f1045ef2d49322214dfe0f406097242c93f3e120"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (94381, "85f5c02ba436594928cb2bb5d61046b1a2446c9e918de8209a48e922eb88654a"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/commerce/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def commerce_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(commerce_pin(cmake) ==
         (3887, "3039b29f3aa97017ace6d16b6e94d282c24c38ad8c28ab2e1048d8aa2f59c4b4",
          "ebea09abf1b0a1dfc34550c16e476e80ab09d15c", "72b6a435be91f3d71835f27bb97911fb09c60b21b53aa3c948c0864528c38449"))
    suffix = cmake[2559:]
    need(commerce_pin(suffix) ==
         (1328, "dd612228b534a03767c49bfed54d6457bbbeeb1197874d006d579476eab61853",
          "69052b41a8e6f2dc8c13e15d2b492228e588f6a6", "7ee25a77748e99c5c1493c858d115ea5b6c9f382e3d046e08f897b2ebed1e250")
         and cmake.count(suffix) == 1)
    prior_cmake = cmake[:2559]
    need(commerce_pin(prior_cmake) ==
         (2559, "e47eedcceb1da5ad3592c600b5472e9d207926e88287a6e06b169daf352353e0",
          "634759262dfff02a2d7703cef9f929de31a4831a", "e46adb2bb71f6748803227cf245c94dbc14fda905d10e6fd0748c18068f07817"))
    bodies[cmake_path] = prior_cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V36 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def project_native_caller_token_metadata_v37(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V37 predecessor; remove only one new independent native caller token metadata TU, no CMake or configured graph change."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 599)
    paths = {path for path, _ in material_gate.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS}
    need(paths == {"tests/test_cfapi_caller_token_metadata.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v38")
    del prior["configuration"]["clean_native_caller_token_metadata_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v37"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (95164, "eab4989c04794975b57556a41457ffa95b82b20371de960550b7e08b09661670"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (94889, "16bbc2015e79908e9db8dce2f1045ef2d49322214dfe0f406097242c93f3e120"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V37 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs






def project_clean_product_windows_cli_v38(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V38 predecessor; remove one new independent Windows product CLI TU and restore prior standalone CMake body, not the configured root graph."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 600)
    paths = {path for path, _ in material_gate.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS}
    need(paths == {"clean_product/windows_file_cli.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v39")
    del prior["configuration"]["clean_product_windows_cli_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v38"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == V54_ENROLLMENT_PIN:
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (95164, "eab4989c04794975b57556a41457ffa95b82b20371de960550b7e08b09661670"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "clean_product/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def product_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(product_pin(cmake) ==
         (3907, "6d1d7d5f64d0b7a1f2269ce789b1cd74ba7efe784ecaa2a0d859e47490c858aa",
          "fa8ca11ab0065c4e0af3b1f8b79f1465ddd05d37", "3ae4905337f2338fd323dc777f60ab897fb64efdc1a457e866e0b6df58c2a8b0"))
    suffix = cmake[2869:]
    need(product_pin(suffix) ==
         (1038, "5676be8af63efc0c93002d11296b2610371384641edc5667a45fb9025d369db7",
          "67dc90f07aa03ca3853674c411a7035b2f2eddbe", "707297b11d7cc26b9d9698df3afde45769107996d4153f21259f24d07b7b7d88")
         and cmake.count(suffix) == 1)
    prior_cmake = cmake[:2869]
    need(product_pin(prior_cmake) ==
         (2869, "7637fdcd6a36af45d366003c5ec7ea92cc398725a92db5c54113934bda649d1b",
          "8bd434609aaed1bb47db95ede9f27e82bb0645b4", "3a28c8d73b2bf11789460c69adc017e4cfbce290b520c70516a5dda1fec438a1"))
    bodies[cmake_path] = prior_cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V38 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def remove_ready_go_projection_other(rows, material_gate, *, synthetic):
    """Remove only the verified current OTHER role for historical geometry.

    The native tree is independently verified by the caller before this step.
    This does not read or approve workflow content. Only the exact authored
    synthetic fixture is pinned to the original dormant workflow identity.
    """
    need(type(synthetic) is bool and type(rows) is dict)
    workflow = ".github/workflows/flitz-clean-win32-ready-go-compile-only.yml"
    row = rows.get(workflow)
    need(type(row) is tuple and len(row) == 3 and row[:2] == ("100644", "blob")
         and material_gate.oid(row[2]))
    if synthetic:
        need(row[2] == "2089b1842bafa3b15c5f3d7e36826b1e8169de2b")
    del rows[workflow]


def ready_go_projection_other_controls(material_gate):
    workflow = ".github/workflows/flitz-clean-win32-ready-go-compile-only.yml"
    dormant = "2089b1842bafa3b15c5f3d7e36826b1e8169de2b"
    active = material_gate.native("blob", b"authored distinct active-parent identity")
    need(material_gate.oid(dormant) and active != dormant)
    for native, synthetic in ((dormant, True), (dormant, False), (active, False)):
        rows = {workflow: ("100644", "blob", native), "LICENSING.md": ("100644", "blob", dormant)}
        remove_ready_go_projection_other(rows, material_gate, synthetic=synthetic)
        need(rows == {"LICENSING.md": ("100644", "blob", dormant)})
    refused = 0
    cases = (
        ({}, False),
        ({workflow: ("100755", "blob", active)}, False),
        ({workflow: ("100644", "tree", active)}, False),
        ({workflow: ("100644", "blob", "not-a-native-id")}, False),
        ({workflow: ("100644", "blob")}, False),
        ({workflow: ["100644", "blob", active]}, False),
        ({workflow: ("100644", "blob", active)}, True),
    )
    for rows, synthetic in cases:
        before = copy.deepcopy(rows)
        try:
            remove_ready_go_projection_other(rows, material_gate, synthetic=synthetic)
        except AssertionError:
            need(rows == before)
            refused += 1
        else:
            raise AssertionError("READY/GO projection OTHER admitted")
    need(refused == 7)
    print("CLANG_FS_P1_READY_GO_HISTORY_OTHER_PURE positives=3 refusals=7 active_parent_identity=YES workflow_content_authority=NO")


def project_ready_go_test_v43(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V43 projection; remove only test-only READY/GO material cohort."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 653)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS)
    need(roles == {
        "clean_product/p1_ready_go_fixture_paths.hpp": "header",
        "clean_product/p1_ready_go_fixture_paths_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_native_token.hpp": "header",
        "clean_product/windows_file_cli_ready_go_test.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v44")
    del prior["configuration"]["clean_product_p1_ready_go_test_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v43"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (108958, "234dff4b1aaf5691002f70b7e339dc114a33b3dccbf47a279884c53ef597049d"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (108003, "538f1c7e6aeea6f70a32233686db3245c3ffc19443d4a74e3a2b0feec53744a7"))
    else:
        # Exact authored synthetic V44 fixture only; compare exact canonical V43 predecessor.
        need(static_pin in ((113945, "f3412832e58cb7b36d921a8bfd354c096aa6514443186fef15a3374e3dcdff35"),
                            (108909, "75934d7807f52f8d9d86425e0aabce906530ef0dd10b24c3fe360e50e1ddbfa5")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (107954, "96d7ec5502a7b6ae6076fafdc7f0cb47fa05ba170a7dec3ff5a442e417fee505"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    remove_ready_go_projection_other(rows, material_gate, synthetic=static_pin != (108958, "234dff4b1aaf5691002f70b7e339dc114a33b3dccbf47a279884c53ef597049d"))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # The READY/GO cohort creates no directories.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V43 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def remove_parent_capture_projection_other(rows, material_gate, *, synthetic):
    """Remove only the verified current OTHER role for historical geometry.

    The native tree is independently verified by the caller before this step.
    This does not read or approve workflow content. Only the exact authored
    synthetic fixture is pinned to the original dormant workflow identity.
    """
    need(type(synthetic) is bool and type(rows) is dict)
    workflow = ".github/workflows/flitz-clean-win32-parent-capture-compile-only.yml"
    row = rows.get(workflow)
    need(type(row) is tuple and len(row) == 3 and row[:2] == ("100644", "blob")
         and material_gate.oid(row[2]))
    if synthetic:
        need(row[2] == "bd1bb12f15157b9595b3a24d3757ac6606337090")
    del rows[workflow]


def parent_capture_projection_other_controls(material_gate):
    workflow = ".github/workflows/flitz-clean-win32-parent-capture-compile-only.yml"
    dormant = "bd1bb12f15157b9595b3a24d3757ac6606337090"
    active = material_gate.native("blob", b"authored distinct active-parent identity")
    need(material_gate.oid(dormant) and active != dormant)
    for native, synthetic in ((dormant, True), (dormant, False), (active, False)):
        rows = {workflow: ("100644", "blob", native), "LICENSING.md": ("100644", "blob", dormant)}
        remove_parent_capture_projection_other(rows, material_gate, synthetic=synthetic)
        need(rows == {"LICENSING.md": ("100644", "blob", dormant)})
    refused = 0
    cases = (
        ({}, False),
        ({workflow: ("100755", "blob", active)}, False),
        ({workflow: ("100644", "tree", active)}, False),
        ({workflow: ("100644", "blob", "not-a-native-id")}, False),
        ({workflow: ("100644", "blob")}, False),
        ({workflow: ["100644", "blob", active]}, False),
        ({workflow: ("100644", "blob", active)}, True),
    )
    for rows, synthetic in cases:
        before = copy.deepcopy(rows)
        try:
            remove_parent_capture_projection_other(rows, material_gate, synthetic=synthetic)
        except AssertionError:
            need(rows == before)
            refused += 1
        else:
            raise AssertionError("parent/capture projection OTHER admitted")
    need(refused == 7)
    print("CLANG_FS_P1_PARENT_CAPTURE_HISTORY_OTHER_PURE positives=3 refusals=7 active_parent_identity=YES workflow_content_authority=NO")


def project_parent_capture_v44(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V44 projection; remove only parent/capture compile-only material cohort."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 663)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS)
    need(roles == {
        "clean_product/p1_ready_go_capture_lifecycle.hpp": "header",
        "clean_product/p1_ready_go_capture_lifecycle_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_capture_pipe_shape.hpp": "header",
        "clean_product/p1_ready_go_capture_pipe_shape_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_parent_contract.hpp": "header",
        "clean_product/p1_ready_go_parent_contract_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_parent_native_capture.hpp": "header",
        "clean_product/p1_ready_go_parent_native_capture_compile_only.cpp": "potential-TU",
        "clean_product/p1_ready_go_parent_native_launch.hpp": "header",
        "clean_product/p1_ready_go_parent_native_launch_compile_only.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v45")
    del prior["configuration"]["clean_product_p1_parent_capture_compile_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v44"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (111500, "5451a3900427d8e7b59e4b54d54db461ae21ab0ed32513efeb325229c9bd62b8"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (108958, "234dff4b1aaf5691002f70b7e339dc114a33b3dccbf47a279884c53ef597049d"))
    else:
        # Exact authored synthetic V45 fixture only; compare exact canonical V44 predecessor.
        need(static_pin in ((116578, "75e686fd27a6cc317deb6a1c6458f97fde9f8e9ef0b6019d7712967de14ec2b4"),
                            (111451, "45a014bad551a057d63eed6a23a00b844b6a52c9f04791d2fa3e52a775a9a9a3")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (108909, "75934d7807f52f8d9d86425e0aabce906530ef0dd10b24c3fe360e50e1ddbfa5"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    remove_parent_capture_projection_other(rows, material_gate, synthetic=static_pin != (111500, "5451a3900427d8e7b59e4b54d54db461ae21ab0ed32513efeb325229c9bd62b8"))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # The parent/capture cohort creates no directories.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V44 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def project_clean_file_ui_v45(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V45 projection; remove UI fixture material and restore exact standalone CMake prefix."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 665)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS)
    need(roles == {
        "clean_product/p1_clean_file_ui_presenter.hpp": "header",
        "clean_product/p1_clean_file_ui_presenter_tests.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v46")
    del prior["configuration"]["clean_product_p1_clean_file_ui_fixture_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v45"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (112017, "d0984f18c86ab9f28324493a0d9586ffce508678b22e4b515b85e78ea1bba6f2"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (111500, "5451a3900427d8e7b59e4b54d54db461ae21ab0ed32513efeb325229c9bd62b8"))
    else:
        # Exact authored synthetic V46 fixture only; compare exact canonical V45 predecessor.
        need(static_pin in ((117114, "294b31a3c1cbad6bcae430d48cd3a54e5d57e9ea7754e788e37fd653417b276e"),
                            (111968, "636305d57ca277f46434d723399cf8e5871333f440c098ec95d3eb582c4eca46")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (111451, "45a014bad551a057d63eed6a23a00b844b6a52c9f04791d2fa3e52a775a9a9a3"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    cmake_path = "clean_product/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def product_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(product_pin(cmake) ==
         (6697, "d466de014584711cdf8c218167a6575cf0b352bb45f337d1a8df46bd64c4b1ec",
          "71acea684c6293482ad0a44d1c6e3b85323227dd", "cac9218022e3070979805c6cbaf3a059f2fe68ff9713aebc5fe682126be7687f"))
    suffix = cmake[5372:]
    need(product_pin(suffix) ==
         (1325, "924c3c6cd67bbde2ac83602de84bc64ab4b4bb3dac49e631912c526bba846874",
          "432c932b85c1823e5a7242af4b965bb7595fefac", "1cfe8e8d2eb609768e1cb14b41fbdeba2d22952a84f130b9f54953f1d35572d2")
         and cmake.count(suffix) == 1)
    prior_cmake = cmake[:5372]
    need(product_pin(prior_cmake) ==
         (5372, "bb929d4703acfff204e2eb7903928ae19f0794a33a1726d2a857a4205b5ef66e",
          "6e0192e3cc3b27b6f4da2f90417b9ab0663d7c46", "fee9980e1d98faa1cde17426ad596b23741237dc6dedb9c516c51619ebe5125e"))
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    bodies[cmake_path] = prior_cmake
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # The UI fixture cohort creates no directories.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V45 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def project_clean_file_ui_receipt_bridge_v46(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V46 projection; remove UI receipt bridge material and restore exact standalone CMake prefix."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 667)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS)
    need(roles == {
        "clean_product/p1_clean_file_ui_cli_receipt.hpp": "header",
        "clean_product/p1_clean_file_ui_cli_receipt_tests.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v47")
    del prior["configuration"]["clean_product_p1_clean_file_ui_receipt_bridge_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v46"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (112553, "43df6d6448873fb6773a77162b31f05df7d7ce3c63e44f42e6b35124659c7eb0"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (112017, "d0984f18c86ab9f28324493a0d9586ffce508678b22e4b515b85e78ea1bba6f2"))
    else:
        # Exact authored synthetic V47 fixture only; compare exact canonical V46 predecessor.
        need(static_pin in ((117669, "4190f99b65fb01b880e05422e819669395e66ddb913d7e48aade0fa544894ae3"),
                            (112504, "66ba620a3b49a5b3b2973627915dcf277f84cd3f5125bec387e92612b8f8a7ad")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (111968, "636305d57ca277f46434d723399cf8e5871333f440c098ec95d3eb582c4eca46"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    cmake_path = "clean_product/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def product_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(product_pin(cmake) ==
         (8114, "328befeadc361d642af45c01b918ab265617d7d96220d5821e4c3d2b1590e72b",
          "cfe8f4ee767aacc7e7065e4f724f41a2c5e6ee1f", "803a058b741c8f2ada76db13770d496b2d79fb23dbd0cf248413a820d6b07b7f"))
    suffix = cmake[6697:]
    need(product_pin(suffix) ==
         (1417, "463f66b319a1ed15a9f911191f5e42ca72fbde7c6bfacb3bacfd63642dc645e9",
          "cf9b005e6816e476d391d3fd2b55016deb09f280", "1f31e61d1676b46f2f11bd366e862290170d5663583641f706917014f9bc00d7")
         and cmake.count(suffix) == 1)
    prior_cmake = cmake[:6697]
    need(product_pin(prior_cmake) ==
         (6697, "d466de014584711cdf8c218167a6575cf0b352bb45f337d1a8df46bd64c4b1ec",
          "71acea684c6293482ad0a44d1c6e3b85323227dd", "cac9218022e3070979805c6cbaf3a059f2fe68ff9713aebc5fe682126be7687f"))
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    bodies[cmake_path] = prior_cmake
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # The UI receipt bridge cohort creates no directories.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V46 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def restore_operation_readme_v53(rows):
    # The existing OTHER README is a native row, not an enrolled material input.
    path = "tests/commerce/README.md"
    need(rows.get(path) == ("100644", "blob", "62c51b88aa3d0dd5101a255ef801be47977b1a6e"))
    rows[path] = ("100644", "blob", "f94f17009e655afbef2a2d2d40a2ae97b841d17f")


def operation_readme_v53_projection_controls(rows):
    path = "tests/commerce/README.md"
    current = ("100644", "blob", "62c51b88aa3d0dd5101a255ef801be47977b1a6e")
    previous = ("100644", "blob", "f94f17009e655afbef2a2d2d40a2ae97b841d17f")
    need(rows.get(path) == current)
    restored = dict(rows)
    restore_operation_readme_v53(restored)
    expected = dict(rows)
    expected[path] = previous
    need(restored == expected and rows.get(path) == current)
    refusals = 0
    for missing in (True, False):
        altered = dict(rows)
        if missing:
            del altered[path]
        else:
            altered[path] = previous
        before = dict(altered)
        try:
            restore_operation_readme_v53(altered)
        except AssertionError:
            refusals += 1
        else:
            raise AssertionError("incorrect preceding operation README admitted")
        need(altered == before)
    need(refusals == 2)


GATEWAY_ENTRY_WORKFLOW_ROLE = '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml'
GATEWAY_ENTRY_DORMANT_PIN = (57878, '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6', '4d9310e197be06f5373ee797b219649643883491', '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57')
GATEWAY_ENTRY_GUARD_OFFSET = 20222
GATEWAY_ENTRY_ENV_OFFSET = 21118
GATEWAY_ENTRY_ACTIVE_ENV_OFFSET = 21109
GATEWAY_ENTRY_DORMANT_GUARD = b"false && github.event.before == '0000000000000000000000000000000000000000'"
GATEWAY_ENTRY_DORMANT_ENV = b'FLITZ_P1_ROOT_PAIR_PARENT: "0000000000000000000000000000000000000000"'
GATEWAY_ENTRY_GUARD_PREFIX = b"github.event.before == '"
GATEWAY_ENTRY_ENV_PREFIX = b'FLITZ_P1_ROOT_PAIR_PARENT: "'


def gateway_entry_workflow_pin(body):
    frame = b"blob " + str(len(body)).encode("ascii") + b"\0" + body
    return (len(body), hashlib.sha256(body).hexdigest(),
            hashlib.sha1(frame, usedforsecurity=False).hexdigest(), hashlib.sha256(frame).hexdigest())


def gateway_entry_workflow_history(role, workflow_raw, native_row):
    """Bounded historical relation only. This never admits an event or invokes a workflow."""
    if type(role) is not str or role != GATEWAY_ENTRY_WORKFLOW_ROLE:
        raise ValueError("PATH")
    if type(workflow_raw) is not bytes:
        raise ValueError("TYPE")
    if not 0 < len(workflow_raw) <= 65536:
        raise ValueError("SIZE")
    if not workflow_raw.isascii() or b"\r" in workflow_raw or b"\0" in workflow_raw:
        raise ValueError("TEXT")
    actual_pin = gateway_entry_workflow_pin(workflow_raw)
    if type(native_row) is not tuple or native_row != ("100644", "blob", actual_pin[2]):
        raise ValueError("NATIVE_ROW")
    if len(workflow_raw) == GATEWAY_ENTRY_DORMANT_PIN[0]:
        if actual_pin != GATEWAY_ENTRY_DORMANT_PIN:
            raise ValueError("DORMANT_PIN")
        return "DORMANT", workflow_raw
    if len(workflow_raw) != 57869:
        raise ValueError("GUARD_SHAPE")
    start = GATEWAY_ENTRY_GUARD_OFFSET
    guard = workflow_raw[start:start + 65]
    if not guard.startswith(GATEWAY_ENTRY_GUARD_PREFIX) or guard[-1:] != b"'":
        raise ValueError("GUARD_SHAPE")
    parent = guard[len(GATEWAY_ENTRY_GUARD_PREFIX):-1]
    if re.fullmatch(rb"[0-9a-f]{40}", parent) is None or parent == b"0" * 40:
        raise ValueError("GUARD_SHAPE")
    env = GATEWAY_ENTRY_ENV_PREFIX + parent + b'"'
    e = GATEWAY_ENTRY_ACTIVE_ENV_OFFSET
    if workflow_raw[e:e + len(env)] != env:
        raise ValueError("PARENT_JOIN")
    restored_env = workflow_raw[:e] + GATEWAY_ENTRY_DORMANT_ENV + workflow_raw[e + len(env):]
    dormant = restored_env[:start] + GATEWAY_ENTRY_DORMANT_GUARD + restored_env[start + len(guard):]
    if gateway_entry_workflow_pin(dormant) != GATEWAY_ENTRY_DORMANT_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    if (dormant[start:start + len(GATEWAY_ENTRY_DORMANT_GUARD)] != GATEWAY_ENTRY_DORMANT_GUARD
            or dormant[GATEWAY_ENTRY_ENV_OFFSET:GATEWAY_ENTRY_ENV_OFFSET + len(GATEWAY_ENTRY_DORMANT_ENV)] != GATEWAY_ENTRY_DORMANT_ENV):
        raise ValueError("DORMANT_RECONSTRUCT")
    forward_guard = dormant[:start] + guard + dormant[start + len(GATEWAY_ENTRY_DORMANT_GUARD):]
    forward = forward_guard[:e] + env + forward_guard[e + len(GATEWAY_ENTRY_DORMANT_ENV):]
    if forward != workflow_raw:
        raise ValueError("DORMANT_RECONSTRUCT")
    return "EXACT_GUARD_INVERSE", dormant


def gateway_entry_workflow_history_controls(dormant_raw):
    """Exactly frozen invented parents and 25 independent raw/typed controls."""
    need(type(dormant_raw) is bytes and gateway_entry_workflow_pin(dormant_raw) == GATEWAY_ENTRY_DORMANT_PIN)
    bases = {"dormant.yml": dormant_raw, "dormant-unauthorized-crlf.yml": dormant_raw.replace(b"\n", b"\r\n"), "EMPTY": b""}
    g, e = GATEWAY_ENTRY_GUARD_OFFSET, GATEWAY_ENTRY_ACTIVE_ENV_OFFSET
    for name, parent in [('active-invented-a.yml', '0123456789abcdef0123456789abcdef01234567'), ('active-invented-b.yml', 'abcdef0123456789abcdef0123456789abcdef01')]:
        parent = parent.encode("ascii")
        guard = GATEWAY_ENTRY_GUARD_PREFIX + parent + b"'"
        env = GATEWAY_ENTRY_ENV_PREFIX + parent + b'"'
        first = dormant_raw[:g] + guard + dormant_raw[g + len(GATEWAY_ENTRY_DORMANT_GUARD):]
        bases[name] = first[:e] + env + first[e + len(GATEWAY_ENTRY_DORMANT_ENV):]
    base_pins = {'active-invented-a.yml': [57869,
                               'acf30e307fc4c25a67d693ad8478556e97cd688715e4b476ef5332235c0ce60d',
                               '2c1cf98ca3f3ac4ea845df2dc2d8eb78d3940547',
                               'd5b1621233c685e5c85fe374efc7476299c96e3b8444a2e9993959e9123a5ae6'],
     'active-invented-b.yml': [57869,
                               'd289724e9b8ff3cd896307ff670e2707f643bc98ad587e4dfec5230aba52b17d',
                               'aebcfedb589e1d31424b54841ee86e09f4e41d57',
                               '171a4a00ae6337220ba7552f37b2941cc4bdc03949660c7968c59c3923416e2a'],
     'dormant.yml': [57878,
                     '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6',
                     '4d9310e197be06f5373ee797b219649643883491',
                     '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57'],
     'dormant-unauthorized-crlf.yml': [58747,
                                       'e85221000ba3a3736e9decb39cedaa1ab780ffdeaf973eec12f0b19be447514e',
                                       '8de149c50614c3879faa16d52598b83c872308a5',
                                       'c8331255894ecb76150be5c2b1d3008ae7050437e751a4be841b4f35abda09b8']}
    need(all(gateway_entry_workflow_pin(bases[name]) == tuple(value) for name, value in base_pins.items()))
    controls = [{'base': 'dormant.yml',
      'expected': 'DORMANT',
      'id': 'P01',
      'nativeRow': ['100644', 'blob', '4d9310e197be06f5373ee797b219649643883491'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57878,
              '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6',
              '4d9310e197be06f5373ee797b219649643883491',
              '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'EXACT_GUARD_INVERSE',
      'id': 'P02',
      'nativeRow': ['100644', 'blob', '2c1cf98ca3f3ac4ea845df2dc2d8eb78d3940547'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              'acf30e307fc4c25a67d693ad8478556e97cd688715e4b476ef5332235c0ce60d',
              '2c1cf98ca3f3ac4ea845df2dc2d8eb78d3940547',
              'd5b1621233c685e5c85fe374efc7476299c96e3b8444a2e9993959e9123a5ae6'],
      'rawType': 'bytes'},
     {'base': 'active-invented-b.yml',
      'expected': 'EXACT_GUARD_INVERSE',
      'id': 'P03',
      'nativeRow': ['100644', 'blob', 'aebcfedb589e1d31424b54841ee86e09f4e41d57'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              'd289724e9b8ff3cd896307ff670e2707f643bc98ad587e4dfec5230aba52b17d',
              'aebcfedb589e1d31424b54841ee86e09f4e41d57',
              '171a4a00ae6337220ba7552f37b2941cc4bdc03949660c7968c59c3923416e2a'],
      'rawType': 'bytes'},
     {'base': 'dormant.yml',
      'expected': 'NATIVE_ROW',
      'id': 'N01',
      'nativeRow': None,
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57878,
              '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6',
              '4d9310e197be06f5373ee797b219649643883491',
              '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57'],
      'rawType': 'bytes'},
     {'base': 'dormant.yml',
      'expected': 'NATIVE_ROW',
      'id': 'N02',
      'nativeRow': ['100755', 'blob', '4d9310e197be06f5373ee797b219649643883491'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57878,
              '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6',
              '4d9310e197be06f5373ee797b219649643883491',
              '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57'],
      'rawType': 'bytes'},
     {'base': 'dormant.yml',
      'expected': 'NATIVE_ROW',
      'id': 'N03',
      'nativeRow': ['100644', 'tree', '4d9310e197be06f5373ee797b219649643883491'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57878,
              '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6',
              '4d9310e197be06f5373ee797b219649643883491',
              '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'NATIVE_ROW',
      'id': 'N04',
      'nativeRow': ['100644', 'blob', '4d9310e197be06f5373ee797b219649643883491'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              'acf30e307fc4c25a67d693ad8478556e97cd688715e4b476ef5332235c0ce60d',
              '2c1cf98ca3f3ac4ea845df2dc2d8eb78d3940547',
              'd5b1621233c685e5c85fe374efc7476299c96e3b8444a2e9993959e9123a5ae6'],
      'rawType': 'bytes'},
     {'base': 'dormant.yml',
      'expected': 'PATH',
      'id': 'N05',
      'nativeRow': ['100644', 'blob', '4d9310e197be06f5373ee797b219649643883491'],
      'path': '.github/workflows/other.yml',
      'pin': [57878,
              '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6',
              '4d9310e197be06f5373ee797b219649643883491',
              '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57'],
      'rawType': 'bytes'},
     {'base': 'dormant.yml',
      'expected': 'TYPE',
      'id': 'N06',
      'nativeRow': ['100644', 'blob', '4d9310e197be06f5373ee797b219649643883491'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57878,
              '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6',
              '4d9310e197be06f5373ee797b219649643883491',
              '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57'],
      'rawType': 'bytearray'},
     {'base': 'EMPTY',
      'expected': 'SIZE',
      'id': 'N07',
      'nativeRow': ['100644', 'blob', 'e69de29bb2d1d6434b8b29ae775ad8c2e48c5391'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [0,
              'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
              'e69de29bb2d1d6434b8b29ae775ad8c2e48c5391',
              '473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813'],
      'rawType': 'bytes'},
     {'appendHex': '0a',
      'base': 'dormant.yml',
      'expected': 'GUARD_SHAPE',
      'id': 'N08',
      'nativeRow': ['100644', 'blob', 'bab73f5cdc718582a2cb60daa27a9f992fc55109'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57879,
              '0f965b6079d619dfaaec9846ac2a6c6b19eeb6dab0b03032c251d6ba50e1ce75',
              'bab73f5cdc718582a2cb60daa27a9f992fc55109',
              '18e34b8e2cb7f50a40434fc7017e182e8373ec6e26183eb51b5390bb2f3fd23d'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'PARENT_JOIN',
      'id': 'N09',
      'nativeRow': ['100644', 'blob', 'b487243c950523fc086576635ea1f56430c5d938'],
      'patch': {'newHex': '464c49545a5f50315f524f4f545f504149525f504152454e543a20226162636465663031323334353637383961626364656630313233343536373839616263646566303122',
                'offset': 21109,
                'oldHex': '464c49545a5f50315f524f4f545f504149525f504152454e543a20223031323334353637383961626364656630313233343536373839616263646566303132333435363722'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              '13d5b2944c094a5ce9fb459989c2ff481b34f95a3ff7c98175ede12fc66c030a',
              'b487243c950523fc086576635ea1f56430c5d938',
              '5a2239321910520026bafd832217b05348c2afe90ab18602054f672e9d196d0d'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'GUARD_SHAPE',
      'id': 'N10',
      'nativeRow': ['100644', 'blob', '9f991096b6149d1e449b3ce744d5bb07deec7728'],
      'patch': {'newHex': '6769746875622e6576656e742e6265666f7265203d3d20273031323334353637383941424344454630313233343536373839414243444546303132333435363727',
                'offset': 20222,
                'oldHex': '6769746875622e6576656e742e6265666f7265203d3d20273031323334353637383961626364656630313233343536373839616263646566303132333435363727'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              '913db0a5fe753e3bda878e0257da4b88e37f7956e6d37dbc14dc148b5c48d83d',
              '9f991096b6149d1e449b3ce744d5bb07deec7728',
              'e71f36c0c6657dfdf2391592c509ad46a2ca691c60970fc8d910863066b37541'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'GUARD_SHAPE',
      'id': 'N11',
      'nativeRow': ['100644', 'blob', '78954fd756c3c4345c53abef15aa74d233fbc322'],
      'patch': {'newHex': '6769746875622e6576656e742e6265666f7265203d3d20273030303030303030303030303030303030303030303030303030303030303030303030303030303027',
                'offset': 20222,
                'oldHex': '6769746875622e6576656e742e6265666f7265203d3d20273031323334353637383961626364656630313233343536373839616263646566303132333435363727'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              '4c9376b3eaa18cf86653e607f08d20360e741637a65e347d0369e78a0121d53c',
              '78954fd756c3c4345c53abef15aa74d233fbc322',
              '3a307c20198242bf26eaa3241c452ba3976cf3a1edeaf167fe21ba2e30e5d0f3'],
      'rawType': 'bytes'},
     {'base': 'dormant.yml',
      'expected': 'DORMANT_PIN',
      'id': 'N12',
      'nativeRow': ['100644', 'blob', '44090e55b708a41ecdb122b77107be54a102497f'],
      'patch': {'newHex': '464c49545a5f50315f524f4f545f504149525f504152454e543a20223031323334353637383961626364656630313233343536373839616263646566303132333435363722',
                'offset': 21118,
                'oldHex': '464c49545a5f50315f524f4f545f504149525f504152454e543a20223030303030303030303030303030303030303030303030303030303030303030303030303030303022'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57878,
              '530f99894e13367bfc89f3ca625a32430197b190ffdc30cf2a6d389be2c8ed28',
              '44090e55b708a41ecdb122b77107be54a102497f',
              '62303f7bc0e54916a72c8597aa25443cac96b06f4b03ce60f6004365b1bc182a'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'PARENT_JOIN',
      'id': 'N13',
      'nativeRow': ['100644', 'blob', 'aff7be4c7b95268bf7723c66c42c6a83b708803b'],
      'patch': {'newHex': '464c49545a5f50315f524f4f545f504149525f504152454e543a20223030303030303030303030303030303030303030303030303030303030303030303030303030303022',
                'offset': 21109,
                'oldHex': '464c49545a5f50315f524f4f545f504149525f504152454e543a20223031323334353637383961626364656630313233343536373839616263646566303132333435363722'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              '869f24b91006284a651dac193fb8c4ea3db2ab7cf2e9ce0e4a1ec79d6a76050a',
              'aff7be4c7b95268bf7723c66c42c6a83b708803b',
              'bb473ca20d52ed4924afa58fbe4adbcd2023b5a1547f3c6ea2e564b43b4ccdf0'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'DORMANT_RECONSTRUCT',
      'id': 'N14',
      'nativeRow': ['100644', 'blob', 'ad2a59911d1731cc9ef8f7a59a9cef390e311de8'],
      'patch': {'newHex': '466c69747a4653206f726967696e616c206e6577313720726f6f742d70616972204f7264696e41727920434f4646206e65757472616c20736f75726365206f6e6c79',
                'offset': 7,
                'oldHex': '466c69747a4653206f726967696e616c206e6577313720726f6f742d70616972206f7264696e61727920434f4646206e65757472616c20736f75726365206f6e6c79'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              'c879fa0c5ae9858175ec468ca857a6e1d5bfb4f606568fe4b71ca2005039d602',
              'ad2a59911d1731cc9ef8f7a59a9cef390e311de8',
              'f9cf3fde913ee53ba773c789e8d01d4ceeec44e6c9d675de15735f51f682053c'],
      'rawType': 'bytes'},
     {'base': 'dormant.yml',
      'expected': 'DORMANT_PIN',
      'id': 'N15',
      'nativeRow': ['100644', 'blob', 'cc6e18df58ee346fa960d9d185ff59196276aef4'],
      'patch': {'newHex': '466c69747a4653206f726967696e616c206e6577313720726f6f742d70616972204f7264696e41727920434f4646206e65757472616c20736f75726365206f6e6c79',
                'offset': 7,
                'oldHex': '466c69747a4653206f726967696e616c206e6577313720726f6f742d70616972206f7264696e61727920434f4646206e65757472616c20736f75726365206f6e6c79'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57878,
              '62853266cb8e3c88f5bb9a5525f4bbdffc0cc56adbd6bb041cd64b5b4ae5d111',
              'cc6e18df58ee346fa960d9d185ff59196276aef4',
              'dcde76c6ab603e6822043ab2afe34973e31382214b0425ceb60aecf2e3de92c5'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'GUARD_SHAPE',
      'id': 'N16',
      'nativeRow': ['100644', 'blob', '55d28a13c80578dcf17d0ddac89c4852a5bf68fa'],
      'patch': {'newHex': '6769746875622e6576656e742e6265666f726520213d20273031323334353637383961626364656630313233343536373839616263646566303132333435363727',
                'offset': 20222,
                'oldHex': '6769746875622e6576656e742e6265666f7265203d3d20273031323334353637383961626364656630313233343536373839616263646566303132333435363727'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              '04bd6f070a209f490eb34c9f5b7f257d9b1510bcedadef2a03b6a300776e6748',
              '55d28a13c80578dcf17d0ddac89c4852a5bf68fa',
              '554a38e2e8f3f6a652689813eeb0dc0bb3bf17a56da5c7ce3f852ed2a64ee859'],
      'rawType': 'bytes'},
     {'base': 'dormant-unauthorized-crlf.yml',
      'expected': 'TEXT',
      'id': 'N17',
      'nativeRow': ['100644', 'blob', '8de149c50614c3879faa16d52598b83c872308a5'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [58747,
              'e85221000ba3a3736e9decb39cedaa1ab780ffdeaf973eec12f0b19be447514e',
              '8de149c50614c3879faa16d52598b83c872308a5',
              'c8331255894ecb76150be5c2b1d3008ae7050437e751a4be841b4f35abda09b8'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'PARENT_JOIN',
      'id': 'N18',
      'nativeRow': ['100644', 'blob', 'e6a55bd0d9f79c1f552ee4ea84b46060432820ae'],
      'patch': {'newHex': '464c49545a5f50315f524f4f545f504149525f504172454e543a20223031323334353637383961626364656630313233343536373839616263646566303132333435363722',
                'offset': 21109,
                'oldHex': '464c49545a5f50315f524f4f545f504149525f504152454e543a20223031323334353637383961626364656630313233343536373839616263646566303132333435363722'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              'e58c53dd23cce9198ffb1f9a8df0d77bb302dea7d7b90e6eccc4ec4fc74a5024',
              'e6a55bd0d9f79c1f552ee4ea84b46060432820ae',
              '1feb7bffbe75d675c728b078d2243be040d65e2c2452dede8e091a9cf5b7bdec'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'GUARD_SHAPE',
      'id': 'N19',
      'nativeRow': ['100644', 'blob', 'b88230f6ed6e756dd0028226dc6e9e62369b0bae'],
      'patch': {'newHex': '6769746875622e6576656e742e6265666f7265203d3d202730313233343536373839616263646566303132333435363738396162636465663031323334353627',
                'offset': 20222,
                'oldHex': '6769746875622e6576656e742e6265666f7265203d3d20273031323334353637383961626364656630313233343536373839616263646566303132333435363727'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57868,
              'cba900ef69ee28817679fc827a3f5a5748cec952b1cae4311eb5227a4d5b30a4',
              'b88230f6ed6e756dd0028226dc6e9e62369b0bae',
              '8046771dd7e151b6542b6bf044553bbf20082f025297435a72103f96890fd08d'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'GUARD_SHAPE',
      'id': 'N20',
      'nativeRow': ['100644', 'blob', '69c484a5cafdb38215646d8430a57d71f939e4a7'],
      'patch': {'newHex': '6769746875622e6576656e742e6265666f7265203d3d202730313233343536373839616263646566303132333435363738396162636465663031323334353637272026262074727565',
                'offset': 20222,
                'oldHex': '6769746875622e6576656e742e6265666f7265203d3d20273031323334353637383961626364656630313233343536373839616263646566303132333435363727'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57877,
              '902728b6f5d01386490904866104b65e3a7f386eb42cf5d2c4a957819f54e5c4',
              '69c484a5cafdb38215646d8430a57d71f939e4a7',
              '4a9fad7ed5621d4b1df3522ac97c2fbf97a022cb99a951cc4806f658ae5d4cb4'],
      'rawType': 'bytes'},
     {'base': 'active-invented-a.yml',
      'expected': 'TEXT',
      'id': 'N21',
      'nativeRow': ['100644', 'blob', '0f8baf37eb83243e17aa075c398b24e43a898c7b'],
      'patch': {'newHex': 'ff6c69747a4653206f726967696e616c206e6577313720726f6f742d70616972206f7264696e61727920434f4646206e65757472616c20736f75726365206f6e6c79',
                'offset': 7,
                'oldHex': '466c69747a4653206f726967696e616c206e6577313720726f6f742d70616972206f7264696e61727920434f4646206e65757472616c20736f75726365206f6e6c79'},
      'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-coff-r0.yml',
      'pin': [57869,
              'be248b38303613447d9a8d52282d3e004b19a7217241a7ef3c8598785f9305c7',
              '0f8baf37eb83243e17aa075c398b24e43a898c7b',
              'f3d9e81bd855407ba7ceeb86d38224f26e4f3a08235c76b4e74267e54e6a217a'],
      'rawType': 'bytes'},
     {'base': 'dormant.yml',
      'expected': 'PATH',
      'id': 'N22',
      'nativeRow': ['100644', 'blob', '4d9310e197be06f5373ee797b219649643883491'],
      'path': '.github/workflows/flitz-clean-win32-ready-go-Root-pair-coff-r0.yml',
      'pin': [57878,
              '3a29fc5f71c8cadcff4ad4f852241314677dd409cb1087a17952d47e921be3b6',
              '4d9310e197be06f5373ee797b219649643883491',
              '212aee4189a7239bd762d532fa76cb7e5ff3b3bbdd1314bd9ae0f4974f591d57'],
      'rawType': 'bytes'}]
    positive = negative = 0
    for case in controls:
        body = bases[case["base"]]
        patch = case.get("patch")
        if patch is not None:
            before, after = bytes.fromhex(patch["oldHex"]), bytes.fromhex(patch["newHex"])
            pos = patch["offset"]
            need(body[pos:pos + len(before)] == before)
            body = body[:pos] + after + body[pos + len(before):]
        if "appendHex" in case:
            body += bytes.fromhex(case["appendHex"])
        need(gateway_entry_workflow_pin(body) == tuple(case["pin"]))
        candidate = bytearray(body) if case["rawType"] == "bytearray" else body
        row = tuple(case["nativeRow"]) if case["nativeRow"] is not None else None
        try:
            state, restored = gateway_entry_workflow_history(case["path"], candidate, row)
        except ValueError as error:
            need(error.args == (case["expected"],) and case["id"].startswith("N"))
            negative += 1
        else:
            need(state == case["expected"] and restored == dormant_raw and case["id"].startswith("P"))
            positive += 1
    need((positive, negative) == (3, 22))
    print("CLANG_FS_V62_GATEWAY_HISTORICAL_INVERSE_PURE state=PASS positive=3 refused=22 event_admission=NO")


ROOT_PAIR_METADATA_WORKFLOW_ROLE = '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml'
ROOT_PAIR_METADATA_DORMANT_PIN = (71788, 'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a', 'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35')
ROOT_PAIR_METADATA_SLOTS = {"pure": (25449, 26340), "compile": (68849, 69741)}
ROOT_PAIR_METADATA_GUARD_PREFIX = b"github.event.before == '"
ROOT_PAIR_METADATA_ENV_PREFIX = b'FLITZ_P1_PARENT: "'
ROOT_PAIR_METADATA_DORMANT_GUARD = b"false && github.event.before == '0000000000000000000000000000000000000000'"
ROOT_PAIR_METADATA_DORMANT_ENV = b'FLITZ_P1_PARENT: "0000000000000000000000000000000000000000"'


def root_pair_metadata_workflow_history_prior_v63(role, workflow_raw, native_row):
    """Only the exact historical workflow relation, never authorization or execution."""
    if type(role) is not str or role != ROOT_PAIR_METADATA_WORKFLOW_ROLE:
        raise ValueError("PATH")
    if type(workflow_raw) is not bytes:
        raise ValueError("TYPE")
    if not 0 < len(workflow_raw) <= 73728:
        raise ValueError("SIZE")
    if not workflow_raw.isascii() or b"\r" in workflow_raw or b"\0" in workflow_raw:
        raise ValueError("TEXT")
    actual_pin = gateway_entry_workflow_pin(workflow_raw)
    if type(native_row) is not tuple or native_row != ("100644", "blob", actual_pin[2]):
        raise ValueError("NATIVE_ROW")
    if len(workflow_raw) == ROOT_PAIR_METADATA_DORMANT_PIN[0]:
        if actual_pin != ROOT_PAIR_METADATA_DORMANT_PIN:
            raise ValueError("DORMANT_PIN")
        return "DORMANT", workflow_raw
    if len(workflow_raw) == 71770:
        raise ValueError("GUARD_CARDINALITY")
    if len(workflow_raw) != 71779:
        raise ValueError("GUARD_SHAPE")
    gp, ep = ROOT_PAIR_METADATA_GUARD_PREFIX, ROOT_PAIR_METADATA_ENV_PREFIX
    dg, de = ROOT_PAIR_METADATA_DORMANT_GUARD, ROOT_PAIR_METADATA_DORMANT_ENV
    # Pure is checked first because its nine-byte deletion aligns the other
    # dormant compile guard embedded prefix with the old compile start slot.
    pg, _ = ROOT_PAIR_METADATA_SLOTS["pure"]
    cg, _ = ROOT_PAIR_METADATA_SLOTS["compile"]
    if workflow_raw[pg:pg + len(gp)] == gp:
        selected, other, shift = "pure", "compile", 9
    elif workflow_raw[cg:cg + len(gp)] == gp:
        selected, other, shift = "compile", "pure", 0
    else:
        raise ValueError("GUARD_SHAPE")
    g, e = ROOT_PAIR_METADATA_SLOTS[selected]
    guard = workflow_raw[g:g + len(gp) + 41]
    parent = guard[len(gp):-1]
    if (not guard.startswith(gp) or guard[-1:] != b"'"
            or re.fullmatch(rb"[0-9a-f]{40}", parent) is None or parent == b"0" * 40):
        raise ValueError("GUARD_SHAPE")
    env = ep + parent + b'"'
    if workflow_raw[e:e + len(env)] != env:
        raise ValueError("PARENT_JOIN")
    og, oe = ROOT_PAIR_METADATA_SLOTS[other]
    og -= shift
    oe += 9 - shift
    if workflow_raw[og:og + len(dg)] != dg:
        raise ValueError("OTHER_GUARD")
    if workflow_raw[oe:oe + len(de)] != de:
        raise ValueError("OTHER_PARENT")
    restored = workflow_raw[:e] + de + workflow_raw[e + len(env):]
    dormant = restored[:g] + dg + restored[g + len(guard):]
    if gateway_entry_workflow_pin(dormant) != ROOT_PAIR_METADATA_DORMANT_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    forward_guard = dormant[:g] + guard + dormant[g + len(dg):]
    forward = forward_guard[:e] + env + forward_guard[e + len(de):]
    if forward != workflow_raw:
        raise ValueError("DORMANT_RECONSTRUCT")
    return "EXACT_" + selected.upper() + "_GUARD_INVERSE", dormant


def root_pair_metadata_workflow_history_controls(dormant_raw):
    """Exact independently frozen 35 typed/raw controls; no event authorization."""
    need(type(dormant_raw) is bytes and gateway_entry_workflow_pin(dormant_raw) == ROOT_PAIR_METADATA_DORMANT_PIN)
    gp, ep = ROOT_PAIR_METADATA_GUARD_PREFIX, ROOT_PAIR_METADATA_ENV_PREFIX
    dg, de = ROOT_PAIR_METADATA_DORMANT_GUARD, ROOT_PAIR_METADATA_DORMANT_ENV
    parents = {'a': '0123456789abcdef0123456789abcdef01234567', 'b': 'abcdef0123456789abcdef0123456789abcdef01'}
    bases = {"dormant": dormant_raw, "crlf": dormant_raw.replace(b"\n", b"\r\n"),
              "empty": b"", "oversize": b"X" * 73729}
    for role, (g, e) in ROOT_PAIR_METADATA_SLOTS.items():
        for name, parent in parents.items():
            parent = parent.encode("ascii")
            guard = gp + parent + b"'"
            env = ep + parent + b'"'
            first = dormant_raw[:g] + guard + dormant_raw[g + len(dg):]
            bases[role + "-" + name] = first[:e] + env + first[e + len(de):]
    cg, ce = ROOT_PAIR_METADATA_SLOTS["compile"]
    cg -= 9
    ce -= 9
    for name in ("a", "b"):
        parent = parents[name].encode("ascii")
        raw = bases["pure-a"]
        first = raw[:cg] + gp + parent + b"'" + raw[cg + len(dg):]
        bases["both-a" + name] = first[:ce] + ep + parent + b'"' + first[ce + len(de):]
    bases["pure-appended"] = bases["pure-a"] + b"\n"
    bases["compile-truncated"] = bases["compile-a"][:-1]
    base_pins = {'both-aa': [71770,
             '5a5541570807843fb76d1e8e60d90212c3573c3cf3031a933ca2416d3d76d856',
             '71c27a5c3f2853ed8bb4c5fc76b6908fac4442fb',
             'ebb585d423f541dfceb927e8c5b518b807338375432710aac9dd5a832e44fa83'],
 'both-ab': [71770,
             '7bfcfe7a505fd6b76aa006b3e821c44ed925167b1b277178981ef4912fe97de8',
             '60af1920af6ec3fe27cdc947a7f16549683fad34',
             'f745b05408742ecff62d50633bdbb2e4c27845b5be80f18b43c3d01e16e2ccd2'],
 'compile-a': [71779,
               '99ff57a7d1f87bd5a872d3c3a617bc45974702a870382cd2365a4a2a9c655526',
               '01c26cadebb309ff85707bf6078121631422778c',
               'e0c55e9273125ab5b46119a740a94e238a0ab560334fb328695a62109a818891'],
 'compile-b': [71779,
               '4ec9f15d51d4991a8aabb1ac65924d86200d92f44b42943ba05f711d6833d26b',
               'daba38c2597ce31e19a727079f0515a0383e7b6d',
               'df9f628b29e1a0ecd074528a8be5d2ebc1db15cc399fcaa322370110feb6338c'],
 'compile-truncated': [71778,
                       '6508c3f0f27c71d82e6ced0f3d0828bd6b92c5c4cf2e1c6c7af21fbeb17ef64f',
                       'f6ef3e89a463a4623a00d9c2c16787f7db928a59',
                       '03a84f31929021e9900feeec0b90e5c0d7934d93108baed22bc5bea2a5807d8c'],
 'crlf': [72765,
          '4691844d75f0773f3c8c800d20d5d83203e7ac0b928ff5319717e88cb0f3e345',
          'e81c5e4e4af9de15c8e1406dfb720d0fab5c18bd',
          'a624691c4d3a45a3d4332c564a4930e1a4008543475b8b59baed199d87eb81dc'],
 'dormant': [71788,
             'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
             'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
             'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
 'empty': [0,
           'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
           'e69de29bb2d1d6434b8b29ae775ad8c2e48c5391',
           '473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813'],
 'oversize': [73729,
              '44efbf4b3d40644b33c58b4422319d8c61508a3da929041dced788b7887318c0',
              '36c2a37d7d314b419d3d63dd4ed7364bf17cb569',
              'f1bf0d0cc997e52576e4bfa4365f2ca8f8fbd1079f2812f038c0c915318f7111'],
 'pure-a': [71779,
            'ed515bf4d1fe60b8539e7ddf9266031252731f701082d0362e66b5bc342d5272',
            'a98c7a33ad783f7102a780057e5f3e9418a5a230',
            'dfa1392696b8a15a19e46682452c52fcbf9973a23b7a807b0762844549ca0f99'],
 'pure-appended': [71780,
                   '924c32ebdf51238245bdc66e41dd0a48a127494f468d303400bad6e3e81e90bd',
                   'f56f7fc03d60241fa6b2b3f3b84a299b24810ee7',
                   'dc6f8a99b2f0009c7bf62c953773a7c42601f16a64a9c65afc1c006c82fa72f3'],
 'pure-b': [71779,
            'b3874c8662e19c89d1e660862d14f6949ea9ffaa5ac7de7eea73dce35e23832a',
            '2ed852afdf2b0012012f1183b2a02243a29e3750',
            'ad741c91a53a598c85190d10ebaaee2b977295f181e118756619ee8258ce51b8']}
    need({name: list(gateway_entry_workflow_pin(raw)) for name, raw in bases.items()} == base_pins)
    controls = [{'base': 'dormant',
  'expect': 'DORMANT',
  'id': 'P01',
  'nativeRow': ['100644', 'blob', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
          'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
          'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'EXACT_PURE_GUARD_INVERSE',
  'id': 'P02',
  'nativeRow': ['100644', 'blob', 'a98c7a33ad783f7102a780057e5f3e9418a5a230'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'ed515bf4d1fe60b8539e7ddf9266031252731f701082d0362e66b5bc342d5272',
          'a98c7a33ad783f7102a780057e5f3e9418a5a230',
          'dfa1392696b8a15a19e46682452c52fcbf9973a23b7a807b0762844549ca0f99'],
  'rawType': 'bytes'},
 {'base': 'pure-b',
  'expect': 'EXACT_PURE_GUARD_INVERSE',
  'id': 'P03',
  'nativeRow': ['100644', 'blob', '2ed852afdf2b0012012f1183b2a02243a29e3750'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'b3874c8662e19c89d1e660862d14f6949ea9ffaa5ac7de7eea73dce35e23832a',
          '2ed852afdf2b0012012f1183b2a02243a29e3750',
          'ad741c91a53a598c85190d10ebaaee2b977295f181e118756619ee8258ce51b8'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'EXACT_COMPILE_GUARD_INVERSE',
  'id': 'P04',
  'nativeRow': ['100644', 'blob', '01c26cadebb309ff85707bf6078121631422778c'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '99ff57a7d1f87bd5a872d3c3a617bc45974702a870382cd2365a4a2a9c655526',
          '01c26cadebb309ff85707bf6078121631422778c',
          'e0c55e9273125ab5b46119a740a94e238a0ab560334fb328695a62109a818891'],
  'rawType': 'bytes'},
 {'base': 'compile-b',
  'expect': 'EXACT_COMPILE_GUARD_INVERSE',
  'id': 'P05',
  'nativeRow': ['100644', 'blob', 'daba38c2597ce31e19a727079f0515a0383e7b6d'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '4ec9f15d51d4991a8aabb1ac65924d86200d92f44b42943ba05f711d6833d26b',
          'daba38c2597ce31e19a727079f0515a0383e7b6d',
          'df9f628b29e1a0ecd074528a8be5d2ebc1db15cc399fcaa322370110feb6338c'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'PATH',
  'id': 'N01',
  'nativeRow': ['100644', 'blob', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/other.yml',
  'pin': [71788,
          'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
          'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
          'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'PATH',
  'id': 'N02',
  'nativeRow': ['100644', 'blob', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'tuple',
  'patches': [],
  'path': 17,
  'pin': [71788,
          'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
          'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
          'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'TYPE',
  'id': 'N03',
  'nativeRow': ['100644', 'blob', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
          'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
          'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
  'rawType': 'bytearray'},
 {'base': 'empty',
  'expect': 'SIZE',
  'id': 'N04',
  'nativeRow': ['100644', 'blob', 'e69de29bb2d1d6434b8b29ae775ad8c2e48c5391'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [0,
          'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
          'e69de29bb2d1d6434b8b29ae775ad8c2e48c5391',
          '473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813'],
  'rawType': 'bytes'},
 {'base': 'oversize',
  'expect': 'SIZE',
  'id': 'N05',
  'nativeRow': ['100644', 'blob', '36c2a37d7d314b419d3d63dd4ed7364bf17cb569'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [73729,
          '44efbf4b3d40644b33c58b4422319d8c61508a3da929041dced788b7887318c0',
          '36c2a37d7d314b419d3d63dd4ed7364bf17cb569',
          'f1bf0d0cc997e52576e4bfa4365f2ca8f8fbd1079f2812f038c0c915318f7111'],
  'rawType': 'bytes'},
 {'base': 'crlf',
  'expect': 'TEXT',
  'id': 'N06',
  'nativeRow': ['100644', 'blob', 'e81c5e4e4af9de15c8e1406dfb720d0fab5c18bd'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [72765,
          '4691844d75f0773f3c8c800d20d5d83203e7ac0b928ff5319717e88cb0f3e345',
          'e81c5e4e4af9de15c8e1406dfb720d0fab5c18bd',
          'a624691c4d3a45a3d4332c564a4930e1a4008543475b8b59baed199d87eb81dc'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'TEXT',
  'id': 'N07',
  'nativeRow': ['100644', 'blob', 'd30276f029a8cb920ee4dc7a865cbef55d8e8bfb'],
  'nativeType': 'tuple',
  'patches': [{'at': 0, 'new': '00', 'old': '6e'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          '3ed6f2e2c774fd24317abb3d698c820bd0368bdfde48cbe8151ebcf57727dcee',
          'd30276f029a8cb920ee4dc7a865cbef55d8e8bfb',
          '0ed393886920d58b0da55f40a33d472082c8fc3534764f4d98e0976a674f16b8'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'TEXT',
  'id': 'N08',
  'nativeRow': ['100644', 'blob', 'f83026d84b181c411dec74f8b1a00ad7e09e9520'],
  'nativeType': 'tuple',
  'patches': [{'at': 0, 'new': 'ff', 'old': '6e'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          '1891f18cda4694153b1c5ae49e6446d46df0ec78d948e7eadcbb400f109c7678',
          'f83026d84b181c411dec74f8b1a00ad7e09e9520',
          'bfafdb2f8fd71ce4ea7ce51673684bd9cb2bdd245f36f0a21c9ef06157bfbc8d'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'NATIVE_ROW',
  'id': 'N09',
  'nativeRow': ['100644', 'blob', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'list',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
          'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
          'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'NATIVE_ROW',
  'id': 'N10',
  'nativeRow': ['100644', 'blob', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'ed515bf4d1fe60b8539e7ddf9266031252731f701082d0362e66b5bc342d5272',
          'a98c7a33ad783f7102a780057e5f3e9418a5a230',
          'dfa1392696b8a15a19e46682452c52fcbf9973a23b7a807b0762844549ca0f99'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'NATIVE_ROW',
  'id': 'N11',
  'nativeRow': ['100755', 'blob', '01c26cadebb309ff85707bf6078121631422778c'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '99ff57a7d1f87bd5a872d3c3a617bc45974702a870382cd2365a4a2a9c655526',
          '01c26cadebb309ff85707bf6078121631422778c',
          'e0c55e9273125ab5b46119a740a94e238a0ab560334fb328695a62109a818891'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'NATIVE_ROW',
  'id': 'N12',
  'nativeRow': ['100644', 'tree', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
          'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
          'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'DORMANT_PIN',
  'id': 'N13',
  'nativeRow': ['100644', 'blob', 'b0647505068391b2e7a9e46c4e2a54e5ef82b7d1'],
  'nativeType': 'tuple',
  'patches': [{'at': 0, 'new': '4e', 'old': '6e'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          '6f4f8bceb6020297d53f94f58cf2607c466f4d54ecb02171ea48ab59feaeac9b',
          'b0647505068391b2e7a9e46c4e2a54e5ef82b7d1',
          '510adf3bfd01f6b793683cc0440b507394ccfd53292e212ec1cf990f6cd6ef9e'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'GUARD_SHAPE',
  'id': 'N14',
  'nativeRow': ['100644', 'blob', 'b322f6abb32b96ab7202393eb3d245cdec28d6d0'],
  'nativeType': 'tuple',
  'patches': [{'at': 25473, 'new': '41', 'old': '30'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '6346fc8f88262633ff1d32242e9aaef56adfc596ba85ab522b082663dcf9b3e1',
          'b322f6abb32b96ab7202393eb3d245cdec28d6d0',
          'c54bba043f8ed6c37bf83e0200e281d26448eab9cafc265c1a7b19f4f344f46e'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'GUARD_SHAPE',
  'id': 'N15',
  'nativeRow': ['100644', 'blob', 'f0c599bf320d76b0a74df0da2597a3fd3bd11ccf'],
  'nativeType': 'tuple',
  'patches': [{'at': 68873, 'new': '41', 'old': '30'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '430fa4e9eb98ce05238190f5858ffd3eaff17689e3cfc19f8d97153fca10d21e',
          'f0c599bf320d76b0a74df0da2597a3fd3bd11ccf',
          'f93a1b960856eedaab22e9a23609724bb906b02935c13e543de64d4bfd70b8f5'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'GUARD_SHAPE',
  'id': 'N16',
  'nativeRow': ['100644', 'blob', '661959c3b44e73f96ba334543b1062c80ed8490a'],
  'nativeType': 'tuple',
  'patches': [{'at': 25473,
               'new': '30303030303030303030303030303030303030303030303030303030303030303030303030303030',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '6c2dd5229af5b59e8c676babc2836c32ff5dc9b9dd652a61b8cc86ee6239230b',
          '661959c3b44e73f96ba334543b1062c80ed8490a',
          'c06c0973103d5d820cf5f96878d294a2a682d113291e73ce9e44e8443855c2ab'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'GUARD_SHAPE',
  'id': 'N17',
  'nativeRow': ['100644', 'blob', 'cf60d0255e917d90d711fd19208ddb526c0def5f'],
  'nativeType': 'tuple',
  'patches': [{'at': 68873,
               'new': '30303030303030303030303030303030303030303030303030303030303030303030303030303030',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '069761756166918b78b413d8a670205ada911994bb46a2d9fb134c8c04893450',
          'cf60d0255e917d90d711fd19208ddb526c0def5f',
          '90a02094874dcf482c273270eccf836ca604ec926d175de8c4d9b9f9ddc0bf6e'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'PARENT_JOIN',
  'id': 'N18',
  'nativeRow': ['100644', 'blob', 'dcfffe5eae22a44eeaa71f03c68ffa17a5973330'],
  'nativeType': 'tuple',
  'patches': [{'at': 26358,
               'new': '61626364656630313233343536373839616263646566303132333435363738396162636465663031',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'e9fb641816d45c085c218f0e0a451f98697cdba3f3560dca0a1657259aed405e',
          'dcfffe5eae22a44eeaa71f03c68ffa17a5973330',
          '59d002a10cfd34f69e11456fe30a96026cf93a8ce4c1e211f6ca59b385b82cf1'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'PARENT_JOIN',
  'id': 'N19',
  'nativeRow': ['100644', 'blob', '023dcc9cf910ff242204357caa4b4a1fb0c60785'],
  'nativeType': 'tuple',
  'patches': [{'at': 69759,
               'new': '61626364656630313233343536373839616263646566303132333435363738396162636465663031',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '883b92ac2888eab9f2e3b481ac2c0ef9910d88f15fc7dcaa7dadc106db59d7e4',
          '023dcc9cf910ff242204357caa4b4a1fb0c60785',
          '625626923784c4580f6038eff7206540414b12562a10f8dc7cfc3fc578cfe4ee'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'OTHER_GUARD',
  'id': 'N20',
  'nativeRow': ['100644', 'blob', '339a386adb9ce5cec8ba7920f9a12423d3741e0e'],
  'nativeType': 'tuple',
  'patches': [{'at': 68840, 'new': '46', 'old': '66'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'db4faa50c130fde16bbab77319c92beebbe1f1bbe2531ac1939dae7d5dfcb8de',
          '339a386adb9ce5cec8ba7920f9a12423d3741e0e',
          '3274fac7cd99806aeeaabd375a3fbac05edd05621527b1aceef606cd93a877bb'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'OTHER_PARENT',
  'id': 'N21',
  'nativeRow': ['100644', 'blob', '0062c61ac80625ba532db5084ba405a0b7f421f6'],
  'nativeType': 'tuple',
  'patches': [{'at': 26367, 'new': '31', 'old': '30'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'afa5563674f6a54e6f1c23e4095d4fda683c32037ad5962bfe38fe3405b0c6fd',
          '0062c61ac80625ba532db5084ba405a0b7f421f6',
          '8aa31e9b47ca465607532b07ee1ec62d45fb039ff7e142794bb170d7c55a05d0'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'DORMANT_RECONSTRUCT',
  'id': 'N22',
  'nativeRow': ['100644', 'blob', '88efc13e96a40aad4dd4437f8c93899dafc0b19c'],
  'nativeType': 'tuple',
  'patches': [{'at': 26431, 'new': '50555245', 'old': '70757265'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '75c5e786c9c6b150bc108274eee6da443b1e116a9f7fad0fb4c44b98fd5fc802',
          '88efc13e96a40aad4dd4437f8c93899dafc0b19c',
          '2f29f1e4c6fbdaf5ca0af44083645eefbeba28b9188ce937517579821dfc8426'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'DORMANT_RECONSTRUCT',
  'id': 'N23',
  'nativeRow': ['100644', 'blob', '43ce843082e1a16e44b835ca53a5d4738d5b30ea'],
  'nativeType': 'tuple',
  'patches': [{'at': 69936, 'new': '58', 'old': '64'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '45e40763dbf3633c06272daaa5f89a3f2fe0e643b11dd8287f91804bd017c0f6',
          '43ce843082e1a16e44b835ca53a5d4738d5b30ea',
          '9696d05a874072d12f10f26b7557a532faf27aa5be431b663b4d683d454f7dfa'],
  'rawType': 'bytes'},
 {'base': 'both-aa',
  'expect': 'GUARD_CARDINALITY',
  'id': 'N24',
  'nativeRow': ['100644', 'blob', '71c27a5c3f2853ed8bb4c5fc76b6908fac4442fb'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71770,
          '5a5541570807843fb76d1e8e60d90212c3573c3cf3031a933ca2416d3d76d856',
          '71c27a5c3f2853ed8bb4c5fc76b6908fac4442fb',
          'ebb585d423f541dfceb927e8c5b518b807338375432710aac9dd5a832e44fa83'],
  'rawType': 'bytes'},
 {'base': 'both-ab',
  'expect': 'GUARD_CARDINALITY',
  'id': 'N25',
  'nativeRow': ['100644', 'blob', '60af1920af6ec3fe27cdc947a7f16549683fad34'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71770,
          '7bfcfe7a505fd6b76aa006b3e821c44ed925167b1b277178981ef4912fe97de8',
          '60af1920af6ec3fe27cdc947a7f16549683fad34',
          'f745b05408742ecff62d50633bdbb2e4c27845b5be80f18b43c3d01e16e2ccd2'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'PARENT_JOIN',
  'id': 'N26',
  'nativeRow': ['100644', 'blob', '51567014e60a768563f1023fc08f36147bd27f3b'],
  'nativeType': 'tuple',
  'patches': [{'at': 26358,
               'new': '30303030303030303030303030303030303030303030303030303030303030303030303030303030',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'f371d2ffc2b8b0d73f86f2e1fbcb4b6a756e0cf72571277e21b79471c95949f8',
          '51567014e60a768563f1023fc08f36147bd27f3b',
          'fb70fe63c5af9bbffc79ecd7739b6026043810d088e730ed4433ccf92c620995'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'DORMANT_PIN',
  'id': 'N27',
  'nativeRow': ['100644', 'blob', '761ecc344594ae3452aeb1038adac908549595c3'],
  'nativeType': 'tuple',
  'patches': [{'at': 69768,
               'new': '30313233343536373839616263646566303132333435363738396162636465663031323334353637',
               'old': '30303030303030303030303030303030303030303030303030303030303030303030303030303030'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          '343692968fb886e7e4ead0ca98fa71fd1ca7ef4cce35906f6953a1097c904dd5',
          '761ecc344594ae3452aeb1038adac908549595c3',
          '6afc71683e36360a20f369995d77a0c9dbeb299bc8c0ddf281ef54b54f46d72b'],
  'rawType': 'bytes'},
 {'base': 'pure-appended',
  'expect': 'GUARD_SHAPE',
  'id': 'N28',
  'nativeRow': ['100644', 'blob', 'f56f7fc03d60241fa6b2b3f3b84a299b24810ee7'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71780,
          '924c32ebdf51238245bdc66e41dd0a48a127494f468d303400bad6e3e81e90bd',
          'f56f7fc03d60241fa6b2b3f3b84a299b24810ee7',
          'dc6f8a99b2f0009c7bf62c953773a7c42601f16a64a9c65afc1c006c82fa72f3'],
  'rawType': 'bytes'},
 {'base': 'compile-truncated',
  'expect': 'GUARD_SHAPE',
  'id': 'N29',
  'nativeRow': ['100644', 'blob', 'f6ef3e89a463a4623a00d9c2c16787f7db928a59'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71778,
          '6508c3f0f27c71d82e6ced0f3d0828bd6b92c5c4cf2e1c6c7af21fbeb17ef64f',
          'f6ef3e89a463a4623a00d9c2c16787f7db928a59',
          '03a84f31929021e9900feeec0b90e5c0d7934d93108baed22bc5bea2a5807d8c'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'DORMANT_RECONSTRUCT',
  'id': 'N30',
  'nativeRow': ['100644', 'blob', 'a15b2ab5f54be2d51321d674521e2e52a32ecf38'],
  'nativeType': 'tuple',
  'patches': [{'at': 0, 'new': '4e', 'old': '6e'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'f4054adfdca3f74bc5f9823eb571c2c288810cfd6638c5bf7f2e2f4ec1fef018',
          'a15b2ab5f54be2d51321d674521e2e52a32ecf38',
          'cbbcf2e58fcf8dedd8187ae242a107394badeaa5bb49eb298a5899e9c93cff4f'],
  'rawType': 'bytes'}]
    positive = negative = 0
    for control in controls:
        raw = bases[control["base"]]
        for patch in control["patches"]:
            at = patch["at"]
            old = bytes.fromhex(patch["old"])
            new = bytes.fromhex(patch["new"])
            need(raw[at:at + len(old)] == old)
            raw = raw[:at] + new + raw[at + len(old):]
        need(list(gateway_entry_workflow_pin(raw)) == control["pin"])
        body = raw if control["rawType"] == "bytes" else bytearray(raw)
        row = tuple(control["nativeRow"]) if control["nativeType"] == "tuple" else list(control["nativeRow"])
        try:
            state, restored = root_pair_metadata_workflow_history_prior_v63(control["path"], body, row)
        except ValueError as error:
            need(str(error) == control["expect"] and control["id"].startswith("N"))
            negative += 1
        else:
            need(state == control["expect"] and restored == dormant_raw and control["id"].startswith("P"))
            positive += 1
    need((positive, negative) == (5, 30))
    print("CLANG_FS_V63_ROOT_PAIR_METADATA_HISTORICAL_INVERSE_PURE state=PASS positive=5 refused=30 event_admission=NO")


ROOT_PAIR_METADATA_CORRECTED_DORMANT_PIN = (71762, '767a7b46b68acc555b473117852ad289202754f022ec6c2694ade209bc5e163b', '42857c48e39e175249432301195a89f71c005f1b', '9f11a9bfa9139f2d691977420998f3de9b4b85a4f8b1dc118fadab74a03bce9b')
ROOT_PAIR_METADATA_CORRECTED_SLOTS = {"pure": (25449, 26340), "compile": (68823, 69715)}
ROOT_PAIR_METADATA_COMMENT_SPAN_OFFSET = 44025
ROOT_PAIR_METADATA_PRIOR_SPAN_PIN = (24657, '16938a288230096055294630ea5d16137a2f1ca405374ea91e650d923d374f1a', '50dae022821297e8f2a3518490a4712d886944ab', 'c73eaeb761949a29fca3b327306ed54cbee0721f8c867ca770f6f46984c5f2d7')
ROOT_PAIR_METADATA_CORRECTED_SPAN_PIN = (24631, 'd836a82dc41a4edc8bacbfa30321768652fef8f6afb3bbdb70ce44406485a56c', '6a2f5adc94d52c404fec7cf78c78f5568154da8c', '29868314e0629a8e3e72783314a8e81e0c65f30b8e8e527aaca86cdefe6698c4')
ROOT_PAIR_METADATA_PRIOR_COMMENTS = ((1, b'          # Original exact four-role source custody, no stock or native tool in parser.\n'),
 (35, b'            # Discover only lexical parent names first. No filesystem observation\n'),
 (36, b'            # precedes validation of the root and every ancestor in root-to-leaf order.\n'),
 (62, b'            # The leaf is observed only after the closed root-to-parent walk.\n'),
 (82, b'          # Exact tracked source owner helpers. No arbitrary path/code acquisition.\n'),
 (90, b'          # Exact four tracked LF source owners, parser includes both frozen composed programs.\n'),
 (249, b'          # One known retirement path only. No successor after an unknown operation.\n'),
 (298,
  b'              # The separately authorized compile guard is dormant. Its actor rechecks the exact same pure contr'
  b'act before any stock body or direct CL.\n'))


def root_pair_metadata_corrected_from_prior(prior_dormant):
    """The one exact measured old-to-corrected run-comment relocation."""
    if gateway_entry_workflow_pin(prior_dormant) != ROOT_PAIR_METADATA_DORMANT_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    i = ROOT_PAIR_METADATA_COMMENT_SPAN_OFFSET
    span = prior_dormant[i:i + ROOT_PAIR_METADATA_PRIOR_SPAN_PIN[0]]
    if gateway_entry_workflow_pin(span) != ROOT_PAIR_METADATA_PRIOR_SPAN_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    lines = span.splitlines(keepends=True)
    comments = ROOT_PAIR_METADATA_PRIOR_COMMENTS
    indices = {number for number, _ in comments}
    if (len(lines) != 314 or lines[0] != b"        run: &rootPairLive |\n"
            or any(lines[number] != comment for number, comment in comments)):
        raise ValueError("DORMANT_RECONSTRUCT")
    corrected_span = b"".join(b"        " + comment.lstrip(b" ") for _, comment in comments)
    corrected_span += b"".join(line for number, line in enumerate(lines) if number not in indices)
    if gateway_entry_workflow_pin(corrected_span) != ROOT_PAIR_METADATA_CORRECTED_SPAN_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    corrected = prior_dormant[:i] + corrected_span + prior_dormant[i + len(span):]
    if gateway_entry_workflow_pin(corrected) != ROOT_PAIR_METADATA_CORRECTED_DORMANT_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    return corrected


def root_pair_metadata_prior_from_corrected(corrected_dormant):
    """Return exact prior dormant bytes only to run the historical controls."""
    if gateway_entry_workflow_pin(corrected_dormant) != ROOT_PAIR_METADATA_CORRECTED_DORMANT_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    i = ROOT_PAIR_METADATA_COMMENT_SPAN_OFFSET
    span = corrected_dormant[i:i + ROOT_PAIR_METADATA_CORRECTED_SPAN_PIN[0]]
    if gateway_entry_workflow_pin(span) != ROOT_PAIR_METADATA_CORRECTED_SPAN_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    lines = span.splitlines(keepends=True)
    comments = dict(ROOT_PAIR_METADATA_PRIOR_COMMENTS)
    if (len(lines) != 314 or lines[8] != b"        run: &rootPairLive |\n"
            or lines[:8] != [b"        " + text.lstrip(b" ") for text in comments.values()]):
        raise ValueError("DORMANT_RECONSTRUCT")
    cursor = iter(lines[8:])
    restored_span = b"".join(comments[number] if number in comments else next(cursor) for number in range(314))
    if (next(cursor, None) is not None
            or gateway_entry_workflow_pin(restored_span) != ROOT_PAIR_METADATA_PRIOR_SPAN_PIN):
        raise ValueError("DORMANT_RECONSTRUCT")
    prior_dormant = corrected_dormant[:i] + restored_span + corrected_dormant[i + len(span):]
    if (gateway_entry_workflow_pin(prior_dormant) != ROOT_PAIR_METADATA_DORMANT_PIN
            or root_pair_metadata_corrected_from_prior(prior_dormant) != corrected_dormant):
        raise ValueError("DORMANT_RECONSTRUCT")
    return prior_dormant


def root_pair_metadata_workflow_current_bytes(role, workflow_raw, native_row):
    """Only the exact corrected current workflow bytes, never authorization or execution."""
    if type(role) is not str or role != ROOT_PAIR_METADATA_WORKFLOW_ROLE:
        raise ValueError("PATH")
    if type(workflow_raw) is not bytes:
        raise ValueError("TYPE")
    if not 0 < len(workflow_raw) <= 73728:
        raise ValueError("SIZE")
    if not workflow_raw.isascii() or b"\r" in workflow_raw or b"\0" in workflow_raw:
        raise ValueError("TEXT")
    actual_pin = gateway_entry_workflow_pin(workflow_raw)
    if type(native_row) is not tuple or native_row != ("100644", "blob", actual_pin[2]):
        raise ValueError("NATIVE_ROW")
    if len(workflow_raw) == ROOT_PAIR_METADATA_CORRECTED_DORMANT_PIN[0]:
        if actual_pin != ROOT_PAIR_METADATA_CORRECTED_DORMANT_PIN:
            raise ValueError("DORMANT_PIN")
        return "DORMANT", workflow_raw
    if len(workflow_raw) == 71744:
        raise ValueError("GUARD_CARDINALITY")
    if len(workflow_raw) != 71753:
        raise ValueError("GUARD_SHAPE")
    gp, ep = ROOT_PAIR_METADATA_GUARD_PREFIX, ROOT_PAIR_METADATA_ENV_PREFIX
    dg, de = ROOT_PAIR_METADATA_DORMANT_GUARD, ROOT_PAIR_METADATA_DORMANT_ENV
    # Pure is checked first because its nine-byte deletion aligns the other
    # dormant compile guard embedded prefix with the old compile start slot.
    pg, _ = ROOT_PAIR_METADATA_CORRECTED_SLOTS["pure"]
    cg, _ = ROOT_PAIR_METADATA_CORRECTED_SLOTS["compile"]
    if workflow_raw[pg:pg + len(gp)] == gp:
        selected, other, shift = "pure", "compile", 9
    elif workflow_raw[cg:cg + len(gp)] == gp:
        selected, other, shift = "compile", "pure", 0
    else:
        raise ValueError("GUARD_SHAPE")
    g, e = ROOT_PAIR_METADATA_CORRECTED_SLOTS[selected]
    guard = workflow_raw[g:g + len(gp) + 41]
    parent = guard[len(gp):-1]
    if (not guard.startswith(gp) or guard[-1:] != b"'"
            or re.fullmatch(rb"[0-9a-f]{40}", parent) is None or parent == b"0" * 40):
        raise ValueError("GUARD_SHAPE")
    env = ep + parent + b'"'
    if workflow_raw[e:e + len(env)] != env:
        raise ValueError("PARENT_JOIN")
    og, oe = ROOT_PAIR_METADATA_CORRECTED_SLOTS[other]
    og -= shift
    oe += 9 - shift
    if workflow_raw[og:og + len(dg)] != dg:
        raise ValueError("OTHER_GUARD")
    if workflow_raw[oe:oe + len(de)] != de:
        raise ValueError("OTHER_PARENT")
    restored = workflow_raw[:e] + de + workflow_raw[e + len(env):]
    dormant = restored[:g] + dg + restored[g + len(guard):]
    if gateway_entry_workflow_pin(dormant) != ROOT_PAIR_METADATA_CORRECTED_DORMANT_PIN:
        raise ValueError("DORMANT_RECONSTRUCT")
    forward_guard = dormant[:g] + guard + dormant[g + len(dg):]
    forward = forward_guard[:e] + env + forward_guard[e + len(de):]
    if forward != workflow_raw:
        raise ValueError("DORMANT_RECONSTRUCT")
    return "EXACT_" + selected.upper() + "_GUARD_INVERSE", dormant



def root_pair_metadata_workflow_history(role, workflow_raw, native_row):
    """Current admission is corrected only; return the old shape for history."""
    state, corrected = root_pair_metadata_workflow_current_bytes(role, workflow_raw, native_row)
    return state, root_pair_metadata_prior_from_corrected(corrected)


def root_pair_metadata_workflow_corrected_controls(prior_dormant):
    """The 43 new exact controls, kept separate from the historical 35."""
    need(type(prior_dormant) is bytes and gateway_entry_workflow_pin(prior_dormant) == ROOT_PAIR_METADATA_DORMANT_PIN)
    dormant = root_pair_metadata_corrected_from_prior(prior_dormant)
    need(root_pair_metadata_prior_from_corrected(dormant) == prior_dormant)
    gp, ep = ROOT_PAIR_METADATA_GUARD_PREFIX, ROOT_PAIR_METADATA_ENV_PREFIX
    dg, de = ROOT_PAIR_METADATA_DORMANT_GUARD, ROOT_PAIR_METADATA_DORMANT_ENV
    parents = {'a': '0123456789abcdef0123456789abcdef01234567', 'b': 'abcdef0123456789abcdef0123456789abcdef01'}
    bases = {"dormant": dormant, "crlf": dormant.replace(b"\n", b"\r\n"),
              "empty": b"", "oversize": b"X" * 73729, "prior-dormant": prior_dormant}
    for tag, raw, slots in (("", dormant, ROOT_PAIR_METADATA_CORRECTED_SLOTS),
                            ("prior-", prior_dormant, ROOT_PAIR_METADATA_SLOTS)):
        for role, (g, e) in slots.items():
            for name, parent in parents.items():
                parent = parent.encode("ascii")
                guard, env = gp + parent + b"'", ep + parent + b'"'
                first = raw[:g] + guard + raw[g + len(dg):]
                bases[tag + role + "-" + name] = first[:e] + env + first[e + len(de):]
    cg, ce = ROOT_PAIR_METADATA_CORRECTED_SLOTS["compile"]
    cg -= 9
    ce -= 9
    for name in ("a", "b"):
        parent = parents[name].encode("ascii")
        raw = bases["pure-a"]
        first = raw[:cg] + gp + parent + b"'" + raw[cg + len(dg):]
        bases["both-a" + name] = first[:ce] + ep + parent + b'"' + first[ce + len(de):]
    bases["pure-appended"] = bases["pure-a"] + b"\n"
    bases["compile-truncated"] = bases["compile-a"][:-1]
    base_pins = {'both-aa': [71744,
             'b804eda066d8534c9815ee8320703d9a68591c20980f2612d7a3bf3b9226241f',
             '5c21f99da58f246c5a8af495b7ec534e20f57e19',
             '1e3ae5434f86eb2242509f24677ace2e9f2c54b72a82ab48980e0f7db67f9a06'],
 'both-ab': [71744,
             'b8bca49cd3560934debda52fb1e7ce16b5faf4ebf6594eb4ac1333b46b1ff8e2',
             '83de88c3df2f6c4b8f53e49eb479271cfa5b4aa9',
             '632920fa2bc994aefa6ee2121b358b9918c018561dc0c5c23d4568f6688f87f4'],
 'compile-a': [71753,
               'a06a91e31b8804f82590f9aa262f7ffdcbf1cc18cafdc9777d7f542fa6c54edc',
               'f8bce7f7c81792e3b76b5dc89924f9cf3625c307',
               '15a7d7744555c173671a16223bdd21105ba955b8285a7d3504c5ad90ddb40369'],
 'compile-b': [71753,
               'ee24266cda3434fd46eee1db3c7c1b903796a3bd76200089627514209b28dfcc',
               '706a53589d09ed16d299634a0e9c9a918cc2bd8e',
               '7068f8b500d83d541b89873649efffc23c20f276abddce4e593498b0e31d89e3'],
 'compile-truncated': [71752,
                       '8689f1c1908331e3cd5d9d70b041676421a91f316c6e8f43845f146acc68de86',
                       'e29fc1047932c79a60d376e9ef61b1d7acb07091',
                       '34f8b6d1f4492710f74522cd7195288130d31c6e54c51f7f9bb6b9ab8ded9646'],
 'crlf': [72739,
          '52bc917b207a64080c35b0dab1bbe5f41a479b0ab399f99de70a69baffce7295',
          'b9b82e148ae3bd7feadca3561c6c50899a983a2f',
          '2581688e4bb461ad9538bc0d4710a8b0f510ec3b952945e2a51aa0d53fd7a338'],
 'dormant': [71762,
             '767a7b46b68acc555b473117852ad289202754f022ec6c2694ade209bc5e163b',
             '42857c48e39e175249432301195a89f71c005f1b',
             '9f11a9bfa9139f2d691977420998f3de9b4b85a4f8b1dc118fadab74a03bce9b'],
 'empty': [0,
           'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
           'e69de29bb2d1d6434b8b29ae775ad8c2e48c5391',
           '473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813'],
 'oversize': [73729,
              '44efbf4b3d40644b33c58b4422319d8c61508a3da929041dced788b7887318c0',
              '36c2a37d7d314b419d3d63dd4ed7364bf17cb569',
              'f1bf0d0cc997e52576e4bfa4365f2ca8f8fbd1079f2812f038c0c915318f7111'],
 'prior-compile-a': [71779,
                     '99ff57a7d1f87bd5a872d3c3a617bc45974702a870382cd2365a4a2a9c655526',
                     '01c26cadebb309ff85707bf6078121631422778c',
                     'e0c55e9273125ab5b46119a740a94e238a0ab560334fb328695a62109a818891'],
 'prior-compile-b': [71779,
                     '4ec9f15d51d4991a8aabb1ac65924d86200d92f44b42943ba05f711d6833d26b',
                     'daba38c2597ce31e19a727079f0515a0383e7b6d',
                     'df9f628b29e1a0ecd074528a8be5d2ebc1db15cc399fcaa322370110feb6338c'],
 'prior-dormant': [71788,
                   'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
                   'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
                   'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
 'prior-pure-a': [71779,
                  'ed515bf4d1fe60b8539e7ddf9266031252731f701082d0362e66b5bc342d5272',
                  'a98c7a33ad783f7102a780057e5f3e9418a5a230',
                  'dfa1392696b8a15a19e46682452c52fcbf9973a23b7a807b0762844549ca0f99'],
 'prior-pure-b': [71779,
                  'b3874c8662e19c89d1e660862d14f6949ea9ffaa5ac7de7eea73dce35e23832a',
                  '2ed852afdf2b0012012f1183b2a02243a29e3750',
                  'ad741c91a53a598c85190d10ebaaee2b977295f181e118756619ee8258ce51b8'],
 'pure-a': [71753,
            '18139f8556d3295c22bce84a5df56db0a8283eccbceeb6c85410910bf0f05228',
            '29206f51d4f657ce23049a19721eaef0710e7953',
            'a240e01212ce6bb2c4f9a93b4e91d10efc7418662fa580d7e1bf5ea2fc808141'],
 'pure-appended': [71754,
                   '7d8f5d163642d3fb6629616c54916a70a81d0514e82ec6bfcf1b364d3c0e06d6',
                   '7b0c079d22ab24fed74dfed4f7a8f379515829a0',
                   '8e5c285cfe31b5164532576edb29eddfecf3eb119c829475c108c97d1ee5be4a'],
 'pure-b': [71753,
            '2753bc8a120307bca20c8e1d9831addf940907644bb5ed0da53d884daf42d5a5',
            '592d034cbc2853cc0d0bda9449e1150e644b1980',
            'd16a55172a948d3ad5559ed3bc38acbb829268dd6b78f5170dc54f424568d368']}
    need(set(bases) == set(base_pins))
    for name, body in bases.items():
        need(list(gateway_entry_workflow_pin(body)) == base_pins[name])
    controls = [{'base': 'dormant',
  'expect': 'DORMANT',
  'id': 'RP01',
  'nativeRow': ['100644', 'blob', '42857c48e39e175249432301195a89f71c005f1b'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          '767a7b46b68acc555b473117852ad289202754f022ec6c2694ade209bc5e163b',
          '42857c48e39e175249432301195a89f71c005f1b',
          '9f11a9bfa9139f2d691977420998f3de9b4b85a4f8b1dc118fadab74a03bce9b'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'EXACT_PURE_GUARD_INVERSE',
  'id': 'RP02',
  'nativeRow': ['100644', 'blob', '29206f51d4f657ce23049a19721eaef0710e7953'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '18139f8556d3295c22bce84a5df56db0a8283eccbceeb6c85410910bf0f05228',
          '29206f51d4f657ce23049a19721eaef0710e7953',
          'a240e01212ce6bb2c4f9a93b4e91d10efc7418662fa580d7e1bf5ea2fc808141'],
  'rawType': 'bytes'},
 {'base': 'pure-b',
  'expect': 'EXACT_PURE_GUARD_INVERSE',
  'id': 'RP03',
  'nativeRow': ['100644', 'blob', '592d034cbc2853cc0d0bda9449e1150e644b1980'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '2753bc8a120307bca20c8e1d9831addf940907644bb5ed0da53d884daf42d5a5',
          '592d034cbc2853cc0d0bda9449e1150e644b1980',
          'd16a55172a948d3ad5559ed3bc38acbb829268dd6b78f5170dc54f424568d368'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'EXACT_COMPILE_GUARD_INVERSE',
  'id': 'RP04',
  'nativeRow': ['100644', 'blob', 'f8bce7f7c81792e3b76b5dc89924f9cf3625c307'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          'a06a91e31b8804f82590f9aa262f7ffdcbf1cc18cafdc9777d7f542fa6c54edc',
          'f8bce7f7c81792e3b76b5dc89924f9cf3625c307',
          '15a7d7744555c173671a16223bdd21105ba955b8285a7d3504c5ad90ddb40369'],
  'rawType': 'bytes'},
 {'base': 'compile-b',
  'expect': 'EXACT_COMPILE_GUARD_INVERSE',
  'id': 'RP05',
  'nativeRow': ['100644', 'blob', '706a53589d09ed16d299634a0e9c9a918cc2bd8e'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          'ee24266cda3434fd46eee1db3c7c1b903796a3bd76200089627514209b28dfcc',
          '706a53589d09ed16d299634a0e9c9a918cc2bd8e',
          '7068f8b500d83d541b89873649efffc23c20f276abddce4e593498b0e31d89e3'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'PATH',
  'id': 'RN01',
  'nativeRow': ['100644', 'blob', '42857c48e39e175249432301195a89f71c005f1b'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/other.yml',
  'pin': [71762,
          '767a7b46b68acc555b473117852ad289202754f022ec6c2694ade209bc5e163b',
          '42857c48e39e175249432301195a89f71c005f1b',
          '9f11a9bfa9139f2d691977420998f3de9b4b85a4f8b1dc118fadab74a03bce9b'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'PATH',
  'id': 'RN02',
  'nativeRow': ['100644', 'blob', '42857c48e39e175249432301195a89f71c005f1b'],
  'nativeType': 'tuple',
  'patches': [],
  'path': 17,
  'pin': [71762,
          '767a7b46b68acc555b473117852ad289202754f022ec6c2694ade209bc5e163b',
          '42857c48e39e175249432301195a89f71c005f1b',
          '9f11a9bfa9139f2d691977420998f3de9b4b85a4f8b1dc118fadab74a03bce9b'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'TYPE',
  'id': 'RN03',
  'nativeRow': ['100644', 'blob', '42857c48e39e175249432301195a89f71c005f1b'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          '767a7b46b68acc555b473117852ad289202754f022ec6c2694ade209bc5e163b',
          '42857c48e39e175249432301195a89f71c005f1b',
          '9f11a9bfa9139f2d691977420998f3de9b4b85a4f8b1dc118fadab74a03bce9b'],
  'rawType': 'bytearray'},
 {'base': 'empty',
  'expect': 'SIZE',
  'id': 'RN04',
  'nativeRow': ['100644', 'blob', 'e69de29bb2d1d6434b8b29ae775ad8c2e48c5391'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [0,
          'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
          'e69de29bb2d1d6434b8b29ae775ad8c2e48c5391',
          '473a0f4c3be8a93681a267e3b1e9a7dcda1185436fe141f7749120a303721813'],
  'rawType': 'bytes'},
 {'base': 'oversize',
  'expect': 'SIZE',
  'id': 'RN05',
  'nativeRow': ['100644', 'blob', '36c2a37d7d314b419d3d63dd4ed7364bf17cb569'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [73729,
          '44efbf4b3d40644b33c58b4422319d8c61508a3da929041dced788b7887318c0',
          '36c2a37d7d314b419d3d63dd4ed7364bf17cb569',
          'f1bf0d0cc997e52576e4bfa4365f2ca8f8fbd1079f2812f038c0c915318f7111'],
  'rawType': 'bytes'},
 {'base': 'crlf',
  'expect': 'TEXT',
  'id': 'RN06',
  'nativeRow': ['100644', 'blob', 'b9b82e148ae3bd7feadca3561c6c50899a983a2f'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [72739,
          '52bc917b207a64080c35b0dab1bbe5f41a479b0ab399f99de70a69baffce7295',
          'b9b82e148ae3bd7feadca3561c6c50899a983a2f',
          '2581688e4bb461ad9538bc0d4710a8b0f510ec3b952945e2a51aa0d53fd7a338'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'TEXT',
  'id': 'RN07',
  'nativeRow': ['100644', 'blob', '5064e0f7cd254c80a1376ebf053fa9ae98202ace'],
  'nativeType': 'tuple',
  'patches': [{'at': 0, 'new': '00', 'old': '6e'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          '6db5cbf6a0592b7cc0c45905c1d82ab5ffc9a00a5ac16c56007f4e768507dedf',
          '5064e0f7cd254c80a1376ebf053fa9ae98202ace',
          'b36e5d27f11af1b169cc89735dd9844b837de177e2fba1b674ff231307688277'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'TEXT',
  'id': 'RN08',
  'nativeRow': ['100644', 'blob', '7765ccdbffcb9aac0ca497a6f97795c0f9297b73'],
  'nativeType': 'tuple',
  'patches': [{'at': 0, 'new': 'ff', 'old': '6e'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          '579bde0d2a5bce4211576f48e055ebcb5a267d34a38daa4c096b2b09cb9e18e0',
          '7765ccdbffcb9aac0ca497a6f97795c0f9297b73',
          '2a41aba0fb310f2427732f45b8de795912b1e5363ae1ff66b8902d6354d55cad'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'NATIVE_ROW',
  'id': 'RN09',
  'nativeRow': ['100644', 'blob', '42857c48e39e175249432301195a89f71c005f1b'],
  'nativeType': 'list',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          '767a7b46b68acc555b473117852ad289202754f022ec6c2694ade209bc5e163b',
          '42857c48e39e175249432301195a89f71c005f1b',
          '9f11a9bfa9139f2d691977420998f3de9b4b85a4f8b1dc118fadab74a03bce9b'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'NATIVE_ROW',
  'id': 'RN10',
  'nativeRow': ['100644', 'blob', '42857c48e39e175249432301195a89f71c005f1b'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '18139f8556d3295c22bce84a5df56db0a8283eccbceeb6c85410910bf0f05228',
          '29206f51d4f657ce23049a19721eaef0710e7953',
          'a240e01212ce6bb2c4f9a93b4e91d10efc7418662fa580d7e1bf5ea2fc808141'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'NATIVE_ROW',
  'id': 'RN11',
  'nativeRow': ['100755', 'blob', 'f8bce7f7c81792e3b76b5dc89924f9cf3625c307'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          'a06a91e31b8804f82590f9aa262f7ffdcbf1cc18cafdc9777d7f542fa6c54edc',
          'f8bce7f7c81792e3b76b5dc89924f9cf3625c307',
          '15a7d7744555c173671a16223bdd21105ba955b8285a7d3504c5ad90ddb40369'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'NATIVE_ROW',
  'id': 'RN12',
  'nativeRow': ['100644', 'tree', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          '767a7b46b68acc555b473117852ad289202754f022ec6c2694ade209bc5e163b',
          '42857c48e39e175249432301195a89f71c005f1b',
          '9f11a9bfa9139f2d691977420998f3de9b4b85a4f8b1dc118fadab74a03bce9b'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'DORMANT_PIN',
  'id': 'RN13',
  'nativeRow': ['100644', 'blob', 'd133487a8ca0f4a1a3b06bbcf59b6da36aad7302'],
  'nativeType': 'tuple',
  'patches': [{'at': 0, 'new': '4e', 'old': '6e'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          'e49751416e1ebfe891de48e02c82efcef7bc8603795ca65670d9fbbed875f601',
          'd133487a8ca0f4a1a3b06bbcf59b6da36aad7302',
          'cb046d3b9232544ec75d5f916083ce1346203374da6e7ccb1825396f4fd5d5a9'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'GUARD_SHAPE',
  'id': 'RN14',
  'nativeRow': ['100644', 'blob', 'a5fd6a2cfc30991cd38a140fb50f91072c9da397'],
  'nativeType': 'tuple',
  'patches': [{'at': 25473, 'new': '41', 'old': '30'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '0dab34fa9199f739dfc66298fd4abeb03d25ea415ec850a3092bd2d49bbb82c2',
          'a5fd6a2cfc30991cd38a140fb50f91072c9da397',
          'ddec6ddd8822afeb7134c7101dceb234544a27114257d65832162e9b3854fde1'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'GUARD_SHAPE',
  'id': 'RN15',
  'nativeRow': ['100644', 'blob', 'ec43395f14a06f6c9c7e8b71c78865b6d52c1cf2'],
  'nativeType': 'tuple',
  'patches': [{'at': 68847, 'new': '41', 'old': '30'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '30600e4ceb3eb8d352c0be549ced6a417136f1b6406b8f711760810e9eec07af',
          'ec43395f14a06f6c9c7e8b71c78865b6d52c1cf2',
          '8343b31f2b6fa5ad3b13d4f2c245ba666d0f0661da6e78d1bad2e7d76593fed3'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'GUARD_SHAPE',
  'id': 'RN16',
  'nativeRow': ['100644', 'blob', '737422c5ebb58061476bc5c376c2b2e183b42ef0'],
  'nativeType': 'tuple',
  'patches': [{'at': 25473,
               'new': '30303030303030303030303030303030303030303030303030303030303030303030303030303030',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          'b88a2140b750d10ea9e33f5bf774d1cf1045d6d21f058c19a3e895a472b5049e',
          '737422c5ebb58061476bc5c376c2b2e183b42ef0',
          'bfd56141c3e67e146eecdfc96558e13a65d48804425e13fa5f836f62e5fa435e'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'GUARD_SHAPE',
  'id': 'RN17',
  'nativeRow': ['100644', 'blob', '58cf5fe5e5172a614bb326ce9b05c12fda096bdd'],
  'nativeType': 'tuple',
  'patches': [{'at': 68847,
               'new': '30303030303030303030303030303030303030303030303030303030303030303030303030303030',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          'bad725f1ae058772e74e2f51feff1c17d4a75e1fc625d164d733476ba29137f0',
          '58cf5fe5e5172a614bb326ce9b05c12fda096bdd',
          'c8a18e656bc313b2ed616525d95996542651c2ade57099c719d3cb9678f7960d'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'PARENT_JOIN',
  'id': 'RN18',
  'nativeRow': ['100644', 'blob', 'edeca8b3e38c12ef753c33928c6349027de8f9e9'],
  'nativeType': 'tuple',
  'patches': [{'at': 26358,
               'new': '61626364656630313233343536373839616263646566303132333435363738396162636465663031',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '57783266b485259fe86b67a123fa680878257b5ead77bb6ab200120319a36926',
          'edeca8b3e38c12ef753c33928c6349027de8f9e9',
          'c0fa13587c52f43d0736071dd069637fe82c1258418ae3d0fb731f187e95ceaa'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'PARENT_JOIN',
  'id': 'RN19',
  'nativeRow': ['100644', 'blob', 'c9cf5993ce154572550e7e3ec5d791a5d0b16380'],
  'nativeType': 'tuple',
  'patches': [{'at': 69733,
               'new': '61626364656630313233343536373839616263646566303132333435363738396162636465663031',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '1d6ed7c7f448544f41c201cf643e803684429bef0fced07df7e35e8d3b2848e5',
          'c9cf5993ce154572550e7e3ec5d791a5d0b16380',
          '7fa9a97d8f1d6f9a494d1fa12590e9d40f992e2550c5bc4f1483dbc58eae7abf'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'OTHER_GUARD',
  'id': 'RN20',
  'nativeRow': ['100644', 'blob', '275bb28e6c72cc488e15c0c878180a8d4d6c52d2'],
  'nativeType': 'tuple',
  'patches': [{'at': 68814, 'new': '46', 'old': '66'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '9a6e21a04689f5a75440880c79f07d487ffc6f87488e4ecd2e521c148e029a41',
          '275bb28e6c72cc488e15c0c878180a8d4d6c52d2',
          '39ebf9cc4d8acf120ddb51e02306b9ecbabfd04e4871ae5a7fe22d6dc595461e'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'OTHER_PARENT',
  'id': 'RN21',
  'nativeRow': ['100644', 'blob', 'd0cb080a57bcffccf2bca10ac63bcd796d882c91'],
  'nativeType': 'tuple',
  'patches': [{'at': 26367, 'new': '31', 'old': '30'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '0d1acf1d695817f58707d9e2297963df7b15efb9778ff44b79c182917cc41c3e',
          'd0cb080a57bcffccf2bca10ac63bcd796d882c91',
          '8c2bf3e6054732b37f003a28b12f05b44fc2c30aeb56c89e0f9755cf1ec291fd'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'DORMANT_RECONSTRUCT',
  'id': 'RN22',
  'nativeRow': ['100644', 'blob', 'a25afd23c9d73ac41ed35952557e8bb00ad74e57'],
  'nativeType': 'tuple',
  'patches': [{'at': 26431, 'new': '50555245', 'old': '70757265'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          'a10437bd1a0d4afdb483d6d86db86125b0b5ef988b9dbb7dc6ba7bfb0230805e',
          'a25afd23c9d73ac41ed35952557e8bb00ad74e57',
          'fa534e690302229de184436bbf8618b239f5fdf1377601edb2d8d8954898ea4e'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'DORMANT_RECONSTRUCT',
  'id': 'RN23',
  'nativeRow': ['100644', 'blob', '4e4c29f0a51ff2b35d187d80d659532268f6d7cf'],
  'nativeType': 'tuple',
  'patches': [{'at': 69910, 'new': '58', 'old': '64'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          'b237b5cdf95c294532d28b53dce67bfb1bf64ddcb2e216fd86adf4697fdf5b71',
          '4e4c29f0a51ff2b35d187d80d659532268f6d7cf',
          '605c20b44a4c31587723d95289d872117d9a0eefe445220a3c4d6ee4c8991244'],
  'rawType': 'bytes'},
 {'base': 'both-aa',
  'expect': 'GUARD_CARDINALITY',
  'id': 'RN24',
  'nativeRow': ['100644', 'blob', '5c21f99da58f246c5a8af495b7ec534e20f57e19'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71744,
          'b804eda066d8534c9815ee8320703d9a68591c20980f2612d7a3bf3b9226241f',
          '5c21f99da58f246c5a8af495b7ec534e20f57e19',
          '1e3ae5434f86eb2242509f24677ace2e9f2c54b72a82ab48980e0f7db67f9a06'],
  'rawType': 'bytes'},
 {'base': 'both-ab',
  'expect': 'GUARD_CARDINALITY',
  'id': 'RN25',
  'nativeRow': ['100644', 'blob', '83de88c3df2f6c4b8f53e49eb479271cfa5b4aa9'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71744,
          'b8bca49cd3560934debda52fb1e7ce16b5faf4ebf6594eb4ac1333b46b1ff8e2',
          '83de88c3df2f6c4b8f53e49eb479271cfa5b4aa9',
          '632920fa2bc994aefa6ee2121b358b9918c018561dc0c5c23d4568f6688f87f4'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'PARENT_JOIN',
  'id': 'RN26',
  'nativeRow': ['100644', 'blob', '37244d7608dd7c46bac8d5b7fe0287e26120114b'],
  'nativeType': 'tuple',
  'patches': [{'at': 26358,
               'new': '30303030303030303030303030303030303030303030303030303030303030303030303030303030',
               'old': '30313233343536373839616263646566303132333435363738396162636465663031323334353637'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '5268856694260b82203531eb543d8c01319502e6dc9c5b2f1dde2fabb4e5ba3f',
          '37244d7608dd7c46bac8d5b7fe0287e26120114b',
          'fefda32946a0ffe0540d7c4b604e9e6be97ca4c30eba4f9304c3a0a9b86b7d4d'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'DORMANT_PIN',
  'id': 'RN27',
  'nativeRow': ['100644', 'blob', '365681da02fab19391072448f4933fd6adc11e4d'],
  'nativeType': 'tuple',
  'patches': [{'at': 69742,
               'new': '30313233343536373839616263646566303132333435363738396162636465663031323334353637',
               'old': '30303030303030303030303030303030303030303030303030303030303030303030303030303030'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          '5cce31d86ff3b9ccd8614fea6b860f300af62c361f880d479c406e477546e3e5',
          '365681da02fab19391072448f4933fd6adc11e4d',
          '5331975070db88d08c666cbe43cfb11a2724fb4af7eb19be448f9dfde5674fc6'],
  'rawType': 'bytes'},
 {'base': 'pure-appended',
  'expect': 'GUARD_SHAPE',
  'id': 'RN28',
  'nativeRow': ['100644', 'blob', '7b0c079d22ab24fed74dfed4f7a8f379515829a0'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71754,
          '7d8f5d163642d3fb6629616c54916a70a81d0514e82ec6bfcf1b364d3c0e06d6',
          '7b0c079d22ab24fed74dfed4f7a8f379515829a0',
          '8e5c285cfe31b5164532576edb29eddfecf3eb119c829475c108c97d1ee5be4a'],
  'rawType': 'bytes'},
 {'base': 'compile-truncated',
  'expect': 'GUARD_SHAPE',
  'id': 'RN29',
  'nativeRow': ['100644', 'blob', 'e29fc1047932c79a60d376e9ef61b1d7acb07091'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71752,
          '8689f1c1908331e3cd5d9d70b041676421a91f316c6e8f43845f146acc68de86',
          'e29fc1047932c79a60d376e9ef61b1d7acb07091',
          '34f8b6d1f4492710f74522cd7195288130d31c6e54c51f7f9bb6b9ab8ded9646'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'DORMANT_RECONSTRUCT',
  'id': 'RN30',
  'nativeRow': ['100644', 'blob', '846b950ed9d0bef2cd697b5a6b371a76a4fb8fd5'],
  'nativeType': 'tuple',
  'patches': [{'at': 0, 'new': '4e', 'old': '6e'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '7c34ac7fe4fece6a8c75c3ef58e1ce3ca54fa4240321dbc6be2d43fdc084205f',
          '846b950ed9d0bef2cd697b5a6b371a76a4fb8fd5',
          'b8478b0bbb7670a7136a9fa45ba1d23fda971886c45695094c7864359357636f'],
  'rawType': 'bytes'},
 {'base': 'prior-dormant',
  'expect': 'GUARD_SHAPE',
  'id': 'X01',
  'nativeRow': ['100644', 'blob', 'bc8dac4892e0418d2e2863a79ed843c4f2c5288a'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71788,
          'f4553405ea1aa18adc70605bd51f7accc579a6cd88d4a2e8874dc2c0afb52d1f',
          'bc8dac4892e0418d2e2863a79ed843c4f2c5288a',
          'ab8dffa412ae66c7bd54420b7e40d00ed1720c0f82a0b5ee98ae3bfbea8b2f35'],
  'rawType': 'bytes'},
 {'base': 'prior-pure-a',
  'expect': 'GUARD_SHAPE',
  'id': 'X02',
  'nativeRow': ['100644', 'blob', 'a98c7a33ad783f7102a780057e5f3e9418a5a230'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'ed515bf4d1fe60b8539e7ddf9266031252731f701082d0362e66b5bc342d5272',
          'a98c7a33ad783f7102a780057e5f3e9418a5a230',
          'dfa1392696b8a15a19e46682452c52fcbf9973a23b7a807b0762844549ca0f99'],
  'rawType': 'bytes'},
 {'base': 'prior-pure-b',
  'expect': 'GUARD_SHAPE',
  'id': 'X03',
  'nativeRow': ['100644', 'blob', '2ed852afdf2b0012012f1183b2a02243a29e3750'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          'b3874c8662e19c89d1e660862d14f6949ea9ffaa5ac7de7eea73dce35e23832a',
          '2ed852afdf2b0012012f1183b2a02243a29e3750',
          'ad741c91a53a598c85190d10ebaaee2b977295f181e118756619ee8258ce51b8'],
  'rawType': 'bytes'},
 {'base': 'prior-compile-a',
  'expect': 'GUARD_SHAPE',
  'id': 'X04',
  'nativeRow': ['100644', 'blob', '01c26cadebb309ff85707bf6078121631422778c'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '99ff57a7d1f87bd5a872d3c3a617bc45974702a870382cd2365a4a2a9c655526',
          '01c26cadebb309ff85707bf6078121631422778c',
          'e0c55e9273125ab5b46119a740a94e238a0ab560334fb328695a62109a818891'],
  'rawType': 'bytes'},
 {'base': 'prior-compile-b',
  'expect': 'GUARD_SHAPE',
  'id': 'X05',
  'nativeRow': ['100644', 'blob', 'daba38c2597ce31e19a727079f0515a0383e7b6d'],
  'nativeType': 'tuple',
  'patches': [],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71779,
          '4ec9f15d51d4991a8aabb1ac65924d86200d92f44b42943ba05f711d6833d26b',
          'daba38c2597ce31e19a727079f0515a0383e7b6d',
          'df9f628b29e1a0ecd074528a8be5d2ebc1db15cc399fcaa322370110feb6338c'],
  'rawType': 'bytes'},
 {'base': 'dormant',
  'expect': 'DORMANT_PIN',
  'id': 'X06',
  'nativeRow': ['100644', 'blob', 'c8ae4f9fadeb25d7791bc48f3caca38f9bf3544f'],
  'nativeType': 'tuple',
  'patches': [{'at': 44033, 'new': '21', 'old': '23'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71762,
          '7225b0a9821cf50ae2039388aa5c0382be1faa9410bcbc4a01a11295d84be4f4',
          'c8ae4f9fadeb25d7791bc48f3caca38f9bf3544f',
          '8edf2d1b817a04e45d0a5107c67245637a653d99418e8b92990b42991083a555'],
  'rawType': 'bytes'},
 {'base': 'pure-a',
  'expect': 'DORMANT_RECONSTRUCT',
  'id': 'X07',
  'nativeRow': ['100644', 'blob', '615603464821f3c9dbaba9d932b485135f2ea72a'],
  'nativeType': 'tuple',
  'patches': [{'at': 44024, 'new': '21', 'old': '23'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          '62d68f12751f53a7dea855a2ab79da9164ea3daf6909c56431d969ea11cd80e1',
          '615603464821f3c9dbaba9d932b485135f2ea72a',
          '1f0455df4d659ccc7cfbef8520926f2cbbb3464d9085b046afe572a1487f8978'],
  'rawType': 'bytes'},
 {'base': 'compile-a',
  'expect': 'DORMANT_RECONSTRUCT',
  'id': 'X08',
  'nativeRow': ['100644', 'blob', '2fff0d4d5089e28aa319ed77236e2acc5394483e'],
  'nativeType': 'tuple',
  'patches': [{'at': 44033, 'new': '21', 'old': '23'}],
  'path': '.github/workflows/flitz-clean-win32-ready-go-root-pair-metadata-r0.yml',
  'pin': [71753,
          'e46033cd4420f75cc8bcf4120c30b7d3643e837eee9b82cde91900fae40ec613',
          '2fff0d4d5089e28aa319ed77236e2acc5394483e',
          '7d05206a71dde220e19c2a53724c80806090d75c53b25c98d0f46f71ed074b69'],
  'rawType': 'bytes'}]
    positive = negative = 0
    for control in controls:
        raw = bases[control["base"]]
        for patch in control["patches"]:
            at = patch["at"]
            old = bytes.fromhex(patch["old"])
            new = bytes.fromhex(patch["new"])
            need(raw[at:at + len(old)] == old)
            raw = raw[:at] + new + raw[at + len(old):]
        need(list(gateway_entry_workflow_pin(raw)) == control["pin"])
        body = raw if control["rawType"] == "bytes" else bytearray(raw)
        row = tuple(control["nativeRow"]) if control["nativeType"] == "tuple" else list(control["nativeRow"])
        try:
            state, restored = root_pair_metadata_workflow_history(control["path"], body, row)
        except ValueError as error:
            need(str(error) == control["expect"] and control["id"].startswith(("RN", "X")))
            negative += 1
        else:
            need(state == control["expect"] and restored == prior_dormant and control["id"].startswith("RP"))
            positive += 1
    need((positive, negative) == (5, 38))
    print("CLANG_FS_V63_ROOT_PAIR_METADATA_CORRECTED_INVERSE_PURE state=PASS positive=5 refused=38 event_admission=NO")


def project_root_pair_metadata_v57(gate, raw, static_raw, obs, material_gate, workflow_raw):
    """Exact previous V62 material observation, remove only five verified OTHER rows."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 701)
    need(json.loads(static_raw)["schema"] == "flitz-fs-clang-l0-material-enrollment-v57")
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(ROOT_PAIR_METADATA_WORKFLOW_ROLE not in bodies)
    state, _ = root_pair_metadata_workflow_history(ROOT_PAIR_METADATA_WORKFLOW_ROLE, workflow_raw, rows.get(ROOT_PAIR_METADATA_WORKFLOW_ROLE))
    need(state in ("DORMANT", "EXACT_PURE_GUARD_INVERSE", "EXACT_COMPILE_GUARD_INVERSE"))
    del rows[ROOT_PAIR_METADATA_WORKFLOW_ROLE]
    need(rows.get('tools/ci/flitz_clean_win32_ready_go_root_pair_metadata_actor_r0.ps1') == ("100644", "blob", 'ee745d6c38b620195b75de0d185c9ae9c268844b') and 'tools/ci/flitz_clean_win32_ready_go_root_pair_metadata_actor_r0.ps1' not in bodies)
    del rows['tools/ci/flitz_clean_win32_ready_go_root_pair_metadata_actor_r0.ps1']
    need(rows.get('tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1') == ("100644", "blob", '14c5cf64bb24ae2ce93197609a58461a64c08454') and 'tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1' not in bodies)
    del rows['tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1']
    need(rows.get('tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0_fixtures.json') == ("100644", "blob", '9023600e4130e25bae8f5b17ae420afc78aa97f5') and 'tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0_fixtures.json' not in bodies)
    del rows['tools/ci/flitz_clean_win32_ready_go_root_pair_real_class_r0_fixtures.json']
    need(rows.get('tools/ci/test_flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1') == ("100644", "blob", '311f37eff2997a38a80798e4a76102b9229746d9') and 'tools/ci/test_flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1' not in bodies)
    del rows['tools/ci/test_flitz_clean_win32_ready_go_root_pair_real_class_r0.ps1']
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V57 OTHER projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return static_raw, prior_obs


def project_gateway_entry_v56(gate, raw, static_raw, obs, material_gate, workflow_raw):
    """Exact preceding V56; remove one material and four exact OTHER roles only."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 701)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS)
    need(roles == {"clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp": "potential-TU"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v57")
    del prior["configuration"]["clean_product_p1_ready_go_gateway_entry_r0_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v56"
    for role in ("material", "conventional"):
        need(sum(row[0] in roles for row in prior[role]) == len(roles))
        prior[role] = [row for row in prior[role] if row[0] not in roles]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == V57_ENROLLMENT_PIN:
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == V56_ENROLLMENT_PIN)
    else:
        need(static_pin in ((127327, '097438c3553b3fc777d3d2819c5ae9f84d65a998e278387104283abef49c6e24'), (121845, '2e2dbea7daa45730b9b5ec9d9a68b057133977f804109f20fe0977e6ee7b0dd0')))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (121493, '022e40f0a6775c905e2c636c531309d333af683f0446b0f8f89bf1cd09a5da68'))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in roles:
        entry = bodies.pop(path)
        need(gateway_entry_workflow_pin(entry) == (4088, 'b09da4fecec7a0cdc9ef1e6508593572603af9f40f877aeb40755f3e4c5e03d4', '8571424ced6ab1b94f2c472d3faa1a69e5148c9e', '00fae945933a9dc8641bff3b78293ab6d0c531e31d6db508e78af665ab2f7107'))
        need(rows[path] == ("100644", "blob", material_gate.native("blob", entry)))
        del rows[path]
    need(GATEWAY_ENTRY_WORKFLOW_ROLE not in bodies)
    state, _ = gateway_entry_workflow_history(GATEWAY_ENTRY_WORKFLOW_ROLE, workflow_raw, rows.get(GATEWAY_ENTRY_WORKFLOW_ROLE))
    need(state in ("DORMANT", "EXACT_GUARD_INVERSE"))
    del rows[GATEWAY_ENTRY_WORKFLOW_ROLE]
    need(rows.get('tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0.ps1') == ("100644", "blob", 'c1b21f33f9692b6769e7de327ce81a7e0e03c47c') and 'tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0.ps1' not in bodies)
    del rows['tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0.ps1']
    need(rows.get('tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0_fixtures.json') == ("100644", "blob", '4bfb3c3450cb756b9e94bab21b5e7032bfda2bb3') and 'tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0_fixtures.json' not in bodies)
    del rows['tools/ci/flitz_clean_win32_ready_go_root_pair_coff_r0_fixtures.json']
    need(rows.get('tools/ci/test_flitz_clean_win32_ready_go_root_pair_coff_r0.ps1') == ("100644", "blob", '552c1fadc831559399325ad3cf59b323977d4ebe') and 'tools/ci/test_flitz_clean_win32_ready_go_root_pair_coff_r0.ps1' not in bodies)
    del rows['tools/ci/test_flitz_clean_win32_ready_go_root_pair_coff_r0.ps1']
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V56 material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_new17_gateway_v55(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V55; remove only new17 roles and reverse exact controller additions and CMake suffix."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 700)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS)
    need(roles == {
        "clean_product/p1_ready_go_fixture17_authority_r0.hpp": "header",
        "clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp": "potential-TU",
    })
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v56")
    del prior["configuration"]["clean_product_p1_ready_go_fixture17_gateway_r0_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v55"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in roles]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == V56_ENROLLMENT_PIN:
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (120668, "bb847077eb28c764d2ecfc282248c34a557a159ed4938f703caadfabbd064bf0"))
    else:
        need(static_pin in ((126965, "5d9ba385baee70716c78a18c4875c0560d26ef4642bec9829e25458337749ad7"),
                            (121493, "022e40f0a6775c905e2c636c531309d333af683f0446b0f8f89bf1cd09a5da68")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (120619, "65397bdfa2ba4891711cc31e076ec9163fbb47b29d4e10081480d54089f3db7b"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in roles:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]

    def exact_blob(body, expected):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        need((len(body), hashlib.sha256(body).hexdigest(), material_gate.native("blob", body),
              hashlib.sha256(header + body).hexdigest()) == expected)

    need(rows.get('.github/workflows/flitz-clean-win32-ready-go-gateway-compile-only.yml') == ("100644", "blob", '3dfa3b68157130da5a94b3f9426db9e5013bc54b') and '.github/workflows/flitz-clean-win32-ready-go-gateway-compile-only.yml' not in bodies)
    del rows['.github/workflows/flitz-clean-win32-ready-go-gateway-compile-only.yml']
    need(rows.get('tools/ci/flitz_clean_win32_ready_go_gateway_compile_only_r0.ps1') == ("100644", "blob", 'fec919ef324f6461a7db17d8e31621e9fbef93ca') and 'tools/ci/flitz_clean_win32_ready_go_gateway_compile_only_r0.ps1' not in bodies)
    del rows['tools/ci/flitz_clean_win32_ready_go_gateway_compile_only_r0.ps1']
    path = "clean_product/p1_ready_go_native_borrow_no_child_controller.hpp"
    current_controller = bodies[path]
    exact_blob(current_controller, (26908, '8d88d9679d35d3c6519fc4300152add98fcd842bf1bfeddd2079065be3bd53b8', 'e8a2a69df987033fd51c677884cb312c263723d7', 'fed20bd14fb0f20e445b4731b8e649c49313c8e78b076af47e96d586fc0f663e'))
    need(rows[path] == ("100644", "blob", material_gate.native("blob", current_controller)))
    exact_blob(current_controller[962:1105], (143, 'b8880b5ab33ef3151f857d7e80ef1b65ca845f5085ade1a3a501e4fccc462f55', 'a7f3a23cc7380fe6d2d7ddb869e7ed636f6960d9', '505477d33e60ad72e6057f9efb6c5a5d9981b7b2cb4f0e901d28ca8bde1e8534'))
    exact_blob(current_controller[19695:26032], (6337, '89dc735feb5214c31a75c2286aafff45f39d8a8f4b901bdfe511774cd7cba2bc', 'e8fd92c84ae019d16c8faf91f61d4761aa87376e', 'ef5a0892b41b3c44ec0458f83d51fd0affbefc27c7d9f36bf914ad7083070309'))
    previous_controller = current_controller[:962] + current_controller[1105:19695] + current_controller[26032:]
    exact_blob(previous_controller, (20428, 'ad23c067f9e8a42f3745d693d41877a1ce59f94e40f0468f809960eb88799997', '661351fa39be878ed2b4f61ae978d8c2784477b0', 'f8bf3511061c28fff8ab5edb8e2dec670af987ee5bdfd02622432abe8387f03f'))
    bodies[path] = previous_controller
    rows[path] = ("100644", "blob", material_gate.native("blob", previous_controller))
    path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[path]
    exact_blob(cmake, (18001, '25126077287d8f3ecaf2e3df8c7ed2cc7f3855b7720f7f468b96b512714f872e', '469bb062eabdab0785dc9bd35c7bc04fab6178f7', 'fb3dee1edbcf3a2ba70dd2d8118b0e97530283bf82667e96c8611996f0b542cc'))
    need(rows[path] == ("100644", "blob", material_gate.native("blob", cmake)))
    exact_blob(cmake[16349:], (1652, '36af82a2db26f814fa40cee951f04101b46ff5f47c1ad92d5f301b79591ded7f', 'ca706e8bdba77edc011cf22ab8f2352283d4bbae', '56fde09188d83efd6766dc87a28ac2448219959a1392b06d937b3f71acaf39dd'))
    previous = cmake[:16349]
    exact_blob(previous, (16349, '650784cd791982f970da628ff8ed56dfc60c42778387e2fbf983bc83a79f0363', 'e77b72fc04e007b045d1ff4fb05c9b9f3dee069f', '62af6ee060fcb02382e7d6f927b23f116a6b3d37bdc1afdccc9d5fb9f9252b94'))
    bodies[path] = previous
    rows[path] = ("100644", "blob", material_gate.native("blob", previous))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V55 material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_failed_completion_v54(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V54; remove only standalone failed-completion roles and restore exact standalone CMake."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 697)
    roles = dict(material_gate.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS)
    need(roles == {
        "src/clean_cfapi_failed_completion_r0.hpp": "header",
        "tests/test_clean_cfapi_failed_completion_r0.cpp": "potential-TU",
    })
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v55")
    del prior["configuration"]["clean_cfapi_failed_completion_r0_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v54"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in roles]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == V55_ENROLLMENT_PIN:
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (120178, "7f0636da0e87038a94f6e3842277c12f34e655c226a4883ef484e26adb93fe80"))
    else:
        need(static_pin in ((126063, "1f8b2851dedae133608d8ecc506f9dd11bef4cc068f7e63727d9288a129f9c05"),
                            (120619, "65397bdfa2ba4891711cc31e076ec9163fbb47b29d4e10081480d54089f3db7b")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (120129, "91e02cca96a30b81aecd0ec5966ccc1baa0d6e46cd9f904fd906c12ca0dc159c"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in roles:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]

    def exact_blob(body, expected):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        need((len(body), hashlib.sha256(body).hexdigest(), material_gate.native("blob", body),
              hashlib.sha256(header + body).hexdigest()) == expected)

    path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[path]
    exact_blob(cmake, (16349, '650784cd791982f970da628ff8ed56dfc60c42778387e2fbf983bc83a79f0363', 'e77b72fc04e007b045d1ff4fb05c9b9f3dee069f', '62af6ee060fcb02382e7d6f927b23f116a6b3d37bdc1afdccc9d5fb9f9252b94'))
    need(rows[path] == ("100644", "blob", material_gate.native("blob", cmake)))
    exact_blob(cmake[14742:], (1607, 'f35fdcb04ad09598aca72c7dcd1786642252bd713f838bfe526f3e6b2cae9a4c', 'dac0f399f6eb04b1a6d977ea22c5cfad3dc29977', 'c9e611f3379a2206e0460b03585a22176c1e8484ee252089fd4810d9904ae0a7'))
    previous = cmake[:14742]
    exact_blob(previous, (14742, '16fe4377697db81ac9e74f0007d29f70cc394699999b87eb1296ab6167d6c514', 'd84aaedd61829a9ee1fe7ebbfcf730492bb5c3bd', 'c4532ec67ae5dc3e8916ffda4bad0e1e3cddc766d99fe2a784f1f39eccf249cc'))
    bodies[path] = previous
    rows[path] = ("100644", "blob", material_gate.native("blob", previous))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V54 material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_product_operation_policy_v53(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V53; remove just the two standalone roles and reverse existing commerce metadata."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 695)
    roles = dict(material_gate.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS)
    need(roles == {
        "include/flitz/commerce/store_product_operation_policy_r0.hpp": "header",
        "tests/store_product_operation_policy_r0_tests.cpp": "potential-TU",
    })
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v54")
    del prior["configuration"]["clean_store_product_operation_policy_r0_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v53"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in roles]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == V54_ENROLLMENT_PIN:
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (119615, "fbb45d6010b9585d087094ee85aee522fe484ab251a1fdeaacf028961b6c08cd"))
    else:
        need(static_pin in ((125554, "6087850624a9104613bb8f74ccb0036080aa2d70f1a165cb64a76a5ffccc73ce"),
                            (120129, "91e02cca96a30b81aecd0ec5966ccc1baa0d6e46cd9f904fd906c12ca0dc159c")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (119566, "ad610b43422a9c350a64ce5904019dcef1f0ef67129f3bef9628fbb79658c559"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in roles:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    operation_readme_v53_projection_controls(rows)
    restore_operation_readme_v53(rows)

    def exact_blob(body, expected):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        need((len(body), hashlib.sha256(body).hexdigest(), material_gate.native("blob", body),
              hashlib.sha256(header + body).hexdigest()) == expected)

    path = "tests/commerce/CMakeLists.txt"
    cmake = bodies[path]
    exact_blob(cmake, (6776,
             'a32078f211d0a72403293c4ed8ad46e9b4de086cf3fe02b7a7e4856fe18fe406',
             'e6737d81e78aa1fcc6f3bb572519622107257831',
             'de97291d5e604ab9adf3d9f9043f0bc936e0a98a05561e3e296cd49efcc5fbf1'))
    need(rows[path] == ("100644", "blob", material_gate.native("blob", cmake)))
    exact_blob(cmake[5184:], (1592,
             '2d99176e940b7bca78b50bd57d3d6a4c9304ff35196deeb07ceea26bd6987c89',
             '3818a48115d4280f13cd78b5f254d5c2e995ee25',
             '6582ff21b9aa9669a727e15a9bb9cdeb106dc144f82b742f584eb21e6744db95'))
    previous = cmake[:5184]
    exact_blob(previous, (5184,
             'a568fc49754165b5823806c73dead55bc35d1815f6014bce4ca83f5f7a1a00ce',
             '65e268ca261f5bf79179ade7a4bb18b606fe89ae',
             '7e759e1c9542b7effbc9e6c75d01c7d8f7455833080b9b4f9d9cbb18231893a4'))
    bodies[path] = previous
    rows[path] = ("100644", "blob", material_gate.native("blob", previous))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V53 material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def restore_record_readme_v52(rows):
    """Restore only the exact existing OTHER README native row for the preceding cohort."""
    path = "research/common_cpu_block/README.md"
    need(rows.get(path) == ("100644", "blob", "eaf831e734169cc489d16551dc28df5d9ecb3b85"))
    rows[path] = ("100644", "blob", "566a333e637049fa02b2b7b759c127aa95b84142")


def record_readme_v52_projection_controls(rows):
    path = "research/common_cpu_block/README.md"
    current = ("100644", "blob", "eaf831e734169cc489d16551dc28df5d9ecb3b85")
    previous = ("100644", "blob", "566a333e637049fa02b2b7b759c127aa95b84142")
    need(rows.get(path) == current)
    restored = dict(rows)
    restore_record_readme_v52(restored)
    expected = dict(rows)
    expected[path] = previous
    need(restored == expected and rows.get(path) == current)
    refusals = 0
    for missing in (True, False):
        altered = dict(rows)
        if missing:
            del altered[path]
        else:
            altered[path] = previous
        before = dict(altered)
        try:
            restore_record_readme_v52(altered)
        except AssertionError:
            refusals += 1
        else:
            raise AssertionError("incorrect preceding record README projection admitted")
        need(altered == before)
    need(refusals == 2)
    print("CLANG_FS_V55_RECORD_README_PROJECTION_ROW_PURE positive=1 refused=2 "
          "native=NO material=UNCHANGED")


def project_combined_record_lane_and_store_entitlement_v52(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V52; remove two disjoint standalone material cohorts and two verified OTHER."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 693)
    record = dict(material_gate.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS)
    entitlement = dict(material_gate.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS)
    need(record == {
        "research/common_cpu_block/owned_paid_record_lane_v1.cpp": "potential-TU",
        "research/common_cpu_block/owned_paid_record_lane_v1.hpp": "header",
        "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp": "potential-TU",
    })
    need(entitlement == {
        "include/flitz/commerce/store_entitlement_adapter_r0.hpp": "header",
        "tests/store_entitlement_adapter_r0_tests.cpp": "potential-TU",
    })
    need(not record.keys() & entitlement.keys())
    roles = {**record, **entitlement}
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v53")
    del prior["configuration"]["clean_common_cpu_paid_record_lane_v1_additions"]
    del prior["configuration"]["clean_store_entitlement_adapter_r0_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v52"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (119615, "fbb45d6010b9585d087094ee85aee522fe484ab251a1fdeaacf028961b6c08cd"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (118244, '976fa66fe4f173a042ca199feb7084c804dd18330c3ae25004d1d43b91bb5ffd'))
    else:
        need(static_pin in ((124972, "c7f088f588a1812c79a657b175164059e62ef9abb68ac6134906627131478ec5"),
                            (119566, "ad610b43422a9c350a64ce5904019dcef1f0ef67129f3bef9628fbb79658c559")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (118195, "54a11031e73477757e9c782fb263382de9b899e9c937ab81a873a38c3dce040c"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    for path, synthetic in (
            ("tools/ci/flitz_clean_shipping_closure.py", "82408d998112118b6910ca60eded9c31729f8183"),
            ("tools/ci/test_flitz_clean_shipping_closure.py", "1a4cda5fe566aed46407849162f5a1e9c397975b")):
        row = rows.get(path)
        need(type(row) is tuple and len(row) == 3 and row[:2] == ("100644", "blob")
             and material_gate.oid(row[2]))
        if static_pin != (119615, "fbb45d6010b9585d087094ee85aee522fe484ab251a1fdeaacf028961b6c08cd"):
            need(row[2] == synthetic)
        del rows[path]

    # The existing OTHER README was append-only updated by the record cohort.
    # Its historical row must precede all older projections, never the material roster.
    record_readme_v52_projection_controls(rows)
    restore_record_readme_v52(rows)

    def exact_blob(body, expected):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        need((len(body), hashlib.sha256(body).hexdigest(), material_gate.native("blob", body),
              hashlib.sha256(header + body).hexdigest()) == expected)

    record_path = "research/common_cpu_block/CMakeLists.txt"
    record_cmake = bodies[record_path]
    exact_blob(record_cmake, (19650,
        '8d419d47bd3fe6553c9f5a5c51d7f2678fa0f100b5a50bb52a8696b4cbd66a51',
        'd28dcd23cc4c21f5129cb1860003e810471fa6b0',
        'bb7fba16b9a399c59964a7c483f213aa9a1960c7b2a8e8ae89faac191be0ff11'))
    need(rows[record_path] == ("100644", "blob", material_gate.native("blob", record_cmake)))
    # Reverse the two independently reviewed positional insertions, second then first.
    record_mid = record_cmake[:16824] + record_cmake[19397:]
    exact_blob(record_mid, (17077,
        'eae96c1b979a14e73f93e944a2b92386bfe3c581499893ca3aba2b5ebb7b740b',
        'f1f96111a4190081792b99ae2508080708518570',
        '0a3c7884d7e5e2e8d1f7fe3296eb60e58cd8bf7681a9abc80ff2d24dfc0f13f0'))
    record_prior = record_mid[:1974] + record_mid[2454:]
    exact_blob(record_prior, (16597,
        '16a7dfa9fb812b27cc612aab73bada1b3130e259b350542205776642c3be1ee9',
        '8c3ec8e040755ab4e692b1a08b5c45e7e337377c',
        '8f19ebb11ae4b4f41594bc93f696e1b2a0983ab1ec464c733630d5bd0f102c74'))
    bodies[record_path] = record_prior
    rows[record_path] = ("100644", "blob", material_gate.native("blob", record_prior))
    commerce_path = "tests/commerce/CMakeLists.txt"
    commerce_cmake = bodies[commerce_path]
    exact_blob(commerce_cmake, (5184,
        'a568fc49754165b5823806c73dead55bc35d1815f6014bce4ca83f5f7a1a00ce',
        '65e268ca261f5bf79179ade7a4bb18b606fe89ae',
        '7e759e1c9542b7effbc9e6c75d01c7d8f7455833080b9b4f9d9cbb18231893a4'))
    need(rows[commerce_path] == ("100644", "blob", material_gate.native("blob", commerce_cmake)))
    exact_blob(commerce_cmake[3887:], (1297,
        '3f6a0059706c49303834e86b5d58adf490e869ac2d0660c94e807437ebf1cebb',
        'dfa09c5365ecda3c27f568aa3b8960a07ae6908a',
        '533f8b48b352a98930d2f0e27d6441c397ac92f8fa00b641093d1513944a609b'))
    commerce_prior = commerce_cmake[:3887]
    exact_blob(commerce_prior, (3887,
        '3039b29f3aa97017ace6d16b6e94d282c24c38ad8c28ab2e1048d8aa2f59c4b4',
        'ebea09abf1b0a1dfc34550c16e476e80ab09d15c',
        '72b6a435be91f3d71835f27bb97911fb09c60b21b53aa3c948c0864528c38449'))
    bodies[commerce_path] = commerce_prior
    rows[commerce_path] = ("100644", "blob", material_gate.native("blob", commerce_prior))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # Existing parent directories retained; restore both exact preceding CMake bodies.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V52 material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_cfapi_local_projection_r0_v51(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V51 projection; remove four unconfigured material roles and one verified OTHER; CMake unchanged."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 688)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS)
    need(roles == {
        "clean_product/p1_cfapi_local_projection_r0_callback.hpp": "header",
        "clean_product/p1_cfapi_local_projection_r0_compile_only.cpp": "potential-TU",
        "clean_product/p1_cfapi_local_projection_r0_fixture.hpp": "header",
        "clean_product/p1_cfapi_local_projection_r0_owners.hpp": "header",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v52")
    del prior["configuration"]["clean_product_p1_cfapi_local_projection_r0_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v51"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (118244, '976fa66fe4f173a042ca199feb7084c804dd18330c3ae25004d1d43b91bb5ffd'):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (117178, '93a9ecfc8db7c6342ed2aacac303b5725a6c2166d5c802da222c8685be999b6f'))
    else:
        need(static_pin in ((123554, 'd3865cc44976ba9df4dbeaad6d6d6fbf96c0568ad219687117782ae4f9a3581a'),
                            (118195, '54a11031e73477757e9c782fb263382de9b899e9c937ab81a873a38c3dce040c')))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (117129, '50cb4e7677708e391ccbcb352322f76ef8bc7e3d27603a14bf688ec8b4eafeca'))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    workflow = ".github/workflows/flitz-clean-cfapi-generation-r0-compile-only.yml"
    row = rows.get(workflow)
    need(type(row) is tuple and len(row) == 3 and row[:2] == ("100644", "blob")
         and material_gate.oid(row[2]))
    if static_pin != (118244, '976fa66fe4f173a042ca199feb7084c804dd18330c3ae25004d1d43b91bb5ffd'):
        need(row[2] == "bd7e7bbba94fecb5737caf24ad2167e1ccd89dd9")
    del rows[workflow]
    cmake_path = "clean_product/CMakeLists.txt"
    cmake = bodies[cmake_path]
    header = b"blob " + str(len(cmake)).encode("ascii") + b"\0"
    need((len(cmake), hashlib.sha256(cmake).hexdigest(), material_gate.native("blob", cmake),
          hashlib.sha256(header + cmake).hexdigest()) == (13628, 'fbe2cbc82d4c2df6cf941c153d67b2f24ce01566e424137a539c7f86189e4cb1', '48c5503a9a2a4b8087622418e736bb4c6c6f71c7', '784bb4108d2767a799d836eff8f42de774e07d873d7727f0c1d140b85153e8c6'))
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # No new source directories or CMake body changes.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V51 material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_fake_publication_models_v50(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V50 material projection; remove four material roles and restore both standalone CMake suffixes."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 684)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS)
    need(roles == {
        "clean_product/p1_clean_file_ui_fake_native_confirmation.hpp": "header",
        "clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp": "potential-TU",
        "clean_product/restore_publication_r0.hpp": "header",
        "clean_product/restore_publication_r0_tests.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v51")
    del prior["configuration"]["clean_product_p1_fake_publication_models_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v50"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (117178, '93a9ecfc8db7c6342ed2aacac303b5725a6c2166d5c802da222c8685be999b6f'):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (116129, '8d410fb52893f303c1f651aa0b111ded22f1fcaf53f65e1bdd481a5b0b0c319d'))
    else:
        need(static_pin in ((122451, 'e6589c20b741e4c3b4848185868711af017db98d681f06385f12319f84674b80'),
                            (117129, '50cb4e7677708e391ccbcb352322f76ef8bc7e3d27603a14bf688ec8b4eafeca')))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (116080, 'b3a11231c52d43216f94efc0763d8ee57c8e3d9ccb54e282e25f010dc38a2a0b'))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    cmake_path = "clean_product/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def product_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(product_pin(cmake) == (13628, 'fbe2cbc82d4c2df6cf941c153d67b2f24ce01566e424137a539c7f86189e4cb1', '48c5503a9a2a4b8087622418e736bb4c6c6f71c7', '784bb4108d2767a799d836eff8f42de774e07d873d7727f0c1d140b85153e8c6'))
    first = cmake[10910:12339]
    second = cmake[12339:]
    need(product_pin(first) == (1429, '0aec80c4adfede69b96e919f7710e3b9e7a426ba82427f8973c950952e3af84b', '3c6e9b072468abf08f97efbbeec45bd00060488a', '71b6b020356e9cde8c10d232856539c9ac8a831dd956874d2205201c694c9892') and cmake.count(first) == 1)
    need(product_pin(second) == (1289, '55b61eaeb0ca05dcbf672b7d8e61f9d61da28066c3bc2fd293ae6bbc8261d36f', 'eb13b5b612941805fb3a796940907f3675f1553c', '066819565153f58039c31d9a01b68b82610d8a15207c907c757eeab5a3147326') and cmake.count(second) == 1)
    prior_cmake = cmake[:10910]
    need(product_pin(prior_cmake) == (10910, '5eab6cfcd7d94ff994e3ab28ba358675ec9e505a091aef7b06cddbd86e1b3e57', '41bb4bcb89151ce2d3d36a4c8c284794707eb4fc', '492ca6a178b2a2a5e0b1a8ae2c0fdcd5eceeed618936e1adea9947deb9be91d0'))
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    bodies[cmake_path] = prior_cmake
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # The independent fake publication models cohort creates no directories.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V50 material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs

def project_file_confirmation_v49(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V49 projection; remove two material roles, restore standalone CMake prefix and exact additive Bridge observer."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 680)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS)
    need(roles == {
        "clean_product/p1_clean_file_ui_independent_confirmation.hpp": "header",
        "clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v50")
    del prior["configuration"]["clean_product_p1_file_confirmation_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v49"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (116129, '8d410fb52893f303c1f651aa0b111ded22f1fcaf53f65e1bdd481a5b0b0c319d'):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (115526, '26accfa4bc36121f75a44efb4ede5bf4f9c5d75d89a27ea48167c1dbdf620dff'))
    else:
        need(static_pin in ((121365, '610653c1fdca49f749e9b64680f3cc0d6a75288d2933e740af35583732ba2cce'),
                            (116080, 'b3a11231c52d43216f94efc0763d8ee57c8e3d9ccb54e282e25f010dc38a2a0b')))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (115477, 'e06d97df5667c269956ac291000f60f6da36f487ffd433628129c18db3f9eff5'))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    cmake_path = "clean_product/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def product_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(product_pin(cmake) == (10910, '5eab6cfcd7d94ff994e3ab28ba358675ec9e505a091aef7b06cddbd86e1b3e57', '41bb4bcb89151ce2d3d36a4c8c284794707eb4fc', '492ca6a178b2a2a5e0b1a8ae2c0fdcd5eceeed618936e1adea9947deb9be91d0'))
    suffix = cmake[9574:]
    need(product_pin(suffix) == (1336, '645e40004f59cc2560b588a54d38b1e92d3e7a7f5b8e3aa2477e952fc5a43ba0', 'ca6bb7d90c729752c4d7f9517b255c2eedad1df2', 'e697d1d502a76f0265fcf252956e487ba7f655bc4dfd252f64860ffdd903a5d3') and cmake.count(suffix) == 1)
    prior_cmake = cmake[:9574]
    need(product_pin(prior_cmake) == (9574, 'bbe687e6d26d383c3dd1f89ed42c2c2e5da61497f0a2dd0e1618811f8ac9dbd2', 'f0f8937e387add148836a2b7341635f45f0588d4', 'ec5d4bf463f7410a71a0dc057d98790cdf9022e6d5cda982cc989fa93fee9503'))
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    bodies[cmake_path] = prior_cmake
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    bridge_path = "clean_product/p1_clean_file_ui_cli_receipt.hpp"
    bridge = bodies[bridge_path]
    need(product_pin(bridge) == (14800, '06b06f9e4daba90daf569e729dde39ae0c92e6fe617dd684f1afaa7ff39689c5', '1fb2443bd953d842681a90d9e8e42ab8c9098888', '15c0c7b85dc694d1faed96ace70643505829efa60957c6fc558ce2e210cb64fb'))
    need(rows[bridge_path] == ("100644", "blob", material_gate.native("blob", bridge)))
    insertion = b'    // Exact read-only retained ticket identity. A match is not live or\n    // retirement authority and does not authorize resetting this one-shot bridge.\n    [[nodiscard]] bool matches_ticket(const Ticket& t) const noexcept {\n        return ticket_ && exact_ticket(t) && ticket_->id==t.id && ticket_->action==t.action &&\n            ticket_->external_expected==t.external_expected &&\n            ticket_->independently_expected_logical==t.independently_expected_logical;\n    }\n'
    need(bridge[12065:12543] == insertion and bridge.count(insertion) == 1)
    bridge = bridge[:12065] + bridge[12543:]
    need(product_pin(bridge) == (14322, '4f9d9fdd2624380e6161cb3eb779135fa075bfdca0c4eb9e27189ddfa7fabd3d', 'd3ae1c68a7cfabef44784be6685f7cbfb3e0f86f', '3fd418c110b0e869de76926f49c2d8dfdb975ffc594176b27559183c76235058'))
    bodies[bridge_path] = bridge
    rows[bridge_path] = ("100644", "blob", material_gate.native("blob", bridge))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # The independent file-confirmation cohort creates no directories.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V49 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs

def project_borrow_no_child_v48(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V48 projection; remove new nine material roles and one verified OTHER, restore CMake prefix and exact conditional capture friends."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 678)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS)
    need(roles == {
        "clean_product/p1_ready_go_borrow_aware_parent_owners.hpp": "header",
        "clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_capture_owner_join.hpp": "header",
        "clean_product/p1_ready_go_capture_owner_join_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_native_borrow_no_child_controller.hpp": "header",
        "clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp": "potential-TU",
        "clean_product/p1_ready_go_native_borrow_parent_preparation.hpp": "header",
        "clean_product/p1_ready_go_no_child_retirement.hpp": "header",
        "clean_product/p1_ready_go_no_child_retirement_tests.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v49")
    del prior["configuration"]['clean_product_p1_borrow_no_child_additions']
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v48"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (115526, '26accfa4bc36121f75a44efb4ede5bf4f9c5d75d89a27ea48167c1dbdf620dff'):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (113094, "4f1368e2b529defb4990784297b13c143b8ef45d72af07dd8ed45ebd278f30c5"))
    else:
        need(static_pin in ((120743, '3aa72ffd0ca3e98e3e729a17fc4c8c7b8a34e6aa51a8e9da6ac1f60c61345eb5'),
                            (115477, 'e06d97df5667c269956ac291000f60f6da36f487ffd433628129c18db3f9eff5')))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) == (113045, '791d75140c4beec21dbfb11bdef676db2b8729e268cd50d054aec93b47270031'))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    workflow = '.github/workflows/flitz-clean-win32-borrow-no-child-compile-only.yml'
    row = rows.get(workflow)
    need(type(row) is tuple and len(row) == 3 and row[:2] == ("100644", "blob")
         and material_gate.oid(row[2]))
    if static_pin != (115526, '26accfa4bc36121f75a44efb4ede5bf4f9c5d75d89a27ea48167c1dbdf620dff'):
        need(row[2] == '4941d6dfd534c59b94c0fb9e86d738016c612729')
    del rows[workflow]
    cmake_path = 'clean_product/CMakeLists.txt'
    cmake = bodies[cmake_path]
    def product_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(product_pin(cmake) == (9574, 'bbe687e6d26d383c3dd1f89ed42c2c2e5da61497f0a2dd0e1618811f8ac9dbd2', 'f0f8937e387add148836a2b7341635f45f0588d4', 'ec5d4bf463f7410a71a0dc057d98790cdf9022e6d5cda982cc989fa93fee9503'))
    suffix = cmake[8114:]
    need(product_pin(suffix) == (1460, 'd17bcdef1c7cec0dc7ccfd06d7d73659936afa572b2c82bb8739b3b4780719b3', '40778972078d9872a058fe64ca020dd6f6bace75', 'b270bdb2720c1e763d79944f33338340da2d6b8d5ce1b1ca47a2f5122663caa1') and cmake.count(suffix) == 1)
    prior_cmake = cmake[:8114]
    need(product_pin(prior_cmake) == (8114, '328befeadc361d642af45c01b918ab265617d7d96220d5821e4c3d2b1590e72b', 'cfe8f4ee767aacc7e7065e4f724f41a2c5e6ee1f', '803a058b741c8f2ada76db13770d496b2d79fb23dbd0cf248413a820d6b07b7f'))
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    bodies[cmake_path] = prior_cmake
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    capture_path = 'clean_product/p1_ready_go_parent_native_capture.hpp'
    capture = bodies[capture_path]
    need(product_pin(capture) == (32773, '1a688b77bdae08e03766fefaff4aeac2be5063cbe75a2f2efa244bb531b202c4', '0a280b4c2ce26df5a23e55e053602512cde45f95', 'db657a08d0a115dc1fec249114ea4a3234863e454e4c07caa4ffcdf9323e7192'))
    need(rows[capture_path] == ("100644", "blob", material_gate.native("blob", capture)))
    need(capture[1167:1392] == b'    friend class NativeFixtureOwnerController;\n#if defined(FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY) && FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY == 1\n    friend class flitzfs::p1_parent_borrow_native::NativeBorrowAwareController;\n#endif\n')
    capture = capture[:1167] + b'    friend class NativeFixtureOwnerController;\n' + capture[1392:]
    need(capture[694:913] == b'#if defined(FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY) && FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY == 1\nnamespace flitzfs::p1_parent_borrow_native {\nclass NativeBorrowAwareController;\n}\n#endif\n\nnamespace flitzfs::p1_parent_launch {\n')
    capture = capture[:694] + b'namespace flitzfs::p1_parent_launch {\n' + capture[913:]
    need(product_pin(capture) == (32414, '869d3dc28c340238e537a4881f3dcf4ed884b8f8e89e31c2cac7e548d9f9d04c', '2ebaa1ddc827ff1bb3714d6dc8fc11bff5a48012', 'f84328934d7808d75e32d8163d893d57f8e9d70efe53599101201d81a6d689df'))
    bodies[capture_path] = capture
    rows[capture_path] = ("100644", "blob", material_gate.native("blob", capture))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # The P1 borrow-aware no-child cohort creates no directories.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V48 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs

def project_fixed16_cow_reuse_v47(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V47 projection; remove fixed16 COW reuse material and restore exact standalone CMake prefix."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 669)
    roles = dict(material_gate.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS)
    need(roles == {
        "research/fs_page_grouping/fixed16_cow_reuse_r0.hpp": "header",
        "research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v48")
    del prior["configuration"]["clean_fs_fixed16_cow_reuse_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v47"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (113094, "4f1368e2b529defb4990784297b13c143b8ef45d72af07dd8ed45ebd278f30c5"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (112553, "43df6d6448873fb6773a77162b31f05df7d7ce3c63e44f42e6b35124659c7eb0"))
    else:
        # Exact authored synthetic V48 fixture only; compare exact canonical V47 predecessor.
        need(static_pin in ((118229, "dead8783218b5b5ff28e66b0565e8cac434243872d28a450d6532d3d995aa372"),
                            (113045, "791d75140c4beec21dbfb11bdef676db2b8729e268cd50d054aec93b47270031")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (112504, "66ba620a3b49a5b3b2973627915dcf277f84cd3f5125bec387e92612b8f8a7ad"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    cmake_path = "research/fs_page_grouping/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def product_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(product_pin(cmake) ==
         (13709, "8ac3dfd3aae99a8ca880c75c4fbbe857cf9537ca14583e9a6c6910fc77efbd83",
          "cad6601adbe53c3ee857923079ab3a3ee5d3d51c", "e231b24b045fdc3373e0d791575fa3a6d8acf00e4c4fd9bcd0b4d0c7f7f9ddc9"))
    suffix = cmake[11693:]
    need(product_pin(suffix) ==
         (2016, "0417ed317976b8773ba0e278cae383885b2978c8f16c1af5b4e3413e4f4449e0",
          "a8772e07920cd7ecef46121209b77d37fe913c35", "5c527160f0df5eaa39c68c1e4dcd0c67571bac035f5a8fbd1596a5e0431a5d53")
         and cmake.count(suffix) == 1)
    prior_cmake = cmake[:11693]
    need(product_pin(prior_cmake) ==
         (11693, "6580f1ed4111c7ce720431d017ffa4a75bca9f3b77cc847d5f2cc1e8086b9a8e",
          "902145f669c1d30a173bf5d0d6e9cdfa7d64df82", "5d17144ca6fb7ae0b0721f8f17b011b6c991210917a8b875bb139b17c5e40078"))
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    bodies[cmake_path] = prior_cmake
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # The fixed16 COW reuse cohort creates no directories.
    common_dirs = set()
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V47 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def project_fixed16_grouping_v42(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V42 projection; remove only standalone fixed16 grouping material cohort."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 649)
    roles = dict(material_gate.CLEAN_FS_FIXED16_GROUPING_ADDITIONS)
    need(roles == {
        "research/fs_page_grouping/CMakeLists.txt": "cmake",
        "research/fs_page_grouping/fixed16_grouping_r0.hpp": "header",
        "research/fs_page_grouping/fixed16_grouping_r0_tests.cpp": "potential-TU",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v43")
    del prior["configuration"]["clean_fs_fixed16_grouping_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v42"
    for role in ("material", "conventional", "cmake"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (108003, "538f1c7e6aeea6f70a32233686db3245c3ffc19443d4a74e3a2b0feec53744a7"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (107278, "32e8550cf88388893208f4b70c49176b24148ef6bdaeb19f9b19f89c473b5108"))
    else:
        # Exact authored synthetic V43 fixture only; compare the exact canonical predecessor.
        need(static_pin in ((112953, "92adb89bef335ef46d38a266c44d9ac8520a4ab8fcbd883f3cfcfba322dd1355"),
                            (107954, "96d7ec5502a7b6ae6076fafdc7f0cb47fa05ba170a7dec3ff5a442e417fee505")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (107229, "4cb0f34be6bb3f4dd9b927baca800b3c50590962d4211a00bab7e3be7ed1ae78"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    readme = "research/fs_page_grouping/README.md"
    if readme in rows:
        need(rows[readme] == ("100644", "blob", "d4251f610e73a08f346b3f150ab4f395b4dac259"))
        del rows[readme]
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # Remove only the exact empty directory introduced by the fixed16 cohort.
    common_dirs = {"research/fs_page_grouping"}
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V42 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_common_cpu_block_v41(gate, raw, static_raw, obs, material_gate):
    """Exact preceding V41 synthetic projection; remove only standalone common V1 material cohort."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 646)
    roles = dict(material_gate.CLEAN_COMMON_CPU_BLOCK_ADDITIONS)
    need(roles == {
        "research/common_cpu_block/CMakeLists.txt": "cmake",
        "research/common_cpu_block/block_codec_v1.cpp": "potential-TU",
        "research/common_cpu_block/block_codec_v1.hpp": "header",
        "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp": "header",
        "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp": "potential-TU",
        "research/common_cpu_block/block_codec_v1_public_consumer.cpp": "potential-TU",
        "research/common_cpu_block/block_codec_v1_test_fixtures.hpp": "header",
        "research/common_cpu_block/block_codec_v1_tests.cpp": "potential-TU",
        "research/common_cpu_block/block_codec_v1_wire.hpp": "header",
        "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": "header",
        "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": "header",
        "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": "header",
        "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp": "header",
        "research/decimal_lane/context_rank/context_rank_frame.hpp": "header",
        "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/context_rank_oracle.hpp": "header",
        "research/decimal_lane/context_rank/context_rank_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_jl_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_jl_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_jl_types.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_jt_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_jt_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_jt_types.hpp": "header",
        "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp": "header",
        "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp": "header",
        "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp": "header",
    })
    paths = set(roles)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v42")
    del prior["configuration"]["clean_common_cpu_block_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v41"
    for role in ("material", "conventional", "cmake"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (107278, "32e8550cf88388893208f4b70c49176b24148ef6bdaeb19f9b19f89c473b5108"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (97290, "a30b3e18ad8b5690607e3aaabc3274574d7d1d838ad51720a6b6be9e72a14491"))
    else:
        # Exact authored synthetic V42 fixture and exact canonical V43 predecessor only.
        need(static_pin in ((112201, "7a6b4cd76b599d0935d9db1b96735468714e573730a62f43bdb68dcff8cffa65"),
                            (107229, "4cb0f34be6bb3f4dd9b927baca800b3c50590962d4211a00bab7e3be7ed1ae78")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (97241, "5e16b6742320af11aca5e65e5e2589d287288823579528535ef82def02502ff0"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        body = bodies.pop(path)
        need(rows[path] == ("100644", "blob", material_gate.native("blob", body)))
        del rows[path]
    readme = "research/common_cpu_block/README.md"
    if readme in rows:
        need(rows[readme] == ("100644", "blob", "566a333e637049fa02b2b7b759c127aa95b84142"))
        del rows[readme]
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    # Remove only the exact empty directories introduced by the common cohort.
    common_dirs = {"research", "research/common_cpu_block", "research/decimal_lane",
                   "research/decimal_lane/adaptive_context", "research/decimal_lane/context_rank",
                   "research/private_app_cpu", "research/private_app_cpu/owned_clean_phrase"}
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        if directory and not children:
            need(directory in common_dirs)
            del rows[directory]
            continue
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    need(not common_dirs & rows.keys())
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V41 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_p1_runtime_models_v40(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V40 predecessor: remove four new material roles and restore exact standalone CMake and CLI source inverses."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 608)
    paths = {path for path, _ in material_gate.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS}
    need(paths == {"clean_product/directory_roster_model.hpp",
                   "clean_product/directory_roster_model_tests.cpp",
                   "clean_product/p1_fixed18_owner_model.hpp",
                   "clean_product/p1_fixed18_owner_model_tests.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v41")
    del prior["configuration"]["clean_product_p1_runtime_models_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v40"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    static_pin = (len(static_raw), hashlib.sha256(static_raw).hexdigest())
    if static_pin == (97290, "a30b3e18ad8b5690607e3aaabc3274574d7d1d838ad51720a6b6be9e72a14491"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (96364, "d9420910232775fccfc4ddbcbea8467333e82259a7a0a4d7dfe4339d93fe82bc"))
    else:
        # Only the exact earlier authored raw fixture or its V42 canonical projection.
        need(static_pin in ((101871, "e329446bde8ba518d4936509a188ae00ecbef594d48602467b8a421e0acb2f20"),
                            (97241, "5e16b6742320af11aca5e65e5e2589d287288823579528535ef82def02502ff0")))
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (96315, "024b4c38981cdb8bb35628762deb1f4f862a86206a9365c6d764f2b0d02eaafd"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "clean_product/CMakeLists.txt"
    cli_path = "clean_product/windows_file_cli.cpp"
    cmake = bodies[cmake_path]
    cli = bodies[cli_path]
    def product_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(product_pin(cmake) == (5372, "bb929d4703acfff204e2eb7903928ae19f0794a33a1726d2a857a4205b5ef66e", "6e0192e3cc3b27b6f4da2f90417b9ab0663d7c46", "fee9980e1d98faa1cde17426ad596b23741237dc6dedb9c516c51619ebe5125e"))
    suffix = cmake[3907:]
    need(product_pin(suffix) == (1465, "37083e47ea34094d4007432666aff533a143d4ee357a0ea772def9b128062d48", "a5421c4ec3e20a1ac5cbc8445577b96528152b52", "6684d7381129f788e51114cf22a87ae1bf01dbc45cc8e051c336ad46ad5b6b9a")
         and cmake.count(suffix) == 1)
    prior_cmake = cmake[:3907]
    need(product_pin(prior_cmake) == (3907, "6d1d7d5f64d0b7a1f2269ce789b1cd74ba7efe784ecaa2a0d859e47490c858aa", "fa8ca11ab0065c4e0af3b1f8b79f1465ddd05d37", "3ae4905337f2338fd323dc777f60ab897fb64efdc1a457e866e0b6df58c2a8b0"))
    need(product_pin(cli) == (42843, "d8fe86baa54758ef9700127e8396d1b9687769ce25a685dbe1d146d28915d434", "b2ec142575002c5f7e4b9283533b8fbcd06a95b2", "3d405a89b2a85c10bf39b92e26396fd1079e1209ce0f70a263bd63354a228bd8"))
    replacement = b"    [[nodiscard]] bool retire_all() noexcept {\n        // Any earlier unknown alias, acquisition, descriptor or close is a\n        // process-wide HOLD. Do not explicitly retire another native owner.\n        if (unknown_) {\n            return false;\n        }\n        for (std::size_t i = used_; i != 0; --i) {\n            auto& s = slots_[i - 1];\n            if (s.state == SlotState::live && !retire_one(s)) {\n                return false;\n            }\n        }\n        return true;\n    }"
    original = b"    [[nodiscard]] bool retire_all() noexcept {\n        for (std::size_t i = used_; i != 0; --i) {\n            auto& s = slots_[i - 1];\n            if (s.state == SlotState::live) {\n                (void)retire_one(s);\n            }\n        }\n        return !unknown_;\n    }"
    need(cli[5055:5055 + len(replacement)] == replacement)
    cli = cli[:5055] + original + cli[5055 + len(replacement):]
    need(product_pin(cli) == (42624, "59704e2df875a8ec78ff5858da43d703e52e802705cd83ed62464139275bd495", "79322fa5b52d2ffd4aca4202160ef5220c5bd326", "e7cf3db49e41a8ad43e67d3d78e2bd061b7059ce102b937015cfb8d2d28cc1e3"))
    need(product_pin(cli) == (42624, "59704e2df875a8ec78ff5858da43d703e52e802705cd83ed62464139275bd495", "79322fa5b52d2ffd4aca4202160ef5220c5bd326", "e7cf3db49e41a8ad43e67d3d78e2bd061b7059ce102b937015cfb8d2d28cc1e3"))
    replacement = b"        require(!unknown_, \"CLEAN_WIN_OWNER_UNKNOWN\");\n        require(i < used_ && slots_[i].state == SlotState::live, \"CLEAN_WIN_RETIRE_STATE\");"
    original = b"        require(i < used_ && slots_[i].state == SlotState::live, \"CLEAN_WIN_RETIRE_STATE\");"
    need(cli[4532:4532 + len(replacement)] == replacement)
    cli = cli[:4532] + original + cli[4532 + len(replacement):]
    need(product_pin(cli) == (42569, "9d45085671043feb3942736e2043abd5370b6686ad545faa4ed16081579ebb10", "bf05f4bc4c2d7e20e60c388459041a618e92414a", "b321d6d1a131e9f7d6accec8ddee300f9cd7411cee9f3aca2107a99e3d533278"))
    prior_cli = cli
    bodies[cmake_path] = prior_cmake
    bodies[cli_path] = prior_cli
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    need(rows[cli_path] == ("100644", "blob", "b2ec142575002c5f7e4b9283533b8fbcd06a95b2"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    rows[cli_path] = ("100644", "blob", material_gate.native("blob", prior_cli))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V40 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_native_cancel_fixture_v39(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V39 material predecessor; undo four native cancellation fixture roles and the exact standalone CMake insertion, not configured root graph."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 604)
    paths = {path for path, _ in material_gate.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS}
    need(paths == {"src/clean_native_cancel_fixture_protocol.hpp",
                   "src/clean_native_cancel_fixture_win32.hpp",
                   "tests/test_clean_native_cancel_fixture_protocol.cpp",
                   "tests/test_clean_native_cancel_fixture_win32.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v40")
    del prior["configuration"]["clean_native_cancel_fixture_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v39"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (96364, "d9420910232775fccfc4ddbcbea8467333e82259a7a0a4d7dfe4339d93fe82bc"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (95406, "f7eae914575b851ad986df0fea83e90c2c6b0bc735a92de8792038f33d1f6a01"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def fixture_pin(body):
        header = b"blob " + str(len(body)).encode("ascii") + b"\0"
        return (len(body), hashlib.sha256(body).hexdigest(),
                material_gate.native("blob", body), hashlib.sha256(header + body).hexdigest())
    need(fixture_pin(cmake) ==
         (14742, "16fe4377697db81ac9e74f0007d29f70cc394699999b87eb1296ab6167d6c514",
          "d84aaedd61829a9ee1fe7ebbfcf730492bb5c3bd", "c4532ec67ae5dc3e8916ffda4bad0e1e3cddc766d99fe2a784f1f39eccf249cc"))
    insertion = cmake[7612:10585]
    need(fixture_pin(insertion) ==
         (2973, "0f6fdfba324c0197877775ef4803565781f25e66a9ed2613acd9d1a352dab86a",
          "78cebee305e965567b19cf2c3bcbc15129a9cac9", "94ff10a6a9f4b2383e5a07b4dd64e2b1cd21bc12ec28013e6a68aec4b2230c16")
         and cmake.count(insertion) == 1)
    prior_cmake = cmake[:7612] + cmake[10585:]
    need(fixture_pin(prior_cmake) ==
         (11769, "04092d09535b8c1c9e5cccde7202b13b39b0db7114cf7b99f95af96900593f75",
          "313fb6fd96178c307cd1ebe01905f06d81f23033", "94ed36bd0efd2ad17615690ab1a43bbd944839f5223e1f9eefbac8e8ce8d4214"))
    bodies[cmake_path] = prior_cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path] == ("100644", "blob", material_gate.native("blob", cmake)))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", prior_cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V39 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs






def project_native_snapshot_regression_v33(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V33 static predecessor; remove only two new headers, not a reconstruction of past modified bodies."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 592)
    paths = {path for path, _ in material_gate.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS}
    need(paths == {"src/clean_native_committed_snapshot.hpp", "src/clean_snapshot_journal_token.hpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v34")
    del prior["configuration"]["clean_native_snapshot_regression_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v33"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (93398, "8fc3da1ba0a77a36a013deb67a4f262baa1ef5217699aae5c73a8e19304ab3c5"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (92962, "7700dcc7121258926bf095c9a2c9b5abd9dc68f57251b294d61529e193f9f166"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V33 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def project_committed_snapshot_v32(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V32 predecessor; remove only the two new committed snapshot sources."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 590)
    paths = {path for path, _ in material_gate.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS}
    need(paths == {"src/clean_committed_readonly_snapshot.hpp", "tests/test_clean_committed_readonly_snapshot.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v33")
    del prior["configuration"]["clean_committed_readonly_snapshot_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v32"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (92962, "7700dcc7121258926bf095c9a2c9b5abd9dc68f57251b294d61529e193f9f166"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (92465, "e370b283e84148e3f1fb832d558e474d4799ca4eb8c2e6d8427470bf21cd7371"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def cmake_pin(value):
        header=b"blob "+str(len(value)).encode("ascii")+b"\0"
        return (len(value),hashlib.sha256(value).hexdigest(),
                material_gate.native("blob",value),hashlib.sha256(header+value).hexdigest())
    for position, selected, preceding, current_pin, previous_pin in (
        (6052, b"  bounded_clean_shift_edit_envelope_research bounded_clean_committed_readonly_snapshot_research PROPERTIES\n", b"  bounded_clean_shift_edit_envelope_research PROPERTIES\n",
         (10381, "9767f918955028a986eaaef43579bcd7a21431429226fc006e154b141b6b3150", "3f8e76e7270ab061da8986053d7965fb7c414afa", "c382aab848a1f84d8f3ceeaf997299391464cc37a606745432d38f8cfb5dba2e"),
         (10330, "37d4125d2418b087ca834fc18532147b066e0a78bfe461003c6f6bf31669c200", "51012ba2454178e19829e2754060c47bbbc06d51", "88b7e01f0ad1ad203798d78a4af74ec533946490fef175d100235951e4f95608")),
        (5241, b"add_test(NAME bounded_clean_shift_edit_envelope_research COMMAND flitzfs_clean_shift_edit_envelope_tests)\nadd_test(NAME bounded_clean_committed_readonly_snapshot_research COMMAND flitzfs_clean_committed_readonly_snapshot_tests)\n", b"add_test(NAME bounded_clean_shift_edit_envelope_research COMMAND flitzfs_clean_shift_edit_envelope_tests)\n",
         (10330, "37d4125d2418b087ca834fc18532147b066e0a78bfe461003c6f6bf31669c200", "51012ba2454178e19829e2754060c47bbbc06d51", "88b7e01f0ad1ad203798d78a4af74ec533946490fef175d100235951e4f95608"),
         (10208, "6728f56b4af79234d32a50e35424569103a944eea3bc4261a5d7a779598adcf1", "7bac3dbe3ac351bf7fbb53df110cded39295cb8e", "28a7ab197035788ae4d6ed3b014f4016dcd60e357cdb7ae3b10f4a7bc5d29b6f")),
        (3138, b"    flitzfs_clean_shift_edit_envelope_tests flitzfs_clean_committed_readonly_snapshot_tests)\n", b"    flitzfs_clean_shift_edit_envelope_tests)\n",
         (10208, "6728f56b4af79234d32a50e35424569103a944eea3bc4261a5d7a779598adcf1", "7bac3dbe3ac351bf7fbb53df110cded39295cb8e", "28a7ab197035788ae4d6ed3b014f4016dcd60e357cdb7ae3b10f4a7bc5d29b6f"),
         (10160, "f57d9675987aff7d063ff428dae1e3e3b5da00f5a1495731493719d0ce5e69f6", "13e62374be40d969643cf513b9e5176d609bf3b7", "476738eb4c8b346f265d8e17cd49660bb6d219c8ce769e82a1556897c0e64658")),
        (2112, b"add_executable(flitzfs_clean_shift_edit_envelope_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_shift_edit_envelope.cpp\")\nadd_executable(flitzfs_clean_committed_readonly_snapshot_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_committed_readonly_snapshot.cpp\")\n", b"add_executable(flitzfs_clean_shift_edit_envelope_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_shift_edit_envelope.cpp\")\n",
         (10160, "f57d9675987aff7d063ff428dae1e3e3b5da00f5a1495731493719d0ce5e69f6", "13e62374be40d969643cf513b9e5176d609bf3b7", "476738eb4c8b346f265d8e17cd49660bb6d219c8ce769e82a1556897c0e64658"),
         (10014, "130c8f2e0ca7be080867bc5cfdac295679c2d1e3c5670dbc8c57459c585e52e9", "8f7b0003c518e92099090f728913c5e3fb50c783", "28fd150a6d77004eb537a8020df1d48fdc07b18fbe6ead20502a56141a180dd5")),
    ):
        need(cmake_pin(cmake)==current_pin and cmake.count(selected)==1
             and cmake[position:position+len(selected)]==selected)
        cmake=cmake[:position]+preceding+cmake[position+len(selected):]
        need(cmake_pin(cmake)==previous_pin)
    bodies[cmake_path]=cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob",cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V32 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def project_bounded_research_v31(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V31 predecessor; remove only the seven new bounded research sources."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 588)
    paths = {path for path, _ in material_gate.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS}
    need(paths == {"src/clean_pair_residual_research.hpp", "src/clean_shift_edit_envelope.hpp", "src/clean_shift_edit_research.hpp", "tests/clean_shift_edit_research_oracle.hpp", "tests/test_clean_pair_residual_research.cpp", "tests/test_clean_shift_edit_envelope.cpp", "tests/test_clean_shift_edit_research.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v32")
    del prior["configuration"]["clean_bounded_compression_research_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v31"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (92465, "e370b283e84148e3f1fb832d558e474d4799ca4eb8c2e6d8427470bf21cd7371"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (90987, "d08b2c7f4ae49ce614eba82655b9ba9dfe3bda5b9b55dbe3b3ea2c2f33eb90a5"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    def cmake_pin(value):
        header=b"blob "+str(len(value)).encode("ascii")+b"\0"
        return (len(value),hashlib.sha256(value).hexdigest(),
                material_gate.native("blob",value),hashlib.sha256(header+value).hexdigest())
    for position, selected, preceding, current_pin, previous_pin in (
        (5576, b"  bounded_clean_local_capacity_research bounded_clean_dirty_writeback_journal_research\n  bounded_clean_pair_residual_research bounded_clean_shift_edit_research\n  bounded_clean_shift_edit_envelope_research PROPERTIES\n", b"  bounded_clean_local_capacity_research bounded_clean_dirty_writeback_journal_research PROPERTIES\n",
         (10014, "130c8f2e0ca7be080867bc5cfdac295679c2d1e3c5670dbc8c57459c585e52e9", "8f7b0003c518e92099090f728913c5e3fb50c783", "28fd150a6d77004eb537a8020df1d48fdc07b18fbe6ead20502a56141a180dd5"),
         (9896, "d5dc67e87832fd22508cce2c3a3186b32ee380770589afda7ffe7135c016a83a", "2877d00edc16925efaee195a3e90d18cb1a33823", "073602f03590bc6f0022ee5003f8cd498b7e5b55f5cbc8f963f82f66e2d2046b")),
        (4733, b"add_test(NAME bounded_clean_dirty_writeback_journal_research COMMAND flitzfs_clean_dirty_writeback_journal_tests)\nadd_test(NAME bounded_clean_pair_residual_research COMMAND flitzfs_clean_pair_residual_research_tests)\nadd_test(NAME bounded_clean_shift_edit_research COMMAND flitzfs_clean_shift_edit_research_tests)\nadd_test(NAME bounded_clean_shift_edit_envelope_research COMMAND flitzfs_clean_shift_edit_envelope_tests)\n", b"add_test(NAME bounded_clean_dirty_writeback_journal_research COMMAND flitzfs_clean_dirty_writeback_journal_tests)\n",
         (9896, "d5dc67e87832fd22508cce2c3a3186b32ee380770589afda7ffe7135c016a83a", "2877d00edc16925efaee195a3e90d18cb1a33823", "073602f03590bc6f0022ee5003f8cd498b7e5b55f5cbc8f963f82f66e2d2046b"),
         (9590, "65326a5cba83c29ece0e9e8fce9a0f5c6d6872a18686ea3d9d98ce250c92b5e6", "426fcaab9e67161d0d92500857588d9c3ba1f768", "b1468c08c13dbe1c9e6b85fad51e5dbc40bf5b9fea40054c996b0b501e205934")),
        (2822, b"    flitzfs_clean_local_capacity_tests flitzfs_clean_dirty_writeback_journal_tests\n    flitzfs_clean_pair_residual_research_tests flitzfs_clean_shift_edit_research_tests\n    flitzfs_clean_shift_edit_envelope_tests)\n", b"    flitzfs_clean_local_capacity_tests flitzfs_clean_dirty_writeback_journal_tests)\n",
         (9590, "65326a5cba83c29ece0e9e8fce9a0f5c6d6872a18686ea3d9d98ce250c92b5e6", "426fcaab9e67161d0d92500857588d9c3ba1f768", "b1468c08c13dbe1c9e6b85fad51e5dbc40bf5b9fea40054c996b0b501e205934"),
         (9459, "94a674aa1b8bb925611b81f11df6dc0dbef8acdd8d460bd364bc224bb63e9a2d", "38d6290de2fedd101b0a82a11d31492e0d485237", "d3154de11fc7c5f3c2d61e15e52062017ede9f8ebc7bea6a0968e9bd63c2e2fe")),
        (1708, b"add_executable(flitzfs_clean_dirty_writeback_journal_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_dirty_writeback_journal.cpp\")\nadd_executable(flitzfs_clean_pair_residual_research_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_pair_residual_research.cpp\")\nadd_executable(flitzfs_clean_shift_edit_research_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_shift_edit_research.cpp\")\nadd_executable(flitzfs_clean_shift_edit_envelope_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_shift_edit_envelope.cpp\")\n", b"add_executable(flitzfs_clean_dirty_writeback_journal_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_dirty_writeback_journal.cpp\")\n",
         (9459, "94a674aa1b8bb925611b81f11df6dc0dbef8acdd8d460bd364bc224bb63e9a2d", "38d6290de2fedd101b0a82a11d31492e0d485237", "d3154de11fc7c5f3c2d61e15e52062017ede9f8ebc7bea6a0968e9bd63c2e2fe"),
         (9063, "deb6a3d2d97e48a48d7727ead9bcc246f7c70bb2636adb2caf8fc680bcbae804", "0cd1fcfe1c649bd130f4f1fd434daa879c8d8a16", "aeba673b4949eb8f84d28d75693942eef74e56ab0fd3a50a3abacc59f68f9c78")),
    ):
        need(cmake_pin(cmake)==current_pin and cmake.count(selected)==1
             and cmake[position:position+len(selected)]==selected)
        cmake=cmake[:position]+preceding+cmake[position+len(selected):]
        need(cmake_pin(cmake)==previous_pin)
    bodies[cmake_path]=cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob",cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V31 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs



def project_clean_product_v30(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V30 predecessor; remove only the independent new source root."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 581)
    paths = {path for path, _ in material_gate.CLEAN_PRODUCT_SEED_ADDITIONS}
    need(paths == {"clean_product/CMakeLists.txt", "src/clean_file_core.cpp",
                   "src/clean_file_core.hpp", "src/clean_file_dev_linux.cpp",
                   "tests/test_clean_file_core.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v31")
    del prior["configuration"]["clean_product_seed_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v30"
    for role in ("material", "conventional", "cmake"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (90987, "d08b2c7f4ae49ce614eba82655b9ba9dfe3bda5b9b55dbe3b3ea2c2f33eb90a5"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (90105, "6e1cc86e55e2bbff298a498a8d2a5408ad32eb21d7cf9968cfbacb5c516f2a30"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    directory = "clean_product"
    need(rows[directory][1] == "tree" and not any(p.startswith(directory + "/") for p in rows))
    del rows[directory]
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V30 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_dirty_journal_v29(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V29 predecessor; restore only the original standalone CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 576)
    paths = {path for path, _ in material_gate.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS}
    need(paths == {"src/clean_dirty_writeback_journal.hpp", "tests/test_clean_dirty_writeback_journal.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v30")
    del prior["configuration"]["clean_dirty_writeback_journal_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v29"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (90105, "6e1cc86e55e2bbff298a498a8d2a5408ad32eb21d7cf9968cfbacb5c516f2a30"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (89636, "f40cb8da9340c93041c7f70591372d117c98b6bb936efef633d749abdb1b470b"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    for selected, preceding, current_pin, previous_pin in (
        (b"  bounded_clean_local_capacity_research bounded_clean_dirty_writeback_journal_research PROPERTIES\n", b"  bounded_clean_local_capacity_research PROPERTIES\n",
         (9063, "deb6a3d2d97e48a48d7727ead9bcc246f7c70bb2636adb2caf8fc680bcbae804"),
         (9016, "201577baff08199cd505d6a0c885e1039eeba3074e10aba868cffe6cb203646b")),
        (b"add_test(NAME bounded_clean_local_capacity_research COMMAND flitzfs_clean_local_capacity_tests)\nadd_test(NAME bounded_clean_dirty_writeback_journal_research COMMAND flitzfs_clean_dirty_writeback_journal_tests)\n", b"add_test(NAME bounded_clean_local_capacity_research COMMAND flitzfs_clean_local_capacity_tests)\n",
         (9016, "201577baff08199cd505d6a0c885e1039eeba3074e10aba868cffe6cb203646b"),
         (8902, "cbdcb79ff7b90c5a2e6b206773e724ee94247ae8147c873bd0c9aff044296196")),
        (b"    flitzfs_clean_local_capacity_tests flitzfs_clean_dirty_writeback_journal_tests)\n", b"    flitzfs_clean_local_capacity_tests)\n",
         (8902, "cbdcb79ff7b90c5a2e6b206773e724ee94247ae8147c873bd0c9aff044296196"),
         (8858, "cad44dfaaca7a8bbd7f1eaf026599fa62402b2019471054db64c0aa4cf07a467")),
        (b"add_executable(flitzfs_clean_local_capacity_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_local_capacity.cpp\")\nadd_executable(flitzfs_clean_dirty_writeback_journal_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_dirty_writeback_journal.cpp\")\n", b"add_executable(flitzfs_clean_local_capacity_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_local_capacity.cpp\")\n",
         (8858, "cad44dfaaca7a8bbd7f1eaf026599fa62402b2019471054db64c0aa4cf07a467"),
         (8720, "490925c5ae4d9f9389a7a1e2678a54c628a8b2f7dd12462d016c2e595ebf436c")),
    ):
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == current_pin and cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == previous_pin)
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V29 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_native_capacity_v28(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V28 predecessor; restore only the original standalone CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 574)
    paths = {path for path, _ in (*material_gate.CLEAN_LOCAL_CAPACITY_ADDITIONS,
                                  *material_gate.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS,
                                  *material_gate.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS)}
    need(paths == {"src/clean_local_capacity.hpp",
                   "src/clean_native_persistent_vault.cpp",
                   "src/clean_native_persistent_vault.hpp",
                   "tests/test_cfapi_standalone_writeback_metadata.cpp",
                   "tests/test_clean_local_capacity.cpp",
                   "tests/test_clean_native_persistent_vault.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v29")
    for key in ("clean_local_capacity_additions", "clean_native_persistent_vault_additions",
                "clean_native_writeback_metadata_additions"):
        del prior["configuration"][key]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v28"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (89636, "f40cb8da9340c93041c7f70591372d117c98b6bb936efef633d749abdb1b470b"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (88254, "15df2ac29e1a11434d1166ee96ff98cf2c57156880e291e94f123c67bdf5d932"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    for selected, preceding, current_pin, previous_pin in (
        (b"\n# The maintained persistent and metadata fixtures have independent hosted\n# process/authority lifecycles. Build only on explicit opt-in; do not register\n# them as CTest cases that could run without the fixed synthetic owner.\noption(FLITZ_CLEAN_NATIVE_PERSISTENT_VAULT \"Build isolated native persistent vault fixture\" OFF)\noption(FLITZ_CLEAN_NATIVE_WRITEBACK_METADATA \"Build isolated native metadata writeback fixture\" OFF)\nif(FLITZ_CLEAN_NATIVE_PERSISTENT_VAULT OR FLITZ_CLEAN_NATIVE_WRITEBACK_METADATA)\n  if(NOT WIN32 OR NOT CMAKE_CXX_COMPILER_ID STREQUAL \"MSVC\"\n      OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL \"x64\")\n    message(FATAL_ERROR \"Native persistent/metadata fixtures require Windows x64 MSVC\")\n  endif()\n  set(flitzfs_clean_native_extended_targets)\n  if(FLITZ_CLEAN_NATIVE_PERSISTENT_VAULT)\n    add_executable(flitzfs_clean_native_persistent_vault_fixture\n      \"${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp\"\n      \"${FLITZFS_CLEAN_SOURCE_ROOT}/src/clean_native_persistent_vault.cpp\"\n      \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_native_persistent_vault.cpp\")\n    list(APPEND flitzfs_clean_native_extended_targets flitzfs_clean_native_persistent_vault_fixture)\n  endif()\n  if(FLITZ_CLEAN_NATIVE_WRITEBACK_METADATA)\n    add_executable(flitzfs_clean_native_writeback_metadata_fixture\n      \"${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp\"\n      \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_cfapi_standalone_writeback_metadata.cpp\")\n    list(APPEND flitzfs_clean_native_extended_targets flitzfs_clean_native_writeback_metadata_fixture)\n  endif()\n  foreach(target IN LISTS flitzfs_clean_native_extended_targets)\n    target_include_directories(\"${target}\" PRIVATE \"${FLITZFS_CLEAN_SOURCE_ROOT}/src\")\n    target_compile_features(\"${target}\" PRIVATE cxx_std_20)\n    set_target_properties(\"${target}\" PROPERTIES CXX_EXTENSIONS OFF MSVC_RUNTIME_LIBRARY \"MultiThreaded\")\n    target_compile_definitions(\"${target}\" PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00)\n    target_compile_options(\"${target}\" PRIVATE /W4 /WX /EHsc /permissive- /utf-8)\n    target_link_libraries(\"${target}\" PRIVATE CldApi Bcrypt Advapi32 Kernel32)\n    target_link_options(\"${target}\" PRIVATE /SUBSYSTEM:CONSOLE /ENTRY:wmainCRTStartup\n      /INCREMENTAL:NO /DYNAMICBASE /NXCOMPAT /MANIFEST:EMBED)\n  endforeach()\nendif()\n", b"",
         (8720, "490925c5ae4d9f9389a7a1e2678a54c628a8b2f7dd12462d016c2e595ebf436c"),
         (6362, "dc89a1c3dade8e43e162929767b4450688ce69acfcb73acf51ff46f828788a51")),
        (b"  bounded_clean_persistent_vault_authority_research bounded_clean_cfapi_emit_claim_bridge_research\n  bounded_clean_local_capacity_research PROPERTIES\n", b"  bounded_clean_persistent_vault_authority_research bounded_clean_cfapi_emit_claim_bridge_research PROPERTIES\n",
         (6362, "dc89a1c3dade8e43e162929767b4450688ce69acfcb73acf51ff46f828788a51"),
         (6322, "6d3ab94f923bb673447e8021dba24da9991b2a3ec20434353c1a0d6dd96a55e8")),
        (b"add_test(NAME bounded_clean_cfapi_emit_claim_bridge_research COMMAND flitzfs_clean_cfapi_emit_claim_bridge_tests)\nadd_test(NAME bounded_clean_local_capacity_research COMMAND flitzfs_clean_local_capacity_tests)\n", b"add_test(NAME bounded_clean_cfapi_emit_claim_bridge_research COMMAND flitzfs_clean_cfapi_emit_claim_bridge_tests)\n",
         (6322, "6d3ab94f923bb673447e8021dba24da9991b2a3ec20434353c1a0d6dd96a55e8"),
         (6226, "06c74d997d60a56929b74214cfdef72a7d046c5bf1c2fbfbf348a31759c85f5b")),
        (b"    flitzfs_clean_persistent_vault_authority_tests flitzfs_clean_cfapi_emit_claim_bridge_tests\n    flitzfs_clean_local_capacity_tests)\n", b"    flitzfs_clean_persistent_vault_authority_tests flitzfs_clean_cfapi_emit_claim_bridge_tests)\n",
         (6226, "06c74d997d60a56929b74214cfdef72a7d046c5bf1c2fbfbf348a31759c85f5b"),
         (6187, "a3981f26d185bd3bf6bd99219cb92a0486da0ccec838769ac0034b1bc3da93e9")),
        (b"add_executable(flitzfs_clean_cfapi_emit_claim_bridge_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_emit_claim_bridge.cpp\")\nadd_executable(flitzfs_clean_local_capacity_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_local_capacity.cpp\")\n", b"add_executable(flitzfs_clean_cfapi_emit_claim_bridge_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_emit_claim_bridge.cpp\")\n",
         (6187, "a3981f26d185bd3bf6bd99219cb92a0486da0ccec838769ac0034b1bc3da93e9"),
         (6067, "0cd6dfd81b413779383b7d551604434dfa2666fb0b89872718161c813b06a7e7")),
    ):
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == current_pin and cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == previous_pin)
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V28 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_native_bridge_v27(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V27 predecessor; restore only the original standalone CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 568)
    paths = {path for path, _ in (*material_gate.CLEAN_NATIVE_COLD_INGEST_ADDITIONS,
                                  *material_gate.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS)}
    need(paths == {"src/clean_cfapi_emit_claim_bridge.hpp",
                   "src/clean_native_cold_process.cpp",
                   "src/clean_native_cold_process.hpp",
                   "src/clean_ordinary_ingest.cpp",
                   "src/clean_ordinary_ingest.hpp",
                   "tests/test_cfapi_clean_ordinary_ingest.cpp",
                   "tests/test_clean_cfapi_emit_claim_bridge.cpp",
                   "tests/test_clean_native_cold_process.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v28")
    del prior["configuration"]["clean_native_cold_ingest_additions"]
    del prior["configuration"]["clean_cfapi_emit_claim_bridge_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v27"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (88254, "15df2ac29e1a11434d1166ee96ff98cf2c57156880e291e94f123c67bdf5d932"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (86564, "d1a82dc98d49068f4281f1558c4f4f32602ed583dd6b681a8b4858d80a3f33b6"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    for selected, preceding, current_pin, previous_pin in (
        (b"  TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)\n\n# The native fixture executables are opt-in and not CTest cases: the fixed\n# hosted runner owns the separate-process authority relay and private roots.\noption(FLITZ_CLEAN_NATIVE_COLD_INGEST \"Build isolated native cold/ingest fixtures\" OFF)\nif(FLITZ_CLEAN_NATIVE_COLD_INGEST)\n  if(NOT WIN32 OR NOT CMAKE_CXX_COMPILER_ID STREQUAL \"MSVC\"\n      OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL \"x64\")\n    message(FATAL_ERROR \"Native cold/ingest fixtures require Windows x64 MSVC\")\n  endif()\n  add_executable(flitzfs_clean_native_cold_process_fixture\n    \"${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp\"\n    \"${FLITZFS_CLEAN_SOURCE_ROOT}/src/clean_native_cold_process.cpp\"\n    \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_native_cold_process.cpp\")\n  add_executable(flitzfs_clean_ordinary_ingest_fixture\n    \"${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp\"\n    \"${FLITZFS_CLEAN_SOURCE_ROOT}/src/clean_ordinary_ingest.cpp\"\n    \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_cfapi_clean_ordinary_ingest.cpp\")\n  foreach(target IN ITEMS flitzfs_clean_native_cold_process_fixture flitzfs_clean_ordinary_ingest_fixture)\n    target_include_directories(\"${target}\" PRIVATE \"${FLITZFS_CLEAN_SOURCE_ROOT}/src\")\n    target_compile_features(\"${target}\" PRIVATE cxx_std_20)\n    set_target_properties(\"${target}\" PROPERTIES CXX_EXTENSIONS OFF MSVC_RUNTIME_LIBRARY \"MultiThreaded\")\n    target_compile_definitions(\"${target}\" PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00)\n    target_compile_options(\"${target}\" PRIVATE /W4 /WX /EHsc /permissive- /utf-8)\n    target_link_libraries(\"${target}\" PRIVATE CldApi Bcrypt Advapi32 Kernel32)\n    target_link_options(\"${target}\" PRIVATE /SUBSYSTEM:CONSOLE /INCREMENTAL:NO /DYNAMICBASE /NXCOMPAT /MANIFEST:EMBED)\n  endforeach()\nendif()\n", b"  TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)\n",
         (6067, "0cd6dfd81b413779383b7d551604434dfa2666fb0b89872718161c813b06a7e7"),
         (4267, "a70cf4219cb188b9e509b2df0e6362b7701659f1e17d7bd6cfd8757942f7faba")),
        (b"  bounded_clean_persistent_vault_authority_research bounded_clean_cfapi_emit_claim_bridge_research PROPERTIES", b"  bounded_clean_persistent_vault_authority_research PROPERTIES",
         (4267, "a70cf4219cb188b9e509b2df0e6362b7701659f1e17d7bd6cfd8757942f7faba"),
         (4220, "f479068fb586f0649903ea4e3c2b2f60e7b54e853e4b17321707f74677fc7b2a")),
        (b"add_test(NAME bounded_clean_persistent_vault_authority_research COMMAND flitzfs_clean_persistent_vault_authority_tests)\nadd_test(NAME bounded_clean_cfapi_emit_claim_bridge_research COMMAND flitzfs_clean_cfapi_emit_claim_bridge_tests)\nset_tests_properties", b"add_test(NAME bounded_clean_persistent_vault_authority_research COMMAND flitzfs_clean_persistent_vault_authority_tests)\nset_tests_properties",
         (4220, "f479068fb586f0649903ea4e3c2b2f60e7b54e853e4b17321707f74677fc7b2a"),
         (4106, "2cf36d0f544522de6c3556ba56bafb8a45dfca6e384bd6d671f1d3afa65e05ef")),
        (b"    flitzfs_clean_persistent_vault_authority_tests flitzfs_clean_cfapi_emit_claim_bridge_tests)", b"    flitzfs_clean_persistent_vault_authority_tests)",
         (4106, "2cf36d0f544522de6c3556ba56bafb8a45dfca6e384bd6d671f1d3afa65e05ef"),
         (4062, "2c76c448e00df7dc1715bdc66e912ff32f2fe428948bcbc511386070ba501cc0")),
        (b"add_executable(flitzfs_clean_persistent_vault_authority_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_persistent_vault_authority.cpp\")\nadd_executable(flitzfs_clean_cfapi_emit_claim_bridge_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_emit_claim_bridge.cpp\")\nset(THREADS_PREFER_PTHREAD_FLAG TRUE)\nfind_package(Threads REQUIRED)\ntarget_link_libraries(flitzfs_clean_cfapi_emit_claim_bridge_tests PRIVATE Threads::Threads)\n\nforeach", b"add_executable(flitzfs_clean_persistent_vault_authority_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_persistent_vault_authority.cpp\")\n\nforeach",
         (4062, "2c76c448e00df7dc1715bdc66e912ff32f2fe428948bcbc511386070ba501cc0"),
         (3763, "cbf02ee57ac96f040152bec65f531510d21072b31ecda1097a5158d7514f76d3")),
    ):
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == current_pin and cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == previous_pin)
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V27 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_persistent_v26(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V26 predecessor; restore only the original standalone CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 560)
    paths = {path for path, _ in material_gate.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS}
    need(paths == {"src/clean_persistent_vault_authority.hpp", "tests/test_clean_persistent_vault_authority.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v27")
    del prior["configuration"]["clean_persistent_vault_authority_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v26"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (86564, "d1a82dc98d49068f4281f1558c4f4f32602ed583dd6b681a8b4858d80a3f33b6"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (86074, "7c4c81374f94dd3bcff23dba6c94d3a4c7bcf5d42d2307f1f8c9267702d68a1c"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    for selected, preceding, current_pin, previous_pin in (
        (b"  bounded_clean_cfapi_request_ledger_research bounded_clean_cfapi_emit_research\n  bounded_clean_persistent_vault_authority_research PROPERTIES\n", b"  bounded_clean_cfapi_request_ledger_research bounded_clean_cfapi_emit_research PROPERTIES\n",
         (3763, "cbf02ee57ac96f040152bec65f531510d21072b31ecda1097a5158d7514f76d3"),
         (3711, "52664d2dddeb8fee3c8b8b0ec5821f6b0abbad178d050d7d187aee44a66dc64c")),
        (b"add_test(NAME bounded_clean_cfapi_emit_research COMMAND flitzfs_clean_cfapi_emit_tests)\nadd_test(NAME bounded_clean_persistent_vault_authority_research COMMAND flitzfs_clean_persistent_vault_authority_tests)\n", b"add_test(NAME bounded_clean_cfapi_emit_research COMMAND flitzfs_clean_cfapi_emit_tests)\n",
         (3711, "52664d2dddeb8fee3c8b8b0ec5821f6b0abbad178d050d7d187aee44a66dc64c"),
         (3591, "66fa978e3f321e7fd2e970ee5fdf734239522413396c3619fcf1845305f61254")),
        (b"    flitzfs_clean_cfapi_request_ledger_tests flitzfs_clean_cfapi_emit_tests\n    flitzfs_clean_persistent_vault_authority_tests)\n", b"    flitzfs_clean_cfapi_request_ledger_tests flitzfs_clean_cfapi_emit_tests)\n",
         (3591, "66fa978e3f321e7fd2e970ee5fdf734239522413396c3619fcf1845305f61254"),
         (3540, "9be6273230a775034ad3590e2fedcdee783df8e6f627083b6a588f319ef75976")),
        (b"add_executable(flitzfs_clean_cfapi_emit_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_emit.cpp\")\nadd_executable(flitzfs_clean_persistent_vault_authority_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_persistent_vault_authority.cpp\")\n", b"add_executable(flitzfs_clean_cfapi_emit_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_emit.cpp\")\n",
         (3540, "9be6273230a775034ad3590e2fedcdee783df8e6f627083b6a588f319ef75976"),
         (3396, "c3c935e2b4f61134614a112b00ea7e68fb035ce94b0b3511fbb1ea7269bceb43")),
    ):
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == current_pin and cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == previous_pin)
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V26 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_emit_v25(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V25 predecessor; restore only the original standalone CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 558)
    paths = {path for path, _ in material_gate.CLEAN_CFAPI_EMIT_ADDITIONS}
    need(paths == {"src/clean_cfapi_emit.hpp", "tests/test_clean_cfapi_emit.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v26")
    del prior["configuration"]["clean_cfapi_emit_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v25"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (86074, "7c4c81374f94dd3bcff23dba6c94d3a4c7bcf5d42d2307f1f8c9267702d68a1c"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (85696, "470dc045247d7e5120cee8e972dad7c4dfd0adc7b3058f1a2a0f5d9e99b70ed7"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    for selected, preceding, current_pin, previous_pin in (
        (b"  bounded_clean_cfapi_request_ledger_research bounded_clean_cfapi_emit_research PROPERTIES\n", b"  bounded_clean_cfapi_request_ledger_research PROPERTIES\n",
         (3396, "c3c935e2b4f61134614a112b00ea7e68fb035ce94b0b3511fbb1ea7269bceb43"),
         (3362, "48cf1f9af74c83bed7626e8faaac5886396f2653c3953d02f7c30c3abeb4ad15")),
        (b"add_test(NAME bounded_clean_cfapi_request_ledger_research COMMAND flitzfs_clean_cfapi_request_ledger_tests)\nadd_test(NAME bounded_clean_cfapi_emit_research COMMAND flitzfs_clean_cfapi_emit_tests)\n", b"add_test(NAME bounded_clean_cfapi_request_ledger_research COMMAND flitzfs_clean_cfapi_request_ledger_tests)\n",
         (3362, "48cf1f9af74c83bed7626e8faaac5886396f2653c3953d02f7c30c3abeb4ad15"),
         (3274, "35db874ba24b0c334d38c560e31a9cf181f9f07c69f19106bf4ca92cb0950cc7")),
        (b"    flitzfs_clean_cfapi_request_ledger_tests flitzfs_clean_cfapi_emit_tests)\n", b"    flitzfs_clean_cfapi_request_ledger_tests)\n",
         (3274, "35db874ba24b0c334d38c560e31a9cf181f9f07c69f19106bf4ca92cb0950cc7"),
         (3243, "fff8936c1668a0a56298e66306b915a2d1d3275233981541eff758dfcace69fc")),
        (b"add_executable(flitzfs_clean_cfapi_request_ledger_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_request_ledger.cpp\")\nadd_executable(flitzfs_clean_cfapi_emit_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_emit.cpp\")\n", b"add_executable(flitzfs_clean_cfapi_request_ledger_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_request_ledger.cpp\")\n",
         (3243, "fff8936c1668a0a56298e66306b915a2d1d3275233981541eff758dfcace69fc"),
         (3131, "f9346e13af548c949cd2fc14ebc42e38853cc03cab42db6616201e09811e56db")),
    ):
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == current_pin and cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == previous_pin)
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V25 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_feature_v24(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V24 predecessor; restore only the original commerce CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 556)
    paths = {path for path, _ in material_gate.STORE_FEATURE_POLICY_ADDITIONS}
    helpers = {"tools/ci/flitz_cfapi_native_host.ps1", "tools/ci/flitz_cfapi_native_vault.ps1"}
    need(paths == {"include/flitz/commerce/store_feature_policy.hpp", "tests/store_feature_policy_tests.cpp"})
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v25")
    del prior["configuration"]["store_feature_policy_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v24"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (85696, "470dc045247d7e5120cee8e972dad7c4dfd0adc7b3058f1a2a0f5d9e99b70ed7"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (85230, "13d677bc40949d9e0a35357e5a968fc1c1286865222eee080eb4ccec3f61afbd"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/commerce/CMakeLists.txt"
    cmake = bodies[cmake_path]
    suffix = b"\n# Separate original feature-admission policy controls. No Store API, product\n# implementation, install action, customer license or catalog is introduced.\nadd_executable(\n  flitz_store_feature_policy_tests\n  \"${FLITZ_ENTITLEMENT_ROOT}/tests/store_feature_policy_tests.cpp\")\ntarget_include_directories(\n  flitz_store_feature_policy_tests\n  PRIVATE \"${FLITZ_ENTITLEMENT_ROOT}/include/flitz/commerce\")\nset_target_properties(\n  flitz_store_feature_policy_tests\n  PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)\n\nif(MSVC)\n  target_compile_options(flitz_store_feature_policy_tests\n                         PRIVATE /W4 /WX /permissive- /EHsc)\nelseif(CMAKE_CXX_COMPILER_ID MATCHES \"^(GNU|Clang)$\")\n  target_compile_options(flitz_store_feature_policy_tests\n                         PRIVATE -Wall -Wextra -Wpedantic -Werror)\nelse()\n  message(FATAL_ERROR \"Feature policy control compiler is not qualified\")\nendif()\n\nadd_test(NAME flitz_store_feature_policy\n         COMMAND flitz_store_feature_policy_tests)\nset_tests_properties(flitz_store_feature_policy\n                     PROPERTIES TIMEOUT 20 LABELS correctness)\n"
    need((len(cmake), hashlib.sha256(cmake).hexdigest()) ==
         (2559, "e47eedcceb1da5ad3592c600b5472e9d207926e88287a6e06b169daf352353e0")
         and cmake.endswith(suffix) and cmake.count(suffix) == 1)
    cmake = cmake[:-len(suffix)]
    need((len(cmake), hashlib.sha256(cmake).hexdigest()) ==
         (1427, "b26bc8eb36bbf825dd4af6ff816e8f0b4198fd0aa0d0e7c02979439a198d1b65"))
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths | helpers:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V24 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_native_v23(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V23 predecessor; restore only the original standalone CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 554)
    paths = {path for path, _ in (*material_gate.CLEAN_NATIVE_TRANSPORT_ADDITIONS,
                                 *material_gate.CLEAN_NATIVE_VAULT_ADDITIONS,
                                 *material_gate.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS)}
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v24" and len(paths) == 10)
    for key in ("clean_native_transport_additions", "clean_native_vault_additions", "clean_cfapi_request_ledger_additions"):
        del prior["configuration"][key]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v23"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (85230, "13d677bc40949d9e0a35357e5a968fc1c1286865222eee080eb4ccec3f61afbd"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (83027, "0d436dd526ea7cd7e956a830649900e71784656c1a68c3309497374188058542"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    for selected, preceding, current_pin, previous_pin in (
        (b"add_test(NAME bounded_clean_cold_ticket_research COMMAND flitzfs_clean_cold_ticket_tests)\nadd_test(NAME bounded_clean_cfapi_request_ledger_research COMMAND flitzfs_clean_cfapi_request_ledger_tests)\nset_tests_properties(bounded_framed_prefix_block_research bounded_clean_generation_research\n  bounded_clean_generation_recovery_research bounded_clean_cfapi_range_research\n  bounded_clean_cold_reopen_research bounded_clean_cold_ticket_research\n  bounded_clean_cfapi_request_ledger_research PROPERTIES\n", b"add_test(NAME bounded_clean_cold_ticket_research COMMAND flitzfs_clean_cold_ticket_tests)\nset_tests_properties(bounded_framed_prefix_block_research bounded_clean_generation_research\n  bounded_clean_generation_recovery_research bounded_clean_cfapi_range_research\n  bounded_clean_cold_reopen_research bounded_clean_cold_ticket_research PROPERTIES\n",
         (3131, "f9346e13af548c949cd2fc14ebc42e38853cc03cab42db6616201e09811e56db"),
         (2977, "6ce0199949a57c3f822f74b540aed86bbefbfdab59f192d49d68292c11c0d094")),
        (b"    flitzfs_clean_cold_reopen_tests flitzfs_clean_cold_ticket_tests\n    flitzfs_clean_cfapi_request_ledger_tests)\n", b"    flitzfs_clean_cold_reopen_tests flitzfs_clean_cold_ticket_tests)\n",
         (2977, "6ce0199949a57c3f822f74b540aed86bbefbfdab59f192d49d68292c11c0d094"),
         (2932, "a8c04afdfc141ba7dc119ca46be020ecca92ee1a2fd2d03380184c2b9a1a8f65")),
        (b"add_executable(flitzfs_clean_cold_ticket_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cold_ticket.cpp\")\nadd_executable(flitzfs_clean_cfapi_request_ledger_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_request_ledger.cpp\")\n", b"add_executable(flitzfs_clean_cold_ticket_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cold_ticket.cpp\")\n",
         (2932, "a8c04afdfc141ba7dc119ca46be020ecca92ee1a2fd2d03380184c2b9a1a8f65"),
         (2800, "f47ccb1ec6486a3ca0dd8054869360410f80efec28407e6cabfbffaa5359ce6b")),
    ):
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == current_pin and cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == previous_pin)
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V23 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_cold_ticket_v22(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V22 predecessor; restore only the original standalone CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 544)
    paths = {path for path, _ in (*material_gate.CLEAN_COLD_REOPEN_ADDITIONS,
                                 *material_gate.CLEAN_COLD_TICKET_ADDITIONS)}
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v23" and len(paths) == 5)
    for key in ("clean_cold_reopen_additions", "clean_cold_ticket_additions"):
        del prior["configuration"][key]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v22"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (83027, "0d436dd526ea7cd7e956a830649900e71784656c1a68c3309497374188058542"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (82091, "4d5d2f8ac9d5e4b4c7dd0c4417015da61e7f559e2ab470f368c40bae8da182f3"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    for selected, preceding, current_pin, previous_pin in (
        (b"add_test(NAME bounded_clean_cfapi_range_research COMMAND flitzfs_clean_cfapi_range_plan_tests)\nadd_test(NAME bounded_clean_cold_reopen_research COMMAND flitzfs_clean_cold_reopen_tests)\nadd_test(NAME bounded_clean_cold_ticket_research COMMAND flitzfs_clean_cold_ticket_tests)\nset_tests_properties(bounded_framed_prefix_block_research bounded_clean_generation_research\n  bounded_clean_generation_recovery_research bounded_clean_cfapi_range_research\n  bounded_clean_cold_reopen_research bounded_clean_cold_ticket_research PROPERTIES\n", b"add_test(NAME bounded_clean_cfapi_range_research COMMAND flitzfs_clean_cfapi_range_plan_tests)\nset_tests_properties(bounded_framed_prefix_block_research bounded_clean_generation_research\n  bounded_clean_generation_recovery_research bounded_clean_cfapi_range_research PROPERTIES\n",
         (2800, "f47ccb1ec6486a3ca0dd8054869360410f80efec28407e6cabfbffaa5359ce6b"),
         (2548, "775297818c872b71216ae7d6be7db0ec54c5bf8f6c2a6efac6034a8ddfaedbdb")),
        (b"    flitzfs_clean_generation_recovery_tests flitzfs_clean_cfapi_range_plan_tests\n    flitzfs_clean_cold_reopen_tests flitzfs_clean_cold_ticket_tests)\n", b"    flitzfs_clean_generation_recovery_tests flitzfs_clean_cfapi_range_plan_tests)\n",
         (2548, "775297818c872b71216ae7d6be7db0ec54c5bf8f6c2a6efac6034a8ddfaedbdb"),
         (2480, "747984df59a0f2ec75f4d610ec78b084d61a3f081b9e481c37e5f4929d60524f")),
        (b"add_executable(flitzfs_clean_cfapi_range_plan_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_range_plan.cpp\")\nadd_executable(flitzfs_clean_cold_reopen_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cold_reopen.cpp\")\nadd_executable(flitzfs_clean_cold_ticket_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cold_ticket.cpp\")\n", b"add_executable(flitzfs_clean_cfapi_range_plan_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_range_plan.cpp\")\n",
         (2480, "747984df59a0f2ec75f4d610ec78b084d61a3f081b9e481c37e5f4929d60524f"),
         (2252, "fd478738ce904f8bf8be01757fd372041e1127121e5a0aa741bbe311b4aa2e75")),
    ):
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == current_pin and cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == previous_pin)
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    workflow_path = ".github/workflows/p0-cfapi-standalone-native-transport.yml"
    need(rows[workflow_path][0:2] == ("100644", "blob"))
    del rows[workflow_path]
    for directory in (".github/workflows", ".github"):
        need(rows[directory][1] == "tree")
        if not any(path.rpartition("/")[0] == directory for path in rows):
            del rows[directory]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V22 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_combined_v21(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic V21 predecessor; restore only the original standalone CMake body."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 539)
    paths = {path for path, _ in (*material_gate.CLEAN_RECOVERY_ADDITIONS,
                                 *material_gate.CLEAN_CFAPI_RANGE_ADDITIONS)}
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v22" and len(paths) == 4)
    for key in ("clean_recovery_additions", "clean_cfapi_range_additions"):
        del prior["configuration"][key]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v21"
    for role in ("material", "conventional"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (82091, "4d5d2f8ac9d5e4b4c7dd0c4417015da61e7f559e2ab470f368c40bae8da182f3"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (81246, "bbb87dc9fe8a2a01f1bb2fa483c0e729dae876d5dbc179afe6445fabd701500b"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    cmake_path = "tests/clean_generation/CMakeLists.txt"
    cmake = bodies[cmake_path]
    for selected, preceding, current_pin, previous_pin in (
        (b"add_test(NAME bounded_clean_generation_research COMMAND flitzfs_clean_generation_tests)\nadd_test(NAME bounded_clean_generation_recovery_research COMMAND flitzfs_clean_generation_recovery_tests)\nadd_test(NAME bounded_clean_cfapi_range_research COMMAND flitzfs_clean_cfapi_range_plan_tests)\nset_tests_properties(bounded_framed_prefix_block_research bounded_clean_generation_research\n  bounded_clean_generation_recovery_research bounded_clean_cfapi_range_research PROPERTIES", b"add_test(NAME bounded_clean_generation_research COMMAND flitzfs_clean_generation_tests)\nset_tests_properties(bounded_framed_prefix_block_research bounded_clean_generation_research PROPERTIES",
         (2252, "fd478738ce904f8bf8be01757fd372041e1127121e5a0aa741bbe311b4aa2e75"),
         (1971, "698e1a0a125fe5bce9450bcfde0fb91b371038853f9e0d331c862b68d4c0826e")),
        (b"foreach(target IN ITEMS flitzfs_framed_prefix_block_research_tests flitzfs_clean_generation_tests\n    flitzfs_clean_generation_recovery_tests flitzfs_clean_cfapi_range_plan_tests)", b"foreach(target IN ITEMS flitzfs_framed_prefix_block_research_tests flitzfs_clean_generation_tests)",
         (1971, "698e1a0a125fe5bce9450bcfde0fb91b371038853f9e0d331c862b68d4c0826e"),
         (1890, "0dcf7d12e84037b7694c2c274dcce3907814ee0880e8c00dcb72fd1df6c611cb")),
        (b"add_executable(flitzfs_clean_generation_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_generation.cpp\")\nadd_executable(flitzfs_clean_generation_recovery_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_generation_recovery.cpp\")\nadd_executable(flitzfs_clean_cfapi_range_plan_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_range_plan.cpp\")", b"add_executable(flitzfs_clean_generation_tests\n  \"${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_generation.cpp\")",
         (1890, "0dcf7d12e84037b7694c2c274dcce3907814ee0880e8c00dcb72fd1df6c611cb"),
         (1636, "b5d32cef911ef2903550c1f5f17f63f81c2cdfb923d00f8369930a55f47b6716")),
        (b"and no executable links flitzfs_core.", b"and neither executable links flitzfs_core.",
         (1636, "b5d32cef911ef2903550c1f5f17f63f81c2cdfb923d00f8369930a55f47b6716"),
         (1641, "ccf9ded065618a96e27296a839b33ca347e40870ab45a4767269e05f9e614f3f")),
    ):
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == current_pin and cmake.count(selected) == 1)
        cmake = cmake.replace(selected, preceding, 1)
        need((len(cmake), hashlib.sha256(cmake).hexdigest()) == previous_pin)
    bodies[cmake_path] = cmake
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    need(rows[cmake_path][0:2] == ("100644", "blob"))
    rows[cmake_path] = ("100644", "blob", material_gate.native("blob", cmake))
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V21 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def project_clean_v20(gate, raw, static_raw, obs, material_gate):
    """Exact synthetic preceding V20 projection; current root CMake unchanged."""
    current = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current["counts"]["material"] == 535)
    paths = {path for path, _ in material_gate.CLEAN_GENERATION_ADDITIONS}
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v21" and len(paths) == 5)
    del prior["configuration"]["clean_generation_additions"]
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v20"
    for role in ("material", "conventional", "cmake"):
        prior[role] = [row for row in prior[role] if row[0] not in paths]
    prior_static = material_gate.canonical_json(prior)
    if (len(static_raw), hashlib.sha256(static_raw).hexdigest()) == (81246, "bbb87dc9fe8a2a01f1bb2fa483c0e729dae876d5dbc179afe6445fabd701500b"):
        need((len(prior_static), hashlib.sha256(prior_static).hexdigest()) ==
             (80267, "aabf5f1cb7c45d4e957a6927517893bdd94d12c35e12f82ee63481a354c7967d"))
    material_gate.decode_static(prior_static)
    bodies = dict(obs["bodies"])
    for path in paths:
        del bodies[path]
    need(gate.root_observed(bodies, gate.PROJECTION_ROOT_PIN))
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    for path in paths:
        del rows[path]
    directory = "tests/clean_generation"
    need(rows[directory][1] == "tree" and not any(p.startswith(directory + "/") for p in rows))
    del rows[directory]
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + role + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, role, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding V20 projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    return prior_static, prior_obs


def clean_current_controls(gate, raw, static_raw, obs, material_gate):
    """Standalone material is not a configured root target in any root profile."""
    def refused(call):
        try:
            call()
        except ValueError:
            return
        raise AssertionError("independent clean directed fixture admitted")
    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = {path: role for path, role in material_gate.CLEAN_GENERATION_ADDITIONS}
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (535, 503, 261, 242, 20, 166, 107, 158, 103))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 103)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 99)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 97))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 242
             and result["source_material_roles"] == 535)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            if kind == "cmake":
                need(path in {row[0] for row in selected["cmakeCensus"]} and path not in result["dispositions"])
            else:
                need(result["dispositions"][path] ==
                     ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing", "extra", "wrong"):
        changed = json.loads(static_raw)
        rows = changed["configuration"]["clean_generation_additions"]
        if change == "missing":
            rows.clear()
        elif change == "extra":
            rows.append(["src/foreign.cpp", "potential-TU"])
        else:
            rows[0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
    print("CLANG_FS_CLEAN_CURRENT_PURE state=PASS material=535 conventional=503 "
          "profiles=3 new_tu=2 unconfigured new_headers=2 dependency_unassessed standalone_cmake=1 refused=23 configure=NO analysis=NO")
    return doc


def combined_v22_current_controls(gate, raw, static_raw, obs, material_gate):
    """Paired standalone recovery/range authority; not a new configured root target."""
    def refused(call):
        try:
            call()
        except ValueError:
            return
        raise AssertionError("independent paired recovery/range directed fixture admitted")
    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = {path: role for path, role in (*material_gate.CLEAN_RECOVERY_ADDITIONS,
                                           *material_gate.CLEAN_CFAPI_RANGE_ADDITIONS)}
    keys = ("clean_recovery_additions", "clean_cfapi_range_additions")
    need(len(paths) == 4 and len(set(paths)) == 4)
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (539, 507, 263, 244, 20, 166, 107, 158, 105))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        # A partial recovery-only intermediate is never selected authority.
        bad = copy.deepcopy(doc)
        bad["counts"].update(material=537, sourceRoles=505, potentialTU=262,
                             headers=243, notConfiguredTU=104)
        refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 105)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 101)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 99))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 244
             and result["source_material_roles"] == 539)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for key in keys:
        for change in ("missing-key", "empty", "extra", "wrong"):
            changed = json.loads(static_raw)
            config = changed["configuration"]
            if change == "missing-key":
                del config[key]
            elif change == "empty":
                config[key].clear()
            elif change == "extra":
                config[key].append(["src/foreign.cpp", "potential-TU"])
            else:
                config[key][0][1] = "potential-TU"
            bad = material_gate.canonical_json(changed)
            refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
            # The independent profile authority itself must reject either missing
            # key and either nonexact pair, not rely on the material gate alone.
            if change in ("missing-key", "wrong"):
                refused(lambda changed=changed: gate.clean_v22_authority(changed))
    changed = json.loads(static_raw)
    for key in keys:
        del changed["configuration"][key]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    print("CLANG_FS_CLEAN_RECOVERY_RANGE_CURRENT_PURE state=PASS material=539 conventional=507 "
          "profiles=3 new_tu=2 unconfigured new_headers=2 dependency_unassessed paired=YES refused=33 configure=NO analysis=NO")
    return doc


def cold_ticket_v23_current_controls(gate, raw, static_raw, obs, material_gate):
    """Paired standalone cold reopen/ticket authority; not a new configured root target."""
    def refused(call):
        try:
            call()
        except ValueError:
            return
        raise AssertionError("independent paired cold/ticket directed fixture admitted")
    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = {path: role for path, role in (*material_gate.CLEAN_COLD_REOPEN_ADDITIONS,
                                           *material_gate.CLEAN_COLD_TICKET_ADDITIONS)}
    keys = ("clean_cold_reopen_additions", "clean_cold_ticket_additions")
    need(len(paths) == 5 and len(set(paths)) == 5)
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (544, 512, 265, 247, 20, 166, 107, 158, 107))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        # Neither cold-only nor ticket-only intermediate is selected authority.
        for geometry in ((542, 510, 264, 246, 106), (541, 509, 264, 245, 106)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 107)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 103)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 101))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 247
             and result["source_material_roles"] == 544)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for key in keys:
        for change in ("missing-key", "empty", "extra", "wrong"):
            changed = json.loads(static_raw)
            config = changed["configuration"]
            if change == "missing-key":
                del config[key]
            elif change == "empty":
                config[key].clear()
            elif change == "extra":
                config[key].append(["src/foreign.cpp", "potential-TU"])
            else:
                config[key][0][1] = "potential-TU"
            bad = material_gate.canonical_json(changed)
            refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
            # The independent profile authority itself must reject either missing
            # key and either nonexact pair, not rely on the material gate alone.
            if change in ("missing-key", "wrong"):
                refused(lambda changed=changed: gate.clean_v23_authority(changed))
    changed = json.loads(static_raw)
    for key in keys:
        del changed["configuration"][key]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    print("CLANG_FS_CLEAN_COLD_TICKET_CURRENT_PURE state=PASS material=544 conventional=512 "
          "profiles=3 new_tu=2 unconfigured new_headers=3 dependency_unassessed paired=YES refused=37 configure=NO analysis=NO")
    return doc



def combined_native_v24_current_controls(gate, raw, static_raw, obs, material_gate):
    """Combined standalone native transport/vault/request ledger authority; no new root target."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent combined native transport, vault and request ledger directed fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = {path: role for path, role in (*material_gate.CLEAN_NATIVE_TRANSPORT_ADDITIONS,
                                           *material_gate.CLEAN_NATIVE_VAULT_ADDITIONS,
                                           *material_gate.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS)}
    keys = ("clean_native_transport_additions", "clean_native_vault_additions",
            "clean_cfapi_request_ledger_additions")
    need(len(paths) == 10 and sum(kind == "potential-TU" for kind in paths.values()) == 7
         and sum(kind == "header" for kind in paths.values()) == 3)
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (554, 522, 272, 250, 20, 166, 107, 158, 114))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        # All six nonempty proper group subsets are not selected authority.
        for geometry in ((549, 517, 269, 248, 111), (547, 515, 267, 248, 109),
                         (546, 514, 266, 248, 108), (552, 520, 271, 249, 113),
                         (551, 519, 270, 249, 112), (549, 517, 268, 249, 110)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 114)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 110)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 108))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 250
             and result["source_material_roles"] == 554)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for key in keys:
        for change in ("missing-key", "empty", "extra", "wrong"):
            changed = json.loads(static_raw)
            config = changed["configuration"]
            if change == "missing-key":
                del config[key]
            elif change == "empty":
                config[key].clear()
            elif change == "extra":
                config[key].append(["src/foreign.cpp", "potential-TU"])
            else:
                config[key][0][1] = "header" if config[key][0][1] == "potential-TU" else "potential-TU"
            bad = material_gate.canonical_json(changed)
            refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
            refused(lambda changed=changed: gate.clean_v24_authority(changed))
    # Single-group removals were tested above. Remove each pair and all three.
    for mask in (3, 5, 6, 7):
        changed = json.loads(static_raw)
        for index, key in enumerate(keys):
            if mask & (1 << index):
                del changed["configuration"][key]
        refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
        if mask != 7:
            refused(lambda changed=changed: gate.clean_v24_authority(changed))
        else:
            need(gate.clean_v24_authority(changed) == ())
    need(refusal_count == 73)
    print("CLANG_FS_CLEAN_NATIVE_V24_CURRENT_PURE state=PASS material=554 conventional=522 "
          "profiles=3 new_tu=7 unconfigured new_headers=3 dependency_unassessed combined=YES refused=73 configure=NO analysis=NO")
    return doc

def store_feature_v25_current_controls(gate, raw, static_raw, obs, material_gate):
    """Independent feature policy source authority; no new root target or Store call."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent Store feature policy directed fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.STORE_FEATURE_POLICY_ADDITIONS)
    key = "store_feature_policy_additions"
    need(paths == {"include/flitz/commerce/store_feature_policy.hpp": "header",
                   "tests/store_feature_policy_tests.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (556, 524, 273, 251, 20, 166, 107, 158, 115))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((555, 523, 272, 251, 114), (555, 523, 273, 250, 115)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 115)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 111)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 109))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 251
             and result["source_material_roles"] == 556)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change == "missing-key":
            need(gate.store_feature_policy_authority(changed) == ())
        else:
            refused(lambda changed=changed: gate.store_feature_policy_authority(changed))
    prior_keys = ("clean_native_transport_additions", "clean_native_vault_additions",
                  "clean_cfapi_request_ledger_additions")
    for missing in ((prior_keys[0],), (prior_keys[1],), (prior_keys[2],), prior_keys):
        changed = json.loads(static_raw)
        for prior_key in missing:
            del changed["configuration"][prior_key]
        refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 29)
    print("CLANG_FS_STORE_FEATURE_V25_CURRENT_PURE state=PASS material=556 conventional=524 "
          "profiles=3 new_tu=1 unconfigured new_headers=1 dependency_unassessed store=NO refused=29 configure=NO analysis=NO")
    return doc

def clean_cfapi_emit_v26_current_controls(gate, raw, static_raw, obs, material_gate):
    """Independent clean CFAPI emit source authority; no new root target or native call."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent clean CFAPI emit directed fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_CFAPI_EMIT_ADDITIONS)
    key = "clean_cfapi_emit_additions"
    need(paths == {"src/clean_cfapi_emit.hpp": "header",
                   "tests/test_clean_cfapi_emit.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (558, 526, 274, 252, 20, 166, 107, 158, 116))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((557, 525, 273, 252, 115), (557, 525, 274, 251, 116)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 116)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 112)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 110))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 252
             and result["source_material_roles"] == 558)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change == "missing-key":
            need(gate.clean_cfapi_emit_authority(changed) == ())
        else:
            refused(lambda changed=changed: gate.clean_cfapi_emit_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["store_feature_policy_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 26)
    print("CLANG_FS_CLEAN_CFAPI_EMIT_V26_CURRENT_PURE state=PASS material=558 conventional=526 "
          "profiles=3 new_tu=1 unconfigured new_headers=1 dependency_unassessed native=NO refused=26 configure=NO analysis=NO")
    return doc

def clean_persistent_vault_v27_current_controls(gate, raw, static_raw, obs, material_gate):
    """Independent clean persistent vault source authority; no new root target or native call."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent clean persistent vault directed fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS)
    key = "clean_persistent_vault_authority_additions"
    need(paths == {"src/clean_persistent_vault_authority.hpp": "header",
                   "tests/test_clean_persistent_vault_authority.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (560, 528, 275, 253, 20, 166, 107, 158, 117))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((559, 527, 274, 253, 116), (559, 527, 275, 252, 117)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 117)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 113)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 111))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 253
             and result["source_material_roles"] == 560)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change == "missing-key":
            need(gate.clean_persistent_vault_authority(changed) == ())
        else:
            refused(lambda changed=changed: gate.clean_persistent_vault_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_cfapi_emit_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 26)
    print("CLANG_FS_CLEAN_PERSISTENT_VAULT_V27_CURRENT_PURE state=PASS material=560 conventional=528 "
          "profiles=3 new_tu=1 unconfigured new_headers=1 dependency_unassessed native=NO refused=26 configure=NO analysis=NO")
    return doc

def clean_native_bridge_v28_current_controls(gate, raw, static_raw, obs, material_gate):
    """Paired maintained native continuation and portable emit claim bridge authority; no native call."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("paired clean native and claim bridge directed fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict((*material_gate.CLEAN_NATIVE_COLD_INGEST_ADDITIONS,
                  *material_gate.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS))
    keys = ("clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions")
    need(len(paths) == 8 and tuple(paths.values()).count("potential-TU") == 5
         and tuple(paths.values()).count("header") == 3)
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (568, 536, 280, 256, 20, 166, 107, 158, 122))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((567, 535, 279, 256, 121), (567, 535, 280, 255, 122)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 122)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 118)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 116))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 256
             and result["source_material_roles"] == 568)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for key in keys:
        for change in ("missing-key", "empty", "extra", "wrong"):
            changed = json.loads(static_raw)
            config = changed["configuration"]
            if change == "missing-key":
                del config[key]
            elif change == "empty":
                config[key].clear()
            elif change == "extra":
                config[key].append(["src/foreign.cpp", "potential-TU"])
            else:
                config[key][0][1] = ("header" if config[key][0][1] == "potential-TU" else "potential-TU")
            bad = material_gate.canonical_json(changed)
            refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
            refused(lambda changed=changed: gate.clean_native_bridge_authority(changed))
    changed = json.loads(static_raw)
    for key in keys:
        del changed["configuration"][key]
    need(gate.clean_native_bridge_authority(changed) == ())
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_persistent_vault_authority_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 48)
    print("CLANG_FS_CLEAN_NATIVE_BRIDGE_V28_CURRENT_PURE state=PASS material=568 conventional=536 "
          "profiles=3 new_tu=5 unconfigured new_headers=3 dependency_unassessed native=NO refused=48 configure=NO analysis=NO")
    return doc



def clean_native_capacity_v29_current_controls(gate, raw, static_raw, obs, material_gate):
    """Combined portable capacity and measured native persistent metadata material-only authority."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("combined native and capacity directed fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict((*material_gate.CLEAN_LOCAL_CAPACITY_ADDITIONS,
                  *material_gate.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS,
                  *material_gate.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS))
    keys = ("clean_local_capacity_additions", "clean_native_persistent_vault_additions",
            "clean_native_writeback_metadata_additions")
    need(len(paths) == 6 and tuple(paths.values()).count("potential-TU") == 4
         and tuple(paths.values()).count("header") == 2)
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (574, 542, 284, 258, 20, 166, 107, 158, 126))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((573, 541, 283, 258, 125), (573, 541, 284, 257, 126)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 126)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 122)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 120))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 258
             and result["source_material_roles"] == 574)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for key in keys:
        for change in ("missing-key", "empty", "extra", "wrong"):
            changed = json.loads(static_raw)
            config = changed["configuration"]
            if change == "missing-key":
                del config[key]
            elif change == "empty":
                config[key].clear()
            elif change == "extra":
                config[key].append(["src/foreign.cpp", "potential-TU"])
            else:
                config[key][0][1] = ("header" if config[key][0][1] == "potential-TU" else "potential-TU")
            bad = material_gate.canonical_json(changed)
            refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
            refused(lambda changed=changed: gate.clean_v29_authority(changed))
    changed = json.loads(static_raw)
    for key in keys:
        del changed["configuration"][key]
    need(gate.clean_v29_authority(changed) == ())
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    for mask in range(1, (1 << len(keys)) - 1):
        changed = json.loads(static_raw)
        for position, key in enumerate(keys):
            if mask & (1 << position):
                del changed["configuration"][key]
        refused(lambda changed=changed: gate.clean_v29_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_native_cold_ingest_additions"]
    del changed["configuration"]["clean_cfapi_emit_claim_bridge_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 58)
    print("CLANG_FS_CLEAN_NATIVE_CAPACITY_V29_CURRENT_PURE state=PASS material=574 conventional=542 "
          "profiles=3 new_tu=4 unconfigured new_headers=2 dependency_unassessed native=NO refused=58 configure=NO analysis=NO")
    return doc



def clean_dirty_journal_v30_current_controls(gate, raw, static_raw, obs, material_gate):
    """Independent own-tree dirty writeback journal material-only authority."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("dirty writeback journal directed fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS)
    key = "clean_dirty_writeback_journal_additions"
    need(paths == {"src/clean_dirty_writeback_journal.hpp": "header",
                   "tests/test_clean_dirty_writeback_journal.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (576, 544, 285, 259, 20, 166, 107, 158, 127))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((575, 543, 284, 259, 126), (575, 543, 285, 258, 127)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 127)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 123)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 121))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 259
             and result["source_material_roles"] == 576)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]} and
                 result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v30_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            config[key][0][1] = ("header" if config[key][0][1] == "potential-TU" else "potential-TU")
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v30_authority(changed))
    changed = json.loads(static_raw)
    for prior in ("clean_local_capacity_additions", "clean_native_persistent_vault_additions",
                  "clean_native_writeback_metadata_additions"):
        del changed["configuration"][prior]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 26)
    print("CLANG_FS_CLEAN_DIRTY_JOURNAL_V30_CURRENT_PURE state=PASS material=576 conventional=544 "
          "profiles=3 new_tu=1 unconfigured new_headers=1 dependency_unassessed native=NO refused=26 configure=NO analysis=NO")
    return doc


def clean_product_seed_v31_current_controls(gate, raw, static_raw, obs, material_gate):
    """Independent clean static-core and separate standalone root, material-only in L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent clean product source fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_SEED_ADDITIONS)
    key = "clean_product_seed_additions"
    need(paths == {"clean_product/CMakeLists.txt": "cmake",
                   "src/clean_file_core.cpp": "potential-TU", "src/clean_file_core.hpp": "header",
                   "src/clean_file_dev_linux.cpp": "potential-TU",
                   "tests/test_clean_file_core.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (581, 548, 288, 260, 21, 166, 107, 158, 130))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((580, 548, 288, 260, 20, 130),
                         (580, 547, 287, 260, 21, 129),
                         (580, 547, 288, 259, 21, 130)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 130)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 126)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 124))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 260
             and result["source_material_roles"] == 581)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            if kind == "cmake":
                need(path in {row[0] for row in selected["cmakeCensus"]} and path not in result["dispositions"])
            else:
                need(result["dispositions"][path] ==
                     ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v31_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "cmake")
            config[key][0][1] = "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v31_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_dirty_writeback_journal_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 34)
    print("CLANG_FS_CLEAN_PRODUCT_SEED_V31_CURRENT_PURE state=PASS material=581 conventional=548 "
          "profiles=3 new_tu=3 unconfigured new_headers=1 dependency_unassessed new_cmake=1 "
          "independent_root=YES compile=NO native=NO refused=34 configure=NO analysis=NO")
    return doc



def bounded_research_v32_current_controls(gate, raw, static_raw, obs, material_gate):
    """Seven independent bounded research sources; material-only in L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent bounded compression research fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS)
    key = "clean_bounded_compression_research_additions"
    need(paths == {"src/clean_pair_residual_research.hpp": "header", "src/clean_shift_edit_envelope.hpp": "header", "src/clean_shift_edit_research.hpp": "header", "tests/clean_shift_edit_research_oracle.hpp": "header", "tests/test_clean_pair_residual_research.cpp": "potential-TU", "tests/test_clean_shift_edit_envelope.cpp": "potential-TU", "tests/test_clean_shift_edit_research.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (588, 555, 291, 264, 21, 166, 107, 158, 133))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((587, 555, 291, 264, 20, 133),
                         (587, 554, 290, 264, 21, 132),
                         (587, 554, 291, 263, 21, 133)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 133)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 129)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 127))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 264
             and result["source_material_roles"] == 588)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v32_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v32_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_product_seed_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 38)
    print("CLANG_FS_BOUNDED_RESEARCH_V32_CURRENT_PURE state=PASS material=588 conventional=555 "
          "profiles=3 new_tu=3 unconfigured new_headers=4 dependency_unassessed new_cmake=0 "
          "research_only=YES compile=NO native=NO refused=38 configure=NO analysis=NO")
    return doc


def committed_snapshot_v33_current_controls(gate, raw, static_raw, obs, material_gate):
    """Two independent committed read-only snapshot sources; material-only in L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent committed read-only snapshot fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS)
    key = "clean_committed_readonly_snapshot_additions"
    need(paths == {"src/clean_committed_readonly_snapshot.hpp": "header", "tests/test_clean_committed_readonly_snapshot.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (590, 557, 292, 265, 21, 166, 107, 158, 134))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((589, 557, 292, 265, 20, 134),
                         (589, 556, 291, 265, 21, 133),
                         (589, 556, 292, 264, 21, 134)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 134)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 130)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 128))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 265
             and result["source_material_roles"] == 590)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v33_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v33_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_bounded_compression_research_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 28)
    print("CLANG_FS_COMMITTED_SNAPSHOT_V33_CURRENT_PURE state=PASS material=590 conventional=557 "
          "profiles=3 new_tu=1 unconfigured new_headers=1 dependency_unassessed new_cmake=0 "
          "research_only=YES compile=NO native=NO refused=28 configure=NO analysis=NO")
    return doc


def native_snapshot_regression_v34_current_controls(gate, raw, static_raw, obs, material_gate):
    """Two independent native snapshot regression sources; material-only in L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent native snapshot regression fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS)
    key = "clean_native_snapshot_regression_additions"
    need(paths == {"src/clean_native_committed_snapshot.hpp": "header", "src/clean_snapshot_journal_token.hpp": "header"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (592, 559, 292, 267, 21, 166, 107, 158, 134))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((591, 559, 292, 267, 20, 134),
                         (591, 558, 291, 267, 21, 133),
                         (591, 558, 292, 266, 21, 134)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 134)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 130)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 128))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 267
             and result["source_material_roles"] == 592)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v34_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v34_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_committed_readonly_snapshot_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 28)
    print("CLANG_FS_NATIVE_SNAPSHOT_REGRESSION_V34_CURRENT_PURE state=PASS material=592 conventional=559 "
          "profiles=3 new_tu=0 unconfigured=134 new_headers=2 dependency_unassessed new_cmake=0 "
          "research_only=YES compile=NO native=NO refused=28 configure=NO analysis=NO")
    return doc


def native_cancel_model_v35_current_controls(gate, raw, static_raw, obs, material_gate):
    """Two independent portable native cancel model sources; material-only in L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent portable native cancel model fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS)
    key = "clean_native_cancel_model_additions"
    need(paths == {"src/clean_native_cancel_model.hpp": "header", "tests/test_clean_native_cancel_model.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (594, 561, 293, 268, 21, 166, 107, 158, 135))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((593, 561, 293, 268, 20, 135),
                         (593, 560, 292, 268, 21, 134),
                         (593, 560, 293, 267, 21, 135)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 135)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 131)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 129))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 268
             and result["source_material_roles"] == 594)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v35_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v35_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_native_snapshot_regression_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 28)
    print("CLANG_FS_NATIVE_CANCEL_MODEL_V35_CURRENT_PURE state=PASS material=594 conventional=561 "
          "profiles=3 new_tu=1 unconfigured=135 new_headers=1 dependency_unassessed new_cmake=0 "
          "research_only=YES compile=NO native=NO refused=28 configure=NO analysis=NO")
    return doc


def native_snapshot_combined_v36_current_controls(gate, raw, static_raw, obs, material_gate):
    """Two independent native snapshot combined sources; material-only in L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent native snapshot combined fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS)
    key = "clean_native_snapshot_combined_additions"
    need(paths == {"tests/test_clean_native_committed_snapshot.cpp": "potential-TU", "tests/test_clean_native_snapshot_journal_producer.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (596, 563, 295, 268, 21, 166, 107, 158, 137))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((595, 563, 295, 268, 20, 137),
                         (595, 562, 294, 268, 21, 136),
                         (595, 562, 295, 267, 21, 137)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 137)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 133)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 131))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 268
             and result["source_material_roles"] == 596)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v36_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "potential-TU")
            config[key][0][1] = "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v36_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_native_cancel_model_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 28)
    print("CLANG_FS_NATIVE_SNAPSHOT_COMBINED_V36_CURRENT_PURE state=PASS material=596 conventional=563 "
          "profiles=3 new_tu=2 unconfigured=137 new_headers=0 dependency_unassessed new_cmake=0 "
          "research_only=YES compile=NO native=NO refused=28 configure=NO analysis=NO")
    return doc




def store_provider_owner_v37_current_controls(gate, raw, static_raw, obs, material_gate):
    """Two independent Store provider owner sources; material-only in L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent Store provider owner fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS)
    key = "clean_store_provider_owner_additions"
    need(paths == {"include/flitz/commerce/store_provider_owner_model.hpp": "header", "tests/store_provider_owner_model_tests.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (598, 565, 296, 269, 21, 166, 107, 158, 138))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((597, 565, 296, 269, 20, 138),
                         (597, 564, 295, 269, 21, 137),
                         (597, 564, 296, 268, 21, 138)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 138)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 134)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 132))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 269
             and result["source_material_roles"] == 598)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v37_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v37_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_native_snapshot_combined_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 28)
    print("CLANG_FS_STORE_PROVIDER_OWNER_V37_CURRENT_PURE state=PASS material=598 conventional=565 "
          "profiles=3 new_tu=1 unconfigured=138 new_headers=1 dependency_unassessed new_cmake=0 "
          "standalone_only=YES compile=NO native=NO refused=28 configure=NO analysis=NO")
    return doc


def native_caller_token_metadata_v38_current_controls(gate, raw, static_raw, obs, material_gate):
    """One independent native caller token metadata source; material-only in L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent native caller token metadata fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS)
    key = "clean_native_caller_token_metadata_additions"
    need(paths == {"tests/test_cfapi_caller_token_metadata.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (599, 566, 297, 269, 21, 166, 107, 158, 139))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((598, 566, 297, 269, 20, 139),
                         (598, 565, 296, 269, 21, 139),
                         (599, 566, 297, 268, 21, 139)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 139)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 135)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 133))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 269
             and result["source_material_roles"] == 599)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v38_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "potential-TU")
            config[key][0][1] = "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v38_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_store_provider_owner_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 26)
    print("CLANG_FS_NATIVE_CALLER_TOKEN_METADATA_V38_CURRENT_PURE state=PASS material=599 conventional=566 "
          "profiles=3 new_tu=1 unconfigured=139 new_headers=0 dependency_unassessed new_cmake=0 "
          "standalone_only=YES compile=NO native=NO refused=26 configure=NO analysis=NO")
    return doc


def clean_product_windows_cli_v39_current_controls(gate, raw, static_raw, obs, material_gate):
    """One independent original clean Windows product CLI source; material-only in default L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent clean Windows product CLI fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS)
    key = "clean_product_windows_cli_additions"
    need(paths == {"clean_product/windows_file_cli.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (600, 567, 298, 269, 21, 166, 107, 158, 140))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((599, 567, 298, 269, 20, 140),
                         (599, 566, 297, 269, 21, 140),
                         (600, 567, 298, 268, 21, 140)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 140)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 136)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 134))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 269
             and result["source_material_roles"] == 600)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v39_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "potential-TU")
            config[key][0][1] = "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v39_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_native_caller_token_metadata_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 26)
    print("CLANG_FS_CLEAN_PRODUCT_WINDOWS_CLI_V39_CURRENT_PURE state=PASS material=600 conventional=567 "
          "profiles=3 new_tu=1 unconfigured=140 new_headers=0 dependency_unassessed new_cmake=0 "
          "standalone_only=YES compile=NO native=NO refused=26 configure=NO analysis=NO")
    return doc


def native_cancel_fixture_v40_current_controls(gate, raw, static_raw, obs, material_gate):
    """Four original cancellation fixture protocol/Win32 sources; material-only in default L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent native cancellation fixture admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS)
    key = "clean_native_cancel_fixture_additions"
    need(paths == {"src/clean_native_cancel_fixture_protocol.hpp": "header",
                   "src/clean_native_cancel_fixture_win32.hpp": "header",
                   "tests/test_clean_native_cancel_fixture_protocol.cpp": "potential-TU",
                   "tests/test_clean_native_cancel_fixture_win32.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (604, 571, 300, 271, 21, 166, 107, 158, 142))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((603, 571, 300, 271, 20, 142),
                         (600, 567, 298, 269, 21, 142),
                         (604, 571, 300, 270, 21, 142)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 142)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 138)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 136))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 271
             and result["source_material_roles"] == 604)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v40_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v40_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_product_windows_cli_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 32)
    print("CLANG_FS_CLEAN_NATIVE_CANCEL_FIXTURE_V40_CURRENT_PURE state=PASS material=604 conventional=571 "
          "profiles=3 new_tu=2 unconfigured=142 new_headers=2 dependency_unassessed new_cmake=0 "
          "standalone_only=YES compile=NO native=NO refused=32 configure=NO analysis=NO")
    return doc


def p1_runtime_models_v41_current_controls(gate, raw, static_raw, obs, material_gate):
    """Four original runtime ownership/directory roster model sources; material-only in default L0."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 runtime model admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS)
    key = "clean_product_p1_runtime_models_additions"
    need(paths == {"clean_product/directory_roster_model.hpp": "header",
                   "clean_product/directory_roster_model_tests.cpp": "potential-TU",
                   "clean_product/p1_fixed18_owner_model.hpp": "header",
                   "clean_product/p1_fixed18_owner_model_tests.cpp": "potential-TU"})
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (608, 575, 302, 273, 21, 166, 107, 158, 144))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((607, 575, 302, 273, 20, 144),
                         (604, 571, 300, 271, 21, 144),
                         (608, 575, 302, 272, 21, 144)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 144)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 140)),
            ("receipts", gate.derive_receipt_extended_current_policy,
             gate.verify_receipt_extended_current_configured, (172, 113, 164, 138))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 273
             and result["source_material_roles"] == 608)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v41_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v41_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_native_cancel_fixture_additions"]
    refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 32)
    print("CLANG_FS_CLEAN_PRODUCT_P1_RUNTIME_MODELS_V41_CURRENT_PURE state=PASS material=608 conventional=575 "
          "profiles=3 new_tu=2 unconfigured=144 new_headers=2 dependency_unassessed new_cmake=0 "
          "standalone_only=YES compile=NO native=NO refused=32 configure=NO analysis=NO")
    return doc


def common_cpu_block_v42_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact common V1 standalone source-only cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent common CPU block admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_COMMON_CPU_BLOCK_ADDITIONS)
    key = "clean_common_cpu_block_additions"
    need(paths == {
        "research/common_cpu_block/CMakeLists.txt": "cmake",
        "research/common_cpu_block/block_codec_v1.cpp": "potential-TU",
        "research/common_cpu_block/block_codec_v1.hpp": "header",
        "research/common_cpu_block/block_codec_v1_fast_nomatch.hpp": "header",
        "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp": "potential-TU",
        "research/common_cpu_block/block_codec_v1_public_consumer.cpp": "potential-TU",
        "research/common_cpu_block/block_codec_v1_test_fixtures.hpp": "header",
        "research/common_cpu_block/block_codec_v1_tests.cpp": "potential-TU",
        "research/common_cpu_block/block_codec_v1_wire.hpp": "header",
        "research/decimal_lane/adaptive_context/adaptive_context_frame.hpp": "header",
        "research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp": "header",
        "research/decimal_lane/adaptive_context/adaptive_context_reference.hpp": "header",
        "research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp": "header",
        "research/decimal_lane/context_rank/context_rank_frame.hpp": "header",
        "research/decimal_lane/context_rank/context_rank_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/context_rank_oracle.hpp": "header",
        "research/decimal_lane/context_rank/context_rank_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_jl_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_jl_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_jl_types.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_literal_frame.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_residual_frame.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_residual_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_tail_frame.hpp": "header",
        "research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_jt_oracle.hpp": "header",
        "research/decimal_lane/context_rank/cr_jt_reference.hpp": "header",
        "research/decimal_lane/context_rank/cr_jt_types.hpp": "header",
        "research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp": "header",
        "research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp": "header",
        "research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp": "header",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (646, 612, 306, 306, 22, 166, 107, 158, 148))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    cmake = obs["bodies"]["research/common_cpu_block/CMakeLists.txt"]
    frame = b"blob " + str(len(cmake)).encode("ascii") + b"\0" + cmake
    need((len(cmake), hashlib.sha256(cmake).hexdigest(),
          material_gate.native("blob", cmake), hashlib.sha256(frame).hexdigest()) ==
         (16597, "16a7dfa9fb812b27cc612aab73bada1b3130e259b350542205776642c3be1ee9",
          "8c3ec8e040755ab4e692b1a08b5c45e7e337377c", "8f19ebb11ae4b4f41594bc93f696e1b2a0983ab1ec464c733630d5bd0f102c74"))
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((645, 612, 306, 306, 22, 148),
                         (608, 571, 300, 271, 21, 148),
                         (646, 612, 306, 305, 22, 148)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 148)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 144)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 142))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 306
             and result["source_material_roles"] == 646)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            if kind == "cmake":
                need(path not in result["dispositions"])
            else:
                need(result["dispositions"][path] ==
                     ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v42_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "cmake")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v42_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_product_p1_runtime_models_additions"]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 100)
    print("CLANG_FS_CLEAN_COMMON_CPU_BLOCK_V42_CURRENT_PURE state=PASS material=646 conventional=612 "
          "profiles=3 new_tu=4 unconfigured=148 new_headers=33 dependency_unassessed new_cmake=1 "
          "standalone_only=YES compile=NO native=NO refused=100 configure=NO analysis=NO")
    return doc


def fixed16_grouping_v43_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact fixed16 standalone source-only cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent FS fixed16 grouping admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_FS_FIXED16_GROUPING_ADDITIONS)
    key = "clean_fs_fixed16_grouping_additions"
    need(paths == {
        "research/fs_page_grouping/CMakeLists.txt": "cmake",
        "research/fs_page_grouping/fixed16_grouping_r0.hpp": "header",
        "research/fs_page_grouping/fixed16_grouping_r0_tests.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (649, 614, 307, 307, 23, 166, 107, 158, 149))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    cmake = obs["bodies"]["research/fs_page_grouping/CMakeLists.txt"]
    frame = b"blob " + str(len(cmake)).encode("ascii") + b"\0" + cmake
    need((len(cmake), hashlib.sha256(cmake).hexdigest(),
          material_gate.native("blob", cmake), hashlib.sha256(frame).hexdigest()) ==
         (11693, "6580f1ed4111c7ce720431d017ffa4a75bca9f3b77cc847d5f2cc1e8086b9a8e",
          "902145f669c1d30a173bf5d0d6e9cdfa7d64df82", "5d17144ca6fb7ae0b0721f8f17b011b6c991210917a8b875bb139b17c5e40078"))
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((648, 614, 307, 307, 23, 149),
                         (646, 612, 306, 306, 22, 149),
                         (649, 614, 307, 306, 23, 149)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 149)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 145)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 143))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 307
             and result["source_material_roles"] == 649)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            if kind == "cmake":
                need(path not in result["dispositions"])
            else:
                need(result["dispositions"][path] ==
                     ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v43_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "cmake")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v43_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_common_cpu_block_additions"]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 30)
    print("CLANG_FS_CLEAN_FIXED16_GROUPING_V43_CURRENT_PURE state=PASS material=649 conventional=614 "
          "profiles=3 new_tu=1 unconfigured=149 new_headers=1 dependency_unassessed new_cmake=1 "
          "standalone_only=YES compile=NO native=NO refused=30 configure=NO analysis=NO")
    return doc


def ready_go_test_v44_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact READY/GO test-only source cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 READY/GO test-only source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS)
    key = "clean_product_p1_ready_go_test_additions"
    need(paths == {
        "clean_product/p1_ready_go_fixture_paths.hpp": "header",
        "clean_product/p1_ready_go_fixture_paths_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_native_token.hpp": "header",
        "clean_product/windows_file_cli_ready_go_test.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (653, 618, 309, 309, 23, 166, 107, 158, 151))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((652, 618, 309, 309, 23, 151),
                         (649, 614, 307, 307, 23, 151),
                         (653, 618, 309, 308, 23, 151)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 151)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 147)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 145))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 309
             and result["source_material_roles"] == 653)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v44_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v44_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_fs_fixed16_grouping_additions"]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 32)
    print("CLANG_FS_CLEAN_P1_READY_GO_TEST_V44_CURRENT_PURE state=PASS material=653 conventional=618 "
          "profiles=3 new_tu=2 unconfigured=151 new_headers=2 dependency_unassessed new_cmake=0 "
          "test_only=YES compile=NO native=NO refused=32 configure=NO analysis=NO")
    return doc



def parent_capture_v45_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact parent/capture compile-only source cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 parent/capture compile-only source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS)
    key = "clean_product_p1_parent_capture_compile_additions"
    need(paths == {
        "clean_product/p1_ready_go_capture_lifecycle.hpp": "header",
        "clean_product/p1_ready_go_capture_lifecycle_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_capture_pipe_shape.hpp": "header",
        "clean_product/p1_ready_go_capture_pipe_shape_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_parent_contract.hpp": "header",
        "clean_product/p1_ready_go_parent_contract_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_parent_native_capture.hpp": "header",
        "clean_product/p1_ready_go_parent_native_capture_compile_only.cpp": "potential-TU",
        "clean_product/p1_ready_go_parent_native_launch.hpp": "header",
        "clean_product/p1_ready_go_parent_native_launch_compile_only.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (663, 628, 314, 314, 23, 166, 107, 158, 156))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((662, 628, 314, 314, 23, 156),
                         (653, 618, 309, 309, 23, 156),
                         (663, 628, 314, 313, 23, 156)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 156)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 152)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 150))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 314
             and result["source_material_roles"] == 663)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v45_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v45_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_product_p1_ready_go_test_additions"]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 44)
    print("CLANG_FS_CLEAN_P1_PARENT_CAPTURE_COMPILE_V45_CURRENT_PURE state=PASS material=663 conventional=628 "
          "profiles=3 new_tu=5 unconfigured=156 new_headers=5 dependency_unassessed new_cmake=0 "
          "test_only=YES compile=NO native=NO refused=44 configure=NO analysis=NO")
    return doc



def clean_file_ui_v46_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact clean file UI fixture source cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 clean file UI fixture source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS)
    key = "clean_product_p1_clean_file_ui_fixture_additions"
    need(paths == {
        "clean_product/p1_clean_file_ui_presenter.hpp": "header",
        "clean_product/p1_clean_file_ui_presenter_tests.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (665, 630, 315, 315, 23, 166, 107, 158, 157))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((664, 630, 315, 315, 23, 157),
                         (663, 628, 314, 314, 23, 157),
                         (665, 630, 315, 314, 23, 157)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 157)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 153)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 151))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 315
             and result["source_material_roles"] == 665)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v46_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v46_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_product_p1_parent_capture_compile_additions"]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 28)
    print("CLANG_FS_CLEAN_P1_CLEAN_FILE_UI_FIXTURE_V46_CURRENT_PURE state=PASS material=665 conventional=630 "
          "profiles=3 new_tu=1 unconfigured=157 new_headers=1 dependency_unassessed new_cmake=0 "
          "test_only=YES standalone_cmake_body=CHANGED compile=NO native=NO refused=28 configure=NO analysis=NO")
    return doc



def clean_file_ui_receipt_bridge_v47_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact clean file UI receipt bridge source cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 clean file UI receipt bridge source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS)
    key = "clean_product_p1_clean_file_ui_receipt_bridge_additions"
    need(paths == {
        "clean_product/p1_clean_file_ui_cli_receipt.hpp": "header",
        "clean_product/p1_clean_file_ui_cli_receipt_tests.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (667, 632, 316, 316, 23, 166, 107, 158, 158))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((666, 632, 316, 316, 23, 158),
                         (665, 630, 315, 315, 23, 158),
                         (667, 632, 316, 315, 23, 158)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 158)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 154)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 152))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 316
             and result["source_material_roles"] == 667)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v47_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v47_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_product_p1_clean_file_ui_fixture_additions"]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 28)
    print("CLANG_FS_CLEAN_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_V47_CURRENT_PURE state=PASS material=667 conventional=632 "
          "profiles=3 new_tu=1 unconfigured=158 new_headers=1 dependency_unassessed new_cmake=0 "
          "test_only=YES standalone_cmake_body=CHANGED compile=NO native=NO refused=28 configure=NO analysis=NO")
    return doc



def fixed16_cow_reuse_v48_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact fixed16 COW reuse source cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent fixed16 COW reuse source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS)
    key = "clean_fs_fixed16_cow_reuse_additions"
    need(paths == {
        "research/fs_page_grouping/fixed16_cow_reuse_r0.hpp": "header",
        "research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (669, 634, 317, 317, 23, 166, 107, 158, 159))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((668, 634, 317, 317, 23, 159),
                         (667, 632, 316, 316, 23, 159),
                         (669, 634, 317, 316, 23, 159)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 159)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 155)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 153))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 317
             and result["source_material_roles"] == 669)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v48_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v48_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_product_p1_clean_file_ui_receipt_bridge_additions"]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 28)
    print("CLANG_FS_CLEAN_FIXED16_COW_REUSE_V48_CURRENT_PURE state=PASS material=669 conventional=634 "
          "profiles=3 new_tu=1 unconfigured=159 new_headers=1 dependency_unassessed new_cmake=0 "
          "test_only=YES standalone_cmake_body=CHANGED compile=NO native=NO refused=28 configure=NO analysis=NO")
    return doc



def borrow_no_child_v49_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact P1 borrow-aware no-child source cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 borrow-aware no-child source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS)
    key = "clean_product_p1_borrow_no_child_additions"
    need(paths == {
        "clean_product/p1_ready_go_borrow_aware_parent_owners.hpp": "header",
        "clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_capture_owner_join.hpp": "header",
        "clean_product/p1_ready_go_capture_owner_join_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_native_borrow_no_child_controller.hpp": "header",
        "clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp": "potential-TU",
        "clean_product/p1_ready_go_native_borrow_parent_preparation.hpp": "header",
        "clean_product/p1_ready_go_no_child_retirement.hpp": "header",
        "clean_product/p1_ready_go_no_child_retirement_tests.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (678, 643, 321, 322, 23, 166, 107, 158, 163))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((677, 643, 321, 322, 23, 163),
                         (669, 634, 317, 317, 23, 163),
                         (678, 643, 321, 321, 23, 163)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 163)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 159)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 157))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 322
             and result["source_material_roles"] == 678)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v49_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v49_authority(changed))
    changed = json.loads(static_raw)
    del changed["configuration"]["clean_fs_fixed16_cow_reuse_additions"]
    refused(lambda: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 42)
    print("CLANG_FS_CLEAN_P1_BORROW_NO_CHILD_V49_CURRENT_PURE state=PASS material=678 conventional=643 "
          "profiles=3 new_tu=4 unconfigured=163 new_headers=5 dependency_unassessed new_cmake=0 "
          "test_only=YES standalone_cmake_body=CHANGED capture_friend_only=YES compile=NO native=NO refused=42 configure=NO analysis=NO")
    return doc

def file_confirmation_v50_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact P1 independent file-confirmation source cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 independent file-confirmation source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS)
    key = "clean_product_p1_file_confirmation_additions"
    need(paths == {
        "clean_product/p1_clean_file_ui_independent_confirmation.hpp": "header",
        "clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (680, 645, 322, 323, 23, 166, 107, 158, 164))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((679, 645, 322, 323, 23, 164),
                         (678, 643, 321, 322, 23, 164),
                         (680, 645, 322, 322, 23, 164)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 164)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 160)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 158))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 323
             and result["source_material_roles"] == 680)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v50_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v50_authority(changed))
    for predecessor in ("clean_product_p1_borrow_no_child_additions",
                        "clean_product_p1_clean_file_ui_receipt_bridge_additions"):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 29)
    print("CLANG_FS_CLEAN_P1_FILE_CONFIRMATION_V50_CURRENT_PURE state=PASS material=680 conventional=645 "
          "profiles=3 new_tu=1 unconfigured=164 new_headers=1 dependency_unassessed new_cmake=0 "
          "test_only=YES standalone_cmake_body=CHANGED bridge_observer_only=YES compile=NO native=NO refused=29 configure=NO analysis=NO")
    return doc

def fake_publication_models_v51_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact P1 independent fake publication models source cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 independent fake publication models source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS)
    key = "clean_product_p1_fake_publication_models_additions"
    need(paths == {
        "clean_product/p1_clean_file_ui_fake_native_confirmation.hpp": "header",
        "clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp": "potential-TU",
        "clean_product/restore_publication_r0.hpp": "header",
        "clean_product/restore_publication_r0_tests.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (684, 649, 324, 325, 23, 166, 107, 158, 166))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((683, 649, 324, 325, 23, 166),
                         (680, 645, 322, 323, 23, 166),
                         (684, 649, 324, 324, 23, 166)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 166)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 162)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 160))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 325
             and result["source_material_roles"] == 684)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong", "duplicate"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v51_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        elif change == "duplicate":
            config[key].append(config[key][0])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v51_authority(changed))
    for predecessor in ("clean_product_p1_file_confirmation_additions",):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 34)
    print("CLANG_FS_CLEAN_P1_FAKE_PUBLICATION_MODELS_V51_CURRENT_PURE state=PASS material=684 conventional=649 "
          "profiles=3 new_tu=2 unconfigured=166 new_headers=2 dependency_unassessed new_cmake=0 "
          "test_only=YES standalone_two_options=OFF_SOURCE compile=NO native=NO refused=34 configure=NO analysis=NO")
    return doc

def cfapi_local_projection_r0_v52_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact P1 CFAPI local projection source-only cohort; root configured graph remains unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("independent P1 CFAPI local projection source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    paths = dict(material_gate.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS)
    key = "clean_product_p1_cfapi_local_projection_r0_additions"
    need(paths == {
        "clean_product/p1_cfapi_local_projection_r0_callback.hpp": "header",
        "clean_product/p1_cfapi_local_projection_r0_compile_only.cpp": "potential-TU",
        "clean_product/p1_cfapi_local_projection_r0_fixture.hpp": "header",
        "clean_product/p1_cfapi_local_projection_r0_owners.hpp": "header",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (688, 653, 325, 328, 23, 166, 107, 158, 167))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((687, 653, 325, 328, 23, 167),
                         (684, 649, 324, 325, 23, 167),
                         (688, 653, 325, 327, 23, 167)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 167)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 163)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 161))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 328
             and result["source_material_roles"] == 688)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad: verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in paths:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for change in ("missing-key", "empty", "extra", "wrong", "duplicate"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
            need(gate.clean_v52_authority(changed) == ())
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        elif change == "duplicate":
            config[key].append(config[key][0])
        else:
            need(config[key][0][1] == "header")
            config[key][0][1] = "potential-TU"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v52_authority(changed))
    for predecessor in ("clean_product_p1_fake_publication_models_additions",):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 34)
    print("CLANG_FS_CLEAN_P1_CFAPI_LOCAL_PROJECTION_R0_V52_CURRENT_PURE state=PASS material=688 conventional=653 "
          "profiles=3 new_tu=1 unconfigured=167 new_headers=3 dependency_unassessed new_cmake=0 "
          "source_only=YES cmake_unchanged=YES dormant_native=YES compile=NO native=NO refused=34 configure=NO analysis=NO")
    return doc


def gateway_entry_v57_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact tiny new17 gateway entry source; configured graph unchanged and no native invocation."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("tiny new17 gateway entry source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS)
    need(roles == {
        "clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (701, 666, 333, 333, 23, 166, 107, 158, 175))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((700, 666, 333, 333, 23, 175),
                         (700, 665, 332, 333, 23, 175),
                         (701, 666, 333, 332, 23, 175)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry, strict=True))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 175)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 171)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 169))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 333
             and result["source_material_roles"] == 701)
        for path, kind in roles.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad, verify=verify, capture=capture:
                    verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in roles:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    key = "clean_product_p1_ready_go_gateway_entry_r0_additions"
    for change in ("missing-key", "empty", "extra", "wrong", "duplicate"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        elif change == "duplicate":
            config[key].append(config[key][0])
        else:
            role = config[key][0][1]
            need(role in ("header", "potential-TU"))
            config[key][0][1] = "potential-TU" if role == "header" else "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        # An absent exact role key is valid for earlier schemas in the helper alone;
        # the material gate must refuse it in current v57.
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v57_authority(changed))
    for predecessor in ("clean_cfapi_failed_completion_r0_additions",
                        "clean_product_p1_ready_go_fixture17_gateway_r0_additions"):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(
            raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 29)
    print("CLANG_FS_CLEAN_GATEWAY_ENTRY_V57_CURRENT_PURE state=PASS material=701 conventional=666 "
          "profiles=3 new_tu=1 unconfigured=175 new_headers=0 dependency_unassessed new_cmake=0 "
          "source_only=YES independent_cmake=YES default=NO native_gateway=NO compile=NO native=NO refused=29 "
          "configure=NO analysis=NO")
    return doc


def new17_gateway_v56_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact distinct new17 gateway source; configured graph unchanged and no native invocation."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("distinct new17 gateway source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    roles = dict(material_gate.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS)
    need(roles == {
        "clean_product/p1_ready_go_fixture17_authority_r0.hpp": "header",
        "clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp": "potential-TU",
        "clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (700, 665, 332, 333, 23, 166, 107, 158, 174))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((699, 665, 332, 333, 23, 174),
                         (697, 662, 330, 332, 23, 174),
                         (700, 665, 332, 332, 23, 174)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry, strict=True))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 174)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 170)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 168))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 333
             and result["source_material_roles"] == 700)
        for path, kind in roles.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad, verify=verify, capture=capture:
                    verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in (*roles, "tests/clean_generation/CMakeLists.txt",
                 "clean_product/p1_ready_go_native_borrow_no_child_controller.hpp"):
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    key = "clean_product_p1_ready_go_fixture17_gateway_r0_additions"
    for change in ("missing-key", "empty", "extra", "wrong", "duplicate"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        elif change == "duplicate":
            config[key].append(config[key][0])
        else:
            role = config[key][0][1]
            need(role in ("header", "potential-TU"))
            config[key][0][1] = "potential-TU" if role == "header" else "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        # An absent exact role key is valid for earlier schemas in the helper alone;
        # the material gate must refuse it in current v56.
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v56_authority(changed))
    for predecessor in ("clean_cfapi_failed_completion_r0_additions",
                        "clean_product_p1_borrow_no_child_additions"):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(
            raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 37)
    print("CLANG_FS_CLEAN_NEW17_GATEWAY_V56_CURRENT_PURE state=PASS material=700 conventional=665 "
          "profiles=3 new_tu=2 unconfigured=174 new_headers=1 dependency_unassessed new_cmake=0 "
          "source_only=YES independent_cmake=YES default=NO native_gateway=NO compile=NO native=NO refused=37 "
          "configure=NO analysis=NO")
    return doc


def failed_completion_v55_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact standalone failed-completion source; configured graph unchanged and no native completion."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("standalone failed-completion source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    roles = dict(material_gate.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS)
    need(roles == {
        "src/clean_cfapi_failed_completion_r0.hpp": "header",
        "tests/test_clean_cfapi_failed_completion_r0.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (697, 662, 330, 332, 23, 166, 107, 158, 172))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((696, 662, 330, 332, 23, 172),
                         (695, 660, 329, 331, 23, 172),
                         (697, 662, 330, 331, 23, 172)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry, strict=True))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 172)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 168)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 166))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 332
             and result["source_material_roles"] == 697)
        for path, kind in roles.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad, verify=verify, capture=capture:
                    verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in (*roles, "tests/clean_generation/CMakeLists.txt"):
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    key = "clean_cfapi_failed_completion_r0_additions"
    for change in ("missing-key", "empty", "extra", "wrong", "duplicate"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        elif change == "duplicate":
            config[key].append(config[key][0])
        else:
            role = config[key][0][1]
            need(role in ("header", "potential-TU"))
            config[key][0][1] = "potential-TU" if role == "header" else "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        # An absent exact role key is valid for earlier schemas in the helper alone;
        # the material gate must refuse it in current v55.
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v55_authority(changed))
    for predecessor in ("clean_store_product_operation_policy_r0_additions",
                        "clean_cfapi_emit_claim_bridge_additions"):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(
            raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 33)
    print("CLANG_FS_CLEAN_FAILED_COMPLETION_V55_CURRENT_PURE state=PASS material=697 conventional=662 "
          "profiles=3 new_tu=1 unconfigured=172 new_headers=1 dependency_unassessed new_cmake=0 "
          "source_only=YES independent_cmake=YES default=NO native_completion=NO compile=NO native=NO refused=33 "
          "configure=NO analysis=NO")
    return doc


def product_operation_policy_v54_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact optional operation policy; configured graph unchanged and no entitlement or feature lock."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("standalone product operation policy source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    roles = dict(material_gate.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS)
    need(roles == {
        "include/flitz/commerce/store_product_operation_policy_r0.hpp": "header",
        "tests/store_product_operation_policy_r0_tests.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (695, 660, 329, 331, 23, 166, 107, 158, 171))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((694, 660, 329, 331, 23, 171),
                         (693, 658, 328, 330, 23, 171),
                         (695, 660, 329, 330, 23, 171)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry, strict=True))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 171)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 167)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 165))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 331
             and result["source_material_roles"] == 695)
        for path, kind in roles.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad, verify=verify, capture=capture:
                    verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in (*roles, "tests/commerce/CMakeLists.txt"):
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    key = "clean_store_product_operation_policy_r0_additions"
    for change in ("missing-key", "empty", "extra", "wrong", "duplicate"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        elif change == "duplicate":
            config[key].append(config[key][0])
        else:
            role = config[key][0][1]
            need(role in ("header", "potential-TU"))
            config[key][0][1] = "potential-TU" if role == "header" else "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        # An absent exact role key is valid for earlier schemas in the helper alone;
        # the material gate must refuse it in current v54.
        if change != "missing-key":
            refused(lambda changed=changed: gate.clean_v54_authority(changed))
    for predecessor in ("clean_common_cpu_paid_record_lane_v1_additions",
                        "clean_store_entitlement_adapter_r0_additions"):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(
            raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 33)
    print("CLANG_FS_CLEAN_PRODUCT_OPERATION_POLICY_V54_CURRENT_PURE state=PASS material=695 conventional=660 "
          "profiles=3 new_tu=1 unconfigured=171 new_headers=1 dependency_unassessed new_cmake=0 "
          "source_only=YES independent_cmake=YES default=NO entitlement=NO compile=NO native=NO refused=33 "
          "configure=NO analysis=NO")
    return doc


def combined_record_lane_and_store_entitlement_v53_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact two standalone cohorts; root configured graph and existing options remain unchanged."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("combined standalone record-lane and Store entitlement adapter source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    record = dict(material_gate.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS)
    entitlement = dict(material_gate.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS)
    need(record == {
        "research/common_cpu_block/owned_paid_record_lane_v1.cpp": "potential-TU",
        "research/common_cpu_block/owned_paid_record_lane_v1.hpp": "header",
        "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp": "potential-TU",
    })
    need(entitlement == {
        "include/flitz/commerce/store_entitlement_adapter_r0.hpp": "header",
        "tests/store_entitlement_adapter_r0_tests.cpp": "potential-TU",
    })
    need(not record.keys() & entitlement.keys())
    roles = {**record, **entitlement}
    paths = roles
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (693, 658, 328, 330, 23, 166, 107, 158, 170))
    need(doc["options"][gate.PROJECTION_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.PROJECTION_OPTION]
            else:
                bad["options"][gate.PROJECTION_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((692, 658, 328, 330, 23, 170),
                         (688, 653, 325, 328, 23, 170),
                         (693, 658, 328, 329, 23, 170)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry, strict=True))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 170)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 166)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 164))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.PROJECTION_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 330
             and result["source_material_roles"] == 693)
        for path, kind in paths.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.PROJECTION_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad, verify=verify, capture=capture:
                    verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in (*paths, "research/common_cpu_block/CMakeLists.txt", "tests/commerce/CMakeLists.txt"):
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    for key in ("clean_common_cpu_paid_record_lane_v1_additions", "clean_store_entitlement_adapter_r0_additions"):
        for change in ("missing-key", "empty", "extra", "wrong", "duplicate"):
            changed = json.loads(static_raw)
            config = changed["configuration"]
            if change == "missing-key":
                del config[key]
            elif change == "empty":
                config[key].clear()
            elif change == "extra":
                config[key].append(["src/foreign.cpp", "potential-TU"])
            elif change == "duplicate":
                config[key].append(config[key][0])
            else:
                role = config[key][0][1]
                need(role in ("header", "potential-TU"))
                config[key][0][1] = "potential-TU" if role == "header" else "header"
            bad = material_gate.canonical_json(changed)
            refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
            refused(lambda changed=changed: gate.clean_v53_authority(changed))
    for predecessor in ("clean_product_p1_cfapi_local_projection_r0_additions",):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(
            raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 51)
    print("CLANG_FS_CLEAN_COMBINED_RECORD_ENTITLEMENT_V53_CURRENT_PURE state=PASS material=693 conventional=658 "
          "profiles=3 new_tu=3 unconfigured=170 new_headers=2 dependency_unassessed new_cmake=0 "
          "source_only=YES independent_cmake=YES default=NO entitlement=NO compile=NO native=NO refused=51 "
          "configure=NO analysis=NO")
    return doc


GROUPED_RETENTION_ROOT_PRIOR = (
    137983, "aa3197de59d3a89a1f3beab4f9ff385cf27157990b973cedaedbadace5f8e31f",
    "4af210677000b87aa6c279b57d89654d9cae58d2",
    "a0c653e8142037a1a6ab4cab0ffdca3987f3585b852ea8942eef748b30eef68c",
)
GROUPED_RETENTION_ROOT_CURRENT = (
    138248, "01a143de52253c87f38153daa59363983d0e647e4142869627da381a910f8f28",
    "e588e261f6589d6ea6646cc5a55db5998337108f",
    "129adcd00ef9cf1e5356f81a94b3e6c2ede6a19733198edc69d71f17a457df23",
)
GROUPED_RETENTION_CMAKE_OFFSET = 43213
GROUPED_RETENTION_CMAKE_ADDITION = (
    b"  add_test(NAME bounded_native_indexed_grouped_overwrite_retain_r0\n"
    b"    COMMAND flitzfs_native_indexed_volume_tests --grouped-overwrite-retain-r0)\n"
    b"  set_tests_properties(bounded_native_indexed_grouped_overwrite_retain_r0\n"
    b"    PROPERTIES TIMEOUT 1200 RUN_SERIAL TRUE)\n"
)


def grouped_retention_root_history(current, native_row):
    """Current-only exact root CMake inverse; no configure, event or source-write authority."""
    if type(current) is not bytes or gateway_entry_workflow_pin(current) != GROUPED_RETENTION_ROOT_CURRENT:
        raise ValueError("CURRENT_ROOT_PIN")
    if type(native_row) is not tuple or native_row != ("100644", "blob", GROUPED_RETENTION_ROOT_CURRENT[2]):
        raise ValueError("CURRENT_ROOT_ROW")
    offset = GROUPED_RETENTION_CMAKE_OFFSET
    change = GROUPED_RETENTION_CMAKE_ADDITION
    need(current[offset:offset + len(change)] == change and current.count(change) == 1)
    prior = current[:offset] + current[offset + len(change):]
    need(gateway_entry_workflow_pin(prior) == GROUPED_RETENTION_ROOT_PRIOR
         and prior[:offset] + change + prior[offset:] == current)
    return prior

def grouped_retention_root_history_controls(current, prior):
    need(gateway_entry_workflow_pin(current) == GROUPED_RETENTION_ROOT_CURRENT
         and gateway_entry_workflow_pin(prior) == GROUPED_RETENTION_ROOT_PRIOR)
    offset = GROUPED_RETENTION_CMAKE_OFFSET
    change = GROUPED_RETENTION_CMAKE_ADDITION
    cases = (
        (
            'P01_exact_current',
            current,
            (
                138248,
                '01a143de52253c87f38153daa59363983d0e647e4142869627da381a910f8f28',
                'e588e261f6589d6ea6646cc5a55db5998337108f',
                '129adcd00ef9cf1e5356f81a94b3e6c2ede6a19733198edc69d71f17a457df23',
            ),
            ('100644', 'blob', 'e588e261f6589d6ea6646cc5a55db5998337108f'), 'PASS_PRIOR_RECONSTRUCTED',
        ),
        (
            'N01_prior_only',
            prior,
            (
                137983,
                'aa3197de59d3a89a1f3beab4f9ff385cf27157990b973cedaedbadace5f8e31f',
                '4af210677000b87aa6c279b57d89654d9cae58d2',
                'a0c653e8142037a1a6ab4cab0ffdca3987f3585b852ea8942eef748b30eef68c',
            ),
            ('100644', 'blob', '4af210677000b87aa6c279b57d89654d9cae58d2'), 'CURRENT_ROOT_PIN',
        ),
        (
            'N02_missing_body',
            None,
            None,
            ('100644', 'blob', 'e588e261f6589d6ea6646cc5a55db5998337108f'), 'CURRENT_ROOT_PIN',
        ),
        (
            'N03_missing_native_row',
            current,
            (
                138248,
                '01a143de52253c87f38153daa59363983d0e647e4142869627da381a910f8f28',
                'e588e261f6589d6ea6646cc5a55db5998337108f',
                '129adcd00ef9cf1e5356f81a94b3e6c2ede6a19733198edc69d71f17a457df23',
            ),
            None, 'CURRENT_ROOT_ROW',
        ),
        (
            'N04_wrong_mode',
            current,
            (
                138248,
                '01a143de52253c87f38153daa59363983d0e647e4142869627da381a910f8f28',
                'e588e261f6589d6ea6646cc5a55db5998337108f',
                '129adcd00ef9cf1e5356f81a94b3e6c2ede6a19733198edc69d71f17a457df23',
            ),
            ('100755', 'blob', 'e588e261f6589d6ea6646cc5a55db5998337108f'), 'CURRENT_ROOT_ROW',
        ),
        (
            'N05_wrong_kind',
            current,
            (
                138248,
                '01a143de52253c87f38153daa59363983d0e647e4142869627da381a910f8f28',
                'e588e261f6589d6ea6646cc5a55db5998337108f',
                '129adcd00ef9cf1e5356f81a94b3e6c2ede6a19733198edc69d71f17a457df23',
            ),
            ('100644', 'tree', 'e588e261f6589d6ea6646cc5a55db5998337108f'), 'CURRENT_ROOT_ROW',
        ),
        (
            'N06_wrong_native',
            current,
            (
                138248,
                '01a143de52253c87f38153daa59363983d0e647e4142869627da381a910f8f28',
                'e588e261f6589d6ea6646cc5a55db5998337108f',
                '129adcd00ef9cf1e5356f81a94b3e6c2ede6a19733198edc69d71f17a457df23',
            ),
            ('100644', 'blob', '4af210677000b87aa6c279b57d89654d9cae58d2'), 'CURRENT_ROOT_ROW',
        ),
        (
            'N07_changed_timeout_fresh_row',
            current[:offset] + change.replace(b'TIMEOUT 1200', b'TIMEOUT 1210') + current[offset + len(change):],
            (
                138248,
                'f5fb6e3d96b632a5da9c94842a7cb50cb18403df6c3cd074b5d29871d39f339a',
                '9464eb8f56acdd71a82f97782d0ebd23416d1c7f',
                'd4ccacd14b79ed88d796bd00b7fb5b6082a4f745cc2993b05904e00754c0a6e1',
            ),
            ('100644', 'blob', '9464eb8f56acdd71a82f97782d0ebd23416d1c7f'), 'CURRENT_ROOT_PIN',
        ),
        (
            'N08_changed_serial_fresh_row',
            current[:offset] + change.replace(b'RUN_SERIAL TRUE', b'RUN_SERIAL FALS') + current[offset + len(change):],
            (
                138248,
                '3ef68dd4095c6dec9bb990dbf50bb211bfc169af38cd01fa17aac70924a30a64',
                '59f18251a6b9fa907b7912e3313a4ea7549b33f1',
                '53b58a22b79cdf84e03f59e4554c793036cfc966ff9e60de6ff7dc01823f0e97',
            ),
            ('100644', 'blob', '59f18251a6b9fa907b7912e3313a4ea7549b33f1'), 'CURRENT_ROOT_PIN',
        ),
        (
            'N09_unrelated_byte_fresh_row',
            bytes((current[0] ^ 1,)) + current[1:],
            (
                138248,
                '59f1f0da10493b2babe86a9fea4a868adf260f81292b9e157fb0d09698a28076',
                'abcf70a95ac64543921e8ef7fc02a96f9e116453',
                '97a347745ee6531574bb68fec31bc1491359a7843d0bb4f967f183d24846420e',
            ),
            ('100644', 'blob', 'abcf70a95ac64543921e8ef7fc02a96f9e116453'), 'CURRENT_ROOT_PIN',
        ),
        (
            'N10_duplicate_insertion_fresh_row',
            current[:offset] + change + current[offset:],
            (
                138513,
                '2ff660d0d2a56ac5241c6cdaf0ebaf4b83883f95763b6a2bd4e0e7c2e149902c',
                '164d50dbc31d3185767c0af3376925e93adab27d',
                'cd22f2f987008ba1ef3f1f045800d7cf83a17b2574aa67d21fe3b8894b575051',
            ),
            ('100644', 'blob', '164d50dbc31d3185767c0af3376925e93adab27d'), 'CURRENT_ROOT_PIN',
        ),
        (
            'N11_moved_insertion_fresh_row',
            prior[:offset - 1] + change + prior[offset - 1:],
            (
                138248,
                'cc23ead34906db7012261f4c12103c2f53fe2ab6e00a95786c72f87301fdc8df',
                'f534a4fccf46dc035580160a75668520880e4404',
                '796da8d386c84befebb686a692a5a2329e1d2058d90960a54c79624270235eff',
            ),
            ('100644', 'blob', 'f534a4fccf46dc035580160a75668520880e4404'), 'CURRENT_ROOT_PIN',
        ),
    )
    positive = negative = 0
    for _name, body, expected_pin, native_row, expected_reason in cases:
        need((gateway_entry_workflow_pin(body) if body is not None else None) == expected_pin)
        try:
            restored = grouped_retention_root_history(body, native_row)
        except ValueError as error:
            need(expected_reason != "PASS_PRIOR_RECONSTRUCTED" and str(error) == expected_reason)
            negative += 1
        else:
            need(expected_reason == "PASS_PRIOR_RECONSTRUCTED" and restored == prior)
            positive += 1
    need((positive, negative) == (1, 11))
    print("CLANG_FS_GROUPED_RETENTION_ROOT_CMAKE_INVERSE_PURE state=PASS positive=1 refused=11 "
          "configure=NO event_admission=NO")

def project_grouped_retention_root_v63(gate, raw, static_raw, obs, material_gate):
    """Restore only the prior root CMake bytes for earlier material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 701)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    role = "CMakeLists.txt"
    current = bodies.get(role)
    prior = grouped_retention_root_history(current, rows.get(role))
    grouped_retention_root_history_controls(current, prior)
    bodies[role] = prior
    rows[role] = ("100644", "blob", material_gate.native("blob", prior))
    children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                for path, (mode, _, oid) in rows.items()
                if not path.rpartition("/")[0]]
    need(bool(children) and rows[role][2] == GROUPED_RETENTION_ROOT_PRIOR[2])
    tree = material_gate.canonical_tree(children)
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding grouped-retention root CMake only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(current_doc["configured"] == prior_doc["configured"] and current_doc["options"] == prior_doc["options"]
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"]
             == len(GROUPED_RETENTION_CMAKE_ADDITION)
         and all(current_doc["counts"][key] == prior_doc["counts"][key] for key in
                 ("material", "sourceRoles", "potentialTU", "headers", "cmakeRoles", "configuredRows",
                  "configuredTargets", "configuredDistinctTU", "notConfiguredTU")))
    need([row for row in current_doc["material"] if row[0] != role] ==
         [row for row in prior_doc["material"] if row[0] != role])
    return prior_obs, current_doc


GROUPED_MIXED_STATIC_PRIOR = (121894, '090ffda7b84dde7d65b344ceec674a2a66599f4779db2f11b2d035614915c8ef', '4b12fc6ca7564f16717fec6887cd732a398d63c3', '5c7b66c3d6445b8c0d4b900b20c0c52fa9b225361190173b0f9de51692b848ef')
GROUPED_MIXED_STATIC_CURRENT = (122174, '43b2e462ce30f550747933e5814118167da2f3ec2e8778f80e2157efd6aab6ba', 'e31d6859f887a4d99f505d0fd9e029fad853420d', 'c22881cc19e57b498a03a023d6d91b76a3ec2954029d831e336f42bac95ada37')
GROUPED_MIXED_TU = 'tests/test_grouped_mixed1024_continuity_r2.cpp'
GROUPED_MIXED_TU_PIN = (27992, '92f511db9be86c23e2c434ed140ee2fb7e53b7edc2b051b05a4bc3131a02cc2f', 'e7704f266fb2e5152ab3a6f31286c5ea47afa2fc', '70df4dabbbe1dadcc3daadf9d9baa12ed175f7f3e2bd3099281fd2f36ff0fbfc')
GROUPED_MIXED_HISTORY = {'CMakeLists.txt': ((138248, '01a143de52253c87f38153daa59363983d0e647e4142869627da381a910f8f28', 'e588e261f6589d6ea6646cc5a55db5998337108f', '129adcd00ef9cf1e5356f81a94b3e6c2ede6a19733198edc69d71f17a457df23'), (139114, 'b61d53b51ccd0d9e620f55feabcc779291401ee70c19a7438a1c6f3a2e34e5fe', 'f78a61968b7c2d6f73158ac75a8ff3c0e0d6b0b9', '990492422231da7956f7dbb6365dc2b1b1766664aeb21bab3303c2d14b6e2810'), ((2646, b'', b'option(FLITZFS_BUILD_GROUPED_MIXED_RESEARCH\n  "Build isolated raw-only grouped mixed workload tests (no mount)" OFF)\nif(FLITZFS_BUILD_GROUPED_MIXED_RESEARCH AND\n   (NOT FLITZFS_BUILD_TESTS OR FLITZFS_WITH_ZSTD OR FLITZFS_WITH_LZ4))\n  message(FATAL_ERROR "Grouped mixed research requires tests and both external codecs OFF")\nendif()\n'), (43810, b'', b'  if(FLITZFS_BUILD_GROUPED_MIXED_RESEARCH)\n    add_executable(flitzfs_native_grouped_mixed_tests\n      tests/test_grouped_mixed1024_continuity_r2.cpp)\n    target_include_directories(flitzfs_native_grouped_mixed_tests PRIVATE src)\n    target_link_libraries(flitzfs_native_grouped_mixed_tests PRIVATE flitzfs_core)\n    add_test(NAME bounded_native_grouped_mixed1024_r2\n      COMMAND flitzfs_native_grouped_mixed_tests)\n    set_tests_properties(bounded_native_grouped_mixed1024_r2\n      PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE)\n  endif()\n'))), 'tests/test_native_indexed_volume.cpp': ((275097, 'e9d592fdc7cc56dcf73e62e0fdc570cbfbdb26a651757b86b75fb8a5095991e4', '4e5ad00986bfc8c01615a7be5f14ed6f85aeb2cf', 'f21123b7773fcead444b9712bbd1b6db112f7468e17c79ea2870298562f26c3a'), (275626, 'f71da07be0e700db92d5e1c6ea4a2741d3387fbfea01c722b7ca796f4463ec58', 'ba9c661579cbf0979a53ba86f24a265acf18cea3', 'f9553fcd46d534896cf42a7af6b6ac26234394d3e35775e832db1025fea83ebf'), ((270055, b'    if(argc>=4 && argc<=8 && std::string_view(argv[1])=="--profile-packed-reopen-scale") {\n', b'    const bool compact_scale=argc>=2 &&\n        std::string_view(argv[1])=="--profile-packed-reopen-scale-compact";\n    if(compact_scale)require(argc==8 && std::string_view(argv[2])=="100000" &&\n        std::string_view(argv[3])=="4096" && std::string_view(argv[4])=="paged_batch" &&\n        std::string_view(argv[5])=="batched" && std::string_view(argv[6])=="permuted" &&\n        std::string_view(argv[7])=="journaled","invalid matched scale compaction profile");\n    if(compact_scale || (argc>=4 && argc<=8 &&\n        std::string_view(argv[1])=="--profile-packed-reopen-scale")) {\n'), (271971, b'', b'      options.compact=compact_scale;\n')))}


def grouped_mixed_body_history(role, current, native_row):
    """Only exact current two bodies; invert their specific spans and verify old native identity."""
    need(role in GROUPED_MIXED_HISTORY)
    old_pin, new_pin, spans = GROUPED_MIXED_HISTORY[role]
    if type(current) is not bytes or gateway_entry_workflow_pin(current) != new_pin:
        raise ValueError("CURRENT_BODY_PIN")
    if type(native_row) is not tuple or native_row != ("100644", "blob", new_pin[2]):
        raise ValueError("CURRENT_BODY_ROW")
    prior = current
    for offset, old, new in reversed(spans):
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
    need(gateway_entry_workflow_pin(prior) == old_pin)
    rebuilt = prior
    for offset, old, new in spans:
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
    need(rebuilt == current)
    return prior


def project_grouped_mixed_v63(gate, raw, static_raw, obs, material_gate):
    """Current V58 material-only observation projects exact old grouped retention V63."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14159466
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    prior = json.loads(static_raw)
    need(prior["schema"] == "flitz-fs-clang-l0-material-enrollment-v58"
         and prior["configuration"].pop('native_grouped_mixed1024_r2_additions') == [[GROUPED_MIXED_TU, "potential-TU"]])
    prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v57"
    for roster in ("material", "conventional"):
        need(sum(row[0] == GROUPED_MIXED_TU for row in prior[roster]) == 1)
        prior[roster] = [row for row in prior[roster] if row[0] != GROUPED_MIXED_TU]
    prior_static = material_gate.canonical_json(prior)
    need(gateway_entry_workflow_pin(prior_static) == GROUPED_MIXED_STATIC_PRIOR)
    material_gate.decode_static(prior_static)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    entry = bodies.pop(GROUPED_MIXED_TU)
    need(gateway_entry_workflow_pin(entry) == GROUPED_MIXED_TU_PIN
         and rows.pop(GROUPED_MIXED_TU) == ("100644", "blob", GROUPED_MIXED_TU_PIN[2]))
    refused = 0
    for role, (_, new_pin, _) in GROUPED_MIXED_HISTORY.items():
        current = bodies[role]
        old = grouped_mixed_body_history(role, current, rows[role])
        for bad, bad_row in ((old, rows[role]), (current + b"x", rows[role]), (None, rows[role]),
                             (current, None), (current, ("100755", "blob", new_pin[2])),
                             (current, ("100644", "blob", "0" * 40))):
            try:
                grouped_mixed_body_history(role, bad, bad_row)
            except ValueError:
                refused += 1
            else:
                raise AssertionError("foreign grouped mixed history admitted")
        bodies[role] = old
        rows[role] = ("100644", "blob", material_gate.native("blob", old))
    need(refused == 12)
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding grouped mixed1024 material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(prior_static, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, prior_static, prior_obs, material_gate)
    need(prior_doc["counts"]["material"] == 701
         and prior_doc["counts"]["materialBytes"] == 14130079
         and current_doc["configured"] == prior_doc["configured"]
         and {k:v for k,v in current_doc["options"].items() if k != gate.GROUPED_MIXED_OPTION}
             == prior_doc["options"]
         and current_doc["options"][gate.GROUPED_MIXED_OPTION] == "OFF")
    changed = set(GROUPED_MIXED_HISTORY) | {GROUPED_MIXED_TU}
    need([row for row in current_doc["material"] if row[0] not in changed] ==
         [row for row in prior_doc["material"] if row[0] not in changed])
    print("CLANG_FS_GROUPED_MIXED_V64_HISTORY_PURE state=PASS positive=2 refused=12 configure=NO event_admission=NO")
    return prior_static, prior_obs, current_doc


def grouped_mixed_v58_current_controls(gate, raw, static_raw, obs, material_gate):
    """Exact grouped mixed1024 R2 source; configured graph unchanged and no native invocation."""
    refusal_count = 0

    def refused(call):
        nonlocal refusal_count
        try:
            call()
        except ValueError:
            refusal_count += 1
            return
        raise AssertionError("grouped mixed1024 R2 source admitted")

    doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    roles = dict(material_gate.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS)
    need(roles == {
        "tests/test_grouped_mixed1024_continuity_r2.cpp": "potential-TU",
    })
    need(tuple(doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                                              "headers", "cmakeRoles", "configuredRows",
                                              "configuredTargets", "configuredDistinctTU",
                                              "notConfiguredTU")) == (702, 667, 334, 333, 23, 166, 107, 158, 176))
    need(doc["options"][gate.GROUPED_MIXED_OPTION] == "OFF")
    for derive in (gate.extended_policy, gate.receipt_extended_policy):
        for missing in (True, False):
            bad = copy.deepcopy(doc)
            if missing:
                del bad["options"][gate.GROUPED_MIXED_OPTION]
            else:
                bad["options"][gate.GROUPED_MIXED_OPTION] = "ON"
            refused(lambda bad=bad, derive=derive: derive(bad))
        for geometry in ((701, 667, 334, 333, 23, 176),
                         (701, 666, 333, 333, 23, 176),
                         (702, 667, 334, 332, 23, 176)):
            bad = copy.deepcopy(doc)
            bad["counts"].update(zip(("material", "sourceRoles", "potentialTU", "headers",
                                      "cmakeRoles", "notConfiguredTU"), geometry, strict=True))
            refused(lambda bad=bad, derive=derive: derive(bad))
    for mode, derive, verify, geometry in (
            ("base", gate.derive_current_policy, gate.verify_current_configured, (166, 107, 158, 176)),
            ("extended", gate.derive_extended_current_policy, gate.verify_extended_current_configured,
             (170, 111, 162, 172)),
            ("receipts", gate.derive_receipt_extended_current_policy, gate.verify_receipt_extended_current_configured,
             (172, 113, 164, 170))):
        selected = derive(raw, static_raw, obs, material_gate)
        need(selected["options"][gate.GROUPED_MIXED_OPTION] == "OFF")
        capture, cache = synthetic_capture(selected, extended=mode == "extended", receipts=mode == "receipts")
        result = verify(capture, raw, static_raw, obs, material_gate, cache)
        need(tuple(result[key] for key in ("selected_rows", "selected_targets", "selected_distinct_tu",
                                            "not_configured_tu")) == geometry
             and result["headers_dependency_coverage_unassessed"] == 333
             and result["source_material_roles"] == 702)
        for path, kind in roles.items():
            need(path not in {row[1] for row in selected["configured"]})
            need(result["dispositions"][path] ==
                 ("NOT_CONFIGURED_IN_L0" if kind == "potential-TU" else "HEADER_DEPENDENCY_COVERAGE_UNASSESSED"))
        option = (gate.GROUPED_MIXED_OPTION + ":BOOL=OFF\n").encode("ascii")
        need(cache.count(option) == 1)
        for bad in (cache.replace(option, b""), cache.replace(option, option.replace(b"OFF", b"ON"))):
            refused(lambda bad=bad, verify=verify, capture=capture:
                    verify(capture, raw, static_raw, obs, material_gate, bad))
    for path in roles:
        for missing in (True, False):
            altered = dict(obs["bodies"])
            if missing:
                del altered[path]
            else:
                altered[path] += b"synthetic extra"
            refusal = dict(obs, bodies=altered)
            refused(lambda refusal=refusal: gate.derive_current_policy(raw, static_raw, refusal, material_gate))
    key = "native_grouped_mixed1024_r2_additions"
    for change in ("missing-key", "empty", "extra", "wrong", "duplicate"):
        changed = json.loads(static_raw)
        config = changed["configuration"]
        if change == "missing-key":
            del config[key]
        elif change == "empty":
            config[key].clear()
        elif change == "extra":
            config[key].append(["src/foreign.cpp", "potential-TU"])
        elif change == "duplicate":
            config[key].append(config[key][0])
        else:
            role = config[key][0][1]
            need(role in ("header", "potential-TU"))
            config[key][0][1] = "potential-TU" if role == "header" else "header"
        bad = material_gate.canonical_json(changed)
        refused(lambda bad=bad: gate.derive_current_policy(raw, bad, obs, material_gate))
        # An absent exact role key is valid for earlier schemas in the helper alone;
        # the material gate must refuse it in current v58.
        if change != "missing-key":
            refused(lambda changed=changed: gate.native_grouped_mixed1024_r2_authority(changed))
    for predecessor in ("clean_product_p1_ready_go_gateway_entry_r0_additions",
                        "clean_product_p1_ready_go_fixture17_gateway_r0_additions"):
        changed = json.loads(static_raw)
        del changed["configuration"][predecessor]
        refused(lambda changed=changed: gate.derive_current_policy(
            raw, material_gate.canonical_json(changed), obs, material_gate))
    need(refusal_count == 29)
    print("CLANG_FS_GROUPED_MIXED_V58_CURRENT_PURE state=PASS material=702 conventional=667 "
          "profiles=3 new_tu=1 unconfigured=176 new_headers=0 dependency_unassessed new_cmake=0 "
          "source_only=YES independent_cmake=YES default=NO native_mixed=NO compile=NO native=NO refused=29 "
          "configure=NO analysis=NO")
    return doc


PACKED_QUERY_CACHE_HISTORY = {
    'include/flitzfs/native_filesystem.hpp': (
        (
            58682,
            '104c54d7167a1f4930a79637465d1e84d69fa8df69b4c799c94cc922dc39d441',
            'efd3a8a31c4299b8fc01f348ace4e59d55d50eba',
            '49c6b6b5c3ee3410ceae5d35e7efc586d3655f215aabe3369e5835b929cb3901',
        ),
        (
            59207,
            'b230c00b200db307df45eb6a1ad43f7d94b4a3aa48a505fe3b711105e6113b53',
            'c0b189d177388920d0255486279234abdd3723d1',
            'a9a73ef0bec8904bcb20bad81e747bd2d087afc9ad7179f2e11de472c0c1f4dd',
        ),
        (
            (
                16884,
                (
                    b'struct NativeInodeReadRange {\n  std::uin'
                    b't64_t inode,offset;\n  std::uint32_t byte'
                    b's;\n};\n'
                ),
                (
                    b'struct NativeInodeReadRange {\n  std::uin'
                    b't64_t inode,offset;\n  std::uint32_t byte'
                    b's;\n};\n// Explicit read policy; the origi'
                    b'nal single-argument API remains unchange'
                    b'd.\nenum class NativeBatchReadPolicy {ord'
                    b'ered,packed_query_cache_r0};\n'
                ),
                (
                    58682,
                    '104c54d7167a1f4930a79637465d1e84d69fa8df69b4c799c94cc922dc39d441',
                    'efd3a8a31c4299b8fc01f348ace4e59d55d50eba',
                    '49c6b6b5c3ee3410ceae5d35e7efc586d3655f215aabe3369e5835b929cb3901',
                ),
                (
                    58825,
                    'd9922068c3de1b3ffc246fc9d84ed0977c65a8d742d686ec5afca476028aaf95',
                    '83457459e6c428f510e0e282edd8c601375b89c4',
                    '235af8e0aa581a8d957c47ffccd6424bf1c2bffe5fce19fe05b5fe24361f3108',
                ),
            ),
            (
                26295,
                (
                    b'  std::vector<std::vector<std::byte>> re'
                    b'ad_inode_ranges(std::span<const NativeIn'
                    b'odeReadRange> ranges) const;\n'
                ),
                (
                    b'  std::vector<std::vector<std::byte>> re'
                    b'ad_inode_ranges(std::span<const NativeIn'
                    b'odeReadRange> ranges) const;\n  /// Expli'
                    b'citly opt into bounded, query-local pack'
                    b'ed metadata reuse.\n  /// Known unavailab'
                    b'le cache admission uses the ordinary ord'
                    b'ered path.\n  /// A changed or unknown ad'
                    b'mitted provider revision fails without r'
                    b'eturning a partial batch.\n  std::vector<'
                    b'std::vector<std::byte>> read_inode_range'
                    b's(std::span<const NativeInodeReadRange> '
                    b'ranges,\n      NativeBatchReadPolicy poli'
                    b'cy) const;\n'
                ),
                (
                    58825,
                    'd9922068c3de1b3ffc246fc9d84ed0977c65a8d742d686ec5afca476028aaf95',
                    '83457459e6c428f510e0e282edd8c601375b89c4',
                    '235af8e0aa581a8d957c47ffccd6424bf1c2bffe5fce19fe05b5fe24361f3108',
                ),
                (
                    59207,
                    'b230c00b200db307df45eb6a1ad43f7d94b4a3aa48a505fe3b711105e6113b53',
                    'c0b189d177388920d0255486279234abdd3723d1',
                    'a9a73ef0bec8904bcb20bad81e747bd2d087afc9ad7179f2e11de472c0c1f4dd',
                ),
            ),
        ),
    ),
    'src/native_filesystem.cpp': (
        (
            185100,
            '2829ea0d2741d6c6601693989ffca1781acc2908513a568ea9a30f2bc2c97bbd',
            '4ce903a149d024ba305ae8b9ab0d8fda23ccad4c',
            'cc1325d3287d56be31591196ade6ad9ccb66d92597b97ff9afb8b16e22b62e4e',
        ),
        (
            185895,
            '22cce4755d0bd5bd0521c711e57c04865e6b5aac342431f0740d7524e1758279',
            '99f98e13631f7968800555924309078a5a37a60b',
            'b4fcfc44563f32da9efe620a62597747796a8aec0865ec9283dc5ddbbc66d4d8',
        ),
        (
            (
                92761,
                (
                    b'void NativeFilesystemSnapshot::verify_al'
                    b'l() const {verify_all({});}'
                ),
                (
                    b'std::vector<Bytes> NativeFilesystemSnaps'
                    b'hot::read_inode_ranges(std::span<const N'
                    b'ativeInodeReadRange> ranges,\n    NativeB'
                    b'atchReadPolicy policy) const {\n  if(poli'
                    b'cy==NativeBatchReadPolicy::ordered)retur'
                    b'n read_inode_ranges(ranges);\n  if(policy'
                    b'!=NativeBatchReadPolicy::packed_query_ca'
                    b'che_r0)fail(Code::invalid_operation,"unk'
                    b'nown native batch policy");\n  if(!impl_)'
                    b'fail(Code::invalid_operation,"moved-from'
                    b' native snapshot");\n  if(ranges.size()>1'
                    b'024)fail(Code::limit,"native read range '
                    b'count budget");\n  auto remaining=kNative'
                    b'MaxReadBytes;\n  for(const auto& range:ra'
                    b'nges) {\n    if(range.bytes>remaining)fai'
                    b'l(Code::limit,"native read range byte bu'
                    b'dget");\n    remaining-=range.bytes;\n  }\n'
                    b'  if(impl_->indexed)return impl_->indexe'
                    b'd->read_inode_ranges_cached(ranges);\n  r'
                    b'eturn read_inode_ranges(ranges);\n}\nvoid '
                    b'NativeFilesystemSnapshot::verify_all() c'
                    b'onst {verify_all({});}'
                ),
                (
                    185100,
                    '2829ea0d2741d6c6601693989ffca1781acc2908513a568ea9a30f2bc2c97bbd',
                    '4ce903a149d024ba305ae8b9ab0d8fda23ccad4c',
                    'cc1325d3287d56be31591196ade6ad9ccb66d92597b97ff9afb8b16e22b62e4e',
                ),
                (
                    185895,
                    '22cce4755d0bd5bd0521c711e57c04865e6b5aac342431f0740d7524e1758279',
                    '99f98e13631f7968800555924309078a5a37a60b',
                    'b4fcfc44563f32da9efe620a62597747796a8aec0865ec9283dc5ddbbc66d4d8',
                ),
            ),
        ),
    ),
    'src/native_indexed_volume.cpp': (
        (
            202535,
            '718386535a93e9ca4c76b272556cc27b1a1a29a048b05d020f689c468704bdea',
            '5124fd8dc8da50601347b4d702429476d64801c5',
            'fdcb2b8d7f7f3724f74e31217da88d5194980b25856438a092bfc4e799c465ee',
        ),
        (
            205478,
            '64685978cb6b68cb430c8fb71eafe658c0d1cc306d0cfcf164dd84c937ef5f7f',
            '8647862394879d62d4e9d2b96cf187f4843322ef',
            '58aac3a1a93cd4b4742909e0a1ae2609048b298d807b4039ac4a23d9ce79b296',
        ),
        (
            (
                154387,
                (
                    b'IndexedSharedBaseCache::IndexedSharedBas'
                    b'eCache(std::size_t budget) noexcept {'
                ),
                (
                    b'std::vector<Bytes> IndexedVolumeView::re'
                    b'ad_inode_ranges_cached(std::span<const N'
                    b'ativeInodeReadRange> ranges) const {\n  /'
                    b'/ Keep the original request/error order.'
                    b' Only explicitly admitted packed\n  // sn'
                    b'apshots can retain multiple verified dec'
                    b'oded inode pages for this query.\n  if(!r'
                    b'oot_.packed_inodes || ranges.size()<2)re'
                    b'turn read_inode_ranges(ranges);\n  std::s'
                    b'ize_t allowance=kNativeMaxReadBytes;\n  f'
                    b'or(const auto& range:ranges)allowance-=('
                    b'std::min)(allowance,std::size_t(range.by'
                    b'tes));\n  constexpr std::size_t maximum_c'
                    b'ache=1024U*1024U;\n  const auto grant=(st'
                    b'd::min)(maximum_cache,allowance/4);\n  //'
                    b' The existing cache reserves one maximum'
                    b' page; reserve one more for the\n  // tra'
                    b'nsient load beside its checked single-pa'
                    b'ge fallback.\n  if(grant<=2*maximum_inode'
                    b'_page_bytes)return read_inode_ranges(ran'
                    b'ges);\n  const auto scratch=grant-maximum'
                    b'_inode_page_bytes;\n  const auto slots=(s'
                    b'cratch-maximum_inode_page_bytes)/\n      '
                    b'(inode_page_header+indexed_inode_header_'
                    b'bytes+sizeof(InodePageCache::Slot));\n  c'
                    b'onst auto possible=1+(root_.next_inode-1'
                    b')/inode_page_slots;\n  if((std::min)({roo'
                    b't_.inodes,possible,std::uint64_t{slots}}'
                    b')<2)return read_inode_ranges(ranges);\n  '
                    b'const auto healthy=[](const PagedStoreIn'
                    b'fo& info) noexcept {\n    return info.mir'
                    b'rored_payloads && !info.degraded_roots &'
                    b'& !info.degraded_metadata && !info.degra'
                    b'ded_payloads;\n  };\n  const auto initial='
                    b'store_.info();\n  if(!healthy(initial))re'
                    b'turn read_inode_ranges(ranges);\n  const '
                    b'auto backing=store_.backing_for_volume_h'
                    b'ead();\n  const auto identity=store_.iden'
                    b'tity();\n  const auto revision=[&] {\n    '
                    b'try{return backing->content_revision();}'
                    b'\n    catch(...){fail(Code::storage_failu'
                    b're,"indexed packed query revision unavai'
                    b'lable");}\n  };\n  const auto admitted=rev'
                    b'ision();\n  if(!admitted)return read_inod'
                    b'e_ranges(ranges);\n  const auto query=sto'
                    b're_.scoped_query();\n  InodePageCache pag'
                    b'es(root_,scratch);\n  // A known optional'
                    b' table allocation refusal leaves the che'
                    b'cked single\n  // page intact. Keep the m'
                    b'ore conservative split; no data was atte'
                    b'mpted.\n  const bool entered=pages.slot_c'
                    b'ount>=2;\n  IndexedSharedBaseRead base;\n '
                    b' IndexedSharedBaseCache cache(allowance-'
                    b'grant);\n  auto* retained=cache.enabled()'
                    b'?&cache:nullptr;\n  const auto check=[&] '
                    b'{\n    if(!entered)return;\n    const auto'
                    b' now=store_.info();\n    if(!healthy(now)'
                    b' || store_.identity()!=identity || now.g'
                    b'eneration!=initial.generation ||\n       '
                    b'now.checkpoint_generation!=initial.check'
                    b'point_generation || now.physical_end!=in'
                    b'itial.physical_end ||\n       revision()!'
                    b'=admitted)fail(Code::storage_failure,"in'
                    b'dexed packed query continuity changed");'
                    b'\n  };\n  std::vector<Bytes> result;\n  res'
                    b'ult.reserve(ranges.size());\n  for(const '
                    b'auto& range:ranges) {\n    check();\n    c'
                    b'onst auto selected=load_inode(store_,roo'
                    b't_,range.inode,false,[&]{return pages.re'
                    b'ad(store_,root_,range.inode);});\n    res'
                    b'ult.push_back(read_with_base(selected,ra'
                    b'nge.offset,range.bytes,base,retained,nul'
                    b'lptr,nullptr));\n    check();\n  }\n  check'
                    b'();\n  return result;\n}\nIndexedSharedBase'
                    b'Cache::IndexedSharedBaseCache(std::size_'
                    b't budget) noexcept {'
                ),
                (
                    202535,
                    '718386535a93e9ca4c76b272556cc27b1a1a29a048b05d020f689c468704bdea',
                    '5124fd8dc8da50601347b4d702429476d64801c5',
                    'fdcb2b8d7f7f3724f74e31217da88d5194980b25856438a092bfc4e799c465ee',
                ),
                (
                    205478,
                    '64685978cb6b68cb430c8fb71eafe658c0d1cc306d0cfcf164dd84c937ef5f7f',
                    '8647862394879d62d4e9d2b96cf187f4843322ef',
                    '58aac3a1a93cd4b4742909e0a1ae2609048b298d807b4039ac4a23d9ce79b296',
                ),
            ),
        ),
    ),
    'src/native_indexed_volume.hpp': (
        (
            19848,
            'ce3d218af7f26be31f0b32867effd3b201b0ee3fab98bd648f0f06f3b8e8c3cc',
            '929c5ede71cbb55f19a76c2a42bff9c5e0382740',
            '5d28afed2c644477a140f3b7b473bb00d23b9d6ea7d9ddd94f3807e4e974e63b',
        ),
        (
            19957,
            'adc355dbbc2222b8358654978eeaca9a6df442f591e0aa722185ebe7608d025e',
            '0e9c089422b0fc6463515c6bba94668c67c844c7',
            'e2dcab5e33c5b143cb81d876d41409245ff21b3d122920195cb3273ad107dd08',
        ),
        (
            (
                14894,
                (
                    b'  std::vector<std::vector<std::byte>> re'
                    b'ad_inode_ranges(std::span<const NativeIn'
                    b'odeReadRange>) const;\n'
                ),
                (
                    b'  std::vector<std::vector<std::byte>> re'
                    b'ad_inode_ranges(std::span<const NativeIn'
                    b'odeReadRange>) const;\n  std::vector<std:'
                    b':vector<std::byte>> read_inode_ranges_ca'
                    b'ched(std::span<const NativeInodeReadRang'
                    b'e>) const;\n'
                ),
                (
                    19848,
                    'ce3d218af7f26be31f0b32867effd3b201b0ee3fab98bd648f0f06f3b8e8c3cc',
                    '929c5ede71cbb55f19a76c2a42bff9c5e0382740',
                    '5d28afed2c644477a140f3b7b473bb00d23b9d6ea7d9ddd94f3807e4e974e63b',
                ),
                (
                    19957,
                    'adc355dbbc2222b8358654978eeaca9a6df442f591e0aa722185ebe7608d025e',
                    '0e9c089422b0fc6463515c6bba94668c67c844c7',
                    'e2dcab5e33c5b143cb81d876d41409245ff21b3d122920195cb3273ad107dd08',
                ),
            ),
        ),
    ),
    'tests/test_native_indexed_volume.cpp': (
        (
            275626,
            'f71da07be0e700db92d5e1c6ea4a2741d3387fbfea01c722b7ca796f4463ec58',
            'ba9c661579cbf0979a53ba86f24a265acf18cea3',
            'f9553fcd46d534896cf42a7af6b6ac26234394d3e35775e832db1025fea83ebf',
        ),
        (
            303910,
            '12ae116e90c44bcd8a209a6e96ecf13d240fb8fbb01e6f21e69b1812b9aca59f',
            '521e583e6451a181f9d1b3227c43cf50a4ba655c',
            'b73b9e39de3f462e596ecb5e1b84041c5ff60ac01531df66b8e126bdd9d2fc35',
        ),
        (
            (
                211515,
                (
                    b'  bool measure_roles=false;\n};\nconstexpr'
                    b' unsigned packed_reopen_pressure_files'
                ),
                (
                    b'  bool measure_roles=false;\n  bool compa'
                    b'ct_paging=false;\n};\nconstexpr unsigned p'
                    b'acked_reopen_pressure_files'
                ),
                (
                    275626,
                    'f71da07be0e700db92d5e1c6ea4a2741d3387fbfea01c722b7ca796f4463ec58',
                    'ba9c661579cbf0979a53ba86f24a265acf18cea3',
                    'f9553fcd46d534896cf42a7af6b6ac26234394d3e35775e832db1025fea83ebf',
                ),
                (
                    275655,
                    'f708f4780d306b90a2f46ef489095b935a2d598b3f92d00b210aa3d60f67c65b',
                    '373a0372fa3f0b374248b7b28ddda4a41e72fe35',
                    'a25a1507af8ba69d59e8c96f6cb82178733a6158e4c6bf634cef8f5889751d03',
                ),
            ),
            (
                213299,
                (
                    b'void profile_indexed_compaction(std::sha'
                    b'red_ptr<Ram> backing,NativeFilesystemSna'
                    b'pshot source,const Verify& verify) {'
                ),
                (
                    b'void profile_indexed_compaction(std::sha'
                    b'red_ptr<Ram> backing,NativeFilesystemSna'
                    b'pshot source,const Verify& verify,\n    b'
                    b'ool paired_paging=false) {'
                ),
                (
                    275655,
                    'f708f4780d306b90a2f46ef489095b935a2d598b3f92d00b210aa3d60f67c65b',
                    '373a0372fa3f0b374248b7b28ddda4a41e72fe35',
                    'a25a1507af8ba69d59e8c96f6cb82178733a6158e4c6bf634cef8f5889751d03',
                ),
                (
                    275685,
                    '3d79e43de9415ad4933a8ee8f14f4c1a5406fb11ae26ba220ce056e3af29e830',
                    'a5399e5ed68b995a4a895e38ccea327c3f5f236a',
                    '6e15f2f050e41f3170855229021ff0f5d9750c6aad2c3adffbab81a47b28162b',
                ),
            ),
            (
                215650,
                (
                    b'    verify(*held,*old);\n    require(prof'
                    b'ile_durable_digest(*old)==source_digest,'
                    b'"compaction changed the retained source '
                    b'image");'
                ),
                (
                    b'    const auto parts=verify(*held,*old);'
                    b'\n    require(profile_durable_digest(*old'
                    b')==source_digest,"compaction changed the'
                    b' retained source image");\n    if(paired_'
                    b'paging)require(source_bytes==670384128 &'
                    b'&\n        source_digest=="b23fda5be0926f'
                    b'05acbc205e62c739a790fdd155072933618e974b'
                    b'54dcf48403" &&\n        parts==std::array'
                    b'<std::uint64_t,4>{1845346824,661900,1751'
                    b'646208,627527},\n        "matched compact'
                    b'ion source readback differs");'
                ),
                (
                    275685,
                    '3d79e43de9415ad4933a8ee8f14f4c1a5406fb11ae26ba220ce056e3af29e830',
                    'a5399e5ed68b995a4a895e38ccea327c3f5f236a',
                    '6e15f2f050e41f3170855229021ff0f5d9750c6aad2c3adffbab81a47b28162b',
                ),
                (
                    275987,
                    '6039893e5358061a9ddc5a900dbb0057142c0f174ec8408139912e42476967c8',
                    '6521ea5fc70461488120a6ceab72de0cf3217665',
                    '4a1b75c52640b5a22213f6ad91a6f1f0389fbfd8f4ce5135cfd371d51460a612',
                ),
            ),
            (
                216188,
                (
                    b'  const auto selected=NativeVolumeHeadVi'
                    b'ew::open(head,volume,[&](const auto& id)'
                    b'{\n    return id==target_id?std::shared_p'
                    b'tr<StoreByteIo>{target}:nullptr;\n  });\n '
                    b' require(selected.info().selection.epoch'
                    b'==2 && selected.filesystem().sequence()='
                    b'=source_sequence,\n      "independent sel'
                    b'ector reopen changed the compacted names'
                    b'pace");\n  verify(selected.filesystem(),*'
                    b'target);\n'
                ),
                (
                    b'  const auto resolve=[&](const auto& id)'
                    b'{return id==target_id?std::shared_ptr<St'
                    b'oreByteIo>{target}:nullptr;};\n  const au'
                    b'to counters=[&] {\n    return std::array<'
                    b'std::uint64_t,8>{target->read_bytes,targ'
                    b'et->read_calls,target->write_bytes,targe'
                    b't->flushes,\n        head->read_bytes,hea'
                    b'd->read_calls,head->write_bytes,head->fl'
                    b'ushes};\n  };\n  const auto steady=[&] {\n '
                    b'   return target->extent()==36913152 && '
                    b'head->extent()==8192 &&\n        profile_'
                    b'durable_digest(*target)=="4e523f42dd853a'
                    b'db78767a893de2c468679fb172ae970803f99cfd'
                    b'499f1e329c" &&\n        profile_durable_d'
                    b'igest(*head)=="243761bd808680111381f605c'
                    b'ec1f84529dc57713c1b7d4eceadc3d379b54961"'
                    b';\n  };\n  const auto unchanged_writes=[]('
                    b'const auto& before,const auto& after) {\n'
                    b'    return before[2]==after[2] && before'
                    b'[3]==after[3] && before[6]==after[6] && '
                    b'before[7]==after[7];\n  };\n  std::optiona'
                    b'l<NativeVolumeSelection> baseline_select'
                    b'ion;\n  std::array<std::uint64_t,4> basel'
                    b'ine_parts{};\n  const auto baseline_begin'
                    b'=counters();\n  auto baseline_attach=base'
                    b'line_begin,baseline_end=baseline_begin;\n'
                    b'  if(paired_paging)require(steady(),"mat'
                    b'ched compact target or selector differs '
                    b'before readback");\n  {\n    const auto se'
                    b'lected=NativeVolumeHeadView::open(head,v'
                    b'olume,resolve);\n    require(selected.inf'
                    b'o().selection.epoch==2 && selected.files'
                    b'ystem().sequence()==source_sequence,\n   '
                    b'     "independent selector reopen change'
                    b'd the compacted namespace");\n    if(pair'
                    b'ed_paging) {\n      require(!selected.inf'
                    b'o().degraded && selected.info().selectio'
                    b'n.image_identity==target_id,\n          "'
                    b'matched baseline selector differs");\n   '
                    b'   baseline_selection=selected.info().se'
                    b'lection;\n    }\n    baseline_attach=count'
                    b'ers();\n    baseline_parts=verify(selecte'
                    b'd.filesystem(),*target);\n  }\n  baseline_'
                    b'end=counters();\n  if(paired_paging) {\n  '
                    b'  require(baseline_selection && baseline'
                    b'_parts==std::array<std::uint64_t,4>{1434'
                    b'067464,560846,1372143616,534985} &&\n    '
                    b'    unchanged_writes(baseline_begin,base'
                    b'line_end) && steady(),"matched baseline '
                    b'compact readback differs");\n    // The f'
                    b'irst view (including its cursors and que'
                    b'ry caches) is already retired.\n    const'
                    b' auto sorted_begin=counters();\n    auto '
                    b'sorted_attach=sorted_begin;\n    std::arr'
                    b'ay<std::uint64_t,4> sorted_parts{};\n    '
                    b'{\n      const auto selected=NativeVolume'
                    b'HeadView::open(head,volume,resolve);\n   '
                    b'   require(!selected.info().degraded && '
                    b'selected.info().selection==*baseline_sel'
                    b'ection &&\n          selected.filesystem('
                    b').sequence()==source_sequence,"matched s'
                    b'orted selector differs");\n      sorted_a'
                    b'ttach=counters();\n      sorted_parts=ver'
                    b'ify(selected.filesystem(),*target,true);'
                    b'\n    }\n    const auto sorted_end=counter'
                    b's();\n    require(unchanged_writes(sorted'
                    b'_begin,sorted_end) && steady(),"matched '
                    b'sorted readback changed target or select'
                    b'or");\n    const auto print=[&](std::stri'
                    b'ng_view arm,const auto& parts,const auto'
                    b'& begin,const auto& attached,const auto&'
                    b' end) {\n      std::cout<<"indexed_compac'
                    b'tion_paging arm="<<arm<<" files=100000 l'
                    b'ogical_bytes=1700000"\n          <<" inve'
                    b'ntory_read_bytes="<<parts[0]<<" inventor'
                    b'y_read_calls="<<parts[1]\n          <<" s'
                    b'elected_read_bytes="<<parts[2]<<" select'
                    b'ed_read_calls="<<parts[3]\n          <<" '
                    b'target_attach_read_bytes="<<attached[0]-'
                    b'begin[0]<<" target_attach_read_calls="<<'
                    b'attached[1]-begin[1]\n          <<" head_'
                    b'attach_read_bytes="<<attached[4]-begin[4'
                    b']<<" head_attach_read_calls="<<attached['
                    b'5]-begin[5]\n          <<" target_readbac'
                    b'k_full_bytes="<<end[0]-attached[0]<<" ta'
                    b'rget_readback_full_calls="<<end[1]-attac'
                    b'hed[1]\n          <<" head_readback_full_'
                    b'bytes="<<end[4]-attached[4]<<" head_read'
                    b'back_full_calls="<<end[5]-attached[5]\n  '
                    b'        <<" target_write_bytes="<<end[2]'
                    b'-begin[2]<<" target_flushes="<<end[3]-be'
                    b'gin[3]\n          <<" head_write_bytes="<'
                    b'<end[6]-begin[6]<<" head_flushes="<<end['
                    b'7]-begin[7]\n          <<" exact=1"<<std:'
                    b':endl;\n    };\n    print("page128_origina'
                    b'l",baseline_parts,baseline_begin,baselin'
                    b'e_attach,baseline_end);\n    print("page1'
                    b'024_inode_sorted",sorted_parts,sorted_be'
                    b'gin,sorted_attach,sorted_end);\n  }\n'
                ),
                (
                    275987,
                    '6039893e5358061a9ddc5a900dbb0057142c0f174ec8408139912e42476967c8',
                    '6521ea5fc70461488120a6ceab72de0cf3217665',
                    '4a1b75c52640b5a22213f6ad91a6f1f0389fbfd8f4ce5135cfd371d51460a612',
                ),
                (
                    279573,
                    '74d21ac31b1814ffc1e939764abe1fa1823aa995387c1b2aa13b890c29a46423',
                    '27eba8c9d391def42702ff547f5f11210000bd63',
                    '2f599ecd5326fecad3c2e3b34a0610c4a2cacd98913595bc1db13748a54a578b',
                ),
            ),
            (
                224697,
                (
                    b'  const auto verify=[&](const NativeFile'
                    b'systemSnapshot& snapshot,const Ram& medi'
                    b'um) {'
                ),
                (
                    b'  const auto verify=[&](const NativeFile'
                    b'systemSnapshot& snapshot,const Ram& medi'
                    b'um,bool sorted1024=false) {'
                ),
                (
                    279573,
                    '74d21ac31b1814ffc1e939764abe1fa1823aa995387c1b2aa13b890c29a46423',
                    '27eba8c9d391def42702ff547f5f11210000bd63',
                    '2f599ecd5326fecad3c2e3b34a0610c4a2cacd98913595bc1db13748a54a578b',
                ),
                (
                    279595,
                    '681c8042e654d7a36dcb3ecae524073e2286525d65a5df3adb3fecdbc04b6896',
                    '1055f1bc6b5c037a2f0547f5d9a5a547e727296e',
                    '60a4e6c84f26f7c7f1e0c113d54c8583619a4142111ecbdf4b442589f5fdeb80',
                ),
            ),
            (
                226364,
                (
                    b'          auto page=snapshot.list_inode_'
                    b'page(parent,cursor);\n          inventory'
                    b'_bytes'
                ),
                (
                    b'          auto page=sorted1024?snapshot.'
                    b'list_inode_page(parent,cursor,1024):snap'
                    b'shot.list_inode_page(parent,cursor);\n   '
                    b'       if(sorted1024)require(page.entrie'
                    b's.size()<=1024,"matched sorted page exce'
                    b'eds its request cap");\n          invento'
                    b'ry_bytes'
                ),
                (
                    279595,
                    '681c8042e654d7a36dcb3ecae524073e2286525d65a5df3adb3fecdbc04b6896',
                    '1055f1bc6b5c037a2f0547f5d9a5a547e727296e',
                    '60a4e6c84f26f7c7f1e0c113d54c8583619a4142111ecbdf4b442589f5fdeb80',
                ),
                (
                    279757,
                    'a3371a8642d3eefda16ceabf8c693d4c71860bcd221f567ae06d1bc9a93dde50',
                    '1d8e5bffd9a3d2b9fab1d790970a7bfe932f1a64',
                    'e377bd4287af87b4a2d255a6cb7474a0b3d65bff7c63da28cc3a62901fbc1a79',
                ),
            ),
            (
                227082,
                (
                    b'            for(const auto& entry:page.e'
                    b'ntries)ranges.push_back({entry.inode,0,1'
                    b'7});\n            contents=snapshot.read_'
                    b'inode_ranges(ranges);\n            requir'
                    b'e(contents.size()==ranges.size(),"Packed'
                    b' reopen returned a different number of r'
                    b'eads");\n'
                ),
                (
                    b'            if(sorted1024) {\n           '
                    b'   std::vector<std::size_t> order(page.e'
                    b'ntries.size());\n              std::iota('
                    b'order.begin(),order.end(),std::size_t{0}'
                    b');\n              std::sort(order.begin()'
                    b',order.end(),[&](auto a,auto b) {\n      '
                    b'          const auto left=page.entries[a'
                    b'].inode,right=page.entries[b].inode;\n   '
                    b'             return left==right?a<b:left'
                    b'<right;\n              });\n              '
                    b'for(const auto row:order)ranges.push_bac'
                    b'k({page.entries[row].inode,0,17});\n     '
                    b'         auto sorted=snapshot.read_inode'
                    b'_ranges(ranges);\n              require(s'
                    b'orted.size()==order.size(),"matched sort'
                    b'ed read count differs");\n              c'
                    b'ontents.resize(order.size());\n          '
                    b'    for(std::size_t row=0;row<order.size'
                    b'();++row)contents[order[row]]=std::move('
                    b'sorted[row]);\n            }else{\n       '
                    b'       for(const auto& entry:page.entrie'
                    b's)ranges.push_back({entry.inode,0,17});\n'
                    b'              contents=snapshot.read_ino'
                    b'de_ranges(ranges);\n            }\n       '
                    b'     require(contents.size()==ranges.siz'
                    b'e(),"Packed reopen returned a different '
                    b'number of reads");\n'
                ),
                (
                    279757,
                    'a3371a8642d3eefda16ceabf8c693d4c71860bcd221f567ae06d1bc9a93dde50',
                    '1d8e5bffd9a3d2b9fab1d790970a7bfe932f1a64',
                    'e377bd4287af87b4a2d255a6cb7474a0b3d65bff7c63da28cc3a62901fbc1a79',
                ),
                (
                    280568,
                    '33f198f9ac5a9518ffd1527b6af1ea14c834f61e10c6a881b339cc57158ccba2',
                    'c05762e2945bebd37549eadcd46e5e24de0f1b70',
                    'ac514a76f63af5003c6f46bb617bcda5fbe7d27b613c2d6fc5747f9b504947de',
                ),
            ),
            (
                229370,
                (
                    b'          <<" selected_read_calls="<<sel'
                    b'ected_calls<<std::endl;\n      return;\n  '
                    b'  }\n    for(unsigned i=0;nested'
                ),
                (
                    b'          <<" selected_read_calls="<<sel'
                    b'ected_calls<<std::endl;\n      return std'
                    b'::array<std::uint64_t,4>{inventory_bytes'
                    b',inventory_calls,selected_bytes,selected'
                    b'_calls};\n    }\n    for(unsigned i=0;nest'
                    b'ed'
                ),
                (
                    280568,
                    '33f198f9ac5a9518ffd1527b6af1ea14c834f61e10c6a881b339cc57158ccba2',
                    'c05762e2945bebd37549eadcd46e5e24de0f1b70',
                    'ac514a76f63af5003c6f46bb617bcda5fbe7d27b613c2d6fc5747f9b504947de',
                ),
                (
                    280659,
                    '06c43aca9710c25fd968e82de3ec0c395d2e78e868ad39ae2f1ef7b90a4d5fe7',
                    'f8673cc4ca7bf431eb6640b685013f6e4b4def72',
                    '5020c4c1b5b1bddfbdbcf133da419fcbebab787533fd6ea8be1b4a5d922de46c',
                ),
            ),
            (
                230070,
                (
                    b'          "Packed reopen changed the nam'
                    b'e binding or file bytes");\n    }\n  };\n  '
                    b'if(options.compact) {\n    profile_indexe'
                    b'd_compaction(std::move(backing),std::mov'
                    b'e(published),verify);'
                ),
                (
                    b'          "Packed reopen changed the nam'
                    b'e binding or file bytes");\n    }\n    ret'
                    b'urn std::array<std::uint64_t,4>{};\n  };\n'
                    b'  if(options.compact) {\n    profile_inde'
                    b'xed_compaction(std::move(backing),std::m'
                    b'ove(published),verify,options.compact_pa'
                    b'ging);'
                ),
                (
                    280659,
                    '06c43aca9710c25fd968e82de3ec0c395d2e78e868ad39ae2f1ef7b90a4d5fe7',
                    'f8673cc4ca7bf431eb6640b685013f6e4b4def72',
                    '5020c4c1b5b1bddfbdbcf133da419fcbebab787533fd6ea8be1b4a5d922de46c',
                ),
                (
                    280724,
                    '22b66a594646ffb12aac05d1e4500ec276da4c9f04d318227f708e0b789374d4',
                    'a852eb4a6171b5859923c48f663fdbd35ae348dd',
                    '67b4bdcff622b23148e0c62163bcf199f7b432ae68b5306441681a91fafae539',
                ),
            ),
            (
                275153,
                (
                    b'    const bool compact_scale=argc>=2 &&\n'
                    b'        std::string_view(argv[1])=="--pr'
                    b'ofile-packed-reopen-scale-compact";\n    '
                    b'if(compact_scale)require'
                ),
                (
                    b'    const bool compact_paging=argc>=2 &&'
                    b'\n        std::string_view(argv[1])=="--p'
                    b'rofile-packed-reopen-scale-compact-pagin'
                    b'g";\n    const bool compact_scale=compact'
                    b'_paging || (argc>=2 &&\n        std::stri'
                    b'ng_view(argv[1])=="--profile-packed-reop'
                    b'en-scale-compact");\n    if(compact_scale'
                    b')require'
                ),
                (
                    280724,
                    '22b66a594646ffb12aac05d1e4500ec276da4c9f04d318227f708e0b789374d4',
                    'a852eb4a6171b5859923c48f663fdbd35ae348dd',
                    '67b4bdcff622b23148e0c62163bcf199f7b432ae68b5306441681a91fafae539',
                ),
                (
                    280868,
                    '707d9509da86a3004feeebdebc46c40d1a0ce572e1c13d1d06c94e466ff35a81',
                    '6e88e2751d5e9c078021e402bcfa752963cf2169',
                    'bc8d372f8c3ffd82159f917a0c5b656b0d91521689e0c5aec1758a54d66bfb49',
                ),
            ),
            (
                277213,
                (
                    b'      options.compact=compact_scale;\n   '
                    b'   profile_indexed_reopen_order'
                ),
                (
                    b'      options.compact=compact_scale;\n   '
                    b'   options.compact_paging=compact_paging'
                    b';\n      profile_indexed_reopen_order'
                ),
                (
                    280868,
                    '707d9509da86a3004feeebdebc46c40d1a0ce572e1c13d1d06c94e466ff35a81',
                    '6e88e2751d5e9c078021e402bcfa752963cf2169',
                    'bc8d372f8c3ffd82159f917a0c5b656b0d91521689e0c5aec1758a54d66bfb49',
                ),
                (
                    280913,
                    '997c7ec04d9ee4b49a9ccfc0b5bab26bea42af41f5374ac1ee8567e66ec703b7',
                    '7b8d3255fd4728c32148c35a884cb528bb438447',
                    'c6a6ea9080f4c6b75b6bcce202e9054de7628a161c45b2b6971a7b5fbaecb3cc',
                ),
            ),
            (
                213276,
                (
                    b'template<class Verify>\nvoid profile_inde'
                    b'xed_compaction'
                ),
                (
                    b'// Test-only reader of an independently '
                    b'owned, quiescent synthetic image.\n// The'
                    b' underlying model is retained as const; '
                    b'the wrapper has no writable path.\nclass '
                    b'PackedQueryReadOnlyRam final:public Stor'
                    b'eByteIo {\n public:\n  enum class Mode {st'
                    b'eady,zero,prior_degraded,after_changed,a'
                    b'fter_zero,after_throw,after_degraded,\n  '
                    b'                  initial_throw,first_ch'
                    b'anged,first_zero,first_throw,first_degra'
                    b'ded};\n  explicit PackedQueryReadOnlyRam('
                    b'std::shared_ptr<const Ram> medium):mediu'
                    b'm_(std::move(medium)) {\n    require(bool'
                    b'(medium_),"packed cache fixture missing '
                    b'owned medium");\n  }\n  void arm(Mode mode'
                    b') noexcept {mode_=mode;reads_=revisions_'
                    b'=0;armed_=true;}\n  std::size_t requested'
                    b'_reads() const noexcept {return reads_;}'
                    b'\n  std::size_t revision_checks() const n'
                    b'oexcept {return revisions_;}\n  std::uint'
                    b'64_t extent() const override{return medi'
                    b'um_->extent();}\n  StoreIoContract contra'
                    b'ct() const noexcept override{return medi'
                    b'um_->contract();}\n  void read_exact(std:'
                    b':uint64_t at,std::span<std::byte> out) c'
                    b'onst override {\n    if(armed_)++reads_;\n'
                    b'    medium_->read_exact(at,out);\n  }\n  s'
                    b'td::uint64_t content_revision() const ov'
                    b'erride {\n    if(!armed_)return 1;\n    ++'
                    b'revisions_;\n    if(mode_==Mode::initial_'
                    b'throw || (mode_==Mode::first_throw && re'
                    b'visions_>1) ||\n       (mode_==Mode::afte'
                    b'r_throw && reads_))throw std::runtime_er'
                    b'ror("invented revision observation failu'
                    b're");\n    if(mode_==Mode::zero || (mode_'
                    b'==Mode::first_zero && revisions_>1) ||\n '
                    b'      (mode_==Mode::after_zero && reads_'
                    b'))return 0;\n    if((mode_==Mode::first_c'
                    b'hanged && revisions_>1) || (mode_==Mode:'
                    b':after_changed && reads_))return 2;\n    '
                    b'return 1;\n  }\n  bool backing_degraded() '
                    b'const noexcept override {\n    return arm'
                    b'ed_ && (mode_==Mode::prior_degraded || ('
                    b'mode_==Mode::first_degraded && revisions'
                    b'_) ||\n        (mode_==Mode::after_degrad'
                    b'ed && reads_));\n  }\n  void write_exact(s'
                    b'td::uint64_t,std::span<const std::byte>)'
                    b' override {throw std::runtime_error("rea'
                    b'd-only cache fixture write");}\n  void fl'
                    b'ush() override {throw std::runtime_error'
                    b'("read-only cache fixture flush");}\n  vo'
                    b'id admit_write(std::uint64_t) override {'
                    b'throw std::runtime_error("read-only cach'
                    b'e fixture admission");}\n protected:\n  bo'
                    b'ol allows_writer() const noexcept overri'
                    b'de{return false;}\n private:\n  std::share'
                    b'd_ptr<const Ram> medium_;\n  Mode mode_=M'
                    b'ode::steady;\n  bool armed_=false;\n  muta'
                    b'ble std::size_t reads_=0,revisions_=0;\n}'
                    b';\n\nstd::string packed_query_digest(std::'
                    b'span<const std::byte> bytes) {\n  std::st'
                    b'ring hex;\n  const auto sha=clean_generat'
                    b'ion::sha256(clean_generation::View(\n    '
                    b'  reinterpret_cast<const clean_generatio'
                    b'n::Byte*>(bytes.data()),bytes.size()));\n'
                    b'  for(const auto byte:sha) {\n    constex'
                    b'pr std::string_view digits="0123456789ab'
                    b'cdef";\n    const auto n=static_cast<unsi'
                    b'gned>(byte);\n    hex.push_back(digits[n>'
                    b'>4]);hex.push_back(digits[n&15]);\n  }\n  '
                    b'return hex;\n}\n\nvoid indexed_packed_query'
                    b'_cache_r0() {\n  using Error=NativeFsErro'
                    b'rCode;\n  using Mode=PackedQueryReadOnlyR'
                    b'am::Mode;\n  constexpr auto policy=Native'
                    b'BatchReadPolicy::packed_query_cache_r0;\n'
                    b'  constexpr std::array<std::string_view,'
                    b'27> fixture_sha{{\n    "0d05cf57c05e242e5'
                    b'4e2dbc88737d7e8868eebda8df57c32ebc4a6f19'
                    b'1a0207a",\n    "953218e6da93ec395c2a9b4f9'
                    b'0002d482707da3e2dd44960962d7e97fe19cfd8"'
                    b',\n    "c8b178be11d1dcabb5141b8738a4d586d'
                    b'ba4a10eea6cf5f142d6dd1f9bc5cb7c",\n    "d'
                    b'f621dd31f2da98dbb37e6af0700ce4523b6d0103'
                    b'd95498ec38a3883c0fd6f10",\n    "69e3d0405'
                    b'a199c17ac0d04799962d478b8183d0d3ff40265c'
                    b'cf8a9bf89a42dc1",\n    "95b327bc975861dfc'
                    b'dd10bc8abe46bcee95023e25b1ee20427bd88fa5'
                    b'c146003",\n    "ac41c4f913fdd74fd29963eb3'
                    b'cab0382561ce50471a02d74abbfaa71adc8de83"'
                    b',\n    "83828b84dd7f53115791619cf97b974e4'
                    b'0e60f0f6cd48f03437d3e17ecbb2970",\n    "a'
                    b'ac0959040c79fe1e0114733c7832d3d77b5d52e4'
                    b'716eb8eee1fb966798a84c7",\n    "805f725e0'
                    b'8f96a52f2918852b13ad248e494e81563f83c8be'
                    b'adf8edb5b92e9a6",\n    "832ea830b3c4c048f'
                    b'e04370d60723039f5b7175eacb313a736fe2a18c'
                    b'2a545af",\n    "3ad9d7f6dbac55578f50c913a'
                    b'52f1f7ab553f7447a4e20a507ac29a6b02a3636"'
                    b',\n    "a2c7b119b10f263d893ab06cdc385557c'
                    b'aed7eaafcc22f5b0ccb748828802f08",\n    "d'
                    b'16f88f55d9f90f95d3805e3f4b1f7b126384f595'
                    b'14e73037383f2edab9f3c2c",\n    "d73851a62'
                    b'c6f16713cc540d3c88269f5300de892b798d844e'
                    b'8bf6ccef3d6f537",\n    "21ab942637fd5d83b'
                    b'f1c99fde75e6520945ded20c7ef612e3b1db05f6'
                    b'c5c0889",\n    "80bdfa53cf83f674f3718481e'
                    b'7a65b2fa47004b8732b50ddbda6feaf909bb30f"'
                    b',\n    "299165e8fc449caa022d57fef0002e83a'
                    b'b0f3f519140ba8675e5efbf10bca469",\n    "1'
                    b'bfa9925b7e2c0323750c17774bac4fccb66737aa'
                    b'39835bc14240c27247879b8",\n    "44d322156'
                    b'92a6986ec7b7d53f4e0969c6477f610194344cb1'
                    b'b86be3e4254df26",\n    "f0fb13a48119e47d3'
                    b'17f32d7a4db27dc34ba82780bdd1f690b0c0e0d7'
                    b'1e67f3a",\n    "b8299000131bdb58b09ad1af7'
                    b'005e9c02725a33c4f7a41ee0a56208c10c211eb"'
                    b',\n    "b289ddb25708105a94013853d85b0c107'
                    b'e86d7995d4965a1c8810c0ab7d2f037",\n    "b'
                    b'af0f8a8d3dcd45a5fde8293af0eb232c5a644a13'
                    b'6cb3ecb3ab5ed7f31069be2",\n    "e3b0c4429'
                    b'8fc1c149afbf4c8996fb92427ae41e4649b934ca'
                    b'495991b7852b855",\n    "72eb0ce983a52c299'
                    b'129e7c74b7df99675cbff35ce9b23aa4c73c6ad6'
                    b'76c503f",\n    "ae662395c641c75e859d21a03'
                    b'53215fddad3a4c245cfa64c250a430140d67d34"'
                    b',\n  }};\n  std::array<Bytes,27> files;\n  '
                    b'for(unsigned i=0;i<24;++i)files[i]=paylo'
                    b'ad(i);\n  files[25].resize(65540);files[2'
                    b'5].back()=std::byte{0x7d};\n  files[26]=d'
                    b'ata(641,271);\n  for(std::size_t i=0;i<fi'
                    b'les.size();++i)\n    require(packed_query'
                    b'_digest(files[i])==fixture_sha[i],"packe'
                    b'd cache frozen payload differs");\n  cons'
                    b't auto expected=[&](std::span<const Nati'
                    b'veInodeReadRange> ranges) {\n    std::vec'
                    b'tor<Bytes> result;\n    for(const auto& r'
                    b'ow:ranges) {\n      require(row.inode>=3 '
                    b'&& row.inode<=29,"packed cache fixture r'
                    b'equested unknown positive inode");\n     '
                    b' const auto& file=files[static_cast<std:'
                    b':size_t>(row.inode-3)];\n      const auto'
                    b' begin=static_cast<std::size_t>((std::mi'
                    b'n)(row.offset,std::uint64_t{file.size()}'
                    b'));\n      const auto size=(std::min)(fil'
                    b'e.size()-begin,std::size_t{row.bytes});\n'
                    b'      result.emplace_back(file.begin()+s'
                    b'tatic_cast<std::ptrdiff_t>(begin),\n     '
                    b'     file.begin()+static_cast<std::ptrdi'
                    b'ff_t>(begin+size));\n    }\n    return res'
                    b'ult;\n  };\n  const auto aggregate=[&](con'
                    b'st std::vector<Bytes>& result) {\n    Byt'
                    b'es all;for(const auto& file:result)all.i'
                    b'nsert(all.end(),file.begin(),file.end())'
                    b';\n    return packed_query_digest(all);\n '
                    b' };\n  for(const auto unit:{4096U,65536U}'
                    b') {\n    const auto build=[&](NativeIndex'
                    b'edDataLayout layout) {\n      auto backin'
                    b'g=empty();backing->failure_unit=unit;\n  '
                    b'    {\n        auto writer=NativeFilesyst'
                    b'emWriter::initialize_indexed(PagedObject'
                    b'StoreWriter::create_mirrored(\n          '
                    b'  backing,identity(),limits,raw,PagedSto'
                    b'reBankLayout::compact),layout);\n        '
                    b'file_apply(writer,file_create("Data",tru'
                    b'e));\n        std::vector<NativeFileMutat'
                    b'ion> edits;\n        for(unsigned i=0;i<2'
                    b'4;++i) {\n          const auto path="Data'
                    b'/"+file(i);edits.push_back(file_create(p'
                    b'ath));\n          edits.push_back(file_wr'
                    b'ite(path,0,files[i]));\n        }\n       '
                    b' edits.push_back(file_create("Data/empty'
                    b'"));\n        edits.push_back(file_create'
                    b'("Data/hole"));\n        edits.push_back('
                    b'file_write("Data/hole",65539,Bytes{std::'
                    b'byte{0x7d}}));\n        edits.push_back(f'
                    b'ile_create("Data/standalone"));\n        '
                    b'edits.push_back(file_write("Data/standal'
                    b'one",0,files[26]));\n        writer.apply'
                    b'(edits);\n      }\n      const auto verifi'
                    b'ed=NativeFilesystemSnapshot::open_image('
                    b'backing,indexed);\n      verified.verify_'
                    b'all();\n      require(verified.stat("Data'
                    b'").inode==2 && verified.stat("Data/empty'
                    b'").inode==27 &&\n          verified.stat('
                    b'"Data/hole").inode==28 && verified.stat('
                    b'"Data/standalone").inode==29,\n          '
                    b'"packed cache fixture identity differs")'
                    b';\n      for(unsigned i=0;i<24;++i)requir'
                    b'e(verified.stat("Data/"+file(i)).inode=='
                    b'i+3,\n          "packed cache fixture ino'
                    b'de order differs");\n      return backing'
                    b';\n    };\n    const std::shared_ptr<const'
                    b' Ram> medium=build(NativeIndexedDataLayo'
                    b'ut::packed_small_file_inodes);\n    const'
                    b' auto initial=profile_durable_digest(*me'
                    b'dium);\n    const auto initial_writes=med'
                    b'ium->write_bytes,initial_fences=medium->'
                    b'flushes;\n    const auto provider=[&](std'
                    b'::shared_ptr<const Ram> source=std::shar'
                    b'ed_ptr<const Ram>{}) {\n      return std:'
                    b':make_shared<PackedQueryReadOnlyRam>(sou'
                    b'rce?std::move(source):medium);\n    };\n  '
                    b'  std::size_t positives=0,refused=0;\n   '
                    b' const auto positive=[&](std::vector<Nat'
                    b'iveInodeReadRange> ranges,std::string_vi'
                    b'ew sha,\n        Mode mode=Mode::steady,b'
                    b'ool no_revision=false,std::shared_ptr<co'
                    b'nst Ram> source={}) {\n      const auto w'
                    b'ant=expected(ranges);\n      require(aggr'
                    b'egate(want)==sha,"packed cache frozen ex'
                    b'pected result differs");\n      const aut'
                    b'o old_provider=provider(source);\n      c'
                    b'onst auto old=NativeFilesystemSnapshot::'
                    b'open_image(old_provider,indexed);\n      '
                    b'old_provider->arm(Mode::steady);\n      r'
                    b'equire(old.read_inode_ranges(ranges)==wa'
                    b'nt,"packed cache original bytes differ")'
                    b';\n      const auto old_reads=old_provide'
                    b'r->requested_reads();\n      const auto n'
                    b'ext_provider=provider(source);\n      con'
                    b'st auto next=NativeFilesystemSnapshot::o'
                    b'pen_image(next_provider,indexed);\n      '
                    b'next_provider->arm(mode);\n      const au'
                    b'to got=next.read_inode_ranges(ranges,pol'
                    b'icy);\n      require(got==want && aggrega'
                    b'te(got)==sha,"packed cache opt-in bytes '
                    b'differ");\n      if(no_revision)require(n'
                    b'ext_provider->revision_checks()==0 && ne'
                    b'xt_provider->requested_reads()==old_read'
                    b's,\n          "packed cache deterministic'
                    b' refusal broadened old read path");\n    '
                    b'  if(mode==Mode::zero)require(next_provi'
                    b'der->revision_checks()==1 && next_provid'
                    b'er->requested_reads()==old_reads,\n      '
                    b'    "packed cache known zero did not use'
                    b' the old path");\n      ++positives;\n    '
                    b'};\n    const auto negative=[&](std::vect'
                    b'or<NativeInodeReadRange> ranges,Error co'
                    b'de,\n        Mode mode=Mode::steady,bool '
                    b'zero_reads=false,bool old_too=false,\n   '
                    b'     NativeBatchReadPolicy requested=pol'
                    b'icy) {\n      if(old_too) {\n        const'
                    b' auto old_provider=provider();\n        c'
                    b'onst auto old=NativeFilesystemSnapshot::'
                    b'open_image(old_provider,indexed);\n      '
                    b'  old_provider->arm(Mode::steady);\n     '
                    b'   refuses(code,[&]{(void)old.read_inode'
                    b'_ranges(ranges);});\n        if(zero_read'
                    b's)require(!old_provider->requested_reads'
                    b'(),"old budget error read backing");\n   '
                    b'   }\n      const auto box=provider();\n  '
                    b'    const auto snap=NativeFilesystemSnap'
                    b'shot::open_image(box,indexed);\n      box'
                    b'->arm(mode);\n      refuses(code,[&]{(voi'
                    b'd)snap.read_inode_ranges(ranges,requeste'
                    b'd);});\n      if(zero_reads)require(!box-'
                    b'>requested_reads(),"packed cache refusal'
                    b' performed a requested read");\n      if('
                    b'mode==Mode::steady && zero_reads)require'
                    b'(!box->revision_checks(),"packed cache b'
                    b'udget error reached revision");\n      if'
                    b'(mode==Mode::initial_throw)require(box->'
                    b'revision_checks()==1,"packed cache initi'
                    b'al refusal retried revision");\n      if('
                    b'mode==Mode::first_changed || mode==Mode:'
                    b':first_zero || mode==Mode::first_throw)\n'
                    b'        require(box->revision_checks()=='
                    b'2,"packed cache first-request refusal re'
                    b'tried revision");\n      if(mode==Mode::f'
                    b'irst_degraded)require(box->revision_chec'
                    b'ks()==1,"packed cache first-request degr'
                    b'adation passed health");\n      if(mode=='
                    b'Mode::after_changed || mode==Mode::after'
                    b'_zero || mode==Mode::after_throw || mode'
                    b'==Mode::after_degraded)\n        require('
                    b'box->requested_reads()>0,"packed cache p'
                    b'ost-entry control did not reach actual s'
                    b'ynthetic read");\n      ++refused;\n    };'
                    b'\n    positive({},"e3b0c44298fc1c149afbf4'
                    b'c8996fb92427ae41e4649b934ca495991b7852b8'
                    b'55",Mode::steady,true);\n    positive({{3'
                    b',0,17},{17,2,100},{3,1,16},{25,17,1},{4,'
                    b'16,2},{17,0,0},{11,3,7},{3,17,1}},"9e573'
                    b'00d6fe9f90e19e4a429f3ab681adf7cf6b7c7038'
                    b'ba523ceb85a2a4d5ce8");\n    positive({{28'
                    b',65534,8},{28,0,4096},{28,65540,1},{27,0'
                    b',7}},"291c4e45d83392868e7545351809889037'
                    b'3f1df26d40d7030fdfb1ae0c2ab5c9");\n    po'
                    b'sitive({{29,0,641},{3,0,17},{29,640,3},{'
                    b'29,641,1}},"fb938246288e6b88f82c97a771db'
                    b'137d8e10f3e0d984f9063e595efc277a1454");\n'
                    b'    positive({{3,0,4194303},{4,0,1}},"db'
                    b'd4586d47d99d340f62eedf3a2ca413f678612c97'
                    b'cefe9884f1918be0af3b98",Mode::steady,tru'
                    b'e);\n    positive(std::vector<NativeInode'
                    b'ReadRange>(1024,NativeInodeReadRange{3,0'
                    b',0}),"e3b0c44298fc1c149afbf4c8996fb92427'
                    b'ae41e4649b934ca495991b7852b855");\n    po'
                    b'sitive({{17,0,17},{3,0,17},{17,17,1},{3,'
                    b'0,17}},"aa3e4dd2a61e64fc191a1a5a0c0221e0'
                    b'e8d6fc29b5152590732de0055469aacd",Mode::'
                    b'zero);\n    {\n      const std::shared_ptr'
                    b'<const Ram> standalone=build(NativeIndex'
                    b'edDataLayout::inline_small_files);\n     '
                    b' const auto box=provider(standalone);\n  '
                    b'    const auto view=NativeFilesystemSnap'
                    b'shot::open_image(box,indexed);\n      con'
                    b'st std::array<NativeInodeReadRange,4> ra'
                    b'nges{{{17,0,17},{3,0,17},{17,17,1},{3,0,'
                    b'17}}};\n      box->arm(Mode::steady);\n   '
                    b'   require(view.read_inode_ranges(ranges'
                    b',policy)==expected(ranges) && !box->revi'
                    b'sion_checks(),\n          "packed cache s'
                    b'tandalone layout used extended policy");'
                    b'\n    }\n    positive({{25,0,17},{3,0,17},'
                    b'{11,0,17},{25,0,17}},"f3f0472364b547aa6f'
                    b'8df5472c9f5f5932cef0ecbb4c5c44fa77a49885'
                    b'9c78b0");\n    {\n      const auto a=Nativ'
                    b'eFilesystemSnapshot::open_image(provider'
                    b'(),indexed);\n      const auto b=NativeFi'
                    b'lesystemSnapshot::open_image(provider(),'
                    b'indexed);\n      const auto page=a.list_i'
                    b'node_page(2,{},2);\n      require(page.ne'
                    b'xt.has_value(),"packed cache cursor fixt'
                    b'ure missing continuation");\n      refuse'
                    b's(Error::invalid_operation,[&]{(void)b.l'
                    b'ist_inode_page(2,*page.next,2);});\n    }'
                    b'\n    positive({{3,0,17},{17,0,17},{3,0,1'
                    b'7}},"f8e3d2ad40ca7318e0ad22404339b3b0187'
                    b'd593887a5e3710814b484e4f980bb",Mode::zer'
                    b'o);\n    positive({{3,0,4128575},{4,0,1}}'
                    b',"dbd4586d47d99d340f62eedf3a2ca413f67861'
                    b'2c97cefe9884f1918be0af3b98",Mode::steady'
                    b',true);\n    positive({{3,0,4128571},{4,0'
                    b',1}},"dbd4586d47d99d340f62eedf3a2ca413f6'
                    b'78612c97cefe9884f1918be0af3b98",Mode::st'
                    b'eady,true);\n    positive({{3,0,4127999},'
                    b'{4,0,1}},"dbd4586d47d99d340f62eedf3a2ca4'
                    b'13f678612c97cefe9884f1918be0af3b98",Mode'
                    b'::steady,true);\n    negative(std::vector'
                    b'<NativeInodeReadRange>(1025,NativeInodeR'
                    b'eadRange{3,0,0}),Error::limit,Mode::stea'
                    b'dy,true,true);\n    negative({{3,0,419430'
                    b'4},{4,0,1}},Error::limit,Mode::steady,tr'
                    b'ue,true);\n    negative({{3,0,17}},Error:'
                    b':invalid_operation,Mode::steady,true,fal'
                    b'se,static_cast<NativeBatchReadPolicy>(99'
                    b'));\n    negative({{30,0,0},{2,0,0}},Erro'
                    b'r::not_found,Mode::steady,false,true);\n '
                    b'   negative({{2,0,0},{30,0,0}},Error::is'
                    b'_directory,Mode::steady,false,true);\n   '
                    b' negative({{3,0,17},{30,0,1}},Error::not'
                    b'_found,Mode::steady,false,true);\n    neg'
                    b'ative({{3,0,17},{2,0,1}},Error::is_direc'
                    b'tory,Mode::steady,false,true);\n    negat'
                    b'ive({{3,0,17},{17,0,17},{3,0,17}},Error:'
                    b':storage_failure,Mode::after_changed,fal'
                    b'se);\n    negative({{3,0,17},{17,0,17},{3'
                    b',0,17}},Error::storage_failure,Mode::aft'
                    b'er_zero,false);\n    negative({{3,0,17},{'
                    b'17,0,17},{3,0,17}},Error::storage_failur'
                    b'e,Mode::after_throw,false);\n    negative'
                    b'({{3,0,17},{17,0,17},{3,0,17}},Error::st'
                    b'orage_failure,Mode::after_degraded,false'
                    b');\n    negative({{3,0,17},{17,0,17},{3,0'
                    b',17}},Error::storage_failure,Mode::initi'
                    b'al_throw,true);\n    negative({{3,0,17},{'
                    b'17,0,17},{3,0,17}},Error::storage_failur'
                    b'e,Mode::first_changed,true);\n    negativ'
                    b'e({{3,0,17},{17,0,17},{3,0,17}},Error::s'
                    b'torage_failure,Mode::first_zero,true);\n '
                    b'   negative({{3,0,17},{17,0,17},{3,0,17}'
                    b'},Error::storage_failure,Mode::first_thr'
                    b'ow,true);\n    negative({{3,0,17},{17,0,1'
                    b'7},{3,0,17}},Error::storage_failure,Mode'
                    b'::first_degraded,true);\n    // Select th'
                    b'e current physical packed page from the '
                    b'independently checked\n    // index, not '
                    b'an arbitrary matching historic byte sequ'
                    b'ence.\n    std::optional<PagedPhysicalRec'
                    b'ord> packed;\n    {\n      const auto view'
                    b'=NativeFilesystemSnapshot::open_image(pr'
                    b'ovider(),indexed);\n      PagedPhysicalIn'
                    b'spection::visit(view,[&](const auto& rec'
                    b'ord){\n        if(record.object_id==(kInd'
                    b'exedInodePageObject|1)) {\n          requ'
                    b'ire(!packed,"packed cache duplicate phys'
                    b'ical page");packed=record;\n        }\n   '
                    b'   });\n    }\n    require(packed && packe'
                    b'd->primary && packed->peer && packed->pr'
                    b'imary!=packed->peer,\n        "packed cac'
                    b'he fixture lacks mirrored page");\n    {\n'
                    b'      auto fault=image(medium->live,unit'
                    b');\n      const auto box=provider(fault);'
                    b'\n      const auto view=NativeFilesystemS'
                    b'napshot::open_image(box,indexed);\n      '
                    b'require(packed->primary<fault->live.size'
                    b'() && packed->peer<fault->live.size(),"p'
                    b'acked cache damage bounds");\n      fault'
                    b'->live[packed->primary]^=std::byte{1};fa'
                    b'ult->live[packed->peer]^=std::byte{1};\n '
                    b'     box->arm(Mode::steady);\n      const'
                    b' std::array<NativeInodeReadRange,2> rows'
                    b'{{{3,0,17},{17,0,17}}};\n      refuses(Er'
                    b'ror::storage_failure,[&]{(void)view.read'
                    b'_inode_ranges(rows,policy);});\n      req'
                    b'uire(box->requested_reads()>0,"packed ca'
                    b'che both-copy damage not observed");\n   '
                    b'   ++refused;\n    }\n    {\n      auto fau'
                    b'lt=image(medium->live,unit);\n      const'
                    b' auto box=provider(fault);\n      const a'
                    b'uto view=NativeFilesystemSnapshot::open_'
                    b'image(box,indexed);\n      fault->unreada'
                    b'ble_offsets[0]=packed->primary;\n      bo'
                    b'x->arm(Mode::prior_degraded);\n      cons'
                    b't std::array<NativeInodeReadRange,3> row'
                    b's{{{3,0,17},{17,0,17},{3,0,17}}};\n      '
                    b'const auto got=view.read_inode_ranges(ro'
                    b'ws,policy);\n      require(got==expected('
                    b'rows) && aggregate(got)=="f8e3d2ad40ca73'
                    b'18e0ad22404339b3b0187d593887a5e3710814b4'
                    b'84e4f980bb" &&\n          !box->revision_'
                    b'checks(),"packed cache known degraded ro'
                    b'ute did not recover exact old bytes");\n '
                    b'     ++positives;\n    }\n    const auto b'
                    b'ox=provider();\n    const auto no_write=['
                    b'&](const auto& call) {\n      bool caught'
                    b'=false;try{call();}catch(const std::runt'
                    b'ime_error&){caught=true;}\n      require('
                    b'caught,"immutable packed cache provider '
                    b'admitted a write");\n    };\n    no_write('
                    b'[&]{box->write_exact(0,files[0]);});\n   '
                    b' no_write([&]{box->flush();});\n    no_wr'
                    b'ite([&]{box->admit_write(medium->extent('
                    b'));});\n    require(positives==13 && refu'
                    b'sed==17 && medium->write_bytes==initial_'
                    b'writes &&\n        medium->flushes==initi'
                    b'al_fences && profile_durable_digest(*med'
                    b'ium)==initial,\n        "packed cache dir'
                    b'ected controls or immutable source diffe'
                    b'r");\n    std::cout<<"indexed_packed_quer'
                    b'y_cache_r0 unit="<<unit<<" positive=13 r'
                    b'efused=17 wrapper_refused=3"\n        <<"'
                    b' source_exact=1 original_order=1 default'
                    b'=unchanged native=NO"<<std::endl;\n  }\n}\n'
                    b'\ntemplate<class Verify>\nvoid profile_ind'
                    b'exed_compaction'
                ),
                (
                    280913,
                    '997c7ec04d9ee4b49a9ccfc0b5bab26bea42af41f5374ac1ee8567e66ec703b7',
                    '7b8d3255fd4728c32148c35a884cb528bb438447',
                    'c6a6ea9080f4c6b75b6bcce202e9054de7628a161c45b2b6971a7b5fbaecb3cc',
                ),
                (
                    298714,
                    '715fc44b309393e5409d9250d34785126142bf62cd6fd4f40359a6cc4e2b0ee6',
                    '9a671614051834f030d8cff42470242033f80b1c',
                    '22561762c630cdf7b72141e9209ca1fa906312784863ae3063ae8eaeb0760b9e',
                ),
            ),
            (
                231215,
                (
                    b'    bool paired_paging=false) {\n  auto o'
                    b'riginal='
                ),
                (
                    b'    bool paired_paging=false,bool paired'
                    b'_cache=false) {\n  require(!paired_paging'
                    b' || !paired_cache,"distinct compact read'
                    b'back experiments");\n  auto original='
                ),
                (
                    298714,
                    '715fc44b309393e5409d9250d34785126142bf62cd6fd4f40359a6cc4e2b0ee6',
                    '9a671614051834f030d8cff42470242033f80b1c',
                    '22561762c630cdf7b72141e9209ca1fa906312784863ae3063ae8eaeb0760b9e',
                ),
                (
                    298822,
                    '892d717035a0c4982e02fb006f22d03e2292e72d460e0005bfcc337218536600',
                    '7fbd64e116ab6dcd437386a5a280489dcd68fd55',
                    '2c02f917bbd9aa3a52001b4e2b1199f603af2060fed7edccc39340e611dc576f',
                ),
            ),
            (
                211543,
                (
                    b'  bool compact_paging=false;\n};'
                ),
                (
                    b'  bool compact_paging=false;\n  bool comp'
                    b'act_cache=false;\n};'
                ),
                (
                    298822,
                    '892d717035a0c4982e02fb006f22d03e2292e72d460e0005bfcc337218536600',
                    '7fbd64e116ab6dcd437386a5a280489dcd68fd55',
                    '2c02f917bbd9aa3a52001b4e2b1199f603af2060fed7edccc39340e611dc576f',
                ),
                (
                    298850,
                    '036c8ab3f35b4f8036b93644e82c656ce7b21bbbe10a22a57337ab09f1c333fc',
                    '0bf420f5d920bee264155b0a99f5fae1bcb493da',
                    'e8a2635e4880994223eee759e65a997e54def22b795cf8790213b871cbbd79c8',
                ),
            ),
            (
                233733,
                (
                    b'    if(paired_paging)require(source_byte'
                    b's==670384128 &&'
                ),
                (
                    b'    if(paired_paging || paired_cache)req'
                    b'uire(source_bytes==670384128 &&'
                ),
                (
                    298850,
                    '036c8ab3f35b4f8036b93644e82c656ce7b21bbbe10a22a57337ab09f1c333fc',
                    '0bf420f5d920bee264155b0a99f5fae1bcb493da',
                    'e8a2635e4880994223eee759e65a997e54def22b795cf8790213b871cbbd79c8',
                ),
                (
                    298866,
                    'fad1cb2283a62f747ba8b20f8ebb8fbbc1c9d4ec41611abcfd8680f4220b6df2',
                    '601127796d5a9e31c9e4967a89d657d17cdcbe87',
                    'def6fee6022b9b69f1c88f43295cb4eca54b0b6f83084d6becc5e56e35ee5aee',
                ),
            ),
            (
                234141,
                (
                    b'  const auto resolve=[&](const auto& id)'
                    b'{return id==target_id?std::shared_ptr<St'
                    b'oreByteIo>{target}:nullptr;};\n  const au'
                    b'to counters=[&] {\n    return std::array<'
                    b'std::uint64_t,8>{target->read_bytes,targ'
                    b'et->read_calls,target->write_bytes,targe'
                    b't->flushes,\n        head->read_bytes,hea'
                    b'd->read_calls,head->write_bytes,head->fl'
                    b'ushes};\n  };\n  const auto steady=[&] {\n '
                    b'   return target->extent()==36913152 && '
                    b'head->extent()==8192 &&\n        profile_'
                    b'durable_digest(*target)=='
                ),
                (
                    b'  const std::shared_ptr<const Ram> mediu'
                    b'm=target;\n  std::shared_ptr<StoreByteIo>'
                    b' readback_target=target;\n  if(paired_cac'
                    b'he) {\n    readback_target=std::make_shar'
                    b'ed<PackedQueryReadOnlyRam>(medium);\n    '
                    b'target.reset();\n  }\n  const auto resolve'
                    b'=[&](const auto& id){return id==target_i'
                    b'd?readback_target:nullptr;};\n  const aut'
                    b'o counters=[&] {\n    return std::array<s'
                    b'td::uint64_t,8>{medium->read_bytes,mediu'
                    b'm->read_calls,medium->write_bytes,medium'
                    b'->flushes,\n        head->read_bytes,head'
                    b'->read_calls,head->write_bytes,head->flu'
                    b'shes};\n  };\n  const auto steady=[&] {\n  '
                    b'  return medium->extent()==36913152 && h'
                    b'ead->extent()==8192 &&\n        profile_d'
                    b'urable_digest(*medium)=='
                ),
                (
                    298866,
                    'fad1cb2283a62f747ba8b20f8ebb8fbbc1c9d4ec41611abcfd8680f4220b6df2',
                    '601127796d5a9e31c9e4967a89d657d17cdcbe87',
                    'def6fee6022b9b69f1c88f43295cb4eca54b0b6f83084d6becc5e56e35ee5aee',
                ),
                (
                    299065,
                    'e6a2322ec80a08cd3cf558d79dd5da0eb89964f34f5e64a3a10291b90ecfeabf',
                    '50c0fc75ea9ea1f8b2fb5d7985d54c87d1444863',
                    '56903b341f58817ca4c2ae1d5116ad06022361ddd04210d31b92bc179e8f9a51',
                ),
            ),
            (
                235380,
                (
                    b'  if(paired_paging)require(steady(),'
                ),
                (
                    b'  if(paired_paging || paired_cache)requi'
                    b're(steady(),'
                ),
                (
                    299065,
                    'e6a2322ec80a08cd3cf558d79dd5da0eb89964f34f5e64a3a10291b90ecfeabf',
                    '50c0fc75ea9ea1f8b2fb5d7985d54c87d1444863',
                    '56903b341f58817ca4c2ae1d5116ad06022361ddd04210d31b92bc179e8f9a51',
                ),
                (
                    299081,
                    '989522732b70ee5e15ff4a92a2a863849888b5a56ed121235d729de5c63c7be5',
                    '6811a5b0df72d2f217ca706686a0a690bf940f7c',
                    '5c9751c55e0cf3372ec0e18cb4f3b9b4b5971f5986000ebb1a38aea6a28a536a',
                ),
            ),
            (
                235745,
                (
                    b'    if(paired_paging) {\n      require(!s'
                    b'elected.info().degraded'
                ),
                (
                    b'    if(paired_paging || paired_cache) {\n'
                    b'      require(!selected.info().degraded'
                ),
                (
                    299081,
                    '989522732b70ee5e15ff4a92a2a863849888b5a56ed121235d729de5c63c7be5',
                    '6811a5b0df72d2f217ca706686a0a690bf940f7c',
                    '5c9751c55e0cf3372ec0e18cb4f3b9b4b5971f5986000ebb1a38aea6a28a536a',
                ),
                (
                    299097,
                    'a9f6fe7eef0521cb65457e7089c04254cfccc72a428b2a20766caf9b7b373f3b',
                    '0da65014f37f36fb9cd8091739c70ab73f3fb279',
                    '47267597beab7cadf77ead58de437204e2c7c4cd15afbfb0bfd39af5903fc4e3',
                ),
            ),
            (
                236019,
                (
                    b'    baseline_parts=verify(selected.files'
                    b'ystem(),*target);'
                ),
                (
                    b'    baseline_parts=verify(selected.files'
                    b'ystem(),*medium);'
                ),
                (
                    299097,
                    'a9f6fe7eef0521cb65457e7089c04254cfccc72a428b2a20766caf9b7b373f3b',
                    '0da65014f37f36fb9cd8091739c70ab73f3fb279',
                    '47267597beab7cadf77ead58de437204e2c7c4cd15afbfb0bfd39af5903fc4e3',
                ),
                (
                    299097,
                    '4851fa32b34520faedf7f59a9e4396e0fbd023cbf6291a3c519eb7b565022939',
                    '8e318c668d8b7e6ff1506f822357f7c7b4ac94ed',
                    '647dc2d8543530fe32cf1a68d85040062aa1dd29c2fded4accb78a37d57d09bc',
                ),
            ),
            (
                236108,
                (
                    b'  if(paired_paging) {\n    require(baseli'
                    b'ne_selection && baseline_parts'
                ),
                (
                    b'  if(paired_paging || paired_cache) {\n  '
                    b'  require(baseline_selection && baseline'
                    b'_parts'
                ),
                (
                    299097,
                    '4851fa32b34520faedf7f59a9e4396e0fbd023cbf6291a3c519eb7b565022939',
                    '8e318c668d8b7e6ff1506f822357f7c7b4ac94ed',
                    '647dc2d8543530fe32cf1a68d85040062aa1dd29c2fded4accb78a37d57d09bc',
                ),
                (
                    299113,
                    'a72370f95a9d7171c9731e37ac2021a0c9ba1d17459b7faa8ea7a852495631a8',
                    '0555d57b50cc4885add692aa9c4f4f1613d272b6',
                    '7e656528bdd2ca7edaf04a91fb669594c980b5bc4bae5d0f14839192f7371dd8',
                ),
            ),
            (
                236264,
                (
                    b'        unchanged_writes(baseline_begin,'
                    b'baseline_end) && steady(),"matched basel'
                    b'ine compact readback differs");\n    // T'
                    b'he first view'
                ),
                (
                    b'        unchanged_writes(baseline_begin,'
                    b'baseline_end) && steady(),"matched basel'
                    b'ine compact readback differs");\n  }\n  if'
                    b'(paired_paging) {\n    // The first view'
                ),
                (
                    299113,
                    'a72370f95a9d7171c9731e37ac2021a0c9ba1d17459b7faa8ea7a852495631a8',
                    '0555d57b50cc4885add692aa9c4f4f1613d272b6',
                    '7e656528bdd2ca7edaf04a91fb669594c980b5bc4bae5d0f14839192f7371dd8',
                ),
                (
                    299139,
                    'f5525a29a7644b641bc0b0ff18dedb149e2c57bf93e7966500fe1c67ce448ba5',
                    '83b7333dd6bc5bb74cecffcd32af3569942466cf',
                    'f7954c308ae97004f0a35779cf84809480c92124ac54f5dc7ba660bb1d8d3b1c',
                ),
            ),
            (
                236912,
                (
                    b'      sorted_parts=verify(selected.files'
                    b'ystem(),*target,true);'
                ),
                (
                    b'      sorted_parts=verify(selected.files'
                    b'ystem(),*medium,true);'
                ),
                (
                    299139,
                    'f5525a29a7644b641bc0b0ff18dedb149e2c57bf93e7966500fe1c67ce448ba5',
                    '83b7333dd6bc5bb74cecffcd32af3569942466cf',
                    'f7954c308ae97004f0a35779cf84809480c92124ac54f5dc7ba660bb1d8d3b1c',
                ),
                (
                    299139,
                    '681e2c936f8129a3bbc5f502f2800a787bc292a8012cf3ef3b2a6e04e9caea24',
                    'c3d1cb5f2c85d0280e1162b8c501fb452d3fe770',
                    '078c7506e35b7bbc9f7c76d7e112c7c76198ab6999b85bbadf78d0fe000f8c2e',
                ),
            ),
            (
                238369,
                (
                    b'  std::cout<<"indexed_compaction_occupan'
                    b'cy stage=source_retired extent_bytes="\n '
                    b'     <<target->extent()+head->extent()<<'
                    b'" retained_source_bytes=0 released_sourc'
                    b'e_bytes="<<source_bytes<<std::endl;\n  st'
                    b'd::cout<<"indexed_compaction_complete so'
                    b'urce="<<source_digest<<" target="<<profi'
                    b'le_durable_digest(*target)\n'
                ),
                (
                    b'  if(paired_cache) {\n    // Compare fres'
                    b'h views on one const, exactly revision-b'
                    b'ound target. Keep\n    // original reques'
                    b't order in both 1024-row arms; never sor'
                    b't the new API.\n    const auto run=[&](st'
                    b'd::string_view label,bool wide,bool cach'
                    b'ed) {\n      const auto begin=counters();'
                    b'\n      auto attached=begin;\n      std::a'
                    b'rray<std::uint64_t,4> parts{};\n      {\n '
                    b'       const auto selected=NativeVolumeH'
                    b'eadView::open(head,volume,resolve);\n    '
                    b'    require(baseline_selection && !selec'
                    b'ted.info().degraded && selected.info().s'
                    b'election==*baseline_selection &&\n       '
                    b'     selected.filesystem().sequence()==s'
                    b'ource_sequence,"matched packed cache sel'
                    b'ector differs");\n        attached=counte'
                    b'rs();\n        parts=verify(selected.file'
                    b'system(),*medium,false,wide,cached);\n   '
                    b'   }\n      const auto end=counters();\n  '
                    b'    require(unchanged_writes(begin,end) '
                    b'&& steady(),"matched packed cache readba'
                    b'ck changed target or selector");\n      s'
                    b'td::cout<<"indexed_compaction_cache arm='
                    b'"<<label<<" files=100000 logical_bytes=1'
                    b'700000"\n          <<" inventory_read_byt'
                    b'es="<<parts[0]<<" inventory_read_calls="'
                    b'<<parts[1]\n          <<" selected_read_b'
                    b'ytes="<<parts[2]<<" selected_read_calls='
                    b'"<<parts[3]\n          <<" target_attach_'
                    b'read_bytes="<<attached[0]-begin[0]<<" ta'
                    b'rget_attach_read_calls="<<attached[1]-be'
                    b'gin[1]\n          <<" head_attach_read_by'
                    b'tes="<<attached[4]-begin[4]<<" head_atta'
                    b'ch_read_calls="<<attached[5]-begin[5]\n  '
                    b'        <<" target_readback_full_bytes="'
                    b'<<end[0]-attached[0]<<" target_readback_'
                    b'full_calls="<<end[1]-attached[1]\n       '
                    b'   <<" target_write_bytes="<<end[2]-begi'
                    b'n[2]<<" target_flushes="<<end[3]-begin[3'
                    b']\n          <<" head_write_bytes="<<end['
                    b'6]-begin[6]<<" head_flushes="<<end[7]-be'
                    b'gin[7]\n          <<" exact=1"<<std::endl'
                    b';\n    };\n    std::cout<<"indexed_compact'
                    b'ion_cache arm=page128_original files=100'
                    b'000 logical_bytes=1700000"\n        <<" i'
                    b'nventory_read_bytes="<<baseline_parts[0]'
                    b'<<" inventory_read_calls="<<baseline_par'
                    b'ts[1]\n        <<" selected_read_bytes="<'
                    b'<baseline_parts[2]<<" selected_read_call'
                    b's="<<baseline_parts[3]\n        <<" targe'
                    b't_attach_read_bytes="<<baseline_attach[0'
                    b']-baseline_begin[0]\n        <<" target_a'
                    b'ttach_read_calls="<<baseline_attach[1]-b'
                    b'aseline_begin[1]\n        <<" head_attach'
                    b'_read_bytes="<<baseline_attach[4]-baseli'
                    b'ne_begin[4]\n        <<" head_attach_read'
                    b'_calls="<<baseline_attach[5]-baseline_be'
                    b'gin[5]\n        <<" target_readback_full_'
                    b'bytes="<<baseline_end[0]-baseline_attach'
                    b'[0]\n        <<" target_readback_full_cal'
                    b'ls="<<baseline_end[1]-baseline_attach[1]'
                    b'\n        <<" target_write_bytes="<<basel'
                    b'ine_end[2]-baseline_begin[2]<<" target_f'
                    b'lushes="<<baseline_end[3]-baseline_begin'
                    b'[3]\n        <<" head_write_bytes="<<base'
                    b'line_end[6]-baseline_begin[6]<<" head_fl'
                    b'ushes="<<baseline_end[7]-baseline_begin['
                    b'7]\n        <<" exact=1"<<std::endl;\n    '
                    b'run("page1024_original",true,false);\n   '
                    b' run("page1024_original_cached_r0",true,'
                    b'true);\n  }\n  std::cout<<"indexed_compact'
                    b'ion_occupancy stage=source_retired exten'
                    b't_bytes="\n      <<medium->extent()+head-'
                    b'>extent()<<" retained_source_bytes=0 rel'
                    b'eased_source_bytes="<<source_bytes<<std:'
                    b':endl;\n  std::cout<<"indexed_compaction_'
                    b'complete source="<<source_digest<<" targ'
                    b'et="<<profile_durable_digest(*medium)\n'
                ),
                (
                    299139,
                    '681e2c936f8129a3bbc5f502f2800a787bc292a8012cf3ef3b2a6e04e9caea24',
                    'c3d1cb5f2c85d0280e1162b8c501fb452d3fe770',
                    '078c7506e35b7bbc9f7c76d7e112c7c76198ab6999b85bbadf78d0fe000f8c2e',
                ),
                (
                    301990,
                    'fb470888a18794dfa0d332bf47fc9bd6c123482de968d55a89a8cd1022ffc385',
                    '234d0859cbce8c4a456690de3370b36608a94a4f',
                    '906ad53d65ee0ef8701de9e73605ff7058bab00673da37f4598630aae9480170',
                ),
            ),
            (
                245774,
                (
                    b'  const auto verify=[&](const NativeFile'
                    b'systemSnapshot& snapshot,const Ram& medi'
                    b'um,bool sorted1024=false) {'
                ),
                (
                    b'  const auto verify=[&](const NativeFile'
                    b'systemSnapshot& snapshot,const Ram& medi'
                    b'um,bool sorted1024=false,\n      bool wid'
                    b'e1024=false,bool packed_cache=false) {'
                ),
                (
                    301990,
                    'fb470888a18794dfa0d332bf47fc9bd6c123482de968d55a89a8cd1022ffc385',
                    '234d0859cbce8c4a456690de3370b36608a94a4f',
                    '906ad53d65ee0ef8701de9e73605ff7058bab00673da37f4598630aae9480170',
                ),
                (
                    302041,
                    '267889ea607e8a4a83ee26537978d929a388c92cba7444daca769094b7eae8fe',
                    '564cc99ed819caf6c1a99f34cbc17cd08fddef34',
                    '601da67164a5011ff53859228e3f3faf6f849600b911d2dd925f44966d44e008',
                ),
            ),
            (
                247492,
                (
                    b'          auto page=sorted1024?snapshot.'
                    b'list_inode_page(parent,cursor,1024):snap'
                    b'shot.list_inode_page(parent,cursor);\n   '
                    b'       if(sorted1024)require'
                ),
                (
                    b'          const bool wide=sorted1024 || '
                    b'wide1024;\n          auto page=wide?snaps'
                    b'hot.list_inode_page(parent,cursor,1024):'
                    b'snapshot.list_inode_page(parent,cursor);'
                    b'\n          if(wide)require'
                ),
                (
                    302041,
                    '267889ea607e8a4a83ee26537978d929a388c92cba7444daca769094b7eae8fe',
                    '564cc99ed819caf6c1a99f34cbc17cd08fddef34',
                    '601da67164a5011ff53859228e3f3faf6f849600b911d2dd925f44966d44e008',
                ),
                (
                    302079,
                    'd27758a5d9e58d4065ae4c71ec3aada8b95b65ae414dd817b2f10ff26f3137d3',
                    '861874ca5f8080ec9eb182d92df6d2275e8eebad',
                    'c37db2da700b525a3ef09470ccbc4bc093f5e5269f106269cf0d331bb39599b2',
                ),
            ),
            (
                249128,
                (
                    b'              contents=snapshot.read_ino'
                    b'de_ranges(ranges);\n            }\n       '
                    b'     require(contents.size()==ranges.siz'
                    b'e(),"Packed reopen returned a different '
                    b'number of reads");'
                ),
                (
                    b'              contents=packed_cache?snap'
                    b'shot.read_inode_ranges(ranges,NativeBatc'
                    b'hReadPolicy::packed_query_cache_r0):\n   '
                    b'               snapshot.read_inode_range'
                    b's(ranges);\n            }\n            req'
                    b'uire(contents.size()==ranges.size(),"Pac'
                    b'ked reopen returned a different number o'
                    b'f reads");'
                ),
                (
                    302079,
                    'd27758a5d9e58d4065ae4c71ec3aada8b95b65ae414dd817b2f10ff26f3137d3',
                    '861874ca5f8080ec9eb182d92df6d2275e8eebad',
                    'c37db2da700b525a3ef09470ccbc4bc093f5e5269f106269cf0d331bb39599b2',
                ),
                (
                    302191,
                    '37f9815b3697771cc80a99a25602b23237431c74738e58a6e7de7b093bf0a70f',
                    '7cd9af3903e2901991a0891daabcf805ab70328b',
                    '9a0338d6d5414cc5626e50311ec87e9ea99c6ba03140d448a7b01cc3e52f3786',
                ),
            ),
            (
                251496,
                (
                    b'profile_indexed_compaction(std::move(bac'
                    b'king),std::move(published),verify,option'
                    b's.compact_paging);'
                ),
                (
                    b'profile_indexed_compaction(std::move(bac'
                    b'king),std::move(published),verify,option'
                    b's.compact_paging,options.compact_cache);'
                ),
                (
                    302191,
                    '37f9815b3697771cc80a99a25602b23237431c74738e58a6e7de7b093bf0a70f',
                    '7cd9af3903e2901991a0891daabcf805ab70328b',
                    '9a0338d6d5414cc5626e50311ec87e9ea99c6ba03140d448a7b01cc3e52f3786',
                ),
                (
                    302213,
                    'd59685b0cf7765ed753e75733fef6dc401cf7f3a037126f6e833b91bcef7039f',
                    'dcf10c29225d0359ded9d8e5ac801f7185ea1d61',
                    'cf3e6fb14347da60905e0e8b5a4c6faae33f9809f2d115a54d8f15c4dae76e1a',
                ),
            ),
            (
                296453,
                (
                    b'    const bool compact_paging=argc>=2 &&'
                    b'\n        std::string_view(argv[1])=="--p'
                    b'rofile-packed-reopen-scale-compact-pagin'
                    b'g";\n    const bool compact_scale=compact'
                    b'_paging || (argc>=2 &&'
                ),
                (
                    b'    if(argc>=2 && std::string_view(argv['
                    b'1])=="--packed-query-cache-r0") {\n      '
                    b'require(argc==2,"invalid packed cache di'
                    b'rected profile");\n      indexed_packed_q'
                    b'uery_cache_r0();return 0;\n    }\n    cons'
                    b't bool compact_cache=argc>=2 &&\n        '
                    b'std::string_view(argv[1])=="--profile-pa'
                    b'cked-reopen-scale-compact-cache-r0";\n   '
                    b' const bool compact_paging=argc>=2 &&\n  '
                    b'      std::string_view(argv[1])=="--prof'
                    b'ile-packed-reopen-scale-compact-paging";'
                    b'\n    const bool compact_scale=compact_ca'
                    b'che || compact_paging || (argc>=2 &&'
                ),
                (
                    302213,
                    'd59685b0cf7765ed753e75733fef6dc401cf7f3a037126f6e833b91bcef7039f',
                    'dcf10c29225d0359ded9d8e5ac801f7185ea1d61',
                    'cf3e6fb14347da60905e0e8b5a4c6faae33f9809f2d115a54d8f15c4dae76e1a',
                ),
                (
                    302547,
                    'd1745abc7e0f67f5b176788fa3b1f8b44de29e492dcaadc7960c2ecb4ad161fb',
                    '5ce7d0c5a71ecfef3fa6e98daaca9ae2125d4e72',
                    '9e8f9299f0e8db1e00230bf8b34ebb16ef4bde646c89d5b4d645da663a56576a',
                ),
            ),
            (
                298884,
                (
                    b'      options.compact_paging=compact_pag'
                    b'ing;\n      profile_indexed_reopen_order'
                ),
                (
                    b'      options.compact_paging=compact_pag'
                    b'ing;\n      options.compact_cache=compact'
                    b'_cache;\n      profile_indexed_reopen_ord'
                    b'er'
                ),
                (
                    302547,
                    'd1745abc7e0f67f5b176788fa3b1f8b44de29e492dcaadc7960c2ecb4ad161fb',
                    '5ce7d0c5a71ecfef3fa6e98daaca9ae2125d4e72',
                    '9e8f9299f0e8db1e00230bf8b34ebb16ef4bde646c89d5b4d645da663a56576a',
                ),
                (
                    302590,
                    'bcbcdebc3ad1690c9158753d0e8494bb9d282d5066e71d2e4daba54e8403dd3c',
                    '58c2d7a81092a10f93247469ed4c2fcaae803e86',
                    'bfc5f520947772754386471817af58d60a4b127c1e89e1c90ab3bde85c0faab4',
                ),
            ),
            (
                213884,
                (
                    b'  void arm(Mode mode) noexcept {mode_=mo'
                    b'de;reads_=revisions_=0;armed_=true;}\n'
                ),
                (
                    b'  void arm(Mode mode) noexcept {mode_=mo'
                    b'de;reads_=revisions_=0;armed_=true;}\n  v'
                    b'oid note_owned_mutation() {\n    require('
                    b'!armed_ && base_revision_==1,"invalid ow'
                    b'ned fixture revision transition");\n    b'
                    b'ase_revision_=2;\n  }\n'
                ),
                (
                    302590,
                    'bcbcdebc3ad1690c9158753d0e8494bb9d282d5066e71d2e4daba54e8403dd3c',
                    '58c2d7a81092a10f93247469ed4c2fcaae803e86',
                    'bfc5f520947772754386471817af58d60a4b127c1e89e1c90ab3bde85c0faab4',
                ),
                (
                    302734,
                    '0cf927a43794dffd20b967214c7b52a93f87a7132c86676be0ea1b7ce112375f',
                    '2ba6a4ba09ec1a6686327ebd82540c77a2f85096',
                    'f052b67c6a34c186337687958aeb048693f6b90ef2fd084b9c40ca2b2b38741b',
                ),
            ),
            (
                214577,
                (
                    b'    if(!armed_)return 1;\n    ++revisions'
                    b'_;'
                ),
                (
                    b'    if(!armed_)return base_revision_;\n  '
                    b'  ++revisions_;'
                ),
                (
                    302734,
                    '0cf927a43794dffd20b967214c7b52a93f87a7132c86676be0ea1b7ce112375f',
                    '2ba6a4ba09ec1a6686327ebd82540c77a2f85096',
                    'f052b67c6a34c186337687958aeb048693f6b90ef2fd084b9c40ca2b2b38741b',
                ),
                (
                    302747,
                    'd2946748009a60adf0c2a5d28278b2e23647b5912cb541de3f2a71238a4df608',
                    '7747e84a7246e073bb44a2add70bd1307668bbbd',
                    '3409e707d85db09290abf1fcfc98f036cc774231600a64f5eeb9d28e83079c3f',
                ),
            ),
            (
                214953,
                (
                    b'    if((mode_==Mode::first_changed && re'
                    b'visions_>1) || (mode_==Mode::after_chang'
                    b'ed && reads_))return 2;\n    return 1;'
                ),
                (
                    b'    if((mode_==Mode::first_changed && re'
                    b'visions_>1) || (mode_==Mode::after_chang'
                    b'ed && reads_))return base_revision_+1;\n '
                    b'   return base_revision_;'
                ),
                (
                    302747,
                    'd2946748009a60adf0c2a5d28278b2e23647b5912cb541de3f2a71238a4df608',
                    '7747e84a7246e073bb44a2add70bd1307668bbbd',
                    '3409e707d85db09290abf1fcfc98f036cc774231600a64f5eeb9d28e83079c3f',
                ),
                (
                    302775,
                    '6e28b59cb1f8d5ecec9d21cf770f78e038baf40daa2b81cc4cc73534ae9cf4e3',
                    '39038f8abfb6e87219230a0662d7de136fbc97c7',
                    '5a2ad579843a9ff6cf13dde6e30307856a1ff8bf1e08930fdb3aae179ea07593',
                ),
            ),
            (
                215782,
                (
                    b'  bool armed_=false;\n  mutable std::size'
                    b'_t reads_=0,revisions_=0;'
                ),
                (
                    b'  bool armed_=false;\n  std::uint64_t bas'
                    b'e_revision_=1;\n  mutable std::size_t rea'
                    b'ds_=0,revisions_=0;'
                ),
                (
                    302775,
                    '6e28b59cb1f8d5ecec9d21cf770f78e038baf40daa2b81cc4cc73534ae9cf4e3',
                    '39038f8abfb6e87219230a0662d7de136fbc97c7',
                    '5a2ad579843a9ff6cf13dde6e30307856a1ff8bf1e08930fdb3aae179ea07593',
                ),
                (
                    302809,
                    '4600a3826fb88c3cdf5bba8fe098e179e3866a3fc8aa247355d6b5ef8b3117c0',
                    '767fb2e829656d57284b5bd361ceb2cdad3fb292',
                    '468774ad16442c17268cc1edd774bf398f75f6482c9d4be8df56b5669da3d896',
                ),
            ),
            (
                221330,
                (
                    b'    const auto initial_writes=medium->wr'
                    b'ite_bytes,initial_fences=medium->flushes'
                    b';'
                ),
                (
                    b'    const auto initial_writes=medium->wr'
                    b'ite_bytes;\n    const auto initial_fences'
                    b'=medium->flushes;'
                ),
                (
                    302809,
                    '4600a3826fb88c3cdf5bba8fe098e179e3866a3fc8aa247355d6b5ef8b3117c0',
                    '767fb2e829656d57284b5bd361ceb2cdad3fb292',
                    '468774ad16442c17268cc1edd774bf398f75f6482c9d4be8df56b5669da3d896',
                ),
                (
                    302825,
                    '64f512f37853f28b63f43f5edd12a2714cbe8b1ccbd375b34d28708fa11e4888',
                    'c4c0ebb6eb474d34f8902b821e93b07cec484a7d',
                    '4169cbb9e046950d5d9252e035e9165ff76d1fb5fbeb79785aa4fff014009a22',
                ),
            ),
            (
                223136,
                (
                    b'        NativeBatchReadPolicy requested='
                    b'policy) {'
                ),
                (
                    b'        NativeBatchReadPolicy requested='
                    b'NativeBatchReadPolicy::packed_query_cach'
                    b'e_r0) {'
                ),
                (
                    302825,
                    '64f512f37853f28b63f43f5edd12a2714cbe8b1ccbd375b34d28708fa11e4888',
                    'c4c0ebb6eb474d34f8902b821e93b07cec484a7d',
                    '4169cbb9e046950d5d9252e035e9165ff76d1fb5fbeb79785aa4fff014009a22',
                ),
                (
                    302863,
                    '2d067bc6b44ba8c8291c93f5933989671e54038fc8328f69564059929188926e',
                    '5d4f6ea211dee90a7ca742b60a55d3ce19507348',
                    '4fed2a10a388b3958a42a31bc9e46e27f230f73e610f6d9d4ab03c05dd8b6933',
                ),
            ),
            (
                229526,
                (
                    b'      fault->live[packed->primary]^=std:'
                    b':byte{1};fault->live[packed->peer]^=std:'
                    b':byte{1};\n      box->arm'
                ),
                (
                    b'      fault->live[packed->primary]^=std:'
                    b':byte{1};fault->live[packed->peer]^=std:'
                    b':byte{1};\n      box->note_owned_mutation'
                    b'();\n      box->arm'
                ),
                (
                    302863,
                    '2d067bc6b44ba8c8291c93f5933989671e54038fc8328f69564059929188926e',
                    '5d4f6ea211dee90a7ca742b60a55d3ce19507348',
                    '4fed2a10a388b3958a42a31bc9e46e27f230f73e610f6d9d4ab03c05dd8b6933',
                ),
                (
                    302897,
                    '8de29b4bb11c4728fea8d22084803f3cf5c6235f0db82e068fff92aabcb89a7f',
                    '4caa4613cddd9b192fec94f64185d4804d32e44c',
                    'e14e274efcd280cdee2621298a230dcc3ffee5359fdd84c54b323c851d10323c',
                ),
            ),
            (
                234498,
                (
                    b'  std::shared_ptr<StoreByteIo> readback_'
                    b'target=target;\n  if(paired_cache) {\n    '
                    b'readback_target=std::make_shared<PackedQ'
                    b'ueryReadOnlyRam>(medium);\n    target.res'
                    b'et();\n  }'
                ),
                (
                    b'  std::shared_ptr<StoreByteIo> readback_'
                    b'target=target;\n  std::shared_ptr<PackedQ'
                    b'ueryReadOnlyRam> cache_owner;\n  if(paire'
                    b'd_cache) {\n    cache_owner=std::make_sha'
                    b'red<PackedQueryReadOnlyRam>(medium);\n   '
                    b' readback_target=cache_owner;\n    target'
                    b'.reset();\n  }'
                ),
                (
                    302897,
                    '8de29b4bb11c4728fea8d22084803f3cf5c6235f0db82e068fff92aabcb89a7f',
                    '4caa4613cddd9b192fec94f64185d4804d32e44c',
                    'e14e274efcd280cdee2621298a230dcc3ffee5359fdd84c54b323c851d10323c',
                ),
                (
                    302981,
                    '5c716b41eb5234e5fb1f7221afb9de2f36e7b98516e3644afb916a23ad527c0a',
                    'b64dcb08ae777f81fda406af9e1a8d5536b46858',
                    'ebcb14ccfade245163f019db483d3af4248ee6fa2e8e571aef1e4e04e40d47f0',
                ),
            ),
            (
                236378,
                (
                    b'    baseline_attach=counters();\n    base'
                    b'line_parts=verify(selected.filesystem(),'
                    b'*medium);'
                ),
                (
                    b'    baseline_attach=counters();\n    if(c'
                    b'ache_owner)cache_owner->arm(PackedQueryR'
                    b'eadOnlyRam::Mode::steady);\n    baseline_'
                    b'parts=verify(selected.filesystem(),*medi'
                    b'um);'
                ),
                (
                    302981,
                    '5c716b41eb5234e5fb1f7221afb9de2f36e7b98516e3644afb916a23ad527c0a',
                    'b64dcb08ae777f81fda406af9e1a8d5536b46858',
                    'ebcb14ccfade245163f019db483d3af4248ee6fa2e8e571aef1e4e04e40d47f0',
                ),
                (
                    303056,
                    'a1215ce3dcce4e61956ea2c85ace015c55d0506ad742ac9078dd948d42a90b1d',
                    'b0749c2b248cc22cc383bf459424772c38f716cf',
                    '98a463279e27873f02642b15a1de0782c8b65f029fe2d8c61fce6f3d2f61c333',
                ),
            ),
            (
                236547,
                (
                    b'  baseline_end=counters();\n  if(paired_p'
                    b'aging || paired_cache) {'
                ),
                (
                    b'  baseline_end=counters();\n  if(cache_ow'
                    b'ner)require(!cache_owner->revision_check'
                    b's(),"original128 entered packed cache po'
                    b'licy");\n  if(paired_paging || paired_cac'
                    b'he) {'
                ),
                (
                    303056,
                    'a1215ce3dcce4e61956ea2c85ace015c55d0506ad742ac9078dd948d42a90b1d',
                    'b0749c2b248cc22cc383bf459424772c38f716cf',
                    '98a463279e27873f02642b15a1de0782c8b65f029fe2d8c61fce6f3d2f61c333',
                ),
                (
                    303157,
                    'd3f6ac3a3502b75794d2f4125e2a12f81123c9ff354027a5b531fc159f4ca7f5',
                    '4baef26770e21e8249747ee37735ff4a00e92d1e',
                    '34d6784742deb82215d59936d8ae47d98951b523006bc3332239ebc6e56b60e4',
                ),
            ),
            (
                239593,
                (
                    b'        attached=counters();\n        par'
                    b'ts=verify(selected.filesystem(),*medium,'
                    b'false,wide,cached);\n      }\n      const '
                    b'auto end=counters();'
                ),
                (
                    b'        attached=counters();\n        req'
                    b'uire(bool(cache_owner),"matched packed c'
                    b'ache owner missing");\n        cache_owne'
                    b'r->arm(PackedQueryReadOnlyRam::Mode::ste'
                    b'ady);\n        parts=verify(selected.file'
                    b'system(),*medium,false,wide,cached);\n   '
                    b'   }\n      const auto end=counters();\n  '
                    b'    // 100 nonempty batches, one admissi'
                    b'on and one final check plus two\n      //'
                    b' checks per requested file. An allocatio'
                    b'n fallback cannot satisfy this.\n      re'
                    b'quire(cache_owner->revision_checks()==(c'
                    b'ached?200200U:0U),"matched packed cache '
                    b'admission count differs");'
                ),
                (
                    303157,
                    'd3f6ac3a3502b75794d2f4125e2a12f81123c9ff354027a5b531fc159f4ca7f5',
                    '4baef26770e21e8249747ee37735ff4a00e92d1e',
                    '34d6784742deb82215d59936d8ae47d98951b523006bc3332239ebc6e56b60e4',
                ),
                (
                    303563,
                    '34173c109562360d2832845436d6cf3726dd617a4cdee55ca76426e9199b8c94',
                    'f5bbb88916552f98357ad1e9e08999247d8fe089',
                    '49c0c7d406b47e0abd3025144dc411361ea22a81093d72e4071565fcc36d76fb',
                ),
            ),
            (
                240740,
                (
                    b'          <<" target_readback_full_bytes'
                    b'="<<end[0]-attached[0]<<" target_readbac'
                    b'k_full_calls="<<end[1]-attached[1]\n     '
                    b'     <<" target_write_bytes="'
                ),
                (
                    b'          <<" target_readback_full_bytes'
                    b'="<<end[0]-attached[0]<<" target_readbac'
                    b'k_full_calls="<<end[1]-attached[1]\n     '
                    b'     <<" head_readback_full_bytes="<<end'
                    b'[4]-attached[4]<<" head_readback_full_ca'
                    b'lls="<<end[5]-attached[5]\n          <<" '
                    b'revision_checks="<<cache_owner->revision'
                    b'_checks()\n          <<" target_write_byt'
                    b'es="'
                ),
                (
                    303563,
                    '34173c109562360d2832845436d6cf3726dd617a4cdee55ca76426e9199b8c94',
                    'f5bbb88916552f98357ad1e9e08999247d8fe089',
                    '49c0c7d406b47e0abd3025144dc411361ea22a81093d72e4071565fcc36d76fb',
                ),
                (
                    303738,
                    '2bb00ee37f5c9ea12bed003334037d5169c162a7dc722ef7671037dcb0c2c69d',
                    '7a9eb57a649b33d3f15af95497034e514c21e41a',
                    '947f10d094aade9cc2606a4de71320e238d815056cf324641c0631c66eddbeea',
                ),
            ),
            (
                241921,
                (
                    b'        <<" target_readback_full_calls="'
                    b'<<baseline_end[1]-baseline_attach[1]\n   '
                    b'     <<" target_write_bytes="'
                ),
                (
                    b'        <<" target_readback_full_calls="'
                    b'<<baseline_end[1]-baseline_attach[1]\n   '
                    b'     <<" head_readback_full_bytes="<<bas'
                    b'eline_end[4]-baseline_attach[4]\n        '
                    b'<<" head_readback_full_calls="<<baseline'
                    b'_end[5]-baseline_attach[5]<<" revision_c'
                    b'hecks=0"\n        <<" target_write_bytes='
                    b'"'
                ),
                (
                    303738,
                    '2bb00ee37f5c9ea12bed003334037d5169c162a7dc722ef7671037dcb0c2c69d',
                    '7a9eb57a649b33d3f15af95497034e514c21e41a',
                    '947f10d094aade9cc2606a4de71320e238d815056cf324641c0631c66eddbeea',
                ),
                (
                    303910,
                    '12ae116e90c44bcd8a209a6e96ecf13d240fb8fbb01e6f21e69b1812b9aca59f',
                    '521e583e6451a181f9d1b3227c43cf50a4ba655c',
                    'b73b9e39de3f462e596ecb5e1b84041c5ff60ac01531df66b8e126bdd9d2fc35',
                ),
            ),
        ),
    ),
}


def packed_query_cache_body_history(role, current, native_row):
    if role not in PACKED_QUERY_CACHE_HISTORY or type(current) is not bytes:
        raise ValueError("PACKED_CACHE_BODY_ROLE")
    old_pin, new_pin, spans = PACKED_QUERY_CACHE_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != new_pin
            or native_row != ("100644", "blob", new_pin[2])):
        raise ValueError("PACKED_CACHE_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(spans):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == old_pin)
    rebuilt = prior
    for offset, old, new, before, after in spans:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_packed_query_cache_v64(gate, raw, static_raw, obs, material_gate):
    """Restore only the five exact prior V58 material bodies for old controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14192122
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    refused = 0
    for role, (_, new_pin, _) in PACKED_QUERY_CACHE_HISTORY.items():
        current = bodies[role]
        old = packed_query_cache_body_history(role, current, rows[role])
        for bad, bad_row in ((old, rows[role]), (current + b"x", rows[role]),
                             (None, rows[role]), (current, None),
                             (current, ("100755", "blob", new_pin[2])),
                             (current, ("100644", "blob", "0" * 40))):
            try:
                packed_query_cache_body_history(role, bad, bad_row)
            except ValueError:
                refused += 1
            else:
                raise AssertionError("foreign packed query cache history admitted")
        bodies[role] = old
        rows[role] = ("100644", "blob", material_gate.native("blob", old))
    need(refused == 30)
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding packed query cache material projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14159466
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 32656
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    changed = set(PACKED_QUERY_CACHE_HISTORY)
    need([row for row in current_doc["material"] if row[0] not in changed] ==
         [row for row in prior_doc["material"] if row[0] not in changed])
    print("CLANG_FS_PACKED_QUERY_CACHE_HISTORY_PURE state=PASS positive=5 refused=30 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


WORKLOAD_PLAN_ROLE = 'docs/WORKLOAD_QUALIFICATION_PLAN.md'
WORKLOAD_PLAN_PIN = (39971, '5a98ec099fcd6ce05fb10acd0fd3e7c63cfc945099b4fe040f96803bee0cb226', '2b46081f11befa6448f215502f23570e9d7052bb', '4ba1f03bcf415395caaa0ff08e45c785e1bf56b823435be3ca8037c7ee4ba9ff')
WORKLOAD_PLAN_SHAPE_BEFORE = 'b5a452931883ac64060621b826a74f76552db1fd4398157b32caac93f0c8e7aa'
WORKLOAD_PLAN_SHAPE_CURRENT = '9293d03ddc3b7e8ad1f8404bb8d4a31c51a771d87bc5071b75295adfa5e7c677'


def workload_plan_role_history(role, current, native_row):
    if type(role) is not str or role != WORKLOAD_PLAN_ROLE or type(current) is not bytes:
        raise ValueError("WORKLOAD_PLAN_BODY_ROLE")
    if (gateway_entry_workflow_pin(current) != WORKLOAD_PLAN_PIN
            or native_row != ("100644", "blob", WORKLOAD_PLAN_PIN[2])):
        raise ValueError("WORKLOAD_PLAN_BODY_ROW")
    return current


def workload_plan_native_shape(rows):
    leaves = [[path, mode, kind] for path, (mode, kind, _) in sorted(rows.items())
              if kind != "tree"]
    return hashlib.sha256((json.dumps(leaves, separators=(",", ":"), ensure_ascii=True,
                                     allow_nan=False) + "\n").encode("ascii")).hexdigest()


def project_workload_plan_v64(gate, raw, static_raw, obs, material_gate, plan_raw):
    """Exact prior current cache/paging observation; only one OTHER native leaf removed."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14192122
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(WORKLOAD_PLAN_ROLE not in bodies and len(rows) == 2415
         and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    row = rows.get(WORKLOAD_PLAN_ROLE)
    need(workload_plan_role_history(WORKLOAD_PLAN_ROLE, plan_raw, row) == plan_raw)
    refused = 0
    for role, body, native_row in ((WORKLOAD_PLAN_ROLE + ".other", plan_raw, row),
                                   (WORKLOAD_PLAN_ROLE, None, row),
                                   (WORKLOAD_PLAN_ROLE, plan_raw + b"x", row),
                                   (WORKLOAD_PLAN_ROLE, plan_raw, None),
                                   (WORKLOAD_PLAN_ROLE, plan_raw, ("100755", "blob", WORKLOAD_PLAN_PIN[2])),
                                   (WORKLOAD_PLAN_ROLE, plan_raw, ("100644", "blob", "0" * 40))):
        try:
            workload_plan_role_history(role, body, native_row)
        except ValueError:
            refused += 1
        else:
            raise AssertionError("foreign workload plan history admitted")
    need(refused == 6)
    del rows[WORKLOAD_PLAN_ROLE]
    need(len(rows) == 2414 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_BEFORE)
    dirs = sorted((path for path, row in rows.items() if row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding workload plan OTHER projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"] == current_doc["counts"]
         and prior_doc["material"] == current_doc["material"]
         and prior_doc["configured"] == current_doc["configured"]
         and prior_doc["options"] == current_doc["options"])
    print("CLANG_FS_WORKLOAD_PLAN_OTHER_HISTORY_PURE state=PASS positive=1 refused=6 "
          "material_unchanged=YES event_admission=NO")
    return prior_obs, current_doc


ZSTD160_TEST_BODY_ROLE = 'tests/test_native_indexed_volume.cpp'
ZSTD160_TEST_PRIOR_PIN = (
    303910,
    '12ae116e90c44bcd8a209a6e96ecf13d240fb8fbb01e6f21e69b1812b9aca59f',
    '521e583e6451a181f9d1b3227c43cf50a4ba655c',
    'b73b9e39de3f462e596ecb5e1b84041c5ff60ac01531df66b8e126bdd9d2fc35',
)
ZSTD160_TEST_CURRENT_PIN = (
    315834,
    '617464a39e813dc81fbbdc851709520de3e9c1f86fe9abbbb1f7d69e3cdf8f19',
    'ff66f3265b028eb1f5d93bc0ddb2afb2201d664e',
    'd6df088c2c27dceeeda0b2bcdbac6d1bebeb03095b003953c57c3bc5c4ed49d5',
)
ZSTD160_TEST_HISTORY = (
    (
        211152,
        (
            b'struct IndexedReopenOptions {\n  '
            b'unsigned failure_unit=4096;\n  bo'
            b'ol measure_phases=false;\n  Packe'
            b'dReadback readback=PackedReadbac'
            b'k::point;\n  bool batched_ingest='
            b'false;\n  bool journaled=false;\n '
            b' std::uint64_t reserved_extent=0'
            b';\n  NativeIndexedDataLayout layo'
            b'ut=NativeIndexedDataLayout::pack'
            b'ed_small_file_inodes;\n  unsigned'
            b' permutation_seed=0;\n  bool comp'
            b'act=false;\n  bool measure_roles='
            b'false;\n  bool compact_paging=fal'
            b'se;\n  bool compact_cache=false;\n'
            b'};'
        ),
        (
            b'struct IndexedReopenOptions {\n  '
            b'unsigned failure_unit=4096;\n  bo'
            b'ol measure_phases=false;\n  Packe'
            b'dReadback readback=PackedReadbac'
            b'k::point;\n  bool batched_ingest='
            b'false;\n  bool journaled=false;\n '
            b' std::uint64_t reserved_extent=0'
            b';\n  NativeIndexedDataLayout layo'
            b'ut=NativeIndexedDataLayout::pack'
            b'ed_small_file_inodes;\n  unsigned'
            b' permutation_seed=0;\n  bool comp'
            b'act=false;\n  bool measure_roles='
            b'false;\n  bool compact_paging=fal'
            b'se;\n  bool compact_cache=false;\n'
            b'  bool compact_recompress=false;'
            b'\n};'
        ),
        (
            303910,
            '12ae116e90c44bcd8a209a6e96ecf13d240fb8fbb01e6f21e69b1812b9aca59f',
            '521e583e6451a181f9d1b3227c43cf50a4ba655c',
            'b73b9e39de3f462e596ecb5e1b84041c5ff60ac01531df66b8e126bdd9d2fc35',
        ),
        (
            303943,
            'fa211bac5a332155b990368221a4c643ffa7b988ceedf1214b75b94dc4554516',
            '5ce51952aea39d34548ee96092cd7cc955dcea15',
            '147246c3b1c7a58e90f10910e9b2da8a2991527af2a5dec5269b39c2d9317538',
        ),
    ),
    (
        231445,
        (
            b'template<class Verify>\nvoid prof'
            b'ile_indexed_compaction(std::shar'
            b'ed_ptr<Ram> backing,NativeFilesy'
            b'stemSnapshot source,const Verify'
            b'& verify,\n    bool paired_paging'
            b'=false,bool paired_cache=false) '
            b'{\n  require(!paired_paging || !p'
            b'aired_cache,"distinct compact re'
            b'adback experiments");\n'
        ),
        (
            b'// Diagnostic over an already in'
            b'dependently verified owned model'
            b'. The checked\n// index supplies '
            b'both stream locations; header by'
            b'tes are observed directly,\n// no'
            b't charged as modeled I/O or used'
            b' as new recovery/publication aut'
            b'hority.\nvoid profile_recompress_'
            b'codecs(std::string_view stage,co'
            b'nst Ram& medium,\n    const Nativ'
            b'eFilesystemSnapshot& snapshot,bo'
            b'ol raw_only) {\n  snapshot.verify'
            b'_all();\n  const auto info=snapsh'
            b'ot.storage_info();\n  require(inf'
            b'o.replicated_checkpoint && !info'
            b'.degraded_root && !info.degraded'
            b'_checkpoint,\n      "recompressio'
            b'n codec census requires verified'
            b' replicas");\n  std::array<std::u'
            b'int64_t,4> count{},stored{};\n  s'
            b'td::uint64_t previous=0,objects='
            b'0,total=0;\n  const auto integer='
            b'[](std::span<const std::byte> by'
            b'tes,std::size_t at,unsigned leng'
            b'th) {\n    require(length && leng'
            b'th<=8 && at<=bytes.size() && len'
            b'gth<=bytes.size()-at,"codec head'
            b'er integer extent");\n    std::ui'
            b'nt64_t result=0;\n    for(unsigne'
            b'd i=0;i<length;++i)result|=std::'
            b'uint64_t(std::to_integer<unsigne'
            b'd>(bytes[at+i]))<<(8*i);\n    ret'
            b'urn result;\n  };\n  (void)PagedPh'
            b'ysicalInspection::visit(snapshot'
            b',[&](const auto& record) {\n    i'
            b'f(!record.object_id)return;\n    '
            b'require(record.object_id>previou'
            b's && record.primary && record.pe'
            b'er && record.primary!=record.pee'
            b'r &&\n        record.header_bytes'
            b'==128 && record.stored_bytes<=kS'
            b'toreMaxObjectBytes,"codec census'
            b' record geometry");\n    previous'
            b'=record.object_id;++objects;\n   '
            b' const std::uint64_t one=128ULL+'
            b'record.stored_bytes,complete=2*o'
            b'ne;\n    std::array<std::array<st'
            b'd::byte,128>,2> headers{};\n    s'
            b'td::array<std::size_t,2> filled{'
            b'};\n    std::uint64_t consumed=0;'
            b'\n    PagedPhysicalInspection::vi'
            b'sit_record_ranges(record,[&](std'
            b'::uint64_t at,std::uint64_t leng'
            b'th) {\n      require(length && at'
            b'<=medium.live.size() && length<='
            b'medium.live.size()-at &&\n       '
            b'   consumed<=complete && length<'
            b'=complete-consumed,"codec census'
            b' replica span bounds");\n      fo'
            b'r(std::size_t copy=0;copy<header'
            b's.size();++copy) {\n        const'
            b' auto start=copy*one;\n        co'
            b'nst auto first=(std::max)(consum'
            b'ed,start),last=(std::min)(consum'
            b'ed+length,start+128);\n        if'
            b'(first>=last)continue;\n        c'
            b'onst auto n=static_cast<std::siz'
            b'e_t>(last-first);\n        requir'
            b'e(first-start==filled[copy] && n'
            b'<=headers[copy].size()-filled[co'
            b'py],"codec census header continu'
            b'ity");\n        const auto from=s'
            b'tatic_cast<std::size_t>(at+first'
            b'-consumed);\n        std::copy_n('
            b'medium.live.begin()+static_cast<'
            b'std::ptrdiff_t>(from),n,\n       '
            b'     headers[copy].begin()+stati'
            b'c_cast<std::ptrdiff_t>(filled[co'
            b'py]));\n        filled[copy]+=n;\n'
            b'      }\n      consumed+=length;\n'
            b'    });\n    require(consumed==co'
            b'mplete && filled[0]==128 && fill'
            b'ed[1]==128 && headers[0]==header'
            b's[1],\n        "codec census mirr'
            b'ored header differs");\n    const'
            b' std::span<const std::byte> head'
            b'er(headers[0]);\n    const auto t'
            b'ag=std::string_view(reinterpret_'
            b'cast<const char*>(header.data())'
            b',8);\n    const auto codec=intege'
            b'r(header,12,4),logical=integer(h'
            b'eader,32,4),encoded=integer(head'
            b'er,36,4);\n    require(tag=="FLTX'
            b'DAT1" && integer(header,8,4)==1 '
            b'&& integer(header,16,8)==record.'
            b'object_id &&\n        integer(hea'
            b'der,24,8)>0 && logical<=kStoreMa'
            b'xObjectBytes && encoded==record.'
            b'stored_bytes &&\n        encoded<'
            b'=logical && codec<count.size() &'
            b'& (!raw_only || codec==0),"codec'
            b' census verified header differs"'
            b');\n    const auto index=static_c'
            b'ast<std::size_t>(codec);\n    req'
            b'uire(total<=medium.extent() && 2'
            b'*encoded<=medium.extent()-total,'
            b'"codec census price overflow");\n'
            b'    ++count[index];stored[index]'
            b'+=2*encoded;total+=2*encoded;\n  '
            b'});\n  require(objects==info.obje'
            b'cts && total==info.stored_payloa'
            b'd_bytes,"codec census complete i'
            b'nventory differs");\n  std::cout<'
            b'<"indexed_recompress_codec_censu'
            b's arm="<<stage<<" objects="<<obj'
            b'ects<<" stored_replica_bytes="<<'
            b'total\n      <<" raw_count="<<cou'
            b'nt[0]<<" zstd_count="<<count[1]<'
            b'<" zero_count="<<count[2]<<" pat'
            b'tern_count="<<count[3]\n      <<"'
            b' raw_replica_bytes="<<stored[0]<'
            b'<" zstd_replica_bytes="<<stored['
            b'1]\n      <<" zero_replica_bytes='
            b'"<<stored[2]<<" pattern_replica_'
            b'bytes="<<stored[3]\n      <<" ver'
            b'ified=1 diagnostic_direct=1"<<st'
            b'd::endl;\n}\ntemplate<class Verify'
            b'>\nvoid profile_indexed_compactio'
            b'n(std::shared_ptr<Ram> backing,N'
            b'ativeFilesystemSnapshot source,c'
            b'onst Verify& verify,\n    bool pa'
            b'ired_paging=false,bool paired_ca'
            b'che=false,bool paired_recompress'
            b'=false) {\n  require(!paired_pagi'
            b'ng || !paired_cache,"distinct co'
            b'mpact readback experiments");\n  '
            b'require(!paired_recompress || (!'
            b'paired_paging && !paired_cache),'
            b'"distinct compact recompression '
            b'experiment");\n'
        ),
        (
            303943,
            'fa211bac5a332155b990368221a4c643ffa7b988ceedf1214b75b94dc4554516',
            '5ce51952aea39d34548ee96092cd7cc955dcea15',
            '147246c3b1c7a58e90f10910e9b2da8a2991527af2a5dec5269b39c2d9317538',
        ),
        (
            308127,
            'fbe04cb741d9705b07643c1cea8158cfb3cccc21f10818522bac1db67dbdbf18',
            '3700bdd86ac5df28d7c7126144e568613c69db28',
            '7ac826e4d2cbc78809506e6da69da6d7aa075bcd2ec9a3feef0c0f23e6bace11',
        ),
    ),
    (
        238257,
        (
            b'    if(paired_paging || paired_c'
            b'ache)require(source_bytes==67038'
            b'4128 &&\n        source_digest=="'
            b'b23fda5be0926f05acbc205e62c739a7'
            b'90fdd155072933618e974b54dcf48403'
            b'" &&\n        parts==std::array<s'
            b'td::uint64_t,4>{1845346824,66190'
            b'0,1751646208,627527},\n        "m'
            b'atched compaction source readbac'
            b'k differs");\n  }'
        ),
        (
            b'    if(paired_paging || paired_c'
            b'ache || paired_recompress)requir'
            b'e(source_bytes==670384128 &&\n   '
            b'     source_digest=="b23fda5be09'
            b'26f05acbc205e62c739a790fdd155072'
            b'933618e974b54dcf48403" &&\n      '
            b'  parts==std::array<std::uint64_'
            b't,4>{1845346824,661900,175164620'
            b'8,627527},\n        "matched comp'
            b'action source readback differs")'
            b';\n  }'
        ),
        (
            308127,
            'fbe04cb741d9705b07643c1cea8158cfb3cccc21f10818522bac1db67dbdbf18',
            '3700bdd86ac5df28d7c7126144e568613c69db28',
            '7ac826e4d2cbc78809506e6da69da6d7aa075bcd2ec9a3feef0c0f23e6bace11',
        ),
        (
            308148,
            'b17a8c030720ca8616b8689b892df8163ef1fbe968e2a4a28f118d9bbd5385aa',
            'fa189c8a7d1b039f3dbc8a54e956c5dc4c8012ad',
            '874e744eb7dfb165bc8ed4bde9a068d57b0ca0cfc7027aa333357cea9415451f',
        ),
    ),
    (
        238583,
        (
            b'  held.reset();\n  require(source'
            b'_lifetime.expired(),"compaction '
            b'kept the retired source image al'
            b'ive");\n  const std::shared_ptr<c'
            b'onst Ram> medium=target;\n'
        ),
        (
            b'  held.reset();\n  require(source'
            b'_lifetime.expired(),"compaction '
            b'kept the retired source image al'
            b'ive");\n  if(paired_recompress) {'
            b'\n    auto selected=std::make_opt'
            b'ional(NativeVolumeHeadView::open'
            b'(head,volume,[&](const auto& id)'
            b'{\n      return id==target_id?std'
            b'::shared_ptr<StoreByteIo>{target'
            b'}:nullptr;\n    }));\n    require('
            b'selected->info().selection.epoch'
            b'==2 && selected->filesystem().se'
            b'quence()==source_sequence,\n     '
            b'   "independent selector reopen '
            b'changed the compacted namespace"'
            b');\n    const auto baseline=verif'
            b'y(selected->filesystem(),*target'
            b');\n    constexpr StoreCompressio'
            b'nOptions encoding{StoreCompressi'
            b'onMode::automatic,3,true,false};'
            b'\n    require(store_zstd_availabl'
            b'e() && store_zstd_version()==106'
            b'00,"exact Zstd160 private evalua'
            b'tion required");\n    const auto '
            b'raw_digest=profile_durable_diges'
            b't(*target),prior_head=profile_du'
            b'rable_digest(*head);\n    require'
            b'(!selected->info().degraded && s'
            b'elected->info().selection.image_'
            b'identity==target_id &&\n        b'
            b'aseline==std::array<std::uint64_'
            b't,4>{1434067464,560846,137214361'
            b'6,534985} &&\n        target->ext'
            b'ent()==36913152 && head->extent('
            b')==8192 &&\n        raw_digest=="'
            b'4e523f42dd853adb78767a893de2c468'
            b'679fb172ae970803f99cfd499f1e329c'
            b'" &&\n        prior_head=="243761'
            b'bd808680111381f605cec1f84529dc57'
            b'713c1b7d4eceadc3d379b54961",\n   '
            b'     "matched recompression raw '
            b'compact baseline differs");\n    '
            b'const auto raw_info=selected->fi'
            b'lesystem().storage_info();\n    p'
            b'rofile_recompress_codecs("raw",*'
            b'target,selected->filesystem(),tr'
            b'ue);\n    const auto raw_writes=t'
            b'arget->write_bytes,head_writes=h'
            b'ead->write_bytes;\n    const auto'
            b' raw_fences=target->flushes,head'
            b'_fences=head->flushes;\n    const'
            b' auto still_raw=[&] {\n      retu'
            b'rn target->extent()==36913152 &&'
            b' target->write_bytes==raw_writes'
            b' && profile_durable_digest(*targ'
            b'et)==raw_digest;\n    };\n    cons'
            b't auto still_head=[&] {\n      re'
            b'turn head->extent()==8192 && hea'
            b'd->write_bytes==head_writes && p'
            b'rofile_durable_digest(*head)==pr'
            b'ior_head;\n    };\n    auto recomp'
            b'ressed=std::make_shared<Ram>(Ram'
            b'::FlushMode::undo_journal);\n    '
            b'recompressed->failure_unit=targe'
            b't->failure_unit;recompressed->ca'
            b'pacity=target->capacity;\n    con'
            b'st auto new_id=identity_for(93);'
            b'\n    const auto candidate=[&] {\n'
            b'      const IndexedProfilePhase '
            b'reading("recompression_source",t'
            b'rue,*target);\n      const Indexe'
            b'dProfilePhase writing("recompres'
            b'sion_target",true,*recompressed)'
            b';\n      auto snapshot=NativeFile'
            b'systemWriter::recompress(selecte'
            b'd->filesystem(),recompressed,new'
            b'_id,encoding,{}).snapshot();\n   '
            b'   reading.report();writing.repo'
            b'rt();return snapshot;\n    }();\n '
            b'   require(still_raw() && still_'
            b'head() && target->flushes==raw_f'
            b'ences && head->flushes==head_fen'
            b'ces,\n        "private recompress'
            b'ion changed the retained source '
            b'or selector");\n    profile_index'
            b'ed_space("recompressed",*recompr'
            b'essed,candidate);\n    const auto'
            b' candidate_digest=profile_durabl'
            b'e_digest(*recompressed);\n    {\n '
            b'     const auto independently_op'
            b'ened=NativeFilesystemSnapshot::o'
            b'pen_image(recompressed,candidate'
            b'.image_storage());\n      require'
            b'(independently_opened.sequence()'
            b'==source_sequence && independent'
            b'ly_opened.identity()==new_id &&\n'
            b'          independently_opened.s'
            b'torage_info().objects==raw_info.'
            b'objects &&\n          independent'
            b'ly_opened.storage_info().logical'
            b'_bytes==raw_info.logical_bytes,\n'
            b'          "independent recompres'
            b'sed image inventory differs");\n '
            b'     const IndexedProfilePhase r'
            b'eadback("recompression_private_r'
            b'eadback",true,*recompressed);\n  '
            b'    (void)verify(independently_o'
            b'pened,*recompressed);readback.re'
            b'port();\n      profile_recompress'
            b'_codecs("automatic_level3",*reco'
            b'mpressed,independently_opened,fa'
            b'lse);\n    }\n    require(still_ra'
            b'w() && still_head() && profile_d'
            b'urable_digest(*recompressed)==ca'
            b'ndidate_digest,\n        "indepen'
            b'dent recompressed readback chang'
            b'ed an owned image");\n    {\n     '
            b' const IndexedProfilePhase raw_r'
            b'esume("recompression_resume_sour'
            b'ce",true,*target);\n      const I'
            b'ndexedProfilePhase head_resume("'
            b'recompression_resume_head",true,'
            b'*recompressed,head.get());\n     '
            b' auto owner=NativeVolumeHeadWrit'
            b'er::resume(head,volume,2,selecte'
            b'd->filesystem());\n      raw_resu'
            b'me.report();head_resume.report()'
            b';\n      require(still_raw() && s'
            b'till_head() && target->flushes=='
            b'raw_fences+1 && head->flushes==h'
            b'ead_fences+1 &&\n          owner.'
            b'info().selection==selected->info'
            b'().selection && !owner.info().de'
            b'graded,\n          "healthy raw s'
            b'elector resume changed bytes or '
            b'fence schedule");\n      const au'
            b'to candidate_fences=recompressed'
            b'->flushes,candidate_writes=recom'
            b'pressed->write_bytes;\n      cons'
            b't IndexedProfilePhase raw_select'
            b'ion("recompression_selection_sou'
            b'rce",true,*target);\n      const '
            b'IndexedProfilePhase new_selectio'
            b'n("recompression_selection",true'
            b',*recompressed,head.get());\n    '
            b'  const auto chosen=owner.publis'
            b'h_compacted(selected->filesystem'
            b'(),candidate);\n      new_selecti'
            b'on.report();raw_selection.report'
            b'();\n      require(!chosen.degrad'
            b'ed && chosen.selection.epoch==3 '
            b'&& chosen.selection.image_identi'
            b'ty==new_id &&\n          chosen.s'
            b'election.namespace_sequence==sou'
            b'rce_sequence && still_raw() && t'
            b'arget->flushes==raw_fences+1 &&\n'
            b'          recompressed->write_by'
            b'tes==candidate_writes && recompr'
            b'essed->flushes==candidate_fences'
            b'+1 &&\n          head->write_byte'
            b's==head_writes+8192 && head->flu'
            b'shes==head_fences+3 &&\n         '
            b' profile_durable_digest(*recompr'
            b'essed)==candidate_digest,"recomp'
            b'ression selector publication dif'
            b'fers");\n    }\n    const auto fin'
            b'al_head=profile_durable_digest(*'
            b'head);\n    require(final_head!=p'
            b'rior_head && head->extent()==819'
            b'2 && still_raw(),"new recompress'
            b'ion selector not durable");\n    '
            b'{\n      const auto chosen=Native'
            b'VolumeHeadView::open(head,volume'
            b',[&](const auto& id){\n        re'
            b'turn id==new_id?std::shared_ptr<'
            b'StoreByteIo>{recompressed}:nullp'
            b'tr;\n      });\n      require(!cho'
            b'sen.info().degraded && chosen.in'
            b'fo().selection.epoch==3 &&\n     '
            b'     chosen.info().selection.ima'
            b'ge_identity==new_id && chosen.fi'
            b'lesystem().sequence()==source_se'
            b'quence,\n          "independent r'
            b'ecompression selector differs");'
            b'\n      const IndexedProfilePhase'
            b' readback("recompression_selecte'
            b'd_readback",true,*recompressed,h'
            b'ead.get());\n      (void)verify(c'
            b'hosen.filesystem(),*recompressed'
            b');readback.report();\n    }\n    c'
            b'onst auto retained_parts=verify('
            b'selected->filesystem(),*target);'
            b'\n    require(retained_parts==bas'
            b'eline && still_raw() && profile_'
            b'durable_digest(*recompressed)==c'
            b'andidate_digest &&\n        profi'
            b'le_durable_digest(*head)==final_'
            b'head,"retained or selected recom'
            b'pression readback differs");\n   '
            b' const auto raw_extent=target->e'
            b'xtent(),candidate_extent=recompr'
            b'essed->extent();\n    const auto '
            b'retained_source=std::weak_ptr<Ra'
            b'm>(target);\n    std::cout<<"inde'
            b'xed_recompress_price raw_extent='
            b'"<<raw_extent<<" recompressed_ex'
            b'tent="<<candidate_extent\n       '
            b' <<" head_extent="<<head->extent'
            b'()<<" selected_with_raw_extent="'
            b'<<raw_extent+candidate_extent+he'
            b'ad->extent()\n        <<" raw_liv'
            b'e_capacity="<<target->live.capac'
            b'ity()<<" selected_live_capacity='
            b'"<<recompressed->live.capacity()'
            b'\n        <<" logical_files=10000'
            b'0 logical_bytes=1700000 smaller='
            b'"<<(candidate_extent<raw_extent)'
            b'<<std::endl;\n    selected.reset('
            b');target.reset();\n    require(re'
            b'tained_source.expired(),"recompr'
            b'ession retained retired raw imag'
            b'e");\n    std::cout<<"indexed_rec'
            b'ompress_complete source="<<sourc'
            b'e_digest<<" raw_compact="<<raw_d'
            b'igest\n        <<" raw_head="<<pr'
            b'ior_head<<" recompressed="<<cand'
            b'idate_digest<<" head="<<final_he'
            b'ad\n        <<" extent_after_reti'
            b're="<<candidate_extent+head->ext'
            b'ent()<<" exact=1 zstd_version=10'
            b'600 native=NO"<<std::endl;\n    r'
            b'eturn;\n  }\n  const std::shared_p'
            b'tr<const Ram> medium=target;\n'
        ),
        (
            308148,
            'b17a8c030720ca8616b8689b892df8163ef1fbe968e2a4a28f118d9bbd5385aa',
            'fa189c8a7d1b039f3dbc8a54e956c5dc4c8012ad',
            '874e744eb7dfb165bc8ed4bde9a068d57b0ca0cfc7027aa333357cea9415451f',
        ),
        (
            315448,
            'd4332e13ae32e781b52d652ab0555b0c9caef1752377ee22d597297fccde1c33',
            '4a32275f3929dc29b46abd0551b06fcbea94a19e',
            '4401ec990e82a5b396b9d75e6042664f0b9008dfee65bfd8efe0737da374c64a',
        ),
    ),
    (
        264350,
        (
            b'    profile_indexed_compaction(s'
            b'td::move(backing),std::move(publ'
            b'ished),verify,options.compact_pa'
            b'ging,options.compact_cache);\n'
        ),
        (
            b'    profile_indexed_compaction(s'
            b'td::move(backing),std::move(publ'
            b'ished),verify,\n        options.c'
            b'ompact_paging,options.compact_ca'
            b'che,options.compact_recompress);'
            b'\n'
        ),
        (
            315448,
            'd4332e13ae32e781b52d652ab0555b0c9caef1752377ee22d597297fccde1c33',
            '4a32275f3929dc29b46abd0551b06fcbea94a19e',
            '4401ec990e82a5b396b9d75e6042664f0b9008dfee65bfd8efe0737da374c64a',
        ),
        (
            315484,
            '27b8b55150fa8a267f97edf56bbd74d4d952b85c5d14afb140a38f6b83b31691',
            '132dfc5b86a63256bcbd540aa030bf13581e9b6b',
            'd6913c1ef968796d798981dda1284d3c233bea4547366b485fcda20432815ef5',
        ),
    ),
    (
        309539,
        (
            b'    const bool compact_cache=arg'
            b'c>=2 &&\n        std::string_view'
            b'(argv[1])=="--profile-packed-reo'
            b'pen-scale-compact-cache-r0";\n   '
            b' const bool compact_paging=argc>'
            b'=2 &&\n        std::string_view(a'
            b'rgv[1])=="--profile-packed-reope'
            b'n-scale-compact-paging";\n    con'
            b'st bool compact_scale=compact_ca'
            b'che || compact_paging || (argc>='
            b'2 &&\n        std::string_view(ar'
            b'gv[1])=="--profile-packed-reopen'
            b'-scale-compact");\n    if(compact'
            b'_scale)require(argc==8 && std::s'
            b'tring_view(argv[2])=="100000" &&'
            b'\n        std::string_view(argv[3'
            b'])=="4096" && std::string_view(a'
            b'rgv[4])=="paged_batch" &&\n      '
            b'  std::string_view(argv[5])=="ba'
            b'tched" && std::string_view(argv['
            b'6])=="permuted" &&\n        std::'
            b'string_view(argv[7])=="journaled'
            b'","invalid matched scale compact'
            b'ion profile");\n'
        ),
        (
            b'    const bool compact_recompres'
            b's=argc>=2 &&\n        std::string'
            b'_view(argv[1])=="--profile-packe'
            b'd-reopen-scale-compact-recompres'
            b's";\n    const bool compact_cache'
            b'=argc>=2 &&\n        std::string_'
            b'view(argv[1])=="--profile-packed'
            b'-reopen-scale-compact-cache-r0";'
            b'\n    const bool compact_paging=a'
            b'rgc>=2 &&\n        std::string_vi'
            b'ew(argv[1])=="--profile-packed-r'
            b'eopen-scale-compact-paging";\n   '
            b' const bool compact_scale=compac'
            b't_recompress || compact_cache ||'
            b' compact_paging || (argc>=2 &&\n '
            b'       std::string_view(argv[1])'
            b'=="--profile-packed-reopen-scale'
            b'-compact");\n    if(compact_scale'
            b')require(argc==8 && std::string_'
            b'view(argv[2])=="100000" &&\n     '
            b'   std::string_view(argv[3])=="4'
            b'096" && std::string_view(argv[4]'
            b')=="paged_batch" &&\n        std:'
            b':string_view(argv[5])=="batched"'
            b' && std::string_view(argv[6])=="'
            b'permuted" &&\n        std::string'
            b'_view(argv[7])=="journaled","inv'
            b'alid matched scale compaction pr'
            b'ofile");\n    if(compact_recompre'
            b'ss)require(store_zstd_available('
            b') && store_zstd_version()==10600'
            b',\n        "exact Zstd160 private'
            b' evaluation required");\n'
        ),
        (
            315484,
            '27b8b55150fa8a267f97edf56bbd74d4d952b85c5d14afb140a38f6b83b31691',
            '132dfc5b86a63256bcbd540aa030bf13581e9b6b',
            'd6913c1ef968796d798981dda1284d3c233bea4547366b485fcda20432815ef5',
        ),
        (
            315781,
            '8d61384a3e6bdd9b1751b66f0588ce098ed7e9f3539a8e15ff1417bad214ec63',
            '3a082c04d2e880fbbd6de27b20705eb98fa124e3',
            'f8f8e31008acb36bb9be58b83f6dffbb72bc19dfb9f745fe4367e96081744144',
        ),
    ),
    (
        312038,
        (
            b'      options.compact=compact_sc'
            b'ale;\n      options.compact_pagin'
            b'g=compact_paging;\n      options.'
            b'compact_cache=compact_cache;\n'
        ),
        (
            b'      options.compact=compact_sc'
            b'ale;\n      options.compact_pagin'
            b'g=compact_paging;\n      options.'
            b'compact_cache=compact_cache;\n   '
            b'   options.compact_recompress=co'
            b'mpact_recompress;\n'
        ),
        (
            315781,
            '8d61384a3e6bdd9b1751b66f0588ce098ed7e9f3539a8e15ff1417bad214ec63',
            '3a082c04d2e880fbbd6de27b20705eb98fa124e3',
            'f8f8e31008acb36bb9be58b83f6dffbb72bc19dfb9f745fe4367e96081744144',
        ),
        (
            315834,
            '617464a39e813dc81fbbdc851709520de3e9c1f86fe9abbbb1f7d69e3cdf8f19',
            'ff66f3265b028eb1f5d93bc0ddb2afb2201d664e',
            'd6df088c2c27dceeeda0b2bcdbac6d1bebeb03095b003953c57c3bc5c4ed49d5',
        ),
    ),
)


def zstd160_test_body_history(role, current, native_row):
    if type(role) is not str or role != ZSTD160_TEST_BODY_ROLE or type(current) is not bytes:
        raise ValueError("ZSTD160_TEST_BODY_ROLE")
    if (gateway_entry_workflow_pin(current) != ZSTD160_TEST_CURRENT_PIN
            or native_row != ("100644", "blob", ZSTD160_TEST_CURRENT_PIN[2])):
        raise ValueError("ZSTD160_TEST_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(ZSTD160_TEST_HISTORY):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == ZSTD160_TEST_PRIOR_PIN)
    rebuilt = prior
    for offset, old, new, before, after in ZSTD160_TEST_HISTORY:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_zstd160_test_v65(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior test body for previous material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14204046
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    role = ZSTD160_TEST_BODY_ROLE
    current = bodies[role]
    row = rows[role]
    prior = zstd160_test_body_history(role, current, row)
    flipped = bytes([current[0] ^ 1]) + current[1:]
    cases = (
        (role + ".other", current, row, "ZSTD160_TEST_BODY_ROLE"),
        (role, None, row, "ZSTD160_TEST_BODY_ROLE"),
        (role, prior, row, "ZSTD160_TEST_BODY_ROW"),
        (role, flipped, row, "ZSTD160_TEST_BODY_ROW"),
        (role, current + b"x", row, "ZSTD160_TEST_BODY_ROW"),
        (role, current, ("100755", "blob", ZSTD160_TEST_CURRENT_PIN[2]), "ZSTD160_TEST_BODY_ROW"),
        (role, current, ("100644", "blob", "0" * 40), "ZSTD160_TEST_BODY_ROW"),
    )
    refused = 0
    for name, body, native_row, reason in cases:
        try:
            zstd160_test_body_history(name, body, native_row)
        except ValueError as error:
            need(str(error) == reason)
            refused += 1
        else:
            raise AssertionError("foreign Zstd160 test history admitted")
    need(refused == 7)
    bodies[role] = prior
    rows[role] = ("100644", "blob", material_gate.native("blob", prior))
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding Zstd160 test-only material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14192122
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 11924
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] != role] ==
         [item for item in prior_doc["material"] if item[0] != role])
    print("CLANG_FS_ZSTD160_TEST_ONLY_HISTORY_PURE state=PASS positive=1 refused=7 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


DOMAIN_TEST_BODY_ROLE = 'tests/test_native_indexed_volume.cpp'
DOMAIN_TEST_PRIOR_PIN = (
    315834,
    '617464a39e813dc81fbbdc851709520de3e9c1f86fe9abbbb1f7d69e3cdf8f19',
    'ff66f3265b028eb1f5d93bc0ddb2afb2201d664e',
    'd6df088c2c27dceeeda0b2bcdbac6d1bebeb03095b003953c57c3bc5c4ed49d5',
)
DOMAIN_TEST_CURRENT_PIN = (
    327243,
    '2e25d4d5e91282a81d106dd92ba9ebecb173ef5ab28ae11fdaf5bef1499b3795',
    'a7ad1d86b4991e4b2dff131affc9d500f7697484',
    'b3f8abf1d402311bf45e918fa6fcd036bea43333c66e844fad8ecadb63e0496d',
)
DOMAIN_TEST_HISTORY = (
    (
        211600,
        (
            b'  bool compact_recompress=false;'
            b'\n};'
        ),
        (
            b'  bool compact_recompress=false;'
            b'\n  bool compact_domain_census=fa'
            b'lse;\n};'
        ),
        (
            315834,
            '617464a39e813dc81fbbdc851709520de3e9c1f86fe9abbbb1f7d69e3cdf8f19',
            'ff66f3265b028eb1f5d93bc0ddb2afb2201d664e',
            'd6df088c2c27dceeeda0b2bcdbac6d1bebeb03095b003953c57c3bc5c4ed49d5',
        ),
        (
            315870,
            '8be3f8bd26696ea50d238a917ba2224f0d0a1357c100e50e8b25de6f3dceedd1',
            'bd230024455f89bdc9a4665d9804bc80677eb233',
            '16bae0cdd2d849b297bc1d79b6a146aa6e1576c35c72234abf89ff9b232b31bd',
        ),
    ),
    (
        212436,
        (
            b'void profile_indexed_space(std::'
            b'string_view stage,const Ram& bac'
            b'king,const NativeFilesystemSnaps'
            b'hot& snapshot) {'
        ),
        (
            b'struct IndexedProfileSpace {\n  s'
            b'td::uint64_t extent=0,end=0,root'
            b'_region=0,tree=0,record=0,paddin'
            b'g=0;\n};\nvoid profile_indexed_spa'
            b'ce(std::string_view stage,const '
            b'Ram& backing,const NativeFilesys'
            b'temSnapshot& snapshot,\n    Index'
            b'edProfileSpace* observed=nullptr'
            b') {'
        ),
        (
            315870,
            '8be3f8bd26696ea50d238a917ba2224f0d0a1357c100e50e8b25de6f3dceedd1',
            'bd230024455f89bdc9a4665d9804bc80677eb233',
            '16bae0cdd2d849b297bc1d79b6a146aa6e1576c35c72234abf89ff9b232b31bd',
        ),
        (
            316017,
            'd4343f4a1c44d78a2a0955daf2f4c6c594b63c9b23eae0123b6482d214b15bcb',
            '082be337809a0807c00af9fb69159bcd200ed9af',
            'b43bbd8b8f37516be972b3ea24ae48abf4852b91c53dad6cba79c33f580d64c1',
        ),
    ),
    (
        213056,
        (
            b'  require(counted<=layout.end &&'
            b' layout.end<=backing.extent(),"i'
            b'ndexed compaction footprint exce'
            b'eds the backing");\n  std::cout'
        ),
        (
            b'  require(counted<=layout.end &&'
            b' layout.end<=backing.extent(),"i'
            b'ndexed compaction footprint exce'
            b'eds the backing");\n  if(observed'
            b')*observed={backing.extent(),lay'
            b'out.end,layout.root_region_bytes'
            b',tree_bytes,record_bytes,layout.'
            b'end-counted};\n  std::cout'
        ),
        (
            316017,
            'd4343f4a1c44d78a2a0955daf2f4c6c594b63c9b23eae0123b6482d214b15bcb',
            '082be337809a0807c00af9fb69159bcd200ed9af',
            'b43bbd8b8f37516be972b3ea24ae48abf4852b91c53dad6cba79c33f580d64c1',
        ),
        (
            316140,
            'ca399aeb83c24650683e379328689f45286a396d43dc329fe96168a963e63237',
            '75d41468aa900f70a134dcf286cb9880c0e6b516',
            '9469f37023d25bfd21044a99097e5e82a048e630df8b37c4b8367404af5d8fa7',
        ),
    ),
    (
        231751,
        (
            b'// Diagnostic over an already in'
            b'dependently verified owned model'
            b'. The checked\n'
        ),
        (
            b'// Fixed-domain accounting of ex'
            b'isting checked records, not a ne'
            b'w wire parser.\n// IDs and ordina'
            b'l rules come from the maintained'
            b' version-one object domains.\nenu'
            b'm class ProfileDomain : std::siz'
            b'e_t {\n  store_index,namespace_ro'
            b'ot,standalone_inode,packed_inode'
            b',name_index,data,lifetime,retire'
            b'ment,\n  bad_domain,bad_ordinal\n}'
            b';\nconstexpr ProfileDomain profil'
            b'e_recompress_domain(std::uint64_'
            b't id) noexcept {\n  if(!id)return'
            b' ProfileDomain::store_index;\n  i'
            b'f(id==1)return ProfileDomain::na'
            b'mespace_root;\n  constexpr auto o'
            b'rdinal_mask=(std::uint64_t{1}<<6'
            b'1)-1;\n  const auto domain=id>>61'
            b';\n  if(!domain || domain==7)retu'
            b'rn ProfileDomain::bad_domain;\n  '
            b'if(!(id&ordinal_mask) && domain!'
            b'=3)return ProfileDomain::bad_ord'
            b'inal;\n  switch(domain) {\n    cas'
            b'e 1:return ProfileDomain::data;\n'
            b'    case 2:return ProfileDomain:'
            b':lifetime;\n    case 3:return Pro'
            b'fileDomain::name_index;\n    case'
            b' 4:return ProfileDomain::standal'
            b'one_inode;\n    case 5:return Pro'
            b'fileDomain::retirement;\n    case'
            b' 6:return ProfileDomain::packed_'
            b'inode;\n    default:return Profil'
            b'eDomain::bad_domain;\n  }\n}\nvoid '
            b'profile_recompress_domain_contro'
            b'ls() {\n  constexpr std::array<st'
            b'd::pair<std::uint64_t,ProfileDom'
            b'ain>,18> controls{{\n    {0ULL,Pr'
            b'ofileDomain::store_index},\n    {'
            b'1ULL,ProfileDomain::namespace_ro'
            b'ot},\n    {2305843009213693953ULL'
            b',ProfileDomain::data},\n    {4611'
            b'686018427387907ULL,ProfileDomain'
            b'::lifetime},\n    {69175290276410'
            b'81856ULL,ProfileDomain::name_ind'
            b'ex},\n    {6917529027641081857ULL'
            b',ProfileDomain::name_index},\n   '
            b' {9223372036854775809ULL,Profile'
            b'Domain::standalone_inode},\n    {'
            b'11529215046068469761ULL,ProfileD'
            b'omain::retirement},\n    {1383505'
            b'8055282163713ULL,ProfileDomain::'
            b'packed_inode},\n    {161409010644'
            b'95857663ULL,ProfileDomain::packe'
            b'd_inode},\n    {2ULL,ProfileDomai'
            b'n::bad_domain},\n    {23058430092'
            b'13693952ULL,ProfileDomain::bad_o'
            b'rdinal},\n    {461168601842738790'
            b'4ULL,ProfileDomain::bad_ordinal}'
            b',\n    {9223372036854775808ULL,Pr'
            b'ofileDomain::bad_ordinal},\n    {'
            b'11529215046068469760ULL,ProfileD'
            b'omain::bad_ordinal},\n    {138350'
            b'58055282163712ULL,ProfileDomain:'
            b':bad_ordinal},\n    {161409010644'
            b'95857665ULL,ProfileDomain::bad_d'
            b'omain},\n    {1844674407370955161'
            b'5ULL,ProfileDomain::bad_domain},'
            b'\n  }};\n  unsigned positive=0,ref'
            b'used=0;\n  for(const auto& [id,ex'
            b'pected]:controls) {\n    const au'
            b'to actual=profile_recompress_dom'
            b'ain(id);\n    require(actual==exp'
            b'ected,"recompression domain clas'
            b'sifier control differs");\n    if'
            b'(actual==ProfileDomain::bad_doma'
            b'in || actual==ProfileDomain::bad'
            b'_ordinal)++refused;\n    else ++p'
            b'ositive;\n  }\n  require(positive='
            b'=10 && refused==8,"recompression'
            b' domain classifier control roste'
            b'r differs");\n}\nstruct ProfileDom'
            b'ainRow {\n  std::uint64_t objects'
            b'=0,logical=0,stored=0,headers=0;'
            b'\n  std::array<std::uint64_t,4> c'
            b'odec_count{},codec_stored{};\n};\n'
            b'struct ProfileDomainCensus {\n  s'
            b'td::array<ProfileDomainRow,8> ro'
            b'ws{};\n  std::uint64_t tree_pages'
            b'=0,tree_page_bytes=0,tree_replic'
            b'a_bytes=0;\n  bool complete=false'
            b';\n};\nvoid profile_domain_add(std'
            b'::uint64_t& value,std::uint64_t '
            b'increment,std::uint64_t cap) {\n '
            b' require(value<=cap && increment'
            b'<=cap-value,"recompression domai'
            b'n scalar bound");\n  value+=incre'
            b'ment;\n}\nvoid profile_domain_emit'
            b'(std::string_view stage,const Pr'
            b'ofileDomainCensus& census) {\n  c'
            b'onstexpr std::array<std::string_'
            b'view,8> names{{\n      "store_ind'
            b'ex","namespace","standalone_inod'
            b'e","packed_inode","name_index","'
            b'data","lifetime","retirement"}};'
            b'\n  for(std::size_t i=0;i<names.s'
            b'ize();++i) {\n    const auto& row'
            b'=census.rows[i];\n    std::cout<<'
            b'"indexed_recompress_domain_censu'
            b's arm="<<stage<<" domain="<<name'
            b's[i]\n        <<" objects="<<row.'
            b'objects<<" logical_object_bytes='
            b'"<<row.logical\n        <<" recor'
            b'd_stored_replica_bytes="<<row.st'
            b'ored<<" record_header_replica_by'
            b'tes="<<row.headers\n        <<" r'
            b'ecord_replica_bytes="<<row.store'
            b'd+row.headers\n        <<" raw_co'
            b'unt="<<row.codec_count[0]<<" zst'
            b'd_count="<<row.codec_count[1]\n  '
            b'      <<" zero_count="<<row.code'
            b'c_count[2]<<" pattern_count="<<r'
            b'ow.codec_count[3]\n        <<" ra'
            b'w_replica_bytes="<<row.codec_sto'
            b'red[0]<<" zstd_replica_bytes="<<'
            b'row.codec_stored[1]\n        <<" '
            b'zero_replica_bytes="<<row.codec_'
            b'stored[2]<<" pattern_replica_byt'
            b'es="<<row.codec_stored[3]\n      '
            b'  <<" tree_pages="<<(i?0:census.'
            b'tree_pages)<<" tree_page_bytes="'
            b'<<(i?0:census.tree_page_bytes)\n '
            b'       <<" tree_replica_bytes="<'
            b'<(i?0:census.tree_replica_bytes)'
            b'<<std::endl;\n  }\n}\n\n// Diagnosti'
            b'c over an already independently '
            b'verified owned model. The checke'
            b'd\n'
        ),
        (
            316140,
            'ca399aeb83c24650683e379328689f45286a396d43dc329fe96168a963e63237',
            '75d41468aa900f70a134dcf286cb9880c0e6b516',
            '9469f37023d25bfd21044a99097e5e82a048e630df8b37c4b8367404af5d8fa7',
        ),
        (
            320416,
            '8161b8c96fb2039ec2f8a7f1304e6dc681b2f2e298e8866e3a4e1a58ca766949',
            'cf827c2fd73241b068863b5b93cc762c7ea7d195',
            '4dc432a46f661d6dc1ebcd4aefdd85e89e6eef778ef4d6dfb21cadf726e16eb0',
        ),
    ),
    (
        236259,
        (
            b'void profile_recompress_codecs(s'
            b'td::string_view stage,const Ram&'
            b' medium,\n    const NativeFilesys'
            b'temSnapshot& snapshot,bool raw_o'
            b'nly) {'
        ),
        (
            b'void profile_recompress_codecs(s'
            b'td::string_view stage,const Ram&'
            b' medium,\n    const NativeFilesys'
            b'temSnapshot& snapshot,bool raw_o'
            b'nly,\n    ProfileDomainCensus* do'
            b'mains=nullptr,const IndexedProfi'
            b'leSpace* space=nullptr) {'
        ),
        (
            320416,
            '8161b8c96fb2039ec2f8a7f1304e6dc681b2f2e298e8866e3a4e1a58ca766949',
            'cf827c2fd73241b068863b5b93cc762c7ea7d195',
            '4dc432a46f661d6dc1ebcd4aefdd85e89e6eef778ef4d6dfb21cadf726e16eb0',
        ),
        (
            320499,
            '05ba0f7521810898be2e4ed96a203122e6ee298eadb9cda0d615459c9039b73b',
            'd3d021da402739d1405f2e1d74ebf64cef4ff6bf',
            'c14f34823dba5f3a8adc6665a77b462f98c35868be7d22749178669c10c4a606',
        ),
    ),
    (
        236699,
        (
            b'  std::array<std::uint64_t,4> co'
            b'unt{},stored{};\n  std::uint64_t '
            b'previous=0,objects=0,total=0;'
        ),
        (
            b'  require((domains==nullptr)==(s'
            b'pace==nullptr),"recompression do'
            b'main census scope differs");\n  s'
            b'td::uint64_t domain_objects_cap='
            b'0,domain_logical_cap=0;\n  const '
            b'auto domain_physical_cap=medium.'
            b'extent();\n  if(domains) {\n    re'
            b'quire(!domains->complete && std:'
            b':in_range<std::uint64_t>(info.ob'
            b'jects),"recompression domain own'
            b'er differs");\n    domain_objects'
            b'_cap=static_cast<std::uint64_t>('
            b'info.objects);\n    require(domai'
            b'n_objects_cap<=(std::numeric_lim'
            b'its<std::uint64_t>::max)()/kStor'
            b'eMaxObjectBytes,\n        "recomp'
            b'ression domain logical bound");\n'
            b'    domain_logical_cap=domain_ob'
            b'jects_cap*kStoreMaxObjectBytes;\n'
            b'    require(info.logical_bytes<='
            b'domain_logical_cap,"recompressio'
            b'n domain logical inventory bound'
            b'");\n  }\n  std::array<std::uint64'
            b'_t,4> count{},stored{};\n  std::u'
            b'int64_t previous=0,objects=0,tot'
            b'al=0;'
        ),
        (
            320499,
            '05ba0f7521810898be2e4ed96a203122e6ee298eadb9cda0d615459c9039b73b',
            'd3d021da402739d1405f2e1d74ebf64cef4ff6bf',
            'c14f34823dba5f3a8adc6665a77b462f98c35868be7d22749178669c10c4a606',
        ),
        (
            321211,
            '72b52f83e1256c4f62ba6a524cd694cdb8bf6502a3f3a2921531a72c24149fa3',
            '6e18dc46960052a93c520c3d58ffccd495749d58',
            'cf21fcc74e77a4833d4f0715034298396c7d9cbbfd8e8b4e6d866bfec23c1ccb',
        ),
    ),
    (
        237863,
        (
            b'  (void)PagedPhysicalInspection:'
            b':visit(snapshot,[&](const auto& '
            b'record) {\n    if(!record.object_'
            b'id)return;\n    require(record.ob'
            b'ject_id>previous'
        ),
        (
            b'  const auto layout=PagedPhysica'
            b'lInspection::visit(snapshot,[&]('
            b'const auto& record) {\n    if(!re'
            b'cord.object_id) {\n      if(domai'
            b'ns) {\n        require(record.pri'
            b'mary && record.peer && record.pr'
            b'imary!=record.peer && !record.he'
            b'ader_bytes &&\n            (recor'
            b'd.stored_bytes==1024 || record.s'
            b'tored_bytes==4096),"recompressio'
            b'n domain tree geometry");\n      '
            b'  if(!domains->tree_pages)domain'
            b's->tree_page_bytes=record.stored'
            b'_bytes;\n        require(domains-'
            b'>tree_page_bytes==record.stored_'
            b'bytes,"recompression domain mixe'
            b'd tree page extent");\n        co'
            b'nst auto paid=std::uint64_t{2}*r'
            b'ecord.stored_bytes;\n        prof'
            b'ile_domain_add(domains->tree_pag'
            b'es,1,domain_physical_cap/paid);\n'
            b'        profile_domain_add(domai'
            b'ns->tree_replica_bytes,paid,doma'
            b'in_physical_cap);\n      }\n      '
            b'return;\n    }\n    require(record'
            b'.object_id>previous'
        ),
        (
            321211,
            '72b52f83e1256c4f62ba6a524cd694cdb8bf6502a3f3a2921531a72c24149fa3',
            '6e18dc46960052a93c520c3d58ffccd495749d58',
            'cf21fcc74e77a4833d4f0715034298396c7d9cbbfd8e8b4e6d866bfec23c1ccb',
        ),
        (
            321886,
            'bce736d84277ed404e2b68f62632ea2389e6bc679771c8fb99e8bf90ee7303a9',
            '8e08381c49768418e408ea48bac2a11319d92d37',
            '46d1b59430399a64ed6d9ea7829eb91e5567c70366902acb8657c442b4675b8a',
        ),
    ),
    (
        240921,
        (
            b'    ++count[index];stored[index]'
            b'+=2*encoded;total+=2*encoded;\n  '
            b'});\n  require(objects==info.obje'
            b'cts && total==info.stored_payloa'
            b'd_bytes,"codec census complete i'
            b'nventory differs");'
        ),
        (
            b'    ++count[index];stored[index]'
            b'+=2*encoded;total+=2*encoded;\n  '
            b'  if(domains) {\n      const auto'
            b' domain=profile_recompress_domai'
            b'n(record.object_id);\n      requi'
            b're(domain!=ProfileDomain::bad_do'
            b'main,"recompression domain ID DO'
            b'MAIN");\n      require(domain!=Pr'
            b'ofileDomain::bad_ordinal,"recomp'
            b'ression domain ID ORDINAL");\n   '
            b'   const auto lane=static_cast<s'
            b'td::size_t>(domain);\n      requi'
            b're(lane && lane<domains->rows.si'
            b'ze(),"recompression domain objec'
            b't lane differs");\n      auto& ta'
            b'lly=domains->rows[lane];\n      p'
            b'rofile_domain_add(tally.objects,'
            b'1,domain_objects_cap);\n      pro'
            b'file_domain_add(tally.logical,lo'
            b'gical,domain_logical_cap);\n     '
            b' profile_domain_add(tally.stored'
            b',std::uint64_t{2}*encoded,domain'
            b'_physical_cap);\n      profile_do'
            b'main_add(tally.headers,256,domai'
            b'n_physical_cap);\n      profile_d'
            b'omain_add(tally.codec_count[inde'
            b'x],1,domain_objects_cap);\n      '
            b'profile_domain_add(tally.codec_s'
            b'tored[index],std::uint64_t{2}*en'
            b'coded,domain_physical_cap);\n    '
            b'}\n  });\n  require(objects==info.'
            b'objects && total==info.stored_pa'
            b'yload_bytes,"codec census comple'
            b'te inventory differs");\n  if(dom'
            b'ains) {\n    ProfileDomainRow all'
            b'{};\n    require(domains->tree_pa'
            b'ges && domains->tree_page_bytes '
            b'&&\n        domains->tree_pages<='
            b'domain_physical_cap/(2*domains->'
            b'tree_page_bytes) &&\n        doma'
            b'ins->tree_pages*2*domains->tree_'
            b'page_bytes==domains->tree_replic'
            b'a_bytes,\n        "recompression '
            b'domain tree price differs");\n   '
            b' for(std::size_t lane=1;lane<dom'
            b'ains->rows.size();++lane) {\n    '
            b'  const auto& tally=domains->row'
            b's[lane];\n      profile_domain_ad'
            b'd(all.objects,tally.objects,doma'
            b'in_objects_cap);\n      profile_d'
            b'omain_add(all.logical,tally.logi'
            b'cal,domain_logical_cap);\n      p'
            b'rofile_domain_add(all.stored,tal'
            b'ly.stored,domain_physical_cap);\n'
            b'      profile_domain_add(all.hea'
            b'ders,tally.headers,domain_physic'
            b'al_cap);\n      std::uint64_t lan'
            b'e_objects=0,lane_stored=0;\n     '
            b' for(std::size_t c=0;c<count.siz'
            b'e();++c) {\n        profile_domai'
            b'n_add(lane_objects,tally.codec_c'
            b'ount[c],domain_objects_cap);\n   '
            b'     profile_domain_add(lane_sto'
            b'red,tally.codec_stored[c],domain'
            b'_physical_cap);\n        profile_'
            b'domain_add(all.codec_count[c],ta'
            b'lly.codec_count[c],domain_object'
            b's_cap);\n        profile_domain_a'
            b'dd(all.codec_stored[c],tally.cod'
            b'ec_stored[c],domain_physical_cap'
            b');\n      }\n      require(lane_ob'
            b'jects==tally.objects && lane_sto'
            b'red==tally.stored &&\n          t'
            b'ally.objects<=domain_physical_ca'
            b'p/256 && tally.headers==tally.ob'
            b'jects*256 &&\n          tally.sto'
            b'red<=domain_physical_cap-tally.h'
            b'eaders,"recompression domain lan'
            b'e price differs");\n    }\n    req'
            b'uire(all.objects==objects && all'
            b'.logical==info.logical_bytes && '
            b'all.stored==total &&\n        all'
            b'.codec_count==count && all.codec'
            b'_stored==stored && all.objects<='
            b'domain_physical_cap/256 &&\n     '
            b'   all.headers==all.objects*256,'
            b'"recompression domain inventory '
            b'differs");\n    std::uint64_t rec'
            b'ord_paid=all.stored;\n    profile'
            b'_domain_add(record_paid,all.head'
            b'ers,domain_physical_cap);\n    st'
            b'd::uint64_t image_paid=layout.ro'
            b'ot_region_bytes;\n    profile_dom'
            b'ain_add(image_paid,domains->tree'
            b'_replica_bytes,domain_physical_c'
            b'ap);\n    profile_domain_add(imag'
            b'e_paid,record_paid,domain_physic'
            b'al_cap);\n    require(layout.root'
            b'_region_bytes==kPagedStoreCheckp'
            b'ointWriteBytes && layout.end==in'
            b'fo.physical_end &&\n        layou'
            b't.end<=domain_physical_cap && im'
            b'age_paid<=layout.end && space->e'
            b'xtent==domain_physical_cap &&\n  '
            b'      space->end==layout.end && '
            b'space->root_region==layout.root_'
            b'region_bytes &&\n        space->t'
            b'ree==domains->tree_replica_bytes'
            b' && space->record==record_paid &'
            b'&\n        space->padding==layout'
            b'.end-image_paid,"recompression d'
            b'omain complete image price diffe'
            b'rs");\n    domains->complete=true'
            b';\n  }'
        ),
        (
            321886,
            'bce736d84277ed404e2b68f62632ea2389e6bc679771c8fb99e8bf90ee7303a9',
            '8e08381c49768418e408ea48bac2a11319d92d37',
            '46d1b59430399a64ed6d9ea7829eb91e5567c70366902acb8657c442b4675b8a',
        ),
        (
            325328,
            'e39009905380a7ebdc65015d3e14d4456389c5a6c7a16df3083ce31ba232d99d',
            '3f292c4ccaca70e2575236eafb7acb4a17496479',
            'bce20a07df13977774b7bbe29838f5ac658a8efc2d8f94424d2d1d9566516cd0',
        ),
    ),
    (
        245120,
        (
            b'    bool paired_paging=false,boo'
            b'l paired_cache=false,bool paired'
            b'_recompress=false) {\n  require(!'
            b'paired_paging || !paired_cache,"'
            b'distinct compact readback experi'
            b'ments");\n  require(!paired_recom'
            b'press || (!paired_paging && !pai'
            b'red_cache),"distinct compact rec'
            b'ompression experiment");'
        ),
        (
            b'    bool paired_paging=false,boo'
            b'l paired_cache=false,bool paired'
            b'_recompress=false,bool paired_do'
            b'mains=false) {\n  require(!paired'
            b'_paging || !paired_cache,"distin'
            b'ct compact readback experiments"'
            b');\n  require(!paired_recompress '
            b'|| (!paired_paging && !paired_ca'
            b'che),"distinct compact recompres'
            b'sion experiment");\n  require(!pa'
            b'ired_domains || paired_recompres'
            b's,"domain census requires exact '
            b'paired recompression");\n  Indexe'
            b'dProfileSpace raw_space{};'
        ),
        (
            325328,
            'e39009905380a7ebdc65015d3e14d4456389c5a6c7a16df3083ce31ba232d99d',
            '3f292c4ccaca70e2575236eafb7acb4a17496479',
            'bce20a07df13977774b7bbe29838f5ac658a8efc2d8f94424d2d1d9566516cd0',
        ),
        (
            325490,
            '900470855c6ec50c28cf853e033117bf0d8f7a0ee6fbed54d3f1d9c4dc6c1668',
            'd4518fa49387c557ebb8c872826fc5e0fd880cec',
            '6bf6c8316a204f95eccf79d95f8bc2b38870c49df018ee9fc24869293311bfcf',
        ),
    ),
    (
        246679,
        (
            b'    profile_indexed_space("compa'
            b'cted",*target,compacted);'
        ),
        (
            b'    profile_indexed_space("compa'
            b'cted",*target,compacted,paired_d'
            b'omains?&raw_space:nullptr);'
        ),
        (
            325490,
            '900470855c6ec50c28cf853e033117bf0d8f7a0ee6fbed54d3f1d9c4dc6c1668',
            'd4518fa49387c557ebb8c872826fc5e0fd880cec',
            '6bf6c8316a204f95eccf79d95f8bc2b38870c49df018ee9fc24869293311bfcf',
        ),
        (
            325524,
            '04c6111bd749459bd6409b3bbda5eeeacea4c3e1a310932399af9bfdf4c05d7a',
            '0f4d205a04836dd3d859a1eb95f5463b3b66b1ad',
            'b27787d086a083235d5010cee22e9f218b499920ccaa8c7ff4836271b055ef84',
        ),
    ),
    (
        249613,
        (
            b'    const auto raw_info=selected'
            b'->filesystem().storage_info();\n '
            b'   profile_recompress_codecs("ra'
            b'w",*target,selected->filesystem('
            b'),true);'
        ),
        (
            b'    const auto raw_info=selected'
            b'->filesystem().storage_info();\n '
            b'   ProfileDomainCensus raw_censu'
            b's{},automatic_census{};\n    prof'
            b'ile_recompress_codecs("raw",*tar'
            b'get,selected->filesystem(),true,'
            b'\n        paired_domains?&raw_cen'
            b'sus:nullptr,paired_domains?&raw_'
            b'space:nullptr);'
        ),
        (
            325524,
            '04c6111bd749459bd6409b3bbda5eeeacea4c3e1a310932399af9bfdf4c05d7a',
            '0f4d205a04836dd3d859a1eb95f5463b3b66b1ad',
            'b27787d086a083235d5010cee22e9f218b499920ccaa8c7ff4836271b055ef84',
        ),
        (
            325659,
            '7a7b5d7064e9166405284ac7967aaed501bdede6d5fa31495a72501339269822',
            '74402bed4ed25a3c63d1d4e05a3901c6b54c8429',
            'd3a8cbc622b1857c29045920b36d514e71f0118a72e57886872f9714d0e002b9',
        ),
    ),
    (
        251111,
        (
            b'    profile_indexed_space("recom'
            b'pressed",*recompressed,candidate'
            b');'
        ),
        (
            b'    IndexedProfileSpace automati'
            b'c_space{};\n    profile_indexed_s'
            b'pace("recompressed",*recompresse'
            b'd,candidate,paired_domains?&auto'
            b'matic_space:nullptr);'
        ),
        (
            325659,
            '7a7b5d7064e9166405284ac7967aaed501bdede6d5fa31495a72501339269822',
            '74402bed4ed25a3c63d1d4e05a3901c6b54c8429',
            'd3a8cbc622b1857c29045920b36d514e71f0118a72e57886872f9714d0e002b9',
        ),
        (
            325742,
            'c66b260035e0aaf70f69b3d1ef430937626de545c4368dd5b7485fb2712a08a8',
            'a99d05e92a3eaabcb9b3be371b7b5c5d159d3b12',
            '0be5f5d25fb01ad7129c914283877a0babdc3372f679f8492324469acbf40bcc',
        ),
    ),
    (
        251955,
        (
            b'      profile_recompress_codecs('
            b'"automatic_level3",*recompressed'
            b',independently_opened,false);\n  '
            b'  }\n    require(still_raw()'
        ),
        (
            b'      profile_recompress_codecs('
            b'"automatic_level3",*recompressed'
            b',independently_opened,false,\n   '
            b'       paired_domains?&automatic'
            b'_census:nullptr,paired_domains?&'
            b'automatic_space:nullptr);\n    }\n'
            b'    if(paired_domains) {\n      r'
            b'equire(raw_census.complete && au'
            b'tomatic_census.complete,"recompr'
            b'ession domain census incomplete"'
            b');\n      for(std::size_t lane=1;'
            b'lane<raw_census.rows.size();++la'
            b'ne)\n        require(raw_census.r'
            b'ows[lane].objects==automatic_cen'
            b'sus.rows[lane].objects &&\n      '
            b'      raw_census.rows[lane].logi'
            b'cal==automatic_census.rows[lane]'
            b'.logical,\n            "recompres'
            b'sion changed the domain inventor'
            b'y");\n    }\n    require(still_raw'
            b'()'
        ),
        (
            325742,
            'c66b260035e0aaf70f69b3d1ef430937626de545c4368dd5b7485fb2712a08a8',
            'a99d05e92a3eaabcb9b3be371b7b5c5d159d3b12',
            '0be5f5d25fb01ad7129c914283877a0babdc3372f679f8492324469acbf40bcc',
        ),
        (
            326261,
            'cb3958b5b71e70e1abb4ddb6ced0bb06b2eb44a3c1d1d27956aeba61ca4a0960',
            '0aafe1ea886e08e829d6c7e1b3529ebafb3aa42c',
            '0509060e6807c8ea36b31c65af3b95d6819fce37c6cf6e6ecdbc78e49f3e192a',
        ),
    ),
    (
        256277,
        (
            b'        <<" extent_after_retire='
            b'"<<candidate_extent+head->extent'
            b'()<<" exact=1 zstd_version=10600'
            b' native=NO"<<std::endl;\n    retu'
            b'rn;'
        ),
        (
            b'        <<" extent_after_retire='
            b'"<<candidate_extent+head->extent'
            b'()<<" exact=1 zstd_version=10600'
            b' native=NO"<<std::endl;\n    if(p'
            b'aired_domains) {\n      profile_d'
            b'omain_emit("raw",raw_census);\n  '
            b'    profile_domain_emit("automat'
            b'ic_level3",automatic_census);\n  '
            b'    std::cout<<"indexed_recompre'
            b'ss_domain_complete controls_posi'
            b'tive=10 controls_refused=8 rows='
            b'16"\n          <<" objects="<<raw'
            b'_info.objects<<" logical_object_'
            b'bytes="<<raw_info.logical_bytes\n'
            b'          <<" raw_complete="<<ra'
            b'w_extent+head->extent()<<" autom'
            b'atic_complete="<<candidate_exten'
            b't+head->extent()\n          <<" r'
            b'etained_overlap="<<raw_extent+ca'
            b'ndidate_extent+head->extent()\n  '
            b'        <<" head_extent="<<head-'
            b'>extent()<<" domain_inventory_eq'
            b'ual=1 verified=1 extra_model_io='
            b'0 native=NO"<<std::endl;\n    }\n '
            b'   return;'
        ),
        (
            326261,
            'cb3958b5b71e70e1abb4ddb6ced0bb06b2eb44a3c1d1d27956aeba61ca4a0960',
            '0aafe1ea886e08e829d6c7e1b3529ebafb3aa42c',
            '0509060e6807c8ea36b31c65af3b95d6819fce37c6cf6e6ecdbc78e49f3e192a',
        ),
        (
            326908,
            '5d32ed0b039392085796b9fe9a9a501a8289abe2c871d6201a7eb989b2259acc',
            'd2332a71dfe22048da01293c73ea5f1ad2f249c2',
            '1ca0a0bfe9d79857d816d04edcc1e235cc5e7271641e8a6763d67123cc083109',
        ),
    ),
    (
        275503,
        (
            b'        options.compact_paging,o'
            b'ptions.compact_cache,options.com'
            b'pact_recompress);'
        ),
        (
            b'        options.compact_paging,o'
            b'ptions.compact_cache,options.com'
            b'pact_recompress,options.compact_'
            b'domain_census);'
        ),
        (
            326908,
            '5d32ed0b039392085796b9fe9a9a501a8289abe2c871d6201a7eb989b2259acc',
            'd2332a71dfe22048da01293c73ea5f1ad2f249c2',
            '1ca0a0bfe9d79857d816d04edcc1e235cc5e7271641e8a6763d67123cc083109',
        ),
        (
            326938,
            'cdeb554fd23db1bbb9bd3a29d9e48575e89c144c3b66bb8522547db947da29c2',
            'c1f30e040901946e1a8df0c432fbd325338be530',
            '9276856982df89b3f4bef832c4d201dc76899bc2de69d998e9e959ab79763f5d',
        ),
    ),
    (
        320643,
        (
            b'    const bool compact_recompres'
            b's=argc>=2 &&\n        std::string'
            b'_view(argv[1])=="--profile-packe'
            b'd-reopen-scale-compact-recompres'
            b's";'
        ),
        (
            b'    const bool compact_domain_ce'
            b'nsus=argc>=2 &&\n        std::str'
            b'ing_view(argv[1])=="--profile-pa'
            b'cked-reopen-scale-compact-recomp'
            b'ress-domain-census-r0";\n    cons'
            b't bool compact_recompress=compac'
            b't_domain_census || (argc>=2 &&\n '
            b'       std::string_view(argv[1])'
            b'=="--profile-packed-reopen-scale'
            b'-compact-recompress");'
        ),
        (
            326938,
            'cdeb554fd23db1bbb9bd3a29d9e48575e89c144c3b66bb8522547db947da29c2',
            'c1f30e040901946e1a8df0c432fbd325338be530',
            '9276856982df89b3f4bef832c4d201dc76899bc2de69d998e9e959ab79763f5d',
        ),
        (
            327117,
            'b1acec6fd31ad2777ad7febe1aeb29e307a3b75fab97873c0089bea69698ccc4',
            '83c26a85530fc0e896bad028b41a5d30b985cf07',
            'c93484c7f5b877834b1ce07c8b229d684b321afc0b4618a398d00e799c085f67',
        ),
    ),
    (
        321727,
        (
            b'    if(compact_recompress)requir'
            b'e(store_zstd_available() && stor'
            b'e_zstd_version()==10600,\n       '
            b' "exact Zstd160 private evaluati'
            b'on required");\n    if(compact_sc'
            b'ale'
        ),
        (
            b'    if(compact_recompress)requir'
            b'e(store_zstd_available() && stor'
            b'e_zstd_version()==10600,\n       '
            b' "exact Zstd160 private evaluati'
            b'on required");\n    if(compact_do'
            b'main_census)profile_recompress_d'
            b'omain_controls();\n    if(compact'
            b'_scale'
        ),
        (
            327117,
            'b1acec6fd31ad2777ad7febe1aeb29e307a3b75fab97873c0089bea69698ccc4',
            '83c26a85530fc0e896bad028b41a5d30b985cf07',
            'c93484c7f5b877834b1ce07c8b229d684b321afc0b4618a398d00e799c085f67',
        ),
        (
            327184,
            'd2888a3a4e42d77899ff7dfa69f5b988673cc80d389f50ca53b786c62d5f330e',
            'b846a20a7940d56dfefa2d39c86a3dc24ed6e69c',
            'f01aeffec419f9f9ee03ba29eb99227411863512395f1af95e938bc385e65eae',
        ),
    ),
    (
        323513,
        (
            b'      options.compact_recompress'
            b'=compact_recompress;\n      profi'
            b'le_indexed_reopen_order'
        ),
        (
            b'      options.compact_recompress'
            b'=compact_recompress;\n      optio'
            b'ns.compact_domain_census=compact'
            b'_domain_census;\n      profile_in'
            b'dexed_reopen_order'
        ),
        (
            327184,
            'd2888a3a4e42d77899ff7dfa69f5b988673cc80d389f50ca53b786c62d5f330e',
            'b846a20a7940d56dfefa2d39c86a3dc24ed6e69c',
            'f01aeffec419f9f9ee03ba29eb99227411863512395f1af95e938bc385e65eae',
        ),
        (
            327243,
            '2e25d4d5e91282a81d106dd92ba9ebecb173ef5ab28ae11fdaf5bef1499b3795',
            'a7ad1d86b4991e4b2dff131affc9d500f7697484',
            'b3f8abf1d402311bf45e918fa6fcd036bea43333c66e844fad8ecadb63e0496d',
        ),
    ),
)


def domain_test_body_history(role, current, native_row):
    if type(role) is not str or role != DOMAIN_TEST_BODY_ROLE or type(current) is not bytes:
        raise ValueError("DOMAIN_TEST_BODY_ROLE")
    if (gateway_entry_workflow_pin(current) != DOMAIN_TEST_CURRENT_PIN
            or native_row != ("100644", "blob", DOMAIN_TEST_CURRENT_PIN[2])):
        raise ValueError("DOMAIN_TEST_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(DOMAIN_TEST_HISTORY):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == DOMAIN_TEST_PRIOR_PIN)
    rebuilt = prior
    for offset, old, new, before, after in DOMAIN_TEST_HISTORY:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_domain_test_v66(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior test body for previous material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14215455
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    role = DOMAIN_TEST_BODY_ROLE
    current = bodies[role]
    row = rows[role]
    prior = domain_test_body_history(role, current, row)
    flipped = bytes([current[0] ^ 1]) + current[1:]
    cases = (
        (role + ".other", current, row, "DOMAIN_TEST_BODY_ROLE"),
        (role, None, row, "DOMAIN_TEST_BODY_ROLE"),
        (role, prior, row, "DOMAIN_TEST_BODY_ROW"),
        (role, flipped, row, "DOMAIN_TEST_BODY_ROW"),
        (role, current + b"x", row, "DOMAIN_TEST_BODY_ROW"),
        (role, current, ("100755", "blob", DOMAIN_TEST_CURRENT_PIN[2]), "DOMAIN_TEST_BODY_ROW"),
        (role, current, ("100644", "blob", "0" * 40), "DOMAIN_TEST_BODY_ROW"),
    )
    refused = 0
    for name, body, native_row, reason in cases:
        try:
            domain_test_body_history(name, body, native_row)
        except ValueError as error:
            need(str(error) == reason)
            refused += 1
        else:
            raise AssertionError("foreign domain census test history admitted")
    need(refused == 7)
    bodies[role] = prior
    rows[role] = ("100644", "blob", material_gate.native("blob", prior))
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding domain census test-only material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14204046
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 11409
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] != role] ==
         [item for item in prior_doc["material"] if item[0] != role])
    print("CLANG_FS_DOMAIN_TEST_ONLY_HISTORY_PURE state=PASS positive=1 refused=7 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


BENCHMARK96_WORKLOAD_CURRENT_PIN = (48556, 'aaf710ac92ebdf74a607f4d48f63e7dc18b9e6e1e8e27c2da8cd9b4290d56c83', '6b81930d91e0de5147303cab1ee1324cc2b1b665', '5205b64ac0b6b0983d7f50d89ed0d7b8acb9e2cc286f078962b2bae045075226')
BENCHMARK96_WORKLOAD_APPEND_PIN = (8585, 'd785474da7e9716b6d7f4c76a45a4cec7eb1b788ba5f5ea54830710f8136c0e0', '5a51ac261b692a9fc073161ddde4079c0006b014', 'bf2159203bd634eb9575dbf8335876e755d247cfc1664882fb5613bac142ca30')


def benchmark96_workload_body_history(role, current, native_row):
    if type(role) is not str or role != WORKLOAD_PLAN_ROLE or type(current) is not bytes:
        raise ValueError("BENCHMARK96_WORKLOAD_ROLE")
    if (gateway_entry_workflow_pin(current) != BENCHMARK96_WORKLOAD_CURRENT_PIN
            or native_row != ("100644", "blob", BENCHMARK96_WORKLOAD_CURRENT_PIN[2])):
        raise ValueError("BENCHMARK96_WORKLOAD_ROW")
    prior = current[:WORKLOAD_PLAN_PIN[0]]
    appendix = current[WORKLOAD_PLAN_PIN[0]:]
    if (gateway_entry_workflow_pin(prior) != WORKLOAD_PLAN_PIN
            or gateway_entry_workflow_pin(appendix) != BENCHMARK96_WORKLOAD_APPEND_PIN):
        raise ValueError("BENCHMARK96_WORKLOAD_INVERSE")
    return prior


def project_benchmark96_workload_v67(gate, raw, static_raw, obs, material_gate, plan_raw):
    """Restore only the prior exact OTHER document body row; retain the old V64 controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14192122
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(WORKLOAD_PLAN_ROLE not in bodies and len(rows) == 2415
         and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    row = rows.get(WORKLOAD_PLAN_ROLE)
    prior = benchmark96_workload_body_history(WORKLOAD_PLAN_ROLE, plan_raw, row)
    flipped = bytes([plan_raw[0] ^ 1]) + plan_raw[1:]
    cases = (
        (WORKLOAD_PLAN_ROLE + ".other", plan_raw, row, "BENCHMARK96_WORKLOAD_ROLE"),
        (WORKLOAD_PLAN_ROLE, None, row, "BENCHMARK96_WORKLOAD_ROLE"),
        (WORKLOAD_PLAN_ROLE, prior, row, "BENCHMARK96_WORKLOAD_ROW"),
        (WORKLOAD_PLAN_ROLE, flipped, row, "BENCHMARK96_WORKLOAD_ROW"),
        (WORKLOAD_PLAN_ROLE, plan_raw + b"x", row, "BENCHMARK96_WORKLOAD_ROW"),
        (WORKLOAD_PLAN_ROLE, plan_raw, ("100755", "blob", BENCHMARK96_WORKLOAD_CURRENT_PIN[2]),
         "BENCHMARK96_WORKLOAD_ROW"),
        (WORKLOAD_PLAN_ROLE, plan_raw, ("100644", "blob", "0" * 40), "BENCHMARK96_WORKLOAD_ROW"),
    )
    refused = 0
    for role, body, native_row, reason in cases:
        try:
            benchmark96_workload_body_history(role, body, native_row)
        except ValueError as error:
            need(str(error) == reason)
            refused += 1
        else:
            raise AssertionError("foreign benchmark96 workload plan history admitted")
    need(refused == 7)
    rows[WORKLOAD_PLAN_ROLE] = ("100644", "blob", material_gate.native("blob", prior))
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding benchmark96 workload plan OTHER body projection only\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"] == current_doc["counts"]
         and prior_doc["material"] == current_doc["material"]
         and prior_doc["configured"] == current_doc["configured"]
         and prior_doc["options"] == current_doc["options"])
    print("CLANG_FS_BENCHMARK96_WORKLOAD_OTHER_HISTORY_PURE state=PASS positive=1 refused=7 "
          "material_unchanged=YES event_admission=NO")
    return prior_obs, prior


WARNING_PAIR_HISTORY = {
    'src/native_group_codec.cpp': (
        (
            51370,
            '13df68cb81e013284ded8ffad3f9f16b4a9b6d3ea4964f18a627d666325ce6f3',
            '42cb525f7999da9a96a83f43f1438d91526ef107',
            'b76781bafdcacba6b38a02ddc66af71b9bc97eda422f56ba0f1788d7befde1c9',
        ),
        (
            51422,
            '43ef4696e979da80188e3994242396b2d4dfedb7872aa4e4967543ba15f98c81',
            '4918e478ebad41b81ebe14963035d73d2d6ccd77',
            '8f5ab1155974cbe99fbb0870672dcc6f9c719092a0797dcbf5bc9454201d0d1a',
        ),
        (
            (
                14591,
                (
                    b'std::countr_zero(positions)'
                ),
                (
                    b'static_cast<std::size_t>(std::co'
                    b'untr_zero(positions))'
                ),
                (
                    51370,
                    '13df68cb81e013284ded8ffad3f9f16b4a9b6d3ea4964f18a627d666325ce6f3',
                    '42cb525f7999da9a96a83f43f1438d91526ef107',
                    'b76781bafdcacba6b38a02ddc66af71b9bc97eda422f56ba0f1788d7befde1c9',
                ),
                (
                    51396,
                    '63cf33a5096544e741bdca58fbf8ef381ed3f39c005071a9b65d89717e8be386',
                    '96f79a07ba9af8d322653ee7ce4494118176cac9',
                    '2518c2534b278503a45096cfbb0cee9ae0277291433fb0f20a43b7465bffc2c3',
                ),
            ),
            (
                16515,
                (
                    b'std::bit_width(combined)*plane_b'
                    b'ytes'
                ),
                (
                    b'static_cast<std::size_t>(std::bi'
                    b't_width(combined))*plane_bytes'
                ),
                (
                    51396,
                    '63cf33a5096544e741bdca58fbf8ef381ed3f39c005071a9b65d89717e8be386',
                    '96f79a07ba9af8d322653ee7ce4494118176cac9',
                    '2518c2534b278503a45096cfbb0cee9ae0277291433fb0f20a43b7465bffc2c3',
                ),
                (
                    51422,
                    '43ef4696e979da80188e3994242396b2d4dfedb7872aa4e4967543ba15f98c81',
                    '4918e478ebad41b81ebe14963035d73d2d6ccd77',
                    '8f5ab1155974cbe99fbb0870672dcc6f9c719092a0797dcbf5bc9454201d0d1a',
                ),
            ),
        ),
    ),
    'tests/test_native_shared_base.cpp': (
        (
            102809,
            '7d7ceb5b525317dc1f02ed3ac098a77d0439586c2175e94e0e49d26c7519693a',
            'eab8cbed2dff6c873479a29ebab069edf4ac367c',
            '27a69327af31b148efd51af1f7f00571c80d51840c0f009376398d42f4e1cd47',
        ),
        (
            103335,
            '8e9e0e83d2d562b223fa570d64262eecf7a673d570d87c68dd7e2568b040322e',
            'f592eab7d9bc6c3c676117aee2fd2a647e0e1296',
            'f71b766470cd7ba898ab571aef9b32691e049b65ea4c43a1478527763560a9da',
        ),
        (
            (
                2622,
                (
                    b'  for(unsigned i=0;i<count;++i)r'
                    b'esult.push_back({snapshot.stat("'
                    b'f"+std::to_string(i)).inode,0});'
                    b'return result;'
                ),
                (
                    b'  for(unsigned i=0;i<count;++i) '
                    b'{\n    result.push_back({snapshot'
                    b'.stat("f"+std::to_string(i)).ino'
                    b'de,0});\n  }\n  return result;'
                ),
                (
                    102809,
                    '7d7ceb5b525317dc1f02ed3ac098a77d0439586c2175e94e0e49d26c7519693a',
                    'eab8cbed2dff6c873479a29ebab069edf4ac367c',
                    '27a69327af31b148efd51af1f7f00571c80d51840c0f009376398d42f4e1cd47',
                ),
                (
                    102823,
                    '5555c392a4164ff1620071d9ab1468442335c847a97336a0b8a51fb4c21d6878',
                    '837ba0f14810a5ba5502f3443f22abd4e5c41ddc',
                    'e9a8348645677a6a75f52bd456b5711878f0d28fbd3dace4afc3680f76737060',
                ),
            ),
            (
                3177,
                (
                    b'void read_grouped_extents() {\n  '
                    b'constexpr unsigned count=6;\n'
                ),
                (
                    b'void read_grouped_extents() {\n  '
                    b'constexpr unsigned count=6;\n  co'
                    b'nstexpr std::uint32_t joined_byt'
                    b'es=count*kNativeExtentBytes;\n  s'
                    b'tatic_assert(joined_bytes==39321'
                    b'6U);\n'
                ),
                (
                    102823,
                    '5555c392a4164ff1620071d9ab1468442335c847a97336a0b8a51fb4c21d6878',
                    '837ba0f14810a5ba5502f3443f22abd4e5c41ddc',
                    'e9a8348645677a6a75f52bd456b5711878f0d28fbd3dace4afc3680f76737060',
                ),
                (
                    102928,
                    'b87138b6895bb8d424570516f2884a784a93044eef40ddf52a87d54f576c3617',
                    'd0073f33fb2c1b7ae5cba0484e2697e05b63bb63',
                    'f0ec94ec33c9da80df1e2b052f7dd08f1389905316ad8859d1a2a9fb527bfbab',
                ),
            ),
            (
                3450,
                (
                    b'  input.reserve(count*kNativeExt'
                    b'entBytes);\n  for(unsigned i=0;i<'
                    b'count;++i) {\n    const auto byte'
                    b's=family(i);\n    input.insert(in'
                    b'put.end(),bytes.begin(),bytes.en'
                    b'd());\n  }\n  writer.apply(std::ar'
                    b'ray{file_create("joined"),file_w'
                    b'rite("joined",0,input)});'
                ),
                (
                    b'  input.reserve(joined_bytes);\n '
                    b' for(unsigned i=0;i<count;++i) {'
                    b'\n    const auto bytes=family(i);'
                    b'\n    input.insert(input.end(),by'
                    b'tes.begin(),bytes.end());\n  }\n  '
                    b'if(input.size()!=joined_bytes)th'
                    b'row std::runtime_error("joined f'
                    b'ixture extent mismatch");\n  writ'
                    b'er.apply(std::array{file_create('
                    b'"joined"),file_write("joined",0,'
                    b'input)});'
                ),
                (
                    102928,
                    'b87138b6895bb8d424570516f2884a784a93044eef40ddf52a87d54f576c3617',
                    'd0073f33fb2c1b7ae5cba0484e2697e05b63bb63',
                    'f0ec94ec33c9da80df1e2b052f7dd08f1389905316ad8859d1a2a9fb527bfbab',
                ),
                (
                    103008,
                    '8d5d39589cb0fdcdc9dde36ec693cc1dd62de2122c203275b1eacdabb15dc213',
                    '8b2a6d3bba6d053d133ae23a9333acc14bc3d8d7',
                    'a1e9bd69400b9b92b48568e184e6556f69bda55a94dc2ab2729e690855668ebc',
                ),
            ),
            (
                4519,
                (
                    b'reopened.read("joined",0,input.s'
                    b'ize())==input && ram->matching_r'
                    b'eads==1'
                ),
                (
                    b'reopened.read("joined",0,joined_'
                    b'bytes)==input && ram->matching_r'
                    b'eads==1'
                ),
                (
                    103008,
                    '8d5d39589cb0fdcdc9dde36ec693cc1dd62de2122c203275b1eacdabb15dc213',
                    '8b2a6d3bba6d053d133ae23a9333acc14bc3d8d7',
                    'a1e9bd69400b9b92b48568e184e6556f69bda55a94dc2ab2729e690855668ebc',
                ),
                (
                    103008,
                    'e57daeab70e4eb245e1b7371d61843da020f2fdc60eb6478f74b0f2b1e5441dc',
                    '8aabeecbb8b0b79bf720de484d0c27aa76b268cf',
                    '33c07793c690c15534e7e71f41f53bdea0a130acbad3745d9c426fb5a05d4fd9',
                ),
            ),
            (
                4778,
                (
                    b'reopened.read("joined",0,input.s'
                    b'ize())==input && ram->matching_r'
                    b'eads==2'
                ),
                (
                    b'reopened.read("joined",0,joined_'
                    b'bytes)==input && ram->matching_r'
                    b'eads==2'
                ),
                (
                    103008,
                    'e57daeab70e4eb245e1b7371d61843da020f2fdc60eb6478f74b0f2b1e5441dc',
                    '8aabeecbb8b0b79bf720de484d0c27aa76b268cf',
                    '33c07793c690c15534e7e71f41f53bdea0a130acbad3745d9c426fb5a05d4fd9',
                ),
                (
                    103008,
                    '5d6fae9e9dc564479e6598a17979a5b302fbd641926d7729affe942e2fcf6843',
                    '26c85ba9befc8ef341416bc0eb1c1c4210be7c11',
                    'c0d06bb29416611b3bb18ca2c58e6c79bf32685532d863ddb962613f8ac0804e',
                ),
            ),
            (
                11158,
                (
                    b'  std::size_t checks=0;\n  requir'
                    b'e(verification && verification->'
                    b'advance([&]{return ++checks==2;}'
                    b')==ReplyState::paused &&\n      !'
                    b'verification->take_verified(),"A'
                    b' partially checked response beca'
                    b'me available");\n  checks=0;\n  re'
                    b'quire(verification->advance([&]{'
                    b'++checks;return false;})==ReplyS'
                    b'tate::verified && checks==count-'
                    b'1,'
                ),
                (
                    b'  std::size_t verification_check'
                    b's=0;\n  require(verification && v'
                    b'erification->advance([&]{return '
                    b'++verification_checks==2;})==Rep'
                    b'lyState::paused &&\n      !verifi'
                    b'cation->take_verified(),"A parti'
                    b'ally checked response became ava'
                    b'ilable");\n  verification_checks='
                    b'0;\n  require(verification->advan'
                    b'ce([&]{++verification_checks;ret'
                    b'urn false;})==ReplyState::verifi'
                    b'ed && verification_checks==count'
                    b'-1,'
                ),
                (
                    103008,
                    '5d6fae9e9dc564479e6598a17979a5b302fbd641926d7729affe942e2fcf6843',
                    '26c85ba9befc8ef341416bc0eb1c1c4210be7c11',
                    'c0d06bb29416611b3bb18ca2c58e6c79bf32685532d863ddb962613f8ac0804e',
                ),
                (
                    103073,
                    '8c4e2509f2047e67688cc8fc649fbc3a563bb601d90dc5375c3c6e0072a65a89',
                    '23fecc2a14d187f4bf2561425e53b7f5235eb174',
                    'd503cfe23cdb2479a05802b7e6e545eeecba24c1c385a28908714d53b050656d',
                ),
            ),
            (
                66744,
                (
                    b'    if(variant==0)bytes[0]^=std:'
                    b':byte{1};if(variant==1)bytes[8]='
                    b'std::byte{255};'
                ),
                (
                    b'    if(variant==0) { bytes[0]^=s'
                    b'td::byte{1}; }\n    if(variant==1'
                    b') { bytes[8]=std::byte{255}; }'
                ),
                (
                    103073,
                    '8c4e2509f2047e67688cc8fc649fbc3a563bb601d90dc5375c3c6e0072a65a89',
                    '23fecc2a14d187f4bf2561425e53b7f5235eb174',
                    'd503cfe23cdb2479a05802b7e6e545eeecba24c1c385a28908714d53b050656d',
                ),
                (
                    103088,
                    'ec26859c9a3f3b996391033328ff941da5da081a34623a3538fc4bb0f364200e',
                    '2e8e3ba06d63d608cddcc17089f62184c160e5b7',
                    'c53aca62b54fcf3e20985b602b0e1cdbed3d9f7c8cb85bca5e5f49dbe37d9e68',
                ),
            ),
            (
                66839,
                (
                    b'    if(variant==2)bytes[12]=std:'
                    b':byte{1};if(variant==3)bytes[23]'
                    b'=std::byte{0};'
                ),
                (
                    b'    if(variant==2) { bytes[12]=s'
                    b'td::byte{1}; }\n    if(variant==3'
                    b') { bytes[23]=std::byte{0}; }'
                ),
                (
                    103088,
                    'ec26859c9a3f3b996391033328ff941da5da081a34623a3538fc4bb0f364200e',
                    '2e8e3ba06d63d608cddcc17089f62184c160e5b7',
                    'c53aca62b54fcf3e20985b602b0e1cdbed3d9f7c8cb85bca5e5f49dbe37d9e68',
                ),
                (
                    103103,
                    'b233c88307013d726953f1487b404184eb1009d2c7d3f6af7513b954682bc437',
                    'b95e97d1c29900308d31778af0d2b81b870c7a90',
                    '70db264b42f25f1b39c56db64985ea6741dd8a27ff5fcbe5bb1e60bb2e0919ea',
                ),
            ),
            (
                66997,
                (
                    b'    if(variant==5)bytes[32]^=std'
                    b'::byte{1};if(variant==6)bytes[64'
                    b']^=std::byte{1};'
                ),
                (
                    b'    if(variant==5) { bytes[32]^='
                    b'std::byte{1}; }\n    if(variant=='
                    b'6) { bytes[64]^=std::byte{1}; }'
                ),
                (
                    103103,
                    'b233c88307013d726953f1487b404184eb1009d2c7d3f6af7513b954682bc437',
                    'b95e97d1c29900308d31778af0d2b81b870c7a90',
                    '70db264b42f25f1b39c56db64985ea6741dd8a27ff5fcbe5bb1e60bb2e0919ea',
                ),
                (
                    103118,
                    '6bbd60f01ab34f13240661cc3a6141559e4f9d236ba1ef5baec33fc09ae70d87',
                    'cb525f196b1484a4c23c827456fdd4226f3a5557',
                    'cc102520ae0291e77e4f970917a79ad90de9b768a4308085eb78f25aae8c0396',
                ),
            ),
            (
                67093,
                (
                    b'    if(variant==7)bytes[96]=std:'
                    b':byte{255};if(variant==8)bytes[1'
                    b'00]^=std::byte{1};'
                ),
                (
                    b'    if(variant==7) { bytes[96]=s'
                    b'td::byte{255}; }\n    if(variant='
                    b'=8) { bytes[100]^=std::byte{1}; '
                    b'}'
                ),
                (
                    103118,
                    '6bbd60f01ab34f13240661cc3a6141559e4f9d236ba1ef5baec33fc09ae70d87',
                    'cb525f196b1484a4c23c827456fdd4226f3a5557',
                    'cc102520ae0291e77e4f970917a79ad90de9b768a4308085eb78f25aae8c0396',
                ),
                (
                    103133,
                    '001ae7aa958764af16fe62931ad3224dc718a26db9f5734438f1704b7c2860e9',
                    'ac0de41921e37ab1ab300c5c4ef62e6c51e81934',
                    '8679933729cb14e4c90a6eb42e22b6394ecfc1d44c64220f821b28e9b6b4a2c4',
                ),
            ),
            (
                67191,
                (
                    b'    if(variant==9)bytes[104]=std'
                    b'::byte{1};if(variant==10)std::fi'
                    b'll_n(bytes.begin()+128,4,std::by'
                    b'te{255});'
                ),
                (
                    b'    if(variant==9) { bytes[104]='
                    b'std::byte{1}; }\n    if(variant=='
                    b'10) { std::fill_n(bytes.begin()+'
                    b'128,4,std::byte{255}); }'
                ),
                (
                    103133,
                    '001ae7aa958764af16fe62931ad3224dc718a26db9f5734438f1704b7c2860e9',
                    'ac0de41921e37ab1ab300c5c4ef62e6c51e81934',
                    '8679933729cb14e4c90a6eb42e22b6394ecfc1d44c64220f821b28e9b6b4a2c4',
                ),
                (
                    103148,
                    '10fbc766f111be9613500d783e215ec683b1614d858555d279cd39c7fac05b55',
                    '9c3ec0f1e22d17e4437371e9c4090e6bccefba3b',
                    '60310a28aa03615713d10ea0c2dc36ab1498ac690cd92832002bd4325ebb176b',
                ),
            ),
            (
                67378,
                (
                    b'    if(variant==12)bytes.pop_bac'
                    b'k();if(variant==13)bytes.push_ba'
                    b'ck(std::byte{0});'
                ),
                (
                    b'    if(variant==12) { bytes.pop_'
                    b'back(); }\n    if(variant==13) { '
                    b'bytes.push_back(std::byte{0}); }'
                ),
                (
                    103148,
                    '10fbc766f111be9613500d783e215ec683b1614d858555d279cd39c7fac05b55',
                    '9c3ec0f1e22d17e4437371e9c4090e6bccefba3b',
                    '60310a28aa03615713d10ea0c2dc36ab1498ac690cd92832002bd4325ebb176b',
                ),
                (
                    103163,
                    'e6a620b579b0af29fd98f3e7ba5884c13d4f9b4415654326b5947cfacb9c381b',
                    'fde29e412571e6d262afa160343005cd5e4d056b',
                    'e21e79530e0065c54aaefc6865feb1b238d9646ef8cc3d167c540848d3d490d4',
                ),
            ),
            (
                99236,
                (
                    b'  const auto bytes=data(23,489);'
                    b'\n  {\n    auto writer=fresh(ram,t'
                    b'rue);'
                ),
                (
                    b'  constexpr std::uint32_t small_'
                    b'fixture_bytes=23;\n  const auto b'
                    b'ytes=data(small_fixture_bytes,48'
                    b'9);\n  if(bytes.size()!=small_fix'
                    b'ture_bytes)throw std::runtime_er'
                    b'ror("small fixture extent mismat'
                    b'ch");\n  {\n    auto writer=fresh('
                    b'ram,true);'
                ),
                (
                    103163,
                    'e6a620b579b0af29fd98f3e7ba5884c13d4f9b4415654326b5947cfacb9c381b',
                    'fde29e412571e6d262afa160343005cd5e4d056b',
                    'e21e79530e0065c54aaefc6865feb1b238d9646ef8cc3d167c540848d3d490d4',
                ),
                (
                    103328,
                    'be5f9b608bead638d54e1a53a58d5d32796822f0e3e0122ac07c0ebf0527285e',
                    '612782c38c5078f14531ece834ee321d31b90cf6',
                    'ce8e04e80c8ff2622351eaf852f7ea2fba913867ca1b6e8546381bf093118392',
                ),
            ),
            (
                100132,
                (
                    b'ram->calls==calls && !writer.poi'
                    b'soned() && view(ram).read("f1",0'
                    b',bytes.size())==bytes,'
                ),
                (
                    b'ram->calls==calls && !writer.poi'
                    b'soned() && view(ram).read("f1",0'
                    b',small_fixture_bytes)==bytes,'
                ),
                (
                    103328,
                    'be5f9b608bead638d54e1a53a58d5d32796822f0e3e0122ac07c0ebf0527285e',
                    '612782c38c5078f14531ece834ee321d31b90cf6',
                    'ce8e04e80c8ff2622351eaf852f7ea2fba913867ca1b6e8546381bf093118392',
                ),
                (
                    103335,
                    '8e9e0e83d2d562b223fa570d64262eecf7a673d570d87c68dd7e2568b040322e',
                    'f592eab7d9bc6c3c676117aee2fd2a647e0e1296',
                    'f71b766470cd7ba898ab571aef9b32691e049b65ea4c43a1478527763560a9da',
                ),
            ),
        ),
    ),
}


def warning_pair_body_history(role, current, native_row):
    if type(role) is not str or role not in WARNING_PAIR_HISTORY or type(current) is not bytes:
        raise ValueError("WARNING_PAIR_BODY_ROLE")
    prior_pin, current_pin, history = WARNING_PAIR_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("WARNING_PAIR_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(history):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == prior_pin)
    rebuilt = prior
    for offset, old, new, before, after in history:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_warning_pair_v68(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior warning-correction body pair for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14216033
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    refused = 0
    for role, (prior_pin, current_pin, _) in WARNING_PAIR_HISTORY.items():
        current = bodies[role]
        row = rows[role]
        prior = warning_pair_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "WARNING_PAIR_BODY_ROLE"),
            (role, None, row, "WARNING_PAIR_BODY_ROLE"),
            (role, prior, row, "WARNING_PAIR_BODY_ROW"),
            (role, flipped, row, "WARNING_PAIR_BODY_ROW"),
            (role, current + b"x", row, "WARNING_PAIR_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "WARNING_PAIR_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "WARNING_PAIR_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                warning_pair_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign warning pair body history admitted")
        need(role_refused == 7)
        refused += role_refused
        bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 14)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding paired warning correction material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14215455
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 578
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in WARNING_PAIR_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in WARNING_PAIR_HISTORY])
    print("CLANG_FS_WARNING_PAIR_HISTORY_PURE state=PASS positive=2 refused=14 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


READ_ONLY_OWNER_HISTORY = {
    'include/flitzfs/read_only_file.hpp': (
        (3413, '7061b18e81a29ffed68c7604ab1a8543d2875619ab4a4c412b58a09292f01548', 'f85f8deeb8ee11b7c613b92fcaa1286bbd30bc61', 'd6b14de0a2fa40a56e08252eb1971da609b47e4898149cbef508d40927e68287'),
        (3550, 'e41023dcb82e0a4807309bd311c299f39401e909a9733a1758e03d140fccc14e', 'a637242c0a899e008f85f4f62567e63b85c269b2', '7c923477124bf06712b0ea4445af418a680abfdbe2dbbad047616f1befbe788a'),
        (
            (
                1515,
                (
                    b'  /// Fill a caller-owned buffer from a bounded file range.\n'
                ),
                (
                    b'  /// Fill a caller-owned buffer from a bounded file range.\n  //'
                    b'/ A moved-from reader has no file owner and rejects even an empt'
                    b'y read.\n'
                ),
                (3413, '7061b18e81a29ffed68c7604ab1a8543d2875619ab4a4c412b58a09292f01548', 'f85f8deeb8ee11b7c613b92fcaa1286bbd30bc61', 'd6b14de0a2fa40a56e08252eb1971da609b47e4898149cbef508d40927e68287'),
                (3489, '5c2d70080f9502d3bc035e74b0778b59329c02fe96d8ffe4445f91318458c8af', '56a10c21f110dc6c75cae251f3cea3b0da677085', '0207cfab4b0e361fb88375ff06e1aec0248b909bab73c13f3dba3bd7ce603641'),
            ),
            (
                1841,
                (
                    b'  /// @throws std::runtime_error If the range is invalid or the '
                    b'read fails. The buffer may contain a prefix.\n'
                ),
                (
                    b'  /// @throws std::runtime_error If there is no file owner, the '
                    b'range is invalid, or the read fails.\n  /// The buffer may contai'
                    b'n a prefix after a failing nonempty read.\n'
                ),
                (3489, '5c2d70080f9502d3bc035e74b0778b59329c02fe96d8ffe4445f91318458c8af', '56a10c21f110dc6c75cae251f3cea3b0da677085', '0207cfab4b0e361fb88375ff06e1aec0248b909bab73c13f3dba3bd7ce603641'),
                (3550, 'e41023dcb82e0a4807309bd311c299f39401e909a9733a1758e03d140fccc14e', 'a637242c0a899e008f85f4f62567e63b85c269b2', '7c923477124bf06712b0ea4445af418a680abfdbe2dbbad047616f1befbe788a'),
            ),
        ),
    ),
    'src/read_only_file.cpp': (
        (7954, '07db0db8a0ecd0b599e793d9e0d21d8573b019ce5960522b23f5f4bdbe1208f8', 'b1bb91e63645a0d4590e4d61e183c552da22f22e', 'a158578ed036fe5e9986a2a15f66a2ece3197d128413b1eea3841f464c10d83a'),
        (8065, 'c561fc2ad6a4cf39e4caa0a4101702637a7f3f4f135e6f8f2398da80f540c2a8', '8b27e1a224e88a7a57aa06afab9a408a95622323', 'b34de74b4bf5936da808e335423ff770a67386742ac88e37ec720e4cf33b9776'),
        (
            (
                2893,
                (
                    b'void ReadOnlyFile::read_exact_at(std::uint64_t offset, void* dst'
                    b', std::size_t length) const {\n  if (offset > size_ || length > s'
                    b'ize_ - offset) fail("read is outside the pinned file length");\n'
                ),
                (
                    b'void ReadOnlyFile::read_exact_at(std::uint64_t offset, void* dst'
                    b', std::size_t length) const {\n  if (handle_ == nullptr) fail("mo'
                    b'ved-from read-only file");\n  if (offset > size_ || length > size'
                    b'_ - offset) fail("read is outside the pinned file length");\n'
                ),
                (7954, '07db0db8a0ecd0b599e793d9e0d21d8573b019ce5960522b23f5f4bdbe1208f8', 'b1bb91e63645a0d4590e4d61e183c552da22f22e', 'a158578ed036fe5e9986a2a15f66a2ece3197d128413b1eea3841f464c10d83a'),
                (8015, '952f31e8f0e9f5918a64ae6f475ea7c2193931cca1bb38d9b5054791d8e2c5d0', 'ad81ff96f1c0f9f5d7034819bcee681529ffb32f', 'e4087e55334beeb04b509109a91e90a07392d7f23eaf9101d730b5b7f028e792'),
            ),
            (
                6022,
                (
                    b'void ReadOnlyFile::read_exact_at(std::uint64_t offset, void* dst'
                    b', std::size_t length) const {\n  if (offset > size_ || length > s'
                    b'ize_ - offset) fail("read is outside the pinned file length");\n'
                ),
                (
                    b'void ReadOnlyFile::read_exact_at(std::uint64_t offset, void* dst'
                    b', std::size_t length) const {\n  if (fd_ < 0) fail("moved-from re'
                    b'ad-only file");\n  if (offset > size_ || length > size_ - offset)'
                    b' fail("read is outside the pinned file length");\n'
                ),
                (8015, '952f31e8f0e9f5918a64ae6f475ea7c2193931cca1bb38d9b5054791d8e2c5d0', 'ad81ff96f1c0f9f5d7034819bcee681529ffb32f', 'e4087e55334beeb04b509109a91e90a07392d7f23eaf9101d730b5b7f028e792'),
                (8065, 'c561fc2ad6a4cf39e4caa0a4101702637a7f3f4f135e6f8f2398da80f540c2a8', '8b27e1a224e88a7a57aa06afab9a408a95622323', 'b34de74b4bf5936da808e335423ff770a67386742ac88e37ec720e4cf33b9776'),
            ),
        ),
    ),
    'tests/test_admission.cpp': (
        (5708, '56b1e79ef820475bec6e1fd4d00c264114a6ca2c8c92ccf2696e8aafdb100d66', 'f830f2fe61c489b77a872ee7bca45de94b113050', 'c4c9dc6ee102e5e32c899596db6d535be7ae3c9026d8f11e78c65c5856f5f02b'),
        (8833, '17e2cbb5dbba413336364c76f0b9cc7cc4c4b2486489fab0dd76617a6c9ae27e', '57930e40398cd4163dce5ebf0dd5eddc890c81a4', '3f91698f123bbca013b9e4defc7ed7d573be53e5767e87fd9e98447c8f455b28'),
        (
            (
                759,
                (
                    b'void typed(const std::function<void()>& run, flitzfs::CatalogErr'
                    b'orCode code) {\n'
                ),
                (
                    b'void rejects_exact(const std::function<void()>& run, const char*'
                    b' reason) {\n  try { run(); }\n  catch (const std::runtime_error& e'
                    b'rror) {\n    require(std::string(error.what()) == reason, "unexpe'
                    b'cted exact rejection reason");\n    return;\n  }\n  throw std::runt'
                    b'ime_error("admission unexpectedly passed");\n}\nvoid move_reader(f'
                    b'litzfs::ReadOnlyFile& destination, flitzfs::ReadOnlyFile& source'
                    b') {\n  destination = std::move(source);\n}\nvoid typed(const std::f'
                    b'unction<void()>& run, flitzfs::CatalogErrorCode code) {\n'
                ),
                (5708, '56b1e79ef820475bec6e1fd4d00c264114a6ca2c8c92ccf2696e8aafdb100d66', 'f830f2fe61c489b77a872ee7bca45de94b113050', 'c4c9dc6ee102e5e32c899596db6d535be7ae3c9026d8f11e78c65c5856f5f02b'),
                (6133, '3ad448b3d21eb7130426b6084bacf178b0036cf4b6f94ba527f786e726bf46e6', '83ac4f33e34b4cbdbad34dbbfa22e8d0b998b1d0', '5f281aec0af5154f9030dd793cd47d2a2a9ceb97c01468ed951c8cc0f411dc93'),
            ),
            (
                5921,
                (
                    b'    std::cout << "PASS: pre-allocation index admission and typed'
                    b' callback errors\\n";\n'
                ),
                (
                    b'    {\n      auto empty_input = flitzfs::ReadOnlyFile::open(empty'
                    b');\n      require(empty_input.size() == 0, "owned empty length");'
                    b'\n      empty_input.read_exact_at(0, nullptr, 0);\n      rejects_e'
                    b'xact([&] { empty_input.read_exact_at(1, nullptr, 0); },\n        '
                    b'            "FlitzFS: read is outside the pinned file length");\n'
                    b'      auto empty_lease = std::move(empty_input);\n      require(e'
                    b'mpty_input.size() == 0, "moved-from empty size");\n      rejects_'
                    b'exact([&] { empty_input.read_exact_at(0, nullptr, 0); },\n       '
                    b'             "FlitzFS: moved-from read-only file");\n      empty_'
                    b'lease.read_exact_at(0, nullptr, 0);\n      move_reader(empty_leas'
                    b'e, empty_lease);\n      empty_lease.read_exact_at(0, nullptr, 0);'
                    b'\n\n      auto input = flitzfs::ReadOnlyFile::open(source);\n      '
                    b'input.lock_shared_nonblocking();\n      input.limit_reads(2, 2);\n'
                    b'      auto lease = std::move(input);\n      require(input.size() '
                    b'== 0, "moved-from nonempty size");\n      rejects_exact([&] { inp'
                    b'ut.verify_shared_pin(); }, "FlitzFS: shared store reader has no '
                    b'pin");\n      char first = 0;\n      rejects_exact([&] { input.rea'
                    b'd_exact_at(0, &first, 1); }, "FlitzFS: moved-from read-only file'
                    b'");\n      rejects_exact([&] { input.read_exact_at(0, nullptr, 0)'
                    b'; }, "FlitzFS: moved-from read-only file");\n      lease.verify_s'
                    b'hared_pin();\n      lease.read_exact_at(0, &first, 1);\n      requ'
                    b'ire(first == \'b\', "transferred reader bytes");\n      move_reader'
                    b'(lease, lease);\n      lease.verify_shared_pin();\n      lease.rea'
                    b'd_exact_at(1, nullptr, 0);\n      rejects_exact([&] { lease.read_'
                    b'exact_at(0, &first, 1); },\n                    "FlitzFS: ordinar'
                    b'y-file inspection read budget exceeded");\n      rejects_exact([&'
                    b'] { lease.verify_shared_pin(); },\n                    "FlitzFS: '
                    b'ordinary-file inspection read budget exhausted");\n      move_rea'
                    b'der(empty_lease, lease);\n      rejects_exact([&] { lease.read_ex'
                    b'act_at(0, nullptr, 0); }, "FlitzFS: moved-from read-only file");'
                    b'\n      rejects_exact([&] { empty_lease.verify_shared_pin(); },\n '
                    b'                   "FlitzFS: ordinary-file inspection read budge'
                    b't exhausted");\n      rejects_exact([&] { empty_lease.read_exact_'
                    b'at(0, &first, 1); },\n                    "FlitzFS: ordinary-file'
                    b' inspection read budget exceeded");\n\n      auto fresh = flitzfs:'
                    b':ReadOnlyFile::open(source);\n      auto destination = flitzfs::R'
                    b'eadOnlyFile::open(empty);\n      move_reader(destination, fresh);'
                    b'\n      rejects_exact([&] { fresh.read_exact_at(0, nullptr, 0); }'
                    b', "FlitzFS: moved-from read-only file");\n      destination.read_'
                    b'exact_at(0, &first, 1);\n      require(first == \'b\', "move-assign'
                    b'ed reader bytes");\n      auto reopened_empty = flitzfs::ReadOnly'
                    b'File::open(empty);\n      reopened_empty.read_exact_at(0, nullptr'
                    b', 0);\n    }\n    std::cout << "PASS: pre-allocation index admissi'
                    b'on and typed callback errors\\n";\n'
                ),
                (6133, '3ad448b3d21eb7130426b6084bacf178b0036cf4b6f94ba527f786e726bf46e6', '83ac4f33e34b4cbdbad34dbbfa22e8d0b998b1d0', '5f281aec0af5154f9030dd793cd47d2a2a9ceb97c01468ed951c8cc0f411dc93'),
                (8833, '17e2cbb5dbba413336364c76f0b9cc7cc4c4b2486489fab0dd76617a6c9ae27e', '57930e40398cd4163dce5ebf0dd5eddc890c81a4', '3f91698f123bbca013b9e4defc7ed7d573be53e5767e87fd9e98447c8f455b28'),
            ),
        ),
    ),
}


def read_only_owner_body_history(role, current, native_row):
    if type(role) is not str or role not in READ_ONLY_OWNER_HISTORY or type(current) is not bytes:
        raise ValueError("READ_ONLY_OWNER_BODY_ROLE")
    prior_pin, current_pin, history = READ_ONLY_OWNER_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("READ_ONLY_OWNER_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(history):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == prior_pin)
    rebuilt = prior
    for offset, old, new, before, after in history:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_read_only_owner_v69(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior read-only owner body trio for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14219406
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    refused = 0
    for role, (prior_pin, current_pin, _) in READ_ONLY_OWNER_HISTORY.items():
        current = bodies[role]
        row = rows[role]
        prior = read_only_owner_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "READ_ONLY_OWNER_BODY_ROLE"),
            (role, None, row, "READ_ONLY_OWNER_BODY_ROLE"),
            (role, prior, row, "READ_ONLY_OWNER_BODY_ROW"),
            (role, flipped, row, "READ_ONLY_OWNER_BODY_ROW"),
            (role, current + b"x", row, "READ_ONLY_OWNER_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "READ_ONLY_OWNER_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "READ_ONLY_OWNER_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                read_only_owner_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign read-only owner body history admitted")
        need(role_refused == 7)
        refused += role_refused
        bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 21)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding read-only owner material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14216033
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 3373
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in READ_ONLY_OWNER_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in READ_ONLY_OWNER_HISTORY])
    print("CLANG_FS_READ_ONLY_OWNER_HISTORY_PURE state=PASS positive=3 refused=21 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


INDEXED_SIGNEDNESS_HISTORY = {
    'src/indexed_coherence.cpp': (
        (24907, '23b8fdeb2f16aa5379ce18221a5770f1e0545f0aedf255150d7a037f140e2dc4', '7548a76d25ff0425ba7e26fd6b7f2aaf82c53b7b', 'd5e49dd27b65666e48caf99532401e61903631261e98a5f71024a72149f611aa'),
        (24965, '5162c861cd0923f99bb5a137a8637d97a1d018656a2e0fde5070ccc3eaeef3ec', '859490225141804fb6b30a44621935bb5b784614', '9608848c39b64914989209b3b5f682a7ce0725832c431f29b6247a56019021d8'),
        (
            (12319, b'          std::make_move_iterator(plan.alternates.begin()+count));\n', b'          std::make_move_iterator(plan.alternates.begin()+static_cast<std::vector<StoreMutation>::difference_type>(count)));\n', (24907, '23b8fdeb2f16aa5379ce18221a5770f1e0545f0aedf255150d7a037f140e2dc4', '7548a76d25ff0425ba7e26fd6b7f2aaf82c53b7b', 'd5e49dd27b65666e48caf99532401e61903631261e98a5f71024a72149f611aa'), (24965, '5162c861cd0923f99bb5a137a8637d97a1d018656a2e0fde5070ccc3eaeef3ec', '859490225141804fb6b30a44621935bb5b784614', '9608848c39b64914989209b3b5f682a7ce0725832c431f29b6247a56019021d8')),
        ),
    ),
}


def indexed_signedness_body_history(role, current, native_row):
    if type(role) is not str or role not in INDEXED_SIGNEDNESS_HISTORY or type(current) is not bytes:
        raise ValueError("INDEXED_SIGNEDNESS_BODY_ROLE")
    prior_pin, current_pin, history = INDEXED_SIGNEDNESS_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("INDEXED_SIGNEDNESS_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(history):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == prior_pin)
    rebuilt = prior
    for offset, old, new, before, after in history:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_indexed_signedness_v70(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior indexed signedness production body for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14219464
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    refused = 0
    for role, (prior_pin, current_pin, _) in INDEXED_SIGNEDNESS_HISTORY.items():
        current = bodies[role]
        row = rows[role]
        prior = indexed_signedness_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "INDEXED_SIGNEDNESS_BODY_ROLE"),
            (role, None, row, "INDEXED_SIGNEDNESS_BODY_ROLE"),
            (role, prior, row, "INDEXED_SIGNEDNESS_BODY_ROW"),
            (role, flipped, row, "INDEXED_SIGNEDNESS_BODY_ROW"),
            (role, current + b"x", row, "INDEXED_SIGNEDNESS_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "INDEXED_SIGNEDNESS_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "INDEXED_SIGNEDNESS_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                indexed_signedness_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign indexed signedness body history admitted")
        need(role_refused == 7)
        refused += role_refused
        bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 7)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding indexed signedness material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14219406
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 58
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in INDEXED_SIGNEDNESS_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in INDEXED_SIGNEDNESS_HISTORY])
    print("CLANG_FS_INDEXED_SIGNEDNESS_HISTORY_PURE state=PASS positive=1 refused=7 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


CONTROLLED_LOGIN_INITIAL_FENCE_HISTORY = {
    'src/block_iscsi_controlled_login_v1.hpp': (
        (25025, 'd2698963871d01abdee5410a25c939c33ed6fa4b178ffae1d6a3473ea2a7448b', '1069b57079e3cc3ff9a25a3c7cb92caa51604e16', 'fe4b03c9af8ccdf01a550b602f315b29d2e741f63e497d9ec9ab4e865666d506'),
        (25036, 'aad424b9236d0e98f41373c001d9405e9a3cf9b0f2f927bb9d0487cad2575eca', '710136901bde101b99b19029c4b288c29c02dacd', '7f74e5a34caa850311bca6d72c50f803e2dead7b0d85605e572712165426b816'),
        (
            (15647, b'       owned_->initiator_chap.view()==owned_->target_chap.view())fence();', b'       owned_->initiator_chap.view()==owned_->target_chap.view())step_=Step::fenced;', (25025, 'd2698963871d01abdee5410a25c939c33ed6fa4b178ffae1d6a3473ea2a7448b', '1069b57079e3cc3ff9a25a3c7cb92caa51604e16', 'fe4b03c9af8ccdf01a550b602f315b29d2e741f63e497d9ec9ab4e865666d506'), (25036, 'aad424b9236d0e98f41373c001d9405e9a3cf9b0f2f927bb9d0487cad2575eca', '710136901bde101b99b19029c4b288c29c02dacd', '7f74e5a34caa850311bca6d72c50f803e2dead7b0d85605e572712165426b816')),
        ),
    ),
}


def controlled_login_initial_fence_body_history(role, current, native_row):
    if type(role) is not str or role not in CONTROLLED_LOGIN_INITIAL_FENCE_HISTORY or type(current) is not bytes:
        raise ValueError("CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROLE")
    prior_pin, current_pin, history = CONTROLLED_LOGIN_INITIAL_FENCE_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(history):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == prior_pin)
    rebuilt = prior
    for offset, old, new, before, after in history:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_controlled_login_initial_fence_v71(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior controlled login initial fence production body for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14219475
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    refused = 0
    for role, (prior_pin, current_pin, _) in CONTROLLED_LOGIN_INITIAL_FENCE_HISTORY.items():
        current = bodies[role]
        row = rows[role]
        prior = controlled_login_initial_fence_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROLE"),
            (role, None, row, "CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROLE"),
            (role, prior, row, "CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROW"),
            (role, flipped, row, "CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROW"),
            (role, current + b"x", row, "CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "CONTROLLED_LOGIN_INITIAL_FENCE_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                controlled_login_initial_fence_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign controlled login initial fence body history admitted")
        need(role_refused == 7)
        refused += role_refused
        bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 7)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding controlled login initial fence material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14219464
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 11
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in CONTROLLED_LOGIN_INITIAL_FENCE_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in CONTROLLED_LOGIN_INITIAL_FENCE_HISTORY])
    print("CLANG_FS_CONTROLLED_LOGIN_INITIAL_FENCE_HISTORY_PURE state=PASS positive=1 refused=7 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


CRC32C_TABLE_OPT_IN_HISTORY = {
    'src/block_iscsi_frame_v1.hpp': (
        (10419, '28ff36df06e352ee5b2e03ddf73721d362d7bafdb0832342c26c81b22646a82f', 'ae81e5013def39059d21d2c9c6ca49342b6ecf5c', '645d348944700aa1ef519622ecb47b760db7242175d8d11db6b879ce93f2e5d9'),
        (11519, '57685cb2e632801ddf879fba5c00325bde5aaa7b974e6c151c1e4fa2240754e9', 'a258ac67e7d0dfe149a2d9c4fe134ea1deae6d79', '45300e804b721c12dada00594618a7eb0886e7b601e48376de1c1eafd6d5a0fe'),
        (
            (1628, b'inline std::uint32_t crc32c(In data) noexcept {\n  // Reflected Castagnoli register; complement first/last and map explicitly\n  // to the RFC7143 Appendix A.4 wire octets, not host integer byte order.\n  std::uint32_t value=UINT32_C(0xffffffff);\n  for(Byte b:data) {\n    value^=static_cast<std::uint32_t>(octet(b));\n    for(unsigned i=0;i<8;++i)\n      value=(value>>1)^((value&1)?UINT32_C(0x82f63b78):UINT32_C(0));\n  }\n  return value^UINT32_C(0xffffffff);\n}\n', b'#if defined(FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE)\n// Explicit bounded protocol research opt-in only: define\n// FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE=1 (-D on GCC/Clang, /D on MSVC)\n// consistently for every translation unit using this header in one executable.\n// The ordinary build retains the bitwise CRC. CRC32C is not authentication.\n#if FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE != 1\n#error "Private iSCSI CRC32C table requires exact definition 1"\n#endif\ninline constexpr std::array<std::uint32_t,256> crc32c_private_table=[]() constexpr {\n  std::array<std::uint32_t,256> t{};\n  for(std::size_t n=0;n<t.size();++n) {\n    auto value=static_cast<std::uint32_t>(n);\n    for(unsigned i=0;i<8;++i)\n      value=(value>>1)^((value&1)?UINT32_C(0x82f63b78):UINT32_C(0));\n    t[n]=value;\n  }\n  return t;\n}();\nstatic_assert(sizeof(crc32c_private_table)==1024);\ninline std::uint32_t crc32c(In data) noexcept {\n  std::uint32_t value=UINT32_C(0xffffffff);\n  for(Byte b:data)\n    value=(value>>8)^crc32c_private_table[(value^static_cast<std::uint32_t>(octet(b)))&255U];\n  return value^UINT32_C(0xffffffff);\n}\n#else\ninline std::uint32_t crc32c(In data) noexcept {\n  // Reflected Castagnoli register; complement first/last and map explicitly\n  // to the RFC7143 Appendix A.4 wire octets, not host integer byte order.\n  std::uint32_t value=UINT32_C(0xffffffff);\n  for(Byte b:data) {\n    value^=static_cast<std::uint32_t>(octet(b));\n    for(unsigned i=0;i<8;++i)\n      value=(value>>1)^((value&1)?UINT32_C(0x82f63b78):UINT32_C(0));\n  }\n  return value^UINT32_C(0xffffffff);\n}\n#endif\n', (10419, '28ff36df06e352ee5b2e03ddf73721d362d7bafdb0832342c26c81b22646a82f', 'ae81e5013def39059d21d2c9c6ca49342b6ecf5c', '645d348944700aa1ef519622ecb47b760db7242175d8d11db6b879ce93f2e5d9'), (11519, '57685cb2e632801ddf879fba5c00325bde5aaa7b974e6c151c1e4fa2240754e9', 'a258ac67e7d0dfe149a2d9c4fe134ea1deae6d79', '45300e804b721c12dada00594618a7eb0886e7b601e48376de1c1eafd6d5a0fe')),
        ),
    ),
    'tests/test_block_iscsi_frame_v1.cpp': (
        (17605, '4c2f8007a70817cffeacd0ccb9a928df28b0d0f5efc84901b1fe415858cc9475', '62599868074250bad6eb9146da4698d45d7569bb', '50e7dd2a1b99269fabe4ab1dad9575ea6d4aa5cace593a0d1dc399f8cf1dc2f0'),
        (18391, '173397d715e721216e78be272eec035ef7c0800d268b97f89df8c57b8e139850', '6bf1d9147f7761de222dfe2253c32bf9ce182634', '02ed4f69153ba02b67ca25d49b9dd3a1fd6d2ad8cd5e9d9212018fe7bfe6b0ff'),
        (
            (1949, b'void append(Bytes& out,In data){out.insert(out.end(),data.begin(),data.end());}\n', b'#if defined(FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE)\nvoid crc_table_basis() {\n  std::array<Byte,2> pair{};\n  std::size_t singles=0,pairs=0;\n  for(unsigned first=0;first<256;++first) {\n    pair[0]=static_cast<Byte>(first);\n    const auto one=std::span<const Byte>(pair).first(1);\n    require(equal(w::digest(one),reference_crc(one)),"CRC32C single octet");\n    ++singles;\n    for(unsigned second=0;second<256;++second) {\n      pair[1]=static_cast<Byte>(second);\n      require(equal(w::digest(pair),reference_crc(pair)),"CRC32C two octets");\n      ++pairs;\n    }\n  }\n  require(singles==256 && pairs==65536,"CRC32C basis roster");\n}\n#endif\nvoid append(Bytes& out,In data){out.insert(out.end(),data.begin(),data.end());}\n', (17605, '4c2f8007a70817cffeacd0ccb9a928df28b0d0f5efc84901b1fe415858cc9475', '62599868074250bad6eb9146da4698d45d7569bb', '50e7dd2a1b99269fabe4ab1dad9575ea6d4aa5cace593a0d1dc399f8cf1dc2f0'), (18237, 'eb9b00e174232afc3f3250ab245efcb4a6df6c0bb32a1b3067bb4cb960269a32', 'd810688c7a20d619144dd2b4ac4ab974d62992b0', '4c2565f5c9da9f88b61aa621e7e0d4cafb374f8304af5747049edebd7b3b4f7f')),
            (17987, b'    std::cout<<"bounded iSCSI framing: RFC CRC=5; vectors=96; splits=2932; coalesced=2; wire controls=10; policy=9; header=21; digest=5; emit=8; truncated=63\\n";\n', b'#if defined(FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE)\n    crc_table_basis();\n    std::cout<<"bounded iSCSI CRC32C table basis: single=256 pair=65536\\n";\n#endif\n    std::cout<<"bounded iSCSI framing: RFC CRC=5; vectors=96; splits=2932; coalesced=2; wire controls=10; policy=9; header=21; digest=5; emit=8; truncated=63\\n";\n', (18237, 'eb9b00e174232afc3f3250ab245efcb4a6df6c0bb32a1b3067bb4cb960269a32', 'd810688c7a20d619144dd2b4ac4ab974d62992b0', '4c2565f5c9da9f88b61aa621e7e0d4cafb374f8304af5747049edebd7b3b4f7f'), (18391, '173397d715e721216e78be272eec035ef7c0800d268b97f89df8c57b8e139850', '6bf1d9147f7761de222dfe2253c32bf9ce182634', '02ed4f69153ba02b67ca25d49b9dd3a1fd6d2ad8cd5e9d9212018fe7bfe6b0ff')),
        ),
    ),
}


def crc32c_table_opt_in_body_history(role, current, native_row):
    if type(role) is not str or role not in CRC32C_TABLE_OPT_IN_HISTORY or type(current) is not bytes:
        raise ValueError("CRC32C_TABLE_OPT_IN_BODY_ROLE")
    prior_pin, current_pin, history = CRC32C_TABLE_OPT_IN_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("CRC32C_TABLE_OPT_IN_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(history):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == prior_pin)
    rebuilt = prior
    for offset, old, new, before, after in history:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_crc32c_table_opt_in_v72(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior CRC32C table opt-in production body for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14221361
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    refused = 0
    for role, (prior_pin, current_pin, _) in CRC32C_TABLE_OPT_IN_HISTORY.items():
        current = bodies[role]
        row = rows[role]
        prior = crc32c_table_opt_in_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "CRC32C_TABLE_OPT_IN_BODY_ROLE"),
            (role, None, row, "CRC32C_TABLE_OPT_IN_BODY_ROLE"),
            (role, prior, row, "CRC32C_TABLE_OPT_IN_BODY_ROW"),
            (role, flipped, row, "CRC32C_TABLE_OPT_IN_BODY_ROW"),
            (role, current + b"x", row, "CRC32C_TABLE_OPT_IN_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "CRC32C_TABLE_OPT_IN_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "CRC32C_TABLE_OPT_IN_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                crc32c_table_opt_in_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign CRC32C table opt-in body history admitted")
        need(role_refused == 7)
        refused += role_refused
        bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 14)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding CRC32C table opt-in material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14219475
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 1886
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in CRC32C_TABLE_OPT_IN_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in CRC32C_TABLE_OPT_IN_HISTORY])
    print("CLANG_FS_CRC32C_TABLE_OPT_IN_HISTORY_PURE state=PASS positive=2 refused=14 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


VOLUME_HEAD_FIXED_DIGEST_TAIL_HISTORY = {
    'src/volume_head.cpp': (
        (34489, 'b2fc649d1a50567c946a1999eeed250f8e0519e56b10f2ba273f4a4e1934619e', 'af4fd1948b7893bb98803667e616552f74bd87c1', 'b91856fd5c4fcb416f6e1cc19936801af22977d6f887aed1c9eb97e96c4f121b'),
        (34540, '7a7fd3893a8de71c1ff5942895831c06e71593f2245dd249b04a2f8abd8eda9c', '610d7012da334f392d045046b87ff38b98375dd0', 'ac1fa73218577161c1964c21438c065c85b681856a805e78e2cd39dc85cd0f2b'),
        (
            (5167, b'b.begin()+digest_at', b'b.end()-std::ptrdiff_t{digest_bytes}', (34489, 'b2fc649d1a50567c946a1999eeed250f8e0519e56b10f2ba273f4a4e1934619e', 'af4fd1948b7893bb98803667e616552f74bd87c1', 'b91856fd5c4fcb416f6e1cc19936801af22977d6f887aed1c9eb97e96c4f121b'), (34506, 'b21600d2f8ea8424192da4c54f34c7258a12042b436a89a6b409aaf293b29394', '74c3631d3cc49c2ad475639e6869fe5704a80cf6', 'da397c2f65c0fefc0a8167fcebf2c0ea36fda73f632d87ef994eb3c7abe14e4b')),
            (5512, b'b.begin()+digest_at', b'b.end()-std::ptrdiff_t{digest_bytes}', (34506, 'b21600d2f8ea8424192da4c54f34c7258a12042b436a89a6b409aaf293b29394', '74c3631d3cc49c2ad475639e6869fe5704a80cf6', 'da397c2f65c0fefc0a8167fcebf2c0ea36fda73f632d87ef994eb3c7abe14e4b'), (34523, 'f3b3d60eb338f70ce3a386d80ae0ac6a5ae9d6f85b170eb3f3faaabc374aa268', 'a782a555231fb5eccd0af42540ad6c91fb1e4b51', 'd9a016ce8c7629268a6450f76da53e87eb18fcde817cf3e424a728008df74d5f')),
            (6382, b'b.begin()+digest_at', b'b.end()-std::ptrdiff_t{digest_bytes}', (34523, 'f3b3d60eb338f70ce3a386d80ae0ac6a5ae9d6f85b170eb3f3faaabc374aa268', 'a782a555231fb5eccd0af42540ad6c91fb1e4b51', 'd9a016ce8c7629268a6450f76da53e87eb18fcde817cf3e424a728008df74d5f'), (34540, '7a7fd3893a8de71c1ff5942895831c06e71593f2245dd249b04a2f8abd8eda9c', '610d7012da334f392d045046b87ff38b98375dd0', 'ac1fa73218577161c1964c21438c065c85b681856a805e78e2cd39dc85cd0f2b')),
        ),
    ),
}


def volume_head_fixed_digest_tail_body_history(role, current, native_row):
    if type(role) is not str or role not in VOLUME_HEAD_FIXED_DIGEST_TAIL_HISTORY or type(current) is not bytes:
        raise ValueError("VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROLE")
    prior_pin, current_pin, history = VOLUME_HEAD_FIXED_DIGEST_TAIL_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(history):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == prior_pin)
    rebuilt = prior
    for offset, old, new, before, after in history:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_volume_head_fixed_digest_tail_v73(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior volume head fixed digest tail production body for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14221412
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    refused = 0
    for role, (prior_pin, current_pin, _) in VOLUME_HEAD_FIXED_DIGEST_TAIL_HISTORY.items():
        current = bodies[role]
        row = rows[role]
        prior = volume_head_fixed_digest_tail_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROLE"),
            (role, None, row, "VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROLE"),
            (role, prior, row, "VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROW"),
            (role, flipped, row, "VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROW"),
            (role, current + b"x", row, "VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "VOLUME_HEAD_FIXED_DIGEST_TAIL_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                volume_head_fixed_digest_tail_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign volume head fixed digest tail body history admitted")
        need(role_refused == 7)
        refused += role_refused
        bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 7)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding volume head fixed digest tail material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14221361
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 51
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in VOLUME_HEAD_FIXED_DIGEST_TAIL_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in VOLUME_HEAD_FIXED_DIGEST_TAIL_HISTORY])
    print("CLANG_FS_VOLUME_HEAD_FIXED_DIGEST_TAIL_HISTORY_PURE state=PASS positive=1 refused=7 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_HISTORY = {
    'src/native_hybrid_backing.cpp': (
        (35005, '8a5c10859057574301ba8d3e9b4d0a184e2485f19a25135139df68ea3d676902', '4ea82d17e4347bf05b82b63dd569ac0e6b00285c', 'b517cb4ac31aa28576c11fba73049af0be621cd50e809832e1f9249bf73bbe81'),
        (35016, '6a972f8ac15d56aaef13b480278b3f942e8679db92b8bafae1dbb8b8e4518c97', '6b630128de1fbcd91d7e52c846136faf8eb881f5', '3f4778ba49185babf4a0167527e47cd6df3552482892ee62f2c5e4a5be45e794'),
        (
            (2518, b'std::copy_n(bytes.begin()+offset,N,result.begin());', b'std::copy_n(bytes.subspan(offset,N).begin(),N,result.begin());', (35005, '8a5c10859057574301ba8d3e9b4d0a184e2485f19a25135139df68ea3d676902', '4ea82d17e4347bf05b82b63dd569ac0e6b00285c', 'b517cb4ac31aa28576c11fba73049af0be621cd50e809832e1f9249bf73bbe81'), (35016, '6a972f8ac15d56aaef13b480278b3f942e8679db92b8bafae1dbb8b8e4518c97', '6b630128de1fbcd91d7e52c846136faf8eb881f5', '3f4778ba49185babf4a0167527e47cd6df3552482892ee62f2c5e4a5be45e794')),
        ),
    ),
    'src/protected_stripe_image.cpp': (
        (28081, '891b93065dd8f5e850b3e90deabdd554a80ae698125b4c2aff5522ac959afbc9', '8175b4f9a34feb5525e63bb868fc1196b9804e75', '9fd4a25a58aeea24388899a266ec90e6c089fec5cb8cb42e5f9e46795050f3a2'),
        (28162, '9069827568abb80ad796d8811837884943fbdf0697501442ed9352992f3c066e', 'aca2c7f0424f2d89643fcf8914c2746489216469', 'bf88375e36aef4e7e4cb240d5e93389fcfcbde96ab07f421e1212b1783405456'),
        (
            (1537, b'std::copy_n(bytes.begin()+offset,N,result.begin());', b'std::copy_n(bytes.subspan(offset,N).begin(),N,result.begin());', (28081, '891b93065dd8f5e850b3e90deabdd554a80ae698125b4c2aff5522ac959afbc9', '8175b4f9a34feb5525e63bb868fc1196b9804e75', '9fd4a25a58aeea24388899a266ec90e6c089fec5cb8cb42e5f9e46795050f3a2'), (28092, '6073e77d5a35f22e9a5468ad42c493b9de856bc3470a38219239136f5a15bad2', 'd54ab8b032d8dcfffd9695225fdaef97861fbad7', '615fa8bf1326c016aa0a1db6a2dd57e4bbd1397eb63273393bff82154f60bb2f')),
            (19286, b'std::ranges::copy(record_digest(data),descriptor.begin()+descriptor_hashes+(i+at)*Digest{}.size());', b'std::ranges::copy(record_digest(data),std::span(descriptor).subspan(descriptor_hashes+(i+at)*Digest{}.size(),Digest{}.size()).begin());', (28092, '6073e77d5a35f22e9a5468ad42c493b9de856bc3470a38219239136f5a15bad2', 'd54ab8b032d8dcfffd9695225fdaef97861fbad7', '615fa8bf1326c016aa0a1db6a2dd57e4bbd1397eb63273393bff82154f60bb2f'), (28128, '2e24093b7d72239abdf12ffadb24d32217504b505f894d2fb1a03244c09bc26f', '24609222253bca3df86179ef8bff842b5a2801d2', 'dfce352ea8d6cc2fabc6726dbb8f66ddacd6bea2d5be8000c8a85033a69b35c3')),
            (19837, b'std::ranges::copy(record,descriptor_unit.begin()+offset);', b'std::ranges::copy(record,std::span(descriptor_unit).subspan(offset,record.size()).begin());', (28128, '2e24093b7d72239abdf12ffadb24d32217504b505f894d2fb1a03244c09bc26f', '24609222253bca3df86179ef8bff842b5a2801d2', 'dfce352ea8d6cc2fabc6726dbb8f66ddacd6bea2d5be8000c8a85033a69b35c3'), (28162, '9069827568abb80ad796d8811837884943fbdf0697501442ed9352992f3c066e', 'aca2c7f0424f2d89643fcf8914c2746489216469', 'bf88375e36aef4e7e4cb240d5e93389fcfcbde96ab07f421e1212b1783405456')),
        ),
    ),
}


def protected_stripe_hybrid_unsigned_span_body_history(role, current, native_row):
    if type(role) is not str or role not in PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_HISTORY or type(current) is not bytes:
        raise ValueError("PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROLE")
    prior_pin, current_pin, history = PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(history):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == prior_pin)
    rebuilt = prior
    for offset, old, new, before, after in history:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_protected_stripe_hybrid_unsigned_span_v74(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior protected stripe hybrid unsigned span offsets production bodies for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14221504
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    refused = 0
    for role, (prior_pin, current_pin, _) in PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_HISTORY.items():
        current = bodies[role]
        row = rows[role]
        prior = protected_stripe_hybrid_unsigned_span_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROLE"),
            (role, None, row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROLE"),
            (role, prior, row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
            (role, flipped, row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
            (role, current + b"x", row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                protected_stripe_hybrid_unsigned_span_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign protected stripe hybrid unsigned span offsets body history admitted")
        need(role_refused == 7)
        refused += role_refused
        bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 14)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding protected stripe hybrid unsigned span offsets material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14221412
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 92
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_HISTORY])
    print("CLANG_FS_PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_HISTORY_PURE state=PASS positive=2 refused=14 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


LEGACY_CRC32_IEEE_SLICE4_HISTORY = {
    "src/container.cpp": (
        (21556, '1ff6d4aeb9451044186013a9be8b002750ae5ca5d8c74b7757be371231be1961', '6061143f2135b9fdf7933b4324a89d8c5ffdd6de', '44ef53d27b5d0700a055209fb7342e52976d3300dc3458cad9531e5c187a7619'),
        (22856, '7cc85be2fb7d2f983a32fc394aef7d48a75aa5c1d1e88f5fc217d82dc85fe904', 'a0b1fd6b4ffe3d5acd70f113b13ece08263e7423', '1a95c90893c9df045a3cac0a33726e0c0f6f534d251d761759780ff70e8d5383'),
        (
            (2325, b'constexpr auto kCrcTable = [] {\n  std::array<std::uint32_t, 256> table{};\n  for (std::uint32_t i = 0; i < 256; ++i) {\n    std::uint32_t c = i;\n    for (unsigned b = 0; b < 8; ++b) c = (c >> 1) ^ ((c & 1U) ? 0xedb88320U : 0U);\n    table[i] = c;\n  }\n  return table;\n}();\nstd::uint32_t crc32(const std::uint8_t* data, std::size_t length, std::uint32_t previous = 0) noexcept {\n  std::uint32_t crc = ~previous;\n  for (std::size_t i = 0; i < length; ++i)\n    crc = kCrcTable[(crc ^ data[i]) & 0xffU] ^ (crc >> 8);\n  return ~crc;\n}\n', b'constexpr auto kCrcTable = [] {\n  std::array<std::uint32_t, 256> table{};\n  for (std::uint32_t i = 0; i < 256; ++i) {\n    std::uint32_t c = i;\n    for (unsigned b = 0; b < 8; ++b) c = (c >> 1) ^ ((c & 1U) ? 0xedb88320U : 0U);\n    table[i] = c;\n  }\n  return table;\n}();\n#if defined(FLITZFS_LEGACY_CRC32_SLICE4_R0)\n// Explicit private CRC32-IEEE evaluation option. Default remains the exact\n// scalar byte table; do not confuse this polynomial with iSCSI CRC32C.\nstatic_assert(FLITZFS_LEGACY_CRC32_SLICE4_R0 == 1, "slice-by-four option requires value 1");\nconstexpr auto kCrcSlice4 = [] {\n  std::array<std::array<std::uint32_t, 256>, 4> tables{};\n  tables[0] = kCrcTable;\n  for (std::size_t lane = 1; lane < tables.size(); ++lane)\n    for (std::size_t i = 0; i < tables[lane].size(); ++i) {\n      const auto c = tables[lane - 1][i];\n      tables[lane][i] = kCrcTable[c & 0xffU] ^ (c >> 8);\n    }\n  return tables;\n}();\n#endif\nstd::uint32_t crc32(const std::uint8_t* data, std::size_t length, std::uint32_t previous = 0) noexcept {\n  std::uint32_t crc = ~previous;\n#if defined(FLITZFS_LEGACY_CRC32_SLICE4_R0)\n  std::size_t i = 0;\n  for (; length - i >= 4; i += 4) {\n    // Explicit LE assembly: no unaligned access, aliasing, or native byte-order assumption.\n    const std::uint32_t word = std::uint32_t{data[i]} |\n        (std::uint32_t{data[i + 1]} << 8) | (std::uint32_t{data[i + 2]} << 16) |\n        (std::uint32_t{data[i + 3]} << 24);\n    const auto t = crc ^ word;\n    crc = kCrcSlice4[3][t & 0xffU] ^ kCrcSlice4[2][(t >> 8) & 0xffU] ^\n        kCrcSlice4[1][(t >> 16) & 0xffU] ^ kCrcSlice4[0][t >> 24];\n  }\n  for (; i < length; ++i)\n    crc = kCrcTable[(crc ^ data[i]) & 0xffU] ^ (crc >> 8);\n#else\n  for (std::size_t i = 0; i < length; ++i)\n    crc = kCrcTable[(crc ^ data[i]) & 0xffU] ^ (crc >> 8);\n#endif\n  return ~crc;\n}\n', (21556, '1ff6d4aeb9451044186013a9be8b002750ae5ca5d8c74b7757be371231be1961', '6061143f2135b9fdf7933b4324a89d8c5ffdd6de', '44ef53d27b5d0700a055209fb7342e52976d3300dc3458cad9531e5c187a7619'), (22856, '7cc85be2fb7d2f983a32fc394aef7d48a75aa5c1d1e88f5fc217d82dc85fe904', 'a0b1fd6b4ffe3d5acd70f113b13ece08263e7423', '1a95c90893c9df045a3cac0a33726e0c0f6f534d251d761759780ff70e8d5383')),
        ),
    ),
}


def legacy_crc32_ieee_slice4_body_history(role, current, native_row):
    if type(role) is not str or role not in LEGACY_CRC32_IEEE_SLICE4_HISTORY or type(current) is not bytes:
        raise ValueError("PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROLE")
    prior_pin, current_pin, history = LEGACY_CRC32_IEEE_SLICE4_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW")
    prior = current
    for offset, old, new, before, after in reversed(history):
        need(gateway_entry_workflow_pin(prior) == after)
        need(prior[offset:offset + len(new)] == new)
        prior = prior[:offset] + old + prior[offset + len(new):]
        need(gateway_entry_workflow_pin(prior) == before)
    need(gateway_entry_workflow_pin(prior) == prior_pin)
    rebuilt = prior
    for offset, old, new, before, after in history:
        need(gateway_entry_workflow_pin(rebuilt) == before)
        need(rebuilt[offset:offset + len(old)] == old)
        rebuilt = rebuilt[:offset] + new + rebuilt[offset + len(old):]
        need(gateway_entry_workflow_pin(rebuilt) == after)
    need(rebuilt == current)
    return prior


def project_legacy_crc32_ieee_slice4_v75(gate, raw, static_raw, obs, material_gate):
    """Restore only the exact prior legacy IEEE CRC32 slice4 opt-in production body for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14222804
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    refused = 0
    for role, (prior_pin, current_pin, _) in LEGACY_CRC32_IEEE_SLICE4_HISTORY.items():
        current = bodies[role]
        row = rows[role]
        prior = legacy_crc32_ieee_slice4_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROLE"),
            (role, None, row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROLE"),
            (role, prior, row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
            (role, flipped, row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
            (role, current + b"x", row, "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                legacy_crc32_ieee_slice4_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign legacy IEEE CRC32 slice4 opt-in body history admitted")
        need(role_refused == 7)
        refused += role_refused
        bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 7)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding legacy IEEE CRC32 slice4 opt-in material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14221504
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 1300
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in LEGACY_CRC32_IEEE_SLICE4_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in LEGACY_CRC32_IEEE_SLICE4_HISTORY])
    print("CLANG_FS_LEGACY_CRC32_IEEE_SLICE4_HISTORY_PURE state=PASS positive=1 refused=7 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


NAMED_GO_QA_HISTORY = {
    'tests/native_corpus_fixture.hpp': (
        (5010, 'c1f15544064edfdb5b2e5d20adb4b719adfed8b5d8f1cf58a4ef22d234bb13f5', '6247632d6409c0dd4075cf3515eace4c16ff00e2', '28458907dfd1d662e51daf161042a90172676bcad9e5c3a7c3ded1c652dda736'),
        (5515, '77d6182ec1672e1900738a3ae3fce222188d5b8ec6032fbe9910b4015a971666', '4754c5c38113b742a63551b14356184e4867deeb', '55bfffd1a04b3a1ff27762514a0e7c5bf2e7bb86d2f93deece5b5c6e4fcf2c4b'),
        (
            (389, (
                b'  explicit NamedCorpusFixture(const std::filesys'
                b'tem::path& path):input_(flitzfs::ReadOnlyFile::o'
                b'pen(path)) {\n'
            ),
             (375, '09339e5e056d9ef08d5eb9b6879542ef05839ced27df8fd3afd0c88313999817', '7441b7d98457de371ffee8eb5df790d2576e3f20', '1205648984a5444e08e4fe0d339cdde5d72a2e423f31cb9885c885e8b22e0075')),
            (2727, (
                b'  const std::vector<File>& files() const noexcep'
                b't {return files_;}\n'
            ),
             (195, '61e6be49d7fe4f7d0a4d93732ba4fc59f07c35b5e043bc63a2076df25c661f8f', 'd5fdc6a53725537cc4155d2c20cfa3dc5e76b676', '8e0650ed814d1c21efe7e6993720f02121f0d54b8845d268087041d1845d0256')),
            (3434, (
                b'  std::vector<std::byte> take(std::uint64_t offs'
                b'et,std::size_t bytes) const {\n'
            ),
             (124, '30f5b96bd9dcce0fe61aacebb5f4de86300664df087d36570c07b3d215402b81', '2cd4d4c890ad931eec5898025a28ac3b27000686', 'b12e83d73009c176305c53aff9a9888739923f0427bb03393d9966477d25736e')),
            (3711, (
                b'    if(bytes)input_.read_exact_at(offset,data.da'
                b'ta(),data.size());\n'
            ),
             (113, '080dca64cbc30e6fdfe61cd7b079f946913642e46fb8b7ed9d1d4a6dd20b6fd8', 'bb8909efd90de4890bfd90d1510fcf773b09edca', 'b983c4343dd275b5a53331d5d6bc2523a19641b89dc40ad71fd913a0ae9ba0be')),
            (3845, (
                b'  flitzfs::ReadOnlyFile input_;\n'
            ),
             (51, '777e99e7bd6e1fcde01236abb24d1b66518ecf61fc019b9b7c13a5875a208e0b', '9ba6f9e4880ee33d7792fd6eddebf486fc1578f0', '1311b2b8344cffcd361bc3467722517e77e8927587c7241fc8bb65624fab95d9')),
        ),
    ),
    'tests/native_read_trace_fixture.hpp': (
        (5760, '46343f656669e6e8123f51c469c0a4d8767b8d7ced3651e55d024d57b3fdd49c', '9b17007c2fe79ee956fcdf5be5ed8ec535c4804b', '7b4ccb3d28518b7e367c3fd7fa628fc01362bfe3fde917dd170b0f06f1d612b2'),
        (6344, 'da130f2d391035a808af2b8bba476f592c9b10fe7653bee8d9239be9643d7844', '4619a59186b2d1ee30400961f445fa55c3279450', 'd6b81f13b90eb2de5725a6fac54ac95ae87d3ab419d5583ba255ca0f0687d95e'),
        (
            (2030, (
                b'// receipt per trace and API. No provider writes'
                b' are permitted.\n'
            ),
             (166, '3a5a08ca836893988d715421f0127ca520b512c1c3607daa750b0d3290f6158b', 'b530729a52c70cf771b7eb6206375d1eec7b0e34', 'ffd8f414e010a32dc07fba9380ab90be23a8db4056ae36da2d2a6750f6a0e511')),
            (2421, (
                b'    flitzfs::NativeImageStorage storage,bool res'
                b'olve_all=true) {\n'
            ),
             (110, '78cc742a0d0be22dc65a791d6a9fc53229cf40dde849ea22a8713da67b373ade', '6f9e818ced956edb244b785f9f74ed219fac4fbc', 'fa8da3ad627406457dbe27d881bacecff8f4578f53cbb41aa9d6761b73e7a694')),
            (3447, (
                b'    if(mode=="retained") {\n      const auto iden'
                b'tity=snapshot->identity();\n'
            ),
             (424, 'ee895ff69f4ee2700074577e3e8ed2308666c113e01b802618cbd9297aec655c', 'c6c76b2660140af0ad5e54812a74bf58d7872afe', '104df56c550d3bd522a409d997387eebea66309bb01f8a836db00538d1272fae')),
            (4800, (
                b'    if(results.size()!=trace.requests.size() || '
                b'reads.writes || reads.fences || open.writes ||\n'
            ),
             (183, 'db514787eba665e876c201d39c76d4abb14176592824cb31226f5f0090c79712', '1c9211bc6b7f53db93270a24ef3aa7f3e7d41cd2', 'f81d9bfe51be2b6e05519d3b5139b60b3fbf99c071dad59a2cedd7d31883b6cc')),
        ),
    ),
    'tests/profile_numeric_scale.cpp': (
        (35395, 'b8b98cd07b6cdcda7fff0c37a94956f7c10741df3b1304b2d337578edc1c3191', '59ca9505e420f51ddc12c98efad85df568cef088', '21c065af44d41a7377966befe2809f23b4e1dd93c8347d08d2f91929d53dbde6'),
        (46797, '66adcae156d09900b2b75e80859efe00da368f6f67262d6c4902793f70ceeaaa', '0a57e85e445a5aced31dac648940813efc0016cc', '586a54ca7c011369f8df5be44c7309de55c806dd10c91939293185336ffcf800'),
        11358,
    ),
    'docs/BENCHMARK_PROTOCOL.md': (
        (286259, 'b0d274f83762d99de9f0260ea21a28d17dbab4e64f451992b5cb8a12b03b0f19', '0eff5199ce46c0a362ffb5dd076ec51363124a0a', '5784c8c4574fd6d7363309c08bbe635fe04932de997d46d3f369ec971afada7c'),
        (291136, '457ae9f90a7af72db35416a9b6cbdbf7b3390978a7a0e8efc53f00af00a31696', '34f1772940a43b4d26d96ad9605f18f403c6666e', '18d167102ea08ccd94509c6f3b180a5c9c1f520e588f8277648b438349f9e062'),
        (4877, 'f30b50b3a5b94180fe41feae599f13476d77456d178d8132f17f1127d000ad92', 'cadbdc784dd33ae5bef2fc7c97402c749ec51af6', 'f3040c8d855da7c24d14089655589111cd4d6573d273593e0e97678cadaf0239'),
    ),
}
NAMED_GO_QA_TU = 'tests/profile_numeric_scale.cpp'
NAMED_GO_QA_DOC = 'docs/BENCHMARK_PROTOCOL.md'


def named_go_qa_body_history(role, current, native_row):
    if type(role) is not str or role not in NAMED_GO_QA_HISTORY or type(current) is not bytes:
        raise ValueError("NAMED_GO_QA_BODY_ROLE")
    prior_pin, current_pin, inverse = NAMED_GO_QA_HISTORY[role]
    if (gateway_entry_workflow_pin(current) != current_pin
            or native_row != ("100644", "blob", current_pin[2])):
        raise ValueError("NAMED_GO_QA_BODY_ROW")
    if role == NAMED_GO_QA_TU:
        prior = current[inverse:inverse + prior_pin[0]]
    elif role == NAMED_GO_QA_DOC:
        prior = current[:prior_pin[0]]
        if gateway_entry_workflow_pin(current[prior_pin[0]:]) != inverse:
            raise ValueError("NAMED_GO_QA_BODY_INVERSE")
    else:
        prior = current
        for offset, old_span, selected_pin in reversed(inverse):
            if gateway_entry_workflow_pin(prior[offset:offset + selected_pin[0]]) != selected_pin:
                raise ValueError("NAMED_GO_QA_BODY_INVERSE")
            prior = prior[:offset] + old_span + prior[offset + selected_pin[0]:]
    if gateway_entry_workflow_pin(prior) != prior_pin:
        raise ValueError("NAMED_GO_QA_BODY_INVERSE")
    return prior


def project_named_go_qa_v76(gate, raw, static_raw, obs, material_gate, doc_raw):
    """Restore only the exact prior test bodies and benchmark protocol metadata for historical material controls."""
    current_doc = gate.derive_current_policy(raw, static_raw, obs, material_gate)
    need(current_doc["counts"]["material"] == 702
         and current_doc["counts"]["materialBytes"] == 14235295
         and gateway_entry_workflow_pin(static_raw) == GROUPED_MIXED_STATIC_CURRENT)
    rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    bodies = dict(obs["bodies"])
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    need(NAMED_GO_QA_DOC not in bodies)
    refused = 0
    for role, (prior_pin, current_pin, _) in NAMED_GO_QA_HISTORY.items():
        current = doc_raw if role == NAMED_GO_QA_DOC else bodies[role]
        row = rows[role]
        prior = named_go_qa_body_history(role, current, row)
        flipped = bytes([current[0] ^ 1]) + current[1:]
        cases = (
            (role + ".other", current, row, "NAMED_GO_QA_BODY_ROLE"),
            (role, None, row, "NAMED_GO_QA_BODY_ROLE"),
            (role, prior, row, "NAMED_GO_QA_BODY_ROW"),
            (role, flipped, row, "NAMED_GO_QA_BODY_ROW"),
            (role, current + b"x", row, "NAMED_GO_QA_BODY_ROW"),
            (role, current, ("100755", "blob", current_pin[2]), "NAMED_GO_QA_BODY_ROW"),
            (role, current, ("100644", "blob", "0" * 40), "NAMED_GO_QA_BODY_ROW"),
        )
        role_refused = 0
        for name, body, native_row, reason in cases:
            try:
                named_go_qa_body_history(name, body, native_row)
            except ValueError as error:
                need(str(error) == reason)
                role_refused += 1
            else:
                raise AssertionError("foreign standalone Go QA body history admitted")
        need(role_refused == 7)
        refused += role_refused
        if role != NAMED_GO_QA_DOC:
            bodies[role] = prior
        rows[role] = ("100644", "blob", material_gate.native("blob", prior))
        need(rows[role] == ("100644", "blob", prior_pin[2]))
    need(refused == 28)
    need(len(rows) == 2415 and workload_plan_native_shape(rows) == WORKLOAD_PLAN_SHAPE_CURRENT)
    dirs = sorted((path for path, native_row in rows.items() if native_row[1] == "tree"),
                  key=lambda p: (-p.count("/"), p))
    for directory in [*dirs, ""]:
        children = [(path.rpartition("/")[2].encode("utf-8"), mode, oid)
                    for path, (mode, _, oid) in rows.items()
                    if path.rpartition("/")[0] == directory]
        need(bool(children))
        oid = material_gate.canonical_tree(children)
        if directory:
            rows[directory] = ("040000", "tree", oid)
        else:
            tree = oid
    tree_raw = b"".join((mode + " " + kind + " " + oid + "\t" + path + "\0").encode("utf-8")
                        for path, (mode, kind, oid) in sorted(rows.items()))
    commit = (b"tree " + tree.encode("ascii") + b"\nparent " + obs["head"].encode("ascii") +
              b"\nauthor Fixture <fixture@example.invalid> 1 +0000\n"
              b"committer Fixture <fixture@example.invalid> 1 +0000\n\n"
              b"Synthetic preceding standalone Go named-read QA material projection\n")
    head = material_gate.native("commit", commit)
    manifest = material_gate.build_manifest(static_raw, commit, tree_raw, head, tree, bodies)
    prior_obs = {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
                 "rows": tree_raw, "bodies": bodies, "summary": {}}
    prior_doc = gate.derive_current_policy(raw, static_raw, prior_obs, material_gate)
    need(prior_doc["counts"]["materialBytes"] == 14222804
         and current_doc["counts"]["materialBytes"] - prior_doc["counts"]["materialBytes"] == 12491
         and {k: v for k, v in current_doc["counts"].items() if k != "materialBytes"}
             == {k: v for k, v in prior_doc["counts"].items() if k != "materialBytes"}
         and current_doc["configured"] == prior_doc["configured"]
         and current_doc["options"] == prior_doc["options"])
    need([item for item in current_doc["material"] if item[0] not in NAMED_GO_QA_HISTORY] ==
         [item for item in prior_doc["material"] if item[0] not in NAMED_GO_QA_HISTORY])
    print("CLANG_FS_NAMED_GO_QA_HISTORY_PURE state=PASS positive=4 refused=28 "
          "configure=NO event_admission=NO")
    return prior_obs, current_doc


def main():
    need(len(sys.argv) == 9 and sys.flags.isolated and sys.flags.no_site
         and sys.flags.dont_write_bytecode and not sys.flags.optimize
         and sys.version_info[:3] == (3,15,3) and sys.platform == "linux"
         and os.uname().machine == "x86_64")
    module, policy, material_module, observer_module, enrollment, calibration_module, configure_module, source = (
        pathlib.Path(x).absolute() for x in sys.argv[1:])
    fixed = {"RUNNER_ENVIRONMENT": "github-hosted", "RUNNER_OS": "Linux",
             "RUNNER_ARCH": "X64", "GITHUB_REPOSITORY": "strmt7/FlitzFS",
             "GITHUB_REF": "refs/heads/main", "GITHUB_RUN_ATTEMPT": "1",
             "GITHUB_ACTOR": "strmt7", "GITHUB_TRIGGERING_ACTOR": "strmt7",
             "FLITZ_L0_PUBLIC": "public:false",
             "GITHUB_WORKFLOW_REF":
                 "strmt7/FlitzFS/.github/workflows/clang-fs-l0-configuration.yml@refs/heads/main"}
    need(all(os.environ.get(k) == v for k,v in fixed.items())
         and os.environ.get("GITHUB_EVENT_NAME") in ("workflow_dispatch", "push")
         and "GH_TOKEN" not in os.environ and "GITHUB_TOKEN" not in os.environ)
    head, run = os.environ.get("GITHUB_SHA"), os.environ.get("GITHUB_RUN_ID")
    need(type(head) is str and re.fullmatch(r"[a-f0-9]{40}", head)
         and head == os.environ.get("EXPECTED_HEAD") == os.environ.get("GITHUB_WORKFLOW_SHA")
         and type(run) is str and re.fullmatch(r"[0-9]{1,32}", run)
         and source.is_absolute() and source.resolve(strict=True) == source
         and str(source) == os.environ.get("GITHUB_WORKSPACE"))
    temp = pathlib.Path(os.environ.get("RUNNER_TEMP", ""))
    gate = load_gate(module, (GATE_BYTES, GATE_SHA), "flitz_clang_fs_l0_gate")
    material_gate = load_gate(material_module, MATERIAL_PIN, "flitz_material_pure")
    observer = load_gate(observer_module, OBSERVER_PIN, "flitz_material_observer")
    cal = load_gate(calibration_module, CALIBRATION_PIN, "flitz_material_calibration")
    configure = load_gate(configure_module, CONFIGURE_PIN, "flitz_extended_configure_mode")
    extended_selection_controls(configure)
    receipt_selection_controls(configure)
    receipt_dashboard_selection_controls(configure)
    raw = policy.read_bytes()
    gate.load_policy(raw)
    static_raw = exact_source(enrollment, ENROLLMENT_PIN)
    obs, first_receipt = observer.prepare_initial(
        cal, material_gate, static_raw, source, temp, head, run, os.environ.get("RUNNER_TRACKING_ID"))
    ready_go_projection_other_controls(material_gate)
    parent_capture_projection_other_controls(material_gate)
    metadata_workflow_raw = observer.held_body(source, ROOT_PAIR_METADATA_WORKFLOW_ROLE, "100644", 73728)
    current_rows = material_gate.parse_native_tree(obs["rows"], obs["tree"])
    _, metadata_dormant = root_pair_metadata_workflow_history(ROOT_PAIR_METADATA_WORKFLOW_ROLE, metadata_workflow_raw, current_rows.get(ROOT_PAIR_METADATA_WORKFLOW_ROLE))
    root_pair_metadata_workflow_history_controls(metadata_dormant)
    root_pair_metadata_workflow_corrected_controls(metadata_dormant)
    plan_raw = observer.held_body(source, WORKLOAD_PLAN_ROLE, "100644", 65536)
    named_go_doc_raw = observer.held_body(source, NAMED_GO_QA_DOC, "100644", 512*1024)
    named_go_qa_obs, current_doc = project_named_go_qa_v76(gate, raw, static_raw, obs, material_gate, named_go_doc_raw)
    legacy_crc32_ieee_slice4_obs, _ = project_legacy_crc32_ieee_slice4_v75(gate, raw, static_raw, named_go_qa_obs, material_gate)
    protected_stripe_hybrid_unsigned_span_obs, _ = project_protected_stripe_hybrid_unsigned_span_v74(gate, raw, static_raw, legacy_crc32_ieee_slice4_obs, material_gate)
    volume_head_fixed_digest_tail_obs, _ = project_volume_head_fixed_digest_tail_v73(gate, raw, static_raw, protected_stripe_hybrid_unsigned_span_obs, material_gate)
    crc32c_table_opt_in_obs, _ = project_crc32c_table_opt_in_v72(gate, raw, static_raw, volume_head_fixed_digest_tail_obs, material_gate)
    controlled_login_initial_fence_obs, _ = project_controlled_login_initial_fence_v71(gate, raw, static_raw, crc32c_table_opt_in_obs, material_gate)
    indexed_signedness_obs, _ = project_indexed_signedness_v70(gate, raw, static_raw, controlled_login_initial_fence_obs, material_gate)
    read_only_owner_obs, _ = project_read_only_owner_v69(gate, raw, static_raw, indexed_signedness_obs, material_gate)
    warning_pair_obs, _ = project_warning_pair_v68(gate, raw, static_raw, read_only_owner_obs, material_gate)
    v66_obs, _ = project_domain_test_v66(gate, raw, static_raw, warning_pair_obs, material_gate)
    v65_obs, _ = project_zstd160_test_v65(gate, raw, static_raw, v66_obs, material_gate)
    benchmark_plan_obs, benchmark_plan_prior = project_benchmark96_workload_v67(
        gate, raw, static_raw, v65_obs, material_gate, plan_raw)
    v64_obs, _ = project_workload_plan_v64(
        gate, raw, static_raw, benchmark_plan_obs, material_gate, benchmark_plan_prior)
    v58_obs, _ = project_packed_query_cache_v64(gate, raw, static_raw, v64_obs, material_gate)
    v63_static, v63_obs, _ = project_grouped_mixed_v63(gate, raw, static_raw, v58_obs, material_gate)
    grouped_mixed_v58_current_controls(gate, raw, static_raw, v58_obs, material_gate)
    grouped_prior_obs, _ = project_grouped_retention_root_v63(gate, raw, v63_static, v63_obs, material_gate)
    v57_static, v57_obs = project_root_pair_metadata_v57(
        gate, raw, v63_static, grouped_prior_obs, material_gate, metadata_workflow_raw)
    workflow_raw = observer.held_body(source, GATEWAY_ENTRY_WORKFLOW_ROLE, "100644", 65536)
    _, dormant_raw = gateway_entry_workflow_history(GATEWAY_ENTRY_WORKFLOW_ROLE, workflow_raw, current_rows.get(GATEWAY_ENTRY_WORKFLOW_ROLE))
    gateway_entry_workflow_history_controls(dormant_raw)
    v56_static, v56_obs = project_gateway_entry_v56(gate, raw, v57_static, v57_obs, material_gate, workflow_raw)
    v55_static, v55_obs = project_new17_gateway_v55(gate, raw, v56_static, v56_obs, material_gate)
    v54_static, v54_obs = project_failed_completion_v54(gate, raw, v55_static, v55_obs, material_gate)
    v53_static, v53_obs = project_product_operation_policy_v53(gate, raw, v54_static, v54_obs, material_gate)
    v52_static, v52_obs = project_combined_record_lane_and_store_entitlement_v52(gate, raw, v53_static, v53_obs, material_gate)
    v51_static, v51_obs = project_cfapi_local_projection_r0_v51(gate, raw, v52_static, v52_obs, material_gate)
    v50_static, v50_obs = project_fake_publication_models_v50(gate, raw, v51_static, v51_obs, material_gate)
    v49_static, v49_obs = project_file_confirmation_v49(gate, raw, v50_static, v50_obs, material_gate)
    v48_static, v48_obs = project_borrow_no_child_v48(gate, raw, v49_static, v49_obs, material_gate)
    v47_static, v47_obs = project_fixed16_cow_reuse_v47(gate, raw, v48_static, v48_obs, material_gate)
    v46_static, v46_obs = project_clean_file_ui_receipt_bridge_v46(gate, raw, v47_static, v47_obs, material_gate)
    v45_static, v45_obs = project_clean_file_ui_v45(gate, raw, v46_static, v46_obs, material_gate)
    v44_static, v44_obs = project_parent_capture_v44(gate, raw, v45_static, v45_obs, material_gate)
    v43_static, v43_obs = project_ready_go_test_v43(gate, raw, v44_static, v44_obs, material_gate)
    v42_static, v42_obs = project_fixed16_grouping_v42(gate, raw, v43_static, v43_obs, material_gate)
    v41_static, v41_obs = project_common_cpu_block_v41(gate, raw, v42_static, v42_obs, material_gate)
    v40_static, v40_obs = project_p1_runtime_models_v40(gate, raw, v41_static, v41_obs, material_gate)
    v39_static, v39_obs = project_native_cancel_fixture_v39(gate, raw, v40_static, v40_obs, material_gate)
    v38_static, v38_obs = project_clean_product_windows_cli_v38(gate, raw, v39_static, v39_obs, material_gate)
    v37_static, v37_obs = project_native_caller_token_metadata_v37(gate, raw, v38_static, v38_obs, material_gate)
    v36_static, v36_obs = project_store_provider_owner_v36(gate, raw, v37_static, v37_obs, material_gate)
    v35_static, v35_obs = project_native_snapshot_combined_v35(gate, raw, v36_static, v36_obs, material_gate)
    v34_static, v34_obs = project_native_cancel_model_v34(gate, raw, v35_static, v35_obs, material_gate)
    v33_static, v33_obs = project_native_snapshot_regression_v33(gate, raw, v34_static, v34_obs, material_gate)
    v32_static, v32_obs = project_committed_snapshot_v32(gate, raw, v33_static, v33_obs, material_gate)
    v31_static, v31_obs = project_bounded_research_v31(gate, raw, v32_static, v32_obs, material_gate)
    v30_static, v30_obs = project_clean_product_v30(gate, raw, v31_static, v31_obs, material_gate)
    v29_static, v29_obs = project_dirty_journal_v29(gate, raw, v30_static, v30_obs, material_gate)
    v28_static, v28_obs = project_native_capacity_v28(gate, raw, v29_static, v29_obs, material_gate)
    v27_static, v27_obs = project_native_bridge_v27(gate, raw, v28_static, v28_obs, material_gate)
    v26_static, v26_obs = project_persistent_v26(gate, raw, v27_static, v27_obs, material_gate)
    v25_static, v25_obs = project_emit_v25(gate, raw, v26_static, v26_obs, material_gate)
    v24_static, v24_obs = project_feature_v24(gate, raw, v25_static, v25_obs, material_gate)
    v23_static, v23_obs = project_native_v23(gate, raw, v24_static, v24_obs, material_gate)
    v22_static, v22_obs = project_cold_ticket_v22(gate, raw, v23_static, v23_obs, material_gate)
    v21_static, v21_obs = project_combined_v21(gate, raw, v22_static, v22_obs, material_gate)
    v20_static, v20_obs = project_clean_v20(gate, raw, v21_static, v21_obs, material_gate)
    prior_static, prior_obs = project_cfapi_p1_v19(gate, raw, v20_static, v20_obs, material_gate)
    observer_body_controls(observer, material_gate, prior_static)
    prior_doc = synthetic_controls(gate, raw, prior_static, prior_obs, material_gate)
    extended_controls(gate, raw, prior_static, prior_obs, material_gate, prior_doc)
    receipt_extended_controls(gate, raw, prior_static, prior_obs, material_gate, prior_doc)
    p1_current_controls(gate, raw, v20_static, v20_obs, material_gate)
    clean_current_controls(gate, raw, v21_static, v21_obs, material_gate)
    combined_v22_current_controls(gate, raw, v22_static, v22_obs, material_gate)
    cold_ticket_v23_current_controls(gate, raw, v23_static, v23_obs, material_gate)
    combined_native_v24_current_controls(gate, raw, v24_static, v24_obs, material_gate)
    store_feature_v25_current_controls(gate, raw, v25_static, v25_obs, material_gate)
    clean_cfapi_emit_v26_current_controls(gate, raw, v26_static, v26_obs, material_gate)
    clean_persistent_vault_v27_current_controls(gate, raw, v27_static, v27_obs, material_gate)
    clean_native_bridge_v28_current_controls(gate, raw, v28_static, v28_obs, material_gate)
    clean_native_capacity_v29_current_controls(gate, raw, v29_static, v29_obs, material_gate)
    clean_dirty_journal_v30_current_controls(gate, raw, v30_static, v30_obs, material_gate)
    clean_product_seed_v31_current_controls(gate, raw, v31_static, v31_obs, material_gate)
    bounded_research_v32_current_controls(gate, raw, v32_static, v32_obs, material_gate)
    committed_snapshot_v33_current_controls(gate, raw, v33_static, v33_obs, material_gate)
    native_snapshot_regression_v34_current_controls(gate, raw, v34_static, v34_obs, material_gate)
    native_cancel_model_v35_current_controls(gate, raw, v35_static, v35_obs, material_gate)
    native_snapshot_combined_v36_current_controls(gate, raw, v36_static, v36_obs, material_gate)
    store_provider_owner_v37_current_controls(gate, raw, v37_static, v37_obs, material_gate)
    native_caller_token_metadata_v38_current_controls(gate, raw, v38_static, v38_obs, material_gate)
    clean_product_windows_cli_v39_current_controls(gate, raw, v39_static, v39_obs, material_gate)
    native_cancel_fixture_v40_current_controls(gate, raw, v40_static, v40_obs, material_gate)
    p1_runtime_models_v41_current_controls(gate, raw, v41_static, v41_obs, material_gate)
    common_cpu_block_v42_current_controls(gate, raw, v42_static, v42_obs, material_gate)
    fixed16_grouping_v43_current_controls(gate, raw, v43_static, v43_obs, material_gate)
    ready_go_test_v44_current_controls(gate, raw, v44_static, v44_obs, material_gate)
    parent_capture_v45_current_controls(gate, raw, v45_static, v45_obs, material_gate)
    clean_file_ui_v46_current_controls(gate, raw, v46_static, v46_obs, material_gate)
    clean_file_ui_receipt_bridge_v47_current_controls(gate, raw, v47_static, v47_obs, material_gate)
    fixed16_cow_reuse_v48_current_controls(gate, raw, v48_static, v48_obs, material_gate)
    borrow_no_child_v49_current_controls(gate, raw, v49_static, v49_obs, material_gate)
    file_confirmation_v50_current_controls(gate, raw, v50_static, v50_obs, material_gate)
    fake_publication_models_v51_current_controls(gate, raw, v51_static, v51_obs, material_gate)
    cfapi_local_projection_r0_v52_current_controls(gate, raw, v52_static, v52_obs, material_gate)
    combined_record_lane_and_store_entitlement_v53_current_controls(gate, raw, v53_static, v53_obs, material_gate)
    product_operation_policy_v54_current_controls(gate, raw, v54_static, v54_obs, material_gate)
    failed_completion_v55_current_controls(gate, raw, v55_static, v55_obs, material_gate)
    new17_gateway_v56_current_controls(gate, raw, v56_static, v56_obs, material_gate)
    gateway_entry_v57_current_controls(gate, raw, v57_static, v57_obs, material_gate)
    fresh, _ = observer.read_initial(material_gate, static_raw, source, temp, head, run)
    metadata_repeat = observer.held_body(source, ROOT_PAIR_METADATA_WORKFLOW_ROLE, "100644", 73728)
    workflow_repeat = observer.held_body(source, GATEWAY_ENTRY_WORKFLOW_ROLE, "100644", 65536)
    plan_repeat = observer.held_body(source, WORKLOAD_PLAN_ROLE, "100644", 65536)
    fresh_rows = material_gate.parse_native_tree(fresh["rows"], fresh["tree"])
    need(metadata_repeat == metadata_workflow_raw and fresh_rows.get(ROOT_PAIR_METADATA_WORKFLOW_ROLE) == current_rows.get(ROOT_PAIR_METADATA_WORKFLOW_ROLE))
    need(workflow_repeat == workflow_raw and fresh_rows.get(GATEWAY_ENTRY_WORKFLOW_ROLE) == current_rows.get(GATEWAY_ENTRY_WORKFLOW_ROLE))
    need(plan_repeat == plan_raw and fresh_rows.get(WORKLOAD_PLAN_ROLE) == current_rows.get(WORKLOAD_PLAN_ROLE))
    need(benchmark96_workload_body_history(
         WORKLOAD_PLAN_ROLE, plan_repeat, fresh_rows.get(WORKLOAD_PLAN_ROLE)) == benchmark_plan_prior)
    need(fresh["bodies"].get(ZSTD160_TEST_BODY_ROLE) == obs["bodies"][ZSTD160_TEST_BODY_ROLE]
         and fresh_rows.get(ZSTD160_TEST_BODY_ROLE) == current_rows.get(ZSTD160_TEST_BODY_ROLE))
    for role in WARNING_PAIR_HISTORY:
        need(fresh["bodies"].get(role) == obs["bodies"][role]
             and fresh_rows.get(role) == current_rows.get(role))
        need(warning_pair_body_history(role, fresh["bodies"][role], fresh_rows.get(role))
             == warning_pair_obs["bodies"][role])
    for role in READ_ONLY_OWNER_HISTORY:
        need(fresh["bodies"].get(role) == obs["bodies"][role]
             and fresh_rows.get(role) == current_rows.get(role))
        need(read_only_owner_body_history(role, fresh["bodies"][role], fresh_rows.get(role))
             == read_only_owner_obs["bodies"][role])
    for role in INDEXED_SIGNEDNESS_HISTORY:
        need(fresh["bodies"].get(role) == obs["bodies"][role]
             and fresh_rows.get(role) == current_rows.get(role))
        need(indexed_signedness_body_history(role, fresh["bodies"][role], fresh_rows.get(role))
             == indexed_signedness_obs["bodies"][role])
    for role in CONTROLLED_LOGIN_INITIAL_FENCE_HISTORY:
        need(fresh["bodies"].get(role) == obs["bodies"][role]
             and fresh_rows.get(role) == current_rows.get(role))
        need(controlled_login_initial_fence_body_history(role, fresh["bodies"][role], fresh_rows.get(role))
             == controlled_login_initial_fence_obs["bodies"][role])
    for role in CRC32C_TABLE_OPT_IN_HISTORY:
        need(fresh["bodies"].get(role) == obs["bodies"][role]
             and fresh_rows.get(role) == current_rows.get(role))
        need(crc32c_table_opt_in_body_history(role, fresh["bodies"][role], fresh_rows.get(role))
             == crc32c_table_opt_in_obs["bodies"][role])
    for role in VOLUME_HEAD_FIXED_DIGEST_TAIL_HISTORY:
        need(fresh["bodies"].get(role) == obs["bodies"][role]
             and fresh_rows.get(role) == current_rows.get(role))
        need(volume_head_fixed_digest_tail_body_history(role, fresh["bodies"][role], fresh_rows.get(role))
             == volume_head_fixed_digest_tail_obs["bodies"][role])
    for role in PROTECTED_STRIPE_HYBRID_UNSIGNED_SPAN_HISTORY:
        need(fresh["bodies"].get(role) == obs["bodies"][role]
             and fresh_rows.get(role) == current_rows.get(role))
        need(protected_stripe_hybrid_unsigned_span_body_history(role, fresh["bodies"][role], fresh_rows.get(role))
             == protected_stripe_hybrid_unsigned_span_obs["bodies"][role])
    for role in LEGACY_CRC32_IEEE_SLICE4_HISTORY:
        need(fresh["bodies"].get(role) == obs["bodies"][role]
             and fresh_rows.get(role) == current_rows.get(role))
        need(legacy_crc32_ieee_slice4_body_history(role, fresh["bodies"][role], fresh_rows.get(role))
             == legacy_crc32_ieee_slice4_obs["bodies"][role])
    named_go_fresh_doc = observer.held_body(source, NAMED_GO_QA_DOC, "100644", 512*1024)
    need(named_go_fresh_doc == named_go_doc_raw and fresh_rows.get(NAMED_GO_QA_DOC) == current_rows.get(NAMED_GO_QA_DOC))
    for role in NAMED_GO_QA_HISTORY:
        current_body = named_go_doc_raw if role == NAMED_GO_QA_DOC else obs["bodies"][role]
        fresh_body = named_go_fresh_doc if role == NAMED_GO_QA_DOC else fresh["bodies"][role]
        need(fresh_body == current_body and fresh_rows.get(role) == current_rows.get(role))
        prior_native = material_gate.parse_native_tree(named_go_qa_obs["rows"], named_go_qa_obs["tree"])
        restored = named_go_qa_body_history(role, fresh_body, fresh_rows.get(role))
        need(prior_native[role] == ("100644", "blob", gateway_entry_workflow_pin(restored)[2]))
        if role != NAMED_GO_QA_DOC:
            need(restored == named_go_qa_obs["bodies"][role])
    need(observer.same_observation(obs, fresh)
         and first_receipt["manifest"] == observer.identity(fresh["manifest"]))
    print("CLANG_FS_L0_MATERIAL_V2 state=OBSERVED immutable_head=" + head
          + " immutable_tree=" + obs["tree"] + " manifest_sha256=" + first_receipt["manifest"]["sha256"]
          + " material=702 selected_bytes=" + str(current_doc["counts"]["materialBytes"])
          + " conventional=667 cmake=23 fixed_vendor=18 excluded_metadata_only=3"
          + " synthetic_rows=166 synthetic_targets=107 not_configured_tu=176 historical_refused=392 p1_refused=15 clean_refused=23 recovery_range_refused=33 cold_ticket_refused=37 native_v24_refused=73 store_feature_refused=29 emit_v26_refused=26 persistent_v27_refused=26 native_bridge_v28_refused=48 native_capacity_v29_refused=58 dirty_journal_v30_refused=26 clean_product_v31_refused=34 bounded_research_v32_refused=38 committed_snapshot_v33_refused=28 native_snapshot_regression_v34_refused=28 native_cancel_model_v35_refused=28 native_snapshot_combined_v36_refused=28 store_provider_owner_v37_refused=28 native_caller_token_metadata_v38_refused=26 clean_product_windows_cli_v39_refused=26 native_cancel_fixture_v40_refused=32 clean_product_p1_runtime_models_v41_refused=32 clean_common_cpu_block_v42_refused=100 clean_fs_fixed16_grouping_v43_refused=30 clean_p1_ready_go_test_v44_refused=32 clean_p1_parent_capture_compile_v45_refused=44 clean_p1_clean_file_ui_fixture_v46_refused=28 clean_p1_clean_file_ui_receipt_bridge_v47_refused=28 clean_fs_fixed16_cow_reuse_v48_refused=28 clean_p1_borrow_no_child_v49_refused=42 clean_p1_file_confirmation_v50_refused=29 clean_p1_fake_publication_models_v51_refused=34 clean_p1_cfapi_local_projection_r0_v52_refused=34 combined_record_entitlement_v53_refused=51 product_operation_v54_refused=33 failed_completion_v55_refused=33 new17_gateway_v56_refused=37 gateway_entry_v57_refused=29 gateway_history_refused=22 root_pair_metadata_history_refused=30 grouped_retention_root_refused=11 grouped_mixed_history_refused=12 grouped_mixed_v58_refused=29 packed_query_cache_history_refused=30 workload_plan_history_refused=6"
          + " zstd160_test_history_refused=7"
          + " domain_history_refused=7 benchmark96_workload_history_refused=7 paired_history_refused=14 read_only_owner_history_refused=21 indexed_signedness_history_refused=7 controlled_login_initial_fence_history_refused=7 crc32c_table_opt_in_history_refused=14 volume_head_fixed_digest_tail_history_refused=7 protected_stripe_hybrid_unsigned_span_history_refused=14 legacy_crc32_ieee_slice4_history_refused=7 named_go_qa_history_refused=28"
          + " configure=NO analysis=NO repository_coverage=UNASSESSED")


if __name__ == "__main__":
    main()
