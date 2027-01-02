"""Pure exact native Git source enrollment and manifest construction, FS L0 v2.

No subprocess, filesystem, network, compiler or source execution. Caller separately
qualifies actual immutable checkout, held file reads, and profile/event authority.
"""
from __future__ import annotations

import hashlib
import json
import re
from pathlib import PurePosixPath

MIB = 1024 * 1024
TREE_LIMIT = 4 * MIB
ROW_LIMIT = 8192
COMMIT_LIMIT = MIB
ROLE_LIMIT = 16 * MIB
MATERIAL_LIMIT = 32 * MIB
SHA1 = re.compile(r"[0-9a-f]{40}\Z")
SHA256 = re.compile(r"[0-9a-f]{64}\Z")
ENROLLED_PATH = re.compile(r"[A-Za-z0-9._+-]+(?:/[A-Za-z0-9._+-]+)*\Z")
NATIVE_ROW = re.compile(
    rb"(040000|100644|100755|120000|160000) (tree|blob|commit) ([a-f0-9]{40})"
)
REGULAR = frozenset(("100644", "100755"))
TU = frozenset((".c", ".cc", ".cpp", ".cxx", ".c++", ".cu", ".hip"))
HEADER = frozenset((".h", ".hh", ".hpp", ".hxx", ".h++", ".cuh"))
MODE_KIND = {"040000": "tree", "100644": "blob", "100755": "blob",
             "120000": "blob", "160000": "commit"}


def need(ok: bool, why: str) -> None:
    if not ok:
        raise ValueError(why)


def oid(value: str) -> bool:
    return type(value) is str and SHA1.fullmatch(value) is not None


def strong(value: str) -> bool:
    return type(value) is str and SHA256.fullmatch(value) is not None


def digest(raw: bytes) -> str:
    need(type(raw) is bytes, "raw body")
    return hashlib.sha256(raw).hexdigest()


def native(role: str, raw: bytes) -> str:
    need(role in ("blob", "tree", "commit") and type(raw) is bytes, "native role")
    return hashlib.sha1(role.encode("ascii") + b" " + str(len(raw)).encode("ascii")
                        + b"\0" + raw, usedforsecurity=False).hexdigest()


def enrolled_path(path: str) -> str:
    need(type(path) is str and 0 < len(path) <= 1024
         and ENROLLED_PATH.fullmatch(path) is not None
         and all(part not in ("", ".", "..") for part in path.split("/")),
         "enrolled path grammar")
    return path


def raw_path(body: bytes) -> str:
    need(type(body) is bytes and 0 < len(body) <= 4096, "tree path extent")
    try:
        path = body.decode("utf-8", "strict")
    except UnicodeError as error:
        raise ValueError("tree path encoding") from error
    need(not any(ord(ch) < 32 or ord(ch) == 127 for ch in path)
         and all(part not in ("", ".", "..") for part in path.split("/")),
         "tree path grammar")
    need(path.encode("utf-8") == body, "tree path roundtrip")
    return path


def kinds(path: str) -> tuple[str | None, bool]:
    leaf = PurePosixPath(path)
    ext = leaf.suffix.lower()
    conventional = "potential-TU" if ext in TU else "header" if ext in HEADER else None
    return conventional, leaf.name.lower() == "cmakelists.txt" or ext == ".cmake"


def canonical_tree(children: list[tuple[bytes, str, str]]) -> str:
    """Canonical native tree serialization, including directory sort sentinel."""
    need(type(children) is list and len(children) <= ROW_LIMIT, "tree child roster")
    names = set()
    rows = []
    for name, mode, native_id in children:
        need(type(name) is bytes and name and b"/" not in name
             and b"\0" not in name and name not in names and mode in MODE_KIND
             and oid(native_id), "tree child geometry")
        names.add(name)
        sort_name = name + (b"/" if mode == "040000" else b"")
        raw = mode.lstrip("0").encode("ascii") + b" " + name + b"\0" + bytes.fromhex(native_id)
        rows.append((sort_name, raw))
    raw = b"".join(row for _, row in sorted(rows))
    return native("tree", raw)


def verify_native_commit(raw: bytes, head: str, tree: str) -> None:
    """Bind the byte exact commit to expected native HEAD/root (not author authority)."""
    need(oid(head) and oid(tree) and type(raw) is bytes
         and 0 < len(raw) <= COMMIT_LIMIT and native("commit", raw) == head,
         "native commit identity")
    header, sep, _ = raw.partition(b"\n\n")
    lines = header.split(b"\n")
    root = b"tree " + tree.encode("ascii")
    need(sep and len(lines) >= 3 and lines[0] == root
         and sum(line.startswith(b"tree ") for line in lines) == 1,
         "native commit root")


def parse_native_tree(raw: bytes, tree: str) -> dict[str, tuple[str, str, str]]:
    """Validate complete recursive ls-tree -r -t -z --full-tree native roster."""
    need(oid(tree) and type(raw) is bytes and 0 < len(raw) <= TREE_LIMIT
         and raw.endswith(b"\0"), "native tree extent")
    rows = raw[:-1].split(b"\0")
    need(0 < len(rows) <= ROW_LIMIT, "native tree roster")
    files: dict[str, tuple[str, str, str]] = {}
    children: dict[str, list[tuple[bytes, str, str]]] = {"": []}
    for record in rows:
        meta, sep, body = record.partition(b"\t")
        m = NATIVE_ROW.fullmatch(meta)
        need(bool(sep and m), "native tree row")
        mode, role, native_id = (x.decode("ascii") for x in m.groups())
        need(MODE_KIND[mode] == role, "native mode/type")
        path = raw_path(body)
        need(path not in files, "native duplicate path")
        files[path] = (mode, role, native_id)
        parent, _, name = path.rpartition("/")
        children.setdefault(parent, []).append((name.encode("utf-8"), mode, native_id))
        if role == "tree":
            children.setdefault(path, [])
    # Every explicit directory and every parent must have exactly one native
    # row. An omitted directory cannot be reconstructed by path inference.
    need(set(children) == {""} | {p for p, r in files.items() if r[1] == "tree"},
         "native directory closure")
    for parent, items in children.items():
        expected = tree if not parent else files[parent][2]
        need(canonical_tree(items) == expected, "native subtree identity")
    return files


def _exact_shape(value: object, fields: set[str], why: str) -> dict:
    need(type(value) is dict and set(value) == fields, why)
    return value


# Each reviewed literal activates its exact further configuration authority.
# V22, V23 and V28 each have two inseparable additions; V24 and V29 have three. No inferred version or independent suffix lists.
_STATIC_SCHEMA_ADDITIONS = (
    ("flitz-fs-clang-l0-material-enrollment-v2", None),
    ("flitz-fs-clang-l0-material-enrollment-v3", "configured_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v4", "header_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v5", "standalone_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v6", "worker_transport_header_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v7", "aead_structural_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v8", "bridge_header_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v9", "h10_stage_a_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v10", "h10_stage_b1_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v11", "h10_stage_b2_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v12", "h10_stage_c1_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v13", "h10_stage_c2_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v14", "h10_stage_c3_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v15", "h10_stage_c4b_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v16", "h10_stage_c4c_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v17", "h10_stage_c4d_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v18", "h10_stage_c4e_a1_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v19", "h10_stage_c4e_b1_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v20", "cfapi_p1_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v21", "clean_generation_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v22", ("clean_recovery_additions", "clean_cfapi_range_additions")),
    ("flitz-fs-clang-l0-material-enrollment-v23", ("clean_cold_reopen_additions", "clean_cold_ticket_additions")),
    ("flitz-fs-clang-l0-material-enrollment-v24", ("clean_native_transport_additions", "clean_native_vault_additions", "clean_cfapi_request_ledger_additions")),
    ("flitz-fs-clang-l0-material-enrollment-v25", "store_feature_policy_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v26", "clean_cfapi_emit_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v27", "clean_persistent_vault_authority_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v28", ("clean_native_cold_ingest_additions", "clean_cfapi_emit_claim_bridge_additions")),
    ("flitz-fs-clang-l0-material-enrollment-v29", ("clean_local_capacity_additions", "clean_native_persistent_vault_additions", "clean_native_writeback_metadata_additions")),
    ("flitz-fs-clang-l0-material-enrollment-v30", "clean_dirty_writeback_journal_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v31", "clean_product_seed_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v32", "clean_bounded_compression_research_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v33", "clean_committed_readonly_snapshot_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v34", "clean_native_snapshot_regression_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v35", "clean_native_cancel_model_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v36", "clean_native_snapshot_combined_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v37", "clean_store_provider_owner_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v38", "clean_native_caller_token_metadata_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v39", "clean_product_windows_cli_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v40", "clean_native_cancel_fixture_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v41", "clean_product_p1_runtime_models_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v42", "clean_common_cpu_block_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v43", "clean_fs_fixed16_grouping_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v44", "clean_product_p1_ready_go_test_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v45", "clean_product_p1_parent_capture_compile_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v46", "clean_product_p1_clean_file_ui_fixture_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v47", "clean_product_p1_clean_file_ui_receipt_bridge_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v48", "clean_fs_fixed16_cow_reuse_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v49", "clean_product_p1_borrow_no_child_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v50", "clean_product_p1_file_confirmation_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v51", "clean_product_p1_fake_publication_models_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v52", "clean_product_p1_cfapi_local_projection_r0_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v53", ("clean_common_cpu_paid_record_lane_v1_additions", "clean_store_entitlement_adapter_r0_additions")),
    ("flitz-fs-clang-l0-material-enrollment-v54", "clean_store_product_operation_policy_r0_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v55", "clean_cfapi_failed_completion_r0_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v56", "clean_product_p1_ready_go_fixture17_gateway_r0_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v57", "clean_product_p1_ready_go_gateway_entry_r0_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v58", "native_grouped_mixed1024_r2_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v59", "clean_product_p2_native_ui_controller_r0_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v60", "clean_portable_qa17_coverage_r0_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v61", "clean_cfapi_detach_evidence_r0a_additions"),
    ("flitz-fs-clang-l0-material-enrollment-v62", "clean_cfapi_directory_path_plan_r0_additions"),
)


def _static_schema_authority(schema: object) -> frozenset[str] | None:
    if type(schema) is not str:
        return None
    active = frozenset()
    for name, addition in _STATIC_SCHEMA_ADDITIONS:
        if addition is not None:
            active = active | frozenset(addition if type(addition) is tuple else (addition,))
        if schema == name:
            return active
    return None


def validate_static(doc: dict) -> dict:
    """Return exact reviewed static rosters; body hashes are not current authority."""
    _exact_shape(doc, {"schema", "material", "conventional", "cmake",
                       "excluded", "fixed", "configuration"}, "static policy shape")
    authority = _static_schema_authority(doc["schema"])
    need(authority is not None
         and all(type(doc[k]) is list for k in ("material", "conventional", "cmake",
                                                 "excluded", "fixed")),
         "static policy schema")
    material = {}
    for row in doc["material"]:
        need(type(row) is list and len(row) == 4, "static material row")
        path, kind, mode, rule = row
        enrolled_path(path)
        need(path not in material and type(mode) is str and mode in REGULAR
             and type(kind) is str and kind in ("potential-TU", "header", "cmake", "explicit-material")
             and type(rule) is str and rule in ("current-native-body", "fixed-body"), "static material authority")
        conventional, cmake = kinds(path)
        actual_kind = conventional or ("cmake" if cmake else "explicit-material")
        need(kind == actual_kind, "static material kind")
        material[path] = (kind, mode, rule)
    need(0 < len(material) <= 1024 and list(material) == sorted(material), "static material order")
    conventional = {}
    for row in doc["conventional"]:
        need(type(row) is list and len(row) == 3, "static conventional row")
        path, kind, mode = row
        enrolled_path(path)
        need(path not in conventional and kinds(path)[0] == kind
             and kind in ("potential-TU", "header") and type(mode) is str and mode in REGULAR,
             "static conventional authority")
        conventional[path] = (kind, mode)
    cmake = {}
    for row in doc["cmake"]:
        need(type(row) is list and len(row) == 2, "static CMake row")
        path, mode = row
        enrolled_path(path)
        need(path not in cmake and kinds(path)[1] and type(mode) is str and mode in REGULAR, "static CMake authority")
        cmake[path] = mode
    need(list(conventional) == sorted(conventional) and list(cmake) == sorted(cmake),
         "static census order")
    excluded = {}
    for row in doc["excluded"]:
        need(type(row) is list and len(row) == 4, "static excluded row")
        path, kind, mode, native_id = row
        enrolled_path(path)
        need(path not in excluded and path not in material and type(mode) is str and mode in REGULAR and oid(native_id)
             and (conventional.get(path) == (kind, mode)
                  or (kind == "cmake" and cmake.get(path) == mode)),
             "static excluded authority")
        excluded[path] = (kind, mode, native_id)
    need(list(excluded) == sorted(excluded)
         and set(excluded) == (set(conventional) | set(cmake)) - set(material)
         and all(conventional.get(p) == (k, m) for p, (k, m, _) in material.items()
                 if k in ("potential-TU", "header"))
         and all(cmake.get(p) == m for p, (k, m, _) in material.items() if k == "cmake"),
         "static census conservation")
    fixed = {}
    for row in doc["fixed"]:
        need(type(row) is list and len(row) == 4, "static fixed row")
        path, size, sha, native_id = row
        enrolled_path(path)
        need(path not in fixed and path in material and material[path][2] == "fixed-body"
             and type(size) is int and 0 < size <= ROLE_LIMIT and strong(sha) and oid(native_id),
             "static fixed authority")
        fixed[path] = (size, sha, native_id)
    need(list(fixed) == sorted(fixed)
         and set(fixed) == {p for p, r in material.items() if r[2] == "fixed-body"},
         "static fixed closure")
    pin_names = {"reference_sha256", "options_sha256", "selection_sha256"}
    provision = "configured_additions" in authority
    h8_header = "header_additions" in authority
    standalone = "standalone_additions" in authority
    worker_header = "worker_transport_header_additions" in authority
    aead = "aead_structural_additions" in authority
    bridge = "bridge_header_additions" in authority
    h10 = "h10_stage_a_additions" in authority
    h10b = "h10_stage_b1_additions" in authority
    h10b2 = "h10_stage_b2_additions" in authority
    h10c1 = "h10_stage_c1_additions" in authority
    h10c2 = "h10_stage_c2_additions" in authority
    h10c3 = "h10_stage_c3_additions" in authority
    h10c4b = "h10_stage_c4b_additions" in authority
    h10c4c = "h10_stage_c4c_additions" in authority
    h10c4d = "h10_stage_c4d_additions" in authority
    h10c4e_a1 = "h10_stage_c4e_a1_additions" in authority
    h10c4e_b1 = "h10_stage_c4e_b1_additions" in authority
    cfapi_p1 = "cfapi_p1_additions" in authority
    clean_generation = "clean_generation_additions" in authority
    clean_recovery = "clean_recovery_additions" in authority
    clean_cfapi_range = "clean_cfapi_range_additions" in authority
    need(clean_recovery == clean_cfapi_range, "static paired clean V22 authority")
    clean_cold_reopen = "clean_cold_reopen_additions" in authority
    clean_cold_ticket = "clean_cold_ticket_additions" in authority
    need(clean_cold_reopen == clean_cold_ticket, "static paired clean V23 authority")
    clean_native_transport = "clean_native_transport_additions" in authority
    clean_native_vault = "clean_native_vault_additions" in authority
    clean_cfapi_request_ledger = "clean_cfapi_request_ledger_additions" in authority
    need(clean_native_transport == clean_native_vault == clean_cfapi_request_ledger, "static combined clean V24 authority")
    store_feature_policy = "store_feature_policy_additions" in authority
    clean_cfapi_emit = "clean_cfapi_emit_additions" in authority
    clean_persistent_vault_authority = "clean_persistent_vault_authority_additions" in authority
    clean_native_cold_ingest = "clean_native_cold_ingest_additions" in authority
    clean_cfapi_emit_claim_bridge = "clean_cfapi_emit_claim_bridge_additions" in authority
    need(clean_native_cold_ingest == clean_cfapi_emit_claim_bridge, "static paired clean V28 authority")
    clean_local_capacity = "clean_local_capacity_additions" in authority
    clean_native_persistent_vault = "clean_native_persistent_vault_additions" in authority
    clean_native_writeback_metadata = "clean_native_writeback_metadata_additions" in authority
    need(clean_local_capacity == clean_native_persistent_vault == clean_native_writeback_metadata, "static combined clean V29 authority")
    clean_dirty_writeback_journal = "clean_dirty_writeback_journal_additions" in authority
    need(not clean_dirty_writeback_journal or clean_local_capacity, "static clean dirty writeback journal predecessor")
    clean_product_seed = "clean_product_seed_additions" in authority
    need(not clean_product_seed or clean_dirty_writeback_journal, "static clean product seed predecessor")
    clean_bounded_compression_research = "clean_bounded_compression_research_additions" in authority
    need(not clean_bounded_compression_research or clean_product_seed, "static clean bounded compression research predecessor")
    clean_committed_readonly_snapshot = "clean_committed_readonly_snapshot_additions" in authority
    need(not clean_committed_readonly_snapshot or clean_bounded_compression_research, "static clean committed read-only snapshot predecessor")
    clean_native_snapshot_regression = "clean_native_snapshot_regression_additions" in authority
    need(not clean_native_snapshot_regression or clean_committed_readonly_snapshot, "static clean native snapshot regression predecessor")
    clean_native_cancel_model = "clean_native_cancel_model_additions" in authority
    need(not clean_native_cancel_model or clean_native_snapshot_regression, "static clean native cancel model predecessor")
    clean_native_snapshot_combined = "clean_native_snapshot_combined_additions" in authority
    need(not clean_native_snapshot_combined or clean_native_cancel_model, "static clean native snapshot combined predecessor")
    clean_store_provider_owner = "clean_store_provider_owner_additions" in authority
    need(not clean_store_provider_owner or clean_native_snapshot_combined, "static clean store provider owner predecessor")
    clean_native_caller_token_metadata = "clean_native_caller_token_metadata_additions" in authority
    need(not clean_native_caller_token_metadata or clean_store_provider_owner, "static clean native caller token metadata predecessor")
    clean_product_windows_cli = "clean_product_windows_cli_additions" in authority
    need(not clean_product_windows_cli or clean_native_caller_token_metadata, "static clean product Windows CLI predecessor")
    clean_native_cancel_fixture = "clean_native_cancel_fixture_additions" in authority
    need(not clean_native_cancel_fixture or clean_product_windows_cli, "static clean native cancel fixture predecessor")
    clean_product_p1_runtime_models = "clean_product_p1_runtime_models_additions" in authority
    need(not clean_product_p1_runtime_models or clean_native_cancel_fixture, "static clean product P1 runtime model predecessor")
    clean_common_cpu_block = "clean_common_cpu_block_additions" in authority
    need(not clean_common_cpu_block or clean_product_p1_runtime_models, "static clean common CPU block predecessor")
    clean_fs_fixed16_grouping = "clean_fs_fixed16_grouping_additions" in authority
    need(not clean_fs_fixed16_grouping or clean_common_cpu_block, "static clean FS fixed16 grouping predecessor")
    clean_product_p1_ready_go_test = "clean_product_p1_ready_go_test_additions" in authority
    need(not clean_product_p1_ready_go_test or clean_fs_fixed16_grouping, "static clean product P1 READY/GO test predecessor")
    clean_product_p1_parent_capture_compile = "clean_product_p1_parent_capture_compile_additions" in authority
    need(not clean_product_p1_parent_capture_compile or clean_product_p1_ready_go_test, "static clean product P1 parent/capture compile predecessor")
    clean_product_p1_clean_file_ui_fixture = "clean_product_p1_clean_file_ui_fixture_additions" in authority
    need(not clean_product_p1_clean_file_ui_fixture or clean_product_p1_parent_capture_compile, "static clean product P1 clean-file UI fixture predecessor")
    clean_product_p1_clean_file_ui_receipt_bridge = "clean_product_p1_clean_file_ui_receipt_bridge_additions" in authority
    need(not clean_product_p1_clean_file_ui_receipt_bridge or clean_product_p1_clean_file_ui_fixture, "static clean product P1 clean-file UI receipt bridge predecessor")
    clean_fs_fixed16_cow_reuse = "clean_fs_fixed16_cow_reuse_additions" in authority
    need(not clean_fs_fixed16_cow_reuse or (clean_product_p1_clean_file_ui_receipt_bridge and clean_fs_fixed16_grouping), "static clean FS fixed16 COW reuse predecessor")
    clean_product_p1_borrow_no_child = "clean_product_p1_borrow_no_child_additions" in authority
    need(not clean_product_p1_borrow_no_child or (clean_fs_fixed16_cow_reuse and clean_product_p1_parent_capture_compile), "static clean product P1 borrow-aware no-child predecessor")
    clean_product_p1_file_confirmation = "clean_product_p1_file_confirmation_additions" in authority
    need(not clean_product_p1_file_confirmation or (clean_product_p1_borrow_no_child and clean_product_p1_clean_file_ui_receipt_bridge), "static clean product P1 independent file confirmation predecessor")
    clean_product_p1_fake_publication_models = "clean_product_p1_fake_publication_models_additions" in authority
    need(not clean_product_p1_fake_publication_models or clean_product_p1_file_confirmation, "static clean product P1 fake publication models predecessor")
    clean_product_p1_cfapi_local_projection_r0 = "clean_product_p1_cfapi_local_projection_r0_additions" in authority
    need(not clean_product_p1_cfapi_local_projection_r0 or clean_product_p1_fake_publication_models, "static clean product P1 CFAPI local projection R0 predecessor")
    clean_common_cpu_paid_record_lane_v1 = "clean_common_cpu_paid_record_lane_v1_additions" in authority
    clean_store_entitlement_adapter_r0 = "clean_store_entitlement_adapter_r0_additions" in authority
    need(clean_common_cpu_paid_record_lane_v1 == clean_store_entitlement_adapter_r0, "static V53 paired current authority")
    need(not clean_common_cpu_paid_record_lane_v1 or (clean_product_p1_cfapi_local_projection_r0 and clean_common_cpu_block), "static clean common CPU paid record lane V1 addition predecessor")
    need(not clean_store_entitlement_adapter_r0 or (clean_product_p1_cfapi_local_projection_r0 and clean_store_provider_owner), "static clean Store entitlement adapter R0 addition predecessor")
    clean_store_product_operation_policy_r0 = "clean_store_product_operation_policy_r0_additions" in authority
    need(not clean_store_product_operation_policy_r0 or clean_store_entitlement_adapter_r0,
         "static clean Store product operation policy R0 addition predecessor")
    clean_cfapi_failed_completion_r0 = "clean_cfapi_failed_completion_r0_additions" in authority
    need(not clean_cfapi_failed_completion_r0 or (clean_store_product_operation_policy_r0 and clean_cfapi_emit_claim_bridge),
         "static clean CFAPI failed completion R0 addition predecessor")
    clean_product_p1_ready_go_fixture17_gateway_r0 = "clean_product_p1_ready_go_fixture17_gateway_r0_additions" in authority
    need(not clean_product_p1_ready_go_fixture17_gateway_r0 or (clean_cfapi_failed_completion_r0 and clean_product_p1_borrow_no_child),
         "static clean product P1 distinct new17 fixture gateway R0 addition predecessor")
    clean_product_p1_ready_go_gateway_entry_r0 = "clean_product_p1_ready_go_gateway_entry_r0_additions" in authority
    need(not clean_product_p1_ready_go_gateway_entry_r0 or clean_product_p1_ready_go_fixture17_gateway_r0,
         "static clean product P1 test-only gateway entry R0 addition predecessor")
    native_grouped_mixed1024_r2 = "native_grouped_mixed1024_r2_additions" in authority
    need(not native_grouped_mixed1024_r2 or clean_product_p1_ready_go_gateway_entry_r0,
         "static native grouped mixed1024 R2 addition predecessor")
    clean_product_p2_native_ui_controller_r0 = "clean_product_p2_native_ui_controller_r0_additions" in authority
    need(not clean_product_p2_native_ui_controller_r0 or native_grouped_mixed1024_r2,
         "static clean portable native UI controller R0 addition predecessor")
    clean_portable_qa17_coverage_r0 = "clean_portable_qa17_coverage_r0_additions" in authority
    need(not clean_portable_qa17_coverage_r0 or clean_product_p2_native_ui_controller_r0,
         "static clean portable QA17 CMake addition predecessor")
    clean_cfapi_detach_evidence_r0a = "clean_cfapi_detach_evidence_r0a_additions" in authority
    need(not clean_cfapi_detach_evidence_r0a or clean_portable_qa17_coverage_r0,
         "static portable CFAPI detach evidence addition predecessor")
    clean_cfapi_directory_path_plan_r0 = "clean_cfapi_directory_path_plan_r0_additions" in authority
    need(not clean_cfapi_directory_path_plan_r0 or clean_cfapi_detach_evidence_r0a,
         "static portable CFAPI directory path addition predecessor")
    cfg = _exact_shape(doc["configuration"], pin_names | authority,
                       "static configuration authority")
    need(all(strong(cfg[k]) for k in pin_names), "static configuration pins")
    if provision:
        need(cfg["configured_additions"] == PROVISION_ADDITIONS
             and material.get(PROVISION_ADDITIONS[0][1]) == ("potential-TU", "100644", "current-native-body")
             and conventional.get(PROVISION_ADDITIONS[0][1]) == ("potential-TU", "100644"),
             "static configured addition")
    if h8_header:
        need(cfg["header_additions"] == H8_HEADER_ADDITIONS
             and material.get(H8_HEADER_ADDITIONS[0]) == ("header", "100644", "current-native-body")
             and conventional.get(H8_HEADER_ADDITIONS[0]) == ("header", "100644"),
             "static header addition")
    else:
        need(not any(path in material or path in conventional for path in H8_HEADER_ADDITIONS),
             "static header addition")
    if standalone:
        need(cfg["standalone_additions"] == STANDALONE_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in STANDALONE_ADDITIONS),
             "static standalone addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in STANDALONE_ADDITIONS), "static standalone addition")
    if worker_header:
        need(cfg["worker_transport_header_additions"] == H9B_HEADER_ADDITIONS
             and material.get(H9B_HEADER_ADDITIONS[0]) == ("header", "100644", "current-native-body")
             and conventional.get(H9B_HEADER_ADDITIONS[0]) == ("header", "100644"),
             "static worker transport header addition")
    else:
        need(not any(path in material or path in conventional for path in H9B_HEADER_ADDITIONS),
             "static worker transport header addition")
    if aead:
        need(cfg["aead_structural_additions"] == AEAD_STRUCTURAL_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in AEAD_STRUCTURAL_ADDITIONS),
             "static AEAD structural addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in AEAD_STRUCTURAL_ADDITIONS), "static AEAD structural addition")
    if bridge:
        need(cfg["bridge_header_additions"] == BRIDGE_HEADER_ADDITIONS
             and material.get(BRIDGE_HEADER_ADDITIONS[0]) == ("header", "100644", "current-native-body")
             and conventional.get(BRIDGE_HEADER_ADDITIONS[0]) == ("header", "100644"),
             "static bridge header addition")
    else:
        need(not any(path in material or path in conventional for path in BRIDGE_HEADER_ADDITIONS),
             "static bridge header addition")
    if h10:
        need(cfg["h10_stage_a_additions"] == H10_STAGE_A_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in H10_STAGE_A_ADDITIONS),
             "static H10 Stage A addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_A_ADDITIONS), "static H10 Stage A addition")
    if h10b:
        need(cfg["h10_stage_b1_additions"] == H10_STAGE_B1_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in H10_STAGE_B1_ADDITIONS),
             "static H10 Stage B1 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_B1_ADDITIONS), "static H10 Stage B1 addition")
    if h10b2:
        need(cfg["h10_stage_b2_additions"] == H10_STAGE_B2_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in H10_STAGE_B2_ADDITIONS),
             "static H10 Stage B2 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_B2_ADDITIONS), "static H10 Stage B2 addition")
    if h10c1:
        need(cfg["h10_stage_c1_additions"] == H10_STAGE_C1_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in H10_STAGE_C1_ADDITIONS),
             "static H10 Stage C1 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_C1_ADDITIONS), "static H10 Stage C1 addition")
    if h10c2:
        need(cfg["h10_stage_c2_additions"] == H10_STAGE_C2_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and cmake.get(path) == "100644"
                     for path, kind in H10_STAGE_C2_ADDITIONS),
             "static H10 Stage C2 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_C2_ADDITIONS), "static H10 Stage C2 addition")
    if h10c3:
        need(cfg["h10_stage_c3_additions"] == H10_STAGE_C3_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and cmake.get(path) == "100644"
                     for path, kind in H10_STAGE_C3_ADDITIONS),
             "static H10 Stage C3 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_C3_ADDITIONS), "static H10 Stage C3 addition")
    if h10c4b:
        need(cfg["h10_stage_c4b_additions"] == H10_STAGE_C4B_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in H10_STAGE_C4B_ADDITIONS),
             "static H10 Stage C4b addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_C4B_ADDITIONS), "static H10 Stage C4b addition")
    if h10c4c:
        need(cfg["h10_stage_c4c_additions"] == H10_STAGE_C4C_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in H10_STAGE_C4C_ADDITIONS),
             "static H10 Stage C4c addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_C4C_ADDITIONS), "static H10 Stage C4c addition")
    if h10c4d:
        need(cfg["h10_stage_c4d_additions"] == H10_STAGE_C4D_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in H10_STAGE_C4D_ADDITIONS),
             "static H10 Stage C4d addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_C4D_ADDITIONS), "static H10 Stage C4d addition")
    if h10c4e_a1:
        need(cfg["h10_stage_c4e_a1_additions"] == H10_STAGE_C4E_A1_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in H10_STAGE_C4E_A1_ADDITIONS),
             "static H10 Stage C4e A1 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_C4E_A1_ADDITIONS), "static H10 Stage C4e A1 addition")
    if h10c4e_b1:
        need(cfg["h10_stage_c4e_b1_additions"] == H10_STAGE_C4E_B1_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in H10_STAGE_C4E_B1_ADDITIONS),
             "static H10 Stage C4e B1 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in H10_STAGE_C4E_B1_ADDITIONS), "static H10 Stage C4e B1 addition")
    if cfapi_p1:
        need(cfg["cfapi_p1_additions"] == CFAPI_P1_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CFAPI_P1_ADDITIONS),
             "static CFAPI P1 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CFAPI_P1_ADDITIONS), "static CFAPI P1 addition")
    if clean_generation:
        need(cfg["clean_generation_additions"] == CLEAN_GENERATION_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in CLEAN_GENERATION_ADDITIONS),
             "static clean generation addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_GENERATION_ADDITIONS), "static clean generation addition")
    if clean_recovery:
        need(cfg["clean_recovery_additions"] == CLEAN_RECOVERY_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_RECOVERY_ADDITIONS),
             "static clean recovery addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_RECOVERY_ADDITIONS), "static clean recovery addition")
    if clean_cfapi_range:
        need(cfg["clean_cfapi_range_additions"] == CLEAN_CFAPI_RANGE_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_CFAPI_RANGE_ADDITIONS),
             "static clean Cloud Files range addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_CFAPI_RANGE_ADDITIONS), "static clean Cloud Files range addition")
    if clean_cold_reopen:
        need(cfg["clean_cold_reopen_additions"] == CLEAN_COLD_REOPEN_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_COLD_REOPEN_ADDITIONS),
             "static clean cold reopen addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_COLD_REOPEN_ADDITIONS), "static clean cold reopen addition")
    if clean_cold_ticket:
        need(cfg["clean_cold_ticket_additions"] == CLEAN_COLD_TICKET_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_COLD_TICKET_ADDITIONS),
             "static clean cold ticket addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_COLD_TICKET_ADDITIONS), "static clean cold ticket addition")
    if clean_native_transport:
        need(cfg["clean_native_transport_additions"] == CLEAN_NATIVE_TRANSPORT_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_TRANSPORT_ADDITIONS),
             "static clean native transport addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_TRANSPORT_ADDITIONS), "static clean native transport addition")
    if clean_native_vault:
        need(cfg["clean_native_vault_additions"] == CLEAN_NATIVE_VAULT_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_VAULT_ADDITIONS),
             "static clean native vault addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_VAULT_ADDITIONS), "static clean native vault addition")
    if clean_cfapi_request_ledger:
        need(cfg["clean_cfapi_request_ledger_additions"] == CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS),
             "static clean Cloud Files request ledger addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS), "static clean Cloud Files request ledger addition")
    if store_feature_policy:
        need(cfg["store_feature_policy_additions"] == STORE_FEATURE_POLICY_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in STORE_FEATURE_POLICY_ADDITIONS),
             "static Store feature policy addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in STORE_FEATURE_POLICY_ADDITIONS), "static Store feature policy addition")
    if clean_cfapi_emit:
        need(cfg["clean_cfapi_emit_additions"] == CLEAN_CFAPI_EMIT_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_CFAPI_EMIT_ADDITIONS),
             "static clean Cloud Files emit addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_CFAPI_EMIT_ADDITIONS), "static clean Cloud Files emit addition")
    if clean_persistent_vault_authority:
        need(cfg["clean_persistent_vault_authority_additions"] == CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS),
             "static persistent external vault authority addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS), "static persistent external vault authority addition")
    if clean_native_cold_ingest:
        need(cfg["clean_native_cold_ingest_additions"] == CLEAN_NATIVE_COLD_INGEST_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_COLD_INGEST_ADDITIONS),
             "static clean native cold and ingestion addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_COLD_INGEST_ADDITIONS), "static clean native cold and ingestion addition")
    if clean_cfapi_emit_claim_bridge:
        need(cfg["clean_cfapi_emit_claim_bridge_additions"] == CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS),
             "static clean Cloud Files claim bridge addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS), "static clean Cloud Files claim bridge addition")
    if clean_local_capacity:
        need(cfg["clean_local_capacity_additions"] == CLEAN_LOCAL_CAPACITY_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_LOCAL_CAPACITY_ADDITIONS),
             "static clean local capacity addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_LOCAL_CAPACITY_ADDITIONS), "static clean local capacity addition")
    if clean_native_persistent_vault:
        need(cfg["clean_native_persistent_vault_additions"] == CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS),
             "static clean native persistent vault addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS), "static clean native persistent vault addition")
    if clean_native_writeback_metadata:
        need(cfg["clean_native_writeback_metadata_additions"] == CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS),
             "static clean native writeback metadata addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS), "static clean native writeback metadata addition")
    if clean_dirty_writeback_journal:
        need(cfg["clean_dirty_writeback_journal_additions"] == CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS),
             "static clean dirty writeback journal addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS), "static clean dirty writeback journal addition")
    if clean_product_seed:
        need(cfg["clean_product_seed_additions"] == CLEAN_PRODUCT_SEED_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in CLEAN_PRODUCT_SEED_ADDITIONS),
             "static clean product seed addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_SEED_ADDITIONS), "static clean product seed addition")
    if clean_bounded_compression_research:
        need(cfg["clean_bounded_compression_research_additions"] == CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS),
             "static clean bounded compression research addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS), "static clean bounded compression research addition")
    if clean_committed_readonly_snapshot:
        need(cfg["clean_committed_readonly_snapshot_additions"] == CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS),
             "static clean committed read-only snapshot addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS), "static clean committed read-only snapshot addition")
    if clean_native_snapshot_regression:
        need(cfg["clean_native_snapshot_regression_additions"] == CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS),
             "static clean native snapshot regression addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS), "static clean native snapshot regression addition")
    if clean_native_cancel_model:
        need(cfg["clean_native_cancel_model_additions"] == CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS),
             "static clean native cancel model addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS), "static clean native cancel model addition")
    if clean_native_snapshot_combined:
        need(cfg["clean_native_snapshot_combined_additions"] == CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS),
             "static clean native snapshot combined addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS), "static clean native snapshot combined addition")
    if clean_store_provider_owner:
        need(cfg["clean_store_provider_owner_additions"] == CLEAN_STORE_PROVIDER_OWNER_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_STORE_PROVIDER_OWNER_ADDITIONS),
             "static clean store provider owner addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_STORE_PROVIDER_OWNER_ADDITIONS), "static clean store provider owner addition")
    if clean_native_caller_token_metadata:
        need(cfg["clean_native_caller_token_metadata_additions"] == CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS),
             "static clean native caller token metadata addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS), "static clean native caller token metadata addition")
    if clean_product_windows_cli:
        need(cfg["clean_product_windows_cli_additions"] == CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS),
             "static clean product Windows CLI addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS), "static clean product Windows CLI addition")
    if clean_native_cancel_fixture:
        need(cfg["clean_native_cancel_fixture_additions"] == CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS),
             "static clean native cancel fixture addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS), "static clean native cancel fixture addition")
    if clean_product_p1_runtime_models:
        need(cfg["clean_product_p1_runtime_models_additions"] == CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644")
                     for path, kind in CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS),
             "static clean product P1 runtime model addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS), "static clean product P1 runtime model addition")
    if clean_common_cpu_block:
        need(cfg["clean_common_cpu_block_additions"] == CLEAN_COMMON_CPU_BLOCK_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in CLEAN_COMMON_CPU_BLOCK_ADDITIONS),
             "static clean common CPU block addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_COMMON_CPU_BLOCK_ADDITIONS), "static clean common CPU block addition")
    if clean_fs_fixed16_grouping:
        need(cfg["clean_fs_fixed16_grouping_additions"] == CLEAN_FS_FIXED16_GROUPING_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and (cmake.get(path) == "100644" if kind == "cmake"
                          else conventional.get(path) == (kind, "100644"))
                     for path, kind in CLEAN_FS_FIXED16_GROUPING_ADDITIONS),
             "static clean FS fixed16 grouping addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_FS_FIXED16_GROUPING_ADDITIONS), "static clean FS fixed16 grouping addition")
    if clean_product_p1_ready_go_test:
        need(cfg["clean_product_p1_ready_go_test_additions"] == CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS),
             "static clean product P1 READY/GO test addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS), "static clean product P1 READY/GO test addition")
    if clean_product_p1_parent_capture_compile:
        need(cfg["clean_product_p1_parent_capture_compile_additions"] == CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS),
             "static clean product P1 parent/capture compile addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS), "static clean product P1 parent/capture compile addition")
    if clean_product_p1_clean_file_ui_fixture:
        need(cfg["clean_product_p1_clean_file_ui_fixture_additions"] == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS),
             "static clean product P1 clean-file UI fixture addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS), "static clean product P1 clean-file UI fixture addition")
    if clean_product_p1_clean_file_ui_receipt_bridge:
        need(cfg["clean_product_p1_clean_file_ui_receipt_bridge_additions"] == CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS),
             "static clean product P1 clean-file UI receipt bridge addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS), "static clean product P1 clean-file UI receipt bridge addition")
    if clean_fs_fixed16_cow_reuse:
        need(cfg["clean_fs_fixed16_cow_reuse_additions"] == CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS),
             "static clean FS fixed16 COW reuse addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS), "static clean FS fixed16 COW reuse addition")
    if clean_product_p1_borrow_no_child:
        need(cfg["clean_product_p1_borrow_no_child_additions"] == CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS),
             "static clean product P1 borrow-aware no-child addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS), "static clean product P1 borrow-aware no-child addition")
    if clean_product_p1_file_confirmation:
        need(cfg["clean_product_p1_file_confirmation_additions"] == CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS),
             "static clean product P1 independent file confirmation addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS), "static clean product P1 independent file confirmation addition")
    if clean_product_p1_fake_publication_models:
        need(cfg["clean_product_p1_fake_publication_models_additions"] == CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS),
             "static clean product P1 fake publication models addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS), "static clean product P1 fake publication models addition")
    if clean_product_p1_cfapi_local_projection_r0:
        need(cfg["clean_product_p1_cfapi_local_projection_r0_additions"] == CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS),
             "static clean product P1 CFAPI local projection R0 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS), "static clean product P1 CFAPI local projection R0 addition")
    if clean_common_cpu_paid_record_lane_v1:
        need(cfg["clean_common_cpu_paid_record_lane_v1_additions"] == CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS),
             "static clean common CPU paid record lane V1 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS), "static clean common CPU paid record lane V1 addition")
    if clean_store_entitlement_adapter_r0:
        need(cfg["clean_store_entitlement_adapter_r0_additions"] == CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS),
             "static clean Store entitlement adapter R0 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS), "static clean Store entitlement adapter R0 addition")
    if clean_store_product_operation_policy_r0:
        need(cfg["clean_store_product_operation_policy_r0_additions"] == CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS),
             "static clean Store product operation policy R0 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS),
             "static clean Store product operation policy R0 addition")
    if clean_cfapi_failed_completion_r0:
        need(cfg["clean_cfapi_failed_completion_r0_additions"] == CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS),
             "static clean CFAPI failed completion R0 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS),
             "static clean CFAPI failed completion R0 addition")
    if clean_product_p1_ready_go_fixture17_gateway_r0:
        need(cfg["clean_product_p1_ready_go_fixture17_gateway_r0_additions"] == CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS),
             "static clean product P1 distinct new17 fixture gateway R0 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS),
             "static clean product P1 distinct new17 fixture gateway R0 addition")
    if clean_product_p1_ready_go_gateway_entry_r0:
        need(cfg["clean_product_p1_ready_go_gateway_entry_r0_additions"] == CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS),
             "static clean product P1 test-only gateway entry R0 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS),
             "static clean product P1 test-only gateway entry R0 addition")
    if native_grouped_mixed1024_r2:
        need(cfg["native_grouped_mixed1024_r2_additions"] == NATIVE_GROUPED_MIXED1024_R2_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in NATIVE_GROUPED_MIXED1024_R2_ADDITIONS),
             "static native grouped mixed1024 R2 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in NATIVE_GROUPED_MIXED1024_R2_ADDITIONS),
             "static native grouped mixed1024 R2 addition")
    if clean_product_p2_native_ui_controller_r0:
        need(cfg["clean_product_p2_native_ui_controller_r0_additions"] == CLEAN_PRODUCT_P2_NATIVE_UI_CONTROLLER_R0_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_PRODUCT_P2_NATIVE_UI_CONTROLLER_R0_ADDITIONS),
             "static clean portable native UI controller R0 addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PRODUCT_P2_NATIVE_UI_CONTROLLER_R0_ADDITIONS), "static clean portable native UI controller R0 addition")
    if clean_portable_qa17_coverage_r0:
        need(cfg["clean_portable_qa17_coverage_r0_additions"] == CLEAN_PORTABLE_QA17_COVERAGE_R0_ADDITIONS
             and all(material.get(path) == ("cmake", "100644", "current-native-body")
                     and path not in conventional and cmake.get(path) == "100644"
                     for path, _ in CLEAN_PORTABLE_QA17_COVERAGE_R0_ADDITIONS), "static clean portable QA17 CMake addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_PORTABLE_QA17_COVERAGE_R0_ADDITIONS), "static clean portable QA17 CMake addition")
    if clean_cfapi_detach_evidence_r0a:
        need(cfg["clean_cfapi_detach_evidence_r0a_additions"] == CLEAN_CFAPI_DETACH_EVIDENCE_R0A_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_CFAPI_DETACH_EVIDENCE_R0A_ADDITIONS), "static portable CFAPI detach evidence addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_CFAPI_DETACH_EVIDENCE_R0A_ADDITIONS), "static portable CFAPI detach evidence addition")
    if clean_cfapi_directory_path_plan_r0:
        need(cfg["clean_cfapi_directory_path_plan_r0_additions"] == CLEAN_CFAPI_DIRECTORY_PATH_PLAN_R0_ADDITIONS
             and all(material.get(path) == (kind, "100644", "current-native-body")
                     and conventional.get(path) == (kind, "100644") and path not in cmake
                     for path, kind in CLEAN_CFAPI_DIRECTORY_PATH_PLAN_R0_ADDITIONS), "static portable CFAPI directory path addition")
    else:
        need(not any(path in material or path in conventional or path in cmake
                     for path, _ in CLEAN_CFAPI_DIRECTORY_PATH_PLAN_R0_ADDITIONS), "static portable CFAPI directory path addition")
    return {"material": material, "conventional": conventional, "cmake": cmake,
            "excluded": excluded, "fixed": fixed, "configuration": cfg}


def _no_duplicates(pairs):
    out = {}
    for key, value in pairs:
        need(key not in out, "duplicate JSON key")
        out[key] = value
    return out


def _bad_number(_):
    raise ValueError("noninteger JSON number")


def decode_static(raw: bytes) -> dict:
    need(type(raw) is bytes and 0 < len(raw) <= MIB, "static policy extent")
    doc = json.loads(raw.decode("utf-8", "strict"), object_pairs_hook=_no_duplicates,
                     parse_float=_bad_number, parse_constant=_bad_number)
    return validate_static(doc)


def canonical_json(doc: dict) -> bytes:
    return (json.dumps(doc, sort_keys=True, ensure_ascii=True, separators=(",", ":"),
                       allow_nan=False) + "\n").encode("ascii")


def build_manifest(static_raw: bytes, commit_raw: bytes, tree_raw: bytes,
                   head: str, tree: str, bodies: dict[str, bytes]) -> bytes:
    """Bind exact already-held admitted body bytes to native commit and static role roster."""
    policy = decode_static(static_raw)
    verify_native_commit(commit_raw, head, tree)
    native_rows = parse_native_tree(tree_raw, tree)
    conventional = {}
    cmake = {}
    for path, (mode, role, _) in native_rows.items():
        if role == "tree":
            continue
        kind, cm = kinds(path)
        if kind is not None:
            enrolled_path(path)
            conventional[path] = (kind, mode)
        if cm:
            enrolled_path(path)
            cmake[path] = mode
    need(conventional == policy["conventional"] and cmake == policy["cmake"],
         "current complete conventional/CMake census")
    for p, (_, mode, native_id) in policy["excluded"].items():
        need(native_rows.get(p) == (mode, "blob", native_id), "excluded role native lock")
    need(type(bodies) is dict and set(bodies) == set(policy["material"]), "selected body closure")
    total = 0
    material = []
    for path, (kind, mode, _) in policy["material"].items():
        row = native_rows.get(path)
        need(row is not None and row[:2] == (mode, "blob"), "selected native path/mode")
        raw = bodies[path]
        need(type(raw) is bytes and 0 < len(raw) <= ROLE_LIMIT, "selected body extent")
        total += len(raw)
        need(total <= MATERIAL_LIMIT, "selected aggregate extent")
        sha = digest(raw)
        native_id = native("blob", raw)
        need(native_id == row[2], "selected native body identity")
        if path in policy["fixed"]:
            need(policy["fixed"][path] == (len(raw), sha, native_id), "fixed body lock")
        material.append([path, kind, mode, len(raw), sha, native_id])
    excluded = [[p, *r] for p, r in policy["excluded"].items()]
    return canonical_json({
        "schema": "flitz-fs-clang-l0-current-material-v2",
        "scope": "immutable-selected-material-only", "repositoryCoverage": "UNASSESSED",
        "head": head, "tree": tree, "commitSha256": digest(commit_raw),
        "treeRosterSha256": digest(tree_raw), "staticPolicySha256": digest(static_raw),
        "material": material, "excludedMetadataOnly": excluded,
        "counts": {"material": len(material), "materialBytes": total,
                   "treeRows": len(native_rows), "conventional": len(conventional),
                   "cmake": len(cmake), "excludedMetadataOnly": len(excluded)},
        "configuration": policy["configuration"],
    })


def verify_manifest(raw: bytes, static_raw: bytes, commit_raw: bytes, tree_raw: bytes,
                    head: str, tree: str, bodies: dict[str, bytes]) -> None:
    need(type(raw) is bytes and 0 < len(raw) <= 2 * MIB
         and raw == build_manifest(static_raw, commit_raw, tree_raw, head, tree, bodies),
         "exact current manifest recomputation")


# The exact selected cohort geometry reviewed against the historical
# configuration reference; no current source-byte hashes enter this authority.
SELECTION_REFERENCE = {
    "pilot": [
        ["flitzfs_blake3", "third_party/blake3/c/blake3.c"],
        ["flitzfs_block_iscsi_controlled_authority_tests",
         "tests/test_block_iscsi_controlled_authority_v1.cpp"],
        ["flitzfs_core", "src/native_security.cpp"],
    ],
    "selections": ["pilot", "0", "1", "2", "3", "4", "5", "6", "7"],
    "shards": {"size": 21, "rows": 165, "last": 18},
}


# The one separately enrolled provision source added to the existing core target.
# Its prospective command row must match actual configuration later. Never rewrite
# or replace the historical 165-row reference.
PROVISION_ADDITIONS = [
    ["flitzfs_core", "src/fixed_file_carrier_seed.cpp", "cxx",
     "CMakeFiles/flitzfs_core.dir/src/fixed_file_carrier_seed.cpp.o",
     ["-I", "@SOURCE@/include", "-I", "@SOURCE@/third_party/blake3/c",
      "-O3", "-DNDEBUG", "-std=gnu++20", "-Wall", "-Wextra", "-Wpedantic",
      "-Wconversion", "-Wshadow"]],
]
PROVISION_SELECTION_REFERENCE = {**SELECTION_REFERENCE, "shards": {"size": 21, "rows": 166, "last": 19}}

# H8A enrolls exactly this additional maintained Windows header as current
# source material. It adds no configured command or analyzed TU.
H8_HEADER_ADDITIONS = ["src/windows/fixed_carrier_vhd.hpp"]

# H9B is one further maintained Windows header, no new configured command.
H9B_HEADER_ADDITIONS = ["src/windows/fixed_carrier_worker_transport.hpp"]

# Standalone Store entitlement model sources and its independent CMake project
# add exact material roles, not top-level configured commands or coverage.
STANDALONE_ADDITIONS = [
    ["include/flitz/commerce/store_entitlement_gate.hpp", "header"],
    ["tests/commerce/CMakeLists.txt", "cmake"],
    ["tests/store_entitlement_gate_tests.cpp", "potential-TU"],
]


# Separately enrolled neutral envelope preflight model; no top-level configuration.
AEAD_STRUCTURAL_ADDITIONS = [
    ["include/flitz/research/aead_envelope_preflight.hpp", "header"],
    ["tests/aead/CMakeLists.txt", "cmake"],
    ["tests/aead_envelope_preflight_tests.cpp", "potential-TU"],
]


# Exact maintained fixed-carrier local bridge header; no configured command.
BRIDGE_HEADER_ADDITIONS = ["src/windows/fixed_carrier_bridge.hpp"]


# Exact standalone H10 same-object transfer fixture; no top-level configuration.
H10_STAGE_A_ADDITIONS = [
    ["tests/h10/CMakeLists.txt", "cmake"],
    ["tests/h10_transfer_stage_a.hpp", "header"],
    ["tests/h10_transfer_stage_a_fixture.cpp", "potential-TU"],
]


# Exact standalone H10 output-transfer fixture; no top-level configuration.
H10_STAGE_B1_ADDITIONS = [
    ["src/windows/fixed_carrier_output_transfer.hpp", "header"],
    ["tests/h10_transfer_output_stage_b1.hpp", "header"],
    ["tests/h10_transfer_output_stage_b1_fixture.cpp", "potential-TU"],
    ["tests/h10b/CMakeLists.txt", "cmake"],
]


# Exact standalone H10 local-bridge worker fixture; no top-level configuration.
H10_STAGE_B2_ADDITIONS = [
    ["tests/h10_transfer_stage_b2_backing.hpp", "header"],
    ["tests/h10_transfer_stage_b2_fixture.cpp", "potential-TU"],
    ["tests/h10_transfer_stage_b2_trace.hpp", "header"],
    ["tests/h10_transfer_stage_b2_trace_controls.hpp", "header"],
    ["tests/h10_transfer_stage_b2_transport.hpp", "header"],
    ["tests/h10b2/CMakeLists.txt", "cmake"],
]


# Exact standalone H10 controller/observer fixture; no top-level configuration or new TU.
H10_STAGE_C1_ADDITIONS = [
    ["src/windows/fixed_carrier_controller_observer.hpp", "header"],
    ["tests/h10_transfer_stage_c1_controls.hpp", "header"],
    ["tests/h10_transfer_stage_c1_transport.hpp", "header"],
    ["tests/h10c1/CMakeLists.txt", "cmake"],
]


# Exact standalone engineering app C2 fixture; no top-level configuration or new TU.
H10_STAGE_C2_ADDITIONS = [
    ["tests/h10c2/CMakeLists.txt", "cmake"],
]


# Exact standalone healthy closed/reopened C3 fixture; no top-level configuration or new TU.
H10_STAGE_C3_ADDITIONS = [
    ["tests/h10c3/CMakeLists.txt", "cmake"],
]

# Exact standalone durable receipt and held native journal C4b material; no top-level graph delta.
H10_STAGE_C4B_ADDITIONS = [
    ["tests/h10_c4_durable_receipt.hpp", "header"],
    ["tests/h10_c4b_journal_transport.hpp", "header"],
    ["tests/h10_c4b_native_journal.hpp", "header"],
    ["tests/h10c4b/CMakeLists.txt", "cmake"],
    ["tests/hosted_h10_c4_durable_receipt_controls.cpp", "potential-TU"],
    ["tests/hosted_h10_c4b_native_journal.cpp", "potential-TU"],
]

# Exact standalone C4c durable controller integration; no top-level configuration or new TU.
H10_STAGE_C4C_ADDITIONS = [
    ["tests/h10_c4c_controller_side.hpp", "header"],
    ["tests/h10_c4c_controller_transport.hpp", "header"],
    ["tests/h10_c4c_final_cold.hpp", "header"],
    ["tests/h10_c4c_initial_cold.hpp", "header"],
    ["tests/h10_c4c_journal_process.hpp", "header"],
    ["tests/h10_c4c_journal_roles.hpp", "header"],
    ["tests/h10_c4c_journal_transport.hpp", "header"],
    ["tests/h10_c4c_mounted_journal.hpp", "header"],
    ["tests/h10c4c/CMakeLists.txt", "cmake"],
]


# Exact standalone C4d synthetic protected witness; no top-level configuration.
H10_STAGE_C4D_ADDITIONS = [
    ["tests/h10_c4d_native_protected_witness.hpp", "header"],
    ["tests/h10_c4d_native_witness_scenario.hpp", "header"],
    ["tests/h10_c4d_protected_witness_transport.hpp", "header"],
    ["tests/h10_c4d_witness_model.hpp", "header"],
    ["tests/h10c4d/CMakeLists.txt", "cmake"],
    ["tests/hosted_h10_c4d_native_protected_witness.cpp", "potential-TU"],
    ["tests/hosted_h10_c4d_witness_model_controls.cpp", "potential-TU"],
]


# Exact standalone C4e A1 portable anchor model; no top-level configuration.
H10_STAGE_C4E_A1_ADDITIONS = [
    ["tests/h10_c4e_anchor_model.hpp","header"],
    ["tests/hosted_h10_c4e_anchor_model_controls.cpp","potential-TU"],
]


# Exact standalone C4e B1 native independent anchor; no top-level configuration.
H10_STAGE_C4E_B1_ADDITIONS = [
    ["tests/h10_c4e_anchor_transport.hpp","header"],
    ["tests/h10_c4e_native_anchor.hpp","header"],
    ["tests/h10_c4e_native_anchor_scenario.hpp","header"],
    ["tests/h10c4e/CMakeLists.txt","cmake"],
    ["tests/hosted_h10_c4e_native_anchor.cpp","potential-TU"],
]


# Exact optional-OFF native projection source and private fixture; no top-level configured addition.
CFAPI_P1_ADDITIONS = [
    ["src/cfapi_projection_source.cpp", "potential-TU"],
    ["src/cfapi_projection_source.hpp", "header"],
    ["tests/test_cfapi_projection_source.cpp", "potential-TU"],
]


# Exact standalone clean-origin research project; no historical root configured addition.
CLEAN_GENERATION_ADDITIONS = [
    ["src/clean_generation.hpp", "header"],
    ["src/framed_prefix_block_research.hpp", "header"],
    ["tests/clean_generation/CMakeLists.txt", "cmake"],
    ["tests/test_clean_generation.cpp", "potential-TU"],
    ["tests/test_framed_prefix_block_research.cpp", "potential-TU"],
]


# Exact standalone append-only recovery controls; no historical root configured addition.
CLEAN_RECOVERY_ADDITIONS = [
    ["src/clean_generation_recovery.hpp", "header"],
    ["tests/test_clean_generation_recovery.cpp", "potential-TU"],
]


# Exact standalone Cloud Files transfer geometry; no provider or root configured addition.
CLEAN_CFAPI_RANGE_ADDITIONS = [
    ["src/clean_cfapi_range_plan.hpp", "header"],
    ["tests/test_clean_cfapi_range_plan.cpp", "potential-TU"],
]


# Exact standalone cold reopen controls; no historical root configured addition.
CLEAN_COLD_REOPEN_ADDITIONS = [
    ["src/clean_cold_reopen.hpp", "header"],
    ["src/clean_logical_digest.hpp", "header"],
    ["tests/test_clean_cold_reopen.cpp", "potential-TU"],
]


# Exact standalone cold authority ticket controls; no historical root configured addition.
CLEAN_COLD_TICKET_ADDITIONS = [
    ["src/clean_cold_ticket.hpp", "header"],
    ["tests/test_clean_cold_ticket.cpp", "potential-TU"],
]


# Exact standalone reviewed clean native transport; no historical root configured addition.
CLEAN_NATIVE_TRANSPORT_ADDITIONS = [
    ["src/cfapi_standalone_transport.cpp","potential-TU"],
    ["src/cfapi_standalone_transport.hpp","header"],
    ["tests/test_cfapi_standalone_held_body.cpp","potential-TU"],
    ["tests/test_cfapi_standalone_read.cpp","potential-TU"],
    ["tests/test_cfapi_standalone_writeback.cpp","potential-TU"],
]


# Exact standalone reviewed clean native vault; no historical root configured addition.
CLEAN_NATIVE_VAULT_ADDITIONS = [
    ["src/clean_native_vault_transaction.cpp","potential-TU"],
    ["src/clean_native_vault_transaction.hpp","header"],
    ["tests/test_clean_native_vault_transaction.cpp","potential-TU"],
]


# Exact standalone reviewed clean cfapi request ledger; no historical root configured addition.
CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS = [
    ["src/clean_cfapi_request_ledger.hpp","header"],
    ["tests/test_clean_cfapi_request_ledger.cpp","potential-TU"],
]


# Exact standalone Store feature policy; not an enrolled runtime or configured root target.
STORE_FEATURE_POLICY_ADDITIONS = [
    ["include/flitz/commerce/store_feature_policy.hpp", "header"],
    ["tests/store_feature_policy_tests.cpp", "potential-TU"],
]


# Exact standalone immutable Reader-to-range emit; no native callback or configured root target.
CLEAN_CFAPI_EMIT_ADDITIONS = [
    ["src/clean_cfapi_emit.hpp", "header"],
    ["tests/test_clean_cfapi_emit.cpp", "potential-TU"],
]


# Exact independent persistent external vault selection; no native write, root target or authentication.
CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS = [
    ["src/clean_persistent_vault_authority.hpp", "header"],
    ["tests/test_clean_persistent_vault_authority.cpp", "potential-TU"],
]


# Exact maintained native private fixture roles; no configured root targets.
CLEAN_NATIVE_COLD_INGEST_ADDITIONS = [
    ["src/clean_native_cold_process.cpp", "potential-TU"],
    ["src/clean_native_cold_process.hpp", "header"],
    ["src/clean_ordinary_ingest.cpp", "potential-TU"],
    ["src/clean_ordinary_ingest.hpp", "header"],
    ["tests/test_cfapi_clean_ordinary_ingest.cpp", "potential-TU"],
    ["tests/test_clean_native_cold_process.cpp", "potential-TU"],
]


# Exact standalone portable claim bridge and concurrent synthetic fixture.
CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS = [
    ["src/clean_cfapi_emit_claim_bridge.hpp", "header"],
    ["tests/test_clean_cfapi_emit_claim_bridge.cpp", "potential-TU"],
]


# Exact bounded portable fixed-image and external-vault local-capacity controls.
CLEAN_LOCAL_CAPACITY_ADDITIONS = [
    ["src/clean_local_capacity.hpp", "header"],
    ["tests/test_clean_local_capacity.cpp", "potential-TU"],
]


# Exact maintained persistent native producer and separate cold authority phases.
CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS = [
    ["src/clean_native_persistent_vault.cpp", "potential-TU"],
    ["src/clean_native_persistent_vault.hpp", "header"],
    ["tests/test_clean_native_persistent_vault.cpp", "potential-TU"],
]


# Exact maintained earlier genuine metadata child/writeback fixture.
CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS = [
    ["tests/test_cfapi_standalone_writeback_metadata.cpp", "potential-TU"],
]

# Exact original portable dirty writeback journal and standalone fixture.
CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS = [
    ["src/clean_dirty_writeback_journal.hpp", "header"],
    ["tests/test_clean_dirty_writeback_journal.cpp", "potential-TU"],
]

# Exact original portable independent clean product development seed and standalone fixtures.
CLEAN_PRODUCT_SEED_ADDITIONS = [
    ["clean_product/CMakeLists.txt", "cmake"],
    ["src/clean_file_core.cpp", "potential-TU"],
    ["src/clean_file_core.hpp", "header"],
    ["src/clean_file_dev_linux.cpp", "potential-TU"],
    ["tests/test_clean_file_core.cpp", "potential-TU"],
]

# Exact original bounded compression research and portable synthetic fixtures.
CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS = [
    ["src/clean_pair_residual_research.hpp", "header"],
    ["src/clean_shift_edit_envelope.hpp", "header"],
    ["src/clean_shift_edit_research.hpp", "header"],
    ["tests/clean_shift_edit_research_oracle.hpp", "header"],
    ["tests/test_clean_pair_residual_research.cpp", "potential-TU"],
    ["tests/test_clean_shift_edit_envelope.cpp", "potential-TU"],
    ["tests/test_clean_shift_edit_research.cpp", "potential-TU"],
]

# Exact original portable committed read-only snapshot facade and standalone fixture.
CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS = [
    ["src/clean_committed_readonly_snapshot.hpp", "header"],
    ["tests/test_clean_committed_readonly_snapshot.cpp", "potential-TU"],
]

# Exact headers required by the original native PERSIST compatibility regression.
CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS = [
    ["src/clean_native_committed_snapshot.hpp", "header"],
    ["src/clean_snapshot_journal_token.hpp", "header"],
]

# Original inert one-request cancellation model; standalone only, not native I/O.
CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS = [
    ["src/clean_native_cancel_model.hpp", "header"],
    ["tests/test_clean_native_cancel_model.cpp", "potential-TU"],
]

# Original dedicated dormant native combined fixture; no configured root target/default.
CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS = [
    ["tests/test_clean_native_committed_snapshot.cpp", "potential-TU"],
    ["tests/test_clean_native_snapshot_journal_producer.cpp", "potential-TU"],
]

# Original standalone typed Store provider owner fixture; no configured root target/default.
CLEAN_STORE_PROVIDER_OWNER_ADDITIONS = [
    ["include/flitz/commerce/store_provider_owner_model.hpp", "header"],
    ["tests/store_provider_owner_model_tests.cpp", "potential-TU"],
]

# Original fixed native caller token metadata diagnostic only; no root target/default.
CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS = [
    ["tests/test_cfapi_caller_token_metadata.cpp", "potential-TU"],
]

# Original standalone Windows file CLI; optional development target only, no root/default graph.
CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS = [
    ["clean_product/windows_file_cli.cpp", "potential-TU"],
]

# Original cancellation fixture protocol and native compile-only objects; no configured/default graph.
CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS = [
    ["src/clean_native_cancel_fixture_protocol.hpp", "header"],
    ["src/clean_native_cancel_fixture_win32.hpp", "header"],
    ["tests/test_clean_native_cancel_fixture_protocol.cpp", "potential-TU"],
    ["tests/test_clean_native_cancel_fixture_win32.cpp", "potential-TU"],
]

# Original P1 runtime owner and directory roster portable models, default-off standalone tests.
CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS = [
    ["clean_product/directory_roster_model.hpp", "header"],
    ["clean_product/directory_roster_model_tests.cpp", "potential-TU"],
    ["clean_product/p1_fixed18_owner_model.hpp", "header"],
    ["clean_product/p1_fixed18_owner_model_tests.cpp", "potential-TU"],
]


# Original isolated CPU block codec and no-match research; standalone CMake, no configured/default graph.
CLEAN_COMMON_CPU_BLOCK_ADDITIONS = [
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
]

# Original isolated fixed16 page grouping, standalone default-off research only.
CLEAN_FS_FIXED16_GROUPING_ADDITIONS = [
    ["research/fs_page_grouping/CMakeLists.txt", "cmake"],
    ["research/fs_page_grouping/fixed16_grouping_r0.hpp", "header"],
    ["research/fs_page_grouping/fixed16_grouping_r0_tests.cpp", "potential-TU"],
]

# Original distinct private test-only READY/GO source, not a CMake or default product target.
CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS = [
    ["clean_product/p1_ready_go_fixture_paths.hpp", "header"],
    ["clean_product/p1_ready_go_fixture_paths_tests.cpp", "potential-TU"],
    ["clean_product/p1_ready_go_native_token.hpp", "header"],
    ["clean_product/windows_file_cli_ready_go_test.cpp", "potential-TU"],
]

# Original distinct private parent/capture compile-only and portable test sources, not CMake targets.
CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS = [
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
]

# Original explicit portable clean-file UI fixture; no configured root graph.
CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS = [
    ["clean_product/p1_clean_file_ui_presenter.hpp", "header"],
    ["clean_product/p1_clean_file_ui_presenter_tests.cpp", "potential-TU"],
]

# Original explicit portable UI receipt bridge fixture; no configured root graph.
CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS = [
    ["clean_product/p1_clean_file_ui_cli_receipt.hpp", "header"],
    ["clean_product/p1_clean_file_ui_cli_receipt_tests.cpp", "potential-TU"],
]

# Original optional fixed16 COW reuse research; no configured root graph.
CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS = [
    ["research/fs_page_grouping/fixed16_cow_reuse_r0.hpp", "header"],
    ["research/fs_page_grouping/fixed16_cow_reuse_r0_tests.cpp", "potential-TU"],
]

# Original optional P1 borrow-aware no-child source; no configured root graph.
CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS = [
    ["clean_product/p1_ready_go_borrow_aware_parent_owners.hpp", "header"],
    ["clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp", "potential-TU"],
    ["clean_product/p1_ready_go_capture_owner_join.hpp", "header"],
    ["clean_product/p1_ready_go_capture_owner_join_tests.cpp", "potential-TU"],
    ["clean_product/p1_ready_go_native_borrow_no_child_controller.hpp", "header"],
    ["clean_product/p1_ready_go_native_borrow_no_child_controller_compile_only.cpp", "potential-TU"],
    ["clean_product/p1_ready_go_native_borrow_parent_preparation.hpp", "header"],
    ["clean_product/p1_ready_go_no_child_retirement.hpp", "header"],
    ["clean_product/p1_ready_go_no_child_retirement_tests.cpp", "potential-TU"],
]

# Original optional portable P1 independent file confirmation; no root configured graph.
CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS = [
    ["clean_product/p1_clean_file_ui_independent_confirmation.hpp", "header"],
    ["clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp", "potential-TU"],
]

# Original two optional portable fake publication fixtures; no native or root graph.
CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS = [
    ["clean_product/p1_clean_file_ui_fake_native_confirmation.hpp", "header"],
    ["clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp", "potential-TU"],
    ["clean_product/restore_publication_r0.hpp", "header"],
    ["clean_product/restore_publication_r0_tests.cpp", "potential-TU"],
]

# Original native-shaped local Cloud Files R0 compile-only source; no root graph.
CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS = [
    ["clean_product/p1_cfapi_local_projection_r0_callback.hpp", "header"],
    ["clean_product/p1_cfapi_local_projection_r0_compile_only.cpp", "potential-TU"],
    ["clean_product/p1_cfapi_local_projection_r0_fixture.hpp", "header"],
    ["clean_product/p1_cfapi_local_projection_r0_owners.hpp", "header"],
]

# Original optional common paid record lane V1; no root graph.
CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS = [
    ["research/common_cpu_block/owned_paid_record_lane_v1.cpp", "potential-TU"],
    ["research/common_cpu_block/owned_paid_record_lane_v1.hpp", "header"],
    ["research/common_cpu_block/test_owned_paid_record_lane_v1.cpp", "potential-TU"],
]

# Original portable Store entitlement adapter R0; no native or root graph.
CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS = [
    ["include/flitz/commerce/store_entitlement_adapter_r0.hpp", "header"],
    ["tests/store_entitlement_adapter_r0_tests.cpp", "potential-TU"],
]

# Original portable Store product operation policy R0; no native or root graph.
CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS = [
    ["include/flitz/commerce/store_product_operation_policy_r0.hpp", "header"],
    ["tests/store_product_operation_policy_r0_tests.cpp", "potential-TU"],
]

# Original standalone portable CFAPI failure-completion owner model; no native admission.
CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS = [
    ["src/clean_cfapi_failed_completion_r0.hpp", "header"],
    ["tests/test_clean_cfapi_failed_completion_r0.cpp", "potential-TU"],
]

# Original distinct new17 fixture authority and test-only gateway; no configured product target.
CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS = [
    ["clean_product/p1_ready_go_fixture17_authority_r0.hpp", "header"],
    ["clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp", "potential-TU"],
    ["clean_product/p1_ready_go_native_borrow_gateway_r0_compile_only.cpp", "potential-TU"],
]

# Original new17 test-only no-child entry; no configured product target.
CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS = [
    ["clean_product/p1_ready_go_native_borrow_gateway_r0_entry_test.cpp", "potential-TU"],
]

# Original optional raw-only grouped mixed workload; no configured target.
NATIVE_GROUPED_MIXED1024_R2_ADDITIONS = [
    ["tests/test_grouped_mixed1024_continuity_r2.cpp", "potential-TU"],
]

# Original dormant portable native-UI controller and its direct test; no configured target.
CLEAN_PRODUCT_P2_NATIVE_UI_CONTROLLER_R0_ADDITIONS = [
    ["clean_product/p2_clean_native_ui_controller.hpp", "header"],
    ["clean_product/p2_clean_native_ui_controller_tests.cpp", "potential-TU"],
]

# Exact QA-only standalone CMake root; no new TU/header or product root option.
CLEAN_PORTABLE_QA17_COVERAGE_R0_ADDITIONS = [
    ["tests/coverage_clean_portable/CMakeLists.txt", "cmake"],
]

# Original pure detached-directory/file evidence pair; standalone coverage lane only.
CLEAN_CFAPI_DETACH_EVIDENCE_R0A_ADDITIONS = [
    ["src/clean_cfapi_detach_evidence.hpp", "header"],
    ["tests/test_clean_cfapi_detach_evidence.cpp", "potential-TU"],
]

# Shared portable directory custody geometry used by native and QA18 sources.
CLEAN_CFAPI_DIRECTORY_PATH_PLAN_R0_ADDITIONS = [
    ["src/clean_cfapi_directory_path_plan.hpp", "header"],
]

def compose_current_policy(reference: dict, static_raw: bytes, manifest_raw: bytes,
                           commit_raw: bytes, tree_raw: bytes, head: str, tree: str,
                           bodies: dict[str, bytes]) -> dict:
    """Derive the historical profile shape from one verified actual material manifest.

    The caller must separately authenticate the exact fixed v1 reference.
    Nothing from the current checkout can replace the historical graph, selected
    options or explicit enrollment. Only the exact separately enrolled provision
    addition may extend the prospective graph; the separately enrolled H8A
    header and separately enrolled standalone model extend only the material
    census. Actual top-level CMake must still match.
    """
    verify_manifest(manifest_raw, static_raw, commit_raw, tree_raw, head, tree, bodies)
    static = decode_static(static_raw)
    need(type(reference) is dict and reference.get("schema")
         == "flitz-fs-clang-l0-expected-source-config-v1", "historical reference schema")
    keys = ("configured", "includes", "c1Commit", "c1Tree", "c1CompileDB")
    fixed_reference = {key: reference[key] for key in keys}
    additions = static["configuration"].get("configured_additions", [])
    selection_reference = PROVISION_SELECTION_REFERENCE if additions else SELECTION_REFERENCE
    need(digest(canonical_json(fixed_reference)) == static["configuration"]["reference_sha256"]
         and type(reference["options"]) is dict
         and digest(canonical_json(list(reference["options"].items())))
         == static["configuration"]["options_sha256"]
         and digest(canonical_json(selection_reference))
         == static["configuration"]["selection_sha256"], "fixed configuration authority")
    manifest = json.loads(manifest_raw.decode("ascii"), object_pairs_hook=_no_duplicates,
                          parse_float=_bad_number, parse_constant=_bad_number)
    # Whole manifest equality was just proved against the independently
    # enrolled current tree and actual byte bodies. Only its admitted rows
    # become current selected physical material.
    observed = {row[0]: (row[3], row[4], row[5]) for row in manifest["material"]}
    old_source = {p: (kind, extent, native_id)
                  for p, kind, extent, native_id in reference["sourceCensus"]}
    old_cmake = {p: (extent, native_id) for p, extent, native_id in reference["cmakeCensus"]}
    conventional = []
    cmake = []
    for path, (kind, _) in static["conventional"].items():
        if path in observed:
            size, _, native_id = observed[path]
        else:
            old_kind, size, native_id = old_source[path]
            need(old_kind == kind and static["excluded"][path][2] == native_id
                 and type(size) is int and 0 < size <= ROLE_LIMIT, "excluded source reference")
        conventional.append([path, kind, size, native_id])
    for path in static["cmake"]:
        if path in observed:
            size, _, native_id = observed[path]
        else:
            size, native_id = old_cmake[path]
            need(static["excluded"][path][2] == native_id and type(size) is int
                 and 0 < size <= ROLE_LIMIT, "excluded CMake reference")
        cmake.append([path, size, native_id])
    base = reference["configured"]
    need(len(base) == 165 and len({row[0] for row in base}) == 107
         and len({row[1] for row in base}) == 157
         and additions in ([], PROVISION_ADDITIONS)
         and all(row[1] not in {p[1] for p in base} and row[3] not in {p[3] for p in base}
                 for row in additions), "fixed configured role authority")
    configured = sorted([*base, *additions])
    selected = {row[1] for row in configured}
    delta = len(additions)
    need(len(configured) == 165 + delta and len({row[0] for row in configured}) == 107
         and len(selected) == 157 + delta
         and all(p in observed and static["conventional"][p][0] == "potential-TU" for p in selected),
         "fixed configured role authority")
    potential = {p for p, (kind, _) in static["conventional"].items() if kind == "potential-TU"}
    headers = set(static["conventional"]) - potential
    header_delta = (len(static["configuration"].get("header_additions", []))
                    + len(static["configuration"].get("worker_transport_header_additions", []))
                    + len(static["configuration"].get("bridge_header_additions", [])))
    standalone = static["configuration"].get("standalone_additions", [])
    aead = static["configuration"].get("aead_structural_additions", [])
    h10 = static["configuration"].get("h10_stage_a_additions", [])
    h10b = static["configuration"].get("h10_stage_b1_additions", [])
    h10b2 = static["configuration"].get("h10_stage_b2_additions", [])
    h10c1 = static["configuration"].get("h10_stage_c1_additions", [])
    h10c2 = static["configuration"].get("h10_stage_c2_additions", [])
    h10c3 = static["configuration"].get("h10_stage_c3_additions", [])
    h10c4b = static["configuration"].get("h10_stage_c4b_additions", [])
    h10c4c = static["configuration"].get("h10_stage_c4c_additions", [])
    h10c4d = static["configuration"].get("h10_stage_c4d_additions", [])
    h10c4e_a1 = static["configuration"].get("h10_stage_c4e_a1_additions", [])
    h10c4e_b1 = static["configuration"].get("h10_stage_c4e_b1_additions", [])
    cfapi_p1 = static["configuration"].get("cfapi_p1_additions", [])
    clean_generation = static["configuration"].get("clean_generation_additions", [])
    clean_recovery = static["configuration"].get("clean_recovery_additions", [])
    clean_cfapi_range = static["configuration"].get("clean_cfapi_range_additions", [])
    clean_cold_reopen = static["configuration"].get("clean_cold_reopen_additions", [])
    clean_cold_ticket = static["configuration"].get("clean_cold_ticket_additions", [])
    clean_native_transport = static["configuration"].get("clean_native_transport_additions", [])
    clean_native_vault = static["configuration"].get("clean_native_vault_additions", [])
    clean_cfapi_request_ledger = static["configuration"].get("clean_cfapi_request_ledger_additions", [])
    store_feature_policy = static["configuration"].get("store_feature_policy_additions", [])
    clean_cfapi_emit = static["configuration"].get("clean_cfapi_emit_additions", [])
    clean_persistent_vault_authority = static["configuration"].get("clean_persistent_vault_authority_additions", [])
    clean_native_cold_ingest = static["configuration"].get("clean_native_cold_ingest_additions", [])
    clean_cfapi_emit_claim_bridge = static["configuration"].get("clean_cfapi_emit_claim_bridge_additions", [])
    clean_local_capacity = static["configuration"].get("clean_local_capacity_additions", [])
    clean_native_persistent_vault = static["configuration"].get("clean_native_persistent_vault_additions", [])
    clean_native_writeback_metadata = static["configuration"].get("clean_native_writeback_metadata_additions", [])
    clean_dirty_writeback_journal = static["configuration"].get("clean_dirty_writeback_journal_additions", [])
    clean_product_seed = static["configuration"].get("clean_product_seed_additions", [])
    clean_bounded_compression_research = static["configuration"].get("clean_bounded_compression_research_additions", [])
    clean_committed_readonly_snapshot = static["configuration"].get("clean_committed_readonly_snapshot_additions", [])
    clean_native_snapshot_regression = static["configuration"].get("clean_native_snapshot_regression_additions", [])
    clean_native_cancel_model = static["configuration"].get("clean_native_cancel_model_additions", [])
    clean_native_snapshot_combined = static["configuration"].get("clean_native_snapshot_combined_additions", [])
    clean_store_provider_owner = static["configuration"].get("clean_store_provider_owner_additions", [])
    clean_native_caller_token_metadata = static["configuration"].get("clean_native_caller_token_metadata_additions", [])
    clean_product_windows_cli = static["configuration"].get("clean_product_windows_cli_additions", [])
    clean_native_cancel_fixture = static["configuration"].get("clean_native_cancel_fixture_additions", [])
    clean_product_p1_runtime_models = static["configuration"].get("clean_product_p1_runtime_models_additions", [])
    clean_common_cpu_block = static["configuration"].get("clean_common_cpu_block_additions", [])
    clean_fs_fixed16_grouping = static["configuration"].get("clean_fs_fixed16_grouping_additions", [])
    clean_product_p1_ready_go_test = static["configuration"].get("clean_product_p1_ready_go_test_additions", [])
    clean_product_p1_parent_capture_compile = static["configuration"].get("clean_product_p1_parent_capture_compile_additions", [])
    clean_product_p1_clean_file_ui_fixture = static["configuration"].get("clean_product_p1_clean_file_ui_fixture_additions", [])
    clean_product_p1_clean_file_ui_receipt_bridge = static["configuration"].get("clean_product_p1_clean_file_ui_receipt_bridge_additions", [])
    clean_fs_fixed16_cow_reuse = static["configuration"].get("clean_fs_fixed16_cow_reuse_additions", [])
    clean_product_p1_borrow_no_child = static["configuration"].get("clean_product_p1_borrow_no_child_additions", [])
    clean_product_p1_file_confirmation = static["configuration"].get("clean_product_p1_file_confirmation_additions", [])
    clean_product_p1_fake_publication_models = static["configuration"].get("clean_product_p1_fake_publication_models_additions", [])
    clean_product_p1_cfapi_local_projection_r0 = static["configuration"].get("clean_product_p1_cfapi_local_projection_r0_additions", [])
    clean_common_cpu_paid_record_lane_v1 = static["configuration"].get("clean_common_cpu_paid_record_lane_v1_additions", [])
    clean_store_entitlement_adapter_r0 = static["configuration"].get("clean_store_entitlement_adapter_r0_additions", [])
    clean_store_product_operation_policy_r0 = static["configuration"].get("clean_store_product_operation_policy_r0_additions", [])
    clean_cfapi_failed_completion_r0 = static["configuration"].get("clean_cfapi_failed_completion_r0_additions", [])
    clean_product_p1_ready_go_fixture17_gateway_r0 = static["configuration"].get("clean_product_p1_ready_go_fixture17_gateway_r0_additions", [])
    clean_product_p1_ready_go_gateway_entry_r0 = static["configuration"].get("clean_product_p1_ready_go_gateway_entry_r0_additions", [])
    native_grouped_mixed1024_r2 = static["configuration"].get("native_grouped_mixed1024_r2_additions", [])
    clean_product_p2_native_ui_controller_r0 = static["configuration"].get("clean_product_p2_native_ui_controller_r0_additions", [])
    clean_portable_qa17_coverage_r0 = static["configuration"].get("clean_portable_qa17_coverage_r0_additions", [])
    clean_cfapi_detach_evidence_r0a = static["configuration"].get("clean_cfapi_detach_evidence_r0a_additions", [])
    clean_cfapi_directory_path_plan_r0 = static["configuration"].get("clean_cfapi_directory_path_plan_r0_additions", [])
    standalone_tu = {p for p, k in standalone + aead + h10 + h10b + h10b2 + h10c1 + h10c2 + h10c3 + h10c4b + h10c4c + h10c4d + h10c4e_a1 + h10c4e_b1 + cfapi_p1 + clean_generation + clean_recovery + clean_cfapi_range + clean_cold_reopen + clean_cold_ticket + clean_native_transport + clean_native_vault + clean_cfapi_request_ledger + store_feature_policy + clean_cfapi_emit + clean_persistent_vault_authority + clean_native_cold_ingest + clean_cfapi_emit_claim_bridge + clean_local_capacity + clean_native_persistent_vault + clean_native_writeback_metadata + clean_dirty_writeback_journal + clean_product_seed + clean_bounded_compression_research + clean_committed_readonly_snapshot + clean_native_snapshot_regression + clean_native_cancel_model + clean_native_snapshot_combined + clean_store_provider_owner + clean_native_caller_token_metadata + clean_product_windows_cli + clean_native_cancel_fixture + clean_product_p1_runtime_models + clean_common_cpu_block + clean_fs_fixed16_grouping + clean_product_p1_ready_go_test + clean_product_p1_parent_capture_compile + clean_product_p1_clean_file_ui_fixture + clean_product_p1_clean_file_ui_receipt_bridge + clean_fs_fixed16_cow_reuse + clean_product_p1_borrow_no_child + clean_product_p1_file_confirmation + clean_product_p1_fake_publication_models + clean_product_p1_cfapi_local_projection_r0 + clean_common_cpu_paid_record_lane_v1 + clean_store_entitlement_adapter_r0
                     + clean_store_product_operation_policy_r0 + clean_cfapi_failed_completion_r0 + clean_product_p1_ready_go_fixture17_gateway_r0 + clean_product_p1_ready_go_gateway_entry_r0
                     + native_grouped_mixed1024_r2 + clean_product_p2_native_ui_controller_r0 + clean_cfapi_detach_evidence_r0a if k == "potential-TU"}
    standalone_headers = {p for p, k in standalone + aead + h10 + h10b + h10b2 + h10c1 + h10c2 + h10c3 + h10c4b + h10c4c + h10c4d + h10c4e_a1 + h10c4e_b1 + cfapi_p1 + clean_generation + clean_recovery + clean_cfapi_range + clean_cold_reopen + clean_cold_ticket + clean_native_transport + clean_native_vault + clean_cfapi_request_ledger + store_feature_policy + clean_cfapi_emit + clean_persistent_vault_authority + clean_native_cold_ingest + clean_cfapi_emit_claim_bridge + clean_local_capacity + clean_native_persistent_vault + clean_native_writeback_metadata + clean_dirty_writeback_journal + clean_product_seed + clean_bounded_compression_research + clean_committed_readonly_snapshot + clean_native_snapshot_regression + clean_native_cancel_model + clean_native_snapshot_combined + clean_store_provider_owner + clean_native_caller_token_metadata + clean_product_windows_cli + clean_native_cancel_fixture + clean_product_p1_runtime_models + clean_common_cpu_block + clean_fs_fixed16_grouping + clean_product_p1_ready_go_test + clean_product_p1_parent_capture_compile + clean_product_p1_clean_file_ui_fixture + clean_product_p1_clean_file_ui_receipt_bridge + clean_fs_fixed16_cow_reuse + clean_product_p1_borrow_no_child + clean_product_p1_file_confirmation + clean_product_p1_fake_publication_models + clean_product_p1_cfapi_local_projection_r0 + clean_common_cpu_paid_record_lane_v1 + clean_store_entitlement_adapter_r0
                     + clean_store_product_operation_policy_r0 + clean_cfapi_failed_completion_r0 + clean_product_p1_ready_go_fixture17_gateway_r0 + clean_product_p1_ready_go_gateway_entry_r0
                     + native_grouped_mixed1024_r2 + clean_product_p2_native_ui_controller_r0 + clean_cfapi_detach_evidence_r0a + clean_cfapi_directory_path_plan_r0 if k == "header"}
    standalone_cmake = {p for p, k in standalone + aead + h10 + h10b + h10b2 + h10c1 + h10c2 + h10c3 + h10c4b + h10c4c + h10c4d + h10c4e_a1 + h10c4e_b1 + cfapi_p1 + clean_generation + clean_recovery + clean_cfapi_range + clean_cold_reopen + clean_cold_ticket + clean_native_transport + clean_native_vault + clean_cfapi_request_ledger + store_feature_policy + clean_cfapi_emit + clean_persistent_vault_authority + clean_native_cold_ingest + clean_cfapi_emit_claim_bridge + clean_local_capacity + clean_native_persistent_vault + clean_native_writeback_metadata + clean_dirty_writeback_journal + clean_product_seed + clean_bounded_compression_research + clean_committed_readonly_snapshot + clean_native_snapshot_regression + clean_native_cancel_model + clean_native_snapshot_combined + clean_store_provider_owner + clean_native_caller_token_metadata + clean_product_windows_cli + clean_native_cancel_fixture + clean_product_p1_runtime_models + clean_common_cpu_block + clean_fs_fixed16_grouping + clean_portable_qa17_coverage_r0 if k == "cmake"}
    need(standalone in ([], STANDALONE_ADDITIONS)
         and aead in ([], AEAD_STRUCTURAL_ADDITIONS)
         and h10 in ([], H10_STAGE_A_ADDITIONS)
         and h10b in ([], H10_STAGE_B1_ADDITIONS)
         and h10b2 in ([], H10_STAGE_B2_ADDITIONS)
         and h10c1 in ([], H10_STAGE_C1_ADDITIONS)
         and h10c2 in ([], H10_STAGE_C2_ADDITIONS)
         and h10c3 in ([], H10_STAGE_C3_ADDITIONS)
         and h10c4b in ([], H10_STAGE_C4B_ADDITIONS)
         and h10c4c in ([], H10_STAGE_C4C_ADDITIONS)
         and h10c4d in ([], H10_STAGE_C4D_ADDITIONS)
         and h10c4e_a1 in ([], H10_STAGE_C4E_A1_ADDITIONS)
         and h10c4e_b1 in ([], H10_STAGE_C4E_B1_ADDITIONS)
         and cfapi_p1 in ([], CFAPI_P1_ADDITIONS)
         and clean_generation in ([], CLEAN_GENERATION_ADDITIONS)
         and clean_recovery in ([], CLEAN_RECOVERY_ADDITIONS)
         and clean_cfapi_range in ([], CLEAN_CFAPI_RANGE_ADDITIONS)
         and bool(clean_recovery) == bool(clean_cfapi_range)
         and clean_cold_reopen in ([], CLEAN_COLD_REOPEN_ADDITIONS)
         and clean_cold_ticket in ([], CLEAN_COLD_TICKET_ADDITIONS)
         and bool(clean_cold_reopen) == bool(clean_cold_ticket)
         and clean_native_transport in ([], CLEAN_NATIVE_TRANSPORT_ADDITIONS)
         and clean_native_vault in ([], CLEAN_NATIVE_VAULT_ADDITIONS)
         and clean_cfapi_request_ledger in ([], CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS)
         and bool(clean_native_transport) == bool(clean_native_vault) == bool(clean_cfapi_request_ledger)
         and (not clean_native_transport or bool(clean_cold_reopen))
         and store_feature_policy in ([], STORE_FEATURE_POLICY_ADDITIONS)
         and (not store_feature_policy or bool(clean_native_transport))
         and clean_cfapi_emit in ([], CLEAN_CFAPI_EMIT_ADDITIONS)
         and (not clean_cfapi_emit or bool(store_feature_policy))
         and clean_persistent_vault_authority in ([], CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS)
         and (not clean_persistent_vault_authority or bool(clean_cfapi_emit))
         and clean_native_cold_ingest in ([], CLEAN_NATIVE_COLD_INGEST_ADDITIONS)
         and clean_cfapi_emit_claim_bridge in ([], CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS)
         and bool(clean_native_cold_ingest) == bool(clean_cfapi_emit_claim_bridge)
         and (not clean_native_cold_ingest or bool(clean_persistent_vault_authority))
         and clean_local_capacity in ([], CLEAN_LOCAL_CAPACITY_ADDITIONS)
         and clean_native_persistent_vault in ([], CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS)
         and clean_native_writeback_metadata in ([], CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS)
         and bool(clean_local_capacity) == bool(clean_native_persistent_vault) == bool(clean_native_writeback_metadata)
         and (not clean_local_capacity or bool(clean_cfapi_emit_claim_bridge))
         and clean_dirty_writeback_journal in ([], CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS)
         and (not clean_dirty_writeback_journal or bool(clean_local_capacity))
         and clean_product_seed in ([], CLEAN_PRODUCT_SEED_ADDITIONS)
         and (not clean_product_seed or bool(clean_dirty_writeback_journal))
         and clean_bounded_compression_research in ([], CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS)
         and (not clean_bounded_compression_research or bool(clean_product_seed))
         and clean_committed_readonly_snapshot in ([], CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS)
         and (not clean_committed_readonly_snapshot or bool(clean_bounded_compression_research))
         and clean_native_snapshot_regression in ([], CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS)
         and (not clean_native_snapshot_regression or bool(clean_committed_readonly_snapshot))
         and clean_native_cancel_model in ([], CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS)
         and (not clean_native_cancel_model or bool(clean_native_snapshot_regression))
         and clean_native_snapshot_combined in ([], CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS)
         and (not clean_native_snapshot_combined or bool(clean_native_cancel_model))
         and clean_store_provider_owner in ([], CLEAN_STORE_PROVIDER_OWNER_ADDITIONS)
         and (not clean_store_provider_owner or bool(clean_native_snapshot_combined))
         and clean_native_caller_token_metadata in ([], CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS)
         and (not clean_native_caller_token_metadata or bool(clean_store_provider_owner))
         and clean_product_windows_cli in ([], CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS)
         and (not clean_product_windows_cli or bool(clean_native_caller_token_metadata))
         and clean_native_cancel_fixture in ([], CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS)
         and (not clean_native_cancel_fixture or bool(clean_product_windows_cli))
         and clean_product_p1_runtime_models in ([], CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS)
         and (not clean_product_p1_runtime_models or bool(clean_native_cancel_fixture))
         and clean_common_cpu_block in ([], CLEAN_COMMON_CPU_BLOCK_ADDITIONS)
         and (not clean_common_cpu_block or bool(clean_product_p1_runtime_models))
         and clean_fs_fixed16_grouping in ([], CLEAN_FS_FIXED16_GROUPING_ADDITIONS)
         and (not clean_fs_fixed16_grouping or bool(clean_common_cpu_block))
         and clean_product_p1_ready_go_test in ([], CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS)
         and (not clean_product_p1_ready_go_test or bool(clean_fs_fixed16_grouping))
         and clean_product_p1_parent_capture_compile in ([], CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS)
         and (not clean_product_p1_parent_capture_compile or bool(clean_product_p1_ready_go_test))
         and clean_product_p1_clean_file_ui_fixture in ([], CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS)
         and (not clean_product_p1_clean_file_ui_fixture or bool(clean_product_p1_parent_capture_compile))
         and clean_product_p1_clean_file_ui_receipt_bridge in ([], CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS)
         and (not clean_product_p1_clean_file_ui_receipt_bridge or bool(clean_product_p1_clean_file_ui_fixture))
         and clean_fs_fixed16_cow_reuse in ([], CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS)
         and (not clean_fs_fixed16_cow_reuse or (bool(clean_product_p1_clean_file_ui_receipt_bridge) and bool(clean_fs_fixed16_grouping)))
         and clean_product_p1_borrow_no_child in ([], CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS)
         and (not clean_product_p1_borrow_no_child or (bool(clean_fs_fixed16_cow_reuse) and bool(clean_product_p1_parent_capture_compile)))
         and clean_product_p1_file_confirmation in ([], CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS)
         and (not clean_product_p1_file_confirmation or (bool(clean_product_p1_borrow_no_child) and bool(clean_product_p1_clean_file_ui_receipt_bridge)))
         and clean_product_p1_fake_publication_models in ([], CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS)
         and (not clean_product_p1_fake_publication_models or bool(clean_product_p1_file_confirmation))
         and clean_product_p1_cfapi_local_projection_r0 in ([], CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS)
         and (not clean_product_p1_cfapi_local_projection_r0 or bool(clean_product_p1_fake_publication_models))
         and clean_common_cpu_paid_record_lane_v1 in ([], CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS)
         and clean_store_entitlement_adapter_r0 in ([], CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS)
         and bool(clean_common_cpu_paid_record_lane_v1) == bool(clean_store_entitlement_adapter_r0)
         and (not clean_common_cpu_paid_record_lane_v1 or (bool(clean_product_p1_cfapi_local_projection_r0) and bool(clean_common_cpu_block)))
         and (not clean_store_entitlement_adapter_r0 or (bool(clean_product_p1_cfapi_local_projection_r0) and bool(clean_store_provider_owner)))
         and clean_store_product_operation_policy_r0 in ([], CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS)
         and (not clean_store_product_operation_policy_r0 or bool(clean_store_entitlement_adapter_r0))
         and clean_cfapi_failed_completion_r0 in ([], CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS)
         and (not clean_cfapi_failed_completion_r0 or (bool(clean_store_product_operation_policy_r0) and bool(clean_cfapi_emit_claim_bridge)))
         and clean_product_p1_ready_go_fixture17_gateway_r0 in ([], CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS)
         and (not clean_product_p1_ready_go_fixture17_gateway_r0 or (bool(clean_cfapi_failed_completion_r0) and bool(clean_product_p1_borrow_no_child)))
         and clean_product_p1_ready_go_gateway_entry_r0 in ([], CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS)
         and (not clean_product_p1_ready_go_gateway_entry_r0 or bool(clean_product_p1_ready_go_fixture17_gateway_r0))
         and native_grouped_mixed1024_r2 in ([], NATIVE_GROUPED_MIXED1024_R2_ADDITIONS)
         and (not native_grouped_mixed1024_r2 or bool(clean_product_p1_ready_go_gateway_entry_r0))
         and clean_product_p2_native_ui_controller_r0 in ([], CLEAN_PRODUCT_P2_NATIVE_UI_CONTROLLER_R0_ADDITIONS)
         and (not clean_product_p2_native_ui_controller_r0 or bool(native_grouped_mixed1024_r2))
         and clean_portable_qa17_coverage_r0 in ([], CLEAN_PORTABLE_QA17_COVERAGE_R0_ADDITIONS)
         and (not clean_portable_qa17_coverage_r0 or bool(clean_product_p2_native_ui_controller_r0))
         and clean_cfapi_detach_evidence_r0a in ([], CLEAN_CFAPI_DETACH_EVIDENCE_R0A_ADDITIONS)
         and (not clean_cfapi_detach_evidence_r0a or bool(clean_portable_qa17_coverage_r0))
         and clean_cfapi_directory_path_plan_r0 in ([], CLEAN_CFAPI_DIRECTORY_PATH_PLAN_R0_ADDITIONS)
         and (not clean_cfapi_directory_path_plan_r0 or bool(clean_cfapi_detach_evidence_r0a))
         and standalone_tu <= potential - selected and standalone_headers <= headers
         and standalone_cmake <= set(static["cmake"])
         and len(potential) == 245 + delta + len(standalone_tu)
         and len(headers) == 205 + header_delta + len(standalone_headers)
         and len(potential - selected) == 88 + len(standalone_tu)
         and len(observed) == 469 + delta + header_delta + len(standalone) + len(aead) + len(h10) + len(h10b) + len(h10b2) + len(h10c1) + len(h10c2) + len(h10c3) + len(h10c4b) + len(h10c4c) + len(h10c4d) + len(h10c4e_a1) + len(h10c4e_b1) + len(cfapi_p1) + len(clean_generation) + len(clean_recovery) + len(clean_cfapi_range) + len(clean_cold_reopen) + len(clean_cold_ticket) + len(clean_native_transport) + len(clean_native_vault) + len(clean_cfapi_request_ledger) + len(store_feature_policy) + len(clean_cfapi_emit) + len(clean_persistent_vault_authority) + len(clean_native_cold_ingest) + len(clean_cfapi_emit_claim_bridge) + len(clean_local_capacity) + len(clean_native_persistent_vault) + len(clean_native_writeback_metadata) + len(clean_dirty_writeback_journal) + len(clean_product_seed) + len(clean_bounded_compression_research) + len(clean_committed_readonly_snapshot) + len(clean_native_snapshot_regression) + len(clean_native_cancel_model) + len(clean_native_snapshot_combined) + len(clean_store_provider_owner) + len(clean_native_caller_token_metadata) + len(clean_product_windows_cli) + len(clean_native_cancel_fixture) + len(clean_product_p1_runtime_models) + len(clean_common_cpu_block) + len(clean_fs_fixed16_grouping) + len(clean_product_p1_ready_go_test) + len(clean_product_p1_parent_capture_compile) + len(clean_product_p1_clean_file_ui_fixture) + len(clean_product_p1_clean_file_ui_receipt_bridge) + len(clean_fs_fixed16_cow_reuse) + len(clean_product_p1_borrow_no_child) + len(clean_product_p1_file_confirmation) + len(clean_product_p1_fake_publication_models) + len(clean_product_p1_cfapi_local_projection_r0) + len(clean_common_cpu_paid_record_lane_v1) + len(clean_store_entitlement_adapter_r0)
         + len(clean_store_product_operation_policy_r0)
         + len(clean_cfapi_failed_completion_r0)
         + len(clean_product_p1_ready_go_fixture17_gateway_r0)
         + len(clean_product_p1_ready_go_gateway_entry_r0)
         + len(native_grouped_mixed1024_r2)
         + len(clean_product_p2_native_ui_controller_r0)
         + len(clean_portable_qa17_coverage_r0)
         + len(clean_cfapi_detach_evidence_r0a)
         + len(clean_cfapi_directory_path_plan_r0)
         and len(conventional) == 450 + delta + header_delta
             + len(standalone_tu) + len(standalone_headers)
         and len(cmake) == 7 + len(standalone_cmake),
         "current reviewed role conservation")
    return {
        "schema": reference["schema"],
        "status": "Exact current immutable selected native material with historical fixed configuration reference and explicitly enrolled prospective additions.",
        "sourceCommit": head, "sourceTree": tree,
        "c1Commit": reference["c1Commit"], "c1Tree": reference["c1Tree"],
        "c1CompileDB": reference["c1CompileDB"],
        "material": [[path, *pins] for path, pins in observed.items()],
        "sourceCensus": conventional, "cmakeCensus": cmake,
        "includes": reference["includes"], "configured": configured, "options": reference["options"],
        "counts": {
            "material": len(observed), "materialBytes": manifest["counts"]["materialBytes"],
            "sourceRoles": len(conventional), "potentialTU": len(potential), "headers": len(headers),
            "configuredRows": len(configured), "configuredTargets": 107,
            "configuredDistinctTU": len(selected), "notConfiguredTU": len(potential - selected),
            "stagedConventional": len(set(static["conventional"]) & set(observed)),
            "stagedConventionalMissing": len(set(static["conventional"]) - set(observed)),
            "cmakeRoles": len(cmake), "stagedCmake": len(set(static["cmake"]) & set(observed)),
        },
    }
