"""Directed pure fixture tests for immutable selected material manifest v2."""
from __future__ import annotations

import copy
import hashlib
import importlib.util
import json
import sys
import unittest
from pathlib import Path


def historical_v61_from_live(raw):
    """Exact inverse of one reviewed portable CFAPI directory path header."""
    if type(raw) is not bytes or (len(raw), hashlib.sha256(raw).hexdigest()) != (123667, "fcb739b0cc3de49b8a592702393789cb3a50170d0fd53f6c0254d35cbcb020e6"):
        raise ValueError("current v62 enrollment exact pin")
    doc = json.loads(raw)
    roles = [["src/clean_cfapi_directory_path_plan.hpp", "header"]]
    if (doc["schema"] != "flitz-fs-clang-l0-material-enrollment-v62"
            or doc["configuration"].pop("clean_cfapi_directory_path_plan_r0_additions") != roles):
        raise ValueError("current v62 enrollment authority")
    paths = {path for path, _ in roles}
    doc["schema"] = "flitz-fs-clang-l0-material-enrollment-v61"
    for ledger in ("material", "conventional"):
        doc[ledger] = [row for row in doc[ledger] if row[0] not in paths]
    prior = (json.dumps(doc, sort_keys=True, separators=(",", ":")) + "\n").encode()
    if (len(prior), hashlib.sha256(prior).hexdigest(), independent_native("blob", prior)) != (
            123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716", "0ece9b5387c9561722d6ee9306eb04baa276c0c5"):
        raise ValueError("historical v61 enrollment exact inverse")
    return prior


def historical_v60_from_live(raw):
    """Exact inverse of the two reviewed portable CFAPI detach evidence roles."""
    if type(raw) is not bytes or (len(raw), hashlib.sha256(raw).hexdigest()) != (123419, "ccfa62eca2aa9dd9e69609c060091552229935521d30d45036bb79c7dedcd716"):
        raise ValueError("current v61 enrollment exact pin")
    doc = json.loads(raw)
    roles = [["src/clean_cfapi_detach_evidence.hpp", "header"],
             ["tests/test_clean_cfapi_detach_evidence.cpp", "potential-TU"]]
    if (doc["schema"] != "flitz-fs-clang-l0-material-enrollment-v61"
            or doc["configuration"].pop("clean_cfapi_detach_evidence_r0a_additions") != roles):
        raise ValueError("current v61 enrollment authority")
    paths = {path for path, _ in roles}
    doc["schema"] = "flitz-fs-clang-l0-material-enrollment-v60"
    for ledger in ("material", "conventional"):
        doc[ledger] = [row for row in doc[ledger] if row[0] not in paths]
    prior = (json.dumps(doc, sort_keys=True, separators=(",", ":")) + "\n").encode()
    if (len(prior), hashlib.sha256(prior).hexdigest(), independent_native("blob", prior)) != (
            122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636", "2211cdd3436ae8bbf29b1215489e7493d0876507"):
        raise ValueError("historical v60 enrollment exact inverse")
    return prior


def historical_v59_from_live(raw):
    """Exact inverse of the one standalone QA CMake role, only for frozen fixtures."""
    if (len(raw), hashlib.sha256(raw).hexdigest()) != (122960, "3863acdd43a921caf09f9fe3a96560e684b44a1f83dec1cf6e20b10a57c72636"):
        raise ValueError("current v60 enrollment exact pin")
    doc = json.loads(raw)
    path = "tests/coverage_clean_portable/CMakeLists.txt"
    if (doc["schema"] != "flitz-fs-clang-l0-material-enrollment-v60"
            or doc["configuration"].pop("clean_portable_qa17_coverage_r0_additions") != [[path, "cmake"]]):
        raise ValueError("current v60 enrollment authority")
    doc["schema"] = "flitz-fs-clang-l0-material-enrollment-v59"
    for ledger in ("material", "cmake"):
        doc[ledger] = [row for row in doc[ledger] if row[0] != path]
    prior = (json.dumps(doc, sort_keys=True, separators=(",", ":")) + "\n").encode()
    if (len(prior), hashlib.sha256(prior).hexdigest(), independent_native("blob", prior)) != (
            122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df", "56c9960aa4ea89b3047680f92d6d8f3b0cd24648"):
        raise ValueError("historical v59 enrollment exact inverse")
    return prior


def historical_v58_from_live(raw):
    """Exact inverse of the two dormant controller material roles, only for frozen fixtures."""
    if (len(raw), hashlib.sha256(raw).hexdigest()) != (122711, "b5f2cfe8f9e3f21b07cf16190ad3af59043261f40d6cc018f67bb197ff96f4df"):
        raise ValueError("current v59 enrollment exact pin")
    doc = json.loads(raw)
    roles = [["clean_product/p2_clean_native_ui_controller.hpp", "header"],
             ["clean_product/p2_clean_native_ui_controller_tests.cpp", "potential-TU"]]
    if (doc["schema"] != "flitz-fs-clang-l0-material-enrollment-v59"
            or doc["configuration"].pop("clean_product_p2_native_ui_controller_r0_additions") != roles):
        raise ValueError("current v59 enrollment authority")
    paths = {path for path, _ in roles}
    doc["schema"] = "flitz-fs-clang-l0-material-enrollment-v58"
    for ledger in ("material", "conventional"):
        doc[ledger] = [row for row in doc[ledger] if row[0] not in paths]
    prior = (json.dumps(doc, sort_keys=True, separators=(",", ":")) + "\n").encode()
    if (len(prior), hashlib.sha256(prior).hexdigest(), independent_native("blob", prior)) != (
            122174, "43b2e462ce30f550747933e5814118167da2f3ec2e8778f80e2157efd6aab6ba", "e31d6859f887a4d99f505d0fd9e029fad853420d"):
        raise ValueError("historical v58 enrollment exact inverse")
    return prior


def independent_native(kind, raw):
    return hashlib.sha1(kind.encode() + b" " + str(len(raw)).encode() + b"\0" + raw,
                        usedforsecurity=False).hexdigest()


def independent_tree(files):
    """Produce canonical raw tree grammar independently from fixture leaf mapping."""
    kids = {"": {}}
    for path, (mode, native_id) in files.items():
        parent, _, name = path.rpartition("/")
        kids.setdefault(parent, {})[name] = (mode, native_id)
        while parent:
            upper, _, leaf = parent.rpartition("/")
            kids.setdefault(upper, {})[leaf] = ("040000", None)
            parent = upper
    tree_ids = {}
    out = []
    for path in sorted(kids, key=lambda x: (x.count("/") + bool(x), x), reverse=True):
        immediate = []
        for name, (mode, native_id) in kids[path].items():
            whole = path + "/" + name if path else name
            if native_id is None:
                native_id = tree_ids[whole]
            suffix = b"/" if mode == "040000" else b""
            immediate.append((name.encode() + suffix,
                              mode.lstrip("0").encode() + b" " + name.encode()
                              + b"\0" + bytes.fromhex(native_id)))
            role = b"tree" if mode == "040000" else b"commit" if mode == "160000" else b"blob"
            out.append(mode.encode() + b" " + role + b" " + native_id.encode()
                       + b"\t" + whole.encode() + b"\0")
        tree_ids[path] = independent_native("tree", b"".join(row for _, row in sorted(immediate)))
    # Native ls-tree recursive entries are not sorted by the test constructor;
    # candidate must accept the same complete canonical tree regardless of row ordering.
    return tree_ids[""], b"".join(out)


def make_fixture(source=b"int f(){return 1;}\n", *, extra=None, modes=None, missing=()):
    bodies = {"CMakeLists.txt": b"add_library(t src/a.cpp)\n", "include/a.hpp": b"#pragma once\n",
              "src/a.cpp": source, "third_party/vendor.h": b"fixed supplier data\n"}
    tracked = {p: ("100644", independent_native("blob", body)) for p, body in bodies.items()}
    tracked["tools/dev.cpp"] = ("100644", independent_native("blob", b"excluded"))
    tracked["README.md"] = ("100644", independent_native("blob", b"unrelated doc"))
    tracked["docs/link"] = ("120000", independent_native("blob", b"../README.md"))
    if extra:
        tracked.update(extra)
    for path, mode in (modes or {}).items():
        tracked[path] = (mode, tracked[path][1])
    for path in missing:
        tracked.pop(path)
    tree, rows = independent_tree(tracked)
    commit = (b"tree " + tree.encode() + b"\nauthor A <a@example.invalid> 1 +0000\n"
              b"committer A <a@example.invalid> 1 +0000\n\nsynthetic\n")
    return bodies, tree, rows, commit, independent_native("commit", commit)


def policy_for(bodies):
    fixed = bodies["third_party/vendor.h"]
    return {
        "schema": "flitz-fs-clang-l0-material-enrollment-v2",
        "material": [
            ["CMakeLists.txt", "cmake", "100644", "current-native-body"],
            ["include/a.hpp", "header", "100644", "current-native-body"],
            ["src/a.cpp", "potential-TU", "100644", "current-native-body"],
            ["third_party/vendor.h", "header", "100644", "fixed-body"],
        ],
        "conventional": [
            ["include/a.hpp", "header", "100644"],
            ["src/a.cpp", "potential-TU", "100644"],
            ["third_party/vendor.h", "header", "100644"],
            ["tools/dev.cpp", "potential-TU", "100644"],
        ],
        "cmake": [["CMakeLists.txt", "100644"]],
        "excluded": [["tools/dev.cpp", "potential-TU", "100644",
                      independent_native("blob", b"excluded")]],
        "fixed": [["third_party/vendor.h", len(fixed), hashlib.sha256(fixed).hexdigest(),
                   independent_native("blob", fixed)]],
        "configuration": {"reference_sha256": "1" * 64, "options_sha256": "2" * 64,
                          "selection_sha256": "3" * 64},
    }


# Independent reviewed historical roster: intentionally explicit complete key
# sets rather than deriving expectations from the validator's declaration.
_SCHEMA_EXPECTATIONS = (
    ("flitz-fs-clang-l0-material-enrollment-v2", ()),
    ("flitz-fs-clang-l0-material-enrollment-v3", (
        "configured_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v4", (
        "configured_additions", "header_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v5", (
        "configured_additions", "header_additions", "standalone_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v6", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v7", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v8", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v9", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v10", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v11", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v12", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v13", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v14", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v15", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v16", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v17", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v18", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v19", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v20", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v21", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v22", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v23", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v24", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v25", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v26", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v27", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v28", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v29", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v30", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v31", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v32", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v33", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v34", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v35", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v36", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v37", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v38", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v39", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v40", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v41", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v42", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v43", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v44", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v45", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v46", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v47", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions", "clean_product_p1_clean_file_ui_receipt_bridge_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v48", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions", "clean_product_p1_clean_file_ui_receipt_bridge_additions", "clean_fs_fixed16_cow_reuse_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v49", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions", "clean_product_p1_clean_file_ui_receipt_bridge_additions", "clean_fs_fixed16_cow_reuse_additions", "clean_product_p1_borrow_no_child_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v50", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions", "clean_product_p1_clean_file_ui_receipt_bridge_additions", "clean_fs_fixed16_cow_reuse_additions", "clean_product_p1_borrow_no_child_additions", "clean_product_p1_file_confirmation_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v51", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions", "clean_product_p1_clean_file_ui_receipt_bridge_additions", "clean_fs_fixed16_cow_reuse_additions", "clean_product_p1_borrow_no_child_additions", "clean_product_p1_file_confirmation_additions", "clean_product_p1_fake_publication_models_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v52", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions", "clean_product_p1_clean_file_ui_receipt_bridge_additions", "clean_fs_fixed16_cow_reuse_additions", "clean_product_p1_borrow_no_child_additions", "clean_product_p1_file_confirmation_additions", "clean_product_p1_fake_publication_models_additions", "clean_product_p1_cfapi_local_projection_r0_additions",
    )),
    ("flitz-fs-clang-l0-material-enrollment-v53", (
        "configured_additions", "header_additions", "standalone_additions",
        "worker_transport_header_additions", "aead_structural_additions",
        "bridge_header_additions", "h10_stage_a_additions", "h10_stage_b1_additions",
        "h10_stage_b2_additions", "h10_stage_c1_additions", "h10_stage_c2_additions",
        "h10_stage_c3_additions", "h10_stage_c4b_additions", "h10_stage_c4c_additions",
        "h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
        "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
        "clean_generation_additions", "clean_recovery_additions", "clean_cfapi_range_additions",
        "clean_cold_reopen_additions", "clean_cold_ticket_additions",
        "clean_native_transport_additions", "clean_native_vault_additions",
        "clean_cfapi_request_ledger_additions", "store_feature_policy_additions",
        "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
        "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
        "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
        "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions", "clean_product_p1_clean_file_ui_receipt_bridge_additions", "clean_fs_fixed16_cow_reuse_additions", "clean_product_p1_borrow_no_child_additions", "clean_product_p1_file_confirmation_additions", "clean_product_p1_fake_publication_models_additions", "clean_product_p1_cfapi_local_projection_r0_additions",
        "clean_common_cpu_paid_record_lane_v1_additions", "clean_store_entitlement_adapter_r0_additions",
    )),
)
_SCHEMA_EXPECTATIONS += (
    ("flitz-fs-clang-l0-material-enrollment-v54",
     _SCHEMA_EXPECTATIONS[-1][1] + ("clean_store_product_operation_policy_r0_additions",)),
)
_SCHEMA_EXPECTATIONS += (
    ("flitz-fs-clang-l0-material-enrollment-v55",
     _SCHEMA_EXPECTATIONS[-1][1] + ("clean_cfapi_failed_completion_r0_additions",)),
)
_SCHEMA_EXPECTATIONS += (
    ("flitz-fs-clang-l0-material-enrollment-v56",
     _SCHEMA_EXPECTATIONS[-1][1] + ("clean_product_p1_ready_go_fixture17_gateway_r0_additions",)),
)
_SCHEMA_EXPECTATIONS += (
    ("flitz-fs-clang-l0-material-enrollment-v57",
     _SCHEMA_EXPECTATIONS[-1][1] + ("clean_product_p1_ready_go_gateway_entry_r0_additions",)),
)
_SCHEMA_EXPECTATIONS += (
    ("flitz-fs-clang-l0-material-enrollment-v58",
     _SCHEMA_EXPECTATIONS[-1][1] + ("native_grouped_mixed1024_r2_additions",)),
)

_SCHEMA_PIN_NAMES = frozenset(("reference_sha256", "options_sha256", "selection_sha256"))
_SCHEMA_AUTHORITY_ERRORS = {
    "configured_additions": "static configured addition",
    "header_additions": "static header addition",
    "standalone_additions": "static standalone addition",
    "worker_transport_header_additions": "static worker transport header addition",
    "aead_structural_additions": "static AEAD structural addition",
    "bridge_header_additions": "static bridge header addition",
    "h10_stage_a_additions": "static H10 Stage A addition",
    "h10_stage_b1_additions": "static H10 Stage B1 addition",
    "h10_stage_b2_additions": "static H10 Stage B2 addition",
    "h10_stage_c1_additions": "static H10 Stage C1 addition",
    "h10_stage_c2_additions": "static H10 Stage C2 addition",
    "h10_stage_c3_additions": "static H10 Stage C3 addition",
    "h10_stage_c4b_additions": "static H10 Stage C4b addition",
    "h10_stage_c4c_additions": "static H10 Stage C4c addition",
    "h10_stage_c4d_additions": "static H10 Stage C4d addition",
    "h10_stage_c4e_a1_additions": "static H10 Stage C4e A1 addition",
    "h10_stage_c4e_b1_additions": "static H10 Stage C4e B1 addition",
    "cfapi_p1_additions": "static CFAPI P1 addition",
    "clean_generation_additions": "static clean generation addition",
    "clean_recovery_additions": "static clean recovery addition",
    "clean_cfapi_range_additions": "static clean Cloud Files range addition",
    "clean_cold_reopen_additions": "static clean cold reopen addition",
    "clean_cold_ticket_additions": "static clean cold ticket addition",
    "clean_native_transport_additions": "static clean native transport addition",
    "clean_native_vault_additions": "static clean native vault addition",
    "clean_cfapi_request_ledger_additions": "static clean Cloud Files request ledger addition",
    "store_feature_policy_additions": "static Store feature policy addition",
    "clean_cfapi_emit_additions": "static clean Cloud Files emit addition",
    "clean_persistent_vault_authority_additions": "static persistent external vault authority addition",
    "clean_native_cold_ingest_additions": "static clean native cold and ingestion addition",
    "clean_cfapi_emit_claim_bridge_additions": "static clean Cloud Files claim bridge addition",
    "clean_local_capacity_additions": "static clean local capacity addition",
    "clean_native_persistent_vault_additions": "static clean native persistent vault addition",
    "clean_native_writeback_metadata_additions": "static clean native writeback metadata addition",
    "clean_dirty_writeback_journal_additions": "static clean dirty writeback journal addition",
    "clean_product_seed_additions": "static clean product seed addition",
    "clean_bounded_compression_research_additions": "static clean bounded compression research addition",
    "clean_committed_readonly_snapshot_additions": "static clean committed read-only snapshot addition",
    "clean_native_snapshot_regression_additions": "static clean native snapshot regression addition",
    "clean_native_cancel_model_additions": "static clean native cancel model addition",
    "clean_native_snapshot_combined_additions": "static clean native snapshot combined addition",
    "clean_store_provider_owner_additions": "static clean store provider owner addition",
    "clean_native_caller_token_metadata_additions": "static clean native caller token metadata addition",
    "clean_product_windows_cli_additions": "static clean product Windows CLI addition",
    "clean_native_cancel_fixture_additions": "static clean native cancel fixture addition",
    "clean_product_p1_runtime_models_additions": "static clean product P1 runtime model addition",
    "clean_common_cpu_block_additions": "static clean common CPU block addition",
    "clean_fs_fixed16_grouping_additions": "static clean FS fixed16 grouping addition",
    "clean_product_p1_ready_go_test_additions": "static clean product P1 READY/GO test addition",
    "clean_product_p1_parent_capture_compile_additions": "static clean product P1 parent/capture compile addition",
    "clean_product_p1_clean_file_ui_fixture_additions": "static clean product P1 clean-file UI fixture addition",
    "clean_product_p1_clean_file_ui_receipt_bridge_additions": "static clean product P1 clean-file UI receipt bridge addition",
    "clean_fs_fixed16_cow_reuse_additions": "static clean FS fixed16 COW reuse addition",
    "clean_product_p1_borrow_no_child_additions": "static clean product P1 borrow-aware no-child addition",
    "clean_product_p1_file_confirmation_additions": "static clean product P1 independent file confirmation addition",
    "clean_product_p1_fake_publication_models_additions": "static clean product P1 fake publication models addition",
    "clean_product_p1_cfapi_local_projection_r0_additions": "static clean product P1 CFAPI local projection R0 addition",
    "clean_common_cpu_paid_record_lane_v1_additions": "static clean common CPU paid record lane V1 addition",
    "clean_store_entitlement_adapter_r0_additions": "static clean Store entitlement adapter R0 addition",
    "clean_store_product_operation_policy_r0_additions": "static clean Store product operation policy R0 addition",
    "clean_cfapi_failed_completion_r0_additions": "static clean CFAPI failed completion R0 addition",
    "clean_product_p1_ready_go_fixture17_gateway_r0_additions": "static clean product P1 distinct new17 fixture gateway R0 addition",
    "clean_product_p1_ready_go_gateway_entry_r0_additions": "static clean product P1 test-only gateway entry R0 addition",
    "native_grouped_mixed1024_r2_additions": "static native grouped mixed1024 R2 addition",
}


def closed_schema_fixtures(static_raw):
    """Project exact reviewed current enrollment backwards; no candidate calls."""
    latest = json.loads(static_raw)
    current_schema, current_keys = _SCHEMA_EXPECTATIONS[-1]
    if latest["schema"] != current_schema or set(latest["configuration"]) != _SCHEMA_PIN_NAMES | set(current_keys):
        raise AssertionError("independent exact current schema roster")
    result = []
    for schema, keys in _SCHEMA_EXPECTATIONS:
        prior = copy.deepcopy(latest)
        prior["schema"] = schema
        inactive = set(current_keys) - set(keys)
        removed = set()
        for key in inactive:
            rows = prior["configuration"].pop(key)
            if key == "configured_additions":
                removed.update(row[1] for row in rows)
            elif key in ("header_additions", "bridge_header_additions", "worker_transport_header_additions"):
                removed.update(rows)
            else:
                removed.update(row[0] for row in rows)
        for ledger in ("material", "conventional", "cmake"):
            prior[ledger] = [row for row in prior[ledger] if row[0] not in removed]
        if set(prior["configuration"]) != _SCHEMA_PIN_NAMES | set(keys):
            raise AssertionError("independent projected schema roster")
        result.append((schema, keys, prior))
    return latest, result


def closed_schema_refusals(latest, fixtures):
    """Finite directed JSON-domain controls, independent expected refusal labels."""
    all_authority_keys = set(_SCHEMA_EXPECTATIONS[-1][1])
    for schema, keys, prior in fixtures:
        for key in sorted(keys):
            missing = copy.deepcopy(prior)
            del missing["configuration"][key]
            yield (schema, "missing-active", key), missing, "static configuration authority"
            for variant, value in (("wrong-type", {}), ("empty", []),
                                   ("duplicate", prior["configuration"][key] + prior["configuration"][key][:1])):
                wrong = copy.deepcopy(prior)
                wrong["configuration"][key] = value
                yield (schema, variant, key), wrong, _SCHEMA_AUTHORITY_ERRORS[key]
        for key in sorted(all_authority_keys - set(keys)):
            extra = copy.deepcopy(prior)
            extra["configuration"][key] = copy.deepcopy(latest["configuration"][key])
            yield (schema, "inactive-extra", key), extra, "static configuration authority"
        for key in sorted(_SCHEMA_PIN_NAMES):
            missing = copy.deepcopy(prior)
            del missing["configuration"][key]
            yield (schema, "missing-pin", key), missing, "static configuration authority"
        extra = copy.deepcopy(prior)
        extra["configuration"]["unknown_authority"] = []
        yield (schema, "unknown-extra", ""), extra, "static configuration authority"
    for schema, _keys, _prior in fixtures[:-1]:
        relabel = copy.deepcopy(latest)
        relabel["schema"] = schema
        yield (schema, "relabel-current", ""), relabel, "static configuration authority"
    invalid_schemas = ("flitz-fs-clang-l0-material-enrollment-v0", "flitz-fs-clang-l0-material-enrollment-v1",
                       "flitz-fs-clang-l0-material-enrollment-v63", "flitz-fs-clang-l0-material-enrollment-v019",
                       "flitz-fs-clang-l0-material-enrollment-v19.0", "FLITZ-fs-clang-l0-material-enrollment-v19",
                       " flitz-fs-clang-l0-material-enrollment-v19", "flitz-fs-clang-l0-material-enrollment-v19 ",
                       "flitz-fs-clang-l0-material-enrollment-v020",
                       "flitz-fs-clang-l0-material-enrollment-v20.0", "FLITZ-fs-clang-l0-material-enrollment-v20",
                       " flitz-fs-clang-l0-material-enrollment-v20", "flitz-fs-clang-l0-material-enrollment-v20 ",
                       "flitz-fs-clang-l0-material-enrollment-v021",
                       "flitz-fs-clang-l0-material-enrollment-v21.0", "FLITZ-fs-clang-l0-material-enrollment-v21",
                       " flitz-fs-clang-l0-material-enrollment-v21", "flitz-fs-clang-l0-material-enrollment-v21 ",
                       "flitz-fs-clang-l0-material-enrollment-v022",
                       "flitz-fs-clang-l0-material-enrollment-v22.0", "FLITZ-fs-clang-l0-material-enrollment-v22",
                       " flitz-fs-clang-l0-material-enrollment-v22", "flitz-fs-clang-l0-material-enrollment-v22 ",
                       "flitz-fs-clang-l0-material-enrollment-v023",
                       "flitz-fs-clang-l0-material-enrollment-v23.0", "FLITZ-fs-clang-l0-material-enrollment-v23",
                       " flitz-fs-clang-l0-material-enrollment-v23", "flitz-fs-clang-l0-material-enrollment-v23 ",
                       "flitz-fs-clang-l0-material-enrollment-v024",
                       "flitz-fs-clang-l0-material-enrollment-v24.0", "FLITZ-fs-clang-l0-material-enrollment-v24",
                       " flitz-fs-clang-l0-material-enrollment-v24", "flitz-fs-clang-l0-material-enrollment-v24 ",
                       "flitz-fs-clang-l0-material-enrollment-v025",
                       "flitz-fs-clang-l0-material-enrollment-v25.0", "FLITZ-fs-clang-l0-material-enrollment-v25",
                       " flitz-fs-clang-l0-material-enrollment-v25", "flitz-fs-clang-l0-material-enrollment-v25 ",
                       "flitz-fs-clang-l0-material-enrollment-v026",
                       "flitz-fs-clang-l0-material-enrollment-v26.0", "FLITZ-fs-clang-l0-material-enrollment-v26",
                       " flitz-fs-clang-l0-material-enrollment-v26", "flitz-fs-clang-l0-material-enrollment-v26 ",
                       "flitz-fs-clang-l0-material-enrollment-v027",
                       "flitz-fs-clang-l0-material-enrollment-v27.0", "FLITZ-fs-clang-l0-material-enrollment-v27",
                       " flitz-fs-clang-l0-material-enrollment-v27", "flitz-fs-clang-l0-material-enrollment-v27 ",
                       "flitz-fs-clang-l0-material-enrollment-v028",
                       "flitz-fs-clang-l0-material-enrollment-v28.0", "FLITZ-fs-clang-l0-material-enrollment-v28",
                       " flitz-fs-clang-l0-material-enrollment-v28", "flitz-fs-clang-l0-material-enrollment-v28 ",
                       "flitz-fs-clang-l0-material-enrollment-v029",
                       "flitz-fs-clang-l0-material-enrollment-v29.0", "FLITZ-fs-clang-l0-material-enrollment-v29",
                       " flitz-fs-clang-l0-material-enrollment-v29", "flitz-fs-clang-l0-material-enrollment-v29 ",
                       "flitz-fs-clang-l0-material-enrollment-v030",
                       "flitz-fs-clang-l0-material-enrollment-v30.0", "FLITZ-fs-clang-l0-material-enrollment-v30",
                       " flitz-fs-clang-l0-material-enrollment-v30", "flitz-fs-clang-l0-material-enrollment-v30 ",
                       "flitz-fs-clang-l0-material-enrollment-v031",
                       "flitz-fs-clang-l0-material-enrollment-v31.0", "FLITZ-fs-clang-l0-material-enrollment-v31",
                       " flitz-fs-clang-l0-material-enrollment-v31", "flitz-fs-clang-l0-material-enrollment-v31 ",
                       "flitz-fs-clang-l0-material-enrollment-v032",
                       "flitz-fs-clang-l0-material-enrollment-v32.0", "FLITZ-fs-clang-l0-material-enrollment-v32",
                       " flitz-fs-clang-l0-material-enrollment-v32", "flitz-fs-clang-l0-material-enrollment-v32 ",
                       "flitz-fs-clang-l0-material-enrollment-v033",
                       "flitz-fs-clang-l0-material-enrollment-v33.0", "FLITZ-fs-clang-l0-material-enrollment-v33",
                       " flitz-fs-clang-l0-material-enrollment-v33", "flitz-fs-clang-l0-material-enrollment-v33 ",
                       "flitz-fs-clang-l0-material-enrollment-v034",
                       "flitz-fs-clang-l0-material-enrollment-v34.0", "FLITZ-fs-clang-l0-material-enrollment-v34",
                       " flitz-fs-clang-l0-material-enrollment-v34", "flitz-fs-clang-l0-material-enrollment-v34 ",
                       "flitz-fs-clang-l0-material-enrollment-v035",
                       "flitz-fs-clang-l0-material-enrollment-v35.0", "FLITZ-fs-clang-l0-material-enrollment-v35",
                       " flitz-fs-clang-l0-material-enrollment-v35", "flitz-fs-clang-l0-material-enrollment-v35 ",
                       "flitz-fs-clang-l0-material-enrollment-v036",
                       "flitz-fs-clang-l0-material-enrollment-v36.0", "FLITZ-fs-clang-l0-material-enrollment-v36",
                       " flitz-fs-clang-l0-material-enrollment-v36", "flitz-fs-clang-l0-material-enrollment-v36 ",
                       "flitz-fs-clang-l0-material-enrollment-v037",
                       "flitz-fs-clang-l0-material-enrollment-v37.0", "FLITZ-fs-clang-l0-material-enrollment-v37",
                       " flitz-fs-clang-l0-material-enrollment-v37", "flitz-fs-clang-l0-material-enrollment-v37 ",
                       "flitz-fs-clang-l0-material-enrollment-v038",
                       "flitz-fs-clang-l0-material-enrollment-v38.0", "FLITZ-fs-clang-l0-material-enrollment-v38",
                       " flitz-fs-clang-l0-material-enrollment-v38", "flitz-fs-clang-l0-material-enrollment-v38 ",
                       "flitz-fs-clang-l0-material-enrollment-v039",
                       "flitz-fs-clang-l0-material-enrollment-v39.0", "FLITZ-fs-clang-l0-material-enrollment-v39",
                       " flitz-fs-clang-l0-material-enrollment-v39", "flitz-fs-clang-l0-material-enrollment-v39 ",
                       "flitz-fs-clang-l0-material-enrollment-v040",
                       "flitz-fs-clang-l0-material-enrollment-v40.0", "FLITZ-fs-clang-l0-material-enrollment-v40",
                       " flitz-fs-clang-l0-material-enrollment-v40", "flitz-fs-clang-l0-material-enrollment-v40 ",
                       "flitz-fs-clang-l0-material-enrollment-v041",
                       "flitz-fs-clang-l0-material-enrollment-v41.0", "FLITZ-fs-clang-l0-material-enrollment-v41",
                       " flitz-fs-clang-l0-material-enrollment-v41", "flitz-fs-clang-l0-material-enrollment-v41 ",
                       "flitz-fs-clang-l0-material-enrollment-v042",
                       "flitz-fs-clang-l0-material-enrollment-v42.0", "FLITZ-fs-clang-l0-material-enrollment-v42",
                       " flitz-fs-clang-l0-material-enrollment-v42", "flitz-fs-clang-l0-material-enrollment-v42 ",
                       "flitz-fs-clang-l0-material-enrollment-v043",
                       "flitz-fs-clang-l0-material-enrollment-v43.0", "FLITZ-fs-clang-l0-material-enrollment-v43",
                       " flitz-fs-clang-l0-material-enrollment-v43", "flitz-fs-clang-l0-material-enrollment-v43 ",
                       "flitz-fs-clang-l0-material-enrollment-v044",
                       "flitz-fs-clang-l0-material-enrollment-v44.0", "FLITZ-fs-clang-l0-material-enrollment-v44",
                       " flitz-fs-clang-l0-material-enrollment-v44", "flitz-fs-clang-l0-material-enrollment-v44 ",
                       "flitz-fs-clang-l0-material-enrollment-v045",
                       "flitz-fs-clang-l0-material-enrollment-v45.0", "FLITZ-fs-clang-l0-material-enrollment-v45",
                       " flitz-fs-clang-l0-material-enrollment-v45", "flitz-fs-clang-l0-material-enrollment-v45 ",
                       "flitz-fs-clang-l0-material-enrollment-v046",
                       "flitz-fs-clang-l0-material-enrollment-v46.0", "FLITZ-fs-clang-l0-material-enrollment-v46",
                       " flitz-fs-clang-l0-material-enrollment-v46", "flitz-fs-clang-l0-material-enrollment-v46 ",
                       "flitz-fs-clang-l0-material-enrollment-v047",
                       "flitz-fs-clang-l0-material-enrollment-v47.0", "FLITZ-fs-clang-l0-material-enrollment-v47",
                       " flitz-fs-clang-l0-material-enrollment-v47", "flitz-fs-clang-l0-material-enrollment-v47 ",
                       "flitz-fs-clang-l0-material-enrollment-v048",
                       "flitz-fs-clang-l0-material-enrollment-v48.0", "FLITZ-fs-clang-l0-material-enrollment-v48",
                       " flitz-fs-clang-l0-material-enrollment-v48", "flitz-fs-clang-l0-material-enrollment-v48 ",
                       "flitz-fs-clang-l0-material-enrollment-v049",
                       "flitz-fs-clang-l0-material-enrollment-v49.0", "FLITZ-fs-clang-l0-material-enrollment-v49",
                       " flitz-fs-clang-l0-material-enrollment-v49", "flitz-fs-clang-l0-material-enrollment-v49 ",
                       "flitz-fs-clang-l0-material-enrollment-v050",
                       "flitz-fs-clang-l0-material-enrollment-v50.0", "FLITZ-fs-clang-l0-material-enrollment-v50",
                       " flitz-fs-clang-l0-material-enrollment-v50", "flitz-fs-clang-l0-material-enrollment-v50 ",
                       "flitz-fs-clang-l0-material-enrollment-v051",
                       "flitz-fs-clang-l0-material-enrollment-v51.0", "FLITZ-fs-clang-l0-material-enrollment-v51",
                       " flitz-fs-clang-l0-material-enrollment-v51", "flitz-fs-clang-l0-material-enrollment-v51 ",
                       "flitz-fs-clang-l0-material-enrollment-v052",
                       "flitz-fs-clang-l0-material-enrollment-v52.0", "FLITZ-fs-clang-l0-material-enrollment-v52",
                       " flitz-fs-clang-l0-material-enrollment-v52", "flitz-fs-clang-l0-material-enrollment-v52 ",
                       "flitz-fs-clang-l0-material-enrollment-v053",
                       "flitz-fs-clang-l0-material-enrollment-v53.0", "FLITZ-fs-clang-l0-material-enrollment-v53",
                       " flitz-fs-clang-l0-material-enrollment-v53", "flitz-fs-clang-l0-material-enrollment-v53 ",
                       "flitz-fs-clang-l0-material-enrollment-v054",
                       "flitz-fs-clang-l0-material-enrollment-v54.0", "FLITZ-fs-clang-l0-material-enrollment-v54",
                       " flitz-fs-clang-l0-material-enrollment-v54", "flitz-fs-clang-l0-material-enrollment-v54 ",
                       "flitz-fs-clang-l0-material-enrollment-v055",
                       "flitz-fs-clang-l0-material-enrollment-v55.0", "FLITZ-fs-clang-l0-material-enrollment-v55",
                       " flitz-fs-clang-l0-material-enrollment-v55", "flitz-fs-clang-l0-material-enrollment-v55 ",
                       "flitz-fs-clang-l0-material-enrollment-v056",
                       "flitz-fs-clang-l0-material-enrollment-v56.0", "FLITZ-fs-clang-l0-material-enrollment-v56",
                       " flitz-fs-clang-l0-material-enrollment-v56", "flitz-fs-clang-l0-material-enrollment-v56 ",
                       "flitz-fs-clang-l0-material-enrollment-v057",
                       "flitz-fs-clang-l0-material-enrollment-v57.0", "FLITZ-fs-clang-l0-material-enrollment-v57",
                       " flitz-fs-clang-l0-material-enrollment-v57", "flitz-fs-clang-l0-material-enrollment-v57 ",
                       "flitz-fs-clang-l0-material-enrollment-v058",
                       "flitz-fs-clang-l0-material-enrollment-v58.0", "FLITZ-fs-clang-l0-material-enrollment-v58",
                       " flitz-fs-clang-l0-material-enrollment-v58", "flitz-fs-clang-l0-material-enrollment-v58 ",
                       "", None, True, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, [], {})
    for i, bad in enumerate(invalid_schemas):
        invalid = copy.deepcopy(latest)
        invalid["schema"] = bad
        yield ("invalid", "schema-value", str(i)), invalid, "static policy schema"


class MaterialTests(unittest.TestCase):
    def setUp(self):
        self.bodies, self.tree, self.rows, self.commit, self.head = make_fixture()
        self.policy = policy_for(self.bodies)
        self.static = json.dumps(self.policy, sort_keys=True).encode()

    def build(self, fixture=None, static=None):
        bodies, tree, rows, commit, head = fixture or (
            self.bodies, self.tree, self.rows, self.commit, self.head)
        return M.build_manifest(self.static if static is None else static,
                                commit, rows, head, tree, bodies)

    def compose_fixture(self, static=None):
        static = json.loads(REAL_STATIC) if static is None else copy.deepcopy(static)
        reference = json.loads(REAL_REFERENCE)
        bodies = {r[0]: ("synthetic current body:" + r[0] + "\n").encode()
                  for r in static["material"]}
        for row in static["fixed"]:
            b = bodies[row[0]]
            row[1:] = [len(b), hashlib.sha256(b).hexdigest(), independent_native("blob", b)]
        files = {path: (mode, independent_native("blob", bodies[path]))
                 for path, _, mode, _ in static["material"]}
        files.update({path: (mode, native_id) for path, _, mode, native_id in static["excluded"]})
        tree, rows = independent_tree(files)
        commit = (b"tree " + tree.encode() + b"\nauthor A <a@example.invalid> 1 +0000\n"
                  b"committer A <a@example.invalid> 1 +0000\n\nsynthetic expected profile\n")
        head = independent_native("commit", commit)
        static_raw = json.dumps(static, sort_keys=True).encode()
        manifest = M.build_manifest(static_raw, commit, rows, head, tree, bodies)
        return reference, static_raw, manifest, commit, rows, head, tree, bodies

    def historical_v57(self):
        prior = json.loads(REAL_STATIC)
        paths = {path for path, _ in M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v57"
        del prior["configuration"]["native_grouped_mixed1024_r2_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v56(self):
        prior = self.historical_v57()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v56"
        del prior["configuration"]["clean_product_p1_ready_go_gateway_entry_r0_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v55(self):
        prior = self.historical_v56()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v55"
        del prior["configuration"]["clean_product_p1_ready_go_fixture17_gateway_r0_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v54(self):
        prior = self.historical_v55()
        paths = {path for path, _ in M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v54"
        del prior["configuration"]["clean_cfapi_failed_completion_r0_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v53(self):
        prior = self.historical_v54()
        paths = {path for path, _ in M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v53"
        del prior["configuration"]["clean_store_product_operation_policy_r0_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v52(self):
        prior = self.historical_v53()
        paths = {path for path, _ in M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS + M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v52"
        del prior["configuration"]["clean_common_cpu_paid_record_lane_v1_additions"]
        del prior["configuration"]["clean_store_entitlement_adapter_r0_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v51(self):
        prior = self.historical_v52()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v51"
        del prior["configuration"]["clean_product_p1_cfapi_local_projection_r0_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v50(self):
        prior = self.historical_v51()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v50"
        del prior["configuration"]["clean_product_p1_fake_publication_models_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v49(self):
        prior = self.historical_v50()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v49"
        del prior["configuration"]["clean_product_p1_file_confirmation_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v48(self):
        prior = self.historical_v49()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v48"
        del prior["configuration"]["clean_product_p1_borrow_no_child_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v47(self):
        prior = self.historical_v48()
        paths = {path for path, _ in M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v47"
        del prior["configuration"]["clean_fs_fixed16_cow_reuse_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v46(self):
        prior = self.historical_v47()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v46"
        del prior["configuration"]["clean_product_p1_clean_file_ui_receipt_bridge_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v45(self):
        prior = self.historical_v46()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v45"
        del prior["configuration"]["clean_product_p1_clean_file_ui_fixture_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v44(self):
        prior = self.historical_v45()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v44"
        del prior["configuration"]["clean_product_p1_parent_capture_compile_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v43(self):
        prior = self.historical_v44()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v43"
        del prior["configuration"]["clean_product_p1_ready_go_test_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v42(self):
        prior = self.historical_v43()
        paths = {path for path, _ in M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v42"
        del prior["configuration"]["clean_fs_fixed16_grouping_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v41(self):
        prior = self.historical_v42()
        paths = {path for path, _ in M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v41"
        del prior["configuration"]["clean_common_cpu_block_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v40(self):
        prior = self.historical_v41()
        paths = {path for path, _ in M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v40"
        del prior["configuration"]["clean_product_p1_runtime_models_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v39(self):
        prior = self.historical_v40()
        paths = {path for path, _ in M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v39"
        del prior["configuration"]["clean_native_cancel_fixture_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v38(self):
        prior = self.historical_v39()
        paths = {path for path, _ in M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v38"
        del prior["configuration"]["clean_product_windows_cli_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v37(self):
        prior = self.historical_v38()
        paths = {path for path, _ in M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v37"
        del prior["configuration"]["clean_native_caller_token_metadata_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v36(self):
        prior = self.historical_v37()
        paths = {path for path, _ in M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v36"
        del prior["configuration"]["clean_store_provider_owner_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v35(self):
        prior = self.historical_v36()
        paths = {path for path, _ in M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v35"
        del prior["configuration"]["clean_native_snapshot_combined_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v34(self):
        prior = self.historical_v35()
        paths = {path for path, _ in M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v34"
        del prior["configuration"]["clean_native_cancel_model_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v33(self):
        prior = self.historical_v34()
        paths = {path for path, _ in M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v33"
        del prior["configuration"]["clean_native_snapshot_regression_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v32(self):
        prior = self.historical_v33()
        paths = {path for path, _ in M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v32"
        del prior["configuration"]["clean_committed_readonly_snapshot_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v31(self):
        prior = self.historical_v32()
        paths = {path for path, _ in M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v31"
        del prior["configuration"]["clean_bounded_compression_research_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v30(self):
        prior = self.historical_v31()
        paths = {path for path, _ in M.CLEAN_PRODUCT_SEED_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v30"
        del prior["configuration"]["clean_product_seed_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v29(self):
        prior = self.historical_v30()
        paths = {path for path, _ in M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v29"
        del prior["configuration"]["clean_dirty_writeback_journal_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v28(self):
        prior = self.historical_v29()
        paths = {path for path, _ in (M.CLEAN_LOCAL_CAPACITY_ADDITIONS + M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS + M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS)}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v28"
        del prior["configuration"]["clean_local_capacity_additions"]
        del prior["configuration"]["clean_native_persistent_vault_additions"]
        del prior["configuration"]["clean_native_writeback_metadata_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v27(self):
        prior = self.historical_v28()
        paths = {path for path, _ in M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS + M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v27"
        del prior["configuration"]["clean_native_cold_ingest_additions"]
        del prior["configuration"]["clean_cfapi_emit_claim_bridge_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v26(self):
        prior = self.historical_v27()
        paths = {path for path, _ in M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v26"
        del prior["configuration"]["clean_persistent_vault_authority_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v25(self):
        prior = self.historical_v26()
        paths = {path for path, _ in M.CLEAN_CFAPI_EMIT_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v25"
        del prior["configuration"]["clean_cfapi_emit_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v24(self):
        prior = self.historical_v25()
        paths = {path for path, _ in M.STORE_FEATURE_POLICY_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v24"
        del prior["configuration"]["store_feature_policy_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v23(self):
        prior = self.historical_v24()
        paths = {path for path, _ in M.CLEAN_NATIVE_TRANSPORT_ADDITIONS + M.CLEAN_NATIVE_VAULT_ADDITIONS
                 + M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v23"
        for key in ("clean_native_transport_additions", "clean_native_vault_additions",
                    "clean_cfapi_request_ledger_additions"):
            del prior["configuration"][key]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v22(self):
        prior = self.historical_v23()
        paths = {path for path, _ in M.CLEAN_COLD_REOPEN_ADDITIONS + M.CLEAN_COLD_TICKET_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v22"
        del prior["configuration"]["clean_cold_reopen_additions"]
        del prior["configuration"]["clean_cold_ticket_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v21(self):
        prior = self.historical_v22()
        paths = {path for path, _ in M.CLEAN_RECOVERY_ADDITIONS + M.CLEAN_CFAPI_RANGE_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v21"
        del prior["configuration"]["clean_recovery_additions"]
        del prior["configuration"]["clean_cfapi_range_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v20(self):
        prior = self.historical_v21()
        paths = {path for path, _ in M.CLEAN_GENERATION_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v20"
        del prior["configuration"]["clean_generation_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v19(self):
        prior = self.historical_v20()
        paths = {path for path, _ in M.CFAPI_P1_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v19"
        del prior["configuration"]["cfapi_p1_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v18(self):
        prior = self.historical_v19()
        paths = {path for path, _ in M.H10_STAGE_C4E_B1_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v18"
        del prior["configuration"]["h10_stage_c4e_b1_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v17(self):
        prior = self.historical_v18()
        paths = {path for path, _ in M.H10_STAGE_C4E_A1_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v17"
        del prior["configuration"]["h10_stage_c4e_a1_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v16(self):
        prior = self.historical_v17()
        paths = {path for path, _ in M.H10_STAGE_C4D_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v16"
        del prior["configuration"]["h10_stage_c4d_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v15(self):
        prior = self.historical_v16()
        paths = {path for path, _ in M.H10_STAGE_C4C_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v15"
        del prior["configuration"]["h10_stage_c4c_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v14(self):
        prior = self.historical_v15()
        paths = {path for path, _ in M.H10_STAGE_C4B_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v14"
        del prior["configuration"]["h10_stage_c4b_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v13(self):
        prior = self.historical_v14()
        paths = {path for path, _ in M.H10_STAGE_C3_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v13"
        del prior["configuration"]["h10_stage_c3_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v12(self):
        prior = self.historical_v13()
        paths = {path for path, _ in M.H10_STAGE_C2_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v12"
        del prior["configuration"]["h10_stage_c2_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v11(self):
        prior = self.historical_v12()
        paths = {path for path, _ in M.H10_STAGE_C1_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v11"
        del prior["configuration"]["h10_stage_c1_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v10(self):
        prior = self.historical_v11()
        paths = {path for path, _ in M.H10_STAGE_B2_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v10"
        del prior["configuration"]["h10_stage_b2_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v9(self):
        prior = self.historical_v10()
        paths = {path for path, _ in M.H10_STAGE_B1_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v9"
        del prior["configuration"]["h10_stage_b1_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v8(self):
        prior = self.historical_v9()
        paths = {path for path, _ in M.H10_STAGE_A_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v8"
        del prior["configuration"]["h10_stage_a_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v7(self):
        prior = self.historical_v8()
        path = M.BRIDGE_HEADER_ADDITIONS[0]
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v7"
        del prior["configuration"]["bridge_header_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] != path]
        return prior

    def historical_v6(self):
        prior = self.historical_v7()
        paths = {path for path, _ in M.AEAD_STRUCTURAL_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v6"
        del prior["configuration"]["aead_structural_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def historical_v5(self):
        prior = self.historical_v6()
        path = M.H9B_HEADER_ADDITIONS[0]
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v5"
        del prior["configuration"]["worker_transport_header_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] != path]
        return prior

    def historical_v4(self):
        prior = self.historical_v5()
        paths = {path for path, _ in M.STANDALONE_ADDITIONS}
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v4"
        del prior["configuration"]["standalone_additions"]
        for role in ("material", "conventional", "cmake"):
            prior[role] = [row for row in prior[role] if row[0] not in paths]
        return prior

    def test_current_profile_preserves_reference_graph_and_enrolls_provision(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["sourceCommit"], args[5])
        self.assertEqual(doc["sourceTree"], args[6])
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual(len(args[0]["configured"]), 165)
        self.assertEqual(len(M.PROVISION_ADDITIONS), 1)
        self.assertEqual(doc["options"], args[0]["options"])
        self.assertEqual(doc["includes"], args[0]["includes"])
        self.assertEqual(doc["counts"]["material"], 702)
        self.assertEqual(doc["counts"]["sourceRoles"], 667)
        self.assertEqual(doc["counts"]["potentialTU"], 334)
        self.assertEqual(doc["counts"]["headers"], 333)
        self.assertEqual(doc["counts"]["configuredRows"], 166)
        self.assertEqual(doc["counts"]["configuredTargets"], 107)
        self.assertEqual(doc["counts"]["configuredDistinctTU"], 158)
        self.assertEqual(doc["counts"]["notConfiguredTU"], 176)
        self.assertEqual(doc["counts"]["stagedConventional"], 666)
        self.assertEqual(doc["counts"]["stagedConventionalMissing"], 1)
        self.assertEqual(doc["counts"]["stagedCmake"], 21)
        self.assertEqual(doc["c1Commit"], args[0]["c1Commit"])
        self.assertEqual(doc["counts"]["cmakeRoles"], 23)
        self.assertNotIn("tests/store_entitlement_gate_tests.cpp",
                         {row[1] for row in doc["configured"]})
        self.assertNotIn("tests/aead_envelope_preflight_tests.cpp",
                         {row[1] for row in doc["configured"]})
        self.assertNotIn("tests/h10_transfer_stage_a_fixture.cpp",
                         {row[1] for row in doc["configured"]})
        self.assertNotIn("tests/h10_transfer_output_stage_b1_fixture.cpp",
                         {row[1] for row in doc["configured"]})
        self.assertNotIn("tests/h10_transfer_stage_b2_fixture.cpp",
                         {row[1] for row in doc["configured"]})
        for path, kind in (M.H10_STAGE_C4B_ADDITIONS + M.H10_STAGE_C4D_ADDITIONS
                           + M.H10_STAGE_C4E_A1_ADDITIONS + M.H10_STAGE_C4E_B1_ADDITIONS + M.CFAPI_P1_ADDITIONS
                           + M.CLEAN_GENERATION_ADDITIONS + M.CLEAN_RECOVERY_ADDITIONS + M.CLEAN_CFAPI_RANGE_ADDITIONS
                           + M.CLEAN_COLD_REOPEN_ADDITIONS + M.CLEAN_COLD_TICKET_ADDITIONS
                           + M.CLEAN_NATIVE_TRANSPORT_ADDITIONS + M.CLEAN_NATIVE_VAULT_ADDITIONS
                           + M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS + M.STORE_FEATURE_POLICY_ADDITIONS + M.CLEAN_CFAPI_EMIT_ADDITIONS + M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS
                           + M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS + M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS
                           + M.CLEAN_LOCAL_CAPACITY_ADDITIONS + M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS
                           + M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS + M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS + M.CLEAN_PRODUCT_SEED_ADDITIONS + M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS + M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS + M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS + M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS + M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS + M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS + M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS + M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS + M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS + M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS + M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS + M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS + M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS + M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS + M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS + M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS + M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS + M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS + M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS + M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS + M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS + M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS
                           + M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS + M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS
                           + M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS):
            if kind == "potential-TU":
                self.assertNotIn(path, {row[1] for row in doc["configured"]})
        for path, kind in (M.STANDALONE_ADDITIONS + M.AEAD_STRUCTURAL_ADDITIONS
                           + M.H10_STAGE_A_ADDITIONS + M.H10_STAGE_B1_ADDITIONS
                           + M.H10_STAGE_B2_ADDITIONS + M.H10_STAGE_C1_ADDITIONS
                           + M.H10_STAGE_C2_ADDITIONS + M.H10_STAGE_C3_ADDITIONS
                           + M.H10_STAGE_C4B_ADDITIONS + M.H10_STAGE_C4C_ADDITIONS + M.H10_STAGE_C4D_ADDITIONS
                           + M.H10_STAGE_C4E_A1_ADDITIONS + M.H10_STAGE_C4E_B1_ADDITIONS + M.CFAPI_P1_ADDITIONS
                           + M.CLEAN_GENERATION_ADDITIONS + M.CLEAN_RECOVERY_ADDITIONS + M.CLEAN_CFAPI_RANGE_ADDITIONS
                           + M.CLEAN_COLD_REOPEN_ADDITIONS + M.CLEAN_COLD_TICKET_ADDITIONS
                           + M.CLEAN_NATIVE_TRANSPORT_ADDITIONS + M.CLEAN_NATIVE_VAULT_ADDITIONS
                           + M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS + M.STORE_FEATURE_POLICY_ADDITIONS + M.CLEAN_CFAPI_EMIT_ADDITIONS + M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS
                           + M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS + M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS
                           + M.CLEAN_LOCAL_CAPACITY_ADDITIONS + M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS
                           + M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS + M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS + M.CLEAN_PRODUCT_SEED_ADDITIONS + M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS + M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS + M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS + M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS + M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS + M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS + M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS + M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS + M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS + M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS + M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS + M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS + M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS + M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS + M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS + M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS + M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS + M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS + M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS + M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS + M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS + M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS
                           + M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS + M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS
                           + M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS):
            roster = doc["cmakeCensus"] if kind == "cmake" else doc["sourceCensus"]
            self.assertEqual(sum(row[0] == path for row in roster), 1)

    def test_historical_v57_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v57())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [701, 666, 333, 333, 166, 107, 158, 175, 23, 21, 665])
        self.assertTrue({path for path, _ in M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v56_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v56())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [700, 665, 332, 333, 166, 107, 158, 174, 23, 21, 664])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v55_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v55())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [697, 662, 330, 332, 166, 107, 158, 172, 23, 21, 661])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v54_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v54())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [695, 660, 329, 331, 166, 107, 158, 171, 23, 21, 659])
        self.assertTrue({path for path, _ in M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v53_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v53())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [693, 658, 328, 330, 166, 107, 158, 170, 23, 21, 657])
        self.assertTrue({path for path, _ in M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v52_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v52())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [688, 653, 325, 328, 166, 107, 158, 167, 23, 21, 652])
        self.assertTrue({path for path, _ in M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS + M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v51_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v51())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [684, 649, 324, 325, 166, 107, 158, 166, 23, 21, 648])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v50_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v50())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [680, 645, 322, 323, 166, 107, 158, 164, 23, 21, 644])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v49_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v49())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [678, 643, 321, 322, 166, 107, 158, 163, 23, 21, 642])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v48_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v48())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [669, 634, 317, 317, 166, 107, 158, 159, 23, 21, 633])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v47_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v47())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [667, 632, 316, 316, 166, 107, 158, 158, 23, 21, 631])
        self.assertTrue({path for path, _ in M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v46_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v46())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [665, 630, 315, 315, 166, 107, 158, 157, 23, 21, 629])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v45_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v45())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [663, 628, 314, 314, 166, 107, 158, 156, 23, 21, 627])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v44_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v44())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [653, 618, 309, 309, 166, 107, 158, 151, 23, 21, 617])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v43_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v43())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [649, 614, 307, 307, 166, 107, 158, 149, 23, 21, 613])
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v42_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v42())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [646, 612, 306, 306, 166, 107, 158, 148, 22, 20, 611])
        self.assertTrue({path for path, _ in M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS}.isdisjoint(
            {row[0] for row in doc["material"]}))

    def test_historical_v41_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v41())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [608, 575, 302, 273, 166, 107, 158, 144, 21, 19, 574])


    def test_historical_v40_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v40())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [604, 571, 300, 271, 166, 107, 158, 142, 21, 19, 570])


    def test_historical_v39_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v39())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [600, 567, 298, 269, 166, 107, 158, 140, 21, 19, 566])

    def test_historical_v38_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v38())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [599, 566, 297, 269, 166, 107, 158, 139, 21, 19, 565])

    def test_historical_v37_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v37())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [598, 565, 296, 269, 166, 107, 158, 138, 21, 19, 564])

    def test_historical_v36_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v36())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [596, 563, 295, 268, 166, 107, 158, 137, 21, 19, 562])

    def test_historical_v34_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v34())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [592, 559, 292, 267, 166, 107, 158, 134, 21, 19, 558])

    def test_historical_v33_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v33())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [590, 557, 292, 265, 166, 107, 158, 134, 21, 19, 556])

    def test_historical_v32_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v32())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [588, 555, 291, 264, 166, 107, 158, 133, 21, 19, 554])

    def test_historical_v31_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v31())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [581, 548, 288, 260, 166, 107, 158, 130, 21, 19, 547])

    def test_historical_v30_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v30())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles", "stagedCmake", "stagedConventional")],
                         [576, 544, 285, 259, 166, 107, 158, 127, 20, 18, 543])

    def test_historical_v28_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v28())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [568, 536, 280, 256, 166, 107, 158, 122, 20])

    def test_historical_v27_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v27())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [560, 528, 275, 253, 166, 107, 158, 117, 20])

    def test_historical_v26_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v26())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [558, 526, 274, 252, 166, 107, 158, 116, 20])

    def test_historical_v25_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v25())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [556, 524, 273, 251, 166, 107, 158, 115, 20])

    def test_historical_v24_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v24())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [554, 522, 272, 250, 166, 107, 158, 114, 20])

    def test_historical_v23_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v23())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [544, 512, 265, 247, 166, 107, 158, 107, 20])

    def test_historical_v22_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v22())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [539, 507, 263, 244, 166, 107, 158, 105, 20])

    def test_historical_v21_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v21())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [535, 503, 261, 242, 166, 107, 158, 103, 20])

    def test_historical_v20_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v20())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [530, 499, 259, 240, 166, 107, 158, 101, 19])

    def test_historical_v19_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v19())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [527, 496, 257, 239, 166, 107, 158, 99, 19])

    def test_historical_v18_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v18())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [522, 492, 256, 236, 166, 107, 158, 98, 18])

    def test_historical_v17_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v17())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [520, 490, 255, 235, 166, 107, 158, 97, 18])

    def test_historical_v16_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v16())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [513, 484, 253, 231, 166, 107, 158, 95, 17])

    def test_historical_v15_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v15())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [504, 476, 253, 223, 166, 107, 158, 95, 16])

    def test_historical_v14_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v14())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [498, 471, 251, 220, 166, 107, 158, 93, 15])

    def test_historical_v13_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v13())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [497, 471, 251, 220, 166, 107, 158, 93, 14])

    def test_historical_v12_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v12())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [496, 471, 251, 220, 166, 107, 158, 93, 13])

    def test_historical_v11_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v11())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [492, 468, 251, 217, 166, 107, 158, 93, 12])

    def test_historical_v10_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v10())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [486, 463, 250, 213, 166, 107, 158, 92, 11])

    def test_historical_v9_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v9())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [482, 460, 249, 211, 166, 107, 158, 91, 10])

    def test_historical_v8_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v8())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [479, 458, 248, 210, 166, 107, 158, 90, 9])

    def test_historical_v7_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v7())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [478, 457, 248, 209, 166, 107, 158, 90, 9])

    def test_historical_v6_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v6())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [475, 455, 247, 208, 166, 107, 158, 89, 8])

    def test_historical_v5_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v5())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [474, 454, 247, 207, 166, 107, 158, 89, 8])

    def test_historical_v4_graph_and_material_counts_are_unchanged(self):
        args = self.compose_fixture(self.historical_v4())
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU", "cmakeRoles")], [471, 452, 246, 206, 166, 107, 158, 88, 7])

    def test_historical_v3_graph_and_material_counts_are_unchanged(self):
        prior = self.historical_v4()
        path = M.H8_HEADER_ADDITIONS[0]
        prior["schema"] = "flitz-fs-clang-l0-material-enrollment-v3"
        del prior["configuration"]["header_additions"]
        for role in ("material", "conventional"):
            prior[role] = [row for row in prior[role] if row[0] != path]
        args = self.compose_fixture(prior)
        doc = M.compose_current_policy(*args)
        self.assertEqual(doc["configured"], sorted(args[0]["configured"] + M.PROVISION_ADDITIONS))
        self.assertEqual([doc["counts"][key] for key in ("material", "sourceRoles", "potentialTU",
                         "headers", "configuredRows", "configuredTargets", "configuredDistinctTU",
                         "notConfiguredTU")], [470, 451, 246, 205, 166, 107, 158, 88])

    def test_current_profile_refuses_changed_reference_options_and_graph(self):
        args = self.compose_fixture()
        for change in ("options", "configured"):
            ref = copy.deepcopy(args[0])
            if change == "options":
                ref["options"]["FLITZFS_WITH_ZSTD"] = "ON"
            else:
                ref["configured"][0][4].append("-Wno-everything")
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "configuration authority"):
                M.compose_current_policy(ref, *args[1:])

    def test_current_profile_refuses_stale_manifest_and_missing_role(self):
        args = self.compose_fixture()
        with self.assertRaisesRegex(ValueError, "manifest recomputation"):
            M.compose_current_policy(*args[:2], args[2] + b"\n", *args[3:])
        for path in ("tests/hosted_fixed_vhd_matrix.hpp", M.H8_HEADER_ADDITIONS[0],
                     M.H9B_HEADER_ADDITIONS[0], *(p for p, _ in M.STANDALONE_ADDITIONS),
                     *(p for p, _ in M.AEAD_STRUCTURAL_ADDITIONS), M.BRIDGE_HEADER_ADDITIONS[0],
                     *(p for p, _ in M.H10_STAGE_A_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_B1_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_B2_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_C1_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_C2_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_C3_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_C4B_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_C4C_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_C4D_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_C4E_A1_ADDITIONS),
                     *(p for p, _ in M.H10_STAGE_C4E_B1_ADDITIONS),
                     *(p for p, _ in M.CFAPI_P1_ADDITIONS),
                     *(p for p, _ in M.CLEAN_GENERATION_ADDITIONS),
                     *(p for p, _ in M.CLEAN_RECOVERY_ADDITIONS),
                     *(p for p, _ in M.CLEAN_CFAPI_RANGE_ADDITIONS),
                     *(p for p, _ in M.CLEAN_COLD_REOPEN_ADDITIONS),
                     *(p for p, _ in M.CLEAN_COLD_TICKET_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_TRANSPORT_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_VAULT_ADDITIONS),
                     *(p for p, _ in M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS),
                     *(p for p, _ in M.STORE_FEATURE_POLICY_ADDITIONS),
                     *(p for p, _ in M.CLEAN_CFAPI_EMIT_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS),
                     *(p for p, _ in M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS),
                     *(p for p, _ in M.CLEAN_LOCAL_CAPACITY_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS),
                     *(p for p, _ in M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_SEED_ADDITIONS),
                     *(p for p, _ in M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS),
                     *(p for p, _ in M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS),
                     *(p for p, _ in M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS),
                     *(p for p, _ in M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS),
                     *(p for p, _ in M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS),
                     *(p for p, _ in M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS),
                     *(p for p, _ in M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS),
                     *(p for p, _ in M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS),
                     *(p for p, _ in M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS),
                     *(p for p, _ in M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS),
                     *(p for p, _ in M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS),
                     *(p for p, _ in M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS),
                     *(p for p, _ in M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS)):
            bodies = dict(args[-1])
            bodies.pop(path)
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, "body closure"):
                M.compose_current_policy(*args[:-1], bodies)

    def test_exact_reviewed_static_enrollment(self):
        p = M.decode_static(REAL_STATIC)
        self.assertEqual(len(p["material"]), 702)
        self.assertEqual(len(p["conventional"]), 667)
        self.assertEqual(sum(r[0] == "potential-TU" for r in p["conventional"].values()), 334)
        self.assertEqual(sum(r[0] == "header" for r in p["conventional"].values()), 333)
        self.assertEqual(len(p["cmake"]), 23)
        self.assertEqual(len(p["fixed"]), 18)
        self.assertEqual(set(p["excluded"]), {
            "tools/dev/packed_inode_compatibility.cpp",
            "tools/dev/compatibility/CMakeLists.txt",
            "tools/dev/legacy_codec_cross/CMakeLists.txt",
        })
        self.assertEqual(p["material"]["tests/hosted_fixed_vhd_matrix.hpp"],
                         ("header", "100644", "current-native-body"))
        self.assertTrue(all(r[1] == "100644" for r in p["material"].values()))
        self.assertEqual(p["configuration"]["header_additions"], M.H8_HEADER_ADDITIONS)
        self.assertEqual(p["material"][M.H8_HEADER_ADDITIONS[0]],
                         ("header", "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["worker_transport_header_additions"], M.H9B_HEADER_ADDITIONS)
        self.assertEqual(p["material"][M.H9B_HEADER_ADDITIONS[0]],
                         ("header", "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["bridge_header_additions"], M.BRIDGE_HEADER_ADDITIONS)
        self.assertEqual(p["material"][M.BRIDGE_HEADER_ADDITIONS[0]],
                         ("header", "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_a_additions"], M.H10_STAGE_A_ADDITIONS)
        for path, kind in M.H10_STAGE_A_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_b1_additions"], M.H10_STAGE_B1_ADDITIONS)
        for path, kind in M.H10_STAGE_B1_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_b2_additions"], M.H10_STAGE_B2_ADDITIONS)
        for path, kind in M.H10_STAGE_B2_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_c1_additions"], M.H10_STAGE_C1_ADDITIONS)
        for path, kind in M.H10_STAGE_C1_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_c2_additions"], M.H10_STAGE_C2_ADDITIONS)
        for path, kind in M.H10_STAGE_C2_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_c3_additions"], M.H10_STAGE_C3_ADDITIONS)
        for path, kind in M.H10_STAGE_C3_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_c4b_additions"], M.H10_STAGE_C4B_ADDITIONS)
        for path, kind in M.H10_STAGE_C4B_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_c4c_additions"], M.H10_STAGE_C4C_ADDITIONS)
        for path, kind in M.H10_STAGE_C4C_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_c4d_additions"], M.H10_STAGE_C4D_ADDITIONS)
        for path, kind in M.H10_STAGE_C4D_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_c4e_a1_additions"], M.H10_STAGE_C4E_A1_ADDITIONS)
        for path, kind in M.H10_STAGE_C4E_A1_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["h10_stage_c4e_b1_additions"], M.H10_STAGE_C4E_B1_ADDITIONS)
        for path, kind in M.H10_STAGE_C4E_B1_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["cfapi_p1_additions"], M.CFAPI_P1_ADDITIONS)
        for path, kind in M.CFAPI_P1_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
        self.assertEqual(p["configuration"]["clean_generation_additions"], M.CLEAN_GENERATION_ADDITIONS)
        for path, kind in M.CLEAN_GENERATION_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
            if kind == "cmake":
                self.assertEqual(p["cmake"][path], "100644")
            else:
                self.assertEqual(p["conventional"][path], (kind, "100644"))
        self.assertEqual(p["configuration"]["clean_recovery_additions"], M.CLEAN_RECOVERY_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_cfapi_range_additions"], M.CLEAN_CFAPI_RANGE_ADDITIONS)
        for path, kind in M.CLEAN_RECOVERY_ADDITIONS + M.CLEAN_CFAPI_RANGE_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
            self.assertEqual(p["conventional"][path], (kind, "100644"))
        self.assertEqual(p["configuration"]["clean_cold_reopen_additions"], M.CLEAN_COLD_REOPEN_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_cold_ticket_additions"], M.CLEAN_COLD_TICKET_ADDITIONS)
        for path, kind in M.CLEAN_COLD_REOPEN_ADDITIONS + M.CLEAN_COLD_TICKET_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
            self.assertEqual(p["conventional"][path], (kind, "100644"))

        self.assertEqual(p["configuration"]["clean_native_transport_additions"], M.CLEAN_NATIVE_TRANSPORT_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_vault_additions"], M.CLEAN_NATIVE_VAULT_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_cfapi_request_ledger_additions"], M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS)
        self.assertEqual(p["configuration"]["store_feature_policy_additions"], M.STORE_FEATURE_POLICY_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_cfapi_emit_additions"], M.CLEAN_CFAPI_EMIT_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_persistent_vault_authority_additions"], M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_cold_ingest_additions"], M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_cfapi_emit_claim_bridge_additions"], M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_local_capacity_additions"], M.CLEAN_LOCAL_CAPACITY_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_persistent_vault_additions"], M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_writeback_metadata_additions"], M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_dirty_writeback_journal_additions"], M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_seed_additions"], M.CLEAN_PRODUCT_SEED_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_bounded_compression_research_additions"], M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_committed_readonly_snapshot_additions"], M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_snapshot_regression_additions"], M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_cancel_model_additions"], M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_snapshot_combined_additions"], M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_store_provider_owner_additions"], M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_caller_token_metadata_additions"], M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_windows_cli_additions"], M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_native_cancel_fixture_additions"], M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_runtime_models_additions"], M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_common_cpu_block_additions"], M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_fs_fixed16_grouping_additions"], M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_ready_go_test_additions"], M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_parent_capture_compile_additions"], M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_clean_file_ui_fixture_additions"], M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_clean_file_ui_receipt_bridge_additions"], M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_fs_fixed16_cow_reuse_additions"], M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_borrow_no_child_additions"], M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_file_confirmation_additions"], M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_fake_publication_models_additions"], M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_cfapi_local_projection_r0_additions"], M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_common_cpu_paid_record_lane_v1_additions"], M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_store_entitlement_adapter_r0_additions"], M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_store_product_operation_policy_r0_additions"],
                         M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_cfapi_failed_completion_r0_additions"], M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_ready_go_fixture17_gateway_r0_additions"], M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS)
        self.assertEqual(p["configuration"]["clean_product_p1_ready_go_gateway_entry_r0_additions"], M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS)
        self.assertEqual(p["configuration"]["native_grouped_mixed1024_r2_additions"], M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS)
        for path, kind in (M.CLEAN_NATIVE_TRANSPORT_ADDITIONS + M.CLEAN_NATIVE_VAULT_ADDITIONS
                           + M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS + M.STORE_FEATURE_POLICY_ADDITIONS + M.CLEAN_CFAPI_EMIT_ADDITIONS + M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS
                           + M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS + M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS
                           + M.CLEAN_LOCAL_CAPACITY_ADDITIONS + M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS
                           + M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS + M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS + M.CLEAN_PRODUCT_SEED_ADDITIONS + M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS + M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS + M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS + M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS + M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS + M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS + M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS + M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS + M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS + M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS + M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS + M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS + M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS + M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS + M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS + M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS + M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS + M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS + M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS + M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS + M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS + M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS
                           + M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS + M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS + M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS
                           + M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS):
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
            if kind == "cmake":
                self.assertEqual(p["cmake"][path], "100644")
                self.assertNotIn(path, p["conventional"])
            else:
                self.assertEqual(p["conventional"][path], (kind, "100644"))
                self.assertNotIn(path, p["cmake"])

    def test_h8_explicit_header_only_delta(self):
        static = self.historical_v4()
        path = M.H8_HEADER_ADDITIONS[0]
        for kind in ("missing", "extra", "wrong", "both-rows-missing", "both-modes-wrong", "v3-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if kind == "missing":
                cfg["header_additions"].clear()
            elif kind == "extra":
                cfg["header_additions"].append("include/foreign.hpp")
            elif kind == "wrong":
                cfg["header_additions"][0] = "include/foreign.hpp"
            elif kind == "both-rows-missing":
                for role in ("material", "conventional"):
                    bad[role] = [row for row in bad[role] if row[0] != path]
            elif kind == "both-modes-wrong":
                for role in ("material", "conventional"):
                    next(row for row in bad[role] if row[0] == path)[2] = "100755"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v3"
                del cfg["header_additions"]
            with self.subTest(kind=kind), self.assertRaisesRegex(ValueError, "static header addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_standalone_explicit_material_delta_only(self):
        static = self.historical_v5()
        p = M.decode_static(json.dumps(static).encode())
        self.assertEqual(p["configuration"]["standalone_additions"], M.STANDALONE_ADDITIONS)
        for path, kind in M.STANDALONE_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
            census = "cmake" if kind == "cmake" else "conventional"
            for change in ("missing-rows", "wrong-modes", "missing-authority",
                           "wrong-authority", "extra-authority", "v4-claim"):
                bad = copy.deepcopy(static)
                cfg = bad["configuration"]
                if change == "missing-rows":
                    for role in ("material", census):
                        bad[role] = [row for row in bad[role] if row[0] != path]
                elif change == "wrong-modes":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[census] if row[0] == path)[-1] = "100755"
                elif change == "missing-authority":
                    cfg["standalone_additions"] = [row for row in cfg["standalone_additions"]
                                                    if row[0] != path]
                elif change == "wrong-authority":
                    next(row for row in cfg["standalone_additions"] if row[0] == path)[1] = "foreign"
                elif change == "extra-authority":
                    cfg["standalone_additions"].append(["src/foreign.cpp", "potential-TU"])
                else:
                    bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v4"
                    del cfg["standalone_additions"]
                with self.subTest(path=path, change=change), self.assertRaisesRegex(
                        ValueError, "static standalone addition"):
                    M.decode_static(json.dumps(bad).encode())

    def test_aead_structural_explicit_material_delta_only(self):
        static = self.historical_v7()
        p = M.decode_static(json.dumps(static).encode())
        self.assertEqual(p["configuration"]["aead_structural_additions"], M.AEAD_STRUCTURAL_ADDITIONS)
        for path, kind in M.AEAD_STRUCTURAL_ADDITIONS:
            self.assertEqual(p["material"][path], (kind, "100644", "current-native-body"))
            census = "cmake" if kind == "cmake" else "conventional"
            for change in ("missing-rows", "wrong-modes", "missing-authority",
                           "wrong-authority", "extra-authority", "v6-claim"):
                bad = copy.deepcopy(static)
                cfg = bad["configuration"]
                if change == "missing-rows":
                    for role in ("material", census):
                        bad[role] = [row for row in bad[role] if row[0] != path]
                elif change == "wrong-modes":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[census] if row[0] == path)[-1] = "100755"
                elif change == "missing-authority":
                    cfg["aead_structural_additions"] = [row for row in cfg["aead_structural_additions"]
                                                    if row[0] != path]
                elif change == "wrong-authority":
                    next(row for row in cfg["aead_structural_additions"] if row[0] == path)[1] = "foreign"
                elif change == "extra-authority":
                    cfg["aead_structural_additions"].append(["src/foreign.cpp", "potential-TU"])
                else:
                    bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v6"
                    del cfg["aead_structural_additions"]
                with self.subTest(path=path, change=change), self.assertRaisesRegex(
                        ValueError, "static AEAD structural addition"):
                    M.decode_static(json.dumps(bad).encode())

    def test_worker_transport_explicit_header_only_delta(self):
        static = self.historical_v6()
        path = M.H9B_HEADER_ADDITIONS[0]
        for kind in ("missing", "extra", "wrong", "both-rows-missing", "both-modes-wrong", "v5-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if kind == "missing":
                cfg["worker_transport_header_additions"].clear()
            elif kind == "extra":
                cfg["worker_transport_header_additions"].append("include/foreign.hpp")
            elif kind == "wrong":
                cfg["worker_transport_header_additions"][0] = "include/foreign.hpp"
            elif kind == "both-rows-missing":
                for role in ("material", "conventional"):
                    bad[role] = [row for row in bad[role] if row[0] != path]
            elif kind == "both-modes-wrong":
                for role in ("material", "conventional"):
                    next(row for row in bad[role] if row[0] == path)[2] = "100755"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v5"
                del cfg["worker_transport_header_additions"]
            with self.subTest(kind=kind), self.assertRaisesRegex(ValueError, "static worker transport header addition"):
                M.decode_static(json.dumps(bad).encode())
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        self.assertIn(path, {row[0] for row in doc["sourceCensus"] if row[1] == "header"})
        self.assertNotIn(path, {row[1] for row in doc["configured"]})

    def test_bridge_explicit_header_only_delta(self):
        static = self.historical_v8()
        path = M.BRIDGE_HEADER_ADDITIONS[0]
        for kind in ("missing", "extra", "wrong", "both-rows-missing", "both-modes-wrong", "v7-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if kind == "missing":
                cfg["bridge_header_additions"].clear()
            elif kind == "extra":
                cfg["bridge_header_additions"].append("include/foreign.hpp")
            elif kind == "wrong":
                cfg["bridge_header_additions"][0] = "include/foreign.hpp"
            elif kind == "both-rows-missing":
                for role in ("material", "conventional"):
                    bad[role] = [row for row in bad[role] if row[0] != path]
            elif kind == "both-modes-wrong":
                for role in ("material", "conventional"):
                    next(row for row in bad[role] if row[0] == path)[2] = "100755"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v7"
                del cfg["bridge_header_additions"]
            with self.subTest(kind=kind), self.assertRaisesRegex(ValueError, "static bridge header addition"):
                M.decode_static(json.dumps(bad).encode())
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        self.assertIn(path, {row[0] for row in doc["sourceCensus"] if row[1] == "header"})
        self.assertNotIn(path, {row[1] for row in doc["configured"]})

    def test_h10_stage_a_explicit_standalone_delta(self):
        static = self.historical_v9()
        for path, role in M.H10_STAGE_A_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage A addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v8-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_a_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_a_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_a_additions"][0][1] = "header"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v8"
                del cfg["h10_stage_a_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage A addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_b1_explicit_standalone_delta(self):
        static = self.historical_v10()
        for path, role in M.H10_STAGE_B1_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage B1 addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v9-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_b1_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_b1_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_b1_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v9"
                del cfg["h10_stage_b1_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage B1 addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_b2_explicit_standalone_delta(self):
        static = self.historical_v11()
        for path, role in M.H10_STAGE_B2_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage B2 addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v10-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_b2_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_b2_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_b2_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v10"
                del cfg["h10_stage_b2_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage B2 addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_c1_explicit_standalone_delta(self):
        static = self.historical_v12()
        for path, role in M.H10_STAGE_C1_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C1 addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v11-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_c1_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_c1_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_c1_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v11"
                del cfg["h10_stage_c1_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C1 addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_c2_explicit_standalone_delta(self):
        static = self.historical_v13()
        for path, role in M.H10_STAGE_C2_ADDITIONS:
            self.assertEqual(role, "cmake")
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "cmake"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["cmake"] if row[0] == path)[1] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C2 addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v12-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_c2_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_c2_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_c2_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v12"
                del cfg["h10_stage_c2_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C2 addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_c3_explicit_standalone_delta(self):
        static = self.historical_v14()
        for path, role in M.H10_STAGE_C3_ADDITIONS:
            self.assertEqual(role, "cmake")
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "cmake"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["cmake"] if row[0] == path)[1] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C3 addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v13-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_c3_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_c3_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_c3_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v13"
                del cfg["h10_stage_c3_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C3 addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_c4b_explicit_standalone_delta(self):
        static = self.historical_v15()
        for path, role in M.H10_STAGE_C4B_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4b addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v14-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_c4b_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_c4b_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_c4b_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v14"
                del cfg["h10_stage_c4b_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4b addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_c4c_explicit_standalone_delta(self):
        static = self.historical_v16()
        for path, role in M.H10_STAGE_C4C_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4c addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v15-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_c4c_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_c4c_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_c4c_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v15"
                del cfg["h10_stage_c4c_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4c addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_clean_recovery_explicit_standalone_delta(self):
        static = self.historical_v22()
        for path, _role in M.CLEAN_RECOVERY_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static clean recovery addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v21-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["clean_recovery_additions"].clear()
            elif change == "extra":
                cfg["clean_recovery_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["clean_recovery_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v21"
                del cfg["clean_recovery_additions"]
                del cfg["clean_cfapi_range_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static clean recovery addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_clean_cfapi_range_explicit_standalone_delta_and_paired_authority(self):
        static = self.historical_v22()
        for path, _role in M.CLEAN_CFAPI_RANGE_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static clean Cloud Files range addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["clean_cfapi_range_additions"].clear()
            elif change == "extra":
                cfg["clean_cfapi_range_additions"].append(["include/foreign.hpp", "header"])
            else:
                cfg["clean_cfapi_range_additions"][0][1] = "potential-TU"
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static clean Cloud Files range addition"):
                M.decode_static(json.dumps(bad).encode())
        for key in ("clean_recovery_additions", "clean_cfapi_range_additions"):
            bad = copy.deepcopy(static)
            paths = {path for path, _role in bad["configuration"].pop(key)}
            for roster in ("material", "conventional"):
                bad[roster] = [row for row in bad[roster] if row[0] not in paths]
            with self.subTest(partial=key), self.assertRaisesRegex(ValueError, "static configuration authority"):
                M.decode_static(json.dumps(bad).encode())
        prior = self.historical_v21()
        for roster in ("material", "conventional"):
            paths = {path for path, _role in M.CLEAN_CFAPI_RANGE_ADDITIONS}
            prior[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            prior[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, "static clean Cloud Files range addition"):
            M.decode_static(json.dumps(prior).encode())

    def test_clean_cold_reopen_explicit_standalone_delta(self):
        static = self.historical_v23()
        for path, _role in M.CLEAN_COLD_REOPEN_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static clean cold reopen addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v22-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["clean_cold_reopen_additions"].clear()
            elif change == "extra":
                cfg["clean_cold_reopen_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["clean_cold_reopen_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v22"
                del cfg["clean_cold_reopen_additions"]
                del cfg["clean_cold_ticket_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static clean cold reopen addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_clean_cold_ticket_explicit_standalone_delta_and_paired_authority(self):
        static = self.historical_v23()
        for path, _role in M.CLEAN_COLD_TICKET_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static clean cold ticket addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["clean_cold_ticket_additions"].clear()
            elif change == "extra":
                cfg["clean_cold_ticket_additions"].append(["include/foreign.hpp", "header"])
            else:
                cfg["clean_cold_ticket_additions"][0][1] = "potential-TU"
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static clean cold ticket addition"):
                M.decode_static(json.dumps(bad).encode())
        for key in ("clean_cold_reopen_additions", "clean_cold_ticket_additions"):
            bad = copy.deepcopy(static)
            paths = {path for path, _role in bad["configuration"].pop(key)}
            for roster in ("material", "conventional"):
                bad[roster] = [row for row in bad[roster] if row[0] not in paths]
            with self.subTest(partial=key), self.assertRaisesRegex(ValueError, "static configuration authority"):
                M.decode_static(json.dumps(bad).encode())
        prior = self.historical_v22()
        for roster in ("material", "conventional"):
            paths = {path for path, _role in M.CLEAN_COLD_TICKET_ADDITIONS}
            prior[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            prior[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, "static clean cold ticket addition"):
            M.decode_static(json.dumps(prior).encode())

    def test_clean_native_transport_vault_request_ledger_combined_authority(self):
        static = self.historical_v24()
        groups = (
            ("clean_native_transport_additions", M.CLEAN_NATIVE_TRANSPORT_ADDITIONS,
             "static clean native transport addition"),
            ("clean_native_vault_additions", M.CLEAN_NATIVE_VAULT_ADDITIONS,
             "static clean native vault addition"),
            ("clean_cfapi_request_ledger_additions", M.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS,
             "static clean Cloud Files request ledger addition"),
        )
        self.assertEqual([len(rows) for _key, rows, _why in groups], [5, 3, 2])
        for key, rows, why in groups:
            for path, _role in rows:
                for change in ("missing-role", "wrong-mode"):
                    bad = copy.deepcopy(static)
                    if change == "missing-role":
                        for roster in ("material", "conventional"):
                            bad[roster] = [row for row in bad[roster] if row[0] != path]
                    else:
                        next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                        next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                    with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, why):
                        M.decode_static(json.dumps(bad).encode())
            for change in ("empty", "extra", "wrong"):
                bad = copy.deepcopy(static)
                cfg = bad["configuration"][key]
                if change == "empty":
                    cfg.clear()
                elif change == "extra":
                    cfg.append(["src/foreign.cpp", "potential-TU"])
                else:
                    cfg[0][1] = "header" if cfg[0][1] == "potential-TU" else "potential-TU"
                with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, why):
                    M.decode_static(json.dumps(bad).encode())
            prior = self.historical_v23()
            paths = {path for path, _role in rows}
            for roster in ("material", "conventional"):
                prior[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
                prior[roster].sort(key=lambda row: row[0])
            with self.subTest(historical_excess=key), self.assertRaisesRegex(ValueError, why):
                M.decode_static(json.dumps(prior).encode())
        for mask in range(1, 8):
            bad = copy.deepcopy(static)
            paths = set()
            for ordinal, (key, _rows, _why) in enumerate(groups):
                if mask & (1 << ordinal):
                    paths.update(path for path, _role in bad["configuration"].pop(key))
            for roster in ("material", "conventional"):
                bad[roster] = [row for row in bad[roster] if row[0] not in paths]
            with self.subTest(partial=mask), self.assertRaisesRegex(ValueError, "static configuration authority"):
                M.decode_static(json.dumps(bad).encode())

    def test_store_feature_policy_explicit_standalone_authority(self):
        static = self.historical_v25()
        paths = {path for path, _ in M.STORE_FEATURE_POLICY_ADDITIONS}
        for path, _role in M.STORE_FEATURE_POLICY_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static Store feature policy addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]["store_feature_policy_additions"]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static Store feature policy addition"):
                M.decode_static(json.dumps(bad).encode())
        historical_excess = self.historical_v24()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, "static Store feature policy addition"):
            M.decode_static(json.dumps(historical_excess).encode())
        unstated = copy.deepcopy(static)
        del unstated["configuration"]["store_feature_policy_additions"]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())

    def test_clean_cfapi_emit_explicit_standalone_authority(self):
        static = self.historical_v26()
        paths = {path for path, _ in M.CLEAN_CFAPI_EMIT_ADDITIONS}
        for path, _role in M.CLEAN_CFAPI_EMIT_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static clean Cloud Files emit addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]["clean_cfapi_emit_additions"]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static clean Cloud Files emit addition"):
                M.decode_static(json.dumps(bad).encode())
        historical_excess = self.historical_v25()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, "static clean Cloud Files emit addition"):
            M.decode_static(json.dumps(historical_excess).encode())
        unstated = copy.deepcopy(static)
        del unstated["configuration"]["clean_cfapi_emit_additions"]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())

    def test_persistent_external_vault_explicit_standalone_authority(self):
        static = json.loads(REAL_STATIC)
        paths = {path for path, _ in M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS}
        for path, _role in M.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static persistent external vault authority addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]["clean_persistent_vault_authority_additions"]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static persistent external vault authority addition"):
                M.decode_static(json.dumps(bad).encode())
        historical_excess = self.historical_v26()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, "static persistent external vault authority addition"):
            M.decode_static(json.dumps(historical_excess).encode())
        unstated = copy.deepcopy(static)
        del unstated["configuration"]["clean_persistent_vault_authority_additions"]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())

    def test_clean_v29_combined_standalone_authority(self):
        static = self.historical_v29()
        groups = (
            ("clean_local_capacity_additions", M.CLEAN_LOCAL_CAPACITY_ADDITIONS, "static clean local capacity addition"),
            ("clean_native_persistent_vault_additions", M.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS, "static clean native persistent vault addition"),
            ("clean_native_writeback_metadata_additions", M.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS, "static clean native writeback metadata addition"),
        )
        refused = 0
        for key, roles, label in groups:
            paths = {path for path, _ in roles}
            for path, role in roles:
                for change in ("missing-role", "wrong-mode", "wrong-kind"):
                    bad = copy.deepcopy(static)
                    if change == "missing-role":
                        for roster in ("material", "conventional"):
                            bad[roster] = [row for row in bad[roster] if row[0] != path]
                    elif change == "wrong-mode":
                        for roster in ("material", "conventional"):
                            next(row for row in bad[roster] if row[0] == path)[2] = "100755"
                    else:
                        other_kind = "potential-TU" if role == "header" else "header"
                        for roster in ("material", "conventional"):
                            next(row for row in bad[roster] if row[0] == path)[1] = other_kind
                    with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                        M.decode_static(json.dumps(bad).encode())
                    refused += 1
            for change in ("empty", "extra", "wrong"):
                bad = copy.deepcopy(static)
                cfg = bad["configuration"][key]
                if change == "empty":
                    cfg.clear()
                elif change == "extra":
                    cfg.append(["src/foreign.cpp", "potential-TU"])
                else:
                    cfg[0][1] = "header" if cfg[0][1] == "potential-TU" else "potential-TU"
                with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
            historical_excess = self.historical_v28()
            for roster in ("material", "conventional"):
                historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
                historical_excess[roster].sort(key=lambda row: row[0])
            with self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(historical_excess).encode())
            refused += 1
            unstated = copy.deepcopy(static)
            del unstated["configuration"][key]
            for roster in ("material", "conventional"):
                unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
            with self.assertRaisesRegex(ValueError, "static configuration authority"):
                M.decode_static(json.dumps(unstated).encode())
            refused += 1
            historical_claim = copy.deepcopy(historical_excess)
            historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
            with self.assertRaisesRegex(ValueError, "static configuration authority"):
                M.decode_static(json.dumps(historical_claim).encode())
            refused += 1
        for mask in range(1, 7):
            partial = self.historical_v28()
            partial["schema"] = "flitz-fs-clang-l0-material-enrollment-v29"
            paths = set()
            for bit, (key, roles, _label) in enumerate(groups):
                if mask & (1 << bit):
                    partial["configuration"][key] = copy.deepcopy(static["configuration"][key])
                    paths.update(path for path, _kind in roles)
            for roster in ("material", "conventional"):
                partial[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
                partial[roster].sort(key=lambda row: row[0])
            with self.assertRaisesRegex(ValueError, "static configuration authority"):
                M.decode_static(json.dumps(partial).encode())
            refused += 1
        self.assertEqual(refused, 42)

    def test_clean_v30_dirty_journal_explicit_standalone_authority(self):
        static = self.historical_v30()
        key = "clean_dirty_writeback_journal_additions"
        label = "static clean dirty writeback journal addition"
        roles = M.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS
        self.assertEqual(roles, [["src/clean_dirty_writeback_journal.hpp", "header"],
                                 ["tests/test_clean_dirty_writeback_journal.cpp", "potential-TU"]])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    for roster in ("material", "conventional"):
                        next(row for row in bad[roster] if row[0] == path)[2] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    for roster in ("material", "conventional"):
                        next(row for row in bad[roster] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "header" if cfg[0][1] == "potential-TU" else "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v29()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)
    def test_clean_v31_product_seed_explicit_standalone_authority(self):
        static = self.historical_v31()
        key = "clean_product_seed_additions"
        label = "static clean product seed addition"
        roles = M.CLEAN_PRODUCT_SEED_ADDITIONS
        self.assertEqual(roles, [["clean_product/CMakeLists.txt", "cmake"],
                                 ["src/clean_file_core.cpp", "potential-TU"],
                                 ["src/clean_file_core.hpp", "header"],
                                 ["src/clean_file_dev_linux.cpp", "potential-TU"],
                                 ["tests/test_clean_file_core.cpp", "potential-TU"]])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            ledger = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", ledger):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[ledger] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    if ledger == "conventional":
                        next(row for row in bad[ledger] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v30()
        for roster in ("material", "conventional", "cmake"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional", "cmake"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 21)


    def test_clean_v32_bounded_compression_research_explicit_standalone_authority(self):
        static = self.historical_v32()
        key = "clean_bounded_compression_research_additions"
        label = "static clean bounded compression research addition"
        roles = M.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS
        self.assertEqual(roles, [
            ["src/clean_pair_residual_research.hpp", "header"],
            ["src/clean_shift_edit_envelope.hpp", "header"],
            ["src/clean_shift_edit_research.hpp", "header"],
            ["tests/clean_shift_edit_research_oracle.hpp", "header"],
            ["tests/test_clean_pair_residual_research.cpp", "potential-TU"],
            ["tests/test_clean_shift_edit_envelope.cpp", "potential-TU"],
            ["tests/test_clean_shift_edit_research.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v31()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 27)


    def test_clean_v33_committed_readonly_snapshot_explicit_standalone_authority(self):
        static = json.loads(REAL_STATIC)
        key = "clean_committed_readonly_snapshot_additions"
        label = "static clean committed read-only snapshot addition"
        roles = M.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS
        self.assertEqual(roles, [
            ["src/clean_committed_readonly_snapshot.hpp", "header"],
            ["tests/test_clean_committed_readonly_snapshot.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v32()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)


    def test_clean_v34_native_snapshot_regression_explicit_standalone_authority(self):
        static = self.historical_v34()
        key = "clean_native_snapshot_regression_additions"
        label = "static clean native snapshot regression addition"
        roles = M.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS
        self.assertEqual(roles, [
            ["src/clean_native_committed_snapshot.hpp", "header"],
            ["src/clean_snapshot_journal_token.hpp", "header"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v33()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)


    def test_clean_v35_native_cancel_model_explicit_standalone_authority(self):
        static = self.historical_v35()
        key = "clean_native_cancel_model_additions"
        label = "static clean native cancel model addition"
        roles = M.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS
        self.assertEqual(roles, [
            ["src/clean_native_cancel_model.hpp", "header"],
            ["tests/test_clean_native_cancel_model.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v34()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)


    def test_clean_v36_native_snapshot_combined_explicit_standalone_authority(self):
        static = self.historical_v36()
        key = "clean_native_snapshot_combined_additions"
        label = "static clean native snapshot combined addition"
        roles = M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS
        self.assertEqual(roles, [
            ["tests/test_clean_native_committed_snapshot.cpp", "potential-TU"],
            ["tests/test_clean_native_snapshot_journal_producer.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v35()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)


    def test_clean_v36_native_snapshot_combined_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {p for p, role in M.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"tests/test_clean_native_committed_snapshot.cpp",
                                 "tests/test_clean_native_snapshot_journal_producer.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v35()
        self.assertEqual(prior["cmake"], self.historical_v41()["cmake"])
        self.assertEqual(prior["schema"], "flitz-fs-clang-l0-material-enrollment-v35")
        self.assertTrue(paths.isdisjoint({row[0] for row in prior["material"]}))


    def test_clean_v37_store_provider_owner_explicit_standalone_authority(self):
        static = self.historical_v37()
        key = "clean_store_provider_owner_additions"
        label = "static clean store provider owner addition"
        roles = M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS
        self.assertEqual(roles, [
            ["include/flitz/commerce/store_provider_owner_model.hpp", "header"],
            ["tests/store_provider_owner_model_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v36()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)


    def test_clean_v37_store_provider_owner_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {p for p, role in M.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"tests/store_provider_owner_model_tests.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v36()
        self.assertEqual(prior["cmake"], self.historical_v41()["cmake"])
        self.assertEqual(prior["schema"], "flitz-fs-clang-l0-material-enrollment-v36")
        self.assertTrue(paths.isdisjoint({row[0] for row in prior["material"]}))


    def test_clean_v38_native_caller_token_metadata_explicit_standalone_authority(self):
        static = self.historical_v38()
        key = "clean_native_caller_token_metadata_additions"
        label = "static clean native caller token metadata addition"
        roles = M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS
        self.assertEqual(roles, [
            ["tests/test_cfapi_caller_token_metadata.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v37()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 9)


    def test_clean_v38_native_caller_token_metadata_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {p for p, role in M.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"tests/test_cfapi_caller_token_metadata.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v37()
        self.assertEqual(prior["cmake"], self.historical_v41()["cmake"])
        self.assertEqual(prior["schema"], "flitz-fs-clang-l0-material-enrollment-v37")
        self.assertTrue(paths.isdisjoint({row[0] for row in prior["material"]}))


    def test_clean_v39_product_windows_cli_explicit_standalone_authority(self):
        static = self.historical_v39()
        key = "clean_product_windows_cli_additions"
        label = "static clean product Windows CLI addition"
        roles = M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/windows_file_cli.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v38()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 9)


    def test_clean_v39_product_windows_cli_is_not_configured(self):
        args = self.compose_fixture(self.historical_v39())
        doc = M.compose_current_policy(*args)
        paths = {p for p, role in M.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"clean_product/windows_file_cli.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v38()
        self.assertEqual(prior["cmake"], self.historical_v41()["cmake"])
        self.assertEqual(prior["schema"], "flitz-fs-clang-l0-material-enrollment-v38")
        self.assertTrue(paths.isdisjoint({row[0] for row in prior["material"]}))


    def test_clean_v40_native_cancel_fixture_explicit_standalone_authority(self):
        static = self.historical_v40()
        key = "clean_native_cancel_fixture_additions"
        label = "static clean native cancel fixture addition"
        roles = M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS
        self.assertEqual(roles, [
            ["src/clean_native_cancel_fixture_protocol.hpp", "header"],
            ["src/clean_native_cancel_fixture_win32.hpp", "header"],
            ["tests/test_clean_native_cancel_fixture_protocol.cpp", "potential-TU"],
            ["tests/test_clean_native_cancel_fixture_win32.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v39()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 18)


    def test_clean_v40_native_cancel_fixture_is_not_configured(self):
        args = self.compose_fixture(self.historical_v40())
        doc = M.compose_current_policy(*args)
        paths = {p for p, role in M.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"tests/test_clean_native_cancel_fixture_protocol.cpp",
                                 "tests/test_clean_native_cancel_fixture_win32.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v39()
        self.assertEqual(prior["cmake"], self.historical_v41()["cmake"])
        self.assertEqual(prior["schema"], "flitz-fs-clang-l0-material-enrollment-v39")
        self.assertTrue(paths.isdisjoint({row[0] for row in prior["material"]}))



    def test_clean_v41_product_p1_runtime_models_explicit_standalone_authority(self):
        static = self.historical_v41()
        key = "clean_product_p1_runtime_models_additions"
        label = "static clean product P1 runtime model addition"
        roles = M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/directory_roster_model.hpp", "header"],
            ["clean_product/directory_roster_model_tests.cpp", "potential-TU"],
            ["clean_product/p1_fixed18_owner_model.hpp", "header"],
            ["clean_product/p1_fixed18_owner_model_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v40()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 18)


    def test_clean_v41_product_p1_runtime_models_is_not_configured(self):
        args = self.compose_fixture(self.historical_v41())
        doc = M.compose_current_policy(*args)
        paths = {p for p, role in M.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"clean_product/directory_roster_model_tests.cpp",
                                 "clean_product/p1_fixed18_owner_model_tests.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v40()
        self.assertEqual(prior["cmake"], self.historical_v41()["cmake"])
        self.assertEqual(prior["schema"], "flitz-fs-clang-l0-material-enrollment-v40")
        self.assertTrue(paths.isdisjoint({row[0] for row in prior["material"]}))


    def test_clean_v42_common_cpu_block_explicit_standalone_authority(self):
        static = self.historical_v42()
        key = "clean_common_cpu_block_additions"
        label = "static clean common CPU block addition"
        roles = M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS
        self.assertEqual(roles, [
            ["research/common_cpu_block/CMakeLists.txt", "cmake"],
            ["research/common_cpu_block/block_codec_v1.cpp", "potential-TU"],
            ["research/common_cpu_block/block_codec_v1.hpp", "header"],
            ["research/common_cpu_block/block_codec_v1_fast_nomatch.hpp", "header"],
            ["research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp", "potential-TU"],
            ["research/common_cpu_block/block_codec_v1_public_consumer.cpp", "potential-TU"],
            ["research/common_cpu_block/block_codec_v1_test_fixtures.hpp", "header"],
            ["research/common_cpu_block/block_codec_v1_tests.cpp", "potential-TU"],
            ["research/common_cpu_block/block_codec_v1_wire.hpp", "header"],
            ["research/decimal_lane/adaptive_context/adaptive_context_frame.hpp", "header"],
            ["research/decimal_lane/adaptive_context/adaptive_context_oracle.hpp", "header"],
            ["research/decimal_lane/adaptive_context/adaptive_context_reference.hpp", "header"],
            ["research/decimal_lane/adaptive_context/phrase_dependency_profile.hpp", "header"],
            ["research/decimal_lane/context_rank/context_rank_frame.hpp", "header"],
            ["research/decimal_lane/context_rank/context_rank_frame_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/context_rank_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/context_rank_reference.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_jl_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_jl_reference.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_jl_types.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_literal_frame.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_literal_frame_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_residual_frame.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_residual_frame_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_residual_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_residual_reference.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_schedule_frame.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_schedule_frame_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_schedule_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_schedule_reference.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_tail_frame.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_joint_tail_frame_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_jt_oracle.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_jt_reference.hpp", "header"],
            ["research/decimal_lane/context_rank/cr_jt_types.hpp", "header"],
            ["research/private_app_cpu/owned_clean_phrase/owned_phrase_primitives.hpp", "header"],
            ["research/private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp", "header"],
            ["research/private_app_cpu/owned_clean_phrase/owned_wire_primitives.hpp", "header"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional", "cmake"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    roster = "cmake" if role == "cmake" else "conventional"
                    next(row for row in bad[roster] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    if role == "cmake":
                        bad["cmake"] = [row for row in bad["cmake"] if row[0] != path]
                        bad["conventional"].append([path, other_kind, "100644"])
                        bad["conventional"].sort(key=lambda row: row[0])
                    else:
                        next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v41()
        for roster in ("material", "conventional", "cmake"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional", "cmake"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 120)


    def test_clean_v42_common_cpu_block_is_not_configured(self):
        args = self.compose_fixture(self.historical_v42())
        doc = M.compose_current_policy(*args)
        paths = {p for p, role in M.CLEAN_COMMON_CPU_BLOCK_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"research/common_cpu_block/block_codec_v1.cpp",
                                 "research/common_cpu_block/block_codec_v1_fast_nomatch_tests.cpp",
                                 "research/common_cpu_block/block_codec_v1_public_consumer.cpp",
                                 "research/common_cpu_block/block_codec_v1_tests.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v41()
        self.assertEqual(len(prior["cmake"]), 21)
        self.assertEqual(len(self.historical_v42()["cmake"]), 22)
        self.assertEqual({row[0] for row in self.historical_v42()["cmake"]} - {row[0] for row in prior["cmake"]},
                         {"research/common_cpu_block/CMakeLists.txt"})
        self.assertEqual(prior["schema"], "flitz-fs-clang-l0-material-enrollment-v41")
        self.assertTrue(paths.isdisjoint({row[0] for row in prior["material"]}))


    def test_clean_v43_fixed16_grouping_explicit_standalone_authority(self):
        static = self.historical_v43()
        key = "clean_fs_fixed16_grouping_additions"
        label = "static clean FS fixed16 grouping addition"
        roles = M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS
        self.assertEqual(roles, [
            ["research/fs_page_grouping/CMakeLists.txt", "cmake"],
            ["research/fs_page_grouping/fixed16_grouping_r0.hpp", "header"],
            ["research/fs_page_grouping/fixed16_grouping_r0_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional", "cmake"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    roster = "cmake" if role == "cmake" else "conventional"
                    next(row for row in bad[roster] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    if role == "cmake":
                        bad["cmake"] = [row for row in bad["cmake"] if row[0] != path]
                        bad["conventional"].append([path, other_kind, "100644"])
                        bad["conventional"].sort(key=lambda row: row[0])
                    else:
                        next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v42()
        for roster in ("material", "conventional", "cmake"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional", "cmake"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 15)


    def test_clean_v43_fixed16_grouping_is_not_configured(self):
        args = self.compose_fixture(self.historical_v43())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"research/fs_page_grouping/fixed16_grouping_r0_tests.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v42()
        self.assertEqual(len(prior["cmake"]), 22)
        self.assertEqual(len(self.historical_v43()["cmake"]), 23)
        self.assertEqual({row[0] for row in self.historical_v43()["cmake"]} - {row[0] for row in prior["cmake"]},
                         {"research/fs_page_grouping/CMakeLists.txt"})
        self.assertTrue({path for path, _ in M.CLEAN_FS_FIXED16_GROUPING_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))


    def test_clean_v44_ready_go_explicit_test_only_authority(self):
        static = self.historical_v44()
        key = "clean_product_p1_ready_go_test_additions"
        label = "static clean product P1 READY/GO test addition"
        roles = M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_ready_go_fixture_paths.hpp", "header"],
            ["clean_product/p1_ready_go_fixture_paths_tests.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_native_token.hpp", "header"],
            ["clean_product/windows_file_cli_ready_go_test.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v43()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 18)

    def test_clean_v44_ready_go_is_not_configured(self):
        args = self.compose_fixture(self.historical_v44())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"clean_product/p1_ready_go_fixture_paths_tests.cpp",
                                 "clean_product/windows_file_cli_ready_go_test.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v43()
        self.assertEqual(prior["cmake"], self.historical_v44()["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v45_parent_capture_explicit_test_only_authority(self):
        static = self.historical_v45()
        key = "clean_product_p1_parent_capture_compile_additions"
        label = "static clean product P1 parent/capture compile addition"
        roles = M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_ready_go_capture_lifecycle.hpp", "header"],
            ["clean_product/p1_ready_go_capture_lifecycle_tests.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_capture_pipe_shape.hpp", "header"],
            ["clean_product/p1_ready_go_capture_pipe_shape_tests.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_parent_contract.hpp", "header"],
            ["clean_product/p1_ready_go_parent_contract_tests.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_parent_native_capture.hpp", "header"],
            ["clean_product/p1_ready_go_parent_native_capture_compile_only.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_parent_native_launch.hpp", "header"],
            ["clean_product/p1_ready_go_parent_native_launch_compile_only.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v44()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 36)

    def test_clean_v45_parent_capture_is_not_configured(self):
        args = self.compose_fixture(self.historical_v45())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {
            "clean_product/p1_ready_go_capture_lifecycle_tests.cpp",
            "clean_product/p1_ready_go_capture_pipe_shape_tests.cpp",
            "clean_product/p1_ready_go_parent_contract_tests.cpp",
            "clean_product/p1_ready_go_parent_native_capture_compile_only.cpp",
            "clean_product/p1_ready_go_parent_native_launch_compile_only.cpp",
        })
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v44()
        self.assertEqual(prior["cmake"], self.historical_v45()["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v46_clean_file_ui_explicit_test_only_authority(self):
        static = self.historical_v46()
        key = "clean_product_p1_clean_file_ui_fixture_additions"
        label = "static clean product P1 clean-file UI fixture addition"
        roles = M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_clean_file_ui_presenter.hpp", "header"],
            ["clean_product/p1_clean_file_ui_presenter_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v45()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)

    def test_clean_v46_clean_file_ui_is_not_configured(self):
        args = self.compose_fixture(self.historical_v46())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {
            "clean_product/p1_clean_file_ui_presenter_tests.cpp",
        })
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v45()
        self.assertEqual(prior["cmake"], self.historical_v46()["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v47_clean_file_ui_receipt_bridge_explicit_test_only_authority(self):
        static = self.historical_v47()
        key = "clean_product_p1_clean_file_ui_receipt_bridge_additions"
        label = "static clean product P1 clean-file UI receipt bridge addition"
        roles = M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_clean_file_ui_cli_receipt.hpp", "header"],
            ["clean_product/p1_clean_file_ui_cli_receipt_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v46()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)

    def test_clean_v47_clean_file_ui_receipt_bridge_is_not_configured(self):
        args = self.compose_fixture(self.historical_v47())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {
            "clean_product/p1_clean_file_ui_cli_receipt_tests.cpp",
        })
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v46()
        self.assertEqual(prior["cmake"], self.historical_v47()["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v48_fixed16_cow_reuse_explicit_test_only_authority(self):
        static = self.historical_v48()
        key = "clean_fs_fixed16_cow_reuse_additions"
        label = "static clean FS fixed16 COW reuse addition"
        roles = M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS
        self.assertEqual(roles, [
            ["research/fs_page_grouping/fixed16_cow_reuse_r0.hpp", "header"],
            ["research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v47()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)

    def test_clean_v48_fixed16_cow_reuse_is_not_configured(self):
        args = self.compose_fixture(self.historical_v48())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {
            "research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp",
        })
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v47()
        self.assertEqual(prior["cmake"], self.historical_v48()["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v49_borrow_no_child_explicit_test_only_authority(self):
        static = json.loads(REAL_STATIC)
        key = "clean_product_p1_borrow_no_child_additions"
        label = "static clean product P1 borrow-aware no-child addition"
        roles = M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_ready_go_borrow_aware_parent_owners.hpp", "header"],
            ["clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_capture_owner_join.hpp", "header"],
            ["clean_product/p1_ready_go_capture_owner_join_tests.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_native_borrow_no_child_controller.hpp", "header"],
            ["clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_native_borrow_parent_preparation.hpp", "header"],
            ["clean_product/p1_ready_go_no_child_retirement.hpp", "header"],
            ["clean_product/p1_ready_go_no_child_retirement_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v48()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 33)

    def test_clean_v49_borrow_no_child_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {
            "clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp",
            "clean_product/p1_ready_go_capture_owner_join_tests.cpp",
            "clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp",
            "clean_product/p1_ready_go_no_child_retirement_tests.cpp",
        })
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v48()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v50_file_confirmation_explicit_test_only_authority(self):
        static = json.loads(REAL_STATIC)
        key = "clean_product_p1_file_confirmation_additions"
        label = "static clean product P1 independent file confirmation addition"
        roles = M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_clean_file_ui_independent_confirmation.hpp", "header"],
            ["clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v49()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)

    def test_clean_v50_file_confirmation_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {
            "clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp",
        })
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v49()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v51_fake_publication_models_explicit_test_only_authority(self):
        static = json.loads(REAL_STATIC)
        key = "clean_product_p1_fake_publication_models_additions"
        label = "static clean product P1 fake publication models addition"
        roles = M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_clean_file_ui_fake_native_confirmation.hpp", "header"],
            ["clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp", "potential-TU"],
            ["clean_product/restore_publication_r0.hpp", "header"],
            ["clean_product/restore_publication_r0_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v50()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 18)

    def test_clean_v51_fake_publication_models_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {
            "clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp",
            "clean_product/restore_publication_r0_tests.cpp",
        })
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v50()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v52_cfapi_local_projection_r0_explicit_test_only_authority(self):
        static = json.loads(REAL_STATIC)
        key = "clean_product_p1_cfapi_local_projection_r0_additions"
        label = "static clean product P1 CFAPI local projection R0 addition"
        roles = M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_cfapi_local_projection_r0_callback.hpp", "header"],
            ["clean_product/p1_cfapi_local_projection_r0_compile_only.cpp", "potential-TU"],
            ["clean_product/p1_cfapi_local_projection_r0_fixture.hpp", "header"],
            ["clean_product/p1_cfapi_local_projection_r0_owners.hpp", "header"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v51()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 18)

    def test_clean_v52_cfapi_local_projection_r0_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {
            "clean_product/p1_cfapi_local_projection_r0_compile_only.cpp",
        })
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v51()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v53_record_lane_explicit_standalone_authority(self):
        static = json.loads(REAL_STATIC)
        key = "clean_common_cpu_paid_record_lane_v1_additions"
        label = "static clean common CPU paid record lane V1 addition"
        roles = M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS
        self.assertEqual(roles, [
            ["research/common_cpu_block/owned_paid_record_lane_v1.cpp", "potential-TU"],
            ["research/common_cpu_block/owned_paid_record_lane_v1.hpp", "header"],
            ["research/common_cpu_block/test_owned_paid_record_lane_v1.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU" if cfg[0][1] == "header" else "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v52()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 15)

    def test_clean_v53_record_lane_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"research/common_cpu_block/owned_paid_record_lane_v1.cpp", "research/common_cpu_block/test_owned_paid_record_lane_v1.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v52()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v53_entitlement_adapter_explicit_standalone_authority(self):
        static = json.loads(REAL_STATIC)
        key = "clean_store_entitlement_adapter_r0_additions"
        label = "static clean Store entitlement adapter R0 addition"
        roles = M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS
        self.assertEqual(roles, [
            ["include/flitz/commerce/store_entitlement_adapter_r0.hpp", "header"],
            ["tests/store_entitlement_adapter_r0_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU" if cfg[0][1] == "header" else "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v52()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)

    def test_clean_v53_entitlement_adapter_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"tests/store_entitlement_adapter_r0_tests.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v52()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v54_product_operation_policy_explicit_standalone_authority(self):
        static = self.historical_v54()
        key = "clean_store_product_operation_policy_r0_additions"
        label = "static clean Store product operation policy R0 addition"
        roles = M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS
        self.assertEqual(roles, [
            ["include/flitz/commerce/store_product_operation_policy_r0.hpp", "header"],
            ["tests/store_product_operation_policy_r0_tests.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU" if cfg[0][1] == "header" else "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v53()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)

    def test_clean_v55_cfapi_failed_completion_explicit_standalone_authority(self):
        static = self.historical_v55()
        key = "clean_cfapi_failed_completion_r0_additions"
        label = "static clean CFAPI failed completion R0 addition"
        roles = M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS
        self.assertEqual(roles, [
            ["src/clean_cfapi_failed_completion_r0.hpp", "header"],
            ["tests/test_clean_cfapi_failed_completion_r0.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU" if cfg[0][1] == "header" else "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v54()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 12)

    def test_clean_v56_new17_gateway_explicit_standalone_authority(self):
        static = self.historical_v56()
        key = "clean_product_p1_ready_go_fixture17_gateway_r0_additions"
        label = "static clean product P1 distinct new17 fixture gateway R0 addition"
        roles = M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS
        self.assertEqual(roles, [
            ["clean_product/p1_ready_go_fixture17_authority_r0.hpp", "header"],
            ["clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp", "potential-TU"],
            ["clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp", "potential-TU"],
        ])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU" if cfg[0][1] == "header" else "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v55()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 15)

    def test_clean_v57_gateway_entry_explicit_standalone_authority(self):
        static = self.historical_v57()
        key = "clean_product_p1_ready_go_gateway_entry_r0_additions"
        label = "static clean product P1 test-only gateway entry R0 addition"
        roles = M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS
        self.assertEqual(roles, [["clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp", "potential-TU"]])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU" if cfg[0][1] == "header" else "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v56()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 9)

    def test_native_v60_portable_qa17_exact_inverse_and_closed_authority(self):
        static = json.loads(CURRENT_STATIC)
        path = "tests/coverage_clean_portable/CMakeLists.txt"
        key = "clean_portable_qa17_coverage_r0_additions"
        roles = [[path, "cmake"]]
        self.assertEqual(M.CLEAN_PORTABLE_QA17_COVERAGE_R0_ADDITIONS, roles)
        self.assertEqual(static["configuration"][key], roles)
        self.assertEqual(historical_v59_from_live(CURRENT_STATIC), LIVE_STATIC)
        for malformed in (CURRENT_STATIC[:-1], LIVE_STATIC, CURRENT_STATIC + b" "):
            with self.assertRaisesRegex(ValueError, "current v60 enrollment exact pin"):
                historical_v59_from_live(malformed)
        decoded = M.decode_static(CURRENT_STATIC)
        self.assertEqual((len(decoded["material"]), len(decoded["conventional"]), len(decoded["cmake"])), (705, 669, 24))
        self.assertEqual(decoded["material"][path], ("cmake", "100644", "current-native-body"))
        self.assertEqual(decoded["cmake"][path], "100644")
        self.assertNotIn(path, decoded["conventional"])
        for ledger in ("material", "cmake"):
            for change in ("missing", "mode"):
                bad = copy.deepcopy(static)
                if change == "missing":
                    bad[ledger] = [row for row in bad[ledger] if row[0] != path]
                else:
                    next(row for row in bad[ledger] if row[0] == path)[2 if ledger == "material" else 1] = "100755"
                with self.subTest(ledger=ledger, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
        for malformed in ([], roles + roles, [[path, "header"]], roles + [["tests/foreign/CMakeLists.txt", "cmake"]]):
            bad = copy.deepcopy(static)
            bad["configuration"][key] = malformed
            with self.subTest(malformed=malformed), self.assertRaises(ValueError):
                M.decode_static(json.dumps(bad).encode())
        old = json.loads(LIVE_STATIC)
        old["schema"] = "flitz-fs-clang-l0-material-enrollment-v60"
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(old).encode())
        relabel = copy.deepcopy(static)
        relabel["schema"] = "flitz-fs-clang-l0-material-enrollment-v59"
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(relabel).encode())
        extra = json.loads(LIVE_STATIC)
        for ledger in ("material", "cmake"):
            extra[ledger] += [copy.deepcopy(row) for row in static[ledger] if row[0] == path]
            extra[ledger].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, "static clean portable QA17 CMake addition"):
            M.decode_static(json.dumps(extra).encode())

    def test_native_v60_portable_qa17_cmake_only_graph_conservation(self):
        previous = M.compose_current_policy(*self.compose_fixture(json.loads(LIVE_STATIC)))
        current = M.compose_current_policy(*self.compose_fixture(json.loads(CURRENT_STATIC)))
        path = "tests/coverage_clean_portable/CMakeLists.txt"
        for key in ("configured", "options", "sourceCensus", "includes"):
            self.assertEqual(current[key], previous[key])
        self.assertEqual({row[0] for row in current["cmakeCensus"]} -
                         {row[0] for row in previous["cmakeCensus"]}, {path})
        self.assertNotIn(path, {row[1] for row in current["configured"]})
        for key in ("material", "cmakeRoles", "stagedCmake"):
            self.assertEqual(current["counts"][key], previous["counts"][key] + 1)
        for key in ("sourceRoles", "potentialTU", "headers", "configuredRows",
                    "configuredTargets", "configuredDistinctTU", "notConfiguredTU", "stagedConventional"):
            self.assertEqual(current["counts"][key], previous["counts"][key])

    def test_native_v61_cfapi_detach_exact_inverse_and_refusals(self):
        static = json.loads(V61_STATIC)
        key = "clean_cfapi_detach_evidence_r0a_additions"
        roles = [["src/clean_cfapi_detach_evidence.hpp", "header"],
                 ["tests/test_clean_cfapi_detach_evidence.cpp", "potential-TU"]]
        self.assertEqual(M.CLEAN_CFAPI_DETACH_EVIDENCE_R0A_ADDITIONS, roles)
        self.assertEqual(static["configuration"][key], roles)
        self.assertEqual(historical_v60_from_live(V61_STATIC), CURRENT_STATIC)
        for malformed in (V61_STATIC[:-1], CURRENT_STATIC, V61_STATIC + b" "):
            with self.assertRaisesRegex(ValueError, "current v61 enrollment exact pin"):
                historical_v60_from_live(malformed)
        decoded = M.decode_static(V61_STATIC)
        self.assertEqual((len(decoded["material"]), len(decoded["conventional"])), (707, 671))
        for path, kind in roles:
            self.assertEqual(decoded["material"][path], (kind, "100644", "current-native-body"))
            self.assertEqual(decoded["conventional"][path], (kind, "100644"))
            for change in ("missing", "mode", "kind"):
                bad = copy.deepcopy(static)
                if change == "missing":
                    for ledger in ("material", "conventional"):
                        bad[ledger] = [row for row in bad[ledger] if row[0] != path]
                else:
                    value = "100755" if change == "mode" else ("header" if kind == "potential-TU" else "potential-TU")
                    position = 2 if change == "mode" else 1
                    for ledger in ("material", "conventional"):
                        next(row for row in bad[ledger] if row[0] == path)[position] = value
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
        for malformed in ([], roles[::-1], roles + roles[:1], roles + [["src/foreign.cpp", "potential-TU"]]):
            bad = copy.deepcopy(static)
            bad["configuration"][key] = malformed
            with self.subTest(malformed=malformed), self.assertRaisesRegex(ValueError, "static portable CFAPI detach evidence addition"):
                M.decode_static(json.dumps(bad).encode())
        old = json.loads(CURRENT_STATIC)
        old["schema"] = "flitz-fs-clang-l0-material-enrollment-v61"
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(old).encode())
        relabel = copy.deepcopy(static)
        relabel["schema"] = "flitz-fs-clang-l0-material-enrollment-v60"
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(relabel).encode())

        extra = json.loads(CURRENT_STATIC)
        paths = {path for path, _ in roles}
        for ledger in ("material", "conventional"):
            extra[ledger] += [copy.deepcopy(row) for row in static[ledger] if row[0] in paths]
            extra[ledger].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, "static portable CFAPI detach evidence addition"):
            M.decode_static(json.dumps(extra).encode())

    def test_native_v61_cfapi_detach_graph_conservation(self):
        previous = M.compose_current_policy(*self.compose_fixture(json.loads(CURRENT_STATIC)))
        current = M.compose_current_policy(*self.compose_fixture(json.loads(V61_STATIC)))
        roles = {"src/clean_cfapi_detach_evidence.hpp",
                 "tests/test_clean_cfapi_detach_evidence.cpp"}
        self.assertEqual(current["configured"], previous["configured"])
        self.assertEqual(current["options"], previous["options"])
        self.assertEqual({row[0] for row in current["sourceCensus"]} -
                         {row[0] for row in previous["sourceCensus"]}, roles)
        self.assertFalse(roles & {row[1] for row in current["configured"]})
        self.assertEqual(current["counts"]["material"], previous["counts"]["material"] + 2)
        self.assertEqual(current["counts"]["notConfiguredTU"], previous["counts"]["notConfiguredTU"] + 1)
        self.assertEqual(current["counts"]["potentialTU"], previous["counts"]["potentialTU"] + 1)
        self.assertEqual(current["counts"]["headers"], previous["counts"]["headers"] + 1)
        self.assertEqual(current["counts"]["cmakeRoles"], previous["counts"]["cmakeRoles"])
        for ledger in ("configuredRows", "configuredTargets", "configuredDistinctTU"):
            self.assertEqual(current["counts"][ledger], previous["counts"][ledger])

    def test_native_v62_cfapi_directory_path_exact_inverse_and_refusals(self):
        static = json.loads(V62_STATIC)
        key = "clean_cfapi_directory_path_plan_r0_additions"
        roles = [["src/clean_cfapi_directory_path_plan.hpp", "header"]]
        self.assertEqual(M.CLEAN_CFAPI_DIRECTORY_PATH_PLAN_R0_ADDITIONS, roles)
        self.assertEqual(static["configuration"][key], roles)
        self.assertEqual(historical_v61_from_live(V62_STATIC), V61_STATIC)
        for malformed in (V62_STATIC[:-1], V61_STATIC, V62_STATIC + b" "):
            with self.assertRaisesRegex(ValueError, "current v62 enrollment exact pin"):
                historical_v61_from_live(malformed)
        decoded = M.decode_static(V62_STATIC)
        self.assertEqual((len(decoded["material"]), len(decoded["conventional"])), (708, 672))
        for path, kind in roles:
            self.assertEqual(decoded["material"][path], (kind, "100644", "current-native-body"))
            self.assertEqual(decoded["conventional"][path], (kind, "100644"))
            for change in ("missing", "mode", "kind"):
                bad = copy.deepcopy(static)
                if change == "missing":
                    for ledger in ("material", "conventional"):
                        bad[ledger] = [row for row in bad[ledger] if row[0] != path]
                else:
                    value = "100755" if change == "mode" else ("header" if kind == "potential-TU" else "potential-TU")
                    position = 2 if change == "mode" else 1
                    for ledger in ("material", "conventional"):
                        next(row for row in bad[ledger] if row[0] == path)[position] = value
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
        for malformed in ([], roles + roles[:1], roles + [["src/foreign.cpp", "potential-TU"]], [["src/clean_cfapi_directory_path_plan.hpp", "potential-TU"]]):
            bad = copy.deepcopy(static)
            bad["configuration"][key] = malformed
            with self.subTest(malformed=malformed), self.assertRaisesRegex(ValueError, "static portable CFAPI directory path addition"):
                M.decode_static(json.dumps(bad).encode())
        old = json.loads(V61_STATIC)
        old["schema"] = "flitz-fs-clang-l0-material-enrollment-v62"
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(old).encode())
        relabel = copy.deepcopy(static)
        relabel["schema"] = "flitz-fs-clang-l0-material-enrollment-v61"
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(relabel).encode())

        extra = json.loads(V61_STATIC)
        paths = {path for path, _ in roles}
        for ledger in ("material", "conventional"):
            extra[ledger] += [copy.deepcopy(row) for row in static[ledger] if row[0] in paths]
            extra[ledger].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, "static portable CFAPI directory path addition"):
            M.decode_static(json.dumps(extra).encode())

    def test_native_v62_cfapi_directory_path_graph_conservation(self):
        previous = M.compose_current_policy(*self.compose_fixture(json.loads(V61_STATIC)))
        current = M.compose_current_policy(*self.compose_fixture(json.loads(V62_STATIC)))
        roles = {"src/clean_cfapi_directory_path_plan.hpp"}
        self.assertEqual(current["configured"], previous["configured"])
        self.assertEqual(current["options"], previous["options"])
        self.assertEqual({row[0] for row in current["sourceCensus"]} -
                         {row[0] for row in previous["sourceCensus"]}, roles)
        self.assertFalse(roles & {row[1] for row in current["configured"]})
        self.assertEqual(current["counts"]["material"], previous["counts"]["material"] + 1)
        self.assertEqual(current["counts"]["notConfiguredTU"], previous["counts"]["notConfiguredTU"])
        self.assertEqual(current["counts"]["potentialTU"], previous["counts"]["potentialTU"])
        self.assertEqual(current["counts"]["headers"], previous["counts"]["headers"] + 1)
        self.assertEqual(current["counts"]["cmakeRoles"], previous["counts"]["cmakeRoles"])
        for ledger in ("configuredRows", "configuredTargets", "configuredDistinctTU"):
            self.assertEqual(current["counts"][ledger], previous["counts"][ledger])

    def test_native_v59_portable_controller_exact_inverse_and_refusals(self):
        static = json.loads(LIVE_STATIC)
        key = "clean_product_p2_native_ui_controller_r0_additions"
        roles = [["clean_product/p2_clean_native_ui_controller.hpp", "header"],
                 ["clean_product/p2_clean_native_ui_controller_tests.cpp", "potential-TU"]]
        self.assertEqual(M.CLEAN_PRODUCT_P2_NATIVE_UI_CONTROLLER_R0_ADDITIONS, roles)
        self.assertEqual(static["configuration"][key], roles)
        self.assertEqual(historical_v58_from_live(LIVE_STATIC), REAL_STATIC)
        for malformed in (LIVE_STATIC[:-1], REAL_STATIC, LIVE_STATIC + b" "):
            with self.assertRaisesRegex(ValueError, "current v59 enrollment exact pin"):
                historical_v58_from_live(malformed)
        decoded = M.decode_static(LIVE_STATIC)
        self.assertEqual((len(decoded["material"]), len(decoded["conventional"])), (704, 669))
        for path, kind in roles:
            self.assertEqual(decoded["material"][path], (kind, "100644", "current-native-body"))
            self.assertEqual(decoded["conventional"][path], (kind, "100644"))
            for change in ("missing", "mode", "kind"):
                bad = copy.deepcopy(static)
                if change == "missing":
                    for ledger in ("material", "conventional"):
                        bad[ledger] = [row for row in bad[ledger] if row[0] != path]
                else:
                    value = "100755" if change == "mode" else ("header" if kind == "potential-TU" else "potential-TU")
                    position = 2 if change == "mode" else 1
                    for ledger in ("material", "conventional"):
                        next(row for row in bad[ledger] if row[0] == path)[position] = value
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
        for malformed in ([], roles[::-1], roles + roles[:1], roles + [["src/foreign.cpp", "potential-TU"]]):
            bad = copy.deepcopy(static)
            bad["configuration"][key] = malformed
            with self.subTest(malformed=malformed), self.assertRaisesRegex(ValueError, "static clean portable native UI controller R0 addition"):
                M.decode_static(json.dumps(bad).encode())
        old = json.loads(REAL_STATIC)
        old["schema"] = "flitz-fs-clang-l0-material-enrollment-v59"
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(old).encode())
        relabel = copy.deepcopy(static)
        relabel["schema"] = "flitz-fs-clang-l0-material-enrollment-v58"
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(relabel).encode())

    def test_native_v59_portable_controller_dormant_graph_conservation(self):
        previous = M.compose_current_policy(*self.compose_fixture())
        current = M.compose_current_policy(*self.compose_fixture(json.loads(LIVE_STATIC)))
        roles = {"clean_product/p2_clean_native_ui_controller.hpp",
                 "clean_product/p2_clean_native_ui_controller_tests.cpp"}
        self.assertEqual(current["configured"], previous["configured"])
        self.assertEqual(current["options"], previous["options"])
        self.assertEqual({row[0] for row in current["sourceCensus"]} -
                         {row[0] for row in previous["sourceCensus"]}, roles)
        self.assertFalse(roles & {row[1] for row in current["configured"]})
        self.assertEqual(current["counts"]["material"], previous["counts"]["material"] + 2)
        self.assertEqual(current["counts"]["notConfiguredTU"], previous["counts"]["notConfiguredTU"] + 1)

    def test_native_v58_grouped_mixed1024_explicit_standalone_authority(self):
        static = json.loads(REAL_STATIC)
        key = "native_grouped_mixed1024_r2_additions"
        label = "static native grouped mixed1024 R2 addition"
        roles = M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS
        self.assertEqual(roles, [["tests/test_grouped_mixed1024_continuity_r2.cpp", "potential-TU"]])
        paths = {path for path, _ in roles}
        refused = 0
        for path, role in roles:
            for change in ("missing-role", "wrong-mode", "wrong-kind"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                elif change == "wrong-mode":
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[-1] = "100755"
                else:
                    other_kind = "potential-TU" if role == "header" else "header"
                    next(row for row in bad["material"] if row[0] == path)[1] = other_kind
                    next(row for row in bad["conventional"] if row[0] == path)[1] = other_kind
                with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                    M.decode_static(json.dumps(bad).encode())
                refused += 1
        for change in ("empty", "extra", "wrong"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"][key]
            if change == "empty":
                cfg.clear()
            elif change == "extra":
                cfg.append(["src/foreign.cpp", "potential-TU"])
            else:
                cfg[0][1] = "potential-TU" if cfg[0][1] == "header" else "header"
            with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(bad).encode())
            refused += 1
        historical_excess = self.historical_v57()
        for roster in ("material", "conventional"):
            historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
            historical_excess[roster].sort(key=lambda row: row[0])
        with self.assertRaisesRegex(ValueError, label):
            M.decode_static(json.dumps(historical_excess).encode())
        refused += 1
        unstated = copy.deepcopy(static)
        del unstated["configuration"][key]
        for roster in ("material", "conventional"):
            unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(unstated).encode())
        refused += 1
        historical_claim = copy.deepcopy(historical_excess)
        historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
        with self.assertRaisesRegex(ValueError, "static configuration authority"):
            M.decode_static(json.dumps(historical_claim).encode())
        refused += 1
        self.assertEqual(refused, 9)

    def test_clean_v54_product_operation_policy_is_not_configured(self):
        args = self.compose_fixture(self.historical_v54())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"tests/store_product_operation_policy_r0_tests.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v53()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v55_cfapi_failed_completion_is_not_configured(self):
        args = self.compose_fixture(self.historical_v55())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"tests/test_clean_cfapi_failed_completion_r0.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v54()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v56_new17_gateway_is_not_configured(self):
        args = self.compose_fixture(self.historical_v56())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp",
                                 "clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v55()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_clean_v57_gateway_entry_is_not_configured(self):
        args = self.compose_fixture(self.historical_v57())
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v56()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_native_v58_grouped_mixed1024_is_not_configured(self):
        args = self.compose_fixture()
        doc = M.compose_current_policy(*args)
        paths = {path for path, role in M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS if role == "potential-TU"}
        self.assertEqual(paths, {"tests/test_grouped_mixed1024_continuity_r2.cpp"})
        self.assertTrue(paths.isdisjoint({row[1] for row in doc["configured"]}))
        self.assertTrue(paths <= {row[0] for row in doc["sourceCensus"]})
        prior = self.historical_v57()
        self.assertEqual(prior["cmake"], json.loads(REAL_STATIC)["cmake"])
        self.assertEqual(len(prior["cmake"]), 23)
        self.assertTrue({path for path, _ in M.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS}.isdisjoint(
            {row[0] for row in prior["material"]}))

    def test_paired_native_cold_ingest_and_claim_bridge_standalone_authority(self):
        static = json.loads(REAL_STATIC)
        for key, roles, label in (
                ("clean_native_cold_ingest_additions", M.CLEAN_NATIVE_COLD_INGEST_ADDITIONS, "static clean native cold and ingestion addition"),
                ("clean_cfapi_emit_claim_bridge_additions", M.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS, "static clean Cloud Files claim bridge addition")):
            paths = {path for path, _ in roles}
            for path, role in roles:
                for change in ("missing-role", "wrong-mode", "wrong-kind"):
                    bad = copy.deepcopy(static)
                    if change == "missing-role":
                        for roster in ("material", "conventional"):
                            bad[roster] = [row for row in bad[roster] if row[0] != path]
                    elif change == "wrong-mode":
                        for roster in ("material", "conventional"):
                            next(row for row in bad[roster] if row[0] == path)[2] = "100755"
                    else:
                        other_kind = "potential-TU" if role == "header" else "header"
                        for roster in ("material", "conventional"):
                            next(row for row in bad[roster] if row[0] == path)[1] = other_kind
                    with self.subTest(path=path, change=change), self.assertRaises(ValueError):
                        M.decode_static(json.dumps(bad).encode())
            for change in ("empty", "extra", "wrong"):
                bad = copy.deepcopy(static)
                cfg = bad["configuration"][key]
                if change == "empty":
                    cfg.clear()
                elif change == "extra":
                    cfg.append(["src/foreign.cpp", "potential-TU"])
                else:
                    cfg[0][1] = "header" if cfg[0][1] == "potential-TU" else "potential-TU"
                with self.subTest(key=key, change=change), self.assertRaisesRegex(ValueError, label):
                    M.decode_static(json.dumps(bad).encode())
            historical_excess = self.historical_v27()
            for roster in ("material", "conventional"):
                historical_excess[roster] += [copy.deepcopy(row) for row in static[roster] if row[0] in paths]
                historical_excess[roster].sort(key=lambda row: row[0])
            with self.assertRaisesRegex(ValueError, label):
                M.decode_static(json.dumps(historical_excess).encode())
            unstated = copy.deepcopy(static)
            del unstated["configuration"][key]
            for roster in ("material", "conventional"):
                unstated[roster] = [row for row in unstated[roster] if row[0] not in paths]
            with self.assertRaisesRegex(ValueError, "static configuration authority"):
                M.decode_static(json.dumps(unstated).encode())
            # Neither half activates alone by relabelling a historical authority.
            historical_claim = copy.deepcopy(historical_excess)
            historical_claim["configuration"][key] = copy.deepcopy(static["configuration"][key])
            with self.assertRaisesRegex(ValueError, "static configuration authority"):
                M.decode_static(json.dumps(historical_claim).encode())

    def test_clean_generation_explicit_standalone_delta(self):
        static = self.historical_v21()
        for path, role in M.CLEAN_GENERATION_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static clean generation addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v20-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["clean_generation_additions"].clear()
            elif change == "extra":
                cfg["clean_generation_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["clean_generation_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v20"
                del cfg["clean_generation_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static clean generation addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_cfapi_p1_explicit_standalone_delta(self):
        static = self.historical_v20()
        for path, _role in M.CFAPI_P1_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static CFAPI P1 addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v19-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["cfapi_p1_additions"].clear()
            elif change == "extra":
                cfg["cfapi_p1_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["cfapi_p1_additions"][0][1] = "header"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v19"
                del cfg["cfapi_p1_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static CFAPI P1 addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_c4e_b1_explicit_standalone_delta(self):
        static = self.historical_v19()
        for path, role in M.H10_STAGE_C4E_B1_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4e B1 addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v18-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_c4e_b1_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_c4e_b1_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_c4e_b1_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v18"
                del cfg["h10_stage_c4e_b1_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4e B1 addition"):
                M.decode_static(json.dumps(bad).encode())

        for change in ("c4d-empty", "c4d-wrong", "c4d-missing-role"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "c4d-empty":
                cfg["h10_stage_c4d_additions"].clear()
            elif change == "c4d-wrong":
                cfg["h10_stage_c4d_additions"][0][1] = "potential-TU"
            else:
                path, role = M.H10_STAGE_C4D_ADDITIONS[0]
                other = "cmake" if role == "cmake" else "conventional"
                for roster in ("material", other):
                    bad[roster] = [row for row in bad[roster] if row[0] != path]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4d addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_c4e_a1_explicit_standalone_delta(self):
        static = self.historical_v18()
        for path, role in M.H10_STAGE_C4E_A1_ADDITIONS:
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", "conventional"):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad["conventional"] if row[0] == path)[2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4e A1 addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v17-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_c4e_a1_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_c4e_a1_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_c4e_a1_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v17"
                del cfg["h10_stage_c4e_a1_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4e A1 addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_h10_stage_c4d_explicit_standalone_delta(self):
        static = self.historical_v17()
        for path, role in M.H10_STAGE_C4D_ADDITIONS:
            other = "cmake" if role == "cmake" else "conventional"
            for change in ("missing-role", "wrong-mode"):
                bad = copy.deepcopy(static)
                if change == "missing-role":
                    for roster in ("material", other):
                        bad[roster] = [row for row in bad[roster] if row[0] != path]
                else:
                    next(row for row in bad["material"] if row[0] == path)[2] = "100755"
                    next(row for row in bad[other] if row[0] == path)[1 if other == "cmake" else 2] = "100755"
                with self.subTest(path=path, change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4d addition"):
                    M.decode_static(json.dumps(bad).encode())
        for change in ("missing", "extra", "wrong", "v16-claim"):
            bad = copy.deepcopy(static)
            cfg = bad["configuration"]
            if change == "missing":
                cfg["h10_stage_c4d_additions"].clear()
            elif change == "extra":
                cfg["h10_stage_c4d_additions"].append(["include/foreign.hpp", "header"])
            elif change == "wrong":
                cfg["h10_stage_c4d_additions"][0][1] = "potential-TU"
            else:
                bad["schema"] = "flitz-fs-clang-l0-material-enrollment-v16"
                del cfg["h10_stage_c4d_additions"]
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static H10 Stage C4d addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_provision_explicit_graph_delta_only(self):
        static = json.loads(REAL_STATIC)
        addition = M.PROVISION_ADDITIONS[0]
        self.assertEqual(static["configuration"]["configured_additions"], [addition])
        self.assertEqual(M.decode_static(REAL_STATIC)["material"][addition[1]],
                         ("potential-TU", "100644", "current-native-body"))
        for change in ("missing", "extra", "flags", "target", "path", "object"):
            bad = copy.deepcopy(static)
            rows = bad["configuration"]["configured_additions"]
            if change == "missing":
                rows.clear()
            elif change == "extra":
                rows.append(copy.deepcopy(rows[0]))
            elif change == "flags":
                rows[0][4].append("-Wno-everything")
            else:
                rows[0][{"target": 0, "path": 1, "object": 3}[change]] = "foreign"
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "static configured addition"):
                M.decode_static(json.dumps(bad).encode())

    def test_exact_manifest_and_excluded_unassessed(self):
        raw = self.build()
        d = json.loads(raw)
        self.assertEqual(d["head"], self.head)
        self.assertEqual(d["tree"], self.tree)
        self.assertEqual(d["counts"]["material"], 4)
        self.assertEqual(d["counts"]["conventional"], 4)
        self.assertEqual(d["counts"]["cmake"], 1)
        self.assertEqual(d["counts"]["excludedMetadataOnly"], 1)
        self.assertEqual(d["repositoryCoverage"], "UNASSESSED")
        self.assertEqual(d["material"][2][5], independent_native("blob", self.bodies["src/a.cpp"]))
        self.assertNotIn("README.md", [x[0] for x in d["material"]])
        M.verify_manifest(raw, self.static, self.commit, self.rows, self.head, self.tree, self.bodies)

    def test_ordinary_first_party_change_new_manifest_without_enrollment_edit(self):
        changed = make_fixture(b"int f(){return 2;}\n")
        raw = self.build(changed)
        self.assertNotEqual(raw, self.build())
        self.assertEqual(json.loads(raw)["staticPolicySha256"], hashlib.sha256(self.static).hexdigest())
        self.assertEqual(json.loads(raw)["head"], changed[4])
        with self.assertRaisesRegex(ValueError, "manifest recomputation"):
            M.verify_manifest(self.build(), self.static, changed[3], changed[2],
                              changed[4], changed[1], changed[0])

    def test_explicit_header_enrollment_positive(self):
        p = copy.deepcopy(self.policy)
        extra = b"#pragma once\n// new authorized header\n"
        path = "include/new.hpp"
        f = make_fixture(extra={path: ("100644", independent_native("blob", extra))})
        f[0][path] = extra
        p["material"].append([path, "header", "100644", "current-native-body"])
        p["material"].sort()
        p["conventional"].append([path, "header", "100644"])
        p["conventional"].sort()
        self.assertEqual(json.loads(self.build(f, json.dumps(p).encode()))["counts"]["material"], 5)

    def test_unenrolled_new_conventional_and_cmake_hold(self):
        for path in ("src/new.cpp", "include/new.hpp", "tools/new/CMakeLists.txt", "cmake/new.cmake"):
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, "complete conventional"):
                self.build(make_fixture(extra={path: ("100644", independent_native("blob", b"x"))}))

    def test_missing_role_and_mode_hold(self):
        for f in (make_fixture(missing=("src/a.cpp",)),
                  make_fixture(modes={"src/a.cpp": "100755"}),
                  make_fixture(modes={"include/a.hpp": "120000"})):
            with self.assertRaisesRegex(ValueError, "complete conventional"):
                self.build(f)

    def test_nonmaterial_unrelated_doc_metadata_not_body_claim(self):
        f = make_fixture(extra={"docs/readme.txt": ("100644", independent_native("blob", b"doc"))})
        d = json.loads(self.build(f))
        self.assertEqual(d["counts"]["material"], 4)
        self.assertNotIn("docs/readme.txt", [r[0] for r in d["material"]])

    def test_unapproved_body_cannot_enter_stage(self):
        self.bodies["docs/readme.txt"] = b"unexpected"
        with self.assertRaisesRegex(ValueError, "selected body closure"):
            self.build()

    def test_missing_body_and_mutating_bytes(self):
        old = self.bodies.pop("src/a.cpp")
        with self.assertRaisesRegex(ValueError, "selected body closure"):
            self.build()
        self.bodies["src/a.cpp"] = old + b"drift"
        with self.assertRaisesRegex(ValueError, "native body identity"):
            self.build()

    def test_native_valid_vendor_change_still_held(self):
        new = b"different supplier body\n"
        f = make_fixture(extra={"third_party/vendor.h": ("100644", independent_native("blob", new))})
        f[0]["third_party/vendor.h"] = new
        with self.assertRaisesRegex(ValueError, "fixed body lock"):
            self.build(f)

    def test_excluded_native_change_held(self):
        f = make_fixture(extra={"tools/dev.cpp": ("100644", independent_native("blob", b"changed"))})
        with self.assertRaisesRegex(ValueError, "excluded role native lock"):
            self.build(f)

    def test_wrong_commit_and_root(self):
        with self.assertRaisesRegex(ValueError, "native commit identity"):
            M.verify_native_commit(self.commit, "0" * 40, self.tree)
        with self.assertRaisesRegex(ValueError, "native commit root"):
            M.verify_native_commit(self.commit, self.head, "0" * 40)
        with self.assertRaisesRegex(ValueError, "native subtree identity"):
            M.parse_native_tree(self.rows, "0" * 40)

    def test_tree_duplicate_or_missing_observed_directory(self):
        first = self.rows.split(b"\0", 1)[0] + b"\0"
        with self.assertRaisesRegex(ValueError, "duplicate path"):
            M.parse_native_tree(self.rows + first, self.tree)
        filtered = b"\0".join(r for r in self.rows.split(b"\0")
                               if not (r.startswith(b"040000 ") and r.endswith(b"\tsrc")))
        with self.assertRaisesRegex(ValueError, "directory closure"):
            M.parse_native_tree(filtered, self.tree)

    def test_tree_bad_path_type_and_bad_termination(self):
        for row in (b"100644 commit " + b"1" * 40 + b"\tbad\0",
                    b"100644 blob " + b"1" * 40 + b"\tfoo/../x\0",
                    b"100644 blob " + b"1" * 40 + b"\tx\xff\0"):
            with self.assertRaises(ValueError):
                M.parse_native_tree(self.rows + row, self.tree)
        with self.assertRaisesRegex(ValueError, "tree extent"):
            M.parse_native_tree(self.rows[:-1], self.tree)

    def test_exact_directory_sort_sentinel(self):
        files = {"a/x": ("100644", "1" * 40), "a.txt": ("100644", "2" * 40)}
        tree, rows = independent_tree(files)
        self.assertEqual(M.parse_native_tree(rows, tree)["a/x"][2], "1" * 40)

    def test_duplicate_static_json_key_and_unknown_schema_field(self):
        with self.assertRaisesRegex(ValueError, "duplicate JSON key"):
            self.build(static=b'{"schema":"a","schema":"b"}')
        p = copy.deepcopy(self.policy)
        p["new"] = True
        with self.assertRaisesRegex(ValueError, "static policy shape"):
            self.build(static=json.dumps(p).encode())

    def test_static_authority_missing_and_unsupported_role(self):
        p = copy.deepcopy(self.policy)
        p["excluded"] = []
        with self.assertRaisesRegex(ValueError, "static census conservation"):
            self.build(static=json.dumps(p).encode())
        p = copy.deepcopy(self.policy)
        p["material"][0][3] = "unknown"
        with self.assertRaisesRegex(ValueError, "static material authority"):
            self.build(static=json.dumps(p).encode())

    def test_closed_schema_all_reviewed_authorities(self):
        latest, fixtures = closed_schema_fixtures(REAL_STATIC)
        self.assertEqual(len(fixtures), 57)
        self.assertEqual(len({schema for schema, _keys, _prior in fixtures}), 57)
        self.assertEqual(sum(len(keys) for _schema, keys, _prior in fixtures), 1836)
        self.assertEqual(sum(64 - len(keys) for _schema, keys, _prior in fixtures), 1812)
        for schema, keys, prior in fixtures:
            with self.subTest(schema=schema):
                decoded = M.decode_static(json.dumps(prior, sort_keys=True).encode())
                self.assertEqual(set(decoded["configuration"]), _SCHEMA_PIN_NAMES | set(keys))
                self.assertEqual(decoded["configuration"], prior["configuration"])
                self.assertEqual(decoded["material"],
                                 {row[0]: tuple(row[1:]) for row in prior["material"]})
                self.assertEqual(decoded["conventional"],
                                 {row[0]: tuple(row[1:]) for row in prior["conventional"]})
                self.assertEqual(decoded["cmake"], {row[0]: row[1] for row in prior["cmake"]})
                self.assertEqual(decoded["excluded"],
                                 {row[0]: tuple(row[1:]) for row in prior["excluded"]})
                self.assertEqual(decoded["fixed"],
                                 {row[0]: tuple(row[1:]) for row in prior["fixed"]})
        self.assertEqual(fixtures[-1][2], latest)
        self.assertTrue({"h10_stage_c4d_additions", "h10_stage_c4e_a1_additions",
                         "h10_stage_c4e_b1_additions", "cfapi_p1_additions",
                         "clean_generation_additions", "clean_recovery_additions",
                         "clean_cfapi_range_additions", "clean_cold_reopen_additions",
                         "clean_cold_ticket_additions", "clean_native_transport_additions",
                         "clean_native_vault_additions", "clean_cfapi_request_ledger_additions",
                         "store_feature_policy_additions", "clean_cfapi_emit_additions", "clean_persistent_vault_authority_additions",
                         "clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions",
                         "clean_local_capacity_additions", "clean_native_persistent_vault_additions",
                         "clean_native_writeback_metadata_additions", "clean_dirty_writeback_journal_additions", "clean_product_seed_additions", "clean_bounded_compression_research_additions", "clean_committed_readonly_snapshot_additions", "clean_native_snapshot_regression_additions", "clean_native_cancel_model_additions", "clean_native_snapshot_combined_additions", "clean_store_provider_owner_additions", "clean_native_caller_token_metadata_additions", "clean_product_windows_cli_additions", "clean_native_cancel_fixture_additions", "clean_product_p1_runtime_models_additions", "clean_common_cpu_block_additions", "clean_fs_fixed16_grouping_additions", "clean_product_p1_ready_go_test_additions", "clean_product_p1_parent_capture_compile_additions", "clean_product_p1_clean_file_ui_fixture_additions", "clean_product_p1_clean_file_ui_receipt_bridge_additions", "clean_fs_fixed16_cow_reuse_additions", "clean_product_p1_borrow_no_child_additions", "clean_product_p1_file_confirmation_additions", "clean_product_p1_fake_publication_models_additions", "clean_product_p1_cfapi_local_projection_r0_additions", "clean_common_cpu_paid_record_lane_v1_additions", "clean_store_entitlement_adapter_r0_additions",
                         "clean_store_product_operation_policy_r0_additions", "clean_cfapi_failed_completion_r0_additions", "clean_product_p1_ready_go_fixture17_gateway_r0_additions", "clean_product_p1_ready_go_gateway_entry_r0_additions", "native_grouped_mixed1024_r2_additions"} <= set(latest["configuration"]))

    def test_closed_schema_exact_positive_and_refusal_matrix(self):
        latest, fixtures = closed_schema_fixtures(REAL_STATIC)
        observed = {}
        for case, malformed, expected in closed_schema_refusals(latest, fixtures):
            with self.subTest(case=case):
                observed[case[1]] = observed.get(case[1], 0) + 1
                with self.assertRaises(ValueError) as failure:
                    M.decode_static(json.dumps(malformed, sort_keys=True).encode())
                self.assertEqual(str(failure.exception), expected)
        self.assertEqual(observed, {"missing-active": 1836, "wrong-type": 1836,
                                    "empty": 1836, "duplicate": 1836, "inactive-extra": 1812,
                                    "missing-pin": 171, "unknown-extra": 57,
                                    "relabel-current": 56, "schema-value": 248})

    def test_material_extent_limits(self):
        self.bodies["src/a.cpp"] = b""
        with self.assertRaisesRegex(ValueError, "selected body extent"):
            self.build()

    def test_stale_or_tampered_manifest_refused(self):
        with self.assertRaisesRegex(ValueError, "manifest recomputation"):
            M.verify_manifest(self.build() + b"\n", self.static, self.commit, self.rows,
                              self.head, self.tree, self.bodies)


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit("exact candidate, static enrollment and historical reference paths required")
    REAL_REFERENCE = Path(sys.argv.pop()).read_bytes()
    if len(REAL_REFERENCE) != 166483 or hashlib.sha256(REAL_REFERENCE).hexdigest() != (
            "d9230cab8b266e14527cdfff834a12f35111d67600b41ac394e8748ee86455d2"):
        raise SystemExit("historical reference exact pin")
    V62_STATIC = Path(sys.argv.pop()).read_bytes()
    V61_STATIC = historical_v61_from_live(V62_STATIC)
    CURRENT_STATIC = historical_v60_from_live(V61_STATIC)
    LIVE_STATIC = historical_v59_from_live(CURRENT_STATIC)
    REAL_STATIC = historical_v58_from_live(LIVE_STATIC)
    p = Path(sys.argv.pop())
    spec = importlib.util.spec_from_file_location("material_candidate", p)
    if spec is None or spec.loader is None:
        raise SystemExit("exact candidate import unavailable")
    M = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(M)
    unittest.main(verbosity=2)
