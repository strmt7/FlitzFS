"""Exact current selected FS material observation on the ordinary hosted Git checkout.

No publisher acquisition, compiler, scanner, product invocation, or SARIF upload.
Use only fixed Git metadata commands under the already qualified command holder.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import time

MIB = 1024 * 1024
SCHEMA = "flitz-fs-clang-l0-material-observation-private/2"


def need(ok):
    if not ok:
        raise ValueError("fixed current material admission")


def exact_read(path, limit, collect=False, require_single=True):
    need(path.is_absolute() and path.resolve(strict=True) == path and not path.is_symlink())
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, "rb") as f:
        first = os.fstat(f.fileno())
        need(stat.S_ISREG(first.st_mode) and (not require_single or first.st_nlink == 1)
             and 0 <= first.st_size <= limit)
        digest = hashlib.sha256()
        size = 0
        parts = []
        while chunk := f.read(min(MIB, first.st_size - size + 1)):
            size += len(chunk)
            need(size <= first.st_size)
            digest.update(chunk)
            if collect:
                parts.append(chunk)
        end = os.fstat(f.fileno())
    stamp = lambda x: (x.st_dev, x.st_ino, x.st_size, x.st_mtime_ns, x.st_ctime_ns,
                       x.st_mode, x.st_nlink, x.st_uid)
    need(size == first.st_size and stamp(first) == stamp(end) == stamp(path.stat()))
    ident = {"bytes": size, "sha256": digest.hexdigest()}
    return (ident, b"".join(parts)) if collect else ident


def protected_git():
    path = (Path("/usr/bin") / "git").resolve(strict=True)
    st = path.stat()
    need(path.is_relative_to(Path("/usr/bin")) and st.st_uid == 0
         and stat.S_ISREG(st.st_mode) and not st.st_mode & 0o022
         and not os.access(path, os.W_OK) and os.access(path, os.X_OK))
    return {"path": str(path), **exact_read(path, 128*MIB, require_single=False)}


def stamp(x):
    return (x.st_dev, x.st_ino, x.st_size, x.st_mtime_ns, x.st_ctime_ns,
            x.st_mode, x.st_nlink, x.st_uid)


def held_body(root, role, mode, remaining):
    """Fixed path component walk and bounded stable regular-file identity."""
    need(mode in ("100644", "100755") and 0 < remaining <= 32*MIB
         and root.is_absolute() and root.resolve(strict=True) == root)
    flags = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW
    opened = []
    try:
        directory = os.open(root, flags)
        opened.append(directory)
        parts = role.split("/")
        for name in parts[:-1]:
            directory = os.open(name, flags, dir_fd=directory)
            opened.append(directory)
        for fd in opened:
            st = os.fstat(fd)
            need(stat.S_ISDIR(st.st_mode) and st.st_uid == os.geteuid() and not st.st_mode & 0o022)
        name = parts[-1]
        before = os.stat(name, dir_fd=directory, follow_symlinks=False)
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=directory)
        try:
            first = os.fstat(fd)
            need(stamp(before) == stamp(first) and stat.S_ISREG(first.st_mode)
                 and first.st_nlink == 1 and first.st_uid == os.geteuid()
                 and not first.st_mode & 0o022
                 and bool(first.st_mode & 0o111) == (mode == "100755")
                 and 0 < first.st_size <= min(16*MIB, remaining))
            left = first.st_size
            chunks = []
            while left:
                chunk = os.read(fd, min(left, MIB))
                need(bool(chunk) and len(chunk) <= left)
                chunks.append(chunk)
                left -= len(chunk)
            need(os.read(fd, 1) == b"")
            end = os.fstat(fd)
            after = os.stat(name, dir_fd=directory, follow_symlinks=False)
            path = root / role
            need(path.resolve(strict=True) == path and
                 stamp(first) == stamp(end) == stamp(after) == stamp(path.stat()))
            return b"".join(chunks)
        finally:
            os.close(fd)
    finally:
        for fd in reversed(opened):
            os.close(fd)


def selected_bodies(material_gate, static_raw, root):
    static = material_gate.decode_static(static_raw)
    out = {}
    total = 0
    for role, (_, mode, _) in static["material"].items():
        material_gate.enrolled_path(role)
        body = held_body(root, role, mode, material_gate.MATERIAL_LIMIT - total)
        total += len(body)
        need(total <= material_gate.MATERIAL_LIMIT)
        out[role] = body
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
    need(standalone in ([], material_gate.STANDALONE_ADDITIONS)
         and aead in ([], material_gate.AEAD_STRUCTURAL_ADDITIONS)
         and h10 in ([], material_gate.H10_STAGE_A_ADDITIONS)
         and h10b in ([], material_gate.H10_STAGE_B1_ADDITIONS)
         and h10b2 in ([], material_gate.H10_STAGE_B2_ADDITIONS)
         and h10c1 in ([], material_gate.H10_STAGE_C1_ADDITIONS)
         and h10c2 in ([], material_gate.H10_STAGE_C2_ADDITIONS)
         and h10c3 in ([], material_gate.H10_STAGE_C3_ADDITIONS)
         and h10c4b in ([], material_gate.H10_STAGE_C4B_ADDITIONS)
         and h10c4c in ([], material_gate.H10_STAGE_C4C_ADDITIONS)
         and h10c4d in ([], material_gate.H10_STAGE_C4D_ADDITIONS)
         and h10c4e_a1 in ([], material_gate.H10_STAGE_C4E_A1_ADDITIONS)
         and h10c4e_b1 in ([], material_gate.H10_STAGE_C4E_B1_ADDITIONS)
         and cfapi_p1 in ([], material_gate.CFAPI_P1_ADDITIONS)
         and clean_generation in ([], material_gate.CLEAN_GENERATION_ADDITIONS)
         and clean_recovery in ([], material_gate.CLEAN_RECOVERY_ADDITIONS)
         and clean_cfapi_range in ([], material_gate.CLEAN_CFAPI_RANGE_ADDITIONS)
         and bool(clean_recovery) == bool(clean_cfapi_range)
         and clean_cold_reopen in ([], material_gate.CLEAN_COLD_REOPEN_ADDITIONS)
         and clean_cold_ticket in ([], material_gate.CLEAN_COLD_TICKET_ADDITIONS)
         and bool(clean_cold_reopen) == bool(clean_cold_ticket)
         and clean_native_transport in ([], material_gate.CLEAN_NATIVE_TRANSPORT_ADDITIONS)
         and clean_native_vault in ([], material_gate.CLEAN_NATIVE_VAULT_ADDITIONS)
         and clean_cfapi_request_ledger in ([], material_gate.CLEAN_CFAPI_REQUEST_LEDGER_ADDITIONS)
         and bool(clean_native_transport) == bool(clean_native_vault) == bool(clean_cfapi_request_ledger)
         and (not clean_native_transport or bool(clean_cold_reopen))
         and store_feature_policy in ([], material_gate.STORE_FEATURE_POLICY_ADDITIONS)
         and (not store_feature_policy or bool(clean_native_transport))
         and clean_cfapi_emit in ([], material_gate.CLEAN_CFAPI_EMIT_ADDITIONS)
         and (not clean_cfapi_emit or bool(store_feature_policy))
         and clean_persistent_vault_authority in ([], material_gate.CLEAN_PERSISTENT_VAULT_AUTHORITY_ADDITIONS)
         and (not clean_persistent_vault_authority or bool(clean_cfapi_emit))
         and clean_native_cold_ingest in ([], material_gate.CLEAN_NATIVE_COLD_INGEST_ADDITIONS)
         and clean_cfapi_emit_claim_bridge in ([], material_gate.CLEAN_CFAPI_EMIT_CLAIM_BRIDGE_ADDITIONS)
         and bool(clean_native_cold_ingest) == bool(clean_cfapi_emit_claim_bridge)
         and (not clean_native_cold_ingest or bool(clean_persistent_vault_authority))
         and clean_local_capacity in ([], material_gate.CLEAN_LOCAL_CAPACITY_ADDITIONS)
         and clean_native_persistent_vault in ([], material_gate.CLEAN_NATIVE_PERSISTENT_VAULT_ADDITIONS)
         and clean_native_writeback_metadata in ([], material_gate.CLEAN_NATIVE_WRITEBACK_METADATA_ADDITIONS)
         and bool(clean_local_capacity) == bool(clean_native_persistent_vault) == bool(clean_native_writeback_metadata)
         and (not clean_local_capacity or bool(clean_cfapi_emit_claim_bridge))
         and clean_dirty_writeback_journal in ([], material_gate.CLEAN_DIRTY_WRITEBACK_JOURNAL_ADDITIONS)
         and (not clean_dirty_writeback_journal or bool(clean_local_capacity))
         and clean_product_seed in ([], material_gate.CLEAN_PRODUCT_SEED_ADDITIONS)
         and (not clean_product_seed or bool(clean_dirty_writeback_journal))
         and clean_bounded_compression_research in ([], material_gate.CLEAN_BOUNDED_COMPRESSION_RESEARCH_ADDITIONS)
         and (not clean_bounded_compression_research or bool(clean_product_seed))
         and clean_committed_readonly_snapshot in ([], material_gate.CLEAN_COMMITTED_READONLY_SNAPSHOT_ADDITIONS)
         and (not clean_committed_readonly_snapshot or bool(clean_bounded_compression_research))
         and clean_native_snapshot_regression in ([], material_gate.CLEAN_NATIVE_SNAPSHOT_REGRESSION_ADDITIONS)
         and (not clean_native_snapshot_regression or bool(clean_committed_readonly_snapshot))
         and clean_native_cancel_model in ([], material_gate.CLEAN_NATIVE_CANCEL_MODEL_ADDITIONS)
         and (not clean_native_cancel_model or bool(clean_native_snapshot_regression))
         and clean_native_snapshot_combined in ([], material_gate.CLEAN_NATIVE_SNAPSHOT_COMBINED_ADDITIONS)
         and (not clean_native_snapshot_combined or bool(clean_native_cancel_model))
         and clean_store_provider_owner in ([], material_gate.CLEAN_STORE_PROVIDER_OWNER_ADDITIONS)
         and (not clean_store_provider_owner or bool(clean_native_snapshot_combined))
         and clean_native_caller_token_metadata in ([], material_gate.CLEAN_NATIVE_CALLER_TOKEN_METADATA_ADDITIONS)
         and (not clean_native_caller_token_metadata or bool(clean_store_provider_owner))
         and clean_product_windows_cli in ([], material_gate.CLEAN_PRODUCT_WINDOWS_CLI_ADDITIONS)
         and (not clean_product_windows_cli or bool(clean_native_caller_token_metadata))
         and clean_native_cancel_fixture in ([], material_gate.CLEAN_NATIVE_CANCEL_FIXTURE_ADDITIONS)
         and (not clean_native_cancel_fixture or bool(clean_product_windows_cli))
         and clean_product_p1_runtime_models in ([], material_gate.CLEAN_PRODUCT_P1_RUNTIME_MODELS_ADDITIONS)
         and (not clean_product_p1_runtime_models or bool(clean_native_cancel_fixture))
         and clean_common_cpu_block in ([], material_gate.CLEAN_COMMON_CPU_BLOCK_ADDITIONS)
         and (not clean_common_cpu_block or bool(clean_product_p1_runtime_models))
         and clean_fs_fixed16_grouping in ([], material_gate.CLEAN_FS_FIXED16_GROUPING_ADDITIONS)
         and (not clean_fs_fixed16_grouping or bool(clean_common_cpu_block))
         and clean_product_p1_ready_go_test in ([], material_gate.CLEAN_PRODUCT_P1_READY_GO_TEST_ADDITIONS)
         and (not clean_product_p1_ready_go_test or bool(clean_fs_fixed16_grouping))
         and clean_product_p1_parent_capture_compile in ([], material_gate.CLEAN_PRODUCT_P1_PARENT_CAPTURE_COMPILE_ADDITIONS)
         and (not clean_product_p1_parent_capture_compile or bool(clean_product_p1_ready_go_test))
         and clean_product_p1_clean_file_ui_fixture in ([], material_gate.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_FIXTURE_ADDITIONS)
         and (not clean_product_p1_clean_file_ui_fixture or bool(clean_product_p1_parent_capture_compile))
         and clean_product_p1_clean_file_ui_receipt_bridge in ([], material_gate.CLEAN_PRODUCT_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE_ADDITIONS)
         and (not clean_product_p1_clean_file_ui_receipt_bridge or bool(clean_product_p1_clean_file_ui_fixture))
         and clean_fs_fixed16_cow_reuse in ([], material_gate.CLEAN_FS_FIXED16_COW_REUSE_ADDITIONS)
         and (not clean_fs_fixed16_cow_reuse or (bool(clean_product_p1_clean_file_ui_receipt_bridge) and bool(clean_fs_fixed16_grouping)))
         and clean_product_p1_borrow_no_child in ([], material_gate.CLEAN_PRODUCT_P1_BORROW_NO_CHILD_ADDITIONS)
         and (not clean_product_p1_borrow_no_child or (bool(clean_fs_fixed16_cow_reuse) and bool(clean_product_p1_parent_capture_compile)))
         and clean_product_p1_file_confirmation in ([], material_gate.CLEAN_PRODUCT_P1_FILE_CONFIRMATION_ADDITIONS)
         and (not clean_product_p1_file_confirmation or (bool(clean_product_p1_borrow_no_child) and bool(clean_product_p1_clean_file_ui_receipt_bridge)))
         and clean_product_p1_fake_publication_models in ([], material_gate.CLEAN_PRODUCT_P1_FAKE_PUBLICATION_MODELS_ADDITIONS)
         and (not clean_product_p1_fake_publication_models or bool(clean_product_p1_file_confirmation))
         and clean_product_p1_cfapi_local_projection_r0 in ([], material_gate.CLEAN_PRODUCT_P1_CFAPI_LOCAL_PROJECTION_R0_ADDITIONS)
         and (not clean_product_p1_cfapi_local_projection_r0 or bool(clean_product_p1_fake_publication_models))
         and clean_common_cpu_paid_record_lane_v1 in ([], material_gate.CLEAN_COMMON_CPU_PAID_RECORD_LANE_V1_ADDITIONS)
         and clean_store_entitlement_adapter_r0 in ([], material_gate.CLEAN_STORE_ENTITLEMENT_ADAPTER_R0_ADDITIONS)
         and bool(clean_common_cpu_paid_record_lane_v1) == bool(clean_store_entitlement_adapter_r0)
         and (not clean_common_cpu_paid_record_lane_v1 or (bool(clean_product_p1_cfapi_local_projection_r0) and bool(clean_common_cpu_block)))
         and (not clean_store_entitlement_adapter_r0 or (bool(clean_product_p1_cfapi_local_projection_r0) and bool(clean_store_provider_owner)))
         and clean_store_product_operation_policy_r0 in ([], material_gate.CLEAN_STORE_PRODUCT_OPERATION_POLICY_R0_ADDITIONS)
         and (not clean_store_product_operation_policy_r0 or bool(clean_store_entitlement_adapter_r0))
         and clean_cfapi_failed_completion_r0 in ([], material_gate.CLEAN_CFAPI_FAILED_COMPLETION_R0_ADDITIONS)
         and (not clean_cfapi_failed_completion_r0 or (bool(clean_store_product_operation_policy_r0) and bool(clean_cfapi_emit_claim_bridge)))
         and clean_product_p1_ready_go_fixture17_gateway_r0 in ([], material_gate.CLEAN_PRODUCT_P1_READY_GO_FIXTURE17_GATEWAY_R0_ADDITIONS)
         and (not clean_product_p1_ready_go_fixture17_gateway_r0 or (bool(clean_cfapi_failed_completion_r0) and bool(clean_product_p1_borrow_no_child)))
         and clean_product_p1_ready_go_gateway_entry_r0 in ([], material_gate.CLEAN_PRODUCT_P1_READY_GO_GATEWAY_ENTRY_R0_ADDITIONS)
         and (not clean_product_p1_ready_go_gateway_entry_r0 or bool(clean_product_p1_ready_go_fixture17_gateway_r0))
         and native_grouped_mixed1024_r2 in ([], material_gate.NATIVE_GROUPED_MIXED1024_R2_ADDITIONS)
         and (not native_grouped_mixed1024_r2 or bool(clean_product_p1_ready_go_gateway_entry_r0))
         and clean_product_p2_native_ui_controller_r0 in ([], material_gate.CLEAN_PRODUCT_P2_NATIVE_UI_CONTROLLER_R0_ADDITIONS)
         and (not clean_product_p2_native_ui_controller_r0 or bool(native_grouped_mixed1024_r2))
         and clean_portable_qa17_coverage_r0 in ([], material_gate.CLEAN_PORTABLE_QA17_COVERAGE_R0_ADDITIONS)
         and (not clean_portable_qa17_coverage_r0 or bool(clean_product_p2_native_ui_controller_r0))
         and clean_cfapi_detach_evidence_r0a in ([], material_gate.CLEAN_CFAPI_DETACH_EVIDENCE_R0A_ADDITIONS)
         and (not clean_cfapi_detach_evidence_r0a or bool(clean_portable_qa17_coverage_r0))
         and clean_cfapi_directory_path_plan_r0 in ([], material_gate.CLEAN_CFAPI_DIRECTORY_PATH_PLAN_R0_ADDITIONS)
         and (not clean_cfapi_directory_path_plan_r0 or bool(clean_cfapi_detach_evidence_r0a))
         and len(out) == 470 + header_delta + len(standalone) + len(aead) + len(h10) + len(h10b) + len(h10b2) + len(h10c1) + len(h10c2) + len(h10c3) + len(h10c4b) + len(h10c4c) + len(h10c4d) + len(h10c4e_a1) + len(h10c4e_b1) + len(cfapi_p1) + len(clean_generation) + len(clean_recovery) + len(clean_cfapi_range) + len(clean_cold_reopen) + len(clean_cold_ticket) + len(clean_native_transport) + len(clean_native_vault) + len(clean_cfapi_request_ledger) + len(store_feature_policy) + len(clean_cfapi_emit) + len(clean_persistent_vault_authority) + len(clean_native_cold_ingest) + len(clean_cfapi_emit_claim_bridge) + len(clean_local_capacity) + len(clean_native_persistent_vault) + len(clean_native_writeback_metadata) + len(clean_dirty_writeback_journal) + len(clean_product_seed) + len(clean_bounded_compression_research) + len(clean_committed_readonly_snapshot) + len(clean_native_snapshot_regression) + len(clean_native_cancel_model) + len(clean_native_snapshot_combined) + len(clean_store_provider_owner) + len(clean_native_caller_token_metadata) + len(clean_product_windows_cli) + len(clean_native_cancel_fixture) + len(clean_product_p1_runtime_models) + len(clean_common_cpu_block) + len(clean_fs_fixed16_grouping) + len(clean_product_p1_ready_go_test) + len(clean_product_p1_parent_capture_compile) + len(clean_product_p1_clean_file_ui_fixture) + len(clean_product_p1_clean_file_ui_receipt_bridge) + len(clean_fs_fixed16_cow_reuse) + len(clean_product_p1_borrow_no_child) + len(clean_product_p1_file_confirmation) + len(clean_product_p1_fake_publication_models) + len(clean_product_p1_cfapi_local_projection_r0) + len(clean_common_cpu_paid_record_lane_v1) + len(clean_store_entitlement_adapter_r0)
         + len(clean_store_product_operation_policy_r0)
         + len(clean_cfapi_failed_completion_r0)
         + len(clean_product_p1_ready_go_fixture17_gateway_r0)
         + len(clean_product_p1_ready_go_gateway_entry_r0)
         + len(native_grouped_mixed1024_r2)
         + len(clean_product_p2_native_ui_controller_r0)
         + len(clean_portable_qa17_coverage_r0)
         + len(clean_cfapi_detach_evidence_r0a)
         + len(clean_cfapi_directory_path_plan_r0)
         and len(out) == len(static["material"]))
    return out


def native_observation(cal, material_gate, static_raw, git, checkout, head, work,
                       env, commands, label, deadline):
    need(git == protected_git() and type(head) is str and re.fullmatch(r"[a-f0-9]{40}", head)
         and checkout.is_absolute() and checkout.resolve(strict=True) == checkout
         and work.is_absolute() and work.resolve(strict=True) == work
         and label in ("material-initial", "tracked-source", "final-tracked-source",
                       "analysis-tracked", "analysis-final-tracked")
         and env.get("PATH") == "/usr/bin:/bin"
         and not any(k in env for k in ("GH_TOKEN", "GITHUB_TOKEN")))
    git_env = dict(env, GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL="/dev/null",
                   GIT_NO_REPLACE_OBJECTS="1", GIT_OPTIONAL_LOCKS="0",
                   GIT_NO_LAZY_FETCH="1", GIT_TERMINAL_PROMPT="0", GIT_CONFIG_COUNT="0")
    prefix = [git["path"], "-C", checkout, "-c", "core.hooksPath=/dev/null",
              "-c", "protocol.allow=never", "--no-replace-objects", "--no-optional-locks"]

    def one(name, args, limit):
        cmd, out, err = cal.command([*prefix, *args], work, git_env, label+"-"+name, deadline)
        commands.append(cmd)
        need(cmd["rc"] == 0 and cmd["reason"] == "natural" and cmd["retired"] is True
             and not err and type(out) is bytes and 0 < len(out) <= limit)
        return out

    need(one("format", ["rev-parse", "--show-object-format"], 32) == b"sha1\n")
    ref = one("head", ["rev-parse", "HEAD", "HEAD^{tree}"], 100)
    need(re.fullmatch(rb"[0-9a-f]{40}\n[0-9a-f]{40}\n", ref))
    actual_head, tree = ref.decode("ascii").splitlines()
    need(actual_head == head)
    commit = one("commit", ["cat-file", "commit", head], material_gate.COMMIT_LIMIT)
    rows = one("tree", ["ls-tree", "-r", "-t", "-z", "--full-tree", head], material_gate.TREE_LIMIT)
    # Validate the immutable native observation before reading any selected
    # source body. The second join in build_manifest includes those bodies.
    material_gate.verify_native_commit(commit, head, tree)
    material_gate.parse_native_tree(rows, tree)
    bodies = selected_bodies(material_gate, static_raw, checkout)
    manifest = material_gate.build_manifest(static_raw, commit, rows, head, tree, bodies)
    need(git == protected_git())
    summary = json.loads(manifest.decode("ascii"))
    return {"head": head, "tree": tree, "manifest": manifest, "commit": commit,
            "rows": rows, "bodies": bodies, "summary": summary["counts"]}


def identity(raw):
    need(type(raw) is bytes)
    return {"bytes": len(raw), "sha256": hashlib.sha256(raw).hexdigest()}


def same_observation(a, b):
    return all(a[k] == b[k] for k in ("head", "tree", "manifest", "commit", "rows", "bodies", "summary"))


def observation_identity(obs):
    return {"head": obs["head"], "tree": obs["tree"], "manifest": identity(obs["manifest"]),
            "commit": identity(obs["commit"]), "tree_roster": identity(obs["rows"]),
            "summary": obs["summary"]}


def fixed_observation_root(temp, run):
    need(type(run) is str and re.fullmatch(r"[0-9]{1,32}", run)
         and temp.is_absolute() and temp.resolve(strict=True) == temp)
    return temp / ("flitz-clang-fs-material-observation-" + run)


def save_new(path, raw):
    need(type(raw) is bytes and path.is_absolute())
    with path.open("xb") as f:
        need(f.write(raw) == len(raw))


def material_receipt(obs, git, commands, run, static_raw):
    return {"schema": SCHEMA, "head": obs["head"], "tree": obs["tree"], "run": run,
            "git": git, "manifest": identity(obs["manifest"]), "commit": identity(obs["commit"]),
            "tree_roster": identity(obs["rows"]), "static_policy": identity(static_raw),
            "summary": obs["summary"], "commands": commands,
            "repositoryCoverage": "UNASSESSED"}


def prepare_initial(cal, material_gate, static_raw, checkout, temp, head, run, tracking):
    """One exact early actual observation; no source or supplier process execution."""
    work = fixed_observation_root(temp, run)
    need(not os.path.lexists(work) and type(tracking) is str and 0 < len(tracking) <= 4096
         and "\n" not in tracking and "\0" not in tracking
         and not temp.is_relative_to(checkout) and not checkout.is_relative_to(temp))
    work.mkdir(mode=0o700)
    for name in ("home", "tmp"):
        (work/name).mkdir(mode=0o700)
    env = {"HOME": str(work/"home"), "TMPDIR": str(work/"tmp"), "PATH": "/usr/bin:/bin",
           "LC_ALL": "C", "LANG": "C", "RUNNER_TRACKING_ID": tracking, "NO_COLOR": "1"}
    commands = []
    git = protected_git()
    obs = native_observation(cal, material_gate, static_raw, git, checkout, head,
                             work, env, commands, "material-initial", time.monotonic()+120)
    need(len(commands) == 4)
    for name, key in (("current-manifest.json", "manifest"), ("commit.raw", "commit"),
                      ("tree.raw", "rows")):
        save_new(work/name, obs[key])
    receipt = material_receipt(obs, git, commands, run, static_raw)
    save_new(work/"private-receipt.json", material_gate.canonical_json(receipt))
    return obs, receipt


def read_initial(material_gate, static_raw, checkout, temp, head, run):
    """Independently verify retained exact initial observation against fresh held body bytes."""
    work = fixed_observation_root(temp, run)
    need(work.resolve(strict=True) == work and stat.S_IMODE(work.stat().st_mode) == 0o700)
    receipt_ident, receipt_raw = exact_read(work/"private-receipt.json", MIB, True)
    receipt = json.loads(receipt_raw.decode("ascii"), object_pairs_hook=material_gate._no_duplicates,
                         parse_constant=material_gate._bad_number, parse_float=material_gate._bad_number)
    need(type(receipt) is dict and set(receipt) == {"schema", "head", "tree", "run", "git",
         "manifest", "commit", "tree_roster", "static_policy", "summary", "commands", "repositoryCoverage"}
         and receipt_raw == material_gate.canonical_json(receipt)
         and receipt["schema"] == SCHEMA and receipt["head"] == head and receipt["run"] == run
         and receipt["repositoryCoverage"] == "UNASSESSED"
         and receipt["static_policy"] == identity(static_raw) and receipt["git"] == protected_git())
    mi, manifest = exact_read(work/"current-manifest.json", 2*MIB, True)
    ci, commit = exact_read(work/"commit.raw", material_gate.COMMIT_LIMIT, True)
    ti, rows = exact_read(work/"tree.raw", material_gate.TREE_LIMIT, True)
    need((mi, ci, ti) == (receipt["manifest"], receipt["commit"], receipt["tree_roster"]))
    names = ("format", "head", "commit", "tree")
    need(type(receipt["commands"]) is list and len(receipt["commands"]) == len(names))
    git_prefix = [receipt["git"]["path"], "-C", str(checkout), "-c", "core.hooksPath=/dev/null",
                  "-c", "protocol.allow=never", "--no-replace-objects", "--no-optional-locks"]
    argv = {"format": ["rev-parse", "--show-object-format"],
            "head": ["rev-parse", "HEAD", "HEAD^{tree}"],
            "commit": ["cat-file", "commit", head],
            "tree": ["ls-tree", "-r", "-t", "-z", "--full-tree", head]}
    for label, cmd in zip(names, receipt["commands"], strict=True):
        prefix = "material-initial-" + label
        _, raw = exact_read(work/(prefix+".receipt.json"), MIB, True)
        need(json.loads(raw.decode("utf-8"), object_pairs_hook=material_gate._no_duplicates) == cmd
             and cmd["argv"] == [*git_prefix, *argv[label]]
             and cmd["rc"] == 0 and cmd["reason"] == "natural" and cmd["retired"] is True
             and exact_read(work/(prefix+".stderr"), MIB) == cmd["stderr"]
             and cmd["stderr"]["bytes"] == 0)
        limit = material_gate.TREE_LIMIT if label == "tree" else material_gate.COMMIT_LIMIT
        si, stdout = exact_read(work/(prefix+".stdout"), limit, True)
        need(si == cmd["stdout"])
        expected = {"format": b"sha1\n",
                    "head": (head+"\n"+receipt["tree"]+"\n").encode("ascii"),
                    "commit": commit, "tree": rows}
        need(stdout == expected[label])
    bodies = selected_bodies(material_gate, static_raw, checkout)
    material_gate.verify_manifest(manifest, static_raw, commit, rows, head, receipt["tree"], bodies)
    summary = json.loads(manifest.decode("ascii"))["counts"]
    need(summary == receipt["summary"] and exact_read(work/"private-receipt.json", MIB) == receipt_ident)
    return {"head": head, "tree": receipt["tree"], "manifest": manifest, "commit": commit,
            "rows": rows, "bodies": bodies, "summary": summary}, receipt_ident
